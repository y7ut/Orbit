static const char *mix_dir(void) {
  return silent ? "Playlists" : "/tmp/sdcard/Playlists";
}
static char toast[360];
static int toast_until, menu_scroll, action = -1, held_row;
static int sheet, choice_scroll, target_a, target_t;
static void notify(const char *s) {
  snprintf(toast, sizeof toast, "%s", s);
  toast_until = now + 1350;
  dirty = 1;
}
static int mix_find(const char *name) {
  for (int i = 0; i < mixes.count; i++)
    if (!strcmp(mixes.items[i].file, name))
      return i;
  return -1;
}
// Re-resolve all positions after indexing. No pointers into the old catalog
// survive.
static unsigned mix_revision;
static void publish_mixes(Mixes incoming) {
  char q[256] = "", v[256] = "", w[256] = "";
  if (mix_queue >= 0)
    strcpy(q, mixes.items[mix_queue].file);
  if (mix_view >= 0)
    strcpy(v, mixes.items[mix_view].file);
  if (shelf == PLAYLISTS && mixes.count)
    strcpy(w, mixes.items[wrap(wall, mixes.count)].file);
  Mixes old = mixes;
  mixes = incoming;
  mix_revision++;
  const Mix *prior = mix_queue < 0 ? NULL : &old.items[mix_queue];
  mix_queue = mix_find(q);
  mix_view = mix_find(v);
  if (*q && mix_queue < 0)
    reset_shuffle();
  if (mix_queue >= 0) {
    Mix *m = &mixes.items[mix_queue];
    if (!reserve_shuffle(m->count + 1)) {
      mix_queue = -1;
      reset_shuffle();
      notify("内存不足");
    } else if (!mix_same_rows(prior, m)) {
      int restored = detached ? -1 : mix_restore(prior, mix_pos, m, queue, song);
      detached = restored < 0;
      mix_pos = detached ? clamp(mix_pos, 0, m->count) : restored;
      reset_shuffle();
    }
  }
  mixes_free(&old);
  if (shelf == PLAYLISTS)
    position = wall = clamp(mix_find(w), 0, mixes.count ? mixes.count - 1 : 0);
  if (*v && mix_view < 0 && page == LIST)
    page = WALL;
  action = -1;
}
static int reload_mixes(void) {
  Mixes incoming = {0};
  int ok = mixes_snapshot(&incoming, &mixes) && mixes_load(&incoming, mix_dir());
  if (!ok)
    notify("部分列表读取失败");
  publish_mixes(incoming);
  return ok;
}
#include "mixwork.inc"
static int list_count(void) {
  return mix_view >= 0 ? mixes.items[mix_view].count : length(view);
}
static int clip_mix_scroll(int offset, int n) {
  return n ? clamp(offset, -108, (n - 3) * 54) : 0;
}
static void mix_list(int id) {
  mix_view = id;
  back = page;
  page = LIST;
  action = -1;
  Mix *m = &mixes.items[id];
  int offset = id == mix_queue && !detached ? mix_pos * 54 - 108 : -27;
  if (back == WALL && m->visited) offset = m->saved_scroll;
  scroll = clip_mix_scroll(offset, list_count());
}
static void start_mix(int id, int row) {
  Mix *m = &mixes.items[id];
  if (row < 0) {
    row = 0;
    while (row < m->count && m->rows[row].a < 0)
      row++;
  }
  if (row >= m->count || m->rows[row].a < 0) {
    notify(!m->count ? "播放列表为空" : "歌曲不可用");
    return;
  }
  if (!reserve_shuffle(m->count + 1)) {
    notify("内存不足");
    return;
  }
  MixRow r = m->rows[row];
  int same = page == LIST && id == mix_queue && mix_pos == row && !detached;
  mix_queue = id;
  mix_pos = row;
  detached = artist_queue = 0;
  if (!same)
    begin(r.a, r.t, 1);
  else
    select_track(r.a, r.t);
  page = COVER;
  opening = lastTap = 0;
}
static void queue_list(void) {
  if (mix_queue >= 0)
    mix_list(mix_queue);
  else
    list(queue);
}
static void edit_mix(int id, int remove_row);
static void choose(int a, int t) {
  start_work(MIX_PICK, a, t, -1, -1);
}
static void choose_loaded(int a, int t) {
  if (!mixes.count) {
    notify("请在电脑上创建播放列表");
    return;
  }
  toast_until = 0;
  target_a = a;
  target_t = t;
  choice_scroll = 0;
  action = -1;
  if (mixes.count == 1)
    edit_mix(0, -1);
  else
    sheet = 1;
}
static void edit_mix(int id, int remove_row) {
  Mix *m = &mixes.items[id];
  int extra = remove_row >= 0 ? 0 : target_t < 0 ? length(target_a) : 1;
  if (!reserve_shuffle(m->count + extra + 1)) {
    notify("内存不足");
    return;
  }
  start_work(MIX_WRITE, target_a, target_t, id, remove_row);
}
static void edited_mix(int id, int remove_row) {
  Mix *m = &mixes.items[id];
  if (id == mix_queue) {
    if (remove_row >= 0) {
      if (remove_row < mix_pos)
        mix_pos--;
      else if (remove_row == mix_pos)
        detached = 1;
    }
    reset_shuffle();
  }
  char msg[360];
  if (remove_row >= 0) {
    snprintf(msg, sizeof msg, "已从「%s」移除", m->name);
    if (page == LIST && mix_view == id) {
      action = -1;
      scroll = clip_mix_scroll(scroll, m->count);
    }
  } else if (target_t < 0)
    snprintf(msg, sizeof msg, "已添加 %d 首至「%s」", length(target_a), m->name);
  else
    snprintf(msg, sizeof msg, "已添加至「%s」", m->name);
  notify(msg);
}
static int row_visible(int center) { return center >= 82 && center <= 327; }
static void source_number(char *out, size_t size) {
  if (mix_queue >= 0 && detached) {
    *out = 0;
    return;
  }
  int row = mix_queue >= 0 ? mix_pos : song;
  int total = mix_queue >= 0 ? mixes.items[mix_queue].count : length(queue);
  snprintf(out, size, "%02d / %02d   ·   ", row + 1, total);
}
static int row_at(int y) {
  int i = (y - 45 + scroll) / 54;
  return y >= 70 && y - 45 + scroll >= 0 && i < list_count() &&
                 row_visible(72 + i * 54 - scroll)
             ? i
             : -1;
}
static void row_hold(void) {
  if (page == LIST && !sheet && d.down && !d.moved && !held_row &&
      now - d.start >= 530) {
    int i = row_at(d.y);
    if (i >= 0) {
      action = i;
      held_row = dirty = 1;
    }
  }
}
static void sheet_touch(int x, int y, int dx, int dy, int down) {
  if (hypotf(dx, dy) > 7)
    d.moved = 1;
  if (sheet == 1 && abs(dy) > abs(dx) && d.moved)
    choice_scroll = clamp(d.oldscroll - dy, 0,
                          mixes.count > 4 ? (mixes.count - 4) * 43 : 0);
  if (down)
    return;
  d.down = 0;
  if (dx > 38 && dx > abs(dy)) {
    sheet = 0;
    return;
  }
  if (d.moved) {
    if (sheet == 1)
      choice_scroll = (choice_scroll + 21) / 43 * 43;
    return;
  }
  if (sheet == 1) {
    if (y >= 100 && y < 272) {
      int id = (choice_scroll + y - 100) / 43;
      if (id < mixes.count) {
        sheet = 0;
        edit_mix(id, -1);
      }
    } else if (y >= 272)
      sheet = 0;
  } else if (abs(y - 225) < 27) {
    sheet = 0;
    if (abs(x - 230) < 47)
      edit_mix(mix_view, target_t);
  }
}
static void row_touch(int x, int y, int dx, int horizontal, int dt) {
  if (held_row) {
    held_row = 0;
    return;
  }
  int i = row_at(d.y);
  if (horizontal && dx > 0) {
    if (action >= 0)
      action = -1;
    else
      page = back;
    return;
  }
  if (i >= 0 && ((horizontal && dx < 0) || (!d.moved && dt >= 530))) {
    action = i;
    return;
  }
  if (d.moved)
    return;
  if (action >= 0) {
    int old = action;
    action = -1;
    int center = 72 + old * 54 - scroll;
    int button =
        338 -
        clamp(190 - sqrtf(fmaxf(0, 32400 - (center - 180) * (center - 180))),
              30, 140);
    if (i == old && abs(x - button) <= 26) {
      if (mix_view >= 0) {
        // A pending removal can shift this exact row before confirmation.
        if (job.op == MIX_WRITE) {
          notify("正在更新播放列表");
          return;
        }
        toast_until = 0;
        sheet = 2;
        target_t = i;
      } else
        choose(view, i);
    }
    return;
  }
  if (y >= 20 && y <= 67) {
    if (mix_view >= 0)
      page = back;
    else if (abs(x - 245) < 25)
      choose(view, -1);
    else if (abs(x - 157) < 63)
      play_album(view);
  } else if (i >= 0) {
    if (mix_view >= 0)
      start_mix(mix_view, i);
    else {
      if (back == WALL)
        artist_queue = shelf == DISCOGRAPHY;
      if (mix_queue >= 0) {
        mix_queue = -1;
        artist_queue = shelf == DISCOGRAPHY && back == WALL;
        begin(view, i, 1);
        page = COVER;
        opening = lastTap = 0;
      } else
        select_track(view, i);
    }
  }
}
