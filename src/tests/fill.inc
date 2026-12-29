int fill_missing(void) {
  if (access(".orbit03-validation", F_OK) || local.catalog(&lib))
    return 4;
  nice(8);
  inventory();
  int made = 0;
  for (int i = 0; i < lib.count; i++) {
    Album *a = lib.albums + i;
    Track *t = lib.tracks + a->first;
    if (!strcmp(t->album, "屋顶上的猫")) {
      int correct = 0;
      for (int j = 0; j < a->count; j++) {
        char name[400];
        snprintf(name, sizeof name, "%s - %s.mp3", t[j].artist, t[j].title);
        correct += !strcmp(name, strrchr(t[j].id, '/') + 1);
      }
      fprintf(stderr, "album title check %d/%d\n", correct, a->count);
    }
    Job job = {.t = *t};
    strcpy(job.path, a->art);
    obtain(&job);
    memcpy(job.path, "art41", 5);
    struct stat st;
    if (!stat(job.path, &st) && st.st_size == sizeof(Image))
      made++;
    else
      fprintf(stderr, "missing album %d\n", i);
  }
  fprintf(stderr, "ready %d/%d\n", made, lib.count);
  return made != lib.count;
}
