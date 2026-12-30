#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.1.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit071/orbit Orbit071/app.json Orbit071/icon.png Orbit071/libdisc_hw.so.1 Orbit071/wifi.sh Orbit071/FTL.TXT Orbit071/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit071/orbit
