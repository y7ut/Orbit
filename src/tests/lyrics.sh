#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
sed '/^#include "art.inc"/,$d' draw.c | sed 's@/usr/project/config/fonts/SourceHanSans-Regular.ttc@/System/Library/Fonts/STHeiti Medium.ttc@'
sed -n '/^int lyric_layout(/,/^}/p' draw.c
cat <<'C'
#include <assert.h>
#include <png.h>
Library lib;
atomic_int elapsed;
int silent=1;
static int now;
C
sed -n '/^static int clamp(/p; /^  int at;$/,/^static void load_lyrics(/p' ui.c | sed '/^  int at;$/i\
typedef struct {
 /^static void load_lyrics(/d'
cat <<'C'
static void frame(int ms) {
  elapsed = ms;
  now += 250;
  for(int k=0;k<SIZE*SIZE;k++)screen[k]=paper;
  draw_lyrics(0);
}
static unsigned char rgb[360][1080][3];
static Color before[SIZE*SIZE];
static void preview(void) {
  const char *sample="[00:01.00]风从窗台经过\n[00:04.00]把暮色吹进小巷\n[00:07.00]我听见远处的海浪\n[00:11.00]一声一声\n[00:14.00]轻轻拍着月光"; strcpy(lrc,sample);
  parse_lines();
  if (getenv("ORBIT_PREVIEW")) {
    FILE *f=fopen(getenv("ORBIT_PREVIEW"),"wb");assert(f);
    for(int i=0;i<160;i++){
      now+=50;
      elapsed=6500+50*i;
      for(int k=0;k<SIZE*SIZE;k++)screen[k]=paper;
      draw_lyrics(0);
      for(int y=0;y<360;y++)for(int x=0;x<360;x++){
        Color c=(x-180)*(x-180)+(y-180)*(y-180)<180*180?screen[y*360+x]:0x08090d;
        for(int k=0;k<3;k++)rgb[0][x][k]=c>>(16-8*k);
        if(x==359)assert(fwrite(rgb[0],3,360,f)==360);
      }
    }
    assert(!fclose(f));
    strcpy(lrc,sample); parse_lines();
  }
  for(int n=0;n<3;n++){
    frame(7800+1200*n);
    assert(lyric_width&&lyric_rows==1);
    for(int y=0;y<360;y++)for(int x=0;x<360;x++){
      Color c=(x-180)*(x-180)+(y-180)*(y-180)<180*180?screen[y*360+x]:0x08090d;
      for(int k=0;k<3;k++)rgb[y][360*n+x][k]=c>>(16-8*k);
    }
  }
  png_image img={0};
  img.version=PNG_IMAGE_VERSION;
  img.width=1080; img.height=360; img.format=PNG_FORMAT_RGB;
  assert(png_image_write_to_file(&img,"lyrics-preview.png",0,rgb,0,NULL));
}
int main(void){
  assert(!init_font());
  assert(units("风  雨")==20 && units("wind,")==12);
  strcpy(lrc,"[00:00]甲乙丙丁戊己\n[00:03]甲乙丙丁戊己\n[00:06]甲乙丙丁戊己\n[00:09]甲乙丙丁\n[00:21]尾句");
  parse_lines();
  assert(sung_ms[0]==2580 && sung_ms[3]==2900 && !sung_ms[4]);
  frame(12000);assert(lyric_index==3&&!sweeping);
  frame(20800);assert(lyric_index==3);
  frame(21000);assert(lyric_index==4);
  strcpy(lrc,"[00:00]短句\n[00:01.50]长句\n[00:07.50]结束");
  parse_lines();assert(sung_ms[0]==1350 && sung_ms[1]==4800);
  puts("PASS breath, local tempo, long break cap, timestamp boundaries");
  strcpy(lrc,"[00:02.00]星光落在海岸的另一边，风把所有没说完的话都带回了夏天\n[00:08.00]尾句");
  parse_lines();
  for(int theme=0;theme<2;theme++){
    paper=theme?0xfaf5df:0x212535;
    ink=theme?0x141415:0xfffdf9;
    frame(0);assert(!sweeping&&lyric_rows>1&&lyric_width);
    memcpy(before,screen,sizeof screen);
    frame(2000);assert(!memcmp(before,screen,sizeof screen));
    int changed=0;
    for(int ms=2100;ms<8000;ms+=100){
      frame(ms);
      for(int k=0;k<360*360;k++){
        if(screen[k]==before[k])continue;
        changed++;
        assert(theme?screen[k]<before[k]:screen[k]>before[k]);
      }
      memcpy(before,screen,sizeof screen);
      frame(ms);
      assert(!memcmp(before,screen,sizeof screen));
    }
    assert(changed>1000);
    frame(8000);assert(lyric_index==1&&!sweeping&&!lyric_width);
    frame(4000);assert(lyric_index==0&&sweeping);
    memcpy(before,screen,sizeof screen);frame(6000);
    assert(memcmp(before,screen,sizeof screen));
    frame(4000);assert(!memcmp(before,screen,sizeof screen));
  }
  strcpy(lrc,"[00:01.00]First\n[00:01.00]Second\n[00:03.00]Third");
  parse_lines();frame(1000);assert(lyric_index==1&&sweeping);
  strcpy(lrc,"[00:00.00]");
  for(int i=0;i<100;i++)strcat(lrc,"very long ");
  strcat(lrc,"\n[00:30.00]Next");
  parse_lines();frame(2000);assert(!lyric_width&&text_wake);
  paper=0x23334a;ink=0xfffdf9;preview();
  puts("PASS lyric masks, dark/light monotonic sweep, pause, seek, wrapped text, duplicate timestamps, last line and overflow");
}
C
} > "$tmp/check.c"
clang -O1 -fsanitize=address,undefined -I. -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" "$tmp/check.c" $(pkg-config --cflags --libs freetype2 libpng) -o "$tmp/test"
if test "${1:-}" = --preview; then
  ORBIT_PREVIEW="$tmp/frames.rgb" "$tmp/test"
  ffmpeg -loglevel error -y -f rawvideo -pixel_format rgb24 -video_size 360x360 -framerate 20 -i "$tmp/frames.rgb" -filter_complex "split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none" -loop 0 lyrics-preview.gif
else
  "$tmp/test"
fi
