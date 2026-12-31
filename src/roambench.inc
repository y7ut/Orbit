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
    int late=0, gaps=0, work=0;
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
      work+=cost;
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
    fprintf(stderr,"GRID %s missing=%d/%d gaps=%d frames=%d wall=%d worst=%d late=%d rss=%ld audio=%d work=%d\n",
            stages[stage],missing,total,gaps,frames,clock_ms()-start,worst,
            late,(long)u.ru_maxrss,elapsed-audio,work);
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
  if (!hardware) {
    field.enabled=0;
    position=wall=0;
    for (int i=0;i<100;i++) {
      art_reads=art_hits=0;
      art_poll();
      render();
      if (art_reads && art_reads==art_hits) break;
      usleep(33000);
    }
    int worst=0,late=0,gaps=0,work=0,miss=0,total=0;
    for (int i=0;i<160;i++) {
      int before=clock_ms();
      now+=33;
      position+=31.f/205;
      wall=wrap(nearest(position),lib.count);
      art_reads=art_hits=0;
      art_poll();
      render();
      int cost=clock_ms()-before;
      if (cost>worst) worst=cost;
      work+=cost;
      late+=cost>33;
      gaps+=art_reads!=art_hits;
      miss+=art_reads-art_hits;
      total+=art_reads;
      if (cost<33) usleep((33-cost)*1000);
    }
    fprintf(stderr,"CLASSIC missing=%d/%d gaps=%d frames=160 work=%d worst=%d late=%d\n",
            miss,total,gaps,work,worst,late);
  }
  fprintf(stderr,"GRID PASS\n");
  return 0;
}
