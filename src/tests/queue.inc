static void wait_worker(void) {
  for (int i=0; job.op && i<5000; i++) {
    usleep(1000);
    finish_work(0);
  }
  assert(!job.op);
}
static void fixture(const char *rows) {
  FILE *f = fopen("Playlists/我的收藏.m3u8", "wb");
  assert(f && fputs(rows, f) >= 0 && !fclose(f));
  reload_mixes();
}
static void queue_tests(void) {
  Album a[] = {{0,2},{2,1}};
  Track t[] = {{.id="/tmp/sdcard/A"}, {.id="/tmp/sdcard/B"}, {.id="/tmp/sdcard/C"}};
  lib = (Library){2,3,a,t,NULL};
  silent = 1;
  shelf = ALL_ALBUMS;
  reload_mixes();
  assert(mixes.count == 1 && !mixes.items[0].count);
  choose(0,0);
  wait_worker();
  choose(0,0);
  wait_worker();
  choose(0,-1);
  wait_worker();
  assert(!sheet && mixes.items[0].count == 4 && strstr(toast, "已添加"));
  choose(-1,0);
  wait_worker();
  assert(!sheet && mixes.items[0].count == 4 && strstr(toast, "写入失败"));
  assert(!unlink("Playlists/我的收藏.m3u8"));
  choose(0,0);
  wait_worker();
  assert(!mixes.count && !sheet && strstr(toast, "电脑"));
  FILE *other = fopen("Playlists/Z.m3u8", "wb");
  assert(other && !fclose(other));
  fixture("/A\n/B\n/C\n/A\n/missing\n/B\n");
  assert(mixes.items[0].valid == 5);
  MixRow *old_rows = mixes.items[0].rows;
  choose(0,0);
  assert(job.op == MIX_PICK && !sheet);
  job.cancelled = 1;
  wait_worker();
  assert(!sheet && mixes.items[0].rows == old_rows);
  choose(0,0);
  mix_revision++;
  wait_worker();
  assert(!sheet && mixes.items[0].rows == old_rows);
  puts("PASS pending picker cancelled and stale revision discarded");
  mix_queue = 0;
  mix_view = 0;
  queue = song = 0;
  browse(PLAYLISTS, -1);
  wall = 1;
  assert(save_browse());
  saved_browse = (BrowseState){0};
  mix_queue = queue = -1;
  assert(load_browse());
  restore_browse();
  assert(wall == 1 && queue == -1 && mix_queue == -1 &&
         !strcmp(saved_browse.focus.file,"Z.m3u8") &&
         !strcmp(saved_browse.source.file,"我的收藏.m3u8"));
  assert(!unlink("Playlists/Z.m3u8") && reload_mixes() && load_browse());
  restore_browse();
  assert(shelf == PLAYLISTS && !wall);
  other = fopen("Playlists/Z.m3u8","wb");
  assert(other && !fclose(other) && reload_mixes());
  FILE *bad = fopen("browse.v1","wb");
  assert(bad && fputs("broken",bad) >= 0 && !fclose(bad) && !load_browse());
  mix_queue = 0;
  page = LIST;
  d.oldscroll = scroll = -27;
  now = 40;
  scroll_mix(3,-40,1);
  assert(scroll == 13);
  now += 20;
  scroll_mix(3,-40,0);
  assert(glide_ms);
  now += 560;
  coast_mix();
  assert(!glide_ms && (scroll+27)%54 == 0 && scroll > 13);
  puts("PASS single direct add, repeated album, failure, zero, saved source, missing focus, malformed state and snap");
  scroll = -27;
  assert(row_at(350) == -1 && row_at(315) == 4);
  for (scroll = -108; scroll <= 162; scroll++)
    for (int y = 0; y < 360; y++) {
      int expected = -1;
      for (int i = 0; i < 6; i++) {
        int center = 72 + i * 54 - scroll;
        if (center >= 82 && center <= 327 && y >= 70 &&
            y >= center - 27 && y < center + 27)
          expected = i;
      }
      assert(row_at(y) == expected);
    }
  char number[48];
  mix_pos = 3;
  source_number(number, sizeof number);
  assert(!strcmp(number, "04 / 06   ·   "));
  order = 3;
  begin(0,0,1);
  assert(advance(1,1) && mix_pos != 3);
  int previous = mix_pos, left = remaining, saved[6];
  memcpy(saved, bag, sizeof(int)*left);
  choose(0,0);
  wait_worker();
  assert(sheet && mixes.count == 2);
  sheet = 0;
  shelf = PLAYLISTS;
  wall = 0;
  reload_mixes();
  fixture("#EXTM3U\r\n/A\r\n/B\r\n/C\r\n/A\r\n/missing\r\n/B\r\n");
  edit_mix(1,-1);
  wait_worker();
  assert(mixes.items[1].valid == 1 && left == remaining &&
         !memcmp(saved, bag, sizeof(int)*left));
  assert(advance(-1,0) && mix_pos == 3);
  assert(advance(1,0) && mix_pos == previous);
  assert(advance(-1,0) && mix_pos == 3);
  fixture("/C\n/A\n/missing\n/B\n/A\n/B\n");
  assert(!detached && mix_pos == 1);
  fixture("/B\n/A\n/B\n");
  assert(detached && queue == 0 && song == 0);
  source_number(number, sizeof number);
  assert(!*number);
  reload_mixes();
  assert(detached);
  int seen = 0;
  for (int k = 0; k < 100; k++) {
    detached = 1;
    mix_pos = 1;
    assert(advance(1,1) && !detached);
    seen |= 1 << mix_pos;
  }
  assert(seen == 7);
  order = 0;
  mix_pos = 2;
  begin(0,1,1);
  edit_mix(0,0);
  wait_worker();
  assert(!detached && mix_pos == 1);
  edit_mix(0,1);
  wait_worker();
  assert(detached && song == 1 && !advance(1,1));
  order = 1;
  assert(advance(1,1) && !detached && !song);
  edit_mix(0,0);
  wait_worker();
  for (order = 0; order < 4; order++)
    assert(!advance(1,1) && !advance(-1,0));
  fixture("/A\n/missing\n/C\n");
  mix_pos = detached = order = 0;
  begin(0,0,1);
  edit_mix(0,0);
  wait_worker();
  assert(detached && !queue && advance(1,1) && queue == 1 && mix_pos == 1);
  mix_queue = -1;
  source_number(number, sizeof number);
  assert(!strcmp(number, "01 / 01   ·   "));
  mixes_free(&mixes);
  puts("PASS picker, wall, shuffle history, duplicate relocation, ambiguous deletion, detached advance and stop");
}
