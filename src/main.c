#include "draw.h"
#include "orbit.h"
#include <fcntl.h>
void *decoder;
Library lib;
int main(int argc, char **argv) {
  char path[1024];
  int n = readlink("/proc/self/exe", path, sizeof(path) - 1);
  if (n < 0)
    return 1;
  path[n] = 0;
  *strrchr(path, '/') = 0;
  if (chdir(path))
    return 2;
  if (argc == 3 && !strcmp(argv[2], "--progress") &&
      (!strcmp(argv[1], "--sync") || !strcmp(argv[1], "--index"))) {
    if (fcntl(3, F_SETFD, FD_CLOEXEC) == 0) progress_fd = 3;
    argc = 2;
  }
  if (argc > 2 ||
      (argc == 2 && strcmp(argv[1], "--index") && strcmp(argv[1], "--sync") &&
       strcmp(argv[1], "--ui-test") && strcmp(argv[1], "--test")))
    return 2;
  if (argc == 2 && !strcmp(argv[1], "--test") &&
      access(".orbit03-validation", F_OK))
    return 2;
  decoder = dlopen("/usr/lib/libfiio_decoder.so", RTLD_NOW | RTLD_LOCAL);
  if (!decoder)
    return 3;
  local.read = dlsym(decoder, "AudioCodecRead");
  local.seek = dlsym(decoder, "AudioCodecSeek");
  local.close = dlsym(decoder, "AudioCodecClose");
  if (!local.read || !local.seek || !local.close ||
      !dlsym(decoder, "AudioCodecOpen") ||
      !dlsym(decoder, "GetAudioMediaInfo") ||
      !dlsym(decoder, "AudioCodecGetPicBytesNew"))
    return 4;
  ((void (*)(void))dlsym(decoder, "wzInitAllFileHandle"))();
  int rc;
  if (argc == 2 && (!strcmp(argv[1], "--index") || !strcmp(argv[1], "--sync")))
    rc = sync_music(!strcmp(argv[1], "--index"));
  else {
    silent = argc == 2 &&
             (!strcmp(argv[1], "--test") || !strcmp(argv[1], "--ui-test"));
    rc = run(argc == 2 && !strcmp(argv[1], "--ui-test") ? 2 : silent);
  }
  stop_audio();
  art_stop();
  ((void (*)(void))dlsym(decoder, "WzCloseAllFileHandle"))();
  return rc;
}
