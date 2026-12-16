#include "screen.h"
#include "driver.h"
#include "game.h"
#include <string.h>

static Game g;
static unsigned char disk[2][SAVE_BYTES];
static int lengths[2]={-1,-1};
int read_slot(int i,void *buf,int n) {
    if(lengths[i]>n) return -2;
    if(lengths[i]>0) memcpy(buf,disk[i],lengths[i]);
    return lengths[i];
}
int write_slot(int i,const void *buf,int len) {
    memcpy(disk[i],buf,len);
    lengths[i]=len;
    return 1;
}
uint16_t today(void) { return (26<<9)|(12<<5)|12; }

static void draw(const char *tag) {
    char path[112];
    game_draw(&g);
    snprintf(path,sizeof(path),"build/ui-%s.ppm",tag);
    save_frame(path);
    if(g.page==PLAY || g.page==HOME || g.page==GARAGE || g.page==RESULTS) {
        g.book.options.night^=1;
        game_draw(&g);
        snprintf(path,sizeof(path),"build/ui-night-%s.ppm",tag);
        save_frame(path);
        g.book.options.night^=1;
    }
}
static void key(int k) { game_tick(&g,5,k,k); }
static void trial(int skill,int shots) {
    if(g.page!=HOME) { g.page=HOME; }
    key(K_OK);
    unsigned tick=0,shot=1;
    if(shots) draw("start");
    while(g.page==PLAY && tick<128*140) {
        game_tick(&g,3,test_drive(&g.run,skill),0);
        tick+=3;
        if(!shots || tick<shot*HZ) continue;
        char tag[48];
        snprintf(tag,sizeof(tag),"run%d-%02d",g.book.options.track,shot++);
        draw(tag);
    }
    if(g.page!=RESULTS) { fprintf(stderr,"Did not finish\n"); exit(1); }
    if(shots) {
        game_tick(&g,83,0,0);
        char tag[]="finish0"; tag[6]+=g.book.options.track;
        draw(tag);
    }
    game_tick(&g,HZ,0,0);
}
int main(void) {
    bind_frame(framebuffer);
    game_init(&g);
    draw("home");
    key(K_F5); draw("bench");
    key(K_OK);
    for(int i=0;i<200;i++) game_tick(&g,4,0,0);
    g.fps=32; draw("bench-race");
    for(int i=0;i<280;i++) game_tick(&g,4,0,0);
    draw("bench-result");
    key(K_BACK);
    key(K_F1); draw("empty");
    key(K_F3); draw("rivals");
    key(K_DOWN); draw("silver");
    key(K_DOWN); draw("bronze");
    key(K_F2); game_tick(&g,3*HZ/2,0,0); draw("bronze-replay");
    key(K_BACK); key(K_DOWN); key(K_OK);
    game_tick(&g,3*HZ+16,K_OPTN,0); game_tick(&g,10,K_SHIFT,0);
    game_tick(&g,2*HZ,K_OPTN,0); draw("gold-race");
    key(K_BACK); key(K_F2); key(K_F1);
    key(K_BACK); key(K_F4); draw("help");
    key(K_BACK); key(K_F2); draw("car");
    key(K_F1); draw("gt");
    g.rotation=-22700; draw("gt-front");
    g.rotation=-16220; draw("gt-side");
    g.rotation=0; draw("gt-back");
    key(K_BACK); key(K_F3); draw("setup");
    key(K_OK); key(K_DOWN); key(K_DOWN); draw("clock");
    g.ability=CLOCK_OK; draw("clocks");
    key(K_OK); draw("confirm");
    key(K_BACK); key(K_BACK);
    key(K_DOWN); key(K_RIGHT); key(K_RIGHT); draw("setup-ultra");
    key(K_BACK);
    key(K_OK); game_tick(&g,3*HZ+16,0,0); draw("ready");
    key(K_BACK); key(K_F2);
    trial(0,1);
    draw("first"); key(K_BACK); draw("best");
    trial(1,1); draw("win");
    for(int i=0;i<6;i++) trial(i%2,0);
    draw("result");
    key(K_F1); draw("records"); key(K_F3); draw("goals"); key(K_BACK);
    key(K_F1); draw("recent");
    key(K_DOWN); draw("page2");
    key(K_F2);
    for(int i=0;i<12;i++) {
        game_tick(&g,i?HZ:1,0,0);
        char name[24]; snprintf(name,sizeof(name),"director-%02d",i); draw(name);
    }
    draw("replay"); key(K_OK); draw("halt");
    key(K_BACK); key(K_BACK); key(K_OK);
    game_tick(&g,4*HZ,K_OPTN,0);
    key(K_F5); g.fps=27; draw("fps");
    key(K_F5); key(K_BACK); draw("pause"); key(K_F2);
    key(K_RIGHT); game_tick(&g,24,0,0); draw("home2");
    g.book.options.gt=1; trial(1,1); draw("result2");
    key(K_F2); game_tick(&g,24,0,0); draw("home3");
    trial(1,1); draw("result3");
    g.save_warning=1; draw("warning"); g.save_warning=0;
    g.page=HOME; g.book.options.track=2; g.book.options.gt=1; g.book.options.ghost=0;
    key(K_OK);
    for(int i=0;i<24*HZ && g.page==PLAY;i++) {
        unsigned input=demonstration(&g.run);
        if(g.run.airborne) input|=K_ALPHA;
        game_tick(&g,1,input,0);
        if(g.run.trick_time==22) draw("roll");
        if(g.run.trick_time==41) draw("inverted");
        if(g.run.reward==64) { draw("land"); break; }
    }
    key(K_VARS); game_tick(&g,37,K_UP,0); draw("nitro");
    g.book.options.camera=DRIVER;
    g.book.options.gt=1;
    draw("gt-driver");
    g.book.options.gt=0;
    draw("formula-driver");
    g.page=UNSAVED; draw("unsaved"); g.page=FAULT; draw("fault");
    return 0;
}
