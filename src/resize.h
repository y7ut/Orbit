#pragma once
#include <stdint.h>
#include <string.h>
#define MASTER 512
#define THUMB 218
#define TILE (THUMB/2)
// A separable box filter. Integrate exact overlap in units of 1/dst of
// a source pixel. 4096^2 * 255 plus rounding fits in uint32_t.
typedef struct {
  uint32_t sum[MASTER][3];
  int lines;
} Box;
static void area_row(Box *box, uint32_t *out, int dst, int src, int y,
                     const unsigned char *rgb, int bpp, const uint32_t *packed) {
  uint32_t row[MASTER][3] = {{0}};
  for (int x=0, i=0; x<src; x++) {
    unsigned r,g,b;
    if(packed) {
      uint32_t c=packed[x];
      r=c>>16;g=(c>>8)&255;b=c&255;
    } else {
      r=rgb[0];g=rgb[1];b=rgb[2];rgb+=bpp;
    }
    for(int left=x*dst;left<(x+1)*dst;) {
      int bound=(i+1)*src;
      int right=bound<(x+1)*dst?bound:(x+1)*dst;
      int w=right-left;
      row[i][0]+=r*w;row[i][1]+=g*w;row[i][2]+=b*w;
      if(right==bound)i++;
      left=right;
    }
  }
  for(int top=y*dst;top<(y+1)*dst;){
    int bound=(box->lines+1)*src;
    int bottom=bound<(y+1)*dst?bound:(y+1)*dst;
    for(int i=0;i<dst;i++){
      for(int ch=0;ch<3;ch++)box->sum[i][ch]+=row[i][ch]*(bottom-top);
    }
    if(bottom==bound){
      unsigned area=src*src;
      for(int i=0;i<dst;i++){
        uint32_t *s=box->sum[i];
        out[box->lines*dst+i]=((s[0]+area/2)/area<<16) |
            ((s[1]+area/2)/area<<8) | ((s[2]+area/2)/area);
      }
      memset(box->sum,0,sizeof(box->sum[0])*dst);
      box->lines++;
    }
    top=bottom;
  }
}
static inline uint32_t mix_rgb(uint32_t a,uint32_t b,unsigned w){
  const unsigned rb=0xff00ff,g=0xff00;
  return ((((a&rb)*(256-w)+(b&rb)*w+0x800080)>>8)&rb)|
         ((((a&g)*(256-w)+(b&g)*w+0x8000)>>8)&g);
}
// 8.8 pixel-center coordinates, clamped at the four borders.
static inline uint32_t smooth_sample(const uint32_t *src,int n,int u,int v){
  int end=(n-1)*256;
  u=u<0?0:u>=end?end:u;
  v=v<0?0:v>=end?end:v;
  const uint32_t *p=src+(v>>8)*n+(u>>8);
  int dx=u<end,dy=v<end?n:0;
  return mix_rgb(mix_rgb(p[0],p[dx],u&255),mix_rgb(p[dy],p[dy+dx],u&255),v&255);
}
static inline void resize_rgb(uint32_t *out,const unsigned char *src,int w,int h){
  int edge=w<h?w:h;
  src+=3*(((h-edge)/2)*w+(w-edge)/2);
  if(edge>=MASTER){
    Box box={0};
    for(int y=0;y<edge;y++)area_row(&box,out,MASTER,edge,y,src+y*w*3,3,NULL);
    return;
  }
  // Small embedded covers need interpolation rather than pixel replication.
  for(int y=0;y<MASTER;y++)for(int x=0;x<MASTER;x++){
    int u=(2*x+1)*edge*128/MASTER-128,v=(2*y+1)*edge*128/MASTER-128;
    if(u<0)u=0;
    if(v<0)v=0;
    const unsigned char *p=src+3*((v>>8)*w+(u>>8));
    int dx=(u>>8)<edge-1?3:0,dy=(v>>8)<edge-1?w*3:0;
    uint32_t c=0;
    for(int k=0;k<3;k++){
      unsigned a=p[k]*(256-(u&255))+p[dx+k]*(u&255);
      unsigned b=p[dy+k]*(256-(u&255))+p[dy+dx+k]*(u&255);
      c=c*256+((a*(256-(v&255))+b*(v&255)+32768)>>16);
    }
    out[y*MASTER+x]=c;
  }
}
