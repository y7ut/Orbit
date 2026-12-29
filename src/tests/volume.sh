#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
cat <<'C'
#include <assert.h>
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <unistd.h>
#define SYSCONFIG_DB "fixture.db"
static atomic_int volume;
static int now, silent;
C
sed -n '/^static int clamp(/p' ui.c
cat <<'C'
#include "system_volume.inc"
#define sql(s) assert(system("sqlite3 fixture.db '" s "'")==0)
static void check(int v,int m,int mute){
 FILE *f=popen("sqlite3 fixture.db 'SELECT * FROM SYSCONFIG'","r");
 int a,b,c,d;
 assert(f && fscanf(f,"%d|%d|%d|%d",&a,&b,&c,&d)==4);
 assert(!pclose(f) && a==v && b==m && c==mute && d==7);
}
int main(void){
 system_volume(); adjust_volume(1); save_volume(1);
 assert(!volume && access("fixture.db",F_OK));
 sql("CREATE TABLE SYSCONFIG(VOLUME,MAX_VOL,MUTE,OTHER); INSERT INTO SYSCONFIG VALUES(1,3,0,7)");
 system_volume(); assert(volume==1 && max_volume==3);
 adjust_volume(1); now=300; adjust_volume(1); adjust_volume(1);
 now=500; save_volume(0); check(1,3,0);
 now=701; save_volume(0); check(3,3,0);
 system_volume(); assert(volume==3);
 for(int i=0;i<5;i++)adjust_volume(-1);
 save_volume(1); check(0,3,0);
 sql("UPDATE SYSCONFIG SET VOLUME=8,MUTE=1");
 system_volume(); adjust_volume(1); save_volume(1);
 assert(volume==0); check(8,3,1);
 sql("UPDATE SYSCONFIG SET MUTE=0");
 system_volume(); assert(volume==3); save_volume(1); check(8,3,0);
 adjust_volume(-1); sql("UPDATE SYSCONFIG SET MUTE=1");
 now+=500; save_volume(0); check(8,3,1);
 sql("UPDATE SYSCONFIG SET MUTE=0"); save_volume(1); check(2,3,0);
 adjust_volume(1); sql("UPDATE SYSCONFIG SET MAX_VOL=1");
 save_volume(1); check(2,1,0);
 silent=1; system_volume(); adjust_volume(1); save_volume(1); check(2,1,0);
 silent=0; sql("UPDATE SYSCONFIG SET MAX_VOL=121");
 system_volume(); adjust_volume(1); assert(!volume); save_volume(1); check(2,121,0);
 puts("PASS system volume startup, debounce, exit, bounds, mute, conflicts and test isolation");
}
C
} >"$tmp/test.c"
cc -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -I. "$tmp/test.c" -o "$tmp/test"
cd "$tmp"
./test
