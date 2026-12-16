#include "game.h"
#include <string.h>

const Course *selected(const Game *g) { return &courses[g->book.options.track]; }
const Board *scores(const Game *g) { return &g->book.boards[g->book.options.track]; }
int game_detail(const Game *g) {
    if(g->page==TEST_RUN) return g->bench_ultra?ULTRA:FULL;
    int level=g->book.options.detail;
    if(level==DETAIL_AUTO) return g->adaptive.level;
    return level==DETAIL_ULTRA?ULTRA:imin(FULL,level);
}
static void page(Game *g,Page p) { g->page=p; g->age=0; g->dirty_screen=1; }
static void open_bench(Game *g) {
    g->bench_origin=g->page;
    g->bench_ultra=g->book.options.detail==DETAIL_ULTRA;
    page(g,SPEED_TEST);
}
static int wrap(int index,int delta,int n) { return (index+delta+n)%n; }

void game_init(Game *g) {
    memset(g,0,sizeof(*g));
    g->recovered=records_load(&g->book);
    g->adaptive.level=2;
    page(g,HOME);
}

static void save(Game *g) {
    if(!g->dirty) return;
    if(!clock_leave()) { page(g,FAULT); return; }
    g->save_warning=!records_save(&g->book);
    g->dirty=g->save_warning;
    g->recovered=0;
    g->dirty_screen=1;
}
void game_exit(Game *g) {
    if(!clock_leave()) { page(g,FAULT); return; }
    if(g->page==GARAGE) {
        g->book.options.paint=g->paint_before;
        g->book.options.gt=g->gt_before;
    }
    save(g);
    page(g,g->dirty ? UNSAVED : QUIT);
}
static void enter_setup(Game *g,Page caller) {
    g->cursor=0;
    g->caller=caller;
    page(g,SETUP);
}
static void open_times(Game *g) {
    g->tab=0;
    g->part=0;
    g->goals=0;
    g->rival_splits=0;
    page(g,RECORDS);
}
static void change_track(Game *g,int delta) {
    Options *opts=&g->book.options;
    opts->track=wrap(opts->track,delta,COURSES);
    g->dirty=1;
    g->part=0;
    g->new_track=delta;
    g->age=0;
    g->dirty_screen=1;
}
static void pick_clock(Game *g) {
    g->clock_origin=g->page;
    g->proposal=g->clock;
    g->ability=clock_probe();
    g->launch_cpl=g->ability==CLOCK_OK?clock_panel():0;
    g->warning_clock=0;
    page(g,CLOCK_MENU);
}
static int engage(Game *g) {
    if(!clock_race(g->clock)) {
        g->clock=0;
        if(!clock_leave()) { page(g,FAULT); return 0; }
        if(g->page!=SPEED_TEST) g->caller=g->page==PAUSE?PAUSE:HOME;
        g->clock_origin=g->page==SPEED_TEST?SPEED_TEST:SETUP;
        g->ability=clock_probe();
        g->warning_clock=1; g->proposal=0;
        page(g,CLOCK_MENU);
        return 0;
    }
    return 1;
}

static void set_rival(Game *g,int tier) {
    if(tier) g->rival=rivals[g->book.options.track][tier-1];
    else {
        const Board *b=scores(g);
        g->rival.path=saved_path(&b->best);
        memcpy(g->rival.splits,b->splits,sizeof(b->splits));
    }
}

/* Index the first crossing of each 4 m marker in the chosen replay. A reset
   moves the ghost backwards and must not be treated as a flying lap. */
static void index_pace(Game *g) {
    const GhostPath *tr=&g->rival.path;
    int next=1,finish=selected(g)->count;
    g->pace[0]=0;
    if(!tr->n) return;
    for(int i=1;i<tr->n && next<finish;i++) {
        const Sample *a=&tr->frame[i-1],*b=a+1;
        if(b->distance<=a->distance || ((a->event^b->event)&7)) continue;
        int first=(i-1)*tr->step,span=imin(tr->step,tr->duration-first);
        while(next<finish && next*(STEP/tr->unit)<=b->distance) {
            int pos=imax(0,next*(STEP/tr->unit)-a->distance);
            int gap=b->distance-a->distance;
            g->pace[next++]=first+(pos*span+gap/2)/gap;
        }
    }
    while(next<=finish) g->pace[next++]=tr->duration;
}

int pace_delta(const Game *g) {
    int d=distance(&g->run);
    if(d>=g->run.course->count*STEP) return g->run.time-g->pace[g->run.course->count];
    const int *t=g->pace+(d>>10);
    return g->run.time-mix(t[0],t[1],d&1023);
}

static void start(Game *g,int quick) {
    if(!engage(g)) return;
    int tier=quick?g->rival.path.medal:g->page==RECORDS?g->goals:0;
    set_rival(g,tier);
    if(!quick) g->rival_hidden=0;
    g->adaptive=(Detail){.level=2};
    race_init(&g->run,selected(g));
    index_pace(g);
    if(quick) g->run.countdown=HZ;
    g->quick=quick;
    g->waiting=0;
    g->flash=0;
    page(g,PLAY);
}
static void finish(Game *g) {
    if(!clock_leave()) { page(g,FAULT); return; }
    g->previous=g->rival.path.duration;
    for(int i=0;i<STAGES;i++) g->delta[i]=g->run.splits[i]-(int)g->rival.splits[i];
    g->rank=records_add(&g->book,g->book.options.track,&g->run,today());
    g->dirty=1;
    page(g,RESULTS);
    save(g);
}

static void option(Game *g,int delta) {
    Options *o=&g->book.options;
    switch(g->cursor) {
    case 0:
        pick_clock(g);
        return;
    case 1: o->detail=wrap(o->detail,delta,DETAILS); g->adaptive=(Detail){.level=2}; break;
    case 2: o->camera=wrap(o->camera,delta,CAMERAS); break;
    case 3: o->auto_gas^=1; break;
    case 4: o->ghost^=1; break;
    case 5: o->show_fps^=1; break;
    case 6: o->night^=1; break;
    }
    g->dirty=1;
}

static void playback(Game *g,int ticks) {
    Race *r=&g->run;
    const GhostPath *path=&g->rival.path;
    int t=imin(path->duration,r->time+ticks);
    if(t>=path->duration) { page(g,RECORDS); return; }
    GhostPose ghost,prev;
    if(!ghost_pose(path,t,&ghost)) {
        r->time=t;
        return;
    }
    int d=ghost.dist;
    const Slice *s=&selected(g)->path[d>>10];
    r->time=t;
    r->progress=d*128;
    r->lateral=ghost.x*128;
    r->height=(surface(r->course,d,ghost.x)+ghost.lift)*128;
    r->yaw=ghost.yaw;
    r->airborne=ghost.lift>10;
    r->roll=s->bank;
    r->pitch=s->grade;
    if(ghost_pose(path,imax(0,t-16),&prev)) {
        r->speed=iclamp((d-prev.dist)*8,0,92*256);
        if(r->airborne) r->pitch=iclamp((ghost.lift-prev.lift)*2,-1000,1000);
    }
    r->steer=iclamp(ghost.yaw/3,-1024,1024);
    r->wheel=(d*90)&65535;
    r->twist=ghost.twist;
    r->braking=ghost.action==BRAKING;
    r->drifting=ghost.action==SLIDING;
    r->nitro=ghost.action==BOOSTING;
    r->boost=ghost.boost || (!ghost.skin && r->speed>68*256);
    r->gate=0;
    while(r->gate<CHECKS && t>=(int)g->rival.splits[r->gate]) r->gate++;
}

void game_tick(Game *g,int ticks,unsigned held,unsigned pressed) {
    int dir=!!(pressed&K_RIGHT)-!!(pressed&K_LEFT);
    int vert=!!(pressed&K_DOWN)-!!(pressed&K_UP);
    Options *o=&g->book.options;
    g->age=imin(1000000,g->age+ticks);
    if(pressed) g->dirty_screen=1;
    if((pressed&K_MENU) && g->page!=UNSAVED && g->page!=FAULT) { game_exit(g); return; }
    switch(g->page) {
    case HOME:
        if(dir || vert) change_track(g,dir?dir:vert);
        else if(pressed&(K_OK|K_F6)) start(g,0);
        else if(pressed&K_F1) open_times(g);
        else if(pressed&K_ALPHA) { o->night^=1; g->dirty=1; }
        else if(pressed&K_F2) {
            g->rotation=-8800;
            g->paint_before=o->paint;
            g->gt_before=o->gt;
            page(g,GARAGE);
        }
        else if(pressed&K_F3) enter_setup(g,HOME);
        else if(pressed&K_F4) { g->caller=HOME; page(g,HELP); }
        else if(pressed&K_BACK) game_exit(g);
        else if((pressed&K_F5) && g->save_warning) save(g);
        else if(pressed&K_F5) open_bench(g);
        if(g->new_track) {
            g->dirty_screen=1;
            if(g->age>=28) g->new_track=0;
        }
        break;
    case PLAY: {
        if((pressed&K_BACK) || ticks>4*HZ) {
            /* No simulation catch-up after an external clock discontinuity. */
            page(g,clock_leave()?PAUSE:FAULT);
            break;
        }
        if(pressed&(K_F1|K_DEL)) { start(g,1); break; }
        if(!g->waiting && o->detail==DETAIL_AUTO) detail_step(&g->adaptive,ticks);
        if((pressed&K_F2) && g->run.time) race_recover(&g->run);
        if(pressed&K_F3) {
            o->camera=wrap(o->camera,1,CAMERAS); g->dirty=1;
            g->notice=NOTICE_CAMERA; g->flash=94;
        }
        if(pressed&K_F4) {
            if(g->rival.path.medal) g->rival_hidden^=1;
            else { o->ghost^=1; g->dirty=1; }
            g->notice=NOTICE_GHOST; g->flash=110;
        }
        if(pressed&K_F5) { o->show_fps^=1; g->dirty=1; }
        if(pressed&K_F6) {
            o->auto_gas^=1; g->dirty=1;
            g->notice=NOTICE_THROTTLE; g->flash=g->run.time ? 126 : 0;
        }
        g->flash=imax(0,g->flash-ticks);
        unsigned keys=held|pressed;
        unsigned input=keys&(K_LEFT|K_RIGHT|K_UP|K_DOWN|K_ALPHA);
        if(o->auto_gas || (keys&(K_OK|K_OPTN))) input|=GAS;
        if(keys&K_SHIFT) input|=BRAKE;
        if(keys&K_VARS) input|=NITRO;
        /* Let the player get their hands in position at the lights. Once
           launched, no coasting, braking or recovery can stop the clock. */
        if(!g->run.time && (!(input&GAS) || (input&BRAKE))) {
            if(ticks>=g->run.countdown && !g->waiting) {
                g->waiting=1;
                g->dirty_screen=1;
            }
            if(!g->run.countdown) {
                if(g->age>=33*HZ) page(g,clock_leave()?PAUSE:FAULT);
                break;
            }
            ticks=imin(ticks,g->run.countdown);
        } else g->waiting=0;
        for(int i=0;i<ticks && !complete(&g->run);i++) race_step(&g->run,input);
        g->dirty_screen=1;
        if(complete(&g->run)) finish(g);
        else if(g->run.time>=MAX_TIME) page(g,clock_leave()?PAUSE:FAULT);
        break;
    }
    case PAUSE:
        if(pressed&(K_OK|K_BACK)) {
            if(g->run.time>=MAX_TIME) start(g,1);
            else if(engage(g)) page(g,PLAY);
        }
        else if(pressed&K_F1) start(g,1);
        else if(pressed&K_F2) { page(g,HOME); save(g); }
        else if(pressed&K_F3) enter_setup(g,PAUSE);
        else if(pressed&K_F4) { g->caller=PAUSE; page(g,HELP); }
        break;
    case RESULTS:
        if(g->age-ticks<FINISH_TICKS) g->dirty_screen=1;
        if(pressed&(K_OK|K_F6)) start(g,1);
        else if(pressed&K_F1) open_times(g);
        else if(pressed&K_F2) { change_track(g,1); page(g,HOME); }
        else if(pressed&K_BACK) page(g,HOME);
        else if(pressed&K_F5) save(g);
        break;
    case RECORDS:
        if(pressed&K_BACK) {
            if(g->goals) g->goals=0;
            else page(g,HOME);
        }
        else if(dir) change_track(g,dir);
        else if(vert && g->goals) g->goals=1+wrap(g->goals-1,vert,3);
        else if(vert && scores(g)->finishes>5) g->part^=1;
        else if(pressed&K_F1) {
            if(g->goals) g->rival_splits^=1;
            else { g->tab^=1; g->part=0; }
        }
        else if(pressed&K_F3) g->goals=!g->goals;
        else if(pressed&K_F2) {
            int tier=g->goals;
            if(!tier && !scores(g)->best.n) tier=1;
            set_rival(g,tier);
            race_init(&g->run,selected(g));
            g->run.countdown=0;
            g->replay_halt=g->replay_clean=g->replay_slow=g->replay_remainder=0;
            g->replay_camera=DIRECTOR;
            g->replay_night=o->night;
            g->adaptive=(Detail){.level=2};
            page(g,REPLAY);
        }
        else if(pressed&(K_OK|K_F6)) start(g,0);
        break;
    case REPLAY:
        if(pressed&K_BACK) { page(g,RECORDS); break; }
        if(pressed&K_OK) g->replay_halt^=1;
        if(pressed&K_F3) g->replay_camera=wrap(g->replay_camera,1,CAMERAS+1);
        if(pressed&K_F4) g->replay_clean^=1;
        if(pressed&K_F6) g->replay_slow^=1;
        if(pressed&K_ALPHA) g->replay_night^=1;
        if(pressed&K_F1) { g->run.time=0; playback(g,0); }
        if(dir) {
            g->run.time=imax(0,g->run.time+dir*5*HZ);
            playback(g,0);
            if(g->page!=REPLAY) break;
        }
        if(!g->replay_halt) {
            if(o->detail==DETAIL_AUTO) detail_step(&g->adaptive,ticks);
            if(g->replay_slow) {
                ticks+=g->replay_remainder;
                g->replay_remainder=ticks&1;
                ticks>>=1;
            }
            playback(g,ticks);
            g->dirty_screen=1;
        }
        break;
    case GARAGE:
        if(pressed&K_BACK) { o->paint=g->paint_before; o->gt=g->gt_before; page(g,HOME); }
        else if(pressed&K_OK) { g->dirty|=(o->paint!=g->paint_before || o->gt!=g->gt_before); page(g,HOME); save(g); }
        else {
            if(pressed&(K_F1|K_ALPHA)) o->gt^=1;
            if(dir) o->paint=wrap(o->paint,dir,PAINTS);
            g->rotation=(int16_t)(g->rotation+imin(ticks,32)*(held&K_UP ? 305 : held&K_DOWN ? -305 : 40));
            g->dirty_screen=1;
        }
        break;
    case SPEED_TEST:
        if(pressed&K_BACK) page(g,g->bench_origin);
        else if((pressed&K_F1) || dir) g->bench_ultra^=1;
        else if(pressed&K_F3) pick_clock(g);
        else if((pressed&(K_OK|K_F6)) && engage(g)) {
            race_init(&g->run,courses+2);
            g->run.countdown=0;
            g->meter=(Meter){0};
            g->flash=g->waiting=0;
            page(g,TEST_RUN);
        }
        break;
    case TEST_RUN:
        if((pressed&K_BACK) || ticks>4*HZ) { page(g,clock_leave()?SPEED_TEST:FAULT); break; }
        if(ticks) meter_push(&g->meter,g->age);
        if(g->age>=SPEED_TEST_TICKS) {
            g->results[g->bench_ultra][g->clock]=(SpeedResult){
                clock_mhz(),clock_bus_mhz(),meter_average10(&g->meter,g->age),g->meter.low};
            page(g,clock_leave()?SPEED_TEST:FAULT);
            break;
        }
        for(int i=0;i<ticks;i++) race_step(&g->run,demonstration(&g->run));
        g->dirty_screen=1;
        break;
    case SETUP:
        if(pressed&K_BACK) { page(g,g->caller); save(g); }
        else if((pressed&K_F5) && g->caller==HOME) open_bench(g);
        else if(vert) g->cursor=wrap(g->cursor,vert,7);
        else if(dir || (pressed&K_OK)) option(g,dir?dir:1);
        break;
    case CLOCK_MENU:
        if(pressed&K_BACK) page(g,g->clock_origin);
        else if(vert || dir) g->proposal=wrap(g->proposal,vert?vert:dir,CLOCKS);
        else if(pressed&K_OK) {
            if(!g->proposal) { g->clock=0; page(g,g->clock_origin); }
            else if(g->ability!=CLOCK_OK) g->warning_clock=1;
            else page(g,CONFIRM);
        }
        break;
    case CONFIRM:
        if(pressed&K_BACK) page(g,CLOCK_MENU);
        else if(pressed&K_F6) { g->clock=g->proposal; page(g,g->clock_origin); }
        break;
    case HELP:
        if(pressed&(K_OK|K_BACK|K_F4)) page(g,g->caller);
        break;
    case FAULT:
        if(pressed&(K_BACK|K_OK)) {
            if(clock_leave()) {
                g->clock=0;
                if(complete(&g->run)) finish(g);
                else page(g,HOME);
            }
        }
        break;
    case UNSAVED:
        if(pressed&K_OK) game_exit(g);
        else if(pressed&K_BACK) page(g,HOME);
        else if(pressed&K_F6) page(g,QUIT);
        break;
    case QUIT: break;
    }
}
