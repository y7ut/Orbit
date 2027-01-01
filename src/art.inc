#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include "resize.h"
#define PIXELS (MASTER * MASTER)
#define MIB 1048576ULL
#define VERSION 0x4f410001
typedef struct {
  unsigned magic;
  Color bg, fg, pixels[PIXELS];
} Image;
typedef struct {
  char path[48];
  int age;
  Image image;
} Art;
// Two displayed masters, one completed slot and one decode in progress.
// UI and worker never access the same pixels until the locked handoff.
static Art storage[4], *pool[2] = {storage,storage+1}, fallback;
static Art *completed = storage+2;
static Art *incoming = storage+3;

// Keep small previews for recent covers when reversing direction.
typedef struct {
  char path[48];
  int failed;
  Color bg;
  Color pixels[THUMB * THUMB], tile[TILE*TILE];
} Preview;
#define PREVIEW_COUNT 16
static Preview preview_storage[PREVIEW_COUNT], *previews[PREVIEW_COUNT], staging[2];
#include "squares.inc"
static void init_previews(void) {
  init_squares();
  for (int i=0; i<PREVIEW_COUNT; i++) previews[i]=preview_storage+i;
}
static Preview *decoding = staging, *available_preview = staging+1;
static unsigned preview_age[PREVIEW_COUNT], preview_tick;
#include "collage.inc"
static int tick, frame_time, moving, transition, last_theme;
// Bounded palette cache, independent of the number of library entries.
#define SWATCH_SLOTS 512
static struct {
  char path[48];
  Color bg;
} swatches[SWATCH_SLOTS];
static int swatch_slot;
static pthread_t worker;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
typedef struct {
  Track t;
  MixCover custom;
  int square;
  char path[48];
} Job;
// Three visible sleeves plus one adjacent four-way collage.
#define ART_JOBS 16
static Job jobs[ART_JOBS];
static char wanted[ART_JOBS][48];
static int nwanted;
static int accept_loading, accept_completed, cache_changed;
static int njobs, running, ending, done, clear, resize;
static char loading[48];
atomic_int limit_mb = 128, used_kb, free_mb, cache_error, cache_busy;
static float channel(unsigned c) {
  float v = (c & 255) / 255.f;
  return v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f);
}
static float light(Color c) {
  return .2126f * channel(c >> 16) + .7152f * channel(c >> 8) +
         .0722f * channel(c);
}
static float contrast(Color a, Color b) {
  float x = light(a) + .05f, y = light(b) + .05f;
  return x > y ? x / y : y / x;
}
#include "theme.inc"
static void palette(Image *a) {
  struct Bin {
    int n, w, r, g, b;
  } bins[512] = {0};
  int colorful = 0;
  for (int y = 2; y < 360; y += 5)
    for (int x = 2; x < 360; x += 5) {
      Color c = a->pixels[(y*MASTER/360)*MASTER + x*MASTER/360];
      int r = c >> 16, g = (c >> 8) & 255, b = c & 255;
      int weight = (x < 48 || y < 48 || x >= 312 || y >= 312) ? 3 : 1;
      struct Bin *p = bins + ((r >> 5) * 64 + (g >> 5) * 8 + (b >> 5));
      p->n++;
      p->w += weight;
      p->r += r;
      p->g += g;
      p->b += b;
      if (abs(r - g) + abs(g - b) + abs(b - r) > 84)
        colorful++;
    }
  int best = -1;
  Color base = 0;
  for (int i = 0; i < 512; i++) {
    struct Bin p = bins[i];
    if (!p.n)
      continue;
    int r = p.r / p.n, g = p.g / p.n, b = p.b / p.n;
    int chroma = (abs(r - g) + abs(g - b) + abs(b - r)) / 2;
    int score = p.w;
    if (colorful > 600 && chroma > 42 && p.n > 240)
      score += p.n * 3;
    if (colorful > 600 && r + g + b > 690 && chroma < 30)
      score /= 4;
    if (score <= best)
      continue;
    best = score;
    int grey = (54 * r + 183 * g + 19 * b) / 256;
    base = blend(r << 16 | g << 8 | b, grey * 0x10101,
                 chroma > 100 ? (chroma - 100) * 2 / 3 : 0);
  }
  separate(a, base);
  a->magic = VERSION;
}
// Only files with Orbit's exact name, size and header are eligible for
// eviction.
typedef struct {
  char path[48];
  time_t at;
} Entry;
static Entry entries[1100];
static int num;
static int older(const void *a, const void *b) {
  time_t x = ((Entry *)a)->at, y = ((Entry *)b)->at;
  return (x > y) - (x < y);
}
static void usage(void) {
  struct statvfs v;
  free_mb =
      statvfs(".", &v) ? 0 : (int)((uint64_t)v.f_bavail * v.f_frsize / MIB);
  used_kb = (uint64_t)num * sizeof(Image) / 1024;
}
static void inventory(void) {
  num = 0;
  DIR *d = opendir("art41");
  if (d) {
    struct dirent *e;
    while (num < 1100 && (e = readdir(d))) {
      if (strspn(e->d_name, "0123456789abcdef") != 16 ||
          strcmp(e->d_name + 16, ".o3"))
        continue;
      Entry *p = entries + num;
      strcpy(p->path, "art41/");
      strcat(p->path, e->d_name);
      struct stat s;
      if (lstat(p->path, &s) || !S_ISREG(s.st_mode) ||
          s.st_size != sizeof(Image))
        continue;
      FILE *f = fopen(p->path, "rb");
      unsigned magic = 0;
      if (f) {
        fread(&magic, sizeof magic, 1, f);
        fclose(f);
      }
      if (magic == VERSION) {
        p->at = s.st_mtime;
        num++;
      }
    }
    closedir(d);
  }
  usage();
}
static int trim(int extra, int cap) {
  if ((num + extra) * sizeof(Image) > cap * MIB)
    qsort(entries, num, sizeof(Entry), older);
  while (num && (num + extra) * sizeof(Image) > cap * MIB) {
    if (unlink(entries[0].path)) {
      cache_error = 1;
      return 0;
    }
    num--;
    memmove(entries, entries + 1, num * sizeof(Entry));
  }
  usage();
  return num < 1100;
}
static void obtain(Job *j) {
  Image *a = &incoming->image;
  // Keep v4 library keys stable and use a separate high-resolution cache.
  char file[48];
  strcpy(file, j->path);
  memcpy(file,"art41",5);
  strcpy(incoming->path, j->path);
  decoding->failed = 0;
  if (j->custom.key[0]) {
    if (mix_artwork(&j->custom, a->pixels, silent ? "Playlists" : "/tmp/sdcard/Playlists"))
      palette(a);
    else {
      decoding->failed = 1;
      *a = fallback.image;
    }
    decoding->bg = a->bg;
    return;
  }
  for (int i = 0; i < num; i++)
    if (!strcmp(file, entries[i].path)) {
      FILE *f = fopen(file, "rb");
      int ok = f && fread(a, sizeof *a, 1, f);
      if (f)
        fclose(f);
      if (ok && a->magic == VERSION) {
        entries[i].at = time(NULL);
        return;
      }
    }
  if (!artwork(&j->t, a->pixels)) {
    *a = fallback.image;
    return;
  }
  palette(a);
  if (!limit_mb || !trim(1, limit_mb) || free_mb < 4 ||
      access(file, F_OK) == 0)
    return;
  mkdir("art41", 0755);
  FILE *f = fopen("art41/work.tmp", "wb");
  if (!f) {
    cache_error = 1;
    return;
  }
  int ok = fwrite(a, sizeof *a, 1, f);
  if (fclose(f) || !ok || rename("art41/work.tmp", file)) {
    cache_error = 1;
    unlink("art41/work.tmp");
    return;
  }
  strcpy(entries[num].path, file);
  entries[num++].at = time(NULL);
  usage();
}
static void *work(void *unused) {
  (void)unused;
  nice(12);
  inventory();
  trim(0, limit_mb);
  pthread_mutex_lock(&lock);
  while (!ending || clear || resize) {
    if (clear || resize) {
      int erase = clear, save = resize, cap = limit_mb;
      clear = resize = done = 0;
      loading[0] = 0;
      cache_error = 0;
      pthread_mutex_unlock(&lock);
      trim(0, erase ? 0 : cap);
      if (save) {
        FILE *f = fopen("capacity.tmp", "w");
        if (!f)
          cache_error = 1;
        else {
          int ok = fprintf(f, "%d\n", cap);
          if (fclose(f) || ok < 0 || rename("capacity.tmp", "capacity"))
            cache_error = 1;
        }
      }
      pthread_mutex_lock(&lock);
      cache_busy = clear || resize;
      cache_changed = 1;
      continue;
    }
    if (!njobs) {
      pthread_cond_wait(&wake, &lock);
      continue;
    }
    Job j = jobs[0];
    memmove(jobs, jobs + 1, --njobs * sizeof(Job));
    strcpy(loading, j.path);
    accept_loading = 1;
    pthread_mutex_unlock(&lock);
    obtain(&j);
    strcpy(decoding->path, j.path);
    if (j.square)
      grid_preview(decoding->pixels,incoming->image.pixels);
    else {
      Box filter={0};
      for(int y=0;y<MASTER;y++)
        area_row(&filter,decoding->pixels,THUMB,MASTER,y,NULL,0,incoming->image.pixels+y*MASTER);
    }
    for(int y=0;y<TILE;y++)for(int x=0;x<TILE;x++){
      Color *p=decoding->pixels+(2*y)*THUMB+2*x;
      decoding->tile[y*TILE+x]=mix_rgb(mix_rgb(p[0],p[1],128),mix_rgb(p[THUMB],p[THUMB+1],128),128);
    }
    building->path[0] = 0;
    if (j.square) resize_square(building,decoding);
    pthread_mutex_lock(&lock);
    while (done && !ending && !clear && !resize)
      pthread_cond_wait(&wake,&lock);
    loading[0] = 0;
    if (!accept_loading || ending || clear || resize) continue;
    Art *swap = completed;
    completed = incoming;
    incoming = swap;
    Preview *small = available_preview;
    available_preview = decoding;
    decoding = small;
    Square *old = finished_square;
    finished_square = building;
    building = old;
    done = accept_completed = 1;
  }
  pthread_mutex_unlock(&lock);
  return NULL;
}
void art_start(void) {
  init_previews();
  FILE *f = fopen("capacity", "r");
  int n;
  if (f) {
    if (fscanf(f, "%d", &n) == 1 &&
        (n == 0 || n == 64 || n == 128 || n == 256 || n == 512))
      limit_mb = n;
    fclose(f);
  }
  for (int i = 0; i < PIXELS; i++) {
    int x = (i % MASTER)*360/MASTER - 180, y = (i / MASTER)*360/MASTER - 180, r = sqrtf(x * x + y * y);
    fallback.image.pixels[i] =
        r < 9     ? 0x16151a
        : r < 52  ? 0xff7455
        : r < 152 ? blend(0x131324, 0x656784, (r % 4) * 15 + abs(x) / 3)
                  : 0x343444;
  }
  fallback.image.bg = 0x343444;
  fallback.image.fg = 0xfffdf9;
  running = !pthread_create(&worker, NULL, work, NULL);
}
void art_stop(void) {
  if (!running)
    return;
  pthread_mutex_lock(&lock);
  ending = 1;
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
  pthread_join(worker, NULL);
  running = 0;
}
static void invalidate_art(void) {
  for (int i=0; i<SQUARE_COUNT; i++) squares[i]->used = 0;
  for (int i = 0; i < PANELS; i++) panels[i].count = 0;
  for (int i = 0; i < PREVIEW_COUNT; i++) previews[i]->path[0] = 0;
  for (int i = 0; i < 2; i++) pool[i]->age = 0;
  memset(swatches, 0, sizeof swatches);
  accept_completed = accept_loading = 0;
  nwanted = njobs = 0;
}
void manage_art(int cap) {
  if (!running) {
    cache_error = 1;
    return;
  }
  pthread_mutex_lock(&lock);
  if (cap < 0)
    clear = 1;
  else {
    limit_mb = cap;
    resize = 1;
  }
  if (cap <= 0) invalidate_art();
  cache_busy = 1;
  njobs = 0;
  pthread_cond_signal(&wake);
  pthread_mutex_unlock(&lock);
}
int art_poll(void) {
  pthread_mutex_lock(&lock);
  int changed = cache_changed;
  cache_changed = 0;
  if (done && !accept_completed) {
    done = 0;
    pthread_cond_signal(&wake);
    changed = 1;
  }
  if (done) {
    int oldest = 0;
    for (int i = 1; i < 2; i++)
      if (pool[i]->age < pool[oldest]->age) oldest = i;
    // Swap ownership under the worker lock instead of copying a MiB per miss.
    Art *a = completed;
    completed = pool[oldest];
    pool[oldest] = a;
    int id = 0;
    while (id < SWATCH_SLOTS && strcmp(swatches[id].path, a->path))
      id++;
    if (id == SWATCH_SLOTS)
      id = swatch_slot++ % SWATCH_SLOTS;
    strcpy(swatches[id].path, a->path);
    swatches[id].bg = a->image.bg;
    int dest = 0;
    for (int i = 0; i < PREVIEW_COUNT; i++) {
      if (!strcmp(previews[i]->path,a->path)) { dest=i; break; }
      if (preview_age[i] < preview_age[dest]) dest=i;
    }
    Preview *retired = previews[dest];
    previews[dest] = available_preview;
    available_preview = retired;
    preview_age[dest] = ++preview_tick;
    publish_square();
    a->age = ++tick;
    done = 0;
    changed = 1;
    pthread_cond_signal(&wake);
  }
  pthread_mutex_unlock(&lock);
  return changed || transition;
}
void art_frame(int ms, int fast) {
  frame_time = ms;
  moving = fast;
  transition = 0;
  nwanted = 0;
  pthread_mutex_lock(&lock);
  accept_completed = accept_loading = 0;
  njobs = 0;
  pthread_mutex_unlock(&lock);
}
static Preview *preview_for(int id) {
  for (int i = 0; i < PREVIEW_COUNT; i++)
    if (!strcmp(previews[i]->path,lib.albums[id].art)) {
      preview_age[i] = ++preview_tick;
      return previews[i];
    }
  return NULL;
}
static void enqueue_image(int id, int square, const MixCover *custom) {
  if (!running || cache_busy || nwanted == ART_JOBS) return;
  const char *path = custom ? custom->key : lib.albums[id].art;
  for (int i = 0; i < nwanted; i++)
    if (!strcmp(path,wanted[i])) return;
  strcpy(wanted[nwanted++], path);
  pthread_mutex_lock(&lock);
  if (done && !strcmp(path,completed->path)) accept_completed = 1;
  else if (!strcmp(path,loading)) accept_loading = 1;
  else {
    Job *j = jobs + njobs++;
    j->square = square;
    if (custom) j->custom = *custom;
    else {
      j->custom.key[0] = 0;
      j->t = lib.tracks[lib.albums[id].first];
    }
    strcpy(j->path,path);
    pthread_cond_signal(&wake);
  }
  pthread_mutex_unlock(&lock);
}
static void request_image(int id, int square) { enqueue_image(id, square, NULL); }
// Only missing or rejected images may fall back to album artwork.
static Preview *custom_preview(const MixCover *c, int *pending) {
  *pending = 0;
  if (!c->key[0] || !running) return NULL;
  for (int i = 0; i < PREVIEW_COUNT; i++)
    if (!strcmp(previews[i]->path, c->key)) {
      preview_age[i] = ++preview_tick;
      return previews[i]->failed ? NULL : previews[i];
    }
  enqueue_image(-1, 0, c);
  *pending = 1;
  return NULL;
}
static void request_art(int id) { request_image(id,0); }
void prime_square(int id) {
  if (!square_for(id)) request_image(id,1);
}
// Only fill a whole library when it fits. Submit one spare request at a
// time and let the next frame replace it if the user starts moving.
void warm_squares(void) {
  static int cursor;
  if (nwanted || lib.count > SQUARE_COUNT) return;
  for (int i=0; i<lib.count; i++) {
    if (cursor >= lib.count) cursor = 0;
    if (!square_for(cursor)) {
      request_image(cursor,1);
      return;
    }
    cursor++;
  }
}
static Image *art(int id) {
  for (int i = 0; i < 2; i++)
    if (pool[i]->age && !strcmp(pool[i]->path,lib.albums[id].art)) {
      pool[i]->age = ++tick;
      return &pool[i]->image;
    }
  request_art(id);
  return &fallback.image;
}
void prime_art(const int *ids, int count) {
  int n = count > 4 ? 4 : count;
  if (n > 1 && panel_find(ids,n)) return;
  for (int i = 0; i < n; i++)
    if (!preview_for(ids[i])) request_art(ids[i]);
}
static Color swatch(int id, Color previous) {
  if(id<0)return 0x151517;
  for (int i = 0; i < SWATCH_SLOTS; i++)
    if (!strcmp(lib.albums[id].art, swatches[i].path))
      return swatches[i].bg;
  Image *im = art(id);
  return im == &fallback.image ? previous : im->bg;
}
static void fill_theme(Color desired) {
  int dt = frame_time - last_theme;
  last_theme = frame_time;
  float tau = moving ? 105 : 55;
  float weight = 1 - expf(-fminf(48, fmaxf(1, dt)) / tau);
  Color mid = mix_lab(paper, desired, weight);
  if (mid == paper || dt <= 0)
    mid = desired;
  paper = mid;
  transition = paper != desired;
  ink = foreground(paper);
  if (contrast(paper, ink) < 4.5f)
    ink = light(paper) > .179f ? 0 : 0xffffff;
  for (int i = 0; i < SIZE*SIZE; i++)
    screen[i] = paper;
}
void wall_background(int id, int neighbor, float offset) {
  Color c = swatch(id, paper);
  if (offset != 0 && neighbor != id) {
    c = mix_lab(c, swatch(neighbor, c), fabsf(offset));
  }
  fill_theme(c);
}
void background(int album) {
  fill_theme(album < 0 ? 0x151517 : swatch(album, paper));
}
