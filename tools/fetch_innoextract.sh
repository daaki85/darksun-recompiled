#!/bin/sh
# fetch_innoextract.sh windows|linux FOLDER: innoextract 1.9 (zlib licence), its maker's own build, into FOLDER for a
# release: it takes a game's files out of GOG's installer (tools/unpack_installer.py). The Windows build needs no DLL
# beside it, the Linux one (x86-64) only the C library, glibc 2.6 or newer. Needs curl, sha256sum, and unzip or tar.
set -e
OUT=$2
[ -n "$OUT" ] || { echo "usage: fetch_innoextract.sh windows|linux FOLDER" >&2; exit 2; }
case $1 in
  windows) ASSET=innoextract-1.9-windows.zip SHA256=6989342c9b026a00a72a38f23b62a8e6a22cc5de69805cf47d68ac2fec993065 EXE=innoextract.exe ;;
  linux) ASSET=innoextract-1.9-linux.tar.xz SHA256=008efe5011476ccc4aae17c3e22038b5a1bc5c7aad2b9d4d869537bf3874d21f EXE=innoextract ;;
  *) echo "fetch_innoextract.sh: windows or linux, not $1" >&2; exit 2 ;;
esac
if [ -f "$OUT/$EXE" ] && grep -q "$SHA256" "$OUT/SOURCE.txt" 2>/dev/null; then exit 0; fi
echo "innoextract 1.9"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
curl -sSfL -o "$T/innoextract.archive" "https://github.com/dscharrer/innoextract/releases/download/1.9/$ASSET"
echo "$SHA256 *$T/innoextract.archive" | sha256sum -c - >/dev/null || { echo "fetch_innoextract.sh: the download is not $ASSET (SHA-256 mismatch): nothing unpacked" >&2; exit 1; }
rm -rf "$OUT" && mkdir -p "$OUT" "$T/x"
if [ "$1" = windows ]; then
  unzip -q "$T/innoextract.archive" -d "$T/x"
  cp "$T/x/$EXE" "$OUT/"
else
  tar -xJf "$T/innoextract.archive" -C "$T/x" --strip-components=1
  cp "$T/x/bin/amd64/$EXE" "$OUT/"
fi
chmod +x "$OUT/$EXE"
for f in "$T/x/license/"*; do      # (each a .txt: innoextract's licence, and those of what is built into it)
  n=${f##*/}
  cp "$f" "$OUT/${n%.txt}.txt"
done
printf 'innoextract 1.9, its maker'"'"'s build (zlib licence, innoextract.LICENSE.txt; the other licences are of what is built into it).\nSource: https://github.com/dscharrer/innoextract at tag 1.9\nFrom: %s\nSHA-256: %s\n' \
  "$ASSET, https://github.com/dscharrer/innoextract/releases/tag/1.9" "$SHA256" > "$OUT/SOURCE.txt"
