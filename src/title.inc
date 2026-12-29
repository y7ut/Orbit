// v273 sometimes returns a string of full-width question marks for a valid
// ID3v2.3 UTF-16 TIT2. Read only this frame, skipping comments and pictures.
static int placeholder(const char *p) {
  int n = 0;
  while (*p) {
    if (!strncmp(p, "？", 3) || !strncmp(p, "�", 3))
      p += 3;
    else if (*p == '?')
      p++;
    else
      return 0;
    n++;
  }
  return n >= 2;
}
static int utf16_title(const unsigned char *s, unsigned n, char *out,
                       unsigned cap) {
  if (n < 5 || s[0] != 1 || (n % 2) != 1)
    return 0;
  int le = s[1] == 255 && s[2] == 254;
  if (!le && !(s[1] == 254 && s[2] == 255))
    return 0;
  unsigned k = 0, high = 0;
  for (unsigned i = 3; i + 1 < n; i += 2) {
    unsigned c = le ? s[i] + 256 * s[i + 1] : s[i + 1] + 256 * s[i];
    if (!c)
      break;
    if (c < 32 || c == 0xfffd)
      return 0;
    if (high) {
      if (c < 0xdc00 || c > 0xdfff)
        return 0;
      c = 0x10000 + ((high - 0xd800) << 10) + c - 0xdc00;
      high = 0;
    } else if (c >= 0xd800 && c < 0xdc00) {
      high = c;
      continue;
    } else if (c >= 0xdc00 && c <= 0xdfff)
      return 0;
    int extra = c <= 127 ? 0 : c <= 2047 ? 1 : c <= 65535 ? 2 : 3;
    if (k + extra + 1 >= cap)
      return 0;
    out[k++] = (extra == 0   ? 0
                : extra == 1 ? 192
                : extra == 2 ? 224
                             : 240) |
               (c >> (6 * extra));
    while (extra) {
      extra--;
      out[k++] = 128 | ((c >> (6 * extra)) & 63);
    }
  }
  out[k] = 0;
  return k && !high && !placeholder(out);
}
static int read_title(Track *t) {
  unsigned char h[10], v[512];
  char title[sizeof t->title];
  FILE *f = fopen(t->id, "rb");
  if (!f)
    return 0;
  int ok = 0;
  if (fread(h, 1, 10, f) == 10 && !memcmp(h, "ID3\3", 4) && !(h[5] & 0xc0)) {
    unsigned left = 0;
    for (int k = 6; k < 10; k++)
      left = (left << 7) | (h[k] & 127);
    for (int i = 0; i < 256 && left >= 10 && fread(h, 1, 10, f) == 10; i++) {
      unsigned n = be32(h + 4);
      if (!n || n > left - 10)
        break;
      left -= n + 10;
      if (!memcmp(h, "TIT2", 4) && !h[9] && n <= sizeof v) {
        if (fread(v, 1, n, f) == n && utf16_title(v, n, title, sizeof title)) {
          strcpy(t->title, title);
          ok = 1;
        }
        break;
      }
      if (fseek(f, n, SEEK_CUR))
        break;
    }
  }
  fclose(f);
  return ok;
}
static int recover_title(Track *t) {
  if (!placeholder(t->title) || strcmp(t->format, "MP3"))
    return 0;
  if (read_title(t))
    return 1;
  const char *name = strrchr(t->id, '/');
  name = name ? name + 1 : t->id;
  size_t a = strlen(t->artist);
  if (a && !strncmp(name, t->artist, a) && !strncmp(name + a, " - ", 3))
    name += a + 3;
  const char *end = strrchr(name, '.');
  if (!end || end <= name || (size_t)(end - name) >= sizeof t->title)
    return 0;
  char title[sizeof t->title];
  memcpy(title, name, end - name);
  title[end - name] = 0;
  if (placeholder(title))
    return 0;
  strcpy(t->title, title);
  return 2;
}
