static void check_squares(void) {
  static Color master[MASTER*MASTER], original[THUMB*THUMB], ref[SQUARE*SQUARE];
  unsigned seed=729;
  for (int pass=0; pass<6; pass++) {
    for (int i=0; i<MASTER*MASTER; i++) {
      seed=1664525*seed+1013904223;
      master[i]=pass==0 ? 0xffffff : pass==1 ? (i&1 ? 0xff00ff : 0xff00) : seed>>8;
    }
    Box box={0};
    for (int y=0; y<MASTER; y++)
      area_row(&box,original,THUMB,MASTER,y,NULL,0,master+y*MASTER);
    grid_preview(decoding->pixels,master);
    assert(!memcmp(original,decoding->pixels,sizeof original));
    box=(Box){0};
    for (int y=0; y<THUMB; y++)
      area_row(&box,ref,SQUARE,THUMB,y,NULL,0,original+y*THUMB);
    resize_square(building,decoding);
    assert(!memcmp(ref,building->pic,sizeof ref));
  }
  Library saved=lib;
  Album records[SQUARE_COUNT+1]={0};
  Track t={0};
  lib=(Library){.count=SQUARE_COUNT+1,.albums=records,.tracks=&t};
  for(int i=0; i<=SQUARE_COUNT; i++){
    snprintf(records[i].art,48,"art03/%016x.o3",i);
    strcpy(finished_square->path,records[i].art);
    publish_square();
    assert(square_for(i));
  }
  assert(!square_for(0));
  records[1].art[8]='a';
  assert(!square_for(1));
  invalidate_art();
  assert(!square_for(2));
  // No worker in this fixture: inspect the bounded request queue directly.
  running=1;
  warm_squares();
  assert(!njobs); // One more album than the cache can hold.
  lib.count=SQUARE_COUNT;
  prime_square(5);
  warm_squares();
  assert(njobs==1 && !strcmp(wanted[0],records[5].art));
  art_frame(0,0);
  warm_squares();
  assert(njobs==1 && !strcmp(wanted[0],records[0].art) && jobs[0].square);
  invalidate_art();
  running=0;
  lib=saved;
  puts("PASS grid 512/218/134 pixels bit-exact, bounded replacement, changed image and clear");
}
