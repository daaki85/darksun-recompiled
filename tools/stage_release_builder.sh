#!/bin/sh
# Shared player-side builder sources, saved entry lists and notices. Run from the repo root.
set -eu
OUT=${1:?release directory}
cp README.md "$OUT/README.md"
cp docs/PLAYING.md "$OUT/PLAYING.md"
cp LICENSE "$OUT/LICENSE.txt"
cp third_party/nuked-opl3/LICENSE "$OUT/LICENSE-nuked-opl3.txt"
cp third_party/licenses/SDL2.txt "$OUT/LICENSE-SDL2.txt"
cp third_party/licenses/stb_vorbis.txt "$OUT/LICENSE-stb_vorbis.txt"
cp third_party/spleen/LICENSE "$OUT/LICENSE-spleen.txt"
[ -f third_party/munt/mt32emu/COPYING.LESSER.txt ] && cp third_party/munt/mt32emu/COPYING.LESSER.txt "$OUT/LICENSE-mt32emu.txt"
# The builder: a small copy of this repository's layout (tools/, runtime/, third_party/pcrecomp/...),
# which tools/build_game.py takes as its root.
B=$OUT/builder
mkdir -p "$B/tools" "$B/runtime" "$B/third_party/pcrecomp/tools/disasm" "$B/third_party/pcrecomp/tools/lift" \
         "$B/third_party/pcrecomp/runtime/recomp16"
git ls-files tools/'*.py' | while IFS= read -r f; do
  case "$f" in tools/*/*) continue;; esac
  cp "$f" "$B/tools/" || exit 1
done
cp runtime/runtime.h runtime/dsmodule.h runtime/module_fast.h runtime/code_names.h runtime/module_stubs.c "$B/runtime/"
for d in disasm lift; do
  for f in third_party/pcrecomp/tools/$d/*.py; do
    case $(basename "$f") in test_*|*selftest*) ;; *) cp "$f" "$B/third_party/pcrecomp/tools/$d/";; esac
  done
done
cp third_party/pcrecomp/runtime/recomp16/cpu.h "$B/third_party/pcrecomp/runtime/recomp16/"
cp third_party/pcrecomp/LICENSE "$B/third_party/pcrecomp/LICENSE.txt"
git ls-files 'entries/*/inside.txt' 'entries/*/misses.txt' 'entries/*/carry.txt' | while IFS= read -r f; do
  mkdir -p "$B/$(dirname "$f")" && cp "$f" "$B/$f" || exit 1
done
