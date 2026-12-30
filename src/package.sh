#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.6.5.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit065/orbit Orbit065/app.json Orbit065/icon.png Orbit065/libdisc_hw.so.1 Orbit065/wifi.sh Orbit065/FTL.TXT Orbit065/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit065/orbit
