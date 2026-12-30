static void check_collage(void) {
  init_previews();
  Library saved = lib;
  Album records[20] = {0};
  Track fake = {0};
  lib = (Library){.count=20,.albums=records,.tracks=&fake};
  int ids[20];
  Preview *parts[4];
  for (int i=0;i<20;i++) {
    ids[i]=i;
    snprintf(records[i].art,48,"art03/%016x.o3",i);
    if (i>=4) continue;
    parts[i]=previews[i];
    strcpy(parts[i]->path,records[i].art);
    for (int j=0;j<THUMB*THUMB;j++) parts[i]->pixels[j]=i+1;
    for (int j=0;j<TILE*TILE;j++) parts[i]->tile[j]=i+1;
  }
  for (int n=2;n<=4;n++) {
    Panel *p=panel_make(n,parts);
    assert(panel_find(ids,n)==p);
    assert(p->pixels[0]==1 && p->pixels[THUMB-1]==2);
    assert(p->pixels[(THUMB-1)*THUMB]==(n==4?3:1));
    assert(p->pixels[THUMB*THUMB-1]==(unsigned)n);
  }
  Panel *first=panel_find(ids,4);
  ids[4]=17;
  assert(panel_find(ids,4)==first);
  int reversed[]={3,2,1,0};
  assert(!panel_find(reversed,4));
  records[1].art[8]='a';
  assert(!panel_find(ids,4));
  records[1].art[8]='0';
  first->side--;
  assert(!panel_find(ids,4));
  first->side++;
  assert(panel_find(ids,4)==first);
  invalidate_art();
  assert(!panel_find(ids,4) && !preview_for(0));
  running=1;
  art_frame(1,1);
  prime_art(ids,4);
  prime_art(ids,4);
  assert(njobs==4 && !strcmp(jobs[0].path,records[0].art));
  for(int i=0;i<20;i++) request_art(i);
  assert(njobs==ART_JOBS);
  strcpy(completed->path,records[8].art);
  done=1;
  art_frame(2,1);
  prime_art(reversed,4);
  assert(njobs==4 && !strcmp(jobs[0].path,records[3].art));
  assert(art_poll() && !done && !preview_for(8));
  invalidate_art();
  running=0;
  lib=saved;
  puts("PASS ordered 2/3/4 panel crops, tail, version, size, clear, dedupe, reverse and stale discard");
}
