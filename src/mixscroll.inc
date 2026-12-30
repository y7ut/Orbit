// Use the same 54 px pitch and cubic deceleration as the interactive preview.
static int glide_ms, glide_start, glide_from, glide_to, mix_axis, mix_brake;
static void scroll_mix(int dx, int dy, int down) {
  if (!mix_axis)
    mix_axis = abs(dy) > abs(dx) ? 1 : -1;
  if (mix_axis < 0)
    return;
  action = -1;
  int n = list_count(), dt = now - d.when;
  int prev = scroll;
  // Keep the first row below the header, including short lists.
  int top = d.oldscroll < -27 ? d.oldscroll : -27;
  int end = n > 3 ? (n - 3) * 54 - 27 : -27;
  if (d.oldscroll > end)
    end = d.oldscroll;
  scroll = clamp(d.oldscroll - dy, top, end);
  if (down || scroll != prev) {
    d.velocity = .35f * d.velocity + .65f * (scroll - prev) / fmaxf(12, dt);
    d.when = now;
  }
  if (down)
    return;
  float v = dt > 90 ? 0 : fminf(3, fmaxf(-3, d.velocity));
  int row = nearest((scroll + 27 + v * 175) / 54.f);
  glide_to = clamp(row * 54 - 27, top, end);
  glide_start = now;
  glide_from = scroll;
  int delta = abs(glide_to - scroll);
  glide_ms = delta ? clamp(135 + delta * 85 / 100, 135, 540) : 0;
}
static void coast_mix(void) {
  if (!glide_ms)
    return;
  if (page != LIST || mix_view < 0 || sheet) {
    glide_ms = 0;
    return;
  }
  float left = 1 - (now - glide_start) / (float)glide_ms;
  if (left <= 0) {
    scroll = glide_to;
    glide_ms = 0;
  } else
    scroll = nearest(glide_to + (glide_from - glide_to) * left * left * left);
  dirty = 1;
}
