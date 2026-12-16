#ifndef CASTRACK_GAME_H
#define CASTRACK_GAME_H
#include "records.h"
#include "render.h"
#include "platform.h"
#include "performance.h"

enum {
    K_LEFT=LEFT,K_RIGHT=RIGHT,K_UP=GAS,K_DOWN=BRAKE,K_ALPHA=DRIFT,
    K_OK=1<<5,K_BACK=1<<6,K_F1=1<<7,K_F2=1<<8,K_F3=1<<9,K_F4=1<<10,
    K_F5=1<<11,K_F6=1<<12,K_MENU=1<<13,K_SHIFT=1<<14,K_DEL=1<<15,
    K_OPTN=1<<16,K_VARS=1<<17
};
typedef enum {
    HOME,PLAY,PAUSE,RESULTS,RECORDS,SETUP,CLOCK_MENU,CONFIRM,HELP,GARAGE,REPLAY,
    SPEED_TEST,TEST_RUN,FAULT,UNSAVED,QUIT
} Page;

enum { FINISH_TICKS=112, NOTICE_GHOST=1, NOTICE_CAMERA=2, NOTICE_THROTTLE=3 };

typedef struct {
    Page page,caller;
    Book book;
    Race run;
    Rival rival;
    int rival_hidden;
    int rank,previous,delta[STAGES];
    int tab,part,goals,rival_splits,cursor,clock,proposal;
    int age,dirty,save_warning,recovered,paint_before,gt_before,rotation,fps;
    int new_track,flash,notice,dirty_screen,replay_halt,quick,waiting;
    int replay_camera,replay_clean,replay_slow,replay_remainder,replay_night;
    int pace[MAX_SAMPLES+1];
    int warning_clock,launch_cpl;
    ClockState ability;
    Page clock_origin,bench_origin;
    Detail adaptive;
    Meter meter;
    int bench_ultra;
    SpeedResult results[2][CLOCKS];
} Game;

static inline int show_rival(const Game *g) {
    return g->rival.path.medal ? !g->rival_hidden : g->book.options.ghost;
}

int game_detail(const Game *g);
int pace_delta(const Game *g);
const Course *selected(const Game *g);
const Board *scores(const Game *g);
void game_init(Game *g);
void game_tick(Game *g,int ticks,unsigned held,unsigned pressed);
void game_draw(const Game *g);
void game_exit(Game *g);
#endif
