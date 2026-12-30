#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.6.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit076/orbit Orbit076/app.json Orbit076/icon.png Orbit076/libdisc_hw.so.1 Orbit076/wifi.sh Orbit076/FTL.TXT Orbit076/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit076/orbit
