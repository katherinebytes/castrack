#include "ui.h"
#include <stddef.h>

static void live_gap(const Game *g,int x) {
    /* The replay is sampled, so use hundredths for the running estimate.
       The checkpoint popups below still use exact recorded ticks. */
    int ticks=pace_delta(g);
    int hundredths=(iabs(ticks)*100+64)>>7;
    char gap[12];
    int sec=hundredths/100;
    gap[0]=ticks<0?'-':'+';
    if(sec<100) {
        number(gap+1,sec,1);
        int dot=sec<10?2:3;
        gap[dot]='.';
        number(gap+dot+1,hundredths%100,2);
    } else {
        number(gap+1,sec,1);
        gap[sec>=1000?5:4]='S';
        gap[sec>=1000?6:5]=0;
    }
    Ink ink=hundredths<=2?WHITE:ticks<0?MINT:CORAL;
    slant(x,33,52,17,6,SHADOW);
    panel_number(&small,x+48,37,ink,SHADOW,gap,0);
}

static void counter(int x,int value,const char *unit,Ink color) {
    char s[12];
    number(s,value,1);
    panel_number(&label,x-measure(&label,s)/2,4,WHITE,INK,s,1);
    panel_number(&small,x-measure(&small,unit)/2,18,color,INK,unit,1);
}

static void timing(const Game *g) {
    const Race *r=&g->run;
    int tier=g->rival.path.medal;
    slant(-10,0,153,33,10,SHADOW);
    slant(142,0,4,33,10,ORANGE);
    stopwatch(16,16,ORANGE,SHADOW);
    char timer[12];
    duration(timer,r->time);
    panel_number(&subhead,29,6,WHITE,SHADOW,timer,1);
    if(g->page==TEST_RUN) {
        slant(-7,33,122,17,6,MINT);
        print_at(&small,7,37,INK,g->bench_ultra?"ULTRA  /  15 SEC":"FULL  /  15 SEC");
        if(g->clock) {
            slant(-6,50,116,15,5,PANEL);
            print_at(&small,7,54,GOLD,clocks[g->clock].name);
            int cpl=clock_target_cpl(g->clock,g->launch_cpl);
            if(cpl && cpl<g->launch_cpl) {
                char n[8];
                number(n,cpl,1);
                panel_number(&small,80,54,WHITE,PANEL,n,0);
                panel_number(&small,83,54,MUTED,PANEL,"CPL",1);
            }
        }
    } else if(g->rival.path.duration) {
        int x=tier?133:103;
        slant(-7,33,x+7,17,6,PANEL);
        panel_number(&small,7,37,rival_color(tier),PANEL,tier?award[tier]:"PB",1);
        duration(timer,g->rival.path.duration);
        panel_number(&label,x-73,36,WHITE,PANEL,timer,1);
        int split=r->gate && r->time-r->splits[r->gate-1]<174;
        if(show_rival(g) && r->time>=HZ && !split) live_gap(g,x);
    }
    int d=distance(r);
    slant(305,0,101,33,10,SHADOW);
    panel_number(&label,323,7,MUTED,SHADOW,"CP",1);
    char gates[]="0 / 3";
    gates[0]='0'+imin(r->gate,CHECKS);
    panel_number(&numerals,387,3,WHITE,SHADOW,gates,0);
    int end=r->course->count*STEP;
    box(318,24,69,4,RULE);
    box(318,24,iclamp(69*d/end,0,69),4,MINT);
    for(int i=0;i<CHECKS;i++) {
        int x=318+(int)r->course->gates[i]*69/r->course->count;
        box(x-1,23,2,6,i<r->gate?MINT:WHITE);
    }
    if(g->book.options.show_fps || g->page==TEST_RUN) {
        int mhz=clock_mhz(),bus=clock_bus_mhz();
        slant(153,0,mhz?144:51,30,9,INK);
        counter(183,g->fps,"FPS",MINT);
        if(mhz) {
            slant(203,5,1,20,6,RULE);
            slant(249,5,1,20,6,RULE);
            counter(229,mhz,"CPU",MUTED);
            counter(275,bus,"RAM",MUTED);
        }
    }
}

static void tachometer(const Race *r,int driver) {
    char n[12];
    int speed=kmh(r->speed);
    Ink color=r->braking?CORAL:r->nitro?BOOST_PINK:r->boost?MINT:WHITE;
    if(!driver) {
        slant(-14,174,120,50,15,SHADOW);
        number(n,speed,1);
        panel_number(&headline,67,178,color,SHADOW,n,0);
        panel_number(&small,73,199,MUTED,SHADOW,"KM/H",1);
        for(int i=0;i<12;i++) {
            Ink lit=r->nitro?BOOST_PINK:r->boost?MINT:i>=9?ORANGE:i>=7?GOLD:WHITE;
            slant(5+i*8,214,6,5,2,i*25<speed?lit:RULE);
        }
    }
    int y=driver?106:156;
    slant(-11,y,110,18,5,INK);
    panel_number(&small,7,y+4,r->cells?WHITE:MUTED,INK,"VARS",1);
    for(int j=0;j<3;j++) {
        int x=43+j*17;
        slant(x,y+4,14,8,3,j<r->cells?BOOST_PINK:RULE);
        if(j<r->cells) slant(x+2,y+5,10,1,1,WHITE);
    }
    if(r->boost || r->drifting || r->braking || r->airborne) {
        const char *s=r->airborne?(r->trick_length?"ROLL":"AIR"):r->braking?"BRAKE":
            r->drifting?(r->drift_charge>=50?"RELEASE":"DRIFT"):r->nitro?"NITRO":"BOOST";
        Ink ink=r->airborne?WHITE:r->braking?CORAL:r->drifting?GOLD:r->nitro?BOOST_PINK:MINT;
        slant(-6,y-17,79,17,6,ink);
        print_at(&label,7,y-14,INK,s);
        if(r->drifting && !r->airborne && !r->braking)
            box(0,y-2,imin(r->drift_charge,50)*70/50,2,ORANGE);
        else if(r->boost && !r->braking && !r->airborne)
            box(0,y-2,70*r->boost/104,2,r->nitro?LAVENDER:RGB(0x069bbb));
    }
}

static void countdown(const Game *g) {
    const Race *r=&g->run;
    int n=(r->countdown+HZ-1)/HZ;
    if(!n && r->time>=68) return;
    if(g->waiting) {
        slant(86,80,216,27,9,SHADOW);
        slant(80,80,5,27,9,MINT);
        centered(&body,198,87,WHITE,g->book.options.auto_gas?
            "RELEASE BRAKE TO GO":"HOLD OPTN, UP OR EXE");
        slant(85,107,210,17,6,MINT);
        centered(&small,193,111,INK,g->book.options.auto_gas?
            "AUTO GAS ON   /   ARROWS STEER":"F6  AUTO GAS   /   ARROWS STEER");
        return;
    }
    int y=n?72:36;
    slant(162,y,57,56,16,SHADOW);
    slant(153,y,5,56,16,n?ORANGE:MINT);
    slant(222,y,5,56,16,n?ORANGE:MINT);
    if(n) {
        char s[12]; number(s,n,1);
        centered(&jumbo,198,y+3,WHITE,s);
        for(int i=0;i<3;i++) slant(177+i*14,y+48,11,4,1,i<4-n?ORANGE:RULE);
        if(!g->quick) {
            slant(97,133,196,17,6,INK);
            centered(&small,198,137,WHITE,g->book.options.auto_gas?
                "AUTO GAS   /   ARROWS STEER":"HOLD OPTN, UP OR EXE");
        }
    } else centered(&jumbo,198,y+7,MINT,"GO");
}
static void popup(const Game *g) {
    const Race *r=&g->run;
    int timed=g->rival.path.duration!=0;
    const char *msg=NULL;
    Ink ink=WHITE;
    if(g->flash) {
        if(g->notice==NOTICE_CAMERA) msg=cameras[g->book.options.camera];
        else if(g->notice==NOTICE_THROTTLE) msg=g->book.options.auto_gas?"AUTO GAS ON":"MANUAL   /   HOLD OPTN, UP OR EXE";
        else msg=!show_rival(g)?"GHOST OFF":timed?"GHOST ON":"GHOST ON AFTER FIRST RUN";
        ink=MINT;
    } else if(r->effect==REJOIN) msg="BACK ON TRACK";
    else if(r->apex) { ink=MINT; msg="LOOP APEX  +  NITRO"; }
    else if(r->reward) { ink=BOOST_PINK; msg="ROLL LANDED  +  NITRO"; }
    else if(!r->trick_length && ((r->course->path[distance(r)>>10].flags&RAMP) ||
            (r->airborne && r->vz>0))) { ink=GOLD; msg="ALPHA  /  ROLL"; }
    else if(loop_pitch(r->course,distance(r))>0 && loop_pitch(r->course,distance(r))<24000) {
        const Slice *s=r->course->path+(distance(r)>>10);
        for(int i=0;i<30;i++) if(s[i].flags&BOOST) {
            ink=MINT; msg=s[i].pad>0?"APEX  /  RIGHT >":"< LEFT  /  APEX";
            break;
        }
    }
    else if(r->gate && r->time-r->splits[r->gate-1]<174) {
        int past=r->gate-1;
        int y=g->book.options.show_fps?34:7;
        slant(149,y,98,27,8,INK);
        if(timed) diff_text(&numerals,236,y+5,r->splits[past]-(int)g->rival.splits[past]);
        else {
            char t[12];
            duration(t,r->splits[past]);
            centered(&numerals,202,y+5,MINT,t);
        }
        return;
    }
    if(msg) {
        int w=measure(&label,msg)+18;
        int y=timed?53:40;
        slant(195-w/2,y,w,21,6,INK);
        centered(&label,198,y+5,ink,msg);
    }
}

void draw_hud(const Game *g) {
    const Race *r=&g->run;
    if(g->page==REPLAY) {
        int last=g->rival.path.duration;
        int tier=g->rival.path.medal;
        box(0,0,W,29,SHADOW);
        slant(-12,0,135,29,9,MINT);
        if(g->replay_halt) { box(9,9,3,12,INK); box(15,9,3,12,INK); }
        else tri((Pt){9,8},(Pt){9,22},(Pt){19,15},INK);
        char timer[12];
        duration(timer,r->time);
        panel_number(&numerals,25,6,INK,MINT,timer,1);
        print_at(&small,139,11,MINT,"F3");
        print_at(&small,159,11,WHITE,g->replay_camera==DIRECTOR?"DIRECTOR":cameras[g->replay_camera]);
        print_at(&small,229,11,MUTED,"F4 HUD");
        print_at(&small,287,11,g->replay_slow?GOLD:MUTED,g->replay_slow?"F6  1X":"F6  0.5X");
        aligned(&small,388,11,WHITE,"EXIT");
        box(0,29,W,3,RULE);
        box(0,29,W*r->time/last,3,MINT);
        for(int j=0;j<CHECKS;j++) box(W*g->rival.splits[j]/last-1,28,2,5,WHITE);
        if(tier) {
            int next=34+measure(&small,award[tier]);
            slant(-6,H-22,next+54,22,7,SHADOW);
            rosette(12,H-12,tier);
            print_at(&small,26,H-15,metal[tier],award[tier]);
            print_at(&small,next,H-15,WHITE,"RIVAL");
        }
        slant(-6,32,117,18,6,INK);
        print_at(&small,6,37,WHITE,g->replay_halt?"EXE  PLAY":"EXE  PAUSE");
        if(g->replay_slow) print_at(&small,79,37,GOLD,"0.5X");
        if(g->replay_halt) {
            slant(116,32,280,18,6,INK);
            centered(&small,256,37,WHITE,"<  5 SEC  >    F1  START    ALPHA  DAY / NIGHT");
        }
    } else {
        timing(g);
        int driver=g->page==PLAY && g->book.options.camera==DRIVER && !r->trick_length;
        tachometer(r,driver);
        int x=driver?356:350,y=driver?80:178,size=driver?30:36;
        map(r->course,x,y,size,distance(r));
        GhostPose ghost;
        if(g->page==PLAY && show_rival(g) && ghost_pose(&g->rival.path,r->time,&ghost))
            map_ghost(r->course,x,y,size,distance(r),ghost.dist,rival_color(ghost.medal));
        if(g->page==TEST_RUN) {
            box(0,H-3,W,3,INK);
            box(0,H-3,W*g->age/SPEED_TEST_TICKS,3,MINT);
        } else if(r->countdown || r->time<68) countdown(g);
        else popup(g);
    }
}
