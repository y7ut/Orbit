#include "playlists.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>

#include "mixindex.inc"

#define ROOT "/tmp/sdcard/"
#define MAX_FILE (4u * 1024 * 1024)
// Retain the original display order on upgraded cards. Only the first is created.
static const char *const pinned[] = {"我的收藏.m3u8", "深夜驾驶.m3u8",
                                 "上班通勤.m3u8"};
static void dispose(Mix *m) {
  if (!m->refs || atomic_fetch_sub(m->refs, 1) == 1) {
    free(m->refs);
    free(m->raw);
    free(m->rows);
  }
  *m = (Mix){0};
}
void mixes_free(Mixes *s) {
  for (int i = 0; i < s->count; i++)
    dispose(&s->items[i]);
  free(s->items);
  *s = (Mixes){0};
}
static int utf8(const unsigned char *p, size_t size) {
  const unsigned char *end = p + size;
  while (p < end) {
    unsigned c = *p++;
    if (!c)
      return 0;
    if (c < 128)
      continue;
    if (c < 194 || c > 244)
      return 0;
    int n = c < 224 ? 1 : c < 240 ? 2 : 3;
    if (end - p < n || (c == 224 && *p < 160) || (c == 237 && *p >= 160) ||
        (c == 240 && *p < 144) || (c == 244 && *p >= 144))
      return 0;
    while (n--)
      if ((*p++ & 192) != 128)
        return 0;
  }
  return 1;
}
// Resolve relative to the card's Playlists directory. Never open a path
// supplied by a playlist.
static void resolve(const MixIndex *idx, MixRow *r, const char *line, size_t n) {
  r->a = -1;
  if (n >= 1024)
    return;
  char buf[1024], path[1024] = ROOT "Playlists";
  memcpy(buf, line, n);
  buf[n] = 0;
  for (char *p = buf; *p; p++)
    if (*p == '\\')
      *p = '/';
  char *p = buf;
  if (!strncmp(p, ROOT, strlen(ROOT)))
    p += strlen(ROOT) - 1;
  if (*p == '/')
    path[strlen(ROOT) - 1] = 0;
  char *save;
  for (char *part = strtok_r(p, "/", &save); part;
       part = strtok_r(NULL, "/", &save)) {
    if (!strcmp(part, "."))
      continue;
    if (!strcmp(part, "..")) {
      if (strlen(path) < strlen(ROOT))
        return;
      *strrchr(path, '/') = 0;
    } else {
      if (strlen(path) + strlen(part) + 2 > sizeof path)
        return;
      strcat(path, "/");
      strcat(path, part);
    }
  }
  PathSlot *slot = lookup_path(idx, path);
  if (slot && slot->path) {
    r->a = slot->a;
    r->t = slot->t;
  }
}
static int parse(const MixIndex *idx, Mix *m) {
  m->refs = malloc(sizeof *m->refs);
  if (!m->refs)
    return 0;
  atomic_init(m->refs, 1);
  m->generation = idx->generation;
  if (!utf8((unsigned char *)m->raw, m->bytes))
    return 0;
  size_t i = !strncmp(m->raw, "\xef\xbb\xbf", 3) ? 3 : 0, info = 0,
         info_end = 0;
  int cap = 0;
  while (i < m->bytes) {
    size_t start = i;
    while (i < m->bytes && m->raw[i] != '\n' && m->raw[i] != '\r')
      i++;
    size_t len = i - start;
    if (m->raw[i] == '\r')
      i++;
    if (m->raw[i] == '\n')
      i++;
    char *line = m->raw + start;
    if (!len)
      continue;
    if (*line == '#') {
      if (!strncmp(line, "#EXTINF:", 8)) {
        info = start;
        info_end = i;
      }
      continue;
    }
    if (m->count == cap) {
      if (cap >= 65536)
        return 0;
      cap = cap ? cap * 2 : 16;
      MixRow *rows = realloc(m->rows, sizeof *rows * cap);
      if (!rows)
        return 0;
      m->rows = rows;
    }
    MixRow *r = &m->rows[m->count++];
    *r = (MixRow){.start = start, .end = i, .info = info, .info_end = info_end};
    info = info_end = 0;
    resolve(idx, r, line, len);
    if (r->a < 0)
      continue;
    m->valid++;
    int k = 0;
    while (k < m->tiles && m->art[k] != r->a)
      k++;
    if (k == m->tiles && k < 4)
      m->art[m->tiles++] = r->a;
  }
  return 1;
}
static int read_mix(Mix *m, const char *path) {
  int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
  if (fd < 0)
    return 0;
  struct stat st;
  int ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size >= 0 &&
           (unsigned long)st.st_size <= MAX_FILE;
  if (ok) {
    m->bytes = st.st_size;
    m->raw = calloc(m->bytes + 1, 1);
    ok = m->raw && read(fd, m->raw, m->bytes + 1) == (ssize_t)m->bytes;
  }
  close(fd);
  return ok;
}
static int cmp(const void *x, const void *y) {
  const Mix *a = x, *b = y;
  for (size_t i = 0; i < sizeof pinned / sizeof *pinned; i++) {
    int diff =
        (!strcmp(pinned[i], b->file)) - (!strcmp(pinned[i], a->file));
    if (diff)
      return diff;
  }
  return strcmp(a->file, b->file);
}
// Immutable parsed rows are shared by the active UI and pending refresh.
// Replacing one entry only drops that entry's reference.
int mixes_snapshot(Mixes *out, const Mixes *src) {
  *out = (Mixes){0};
  if (!src->count)
    return 1;
  out->items = calloc(src->count, sizeof(Mix));
  if (!out->items)
    return 0;
  out->count = src->count;
  for (int i = 0; i < src->count; i++) {
    out->items[i] = src->items[i];
    atomic_fetch_add(out->items[i].refs, 1);
  }
  return 1;
}
static int playlist_name(const char *name) {
  size_t n = strlen(name);
  return n > 5 && n <= 255 && strncmp(name, "._", 2) &&
         !strcasecmp(name + n - 5, ".m3u8");
}
static int resolve_mix(const MixIndex *idx, Mix *m, const Mixes *cache) {
  const Mix *old = cache->count ? bsearch(m, cache->items, cache->count,
                                         sizeof(Mix), cmp) : NULL;
  if (old) {
    m->visited = old->visited;
    m->saved_scroll = old->saved_scroll;
  }
  if (old && old->generation == idx->generation && m->bytes == old->bytes &&
      !memcmp(m->raw, old->raw, m->bytes)) {
    free(m->raw);
    *m = *old;
    atomic_fetch_add(m->refs, 1);
    return 1;
  }
  return parse(idx, m);
}
// Fingerprint the entry viewport on the playlist worker. Bound the total
// read, keeping larger collections lazy. Beyond the budget retain the
// per-load key so same-size edits on coarse-timestamp cards still refresh.
static void cover_identity(MixCover *c, const char *dir, size_t *budget) {
  if (!c->key[0] || !*budget) return;
  uint64_t h = 1469598103934665603ULL;
  unsigned char buf[16384];
  for (int k = 0; k < 3; k++) {
    if (!c->ext[k][0]) continue;
    char path[1024];
    snprintf(path, sizeof path, "%s/%s%s", dir, c->stem, c->ext[k]);
    struct stat st;
    if (lstat(path, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 ||
        (uint64_t)st.st_size > *budget) return;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    size_t left = st.st_size;
    *budget -= left;
    h = (h ^ left ^ ((uint64_t)k << 40)) * 1099511628211ULL;
    while (left) {
      size_t n = left < sizeof buf ? left : sizeof buf;
      if (fread(buf, 1, n, f) != n) break;
      for (size_t i = 0; i < n; i++) h = (h ^ buf[i]) * 1099511628211ULL;
      left -= n;
    }
    int ok = !left && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok) return;
  }
  snprintf(c->key, sizeof c->key, "image-%016llx", (unsigned long long)h);
}
static void find_covers(Mixes *s, DIR *d) {
  static atomic_uint serial;
  for (int i = 0; i < s->count; i++)
    s->items[i].cover = (MixCover){0};
  rewinddir(d);
  struct dirent *e;
  while ((e = readdir(d))) {
    const char *name = e->d_name, *dot = strrchr(name, '.');
    if (!dot || !strncmp(name, "._", 2)) continue;
    int k = !strcasecmp(dot, ".jpg") ? 0 : !strcasecmp(dot, ".jpeg") ? 1 :
            !strcasecmp(dot, ".png") ? 2 : -1;
    if (k < 0) continue;
    size_t n = dot - name;
    if (!n || n > 250) continue;
    for (int i = 0; i < s->count; i++) {
      Mix *m = s->items+i;
      if (strncmp(name, m->name, n) || m->name[n]) continue;
      MixCover *c = &m->cover;
      if (!c->key[0]) {
        snprintf(c->key, sizeof c->key, "mix-%u", atomic_fetch_add(&serial, 1));
        strcpy(c->stem, m->name);
      }
      strcpy(c->ext[k], dot);
    }
  }
}
static int load_for(MixIndex *idx, const Library *catalog, Mixes *dest, const char *dir) {
  char path[1024];
  if (strlen(dir) > 700 || !ensure_index(idx, catalog)) {
    mixes_free(dest);
    return 0;
  }
  int ok = 1;
  if (!mkdir(dir, 0755)) {
    snprintf(path, sizeof path, "%s/%s", dir, pinned[0]);
    int fd = open(path, O_CREAT | O_WRONLY | O_EXCL, 0644);
    ok = fd >= 0 && !close(fd);
  }
  DIR *d = opendir(dir);
  if (!d) {
    mixes_free(dest);
    return 0;
  }
  Mixes s = {0};
  struct dirent *e;
  while ((e = readdir(d))) {
    size_t n = strlen(e->d_name);
    if (!playlist_name(e->d_name))
      continue;
    Mix m = {0};
    memcpy(m.file, e->d_name, n);
    memcpy(m.name, e->d_name, n - 5);
    snprintf(path, sizeof path, "%s/%s", dir, m.file);
    if (!read_mix(&m, path) || !resolve_mix(idx, &m, dest)) {
      dispose(&m);
      ok = 0;
      continue;
    }
    Mix *next = realloc(s.items, (s.count + 1) * sizeof(Mix));
    if (!next) {
      dispose(&m);
      ok = 0;
      break;
    }
    s.items = next;
    s.items[s.count++] = m;
  }
  find_covers(&s, d);
  closedir(d);
  if (s.count > 1)
    qsort(s.items, s.count, sizeof(Mix), cmp);
  size_t budget = 4u * 1024 * 1024;
  for (int i = 0; i < s.count && i < 3; i++)
    cover_identity(&s.items[i == 2 ? s.count-1 : i].cover, dir, &budget);
  mixes_free(dest);
  *dest = s;
  return ok;
}
static int matches_disk(const Mix *m, const char *path) {
  Mix check = {0};
  int ok = read_mix(&check, path) && check.bytes == m->bytes &&
           !memcmp(check.raw, m->raw, m->bytes);
  dispose(&check);
  return ok;
}
static int current_for(const MixIndex *idx, const Mixes *s, const char *dir) {
  DIR *d = opendir(dir);
  if (!d)
    return 0;
  int count = 0;
  struct dirent *entry;
  while ((entry = readdir(d)))
    if (playlist_name(entry->d_name))
      count++;
  closedir(d);
  if (count != s->count)
    return 0;
  for (int i = 0; i < count; i++) {
    const Mix *m = &s->items[i];
    char path[1024];
    if (m->generation != idx->generation ||
        snprintf(path, sizeof path, "%s/%s", dir, m->file) >= (int)sizeof path ||
        !matches_disk(m, path))
      return 0;
  }
  return 1;
}
int mixes_load(Mixes *dest, const char *dir) {
  return load_for(&active_index, &lib, dest, dir);
}
int mixes_current(const Mixes *s, const char *dir) {
  return current_for(&active_index, s, dir);
}
void mix_stage_finish(MixIndex *idx, int publish) {
  if (!idx)
    return;
  if (publish) {
    mix_index_clear();
    active_index = *idx;
  } else
    free(idx->slots);
  free(idx);
}
MixIndex *mix_stage(Mixes *out, const char *dir, const Library *catalog) {
  MixIndex *idx = calloc(1, sizeof *idx);
  if (idx && load_for(idx, catalog, out, dir) && current_for(idx, out, dir))
    return idx;
  mixes_free(out);
  mix_stage_finish(idx, 0);
  return NULL;
}
// Keep comments, line endings and missing entries byte-for-byte. Only detach
// the selected occurrence and its own EXTINF record.
int mix_edit(Mix *m, const char *dir, int remove_row, int a, int t) {
  char path[1024], tmp[1024];
  if (strlen(dir) > 700 || !ensure_index(&active_index, &lib))
    return 0;
  snprintf(path, sizeof path, "%s/%s", dir, m->file);
  snprintf(tmp, sizeof tmp, "%s/.orbit-XXXXXX", dir);
  Mix out = {0};
  int ok = matches_disk(m, path);
  if (!ok || m->generation != active_index.generation)
    return 0;
  out.cover = m->cover;
  out.visited = m->visited;
  out.saved_scroll = m->saved_scroll;
  strcpy(out.file, m->file);
  strcpy(out.name, m->name);
  size_t size = m->bytes;
  if (remove_row < 0) {
    if (a < 0 || a >= lib.count || t >= lib.albums[a].count)
      return 0;
    size += 12;
    for (int i = 0; i < lib.albums[a].count; i++)
      if (t < 0 || i == t) {
        const char *id = lib.tracks[lib.albums[a].first + i].id;
        if (strncmp(id, ROOT, strlen(ROOT)) || strpbrk(id, "\r\n\\") ||
            (size += strlen(id) + 4) > MAX_FILE)
          return 0;
      }
  } else if (remove_row >= m->count)
    return 0;
  out.raw = calloc(size + 1, 1);
  if (!out.raw)
    return 0;
  if (remove_row >= 0) {
    MixRow r = m->rows[remove_row];
    memcpy(out.raw, m->raw, r.info);
    memcpy(out.raw + r.info, m->raw + r.info_end, r.start - r.info_end);
    size_t pos = r.info + r.start - r.info_end;
    memcpy(out.raw + pos, m->raw + r.end, m->bytes - r.end);
    out.bytes = pos + m->bytes - r.end;
  } else {
    memcpy(out.raw, m->raw, m->bytes);
    out.bytes = m->bytes;
    if (!out.bytes)
      out.bytes = snprintf(out.raw, size + 1, "#EXTM3U\n");
    else if (out.raw[out.bytes - 1] != '\n')
      out.raw[out.bytes++] = '\n';
    for (int i = 0; i < lib.albums[a].count; i++)
      if (t < 0 || i == t)
        out.bytes +=
            snprintf(out.raw + out.bytes, size + 1 - out.bytes, "../%s\n",
                     lib.tracks[lib.albums[a].first + i].id + strlen(ROOT));
  }
  if (out.bytes > MAX_FILE || !parse(&active_index, &out))
    goto fail;
  int fd = mkstemp(tmp);
  if (fd < 0)
    goto fail;
  ok = write(fd, out.raw, out.bytes) == (ssize_t)out.bytes && !fsync(fd);
  if (close(fd) || !ok || !matches_disk(m, path) || rename(tmp, path)) {
    unlink(tmp);
    goto fail;
  }
  dispose(m);
  *m = out;
  return 1;
fail:
  dispose(&out);
  return 0;
}

// Queue indices are safe to reuse only when both row order and availability
// survive the reload. Album numbers can change during catalog replacement.
static size_t path_size(const Mix *m, int i) {
  const MixRow *r = &m->rows[i];
  size_t end = r->end;
  while (end > r->start && (m->raw[end-1] == '\r' || m->raw[end-1] == '\n'))
    end--;
  return end - r->start;
}
static int same_path(const Mix *a, int i, const Mix *b, int j) {
  if (i < 0 || j < 0 || i >= a->count || j >= b->count)
    return 0;
  size_t n = path_size(a, i);
  return n == path_size(b, j) &&
         !memcmp(a->raw + a->rows[i].start, b->raw + b->rows[j].start, n);
}
int mix_same_rows(const Mix *a, const Mix *b) {
  if (a->refs && a->refs == b->refs)
    return 1;
  if (a->count != b->count)
    return 0;
  for (int i = 0; i < a->count; i++)
    if ((a->rows[i].a < 0) != (b->rows[i].a < 0) || !same_path(a, i, b, i))
      return 0;
  return 1;
}
// Match the playing path through the new catalog. A unique neighborhood
// outranks ordinal position. Never guess after an ambiguous deletion.
int mix_restore(const Mix *old, int at, const Mix *m, int a, int t) {
  if (at < 0 || at >= old->count || a < 0)
    return -1;
  MixRow r = old->rows[at];
  int ordinal = 0, before = 0, after = 0, nth = -1;
  int best = -1, score = 0, tied = 0;
  for (int i = 0; i < old->count; i++)
    if (old->rows[i].a == r.a && old->rows[i].t == r.t) {
      before++;
      ordinal += i < at;
    }
  for (int i = 0; i < m->count; i++) {
    if (m->rows[i].a != a || m->rows[i].t != t)
      continue;
    if (after++ == ordinal)
      nth = i;
    int hits = same_path(old, at-1, m, i-1) + same_path(old, at+1, m, i+1);
    if (hits > score) {
      best = i;
      score = hits;
      tied = 0;
    } else if (hits == score)
      tied = 1;
  }
  if (score && !tied)
    return best;
  return before == after ? nth : -1;
}
