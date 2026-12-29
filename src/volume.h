#pragma once
// DISC v273 wired PCM, normal gain. Use absolute steps, never scale by the
// user's maximum. The steeper low end follows the quieter output curve.
static inline int dac_code(int v) {
  if (v < 1 || v > 120)
    return 255;
  if (v == 1)
    return 234;
  if (v <= 3)
    return 218 + 8 * (3 - v);
  if (v <= 10)
    return 176 + 6 * (10 - v);
  if (v <= 22)
    return 4 * (54 - v);
  if (v <= 40)
    return 2 * (86 - v);
  return 132 - v;
}
