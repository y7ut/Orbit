// One immutable lookup table per catalog. A rescan may build a separate
// table while the UI is still browsing the previous catalog.
typedef struct {
  const char *path;
  int a, t;
} PathSlot;
struct MixIndex {
  PathSlot *slots;
  size_t mask;
  Track *tracks;
  int count;
  unsigned generation;
};
static MixIndex active_index;
static atomic_uint next_generation;
void mix_index_clear(void) {
  free(active_index.slots);
  active_index = (MixIndex){0};
}
static PathSlot *lookup_path(const MixIndex *idx, const char *path) {
  if (!idx->slots)
    return NULL;
  uint32_t hash = 2166136261u;
  for (const unsigned char *p = (const unsigned char *)path; *p; p++)
    hash = (hash ^ *p) * 16777619u;
  size_t i = hash & idx->mask;
  while (idx->slots[i].path && strcmp(idx->slots[i].path, path))
    i = (i + 1) & idx->mask;
  return &idx->slots[i];
}
static int ensure_index(MixIndex *idx, const Library *catalog) {
  if (idx->generation && idx->tracks == catalog->tracks && idx->count == catalog->total)
    return 1;
  free(idx->slots);
  *idx = (MixIndex){0};
  int n = catalog->total;
  if (n < 0 || (size_t)n > SIZE_MAX / sizeof(PathSlot) / 4)
    return 0;
  size_t cap = 8;
  while (cap < (size_t)n * 2)
    cap *= 2;
  idx->slots = calloc(cap, sizeof *idx->slots);
  if (!idx->slots)
    return 0;
  idx->mask = cap - 1;
  idx->tracks = catalog->tracks;
  idx->count = n;
  idx->generation = atomic_fetch_add(&next_generation, 1) + 1;
  for (int a = 0; a < catalog->count; a++) {
    const Album *album = &catalog->albums[a];
    for (int t = 0; t < album->count; t++) {
      const char *path = catalog->tracks[album->first + t].id;
      PathSlot *slot = lookup_path(idx, path);
      if (!slot->path)
        *slot = (PathSlot){path, a, t};
    }
  }
  return 1;
}
