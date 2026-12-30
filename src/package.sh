#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.3.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit073/orbit Orbit073/app.json Orbit073/icon.png Orbit073/libdisc_hw.so.1 Orbit073/wifi.sh Orbit073/FTL.TXT Orbit073/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit073/orbit
