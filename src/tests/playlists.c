#include "playlists.h"
#include <assert.h>
#include <utime.h>
Library lib;
static const char dir[] = "Playlists";
static void put(const char *s) {
  FILE *f = fopen("Playlists/我的收藏.m3u8", "wb");
  assert(f && fwrite(s, 1, strlen(s), f) == strlen(s) && !fclose(f));
}
int main(void) {
  Album albums[2] = {{.first = 0, .count = 2}, {.first = 2, .count = 1}};
  Track tracks[3] = {{.id = "/tmp/sdcard/Music/海 岸.flac"},
                     {.id = "/tmp/sdcard/Music/夜.mp3"},
                     {.id = "/tmp/sdcard/Other/A.ogg"}};
  lib = (Library){2, 3, albums, tracks, NULL};
  Mixes s = {0};
  assert(mixes_load(&s, dir) && s.count == 1);
  Mix *m = s.items;
  assert(!strcmp(m->name, "我的收藏") && !m->count);
  FILE *img = fopen("Playlists/我的收藏.JpG", "wb");
  assert(img && !fclose(img));
  assert(mixes_load(&s, dir));
  m = s.items;
  assert(m->cover.key[0] && !strcmp(m->cover.ext[0], ".JpG"));
  char key[48];
  strcpy(key, m->cover.key);
  assert(mix_edit(m, dir, -1, 0, -1) && m->count == 2 && m->valid == 2);
  assert(!strcmp(m->cover.key, key));
  assert(mixes_load(&s, dir) && !strcmp(s.items->cover.key, key));
  for (int i = 0; i < 2; i++) {
    img = fopen("Playlists/我的收藏.JpG", "wb");
    assert(img && fputc(i, img) == i && !fclose(img));
    struct utimbuf fixed = {1600000000,1600000000};
    assert(!utime("Playlists/我的收藏.JpG", &fixed));
    assert(mixes_load(&s, dir) && strcmp(s.items->cover.key, key));
    strcpy(key, s.items->cover.key);
  }
  assert(!unlink("Playlists/我的收藏.JpG") && mixes_load(&s, dir));
  m = s.items;
  assert(!m->cover.key[0]);
  assert(mix_edit(m, dir, -1, 0, 1) && m->count == 3 && m->tiles == 1);
  assert(mix_edit(m, dir, 1, 0, 0) && m->count == 2 && m->rows[1].t == 1);
  put("\xef\xbb\xbf#EXTM3U\r\n#EXTINF:5,song\r\n#keep\r\n..\\Music\\夜.mp3\r\n."
      "./lost\n/Other/A.ogg\n../../Music/夜.mp3\n/tmp/sdcard/Music/海 岸.flac");
  assert(!mix_edit(m, dir, 0, 0, 0));
  assert(mixes_load(&s, dir));
  m = s.items;
  assert(m->count == 5 && m->valid == 3 && m->tiles == 2);
  assert(mix_edit(m, dir, 0, 0, 0) && m->rows[0].a == -1 && m->art[0] == 1);
  assert(!strcmp(m->raw,
                 "\xef\xbb\xbf#EXTM3U\r\n#keep\r\n../lost\n/Other/A.ogg\n../../"
                 "Music/夜.mp3\n/tmp/sdcard/Music/海 岸.flac"));
  assert(mix_edit(m, dir, -1, 0, 1) && m->count == 5);
  assert(!mix_edit(m, "absent", -1, 0, 1) && m->count == 5);
  put("/Other/A.ogg\n");
  const char *path = "Playlists/我的收藏.m3u8";
  struct utimbuf stamp = {1600000000,1600000000};
  assert(!utime(path,&stamp) && mixes_load(&s,dir));
  Mixes previous;
  assert(mixes_snapshot(&previous,&s) && mixes_load(&s,dir));
  assert(s.items[0].rows==previous.items[0].rows && mixes_current(&s,dir));
  put("/Other/B.ogg\n");
  assert(!utime(path,&stamp) && !mixes_current(&s,dir));
  assert(mixes_load(&s,dir) && !s.items[0].valid && previous.items[0].valid);
  assert(!mix_edit(previous.items,dir,0,0,0));
  strcpy(tracks[2].id, "/tmp/sdcard/Other/B.ogg");
  mix_index_clear();
  assert(mixes_load(&s,dir) && s.items[0].valid);
  assert(!mix_edit(previous.items,dir,-1,0,0));
  mixes_free(&previous);
  strcpy(tracks[2].id, "/tmp/sdcard/Other/A.ogg");
  mix_index_clear();
  puts("PASS immutable reuse, same size/mtime edit, stale snapshot, catalog replacement");
  put("\xff\xff");
  assert(!mixes_load(&s, dir) && s.count == 0);
  assert(!unlink("Playlists/我的收藏.m3u8") && mixes_load(&s, dir) &&
         s.count == 0);
  FILE *f = fopen("Playlists/自定义.M3U8", "wb");
  assert(f);
  for (int i = 0; i < 5200; i++)
    fputs("../Other/A.ogg\n", f);
  assert(!fclose(f) && mixes_load(&s, dir) && s.count == 1 &&
         s.items[0].valid == 5200);
  lib = (Library){0};
  assert(mixes_load(&s, dir) && s.items[0].count == 5200 && !s.items[0].valid);
  put("");
  assert(mixes_load(&s, dir) && s.count == 2 &&
         !strcmp(s.items[0].name, "我的收藏") && s.items[1].count == 5200);
  mixes_free(&s);
  puts("PASS M3U8 single default, duplicates, missing, UTF-8, CRLF, comments, stale "
       "edit, 5200 rows and empty catalog");
}
