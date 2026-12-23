#!/bin/sh
# fetch_mod.sh OUT: the Obsidian Edition mod as its own release has it (without DOSBox-X, which this
# program stands in for), at the commit packaging/obsidian-edition.txt names, into OUT/obsidian-edition.
# It is a separate program under its own licence (GPL 3, its LICENSE): it stays in a folder of its own,
# whole and unchanged, and its files are its source. SOURCE.txt there says where it came from, and
# FILES.txt lists its files: what the Loader writes there later is the player's (tools/start_mod.py).
# MOD_REPO=<a local clone> takes the commit from there.
set -eu
cd "$(dirname "$0")/.."
OUT=${1:?release directory}
repo=${MOD_REPO:-$(sed -n 's/^repo=//p' packaging/obsidian-edition.txt)}
commit=$(sed -n 's/^commit=//p' packaging/obsidian-edition.txt)
echo "$commit" | grep -Eq '^[0-9a-f]{40}$' || { echo "fetch_mod.sh: packaging/obsidian-edition.txt names no commit" >&2; exit 1; }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
git init -q "$T/mod"
git -C "$T/mod" fetch -q --depth 1 "$repo" "$commit"
git -C "$T/mod" archive -o "$T/mod.tar" FETCH_HEAD:obsidian-edition -- . ':(exclude)docs/class-outfits'
rm -rf "$OUT/obsidian-edition" && mkdir -p "$OUT/obsidian-edition"
tar -xf "$T/mod.tar" -C "$OUT/obsidian-edition"
for f in LICENSE dsloader/__main__.py dos/DSCLOG.EXE dos/DSCLOG2.EXE; do
  [ -f "$OUT/obsidian-edition/$f" ] || { echo "fetch_mod.sh: the mod has no $f" >&2; exit 1; }
done
printf 'Dark Sun: Obsidian Edition, a separate program under the GNU General Public License, version 3\n(LICENSE). Dark Sun Recompiled, beside this folder, has its own licence (LICENSE.txt there).\nThis folder is its source. It came from\n%s\nat commit %s\n' \
  "$(sed -n 's/^repo=//p' packaging/obsidian-edition.txt)" "$commit" > "$OUT/obsidian-edition/SOURCE.txt"
(cd "$OUT/obsidian-edition" && find . -type f | sed 's,^\./,,' | LC_ALL=C sort) > "$T/files"
mv "$T/files" "$OUT/obsidian-edition/FILES.txt"
echo "the Obsidian Edition at $commit"
