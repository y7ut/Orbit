#pragma once
#include <unistd.h>

// Call only after fork and after redirecting any required pipes. Also covers
// a concurrent fork between tinyalsa opening PCM and setting FD_CLOEXEC.
static inline void close_child_fds(void) {
  for (int fd = 3; fd < 1024; fd++)
    close(fd);
}
