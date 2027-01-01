#pragma once
#include <dlfcn.h>
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define MAKE_NEW_FIIO_DECODER
#include "fiio_decoder.h"
enum { SYNC_DB=10, SYNC_SCHEMA, SYNC_MEMORY, SYNC_WRITE, SYNC_READ, SYNC_MISSING, SYNC_EMPTY };

#define SIZE 360
typedef struct {
  char id[768], title[160], artist[128], album[160], year[16], format[8];
  uint64_t bytes;
  long modified;
  int number, rate, bits, seconds, disc;
} Track;
typedef struct {
  int first, count;
  char art[48];
} Album;
typedef struct {
  int count, total;
  Album *albums;
  Track *tracks;
  char (*credit)[128];
} Library;
static inline void free_library(Library *l) {
  free(l->tracks);
  free(l->albums);
  free(l->credit);
  *l = (Library){0};
}
typedef struct {
  const char *name;
  int (*refresh)(void);
  int (*catalog)(Library *);
  // Open returns a session handle. Read returns interleaved stereo S32_LE
  // bytes at Track.rate. Seek uses milliseconds. IDs are provider-owned.
  int (*open)(Track *);
  int (*read)(int, char *, int);
  int (*seek)(int, double);
  int (*close)(int);
  int (*lyrics)(Track *, char *, int);
} Provider;
extern Provider local;
extern void *decoder;
extern Library lib;
int index_music(void);
extern int progress_fd;
int sync_music(int verify);
typedef struct {
  Provider *source;
  Track *track;
} Item;
typedef enum {
  STOPPED,
  OPENING,
  PLAYING,
  PAUSED,
  ENDED,
  ERROR_AUDIO,
  BUSY
} Status;
extern atomic_int signal_peak, status, elapsed, volume;
void play(Item item, int ms, int paused);
void pause_audio(int value);
void stop_audio(void);
extern int silent;
int run(int test);
typedef struct {
  char key[48], stem[256], ext[3][6];
} MixCover;
int mix_artwork(const MixCover *, uint32_t *, const char *);
int artwork(Track *, uint32_t *);
void warm_audio(int);
void idle_audio(void);
int online(void);
