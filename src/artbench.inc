// Measure availability at draw time, not disk reads or worker requests.
#include <sys/resource.h>
static void art_report(const char *stage, int start, int frames, int worst) {
  struct rusage usage = {0};
  getrusage(RUSAGE_SELF, &usage);
  fprintf(stderr, "ART %s ready=%u/%u frames=%d wall=%d worst=%d rss=%ld KiB\n",
          stage, art_hits, art_reads, frames, clock_ms()-start, worst,
          (long)usage.ru_maxrss);
  art_hits = art_reads = 0;
}
static int art_bench(void) {
  CHECK(silent && person_count > 2)
  int best = 0;
  for (int i = 1; i < person_count; i++)
    if (people[i].count > people[best].count) best = i;
  shelf = ARTISTS;
  page = WALL;
  for (int pass = 0; pass < 3; pass++) {
    int start = clock_ms(), worst = 0, frames = 0, ready = 0;
    art_hits = art_reads = 0;
    for (int i = 0; i < (pass == 1 ? 160 : 500); i++) {
      int begin = clock_ms();
      now = begin-start+1;
      int step = i%80;
      position = best + (pass == 1 ? (step < 40 ? step : 79-step)*.5f : 0);
      wall = wrap(nearest(position), person_count);
      unsigned prior = art_reads-art_hits;
      art_poll();
      render();
      int cost = clock_ms()-begin;
      if (cost > worst) worst = cost;
      frames++;
      ready = art_reads && art_reads-art_hits == prior;
      if (pass != 1 && ready) break;
      if (cost < 33) usleep((33-cost)*1000);
    }
    art_report(pass == 0 ? "cold" : pass == 1 ? "reverse" : "settled",
               start, frames, worst);
    CHECK(pass == 1 || ready)
    if (pass != 1) save_frame(pass ? "settled" : "cold");
  }
  fprintf(stderr, "ART PASS\n");
  return 0;
}
