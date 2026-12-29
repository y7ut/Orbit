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
#include "volume.h"
Library lib;
static int wall,index_until;
static float position;
static int wrap(int x,int n){return (x%n+n)%n;}
static Track *track(int a,int j){return lib.tracks+lib.albums[a].first+j;}
static int length(int a){return lib.albums[a].count;}
#include "artists.inc"
static void pcm(int32_t *buf,int n,int v,int silent,int rate,int *state){
  int32_t peak=0;
  int fade=*state;
C
sed -n '/^    for (int i = 0; i < n \/ 4; i++) {$/,/^    }$/p' audio.c
cat <<'C'
  *state=fade;
}
int main(void){
 assert(dac_code(0)==255 && dac_code(1)==234 && dac_code(38)==96 && dac_code(83)==49);
 for(int v=1;v<=120;v++) assert(dac_code(v)<dac_code(v-1) && dac_code(v)>=0);
 int rate=44100,state=0;
 for(int j=0;j<=rate/4;j++){
   int32_t s[]={INT32_MAX,INT32_MAX};
   pcm(s,sizeof s,38,0,rate,&state);
   assert(s[0]==s[1] && s[0]==(int64_t)INT32_MAX*j/(rate/4));
 }
 int32_t full[]={INT32_MIN,INT32_MAX};
 pcm(full,sizeof full,38,0,rate,&state);
 assert(full[0]==INT32_MIN && full[1]==INT32_MAX);
 pcm(full,sizeof full,38,1,rate,&state);
 assert(!full[0] && !full[1]);
 full[0]=full[1]=INT32_MAX;
 pcm(full,sizeof full,0,0,rate,&state);
 assert(!full[0] && !full[1]);
 puts("PASS 120 DAC steps, 38/83, stereo ramp, PCM unity, mute and zero");
 assert(reserve_artists(6));
 lib.albums=calloc(6,sizeof *lib.albums);
 lib.tracks=calloc(18,sizeof *lib.tracks);
 lib.credit=calloc(6,sizeof *lib.credit);
 for(int a=0;a<6;a++){
   lib.albums[a].first=a*3;lib.albums[a].count=3;
   for(int i=0;i<3;i++) strcpy(track(a,i)->artist,i==0?"Guest":"Name feat. Other");
 }
 lib.count=6;
 strcpy(lib.credit[0],"The Strokes");
 strcpy(lib.credit[3],"Strokes");
 strcpy(lib.credit[5],"NAME");
 strcpy(track(4,1)->artist,"Other");
 group_artists();
 assert(person_count==3 && owner[0]==owner[3] && owner[1]==owner[5]);
 assert(!strcmp(people[owner[4]].name,"群星"));
 browse(ARTISTS,3);assert(wall_count()==3 && wall_album(wall)==0);
 browse(DISCOGRAPHY,3);assert(wall_count()==2 && wall_album(-1)==3 && wall_album(2)==0);
 browse(ALL_ALBUMS,3);assert(wall_album(wall)==3);
 lib.count=0;group_artists();assert(!wall_count() && wall_album(0)==-1);
 puts("PASS artist credits, alias, guest, compilation, filtered wrapping, empty");
 free_library(&lib);assert(reserve_artists(1200));
 lib.count=1200;lib.credit=calloc(1200,sizeof *lib.credit);
 for(int a=0;a<1200;a++)snprintf(lib.credit[a],128,"Name%d",a);
 group_artists();assert(person_count==1200);browse(ARTISTS,1199);assert(wall_album(wall)==1199);
 puts("PASS dynamic 1200 artist groups");free_library(&lib);
}
C
} >"$tmp/check.c"
clang -fsanitize=address,undefined -I. -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" "$tmp/check.c" -o "$tmp/test"
"$tmp/test"
