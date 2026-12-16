#include "screen.h"
#include "driver.h"
#include "render.h"

int main(int argc,char **argv) {
    bind_frame(framebuffer);
    if(argc>1) {
        int track=atoi(argv[1]);
        int angle=argc>2?atoi(argv[2]):-8400;
        preview_view(track,0,angle,argc>3,argc>4,argc>5);
        save_frame("build/test.ppm");
        return 0;
    }
    for(int i=0;i<COURSES;i++) {
        char filename[80];
        preview_view(i,0,-8600,0,0,0);
        snprintf(filename,sizeof(filename),"build/hero%d.ppm",i); save_frame(filename);
        Race r;
        race_init(&r,courses+i);
        Look look={2,0,0,0,0,0};
        int n=0;
        unsigned input=GAS;
        r.countdown=0;
        for(int j=0;j<HZ*180 && !complete(&r);j++) {
            if(j%6==0) input=test_drive(&r,1);
            if(j%128==0) {
                race_view(&r,&look);
                snprintf(filename,sizeof(filename),"build/race%d-%02d.ppm",i,n++); save_frame(filename);
            }
            race_step(&r,input);
        }
    }
}
