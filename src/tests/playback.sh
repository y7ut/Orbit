#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
cat <<'C'
#include "orbit.h"
#include <assert.h>
#include <time.h>
Library lib;
int silent,wall,index_until,queue,song,order,page,off,pull,dirty,now,opening,ink;
float position,speed;
enum {MENU,COVER,LIST,WALL};
static int scroll,view;
C
sed -n '/^static int clamp(/,/^typedef struct {/{ /^typedef struct {/!p; }' ui.c
cat <<'C'
typedef struct {int down,x,y,start,when,moved,last,oldscroll;float velocity;} Touch;
static Touch d;
static int nearest(float f){return (int)floorf(f+.5f);}
#define background(...)
#define shade_wall(...)
#define pill(...)
#define chevron(...)
#define cover(...)
#define reset_text(...)
#define prime_square(...) ((void)0)
#define mosaic(...) 0
#define play_album(...)
#define list(...)
#define warm_squares() ((void)0)
#include "roam.inc"
static void begin(int a,int i,int reset){
 assert(a>=0 && a<lib.count && i>=0 && i<length(a));
 queue=a;song=i;if(reset)reset_shuffle();
}
#include "playback.inc"
#define prime_custom(c) 0
C
sed -n '1,/^static void mix_list(/{ /^static void mix_list(/!p; }; /^static void edit_mix(int id, int remove_row);/,/^static void row_hold(/{ /^static void row_hold(/!p; }' mixqueue.inc
cat <<'C'
#include "browse.inc"
#include "mixscroll.inc"
#include "tests/queue.inc"
typedef uint32_t Color;
static Color screen[SIZE*SIZE],out[SIZE][SIZE+2];
static int tx,ty;
static void touch(int x,int y,int down){tx=x;ty=y;}
#include "panel.inc"
int main(void){
 Album a[]={{0,2},{2,1},{3,2}};
 Track tracks[5]={0};
 char credits[3][128]={"Artist A","Artist B","Artist A"};
 lib=(Library){3,5,a,tracks,credits};
 for(int i=0;i<5;i++){
   snprintf(tracks[i].id,768,"/music/%d/%d.flac",i/2,i);
   strcpy(tracks[i].album,"same");
 }
 strcpy(tracks[3].id,"/music/2/3.flac");
 assert(reserve_artists(3)&&reserve_grid(3)&&reserve_shuffle(5));
 group_artists();shuffle_grid(21);page=COVER;
 queue=-1;
 for(int k=0;k<4;k++){
   field.enabled=k==3;
   if(k==3)focus_album(2);else browse(k, k==1?1:2);
   int want=wall_album(wall);
   assert(save_browse());
   browse(ALL_ALBUMS,0);field.enabled=0;
   restore_session();
   assert(shelf==(k==3?ALL_ALBUMS:k)&&wall_album(wall)==want&&queue==-1);
   if(k==3)assert(roaming()&&grid_at(180,180,1)==2);
 }
 field.enabled=0;
 puts("PASS classic, artists, discography, roam cold restore");
 browse(DISCOGRAPHY,0);artist_queue=1;
 begin(0,1,1);assert(advance(1,1)&&queue==2&&!song&&wall==1);
 assert(advance(-1,0)&&queue==0&&song==1&&wall==0);
 browse(DISCOGRAPHY,1);
 assert(advance(1,1)&&queue==2&&!song&&person==owner[1]);
 assert(advance(1,1)&&song==1);
 assert(!advance(1,1)&&queue==2&&song==1);
 assert(advance(1,0)&&queue==0&&!song);
 begin(1,0,1);assert(!advance(1,1)&&queue==1&&!song);
 order=1;assert(advance(1,1)&&queue==1&&!song);
 order=0;artist_queue=0;browse(ALL_ALBUMS,0);
 puts("PASS artist nonadjacent albums, reverse, browsing, single and multi-album stop");
 begin(0,0,1);advance(1,1);assert(!queue&&song==1);
 advance(1,1);assert(queue==1&&!song&&wall==1);
 advance(1,1);assert(queue==2&&!song);
 advance(1,0);advance(1,1);assert(!queue&&!song);
 advance(-1,0);assert(queue==2&&song==1);
 order=1;advance(1,1);assert(queue==2&&!song);
 order=2;advance(1,1);assert(queue==2&&!song);
 order=3;reset_shuffle();advance(1,1);assert(queue==2&&song==1);
 remember_album();
 Album b=a[0];a[0]=a[2];a[2]=b;
 strcpy(tracks[3].id,"/music/2/new.flac");
 queue=-1;
 for(int mode=0;mode<4;mode++){
   order=mode;save_playback();order=-1;remembered=(AlbumKey){0};
   field.enabled=mode%2;shuffle_grid(5+mode);wall=2;
   load_playback();assert(order==mode);
   lib.count=0;restore_album();assert(pending_focus);
   lib.count=3;restore_album();
   assert(!wall&&!position&&queue==-1&&!pending_focus);
   if(field.enabled)assert(grid_at(180,180,0)==0);
 }
 load_playback();strcpy(tracks[3].album,"removed");wall=2;restore_album();assert(wall==2);
 FILE *f=fopen("playback.v1","wb");fputs("1 9\n",f);fclose(f);
 order=0;load_playback();assert(!order);
 puts("PASS sequential boundaries, reverse, repeat, shuffle, four saved modes, reordered albums, missing album, cold sync, both views");
 for(int i=0;i<SIZE*SIZE;i++)screen[i]=i;
 for(turns=0;turns<4;turns++){
   panel_frame((unsigned char*)out,sizeof out[0]);
   for(int y=0;y<SIZE;y++)for(int x=0;x<SIZE;x++){
     panel_touch(x,y,1);
     int u=359-x,v=359-y;
     for(int k=0;k<turns;k++){int t=u;u=359-v;v=t;}
     assert(tx==u&&ty==v&&out[y][x]==screen[v*SIZE+u]);
   }
 }
 puts("Expected missing SYSCONFIG error for fallback test"); fflush(stdout);
 assert(!system_turns());
 assert(!system("sqlite3 fixture.db 'CREATE TABLE SYSCONFIG(SCREEN_ROT);INSERT INTO SYSCONFIG VALUES(1)'"));
 assert(system_turns()==1);
 assert(parse_turns("1")==1&&parse_turns("2")==2&&parse_turns("3")==3&&!parse_turns("45"));
 queue_tests();
 puts("PASS display and touch, 518400 pixels, padded stride, SQLite fixture and fallback");
}
C
} > "$tmp/test.c"
sed 's@/usr/data/fiio/db/sysconfig.db@fixture.db@g' panel.inc > "$tmp/panel.inc"
clang -fsanitize=address,undefined -I. -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" "$tmp/test.c" playlists.c -o "$tmp/test"
(cd "$tmp" && sqlite3 fixture.db "CREATE TABLE other(x)" && ./test)
