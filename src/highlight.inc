// Cache only the current sentence's coverage. The album theme can change
// while a line is on screen, so blend with the live ink on every frame.
enum { MASK_W = 332, MASK_H = 40 };
static struct {
  unsigned char pixels[MASK_W][MASK_H];
  int width, start;
} masks[4];

int prepare_highlight(const char *text, const int offsets[5], int rows, int size) {
  if (text[offsets[rows]]) // Overflow needs the original scrolling viewport.
    return 0;
  FT_Set_Pixel_Sizes(face, 0, size);
  int total = 0;
  for (int row = 0; row < rows; row++) {
    memset(masks[row].pixels, 0, sizeof masks[row].pixels);
    masks[row].start = total;
    const unsigned char *base = (const unsigned char *)text;
    const unsigned char *p = base + offsets[row], *end = base + offsets[row+1];
    while (end > p && end[-1] == ' ')
      end--;
    int w = 0;
    while (p < end) {
      unsigned c = next_code(&p);
      if (c < 32 || FT_Load_Char(face, c, FT_LOAD_DEFAULT))
        continue;
      FT_GlyphSlot s = face->glyph;
      int advance = (s->advance.x >> 6) + 1;
      FT_GlyphSlot_Embolden(s);
      if (FT_Render_Glyph(s, FT_RENDER_MODE_NORMAL))
        return 0;
      FT_Bitmap *b = &s->bitmap;
      int left = 6 + w + s->bitmap_left;
      int top = MASK_H / 2 + size * 36 / 100 - s->bitmap_top;
      for (int y = 0; y < (int)b->rows; y++)
        for (int x = 0; x < (int)b->width; x++) {
          if ((unsigned)(top+y) >= MASK_H || (unsigned)(left+x) >= MASK_W)
            return 0;
          unsigned char *dst = &masks[row].pixels[left+x][top+y];
          int a = b->buffer[y*b->pitch+x];
          *dst += (255 - *dst) * a / 255;
        }
      w += advance;
    }
    masks[row].width = w;
    total += w;
  }
  return total;
}

void highlight_row(int row, int y, int edge) {
  int left = 180 - masks[row].width / 2 - 6;
  for (int x = 0; x < MASK_W; x++) {
    // A 16 px feather avoids hard steps through the middle of a glyph.
    int d = edge - masks[row].start - (x - 6);
    int alpha = d >= 8 ? 256 : d <= -8 ? 128 : 192 + d * 8;
    for (int j = 0; j < MASK_H; j++) {
      int coverage = masks[row].pixels[x][j];
      if (coverage)
        point(left+x, y+j-MASK_H/2, ink, coverage * alpha / 256);
    }
  }
}
