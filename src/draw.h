#pragma once
#include "orbit.h"
typedef uint32_t Color;
extern Color screen[360 * 360];
int init_font(void);
void label(int x, int y, int width, int size, int align, int alpha,
           const char *fmt, ...);
extern Color ink, paper;
int custom_sleeve(const MixCover *, int, int, int, float, int, int);
// 1 ready, 0 absent or rejected, -1 pending.
int prime_custom(const MixCover *);
void custom_background(const MixCover *, int, const MixCover *, int, float);
void background(int album);
void queue_icon(int x, int y);
void chevron(int x, int y, int alpha);
void cover(int album, int x, int y, int size, float angle, int alpha,
           int radius);
void pill(int x, int y, int w, int h, int r, Color color, int alpha);
void volume_overlay(int value, int limit);
void dial(float fraction);
void transport(int playing, int pressed);
void capsule(int x, int y, int w, int h, int pressed, int primary);
void order_icon(int order, int y);

extern atomic_int limit_mb, used_kb, free_mb, cache_error, cache_busy;
void art_start(void);
void art_stop(void);
int art_poll(void);
void art_frame(int, int);
void manage_art(int);
void wall_background(int, int, float);
void collage(const int *,int,int,int,int,float,int,int);
void wall_cover(int, int, int, int, float, int, int);
extern int text_wake;
void reset_text(void);
void focus_label(int, int, int, int, int, int, const char *, int, int, int);
int lyric_layout(const char *text, int offsets[5], int *size);
void orbit_meter(float turns, int opacity);
void warm_squares(void);
void prime_square(int);
int mosaic(int album, int x, int y);
void shade_wall(void);
int prepare_highlight(const char *, const int [5], int, int);
void highlight_row(int row, int y, int edge);

void menu_fade(int offset);

extern unsigned art_hits, art_reads;
void prime_art(const int *, int);
