#!/bin/sh
set -eu
cd "$(dirname "$0")/build"
dest=../../releases/Orbit-beta0.6.3.zip
test ! -e "$dest" || { echo "Release already exists" >&2; exit 1; }
sh ../tests/icon.sh
mkdir -p ../../releases
COPYFILE_DISABLE=1 zip -X "$dest" Orbit063/orbit Orbit063/app.json Orbit063/icon.png Orbit063/libdisc_hw.so.1 Orbit063/wifi.sh Orbit063/FTL.TXT Orbit063/NOTICE.txt
unzip -t "$dest"
shasum -a 256 "$dest" Orbit063/orbit
