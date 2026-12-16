#ifndef CASTRACK_UI_H
#define CASTRACK_UI_H
#include "game.h"

#define PANEL RGB(0x132643)
#define ROW RGB(0x192f4e)
#define RULE RGB(0x304864)
#define LAVENDER RGB(0xb69aff)
#define CORAL RGB(0xff6942)
#define BOOST_PINK RGB(0xff89e3)

extern const Ink metal[4];
extern const char *const award[4];
extern const char *const cameras[CAMERAS];

void chevron(int x,int y,int dir,int size,Ink ink);
void flag(int x,int y,int size,Ink col);
void rosette(int x,int y,int rank);
void stopwatch(int x,int y,Ink col,Ink bg);
void map(const Course *c,int x,int y,int size,int d);
void map_ghost(const Course *c,int x,int y,int size,int d,int rival,Ink color);
void time_text(const Font *f,int x,int y,Ink ink,int time);
void diff_text(const Font *f,int right,int y,int delta);
void heading(const char *title,const char *context);
void footer(void);
void keycap(int x,int y,const char *key,Ink bg,Ink ink);
void action(int x,int w,const char *key,const char *title);
void primary(int w,const char *key,const char *title);
void alert(const Game *g);
void draw_hud(const Game *g);
void draw_menus(const Game *g);
#endif
