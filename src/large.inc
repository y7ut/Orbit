#include "child.h"
#include "resize.h"
#include <errno.h>
#ifdef __mips__
#define ZEXTERN(x) extern x
#endif
// Use the firmware decoder at reduced DCT resolution for high-resolution JPEG.
#include <fcntl.h>
#include <sys/wait.h>
static FILE *scratch(void) {
  char name[] = "/tmp/orbit-art-XXXXXX";
  int fd = mkstemp(name);
  if (fd < 0)
    return NULL;
  unlink(name);
  fcntl(fd, F_SETFD, FD_CLOEXEC);
  FILE *f = fdopen(fd, "w+b");
  if (!f)
    close(fd);
  return f;
}
static unsigned char *scaled_jpeg(const unsigned char *data, int len, int *w,
                                  int *h) {
  if (len < 2 || len > 5 * 1024 * 1024 || data[0] != 255 || data[1] != 216)
    return NULL;
  FILE *input = scratch(), *output = scratch();
  unsigned char *rgb = NULL;
  if (!input || !output || fwrite(data, 1, len, input) != (size_t)len ||
      fflush(input))
    goto done;
  rewind(input);
  int in = fileno(input), out = fileno(output);
  const char *scale = *w >= 2048 && *h >= 2048 ? "1/4" : "1/2";
  pid_t pid = fork();
  if (!pid) {
    if (dup2(in, 0) < 0 || dup2(out, 1) < 0)
      _exit(126);
    close_child_fds();
    execl("/usr/bin/djpeg", "djpeg", "-scale", scale, "-rgb", "-pnm",
          (char *)NULL);
    _exit(127);
  }
  int status = 0;
  if (pid < 0)
    goto done;
  while (waitpid(pid, &status, 0) < 0)
    if (errno != EINTR)
      goto done;
  if (!WIFEXITED(status) || WEXITSTATUS(status))
    goto done;
  rewind(output);
  int x, y;
  if (fscanf(output, "P6 %d %d 255", &x, &y) != 2 || fgetc(output) != '\n' ||
      x <= 0 || y <= 0 || x > 2048 || y > 2048)
    goto done;
  size_t size = x * y * 3;
  rgb = malloc(size);
  if (!rgb || fread(rgb, 1, size, output) != size) {
    free(rgb);
    rgb = NULL;
    goto done;
  }
  *w = x;
  *h = y;
done:
  if (input)
    fclose(input);
  if (output)
    fclose(output);
  return rgb;
}
#include <zlib.h>
static int paeth(int a, int b, int c) {
  int p = a + b - c, x = abs(p - a), y = abs(p - b), z = abs(p - c);
  return x <= y && x <= z ? a : y <= z ? b : c;
}
// Stream non-interlaced 8-bit RGB/RGBA PNGs. Keep only two scanlines.
static int big_png(FILE *f, int w, int h, uint32_t *out) {
  unsigned char head[29];
  if (w < 360 || h < 360 || w > 4096 || h > 4096 ||
      fread(head, 1, 29, f) != 29 ||
      memcmp(head, "\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR", 16) ||
      be32(head + 16) != (unsigned)w || be32(head + 20) != (unsigned)h ||
      head[24] != 8 || (head[25] != 2 && head[25] != 6) || head[26] ||
      head[27] || head[28])
    return 0;
  void *libz = dlopen("libz.so.1", RTLD_NOW | RTLD_LOCAL);
  if (!libz)
    return 0;
  int (*init)(z_streamp, const char *, int) = dlsym(libz, "inflateInit_");
  int (*step)(z_streamp, int) = dlsym(libz, "inflate");
  int (*end)(z_streamp) = dlsym(libz, "inflateEnd");
  z_stream z = {0};
  if (!init || !step || !end || init(&z, "1", sizeof z) != Z_OK) {
    dlclose(libz);
    return 0;
  }
  int bpp = head[25] == 2 ? 3 : 4, stride = w * bpp + 1, edge = w < h ? w : h;
  unsigned char *rows = calloc(2, stride), buf[16384];
  Box box={0};
  int y = 0, ok = 0, ret = 0;
  if (!rows)
    goto done;
  z.next_out = rows;
  z.avail_out = stride;
  for (int chunks = 0; chunks < 65536 && ret != Z_STREAM_END; chunks++) {
    if (fread(head, 1, 12, f) != 12)
      goto done; // previous CRC, length, type
    unsigned left = be32(head + 4);
    if (left > 32 * 1024 * 1024)
      goto done;
    if (memcmp(head + 8, "IDAT", 4)) {
      if (!memcmp(head + 8, "IEND", 4) || fseek(f, left, SEEK_CUR))
        goto done;
      continue;
    }
    while (left && ret != Z_STREAM_END) {
      unsigned n = left > sizeof buf ? sizeof buf : left;
      if (fread(buf, 1, n, f) != n)
        goto done;
      left -= n;
      z.next_in = buf;
      z.avail_in = n;
      while (z.avail_in) {
        ret = step(&z, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END)
          goto done;
        if (!z.avail_out) {
          if (y >= h)
            goto done;
          unsigned char *row = rows + (y % 2) * stride,
                        *prev = rows + ((y + 1) % 2) * stride;
          int type = row[0];
          if (type > 4)
            goto done;
          for (int x = 1; type && x < stride; x++) {
            int a = x > bpp ? row[x - bpp] : 0, b = prev[x],
                c = x > bpp ? prev[x - bpp] : 0;
            row[x] += type == 1   ? a
                      : type == 2 ? b
                      : type == 3 ? (a + b) / 2
                                  : paeth(a, b, c);
          }
          int sy=y-(h-edge)/2;
          if (sy>=0 && sy<edge)
            area_row(&box,out,MASTER,edge,sy,row+1+((w-edge)/2)*bpp,bpp,NULL);
          y++;
          z.next_out = prev;
          z.avail_out = stride;
        }
        if (ret == Z_STREAM_END)
          break;
      }
    }
  }
  ok = ret == Z_STREAM_END && y == h && box.lines == MASTER &&
       z.avail_out == (unsigned)stride;
done:
  free(rows);
  end(&z);
  dlclose(libz);
  return ok;
}
