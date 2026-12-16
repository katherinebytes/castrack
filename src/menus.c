#include "ui.h"
#include <string.h>

static const char *const paints[PAINTS]={"VERMILION","LAGOON","COBALT","LEMON","PEARL","ORCHID"};
static const Ink levels[COURSES]={MINT,GOLD,CORAL,RGB(0x70ffb9),RGB(0xff8551),RGB(0xce9bff)};
static const char *const detail[DETAILS]={"LIGHT","STANDARD","AUTO 30","FULL","ULTRA"};
static const char *toggle(int value) { return value?"ON":"OFF"; }

static void badge(int x,int y,const char *s,Ink background) {
    slant(x,y,measure(&small,s)+11,16,5,background);
    print_at(&small,x+8,y+4,INK,s);
}
static void wordmark(int x,int y) {
    flag(x,y+2,5,WHITE);
    print_at(&logo,x+30,y,WHITE,"CAS");
    print_at(&logo,x+81,y,ORANGE,"TRACK");
}

static void home(const Game *g) {
    const Options *o=&g->book.options;
    const Course *c=selected(g);
    const Board *b=scores(g);
    int track=o->track;
    int t=imax(0,28-g->age);
    int shift=g->new_track*((t*t+14)/28);
    preview_view(track,o->paint,-8600+shift*48,0,o->night,o->gt);
    slant(-64,0,217,195,62,ORANGE);
    slant(-64,0,213,195,62,INK);
    slant(133,0,16,195,62,RGB(0x142746));
    slant(-21,0,220,39,12,SHADOW);
    wordmark(12,10);

    chevron(19,53,-1,5,WHITE);
    for(int i=0;i<COURSES;i++) slant(32+i*21,50,17,6,2,i==track?levels[i]:RULE);
    chevron(166,53,1,5,WHITE);
    print_at(&headline,12,67,WHITE,c->name);
    print_at(&body,13,105,levels[track],c->place);

    char km[16]={0};
    int length=(c->count*STEP_M+5)/10;
    number(km,length/100,1); km[1]='.'; number(km+2,length%100,2);
    strcpy(km+4," KM");
    print_at(&small,13,126,MUTED,km);
    slant(68,125,2,10,3,ORANGE);
    print_at(&small,81,126,MUTED,c->level);
    box(13,144,121,1,RULE);

    int gold=!b->finishes;
    int time=gold ? c->medals[0] : (int)b->top[0].time;
    int m=gold?1:medal(c,time);
    if(m) rosette(21,168,m);
    else stopwatch(21,168,MINT,INK);
    print_at(&small,36,153,gold?GOLD:MUTED,gold?"GOLD TARGET":"BEST TIME");
    time_text(&numerals,35,166,WHITE,time);
    map(c,351,48,34,-1);
    if(g->clock) badge(217,8,clocks[g->clock].name,GOLD);
    slant(292,175,107,19,6,SHADOW);
    print_at(&small,305,180,MUTED,"ALPHA");
    int cx=360,cy=184;
    if(o->night) {
        disc(cx,cy,6,MINT);
        disc(cx+3,cy-2,5,SHADOW);
    } else {
        disc(cx,cy,4,GOLD);
        for(int i=0;i<8;i++) point(cx+(7*sinq(i*8192)>>12),cy+(7*cosq(i*8192)>>12),GOLD);
    }
    chevron(382,184,1,4,WHITE);
    alert(g);
    footer();
    const char *tabs[]={"TIMES","CAR","SETUP","KEYS","TEST"};
    for(int i=0;i<5;i++) {
        char key[]={'F','1'+i,0};
        int mid=28+i*54;
        if(i) slant(mid-29,199,1,21,5,RULE);
        centered(&small,mid+1,198,MINT,key);
        centered(&small,mid,212,WHITE,tabs[i]);
    }
    primary(114,"EXE","RACE");
}

static void garage(const Game *g) {
    const Options *o=&g->book.options;
    int n=o->paint;
    preview_view(o->track,n,g->rotation,1,o->night,o->gt);
    slant(-11,0,140,34,11,SHADOW);
    slant(129,0,4,34,11,ORANGE);
    print_at(&subhead,11,6,WHITE,"GARAGE");
    slant(147,4,119,23,7,SHADOW);
    slant(151,7,23,17,5,RULE);
    print_at(&small,157,11,WHITE,"F1");
    centered(&label,218,10,MINT,o->gt?"GT COUPE":"FORMULA");
    slant(275,0,133,29,9,SHADOW);
    aligned(&body,W-9,8,WHITE,paints[n]);
    slant(96,164,195,30,9,INK);
    chevron(114,179,-1,5,WHITE);
    for(int i=0;i<PAINTS;i++) {
        int x=128+i*24;
        if(i==n) slant(x-3,169,25,20,5,WHITE);
        slant(x,172,19,14,4,car_paint(i));
    }
    chevron(282,179,1,5,WHITE);
    footer();
    action(4,112,"EXIT","CANCEL");
    centered(&small,196,205,MUTED,"UP / DOWN  ROTATE");
    primary(108,"EXE","USE");
}
static void paused(const Game *g) {
    Look look={game_detail(g),g->book.options.paint,g->book.options.camera,NULL,g->book.options.night,g->book.options.gt};
    const Race *r=&g->run;
    race_view(r,&look);
    veil(0,0,W,194,SHADOW,14);
    slant(-43,0,211,195,41,ORANGE);
    slant(-43,0,208,195,41,INK);
    print_at(&label,14,17,MUTED,r->course->name);
    print_at(&headline,12,41,WHITE,r->time>=MAX_TIME?"TIME UP":"PAUSED");
    time_text(&subhead,14,88,MINT,r->time);
    box(14,122,132,1,RULE);
    print_at(&small,14,138,MUTED,"NEXT GATE");
    if(r->gate==CHECKS) print_at(&numerals,14,156,WHITE,"FINISH");
    else {
        char next[]="CHECKPOINT 1";
        next[11]+=r->gate;
        print_at(&body,14,156,WHITE,next);
    }
    footer();
    action(0,66,"F1","RESET");
    action(66,66,"F2","HOME");
    action(130,70,"F3","SETUP");
    action(200,65,"F4","KEYS");
    primary(123,"EXE",r->time>=MAX_TIME?"RETRY":"RESUME");
}

static void setup(const Game *g) {
    static const char *const titles[]={"RACE CLOCK","GRAPHICS","CAMERA","AUTO GAS","BEST GHOST","SHOW FPS","LIGHTING"};
    static const char *const hints[]={"OVERCLOCK AND ECO OPTIONS FOR RACES",
        "LOWER DETAIL DRAWS LESS DISTANT SCENERY",
        "F3 SWITCHES THE CAMERA WHILE DRIVING",
        "F6 SWITCHES BETWEEN MANUAL AND AUTO GAS",
        "RACE AGAINST YOUR BEST RUN ON THIS TRACK",
        "F5 SHOWS FPS AND CPU / RAM CLOCKS",
        "ALPHA ON THE HOME SCREEN TO SWITCH LIGHTING"};
    const Options *o=&g->book.options;
    const char *values[]={clocks[g->clock].name,detail[o->detail],cameras[o->camera],
                          toggle(o->auto_gas),toggle(o->ghost),toggle(o->show_fps),o->night?"NIGHT":"DAY"};
    heading("SETUP","UP / DOWN   SELECT");
    for(int i=0;i<7;i++) {
        int y=42+19*i;
        int focus=i==g->cursor;
        Ink col=focus?INK:WHITE;
        slant(12,y,368,18,5,focus?WHITE:i%2?PANEL:ROW);
        if(focus) slant(12,y,6,18,5,ORANGE);
        print_at(&label,27,y+4,col,titles[i]);
        centered(&label,297,y+4,focus?INK:MINT,values[i]);
        if(focus) {
            chevron(363,y+9,1,5,ORANGE);
            if(i) chevron(235,y+9,-1,5,ORANGE);
        }
    }
    const char *hint=hints[g->cursor];
    if(g->cursor==1 && o->detail==DETAIL_AUTO) hint="AUTO 30 ADJUSTS DISTANT DETAIL FOR 30 FPS";
    if(g->cursor==1 && o->detail==DETAIL_ULTRA) hint="REFLECTIONS   /   DYNAMIC LIGHT   /   LONG VIEW";
    centered(&small,198,180,MUTED,hint);
    footer();
    action(3,98,"EXIT","DONE");
    if(g->caller==HOME) action(119,139,"F5","SPEED TEST");
    else centered(&small,192,205,MUTED,g->cursor?"<   CHANGE   >":"CLOCK PROFILES");
    primary(126,"EXE",g->cursor?"CHANGE":"OPEN");
}
/* The same profile order and focus strip appear on both clock screens. */
static int clock_row(int i,int focus) {
    int y=57+16*i;
    slant(11,y,369,15,4,focus?WHITE:i%2?ROW:PANEL);
    if(focus) slant(11,y,5,15,4,ORANGE);
    Ink name=focus?INK:clocks[i].fll?GOLD:WHITE;
    print_at(&label,23,y+2,name,clocks[i].name);
    return y+2;
}

static void clock_number(int x,int y,Ink ink,int value) {
    char text[12];
    number(text,value,1);
    aligned(&label,x,y,ink,value?text:"--");
}

static void speed_test(const Game *g) {
    char text[16];
    heading("SPEED TEST",g->bench_ultra?"ULTRA   /   15 SEC":"FULL   /   15 SEC");
    print_at(&small,20,45,MUTED,"CLOCK");
    aligned(&small,200,45,MUTED,"CPU / RAM MHZ");
    aligned(&small,281,45,MUTED,"AVG FPS");
    aligned(&small,369,45,MUTED,"1 SEC LOW");
    for(int i=0;i<CLOCKS;i++) {
        const SpeedResult *r=g->results[g->bench_ultra]+i;
        int focus=i==g->clock;
        int y=clock_row(i,focus);
        Ink ink=focus?INK:WHITE;
        clock_number(156,y,ink,r->mhz);
        centered(&small,163,y+1,focus?PANEL:MUTED,"/");
        clock_number(198,y,ink,r->bus);
        if(!r->average10) aligned(&label,281,y,ink,"--");
        else {
            number(text,r->average10/10,1);
            int j=strlen(text);
            text[j]='.'; text[j+1]='0'+r->average10%10; text[j+2]=0;
            aligned(&label,281,y,ink,text);
            disc(317,y+5,3,r->low>=30?(focus?RGB(0x008369):MINT):ORANGE);
        }
        clock_number(369,y,ink,r->low);
    }
    centered(&small,198,177,MUTED,"CLOUD PASS   /   NIGHT   /   AUTO DRIVE   /   NO SCORE");
    footer();
    action(0,84,"EXIT","BACK");
    action(82,91,"F1",g->bench_ultra?"FULL":"ULTRA");
    action(172,99,"F3","CLOCK");
    primary(115,"EXE","RUN");
}

static void clocks_page(const Game *g) {
    heading("RACE CLOCK","THIS SESSION ONLY");
    print_at(&small,20,45,MUTED,"PROFILE");
    aligned(&small,177,45,MUTED,"CPU MHZ");
    aligned(&small,267,45,MUTED,"RAM MHZ");
    aligned(&small,347,45,MUTED,"LCD CPL");
    for(int i=0;i<CLOCKS;i++) {
        int cur=i==g->proposal;
        int y=clock_row(i,cur);
        Ink col=cur?INK:WHITE;
        int cpl=clock_target_cpl(i,g->launch_cpl);
        int launch=i==CLOCK_NORMAL && g->ability!=CLOCK_OK;
        clock_number(177,y,col,launch?clock_mhz():clocks[i].cpu);
        clock_number(267,y,col,launch?clock_bus_mhz():clocks[i].bus);
        if(cpl) clock_number(347,y,cur?INK:cpl<g->launch_cpl?MINT:MUTED,cpl);
        else aligned(&small,347,y+1,cur?INK:MUTED,"STD");
        if(g->clock==i) {
            disc(367,y+5,4,cur?INK:MINT);
            disc(367,y+5,2,cur?WHITE:PANEL);
        }
    }
    const char *hint="CLOCKS RESET WHEN YOU PAUSE OR FINISH";
    if(clocks[g->proposal].fll) hint=g->launch_cpl?
        "LOWER CPL SCANS EACH LCD LINE FASTER":"CPU + RAM BUS   /   LCD SCAN AT LAUNCH SPEED";
    if(g->ability!=CLOCK_OK || g->warning_clock)
        hint=g->ability==CLOCK_CHANGED?"CUSTOM CLOCK   /   START AT STOCK SPEED":
             g->ability==CLOCK_LOCKED?"CLOCKS LOCKED   /   REQUIRES A STOCK FX-CG50":
             "CLOCK CHANGE FAILED   /   SELECT NORMAL";
    centered(&small,198,177,g->ability==CLOCK_OK?MUTED:GOLD,hint);
    footer();
    action(0,104,"EXIT","BACK");
    centered(&small,193,205,MUTED,"UP / DOWN   SELECT");
    primary(113,"EXE",g->proposal&&g->ability!=CLOCK_OK?"N/A":"SET");
}
static void confirm(const Game *g) {
    const ClockOption *profile=clocks+g->proposal;
    heading(g->proposal==CLOCK_ECO?"ECO CLOCK":"OVERCLOCK","RACE + TEST");
    badge(16,49,profile->name,GOLD);
    print_at(&small,106,53,MUTED,"CPU");
    clock_number(161,52,WHITE,profile->cpu);
    print_at(&small,180,53,MUTED,"RAM");
    clock_number(238,52,WHITE,profile->bus);
    int cpl=clock_target_cpl(g->proposal,g->launch_cpl);
    if(cpl && cpl<g->launch_cpl) {
        print_at(&small,257,53,MUTED,"LCD CPL");
        clock_number(343,52,MUTED,g->launch_cpl);
        chevron(351,57,1,4,ORANGE);
        clock_number(378,52,MINT,cpl);
    } else aligned(&small,378,53,MUTED,"LCD UNCHANGED");
    print_at(&body,18,78,WHITE,"CLOCK CHANGES CAN FREEZE THE");
    print_at(&body,18,95,WHITE,"CALCULATOR OR CAUSE DATA LOSS.");
    print_at(&label,18,120,GOLD,"BACK UP FIRST AND DISCONNECT USB.");
    print_at(&small,18,142,MUTED,"PAUSE OR FINISH TO RESTORE LAUNCH SETTINGS.");
    print_at(&small,18,156,MUTED,"CLOCK SETTINGS ARE NEVER SAVED.");
    print_at(&small,18,177,GOLD,"PRESS F6 TO ACCEPT THE RISK");
    footer();
    action(4,120,"EXIT","CANCEL");
    primary(124,"F6","ACCEPT");
}
static void help(const Game *g) {
    static const char *const keys[]={"LEFT / RIGHT","OPTN / UP / EXE","DOWN / SHIFT","ALPHA + TURN",
        "ALPHA IN AIR","VARS","F1 / DEL","EXIT","F2","F3","F4","F5","F6","MENU"};
    static const char *const use[]={"STEER","GAS","BRAKE","DRIFT","ROLL","NITRO","RESTART",
        "PAUSE","RECOVER","CAMERA","GHOST","FPS","AUTO GAS","QUIT"};
    heading("CONTROLS",g->book.options.auto_gas?"AUTO GAS  ON":"AUTO GAS  OFF");
    for(int i=0;i<14;i++) {
        int x=i<7?10:224,y=44+17*(i%7);
        int w=i<7?210:161;
        box(x,y,w,16,i%2?PANEL:ROW);
        print_at(&label,x+7,y+3,i==5?BOOST_PINK:MINT,keys[i]);
        aligned(&label,x+w-8,y+3,WHITE,use[i]);
    }
    centered(&small,198,166,BOOST_PINK,"CHECKPOINTS AND ROLLS REFILL NITRO");
    centered(&small,198,180,MUTED,"RELEASE A CHARGED DRIFT TO BOOST");
    footer();
    action(0,108,"MENU","QUIT");
    primary(115,"EXE","BACK");
}

static void date_text(char *s,uint16_t date) {
    if(!date) { strcpy(s,"--/--/--"); return; }
    number(s,date&31,2); s[2]='/';
    number(s+3,(date>>5)&15,2); s[5]='/';
    number(s+6,(date>>9)%100,2);
}
static void awards(const Course *c,int x,int y,int row) {
    for(int i=0;i<3;i++) {
        int a=y+row*i;
        rosette(x+8,a+7,i+1);
        print_at(&small,x+25,a+4,metal[i+1],award[i+1]);
        time_text(&label,x+89,a+3,WHITE,c->medals[i]);
    }
}
static void track_header(const Course *c,const char *title) {
    heading(title,NULL);
    chevron(252,20,-1,6,CORAL);
    centered(&numerals,316,12,WHITE,c->name);
    chevron(378,20,1,6,CORAL);
}
static void track_goals(const Game *g) {
    const Course *c=selected(g);
    const Board *b=scores(g);
    int best=b->top[0].time;
    int tier=g->goals;
    track_header(c,"MEDAL RIVALS");
    centered(&label,79,54,levels[g->book.options.track],c->place);
    map(c,79,117,43,-1);
    centered(&small,79,175,MUTED,"UP / DOWN   PICK");
    for(int i=0;i<3;i++) {
        int y=49+i*23,won=best && best<=c->medals[i];
        int current=tier==i+1;
        slant(150,y,230,21,5,current?WHITE:won?RGB(0x153f4f):ROW);
        if(current) {
            slant(150,y,4,21,5,ORANGE);
            chevron(142,y+10,1,4,ORANGE);
        }
        rosette(165,y+10,i+1);
        print_at(&label,179,y+5,current?INK:metal[i+1],award[i+1]);
        time_text(&label,249,y+5,current?INK:WHITE,c->medals[i]);
        if(won) {
            Ink tick=current?RGB(0x00786c):MINT;
            for(int t=0;t<2;t++) {
                line(345,y+9+t,349,y+13+t,tick);
                line(349,y+13+t,358,y+5+t,tick);
            }
        } else box(347,y+10,9,2,current?MUTED:RULE);
    }
    const Rival *rival=&rivals[g->book.options.track][tier-1];
    int personal=best && !g->rival_splits;
    const unsigned *splits=personal?b->splits:rival->splits;
    const char *label_text=personal?"PERSONAL BEST SPLITS":"RIVAL SPLITS";
    if(best) keycap(153,123,"F1",RULE,MINT);
    int left=best?182:153;
    print_at(&small,left,126,MUTED,label_text);
    int line_x=left+measure(&small,label_text)+10;
    box(line_x,130,380-line_x,1,RULE);
    for(int i=0;i<STAGES;i++) {
        int x=154+(i%2)*119,y=145+(i/2)*24;
        char name[]="CP1"; name[2]+=i;
        print_at(&label,x,y,i==CHECKS?MINT:MUTED,i==CHECKS?"END":name);
        time_text(&label,x+33,y,WHITE,splits[i]);
    }
    footer();
    action(3,114,"EXIT","TIMES");
    action(115,120,"F2","WATCH");
    primary(141,"EXE",tier==1?"VS GOLD":tier==2?"VS SILVER":"VS BRONZE");
}
static void leaderboard(const Game *g) {
    if(g->goals) { track_goals(g); return; }
    const Course *c=selected(g);
    const Board *b=scores(g);
    track_header(c,g->tab?"RECENT RUNS":"BEST TIMES");
    if(!b->finishes) {
        map(c,88,117,55,-1);
        print_at(&numerals,167,61,WHITE,c->place);
        print_at(&small,168,87,MUTED,"FINISH TO RECORD A TIME");
        awards(c,168,105,24);
    } else {
        print_at(&small,16,51,MUTED,g->tab?"RUN":"POS");
        print_at(&small,87,51,MUTED,"TIME");
        print_at(&small,166,51,MUTED,"DATE");
        print_at(&small,245,51,MUTED,"KM/H");
        print_at(&small,297,51,MUTED,"HITS");
        print_at(&small,344,51,MUTED,"RESET");
        for(int i=0;i<5;i++) {
            char s[16];
            int y=64+22*i,idx=g->part*5+i;
            const Result *r=(g->tab?b->last:b->top)+idx;
            int m=medal(c,r->time);
            int pb=r->time && r->id==b->top[0].id;
            slant(8,y,375,20,5,pb?RGB(0x153f4f):i&1?PANEL:ROW);
            if(!r->time) {
                centered(&small,105,y+6,RULE,"--:--.---");
                continue;
            }
            unsigned run=g->tab?r->id:(unsigned)idx+1;
            number(s,run,2);
            if(pb) slant(8,y,4,20,5,MINT);
            if(run<10000) centered(&label,29,y+5,pb?MINT:WHITE,s);
            else centered(&small,29,y+6,pb?MINT:WHITE,s+imax(0,(int)strlen(s)-5));
            if(m) rosette(55,y+10,m);
            time_text(&body,67,y+4,pb?MINT:WHITE,r->time);
            date_text(s,r->date);
            centered(&label,184,y+5,MUTED,s);
            number(s,r->peak,1); centered(&label,263,y+5,WHITE,s);
            number(s,r->hits,1); centered(&label,312,y+5,WHITE,s);
            number(s,r->resets,1); centered(&label,361,y+5,WHITE,s);
        }
        print_at(&small,14,179,MUTED,c->place);
        if(b->finishes>5)
            centered(&small,198,179,WHITE,g->part?"UP / DOWN   2/2":"UP / DOWN   1/2");
        char n[24];
        number(n,b->finishes,1);
        strcat(n,b->finishes==1?" RUN":" RUNS");
        aligned(&small,382,179,MUTED,n);
    }
    footer();
    action(0,85,"F1",g->tab?"TOP 10":"RECENT");
    action(85,86,"F2",b->finishes?"REPLAY":"DEMO");
    action(171,75,"F3","RIVALS");
    action(246,44,"EXIT","");
    primary(97,"EXE","RACE");
}

static void finish_camera(const Game *g) {
    const Options *o=&g->book.options;
    int phase=g->age*1024/FINISH_TICKS;
    int pb=g->rank==1;
    finish_view(&g->run,o->paint,game_detail(g),phase,o->night,o->gt);
    int y=10-(imax(0,118-phase)*imax(0,118-phase))/215;
    slant(88,y,207,36,12,SHADOW);
    slant(80,y,5,36,12,pb?GOLD:ORANGE);
    slant(299,y,5,36,12,pb?GOLD:ORANGE);
    flag(102,y+12,4,pb?GOLD:WHITE);
    flag(272,y+12,4,pb?GOLD:WHITE);
    centered(&subhead,198,y+7,WHITE,pb?"NEW BEST":"FINISH");
    slant(132,y+36,121,27,10,pb?GOLD:MINT);
    time_text(&numerals,153,y+41,INK,g->run.time);
}

static void results(const Game *g) {
    if(g->age<FINISH_TICKS && !g->save_warning) { finish_camera(g); return; }
    const Race *r=&g->run;
    const Course *c=r->course;
    int m=medal(c,r->time),pb=g->rank==1;
    heading(pb?"NEW BEST":"FINISH",c->name);
    flag(pb?148:107,15,4,pb?GOLD:MUTED);
    slant(-37,42,233,152,25,ROW);
    slant(194,42,2,152,25,RULE);
    time_text(&headline,15,57,WHITE,r->time);
    if(m) {
        rosette(23,107,m);
        print_at(&label,39,102,metal[m],award[m]);
    } else print_at(&label,17,102,MUTED,"FINISH");
    char n[18];
    if(g->rank) {
        strcpy(n,"RANK  #");
        number(n+7,g->rank,1);
        aligned(&label,191,102,pb?MINT:WHITE,n);
    } else aligned(&label,191,102,MUTED,"OUTSIDE 10");
    if(g->rival.path.medal && r->time<=g->previous) {
        print_at(&small,17,127,MINT,r->time==g->previous?"RIVAL MATCHED":"RIVAL BEATEN");
    } else if(m!=1) {
        int next=m?m-1:3;
        print_at(&small,17,127,metal[next],award[next]);
        time_text(&label,95,126,WHITE,c->medals[next-1]);
    } else {
        print_at(&small,17,127,GOLD,"ALL MEDALS EARNED");
    }
    box(16,149,166,1,RULE);
    number(n,kmh(r->peak),1); strcat(n," KM/H");
    print_at(&label,17,162,WHITE,n);
    number(n,r->scrapes,1); strcat(n,r->scrapes==1?" HIT":" HITS");
    aligned(&label,182,162,MUTED,n);

    print_at(&small,227,56,MUTED,"SPLITS");
    const char *vs[]={"VS BEST","VS GOLD","VS SILVER","VS BRONZE"};
    aligned(&small,380,56,MUTED,g->previous?vs[g->rival.path.medal]:"TIME");
    for(int i=0;i<STAGES;i++) {
        int y=73+i*27;
        char gate[]="CP 1"; gate[3]+=i;
        slant(219,y,161,23,4,i==CHECKS?RGB(0x153f4f):PANEL);
        print_at(&label,231,y+6,i==CHECKS?MINT:WHITE,i==CHECKS?"END":gate);
        if(g->previous) diff_text(&body,370,y+5,g->delta[i]);
        else time_text(&label,299,y+6,WHITE,r->splits[i]);
    }
    alert(g);
    footer();
    action(0,85,"EXIT","HOME");
    action(85,92,"F1","TIMES");
    action(177,95,"F2","NEXT");
    primary(120,"EXE","RETRY");
}

static void warning(const Game *g) {
    int save=g->page==UNSAVED;
    heading(save?"UNSAVED RUNS":"CLOCK ERROR",NULL);
    print_at(&body,17,66,GOLD,save?"COULD NOT VERIFY THE SAVE.":"CLOCK RESTORE FAILED.");
    print_at(&label,17,94,WHITE,save?"FREE STORAGE OR CHECK THE CTIME FILES.":"SAVING IS BLOCKED UNTIL CLOCKS RESTORE.");
    print_at(&label,17,116,MUTED,save?"EXIT KEEPS PLAYING WITH TIMES IN MEMORY.":"PRESS EXE TO RETRY THE RESTORE.");
    if(save) print_at(&label,17,151,CORAL,"F6 QUITS WITHOUT SAVING CHANGES.");
    footer();
    if(save) {
        action(3,114,"EXIT","HOME");
        action(118,140,"F6","DISCARD");
    }
    primary(115,"EXE","RETRY");
}
void draw_menus(const Game *g) {
    switch(g->page) {
    case HOME: home(g); break;
    case GARAGE: garage(g); break;
    case PAUSE: paused(g); break;
    case RESULTS: results(g); break;
    case RECORDS: leaderboard(g); break;
    case SETUP: setup(g); break;
    case CLOCK_MENU: clocks_page(g); break;
    case SPEED_TEST: speed_test(g); break;
    case CONFIRM: confirm(g); break;
    case HELP: help(g); break;
    case FAULT: case UNSAVED: warning(g); break;
    default: break;
    }
}
