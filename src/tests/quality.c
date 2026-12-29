#include "resize.h"
#include <assert.h>
#include <stdio.h>
static uint32_t out[MASTER*MASTER];
static unsigned char rgb[1024*1024*3];
int main(void){
  for(int i=0;i<1024*1024;i++)memset(rgb+i*3,((i^(i>>10))&1)*255,3);
  resize_rgb(out,rgb,1024,1024);
  for(int i=0;i<MASTER*MASTER;i++)assert(out[i]==0x808080);
  Box b={0};
  memset(rgb,255,4096*3);
  for(int i=0;i<4096;i++)area_row(&b,out,MASTER,4096,i,rgb,3,NULL);
  assert(b.lines==MASTER);
  for(int i=0;i<MASTER*MASTER;i++)assert(out[i]==0xffffff);
  resize_rgb(out,(unsigned char[]){1,2,3},1,1);
  for(int i=0;i<MASTER*MASTER;i++)assert(out[i]==0x010203);
  uint32_t pixels[]={0,0xff0000,0xff00,0xff};
  assert(smooth_sample(pixels,2,128,128)==0x404040);
  assert(smooth_sample(pixels,2,-1,700)==0xff00);
  puts("PASS area, 4096, interpolation, clamp");
}
