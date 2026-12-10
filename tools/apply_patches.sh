#!/bin/sh
# Apply this project's changes to the pcrecomp submodule (patches/pcrecomp),
# after `git submodule update`. Each is also a candidate for upstream.
# A patch already in place is left as it is; one that neither applies nor is
# already in place (the checkout has other changes there) is an error: the
# script names it and exits 1, after trying the rest.
cd "$(dirname "$0")/../third_party/pcrecomp" || exit 1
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
