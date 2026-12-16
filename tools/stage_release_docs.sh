#!/bin/sh
# The player's documents of a release: README.md, PLAYING.md and LICENSE.txt at the release's top
# folder, as tools/stage_release_builder.sh lays it out for both downloads. Run from the repo root.
# The release flattens docs/PLAYING.md beside README.md and renames LICENSE, so README's links to
# those two are rewritten to the shipped names; every other link in both documents is a full
# GitHub address, which works in the checkout and in the download alike (tools/check_doc_links.py
# checks it).
set -eu
OUT=${1:?release directory}
sed -e 's#](docs/PLAYING\.md#](PLAYING.md#g' -e 's#](LICENSE)#](LICENSE.txt)#g' README.md > "$OUT/README.md"
cp docs/PLAYING.md "$OUT/PLAYING.md"
cp LICENSE "$OUT/LICENSE.txt"
