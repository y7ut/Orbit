#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.8.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit078/orbit Orbit078/app.json Orbit078/icon.png Orbit078/libdisc_hw.so.1 Orbit078/wifi.sh Orbit078/FTL.TXT Orbit078/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit078/orbit
