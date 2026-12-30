// Opacity in 1/256 steps. Positive distance is inside the shape.
static inline int coverage(float distance) {
  if (distance >= .5f) return 256;
  if (distance <= -.5f) return 0;
  return (int)(128.5f + distance*256);
}
static inline int corner_alpha(int x, int y, int radius) {
  // x and y are twice the distance from a corner's centre, in screen pixels.
  if (x <= 0 || y <= 0) return 256;
  int d = x*x+y*y, r=2*radius;
  if (d <= (r-1)*(r-1)) return 256;
  if (d >= (r+1)*(r+1)) return 0;
  return coverage((r-sqrtf(d))*.5f);
}
void pill(int x, int y, int w, int h, int r, Color color, int alpha) {
  if (w <= 0 || h <= 0) return;
  if (r > w/2) r=w/2;
  if (r > h/2) r=h/2;
  for (int i=0; i<h; i++) {
    int dy=abs(2*i+1-h)-h+2*r;
    int edge=dy>0 ? r : 0;
    for (int j=edge; j<w-edge; j++)
      point(x-w/2+j,y-h/2+i,color,alpha);
    for (int j=0; j<edge; j++) {
      int a=alpha*corner_alpha(2*(r-j)-1,dy,r)/256;
      point(x-w/2+j,y-h/2+i,color,a);
      point(x-w/2+w-1-j,y-h/2+i,color,a);
    }
  }
}
// Inverse-mapped coordinates keep the fractional part during rotation.
// The edge ramp is one physical pixel regardless of the sleeve's scale.
static inline int sleeve_alpha(int u,int v,int r,int size,int *line) {
  int dx=abs(u-(180<<16))-(180<<16);
  int dy=abs(v-(180<<16))-(180<<16);
  int d=dx>dy?dx:dy;
  if (d > (2<<16)) return 0;
  if (dx > -(r<<16) && dy > -(r<<16)) {
    float x=dx/65536.f+r, y=dy/65536.f+r;
    d=(int)((sqrtf(x*x+y*y)-r)*65536);
  }
  float inside=-d*(size/(360.f*65536));
  *line=coverage(1.f-inside);
  return coverage(inside);
}
static inline void shadow_pixel(int i,int j,int a,int b,int radius) {
  int dx=abs(a-180)-180+radius, dy=abs(b-190)-180+radius;
  dx=dx>0?dx:0;
  dy=dy>0?dy:0;
  int falloff=1444-dx*dx-dy*dy;
  if (falloff>0) point(i,j,0,falloff*falloff/36000);
}
