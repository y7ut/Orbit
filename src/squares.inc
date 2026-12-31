// Only the worker writes building. The UI owns every published tile until
// art_poll swaps one out, so blitting never waits for a resize or a disk read.
#define SQUARE 134
#define SQUARE_COUNT 96
typedef struct {
  char path[48];
  unsigned used;
  Color pic[SQUARE*SQUARE];
} Square;
static Square square_storage[SQUARE_COUNT+2], *squares[SQUARE_COUNT];
static Square *building = square_storage+SQUARE_COUNT;
static Square *finished_square = square_storage+SQUARE_COUNT+1;
static unsigned stamp;
static void init_squares(void) {
  for (int i=0; i<SQUARE_COUNT; i++) squares[i] = square_storage+i;
}
static void resize_square(Square *square, const Preview *preview) {
  Box box = {0};
  for (int y=0; y<THUMB; y++)
    area_row(&box,square->pic,SQUARE,THUMB,y,NULL,0,preview->pixels+y*THUMB);
  strcpy(square->path,preview->path);
}
static void publish_square(void) {
  if (!finished_square->path[0]) return;
  int oldest = 0;
  for (int i=0; i<SQUARE_COUNT; i++) {
    if (!strcmp(squares[i]->path,finished_square->path)) {
      oldest=i;
      break;
    }
    if (squares[i]->used < squares[oldest]->used) oldest=i;
  }
  Square *out = squares[oldest];
  squares[oldest] = finished_square;
  squares[oldest]->used = ++stamp;
  finished_square = out;
}
static Square *square_for(int id) {
  // Hints are never authoritative: the slot can be reused after a trim,
  // index change or collision. Always verify its path and live stamp.
  static unsigned hint[256];
  unsigned *slot = &hint[id % 256];
  Square *candidate = squares[*slot];
  const char *path = lib.albums[id].art;
  if (candidate->used && !strcmp(path,candidate->path)) return candidate;
  for (int i=0; i<SQUARE_COUNT; i++)
    if (squares[i]->used && !strcmp(path,squares[i]->path)) {
      *slot = i;
      return squares[i];
    }
  return NULL;
}

// Exact 512 -> 218 box filter for grid requests. In half units one output
// spans 256 and one input spans 109. R and B fit in separate 16-bit lanes
// throughout the horizontal sum. Keep both axes unrounded until the end.
_Static_assert(MASTER == 512 && THUMB == 218, "grid filter geometry");
static void grid_preview(Color *dst, const Color *src) {
  static struct Span { unsigned first, left, right, last; } spans[THUMB];
  if (!spans[0].left) {
    for (unsigned x=0; x<THUMB; x++) {
      unsigned start=x*256, end=start+256, first=start/109, last=(end-1)/109;
      spans[x]=(struct Span){first, (first+1)*109-start, end-last*109, last};
    }
  }
  unsigned sum[THUMB][3] = {{0}};
  for (unsigned y=0; y<MASTER; y++, src+=MASTER) {
    unsigned room=256-(y*109%256);
    unsigned w=room<109 ? room : 109;
    for (int x=0; x<THUMB; x++) {
      struct Span s=spans[x];
      Color a=src[s.first], b=src[s.first+1], c=src[s.last];
      unsigned rb=(a&0xff00ff)*s.left + (b&0xff00ff)*109 + (c&0xff00ff)*s.right;
      unsigned g=(a&0xff00)*s.left + (b&0xff00)*109 + (c&0xff00)*s.right;
      if (s.last==s.first+3) {
        Color d=src[s.first+2];
        rb+=(d&0xff00ff)*109;
        g+=(d&0xff00)*109;
      }
      unsigned *p=sum[x], red=rb>>16, green=g>>8, blue=rb&65535;
      p[0]+=red*w;
      p[1]+=green*w;
      p[2]+=blue*w;
      if (room<=109) {
        *dst++=((p[0]+32768)&0xff0000) | (((p[1]+32768)>>8)&0xff00) |
               ((p[2]+32768)>>16);
        p[0]=red*(109-w);
        p[1]=green*(109-w);
        p[2]=blue*(109-w);
      }
    }
  }
}
