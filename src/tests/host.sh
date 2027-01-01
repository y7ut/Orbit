#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp local.c "$tmp/local.c"
cp icon.png "$tmp/cover.PnG"
sed -n '/^static inline Color blend/,/^}/p' draw.c >"$tmp/blend.inc"
sed 's@/usr/data/fiio/db/song.db@fixture.db@g' stock.inc >"$tmp/stock.inc"
sed "s@sandbox/card@$tmp/sandbox/card@g" tests/host.c >"$tmp/host.c"
cd "$tmp"
mkdir -p sandbox/card/music
sqlite3 fixture.db "CREATE TABLE records(TRACK,DISC,PATH,IS_CUE); INSERT INTO records VALUES (2,1,'$tmp/sandbox/card/music/two.flac',0),(3,1,'$tmp/sandbox/card/music/stale.flac',0); CREATE VIEW SONG AS SELECT *, 'Album Guest' AS ALBUM_ARTIST FROM records;"
clang -O1 -fsanitize=address,undefined -I"$root" -I"$root/build" -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" host.c -o check
./check
clang -O1 -fsanitize=address,undefined -I"$root" "$root/tests/quality.c" -o quality
./quality
