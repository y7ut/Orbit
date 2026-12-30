// DISC v273 mounts both the panel and sensor upside down. Map physical
// coordinates back into the UI for both framebuffer sampling and input.
static int turns;
static int parse_turns(const char *value) {
  // v273 SCREEN_ROT is a quarter-turn index (90 degrees reads as 1).
  return value[0] >= '0' && value[0] <= '3' && !value[1] ? value[0] - '0' : 0;
}
static int system_turns(void) {
  // Read separately so missing rotation settings cannot affect volume.
  FILE *f = popen("sqlite3 -readonly /usr/data/fiio/db/sysconfig.db "
                  "'SELECT SCREEN_ROT FROM SYSCONFIG LIMIT 1'", "r");
  if (!f)
    return 0;
  char value[16];
  int ok = fscanf(f, "%15s", value) == 1;
  if (pclose(f) || !ok)
    return 0;
  return parse_turns(value);
}
static int panel_index(int x, int y) {
  int end = SIZE - 1;
  // SCREEN_ROT counts counterclockwise quarter turns.
  switch (turns) {
  case 3: return x * SIZE + end - y;
  case 2: return y * SIZE + x;
  case 1: return (end - x) * SIZE + y;
  default: return (end - y) * SIZE + end - x;
  }
}
static void panel_touch(int x, int y, int down) {
  int i = panel_index(clamp(x,0,SIZE-1), clamp(y,0,SIZE-1));
  touch(i % SIZE, i / SIZE, down);
}
static void panel_frame(unsigned char *out, unsigned stride) {
  int step = panel_index(1,0) - panel_index(0,0);
  for (int j = 0; j < SIZE; j++) {
    Color *row = (Color *)(out + j * stride);
    int src = panel_index(0,j);
    for (int i = 0; i < SIZE; i++, src += step)
      row[i] = screen[src];
  }
}
