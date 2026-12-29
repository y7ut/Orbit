#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
cat <<'C'
#include <assert.h>
#include <stdio.h>
#include "orbit.h"
atomic_int status;
static int queue=2,song=4,page,controls,opening,lastTap,starts;
enum {COVER=8};
static void begin(int a,int i,int reset) {assert(reset);starts++;}
C
sed -n '/^static void select_track(/,/^}/p' ui.c
cat <<'C'
int main(void){
 for(status=OPENING;status<=PAUSED;status++){
   page=0; controls=opening=lastTap=1;
   select_track(2,4);
   assert(!starts && page==COVER && controls && !opening && !lastTap);
 }
 status=PLAYING;
 select_track(3,4);
 select_track(2,3);
 assert(starts==2);
 status=ENDED;select_track(2,4);
 status=BUSY;select_track(2,4);
 status=ERROR_AUDIO;select_track(2,4);
 status=STOPPED;select_track(2,4);
 assert(starts==6);
 puts("PASS current track, paused, opening, other album, other song, restart and retry");
}
C
} > "$tmp/test.c"
clang -I. -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
