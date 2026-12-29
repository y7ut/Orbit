#include "orbit.h"
#include <stddef.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"
static Library db;
static unsigned be(unsigned char *p) {
  return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}
static void tag(Track *t) {
  FILE *f = fopen(t->id, "rb");
  unsigned char h[10], v[160];
  if (!f)
    return;
  if (fread(h, 1, 10, f) == 10 && !memcmp(h, "ID3\3", 4))
    for (int i = 0; i < 64 && fread(h, 1, 10, f) == 10; i++) {
      unsigned n = be(h + 4);
      if (!n || n > 10000000)
        break;
      if (!memcmp(h, "TIT2", 4) && n < sizeof v && fread(v, 1, n, f) == n) {
        printf("title=%s raw=", t->title);
        for (unsigned k = 0; k < n; k++)
          printf("%02x", v[k]);
        puts("");
        break;
      }
      if (fseek(f, n, SEEK_CUR))
        break;
    }
  fclose(f);
}
int main(void) {
  FILE *f = fopen("catalog", "rb");
  uint32_t header[4];
  if (!f || fread(header,sizeof header,1,f)!=1 || header[0]!=0x4f524201u ||
      header[1]!=sizeof(Track) || header[2]>header[3] || header[3]>INT32_MAX)
    return 1;
  db.total=header[3];
  db.tracks=calloc(db.total,sizeof *db.tracks);
  if(!db.tracks || fseek(f,header[2]*(sizeof(Album)+128),SEEK_CUR) ||
     fread(db.tracks,sizeof *db.tracks,db.total,f)!=header[3])return 2;
  fclose(f);
  void *dec = dlopen("/usr/lib/libfiio_decoder.so", RTLD_NOW | RTLD_LOCAL);
  if (!dec)
    return 3;
  ((void (*)(void))dlsym(dec, "wzInitAllFileHandle"))();
  __typeof__(&AudioCodecGetPicBytesNew) pic =
      dlsym(dec, "AudioCodecGetPicBytesNew");
  for (int i = 0; i < db.total; i++) {
    Track *t = db.tracks + i;
    if (strstr(t->id, "/七八点/"))
      tag(t);
    if (!strstr(t->id, "/Shiro SAGISU/"))
      continue;
    if (i && !strcmp(t->album, (t - 1)->album))
      continue;
    char *buf = NULL;
    int len = pic(t->id, &buf, 5 * 1024 * 1024), x = 0, y = 0, c;
    if (buf && len > 0)
      stbi_info_from_memory((void *)buf, len, &x, &y, &c);
    printf("M4A bytes=%d dimensions=%dx%d\n", len, x, y);
    free(buf);
    FILE *in = fopen(t->id, "rb");
    if (!in)
      continue;
    unsigned char *p = malloc(4000000);
    size_t n = fread(p, 1, 4000000, in);
    fclose(in);
    for (unsigned k = 4; k + 24 < n; k++)
      if (!memcmp(p + k, "covr", 4) && !memcmp(p + k + 8, "data", 4)) {
        x = y = 0;
        unsigned len = be(p + k + 4);
        if (len > 16 && k + 4ULL + len <= n)
          stbi_info_from_memory(p + k + 20, len - 16, &x, &y, &c);
        printf("covr bytes=%u type=%u dimensions=%dx%d\n", len, be(p + k + 12),
               x, y);
        break;
      }
    free(p);
  }
  return 0;
}
