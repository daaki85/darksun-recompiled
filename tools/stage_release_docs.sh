#!/bin/sh
# The player's documents of a release: README.md, PLAYING.md, START-HERE.txt and LICENSE.txt at the release's top
# folder, as tools/stage_release_builder.sh lays it out for both downloads. Run from the repo root.
# The release flattens docs/PLAYING.md beside README.md and renames LICENSE, so README's links to
# those two are rewritten to the shipped names; every other link in both documents is a full
# GitHub address, which works in the checkout and in the download alike (tools/check_doc_links.py
# checks it).
# DOCS_TAG (the build workflow sets it for a release) names the release's tag: the addresses of main's pages and
# pictures become the tag's, so that an old download goes on showing its own version's.
set -eu
OUT=${1:?release directory}
sed -e 's#](docs/PLAYING\.md#](PLAYING.md#g' -e 's#](LICENSE)#](LICENSE.txt)#g' README.md > "$OUT/README.md"
cp docs/PLAYING.md "$OUT/PLAYING.md"
cp docs/START-HERE.txt "$OUT/START-HERE.txt"   # (the first steps on one page, which opens anywhere)
if [ -n "${DOCS_TAG:-}" ]; then
  case $DOCS_TAG in *[!A-Za-z0-9.-]*) echo "stage_release_docs.sh: DOCS_TAG is no tag of a release: $DOCS_TAG" >&2; exit 1;; esac
  HERE='daaki85/darksun-recompiled'
  for f in README.md PLAYING.md; do
    sed -e "s#github\.com/$HERE/\(blob\|tree\)/main/#github.com/$HERE/\1/$DOCS_TAG/#g" \
        -e "s#raw\.githubusercontent\.com/$HERE/main/#raw.githubusercontent.com/$HERE/$DOCS_TAG/#g" "$OUT/$f" > "$OUT/$f.new"
    mv "$OUT/$f.new" "$OUT/$f"
  done
fi
cp LICENSE "$OUT/LICENSE.txt"
