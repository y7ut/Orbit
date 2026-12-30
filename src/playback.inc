// Match local.c group(): the directory and album tag survive reindexing
// and changes to the first track. Never persist a transient catalog index.
typedef struct {
  char directory[768], album[160];
} AlbumKey;
static AlbumKey remembered;
static int pending_focus;

static AlbumKey album_key(int a) {
  Track *t = track(a, 0);
  AlbumKey key = {0};
  const char *leaf = strrchr(t->id, '/');
  if (leaf)
    memcpy(key.directory, t->id, leaf + 1 - t->id);
  strcpy(key.album, t->album);
  return key;
}
static void save_playback(void) {
  if (silent)
    return;
  FILE *f = fopen("playback.tmp", "wb");
  if (!f)
    return;
  int ok = fprintf(f, "1 %d\n", order) == 4 &&
           fwrite(&remembered, sizeof remembered, 1, f) == 1;
  if (fclose(f) || !ok || rename("playback.tmp", "playback.v1"))
    unlink("playback.tmp");
}
static void remember_album(void) {
  AlbumKey key = album_key(queue);
  if (memcmp(&key, &remembered, sizeof key)) {
    remembered = key;
    save_playback();
  }
}
static void load_playback(void) {
  FILE *f = fopen("playback.v1", "rb");
  if (!f)
    return;
  char header[4];
  AlbumKey key;
  if (fread(header, 1, 4, f) == 4 && header[0] == '1' && header[1] == ' ' &&
      header[2] >= '0' && header[2] <= '3' && header[3] == '\n' &&
      fread(&key, sizeof key, 1, f) == 1 && fgetc(f) == EOF &&
      !key.directory[767] && !key.album[159]) {
    order = header[2] - '0';
    remembered = key;
    pending_focus = !!key.directory[0];
  }
  fclose(f);
}
static void focus_album(int a) {
  browse(ALL_ALBUMS, a);
  speed = 0;
  if (roaming()) {
    for (int i = 0; i < field.count; i++)
      if (field.order[i] == a) {
        field.x = -69.5f - 139.f * i;
        field.y = field.vx = field.vy = 0;
        field.selected = -1;
        field.returning = 0;
        break;
      }
  }
}
static void restore_album(void) {
  if (!pending_focus || !lib.count)
    return;
  for (int a = 0; a < lib.count; a++) {
    AlbumKey key = album_key(a);
    if (!memcmp(&key, &remembered, sizeof key)) {
      focus_album(a);
      pending_focus = 0;
      return;
    }
  }
}
// Resolve the playing album against the current index, even after a rescan.
// Return zero only when natural playback reaches the artist's last track.
static int advance(int dir, int automatic) {
  if (mix_queue >= 0) {
    Mix *m = &mixes.items[mix_queue];
    if (!m->valid)
      return 0;
    int i = mix_pos;
    if (order == 3 && detached) {
      // The gap has no current row. Include its successor in the draw.
      int pick = rand() % m->valid;
      for (i = 0; i < m->count; i++)
        if (m->rows[i].a >= 0 && !pick--)
          break;
    } else if (order == 3)
      i = next(dir, automatic);
    else if (detached || order != 2 || !automatic) {
      i += detached && dir > 0 ? 0 : dir;
      for (;; i += dir) {
        if (!order && automatic && i >= m->count)
          return 0;
        i = wrap(i, m->count);
        if (m->rows[i].a >= 0)
          break;
      }
    }
    int reset = detached;
    detached = 0;
    mix_pos = i;
    begin(m->rows[i].a, m->rows[i].t, reset);
    return 1;
  }
  if (!order && (dir > 0 ? song == length(queue) - 1 : song == 0)) {
    int a = wrap(queue + dir, lib.count);
    if (artist_queue) {
      int id = owner[queue];
      int first = people[id].first, count = people[id].count;
      int slot = 0;
      while (slot < count && albums[first + slot] != queue)
        slot++;
      if (slot == count || (automatic && dir > 0 && slot + 1 == count))
        return 0;
      a = albums[first + wrap(slot + dir, count)];
      if (page >= COVER && !d.down && shelf == DISCOGRAPHY && person == id) {
        browse(DISCOGRAPHY, a);
        speed = 0;
      }
    }
    if (page >= COVER && !d.down && shelf == ALL_ALBUMS)
      focus_album(a);
    begin(a, dir > 0 ? 0 : length(a) - 1, 1);
  } else {
    begin(queue, next(dir, automatic), 0);
  }
  return 1;
}
