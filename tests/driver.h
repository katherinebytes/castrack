#ifndef TEST_DRIVER_H
#define TEST_DRIVER_H
#include "race.h"

/* Quick steering inputs from road geometry. Used only by desktop tests. */
static unsigned test_drive(const Race *r,int skill) {
    if(!skill) return GAS;
    int d=distance(r);
    int x=offset(r);
    const Slice *s=&r->course->path[d>>10];
    int look=(r->speed>>8)/6;
    int dest=0;
    int target=d+look*256;
    int curve=anglediff(tangent(r->course,target+STEP),tangent(r->course,target));
    for(int i=0;i<20;i++) {
        if(s[i].flags&BOOST) { dest=s[i].pad*230; break; }
    }
    int desired=(dest-x)*2;
    int lateral=r->side;
    int force=(desired-lateral)*4+(curve*(r->speed>>8)*(r->speed>>8))/90;
    int key=GAS;
    if(force>300) key|=RIGHT;
    if(force<-300) key|=LEFT;
    if(skill>1 && iabs(curve)>550 && r->speed>56*256 &&
        !(s->flags&(GAP|RAMP|OPEN))) key|=DRIFT;
    if(skill>2 && iabs(curve)>670 && r->speed>62*256 &&
        !(s->flags&(GAP|RAMP|OPEN))) key=(key & ~GAS)|BRAKE;
    return key;
}
#endif
