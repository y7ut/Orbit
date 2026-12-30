// Keep playback and library indices global. Only the visible wall is filtered.
#include "playlists.h"
static Mixes mixes;
enum WallKind { ALL_ALBUMS, ARTISTS, DISCOGRAPHY, PLAYLISTS };
static enum WallKind shelf;
typedef struct {
  char name[128];
  int count, first;
} Artist;
#include "capacity.h"
static Artist *people;
static int person_count, *owner, *albums, *offsets, person, artist_capacity;
static int reserve_artists(int n) {
  if (n <= artist_capacity)
    return 1;
  GROW_UI(people, n);
  GROW_UI(owner, n);
  GROW_UI(albums, n);
  GROW_UI(offsets, n);
  artist_capacity = n;
  return 1;
}
static void clean_name(char out[128], const char *s) {
  while (*s == ' ' || *s == '\t')
    s++;
  snprintf(out, 128, "%s", s);
  for (char *p = out; *p; p++)
    if (!strncasecmp(p, " feat.", 6) || !strncasecmp(p, " ft.", 4) ||
        !strncasecmp(p, " featuring ", 11)) {
      *p = 0;
      break;
    }
  int n = strlen(out);
  while (n && (out[n - 1] == ' ' || out[n - 1] == '\t'))
    out[--n] = 0;
  if (!strcasecmp(out, "Various Artists") || !strcasecmp(out, "Various"))
    strcpy(out, "群星");
}
static const char *artist_key(const char *s) {
  return !strncasecmp(s, "The ", 4) && s[4] ? s + 4 : s;
}
static int same_artist(const char *a, const char *b) {
  return !strcasecmp(artist_key(a), artist_key(b));
}
static void album_owner(int a, char name[128]) {
  clean_name(name, lib.credit[a]);
  if (*name && strcmp(name, "未知艺术家") && strcasecmp(name, "unknown"))
    return;
  int votes = 0, total = 0;
  char s[128];
  for (int j = 0; j < length(a); j++) {
    clean_name(s, track(a, j)->artist);
    if (!*s)
      continue;
    total++;
    if (!votes)
      strcpy(name, s);
    votes += same_artist(name, s) ? 1 : -1;
  }
  if (!total) {
    strcpy(name, "未知艺术家");
    return;
  }
  int hits = 0;
  for (int j = 0; j < length(a); j++) {
    clean_name(s, track(a, j)->artist);
    hits += same_artist(name, s);
  }
  if (hits * 2 <= total)
    strcpy(name, "群星");
}
static void group_artists(void) {
  person_count = 0;
  for (int a = 0; a < lib.count; a++) {
    char name[128];
    album_owner(a, name);
    int i = 0;
    while (i < person_count && !same_artist(name, people[i].name))
      i++;
    if (i == person_count) {
      person_count++;
      people[i].count = 0;
      strcpy(people[i].name, name);
    } else if (!strncasecmp(name, "The ", 4))
      strcpy(people[i].name, name);
    owner[a] = i;
    people[i].count++;
  }
  int *next = offsets, k = 0;
  for (int i = 0; i < person_count; i++) {
    next[i] = people[i].first = k;
    k += people[i].count;
  }
  for (int a = 0; a < lib.count; a++)
    albums[next[owner[a]]++] = a;
  if (!person_count && shelf != PLAYLISTS)
    shelf = ALL_ALBUMS;
}
static int wall_count(void) {
  if (shelf == PLAYLISTS)
    return mixes.count;
  return shelf == ARTISTS       ? person_count
         : shelf == DISCOGRAPHY ? people[person].count
                                : lib.count;
}
static int wall_album(int i) {
  if (!wall_count())
    return -1;
  i = wrap(i, wall_count());
  if (shelf == PLAYLISTS)
    return mixes.items[i].tiles ? mixes.items[i].art[0] : -1;
  if (shelf == ARTISTS)
    return albums[people[i].first];
  if (shelf == DISCOGRAPHY)
    return albums[people[person].first + i];
  return i;
}
static const char *shelf_name(void) {
  if (shelf == PLAYLISTS)
    return "播放列表";
  return shelf == ARTISTS       ? "艺术家"
         : shelf == DISCOGRAPHY ? people[person].name
                                : "专辑列表";
}
static void browse(enum WallKind kind, int anchor) {
  if (!lib.count && kind != PLAYLISTS)
    kind = ALL_ALBUMS;
  int i = 0;
  if (anchor >= 0 && anchor < lib.count) {
    person = owner[anchor];
    if (kind == ARTISTS)
      i = person;
    if (kind == ALL_ALBUMS)
      i = anchor;
    if (kind == DISCOGRAPHY)
      while (i + 1 < people[person].count &&
             albums[people[person].first + i] != anchor)
        i++;
  } else
    person = 0;
  shelf = kind;
  position = wall = i;
  index_until = 0;
}
