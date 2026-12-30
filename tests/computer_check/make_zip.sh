#!/bin/sh
# make_zip.sh RELEASE_DIR INNOEXTRACT_DIR PRACTICE_INSTALLER OUT_DIR: the computer check as a folder, OUT_DIR/recompiled-test.
#   RELEASE_DIR         Recompiled's Windows release, unzipped (its SDL2.dll and builder's tools go in)
#   INNOEXTRACT_DIR     innoextract 1.9's Windows zip, unzipped
#   PRACTICE_INSTALLER  what Inno Setup 5.6 makes of practice-installer.iss
set -e
REL=${1:?release folder} INNO=${2:?innoextract folder} PRACTICE=${3:?practice installer} OUT=${4:?out folder}/recompiled-test
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$OUT" && mkdir -p "$OUT/builder" "$OUT/innoextract" "$OUT/test-files"
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -Wno-cast-function-type -Wno-missing-field-initializers -mwindows -static -s -Wl,--no-insert-timestamp \
    -o "$OUT/dsun.exe" "$HERE/computer_check.c"
cp "$REL/SDL2.dll" "$REL/LICENSE-SDL2.txt" "$OUT/"
for t in python gcc tcc nasm; do cp -r "$REL/builder/$t" "$OUT/builder/"; done
cp -r "$INNO/innoextract.exe" "$INNO/license" "$INNO/README.txt" "$OUT/innoextract/"
cp "$HERE"/files/module.c "$HERE"/files/check.py "$HERE"/files/small.asm "$OUT/test-files/"
cp "$PRACTICE" "$OUT/test-files/practice-installer.exe"
sed 's/$/\r/' "$HERE/README.txt" > "$OUT/READ-ME-FIRST.txt"
cp "$HERE/../../LICENSE" "$OUT/LICENSE.txt"
