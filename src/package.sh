#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.6.4.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit064/orbit Orbit064/app.json Orbit064/icon.png Orbit064/libdisc_hw.so.1 Orbit064/wifi.sh Orbit064/FTL.TXT Orbit064/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit064/orbit
