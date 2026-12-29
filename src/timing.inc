// Weighted syllable estimates in tenths: one CJK character, or a Latin
// word with a small allowance for additional syllables. Ignore spaces.
static int units(const char *text) {
  const unsigned char *p = (const unsigned char *)text;
  int sum = 0, word = 0;
  while (*p) {
    unsigned c = *p++;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
      if (!word++) sum += 10;
      else if (word == 5 || word == 8) sum += 6;
      continue;
    }
    if (c == 39 && word) continue;
    word = 0;
    if (c >= 128) {
      int more = c >= 240 ? 3 : c >= 224 ? 2 : 1;
      c &= 127 >> (more + 1);
      while (more-- && (*p & 192) == 128)
        c = c * 64 + (*p++ & 63);
    }
    if (c <= 32 || c == 0x3000) continue;
    if ((c < 128 && (c < '0' || c > '9')) ||
        (c >= 0x2000 && c <= 0x206f) || (c >= 0x3001 && c <= 0x303f) ||
        c == 0xff0c || c == 0xff01 || c == 0xff1f || c == 0xff1a)
      sum += 2;
    else sum += 10;
  }
  return sum;
}
static int compare_ms(const void *a, const void *b) {
  return *(const int *)a - *(const int *)b;
}
static int median(int *v, int n) {
  qsort(v, n, sizeof *v, compare_ms);
  return (v[n/2] + v[(n-1)/2]) / 2;
}
static int sung_ms[768];
static void estimate_lines(void) {
  int rates[768] = {0}, sample[768], n = 0;
  memset(sung_ms, 0, sizeof sung_ms);
  for (int i = 0; i+1 < count; i++) {
    int gap = lines[i+1].at - lines[i].at;
    int weight = units(lines[i].text);
    if (weight < 20 || gap < 400 || gap > 12000) continue;
    int rate = gap * 10 / weight;
    if (rate >= 90 && rate <= 1100)
      sample[n++] = rates[i] = rate;
  }
  int global = n ? median(sample,n) : 450;
  for (int i = 0; i+1 < count; i++) {
    int gap = lines[i+1].at - lines[i].at;
    if (gap <= 0) continue;
    int near[8], k = 0;
    for (int j = i-4; j <= i+4; j++)
      if (j >= 0 && j < count && j != i && rates[j]) near[k++] = rates[j];
    int rate = k >= 2 ? (2 * median(near,k) + global) / 3 : global;
    int weight = clamp(units(lines[i].text), 10, 1000);
    int expected = rate * weight / 10;
    // Keep legato lines intact. Only cap an unusually long interval,
    // leaving some room for a sustained vowel before an instrumental break.
    int percent = clamp(10 + (gap - 1500) / 350, 10, 20);
    if (k >= 2 || n >= 4) {
      int bias = clamp((gap - expected) * 10 / expected, -4, 4);
      percent = clamp(percent + bias, 10, 20);
    }
    int span = gap - (int64_t)gap * percent / 100;
    int cap = expected * 5 / 4 + 400;
    if (gap >= 2500 && span > cap && (k >= 2 || n >= 4 || gap >= 7500))
      span = cap;
    sung_ms[i] = span;
  }
}
