#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/roam.c" <<'C'
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>

static struct {int count;} lib;
static int shelf,silent=1,off,wall,position,pull,dirty,page,now,opening,queue,ink;
enum {ALL_ALBUMS,MENU};
typedef struct {int down,x,y,start,when,moved,last,oldscroll;} Touch;
static Touch d;
static int wrap(int x,int n){return (x%n+n)%n;}
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
static int nearest(float f){return (int)floorf(f+.5f);}
#define background(...)
#define shade_wall(...)
#define pill(...)
#define chevron(...)
#define cover(...)
#define reset_text(...)
static int action;
static void play_album(int album){action=1;}
static void list(int album){action=2;}
static int mosaic(int,int,int);
static int ahead[6000], primed;
static void prime_square(int id) {
  assert(id>=0 && id<lib.count);
  primed=1;
  ahead[id]=1;
}
#define warm_squares() ((void)0)
#include "roam.inc"
static int mosaic(int a,int x,int y){
 assert(!primed && a>=0&&a<lib.count);
 assert(grid_at(x,y,0)==a);
 return 1;
}
// Independent check using both row parities and signed column offsets.
static double separation(int n,int s){
 double best=n*n;
 for(int r=1;r*r<best;r++)for(int parity=0;parity<2;parity++){
   double x=remainder(r*s+.5*((r+parity)%2-parity),n);
   best=fmin(best,r*r+x*x);
 }
 return best;
}
int main(void){
 for(int n=1;n<=512;n++){
   double best=separation(n,grid_stride(n));
   for(int s=0;s<n;s++)assert(separation(n,s)<=best);
 }
 assert(separation(73,4)==13.25&&separation(73,32)==69.25);
 puts("PASS optimal staggered separation 1..512, 73 albums 13.25 -> 69.25 squared");
 assert(grid_stride(73)==32);
 assert(reserve_grid(57)); lib.count=57;
 FILE *f=fopen("theme.v1","w");assert(f);
 fputs("1 1 1 0 777\n",f);fclose(f);load_theme();
 assert(field.enabled&&field.drift&&!field.shade&&field.seed==777&&field.pace==1);
 silent=0;
 for(int i=0;i<3;i++){
   field.pace=i;save_theme();field.pace=-1;load_theme();
   assert(field.pace==i&&field.seed==777&&!field.shade);
   int rate=i==0?10:i==1?18:30;
   for(int j=0;j<20;j++)glide_grid(50);
   assert(fabsf(field.x+rate)<.001f&&fabsf(field.y+rate*.4f)<.001f);
   field.drift=0;float x=field.x;glide_grid(50);assert(field.x==x);field.drift=1;
 }
 f=fopen("theme.v1","w");assert(f);fputs("1 0 1 1 42 -2\n",f);fclose(f);load_theme();
 assert(field.pace==1);
 puts("PASS 0.5.0 theme migration, all speeds, persistence, drift off, invalid speed fallback");
 for(int n=1;n<=512;n++){
  assert(reserve_grid(n));lib.count=n;shuffle_grid(415);
  int seen[512]={0};
  for(int i=0;i<n;i++)assert(!seen[grid_id(0,i)]++);
  for(int j=0;j<100;j++){
   move_grid((j%3?-1:1)*12345.5f,7777.25f);
   primed=0; draw_grid();
   assert(grid_id(j,-j)==grid_id(j+2*n,n-j));
  }
 }
 assert(reserve_grid(6000));lib.count=6000;shuffle_grid(19);
 int all[6000]={0};for(int j=0;j<6000;j++)assert(!all[grid_id(0,j)]++);
 puts("PASS 6000 album roam permutation");
 shuffle_grid(19);
 field.drift=0;
 for (int dir=-1;dir<=1;dir+=2) {
   for (int i=0;i<6000;i++) ahead[i]=0;
   primed=0;
   move_grid(dir*30,dir*20);
   draw_grid();
   assert(primed && !field.travel_x && !field.travel_y);
   assert(ahead[grid_at(180-dir*205,180-dir*140,1)]);
   primed=0;
   draw_grid();
   assert(primed && ahead[grid_at(180+278,180,1)]);
 }
 primed=0;field.drift=1;
 draw_grid();
 assert(primed && ahead[grid_at(260,212,1)]);
 puts("PASS visible priority, diagonal prediction, reversal, rest and drift");
 shuffle_grid(19);grid_input(100,172,1);now=650;
 grid_input(140,210,1);grid_input(140,210,0);
 assert(field.x==40&&field.y==38);
 assert(grid_at(180+40,180+38,0)<0);
 grid_input(180,180,1);grid_input(180,180,0);
 assert(!field.vx&&!field.vy);
 assert(!action);
 shuffle_grid(19);
 for(int t=529;t<=530;t++){
   action=0;
   grid_input(110,180,1);now+=t;
   assert(!action);
   grid_input(110,180,0);
   assert(action==(t==529?1:2));
 }
 puts("PASS tap 529 ms plays, hold 530 ms opens list on release");
 puts("PASS roaming: all 1..512 sizes, 51200 viewports, signed seams, hit tests, hold cancellation and brake");
}
C
clang -O1 -fsanitize=address,undefined -I. "$tmp/roam.c" -o "$tmp/check"
(cd "$tmp" && ./check)
