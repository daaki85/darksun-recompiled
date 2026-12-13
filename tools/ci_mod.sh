#!/bin/sh
# ci_mod.sh OUT_DIR: the Obsidian Edition mod (its public repository) in OUT_DIR, at its newest
# commit whose two helpers (dos/DSCLOG.EXE, dos/DSCLOG2.EXE) both have entry lists saved in
# entries/ (ds1o-<md5>, ds2o-<md5>: tools/entries.sh save): the branch's tip itself when its
# helpers have lists (a tip that changed only the Loader, its data or its pages), else the newest
# commit that changed a helper and has them. The suite's mod cases are checked
# against the helpers this repository has converged for; a newer helper is played on carried lists
# (entries_carry.py), which the suite does not judge. Prints the commit it chose.
set -e
cd "$(dirname "$0")/.."
OUT=${1:?usage: ci_mod.sh OUT_DIR}
BRANCH=obsidian-edition
if [ -d "$OUT/.git" ]; then
  # (a clone a run before left: its repository's newer commits first; one with no origin is taken as it is)
  if git -C "$OUT" remote get-url origin >/dev/null 2>&1; then git -C "$OUT" fetch -q origin; fi
else
  git clone -q --filter=blob:none -b "$BRANCH" https://github.com/daaki85/darksun-obsidian-edition "$OUT" \
    || git clone -q --filter=blob:none https://github.com/daaki85/darksun-obsidian-edition "$OUT"
fi
md5() { git -C "$OUT" show "$1:obsidian-edition/dos/$2" 2>/dev/null | md5sum | cut -c1-8; }
# A stacked entry-list PR can name its unreleased mod companion. Check that
# exact tree, including its playtest kit, with the same two list checks below.
if [ -n "${CI_MOD_COMMIT:-}" ]; then
  git -C "$OUT" fetch -q origin "$CI_MOD_COMMIT"
  candidates=$(git -C "$OUT" rev-parse FETCH_HEAD)
else
  # (the branch's tip first, not HEAD: a checkout left detached at an older commit by a run before)
  # (origin's branch before the local one, which a fetch does not move)
  tip=$(git -C "$OUT" rev-parse --verify -q "refs/remotes/origin/$BRANCH" || git -C "$OUT" rev-parse --verify -q "refs/heads/$BRANCH" || git -C "$OUT" rev-parse "origin/HEAD" 2>/dev/null || git -C "$OUT" rev-parse HEAD)
  tip=$(git -C "$OUT" rev-parse --short "$tip")
  candidates="$tip $(git -C "$OUT" log --format=%h -300 "$tip" -- obsidian-edition/dos/DSCLOG.EXE obsidian-edition/dos/DSCLOG2.EXE)"
fi
newest=
for c in $candidates; do
  [ -n "$newest" ] || newest=$c
  if [ -d "entries/ds1o-$(md5 "$c" DSCLOG.EXE)" ] && [ -d "entries/ds2o-$(md5 "$c" DSCLOG2.EXE)" ]; then
    git -C "$OUT" checkout -q --detach "$c"
    [ "$c" = "$newest" ] || echo "::warning::the mod's newest helpers ($newest: DSCLOG $(md5 "$newest" DSCLOG.EXE), DSCLOG2 $(md5 "$newest" DSCLOG2.EXE)) have no saved entry lists here: converge them (tools/converge_mod.sh) and save (tools/entries.sh save). The suite checks the mod at $c."
    echo "the mod at $c ($(git -C "$OUT" log -1 --format='%cs %s' "$c" | cut -c1-80)): both helpers' lists saved"
    exit 0
  fi
done
[ -z "${CI_MOD_COMMIT:-}" ] || { echo "companion $CI_MOD_COMMIT needs saved lists for both helpers"; exit 1; }
echo "no mod commit in the last 300 helper changes has both helpers' lists saved in entries/"; exit 1
