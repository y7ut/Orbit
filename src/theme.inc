// Interpolate in OKLab, keeping the output in display sRGB.
typedef struct {
  float L, a, b;
} Lab;
static Lab lab(Color c) {
  float r = channel(c >> 16), g = channel(c >> 8), b = channel(c);
  float l = cbrtf(.41222147f * r + .53633254f * g + .05144599f * b);
  float m = cbrtf(.21190350f * r + .68069955f * g + .10739696f * b);
  float s = cbrtf(.08830246f * r + .28171884f * g + .62997870f * b);
  return (Lab){.21045426f * l + .79361779f * m - .00407205f * s,
               1.9779985f * l - 2.4285922f * m + .4505937f * s,
               .02590404f * l + .78277177f * m - .80867577f * s};
}
static int rgb8(float v) {
  v = fminf(1, fmaxf(0, v));
  return (int)(.5f + 255 * (v <= .0031308f
                                ? v * 12.92f
                                : 1.055f * powf(v, 1 / 2.4f) - .055f));
}
static Color mix_lab(Color x, Color y, float t) {
  if (t <= 0 || x == y)
    return x;
  if (t >= 1)
    return y;
  Lab p = lab(x), q = lab(y);
  float L = p.L + t * (q.L - p.L), a = p.a + t * (q.a - p.a),
        b = p.b + t * (q.b - p.b);
  float l = L + .39633778f * a + .21580376f * b,
        m = L - .10556135f * a - .06385417f * b,
        s = L - .08948418f * a - 1.29148555f * b;
  l *= l * l;
  m *= m * m;
  s *= s * s;
  return rgb8(4.07674166f * l - 3.30771159f * m + .23096993f * s) << 16 |
         rgb8(-1.268438f * l + 2.6097574f * m - .3413194f * s) << 8 |
         rgb8(-.00419609f * l - .70341861f * m + 1.7076147f * s);
}
static Color foreground(Color bg) {
  return contrast(bg, 0xfffdf9) > contrast(bg, 0x141415) ? 0xfffdf9 : 0x141415;
}
// Reject colors which disappear against a substantial part of the outer 10%.
static void separate(Image *a, Color base) {
  float edge[144];
  int n = 0;
  for (int i = 5; i < 360; i += 10) {
    int k = 4 + (i * 7) % 32;
    int x=i*MASTER/360;
    k=k*MASTER/360;
    edge[n++] = lab(a->pixels[k * MASTER + x]).L;
    edge[n++] = lab(a->pixels[(MASTER-1 - k) * MASTER + x]).L;
    edge[n++] = lab(a->pixels[x * MASTER + k]).L;
    edge[n++] = lab(a->pixels[x * MASTER + MASTER-1 - k]).L;
  }
  float best = 1000;
  for (int k = 0; k <= 256; k += 4)
    for (int side = 0; side < 2; side++) {
      Color c = blend(base, side ? 0xfaf8f5 : 0x101013, k);
      Color fg = foreground(c);
      if (contrast(c, fg) < 5.6f || contrast(c, blend(c, fg, 200)) < 3.5f)
        continue;
      float L = lab(c).L, penalty = 0;
      for (int j = 0; j < n; j++)
        penalty += fmaxf(0, .145f - fabsf(L - edge[j]));
      float score = k + penalty * 13;
      if (score < best) {
        best = score;
        a->bg = c;
        a->fg = fg;
      }
    }
}
