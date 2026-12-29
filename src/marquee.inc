// Only one viewport owns the text animation. Cache glyph advances, not a
// potentially enormous strip of pixels for a long line of synchronized lyrics.
typedef struct {
  int glyph, x;
} Letter;
static struct {
  Letter *letters;
  char *text;
  int count, width, size, key, start, offset;
} run_text;
int text_wake;
void reset_text(void) {
  run_text.key = -1;
  run_text.offset = 0;
  text_wake = 0;
}
static int prepare_text(const char *text, int size, int key, int now) {
  if (run_text.key == key && run_text.size == size && run_text.text &&
      !strcmp(run_text.text, text))
    return 1;
  size_t bytes = strlen(text);
  Letter *letters = malloc((bytes + 1) * sizeof *letters);
  char *copy = strdup(text);
  if (!letters || !copy) {
    free(letters);
    free(copy);
    reset_text();
    return 0;
  }
  free(run_text.text);
  free(run_text.letters);
  run_text.text = copy;
  run_text.letters = letters;
  run_text.size = size;
  run_text.key = key;
  run_text.start = now;
  run_text.count = run_text.width = run_text.offset = 0;
  const unsigned char *p = (const unsigned char *)text;
  FT_Set_Pixel_Sizes(face, 0, size);
  while (*p) {
    unsigned c = next_code(&p);
    if (c < 32)
      continue;
    int idx = FT_Get_Char_Index(face, c);
    if (FT_Load_Glyph(face, idx, FT_LOAD_DEFAULT))
      continue;
    letters[run_text.count++] = (Letter){idx, run_text.width};
    run_text.width += (face->glyph->advance.x >> 6) + (size >= 18);
  }
  return 1;
}
void focus_label(int x, int y, int width, int size, int align, int alpha,
                 const char *text, int key, int now, int rate) {
  text_wake = 0;
  if (!prepare_text(text, size, key, now) || run_text.width <= width) {
    label(x, y, width, size, align, alpha, "%s", text);
    return;
  }
  int distance = run_text.width - width + 2;
  int travel = (int)(((int64_t)distance * 1000 + rate - 1) / rate);
  int phase = (now - run_text.start) % (1000 + travel + 1000);
  if (phase < 1000) {
    run_text.offset = 0;
    text_wake = now + 1000 - phase;
    label(x, y, width, size, align, alpha, "%s", text);
    return;
  }
  int t = phase - 1000;
  run_text.offset = t >= travel ? distance : (int)((int64_t)t * rate / 1000);
  text_wake = now + (t >= travel ? travel + 1000 - t : 32);
  FT_Set_Pixel_Sizes(face, 0, size);
  int left = align == 0 ? x - width / 2 : x;
  int lo = 0, hi = run_text.count;
  while (lo < hi) {
    int mid = (lo + hi) / 2;
    if (run_text.letters[mid].x < run_text.offset - size * 2)
      lo = mid + 1;
    else
      hi = mid;
  }
  for (int i = lo; i < run_text.count; i++) {
    Letter l = run_text.letters[i];
    int px = l.x - run_text.offset;
    if (px > width + size)
      break;
    if (FT_Load_Glyph(face, l.glyph, FT_LOAD_DEFAULT))
      continue;
    FT_GlyphSlot s = face->glyph;
    if (size >= 19)
      FT_GlyphSlot_Embolden(s);
    if (FT_Render_Glyph(s, FT_RENDER_MODE_NORMAL))
      continue;
    FT_Bitmap *b = &s->bitmap;
    px += s->bitmap_left;
    for (unsigned j = 0; j < b->rows; j++)
      for (unsigned k = 0; k < b->width; k++) {
        int col = px + (int)k;
        if ((unsigned)col < (unsigned)width)
          point(left + col, y + size * 36 / 100 - s->bitmap_top + (int)j, ink,
                b->buffer[j * b->pitch + k] * alpha / 256);
      }
  }
}
