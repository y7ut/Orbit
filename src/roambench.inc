// Deterministic offsets for both the baseline and the candidate. Each measured
// frame includes polling, painting and, on hardware, the framebuffer copy.
static int roam_bench(int hardware) {
  CHECK(silent && lib.count >= 8)
  if (hardware) {
    int t = 0;
    while (t < lib.total && (lib.tracks[t].seconds < 95 ||
                              lib.tracks[t].rate != 44100)) t++;
    CHECK(t < lib.total)
    int a = 0;
    while (a+1 < lib.count && lib.albums[a+1].first <= t) a++;
    begin(a, t-lib.albums[a].first, 1);
    CHECK(wait_play(300))
  }
  field.enabled = field.shade = field.drift = 1;
  field.pace = 1;
  shuffle_grid(335);
  page = WALL;
  shelf = ALL_ALBUMS;
  const char *stages[] = {"start","horizontal","diagonal","reverse","stop","drift","playing"};
  for (int stage=hardware ? 6 : 0; stage <= (hardware ? 6 : 5); stage++) {
    int start=clock_ms(), audio=elapsed, frames=0, missing=0, total=0, worst=0;
    int late=0, gaps=0;
    for (int i=0; i<5000 && !quit; i++) {
      int before=clock_ms();
      now += 33;
      int dir=(i/40)%2 ? -1 : 1;
      switch (stage) {
      case 1: move_grid(-31,0); break;
      case 2: move_grid(-21,-16); break;
      case 3: move_grid(21*dir,16*dir); break;
      case 5: glide_grid(33); break;
      case 6:
        switch ((i/160)%4) {
        case 0: move_grid(-31,0); break;
        case 1: move_grid(-21,-16); break;
        case 2: move_grid(21*dir,16*dir); break;
        default: glide_grid(33); break;
        }
        break;
      }
      art_poll();
      render();
      if (hardware) {
        present();
        CHECK(status == PLAYING)
      }
      int cost=clock_ms()-before;
      if (cost>worst) worst=cost;
      late += cost>33;
      missing += field.missing;
      total += field.visible;
      gaps += field.missing>0;
      frames++;
      if ((stage==0 || stage==4) && !field.missing) break;
      if (cost<33) usleep((33-cost)*1000);
      if (hardware ? clock_ms()-start>=60000 : frames>=160) break;
    }
    struct rusage u={0};
    getrusage(RUSAGE_SELF,&u);
    fprintf(stderr,"GRID %s missing=%d/%d gaps=%d frames=%d wall=%d worst=%d late=%d rss=%ld audio=%d\n",
            stages[stage],missing,total,gaps,frames,clock_ms()-start,worst,
            late,(long)u.ru_maxrss,elapsed-audio);
    CHECK(!quit && total)
    if (stage==0 || stage==4) {
      CHECK(!field.missing)
      save_frame(stage ? "grid-stop" : "grid-start");
    }
    if (hardware) {
      CHECK(elapsed-audio>59000)
      stop_audio();
    }
  }
  fprintf(stderr,"GRID PASS\n");
  return 0;
}
