#!/bin/sh
# Run as an ordinary user in an empty, writable directory.
set -eu
tar -xzf "${1:?Linux release tarball}"
if ./darksun-recompiled/dsun --headless 2>startup.log; then exit 1; fi
grep -F 'No game found.' startup.log
