#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.9.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit079/orbit Orbit079/app.json Orbit079/icon.png Orbit079/libdisc_hw.so.1 Orbit079/wifi.sh Orbit079/FTL.TXT Orbit079/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit079/orbit
