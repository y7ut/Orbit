#include "orbit.h"
#include <dirent.h>
#include <stddef.h>
#include <sys/stat.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_MAX_DIMENSIONS 4096
#include "codec.inc"
#include "title.inc"
#include "stock.inc"
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "large.inc"
#include "stb_image.h"
#include <errno.h>

static void metadata(char *path, char *ext) {
  struct MediaInfo *m = NULL;
  __typeof__(&GetAudioMediaInfo) info = dlsym(decoder, "GetAudioMediaInfo");
  int ok = info(path, &m);
  if (!m)
    return;
  if (ok > 0 && m->duration > 0 && m->duration < 86400 && m->channels == 2 &&
      (m->sampleRate == 44100 || m->sampleRate == 48000 ||
       m->sampleRate == 88200 || m->sampleRate == 96000 ||
       m->sampleRate == 176400 || m->sampleRate == 192000)) {
    Track *t = &lib.tracks[lib.total++];
    strcpy(t->id, path);
    char dir[768];
    strcpy(dir, path);
    char *file = strrchr(dir, '/');
    *file++ = 0;
    *strrchr(file, '.') = 0;
    char *album = strrchr(dir, '/');
    if (album) *album++ = 0;
    if (!album || !*album) album = "未知专辑";
    char *artist = strrchr(dir, '/');
#define TAG(field, fallback)                                                   \
  snprintf(t->field, sizeof t->field, "%s",                                    \
           m->field && *m->field ? m->field : fallback)
    TAG(album, album);
    TAG(title, file);
    TAG(artist, artist && artist[1] ? artist + 1 : "未知艺术家");
    snprintf(t->year, sizeof t->year, "%.4s", m->data ? m->data : "");
    strcpy(t->format, !strcasecmp(ext, ".flac")  ? "FLAC"
                      : !strcasecmp(ext, ".mp3") ? "MP3"
                                                 : "M4A");
    t->number = m->track ? atoi(m->track) : 0;
    t->disc = m->disc ? atoi(m->disc) : 0;
    t->bits = m->bit_per_sample;
    t->seconds = m->duration;
    t->rate = m->sampleRate;
    if (lib.total % 100 == 1)
      fprintf(stderr, "scan %d rate=%d duration=%d\n", lib.total, t->rate,
              t->seconds);
  }
  free(m->title);
  free(m->artist);
  free(m->album);
  free(m->style);
  free(m->album_artist);
  free(m->data);
  free(m->disc);
  free(m->track);
  free(m->lrc);
  free(m->cue_sheet);
  free(m);
}
static int group(const Track *a, const Track *b) {
  int i = strrchr(a->id, '/') - a->id, j = strrchr(b->id, '/') - b->id;
  int cmp = strncmp(a->id, b->id, i < j ? i : j);
  return cmp ? cmp : i != j ? i - j : strcmp(a->album, b->album);
}
static int compare(const void *aa, const void *bb) {
  const Track *a = aa, *b = bb;
  int c = group(a, b);
  if (c)
    return c;
  if (a->disc != b->disc)
    return a->disc < b->disc ? -1 : 1;
  if (a->number != b->number)
    return a->number < b->number ? -1 : 1;
  return strcmp(a->id, b->id);
}
static const char *const art_names[] = {"cover.jpg",  "folder.jpg", "cover.png",
                         "front.jpg",  "Cover.png",  "Cover.jpg",
                         "cover.jpeg", "folder.png", NULL};
int mix_artwork(const MixCover *cover, uint32_t *out, const char *dir) {
  for (int k = 0; k < 3; k++) {
    if (!cover->ext[k][0]) continue;
    char path[512];
    snprintf(path, sizeof path, "%s/%s%s", dir, cover->stem, cover->ext[k]);
    struct stat st;
    if (lstat(path, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 ||
        st.st_size > 16 * 1024 * 1024) continue;
    FILE *f = fopen(path, "rb");
    if (!f) continue;
    int w, h, channels, ok = 0;
    if (stbi_info_from_file(f, &w, &h, &channels) && w <= 4096 && h <= 4096) {
      rewind(f);
      if ((long long)w*h <= 5000000) {
        unsigned char *rgb = stbi_load_from_file(f, &w, &h, &channels, 3);
        if (rgb) {
          resize_rgb(out, rgb, w, h);
          free(rgb);
          ok = 1;
        }
      } else if (k == 2) {
        ok = big_png(f, w, h, out);
      } else if (st.st_size <= 5 * 1024 * 1024) {
        unsigned char *data = malloc(st.st_size);
        if (data && fread(data, 1, st.st_size, f) == (size_t)st.st_size) {
          unsigned char *rgb = scaled_jpeg(data, st.st_size, &w, &h);
          if (rgb) {
            resize_rgb(out, rgb, w, h);
            free(rgb);
            ok = 1;
          }
        }
        free(data);
      }
    }
    fclose(f);
    if (ok) return 1;
  }
  return 0;
}
int artwork(Track *t, uint32_t *out) {
  char *bytes = NULL;
  int w, h, c;
  __typeof__(&AudioCodecGetPicBytesNew) pic =
      dlsym(decoder, "AudioCodecGetPicBytesNew");
  int len = pic(t->id, &bytes, 5 * 1024 * 1024);
  unsigned char *rgb = NULL;
  if (bytes && len > 0 && len <= 5 * 1024 * 1024 &&
      stbi_info_from_memory((void *)bytes, len, &w, &h, &c) && w <= 4096 &&
      h <= 4096) {
    if ((long long)w * h <= 5000000)
      rgb = stbi_load_from_memory((void *)bytes, len, &w, &h, &c, 3);
    else
      rgb = scaled_jpeg((void *)bytes, len, &w, &h);
  }
  free(bytes);
  char dir[800];
  strcpy(dir, t->id);
  *strrchr(dir, '/') = 0;
  const char *leaf = strrchr(dir, '/');
  leaf = leaf ? leaf + 1 : dir;
  int disc = !strncasecmp(leaf, "CD", 2) || !strncasecmp(leaf, "Disc", 4);
  for (int level = 0; !rgb && level <= disc; level++) {
    if (level) {
      char *slash = strrchr(dir, '/');
      if (!slash || slash - dir <= 17)
        break;
      *slash = 0;
    }
    for (int i = 0; !rgb && art_names[i]; i++) {
      char path[840];
      snprintf(path, sizeof path, "%s/%s", dir, art_names[i]);
      if (!stbi_info(path, &w, &h, &c) || w > 4096 || h > 4096)
        continue;
      if ((long long)w * h <= 5000000)
        rgb = stbi_load(path, &w, &h, &c, 3);
      else {
        FILE *f = fopen(path, "rb");
        if (!f)
          continue;
        int ok = big_png(f, w, h, out);
        fclose(f);
        if (ok)
          return 1;
      }
    }
  }
  if (!rgb)
    return 0;
  resize_rgb(out,rgb,w,h);
  free(rgb);
  return 1;
}
#include "catalog.inc"
static int lyrics(Track *t, char *buf, int size) {
  char path[778];
  strcpy(path, t->id);
  strcpy(strrchr(path, '.'), ".lrc");
  FILE *f = fopen(path, "rb");
  if (!f)
    return 0;
  int n = fread(buf, 1, size - 1, f);
  fclose(f);
  buf[n] = 0;
  return n;
}
static int open_local(Track *t) {
  __typeof__(&AudioCodecOpen) open = dlsym(decoder, "AudioCodecOpen");
  return open(t->id, NULL, NULL, 0);
}
Provider local = {"本地音乐", index_music, catalog, open_local,
                  NULL,       NULL,        NULL,    lyrics};
