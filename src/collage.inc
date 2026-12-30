// UI-owned, fixed resolution. Draw the seam with the current paper colour,
// never bake a playlist's first-track theme into the shared image.
#define PANELS 8
typedef struct {
  int count, side;
  char path[4][48];
  unsigned age;
  Color pixels[THUMB*THUMB];
} Panel;
static Panel panels[PANELS];
static unsigned panel_age;
static Panel *panel_find(const int *ids, int n) {
  for (int i = 0; i < PANELS; i++) {
    Panel *p = panels+i;
    if (p->count != n || p->side != THUMB) continue;
    int k = 0;
    while (k < n && !strcmp(p->path[k], lib.albums[ids[k]].art)) k++;
    if (k == n) return p;
  }
  return NULL;
}
static Panel *panel_make(int n, Preview **parts) {
  for (int k = 0; k < n; k++)
    if (!parts[k]) return NULL;
  Panel *p = panels;
  for (int i = 1; i < PANELS; i++)
    if (panels[i].age < p->age) p = panels+i;
  p->side = THUMB;
  p->count = n;
  p->age = ++panel_age;
  for (int k = 0; k < n; k++) {
    strcpy(p->path[k], parts[k]->path);
    int full = n == 2 || (n == 3 && !k);
    int right = n == 3 ? k != 0 : k%2;
    Color *dst = p->pixels + right*TILE + (k >= 2 ? TILE*THUMB : 0);
    if (full) {
      for (int y = 0; y < THUMB; y++) {
        Color *src = parts[k]->pixels + y*THUMB + TILE/2;
        for (int x = 0; x < TILE; x++)
          dst[y*THUMB+x] = mix_rgb(src[x],src[x+1],128);
      }
    } else {
      for (int y = 0; y < TILE; y++)
        memcpy(dst+y*THUMB, parts[k]->tile+y*TILE, TILE*sizeof(Color));
    }
  }
  return p;
}
