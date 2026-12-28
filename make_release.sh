#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# A release: build the external, run the decoder tests, zip the Max package (only what Max needs:
# docs, externals, help, LICENSE, package-info.json, README.md) into build/fm1screen-X.Y.Z.zip with SHA256SUMS.
#   ./make_release.sh 0.1.0
set -e
cd "$(dirname "$0")"
V=${1:?usage: make_release.sh X.Y.Z}
grep -q "\"version\" : \"$V\"" package-info.json || { echo "package-info.json is not at version $V"; exit 1; }
ls externals/*.mxe64 >/dev/null 2>&1 || { echo "no Windows external in externals/: download the windows run's artifact first (README, Release)"; exit 1; }
cmake -B build -S . >/dev/null
cmake --build build --config Release >/dev/null
sh tests/run_tests.sh | tail -1
OUT=build/release
rm -rf "$OUT" && mkdir -p "$OUT/fm1screen"
cp -R docs help LICENSE package-info.json README.md "$OUT/fm1screen/"
mkdir "$OUT/fm1screen/externals"
cp -R externals/*.mxo "$OUT/fm1screen/externals/"
cp externals/*.mxe64 "$OUT/fm1screen/externals/"
find "$OUT" -name .DS_Store -delete
(cd "$OUT" && ditto -c -k --norsrc --noextattr --keepParent fm1screen "fm1screen-$V.zip" && shasum -a 256 "fm1screen-$V.zip" > SHA256SUMS)
echo "$OUT/fm1screen-$V.zip"
