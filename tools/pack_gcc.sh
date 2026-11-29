#!/bin/sh
# pack_gcc.sh OUT: the GCC a release carries for the player-side builder (tools/build_game.py), cut
# down from MSYS2's MinGW-w64 GCC to what compiling a game's module uses. Run in an MSYS2 MINGW64
# shell with mingw-w64-x86_64-gcc installed (the CI's gcc-pack job). With it the builder compiles
# with GCC -O1 (about two minutes, once) and the game runs about three times as fast as with TinyCC,
# which stays in the release for when GCC fails.
#
# What is kept is found, not listed: the headers a module's compile reads (gcc -MD on
# runtime/module_stubs.c and a translated-code stand-in), the libraries and objects its link reads
# (ld --trace), the programs (gcc, cc1, collect2, as, ld) and the DLLs they load (ldd).
set -e
OUT=${1:?usage: pack_gcc.sh OUT}
cd "$(dirname "$0")/.."
mkdir -p "$OUT"; TOP=$(cd "$OUT" && pwd)
# MSYS2's GCC finds the system headers and libraries at bin/../../mingw64/: the copy keeps that name
OUT=$TOP/mingw64
M=$(cd "$(dirname "$(command -v gcc)")/.." && pwd)                 # /mingw64
V=$(gcc -dumpversion)
CC1=$(cygpath -u "$(gcc -print-prog-name=cc1)"); COLLECT2=$(cygpath -u "$(gcc -print-prog-name=collect2)")
LIBEXEC=$(dirname "$CC1"); GCCLIB=$(dirname "$(cygpath -u "$(gcc -print-libgcc-file-name)")")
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
I="-Iruntime -Ithird_party/pcrecomp/runtime/recomp16"
gcc -w -O1 -DDS_MODULE -DDS_MODULE_GAME=standin_game $I -MD -MF "$T0/a.d" -c "$T0/standin.c" -o "$T0/a.o"
gcc -w -O1 -DDS_MODULE -DDS_MODULE_GAME=standin_game $I -MD -MF "$T0/b.d" -c runtime/module_stubs.c -o "$T0/b.o"
gcc -shared -o "$T0/t.dll" "$T0/a.o" "$T0/b.o" -Wl,--trace > "$T0/trace.txt"
rm -rf "$TOP"/*; mkdir -p "$OUT"
keep() {                       # keep FILE (a path under $M, in any of the spellings the tools print)
  f=$(cygpath -u "$1" 2>/dev/null || echo "$1")
  f=$(realpath -m "$f")
  case "$f" in "$M"/*) ;; *) return 0;; esac
  [ -f "$f" ] || return 0
  r=${f#"$M"/}
  mkdir -p "$OUT/$(dirname "$r")" && cp -n "$f" "$OUT/$r"
}
# the headers (the .d files' names, a line each after the first)
sed -e 's/\\$//' "$T0/a.d" "$T0/b.d" | tr ' \t' '\n\n' | grep -E '\.h$' | while read -r h; do keep "$h"; done
n=$(find "$OUT" -name '*.h' | wc -l); echo "$n headers kept"; [ "$n" -gt 10 ] || { echo "too few headers: the .d files"; cat "$T0/b.d"; exit 1; }
# the libraries and start-up objects the link read ("(x)y" and plain paths)
sed -e 's/^.*(\(.*\))\(.*\)$/\1/' -e 's/^[ \t]*//' "$T0/trace.txt" | grep -E '\.(a|o)$' | while read -r l; do keep "$l"; done
# the programs, and the DLLs they load
PROGS="$M/bin/gcc.exe $M/bin/as.exe $M/bin/ld.exe $CC1 $COLLECT2"
[ -f "$LIBEXEC/liblto_plugin.dll" ] && PROGS="$PROGS $LIBEXEC/liblto_plugin.dll"
[ -f "$M/bin/ld.bfd.exe" ] && PROGS="$PROGS $M/bin/ld.bfd.exe"
for p in $PROGS; do
  keep "$p"
  ldd "$p" | awk '{print $3}' | grep -i "^$M/bin/" | while read -r d; do keep "$d"; done
done
# the specs-less driver looks for its own include-fixed and limits headers beside its version
for d in include include-fixed; do
  [ -d "$GCCLIB/$d" ] && for f in limits.h syslimits.h stddef.h stdarg.h stdint.h stdint-gcc.h; do
    [ -f "$GCCLIB/$d/$f" ] && keep "$GCCLIB/$d/$f"; done
done
# the licences, and where the source is
mkdir -p "$TOP/licenses"
for p in gcc gcc-libs binutils crt-git headers-git winpthreads-git gmp mpfr mpc isl zlib zstd libiconv gettext-runtime; do
  [ -d "$M/share/licenses/$p" ] && cp -r "$M/share/licenses/$p" "$TOP/licenses/$p"
done
pacman -Q $(pacman -Qq | grep '^mingw-w64-x86_64-' ) 2>/dev/null | grep -E 'gcc|binutils|crt|headers|winpthreads|gmp|mpfr|mpc|isl|zlib|zstd|libiconv|gettext' > "$TOP/packages.txt" || true
printf 'GCC %s for 64-bit Windows, cut down from MSYS2'"'"'s MinGW-w64 packages (packages.txt) to what\r\nthe builder uses. GCC and binutils: GPL 3 (the GCC Runtime Library Exception for libgcc);\r\nMinGW-w64: its own licences; GMP, MPFR, MPC: LGPL 3; licences in licenses\\.\r\nTheir source: the same package versions at https://repo.msys2.org/mingw/sources/\r\n' "$V" > "$TOP/SOURCE.txt"
echo "kept, by folder:"; (cd "$OUT" && find . -type f | sed 's|/[^/]*$||' | sort | uniq -c)
echo "the original's include search:"; gcc -v -E -x c /dev/null 2>&1 | sed -n '/#include <...>/,/End of search/p'
echo "the copy's:"; PATH="$OUT/bin:/c/Windows/system32" "$OUT/bin/gcc.exe" -v -E -x c NUL 2>&1 | sed -n '/#include <...>/,/End of search/p'
# it must work alone: the cut-down copy, with nothing else on the PATH, compiles and links the same
( cd "$T0" && PATH="$(cygpath -u "$OUT")/bin:/c/Windows/system32" "$OUT/bin/gcc.exe" -w -O1 -DDS_MODULE \
    -DDS_MODULE_GAME=standin_game -I"$(cygpath -w "$OLDPWD/runtime")" \
    -I"$(cygpath -w "$OLDPWD/third_party/pcrecomp/runtime/recomp16")" -shared -o alone.dll standin.c \
    "$(cygpath -w "$OLDPWD/runtime/module_stubs.c")" ) || { echo "the cut-down GCC does not work alone"; exit 1; }
echo "cc1: $CC1"
echo "GCC $V packed: $(du -sh "$TOP" | cut -f1) in $TOP"
