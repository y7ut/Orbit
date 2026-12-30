// Fixed background and identical cached cover for pixel comparisons.
static void edge_scene(int stage, float f) {
  paper=0x426780;
  ink=0xfffdf9;
  for (int i=0;i<SIZE*SIZE;i++) screen[i]=paper;
  if (stage==0)
    wall_cover(0,180,172,218,0,256,16);
  else if (stage==1)
    wall_cover(0,180,172,202,.22f*(2*f-1),256,16);
  else if (stage==2) {
    dial(f);
    transport(0,0);
  } else {
    mosaic(0,180,180);
    pill(180,280,158,44,22,ink,228);
  }
}
static int edge_bench(void) {
  CHECK(silent && lib.count)
  for (int i=0;i<500;i++) {
    art_poll();
    art_frame(i*20,0);
    if (mosaic(0,180,180)) break;
    usleep(10000);
  }
  CHECK(mosaic(0,180,180))
  const char *names[]={"corner","tilt","progress","grid"};
  for (int k=0;k<4;k++) {
    edge_scene(k,k==1?.84f:.37f);
    raw_frame(names[k]);
    int start=clock_ms(),worst=0;
    for (int i=0;i<180;i++) {
      int before=clock_ms();
      edge_scene(k,i/179.f);
      int cost=clock_ms()-before;
      if (cost>worst) worst=cost;
    }
    fprintf(stderr,"EDGE %s frames=180 ms=%d worst=%d\n",names[k],clock_ms()-start,worst);
  }
  fprintf(stderr,"EDGE PASS\n");
  return 0;
}
