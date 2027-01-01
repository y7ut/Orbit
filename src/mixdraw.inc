static void sign_button(int x, int y, int size, int plus) {
  capsule(x, y, size, size,
          d.down && !d.moved && hypotf(x - d.x, y - d.y) < size / 2, 0);
  pill(x, y, 16, 2, 0, ink, 220);
  if (plus)
    pill(x, y, 2, 16, 0, ink, 220);
}
static void menu_draw(int a) {
  if (job.op == MIX_WALL && atomic_load(&job.done) && !job.cancelled)
    prime_entry(&job.result);
  else if (!job.op)
    prime_entry(&mixes);
  background(roaming() ? grid_at(180, 180, 1) : a);
  int top = 89 - menu_scroll;
  if (top >= 72) {
    if (queue >= 0) {
      cover(queue, 110, top, 36, 0, 256, 7);
      label(140, top - 10, 130, 17, -1, 256,
            status == STOPPED  ? "已播完"
            : status == PAUSED ? "已暂停"
                               : "正在播放");
      label(140, top + 10, 130, 14, -1, 202, "%s", current()->title);
    } else
      label(180, top, 210, 17, 0, 150, "暂无播放记录");
  }
  const char *rows[] = {
      roaming() ? "回到经典" : "我的音乐", "艺术家", "播放列表",
      roaming() ? "漫游设置" : "进入漫游", "设置",   "退出 Orbit"};
  for (int i = 0; i < 6; i++) {
    int y = 141 + i * 49 - menu_scroll;
    if (y < 47 || y > 358)
      continue;
    pill(180, y - 24, 204, 2, 0, ink, 30);
    label(180, y, 210, 18, 0,
          pressed(y, 210, 49) || (i == 3 && !lib.count) ? 140 : 256, "%s",
          rows[i]);
  }
  menu_fade(menu_scroll);
  label(180, 35, 192, 17, 0, 235, "‹  %s", roaming() ? "漫游" : shelf_name());
}
static void list_draw(void) {
  Mix *m = mix_view < 0 ? NULL : &mixes.items[mix_view];
  if (m) custom_background(&m->cover, m->tiles ? m->art[0] : -1, NULL, -1, 0);
  else background(view);
  if (m && back == WALL) {
    m->visited = 1;
    m->saved_scroll = scroll;
  }
  int n = list_count(), focus = clamp((scroll + 135) / 54, 0, n - 1);
  for (int i = scroll < 0 ? 0 : scroll / 54; i < n; i++) {
    int y = 72 + i * 54 - scroll;
    if (!row_visible(y)) {
      if (y > 180)
        break;
      continue;
    }
    int inset = clamp(190 - sqrtf(32400 - (y - 180) * (y - 180)), 30, 140);
    int a = m ? m->rows[i].a : view, t = m ? m->rows[i].t : i;
    Track *r = a < 0 ? NULL : track(a, t);
    int alpha = clamp((180 - abs(y - 180)) * 4, 0, r ? 256 : 138);
    int selected = m ? mix_view == mix_queue && !detached && mix_pos == i
                     : view == queue && song == i;
    int x = inset + 38;
    if (action == i) {
      sign_button(338 - inset, y, 40, !m);
      x = inset + 8;
    } else {
      if (selected) {
        for (int j = -2; j <= 2; j++)
          pill(inset + 17 + j * 4, y, 2, 8 + ((j + 2) * 7 + elapsed / 145) % 13,
               0, ink, 240);
      } else
        label(inset + 17, y, 34, 13, 0, alpha * 4 / 5, "%02d", i + 1);
      if (r)
        label(355 - inset, y, 48, 13, 1, alpha * 4 / 5, "%d:%02d",
              r->seconds / 60, r->seconds % 60);
      else
        label(355 - inset, y, 48, 14, 1, alpha, "失效");
    }
    int width = 304 - inset - x, ty = m ? y - 9 : y,
        size = m ? 17 : 18 + selected;
    char missing[256];
    const char *name;
    if (r)
      name = r->title;
    else {
      MixRow row = m->rows[i];
      size_t end = row.end;
      while (end > row.start &&
             (m->raw[end - 1] == '\n' || m->raw[end - 1] == '\r'))
        end--;
      size_t start = end;
      while (start > row.start && m->raw[start - 1] != '/' &&
             m->raw[start - 1] != '\\')
        start--;
      snprintf(missing, sizeof missing, "%.*s", (int)(end - start),
               m->raw + start);
      name = missing;
    }
    if (i == focus && !d.down)
      focus_label(x, ty, width, size, -1, alpha, name,
                  lib.count + (m ? lib.total + i : lib.albums[view].first + i),
                  now, 36);
    else
      label(x, ty, width, size, -1, alpha, "%s", name);
    if (m)
      label(x, y + 12, width, 13, -1, alpha * 3 / 4, "%s",
            r ? r->artist : "未在曲库中找到");
    if (i + 1 < n)
      pill(199, y + 27, 322 - inset * 2, 2, 0, ink, 28);
  }
  if (m) {
    label(180, 44, 196, 18, 0, 256, "‹  %s", m->name);
    if (!n) {
      label(180, 158, 240, 21, 0, 256, "暂无歌曲");
      label(180, 197, 290, 16, 0, 195, "在专辑或歌曲信息页点 + 添加");
    }
  } else {
    int st = status, same = mix_queue < 0 && view == queue &&
                            (st == PLAYING || st == PAUSED || st == OPENING);
    capsule(157, 44, 122, 38, pressed(44, 125, 42), 1);
    Color saved = ink;
    ink = paper;
    label(157, 44, 116, 16, 0, 256, "%s",
          same ? (st == PAUSED ? "继续播放" : "返回播放页") : "播放专辑");
    ink = saved;
    sign_button(245, 44, 38, 1);
  }
}
static void draw_sheet(void) {
  pill(180, 180, 360, 360, 0, paper, 256);
  if (sheet == 1) {
    label(180, 54, 223, 20, 0, 256, "添加到播放列表");
    Track *t = track(target_a, target_t < 0 ? 0 : target_t);
    label(180, 82, 248, 15, 0, 213, "%s", target_t < 0 ? t->album : t->title);
    for (int i = choice_scroll / 43; i < mixes.count; i++) {
      int y = 121 + i * 43 - choice_scroll;
      if (y > 259)
        break;
      if (y < 109)
        continue;
      Mix *m = &mixes.items[i];
      pill(180, y - 21, 238, 2, 0, ink, 30);
      label(72, y, 175, 17, -1, pressed(y, 245, 43) ? 140 : 256, "%s", m->name);
      label(288, y, 43, 14, 1, 196, "%d", m->valid);
    }
    capsule(180, 298, 84, 40, pressed(298, 90, 44), 0);
    label(180, 298, 80, 16, 0, 256, "取消");
  } else {
    Mix *m = &mixes.items[mix_view];
    MixRow r = m->rows[target_t];
    label(180, 124, 286, 20, 0, 256, "从「%s」移除？", m->name);
    label(180, 163, 276, 16, 0, 205, "%s",
          r.a < 0 ? "失效歌曲" : track(r.a, r.t)->title);
    capsule(130, 225, 86, 44, 0, 0);
    capsule(230, 225, 86, 44, 0, 1);
    label(130, 225, 80, 17, 0, 256, "取消");
    Color saved = ink;
    ink = paper;
    label(230, 225, 80, 17, 0, 256, "移除");
    ink = saved;
  }
}
