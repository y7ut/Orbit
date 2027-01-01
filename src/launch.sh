#!/bin/sh
# Run on DISC after pausing the stock player.
set -eu
cd /run/fiio-apps
test ! -e launch && test ! -e orbit-new || exit 2
if pidof orbit >/dev/null; then exit 3; fi
grep -q '^closed' /proc/asound/card0/pcm3p/sub0/status || { echo 'PCM busy'; exit 4; }
entry=/tmp/sdcard/apps/Orbit0710-check/orbit
case "${1:-}" in
    --test) entry=/tmp/sdcard/apps/Orbit0710-check/test.sh ;;
    "") ;;
    *) exit 5 ;;
esac
test -x "$entry"
printf '%s\n' "$entry" self y y >orbit-new
mv orbit-new launch
