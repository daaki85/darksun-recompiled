#!/bin/sh
# entries.sh seed|save BUILD [MOD]: the entry-point lists a build converged on (misses.txt, the
# addresses runs found no function at; inside.txt, the addresses in the middle of functions the
# helper sends the game to) kept in the repository, under entries/<name>/, so a fresh clone lifts
# the same program without the discovery runs. The name is the build's (ds1, ds2, ct), and for the
# mod's builds ds1o-<the first 8 hex digits of the md5 of the mod's DSCLOG.EXE> and ds2o-<DSCLOG2.EXE's>: the lists depend on
# the helper's release. `seed` copies the lists into the build folder (merged with what is there);
# `save` copies the build folder's lists back, after a convergence (tools/converge.sh), and for the
# mod's builds writes carry.txt beside them (tools/entries_carry.py).
set -e
cd "$(dirname "$0")/.."
cmd=$1; B=${2:-build/ds1}; MOD=$3
name=$(basename "$B")
if [ "$name" = ds1o ] || [ "$name" = ds2o ]; then
  [ -n "$MOD" ] || MOD=../daaki85/darksun-obsidian-edition/obsidian-edition
  helper=DSCLOG.EXE; [ "$name" = ds2o ] && helper=DSCLOG2.EXE
  # (without it md5sum's failure was lost in the pipe, and the lists' name came out as "ds1o-")
  [ -f "$MOD/dos/$helper" ] || { echo "entries.sh: no $MOD/dos/$helper: give the mod's obsidian-edition folder, prepared (tools/build_mod.sh)" >&2; exit 1; }
  key=$(md5sum "$MOD/dos/$helper" | cut -c1-8)
  name="$name-$key"
fi
E=entries/$name
case "$cmd" in
  seed)
    [ -d "$E" ] || { echo "no saved entries for $name ($E): the build converges from scratch"; exit 0; }
    mkdir -p "$B"
    for f in misses.txt inside.txt; do
      [ -f "$E/$f" ] || continue
      cat "$E/$f" "$B/$f" 2>/dev/null | awk 'NF && !seen[$1]++' > "$B/$f.new" && mv "$B/$f.new" "$B/$f"
    done
    echo "seeded $B from $E"
    ;;
  save)
    mkdir -p "$E"
    for f in misses.txt inside.txt; do [ -f "$B/$f" ] && cp "$B/$f" "$E/$f"; done
    # a mod build's lists also as carry.txt, by the helper's labels: what a release of the mod newer
    # than the program's carries over (tools/entries_carry.py; nasm and the helper's source needed)
    case "$name" in ds1o-*|ds2o-*) python3 tools/entries_carry.py save "$E" "$MOD/dos" --tsr-load \
      "$(python3 -c "import json,sys; print('%X' % json.load(open(sys.argv[1]))['tsr']['load'])" "$B/layout.json")";; esac
    echo "saved $B's lists to $E (commit them)"
    ;;
  *) echo "usage: tools/entries.sh seed|save BUILD [MOD]"; exit 1;;
esac
