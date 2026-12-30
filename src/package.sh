#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.5.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit075/orbit Orbit075/app.json Orbit075/icon.png Orbit075/libdisc_hw.so.1 Orbit075/wifi.sh Orbit075/FTL.TXT Orbit075/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit075/orbit
