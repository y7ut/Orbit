#include <assert.h>
#include "draw.c"
Library lib;
atomic_int elapsed;
int silent=1;
int mix_artwork(const MixCover *c, uint32_t *out, const char *dir) {
  (void)c; (void)out; (void)dir;
  return 0;
}
int artwork(Track *track, uint32_t *out) {
  (void)track; (void)out;
  return 0;
}
static unsigned char seen[SIZE*SIZE];
static Color prior[SIZE*SIZE];
int main(void) {
  ink=0xffffff;
  dial(0);
  assert(ring_count < sizeof ring/sizeof *ring);
  for (unsigned i=0; i<ring_count; i++) {
    int x=180+(ring[i].x-1)/2, y=180+(ring[i].y-1)/2;
    assert(!seen[y*SIZE+x]++);
  }
  for (int y=0; y<SIZE; y++) for (int x=0; x<SIZE; x++) {
    float r=hypotf(x-179.5f,y-179.5f);
    int k=y*SIZE+x;
    assert(seen[k]==(fabsf(r-173.5f)<2.5f && coverage(2-fabsf(r-173.5f))>0));
    assert(screen[k]==screen[(359-y)*SIZE+359-x]);
  }
  memcpy(prior,screen,sizeof prior);
  for (int n=1;n<=360;n++) {
    memset(screen,0,sizeof screen);
    dial(n/360.f);
    for (unsigned i=0;i<ring_count;i++) {
      int k=(180+(ring[i].y-1)/2)*360+180+(ring[i].x-1)/2;
      assert(screen[k]>=prior[k]);
      prior[k]=screen[k];
    }
  }
  memset(screen,0,sizeof screen);
  capsule(180,180,66,66,0,1);
  for (int y=0;y<SIZE;y++) for(int x=0;x<SIZE;x++)
    assert(screen[y*SIZE+x]==screen[(359-y)*SIZE+359-x]);
  assert(screen[147*360+186]!=0 && screen[147*360+186]!=ink);
  init_previews();
  static Album albums[4];
  static Track tracks[4];
  lib=(Library){.albums=albums,.tracks=tracks,.count=4};
  for(int i=0;i<4;i++) {
    snprintf(albums[i].art,48,"pic%d",i);
    strcpy(previews[i]->path,albums[i].art);
    for(int j=0;j<THUMB*THUMB;j++) previews[i]->pixels[j]=0xffffff;
  }
  paper=0x426780;
  for(int i=0;i<SIZE*SIZE;i++) screen[i]=paper;
  wall_cover(0,180,172,218,0,256,16);
  for(int y=63;y<281;y++) for(int x=71;x<289;x++)
    assert(screen[y*SIZE+x]!=paper);
  assert(screen[172*360+180]==0xffffff);
  int ids[]={0,1,2,3};
  for(int i=-45;i<=45;i++) {
    cover(0,180+4*i,180-i,134+i*2,i*.075f,256,45);
    wall_cover(0,180,180,218,i*.004f,256,16);
    collage(ids,2+(i+45)%3,180,180,202,i*.006f,256,1);
    mosaic(0,180+i*5,180+i*5);
  }
  printf("PASS %u unique ring samples, full coverage, monotonic progress, button symmetry, shadow, clipped and rotating artwork\n",ring_count);
}
