#!/bin/sh
# Build the Linux download on x86-64 with the oldest supported release ABI.
set -eu
cd "$(dirname "$0")/.."
[ "$(uname -sm)" = 'Linux x86_64' ]
sh tools/apply_patches.sh
cmake -S . -B build/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DGAME_BUILDS=none -DCMAKE_SKIP_RPATH=ON
cmake --build build/linux-release
mkdir -p build/release
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
name=darksun-recompiled
out=$stage/$name
mkdir "$out"
cp build/linux-release/dsun "$out/"
sh tools/stage_release_builder.sh "$out"
archive=$name-linux-x64.tar.gz
tar -czf "$stage/$archive" -C "$stage" "$name"
python3 tools/check_release.py "$stage/$archive"
mv "$stage/$archive" "build/release/$archive"
