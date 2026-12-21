#!/bin/sh
# pack_gcc_linux.sh OUT: the GCC a release carries for the player-side builder (tools/build_game.py), cut
# down from Ubuntu 22.04's GCC 11 and binutils to what compiling a game's module uses. Run on Ubuntu
# 22.04 (the CI's gcc-pack-linux job), as the Windows release's GCC is cut down by tools/pack_gcc.sh.
# With it the builder compiles with GCC -O1 (a few minutes, once) and the game runs about three times
# as fast as with TinyCC, which stays in the release for when GCC fails.
#
# What is kept is found, not listed: the headers a module's compile reads (gcc -MD on
# runtime/module_stubs.c and a translated-code stand-in), the libraries and objects its link reads
# (ld --trace), the programs (gcc, cc1, collect2, as, ld) and the shared libraries they load (ldd).
# Ubuntu's GCC is built for /usr and is not relocatable by itself: bin/gcc is a small wrapper that
# points the compiler at the bundle's own cc1, as, ld, headers and C library, wherever the folder is
# unpacked. The bundled glibc (libc.so.6 and the start files) is only linked with, never loaded by the
# tools: their own shared libraries live in lib/tool-libs.
set -e
OUT=${1:?usage: pack_gcc_linux.sh OUT}
cd "$(dirname "$0")/.."
ROOT=$(pwd -P)
[ "$(uname -sm)" = 'Linux x86_64' ] || { echo "pack_gcc_linux.sh: needs an x86-64 Linux (Ubuntu 22.04's GCC)" >&2; exit 1; }
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd -P)
if [ "$OUT" = "$ROOT" ] || [ -e "$OUT/.git" ]; then
  echo "pack_gcc_linux.sh: refusing to clear $OUT" >&2; exit 1
fi
V=$(gcc -dumpversion)
[ "$V" = 11 ] || { echo "pack_gcc_linux.sh: needs Ubuntu 22.04's GCC 11 (found GCC $V)" >&2; exit 1; }
V_FULL=$(gcc -dumpfullversion)
TRIPLE=$(gcc -dumpmachine)
GCCLIB=$(dirname "$(gcc -print-libgcc-file-name)")          # /usr/lib/gcc/x86_64-linux-gnu/11
CC1=$(gcc -print-prog-name=cc1); COLLECT2=$(gcc -print-prog-name=collect2)
DRIVER=$(readlink -f "$(command -v gcc)")
AS=$(readlink -f "$(command -v as)")
LD=$(readlink -f "$(command -v ld)")
T0=$(mktemp -d)
trap 'rm -rf "$T0"' EXIT
cat > "$T0/standin.c" <<'EOF'
#include "runtime.h"
/* a translated function's shape: the inline helpers (module_fast.h) and a call into the runtime */
void standin_fn(CPU *cpu)
{
    push16(cpu, mem_read16(cpu, cpu->ss, (uint16_t)(cpu->bp + 4)));
    cpu->sp = (uint16_t)flags_add16(cpu, cpu->sp, 2);
    if (cc_l(cpu)) cpu->ax = pop16(cpu);
    mem_write32(cpu, cpu->es, cpu->di, mem_read32(cpu, cpu->ds, cpu->si));
    dos_int21(cpu);
}
const GameDesc standin_game;
EOF
gcc -w -O1 -fPIC -DDS_MODULE -DDS_MODULE_GAME=standin_game -Iruntime \
  -Ithird_party/pcrecomp/runtime/recomp16 -MD -MF "$T0/a.d" -c "$T0/standin.c" -o "$T0/a.o"
gcc -w -O1 -fPIC -DDS_MODULE -DDS_MODULE_GAME=standin_game -Iruntime \
  -Ithird_party/pcrecomp/runtime/recomp16 -MD -MF "$T0/b.d" -c runtime/module_stubs.c -o "$T0/b.o"
gcc -shared -o "$T0/t.so" "$T0/a.o" "$T0/b.o" -Wl,--trace > "$T0/trace.txt"
rm -rf "$OUT"/*; mkdir -p "$OUT"/bin "$OUT"/lib/tool-libs "$OUT/lib/gcc/$TRIPLE/$V" "$OUT/sysroot/usr/include" "$OUT/sysroot/usr/lib/$TRIPLE" "$OUT/licenses"

# keep_header FILE: a header the compile read, kept at the path it was read from.
keep_header() {
  case "$1" in
    /usr/include/*) dest="$OUT/sysroot/usr/include/${1#/usr/include/}";;
    "$GCCLIB"/*) dest="$OUT/lib/gcc/$TRIPLE/$V/${1#"$GCCLIB"/}";;
    *) return 0;;
  esac
  [ -f "$1" ] || return 0
  mkdir -p "$(dirname "$dest")"
  [ -e "$dest" ] || cp -L "$1" "$dest"
}
sed -e 's/\\$//' "$T0/a.d" "$T0/b.d" | tr ' \t' '\n\n' | grep -E '\.h$' | while read -r h; do keep_header "$h"; done
n=$(find "$OUT/sysroot" "$OUT/lib/gcc" -name '*.h' | wc -l); echo "$n headers kept"; [ "$n" -gt 10 ] || { echo "too few headers: the .d files"; cat "$T0/b.d"; exit 1; }
# GCC's own include folder whole (the fixed headers and intrinsics beside those the .d files name)
if [ -d "$GCCLIB/include" ]; then cp -a "$GCCLIB/include" "$OUT/lib/gcc/$TRIPLE/$V/"; fi
if [ -d "$GCCLIB/include-fixed" ]; then cp -a "$GCCLIB/include-fixed" "$OUT/lib/gcc/$TRIPLE/$V/"; fi

# keep_link FILE: a library or object the link read, in the bundle's sysroot or GCC folder. libc.so is
# written below, a linker script without the host's absolute paths, so both ld and TinyCC find the
# bundled files through the bundle's own search paths.
keep_link() {
  f=$(realpath -m "$1")
  case "$f" in
    "$GCCLIB"/*) dest="$OUT/lib/gcc/$TRIPLE/$V/${f#"$GCCLIB"/}";;
    /usr/lib/$TRIPLE/*) dest="$OUT/sysroot/usr/lib/$TRIPLE/${f#/usr/lib/$TRIPLE/}";;
    *) return 0;;
  esac
  [ "$(basename "$dest")" = libc.so ] && return 0
  [ -f "$f" ] || return 0
  mkdir -p "$(dirname "$dest")"
  [ -e "$dest" ] || cp -L "$f" "$dest"
}
grep '^/' "$T0/trace.txt" | while read -r l; do keep_link "$l"; done
printf 'OUTPUT_FORMAT(elf64-x86-64)\nGROUP ( libc.so.6 libc_nonshared.a AS_NEEDED ( ld-linux-x86-64.so.2 ) )\n' > "$OUT/sysroot/usr/lib/$TRIPLE/libc.so"

# the programs: the driver (as gcc.real, called by bin/gcc), cc1 and collect2 with the driver, as and ld
cp "$DRIVER" "$OUT/bin/gcc.real"
cp "$AS" "$OUT/bin/as"
cp "$LD" "$OUT/bin/ld"
cp "$CC1" "$COLLECT2" "$OUT/lib/gcc/$TRIPLE/$V/"
[ -f "$(dirname "$CC1")/liblto_plugin.so" ] && cp "$(dirname "$CC1")/liblto_plugin.so" "$OUT/lib/gcc/$TRIPLE/$V/"
for f in crtbeginS.o crtendS.o crtbegin.o crtend.o libgcc.a libgcc_eh.a libgcc_s.so; do
  [ -f "$GCCLIB/$f" ] && cp "$GCCLIB/$f" "$OUT/lib/gcc/$TRIPLE/$V/"
done
# the shared libraries the tools load, except the C runtime every Linux has (not glibc: see above)
for p in "$OUT/bin/gcc.real" "$OUT/bin/as" "$OUT/bin/ld" "$OUT/lib/gcc/$TRIPLE/$V/cc1" "$OUT/lib/gcc/$TRIPLE/$V/collect2"; do
  ldd "$p" | awk '/=>/ {print $3}' | while read -r l; do
    b=$(basename "$l")
    case "$b" in libc.so.6|libm.so.6|libdl.so.2|libpthread.so.0|librt.so.1|libutil.so.1|ld-linux-x86-64.so.2) continue;; esac
    [ -f "$OUT/lib/tool-libs/$b" ] || cp -L "$l" "$OUT/lib/tool-libs/$b"
  done
done

# the wrapper: -B points the driver at the bundle's programs and objects; -nostdinc and -isystem
# replace the host's headers with the bundle's; -L puts the bundle's C library and start files first.
cat > "$OUT/bin/gcc" <<EOF
#!/bin/sh
# The builder's GCC: this folder's own GCC, headers and C library, wherever it is unpacked.
d=\${0%/*}; if [ "\$d" = "\$0" ]; then d=.; fi
d=\$(CDPATH= cd -- "\$d" && pwd)
export LD_LIBRARY_PATH="\$d/../lib/tool-libs\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"
g="\$d/../lib/gcc/$TRIPLE/$V"
s="\$d/../sysroot/usr"
exec "\$d/gcc.real" \\
  -B "\$d/" -B "\$g/" -B "\$s/lib/$TRIPLE/" \\
  -nostdinc \\
  -isystem "\$g/include" -isystem "\$s/include/$TRIPLE" -isystem "\$s/include" \\
  -L "\$s/lib/$TRIPLE" -L "\$g" \\
  "\$@"
EOF
chmod +x "$OUT/bin/gcc"

# the licences and where the sources are
PACKAGES="gcc-11-base gcc-11 libgcc-11-dev libc6-dev libc6 libstdc++6 libgcc-s1 binutils \
          binutils-x86-64-linux-gnu libbinutils libctf0 libctf-nobfd0 libgmp10 libmpfr6 libmpc3 \
          libisl23 zlib1g libzstd1"
for p in $PACKAGES; do
  [ -f "/usr/share/doc/$p/copyright" ] && cp -L "/usr/share/doc/$p/copyright" "$OUT/licenses/$p.txt"
done
dpkg-query -W -f='${Package} ${Version}\n' $PACKAGES 2>/dev/null > "$OUT/packages.txt" || true
printf 'GCC %s and binutils for 64-bit Linux, cut down from Ubuntu 22.04'"'"'s packages (packages.txt) to what\nthe builder uses. GCC and binutils: GPL 3 (the GCC Runtime Library Exception for libgcc);\nglibc headers and start files: LGPL 2.1; GMP, MPFR, MPC: LGPL 3; ISL: MIT; zlib: zlib licence;\nzstd: BSD-3-Clause; libbfd, libopcodes, libctf: GPL 3. Licences in licenses/.\nTheir source: the same package versions at https://launchpad.net/ubuntu/+source/ (Ubuntu 22.04, jammy).\n' "$V_FULL" > "$OUT/SOURCE.txt"

echo "kept, by folder:"; (cd "$OUT" && find . -type f | sed 's|/[^/]*$||' | sort | uniq -c)
echo "the original's include search:"; gcc -v -E -x c /dev/null 2>&1 | sed -n '/#include <...>/,/End of search/p'
echo "the copy's:"; env -i PATH="$OUT/bin" "$OUT/bin/gcc" -v -E -x c /dev/null 2>&1 | sed -n '/#include <...>/,/End of search/p'
# it must work alone: the cut-down copy, with nothing else on the PATH, compiles and links the same
( cd "$T0" && env -i PATH="$OUT/bin" "$OUT/bin/gcc" -w -O1 -fPIC -DDS_MODULE \
    -DDS_MODULE_GAME=standin_game -I"$ROOT/runtime" \
    -I"$ROOT/third_party/pcrecomp/runtime/recomp16" -shared -o alone.so standin.c \
    "$ROOT/runtime/module_stubs.c" ) || { echo "the cut-down GCC does not work alone"; exit 1; }
echo "cc1: $CC1"
echo "GCC $V_FULL packed: $(du -sh "$OUT" | cut -f1) in $OUT"
