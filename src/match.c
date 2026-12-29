#include "match.h"
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>

Candidate candidates[MAX_RESULTS];
int results, match_test_offline;
enum MatchState match_state;
static pid_t child;
static int channel = -1;
static char reply[1024 * 1024 + 1];
static size_t used;
static Track requested;
static time_t retry_at;

static void cache_file(const Track *t, char *name) {
  uint64_t key = 14695981039346656037ULL;
  const char *parts[] = {t->id, t->title, t->artist, t->album};
  for (int i = 0; i < 4; i++) {
    for (const unsigned char *p = (void *)parts[i]; *p; p++)
      key = (key ^ *p) * 1099511628211ULL;
    key *= 1099511628211ULL;
  }
  snprintf(name, 80, "lyrics/%016llx-%d.lrc", (unsigned long long)key,
           t->seconds);
}
int match_read(const Track *t, char *buf, int size) {
  char file[80];
  cache_file(t, file);
  FILE *f = fopen(file, "rb");
  if (!f) {
    char old[128];
    snprintf(old, sizeof old, "/tmp/sdcard/apps/Orbit/%s", file);
    f = fopen(old, "rb");
  }
  if (!f)
    return 0;
  int n = fread(buf, 1, size - 1, f);
  buf[n] = 0;
  fclose(f);
  return n;
}
int match_save(const Track *t, int index) {
  if (index < 0 || index >= results || strcmp(requested.id, t->id) ||
      t->seconds != requested.seconds)
    return 0;
  if (mkdir("lyrics", 0755) && errno != EEXIST)
    return 0;
  char file[80];
  cache_file(t, file);
  char tmp[] = "lyrics/tmp-XXXXXX";
  int fd = mkstemp(tmp);
  if (fd < 0)
    return 0;
  const char *data = candidates[index].text;
  size_t len = strlen(data);
  int ok = write(fd, data, len) == (ssize_t)len && fsync(fd) == 0;
  if (close(fd) || !ok || rename(tmp, file)) {
    unlink(tmp);
    return 0;
  }
  return 1;
}

// Bind the firmware cJSON ABI only on demand. No network dependencies at
// startup.
typedef struct Json {
  struct Json *next, *prev, *child;
  int type;
  char *valuestring;
  int valueint;
  double valuedouble;
  char *name;
} Json;
static Json *(*field)(const Json *, const char *);
static char *(*string_value)(const Json *);
static const char *str_field(Json *j, const char *name) {
  const char *s = string_value(field(j, name));
  return s ? s : "";
}
static int valid_sync(const char *s) {
  while ((s = strchr(s, '['))) {
    int m;
    float sec;
    int pos = 0;
    if (sscanf(s, "[%3d:%f]%n", &m, &sec, &pos) == 2 && pos && m >= 0 &&
        sec >= 0 && sec < 61 && s[pos] && s[pos] != '\r' && s[pos] != '\n')
      return 1;
    s++;
  }
  return 0;
}
int match_parse(const Track *t, const char *json) {
  results = 0;
  requested = *t;
  static void *libjson;
#ifdef __APPLE__
  if (!libjson)
    libjson = dlopen("libcjson.dylib", RTLD_NOW);
#else
  if (!libjson)
    libjson = dlopen("libcjson.so.1", RTLD_NOW);
#endif
  if (!libjson)
    return -1;
  Json *(*parse)(const char *) = dlsym(libjson, "cJSON_Parse");
  void (*release)(Json *) = dlsym(libjson, "cJSON_Delete");
  int (*array)(const Json *) = dlsym(libjson, "cJSON_IsArray");
  field = dlsym(libjson, "cJSON_GetObjectItemCaseSensitive");
  string_value = dlsym(libjson, "cJSON_GetStringValue");
  if (!parse || !release || !field || !string_value || !array)
    return -1;
  Json *root = parse(json);
  if (!root || !array(root)) {
    if (root)
      release(root);
    return -1;
  }
  int rank[MAX_RESULTS];
  for (Json *j = root->child; j; j = j->next) {
    const char *text = str_field(j, "syncedLyrics"),
               *title = str_field(j, "trackName"),
               *artist = str_field(j, "artistName"),
               *album = str_field(j, "albumName");
    Json *d = field(j, "duration");
    if (!*title || !*artist || !d || d->valueint <= 0 || d->valueint > 86400 ||
        strlen(text) >= sizeof candidates[0].text || !valid_sync(text))
      continue;
    int score = abs(t->seconds - d->valueint) +
                10 * !!strcasecmp(t->album, album) +
                25 * !!strcasecmp(t->title, title) +
                20 * !!strcasecmp(t->artist, artist);
    int k = 0;
    while (k < results && rank[k] <= score)
      k++;
    if (k >= MAX_RESULTS)
      continue;
    if (results < MAX_RESULTS)
      results++;
    for (int l = results - 1; l > k; l--) {
      candidates[l] = candidates[l - 1];
      rank[l] = rank[l - 1];
    }
    rank[k] = score;
    Candidate *c = &candidates[k];
    snprintf(c->title, sizeof c->title, "%s", title);
    snprintf(c->artist, sizeof c->artist, "%s", artist);
    snprintf(c->album, sizeof c->album, "%s", album);
    c->seconds = d->valueint;
    strcpy(c->text, text);
  }
  release(root);
  return results;
}
int online(void) {
  struct ifaddrs *list;
  if (getifaddrs(&list))
    return 0;
  int up = 0;
  for (struct ifaddrs *i = list; i; i = i->ifa_next)
    if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET &&
        !strcmp(i->ifa_name, "wlan0") &&
        ((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr)
      up = 1;
  freeifaddrs(list);
  return up;
}
void match_cancel(void) {
  if (channel >= 0) {
    close(channel);
    channel = -1;
  }
  if (child > 0) {
    kill(-child, SIGTERM);
    while (waitpid(child, NULL, 0) < 0 && errno == EINTR) {
    }
    child = 0;
  }
  match_state = M_IDLE;
  results = 0;
}
extern char **environ;
void match_start(const Track *t) {
  match_cancel();
  if (match_test_offline || !online()) {
    match_state = M_OFFLINE;
    return;
  }
  if (time(NULL) < retry_at) {
    match_state = M_LIMIT;
    return;
  }
  match_state = M_FAILED;
  int pair[2];
  if (pipe(pair))
    return;
  if (fcntl(pair[0], F_SETFL, O_NONBLOCK) < 0) {
    close(pair[0]);
    close(pair[1]);
    return;
  }
  char title[190], artist[158];
  snprintf(title, sizeof title, "track_name=%s", t->title);
  snprintf(artist, sizeof artist, "artist_name=%s", t->artist);
  // No shell interpolation or redirects. Only the selected title and artist
  // leave the device.
  char *args[] = {"/usr/bin/curl",
                  "-q",
                  "-s",
                  "--proto",
                  "=https",
                  "--connect-timeout",
                  "5",
                  "--max-time",
                  "12",
                  "--max-filesize",
                  "1048576",
                  "--cacert",
                  "/etc/ssl/certs/ca-certificates.crt",
                  "-A",
                  "Orbit-DISC/0.2 (private SNOWSKY DISC player)",
                  "-G",
                  "--data-urlencode",
                  title,
                  "--data-urlencode",
                  artist,
                  "-w",
                  "%{http_code}",
                  "https://lrclib.net/api/search",
                  NULL};
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, pair[1], STDOUT_FILENO);
  posix_spawn_file_actions_addclose(&actions, pair[0]);
  posix_spawn_file_actions_addclose(&actions, pair[1]);
  // Child must never keep PCM or display descriptors alive after a song change.
  for (int fd = 3; fd < 256; fd++)
    if (fd != pair[0] && fd != pair[1] && fcntl(fd, F_GETFD) >= 0)
      posix_spawn_file_actions_addclose(&actions, fd);
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
  posix_spawnattr_setpgroup(&attr, 0);
  pid_t pid;
  int err = posix_spawn(&pid, args[0], &actions, &attr, args, environ);
  posix_spawnattr_destroy(&attr);
  posix_spawn_file_actions_destroy(&actions);
  close(pair[1]);
  if (err) {
    close(pair[0]);
    return;
  }
  used = 0;
  channel = pair[0];
  child = pid;
  requested = *t;
  match_state = M_LOADING;
  retry_at = time(NULL) + 2;
}
int match_poll(void) {
  if (match_state != M_LOADING)
    return 0;
  for (int i = 0; i < 8; i++) {
    ssize_t n = read(channel, reply + used, sizeof(reply) - 1 - used);
    if (n > 0) {
      used += n;
      continue;
    }
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
      return 0;
    if (n < 0 || used >= sizeof(reply) - 1) {
      match_cancel();
      match_state = M_FAILED;
      return 1;
    }
    int status = 0;
    pid_t r = waitpid(child, &status, WNOHANG);
    if (!r || (r < 0 && errno == EINTR))
      return 0;
    child = 0;
    close(channel);
    channel = -1;
    match_state = M_FAILED;
    if (r < 0 || !WIFEXITED(status) || WEXITSTATUS(status) || used < 3) {
      if (!online())
        match_state = M_OFFLINE;
      return 1;
    }
    reply[used] = 0;
    int code = atoi(reply + used - 3);
    reply[used - 3] = 0;
    if (code == 429) {
      match_state = M_LIMIT;
      retry_at = time(NULL) + 60;
    }
    if (code == 200) {
      int count = match_parse(&requested, reply);
      match_state = count < 0 ? M_FAILED : count ? M_READY : M_EMPTY;
    }
    return 1;
  }
  return 0;
}
