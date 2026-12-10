#!/bin/sh
# Apply this project's changes to the pcrecomp submodule (patches/pcrecomp),
# after `git submodule update`. Each is also a candidate for upstream.
# A patch already in place is left as it is; one that neither applies nor is
# already in place (the checkout has other changes there) is an error: the
# script names it and exits 1, after trying the rest.
cd "$(dirname "$0")/../third_party/pcrecomp" || exit 1
# (an empty folder, the submodule not checked out: git would find this repository instead and
# skip every path of the patch outside it, reporting success)
if [ "$(git rev-parse --show-toplevel 2>/dev/null)" != "$(pwd -P)" ]; then
    echo "apply_patches: third_party/pcrecomp is not checked out: run git submodule update --init --recursive first" >&2
    exit 1
fi
status=0
for p in ../../patches/pcrecomp/*.patch; do
    name=$(basename "$p")
    if git apply --check "$p" 2>/dev/null; then
        git apply "$p" && echo "applied $name" || { echo "apply_patches: $name failed to apply" >&2; status=1; }
    elif git apply --reverse --check "$p" 2>/dev/null; then
        echo "already applied: $name"
    else
        echo "apply_patches: $name conflicts with the pcrecomp checkout (neither applies nor is in place):" >&2
        git apply --check "$p" >&2 || true
        status=1
    fi
done
exit $status
