// Cache the thin annulus only. Pixel centres lie on a half-integer grid,
// so reflecting an octant never duplicates a pixel on a cardinal axis.
typedef struct {
  short x,y;
  unsigned short weight;
} RingPixel;
static RingPixel ring[6400];
static unsigned ring_count;
static void build_ring(void) {
  for (int x=0; x<125; x++) {
    int y0=(int)sqrtf(173.5f*173.5f-(x+.5f)*(x+.5f));
    for (int y=y0-5; y<=y0+5; y++) {
      if (y<x) continue;
      float r=sqrtf((x+.5f)*(x+.5f)+(y+.5f)*(y+.5f));
      int w=coverage(2.f-fabsf(r-173.5f));
      if (!w) continue;
      for (int i=-1; i<=1; i+=2)
        for (int j=-1; j<=1; j+=2) {
          int a=i*(2*x+1), b=j*(2*y+1);
          ring[ring_count++]=(RingPixel){a,b,w};
          if (x!=y) ring[ring_count++]=(RingPixel){b,a,w};
        }
    }
  }
}
void dial(float fraction) {
  if (!ring_count) build_ring();
  float angle=fraction*(2*M_PI);
  int c=roundf(cosf(angle)*16384), s=roundf(sinf(angle)*16384);
  for (unsigned i=0; i<ring_count; i++) {
    const RingPixel *p=ring+i;
    int cross=p->x*c+p->y*s;
    int active=cross<=-16384 ? 256 : cross>=16384 ? 0 : (16384-cross)>>7;
    if (fraction<=0) active=0;
    else if (fraction>=1) active=256;
    else if (fraction<=.5f) active=p->x>0 ? active : 0;
    else if (p->x>0) active=256;
    int opacity=(42*256+198*active)*p->weight>>16;
    point(180+(p->x-1)/2,180+(p->y-1)/2,ink,opacity);
  }
}
