#!/bin/sh
# Run on the DISC only through the firmware app handover.
set -eu
cd /tmp/sdcard/apps/Orbit0710-check
ulimit -c 0
exec >/tmp/orbit0710-test.log 2>&1
cat /proc/asound/card0/pcm3p/sub0/status
grep -q "^closed" /proc/asound/card0/pcm3p/sub0/status || { echo "rc=4"; exit 4; }
rc=0
./orbit --test || rc=$?
echo "rc=$rc"
cat /proc/asound/card0/pcm3p/sub0/status
exit "$rc"
