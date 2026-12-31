// A staggered periodic grid. The same world coordinates drive drawing and hit
// testing.
typedef struct {
  int enabled, drift, pace, shade, count, stride, *order;
  unsigned seed;
  float x, y, vx, vy, travel_x, travel_y;
  int handle, braking, hit, missing, visible, cx, cy, selected, returning;
} Roam;
static Roam field = {.drift = 1, .pace = 1, .shade = 1};
#include "capacity.h"
static int grid_capacity;
static int reserve_grid(int n) {
  if(n <= grid_capacity) return 1;
  GROW_UI(field.order,n);
  grid_capacity=n;
  return 1;
}
static int roaming(void) {
  return field.enabled && shelf == ALL_ALBUMS && lib.count;
}
// Compare squared distances in half-cell units. Odd row gaps can start
// on either parity, so use the closer of the two horizontal offsets.
// Opposite strides mirror each other. Bound startup work for very large
// libraries by sampling at most 8192 strides and 256 row gaps.
static int grid_stride(int n) {
  int best = 0, choice = 0;
  int step = n ? (n-1) / 16384 + 1 : 1;
  for (int s = 1; s <= n / 2; s += step) {
    int score = n < 257 ? 4*n*n : 4*257*257;
    int x = 0;
    for (int y = 1; 4*y*y < score && score > best; y++) {
      x = x >= n-s ? x-(n-s) : x+s;
      int col = x < n-x ? x : n-x;
      if (col > 257) continue;
      int dx = 2*col - (y & 1);
      int d = dx*dx + 4*y*y;
      if (d < score) score = d;
    }
    if (score > best) {
      best = score;
      choice = s;
    }
  }
  return choice;
}
static void shuffle_grid(unsigned seed) {
  field.seed = seed ? seed : 1;
  unsigned s = field.seed;
  if (field.count != lib.count) field.stride = grid_stride(lib.count);
  field.count = lib.count;
  field.selected = -1;
  field.returning = 0;
  for (int i = 0; i < lib.count; i++) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    int j = s % (i + 1);
    if (i != j) field.order[i] = field.order[j];
    field.order[j] = i;
  }
  field.x = field.y = field.vx = field.vy = 0;
  field.travel_x = field.travel_y = 0;
}
static void save_theme(void) {
  if (silent)
    return;
  FILE *f = fopen("theme.tmp", "w");
  if (!f)
    return;
  int ok = fprintf(f, "1 %d %d %d %u %d\n", field.enabled, field.drift,
                   field.shade, field.seed, field.pace) > 0;
  if (!fclose(f) && ok)
    rename("theme.tmp", "theme.v1");
}
static void load_theme(void) {
  FILE *f = fopen("theme.v1", "r");
  unsigned seed = 0;
  int on, flow, shade, pace = 1;
  if (f) {
    // Beta 0.5.0 files end after the shuffle seed.
    if (fscanf(f, "1 %d %d %d %u %d", &on, &flow, &shade, &seed, &pace) >= 4) {
      field.pace = (unsigned)pace < 3 ? pace : 1;
      field.enabled = !!on;
      field.drift = !!flow;
      field.shade = !!shade;
    }
    fclose(f);
  }
  shuffle_grid(seed ? seed : (unsigned)time(NULL));
}
static void move_grid(float dx, float dy) {
  // Accumulate actual motion, including input samples across a wrap.
  field.travel_x += dx;
  field.travel_y += dy;
  // Two row periods keep parity across odd-sized libraries.
  float period = 139.f * lib.count;
  field.x = remainderf(field.x + dx, period);
  field.y = remainderf(field.y + dy, 2 * period);
}
static int grid_id(int row, int col) {
  int n = field.count;
  if (n <= 32767) return field.order[wrap(col + field.stride * row, n)];
  long long i = (col + (long long)field.stride * row) % n;
  return field.order[i < 0 ? i+n : i];
}
static int grid_at(int x, int y, int nearest_tile) {
  int row = nearest((y - 180 - field.y) / 139.f);
  float left = 180 + field.x + (wrap(row, 2) ? 0 : 69.5f);
  int col = nearest((x - left) / 139.f);
  if (!nearest_tile) {
    int dx = abs(x - (int)roundf(left + 139 * col)),
        dy = abs(y - (int)roundf(180 + field.y + 139 * row));
    if (dx >= 67 || dy >= 67)
      return -1;
    dx = dx > 50 ? dx - 50 : 0;
    dy = dy > 50 ? dy - 50 : 0;
    if (dx * dx + dy * dy > 289)
      return -1;
  }
  if (!nearest_tile) {
    field.cx = roundf(left + 139 * col);
    field.cy = roundf(180 + field.y + 139 * row);
  }
  return grid_id(row, col);
}
// Use the same stagger, rounding and circular clipping for predicted views.
static void grid_view(float ox, float oy, int ahead) {
  int mid = nearest(-oy / 139.f);
  static const int steps[] = {0, -1, 1, -2, 2};
  for (int i = 0; i < 5; i++) {
    int row = mid + steps[i], y = roundf(180 + oy + 139 * row);
    float shift = ox + (wrap(row, 2) ? 0 : 69.5f);
    int center = nearest(-shift / 139.f);
    for (int j = 0; j < 5; j++) {
      int col = center + steps[j], x = roundf(180 + shift + 139 * col);
      int dx = clamp(abs(x - 180) - 67, 0, 500),
          dy = clamp(abs(y - 180) - 67, 0, 500);
      if (dx * dx + dy * dy >= 180 * 180)
        continue;
      if (ahead) {
        prime_square(grid_id(row,col));
        continue;
      }
      field.visible++;
      field.missing += !mosaic(grid_id(row, col), x, y);
    }
  }
}
static void draw_grid(void) {
  if (field.count != lib.count)
    shuffle_grid(field.seed);
  background(-1);
  field.visible = field.missing = 0;
  grid_view(field.x,field.y,0);
  float dx=field.travel_x, dy=field.travel_y;
  field.travel_x = field.travel_y = 0;
  if (!dx && !dy && field.drift && !d.down && !field.returning) {
    dx=-1;
    dy=-.4f;
  }
  float distance=hypotf(dx,dy);
  if (distance > .001f) {
    // Always enqueue the visible set before predicting the next viewport.
    float lead=fminf(139.f,fmaxf(75.f,distance*4.f))/distance;
    grid_view(field.x+dx*lead,field.y+dy*lead,1);
    // Keep the nearest requests first. With a cold cache, three to four
    // covers can enter together, so allow several frames of read-ahead.
    if (distance>8)
      for (int i=2; i<=5; i++)
        grid_view(field.x+dx*lead*i,field.y+dy*lead*i,1);
  }
  if (distance < 3 && !field.missing) {
    // After the visible set and motion lead, prepare for a change of direction.
    grid_view(field.x+278,field.y,1);
    grid_view(field.x-278,field.y,1);
    grid_view(field.x,field.y+278,1);
    grid_view(field.x,field.y-278,1);
  }
  if (!field.missing) warm_squares();
  if (field.shade)
    shade_wall();
  ink = 0xfffdf9;
  pill(180, 24, 52, 26, 13, 0x101010, 175);
  chevron(180, 24, 256);
}
static void glide_grid(int ms) {
  if (d.down || off || field.returning || ms <= 0)
    return;
  float dt = clamp(ms, 1, 56) * .001f;
  float decay = expf(-5.f * dt);
  field.vx *= decay;
  field.vy *= decay;
  if (hypotf(field.vx, field.vy) < 1)
    field.vx = field.vy = 0;
  static const float rates[] = {10, 18, 30};
  float flow = field.drift ? rates[field.pace] : 0;
  float dx = (field.vx - flow) * dt, dy = (field.vy - flow * .4f) * dt;
  if (dx || dy) {
    move_grid(dx, dy);
    dirty = 1;
  }
}
static void grid_input(int x, int y, int down) {
  if (!down && !d.down)
    return;
  dirty = 1;
  reset_text();
  if (!d.down) {
    if (field.count != lib.count)
      shuffle_grid(field.seed);
    d = (Touch){.down = 1, .x = x, .y = y, .when = now, .start = now};
    field.handle = y < 47 && abs(x - 180) < 43;
    field.returning = 0;
    field.selected = -1;
    field.hit = grid_at(x, y, 0);
    field.braking = hypotf(field.vx, field.vy) > 30;
    field.vx = field.vy = 0;
    pull = 0;
    return;
  }
  int dx = x - d.x, dy = y - d.y;
  if (!d.moved && hypotf(dx, dy) >= 10) {
    d.moved = 1;
    pull = field.handle && dy > 1.4f * abs(dx) ? 2 : 0;
  }
  if (d.moved && pull != 2) {
    int sx = dx - d.last, sy = dy - d.oldscroll;
    if (sx || sy) {
      float dt = clamp(now - d.when, 8, 150);
      move_grid(sx, sy);
      field.vx = .55f * field.vx + 450 * sx / dt;
      field.vy = .55f * field.vy + 450 * sy / dt;
      d.last = dx;
      d.oldscroll = dy;
      d.when = now;
    }
  }
  if (down)
    return;
  d.down = 0;
  if (d.moved) {
    if (pull == 2 && dy > 40)
      page = MENU;
    pull = 0;
    float f = now - d.when > 90
                  ? 0
                  : 1350.f / fmaxf(1350, hypotf(field.vx, field.vy));
    field.vx *= f;
    field.vy *= f;
    return;
  }
  if (field.braking)
    return;
  if (field.handle) {
    page = MENU;
    return;
  }
  if (field.hit < 0)
    return;
  field.selected = field.hit;
  wall = position = field.hit;
  if (now - d.start < 530)
    play_album(field.hit);
  else
    list(field.hit);
}

// Share the selected sleeve between the grid and the full-screen record.
static void grid_transition(int returning) {
  float t =
      clamp((returning ? field.returning : opening) - now, 0, 400) / 400.f;
  float f = t * t * (3 - 2 * t);
  if (returning)
    f = 1 - f;
  draw_grid();
  int x = roundf(180 + (field.cx - 180) * f),
      y = roundf(180 + (field.cy - 180) * f);
  cover(queue, x, y, roundf(360 - 226 * f), 0, 256, roundf(45 * f));
}
