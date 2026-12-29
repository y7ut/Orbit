// UI thread owns the system settings. Only the effective volume reaches PCM.
#ifndef SYSCONFIG_DB
#define SYSCONFIG_DB "/usr/data/fiio/db/sysconfig.db"
#endif
static int max_volume, saved_volume, volume_pending;
static unsigned volume_changed;
static int system_muted;

static void system_volume(void) {
  volume_pending = system_muted = 0;
  volume = saved_volume = max_volume = 0;
  if (silent) { // Regression gestures must never modify the device.
    max_volume = 20;
    volume = 1; // Measure decoded samples before silent mode zeroes PCM.
    return;
  }
  FILE *f = popen("sqlite3 -readonly '" SYSCONFIG_DB "' "
                  "'SELECT VOLUME,MAX_VOL,MUTE FROM SYSCONFIG "
                  "WHERE (SELECT count(*) FROM SYSCONFIG)=1'", "r");
  int v, m, mute;
  char end;
  int ok = f && fscanf(f, "%3d|%3d|%1d%c", &v, &m, &mute, &end) == 4 &&
           end == '\n' && v >= 0 && m > 0 && m <= 120;
  if (f && pclose(f) == 0 && ok) {
    max_volume = m;
    saved_volume = v;
    volume = mute ? 0 : clamp(v, 0, m);
    system_muted = mute;
  }
  fprintf(stderr, "initial volume=%d/%d\n", (int)volume, max_volume);
}

static void adjust_volume(int delta) {
  if (system_muted)
    return;
  int next = clamp(volume + delta, 0, max_volume);
  if (next == volume)
    return;
  volume = next;
  volume_pending = !silent && next != saved_volume;
  volume_changed = now;
}

static void save_volume(int exiting) {
  if (!volume_pending || (!exiting && (volume_pending == 2 ||
                                       (unsigned)now - volume_changed < 400)))
    return;
  // Never create a missing DB or overwrite a change made by the firmware.
  char cmd[512];
  snprintf(cmd, sizeof cmd,
           "sqlite3 -cmd '.timeout 100' 'file:" SYSCONFIG_DB "?mode=rw' "
           "'UPDATE SYSCONFIG SET VOLUME=%d WHERE MUTE=0 AND MAX_VOL=%d "
           "AND VOLUME=%d AND (SELECT count(*) FROM SYSCONFIG)=1; "
           "SELECT changes();'", (int)volume, max_volume, saved_volume);
  FILE *f = popen(cmd, "r");
  int changed = f && fgetc(f) == '1';
  if (f && pclose(f) == 0 && changed) {
    saved_volume = volume;
    volume_pending = 0;
  } else {
    fprintf(stderr, "system volume write failed or settings changed\n");
    volume_pending = 2; // Retry on exit or after a new adjustment only.
  }
}
