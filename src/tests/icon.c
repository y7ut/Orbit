#include <stdio.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_MAX_DIMENSIONS 180
#include "stb_image.h"
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  FILE *f = fopen(argv[1], "rb");
  if (!f)
    return 2;
  fseek(f, 0, SEEK_END);
  long bytes = ftell(f);
  rewind(f);
  int w, h, c;
  unsigned char *data = stbi_load_from_file(f, &w, &h, &c, 4);
  fclose(f);
  if (!data || w != 144 || h != 144 || bytes <= 0 || bytes > 262144)
    return 1;
  int color = 0, white = 0, clear = 0;
  for (int i = 0; i < w * h; i++) {
    unsigned char *p = data + 4 * i;
    clear += p[3] < 8;
    color += p[3] > 220 && p[0] > 190 && p[0] > p[1] + 60 && p[0] > p[2] + 60;
    white += p[3] > 220 && p[0] > 230 && p[1] > 230 && p[2] > 230;
  }
  stbi_image_free(data);
  printf("Orbit icon %dx%d %ld bytes color=%d white=%d transparent=%d\n", w, h,
         bytes, color, white, clear);
  return color < 11500 || white < 1400 || clear < 1000;
}
