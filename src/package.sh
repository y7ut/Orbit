#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.7.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit077/orbit Orbit077/app.json Orbit077/icon.png Orbit077/libdisc_hw.so.1 Orbit077/wifi.sh Orbit077/FTL.TXT Orbit077/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit077/orbit
