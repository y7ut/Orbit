#include "disc_hw.h"
#include "orbit.h"
#include "volume.h"
#include <fcntl.h>
#include <pthread.h>
#include <sound/asound.h>
#include <sys/ioctl.h>
#include <tinyalsa/asoundlib.h>

atomic_int signal_peak;
atomic_int status, elapsed, volume = 0;
static atomic_int cancel, paused;
static pthread_t thread;
static int active;
int silent;
static Item current;
static int start_ms;
// Only the active worker touches the DAC. The owner joins it before shutdown.
static disc_hw_audio *dac;
static int dac_rate;
static int ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int)((int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

static int occupied(void) {
  FILE *f = fopen("/proc/asound/card0/pcm3p/sub0/status", "r");
  char line[80] = {0};
  if (!f)
    return 1;
  fgets(line, sizeof line, f);
  fclose(f);
  return strncmp(line, "closed", 6) != 0;
}
int max_volume = 20;
void system_volume(void) {
  FILE *f = popen("sqlite3 -readonly /usr/data/fiio/db/sysconfig.db 'SELECT "
                  "VOLUME,MAX_VOL,MUTE FROM SYSCONFIG LIMIT 1'",
                  "r");
  int v, m, mute;
  if (f) {
    if (fscanf(f, "%d|%d|%d", &v, &m, &mute) == 3 && m > 0 && m <= 120 &&
        v >= 0) {
      max_volume = m;
      volume = mute ? 0 : v > m ? m : v;
    }
    pclose(f);
  }
  fprintf(stderr, "initial volume=%d/%d silent=%d\n", (int)volume, max_volume,
          silent);
}
static pthread_t warmer;
static int warming, preferred;
static atomic_int ready;
static void *prepare(void *arg) {
  (void)arg;
  int start = ms();
  disc_hw_audio *d = NULL;
  if (!occupied() && !disc_hw_audio_open(&d, preferred)) {
    if (disc_hw_audio_set_mute(d, 1) ||
        disc_hw_audio_set_attenuation(d, 112, 112))
      disc_hw_audio_close(d);
    else {
      dac = d;
      dac_rate = preferred;
    }
  }
  fprintf(stderr, "warm ready=%d after %d ms\n", dac != NULL, ms() - start);
  ready = 1;
  return NULL;
}
void warm_audio(int rate) {
  if (active || warming || dac)
    return;
  preferred = rate;
  ready = 0;
  warming = !pthread_create(&warmer, NULL, prepare, NULL);
}
static void take_warm(void) {
  if (warming) {
    pthread_join(warmer, NULL);
    warming = 0;
  }
}
void idle_audio(void) {
  if (!active && warming && ready) {
    stop_audio();
    fprintf(stderr, "idle release complete\n");
  }
}
static Track owned;
static void *stream(void *arg) {
  (void)arg;
  Provider *s = current.source;
  Track *t = current.track;
  int rate = t->rate, h = -1, last = -1, rc = ERROR_AUDIO;
  int64_t frames = 0;
  int32_t peak = 0;
  struct pcm *p = NULL;
  int started = ms();
  take_warm();
  disc_hw_audio *d = dac;
  int32_t buf[2048];
  struct pcm_config cfg = {.channels = 2,
                           .rate = rate,
                           .period_size = rate / 50,
                           .period_count = 4,
                           .format = PCM_FORMAT_S32_LE,
                           .start_threshold = 1};
  if (cancel)
    goto done;
  // A helper may still be between fork and exec while switching tracks.
  // Never open a busy PCM or force an unrelated owner to release it.
  for (int i = 0; !cancel && i < 20 && occupied(); i++)
    usleep(10000);
  if (cancel)
    goto done;
  if (occupied()) {
    rc = BUSY;
    goto done;
  }
  h = s->open(t);
  if (h < 0 || (start_ms && s->seek(h, start_ms) < 0))
    goto done;
  fprintf(stderr, "decode open %d ms\n", ms() - started);
  if (!d) {
    if (disc_hw_audio_open(&dac, rate))
      goto done;
    d = dac;
    dac_rate = rate;
  }
  if (disc_hw_audio_set_mute(d, 1) ||
      (dac_rate != rate && disc_hw_audio_set_rate(d, rate)) ||
      disc_hw_audio_set_attenuation(d, 92, 92))
    goto done;
  dac_rate = rate;
  fprintf(stderr, "dac ready %d ms\n", ms() - started);
  int origin = 0;
  int64_t base = 0;
  int empty = 0, muted = 1, fade = 0;
  while (!cancel) {
    if (paused) {
      if (!muted && disc_hw_audio_set_mute(d, 1))
        goto done;
      // Leaving an idle PCM running causes the DISC driver to underrun.
      if (p) {
        pcm_stop(p);
        pcm_close(p);
        p = NULL;
      }
      muted = 1;
      fade = 0;
      status = PAUSED;
      usleep(12000);
      continue;
    }
    if (!p) {
      p = pcm_open(0, 3, PCM_OUT, &cfg);
      if (!p || !pcm_is_ready(p))
        goto done;
      // v273 tinyalsa opens PCM without close-on-exec. A scan, Wi-Fi
      // helper or image decoder must not keep a previous song alive.
      int fd = pcm_get_file_descriptor(p);
      int flags = fcntl(fd, F_GETFD);
      if (flags < 0 || fcntl(fd, F_SETFD, flags | FD_CLOEXEC) < 0)
        goto done;
      base = frames;
      origin = ms();
    }
    // Limit queued audio even if the driver unexpectedly stops blocking.
    int ahead = (frames - base) * 1000 / rate - (ms() - origin);
    if (ahead > 85) {
      usleep(4000);
      continue;
    }
    if (ahead < -150) {
      base = frames;
      origin = ms();
    }
    int n = s->read(h, (char *)buf, sizeof buf);
    if (!n && ++empty < 16) {
      usleep(5000);
      continue;
    }
    if (n <= 0) {
      if (frames && elapsed + 2000 >= t->seconds * 1000) {
        ioctl(pcm_get_file_descriptor(p), SNDRV_PCM_IOCTL_DRAIN);
        rc = ENDED;
      }
      break;
    }
    if (n > (int)sizeof buf || n % 8)
      break;
    empty = 0;
    int v = volume;
    if (last != v) {
      if (!last && v)
        fade = 0;
      int a = dac_code(v);
      if (disc_hw_audio_set_attenuation(d, a, a))
        break;
      last = v;
    }
    for (int i = 0; i < n / 4; i++) {
      int32_t x = v ? buf[i] : 0;
      if (silent) {
        int32_t magnitude = x == INT32_MIN ? INT32_MAX : abs(x);
        if (magnitude > peak)
          peak = magnitude;
        x = 0;
      }
      if (fade < rate / 4) {
        x = (int64_t)x * fade / (rate / 4);
        if (i & 1)
          fade++;
      }
      buf[i] = x;
    }
    if (!v && !muted) {
      if (disc_hw_audio_set_mute(d, 1))
        break;
      muted = 1;
      fade = 0;
    }
    if (muted && !silent && v) {
      if (disc_hw_audio_set_mute(d, 0))
        break;
      muted = 0;
    }
    for (int i = 0; i < n / 8;) {
      int w = pcm_writei(p, buf + 2 * i, n / 8 - i);
      if (w < 0 || w > n / 8 - i)
        goto done;
      if (!w)
        break; // v273 tinyalsa returns zero on successful write.
      i += w;
    }
    if (!frames)
      fprintf(stderr, "first PCM %d ms\n", ms() - started);
    if (silent)
      signal_peak = peak;
    frames += n / 8;
    elapsed = start_ms + frames * 1000 / rate;
    status = PLAYING;
  }
done:
  if (d)
    disc_hw_audio_set_mute(d, 1);
  if (p) {
    pcm_stop(p);
    pcm_close(p);
  }

  if (h >= 0)
    s->close(h);
  if (silent)
    fprintf(stderr, "pre-mute peak=%d\n", peak);
  fprintf(stderr, "output rate=%d ms=%d frames=%lld status=%d silent=%d\n",
          rate, (int)elapsed, (long long)frames, cancel ? STOPPED : rc, silent);
  status = cancel ? STOPPED : rc;
  return NULL;
}
static void join_stream(void) {
  if (active) {
    cancel = 1;
    pthread_join(thread, NULL);
    active = 0;
  }
  status = STOPPED;
}
void play(Item item, int ms, int hold) {
  join_stream();
  signal_peak = 0;
  owned = *item.track;
  current = item;
  current.track = &owned;
  elapsed = start_ms = ms;
  paused = hold;
  cancel = 0;
  status = OPENING;
  if (pthread_create(&thread, NULL, stream, NULL))
    status = ERROR_AUDIO;
  else
    active = 1;
}
void pause_audio(int value) { paused = value; }

void stop_audio(void) {
  join_stream();
  take_warm();
  if (dac) {
    disc_hw_audio_close(dac);
    dac = NULL;
  }
}
