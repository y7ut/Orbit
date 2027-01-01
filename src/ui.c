#include "disc_hw.h"
#include "draw.h"
#include "match.h"
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>

static Provider *source = &local;
static enum Page {
  WALL,
  MENU,
  ROAM_PREFS,
  SETTINGS,
  CACHE,
  CONFIRM,
  LIST,
  MATCH,
  PREVIEW,
  COVER,
  LYRICS,
  INFO
} page,
    back;
static int rescan, candidate, match_scroll;
static int wall, view, queue = -1, song, order, scroll, controls, index_until,
                       volume_until, opening, now, dirty, off;
static float position, rotation;
static volatile sig_atomic_t quit;
static void finish(int sig) {
  (void)sig;
  quit = 1;
}
static int clock_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int)((int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
static int clamp(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static int wrap(int x, int n) { return (x % n + n) % n; }
static Track *track(int a, int i) {
  return &lib.tracks[lib.albums[a].first + i];
}
static Track *current(void) { return track(queue, song); }
static int length(int a) { return lib.albums[a].count; }
#include "artists.inc"
static int artist_queue, mix_queue = -1, mix_view = -1, mix_pos, detached;
static int *history, cursor, used, *bag, remaining, shuffle_capacity;
static int reserve_shuffle(int n) {
  if (n <= shuffle_capacity)
    return 1;
  GROW_UI(history, n);
  GROW_UI(bag, n);
  shuffle_capacity = n;
  return 1;
}
static void reset_shuffle(void) {
  history[0] = mix_queue >= 0 ? mix_pos : song;
  cursor = 0;
  used = 1;
  remaining = 0;
}
static int next(int dir, int automatic) {
  Mix *m = mix_queue >= 0 ? &mixes.items[mix_queue] : NULL;
  int n = m ? m->count : length(queue), at = m ? mix_pos : song;
  if (order == 2 && automatic)
    return at;
  if (order == 3) {
    if (dir < 0)
      return history[cursor > 0 ? --cursor : 0];
    if (cursor + 1 < used)
      return history[++cursor];
    if (!remaining) {
      for (int i = 0; i < n; i++)
        if (i != at && (!m || m->rows[i].a >= 0))
          bag[remaining++] = i;
    }
    if (!remaining)
      return at;
    int j = rand() % remaining, k = bag[j];
    bag[j] = bag[--remaining];
    if (used == shuffle_capacity) {
      memmove(history, history + 1, sizeof(int) * (shuffle_capacity - 1));
      used--;
    }
    history[used++] = k;
    cursor = used - 1;
    return k;
  }
  return wrap(at + dir, n);
}
typedef struct {
  int at;
  char *text;
} Line;
static char lrc[65536];
static Line lines[768];
static int lyric_rows, lyric_offsets[5], lyric_size;
static int count, lyric_index = -1, lyric_tick;
static int lyric_width, sweeping, lyric_painted_ms;
static int lyric_edge(int ms, int start, int end, int width) {
  if (ms <= start) return -14;
  if (ms >= end) return width + 14;
  return (int)((int64_t)(ms - start) * (width + 28) / (end - start)) - 14;
}
#include "timing.inc"
static int by_time(const void *a, const void *b) {
  return ((Line *)a)->at - ((Line *)b)->at;
}
static void parse_lines(void) {
  lyric_index = -1;
  count = 0;
  for (char *p = strtok(lrc, "\r\n"); p && count < 768;
       p = strtok(NULL, "\r\n")) {
    char *text = strrchr(p, ']');
    if (!text || !text[1])
      continue;
    while ((p = strchr(p, '[')) && count < 768) {
      int min, n = 0;
      float sec;
      if (sscanf(p, "[%3d:%f]%n", &min, &sec, &n) == 2 && n && min >= 0 &&
          sec >= 0 && sec < 61)
        lines[count++] = (Line){(min * 60 + sec) * 1000, text + 1};
      p++;
    }
  }
  qsort(lines, count, sizeof(Line), by_time);
  estimate_lines();
}
static void draw_lyrics(int touching) {
  lyric_painted_ms = elapsed;
  int ms = lyric_painted_ms, i = 0;
  while (i + 1 < count && lines[i + 1].at <= ms)
    i++;
  if (i != lyric_index) {
    lyric_tick =
        lyric_index >= 0 && i == lyric_index + 1 ? now : now - 200;
    lyric_index = i;
    reset_text();
    lyric_rows = lyric_layout(lines[i].text, lyric_offsets, &lyric_size);
    lyric_width = i + 1 < count && lines[i+1].at > lines[i].at
        ? prepare_highlight(lines[i].text, lyric_offsets, lyric_rows, lyric_size)
        : 0;
  }
  int finish_at = lines[i].at + sung_ms[i];
  sweeping = lyric_width && ms >= lines[i].at && ms < finish_at;
  int edge = lyric_width ? lyric_edge(ms, lines[i].at, finish_at, lyric_width) : 0;
  float f = clamp(200 - now + lyric_tick, 0, 200) / 200.f;
  int shift = roundf(26 * f * f);
  const char *line = lines[i].text;
  int gap = lyric_size + 6, extra = (lyric_rows - 1) * gap / 2;
  for (int row = 0; row < lyric_rows; row++) {
    int y = 180 + shift - extra + gap * row;
    const char *part = line + lyric_offsets[row];
    if (lyric_width)
      highlight_row(row, y, edge);
    else if (row == 3 && line[lyric_offsets[4]] && !touching)
      focus_label(180, y, 300, lyric_size, 0, 256, part,
                  lib.count + lib.total + i, now, 58);
    else
      label(180, y, lyric_rows == 1 ? 322 : 302, lyric_size, 0, 256,
            "%.*s", lyric_offsets[row + 1] - lyric_offsets[row], part);
  }
  for (int j = -2; j <= 2; j++)
    if (j && i + j >= 0 && i + j < count) {
      int y = 180 + j * 47 + shift + (j < 0 ? -extra : extra);
      int width =
          clamp(2 * sqrtf(fmaxf(0, 32400 - (y - 180) * (y - 180))) - 40,
                90, 302);
      label(180, y, width, 23 - 2 * abs(j), 0, (lyric_width ? 212 : 256) - abs(j) * 69, "%s",
            lines[i + j].text);
    }
}
static void load_lyrics(void) {
  reset_text();
  count = 0;
  if (source->lyrics(current(), lrc, sizeof lrc))
    parse_lines();
  if (!count && match_read(current(), lrc, sizeof lrc))
    parse_lines();
}
static void request_match(void);
static void search_lyrics(void) {
  page = MATCH;
  match_scroll = 0;
  request_match();
}
static void leave_match(void) {
  match_cancel();
  page = LYRICS;
  load_lyrics();
}
static void begin(int a, int i, int reset) {
  if (page == MATCH || page == PREVIEW) {
    match_cancel();
    page = LYRICS;
  }
  queue = a;
  song = i;
  if (reset)
    reset_shuffle();
  rotation = 0;
  load_lyrics();
  play((Item){source, current()}, 0, 0);
  dirty = 1;
}
static int lastTap, tx, ty, prior_controls;
static void select_track(int album, int index) {
  int state = status;
  if (album != queue || index != song ||
      (state != PLAYING && state != PAUSED && state != OPENING))
    begin(album, index, 1);
  page = COVER;
  opening = lastTap = 0;
}
static void toggle(void) {
  if (queue < 0)
    return;
  if (status == PLAYING || status == OPENING)
    pause_audio(1);
  else if (status == PAUSED)
    pause_audio(0);
  else
    begin(queue, song, 1);

  dirty = 1;
}
static void list(int a) {
  mix_view = -1;
  view = a;
  back = page;
  page = LIST;
  int focus = view == queue ? song : clamp((length(view) - 1) / 2, 0, 2);
  scroll = (focus - 2) * 54;
  if (focus == 2)
    scroll = -20;
}
typedef struct {
  int down, x, y, last, start, when, moved, hold, wheel, edge, seek, target,
      oldscroll;
  float angle, base, velocity, acc;
} Touch;
static Touch d;
static float angle(int x, int y) { return atan2f(y - 180, x - 180); }
#include "motion.inc"
static void play_album(int a) {
  int page_from_wall = page == WALL;
  if (page_from_wall || (page == LIST && back == WALL))
    artist_queue = shelf == DISCOGRAPHY;
  int st = status;
  int from_mix = mix_queue >= 0;
  mix_queue = -1;
  if (from_mix || queue != a || st == STOPPED || st == ENDED ||
      st >= ERROR_AUDIO)
    begin(a, 0, 1);
  else if (st == PAUSED)
    pause_audio(0);
  page = COVER;
  lastTap = 0;
  opening = page_from_wall && !controls ? now + 400 : 0;
}
#include "roam.inc"
#include "playback.inc"
#include "mixqueue.inc"
#include "browse.inc"
#include "mixscroll.inc"
static void settings(void);
static void setting_action(int, int);
#include "seek.inc"
enum { ORDER_WIDTH = 112, ACTION_SIZE = 48, ACTION_Y = 254 };
static int order_hit(int x, int y) {
  int dx = abs(x - 180) - (ORDER_WIDTH - ACTION_SIZE) / 2;
  return hypotf(dx > 0 ? dx : 0, y - ACTION_Y) < ACTION_SIZE / 2;
}
static void classic_touch(int x, int y, int down) {
  if (!down && !d.down)
    return;
  reset_text();
  dirty = 1;
  if (!d.down) {
    held_row = 0;
    if (page == COVER)
      opening = 0;
    if (!down)
      return;
    if (page == WALL)
      index_until = 0;
    brake = page == WALL && wall_count() > 1 && speed &&
            fabsf(position - wall) > .02f;
    if (brake) {
      speed = 0;
      position = wall = wrap(nearest(position), wall_count());
    }
    pull = (page == WALL || page == LIST || page >= COVER) && y < 26 &&
           abs(x - 180) < 76;
    int r = hypotf(x - 180, y - 180);
    d = (Touch){.down = 1,
                .x = x,
                .last = x,
                .y = y,
                .start = now,
                .when = now,
                .angle = angle(x, y),
                .oldscroll = sheet           ? choice_scroll
                             : page == MENU  ? menu_scroll
                             : page == MATCH ? match_scroll
                                             : scroll,
                .base = position,
                .hold = !brake && page == WALL && wall_count() && r < 148 &&
                        abs(x - 180) < 109 && abs(y - 172) < 109,
                .wheel = page == WALL && wall_count() && r >= 156 &&
                         !(y < 62 && abs(x - 180) < 72),
                .edge = page == COVER && r >= 116 && queue >= 0 &&
                        current()->seconds > 0};
    return;
  }
  d.last = x;
  int dx = x - d.x, dy = y - d.y, dt = now - d.start;
  if (sheet) {
    sheet_touch(x, y, dx, dy, down);
    return;
  }
  if (brake) {
    // A tap stops the glide. A second swipe can start on the same contact.
    if (hypotf(dx, dy) < 10) {
      if (!down)
        brake = d.down = 0;
      return;
    }
    brake = 0;
  }
  tick_hold();
  if (pull && !d.moved && !d.seek && dy > 10 && dy > abs(dx) * 1.3f)
    pull = 2;
  if (pull == 2) {
    if (!down) {
      d.down = pull = 0;
      if (dy > 62)
        settings();
    }
    return;
  }
  if (page >= SETTINGS && page <= CONFIRM) {
    if (!down) {
      d.down = 0;
      if (dx > 50 && dx > abs(dy))
        setting_action(180, 0);
      else if (hypotf(dx, dy) < 12)
        setting_action(x, y);
    }
    return;
  }
  float a = angle(x, y), delta = remainderf(a - d.angle, 2 * M_PI);
  d.angle = a;
  seek_motion(x, y, delta);
  if (hypotf(dx, dy) >= (d.hold && dt >= 530 ? 18 : page == WALL ? 10 : 7))
    d.moved = 1;
  if (d.seek) {
    if (!down && d.seek == 2)
      play((Item){source, current()}, d.target, status == PAUSED);
  } else if (page == WALL && wall_count() && d.moved) {
    drag_wall(x, y, dx, dy, delta, down);
  } else if (page == MATCH && match_state == M_READY && d.moved &&
             abs(dy) > abs(dx)) {
    match_scroll =
        clamp(d.oldscroll - dy, 0, clamp((results - 4) * 60, 0, 1000));
  } else if (page == LIST && mix_view >= 0 && d.moved) {
    scroll_mix(dx, dy, down);
  } else if (page == LIST && d.moved && abs(dy) > abs(dx)) {
    action = -1;
    if (list_count())
      scroll = clamp(d.oldscroll - dy, -108, (list_count() - 3) * 54);
  } else if (page == MENU && d.moved && abs(dy) > abs(dx)) {
    menu_scroll=clamp(d.oldscroll-dy,0,116);
  }
  if (down)
    return;
  if (page == MATCH && d.moved && match_state == M_READY)
    match_scroll = (match_scroll + 30) / 60 * 60;
  d.down = 0;
  if (d.seek) {
    d.seek = 0;
    return;
  }
  int horizontal = abs(dx) > 38 && abs(dx) > abs(dy) * 1.15f;
  if (page == MATCH || page == PREVIEW) {
    if ((horizontal && dx > 0) || (!d.moved && y < 57 && abs(x - 180) < 82)) {
      if (page == PREVIEW) {
        page = MATCH;
        count = 0;
      } else
        leave_match();
    } else if (!d.moved && page == MATCH) {
      if (match_state == M_READY && y >= 60 && y < 300) {
        int k = (match_scroll + y - 60) / 60;
        if (k < results) {
          candidate = k;
          strcpy(lrc, candidates[k].text);
          parse_lines();
          page = PREVIEW;
        }
      } else if (match_state != M_CONNECTING && match_state != M_LOADING &&
                 match_state != M_READY && abs(y - 235) < 29 &&
                 abs(x - 180) < 82)
        search_lyrics();
    } else if (!d.moved && page == PREVIEW && abs(y - 273) < 28 &&
               abs(x - 180) < 82) {
      if (count && match_save(current(), candidate))
        leave_match();
      else {
        count = 0;
        match_state = M_WRITE;
        page = MATCH;
      }
    }
  } else if (page == LIST) {
    if (mix_view < 0 || mix_axis != 1)
      row_touch(x, y, dx, horizontal, dt);
  } else if (page == WALL && !d.moved) {
    if (y < 62 && abs(x - 180) < 78)
      page = MENU;
    else if (d.hold && shelf == PLAYLISTS) {
      int id = wrap(wall, mixes.count);
      if (dt >= 530)
        start_mix(id, -1);
      else
        mix_list(id);
    } else if (d.hold && shelf == ARTISTS) {
      if (dt < 530)
        browse(DISCOGRAPHY, wall_album(wall));
    } else if (d.hold && dt >= 530) {
      play_album(wall_album(wall));
    } else if (d.hold)
      list(wall_album(wall));
    else if (wall_count() > 1 && abs(y - 175) < 100 && abs(x - 180) > 108) {
      wall += x < 180 ? -1 : 1;
      speed = 1;
    }
  } else if (page == ROAM_PREFS) {
    if (horizontal && dx > 0)
      page = MENU;
    else if (!d.moved) {
      if (y < 67)
        page = MENU;
      else if (y < 117)
        field.drift = !field.drift;
      else if (y < 167)
        field.pace = (field.pace + 1) % 3;
      else if (y < 217)
        field.shade = !field.shade;
      else if (y < 267) {
        shuffle_grid(field.seed * 1664525u + 1013904223u);
        page = WALL;
      } else if (y < 317)
        page = WALL;
      save_theme();
    }
  } else if (page == MENU) {
    if (horizontal && dx > 0) {
      page = WALL;
      return;
    }
    if (d.moved)
      return;
    if (y < 60) {
      page = WALL;
      return;
    }
    int slot = y + menu_scroll - 117;
    if (y >= 345 || (slot >= 245 && menu_scroll < 65))
      return;
    if (slot < 0) {
      if (queue >= 0 && menu_scroll <= 17) {
        page = COVER;
        opening = lastTap = 0;
      }
    } else if (slot < 147) {
      int a = roaming() ? grid_at(180, 180, 1) : wall_album(wall);
      field.enabled = 0;
      save_theme();
      if (slot >= 98) {
        start_work(MIX_WALL, -1, -1, -1, -1);
        return;
      }
      browse(slot < 49 ? ALL_ALBUMS : ARTISTS, a);
      speed = 0;
      page = WALL;
    } else if (slot < 196 && lib.count) {
      if (roaming())
        page = ROAM_PREFS;
      else {
        int a = wall_album(wall);
        field.enabled = 1;
        if (field.count != lib.count)
          shuffle_grid(field.seed);
        browse(ALL_ALBUMS, a);
        speed = 0;
        page = WALL;
        save_theme();
      }
    } else if (slot >= 196 && slot < 245)
      settings();
    else if (slot >= 245 && slot < 294 && y < 345)
      quit = 1;
  } else if (page >= COVER) {
    if (horizontal) {
      if (dx > 0) {
        if (page == COVER && roaming() && field.selected == queue && !controls)
          field.returning = now + 400;
        opening = 0;
        page = WALL;
      } else
        queue_list();
    } else if (abs(dy) > 38 && abs(dy) > abs(dx) * 1.15f) {
      page =
          COVER + wrap((int)page - COVER + (dy < 0 ? 1 : -1), INFO - COVER + 1);
      lastTap = opening = 0;
    } else if (page == LYRICS && !count && !d.moved && abs(x - 180) < 80 &&
               abs(y - 225) < 29) {
      search_lyrics();
    } else if (page == INFO && !d.moved && abs(y - 157) < 17) {
      list(queue);
    } else if (page == INFO && !d.moved && abs(y - ACTION_Y) < ACTION_SIZE / 2) {
      if (hypotf(x - 88, y - ACTION_Y) < ACTION_SIZE / 2)
        choose(queue, song);
      else if (order_hit(x, y)) {
        order = (order + 1) % 4;
        save_playback();
        reset_shuffle();
      } else if (hypotf(x - 272, y - ACTION_Y) < ACTION_SIZE / 2)
        queue_list();
    } else if (page == COVER && !d.moved) {
      if (abs(x - 180) > 55 && lastTap && now - lastTap < 320 &&
          (tx - 180) * (x - 180) > 0 && hypotf(x - tx, y - ty) < 48) {
        controls = prior_controls;
        advance(x > 180 ? 1 : -1, 0);

        lastTap = 0;
      } else if ((controls || status >= ERROR_AUDIO) &&
                 hypotf(x - 180, y - 281) < 40) {
        toggle();
        lastTap = 0;
      } else {
        lastTap = now;
        tx = x;
        ty = y;
        prior_controls = controls;
        controls = !controls;
      }
    }
  }
}
static void touch(int x, int y, int down) {
  if (down && !d.down)
    toast_until = 0;
  if (page != MENU)
    menu_scroll = 0;
  if (page != LIST)
    action = -1;
  if (down && !d.down && !mix_brake) {
    if (job.op == MIX_PICK || job.op == MIX_WALL)
      job.cancelled = 1;
    mix_axis = 0;
    mix_brake = page == LIST && mix_view >= 0 && glide_ms;
    glide_ms = 0;
  }
  if (mix_brake) {
    if (!down)
      mix_brake = 0;
    return;
  }
  if (down && (lib.count || shelf == PLAYLISTS))
    pending_focus = browse_pending = 0;
  if (!down)
    browse_due = now + 850;
  if (page == WALL && roaming())
    grid_input(x, y, down);
  else
    classic_touch(x, y, down);
}
static int pressed(int y, int width, int height) {
  return d.down && !d.moved && !d.seek && abs(d.x - 180) < width / 2 &&
         abs(d.y - y) < height / 2;
}
static void primary(int y, const char *title) {
  int down = pressed(y, 160, 56);
  capsule(180, y, 156, 50, down, 1);
  Color saved = ink;
  ink = paper;
  label(180, y + down, 140, 18, 0, 256, "%s", title);
  ink = saved;
}
static void menu_row(int y, const char *title) {
  label(180, y, 224, 18, 0, pressed(y, 224, 48) ? 140 : 256, "%s", title);
  if (y != 287)
    pill(180, y + 28, 202, 2, 0, ink, 26);
}
#include "system_volume.inc"
#include "settings.inc"
static void match_screen(void) {
  background(queue);
  label(180, 36, 176, 16, 0, 220, page == PREVIEW ? "‹  匹配结果" : "‹  歌词");
  if (page == PREVIEW) {
    Candidate *c = &candidates[candidate];
    label(180, 83, 240, 20, 0, 256, "%s", c->title);
    label(180, 110, 276, 15, 0, 197, "%s · %d:%02d", c->artist, c->seconds / 60,
          c->seconds % 60);
    int line = 0;
    while (line + 1 < count && lines[line + 1].at <= elapsed)
      line++;
    for (int i = 0; i < 3 && line + i < count; i++)
      label(180, 154 + i * 33, 310, i ? 16 : 19, 0, i ? 175 : 256, "%s",
            lines[line + i].text);
    primary(273, "使用此歌词");
    return;
  }
  if (match_state == M_READY) {
    for (int i = match_scroll / 60; i < results; i++) {
      int y = 90 + i * 60 - match_scroll;
      if (y < 76)
        continue;
      if (y > 285)
        break;
      Candidate *c = candidates + i;
      int width = abs(y - 180) > 74 ? 228 : 282;
      label(180, y - 10, width, 18, 0, 256, "%s · %d:%02d", c->title,
            c->seconds / 60, c->seconds % 60);
      label(180, y + 12, width, 14, 0, 182, "%s · %s", c->artist, c->album);
      if (y < 240)
        pill(180, y + 29, 224, 2, 0, ink, 29);
    }
    return;
  }
  const char *title = "匹配暂不可用", *hint = "请检查网络连接";
  switch (match_state) {
  case M_OFFLINE:
    hint = "请先打开 Wi-Fi";
    break;
  case M_CONNECTING:
    title = "正在连接 Wi-Fi";
    label(180, 180, 300, 23, 0, 256, "%s", title);
    return;
  case M_LOADING:
    title = "正在匹配歌词";
    hint = current()->title;
    break;
  case M_EMPTY:
    title = "未找到同步歌词";
    hint = "请检查曲名和艺人信息";
    break;
  case M_LIMIT:
    hint = "请求频繁，请稍后重试";
    break;
  case M_WRITE:
    title = "无法保存歌词";
    hint = "请检查 TF 卡剩余空间";
    break;
  default:
    break;
  }
  label(180, 141, 300, 23, 0, 256, "%s", title);
  label(180, 177, 295, 17, 0, 206, "%s", hint);
  if (match_state != M_LOADING)
    primary(235, match_state == M_OFFLINE ? "连接并重试" : "重试");
}
static void sleeve(int slot, int x, int y, int size, float angle, int alpha,
                   int center) {
  int a = wall_album(slot);
  if (shelf == PLAYLISTS) {
    Mix *m = &mixes.items[wrap(slot, mixes.count)];
    if (custom_sleeve(&m->cover, x, y, size, angle, alpha, center)) return;
    if (m->tiles)
      collage(m->art, m->tiles, x, y, size, angle, alpha, center);
    else {
      pill(x, y, size, size, 14, ink, alpha / 7);
      label(x, y, size, 52, 0, alpha, "♫");
    }
  } else if (shelf == ARTISTS) {
    Artist *artist = &people[wrap(slot, person_count)];
    collage(albums + artist->first, artist->count, x, y, size, angle, alpha,
            center);
  } else if (center)
    wall_cover(a, x, y, size, angle, alpha, 16);
  else
    cover(a, x, y, size, angle, alpha, 17);
}
static void prime_sleeve(int slot) {
  slot = wrap(slot, wall_count());
  if (shelf == PLAYLISTS) {
    Mix *m = mixes.items + slot;
    if (!prime_custom(&m->cover)) prime_art(m->art,m->tiles);
  } else if (shelf == ARTISTS) {
    Artist *artist = people + slot;
    prime_art(albums + artist->first,artist->count);
  } else {
    int id = wall_album(slot);
    prime_art(&id,1);
  }
}
static void draw_wall(int slot) {
  int a = wall_album(slot);
  int center = nearest(position);
  static int direction = 1;
  static float previous;
  int count = wall_count();
  if (count) {
    float delta = remainderf(position-previous,count);
    if (fabsf(delta) > .001f) direction = delta > 0 ? 1 : -1;
    previous = position;
    // Paint back to front, but request centre first, then both visible sides.
    prime_sleeve(center);
    if (count > 1) prime_sleeve(center+direction);
    if (count > 2) prime_sleeve(center-direction);
  }
  if (shelf == PLAYLISTS && count) {
    int next = wrap(center + (position < center ? -1 : 1), count);
    custom_background(&mixes.items[slot].cover, a, &mixes.items[next].cover,
                      wall_album(next), position - center);
  } else if (a < 0)
    background(-1);
  else
    wall_background(a, wall_album(center + (position < center ? -1 : 1)),
                    position - center);
  int dt = shelf != ARTISTS && d.down && d.hold && !d.moved ? now - d.start : 0;
  float press = fminf(1, fmaxf(0, (dt - 100) / 430.f));
  float bounce =
      dt > 530 ? expf(-(dt - 530) / 150.f) * cosf((dt - 530) / 55.f) : 0;
  int alpha = 256 * (1 - press);
  for (int i = -1; i <= 1; i++) {
    if (!i || wall_count() < 2)
      continue;
    float diff = center + i - position;
    if (fabsf(diff) > 1.52f)
      continue;
    sleeve(i + center, 180 + diff * 205, 172 + fabsf(diff) * 12,
           clamp(218 - fabsf(diff) * 46, 116, 218), diff * .22f,
           alpha * fminf(1, 1.33f - .66f * fabsf(diff)), 0);
  }
  if (alpha) {
    int down = pressed(37, 144, 46);
    label(171, 37 + down, 126, 16, 0, down ? alpha / 2 : alpha, "%s",
          shelf == PLAYLISTS     ? "播放列表"
          : shelf == ARTISTS     ? "艺术家"
          : shelf == DISCOGRAPHY ? people[person].name
                                 : "我的音乐");
    chevron(shelf == DISCOGRAPHY ? 244 : 215, 38 + down, alpha * 4 / 5);
    if (shelf == PLAYLISTS && slot < 0) {
      label(180, 175, 264, 17, 0, 220, "请在电脑上创建播放列表");
      return;
    }
    if (a < 0 && shelf != PLAYLISTS) {
      if (scanning) {
        sync_status(165, 204, 21);
        return;
      }
      label(180, 178, 280, 21, 0, 256,
            scan_state < 0 ? sync_error()
                             : "暂无本地音乐");
      label(180, 211, 274, 14, 0, 180,
            scan_state < 0 ? "在设置中重试" : "请先在系统中更新曲库");
      return;
    }
    Track *t = a < 0 ? NULL : track(a, 0);
    const char *name = shelf == PLAYLISTS ? mixes.items[slot].name
                       : shelf == ARTISTS ? people[slot].name
                                          : t->album;
    if (!d.down && !speed && position == wall)
      focus_label(180, 302, 226, 22, 0, alpha, name, a, now, 36);
    else {
      reset_text();
      label(180, 302, 226, 22, 0, alpha, "%s", name);
    }
    if (shelf == PLAYLISTS)
      label(180, 328, 172, 16, 0, alpha * 4 / 5, "%d 首歌曲",
            mixes.items[slot].valid);
    else if (shelf == ARTISTS)
      label(180, 328, 172, 16, 0, alpha * 4 / 5, "%d 张专辑",
            people[slot].count);
    else
      label(180, 328, 172, 16, 0, alpha * 4 / 5, "%s", t->artist);
  }
  if (a < 0 && shelf!=PLAYLISTS)
    return;
  float k = dt >= 530 ? bounce : press;
  float diff = center - position;
  sleeve(center, 180 + diff * 205, 172 + 7 * k + fabsf(diff) * 12,
         clamp(218 - fabsf(diff) * 46 - 26 * k, 96, 230),
         diff * .22f - .035f * k, 256, 1);
  if (count > 3) prime_sleeve(center+2*direction);
  if (count > 4 && shelf != ARTISTS && shelf != PLAYLISTS)
    prime_sleeve(center+3*direction);
  if (index_until > now) {
    int opacity = clamp((index_until - now) * 2, 0, 256);
    orbit_meter(position / wall_count(), opacity);
  }
}
#include "mixdraw.inc"
static void render(void) {
  static int last_page = -1;
  if (last_page != (int)page || d.down) {
    reset_text();
    last_page = page;
  }
  art_frame(now,
            page == WALL && (speed || position != wall || (d.down && d.moved)));
  int a = wall_album(wall);
  if (page >= SETTINGS && page <= CONFIRM)
    draw_settings();
  else if (page == WALL && roaming()) {
    if (now < field.returning && queue >= 0 && queue == field.selected)
      grid_transition(1);
    else {
      field.returning = 0;
      draw_grid();
    }
  } else if (page == ROAM_PREFS) {
    background(-1);
    label(180, 43, 174, 17, 0, 230, "‹  漫游设置");
    const char *pace[] = {"漂移速度　慢", "漂移速度　标准", "漂移速度　快"};
    const char *options[] = {
        field.drift ? "自动漂移　开" : "自动漂移　关", pace[field.pace],
        field.shade ? "聚光暗角　开" : "聚光暗角　关", "重新洗牌", "返回漫游"};
    for (int i = 0; i < 5; i++) {
      int y = 92 + i * 50;
      label(180, y, 220, 18, 0, pressed(y, 220, 50) ? 140 : 256, "%s",
            options[i]);
      if (i < 4)
        pill(180, y + 25, 188, 2, 0, ink, 30);
    }
  } else if (page == WALL) {
    draw_wall(wall_count() ? wrap(nearest(position), wall_count()) : -1);
    if (scanning && wall_count() && !d.down && !speed)
      sync_bar(55, 94);
  } else if (page == MENU) {
    menu_draw(a);
  } else if (page == MATCH || page == PREVIEW) {
    match_screen();
  } else if (page == LIST) {
    list_draw();
  } else {
    Track *t = current();
    int sec = t->seconds;
    if (page == COVER) {
      if (now < opening && roaming() && field.selected == queue)
        grid_transition(0);
      else if (now < opening) {
        background(queue);
        float f = (opening - now) / 400.f;
        f = f * f * f;
        cover(queue, 180, 180 - 8 * f, 360 - 142 * f, 0, 256, 16 * f);
      } else {
        if (controls || d.seek || status >= ERROR_AUDIO) {
          background(queue);
          int ms = d.seek ? d.target : elapsed;
          dial(ms / (sec * 1000.f));
          if (d.seek) {
            label(180,145,280,16,0,210,"沿圈转动 · 松手定位");
            label(180, 104, 270, 25, 0, 256, "%d:%02d / %d:%02d", ms / 60000,
                  ms / 1000 % 60, sec / 60, sec % 60);
          } else if (status >= ERROR_AUDIO) {
            label(180, 103, 292, 19, 0, 256, "%s",
                  status == BUSY ? "声卡占用 · 点按重试"
                                 : "播放失败 · 点按重试");
          } else
            cover(queue, 180, 103, 146, 0, 256, 16);
          label(180, 200, 305, 22, 0, 256, "%s", t->title);
          label(180, 226, 278, 16, 0, 209, "%s", t->artist);
          transport(status == PLAYING || status == OPENING,
                    pressed(281, 76, 76));
        } else
          cover(queue, 180, 180, 361, rotation, 256, 0);
      }
    } else if (page == LYRICS) {
      background(queue);
      if (!count) {
        label(180, 133, 282, 23, 0, 256, "暂无同步歌词");
        label(180, 169, 285, 16, 0, 197, "%s · %s", t->title, t->artist);
        primary(225, "匹配歌词");
      } else {
        draw_lyrics(d.down);
      }
    } else {
      background(queue);
      char number[48];
      source_number(number, sizeof number);
      label(180, 53, 220, 14, 0, 207, "%s%d:%02d", number, sec / 60, sec % 60);
      label(180, 98, 278, 26, 0, 256, "%s", t->title);
      label(180, 130, 306, 18, 0, 239, "%s", t->artist);
      label(180, 157, 317, 15, 0, 191, "%s%s%s  ›", t->album,
            *t->year ? " · " : "", t->year);
      char bits[32] = "";
      if (t->bits > 0)
        snprintf(bits, sizeof bits, "%d bit / ", t->bits);
      int lossless = !strcmp(t->format, "FLAC") || !strcmp(t->format, "ALAC");
      capsule(180, 196, 282, 32, 0, 0);
      label(180, 196, 272, 15, 0, 250, "%s%s   %s%.4g kHz",
            lossless ? "无损  " : "", t->format, bits, t->rate / 1000.);
      const char *names[] = {"顺序播放", "专辑循环", "单曲循环", "随机播放"};
      int down = d.down && !d.moved && order_hit(d.x, d.y);
      sign_button(88, ACTION_Y, ACTION_SIZE, 1);
      capsule(180, ACTION_Y, ORDER_WIDTH, ACTION_SIZE, down, 1);
      Color saved = ink;
      ink = paper;
      order_icon(order, ACTION_Y + down);
      label(192, ACTION_Y + down, 72, 16, 0, 256, "%s",
            mix_queue >= 0 && order == 1 ? "列表循环" : names[order]);
      ink = saved;
      capsule(272, ACTION_Y, ACTION_SIZE, ACTION_SIZE,
              d.down && !d.moved && hypotf(d.x - 272, d.y - ACTION_Y) < ACTION_SIZE / 2, 0);
      queue_icon(272, ACTION_Y);
    }
  }
  if (d.down && d.moved && !d.seek && pull != 2 &&
      (page == LIST || page >= COVER)) {
    int dx = d.last - d.x;
    if (abs(dx) > 18 && (dx > 0 || page != LIST))
      pill(dx > 0 ? 10 : 350, 180, 6, 52, 3, 0xffffff, 170);
  }
  if (sheet)
    draw_sheet();
  if (now < toast_until) {
    pill(180, 180, 258, 46, 23, 0x161619, 228);
    Color saved = ink;
    ink = 0xffffff;
    label(180, 180, 237, 16, 0, 256, "%s", toast);
    ink = saved;
  }
  if (now < volume_until)
    volume_overlay(volume, max_volume);
}
#include "panel.inc"
static int fb, keys, input;
static struct fb_var_screeninfo original, v;
static struct fb_fix_screeninfo fix;
static unsigned char *buffer;
static unsigned brightness = 60;
static int display(void) {
  fb = open("/dev/fb0", O_RDWR);
  if (fb < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &original) ||
      ioctl(fb, FBIOGET_FSCREENINFO, &fix))
    return 1;
  v = original;
  fprintf(stderr, "fb %u %u %u stride=%u red=%u offset=%u\n", v.xres, v.yres,
          v.bits_per_pixel, fix.line_length, v.red.offset, v.yoffset);
  if (v.xres != 360 || v.yres != 360 || v.bits_per_pixel != 32 ||
      v.yres_virtual < 720 || fix.line_length < 1440 ||
      fix.smem_len < 720 * fix.line_length)
    return 1;
  buffer = mmap(NULL, fix.smem_len, PROT_WRITE | PROT_READ, MAP_SHARED, fb, 0);
  input = open("/dev/input/event1", O_RDONLY | O_NONBLOCK);
  keys = disc_hw_keys_open();
  disc_hw_backlight_get(&brightness);
  if (!brightness)
    brightness = 60;
  disc_hw_screen_set(brightness);
  disc_hw_touch_set_awake(1);
  return input < 0 || buffer == MAP_FAILED;
}
static void present(void) {
  v.yoffset = v.yoffset ? 0 : 360;
  panel_frame(buffer + v.yoffset * fix.line_length, fix.line_length);
  if (ioctl(fb, FBIOPAN_DISPLAY, &v))
    quit = 1;
}
static void volume_key(disc_hw_key key) {
  adjust_volume(key == DISC_HW_KEY_VOLUME_UP ? 1 : -1);
  volume_until = now + 1100;
  dirty = 1;
}
static void inputs(void) {
  struct input_event e;
  static int x, y, down;
  while (read(input, &e, sizeof e) == sizeof e) {
    if (e.type == EV_ABS) {
      if (e.code == ABS_MT_POSITION_X || e.code == ABS_X)
        x = e.value;
      if (e.code == ABS_MT_POSITION_Y || e.code == ABS_Y)
        y = e.value;
      if (e.code == ABS_MT_TRACKING_ID)
        down = e.value >= 0;
    }
    if (e.type == EV_KEY && e.code == BTN_TOUCH)
      down = e.value != 0;
    if (e.type == EV_SYN && e.code == SYN_DROPPED) {
      d = (Touch){0};
      mix_brake = glide_ms = 0;
      down = 0;
    }
    if (e.type == EV_SYN && e.code == SYN_REPORT && !off)
      panel_touch(x, y, down);
  }
  unsigned code;
  int value;
  while (keys >= 0 && disc_hw_keys_read(keys, &code, &value) == 1) {
    if (value != 1)
      continue;
    reset_text();
    dirty = 1;
    disc_hw_key k = disc_hw_key_from_code(code);
    if (k == DISC_HW_KEY_PLAY)
      toggle();
    if (k == DISC_HW_KEY_POWER) {
      off = !off;
      d = (Touch){0};
      mix_brake = glide_ms = 0;
      down = 0;
      field.vx = field.vy = 0;
      field.returning = 0;
      if (off) {
        disc_hw_touch_set_awake(0);
        disc_hw_screen_set(0);
      } else {
        disc_hw_screen_set(brightness);
        disc_hw_touch_set_awake(1);
      }
      dirty = 1;
    }
    if (k == DISC_HW_KEY_VOLUME_UP || k == DISC_HW_KEY_VOLUME_DOWN)
      volume_key(k);
  }
}
static int reserve_views(const Library *l) {
  return reserve_artists(l->count) && reserve_grid(l->count) &&
         reserve_shuffle(l->total);
}
#include "scan.inc"

static void rotate_disc(int state, int was_off, int dt) {
  if (state == PLAYING && !off && !was_off)
    rotation = fmodf(rotation + dt * 2 * M_PI / 32000, 2 * M_PI);
}
static int finish_track(void) {
  if (advance(1, 1))
    return OPENING;
  stop_audio();
  elapsed = current()->seconds * 1000;
  return STOPPED;
}
#include "regression.inc"
int run(int test) {
  signal(SIGTERM, finish);
  signal(SIGINT, finish);
  if (init_font())
    return 5;
  system_volume();
  art_start();
  if (test == 2) {
    if (source->catalog(&lib) || !reserve_views(&lib))
      return 6;
    group_artists();
    reload_mixes();
    return regression(0);
  }
  if (!test) turns = system_turns();
  if (display())
    return 6;
  if (source->catalog(&lib) || !reserve_views(&lib))
    free_library(&lib);
  group_artists();
  reload_mixes();
  int rc = 0;

  if (test)
    rc = lib.count ? regression(1) : 6;
  else {
    int start = clock_ms(), last = 0, prev = -1, paint = 0;
    dirty = 1;
    srand(time(NULL));
    restore_session();
    refresh();
    render();
    present();
    int warm = wall_album(wall);
    warm_audio(warm >= 0 ? track(warm, 0)->rate : 44100);
    int inactive = 0;
    while (!quit) {
      now = (int)((unsigned)clock_ms() - (unsigned)start) + 1;
      save_volume(0);
      check_wifi();
      int syncing = scanning;
      finish_work(0);
      if (!sheet && !job.op) {
        apply_scan();
        if (syncing && !scanning && scan_state == 1) {
          glide_ms = 0;
          restore_browse();
        }
      }
      if (syncing && !scanning && pending_focus && page == WALL && queue < 0) {
        if (scan_state == 1)
          restore_album();
        pending_focus = 0;
      }
      if (now > 30000 && queue < 0)
        idle_audio();
      if (match_poll() || art_poll())
        dirty = 1;
      int was_off = off;
      inputs();
      coast_mix();
      row_hold();
      if (browse_due && now >= browse_due && !d.down && !speed) {
        save_browse();
        browse_due = 0;
      }
      tick_hold();
      if (rescan)
        refresh();
      int st = status;
      if (st == ENDED || st >= ERROR_AUDIO) {
        if (!inactive)
          inactive = now;
        if (now - inactive > 30000) {
          stop_audio();
          st = status;
        }
      } else
        inactive = 0;
      if (st != prev) {
        dirty = 1;
        prev = st;
        if (queue >= 0 && (st == PLAYING || st == ENDED)) {
          remember_album();
          browse_due = now + 850;
        }
        if (st == ENDED && queue >= 0) {
          if (d.edge || d.seek) d = (Touch){0};
          prev = finish_track();
          inactive = 0;
        }
      }
      rotate_disc(st, was_off, now - last);
      last = now;
      if (!off && now - paint >= 32) {
        if (page == WALL && roaming()) {
          if (field.returning)
            dirty = 1;
          else if (!was_off)
            glide_grid(now - paint);
        } else
          coast(now - paint);
        if (scanning && scan_percent < 0 &&
            (page == SETTINGS || (page == WALL && !roaming())))
          dirty = 1;
        if (text_wake && now >= text_wake)
          dirty = 1;
        if (page == WALL && index_until > now && index_until - now <= 128)
          dirty = 1;
        if ((page == LYRICS && count && now - lyric_tick < 220) ||
            (d.down && d.hold && !d.moved && now - d.start <= 1300) ||
            (page == COVER && (st == PLAYING || opening)) ||
            (page == LYRICS && count && st == PLAYING &&
             elapsed != lyric_painted_ms && now - paint >= (sweeping ? 48 : 180)) ||
            ((page == LIST || page == PREVIEW) && st == PLAYING && now - paint >= 180))
          dirty = 1;
        int *timers[] = {&index_until, &volume_until, &opening, &toast_until};
        for (unsigned i = 0; i < sizeof timers / sizeof timers[0]; i++)
          if (*timers[i] && now >= *timers[i]) {
            *timers[i] = 0;
            dirty = 1;
          }
        if (dirty) {
          render();
          present();
          dirty = 0;
          paint = now;
        }
      }
      usleep(off ? 30000 : 8000);
    }
  }
  finish_work(1);
  stop_stage();
  if (!test)
    save_browse();
  save_volume(1);
  match_cancel();
  wifi_stop();
  stop_audio();
  if (network > 0)
    waitpid(network, NULL, 0);
  if (scanning > 0) {
    kill(scanning, SIGTERM);
    waitpid(scanning, NULL, 0);
    close_progress();
  }
  if (off) {
    disc_hw_screen_set(brightness);
    disc_hw_touch_set_awake(1);
  }
  ioctl(fb, FBIOPAN_DISPLAY, &original);
  return rc;
}
