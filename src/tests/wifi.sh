#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
cat <<'C'
#include <assert.h>
#include <stdio.h>
#include <sys/wait.h>
enum { M_IDLE, M_OFFLINE, M_CONNECTING, M_LOADING, SETTINGS, CACHE };
static int check_at, now, connection, page, dirty, wifi_error, disconnecting,
    network, match_test_offline, match_state, queries, starts, connected, song;
static int online(void) {return connected;}
static void wifi_toggle(void) {assert(!network);network=123;starts++;}
static void match_cancel(void) {match_state=M_IDLE;}
static int current(void) {return song;}
static void match_start(int s) {
  if(!online()){match_state=M_OFFLINE;return;}
  queries++; assert(s==song); match_state=M_LOADING;
}
#define waitpid(pid,s,opt) 0
C
sed -n '/^static void request_match(void) {/,/^static void settings(void) {/p' settings.inc | sed '$d'
cat <<'C'
int main(void){
 request_match();
 assert(match_state==M_OFFLINE && !starts);
 request_match();
 check_wifi();
 assert(match_state==M_CONNECTING && starts==1 && !queries);
 match_cancel();
 connected=1;now=500;check_wifi();
 assert(!queries && network);
 song=1;request_match();
 assert(queries==1 && starts==1);
 match_cancel();
 song=2;request_match();
 assert(queries==2 && starts==1);
 connected=0;match_cancel();request_match();
 assert(match_state==M_CONNECTING);
 connected=1;now+=500;check_wifi();
 assert(queries==3 && starts==1);
 puts("PASS manual connect, cancel, reuse across songs and pending reconnect");
}
C
} >"$tmp/wifi.c"
clang -O1 -fsanitize=address,undefined "$tmp/wifi.c" -o "$tmp/check"
"$tmp/check"
