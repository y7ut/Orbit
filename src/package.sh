#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.8.0.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit080/orbit Orbit080/app.json Orbit080/icon.png Orbit080/libdisc_hw.so.1 Orbit080/wifi.sh Orbit080/FTL.TXT Orbit080/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit080/orbit
