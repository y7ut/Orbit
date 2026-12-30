#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
cat <<'C'
#include "orbit.h"
#include <assert.h>
#include <sys/wait.h>
Library lib;
static unsigned mix_revision;
static int scan_percent=-1;
static int wall,index_until,queue=-1,song,order,scan_state,scanning,rescan,view,scroll,dirty,speed;
static float position;
static struct { int down; } d;
enum { WALL,LIST,MATCH,PREVIEW };
static int page,origin_page;
static struct { int count; unsigned seed; } field;
static void shuffle_grid(unsigned n) {field.count=lib.count;}
static int reserve_grid(int n) {return 1;}
static int size,offset;
static int fake_catalog(Library *l){
 if(!size)return 0;
 l->count=1;l->total=size;
 l->albums=calloc(1,sizeof *l->albums);
 l->albums[0].count=size;
 l->credit=calloc(1,sizeof *l->credit);
 strcpy(l->credit[0],"Artist");
 l->tracks=calloc(size,sizeof *l->tracks);
 for(int i=0;i<size;i++)snprintf(l->tracks[i].id,768,"/%d.mp3",offset+i);
 return 0;
}
static Provider local_source={.catalog=fake_catalog}, *source=&local_source;
C
sed -n '/^static int clamp(/,/^typedef struct {/{ /^typedef struct {/!p; }' ui.c
sed -n '/^static int reserve_views(/,/^}/p' ui.c
cat <<'C'
// Use this host fixture as the child executable on macOS.
static const char *test_exe;
#define execl(path,...) execl(test_exe,__VA_ARGS__)
static const char *mix_dir(void){return "Playlists";}
static void publish_mixes(Mixes in){mixes_free(&mixes);mixes=in;mix_revision++;}
static int clip_mix_scroll(int s,int n){return s;}
#include "scan.inc"
#undef execl
static void update_ui(int n,int start,int rc) {
 size=n;offset=start;
 scanning=fork();
 assert(scanning>=0);
 if(!scanning)_exit(rc);
 for(int i=0;i<500&&scanning;i++){apply_scan();usleep(1000);}
 assert(!scanning);
}
int main(int argc,char **argv) {
 if(argc==3){
   assert(!strcmp(argv[2],"--progress"));
   unsigned char pct[]={0,19,51,100};
   assert(write(3,pct,sizeof pct)==sizeof pct);
   return 0;
 }
 test_exe=argv[0];
 for(int manual=0;manual<2;manual++){
   rescan=manual;
   d.down=1;
   refresh();
   for(int j=0;j<1000&&scan_percent!=100;j++){apply_scan();usleep(1500);}
   assert(scan_percent==100&&scanning>0);
   d.down=0;
   for(int j=0;j<500&&scanning;j++){apply_scan();usleep(1000);}
   assert(!scanning&&scan_state==1&&progress_reader==-1);
 }
 puts("PASS automatic and manual sync fork/exec pipe, gesture deferral and completion");
 update_ui(0,0,0);assert(scan_state==1&&!lib.count);
 update_ui(2,1,0);assert(lib.total==2&&field.count==1);
 begin_stage();
 for(int j=0;j<500&&!atomic_load(&staged.done);j++)usleep(1000);
 assert(atomic_load(&staged.done)&&staged.index);
 FILE *changed=fopen("Playlists/我的收藏.m3u8","wb");
 assert(changed&&fputs("../new.flac\n",changed)>0&&!fclose(changed));
 mix_revision++;
 apply_scan();
 assert(scanning==-1 && !mixes.items[0].count);
 for(int j=0;j<500&&scanning;j++){apply_scan();usleep(1000);}
 assert(!scanning && scan_state==1 && mixes.items[0].count==1);
 puts("PASS obsolete catalog staging discarded and repeated after playlist edit");
 queue=0;song=1;reset_shuffle();
 update_ui(5200,0,0);assert(song==2&&!strcmp(current()->id,"/2.mp3"));
 order=3;
 int seen[5200]={0};seen[song]=1;
 for(int j=1;j<5200;j++){song=next(1,0);assert(!seen[song]++);}
 for(int j=1;j<5200;j++)song=next(-1,0);
 assert(song==2);
 update_ui(2,2,0);assert(song==0&&lib.total==2);
 update_ui(2,3,0);assert(scan_state==2&&!strcmp(current()->id,"/2.mp3"));
 update_ui(0,0,SYNC_WRITE);assert(scan_state==-SYNC_WRITE&&lib.total==2);
 queue=-1;page=LIST;update_ui(0,0,0);
 assert(page==WALL&&!lib.total&&!lib.count&&!field.count);
 puts("PASS UI cold start, growth, 5200-track shuffle and history, shrink, remap, removed playing track, error retention and empty library");
}
C
} >"$tmp/swap.c"
clang -fsanitize=address,undefined -I. -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" "$tmp/swap.c" playlists.c -o "$tmp/swap"
(cd "$tmp" && ./swap)
