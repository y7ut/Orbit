#!/bin/sh
set -eu
cd "${1:-$(dirname "$0")/..}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Compile the native wall input path without the Linux framebuffer or audio.
{
cat <<'C'
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>
static struct {int count;} lib;
static int elapsed;
static int lastTap;
static struct {int seconds;} mock_track = {200};
#define current() (&mock_track)
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
#define wall_count() lib.count
static void reset_text(void){}
static int held_row,sheet,choice_scroll,menu_scroll;
static void sheet_touch(int x,int y,int dx,int dy,int down){abort();}
static void settings(void){abort();}
static void setting_action(int x,int y){abort();}
C
sed -n '/^static enum Page/,/^static float position/p; /^static int wrap/p' ui.c
echo 'typedef struct {'
sed -n '/^  int down, x, y, last/,/^  if (d.seek) {$/p' ui.c | sed '$d;s/classic_touch(/touch(/;/playback.inc/d;/mixqueue.inc/d;/browse.inc/d;/mixscroll.inc/d;/^static void play_album(/,/^#include "roam.inc"/d'
cat <<'C'
  if (page == WALL && lib.count && d.moved)
    drag_wall(x, y, dx, dy, delta, down);
  if (!down) d.down=0;
}
C
sed -n '/^static void swipe/,/^}/p' regression.inc
cat <<'C'
static void settle(void){for(int i=0;i<40;i++) coast(32);}
int main(void){
 for(int n=1;n<=49;n=n==1?2:n==2?49:50){
  lib.count=n;
  for(int dir=-1;dir<=1;dir+=2)
   for(int i=0;i<100;i++){
    int target=wrap(wall+dir,n);
    swipe(180+80*dir,180,180-80*dir,180);
    settle();
    assert(!index_until && wall==target && position==target);
   }
 }
 swipe(346,180,160,180);settle();assert(!index_until && wall==1);
 touch(345,180,1);
 for(int i=1;i<=72;i++){
  now+=65;
  touch(180+roundf(165*cosf(i*M_PI/36)),180+roundf(165*sinf(i*M_PI/36)),1);
 }
 assert(index_until>now && fabsf(position-9)<.12f);
 touch(345,180,0);settle();
 fprintf(stderr,"PASS 600 swipes incl. both seams, radial swipe, 8 albums/turn\n");
 wall=position=0;
 swipe(270,180,80,180);coast(32);
 swipe(180,170,180,170);
 assert(!speed && !d.down && position==1 && !index_until);
 wall=position=48;
 swipe(270,180,80,180);coast(32);
 swipe(270,180,80,180);settle();
 fprintf(stderr,"48 -> 0 -> %d (expected 1)\n",wall);
 assert(wall==1 && !index_until);
 touch(180,180,1);now+=45;touch(171,180,1);assert(!d.moved);
 now+=45;touch(170,180,1);assert(d.moved && !index_until);
 touch(170,180,0);settle();
 swipe(180,180,131,180);settle();assert(wall==1 && !index_until);
 swipe(180,180,130,180);settle();assert(wall==2 && !index_until);
 page=COVER;queue=0;elapsed=60000;
 touch(310,180,1);now+=100;touch(312,193,1);
 now+=160;tick_hold();assert(d.seek==1);
 touch(180,320,1);assert(d.seek==2&&d.target>105000&&d.target<110000);
 touch(180,320,0);
 touch(180,20,1);now+=300;tick_hold();touch(340,180,1);
 assert(d.seek==2&&abs(d.target-110000)<2);
 touch(340,180,0);
 controls=1;touch(340,180,1);now+=40;touch(339,154,1);
 assert(d.seek==2&&d.target<60000);touch(339,154,0);
 touch(340,180,1);touch(260,180,1);now+=400;tick_hold();assert(!d.seek);touch(260,180,0);
 touch(180,12,1);touch(180,64,1);assert(pull==2&&!d.seek);touch(180,64,0);
 touch(180,180,1);now+=500;tick_hold();assert(!d.seek);touch(180,180,0);
 puts("PASS 13px jitter, hold quarter-turn, direct reverse, radial swipe, settings and center exclusion");
 return 0;
}
C
} > "$tmp/test.c"
clang -O1 -fsanitize=address,undefined -I. "$tmp/test.c" -o "$tmp/check"
"$tmp/check"
