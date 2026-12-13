#!/bin/sh
# Re-run the function finder (it reads build/<game>/misses.txt), the lifter
# and the compiler. Usage: tools/rebuild.sh [build/ds1]
set -e
B=${1:-build/ds1}
cd "$(dirname "$0")/.."
sh tools/entries.sh seed "$B"            # the lists the build converged on, from the repository
python3 tools/find_funcs.py "$B"
python3 tools/lift.py "$B"
python3 tools/lift_drivers.py "${GAME:-game/ds1}/RESOURCE.GFF" "$B"
cmake -S . -B build/cmake >/dev/null   # the generated file list may have changed
. tools/step.sh
compile build/cmake                    # (a compile that fails is the script's failure: piped into grep it was not)
