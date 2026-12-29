#include <errno.h>
#include <limits.h>
#define STOCK_DB "/usr/data/fiio/db/song.db"
// Match directory components, not substrings in album names or filenames.
static int in_trash(const char *path) {
  for (const char *p = path; *p;) {
    const char *end = strchr(p, '/');
    if (!end) break;
    size_t n = end - p;
    if ((n == 8 && !strncasecmp(p, ".Trashes", n)) ||
        (n == 6 && !strncasecmp(p, ".Trash", n)) ||
        (n == 12 && !strncasecmp(p, "$RECYCLE.BIN", n)) ||
        (n > 7 && !strncasecmp(p, ".Trash-", 7) &&
         strspn(p + 7, "0123456789") == n - 7))
      return 1;
    p = end + 1;
  }
  return 0;
}
int progress_fd = -1;
static void report_progress(int processed, int total) {
  if (progress_fd < 0 || !total) return;
  // At most 101 one-byte messages, even for a very large library.
  unsigned char pct = (int64_t)processed * 100 / total;
  if (processed && pct == (int64_t)(processed - 1) * 100 / total) return;
  if (write(progress_fd, &pct, 1) != 1) progress_fd = -1;
}
static Library previous;
static int catalog(Library *);
static int reused, stock_count, missing, skipped;
static int by_path(const void *a, const void *b) { return strcmp(a, b); }
static void metadata(char *, char *);

// The only source of membership is SONG.PATH. Never enumerate music folders.
static int music_path(const char *s) {
  if (*s != '/' || strstr(s, "/../") || strstr(s, "/./") || strstr(s, "//"))
    return 0;
  const char *ext = strrchr(s, '.');
  return ext && ext > strrchr(s, '/') &&
         (!strcasecmp(ext, ".flac") || !strcasecmp(ext, ".mp3") ||
          !strcasecmp(ext, ".m4a"));
}
typedef struct {
  char *path;
  int track, disc;
  char credit[128];
} StockRow;
static StockRow *rows;
static int row_cmp(const void *path, const void *row) {
  return strcmp(path, ((const StockRow *)row)->path);
}
static void free_stock(void) {
  for (int i=0;i<stock_count;i++) free(rows[i].path);
  free(rows);
  rows=NULL;
  stock_count=0;
}
static void reconcile(StockRow *row, int verify) {
  char *path=row->path;
  Track *old = previous.total ? bsearch(path, previous.tracks, previous.total,
                                       sizeof(Track), by_path) : NULL;
  struct stat s;
  if (!old || verify) {
    if (lstat(path,&s) || !S_ISREG(s.st_mode)) {
      missing++;
      return;
    }
  }
  Track *t = &lib.tracks[lib.total];
  if (old && (!verify || (old->modified == s.st_mtime &&
                          old->bytes == (uint64_t)s.st_size))) {
    *t = *old;
    lib.total++;
    reused++;
  } else {
    int before = lib.total;
    metadata(path,strrchr(path,'.'));
    if (before == lib.total) { skipped++; return; }
    t->modified = s.st_mtime;
    t->bytes = s.st_size;
    identify(t);
    recover_title(t);
  }
  if (row->track>0 && row->track<1000) t->number=row->track;
  if (row->disc>0 && row->disc<100) t->disc=row->disc;
}
static int unhex(char *out, size_t cap, const char *hex) {
  static const char digits[]="0123456789ABCDEF";
  size_t n=strlen(hex);
  if (n%2 || n/2>=cap) return 0;
  for(size_t i=0;i<n;i+=2){
    const char *a=strchr(digits,hex[i]), *b=strchr(digits,hex[i+1]);
    if(!a || !b) return 0;
    out[i/2]=(a-digits)*16+(b-digits);
    if(!out[i/2]) return 0;
  }
  out[n/2]=0;
  return 1;
}
// Only constant, whitelisted SQL fragments go into the shell command.
// Optional firmware columns can be absent. Fail closed if SONG.PATH is absent.
static int load_stock(int verify) {
  const char *names[]={"PATH","TRACK","DISC","ALBUM_ARTIST","IS_CUE"};
  int has[5]={0};
  FILE *f=popen("sqlite3 -batch -noheader -readonly " STOCK_DB
                " 'PRAGMA table_info(SONG)'","r");
  if(!f) return SYNC_DB;
  char line[2700];
  while(fgets(line,sizeof line,f)){
    char *name=strchr(line,'|');
    if(!name) continue;
    char *end=strchr(++name,'|');
    if(!end) continue;
    *end=0;
    for(int k=0;k<5;k++) if(!strcasecmp(name,names[k])) has[k]=1;
  }
  int bad=ferror(f);
  if(pclose(f)||bad) return SYNC_DB;
  if(!has[0]) return SYNC_SCHEMA;
  char cmd[1152];
  snprintf(cmd,sizeof cmd,
    "sqlite3 -batch -noheader -readonly " STOCK_DB " \"SELECT "
    "max(CAST(coalesce(%s,0) AS INTEGER)),max(CAST(coalesce(%s,0) AS INTEGER)),"
    "hex(PATH),hex(substr(CAST(max(%s) AS BLOB),1,127)) FROM SONG "
    "WHERE PATH IS NOT NULL %s AND (lower(substr(PATH,-5))='.flac' OR "
    "lower(substr(PATH,-4)) IN ('.m4a','.mp3')) "
    "GROUP BY PATH COLLATE BINARY ORDER BY PATH COLLATE BINARY\"",
    has[1]?"TRACK":"0",has[2]?"DISC":"0",has[3]?"ALBUM_ARTIST":"NULL",
    has[4]?"AND coalesce(IS_CUE,0)=0":"");
  f=popen(cmd,"r");
  if(!f) return SYNC_DB;
  int capacity=0, failed=0;
  while(fgets(line,sizeof line,f)){
    if(failed) continue;
    if(!strchr(line,'\n')){
      int ch;
      while((ch=fgetc(f))!=EOF && ch!='\n'){}
      skipped++;
      continue;
    }
    int off=0;
    long long number,disc;
    if(sscanf(line,"%lld|%lld|%n",&number,&disc,&off)!=2||!off){
      failed=SYNC_SCHEMA; continue;
    }
    char *hex=line+off, *tag=strchr(hex,'|');
    if(!tag){failed=SYNC_SCHEMA;continue;}
    *tag++=0;
    tag[strcspn(tag,"\r\n")]=0;
    char path[sizeof ((Track *)0)->id];
    if(!unhex(path,sizeof path,hex)||!music_path(path)){skipped++;continue;}
    if (in_trash(path)) continue;
    if(stock_count==capacity){
      if(capacity>INT_MAX/2){failed=SYNC_MEMORY;continue;}
      int next=capacity?capacity*2:64;
      if((size_t)next>SIZE_MAX/sizeof *rows){failed=SYNC_MEMORY;continue;}
      StockRow *tmp=realloc(rows,(size_t)next*sizeof *rows);
      if(!tmp){failed=SYNC_MEMORY;continue;}
      capacity=next;rows=tmp;
    }
    StockRow *r=&rows[stock_count];
    r->path=strdup(path);
    if(!r->path){failed=SYNC_MEMORY;continue;}
    r->track=number>0&&number<1000?(int)number:0;
    r->disc=disc>0&&disc<100?(int)disc:0;
    if(!unhex(r->credit,sizeof r->credit,tag))r->credit[0]=0;
    stock_count++;
  }
  bad=ferror(f);
  if(pclose(f)||bad) return SYNC_DB;
  if(failed) return failed;
  if(!stock_count) return skipped?SYNC_EMPTY:0;
  lib.tracks=calloc(stock_count,sizeof *lib.tracks);
  if(!lib.tracks)return SYNC_MEMORY;
  report_progress(0, stock_count);
  for (int i = 0; i < stock_count; i++) {
    reconcile(rows + i, verify);
    report_progress(i + 1, stock_count);
  }
  if(!lib.total)return missing==stock_count?SYNC_MISSING:SYNC_EMPTY;
  return 0;
}
