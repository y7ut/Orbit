#include "child.h"
#include <fcntl.h>
static int progress_reader = -1;
static void close_progress(void) {
  if (progress_reader >= 0) close(progress_reader);
  progress_reader = -1;
}
static void poll_progress(void) {
  if (progress_reader < 0) return;
  unsigned char pct[128];
  ssize_t n;
  while ((n = read(progress_reader, pct, sizeof pct)) > 0) {
    scan_percent = pct[n - 1];
    dirty = 1;
  }
  if (!n) close_progress();
}
// A separate decoder process keeps metadata calls out of the playback session.
static void refresh(void) {
  int manual = rescan;
  rescan = 0;
  if (scanning)
    return;
  scan_percent = -1;
  int fds[2];
  int channel = !pipe(fds);
  if (channel && (fcntl(fds[0], F_SETFL, O_NONBLOCK) < 0 ||
                  fcntl(fds[0], F_SETFD, FD_CLOEXEC) < 0)) {
    close(fds[0]);
    close(fds[1]);
    channel = 0;
  }
  scanning = fork();
  if (!scanning) {
    if (channel && dup2(fds[1], 3) == 3) {
      for (int fd = 4; fd < 1024; fd++) close(fd);
      execl("/proc/self/exe", "orbit", manual ? "--index" : "--sync",
            "--progress", (char *)NULL);
      _exit(1);
    }
    close_child_fds();
    execl("/proc/self/exe", "orbit", manual ? "--index" : "--sync",
          (char *)NULL);
    _exit(1);
  }
  if (channel) {
    close(fds[1]);
    progress_reader = fds[0];
  }
  if (scanning < 0) {
    close_progress();
    scanning = 0;
    scan_state = -1;
  }
  dirty = 1;
}
static int find_track(Library *l, Track *t, int *idx) {
  for (int a = 0; a < l->count; a++)
    for (int i = 0; i < l->albums[a].count; i++)
      if (!strcmp(l->tracks[l->albums[a].first + i].id, t->id)) {
        if (idx)
          *idx = i;
        return a;
      }
  return -1;
}
#include "scanwork.inc"
static void apply_scan(void) {
  poll_progress();
  if (!scanning || d.down || speed || page == MATCH || page == PREVIEW)
    return;
  if (scanning > 0) {
    int rc = 0;
    if (waitpid(scanning, &rc, WNOHANG) != scanning)
      return;
    close_progress();
    dirty = 1;
    if (rc) {
      scanning = 0;
      scan_state = WIFEXITED(rc) ? -WEXITSTATUS(rc) : -SYNC_READ;
      return;
    }
    begin_stage();
    return;
  }
  if (!atomic_load(&staged.done))
    return;
  pthread_join(staged.thread, NULL);
  scanning = 0;
  dirty = 1;
  if (staged.revision != mix_revision) {
    dispose_stage();
    begin_stage();
    return;
  }
  Library *l = &staged.catalog;
  if (staged.error || !reserve_views(l)) {
    scan_state = staged.error ? -staged.error : -SYNC_MEMORY;
    dispose_stage();
    return;
  }
  {
    int i = 0, q = queue < 0 ? -1 : find_track(l, current(), &i);
    int v = lib.count && view < lib.count ? find_track(l, track(view, 0), NULL)
                                          : -1;
    int old_wall = wall, old_scroll = scroll;
    int w = lib.count && wall_album(wall)>=0 ? find_track(l, track(wall_album(wall), 0), NULL) : -1;
    if (queue >= 0 && q < 0)
      scan_state = 2;
    else {
      if (queue >= 0) {
        if (song != i || length(queue) != l->albums[q].count) {
          song = i;
          if (mix_queue < 0)
            reset_shuffle();
        }
        queue = q;
      }
      if (v < 0 && mix_view<0) {
        if (page == LIST)
          page = WALL;
        if (origin_page == LIST)
          origin_page = WALL;
      }
      view = v < 0 ? 0 : v;
      position = wall = w < 0 ? 0 : w;
      speed = 0;
      int changed = lib.total != l->total || lib.count != l->count ||
                    (lib.count && memcmp(lib.albums, l->albums,
                                         lib.count * sizeof *lib.albums));
      Library old=lib;
      lib=*l;
      *l=old;
      group_artists();
      if(field.count!=lib.count)shuffle_grid(field.seed);
      browse(shelf, w);
      if (changed && queue >= 0 && mix_queue < 0)
        reset_shuffle();
      scroll = lib.count ? clamp(scroll, -108, (length(view) - 3) * 54) : 0;
      if (shelf == PLAYLISTS)
        position = wall = old_wall;
      mix_stage_finish(staged.index, 1);
      staged.index = NULL;
      publish_mixes(staged.lists);
      staged.lists = (Mixes){0};
      if (mix_view >= 0)
        scroll = clip_mix_scroll(old_scroll, mixes.items[mix_view].count);
      scan_state = 1;
    }
  }
  dispose_stage();
}
