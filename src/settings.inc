#include "child.h"
#include <errno.h>
#include <sys/wait.h>
static enum Page origin_page;
static int scanning, scan_state, connection, wifi_error, disconnecting,
    check_at;
static int scan_percent = -1;
static void sync_bar(int y, int width) {
  pill(180, y, width, 6, 3, ink, 50);
  if (scan_percent < 0) {
    int x = abs((now / 6) % (2 * (width - 32)) - (width - 32));
    pill(180 - width / 2 + 16 + x, y, 32, 6, 3, ink, 235);
  } else if (scan_percent) {
    int w = clamp(width * scan_percent / 100, 6, width);
    pill(180 - width / 2 + w / 2, y, w, 6, 3, ink, 245);
  }
}
static void sync_status(int y, int width, int font) {
  if (scan_percent < 0)
    label(180, y, 232, font, 0, 250, "正在读取曲库");
  else if (scan_percent == 100)
    label(180, y, 232, font, 0, 250, "正在整理索引");
  else
    label(180, y, 232, font, 0, 250, "同步曲库  %d%%", scan_percent);
  sync_bar(y + font + 3, width);
}
static const char *sync_error(void) {
  switch (-scan_state) {
  case SYNC_DB: return "曲库读取失败";
  case SYNC_SCHEMA: return "曲库格式不兼容";
  case SYNC_MEMORY: return "内存不足";
  case SYNC_WRITE: return "索引写入失败";
  case SYNC_READ: return "索引读取失败";
  case SYNC_MISSING: return "曲库文件不可访问";
  case SYNC_EMPTY: return "没有可用音轨";
  default: return "同步失败 · 重试";
  }
}
static pid_t network;
static void wifi_stop(void) {
  if (network > 0) {
    disconnecting = 1;
    kill(network, SIGTERM);
  }
}
static void wifi_toggle(void) {
  if (network > 0) {
    wifi_stop();
    return;
  }
  if (online())
    return;
  wifi_error = 0;
  network = fork();
  if (!network) {
    close_child_fds();
    execl("/bin/sh", "sh", "./wifi.sh", "--hold", (char *)NULL);
    _exit(6);
  }
  if (network < 0) {
    network = 0;
    wifi_error = 1;
  }
}
// Wi-Fi belongs to the app session. Cancelling a search only stops curl.
static void request_match(void) {
  if (!match_test_offline && !online() && !disconnecting &&
      (network > 0 || match_state == M_OFFLINE)) {
    if (!network)
      wifi_toggle();
    if (network > 0) {
      match_cancel();
      match_state = M_CONNECTING;
      check_at = 0;
      return;
    }
  }
  match_start(current());
}
static void check_wifi(void) {
  if (network > 0 && waitpid(network, NULL, WNOHANG) == network) {
    network = 0;
    wifi_error = !disconnecting;
    disconnecting = 0;
    dirty = 1;
  }
  if (match_state == M_CONNECTING && now >= check_at) {
    check_at = now + 250;
    if (network <= 0 || disconnecting)
      match_state = M_OFFLINE;
    else if (online())
      match_start(current());
    dirty = 1;
  }
  if (page == SETTINGS || page == CACHE) {
    if (now >= check_at) {
      connection = online();
      check_at = now + 500;
      dirty = 1;
    }
  }
}
static void settings(void) {
  origin_page = page == MENU ? WALL : page;
  page = SETTINGS;
  check_at = 0;
  lastTap = 0;
}
static void setting_action(int x, int y) {
  if (y < 62) {
    page = page == SETTINGS ? origin_page : page == CONFIRM ? CACHE : SETTINGS;
    return;
  }
  if (page == SETTINGS) {
    if (y < 113)
      wifi_toggle();
    else if (y < 167)
      adjust_volume(x < 150 ? -1 : x > 210 ? 1 : 0);
    else if (y < 221)
      page = CACHE;
    else if (y < 275 && !scanning)
      rescan = 1;
    else if (y >= 275 && y < 318 && abs(x - 180) < 94)
      quit = 1;
  } else if (page == CACHE && !cache_busy) {
    if (y >= 166 && y < 222)
      manage_art(limit_mb == 512 ? 0 : limit_mb ? limit_mb * 2 : 64);
    if (y >= 231 && y < 289)
      page = CONFIRM;
  } else if (page == CONFIRM && y > 203 && y < 260 && abs(x - 180) < 84) {
    manage_art(-1);
    page = CACHE;
  }
}
static void draw_settings(void) {
  background(-1);
  if (page == SETTINGS) {
    label(180, 40, 180, 17, 0, 250, "‹  设置   ·   0.7.10");
    const char *state = disconnecting ? "正在断开"
                        : network
                            ? (connection ? "已连接 · 断开" : "连接中 · 取消")
                        : connection ? "系统已连接"
                        : wifi_error ? "失败 · 重试"
                                     : "连接已存网络";
    label(180, 87, 260, 18, 0, 245, "Wi-Fi     %s", state);
    if (system_muted || !max_volume)
      label(180, 140, 290, 18, 0, 256, "%s",
            system_muted ? "系统已静音" : "系统音量不可用");
    else
      label(180, 140, 290, 18, 0, 256, "−       音量  %d / %d       +",
            (int)volume, max_volume);
    menu_row(194, "封面缓存");
    if (scanning)
      sync_status(241, 166, 17);
    else
      menu_row(248, scan_state == 1 ? "已同步 · 再次同步"
                  : scan_state == 2 ? "下次启动生效"
                  : scan_state < 0  ? sync_error()
                                    : "同步曲库");
    label(180, 298, 180, 18, 0, 230, "退出 Orbit");
    pill(180, 113, 220, 2, 0, ink, 28);
    pill(180, 167, 220, 2, 0, ink, 28);
  } else if (page == CACHE) {
    label(180, 40, 180, 17, 0, 240, "‹  设置");
    label(180, 96, 266, 23, 0, 256, "封面  %.1f MiB", used_kb / 1024.);
    label(180, 135, 310, 16, 0, 205, "TF 卡可用 %.2f GiB  ·  %d 首",
          free_mb / 1024., lib.total);
    if (limit_mb)
      label(180, 193, 270, 19, 0, 256, "上限   %d MiB    ›", (int)limit_mb);
    else
      label(180, 193, 270, 19, 0, 256, "仅内存    ›");
    primary(259, cache_busy ? "处理中…" : "清理封面");
    label(180, 310, 220, 14, 0, 210,
          cache_error ? "写入失败 · 检查卡" : "保留歌词和索引");
  } else {
    label(180, 42, 180, 16, 0, 240, "‹  取消");
    label(180, 130, 290, 22, 0, 256, "释放约 %.1f MiB？", used_kb / 1024.);
    label(180, 170, 305, 16, 0, 220, "保留音乐、歌词、索引和设置");
    primary(232, "确认清理");
  }
}
