// The filename is stable. Only the header describes the private record layout.
#define CATALOG "catalog"
typedef struct {
  uint32_t magic, record_size, count, total;
} CatalogHeader;
#define CATALOG_MAGIC 0x4f524201u
static int album_storage(Library *l) {
  if (!l->count) return 0;
  l->albums = calloc(l->count, sizeof *l->albums);
  l->credit = calloc(l->count, sizeof *l->credit);
  return l->albums && l->credit ? 0 : SYNC_MEMORY;
}
static int catalog(Library *out) {
  FILE *f = fopen(CATALOG,"rb");
  if (!f) return SYNC_READ;
  Library l = {0};
  CatalogHeader h;
  struct stat st;
  int rc = SYNC_READ;
  if (fstat(fileno(f), &st) || fread(&h,sizeof h,1,f)!=1 ||
      h.magic!=CATALOG_MAGIC || h.record_size!=sizeof(Track) ||
      h.count>h.total || h.total>INT_MAX || (!h.count && h.total) ||
      (uint64_t)st.st_size != sizeof h + (uint64_t)h.total*sizeof(Track) +
      (uint64_t)h.count*(sizeof(Album)+sizeof *l.credit)) goto done;
  l.total=h.total;
  l.count=h.count;
  if(l.total) {
    l.tracks=calloc(l.total,sizeof *l.tracks);
    if(!l.tracks || album_storage(&l)){rc=SYNC_MEMORY;goto done;}
    if(fread(l.albums,sizeof *l.albums,h.count,f)!=h.count ||
       fread(l.credit,sizeof *l.credit,h.count,f)!=h.count ||
       fread(l.tracks,sizeof *l.tracks,h.total,f)!=h.total) goto done;
  }
  int j=0;
  for(int a=0;a<l.count;a++){
    Album *b=l.albums+a;
    if(b->first!=j || b->count<1 || b->count>l.total-j ||
       b->art[47] || strlen(b->art)!=25 || strncmp(b->art,"art03/",6) ||
       strspn(b->art+6,"0123456789abcdef")!=16 || strcmp(b->art+22,".o3"))goto done;
    j+=b->count;
    l.credit[a][127]=0;
  }
  if(j!=l.total)goto done;
  for(int i=0;i<j;i++){
    Track *t=l.tracks+i;
    if(t->id[sizeof t->id-1] || !music_path(t->id) ||
       t->seconds<1 || t->seconds>=86400 || t->rate<44100 || t->rate>192000)
      goto done;
    t->album[159]=t->title[159]=t->artist[127]=t->year[15]=t->format[7]=0;
  }
  free_library(out);
  *out=l;
  rc=0;
done:
  if(rc)free_library(&l);
  fclose(f);
  return rc;
}
static int publish(void){
  CatalogHeader h={CATALOG_MAGIC,sizeof(Track),lib.count,lib.total};
  FILE *f=fopen(CATALOG ".tmp","wb");
  if(!f)return SYNC_WRITE;
  int ok=fwrite(&h,sizeof h,1,f)==1;
  if(lib.total)
    ok=ok && fwrite(lib.albums,sizeof *lib.albums,h.count,f)==h.count &&
       fwrite(lib.credit,sizeof *lib.credit,h.count,f)==h.count &&
       fwrite(lib.tracks,sizeof *lib.tracks,h.total,f)==h.total;
  if(fclose(f)||!ok||rename(CATALOG ".tmp",CATALOG)){
    unlink(CATALOG ".tmp");
    return SYNC_WRITE;
  }
  return 0;
}
static void art_key(Album *a, Track *t){
  uint64_t hash=1469598103934665603ULL;
  for(unsigned char *p=(void*)t->id;*p;p++)
    hash=(hash^*p)*1099511628211ULL;
  hash^=t->bytes^((uint64_t)t->modified<<32);
  // Match the sidecars (including a disc's parent) that artwork() can use.
  char dir[800];
  strcpy(dir,t->id);
  *strrchr(dir,'/')=0;
  const char *leaf=strrchr(dir,'/');
  leaf=leaf ? leaf+1 : dir;
  int disc=!strncasecmp(leaf,"CD",2) || !strncasecmp(leaf,"Disc",4);
  for(int level=0;level<=disc;level++){
    if(level){
      char *slash=strrchr(dir,'/');
      if(!slash || slash-dir<=17) break;
      *slash=0;
    }
    for(int i=0;art_names[i];i++){
      char path[840];
      struct stat st;
      snprintf(path,sizeof path,"%s/%s",dir,art_names[i]);
      if(!stat(path,&st)){
        hash=(hash^(1+level*16+i))*1099511628211ULL;
        hash=(hash^st.st_size^((uint64_t)st.st_mtime<<32))*1099511628211ULL;
      }
    }
  }
  snprintf(a->art,sizeof a->art,"art03/%016llx.o3",(unsigned long long)hash);
}
int sync_music(int verify){
  free_library(&lib);
  reused=missing=skipped=0;
  nice(6);
  int rc=catalog(&previous);
  if(rc==SYNC_MEMORY)return rc;
  if(previous.total)qsort(previous.tracks,previous.total,sizeof(Track),by_path);
  rc=load_stock(verify);
  fprintf(stderr,"stock=%d reused=%d decoded=%d missing=%d skipped=%d rc=%d\n",
    stock_count,reused,lib.total-reused,missing,skipped,rc);
  if(rc)goto done;
  if(lib.total)qsort(lib.tracks,lib.total,sizeof(Track),compare);
  int same=previous.total==lib.total && reused==lib.total && lib.total;
  if(same){
    qsort(previous.tracks,previous.total,sizeof(Track),compare);
    same=!memcmp(lib.tracks,previous.tracks,lib.total*sizeof(Track));
  }
  free(previous.tracks);
  previous.tracks=NULL;
  for(int i=0;i<lib.total;i++)
    if(!i||group(lib.tracks+i,lib.tracks+i-1))lib.count++;
  rc=album_storage(&lib);
  if(rc)goto done;
  same=same && previous.count==lib.count;
  int a=-1;
  for(int i=0;i<lib.total;i++){
    Track *t=lib.tracks+i;
    if(!i||group(t,t-1)){
      Album *b=lib.albums+(++a);
      b->first=i;
      if(same&&!verify)strcpy(b->art,previous.albums[a].art);
      else art_key(b,t);
    }
    lib.albums[a].count++;
    if(!lib.credit[a][0]){
      StockRow *row=bsearch(t->id,rows,stock_count,sizeof *rows,row_cmp);
      if(row)strcpy(lib.credit[a],row->credit);
    }
  }
  fprintf(stderr,"tracks=%d albums=%d\n",lib.total,lib.count);
  if(!same || memcmp(lib.credit,previous.credit,lib.count*sizeof *lib.credit) ||
     memcmp(lib.albums,previous.albums,lib.count*sizeof *lib.albums))
    rc=publish();
done:
  free_stock();
  free_library(&previous);
  if(rc)free_library(&lib);
  return rc;
}
int index_music(void){return sync_music(1);}
