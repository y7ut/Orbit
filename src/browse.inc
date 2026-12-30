// Persistent keys only. The playing row, decoder position and list scroll
// are session state. playback.v1 remains readable by older installations.
typedef struct {
  AlbumKey album;
  char file[256], artist[128];
  unsigned kind, roam;
} BrowseKey;
typedef struct {
  BrowseKey focus, source;
} BrowseState;
static BrowseState saved_browse;
static int browse_pending, browse_due;

static BrowseKey browse_key(int source_key) {
  BrowseKey k = {0};
  if (source_key && queue < 0)
    return saved_browse.source;
  k.kind = source_key ? (mix_queue >= 0 ? PLAYLISTS :
                         artist_queue ? DISCOGRAPHY : ALL_ALBUMS) : shelf;
  k.roam = !source_key && roaming();
  if (k.kind == PLAYLISTS) {
    if (mixes.count)
      strcpy(k.file, mixes.items[source_key ? mix_queue : wrap(wall, mixes.count)].file);
    return k;
  }
  int a = source_key ? queue : k.roam ? grid_at(180, 180, 1) : wall_album(wall);
  if (a >= 0) {
    if (k.kind != ARTISTS)
      k.album = album_key(a);
    if (k.kind == ARTISTS || k.kind == DISCOGRAPHY)
      strcpy(k.artist, people[owner[a]].name);
  }
  return k;
}
static int valid_browse_key(const BrowseKey *k) {
  return k->kind <= PLAYLISTS && k->roam <= 1 &&
         (!k->roam || k->kind == ALL_ALBUMS) && !k->file[255] &&
         !k->artist[127] && !k->album.directory[767] && !k->album.album[159];
}
static int load_browse(void) {
  FILE *f = fopen("browse.v1", "rb");
  if (!f)
    return 0;
  BrowseState state;
  int ok = fread(&state, sizeof state, 1, f) == 1 && fgetc(f) == EOF &&
           !ferror(f) && valid_browse_key(&state.focus) &&
           valid_browse_key(&state.source);
  fclose(f);
  if (ok) {
    saved_browse = state;
    pending_focus = 0;
    browse_pending = 1;
  }
  return ok;
}
static void restore_browse(void) {
  BrowseKey *k = &saved_browse.focus;
  if (!browse_pending)
    return;
  if (k->kind != PLAYLISTS && !lib.count)
    return;
  browse_pending = 0;
  speed = 0;
  field.enabled = k->roam;
  if (k->kind == PLAYLISTS) {
    browse(PLAYLISTS, -1);
    wall = position = clamp(mix_find(k->file), 0, mixes.count ? mixes.count-1 : 0);
    return;
  }
  int fallback = 0;
  for (int a = 0; a < lib.count; a++) {
    if (k->kind != ALL_ALBUMS) {
      if (!same_artist(k->artist, people[owner[a]].name))
        continue;
      fallback = albums[people[owner[a]].first];
      if (k->kind == ARTISTS)
        break;
    }
    AlbumKey key = album_key(a);
    if (!memcmp(&key, &k->album, sizeof key)) {
      fallback = a;
      break;
    }
  }
  if (k->kind == ALL_ALBUMS)
    focus_album(fallback);
  else
    browse(k->kind, fallback);
}
static int save_browse(void) {
  if (browse_pending || (!lib.count && shelf != PLAYLISTS))
    return 0;
  BrowseState state = {browse_key(0), browse_key(1)};
  if (!memcmp(&state, &saved_browse, sizeof state))
    return 1;
  FILE *f = fopen("browse.tmp", "wb");
  if (!f)
    return 0;
  int ok = fwrite(&state, sizeof state, 1, f) == 1;
  if (fclose(f) || !ok || rename("browse.tmp", "browse.v1")) {
    unlink("browse.tmp");
    return 0;
  }
  saved_browse = state;
  return 1;
}
static void restore_session(void) {
  load_theme();
  load_playback();
  if (load_browse())
    restore_browse();
  else {
    restore_album();
    pending_focus = !!remembered.directory[0];
  }
}
