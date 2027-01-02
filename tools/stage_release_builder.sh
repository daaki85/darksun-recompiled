#!/bin/sh
# Shared player-side builder sources, saved entry lists and notices. Run from the repo root.
set -eu
OUT=${1:?release directory}
sh "$(dirname "$0")/stage_release_docs.sh" "$OUT"   # README.md, PLAYING.md, START-HERE.txt, LICENSE.txt
cp third_party/nuked-opl3/LICENSE "$OUT/LICENSE-nuked-opl3.txt"
cp third_party/licenses/SDL2.txt "$OUT/LICENSE-SDL2.txt"
cp third_party/licenses/stb_vorbis.txt "$OUT/LICENSE-stb_vorbis.txt"
cp third_party/spleen/LICENSE "$OUT/LICENSE-spleen.txt"
cp tools/hd2d/LICENSE "$OUT/LICENSE-hd2d.txt"                 # the HD-2D view, by ElWardoLoco, Preserver Engine project
[ -f third_party/munt/mt32emu/COPYING.LESSER.txt ] && cp third_party/munt/mt32emu/COPYING.LESSER.txt "$OUT/LICENSE-mt32emu.txt"
# The builder: a small copy of this repository's layout (tools/, runtime/, third_party/pcrecomp/...),
# which tools/build_game.py takes as its root.
B=$OUT/builder
mkdir -p "$B/tools" "$B/runtime" "$B/third_party/pcrecomp/tools/disasm" "$B/third_party/pcrecomp/tools/lift" \
         "$B/third_party/pcrecomp/runtime/recomp16"
# tracked PATTERN...: the files git tracks that match, one a line, in $list. A list git cannot give (not
# a git checkout, no git, a checkout it refuses as someone else's) or an empty one stops the script:
# `git ls-files ... | while read` had the loop's exit status, and the release's builder was staged
# with no tools and no entry lists in it.
tracked() {
  list=$(git ls-files "$@") || { echo "stage_release_builder.sh: git ls-files $* failed: the builder is staged from a git checkout" >&2; exit 1; }
  [ -n "$list" ] || { echo "stage_release_builder.sh: git tracks no $* here" >&2; exit 1; }
}
tracked tools/'*.py'
printf '%s\n' "$list" | while IFS= read -r f; do
  case "$f" in tools/*/*) continue;; esac
  cp "$f" "$B/tools/" || exit 1
done
tracked tools/hd2d/       # (the HD-2D view's areas, cut from the player's files: tools/hd2d/make_areas.py)
mkdir -p "$B/tools/hd2d"
printf '%s\n' "$list" | while IFS= read -r f; do
  case "$f" in */test_*) continue;; esac
  cp "$f" "$B/tools/hd2d/" || exit 1
done
cp runtime/runtime.h runtime/dsmodule.h runtime/module_fast.h runtime/code_names.h runtime/module_stubs.c "$B/runtime/"
cp packaging/version.txt "$B/version.txt"   # (this release's number: runtime/build.c's ask_new_release and the mod's Loader read it)
for d in disasm lift; do
  for f in third_party/pcrecomp/tools/$d/*.py; do
    case $(basename "$f") in test_*|*selftest*) ;; *) cp "$f" "$B/third_party/pcrecomp/tools/$d/";; esac
  done
done
cp third_party/pcrecomp/runtime/recomp16/cpu.h "$B/third_party/pcrecomp/runtime/recomp16/"
cp third_party/pcrecomp/LICENSE "$B/third_party/pcrecomp/LICENSE.txt"
tracked 'entries/*/inside.txt' 'entries/*/misses.txt' 'entries/*/carry.txt'
printf '%s\n' "$list" | while IFS= read -r f; do
  mkdir -p "$B/$(dirname "$f")" && cp "$f" "$B/$f" || exit 1
done
