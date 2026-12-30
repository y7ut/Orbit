#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.4.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit074/orbit Orbit074/app.json Orbit074/icon.png Orbit074/libdisc_hw.so.1 Orbit074/wifi.sh Orbit074/FTL.TXT Orbit074/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit074/orbit
