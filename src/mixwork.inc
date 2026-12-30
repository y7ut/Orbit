// Only one owner publishes playlists. While a job is outstanding the UI
// keeps the old snapshot readable and defers catalog replacement.
#include <pthread.h>
enum MixOperation { MIX_IDLE, MIX_WALL, MIX_PICK, MIX_WRITE };
static struct {
  enum MixOperation op;
  pthread_t thread;
  atomic_int done;
  Mixes result;
  int a, t, id, row, ok, cancelled;
  unsigned revision;
} job;
static void *mix_worker(void *unused) {
  (void)unused;
  if (job.op == MIX_WRITE)
    job.ok = mix_edit(&job.result.items[job.id], mix_dir(), job.row, job.a, job.t);
  else {
    job.ok = mixes_load(&job.result, mix_dir());
    // A second content check catches changes during a long parse even on
    // filesystems with coarse timestamps. Never publish a mixed snapshot.
    if (job.ok)
      job.ok = mixes_current(&job.result, mix_dir());
  }
  atomic_store(&job.done, 1);
  return NULL;
}
static int start_work(enum MixOperation op, int a, int t, int id, int row) {
  if (job.op) {
    notify("正在更新播放列表");
    return 0;
  }
  if (!mixes_snapshot(&job.result, &mixes)) {
    notify("内存不足");
    return 0;
  }
  job.a = a;
  job.t = t;
  job.id = id;
  job.row = row;
  job.revision = mix_revision;
  job.cancelled = 0;
  job.op = op;
  atomic_store(&job.done, 0);
  if (pthread_create(&job.thread, NULL, mix_worker, NULL)) {
    job.op = MIX_IDLE;
    mixes_free(&job.result);
    notify("播放列表更新失败");
    return 0;
  }
  return 1;
}
static void choose_loaded(int a, int t);
static void edited_mix(int id, int remove_row);
static void finish_work(int shutdown) {
  if (!job.op || (!shutdown && (!atomic_load(&job.done) || d.down)))
    return;
  pthread_join(job.thread, NULL);
  enum MixOperation op = job.op;
  job.op = MIX_IDLE;
  if (shutdown || job.cancelled || job.revision != mix_revision) {
    mixes_free(&job.result);
    return;
  }
  dirty = 1;
  if (!job.ok) {
    mixes_free(&job.result);
    notify(op == MIX_WRITE ? "写入失败，请检查列表" : "播放列表已变更或读取失败");
    return;
  }
  if (op == MIX_WRITE) {
    // A row edit has exact occurrence identity, unlike an external reload.
    Mixes old = mixes;
    mixes = job.result;
    job.result = (Mixes){0};
    mixes_free(&old);
    mix_revision++;
    edited_mix(job.id, job.row);
    return;
  }
  publish_mixes(job.result);
  job.result = (Mixes){0};
  if (op == MIX_PICK)
    choose_loaded(job.a, job.t);
  else {
    browse(PLAYLISTS, -1);
    speed = 0;
    page = WALL;
  }
}
