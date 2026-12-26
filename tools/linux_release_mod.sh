#!/bin/sh
# linux_release_mod.sh RELEASE_DIR SL_DIR RAV_DIR MOD [TAG]: both games with the Obsidian Edition from an unpacked
# Linux release (the tarball's darksun-recompiled folder), as a player has them: the mod's dos folder prepared
# by its own Loader (MOD: the mod's obsidian-edition folder), each game built with the release's own Python, GCC
# and NASM ("Build it"), and then played by the suite's start cases with those builds: Shattered Lands to the
# arena's first bout, Wake of the Ravager to its opening talk in Tyr. SL_DIR and RAV_DIR are the checkout's
# game/ds1 and game/ds2, where the suite looks. Needs a checkout with no build folder, and Pillow.
# TAG (ds1o Shattered Lands, ds2o Wake of the Ravager) builds and plays that one alone; the workflow has a machine for each.
# The builds are made from the games: they stay in RELEASE_DIR/build, for the caller to delete.
set -eu
cd "$(dirname "$0")/.."
usage='usage: linux_release_mod.sh RELEASE_DIR SL_DIR RAV_DIR MOD [ds1o|ds2o]'
REL=$(cd "${1:?$usage}" && pwd); SL=$(cd "${2:?$usage}" && pwd); RAV=$(cd "${3:?$usage}" && pwd); MOD=$(cd "${4:?$usage}" && pwd)
case "${5:-both}" in
  both) TAGS="ds1o ds2o"; CASES="mod-spread wotr-mod-start" ;;
  ds1o) TAGS=ds1o; CASES=mod-spread ;;
  ds2o) TAGS=ds2o; CASES=wotr-mod-start ;;
  *) echo "$usage"; exit 2 ;;
esac
for f in dsun builder/nasm/nasm builder/python/bin/python3 builder/gcc/bin/gcc; do
  [ -x "$REL/$f" ] || { echo "no $f in $REL: not a Linux release"; exit 1; }
done
# (the release's NASM must be the one that reads the helpers: with another on the PATH a missing one would pass)
if command -v nasm >/dev/null; then echo "a system NASM is installed: $(command -v nasm)"; exit 1; fi
[ ! -e build ] || { echo "a build folder is here already: $PWD/build"; exit 1; }
"$REL/builder/nasm/nasm" -v
python3 - "$MOD" "$SL" "$RAV" <<'PY'
import os, sys
mod, sl, rav = sys.argv[1:]
sys.path.insert(0, mod)
from dsloader import launch, ravager
problem = launch.prepare_patched_game(sl) or ravager.prepare(rav, os.path.join(mod, 'dos'), launch.load_settings(), sl)
sys.exit(problem or 0)
PY
RELEASE_SMOKE_GAMES="$TAGS" sh tools/release_smoke.sh "$REL/dsun" "$SL" "$RAV" "$MOD"
mkdir build
for tag in $TAGS; do
  grep -F 'KB (gcc)' "$REL/build/$tag/build.log" >/dev/null || {
    echo "$tag was not compiled with the release's GCC:"; tail -5 "$REL/build/$tag/build.log"; exit 1; }
  ln -s "$REL/build/$tag" "build/$tag"
done
DSUN=$REL/dsun DS_MOD=$MOD python3 tests/run.py -j 2 $CASES
