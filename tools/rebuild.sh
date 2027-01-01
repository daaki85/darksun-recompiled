#!/bin/sh
# Re-run the function finder (it reads build/<game>/misses.txt), the lifter
# and the compiler. Usage: tools/rebuild.sh [build/ds1]
# The sound drivers come from the game the build is of (GAME, else game/ds2 for the sequel's builds,
# ds2, ds2o and ct, and game/ds1 for the rest), as tools/build_all.sh takes them.
set -e
B=${1:-build/ds1}
case $(basename "$B") in ds2*|ct) G=game/ds2 ;; *) G=game/ds1 ;; esac
cd "$(dirname "$0")/.."
sh tools/entries.sh seed "$B"            # the lists the build converged on, from the repository
python3 tools/find_funcs.py --every-switch "$B"
python3 tools/lift.py "$B"
python3 tools/lift_drivers.py "${GAME:-$G}/RESOURCE.GFF" "$B"
cmake -S . -B build/cmake >/dev/null   # the generated file list may have changed
. tools/step.sh
compile build/cmake                    # (a compile that fails is the script's failure: piped into grep it was not)
