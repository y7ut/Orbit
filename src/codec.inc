// Inspect audio sample entries, never infer ALAC from the container suffix.
static unsigned be32(unsigned char *p) {
  return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}
static int boxes(FILE *f, long start, long end, int level, Track *t) {
  unsigned char h[48];
  for (long at = start; at <= end - 8;) {
    if (fseek(f, at, SEEK_SET) || fread(h, 1, 8, f) != 8)
      break;
    unsigned n = be32(h);
    if (n < 8 || n > (unsigned)(end - at))
      break;
    const char *path[] = {"moov", "trak", "mdia", "minf", "stbl", "stsd"};
    if (level < 6) {
      if (!memcmp(h + 4, path[level], 4) &&
          boxes(f, at + 8 + (level == 5 ? 8 : 0), at + n, level + 1, t))
        return 1;
    } else if (n >= 36) {
      if (!memcmp(h + 4, "alac", 4)) {
        strcpy(t->format, "ALAC");
        if (n >= 58 && fread(h, 1, 50 - 8, f) == 42 &&
            !memcmp(h + 32, "alac", 4)) {
          int b;
          if (!fseek(f, at + 53, SEEK_SET)) {
            b = fgetc(f);
            if (b == 16 || b == 20 || b == 24 || b == 32)
              t->bits = b;
          }
        }
        return 1;
      }
      if (!memcmp(h + 4, "mp4a", 4)) {
        strcpy(t->format, "mp4a");
        t->bits = 0;
        unsigned char es[256];
        int count = fread(es, 1, n - 8 < sizeof es ? n - 8 : sizeof es, f);
        for (int i = 28; i + 12 < count; i++)
          if (!memcmp(es + i, "esds", 4)) {
            for (int j = i + 8; j + 6 < count; j++)
              if (es[j] == 4) {
                int k = j + 1;
                while (k < count - 1 && es[k] & 128)
                  k++;
                if (k + 1 < count && es[k + 1] == 0x40) {
                  strcpy(t->format, "AAC");
                  break;
                }
              }
            break;
          }
        return 1;
      }
    }
    at += n;
  }
  return 0;
}
static void identify(Track *t) {
  FILE *f = fopen(t->id, "rb");
  if (!f)
    return;
  unsigned char h[26];
  if (fread(h, 1, sizeof h, f) == sizeof h) {
    if (!memcmp(h, "fLaC", 4) && !(h[4] & 127)) {
      strcpy(t->format, "FLAC");
      t->bits = 1 + ((h[20] & 1) << 4) + (h[21] >> 4);
    } else if (!memcmp(h + 4, "ftyp", 4) && !fseek(f, 0, SEEK_END)) {
      strcpy(t->format, "M4A");
      boxes(f, 0, ftell(f), 0, t);
    } else if (!strcmp(t->format, "FLAC"))
      strcpy(t->format, "flac?");
  }
  fclose(f);
  if (strcmp(t->format, "FLAC") && strcmp(t->format, "ALAC"))
    t->bits = 0;
}
