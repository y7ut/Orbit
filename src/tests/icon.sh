#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cc -O2 -Ibuild tests/icon.c -o build/check-icon
build/check-icon icon.png
cmp icon.png build/Orbit077/icon.png
