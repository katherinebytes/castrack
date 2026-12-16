#include <stdio.h>
#include <stdlib.h>
#include "driver.h"
int main(int argc,char **argv) {
    for(int i=0;i<COURSES;i++) {
        for(int skill=0;skill<4;skill++) {
            Race r;
            race_init(&r,&courses[i]);
            r.countdown=0;
            int input=GAS,pads=0,jumps=0,landings=0,prev=0;
            for(int ticks=0;ticks<128*180 && !complete(&r);ticks++) {
                if(!(ticks%6)) input=test_drive(&r,skill);
                race_step(&r,input);
                if(prev!=r.effect) {
                    prev=r.effect;
                    pads+=prev==PAD;
                    jumps+=prev==LAUNCH;
                    landings+=prev==LAND;
                    if(argc>1 && i==atoi(argv[1]) && skill==(argc>2?atoi(argv[2]):2))
                        printf("%5.2fs at %4dm %c  %+4.1f  %dkm/h %s\n",r.time/128.,distance(&r)>>8,input&LEFT?'L':input&RIGHT?'R':'-',offset(&r)/256.,kmh(r.speed),
                                (const char *[]){"","hit","jump","land","pad","recover","split","finish"}[prev]);
                }
            }
            printf("%s skill=%d  %5.2fs peak=%3d   %d/%dm  pads=%d jumps=%d/%d  hits=%d resets=%d\n",
                r.course->name,skill,r.time/128.,kmh(r.peak),distance(&r)>>8,r.course->count*4,
                pads,landings,jumps,r.scrapes,r.respawns);
        }
    }
}
