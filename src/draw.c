#include "draw.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H
#include <stdarg.h>
Color screen[360 * 360];
static FT_Face face;
Color ink = 0xffffff, paper = 0x151515;
int init_font(void) {
  FT_Library ft;
  return FT_Init_FreeType(&ft) ||
         FT_New_Face(ft, "/usr/project/config/fonts/SourceHanSans-Regular.ttc",
                     0, &face);
}
static inline Color blend(Color a, Color b, unsigned k) {
  const unsigned rb = 0xff00ff, g = 0xff00;
  return ((((a & rb) * (256 - k) + (b & rb) * k) >> 8) & rb) |
         ((((a & g) * (256 - k) + (b & g) * k) >> 8) & g);
}
static inline void point(int x, int y, Color c, int alpha) {
  if ((unsigned)x >= 360 || (unsigned)y >= 360)
    return;
  Color *p = screen + 360 * y + x;
  *p = blend(*p, c, alpha);
}
void pill(int x, int y, int w, int h, int r, Color color, int alpha) {
  for (int i = -h / 2; i < h / 2; i++) {
    int dy = abs(i) - h / 2 + r;
    int edge = w / 2 - (dy > 0 ? r - (int)sqrtf(r * r - dy * dy) : 0);
    for (int j = -edge; j < edge; j++)
      point(x + j, y + i, color, alpha);
  }
}
// Measure in pixels, keeping UTF-8 sequences and words intact when wrapping.
static unsigned next_code(const unsigned char **cursor) {
  const unsigned char *p = *cursor;
  unsigned c = *p++;
  if (c >= 128) {
    int more = c >= 240 ? 3 : c >= 224 ? 2 : 1;
    c &= 127 >> (more + 1);
    while (more-- && (*p & 192) == 128)
      c = c * 64 + (*p++ & 63);
  }
  *cursor = p;
  return c;
}
#include "marquee.inc"
#include "highlight.inc"

void label(int x, int y, int width, int size, int align, int alpha,
           const char *fmt, ...) {
  char text[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(text, sizeof text, fmt, ap);
  va_end(ap);
  FT_Set_Pixel_Sizes(face, 0, size);
  int glyph[160], advance[160], n = 0, w = 0;
  const unsigned char *p = (void *)text;
  while (*p && n < 158) {
    unsigned c = next_code(&p);
    if (c < 32)
      continue;
    int idx = FT_Get_Char_Index(face, c);
    if (FT_Load_Glyph(face, idx, FT_LOAD_DEFAULT))
      continue;
    int a = (face->glyph->advance.x >> 6) + (size >= 18);
    if (w + a > width) {
      while (n && w + size > width)
        w -= advance[--n];
      idx = FT_Get_Char_Index(face, 0x2026);
      a = size;
      p = (void *)"";
    }
    glyph[n] = idx;
    advance[n++] = a;
    w += a;
  }
  x -= align == 0 ? w / 2 : align > 0 ? w : 0;
  for (int i = 0; i < n; i++) {
    if (!FT_Load_Glyph(face, glyph[i], FT_LOAD_DEFAULT)) {
      FT_GlyphSlot s = face->glyph;
      if (size >= 19)
        FT_GlyphSlot_Embolden(s);
      if (!FT_Render_Glyph(s, FT_RENDER_MODE_NORMAL)) {
        FT_Bitmap *b = &s->bitmap;
        for (unsigned j = 0; j < b->rows; j++)
          for (unsigned k = 0; k < b->width; k++)
            point(x + s->bitmap_left + k,
                  y + size * 36 / 100 - s->bitmap_top + j, ink,
                  b->buffer[j * b->pitch + k] * alpha / 256);
      }
    }
    x += advance[i];
  }
}
unsigned art_hits, art_reads;
#include "art.inc"
// Input uses 16.16 logical cover coordinates. Preserve subpixel position
// through rotation and rescale to the selected texture's pixel centers.
static inline Color sample_cover(const Color *pixels,int dim,int u,int v){
  return smooth_sample(pixels,dim,((u>>8)*dim+180)/360-128,((v>>8)*dim+180)/360-128);
}
static void draw_cover(int album, int x, int y, int size, float angle,
                       int alpha, int radius, int wall, const int *tiles,
                       int n) {
  Panel *panel = tiles ? panel_find(tiles,n) : NULL;
  Preview *small[4] = {0};
  Color *pic = fallback.image.pixels;
  int side = MASTER;
  if (panel) {
    art_reads += n;
    art_hits += n;
    panel->age = ++panel_age;
  } else if (tiles) {
    for (int k = 0; k < n; k++) {
      small[k] = preview_for(tiles[k]);
      art_reads++;
      if (small[k]) art_hits++;
      else request_art(tiles[k]);
    }
    panel = panel_make(n,small);
  } else {
    Preview *preview = size <= THUMB ? preview_for(album) : NULL;
    if (size <= THUMB) {
      art_reads++;
      art_hits += preview != NULL;
    }
    if (!preview) {
      Image *im = art(album);
      pic = im->pixels;
      if (im == &fallback.image) preview = preview_for(album);
    }
    if (preview) {
      side = size < 132 ? TILE : THUMB;
      pic = side == TILE ? preview->tile : preview->pixels;
    }
  }
  if (panel) {
    pic = panel->pixels;
    side = THUMB;
  }
  int exact = side == THUMB && size == THUMB && !angle;
  int c = cosf(angle) * 360 * 65536 / size,
      s = sinf(angle) * 360 * 65536 / size;
  int bound = size * 0.73f + 1;
  for (int j = y - bound; j <= y + bound; j++) {
    if ((unsigned)j >= 360)
      continue;
    int left = x > bound ? x - bound : 0;
    int u = (left - x) * c + (j - y) * s + (180 << 16) + (c+s)/2,
        v = (j - y) * c - (left - x) * s + (180 << 16) + (c-s)/2;
    for (int i = left; i < 360 && i <= x + bound; i++, u += c, v -= s) {
      int a = u >> 16, b = v >> 16;
      if ((unsigned)a >= 360 || (unsigned)b >= 360) {
        if (wall) {
          int dx = abs(a - 180) - 164, dy = abs(b - 190) - 164;
          dx = dx > 0 ? dx : 0;
          dy = dy > 0 ? dy : 0;
          int falloff = 1444 - dx * dx - dy * dy;
          if (falloff > 0)
            point(i, j, 0, falloff * falloff / 36000);
        }
        continue;
      }
      if (radius) {
        int dx = abs(a - 180) - 180 + radius, dy = abs(b - 180) - 180 + radius;
        if (dx > 0 && dy > 0 && dx * dx + dy * dy > radius * radius)
          continue;
      }
      Color sample;
      if (tiles && !panel) {
        // Two portrait crops, a portrait plus two squares, or four squares.
        int right = a >= 180, bottom = b >= 180;
        int full = n == 2 || (n == 3 && !right);
        int k = n == 2   ? right
                : n == 3 ? (right ? 1 + bottom : 0)
                         : right + 2 * bottom;
        int su=(u-(right?(180<<16):0)),sv=v;
        if(full) su+=90<<16;
        else {
          su*=2;
          sv=(v-(bottom?(180<<16):0))*2;
        }
        const Color *pixels=pic;
        int dim=MASTER;
        if(small[k]){
          dim=full?THUMB:TILE;
          pixels=full?small[k]->pixels:small[k]->tile;
        }
        sample=sample_cover(pixels,dim,su,sv);
        if (abs(a - 180) < 2 || (!full && abs(b - 180) < 2)) sample=paper;
      } else {
        int px = i-x+TILE, py = j-y+TILE;
        sample = exact && (unsigned)px < THUMB && (unsigned)py < THUMB
                   ? pic[py*THUMB+px] : sample_cover(pic,side,u,v);
        if (panel && (abs(a-180)<2 || ((n==4 || (n==3 && a>=180)) && abs(b-180)<2)))
          sample=paper;
      }
      if (wall) {
        int dx = abs(a - 180) - 164, dy = abs(b - 180) - 164;
        dx = dx > 0 ? dx : 0;
        dy = dy > 0 ? dy : 0;
        if (dx * dx + dy * dy >= 196) {
          int diff =
              abs((int)(sample >> 16) - (int)(paper >> 16)) +
              abs((int)((sample >> 8) & 255) - (int)((paper >> 8) & 255)) +
              abs((int)(sample & 255) - (int)(paper & 255));
          if (diff < 120)
            sample = blend(sample, ink, (120 - diff) / 2);
        }
      }
      screen[j * 360 + i] = blend(screen[j * 360 + i], sample, alpha);
    }
  }
}
// Match the prototype's 84 px badge, with a clockwise arc from twelve.
void volume_overlay(int value, int limit) {
  Color saved = ink, base = blend(paper, 0x101014, 82);
  ink = 0xfffdf9;
  if (contrast(base, ink) < 4.5f)
    base = blend(base, 0x101014, 80);
  float angle = limit ? value * (2 * M_PI) / limit : 0;
  float sx = sinf(angle), cy = cosf(angle);
  for (int j = -42; j < 42; j++)
    for (int i = -42; i < 42; i++) {
      float x = i + .5f, y = j + .5f, r = sqrtf(x*x + y*y);
      if (r >= 42.5f)
        continue;
      Color c = base;
      if (r >= 31 && r <= 39) {
        float edge = fabsf(r - 35);
        float rail = fminf(1, fmaxf(0, 2 - edge));
        c = blend(base, ink, 54 * rail);
        if (value) {
          float cross = x*cy + y*sx;
          int arc = 2*value <= limit ? x >= 0 && cross <= 0
                                     : x >= 0 || cross <= 0;
          float dx = x - 35*sx, dy = y + 35*cy;
          float fill = 3.8f - sqrtf(dx*dx + dy*dy);
          if (arc)
            fill = fmaxf(fill, 2.25f - edge);
          else if (fabsf(x) < 3 && y < 0)
            fill = fmaxf(fill, 2.25f - sqrtf(x*x + (y+35)*(y+35)));
          c = blend(c, ink, 256 * fminf(1, fmaxf(0, fill)));
        }
      }
      point(180+i, 180+j, c, 256 * fminf(1, 42.5f - r));
    }
  label(180, 180, 60, value >= 100 ? 24 : 29, 0, 256, "%d", value);
  ink = saved;
}
void dial(float fraction) {
  for (int i = 0; i < 1080; i++) {
    float a = i * (2 * M_PI / 1080);
    for (int r = 172; r < 176; r++)
      point(180 + roundf(r * sinf(a)), 180 - roundf(r * cosf(a)), ink,
            i < 1080 * fraction ? 240 : 42);
  }
}
void capsule(int x, int y, int w, int h, int pressed, int primary) {
  int r = h / 2 - pressed, straight = (w - h) / 2;
  for (int j = -r; j <= r; j++) {
    float width = straight + sqrtf(r * r - j * j);
    int opacity = primary ? (pressed ? 192 : 256) : (pressed ? 67 : 34);
    for (int i = -(int)width; i <= (int)width; i++)
      point(x + i, y + j, ink, opacity * fminf(1, width - abs(i)));
  }
}
static void stroke(int x, int y, int u, int v, float width, int alpha) {
  int a = u - x, b = v - y;
  for (int j = (y < v ? y : v) - 5; j <= (y > v ? y : v) + 5; j++)
    for (int i = (x < u ? x : u) - 5; i <= (x > u ? x : u) + 5; i++) {
      float t = fminf(
          1, fmaxf(0, ((i - x) * a + (j - y) * b) / (float)(a * a + b * b)));
      float dx = i - x - t * a, dy = j - y - t * b;
      float edge = width * .5f + .5f - sqrtf(dx * dx + dy * dy);
      if (edge > 0)
        point(i, j, ink, alpha * fminf(1, edge));
    }
}
void order_icon(int order, int y) {
  int x = 137;
  if (order == 0) {
    for (int i = -1; i <= 1; i++)
      stroke(x - 8, y + i * 5, x + 6 - i * 2, y + i * 5, 2, 238);
  } else if (order == 3) {
    for (int s = -1; s <= 1; s += 2) {
      stroke(x - 9, y + s * 5, x - 5, y + s * 5, 2, 244);
      stroke(x - 5, y + s * 5, x + 5, y - s * 5, 2, 244);
      stroke(x + 5, y - s * 5, x + 9, y - s * 5, 2, 244);
      stroke(x + 6, y - s * 8, x + 9, y - s * 5, 2, 244);
      stroke(x + 6, y - s * 2, x + 9, y - s * 5, 2, 244);
    }
  } else {
    for (int s = -1; s <= 1; s += 2) {
      stroke(x - s * 9, y + s, x - s * 9, y - s * 6, 2, 240);
      stroke(x - s * 9, y - s * 6, x + s * 6, y - s * 6, 2, 240);
      stroke(x + s * 3, y - s * 9, x + s * 6, y - s * 6, 2, 240);
      stroke(x + s * 3, y - s * 3, x + s * 6, y - s * 6, 2, 240);
    }
    if (order == 2)
      label(x, y, 10, 10, 0, 256, "1");
  }
}
void transport(int playing, int pressed) {
  int y = 281 + pressed;
  capsule(180, y, 66, 66, pressed, 1);
  Color saved = ink;
  ink = paper;
  if (playing) {
    for (int x = 173; x <= 187; x += 14)
      stroke(x, y - 10, x, y + 10, 7, 256);
  } else {
    // A rounded triangle, supersampled at its sloping edges.
    for (int j = -15; j <= 15; j++)
      for (int i = -12; i <= 17; i++) {
        float dx = fmaxf(i + 7, 0), dy = abs(j);
        float t = fminf(1, (dx * 19 + (11 - dy) * 11) / 482);
        float a = dx - t * 19, b = dy - 11 + t * 11;
        float dist = (dy <= 11 - dx * 11 / 19 && i >= -7) ? 0
                     : i < -7 ? hypotf(i + 7, fmaxf(0, dy - 11))
                              : sqrtf(a * a + b * b);
        if (dist < 3)
          point(180 + i, y + j, ink, 256 * fminf(1, 3 - dist));
      }
  }
  ink = saved;
}
void chevron(int x, int y, int alpha) {
  stroke(x - 5, y - 2, x, y + 2, 2, alpha);
  stroke(x, y + 2, x + 5, y - 2, 2, alpha);
}
void queue_icon(int x, int y) {
  for (int j = -6; j <= 6; j += 6) {
    stroke(x - 9, y + j, x - 8, y + j, 2.5f, 256);
    stroke(x - 3, y + j, x + 9, y + j, 2, 256);
  }
}

void cover(int a, int x, int y, int size, float r, int alpha, int radius) {
  draw_cover(a, x, y, size, r, alpha, radius, 0, NULL, 0);
}
void wall_cover(int a, int x, int y, int size, float r, int alpha, int radius) {
  draw_cover(a, x, y, size, r, alpha, radius, 1, NULL, 0);
}

// Byte boundaries are computed once per synchronized line. Match label's
// glyph advance, prefer word boundaries and leave room for the round bezel.
int lyric_layout(const char *text, int offsets[5], int *size) {
  const unsigned char *base = (const unsigned char *)text;
  const int sizes[] = {27, 24, 22, 19};
  offsets[0] = 0;
  for (int pass = 0; pass < 4; pass++) {
    *size = sizes[pass];
    FT_Set_Pixel_Sizes(face, 0, *size);
    const unsigned char *p = base;
    int width = pass ? 300 : 320;
    for (int row = 1; row <= pass + 1; row++) {
      int used = 0;
      const unsigned char *space = NULL;
      while (*p) {
        const unsigned char *prior = p;
        unsigned c = next_code(&p);
        if (c < 32 || FT_Load_Char(face, c, FT_LOAD_DEFAULT))
          continue;
        int advance = (face->glyph->advance.x >> 6) + 1;
        if (used + advance > width) {
          p = space && c < 128 && c != ' ' ? space : prior;
          while (*p == ' ')
            p++;
          break;
        }
        used += advance;
        if (c == ' ' || c == 0x3000)
          space = p;
        else if (c > 127)
          space = NULL;
      }
      offsets[row] = p - base;
      if (!*p)
        return row;
    }
  }
  return 4;
}

void collage(const int *ids, int n, int x, int y, int size, float angle,
             int alpha, int center) {
  draw_cover(ids[0], x, y, size, angle, alpha, 16, center, n > 1 ? ids : NULL,
             n > 4 ? 4 : n);
}

// Mirror one antialiased octant. Only visit pixels near the 171 px track.
void orbit_meter(float turns, int opacity) {
  for (int x = 0; x <= 121; x++) {
    int edge = (int)sqrtf(171 * 171 - x * x);
    for (int y = edge - 1; y <= edge + 2; y++) {
      float coverage = 1.25f - fabsf(sqrtf(x*x + y*y) - 171);
      if (y < x || coverage <= 0) continue;
      int a = opacity * .24f * fminf(1, coverage);
      for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) {
          if (x || i > 0) point(180+i*x, 180+j*y, ink, a);
          if (x != y && (x || j > 0)) point(180+i*y, 180+j*x, ink, a);
        }
    }
  }
  float angle = 2 * M_PI * turns;
  float cx = 180 + 171 * sinf(angle), cy = 180 - 171 * cosf(angle);
  for (int y = (int)cy-6; y <= (int)cy+6; y++)
    for (int x = (int)cx-6; x <= (int)cx+6; x++) {
      float r = sqrtf((x-cx)*(x-cx)+(y-cy)*(y-cy));
      if (r >= 5.75f) continue;
      point(x, y, paper, opacity * fminf(1, 5.75f-r));
      if (r < 4.25f) point(x, y, ink, opacity * fminf(1, 4.25f-r));
    }
}

// Keep the active viewport and its neighbours at their exact display size.
// Only the UI owns these tiles. Source decoding stays on the art worker.
#define SQUARE 134
typedef struct {
  char path[48];
  unsigned used;
  Color pic[SQUARE*SQUARE];
} Square;
static Square squares[32];
static unsigned stamp, square_generation;
static Color *tile_pixels(int a) {
 const char *path=lib.albums[a].art;
 if (square_generation != art_generation) {
   for (int i=0;i<32;i++) squares[i].used=0;
   square_generation=art_generation;
 }
 Square *slot=squares;
 for(int i=0;i<32;i++){
   if(squares[i].used&&!strcmp(path,squares[i].path)){
     squares[i].used=++stamp;
     return squares[i].pic;
   }
   if(squares[i].used<slot->used)slot=&squares[i];
 }
 Color *src=NULL;
 int size=THUMB;
 Preview *preview=preview_for(a);
 if(preview)src=preview->pixels;
 if(!src){
  Image *im=art(a);
  if(im==&fallback.image)return NULL;
  src=im->pixels;size=MASTER;
 }
 Box box={0};
 for(int y=0;y<size;y++)area_row(&box,slot->pic,SQUARE,size,y,NULL,0,src+y*size);
 strcpy(slot->path,path);
 slot->used=++stamp;
 return slot->pic;
}
int mosaic(int album,int x,int y){
 Color *src=tile_pixels(album);
 x-=67;y-=67;
 for(int j=0;j<SQUARE;j++){
   if((unsigned)(y+j)>=360)continue;
   int dy=abs(2*j-133)-100;
   int edge=dy<=0?0:17-(int)(sqrtf(34*34-dy*dy)*.5f+.5f);
   int l=x+edge<0?-x:edge,r=x+SQUARE-edge>360?360-x:SQUARE-edge;
   if(l>=r)continue;
   Color *out=screen+360*(y+j)+(x+l);
   if(src)memcpy(out,src+j*SQUARE+l,(r-l)*sizeof(Color));
   else for(int k=0;k<r-l;k++)out[k]=0x343431;
 }
 return src!=NULL;
}
void shade_wall(void){
 static unsigned char mask[360*360];
 if(!mask[0]){
  for(int y=0;y<360;y++)for(int x=0;x<360;x++){
    float r=hypotf(x-180,y-180);
    mask[y*360+x]=(unsigned char)fminf(126,fmaxf(0,(r-88)*1.36f));
  }
 }
 for(int i=0;i<360*360;i++)if(mask[i])screen[i]=blend(screen[i],0,mask[i]);
}

void menu_fade(int offset) {
  for (int y=0;y<SIZE;y++) {
    int alpha=y<60||y>=345?256:offset&&y<96?(96-y)*256/36:
        offset<116&&y>307?(y-307)*256/38:0;
    if(alpha)for(int x=0;x<SIZE;x++)point(x,y,paper,alpha);
  }
}
