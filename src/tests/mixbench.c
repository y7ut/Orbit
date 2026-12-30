// Standalone synthetic workload. Run each size in a fresh process and cwd.
#include "playlists.h"
#include <assert.h>
#include <sys/resource.h>
#include <time.h>
Library lib;
static double milliseconds(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000. + ts.tv_nsec / 1e6;
}
int main(int argc, char **argv) {
  assert(argc == 3);
  int n = atoi(argv[1]), rows = atoi(argv[2]);
  assert(n > 0 && n <= 5200 && rows > 0 && rows <= 5200);
  lib.total = n;
  lib.count = (n + 11) / 12;
  lib.tracks = calloc(n, sizeof *lib.tracks);
  lib.albums = calloc(lib.count, sizeof *lib.albums);
  assert(lib.tracks && lib.albums);
  for (int i = 0; i < n; i++) {
    lib.albums[i/12].first = i/12*12;
    lib.albums[i/12].count++;
    snprintf(lib.tracks[i].id, sizeof lib.tracks[i].id,
             "/tmp/sdcard/Music/Album-%04d/Track-%05d.flac", i/12, i);
  }
  FILE *f = fopen("fixture.m3u8", "wb");
  assert(f);
  for (int i = 0; i < rows; i++)
    fprintf(f, "../%s\n", lib.tracks[(i * 113 + 17) % n].id + 12);
  assert(!fclose(f));
  Mixes s = {0};
  double start = milliseconds();
  assert(mixes_load(&s, "."));
  double cold = milliseconds();
  assert(s.count == 1 && s.items[0].valid == rows);
  assert(mixes_load(&s, "."));
  double warm = milliseconds();
  assert(s.count == 1 && s.items[0].valid == rows);
  assert(mix_edit(s.items, ".", rows/2, 0, 0));
  double edit = milliseconds();
  assert(s.items[0].valid == rows - 1);
  struct rusage usage;
  assert(!getrusage(RUSAGE_SELF, &usage));
  long peak = usage.ru_maxrss;
#ifdef __APPLE__
  peak /= 1024;
#endif
  printf("%d %d %.3f %.3f %.3f %ld\n", n, rows, cold-start, warm-cold, edit-warm, peak);
  mixes_free(&s);
  free(lib.albums);
  free(lib.tracks);
  return 0;
}
