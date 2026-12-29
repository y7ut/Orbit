// Position is continuous across the seam. Only array indices are wrapped.
static float speed;
static int brake, pull;
static int nearest(float p) { return (int)floorf(p + .5f); }
static void coast(int ms) {
  if (d.down || !wall_count())
    return;
  if (position != wall) {
    float dt = fminf(ms, 55) / 1000.f;
    float k = 1 - expf(-(speed ? 11.f : 16.f) * dt);
    position += (wall - position) * k;
    if (fabsf(position - wall) < .008f)
      position = wall;
    dirty = 1;
  }
  if (position == wall) {
    speed = 0;
    position = wall = wrap(wall, wall_count());
  }
}
static void drag_wall(int x, int y, int dx, int dy, float delta, int down) {
  if (wall_count() < 2)
    return;
  float old = position, dt = fmaxf(8, now - d.when);
  if (d.wheel == 1) {
    int u = d.x - 180, v = d.y - 180;
    // Lock the gesture only once. A radial swipe from the bezel is a swipe.
    d.wheel = abs(u * dy - v * dx) > 1.45f * abs(u * dx + v * dy) ? 2 : 0;
    delta = remainderf(angle(x, y) - angle(d.x, d.y), 2 * M_PI);
  }
  if (d.wheel == 2) {
    if (hypotf(x - 180, y - 180) < 125 || fabsf(delta) > 1.4f)
      delta = 0;
    if (d.velocity * delta < 0)
      d.acc = 0;
    d.acc += fabsf(delta);
    float gain =
        1 + fminf(1.5f, fmaxf(0, (fabsf(delta) * 1000 / dt - 3.8f) * .32f)) *
                fminf(1, d.acc / 1.3f);
    position += delta * gain * 4 / M_PI;
    index_until = now + 600;
  } else {
    position = d.base - dx / 198.f;
  }
  float v = (position - old) * 1000 / dt;
  if (v * d.velocity < 0)
    d.velocity = 0;
  d.velocity += (v - d.velocity) * (1 - expf(-dt / 55));
  d.when = now;
  wall = nearest(position);
  if (down)
    return;
  float flick = fabsf(d.velocity);
  if (d.wheel == 2)
    wall = nearest(position + fminf(1.6f, fmaxf(-1.6f, d.velocity * .085f)));
  else {
    int step = abs(dx) >= 50 ? 1 : 0;
    if (wall_count() > 2 && abs(dx) >= 105 && flick > 6.8f && d.velocity * dx < 0)
      step = flick > 11 ? 3 : 2;
    wall = nearest(d.base) + (dx < 0 ? step : -step);
  }
  speed = fabsf(position - wall) > .02f ? 1 : 0;
}
