/* Record medal runs at build time using only inputs accepted by race_step.
   A steering decision lasts four ticks, the same as a 32 FPS player. */
#include "race.h"
#include <stdio.h>
#include <stdlib.h>

static unsigned drive(const Race *r,int cruise,int lead) {
    int d=distance(r),v=r->speed>>8;
    int ahead=d+v*lead*2;
    int curve=anglediff(tangent(r->course,ahead+STEP),tangent(r->course,ahead));
    const Slice *road=&r->course->path[d>>10];
    int lane=0,pad=0;
    for(int i=0;i<TAIL;i++) {
        if(!pad && (road[i].flags&BOOST)) {
            lane=road[i].pad*256*95/100;
            pad=1;
        }
        if(i<=15 && (road[i].flags&RAMP)) cruise=imax(cruise,64*256);
    }
    /* Aim through the next bend and damp the steering as the car reaches
       its lane. Keep enough speed for the jump, including on bronze. */
    int force=(lane-offset(r)-r->side)*4+curve*v*v*63/20861-r->steer*9/8;
    unsigned input=GAS;
    if(r->speed>cruise && !r->airborne) input=r->speed>cruise+5*256?BRAKE:0;
    if(r->airborne || (road->flags&RAMP)) input|=DRIFT;
    if(force>320) input|=RIGHT;
    if(force<-320) input|=LEFT;
    return input;
}

static int record(Race *r,const Course *c,int goal,int cruise,int lead) {
    race_init(r,c);
    r->countdown=0;
    unsigned held=GAS;
    while(!complete(r) && r->time<goal) {
        if(!(r->time%4)) held=drive(r,cruise,lead);
        race_step(r,held);
        if(r->respawns || r->scrapes) return 0;
    }
    return complete(r) && r->time==goal;
}

static void find_run(Race *r,int course,int tier) {
    const Course *c=courses+course;
    /* Starting points in Q8 m/s for the search. If the physics changes,
       never stretch a recording or edit its checkpoints to fit a medal. */
    static const int speeds[COURSES][3]={
        {15896,13645,10601},{16424,13266,9875},{16718,13157,9678},
        {15232,12367,9499},{15061,12337,9422},{14991,12155,9322}
    };
    static const int lead[COURSES][3]={{13,12,12},{13,12,12},{12,12,13},
        {12,12,12},{12,12,12},{12,12,13}};
    int jumps=0;
    for(int i=0;i<c->count;i++)
        if((c->path[i].flags&RAMP) && !(c->path[i+1].flags&RAMP)) jumps++;
    for(int attempt=0;attempt<4096;attempt++) {
        int offset=(attempt+1)/2*(attempt&1?1:-1);
        if(record(r,c,c->medals[tier],speeds[course][tier]+offset,lead[course][tier])
                && r->rolls==jumps) return;
    }
    fprintf(stderr,"No clean medal run for %s, tier %d\n",c->name,tier+1);
    exit(1);
}

int main(void) {
    /* One static initializer per car. A full Trace reserves space for
       1,536 samples, so emit only the occupied part of each recording. */
    static const int paint[3]={3,4,0};
    puts("#include \"race.h\"\nconst Rival rivals[COURSES][3]={");
    for(int c=0;c<COURSES;c++) {
        puts("{");
        for(int t=0;t<3;t++) {
            Race r;
            find_run(&r,c,t);
            const Trace *tr=&r.trace;
            int skin=1+paint[t]+((t+c)&1)*PAINTS;
            printf("{.path={(const Sample[]){\n");
            for(int j=0;j<tr->n;j++) {
                const Sample *s=tr->frame+j;
                printf("{%u,%d,%u,%u,%u},\n",s->distance,s->offset,s->air,s->heading,s->event);
            }
            printf("},%u,%u,%d,%d,%d,%d},.splits={",tr->n,tr->step,r.time,skin,t+1,tr->unit);
            for(int j=0;j<STAGES;j++) printf("%d,",r.splits[j]);
            puts("}},");
            fprintf(stderr,"%s tier %d  %5.3fs  %d rolls  %d samples\n",
                r.course->name,t+1,r.time/(double)HZ,r.rolls,tr->n);
        }
        puts("},");
    }
    puts("};");
    return ferror(stdout)!=0;
}
