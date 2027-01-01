// Device integration tests use the same input handlers and renderer as the app.
static void raw_frame(const char *name) {
  char path[100];
  snprintf(path, sizeof path, "orbit0710-%s.raw", name);
  FILE *f = fopen(path, "wb");
  if (f) {
    fwrite(screen, sizeof screen, 1, f);
    fclose(f);
  }
}
static void save_frame(const char *name) {
  render();
  raw_frame(name);
}
static void swipe(int x, int y, int u, int v) {
  touch(x, y, 1);
  now += 90;
  touch(u, v, 1);
  now += 40;
  touch(u, v, 0);
}
#define CHECK(x)                                                               \
  if (!(x)) {                                                                  \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x);                            \
    return 7;                                                                  \
  }
static int wait_play(int min_ms) {
  for (int i = 0; i < 350; i++) {
    if (status == PLAYING && elapsed > min_ms)
      return 1;
    if (status >= ERROR_AUDIO || status == ENDED)
      return 0;
    usleep(20000);
  }
  return 0;
}
#include "mixtest.inc"
#include "artbench.inc"
#include "roambench.inc"
#include "edgebench.inc"
static int regression(int hardware) {
  if (!hardware && silent && !access(".edge-check", F_OK)) return edge_bench();
  if (silent && !access(".roam-check", F_OK)) return roam_bench(hardware);
  if (!hardware && silent && !access(".art-check", F_OK)) return art_bench();
  if(silent&&!access(".mix-check", F_OK)) return mix_regression(hardware);
  if (hardware && silent && !access(".seek-check", F_OK)) {
    int a = 0;
    while (a < lib.count && track(a,0)->seconds < 30) a++;
    CHECK(a < lib.count)
    page = COVER;
    begin(a,0,1);
    CHECK(wait_play(250))
    int duration = current()->seconds * 1000;
    touch(310,180,1);
    now += 110;
    touch(310,193,1);
    now += 155;
    tick_hold();
    CHECK(d.seek == 1)
    int start = d.target;
    touch(180,310,1);
    CHECK(d.seek == 2)
    int target = d.target;
    CHECK(target > start + duration/5 && target < start + duration/4)
    touch(180,310,0);
    CHECK(wait_play(target + 180))
    fprintf(stderr,"held seek %d -> %d, PCM elapsed %d\n",start,target,(int)elapsed);
    pause_audio(1);
    for (int j=0;j<150 && status!=PAUSED;j++) usleep(10000);
    CHECK(status==PAUSED)
    controls = 1;
    touch(340,180,1);
    now += 50;
    touch(320,100,1);
    CHECK(d.seek==2 && d.target < target-duration/15)
    target = d.target;
    touch(320,100,0);
    for (int j=0;j<300 && status!=PAUSED;j++) usleep(10000);
    CHECK(status==PAUSED && elapsed==target)
    pause_audio(0);
    CHECK(wait_play(target+200))
    fprintf(stderr,"direct reverse %d, paused, resumed %d PASS\n",target,(int)elapsed);
    stop_audio();
    return 0;
  }
  CHECK(lib.count > 1 && length(0) > 1)
  int full = lib.count;
  rotation = 0;
  rotate_disc(PLAYING, 0, 1000);
  CHECK(rotation > 0)
  float saved_angle = rotation;
  off = 1;
  rotate_disc(PLAYING, 0, 32);
  rotate_disc(PLAYING, 1, 8000);
  off = 0;
  rotate_disc(PLAYING, 1, 1500);
  CHECK(rotation == saved_angle)
  rotate_disc(PLAYING, 0, 32);
  CHECK(rotation > saved_angle && rotation - saved_angle < .01f)
  rotation = 0;
  fprintf(stderr, "Power off, wake without rotation catch-up PASS\n");
  for (int n = 0; n <= 3 && n <= full; n++) {
    lib.count = n;
    render();
  }
  lib.count = full;
  now = 1000;
  render();
  for (int i = 0; i < 200 && !art_poll(); i++)
    usleep(10000);
  for (int i = 0; i < 16; i++) {
    now += 35;
    art_poll();
    render();
    usleep(16000);
  }
  save_frame("wall");
  // Sweep a loaded pair in both directions without touching the panel.
  int sweep_start = clock_ms(), colors = 0;
  Color prior = paper;
  for (int i = 0; i < 64; i++) {
    now += 33;
    position = (i < 32 ? i : 63 - i) / 31.f;
    wall = nearest(position);
    art_poll();
    render();
    colors += paper != prior;
    prior = paper;
  }
  fprintf(stderr, "wall sweep 64 frames in %d ms, %d background changes\n",
          clock_ms() - sweep_start, colors);
  wall = position = 0;
  render();
  static Color panel[360][364];
  // Inject long strings in RAM only. Compare pixels before/after the deadline.
  Track saved_first = *track(0, 0);
  const char *long_name =
      "星光落在海岸的另一边 · A Long Night by the Sea (Live Edition)";
  strcpy(track(0, 0)->album, long_name);
  strcpy(track(0, 0)->title, long_name);
  for (int kind = 0; kind < 3; kind++) {
    page = kind == 0 ? WALL : kind == 1 ? LIST : LYRICS;
    view = queue = song = 0;
    scroll = -108;
    if (kind == 2) {
      strcpy(lrc,
             "[00:00.00]星光落在海岸的另一边，风把所有没说完的话都带回了夏天\n["
             "00:08.00]短句");
      parse_lines();
      elapsed = 0;
    }
    reset_text();
    render();
    if (kind == 2) {
      CHECK(!text_wake && lyric_rows >= 2 && lyric_rows <= 4)
      CHECK(!lines[0].text[lyric_offsets[lyric_rows]])
      save_frame("wrapped");
      elapsed = 8050;
      render();
      CHECK(lyric_index == 1 && lyric_rows == 1 && !text_wake)
      continue;
    }
    CHECK(text_wake == now + 1000)
    memcpy(panel, screen, sizeof screen);
    now += 999;
    render();
    CHECK(!memcmp(panel, screen, sizeof screen))
    now += 501;
    render();
    CHECK(memcmp(panel, screen, sizeof screen))
    int top = kind ? 155 : 284, bottom = kind ? 205 : 320;
    for (int y = 0; y < 360; y++)
      for (int x = 0; x < 360; x++) {
        int left = kind == 0 ? 67 : kind == 1 ? 60 : 19;
        int right = kind == 1 ? 282 : 360 - left;
        if (y < top || y > bottom || x < left || x >= right)
          CHECK(screen[y * 360 + x] == ((Color *)panel)[y * 360 + x])
      }
    if (kind == 0) {
      touch(180, 170, 1);
      render();
      CHECK(!text_wake)
      touch(180, 170, 0);
      CHECK(page == LIST && scroll == -108)
    }
    if (kind == 1) {
      swipe(180, 215, 180, 161);
      render();
      CHECK(scroll == -54)
    }
  }
  *track(0, 0) = saved_first;
  scroll = elapsed = count = 0;
  queue = -1;
  page = WALL;
  reset_text();
  fprintf(stderr, "Marquee 999 ms still, 1500 ms moving, clipping, touch and "
                  "wrapped lyrics and reset PASS\n");
  render();
  panel_frame((unsigned char *)panel, sizeof panel[0]);
  for (int y = 0; y < 360; y++)
    for (int x = 0; x < 360; x++)
      CHECK(panel[359 - y][359 - x] == screen[y * 360 + x])
  panel_touch(179, 322, 1);
  panel_touch(179, 322, 0);
  CHECK(page == MENU)
  panel_touch(179, 316, 1);
  panel_touch(179, 316, 0);
  CHECK(page == WALL)
  for (turns = 1; turns <= 3; turns += 2) {
    int x = turns == 1 ? 322 : 37;
    int y = turns == 1 ? 180 : 179;
    panel_frame((unsigned char *)panel, sizeof panel[0]);
    CHECK(panel[y][x] == screen[37*360+180])
    panel_touch(x,y,1);
    panel_touch(x,y,0);
    CHECK(page == MENU)
    panel_touch(x,y,1);
    panel_touch(x,y,0);
    CHECK(page == WALL)
  }
  turns = 0;
  fprintf(stderr, "Panel 90/270 and touch PASS\n");
  int best = 0;
  for (int i = 1; i < person_count; i++)
    if (people[i].count > people[best].count)
      best = i;
  swipe(180, 37, 180, 37);
  swipe(180, 190, 180, 190);
  CHECK(page == WALL && shelf == ARTISTS && wall_count() == person_count)
  wall = position = best;
  for (int i = 0; i < 85; i++) {
    now += 25;
    art_poll();
    render();
    usleep(25000);
  }
  save_frame("artists");
  touch(180, 170, 1);
  now += 630;
  touch(180, 170, 0);
  CHECK(page == WALL && shelf == ARTISTS && queue < 0)
  swipe(180, 170, 180, 170);
  CHECK(page == WALL && shelf == DISCOGRAPHY && person == best)
  CHECK(wall_count() == people[best].count && owner[wall_album(-1)] == best)
  save_frame("artist-albums");
  swipe(180, 37, 180, 37);
  save_frame("artist-menu");
  swipe(180, 43, 180, 43);
  CHECK(page == WALL && shelf == DISCOGRAPHY)
  swipe(180, 170, 180, 170);
  CHECK(page == LIST && view == wall_album(0))
  swipe(80, 180, 240, 180);
  CHECK(page == WALL && shelf == DISCOGRAPHY)
  swipe(180, 37, 180, 37);
  swipe(180, 190, 180, 190);
  CHECK(shelf == ARTISTS && wall == best)
  swipe(180, 37, 180, 37);
  swipe(180, 141, 180, 141);
  CHECK(shelf == ALL_ALBUMS && wall_count() == full)
  position = wall = 0;
  fprintf(stderr,
          "Artists=%d max_albums=%d collage, hold ignored, detail, menu PASS\n",
          person_count, people[best].count);
  swipe(180, 37, 180, 37);
  swipe(180, 288, 180, 288);
  CHECK(roaming() && page == WALL)
  float px = field.x;
  glide_grid(32);
  CHECK(field.x < px)
  off = 1;
  px = field.x;
  glide_grid(4000);
  off = 0;
  CHECK(field.x == px)
  shuffle_grid(335);
  for (int j = 0; j < 180; j++) {
    render();
    art_poll();
    if (!field.missing)
      break;
    usleep(18000);
  }
  CHECK(!field.missing)
  save_frame("roam");
  int grid_start = clock_ms();
  for (int j = 0; j < 64; j++) {
    move_grid(1, .5f);
    render();
  }
  fprintf(stderr, "roam 64 frames %d ms\n", clock_ms() - grid_start);
  shuffle_grid(335);
  int picked = grid_at(110, 180, 0);
  CHECK(picked >= 0 && grid_at(180, 180, 0) < 0)
  move_grid(139 * full, 278 * full);
  CHECK(picked == grid_at(110, 180, 0))
  touch(110, 180, 1);
  render();
  memcpy(panel, screen, sizeof screen);
  now += 620;
  render();
  CHECK(!memcmp(panel, screen, sizeof screen))
  touch(200, 240, 1);
  touch(200, 240, 0);
  CHECK(page == WALL && queue < 0 && field.x == 90 && field.y == 60)
  swipe(120, 180, 120, 180);
  CHECK(page == WALL && !field.vx && !field.vy)
  swipe(180, 24, 180, 126);
  CHECK(page == MENU)
  save_frame("roam-menu");
  swipe(180, 288, 180, 288);
  CHECK(page == ROAM_PREFS)
  CHECK(field.pace == 1)
  save_frame("roam-speed");
  for (int j = 0; j < 3; j++) {
    swipe(180, 142, 180, 142);
    CHECK(field.pace == (j + 2) % 3)
    float start = field.x;
    glide_grid(50);
    CHECK(fabsf(start - field.x - (j == 0 ? 1.5f : j == 1 ? .5f : .9f)) < .001f)
  }
  swipe(180, 92, 180, 92);
  CHECK(!field.drift)
  float frozen = field.x;
  glide_grid(50);
  CHECK(frozen == field.x)
  swipe(180, 192, 180, 192);
  CHECK(!field.shade)
  swipe(180, 92, 180, 92);
  swipe(180, 192, 180, 192);
  swipe(180, 242, 180, 242);
  CHECK(page == WALL && field.seed != 335)
  shuffle_grid(335);
  touch(110, 180, 1);
  now += 530;
  touch(110, 180, 0);
  CHECK(page == LIST && view == picked)
  save_frame("album-list");
  swipe(80, 180, 245, 180);
  CHECK(page == WALL && roaming() && !field.x && !field.y)
  queue = picked;
  status = PLAYING;
  elapsed = 13500;
  song = 0;
  touch(110, 180, 1);
  now += 529;
  touch(110, 180, 0);
  CHECK(page == COVER && queue == picked && elapsed == 13500 && opening > now)
  now += 155;
  save_frame("zoom");
  now += 500;
  list(queue);
  swipe(180, 44, 180, 44);
  CHECK(page == COVER && !opening && !controls && elapsed == 13500)
  fprintf(stderr,
          "Drift 10/18/30, pause, wall zoom and instant list return PASS\n");
  swipe(180, 135, 180, 135);
  CHECK(controls)
  now += 9000;
  render();
  CHECK(controls)
  swipe(180, 135, 180, 135);
  CHECK(!controls)
  swipe(80, 180, 245, 180);
  CHECK(page == WALL && roaming())
  swipe(180, 24, 180, 24);
  swipe(180, 141, 180, 141);
  CHECK(page == WALL && !roaming() && shelf == ALL_ALBUMS)
  queue = -1;
  status = STOPPED;
  elapsed = 0;
  position = wall = 0;
  fprintf(stderr, "Roam wrap, fade, brake, hold cancel, grid hit, menu, list, "
                  "manual controls PASS\n");
  swipe(180, 12, 180, 145);
  CHECK(page == SETTINGS)
  save_frame("settings");
  int original_volume = volume;
  swipe(80, 140, 80, 140);
  CHECK(volume == clamp(original_volume - 1, 0, max_volume))
  swipe(275, 140, 275, 140);
  CHECK(volume == clamp(original_volume ? original_volume : 1, 0, max_volume))
  volume_key(DISC_HW_KEY_VOLUME_DOWN);
  CHECK(!volume && !volume_pending && volume_until == now + 1100)
  volume = original_volume;
  swipe(180, 194, 180, 194);
  CHECK(page == CACHE)
  save_frame("cache");
  swipe(180, 259, 180, 259);
  CHECK(page == CONFIRM)
  for (int i = 0; i < 3; i++)
    swipe(180, 40, 180, 40);
  CHECK(page == WALL)
  swipe(270, 180, 80, 180);
  CHECK(speed && !index_until && wall == 1)
  coast(32);
  swipe(180, 170, 180, 170);
  CHECK(!speed && page == WALL)
  wall = position = full - 1;
  swipe(270, 180, 80, 180);
  coast(32);
  swipe(270, 180, 80, 180);
  for (int i = 0; i < 32; i++)
    coast(32);
  CHECK(position == 1 && !index_until && page == WALL)
  for (int n = 1; n <= full; n = n == 1 ? 2 : n == 2 ? full : full + 1) {
    lib.count = n;
    wall = position = 0;
    swipe(100, 180, 260, 180);
    for (int i = 0; i < 32; i++)
      coast(32);
    CHECK(position == n - 1 && !index_until)
    swipe(346, 180, 160, 180);
    for (int i = 0; i < 32; i++)
      coast(32);
    CHECK(!wall && !position && !index_until)
    if (n == full)
      break;
  }
  touch(345, 180, 1);
  now += 60;
  touch(345, 186, 1);
  CHECK(!index_until)
  for (int i = 1; i <= 72; i++) {
    now += 65;
    touch(180 + roundf(165 * cosf(i * M_PI / 36)),
          180 + roundf(165 * sinf(i * M_PI / 36)), 1);
  }
  CHECK(index_until > now && fabsf(position - 8) < .12f)
  save_frame("rim");
  touch(345, 180, 0);
  for (int i = 0; i < 32; i++)
    coast(32);
  swipe(280, 180, 85, 180);
  CHECK(!index_until)
  for (int i = 0; i < 32; i++)
    coast(32);
  position = wall = 0;
  speed = 0;
  fprintf(stderr, "Loop both ways, 1/2/full, swipe, brake, rim 8/turn, counter "
                  "isolation PASS\n");
  swipe(180, 170, 180, 170);
  CHECK(page == LIST)
  save_frame("list");
  swipe(80, 180, 210, 180);
  CHECK(page == WALL)
  touch(180, 170, 1);
  now += 560;
  CHECK(page == WALL && queue < 0)
  touch(220, 170, 1);
  touch(220, 170, 0);
  CHECK(queue < 0)
  wall = position = 0;
  speed = 0;
  queue = 0;
  page = COVER;
  // Simulate a DAC start that outlasts the cover expansion.
  opening = now + 400;
  status = OPENING;
  now += 401;
  render();
  memcpy(panel, screen, sizeof screen);
  status = PLAYING;
  render();
  CHECK(!memcmp(panel, screen, sizeof screen))
  status = ERROR_AUDIO;
  render();
  CHECK(memcmp(panel, screen, sizeof screen))
  status = STOPPED;
  opening = 0;
  fprintf(stderr, "Cover-only opening and failure feedback PASS\n");
  int original_max = max_volume;
  max_volume = 100;
  volume = 42;
  volume_key(DISC_HW_KEY_VOLUME_UP);
  CHECK(volume == 43 && !volume_pending)
  save_frame("volume");
  CHECK(screen[180*360+215] != screen[180*360+145])
  now += 1100;
  CHECK(now >= volume_until)
  volume_until = 0;
  volume = original_volume;
  max_volume = original_max;
  fprintf(stderr, "Volume overlay and shared input PASS\n");
  controls = 1;
  save_frame("cover");
  touch(180, 281, 1);
  save_frame("pressed");
  swipe(180, 281, 180, 355);
  CHECK(page == INFO && queue == 0 && song == 0)
  swipe(180, 90, 180, 260);
  CHECK(page == LYRICS)
  swipe(180, 90, 180, 260);
  CHECK(page == COVER && controls)
  swipe(180, 100, 180, 138);
  CHECK(page == COVER)
  swipe(180, 100, 223, 145);
  CHECK(page == COVER)
  swipe(180, 37, 180, 152);
  CHECK(page == INFO)
  swipe(180, 267, 180, 145);
  CHECK(page == COVER && order == 0)
  fprintf(stderr, "Bidirectional modes PASS\n");
  for (int state = OPENING; state <= PAUSED; state++) {
    status = state;
    elapsed = 12345;
    list(queue);
    swipe(180, 180, 180, 180);
    CHECK(page == COVER && status == state && elapsed == 12345)
  }
  status = STOPPED;
  elapsed = 0;
  fprintf(stderr, "Current track returns without restart PASS\n");
  swipe(170, 260, 170, 90);
  CHECK(page == LYRICS)
  count = 0;
  save_frame("missing");
  // Never submit a library title from a regression run.
  match_test_offline = 1;
  swipe(180, 225, 180, 225);
  CHECK(page == MATCH && match_state == M_OFFLINE)
  save_frame("offline");
  swipe(180, 235, 180, 235);
  CHECK(page == MATCH && match_state == M_OFFLINE)
  match_test_offline = 0;
  const char *fixture =
      "[{\"trackName\": \"Invalid\"}, {\"trackName\": \"Test\", "
      "\"artistName\": \"Orbit\", \"albumName\": \"Demo\", \"duration\": 37, "
      "\"syncedLyrics\": \"[00:01.00]First\\n[00:04.32]Second\"}]";
  CHECK(match_parse(current(), fixture) == 1)
  match_state = M_READY;
  swipe(180, 91, 180, 91);
  CHECK(page == PREVIEW && count == 2 && lines[1].at == 4320)
  swipe(80, 180, 240, 180);
  CHECK(page == MATCH)
  swipe(80, 180, 240, 180);
  CHECK(page == LYRICS)
  fprintf(stderr, "Offline, retry, candidate preview and back PASS\n");
  swipe(270, 180, 80, 180);
  CHECK(page == LIST)
  swipe(80, 180, 240, 180);
  CHECK(page == LYRICS)
  swipe(170, 260, 170, 90);
  CHECK(page == INFO) save_frame("info");
  for (int i = 0; i < 12; i++) {
    swipe(112 + i, 254, 112 + i, 254);
    swipe(236 + i, 254, 236 + i, 254);
    CHECK(page == INFO && !order && !sheet && !job.op)
  }
  fprintf(stderr, "Song action gaps PASS\n");
  swipe(180, 157, 180, 157);
  CHECK(page == LIST && view == queue)
  swipe(80, 180, 240, 180);
  CHECK(page == INFO)
  swipe(263, 254, 263, 254);
  CHECK(page == LIST && back == INFO)
  swipe(80, 180, 240, 180);
  CHECK(page == INFO)
  for (int mode = 1; mode <= 4; mode++) {
    swipe(149, 254, 149, 254);
    CHECK(order == mode % 4)
  }
  fprintf(stderr, "Order and queue buttons PASS\n");
  song = length(0) - 1;
  CHECK(next(1, 1) == 0)
  order = 1;
  CHECK(next(1, 1) == 0)
  order = 2;
  CHECK(next(1, 1) == song)
  order = 3;
  reset_shuffle();
  int old = song;
  song = next(1, 1);
  CHECK(song != old && next(-1, 0) == old)
  order = 0;
  song = 0;
  swipe(80, 180, 240, 180);
  CHECK(page == WALL)
  swipe(180, 37, 180, 37);
  CHECK(page == MENU)
  save_frame("menu");
  swipe(180, 43, 180, 43);
  CHECK(page == WALL)
  wall = position = 1;
  swipe(180, 170, 180, 170);
  CHECK(view == 1 && queue == 0)
  swipe(80, 180, 240, 180);
  CHECK(page == WALL)
  for (int i = 0; i < lib.total; i++) {
    Track *t = lib.tracks + i;
    if (source->lyrics(t, lrc, sizeof lrc)) {
      for (int j = 0; j < lib.count; j++)
        if (i >= lib.albums[j].first)
          queue = j;
      song = i - lib.albums[queue].first;
      load_lyrics();
      if (count) {
        page = LYRICS;
        elapsed = 30000;
        save_frame("lyrics");
        break;
      }
    }
  }
  fprintf(stderr, "UI PASS lyrics=%d\n", count);
  if (!hardware)
    return 0;
  if (people[best].count > 1) {
    order = 0;
    page = WALL;
    browse(DISCOGRAPHY, albums[people[best].first]);
    play_album(wall_album(0));
    CHECK(artist_queue && wait_play(150))
    song = length(queue)-1;
    CHECK(finish_track() == OPENING && queue == wall_album(1) && !song)
    CHECK(wait_play(150))
    page = WALL;
    list(wall_album(-1));
    play_album(view);
    CHECK(artist_queue && wait_play(150))
    song = length(queue)-1;
    play((Item){source,current()}, (current()->seconds-2)*1000, 0);
    for (int i=0; i<350 && status!=ENDED && status<ERROR_AUDIO; i++)
      usleep(20000);
    CHECK(status == ENDED && finish_track() == STOPPED)
    CHECK(status == STOPPED && queue == wall_album(-1) && elapsed == current()->seconds*1000)
    toggle();
    CHECK(wait_play(150) && song == length(queue)-1 && elapsed < 3000)
    stop_audio();
    browse(ALL_ALBUMS, 0);
    fprintf(stderr, "Artist next album, natural end, stop and replay PASS\n");
  }
  page = WALL;
  controls = 0;
  queue = -1;
  position = wall = 0;
  render();
  present();
  touch(180, 170, 1);
  now += 560;
  touch(180, 170, 0);
  CHECK(page == COVER && queue == 0)
  CHECK(wait_play(250))
  CHECK(silent)
  // A helper spawned during playback must not retain the previous PCM.
  pid_t helper = fork();
  if (!helper) {
    execl("/bin/sh", "sh", "-c", "exec sleep 2", (char *)NULL);
    _exit(127);
  }
  CHECK(helper > 0)
  usleep(100000);
  begin(0, 1, 1);
  int switched = wait_play(150);
  fprintf(stderr, "live helper switch ok=%d status=%d\n", switched,
          (int)status);
  int child_status = 0;
  CHECK(waitpid(helper, &child_status, 0) == helper && child_status == 0)
  CHECK(switched)
  for (int i = 0; i < 12; i++) {
    begin(0, i % 2, 1);
    CHECK(wait_play(95))
  }
  begin(0, 0, 1);
  CHECK(wait_play(250))
  fprintf(stderr, "rapid switching PASS\n");
  int before = clock_ms(), first = elapsed, frames = 0;
  while (clock_ms() - before < 1300) {
    rotation += .009f;
    render();
    present();
    frames++;
    usleep(26000);
  }
  fprintf(stderr, "render frames=%d wall=%d audio=%d\n", frames,
          clock_ms() - before, elapsed - first);
  CHECK(elapsed - first > 1100 && elapsed - first < 1550)
  toggle();
  usleep(200000);
  CHECK(status == PAUSED)
  int at = elapsed;
  swipe(180, 150, 180, 150);
  CHECK(controls)
  for (int j = 0; j < 34; j++) {
    now += 100;
    render();
    usleep(100000);
  }
  CHECK(controls && elapsed == at)
  fprintf(stderr, "Paused controls still open after 3400 ms PASS\n");
  usleep(200000);
  CHECK(elapsed == at)
  list(queue);
  swipe(180, 44, 180, 44);
  CHECK(page == COVER)
  CHECK(!opening)
  usleep(300000);
  fprintf(stderr, "resume 300 ms advanced %d ms\n", elapsed - at);
  CHECK(status == PLAYING && elapsed > at + 140 && elapsed < at + 460)
  list(queue);
  int keep = elapsed;
  swipe(180, 44, 180, 44);
  CHECK(elapsed >= keep && page == COVER)
  CHECK(!opening)
  fprintf(stderr, "Album button paused resume and live return PASS\n");
  CHECK(controls)
  swipe(180, 150, 180, 150);
  CHECK(!controls)
  int at_seek = elapsed;
  touch(180, 20, 1);
  now += 450;
  tick_hold();
  touch(340, 180, 1);
  touch(340, 180, 0);
  int target = at_seek + current()->seconds * 250;
  CHECK(wait_play(target + 200))
  CHECK(elapsed < target + 650)
  fprintf(stderr, "seek target=%d actual=%d\n", target, (int)elapsed);
  for (int rate = 48000; rate <= 192000; rate *= 2)
    for (int i = 0; i < lib.total; i++)
      if (lib.tracks[i].rate == rate) {
        play((Item){source, lib.tracks + i}, 0, 0);
        CHECK(wait_play(500)) break;
      }
  const char *formats[] = {"AAC", "ALAC", "mp4a", "M4A", "MP3"};
  for (int n = 0; n < 5; n++)
    for (int i = 0; i < lib.total; i++)
      if (!strcmp(lib.tracks[i].format, formats[n])) {
        fprintf(stderr, "test %s\n", formats[n]);
        int offset = lib.tracks[i].seconds > 15 ? 10000 : 0;
        play((Item){source, lib.tracks + i}, offset, 0);
        CHECK(wait_play(offset + 1050))
        CHECK(signal_peak > 0)
        break;
      }
  begin(0, 0, 1);
  CHECK(wait_play(250))
  swipe(275, 180, 275, 180);
  swipe(275, 180, 275, 180);
  CHECK(song == 1 && wait_play(200))
  begin(lib.count - 1, length(lib.count - 1) - 1, 1);
  play((Item){source, current()}, (current()->seconds - 2) * 1000, 0);
  for (int i = 0; i < 350 && status != ENDED && status < ERROR_AUDIO; i++)
    usleep(20000);
  CHECK(status == ENDED)
  {
    advance(1, 1);
    CHECK(queue == 0 && song == 0)
    CHECK(wait_play(300))
    swipe(70, 180, 255, 180);
    CHECK(page == WALL)
    position = wall = 1;
    swipe(180, 170, 180, 170);
    CHECK(page == LIST && queue == 0 && view == 1 && status == PLAYING)
    int t = elapsed;
    for (int i = 0; i < 10; i++) {
      render();
      present();
      usleep(32000);
    }
    CHECK(elapsed > t + 180)
  }
  CHECK(silent)
  stop_audio();
  warm_audio(track(0, 0)->rate);
  usleep(2200000);
  begin(0, 0, 1);
  CHECK(wait_play(300))
  fprintf(stderr, "warm first duration=%d s\n", current()->seconds);
  swipe(80, 180, 240, 180);
  CHECK(page == WALL)
  swipe(180, 37, 180, 37);
  swipe(180, 288, 180, 288);
  CHECK(roaming())
  if (grid_at(110, 180, 0) == queue)
    move_grid(-139, 0);
  int other = grid_at(110, 180, 0);
  touch(110, 180, 1);
  now += 530;
  touch(110, 180, 0);
  CHECK(page == LIST && view == other)
  swipe(180, 44, 180, 44);
  CHECK(page == COVER && queue == other && !song && wait_play(180))
  CHECK(!opening)
  swipe(80, 180, 240, 180);
  touch(250, 180, 1);
  now += 90;
  touch(250, 180, 0);
  CHECK(page == COVER && queue == grid_at(250, 180, 0) && wait_play(180))
  swipe(80, 180, 240, 180);
  field.returning = 0;
  int ts_grid = clock_ms(), grid_audio = elapsed, grid_frames = 0;
  while (clock_ms() - ts_grid < 4200) {
    now += 32;
    art_poll();
    move_grid(3, 1);
    render();
    present();
    usleep(26000);
    grid_frames++;
    CHECK(status == PLAYING)
  }
  CHECK(elapsed - grid_audio > 3800)
  fprintf(stderr,
          "Roam hold list, tap playback PASS frames=%d ms=%d audio=%d\n",
          grid_frames, clock_ms() - ts_grid, elapsed - grid_audio);
  swipe(180, 24, 180, 24);
  swipe(180, 141, 180, 141);
  CHECK(!roaming())
  int longtrack = 0;
  while (longtrack < lib.total && (lib.tracks[longtrack].seconds < 95 ||
                                   lib.tracks[longtrack].rate != 44100))
    longtrack++;
  CHECK(longtrack < lib.total)
  for (int a = 0; a < lib.count; a++)
    if (longtrack >= lib.albums[a].first)
      queue = a;
  begin(queue, longtrack - lib.albums[queue].first, 1);
  CHECK(wait_play(300))
  page = WALL;
  refresh();
  usleep(50000);
  begin(queue, longtrack - lib.albums[queue].first, 1);
  CHECK(wait_play(300))
  fprintf(stderr, "switch during library scan PASS\n");
  int start = clock_ms(), ts = elapsed, draws = 0;
  art_hits = art_reads = 0;
  int worst = 0;
  while (clock_ms() - start < 60000) {
    int begin_frame = clock_ms();
    int step = (clock_ms() - start) / 85 % (2 * lib.count);
    position = wall = step < lib.count ? step : 2 * lib.count - 1 - step;
    apply_scan();
    art_poll();
    render();
    present();
    draws++;
    int cost = clock_ms()-begin_frame;
    if (cost > worst) worst = cost;
    CHECK(status == PLAYING)
    usleep(26000);
  }
  art_report("playing",start,draws,worst);
  fprintf(stderr, "scroll frames=%d wall=%d audio=%d scan=%d cache=%d KiB\n",
          draws, clock_ms() - start, elapsed - ts, scan_state, (int)used_kb);
  CHECK(elapsed - ts > 59000 && scan_state == 1)
  manage_art(-1);
  for (int i = 0; i < 300 && cache_busy; i++)
    usleep(10000);
  CHECK(!cache_busy && !used_kb && !cache_error && status == PLAYING)
  fprintf(stderr, "cache clear during playback PASS\n");
  stop_audio();
  warm_audio(track(0, 0)->rate);
  usleep(100000);
  begin(0, 0, 1);
  CHECK(wait_play(250))
  CHECK(volume == original_volume)
  stop_audio();
  int gauge = 0, uv = 0;
  for (int i = 0; i < 36 && !quit; i++) {
    if (i == 3)
      warm_audio(44100);
    if (i == 33)
      idle_audio();
    if (i == 2 || i == 6 || i == 20 || i == 32 || i == 35) {
      if (!disc_hw_battery_current_raw(&gauge) &&
          !disc_hw_battery_voltage_uv(&uv))
        fprintf(stderr, "battery t=%d raw=%d uV=%d\n", i, gauge, uv);
    }
    usleep(1000000);
  }
  CHECK(!quit)
  fprintf(stderr, "PCM PASS\n");
  return 0;
}
