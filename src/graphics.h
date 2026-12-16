#ifndef CASTRACK_GRAPHICS_H
#define CASTRACK_GRAPHICS_H
#include <stdint.h>
#include "course.h"

enum { W=396, H=224, SKY_W=1344, SKY_H=350, SKY_ZERO=184 };
typedef uint16_t Ink;
typedef struct {int x,y;} Pt;
typedef struct {int x,y,z;} Vec;
/* Screen-space horizon and its Q12 slope for a banked road panel. */
typedef struct { int horizon,bank,night; } Reflection;
typedef struct { int16_t lo,hi; } Span;
typedef struct { Span row[H]; } RoadMask;
typedef struct {uint16_t end; Ink col;} Run;
typedef struct {const Run *run; const uint16_t *lines; Pt sun;} Sky;
typedef struct {
    uint32_t start;
    int8_t x,y,w,h,adv;
    uint16_t first,count;
} Glyph;
typedef struct { uint16_t index,alpha; } Stamp;
typedef struct { const Glyph *glyph; const uint8_t *data; int size; const Stamp *stamp; } Font;

extern Ink *screen;
extern const Sky skies[2*COURSES];
extern const Font small, label, body, numerals, subhead, headline, logo, jumbo;
extern const int16_t waves[1024];
extern const uint32_t reciprocals[4097];
#define RGB(c) (Ink)((((c)>>8)&0xf800)|(((c)>>5)&0x7e0)|(((c)>>3)&31))
#define WHITE RGB(0xfffef5)
#define BLACK RGB(0x0c1628)
#define NAVY RGB(0x122744)
#define INK RGB(0x0c1a32)
#define SHADOW RGB(0x081125)
#define MUTED RGB(0xaec2d9)
#define ORANGE RGB(0xff542f)
#define GOLD RGB(0xffcb48)
#define MINT RGB(0x58f5d3)
#define SILVER RGB(0xd9e5f4)
#define BRONZE RGB(0xff9964)

static inline Ink rival_color(int medal) {
    return medal==1?GOLD:medal==2?SILVER:medal==3?BRONZE:MINT;
}

static inline int sinq(int angle) { return waves[((unsigned)angle>>6)&1023]; }
static inline int cosq(int angle) { return sinq(angle+16384); }
static inline Ink blend(Ink a, Ink b, unsigned t) {
    /* 0..32 mix. Pack the red/blue and green into non-overlapping lanes. */
    uint32_t x=(a | ((uint32_t)a<<16)) & 0x07e0f81fu;
    uint32_t y=(b | ((uint32_t)b<<16)) & 0x07e0f81fu;
    x=(x+(((y-x)*t)>>5))&0x07e0f81fu;
    return (Ink)(x | (x>>16));
}
static inline void point(int x,int y,Ink c) {
    if((unsigned)x<W && (unsigned)y<H) screen[y*W+x]=c;
}

void bind_frame(Ink *frame);
void span(int y,int x1,int x2,Ink col);
void box(int x,int y,int w,int h,Ink col);
void veil(int x,int y,int w,int h,Ink col,int alpha);
void smooth_line(Pt a,Pt b,Ink c);
void line(int x,int y,int a,int b,Ink col);
void disc(int x,int y,int r,Ink col);
void poly(const Pt *xy,int n,Ink col);
void mask_extend(RoadMask *mask,const Pt *xy,int n);
void shadow_poly(const Pt *xy,int n,Ink col,const RoadMask *mask);
void gloss(const Pt *xy,int n,Ink col,const Reflection *plane);
void tri(Pt a,Pt b,Pt c,Ink col);
void quad(Pt a,Pt b,Pt c,Pt d,Ink col);
void slant(int x,int y,int w,int h,int step,Ink col);
void loop_sky(int theme,int yaw,int horizon,int pitch,int focal);
void panorama(int theme,int yaw,int horizon,int reflective);
void print_at(const Font *font,int x,int y,Ink col,const char *str);
int measure(const Font *font,const char *str);
void panel_number(const Font *f,int x,int y,Ink ink,Ink back,const char *s,int tabular);
void centered(const Font *font,int x,int y,Ink col,const char *str);
void aligned(const Font *font,int x,int y,Ink col,const char *str);
void number(char *dst,unsigned n,int digits);
void duration(char *dst,int ticks);
#endif
