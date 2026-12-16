/* Exercise the same clock owner, update loop and binary save codec used on
   device. Only register access and the two persistent files are simulated. */
#include "game.h"
#include "driver.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
/* Retain the actual clock programming and readback paths. Only the gint
   register accessors and panel are replaced for host runs. */
struct cpg_overclock_setting {
    uint32_t FLLFRQ,FRQCR,CS0BCR,CS2BCR,CS3BCR,CS5aBCR,CS0WCR,CS2WCR,CS3WCR,CS5aWCR;
};
static const struct cpg_overclock_setting boot={
    0x4384,0x0f011112,0x36da0400,0x36da3400,0x36db4400,0x17df0400,
    0x3c0,0x3c0,0x24d1,0x203c1
};
static struct cpg_overclock_setting regs;
static int machine,hardware,changes,restores,refuse_apply,refuse_restore;
static int panel,cpl,panel_writes,refuse_lcd,wrong_bus;
static int supported(void) { return machine; }
static int panel_detect(void) { return panel; }
static int r61524_get(int reg) { assert(reg==0x10 && hardware==1); return cpl; }
static void r61524_set(int reg,int value) {
    assert(reg==0x10 && hardware==1 && panel);
    panel_writes++;
    if(!refuse_lcd) cpl=value;
}
static int clock_get_speed(void) { return hardware; }
static void clock_set_speed(int n) {
    changes++;
    if(refuse_apply) return;
    hardware=n;
    regs.FRQCR=n;
}
static void cpg_get_overclock_setting(struct cpg_overclock_setting *s) { *s=regs; }
static void cpg_set_overclock_setting(const struct cpg_overclock_setting *s) {
    if(!memcmp(s,&boot,sizeof(boot))) {
        restores++;
        if(refuse_restore) return;
        hardware=1;
    } else {
        changes++;
        if(refuse_apply) return;
        hardware=0;
    }
    regs=*s;
    if(!hardware && wrong_bus) regs.CS3WCR=boot.CS3WCR;
}
static int domain_mhz(int shift) {
    unsigned base=32768u*((regs.FLLFRQ&2047)>>1)*(((regs.FRQCR>>24)&63)+1);
    return ((base>>(((regs.FRQCR>>shift)&15)+1))+500000)/1000000;
}
int clock_mhz(void) { return hardware?(int[]){0,118,59,96,236,192}[hardware]:domain_mhz(20); }
int clock_bus_mhz(void) { return hardware?(int[]){0,59,29,48,59,96}[hardware]:domain_mhz(8); }
#define CLOCK_TEST
#include "../src/clock.c"

typedef struct { int length; unsigned char bytes[SAVE_BYTES]; } Flash;
static Flash flash[2];
static int fail_write,corrupt,fail_read,writes;
int read_slot(int i,void *buf,int n) {
    assert(!owned && (i==0 || i==1));
    if(fail_read || flash[i].length>n) return -2;
    if(flash[i].length>0) memcpy(buf,flash[i].bytes,flash[i].length);
    return flash[i].length;
}
int write_slot(int i,const void *buf,int n) {
    assert(!owned && (i==0 || i==1) && !(n&1) && n<=SAVE_BYTES);
    writes++;
    if(fail_write) return 0;
    memcpy(flash[i].bytes,buf,n);
    flash[i].length=n;
    if(corrupt) flash[i].bytes[n/2]^=80;
    return 1;
}
uint16_t today(void) { return 26<<9|12<<5|12; }
static void reset(void) {
    memset(flash,0,sizeof(flash));
    flash[0].length=flash[1].length=-1;
    machine=hardware=panel=1;
    regs=boot; cpl=32;
    panel_writes=refuse_lcd=wrong_bus=saved_cpl=0;
    changes=restores=refuse_apply=refuse_restore=owned=failed=0;
    fail_write=corrupt=fail_read=writes=0;
}

static Game g;
static void key(int k) { game_tick(&g,4,k,k); }
static void step(int time,unsigned k) {
    for(int j=0;j<time && g.page==PLAY;j+=7) game_tick(&g,imin(7,time-j),k,0);
}
static int trace_pose(const Trace *trace,int t,GhostPose *pose) {
    GhostPath path=saved_path(trace);
    return ghost_pose(&path,t,pose);
}
static void run(Race *r,int track,int skill,int wait) {
    race_init(r,courses+track);
    for(int i=0;i<START_TICKS+wait;i++) race_step(r,0);
    assert(r->time==wait);
    unsigned input=0;
    for(int t=0;t<180*HZ && !complete(r);t++) {
        if(!(t%6)) input=test_drive(r,skill);
        race_step(r,input);
        assert(r->speed>=0 && r->speed<=92*256);
        assert(r->trace.n<=GHOST_CAP);
        assert(distance(r)>=0 && distance(r)<(r->course->count+1)*STEP);
    }
    assert(complete(r) && r->trace.n==(r->time+r->trace.step-1)/r->trace.step+1);
    assert(r->trace.duration==r->time);
    GhostPose pose;
    assert(trace_pose(&r->trace,r->time-1,&pose));
    assert(pose.dist<=r->course->count*STEP+STEP);
    assert(!trace_pose(&r->trace,r->time,&pose));
    assert(r->splits[0]>0);
    for(int j=1;j<STAGES;j++) assert(r->splits[j]>r->splits[j-1]);
    assert(r->time==r->splits[CHECKS]);
}
static void controls(void) {
    reset();
    assert(elapsed(2,24u*60*60*HZ-3)==5);
    assert(elapsed(4,2)==2);
    char s[24];
    duration(s,1); assert(!strcmp(s,"00:00.008"));
    duration(s,MAX_TIME); assert(!strcmp(s,"59:59.992"));
    duration(s,60*HZ); assert(!strcmp(s,"01:00.000"));
    duration(s,-1); assert(!strcmp(s,"--:--.---"));
    for(int i=0;i<COURSES;i++) {
        const Course *c=courses+i;
        assert(c->gates[CHECKS]==c->count);
        assert(medal(c,0)==0 && medal(c,c->medals[2]+1)==0);
        for(int j=0;j<3;j++) assert(medal(c,c->medals[j])==j+1);
        Race r;
        run(&r,i,1,0);
        assert(medal(c,r.time)==1 && !r.respawns);
        GhostPose pose;
        assert(!trace_pose(&r.trace,-1,&pose));
        assert(!trace_pose(&r.trace,r.time+1,&pose));
        assert(trace_pose(&r.trace,0,&pose) && pose.dist==0);
        int flying=0;
        for(int t=0;t<r.time-r.trace.step;t+=2) {
            assert(trace_pose(&r.trace,t,&pose));
            assert(pose.dist>=0 && pose.dist<=(c->count+1)*STEP);
            if(pose.lift>32) flying++;
        }
        assert(flying>0);
        int driven=r.time;
        run(&r,i,0,0);
        assert(driven<r.time && r.scrapes);
        /* Different rendering cadences must agree to the RTC tick. */
        for(int j=0;j<5;j++) {
            reset();
            game_init(&g); g.book.options.track=i;
            key(K_OK);
            int n=0;
            while(g.page==PLAY && n<200*HZ) {
                int dt=(int[]){1,3,6,11,1+(n*13%19)}[j];
                game_tick(&g,dt,K_OPTN,0);
                n+=dt;
            }
            assert(g.page==RESULTS && g.run.time==r.time && g.rank==1);
            assert(!g.dirty && !g.save_warning && writes==1);
            assert(!memcmp(r.splits,g.run.splits,sizeof(r.splits)));
        }
    }
    reset(); game_init(&g);
    assert(!g.book.options.auto_gas);
    key(K_OK); step(START_TICKS+HZ,0);
    assert(!distance(&g.run) && !g.run.time && g.waiting);
    key(K_F2);
    step(HZ,K_OK|K_SHIFT);
    assert(!g.run.respawns && !g.run.time && g.waiting);
    step(2*HZ,K_UP);
    assert(g.run.speed>40*256 && !g.waiting && g.run.time==2*HZ);
    int v=g.run.speed;
    step(40,K_SHIFT); assert(g.run.speed<v && g.run.braking);
    game_tick(&g,6,0,K_LEFT);
    assert(g.run.steer<0);
    key(K_F1);
    assert(!g.run.time && g.run.countdown==HZ);
    step(HZ+144,K_UP); step(55,K_UP|K_ALPHA|K_RIGHT);
    assert(g.run.drifting && g.run.drift_charge>=50);
    step(2,K_UP);
    assert(!g.run.drifting && g.run.boost>0);
    step(12*HZ,K_UP); int t=g.run.time;
    assert(g.run.gate>0);
    key(K_F2);
    assert(g.run.respawns>0 && g.run.time>t && g.run.stun);
    assert(distance(&g.run)==g.run.course->gates[g.run.gate-1]*STEP);
    key(K_BACK); t=g.run.time;
    assert(g.page==PAUSE); game_tick(&g,12*HZ,0,0); assert(g.run.time==t);
    key(K_F3); key(K_DOWN); key(K_RIGHT); key(K_BACK);
    assert(g.page==PAUSE && g.book.options.detail==DETAIL_FULL);
    key(K_OK); assert(g.page==PLAY && g.run.time==t);
    game_tick(&g,1000000,0,0); assert(g.page==PAUSE && g.run.time==t);
    key(K_F2); assert(g.page==HOME && !scores(&g)->finishes);
    key(K_OK); step(START_TICKS+HZ,0); key(K_F6);
    assert(g.book.options.auto_gas && !g.waiting);
    step(HZ,0); assert(distance(&g.run)>0);
    key(K_F6); assert(!g.book.options.auto_gas);
    step(HZ,K_OK); assert(g.run.time>2*HZ);
    key(K_BACK); key(K_F2);
    key(K_F3); key(K_DOWN); key(K_DOWN); key(K_DOWN); key(K_OK);
    key(K_BACK); assert(g.book.options.auto_gas);
    game_init(&g); assert(g.book.options.auto_gas);
    puts("ok  128 Hz timing, 6 gold runs, frame cadence, jumps, drift, brake, recovery, pause");
}

static void results(void) {
    static Book book,copy;
    reset(); records_new(&book);
    Race r;
    race_init(&r,courses);
    assert(records_add(&book,0,&r,today())==0 && !book.boards[0].finishes);
    run(&r,0,1,0);
    assert(!records_add(&book,1,&r,today()) && !records_add(&book,-1,&r,today()));
    for(int t=0;t<COURSES;t++) {
        for(int j=0;j<17;j++) {
            run(&r,t,j%2,(j*13%11)*HZ);
            int rank=records_add(&book,t,&r,today());
            const Board *b=&book.boards[t];
            assert(!rank || b->top[rank-1].id==b->finishes);
            assert(b->last[0].time==(unsigned)r.time && b->finishes==(unsigned)j+1);
            for(int k=1;k<imin(j+1,10);k++) {
                assert(b->top[k-1].time<=b->top[k].time);
                assert(b->last[k-1].id==b->last[k].id+1);
            }
            assert(records_save(&book));
            assert(!records_load(&copy));
            assert(copy.serial==book.serial);
            for(int i=0;i<COURSES;i++) {
                const Board *a=book.boards+i,*b2=copy.boards+i;
                assert(a->finishes==b2->finishes);
                assert(!memcmp(a->top,b2->top,sizeof(a->top)));
                assert(!memcmp(a->last,b2->last,sizeof(a->last)));
                assert(!memcmp(a->splits,b2->splits,sizeof(a->splits)));
                assert(!memcmp(&a->best,&b2->best,4+a->best.n*sizeof(Sample)));
                assert(a->best.skin==b2->best.skin && a->best.duration==b2->best.duration);
            }
        }
    }
    unsigned serial=book.serial;
    int latest=serial&1;
    Flash original=flash[latest];
    for(int bit=0;bit<32;bit++) {
        flash[latest]=original;
        flash[latest].bytes[bit*original.length/32]^=1u<<(bit&7);
        assert(records_load(&copy)==1 && copy.serial==serial-1);
    }
    flash[latest]=original;
    flash[latest].length-=3;
    assert(records_load(&copy)==1 && copy.serial==serial-1);
    flash[latest]=original;
    flash[latest].length=SAVE_BYTES+1;
    assert(records_load(&copy)==1 && copy.serial==serial-1);
    flash[latest]=original;
    corrupt=1;
    assert(!records_save(&book) && book.serial==serial);
    assert(records_load(&copy)==1 && copy.serial==serial);
    corrupt=0; assert(records_save(&book));
    assert(!records_load(&copy) && copy.serial==serial+1);
    fail_write=1;
    assert(!records_save(&book) && book.serial==serial+1);
    fail_write=0; fail_read=1;
    assert(!records_save(&book)); fail_read=0;
    assert(records_load(&copy)==0 && copy.serial==serial+2);
    reset(); records_new(&book);
    run(&r,0,1,0);
    assert(records_add(&book,0,&r,today())==1);
    unsigned first=book.boards[0].top[0].id;
    for(int j=2;j<=11;j++)
        assert(records_add(&book,0,&r,today())==(j==11?0:j));
    assert(book.boards[0].top[0].id==first);
    book.serial=0xffffffffu;
    assert(records_save(&book) && book.serial==2 && !records_load(&copy) && copy.serial==2);
    puts("ok  top 10 and recent 10, stable ties, 102 saves, CRC, fallback, read and write failures");

    records_new(&book);
    for(int i=0;i<COURSES;i++) {
        run(&r,i,1,(int[]){190,720,3490,190,600,3420}[i]*HZ);
        assert((r.trace.step==(int[]){32,64,512,32,64,512}[i]));
        assert(records_add(&book,i,&r,today())==1 && records_save(&book));
    }
    assert(!records_load(&copy));
    for(int i=0;i<COURSES;i++)
        assert(copy.boards[i].best.n==book.boards[i].best.n);
    printf("ok  long runs through 58 minutes, %d byte save\n",flash[book.serial&1].length);
}

static void select_clock(int which) {
    assert(g.page==HOME || g.page==PAUSE);
    key(K_F3); key(K_OK);
    assert(g.page==CLOCK_MENU);
    for(int i=0;i<CLOCKS && g.proposal!=which;i++) key(K_DOWN);
    key(K_OK);
    if(which) {
        assert(g.page==CONFIRM && hardware==1);
        key(K_OK); assert(g.page==CONFIRM);
        key(K_F6);
    }
    assert(g.page==SETUP && g.clock==which);
    key(K_BACK);
}
static void clock_checks(void) {
    reset(); game_init(&g);
    assert(!clock_race(-1) && !clock_race(CLOCKS));
    machine=0;
    assert(clock_probe()==CLOCK_LOCKED && !clock_race(CLOCK_VERY_HIGH));
    key(K_F3); key(K_OK); key(K_DOWN); key(K_OK); key(K_F6);
    assert(g.page==CLOCK_MENU && g.clock==0 && !changes);
    key(K_BACK); key(K_BACK);
    machine=1; hardware=3;
    assert(clock_probe()==CLOCK_CHANGED && !clock_race(CLOCK_ECO));
    key(K_OK); assert(hardware==3 && !changes); key(K_BACK); key(K_F2);
    assert(hardware==3 && !restores);
    hardware=1;
    key(K_F3); key(K_OK); key(K_DOWN); key(K_OK); key(K_BACK);
    key(K_BACK); key(K_BACK);
    assert(!changes && g.clock==0 && g.page==HOME);
    for(int p=1;p<CLOCKS;p++) {
        reset(); game_init(&g); select_clock(p);
        assert(g.page==HOME && !changes && !writes);
        key(K_OK);
        assert(owned==p && g.page==PLAY && hardware==clocks[p].preset);
        assert(clock_mhz()==clocks[p].cpu && clock_bus_mhz()==clocks[p].bus);
        assert(cpl==32-clocks[p].lcd_steps);
        if(clocks[p].fll) {
            assert(domain_mhz(12)==clock_bus_mhz() && domain_mhz(0)<=32);
            assert(regs.CS3WCR==0x24d3 && regs.CS0WCR==0x4c0);
            assert(regs.CS5aWCR==boot.CS5aWCR && regs.CS5aBCR==boot.CS5aBCR);
        }
        key(K_DEL); assert(g.run.countdown==HZ && changes==1 && !restores);
        key(K_BACK);
        assert(g.page==PAUSE && hardware==1 && changes==1 && restores==1);
        assert(cpl==32 && !memcmp(&regs,&boot,sizeof(boot)));
        key(K_F3); key(K_DOWN); key(K_DOWN); key(K_OK); key(K_BACK);
        assert(writes==1 && g.book.options.camera==1 && !owned);
        key(K_OK); assert(owned==p && changes==2);
        key(K_F4); key(K_F5);
        step(100*HZ,K_UP);
        assert(g.page==RESULTS && g.rank==1 && !owned && hardware==1);
        assert(g.book.serial==2 && writes==2 && restores==2);
        key(K_OK); assert(g.page==PLAY && owned==p);
        key(K_MENU); assert(g.page==QUIT && !owned && restores==3 && hardware==1);
        assert(cpl==32 && panel_writes==(clocks[p].lcd_steps?6:0));
        game_init(&g); assert(g.clock==0 && g.book.options.camera==1);
        assert(g.book.options.show_fps && !g.book.options.ghost && scores(&g)->finishes==1);
    }
    reset(); panel=0;
    assert(!clock_panel() && clock_race(CLOCK_EXTREME) && clock_mhz()==252);
    assert(!panel_writes && clock_leave());
    reset(); cpl=20;
    assert(clock_race(CLOCK_EXTREME) && cpl==18 && clock_leave() && cpl==20);
    reset(); cpl=0xffff;
    assert(clock_race(CLOCK_MAX) && !panel_writes && clock_leave());
    reset(); refuse_lcd=1;
    assert(!clock_race(CLOCK_TURBO) && !changes && !owned && failed && cpl==32);
    reset(); wrong_bus=1;
    assert(!clock_race(CLOCK_MAX) && hardware==1 && !owned && failed && cpl==32);
    reset(); assert(clock_race(CLOCK_EXTREME)); refuse_lcd=1;
    assert(!clock_leave() && failed && owned && hardware==1 && cpl==26);
    refuse_lcd=0; assert(clock_leave() && !owned && cpl==32);
    reset(); game_init(&g); select_clock(CLOCK_HIGH); key(K_OK);
    key(K_BACK); select_clock(CLOCK_NORMAL);
    key(K_OK); assert(g.page==PLAY && hardware==1 && !owned);
    reset(); game_init(&g); select_clock(CLOCK_HIGH); refuse_apply=1; key(K_OK);
    assert(g.page==CLOCK_MENU && !g.clock && !owned && failed && hardware==1);
    assert(clock_probe()==CLOCK_FAULT && changes==1 && restores==1 && !writes);
    key(K_BACK); key(K_BACK); key(K_OK);
    assert(g.page==PLAY && changes==1 && !owned);
    reset(); game_init(&g); select_clock(CLOCK_VERY_HIGH); key(K_OK);
    refuse_restore=1; step(100*HZ,K_UP);
    assert(g.page==FAULT && !writes && owned && failed);
    key(K_OK); assert(g.page==FAULT && !writes);
    refuse_restore=0; key(K_OK);
    assert(g.page==RESULTS && hardware==1 && !owned && writes==1);
    assert(scores(&g)->finishes==1 && clock_probe()==CLOCK_FAULT);
    reset(); game_init(&g); select_clock(CLOCK_VERY_HIGH); key(K_OK);
    step(34*HZ,0);
    assert(g.page==PAUSE && !g.run.time && !owned && hardware==1);
    key(K_OK); step(HZ,K_OPTN);
    assert(g.page==PLAY && owned && g.run.time==HZ);
    key(K_MENU); assert(!owned && hardware==1);
    puts("ok  opt-in profiles, clock locks, pause, resume, retry, finish, exit, failed changes, rollback");
}

static void menus(void) {
    reset(); game_init(&g);
    assert(g.page==HOME && g.book.options.detail==2);
    key(K_LEFT); assert(selected(&g)==courses+COURSES-1);
    key(K_RIGHT); key(K_F2); key(K_LEFT);
    assert(g.page==GARAGE && g.book.options.paint==PAINTS-1);
    key(K_BACK); assert(!g.book.options.paint);
    key(K_F2); key(K_RIGHT); key(K_OK);
    assert(g.page==HOME && g.book.options.paint==1);
    key(K_F4); assert(g.page==HELP); key(K_BACK);
    key(K_F1); assert(g.page==RECORDS);
    key(K_F2); assert(g.page==REPLAY && g.rival.path.medal==1);
    key(K_BACK); assert(g.page==RECORDS && !scores(&g)->finishes); key(K_OK);
    step(100*HZ,K_OK);
    assert(g.page==RESULTS); key(K_F1); key(K_F3);
    assert(g.page==RECORDS && g.goals);
    key(K_RIGHT); assert(g.goals && !scores(&g)->finishes);
    key(K_LEFT); key(K_BACK);
    assert(g.page==RECORDS && !g.goals && scores(&g)->finishes);
    key(K_F2);
    assert(g.page==REPLAY);
    game_tick(&g,3*HZ,0,0);
    int t=g.run.time;
    assert(t==3*HZ && g.run.speed>0);
    key(K_OK); assert(g.replay_halt);
    game_tick(&g,HZ,0,0);
    assert(g.run.time==t);
    assert(g.replay_camera==DIRECTOR && !g.replay_clean && !g.replay_slow);
    key(K_F3); key(K_F4); key(K_F6); key(K_ALPHA);
    assert(g.replay_camera==CHASE && g.replay_clean && g.replay_slow && g.replay_night);
    assert(g.run.time==t && !g.book.options.night);
    key(K_OK);
    game_tick(&g,7,0,0); game_tick(&g,9,0,0);
    assert(g.run.time==t+10);
    key(K_OK); key(K_F1); assert(!g.run.time);
    key(K_F4); key(K_F6); key(K_OK);
    game_tick(&g,t-4,0,0); key(K_OK); assert(g.run.time==t);
    key(K_RIGHT);
    assert(g.run.time==t+5*HZ);
    key(K_LEFT); key(K_LEFT); assert(!g.run.time);
    key(K_OK); game_tick(&g,120*HZ,0,0);
    assert(g.page==RECORDS && scores(&g)->finishes==1);
    key(K_RIGHT); key(K_F1); assert(g.tab==1 && !scores(&g)->finishes);
    key(K_F6); fail_write=1; step(100*HZ,K_UP);
    assert(g.page==RESULTS && g.save_warning && g.dirty);
    key(K_BACK); key(K_BACK); assert(g.page==UNSAVED && g.dirty);
    key(K_BACK); assert(g.page==HOME && scores(&g)->finishes==1);
    fail_write=0; key(K_F5); assert(!g.save_warning && !g.dirty);
    game_exit(&g); assert(g.page==QUIT);
    game_init(&g); assert(g.book.options.paint==1 && scores(&g)->finishes==1);
    key(K_RIGHT); fail_write=1; key(K_MENU); assert(g.page==UNSAVED);
    key(K_F6); assert(g.page==QUIT);
    puts("ok  menu navigation, settings, garage, replay controls, unsaved runs and retry");
}
static void driving_features(void) {
    reset(); game_init(&g);
    key(K_ALPHA); key(K_F2); key(K_F1); key(K_RIGHT); key(K_OK);
    key(K_OK); key(K_F3); key(K_F3); key(K_F3);
    assert(g.book.options.camera==DRIVER);
    step(START_TICKS+HZ,K_OPTN);
    int speed=g.run.speed;
    assert(g.run.cells==1);
    key(K_VARS);
    assert(g.run.speed>speed+25*256 && g.run.nitro && !g.run.cells);
    g.run.cells=1;
    step(HZ,K_VARS|K_OPTN);
    assert(!g.run.nitro && g.run.cells==1);
    GhostPose ghost;
    assert(trace_pose(&g.run.trace,HZ+16,&ghost));
    assert(ghost.action==BOOSTING && ghost.boost);
    step(2,K_OPTN); key(K_VARS);
    assert(!g.run.cells && g.run.nitro);
    key(K_BACK); key(K_F2);
    game_init(&g);
    assert(g.book.options.night && g.book.options.gt && g.book.options.paint==1);
    assert(g.book.options.camera==DRIVER && g.book.options.detail==DETAIL_AUTO);
    /* The demonstration takes the first jump and rolls on Cloud Pass. */
    key(K_RIGHT); key(K_RIGHT); key(K_OK);
    int inverted=0;
    for(int i=0;i<85*HZ && g.page==PLAY;i++) {
        game_tick(&g,1,demonstration(&g.run),0);
        if(!inverted && iabs(g.run.twist-32768)<1024) inverted=g.run.time;
        if(g.run.reward) assert(g.run.cells==3);
    }
    assert(g.page==RESULTS && inverted && g.run.rolls && g.rank==1);
    game_init(&g);
    /* Switch cars before viewing the PB. The replay keeps the recorded GT. */
    key(K_F2); key(K_F1); key(K_LEFT); key(K_OK);
    assert(!g.book.options.gt && g.book.options.paint==0);
    assert(trace_pose(&scores(&g)->best,inverted,&ghost));
    assert(ghost.skin==8);
    assert(ghost.lift && iabs(ghost.twist-32768)<4096);
    key(K_F1); key(K_F2); game_tick(&g,inverted,0,0);
    assert(g.page==REPLAY && g.run.twist==ghost.twist && g.run.airborne);
    key(K_BACK); key(K_OK);
    assert(g.page==PLAY);
    for(int i=0;i<inverted+START_TICKS;i++) game_tick(&g,1,demonstration(&g.run),0);
    assert(g.run.time==inverted && iabs(pace_delta(&g))<=1);
    race_recover(&g.run);
    assert(pace_delta(&g)>0);
    puts("ok  GT and night settings, cockpit, tap nitro, jump reward, saved barrel roll replay");
}

static void medal_rivals(void) {
    for(int course=0;course<COURSES;course++) for(int tier=1;tier<=3;tier++) {
        reset(); game_init(&g);
        g.book.options.ghost=0;
        g.book.options.track=course;
        const Course *c=selected(&g);
        int goal=c->medals[tier-1];
        key(K_F1); key(K_F3);
        for(int i=1;i<tier;i++) key(K_DOWN);
        assert(g.goals==tier && g.page==RECORDS);
        key(K_F2);
        assert(g.page==REPLAY && g.rival.path.medal==tier && g.rival.path.duration==goal);
        assert(g.rival.splits[CHECKS]==(unsigned)goal);
        int rolls=0,rotated=0;
        for(int t=1;t<goal;t++) {
            game_tick(&g,1,0,0);
            assert(g.run.time==t && g.page==REPLAY);
            if(g.run.twist && !rotated) rolls++;
            rotated=g.run.twist!=0;
        }
        int ramps=0;
        for(int k=0;k<c->count;k++)
            ramps+=!!(c->path[k].flags&RAMP) && !(c->path[k+1].flags&RAMP);
        assert(rolls==ramps);
        game_tick(&g,1,0,0);
        assert(g.page==RECORDS && g.goals==tier && !scores(&g)->finishes && !writes);
        key(K_OK);
        assert(g.page==PLAY && show_rival(&g) && g.rival.path.medal==tier);
        key(K_F4); assert(!show_rival(&g) && !g.book.options.ghost);
        key(K_F4); key(K_F1); assert(g.rival.path.medal==tier && show_rival(&g));
        step(180*HZ,K_OPTN);
        assert(g.page==RESULTS && scores(&g)->finishes==1 && g.previous==goal);
        assert(g.delta[CHECKS]==g.run.time-goal && g.rank==1);
        key(K_OK); assert(g.rival.path.medal==tier);
        key(K_BACK); key(K_F2); key(K_F1);
        key(K_F3); key(K_F1); assert(g.goals==1 && g.rival_splits);
        key(K_BACK); key(K_F2);
        assert(g.page==REPLAY && !g.rival.path.medal && g.rival.path.frame==scores(&g)->best.frame);
        key(K_BACK); key(K_BACK); key(K_OK);
        assert(g.page==PLAY && !g.rival.path.medal && !show_rival(&g));
    }
    puts("ok  18 exact medal rivals, clean replays, every jump, retries, splits and personal ghosts");
}

static void speed_test(void) {
    reset(); game_init(&g);
    Detail test={.level=2};
    for(int i=0;i<5;i++) detail_step(&test,5);
    assert(test.level==1);
    detail_step(&test,9); assert(test.level==0);
    for(int i=0;i<100;i++) detail_step(&test,3);
    assert(test.level==2);
    key(K_F5); assert(g.page==SPEED_TEST);
    key(K_OK);
    for(int i=0;i<SPEED_TEST_TICKS/4;i++) {
        assert(g.page==TEST_RUN && game_detail(&g)==2);
        game_tick(&g,4,0,0);
    }
    assert(g.page==SPEED_TEST && g.results[0][CLOCK_NORMAL].low==32 && g.results[0][CLOCK_NORMAL].average10==320);
    assert(g.results[0][CLOCK_NORMAL].mhz==118 && g.results[0][CLOCK_NORMAL].bus==59 && g.run.rolls==1);
    key(K_F3); key(K_DOWN); key(K_DOWN); key(K_OK); key(K_F6);
    assert(g.page==SPEED_TEST && hardware==1);
    key(K_OK);
    assert(g.page==TEST_RUN && hardware==4);
    for(int i=0;i<SPEED_TEST_TICKS/2;i++) game_tick(&g,2,0,0);
    assert(g.results[0][CLOCK_VERY_HIGH].mhz==236 && g.results[0][CLOCK_VERY_HIGH].low==64 && g.results[0][CLOCK_VERY_HIGH].average10==640);
    assert(g.results[0][CLOCK_NORMAL].mhz==118 && hardware==1 && !owned);
    key(K_OK); key(K_BACK); assert(g.page==SPEED_TEST && hardware==1);
    key(K_BACK); assert(g.page==HOME && !writes);
    for(int i=0;i<COURSES;i++) assert(!g.book.boards[i].finishes);
    key(K_F3); key(K_DOWN); key(K_RIGHT); key(K_RIGHT);
    assert(g.book.options.detail==DETAIL_ULTRA && game_detail(&g)==ULTRA);
    key(K_F5); assert(g.page==SPEED_TEST && g.bench_ultra);
    key(K_OK); assert(game_detail(&g)==ULTRA && g.page==TEST_RUN);
    for(int i=0;i<SPEED_TEST_TICKS/3;i++) game_tick(&g,3,0,0);
    assert(g.page==SPEED_TEST && g.results[1][CLOCK_VERY_HIGH].average10==427);
    assert(g.results[0][CLOCK_VERY_HIGH].average10==640 && g.results[1][CLOCK_NORMAL].mhz==0);
    key(K_F1); assert(!g.bench_ultra);
    key(K_OK); assert(game_detail(&g)==FULL);
    key(K_BACK); key(K_BACK); assert(g.page==SETUP && game_detail(&g)==ULTRA);
    key(K_BACK); game_init(&g);
    assert(g.book.options.detail==DETAIL_ULTRA && game_detail(&g)==ULTRA && !g.clock);
    puts("ok  adaptive detail, independent Full and Ultra tests, saved graphics, no saved test times");
}

static void inversions(void) {
    for(int i=3;i<COURSES;i++) {
        const Course *c=courses+i;
        int loops=0,pads=0,jumps=0,entry=0;
        for(int k=1;k<c->count;k++) {
            const Slice *s=c->path+k;
            if((s->flags&GAP) && !(s[-1].flags&GAP)) jumps++;
            assert(iabs(anglediff(s->pitch,s[-1].pitch))<1400);
            if(!s->pitch) continue;
            if(!s[-1].pitch) entry=k-1;
            if(s[-1].pitch<32768 && s->pitch>=32768) {
                assert(s->y-c->path[entry].y>50*256);
                loops++;
            }
            if(!(s->flags&BOOST) || (s[-1].flags&BOOST)) continue;
            assert(s->pitch>=24576 && s->pitch<=40960);
            pads++;
            for(int hit=0;hit<=1;hit++) {
                Race r;
                race_init(&r,c);
                int x=(hit?1:-1)*s->pad*256;
                r.countdown=r.cells=0;
                r.progress=k*STEP*HZ;
                r.height=surface(c,k*STEP,x)*HZ;
                r.lateral=x*HZ;
                r.speed=60*256;
                while(r.gate<CHECKS && c->gates[r.gate]<k) r.gate++;
                for(int t=0;t<16;t++) race_step(&r,GAS);
                assert(!!r.apex==hit && r.cells==hit);
            }
        }
        assert(loops==i-2 && pads==loops && jumps==i+1);
    }
    puts("ok  six continuous inversions, apex hits and misses, fifteen jumps");
}

int main(void) {
    controls();
    results();
    clock_checks();
    menus();
    driving_features();
    inversions();
    medal_rivals();
    speed_test();
    puts("all checks passed");
}
