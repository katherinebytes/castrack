/* Run the renderer over the full geometry with ASan/UBSan on a host. */
#include "render.h"
#include "driver.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static _Alignas(32) Ink pixels[W*H], previous[W*H];
static int frames;
static void stable(const Race *r,const Look *look) {
    memset(pixels,0,sizeof(pixels));
    race_view(r,look);
    memcpy(previous,pixels,sizeof(pixels));
    memset(pixels,255,sizeof(pixels));
    race_view(r,look);
    assert(!memcmp(previous,pixels,sizeof(pixels)));
    frames+=2;
}

/* A rival 16 m behind on the opening straight belongs in both mirrors.
   Toggling that rival should leave the road and dashboard untouched. */
static void check_mirrors(void) {
    Race r;
    race_init(&r,courses);
    r.countdown=0;
    r.progress=40*256*HZ;
    r.height=surface(r.course,distance(&r),0)*HZ;
    Sample tail[2]={{.distance=24*16},{.distance=25*16}};
    GhostPath pursuit={tail,2,16,16,1,1,16};
    for(int gt=0;gt<=1;gt++) for(int night=0;night<=1;night++) {
        Look look={ULTRA,0,DRIVER,NULL,night,gt};
        stable(&r,&look);
        look.ghost=&pursuit;
        race_view(&r,&look);
        frames++;
        int changed[2]={0};
        for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
            int i=y*W+x;
            if(pixels[i]==previous[i]) continue;
            int side=x>=W/2;
            int cx=W/2+(side?1:-1)*(gt?171:158),cy=gt?139:143;
            assert(x>=cx-20 && x<cx+20 && y>=cy-8 && y<cy+8);
            if(pixels[i]==GOLD) changed[side]++;
        }
        assert(changed[0] && changed[1]);
    }
}
/* A road panel must reflect the same sky regardless of what was painted
   above it, or where a diagonal between two panels cuts a four-pixel span. */
static void check_reflections(void) {
    Pt p[]={{11,80},{389,80},{389,210},{11,210}};
    Pt lower[]={p[0],p[2],p[3]};
    for(int night=0;night<=1;night++) {
        Reflection plane={72,-560,night};
        panorama(1+COURSES*night,-1,72,1);
        box(0,0,W,H,MINT);
        gloss(p,4,NAVY,&plane);
        memcpy(previous,pixels,sizeof(pixels));
        panorama(2,-1,72,0);
        panorama(1+COURSES*night,-1,72,1);
        box(0,0,W,H,ORANGE);
        gloss(p,3,NAVY,&plane);
        gloss(lower,3,NAVY,&plane);
        int varied=0;
        for(int y=80;y<210;y++) for(int x=11;x<389;x++) {
            int i=y*W+x;
            assert(pixels[i]==previous[i]);
            varied+=pixels[i]!=pixels[80*W+11];
        }
        assert(varied>W);
    }
}

static void check_edges(void) {
    Pt a={10,20},b={90,40};
    box(0,0,W,H,BLACK);
    smooth_line(a,b,WHITE);
    for(int y=19;y<=20;y++) {
        Ink c=pixels[y*W+10];
        assert(c!=BLACK && c!=WHITE);
    }
    memcpy(previous,pixels,sizeof(pixels));
    box(0,0,W,H,BLACK);
    smooth_line(b,a,WHITE);
    assert(!memcmp(previous,pixels,sizeof(pixels)));

    RoadMask mask;
    for(int y=0;y<H;y++) mask.row[y]=(Span){W,0};
    Pt deck[]={{50,20},{300,20},{300,90},{50,90}};
    Pt shadow[]={{20,10},{200,10},{200,100},{20,100}};
    mask_extend(&mask,deck,4);
    box(0,0,W,H,WHITE);
    shadow_poly(shadow,4,SHADOW,&mask);
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
        Ink c=pixels[y*W+x];
        if(x<50 || x>=200 || y<20 || y>=90) assert(c==WHITE);
        else if(x<198) assert(c==SHADOW);
        else if(x==199) assert(c!=WHITE && c!=SHADOW);
    }

    /* A sloping penumbra must never get darker than its solid centre. */
    Pt slanted[]={{10,10},{120,10},{150,40},{40,40}};
    box(0,0,W,H,WHITE);
    shadow_poly(slanted,4,SHADOW,NULL);
    for(int y=10;y<40;y++) {
        for(int x=y;x<y+6;x++) assert(pixels[y*W+x]>=SHADOW);
    }
}

/* Freeze the car at the first Ember Mesa checkpoint and advance only
   the arrow animation. Its colours must not bleed into the road below. */
static void check_pad(void) {
    Race r;
    race_init(&r,courses+1);
    r.countdown=0;
    while(distance(&r)<490*256) race_step(&r,test_drive(&r,1)|(r.airborne?DRIFT:0));
    Look look={ULTRA,2,CHASE,NULL,0,1};
    stable(&r,&look);
    r.time+=8;
    race_view(&r,&look);
    frames++;
    int changed=0;
    for(int y=84;y<145;y++) for(int x=190;x<285;x++) {
        int i=y*W+x;
        if(pixels[i]==previous[i]) continue;
        assert(y<112);
        changed++;
    }
    assert(changed>50);
}

/* On the first Coral Bay bend, the outer glow used to overwrite the
   beam with a dotted line wherever consecutive road sections met. */
static void check_headlights(void) {
    Race r;
    race_init(&r,courses);
    r.countdown=0;
    Look look={ULTRA,2,DRIVER,NULL,1,1};
    Ink core=blend(RGB(0x222748),RGB(0xb9f4ff),7);
    Ink glow=blend(RGB(0x222748),RGB(0xb9f4ff),2);
    int lit=0;
    for(int m=60;m<=90;m++) {
        while(distance(&r)<m*256) race_step(&r,test_drive(&r,1));
        race_view(&r,&look);
        frames++;
        for(int y=120;y<=150;y++) for(int x=145;x<245;x++) {
            int i=y*W+x;
            lit+=pixels[i]==core;
            if(pixels[i-W]==core && pixels[i+W]==core) assert(pixels[i]!=glow);
        }
    }
    assert(lit>1500);
}

/* The car clears the first Ember Mesa portal before the crane does. */
static void check_director(void) {
    Race r;
    race_init(&r,courses+1);
    r.countdown=0;
    r.time=6*HZ;
    r.speed=60*256;
    for(int m=352;m<=368;m++) {
        r.progress=m*256*HZ;
        r.height=surface(r.course,distance(&r),0)*HZ;
        Look look={ULTRA,0,LOW,NULL,0,0};
        stable(&r,&look);
        look.camera=DIRECTOR;
        race_view(&r,&look);
        frames++;
        assert((memcmp(previous,pixels,sizeof(pixels))==0)==(m<368));
    }
}

/* A car a fraction of a centimetre to the right of centre rounds back
   to zero during the coast. That must not switch the side of the orbit. */
static void check_finish(const Race *finished) {
    Race r=*finished;
    r.speed=92*256;
    for(int gt=0;gt<=1;gt++) {
        r.lateral=HZ;
        finish_view(&r,0,ULTRA,1024,1,gt);
        memcpy(previous,pixels,sizeof(pixels));
        r.lateral=2*HZ;
        finish_view(&r,0,ULTRA,1024,1,gt);
        int changed=0;
        for(int i=0;i<W*H;i++) changed+=pixels[i]!=previous[i];
        assert(changed<W*H/20);
        frames+=2;
    }
}

int main(void) {
    bind_frame(pixels);
    check_reflections();
    check_edges();
    check_pad();
    check_headlights();
    check_director();
    check_mirrors();
    for(int i=0;i<COURSES;i++) {
        const Course *c=courses+i;
        for(int a=-32768;a<32768;a+=697) {
            preview_view(i,(a&255)%6,a,1,a&1,(a>>1)&1);
            frames++;
        }
        Race r;
        race_init(&r,c);
        r.countdown=0;
        Look look={2,0,0,0,0,0};
        /* Exercise each road sample and the steering limits from every
           camera. Include bank changes, blind crests and the lips of jumps. */
        for(int k=0;k<c->count;k++) {
            const Slice *s=c->path+k;
            r.progress=k*STEP*128;
            r.time=k*10;
            r.lateral=(k%3-1)*(s->edge-255)*128;
            r.height=surface(c,distance(&r),offset(&r))*128;
            r.yaw=(k%5-2)*3110;
            r.pitch=s->grade;
            r.roll=s->bank;
            r.speed=(k%93)*256;
            r.sparks=k%2;
            r.boost=k%4;
            r.shake=k%21;
            for(int cam=0;cam<=DIRECTOR;cam++) {
                look=(Look){(k/4+cam)%QUALITIES,k%6,cam,NULL,k&1,(k>>1)&1};
                if(!(k%50)) stable(&r,&look);
                else { race_view(&r,&look); frames++; }
            }
        }
        race_init(&r,c); r.countdown=0;
        for(int k=0;k<180*HZ && !complete(&r);k++) {
            race_step(&r,test_drive(&r,1)|(r.airborne?DRIFT:0));
            if(k%5==0) {
                look=(Look){ULTRA,k%6,(k/128)%CAMERAS,NULL,k&1,(k>>1)&1};
                race_view(&r,&look); frames++;
            }
        }
        assert(complete(&r));
        check_finish(&r);
        for(int u=0;u<=1024;u+=8) {
            finish_view(&r,u%6,(u/32)%QUALITIES,u,(u>>3)&1,(u>>4)&1);
            frames++;
        }
        Trace best=r.trace;
        GhostPath pb=saved_path(&best);
        look.ghost=&pb;
        race_init(&r,c); r.countdown=0;
        for(int k=0;k<180*HZ && !complete(&r);k++) {
            race_step(&r,GAS|(r.airborne?DRIFT:0));
            if(k%8==0) {
                look.camera=(k/8)%(CAMERAS+1);
                race_view(&r,&look); frames++;
            }
        }
        assert(complete(&r));
    }
    printf("ok  %d rendered frames, all road sections, cameras, garage, live runs, ghost and mirrors\n",frames);
}
