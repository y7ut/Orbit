#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.7.10.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit0710/orbit Orbit0710/app.json Orbit0710/icon.png Orbit0710/libdisc_hw.so.1 Orbit0710/wifi.sh Orbit0710/FTL.TXT Orbit0710/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit0710/orbit
