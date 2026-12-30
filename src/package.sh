#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.0.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit070/orbit Orbit070/app.json Orbit070/icon.png Orbit070/libdisc_hw.so.1 Orbit070/wifi.sh Orbit070/FTL.TXT Orbit070/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit070/orbit
