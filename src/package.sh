#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.2.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit072/orbit Orbit072/app.json Orbit072/icon.png Orbit072/libdisc_hw.so.1 Orbit072/wifi.sh Orbit072/FTL.TXT Orbit072/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit072/orbit
