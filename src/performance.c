#include "performance.h"

void detail_step(Detail *d,int ticks) {
    if(!ticks || ticks>HZ) return;
    d->window+=ticks;
    d->frames++;
    if(d->frames<5 && ticks<7) return;
    /* At 128 Hz, 20 ticks for five frames is 32 FPS. A single 4-tick
       sample shouldn't keep us at reduced detail through a whole lap. */
    if(d->window*32>=d->frames*HZ || ticks>=7) {
        if(d->level>0) d->level--;
        d->headroom=0;
    } else if(d->window*37<=d->frames*HZ) {
        d->headroom+=d->window;
        if(d->headroom>HZ) {
            if(d->level<2) d->level++;
            d->headroom=0;
        }
    } else d->headroom=imax(0,d->headroom-d->window);
    d->frames=d->window=0;
}

void meter_push(Meter *m,int now) {
    /* Actual displayed-frame intervals, in RTC ticks. The oldest
       timestamp is excluded from the half-open one-second window. */
    m->history[m->frames%(HZ+1)]=now;
    m->frames++;
    while(m->oldest<m->frames && m->history[m->oldest%(HZ+1)]<=now-HZ) m->oldest++;
    if(now>=HZ && (!m->low || m->frames-m->oldest<m->low)) m->low=m->frames-m->oldest;
}

int meter_average10(const Meter *m,int now) {
    return now?(m->frames*HZ*10+now/2)/now:0;
}

/* Follow the same racing line at every clock speed, steering once per
   physics tick. Only used in the non-scoring, fixed-settings speed test. */
unsigned demonstration(const Race *r) {
    int d=distance(r),x=offset(r),speed=r->speed>>8;
    int look=d+speed/6*256;
    int curve=anglediff(tangent(r->course,look+STEP),tangent(r->course,look));
    const Slice *s=&r->course->path[d>>10];
    int target=0;
    for(int i=0;i<20;i++) if(s[i].flags&BOOST) {
        target=s[i].pad*230;
        break;
    }
    int force=((target-x)*2-r->side)*4+curve*speed*speed/90;
    return GAS|(r->airborne?DRIFT:0)|(force>300?RIGHT:force<-300?LEFT:0);
}
