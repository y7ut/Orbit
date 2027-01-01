static int wait_mix_work(void) {
  for (int i = 0; job.op && i < 5000; i++) {
    usleep(1000);
    finish_work(0);
  }
  return !job.op;
}
static void mix_swipe(int x, int y, int u, int v) {
  swipe(x, y, u, v);
  wait_mix_work();
}
// Only called with silent output and the explicit validation marker.
// UI writes go to Playlists beside the test binary, never the card root.
static int mix_regression(int hardware) {
  CHECK(silent && lib.count >= 8 && length(0) >= 2)
  if (!hardware && !access(".entry-check", F_OK)) {
    CHECK(mixes.count > 0 && mixes.items[0].cover.key[0])
    now = 1500;
    for (int pass = 0; pass < 2; pass++) {
      page = MENU;
      menu_scroll = 0;
      render();
      int start = clock_ms(), frames = 0, first = -1;
      swipe(180, 238, 180, 238);
      CHECK(job.op == MIX_WALL)
      for (int k = 0; k < 350; k++) {
        now += 16;
        art_poll();
        finish_work(0);
        render();
        if (page == WALL) {
          CHECK(shelf == PLAYLISTS)
          int ready = prime_custom(&mixes.items[0].cover) == 1;
          if (!frames++) {
            first = ready;
            raw_frame(pass ? "warm-first" : "cold-first");
          }
          if (ready) break;
        }
        usleep(16000);
      }
      CHECK(frames && prime_custom(&mixes.items[0].cover) == 1)
      raw_frame(pass ? "warm-ready" : "cold-ready");
      fprintf(stderr, "ENTRY pass=%d first=%d frames=%d ms=%d\n",
              pass, first, frames, clock_ms()-start);
      CHECK(first && frames == 1)
    }
    return 0;
  }
  if (!hardware && !access(".custom-check", F_OK)) {
    int i = mix_find("空房间.m3u8");
    CHECK(i >= 0)
    browse(PLAYLISTS, 0);
    page = WALL;
    position = wall = i;
    Mix *m = &mixes.items[i];
    CHECK(m->cover.key[0])
    for (int k = 0; k < 300; k++) {
      now += 35;
      art_poll();
      render();
      if (prime_custom(&m->cover) == 1) break;
      usleep(20000);
    }
    CHECK(prime_custom(&m->cover) == 1)
    for (int k = 0; k < 18; k++) { now += 40; render(); }
    save_frame("custom");
    Color bg = paper;
    mix_list(i);
    save_frame("custom-list");
    CHECK(paper == bg)
    fprintf(stderr, "Custom cover and list theme PASS %06x valid=%d\n", bg, m->valid);
    return 0;
  }
  if (!hardware && !access(".reopen-check", F_OK)) {
    restore_session();
    CHECK(shelf == PLAYLISTS && wall == 1 && queue == -1 && mix_queue == -1)
    CHECK(!strcmp(saved_browse.source.file, "我的收藏.m3u8") &&
          !strcmp(mixes.items[wall].file, "深夜驾驶.m3u8") && !elapsed)
    page = WALL;
    save_frame("reopen");
    mix_swipe(180, 170, 180, 170);
    CHECK(page == LIST && scroll == -27 && queue < 0)
    fprintf(stderr, "Cold process browse B, source A, no track or scroll PASS\n");
    return 0;
  }
  if (!hardware && mixes.count == 1) {
    CHECK(!strcmp(mixes.items[0].name, "我的收藏") && !mixes.items[0].count)
    browse(PLAYLISTS, 0);
    page = WALL;
    save_frame("single-default");
    CHECK(wall_count() == 1)
    browse(ALL_ALBUMS, 0);
    list(0);
    mix_swipe(245, 44, 245, 44);
    CHECK(!sheet && mixes.items[0].count == length(0) && toast_until > now)
    page = INFO;
    queue = song = 0;
    mix_swipe(88, 254, 88, 254);
    mix_swipe(88, 254, 88, 254);
    CHECK(!sheet && mixes.items[0].count == length(0) + 2)
    queue = -1;
    page = WALL;
    fprintf(stderr, "Single direct album and duplicate track PASS\n");
    // Extra fixtures belong only to the isolated three-list regression.
    const char *fixtures[] = {"Playlists/深夜驾驶.m3u8", "Playlists/上班通勤.m3u8"};
    for (int i = 0; i < 2; i++) {
      int fd = open(fixtures[i], O_CREAT | O_WRONLY | O_EXCL, 0644);
      CHECK(fd >= 0 && !close(fd))
    }
    reload_mixes();
    fprintf(stderr, "Single default and imported lists PASS\n");
  }
  CHECK(mixes.count == 3)
  now = 1500;
  if (hardware) {
    CHECK(mixes.items[0].valid >= 3)
    browse(PLAYLISTS, 0);
    page = WALL;
    touch(180, 170, 1);
    now += 600;
    touch(180, 170, 0);
    CHECK(page == COVER && mix_queue == 0 && mix_pos == 0 && wait_play(180))
    int a = queue;
    CHECK(advance(1, 1) && wait_play(180) && mix_pos == 1 && queue != a)
    page = INFO;
    mix_swipe(272, 254, 272, 254);
    CHECK(page == LIST && mix_view == 0)
    mix_swipe(200, 180, 90, 180);
    CHECK(action == 1)
    mix_swipe(305, 180, 305, 180);
    CHECK(sheet == 2)
    mix_swipe(230, 225, 230, 225);
    CHECK(detached && status == PLAYING)
    CHECK(advance(1, 1) && wait_play(200) && mix_pos == 1 && !detached)
    order = 1;
    CHECK(advance(-1, 0) && wait_play(190) && mix_pos == 0)
    order = 2;
    CHECK(advance(1, 1) && wait_play(190) && mix_pos == 0)
    order = 3;
    reset_shuffle();
    CHECK(advance(1, 1) && wait_play(190) && mix_pos != 0)
    int old_count = mixes.items[0].count, old_a = queue, old_t = song;
    edit_mix(0, mix_pos);
    CHECK(wait_mix_work())
    CHECK(detached && mixes.items[0].count == old_count - 1)
    int progress = elapsed;
    usleep(240000);
    CHECK(status == PLAYING && elapsed > progress && queue == old_a && song == old_t)
    CHECK(advance(1, 1) && wait_play(200) && !detached)
    MixRow picked = mixes.items[0].rows[mix_pos];
    CHECK(queue == picked.a && song == picked.t)
    fprintf(stderr, "Detached PCM continuity and random successor PASS\n");
    order = 0;
    start_mix(0, mixes.items[0].count - 1);
    CHECK(wait_play(200))
    play((Item){source, current()}, (current()->seconds - 2) * 1000, 0);
    for (int i = 0; i < 350 && status != ENDED && status < ERROR_AUDIO; i++)
      usleep(20000);
    CHECK(status == ENDED && finish_track() == STOPPED)
    toggle();
    CHECK(wait_play(200))
    stop_audio();
    fprintf(stderr, "Playlist duplicate, cross-album, remove while playing, "
                    "loop, repeat, shuffle, natural stop, replay PASS\n");
    return 0;
  }
  page = WALL;
  mix_swipe(180, 37, 180, 37);
  CHECK(page == MENU)
  save_frame("menu-top");
  mix_swipe(180, 240, 180, 90);
  CHECK(page == MENU && menu_scroll == 116)
  save_frame("menu-bottom");
  mix_swipe(180, 215, 180, 215);
  CHECK(page == SETTINGS)
  save_frame("settings");
  mix_swipe(180, 40, 180, 40);
  CHECK(page == WALL)
  mix_swipe(180, 37, 180, 37);
  CHECK(page == MENU)
  mix_swipe(180, 90, 180, 240);
  CHECK(!menu_scroll)
  mix_swipe(180, 238, 180, 238);
  CHECK(shelf == PLAYLISTS && page == WALL)
  save_frame("empty-wall");
  for (int j = 0; j < 3; j++) {
    Mix *m = &mixes.items[j];
    while (m->count)
      CHECK(mix_edit(m, mix_dir(), 0, 0, 0))
  }
  browse(ALL_ALBUMS, 0);
  list(0);
  mix_swipe(245, 44, 245, 44);
  CHECK(sheet == 1)
  save_frame("picker");
  mix_swipe(180, 164, 180, 164);
  CHECK(!sheet && mixes.items[1].count == length(0))
  mix_swipe(200, 180, 90, 180);
  CHECK(action >= 0)
  save_frame("add");
  mix_swipe(303, 180, 303, 180);
  CHECK(sheet == 1)
  mix_swipe(180, 121, 180, 121);
  CHECK(mixes.items[0].count == 1)
  page = INFO;
  queue = 1;
  song = 0;
  mix_swipe(88, 254, 88, 254);
  CHECK(sheet == 1)
  mix_swipe(180, 121, 180, 121);
  CHECK(mixes.items[0].count == 2)
  for (int j = 0; j < 3; j++) {
    Mix *m = &mixes.items[j];
    for (int i = 0; i < 6; i++)
      CHECK(mix_edit(m, mix_dir(), -1, (i + j * 2 + 2) % lib.count, 0))
  }
  CHECK(mix_edit(&mixes.items[0], mix_dir(), -1, 1, 0))
  reload_mixes();
  browse(PLAYLISTS, 0);
  page = WALL;
  queue = -1;
  CHECK(mixes.items[0].valid == 9 && mixes.items[0].tiles == 4)
  now += 1500;
  for (int i = 0; i < 35; i++) {
    render();
    art_poll();
    usleep(30000);
    now += 30;
  }
  save_frame("mix");
  mix_swipe(180, 170, 180, 170);
  CHECK(page == LIST && mix_view == 0)
  CHECK(scroll == -27 && row_at(350) == -1)
  mix_swipe(180, 350, 180, 350);
  mix_swipe(180, 350, 125, 350);
  touch(180, 350, 1);
  now += 600;
  row_hold();
  touch(180, 350, 0);
  CHECK(page == LIST && action == -1 && !sheet && queue == -1)
  touch(180, 153, 1);
  now += 600;
  row_hold();
  CHECK(action == 1)
  touch(180, 153, 0);
  CHECK(!sheet && action == 1)
  save_frame("remove");
  mix_swipe(305, 153, 305, 153);
  CHECK(sheet == 2)
  save_frame("confirm");
  mix_swipe(130, 225, 130, 225);
  CHECK(!sheet && mixes.items[0].count == 9)
  mix_swipe(200, 153, 90, 153);
  mix_swipe(305, 153, 305, 153);
  CHECK(sheet == 2)
  swipe(230, 225, 230, 225);
  CHECK(job.op == MIX_WRITE)
  swipe(200, 153, 90, 153);
  swipe(305, 153, 305, 153);
  CHECK(!sheet && wait_mix_work() && action < 0)
  CHECK(!sheet && mixes.items[0].count == 8 && mixes.items[0].rows[7].a == 1 &&
        toast_until > now)
  save_frame("removed");
  reload_mixes();
  CHECK(mixes.items[0].valid == 8 && mixes.items[1].valid == length(0) + 6 &&
        mixes.items[2].valid == 6)
  CHECK(mix_edit(&mixes.items[2], mix_dir(), -1, 0, 0))
  CHECK(mix_edit(&mixes.items[2], mix_dir(), -1, 1, 0))
  CHECK(mixes.items[2].valid == 8)
  page = WALL;
  position = wall = 0;
  now += 1800;
  save_frame("mix-final");
  // Exercise real queue navigation without begin(), play() or PCM.
  CHECK(reserve_shuffle(9))
  mix_queue = 0;
  mix_pos = 7;
  queue = mixes.items[0].rows[7].a;
  song = mixes.items[0].rows[7].t;
  page = INFO;
  save_frame("source");
  mix_swipe(272, 254, 272, 254);
  CHECK(page == LIST && mix_view == 0 && row_at(180) == 7)
  save_frame("source-list");
  page = INFO;
  detached = 1;
  save_frame("detached");
  detached = 0;
  order = 3;
  reset_shuffle();
  mix_pos = next(1, 1);
  int picked = mix_pos, saved[8], left = remaining;
  CHECK(picked != 7 && left == 6)
  queue = mixes.items[0].rows[picked].a;
  song = mixes.items[0].rows[picked].t;
  memcpy(saved, bag, left * sizeof *saved);
  FILE *missing = fopen("Playlists/上班通勤.m3u8", "a");
  CHECK(missing && fputs("../missing-orbit-test.flac\n", missing) >= 0 && !fclose(missing))
  page = INFO;
  mix_swipe(88, 254, 88, 254);
  CHECK(sheet == 1 && mixes.items[2].count == 9 && mixes.items[2].valid == 8)
  save_frame("valid-count");
  mix_swipe(180, 294, 180, 294);
  CHECK(!sheet)
  reload_mixes();
  CHECK(remaining == left && !memcmp(saved, bag, left * sizeof *saved))
  CHECK(next(-1, 0) == 7 && next(1, 0) == picked)
  position = wall = 1;
  CHECK(save_browse())
  queue = mix_queue = -1;
  saved_browse = (BrowseState){0};
  browse(ALL_ALBUMS, 0);
  CHECK(load_browse())
  restore_browse();
  CHECK(shelf == PLAYLISTS && wall == 1 && queue == -1 && mix_queue == -1 &&
        !strcmp(saved_browse.source.file, mixes.items[0].file))
  page = WALL;
  mix_list(1);
  CHECK(scroll == -27)
  mix_swipe(180, 250, 187, 118);
  CHECK(glide_ms && scroll == 105)
  now += 45;
  coast_mix();
  int stopped = scroll;
  CHECK(stopped > 105)
  touch(180, 180, 1);
  now += 600;
  row_hold();
  touch(180, 180, 0);
  CHECK(!glide_ms && !sheet && action < 0 && scroll == stopped && queue == -1)
  mix_swipe(180, 220, 184, 150);
  now += 600;
  coast_mix();
  CHECK(!glide_ms && (scroll+27)%54 == 0)
  mix_swipe(210, 153, 100, 153);
  CHECK(action >= 0)
  mix_swipe(110, 153, 220, 153);
  CHECK(action < 0 && page == LIST)
  mix_swipe(110, 153, 220, 153);
  CHECK(page == WALL)
  int remembered = scroll;
  page = LIST;
  render();
  page = WALL;
  CHECK(reload_mixes())
  mix_list(1);
  CHECK(remembered > 0 && scroll == remembered)
  page = WALL;
  fprintf(stderr, "Playlist session scroll PASS\n");
  save_frame("restore");
  // Check cancellation on new input and reuse on the next request.
  MixRow *keep = mixes.items[0].rows;
  queue = song = 0;
  page = INFO;
  choose(0, 0);
  CHECK(job.op == MIX_PICK)
  touch(180, 200, 1);
  touch(180, 200, 0);
  CHECK(wait_mix_work() && !sheet && mixes.items[0].rows == keep)
  choose(0, 0);
  CHECK(wait_mix_work() && sheet == 1 && mixes.items[0].rows == keep)
  mix_swipe(180, 294, 180, 294);
  CHECK(!sheet)
  fprintf(stderr, "Async cancellation, reload and immutable row reuse PASS\n");
  fprintf(stderr, "Independent source and browse, inertia, brake, snap, swipe PASS\n");
  fprintf(stderr, "Playlist shuffle picker, cancel, reload and history PASS\n");
  fprintf(stderr, "Menu scroll, empty wall, picker, album, song, duplicate, "
                  "hold, cancel, remove, toast, reload PASS\n");
  return 0;
}
