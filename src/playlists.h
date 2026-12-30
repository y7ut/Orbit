#pragma once
#include "orbit.h"
typedef struct {
  int a, t;
  size_t start, end, info, info_end;
} MixRow;
typedef struct {
  char file[256], name[256];
  char *raw;
  size_t bytes;
  MixRow *rows;
  int count, valid, art[4], tiles;
} Mix;
typedef struct {
  Mix *items;
  int count;
} Mixes;
void mixes_free(Mixes *);
int mixes_load(Mixes *, const char *dir);
int mix_edit(Mix *, const char *dir, int remove_row, int a, int t);
