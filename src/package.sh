#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.8.1.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit081/orbit Orbit081/app.json Orbit081/icon.png Orbit081/libdisc_hw.so.1 Orbit081/wifi.sh Orbit081/FTL.TXT Orbit081/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit081/orbit
