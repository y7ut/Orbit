// In a fresh directory with no music/ and no catalog, use hard links as
// decoder fixtures. None of the files outside SONG may enter the catalog.
static void large_library(void) {
  assert(in_trash("/tmp/sdcard/.Trashes/501/03 song(1).flac"));
  assert(in_trash("/tmp/sdcard/$Recycle.Bin/1.mp3"));
  assert(in_trash("/tmp/sdcard/.trash-1000/1.mp3"));
  assert(in_trash("/tmp/sdcard/.Trash/files/1.mp3"));
  assert(!in_trash("/tmp/sdcard/.hidden/.Trashes Deluxe/1.mp3"));
  assert(!in_trash("/tmp/sdcard/Trash/.Trash-Jazz/1.mp3"));
  assert(!in_trash("/tmp/sdcard/.Trashes.flac"));
  assert(music_path("/song.FLAC") && music_path("/tmp/sdcard/中文/01.M4A"));
  assert(!music_path("/x/../y.mp3") && !music_path("a.mp3"));
  assert(!mkdir("fresh",0700) && !chdir("fresh"));
  assert(access("catalog",F_OK));
  assert(sync_music(0)==SYNC_DB && access("catalog",F_OK));
  assert(!system("sqlite3 fixture.db 'CREATE TABLE SONG(other)'"));
  assert(sync_music(0)==SYNC_SCHEMA && access("catalog",F_OK));
  assert(!system("sqlite3 fixture.db 'DROP TABLE SONG;CREATE TABLE SONG(path TEXT)'"));
  assert(!sync_music(0) && !catalog(&lib) && !lib.count && !lib.total);
  assert(!unlink("catalog"));
  char root[512];
  assert(getcwd(root,sizeof root));
  FILE *sql=fopen("fixture.sql","w");
  assert(sql);
  fputs("BEGIN;\n",sql);
  fixture("source.flac");
  fixture("unlisted.flac");
  assert(!mkdir(".Trashes",0700) && !mkdir(".Trashes/501",0700));
  for(int i=0;i<16;i++){
    char path[96];
    snprintf(path,sizeof path,".Trashes/501/%d (1).flac",i);
    assert(!link("source.flac",path));
    fprintf(sql,"INSERT INTO SONG VALUES('%s/%s');\n",root,path);
  }
  for(int i=0;i<650;i++) {
    char dir[128],path[200];
    snprintf(dir,sizeof dir,"%s%04d",i%2?"中文 唱片 ":"hidden.|",i);
    assert(!mkdir(dir,0700));
    for(int j=0;j<8;j++){
      snprintf(path,sizeof path,"%s/%d.flac",dir,j);
      assert(!link("source.flac",path));
      fprintf(sql,"INSERT INTO SONG VALUES('%s/%s');\n",root,path);
    }
  }
  fixture("bad-audio.mp3");
  fprintf(sql,"INSERT INTO SONG VALUES('%s/bad-audio.mp3'),('%s/stale.flac'),"
              "('%s/0.wav'),('/'||hex(zeroblob(2100))||'.mp3');COMMIT;",root,root,root);
  assert(!fclose(sql));
  assert(!system("sqlite3 fixture.db <fixture.sql"));
  int channel[2];
  assert(!pipe(channel));
  progress_fd=channel[1];
  assert(!sync_music(0) && !reused && missing==1 && skipped==2);
  close(channel[1]);progress_fd=-1;
  unsigned char steps[128];
  assert(read(channel[0],steps,sizeof steps)==101);
  close(channel[0]);
  for(int i=0;i<=100;i++)assert(steps[i]==i);
  assert(!access(".Trashes/501/15 (1).flac",F_OK));
  puts("PASS 16 trash files ignored, files intact, normal hidden paths allowed, progress 0..100");
  assert(!catalog(&lib) && lib.total==5200 && lib.count==650);
  for(int i=0;i<650;i++)assert(lib.albums[i].count==8);
  struct stat a,b;
  assert(!stat("catalog",&a) && !sync_music(0) && reused==5200 &&
         !stat("catalog",&b) && a.st_ino==b.st_ino);
  assert(!mkdir("catalog.tmp",0700));
  char cmd[800];
  snprintf(cmd,sizeof cmd,
    "sqlite3 fixture.db \"INSERT INTO SONG VALUES('%s/source.flac')\"",root);
  assert(!system(cmd));
  assert(sync_music(0)==SYNC_WRITE && !catalog(&lib) && lib.total==5200);
  assert(!rmdir("catalog.tmp"));
  assert(!sync_music(0) && lib.total==5201 && reused==5200 && lib.count==651);
  assert(!system("sqlite3 fixture.db \"DELETE FROM SONG WHERE path LIKE '%/source.flac'\""));
  assert(!sync_music(0) && lib.total==5200 && lib.count==650);
  assert(!truncate("catalog",15));
  assert(catalog(&lib)==SYNC_READ && lib.total==5200);
  assert(!sync_music(0) && !reused && !catalog(&lib) && lib.total==5200);
  assert(!system("sqlite3 fixture.db 'DELETE FROM SONG'"));
  assert(!sync_music(0) && !catalog(&lib) && !lib.total && !lib.count);
  puts("PASS fresh install without music/, PATH-only schema, empty DB, 5200 tracks / 650 albums, 5200 reused, changed DB, corrupt index rebuild, rollback on write failure, skip invalid rows and unlisted files");
  assert(!system("sqlite3 fixture.db \"INSERT INTO SONG VALUES('/tmp/sdcard/.Trashes/501/deleted.flac')\""));
  assert(!index_music() && !catalog(&lib) && !lib.count);
  puts("PASS trash-only database becomes empty");
  free_library(&lib);
}
