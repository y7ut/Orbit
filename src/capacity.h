#pragma once
#include <stdlib.h>
// Grow before swapping the library. On failure existing buffers remain usable.
#define GROW_UI(ptr, n) do { \
  void *grown = realloc((ptr), (size_t)(n) * sizeof *(ptr)); \
  if (!grown) return 0; \
  (ptr) = grown; \
} while (0)
