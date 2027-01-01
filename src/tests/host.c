#include "draw.h"
#include "local.c"
#include <assert.h>
Library lib;
int silent = 1;
void *decoder;
Color ink, paper, screen[360 * 360];
#include "blend.inc"

#include "art.inc"
#include "tests/collage.inc"
#include "tests/squares.inc"
int GetAudioMediaInfo(char *path, struct MediaInfo **out) {
  if (strstr(path,"bad-audio")) return 0;
  struct MediaInfo *m = *out = calloc(1, sizeof *m);
  m->duration = 123;
  m->channels = 2;
  m->sampleRate = 44100;
  m->track = strdup(strstr(path, "two") ? "2" : "1");
  return 1;
}
static void fixture(const char *path) {
  FILE *f = fopen(path, "wb");
  assert(f);
  unsigned char data[26] = "fLaC";
  data[20] = 1;
  data[21] = 112;
  fwrite(data, sizeof data, 1, f);
  fclose(f);
}
static void update(int n, int hits) {
  assert(!sync_music(0));
  assert(lib.total == n && reused == hits);
  assert(!catalog(&lib) && lib.total == n);
  assert(!strcmp(lib.credit[0],"Album Guest"));
}
#include "tests/catalog.inc"
int main(void) {
  static Color cover[MASTER * MASTER], decoded[MASTER * MASTER];
  MixCover sidecar = {.stem = "cover", .ext = {".jpg", ".JPEG", ".PnG"}};
  fixture("cover.jpg");
  assert(mix_artwork(&sidecar, cover, "."));
  assert(!rename("cover.PnG", "cover.JPEG"));
  assert(mix_artwork(&sidecar, decoded, ".") && !memcmp(cover, decoded, sizeof cover));
  assert(!unlink("cover.JPEG") && !mix_artwork(&sidecar, decoded, "."));
  puts("PASS playlist sidecar decode, corrupt preferred image and missing fallback");
  check_collage();
  check_squares();
  decoder = dlopen(NULL, RTLD_NOW);
  unsigned char tag[] = {1, 255, 254, 0xac, 0x51, 0xf3, 0x81, 0, 0};
  char dst[160];
  assert(utf16_title(tag, sizeof tag, dst, sizeof dst) && !strcmp(dst, "冬至"));
  assert(!utf16_title(tag, sizeof tag - 1, dst, sizeof dst));
  assert(!utf16_title(tag, sizeof tag, dst, 4));
  assert(placeholder("？？？") && !placeholder("真的？"));
  Track bad = {.id = "test/Artist - 标题.mp3",
               .title = "？？",
               .artist = "Artist",
               .format = "MP3"};
  assert(recover_title(&bad) == 2 && !strcmp(bad.title, "标题"));
  assert(!recover_title(&bad));
  puts("UTF-16LE, truncated tags, size limit, fallback and valid title PASS");
  fixture("sandbox/card/music/two.flac");
  update(1, 0);
  Album original = lib.albums[0];
  fixture("sandbox/card/music/folder.png");
  assert(!index_music() && strcmp(original.art,lib.albums[0].art));
  assert(!unlink("sandbox/card/music/folder.png"));
  assert(!index_music() && !strcmp(original.art,lib.albums[0].art));
  update(1, 1);
  fixture("sandbox/card/music/one.flac");
  update(1, 1); // copying a file alone cannot add a song
  assert(!system("sqlite3 fixture.db \"INSERT INTO records VALUES "
                 "(1,1,'sandbox/card/music/one.flac',0),(1,1,'sandbox/card/"
                 "music/one.flac',0),(4,1,'sandbox/card/music/two.flac',1)\""));
  update(2, 1);
  assert(lib.tracks[0].number == 1 && lib.tracks[1].number == 2 &&
         lib.tracks[1].bits == 24);
  assert(
      !system("sqlite3 fixture.db \"UPDATE records SET TRACK=8 WHERE TRACK=1\""));
  update(2, 2);
  assert(lib.tracks[1].number == 8);
  assert(!system("sqlite3 fixture.db \"DELETE FROM records WHERE TRACK=8\""));
  update(1, 1);
  assert(!access("sandbox/card/music/one.flac", F_OK));
  assert(!rename("fixture.db", "saved.db"));
  assert(sync_music(0) != 0 && !catalog(&lib) && lib.total == 1);
  assert(!rename("saved.db", "fixture.db"));
  fixture("sandbox/card/music/a|b.MP3");
  assert(!system("sqlite3 fixture.db \"INSERT INTO records "
                 "VALUES(NULL,NULL,'sandbox/card/music/a|b.MP3',0)\""));
  update(2, 1);
  assert(
      !system("sqlite3 fixture.db \"DELETE FROM records WHERE TRACK IS NULL\""));
  update(1, 1);
  FILE *f = fopen("sandbox/card/music/two.flac", "ab");
  fputc(0, f);
  fclose(f);
  update(1, 1);
  assert(!index_music() && lib.total == 1 && !reused);
  assert(!rename("sandbox/card/music", "sandbox/card/offline"));
  assert(index_music() != 0);
  assert(!catalog(&lib) && lib.total == 1);
  puts("DB-only add/remove, duplicate, CUE, null, pipe, order, manual "
       "metadata, DB failure, missing mount PASS");
  Image *im = &incoming->image;
  for (int v = 0; v < 256; v++) {
    for (int i = 0; i < PIXELS; i++)
      im->pixels[i] = v * 0x010101;
    palette(im);
    assert(contrast(im->bg, im->fg) >= 5.59f);
    assert(fabsf(lab(im->bg).L - lab(im->pixels[0]).L) > .115f);
  }
  for (int i = 0; i < PIXELS; i++)
    im->pixels[i] = i < PIXELS / 2 ? 0xff0000 : 0x0000ff;
  palette(im);
  assert(abs((int)(im->bg >> 16) - (int)(im->bg & 255)) > 100);
  puts("grey ramp and red/blue contrast PASS");
  for (int i = 0; i <= 100; i++) {
    Color a = mix_lab(0x431314, 0x69baff, i / 100.f);
    Color b = mix_lab(0x69baff, 0x431314, 1 - i / 100.f);
    for (int bit = 0; bit <= 16; bit += 8)
      assert(abs((int)((a >> bit) & 255) - (int)((b >> bit) & 255)) <= 1);
    art_frame(i * 33, 1);
    fill_theme(a);
    assert(contrast(ink, paper) >= 4.5f);
  }
  puts("OKLab forward/reverse and foreground contrast PASS");
  mkdir("art41", 0700);
  for (int i = 0; i < 132; i++) {
    char path[80];
    snprintf(path, sizeof path, "art41/%016x.o3", i);
    f = fopen(path, "wb");
    fwrite(&im->magic, 4, 1, f);
    ftruncate(fileno(f), sizeof *im);
    fclose(f);
  }
  fixture("art41/000000000000ffff.o3");
  fixture("art41/song.lrc");
  fixture("capacity");
  inventory();
  assert(num == 132);
  trim(0, 64);
  assert(num == 63);
  trim(0, 0);
  assert(!num && !access("art41/song.lrc", F_OK) && !access("capacity", F_OK) &&
         !access("catalog", F_OK) &&
         !access("art41/000000000000ffff.o3", F_OK));
  puts("64 MiB eviction, clear, unrelated files retained PASS");
  large_library();
}
