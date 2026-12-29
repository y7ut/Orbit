#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/audit
cp *.inc *.h *.c build/audit/
cp tests/fill.inc build/audit/
echo '#include "fill.inc"' >>build/audit/draw.c
sed -i '' 's/rc = sync_music(.*);/{extern int fill_missing(void);rc=fill_missing();}/' build/audit/main.c
grep -q 'rc=fill_missing();' build/audit/main.c
sed 's@\*\.c @build/audit/*.c @;s/build\/orbit.new/build\/fill/g;/^mv build/d;/^file build/d' build.sh >build-fill.tmp
trap 'unlink build-fill.tmp' EXIT
sh build-fill.tmp
