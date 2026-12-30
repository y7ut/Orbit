#include <pthread.h>
// scanning > 0 is the sync child; -1 means that the child was reaped and
// its replacement catalog and playlist mappings are being built together.
static struct {
  pthread_t thread;
  atomic_int done;
  Library catalog;
  Mixes lists;
  MixIndex *index;
  unsigned revision;
  int error;
} staged;
static void *prepare_scan(void *unused) {
  (void)unused;
  staged.error = source->catalog(&staged.catalog);
  if (!staged.error) {
    staged.index = mix_stage(&staged.lists, mix_dir(), &staged.catalog);
    if (!staged.index)
      staged.error = SYNC_READ;
  }
  atomic_store(&staged.done, 1);
  return NULL;
}
static void begin_stage(void) {
  staged.revision = mix_revision;
  atomic_store(&staged.done, 0);
  if (pthread_create(&staged.thread, NULL, prepare_scan, NULL)) {
    scanning = 0;
    scan_state = -SYNC_MEMORY;
  } else
    scanning = -1;
}
static void dispose_stage(void) {
  mix_stage_finish(staged.index, 0);
  staged.index = NULL;
  mixes_free(&staged.lists);
  free_library(&staged.catalog);
  staged.catalog = (Library){0};
}
static void stop_stage(void) {
  if (scanning == -1) {
    pthread_join(staged.thread, NULL);
    dispose_stage();
    scanning = 0;
  }
}
