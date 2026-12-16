#include "ui.h"
#include <string.h>

const Ink metal[4]={MUTED,GOLD,SILVER,BRONZE};
const char *const award[4]={"FINISH","GOLD","SILVER","BRONZE"};
const char *const cameras[CAMERAS]={"CHASE","LOW","WIDE","COCKPIT"};

void chevron(int x,int y,int dir,int size,Ink col) {
    int width=imax(2,size/2);
    for(int t=-size;t<=size;t++) {
        int a=x+dir*(size/2-iabs(t));
        span(y+t,a-width/2,a-width/2+width,col);
    }
}
void flag(int x,int y,int size,Ink col) {
    for(int i=0;i<3;i++) for(int j=i&1;j<5;j+=2)
        slant(x+(j*size)+(2-i)*size/4,y+i*size,size,size,size/4,col);
}
void rosette(int x,int y,int rank) {
    Ink light=metal[rank],dark=blend(light,INK,16);
    tri((Pt){x-7,y-9},(Pt){x-2,y-9},(Pt){x+2,y+1},dark);
    tri((Pt){x+7,y-9},(Pt){x+2,y-9},(Pt){x-2,y+1},light);
    disc(x,y+2,6,light);
    disc(x,y+2,4,dark);
    disc(x,y+1,3,light);
    point(x-2,y,WHITE);
}
void stopwatch(int x,int y,Ink col,Ink bg) {
    disc(x,y+1,7,col);
    disc(x,y+1,5,bg);
    box(x-2,y-8,5,2,col);
    box(x+5,y-6,2,2,col);
    line(x,y+1,x+3,y-2,col);
    line(x-1,y+1,x+3,y-3,col);
    disc(x,y+1,1,col);
}

static Pt map_xy(const Course *c,int i,int x,int y,int size) {
    const MapPoint *p=c->map+i;
    return (Pt){x+((p->u*size+512)>>10),y+((p->v*size+512)>>10)};
}

static inline void map_sample(Pt p,int outline,Ink fill) {
    /* All race maps have a six-pixel margin. Stamp each 12 m sample
       directly instead of clipping three small rectangles per marker. */
    Ink *dst=screen+W*p.y+p.x;
    if(outline) {
        for(int i=-2;i<=3;i++) {
            Ink *row=dst+i*W;
            row[-1]=row[0]=row[1]=row[2]=SHADOW;
            if(i!=-2 && i!=3) row[-2]=row[3]=SHADOW;
        }
    } else {
        for(int i=-1;i<=1;i++) {
            Ink *row=dst+i*W;
            row[-1]=row[0]=row[1]=fill;
        }
    }
}

void map(const Course *c,int x,int y,int size,int d) {
    /* The outline is thick enough to stay legible on both asphalt and sky.
       12 m samples project to less than one pixel on a race map. */
    int count=c->map_count;
    int at=iclamp((d+1536)/3072,0,count-1);
    for(int pass=0;pass<2;pass++) {
        Pt last={-1,-1};
        for(int i=0;i<count;i++) {
            Pt p=map_xy(c,i,x,y,size);
            if(p.x==last.x && p.y==last.y) continue;
            map_sample(p,!pass,d>=0 && i<=at ? MINT : WHITE);
            last=p;
        }
    }
    for(int i=0;i<CHECKS;i++) {
        Pt p=map_xy(c,c->gates[i]/3,x,y,size);
        disc(p.x,p.y,2,INK);
        box(p.x-1,p.y-1,3,3,GOLD);
    }
    Pt finish=map_xy(c,count-1,x,y,size);
    box(finish.x-4,finish.y-4,9,9,INK);
    for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++)
        if(!((i+j)&1)) box(finish.x-1+i*2,finish.y-1+j*2,2,2,WHITE);
    Pt car=map_xy(c,at,x,y,size);
    disc(car.x,car.y,5,SHADOW);
    disc(car.x,car.y,4,WHITE);
    disc(car.x,car.y,3,ORANGE);
}

void map_ghost(const Course *c,int x,int y,int size,int d,int rival,Ink color) {
    int last=c->map_count-1;
    Pt me=map_xy(c,iclamp((d+1536)/3072,0,last),x,y,size);
    Pt them=map_xy(c,iclamp((rival+1536)/3072,0,last),x,y,size);
    int dx=me.x-them.x,dy=me.y-them.y;
    if(dx*dx+dy*dy<64) return;
    disc(them.x,them.y,4,INK);
    disc(them.x,them.y,3,color);
    disc(them.x,them.y,1,INK);
}

/* Use tabular digits for the live chronometer, keeping punctuation still. */
void time_text(const Font *font,int x,int y,Ink ink,int time) {
    char s[12],ch[2]={0,0};
    duration(s,time);
    int step=measure(font,"0");
    for(int i=0;s[i];i++) {
        ch[0]=s[i];
        int w=i==2||i==5?measure(font,ch):step;
        centered(font,x+w/2,y,ink,ch);
        x+=w;
    }
}
void diff_text(const Font *f,int right,int y,int delta) {
    char buf[14],t[12];
    duration(t,iabs(delta));
    buf[0]=delta<0?'-':'+';
    strcpy(buf+1,t+(iabs(delta)<10*HZ?4:iabs(delta)<60*HZ?3:0));
    aligned(f,right,y,delta<0?MINT:delta>0?CORAL:WHITE,buf);
}

void heading(const char *title,const char *context) {
    box(0,0,W,H,INK);
    for(int n=0;n<5;n++) slant(140+n*42,0,22,H,87,RGB(0x0e1e38));
    box(0,0,W,42,SHADOW);
    slant(-13,0,21,42,10,ORANGE);
    print_at(&subhead,26,10,WHITE,title);
    if(context) aligned(&label,379,16,MUTED,context);
    box(0,41,W,1,RULE);
}
void footer(void) {
    box(0,194,W,30,SHADOW);
    box(0,194,W,1,RULE);
}
void keycap(int x,int y,const char *key,Ink bg,Ink ink) {
    int w=measure(&small,key)+7;
    slant(x,y,w,14,3,bg);
    centered(&small,x+w/2+2,y+3,ink,key);
}
void action(int x,int w,const char *key,const char *title) {
    int left=x+(w-measure(&small,key)-14-measure(&small,title))/2;
    keycap(left,202,key,RULE,WHITE);
    print_at(&small,left+measure(&small,key)+14,205,WHITE,title);
}
void primary(int w,const char *key,const char *title) {
    int x=W-w;
    slant(x-5,194,w+5,30,10,ORANGE);
    slant(x-11,194,3,30,10,ORANGE);
    int keys=measure(&small,key)+14;
    const Font *font=keys+measure(&body,title)+29>w ? &label : &body;
    int a=x+(w-keys-measure(font,title)-11)/2;
    keycap(a,202,key,WHITE,SHADOW);
    print_at(font,a+keys,209-font->size/2,WHITE,title);
    chevron(x+w-10,209,1,4,WHITE);
}
void alert(const Game *g) {
    if(!(g->save_warning || g->recovered)) return;
    const char *s=g->save_warning ? "SAVE FAILED  /  F5 RETRY" :
           g->book.serial ? "BACKUP LOADED" : "CHECK SAVE FILES";
    int w=measure(&small,s)+17;
    slant(W-w,0,w+6,18,6,GOLD);
    aligned(&small,W-5,5,BLACK,s);
}

void game_draw(const Game *g) {
    if(g->page==PLAY || g->page==REPLAY || g->page==TEST_RUN) {
        const Options *o=&g->book.options;
        Look look={game_detail(g),o->paint,o->camera,
                   g->page==PLAY && show_rival(g) ? &g->rival.path : NULL,o->night,o->gt};
        if(g->page==TEST_RUN) look=(Look){look.quality,0,CHASE,NULL,1,0};
        if(g->page==REPLAY) {
            look.camera=g->replay_camera;
            look.night=g->replay_night;
            int skin=g->rival.path.skin;
            if(skin) {
                look.gt=skin>PAINTS;
                look.paint=(skin-1)%PAINTS;
            }
        }
        race_view(&g->run,&look);
        if(g->page!=REPLAY || !g->replay_clean) draw_hud(g);
    } else draw_menus(g);
}
