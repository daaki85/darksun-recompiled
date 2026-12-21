#!/bin/sh
# Run as an ordinary user in an empty, writable directory. Takes the release tarball or AppImage.
set -eu
case "${1:?Linux release tarball or AppImage}" in
  *.AppImage)
    cp "$1" ./darksun-recompiled.AppImage && chmod +x ./darksun-recompiled.AppImage
    ./darksun-recompiled.AppImage --appimage-extract >/dev/null
    program=./squashfs-root/dsun;;
  *)
    tar -xzf "$1"
    program=./darksun-recompiled/dsun;;
esac
if "$program" --headless 2>startup.log; then exit 1; fi
grep -F 'No game found' startup.log
