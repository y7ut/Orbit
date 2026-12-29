static void arm_seek(void) {
  d.seek = 1;
  d.target = elapsed;
  d.acc = 0;
  pull = lastTap = 0;
  dirty = 1;
}
static void tick_hold(void) {
  if (d.down && d.edge && !d.seek && !brake && pull != 2 &&
      now - d.start >= 260)
    arm_seek();
}
static void seek_motion(int x, int y, float delta) {
  float r = hypotf(x-180, y-180);
  if (!d.seek && d.edge) {
    int dx = x-d.x, dy = y-d.y;
    float moved = hypotf(dx,dy);
    int radial = (d.x-180)*dx + (d.y-180)*dy;
    int tangent = (d.x-180)*dy - (d.y-180)*dx;
    if (controls && moved >= 15 && r >= 130 &&
        hypotf(d.x-180,d.y-180) >= 135 && abs(tangent) > 1.6f * abs(radial)) {
      arm_seek();
      delta = remainderf(d.angle - angle(d.x,d.y), 2*M_PI);
    } else if (moved >= 22)
      d.edge = 0;
  }
  if (!d.seek) return;
  if (r < 90) {
    d.edge = 0;
    return;
  }
  if (!d.edge) {
    d.edge = 1;
    return;
  }
  if (fabsf(delta) > 1.65f) return;
  if (d.seek == 1) {
    d.acc += delta;
    if (fabsf(d.acc) < .045f) return;
    delta = d.acc;
    d.seek = 2;
  }
  int end = current()->seconds * 1000;
  d.target = clamp(d.target + delta * end / (2*M_PI), 0, end - 1);
}
