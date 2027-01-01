#!/bin/sh
# build_all.sh: the whole program from the game folders, as docs/BUILDING.md's steps (README.md's short version), with the
# entry-point lists the repository keeps (entries/, tools/entries.sh): Shattered Lands
# (game/ds1), Wake of the Ravager (game/ds2) and its character transfer utility, and the mod's
# build when the mod's folder is given ($MOD, or the first argument). Needs Python 3, a C
# compiler, CMake, Ninja and SDL2; the Windows build is tools/package_windows.sh.
set -e
cd "$(dirname "$0")/.."
MOD=${1:-$MOD}
# (a folder given that is not the mod's was skipped without a word: the games built, and the mod's not)
[ -z "$MOD" ] || [ -f "$MOD/dsloader/launch.py" ] || { echo "build_all.sh: no mod in $MOD (the mod's obsidian-edition folder: no dsloader/launch.py there)" >&2; exit 1; }
. tools/step.sh   # step and compile: a step or a compile that fails stops the build
# OPENDS: a checkout of https://github.com/VirInvictus/opends; when given, its curated function names
# go in as comments above the lifted functions (tools/syms.py). Nothing else depends on them.
names() { [ -z "$OPENDS" ] || step 'tail -1' python3 tools/syms.py "build/$1" "game/$2/DSUN.EXE" "$OPENDS/tools/ovr-map/syms/$2.toml"; }
[ -f game/ds1/DSUN.EXE ] || { echo "no game in game/ds1 (innoextract the GOG installer there)"; exit 1; }
for g in ds1 ds2; do for f in game/$g/__support/save/*; do [ -f "$f" ] && [ ! -f "game/$g/$(basename "$f")" ] && cp "$f" "game/$g/"; done; done 2>/dev/null   # the starting saves GOG's installer places (innoextract doesn't)
[ -d third_party/pcrecomp/tools ] || git submodule update --init --recursive
tools/apply_patches.sh >/dev/null   # (a conflicting patch stops the build: its name on stderr)
step 'tail -1' python3 tools/build_image.py game/ds1/DSUN.EXE --out build/ds1
sh tools/entries.sh seed build/ds1
step 'head -1' python3 tools/find_funcs.py --every-switch build/ds1
sh tools/game_strings.sh build/ds1 game/ds1   # (a translation's DSUN_STRINGS.TXT in the game's folder)
names ds1 ds1
step 'tail -1' python3 tools/lift.py build/ds1
step 'tail -1' python3 tools/lift_drivers.py game/ds1/RESOURCE.GFF build/ds1
BUILDS="$PWD/build/ds1"
if [ -f game/ds2/DSUN.EXE ]; then
  step 'tail -1' python3 tools/build_image.py game/ds2/DSUN.EXE --out build/ds2 --args "-W0 -L"
  sh tools/entries.sh seed build/ds2
  step 'head -1' python3 tools/find_funcs.py --every-switch build/ds2
  sh tools/game_strings.sh build/ds2 game/ds2   # (a translation's DSUN_STRINGS.TXT in the game's folder)
  names ds2 ds2
  step 'tail -1' python3 tools/lift.py build/ds2
  step 'tail -1' python3 tools/lift_drivers.py game/ds2/RESOURCE.GFF build/ds2
  BUILDS="$BUILDS;$PWD/build/ds2"
  if [ -f game/ds2/CHARTRAN.EXE ]; then
    mkdir -p build/chartran
    step 'tail -1' python3 tools/unlzexe.py game/ds2/CHARTRAN.EXE build/chartran/CHARTRAN.EXE
    step 'tail -1' python3 tools/build_image.py build/chartran/CHARTRAN.EXE --out build/ct --original game/ds2/CHARTRAN.EXE
    sh tools/entries.sh seed build/ct
    step 'head -1' python3 tools/find_funcs.py --every-switch build/ct
    step 'tail -1' python3 tools/lift.py build/ct
    step 'tail -1' python3 tools/lift_drivers.py game/ds2/RESOURCE.GFF build/ct
    BUILDS="$BUILDS;$PWD/build/ct"
  fi
fi
if [ -n "$MOD" ] && [ -f "$MOD/dsloader/launch.py" ]; then
  step 'tail -2' env SKIP_CMAKE=1 sh tools/build_mod.sh "$MOD"
  BUILDS="$BUILDS;$PWD/build/ds1o"
  if [ -f game/ds2/DSUN.EXE ] && [ -f "$MOD/dos/DSCLOG2.EXE" ]; then   # Wake of the Ravager with the mod
    step 'tail -2' env SKIP_CMAKE=1 sh tools/build_mod.sh "$MOD" ravager
    BUILDS="$BUILDS;$PWD/build/ds2o"
  fi
fi
cmake -S . -B build/cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAME_BUILDS="$BUILDS" >/dev/null
compile build/cmake
ls -la build/cmake/dsun && echo "built: build/cmake/dsun"
