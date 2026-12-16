#include "render.h"

#define METERS(u) ((int)((u)*256))
#define P(x,y) ((Pt){(x),(y)})
#define C(hex) RGB(0x##hex)
static const Ink accent[][COURSES]={
    {C(00e7c4),C(ffb936),C(ff609f),C(ff4d37),C(ffb436),C(53ffff)},
    {C(4cfff4),C(ffb039),C(53ffd4),C(fff398),C(ff7020),C(5bffff)}};
#define L(day,dark) (night?C(dark):C(day))

/* A tiny emissive core and two hard-edged rays read well on the CG50. */
static void flare(int x,int y,int r,Ink ink) {
    r=iclamp(r,2,9);
    disc(x,y,r,blend(ink,INK,19));
    disc(x,y,(r+1)/2,ink);
    span(y,x-2*r,x+2*r,ink);
    box(x,y-r,1,r*2,WHITE);
    span(y,x-r/2,x+r/2+1,WHITE);
}

static void ridge(int x,int y,int w,int h,int t,int seed,int night) {
    static const Ink colors[][5]={
        {C(157e8a),C(3e9995),C(60b792),C(7fd164),C(bbdc60)},
        {C(984548),C(c25c45),C(d87349),C(f18a4e),C(ffb35f)},
        {C(454470),C(5c6192),C(7e7daf),C(a4abd0),C(f4dcd7)},
        {C(111a3c),C(172856),C(233974),C(396c9a),C(53adac)},
        {C(251738),C(3a1b4c),C(57204c),C(862a5d),C(d34369)},
        {C(0c1233),C(1b2355),C(26346f),C(4278a7),C(a3dded)}
    };
    const Ink *pal=colors[t+3*night];
    int cap=t==1?w/2:w/5;
    int q=x+(seed%5-2)*w/9, m=y-h;
    Pt a=P(x-w,y),b=P(q-cap,m+h/7),c=P(q+cap,m),d=P(x+w,y);
    Pt e=P(q+w/3,y), f=P(q-w/3,y);
    tri(a,b,f,pal[1]);
    tri(c,d,e,pal[0]);
    tri(b,c,e,pal[1]);
    tri(b,f,e,pal[2]);
    if(t==1) {
        int dx=w/7;
        quad(P(q-cap-dx,m+h/4),P(q-cap,m),P(q+cap,m),P(q+cap+dx,m+h/4),pal[4]);
        quad(P(q-cap-dx,m+h/4),P(q+cap+dx,m+h/4),P(q+cap+dx,m+h/3),P(q-cap-dx,m+h/3),pal[1]);
    } else {
        tri(b,c,P(q+w/8,m+h/3),pal[4]);
        tri(b,P(q-w/9,m+h/4),P(q-w/2,m+h/2),pal[3]);
        tri(c,P(q+cap+w/5,m+h/3),P(q+w/8,m+h/3),pal[3]);
    }
}

static void palm(int x,int y,int h,int seed,int night) {
    int lean=(seed%9-4)*h/25, a=x+lean;
    int r=imax(1,h/24);
    quad(P(x-r,y),P(a-r,y-h),P(a+r,y-h),P(x+r*2,y),L(97523b,22193e));
    tri(P(x,y),P(a,y-h),P(x+2*r,y),L(f9ae66,92467d));
    static const int8_t fronds[][2]={{-51,14},{46,19},{26,-20},{-31,-17},{-26,29},{25,35},{-5,-24}};
    for(int i=0;i<7;i++) {
        int xx=fronds[i][0]*h/100;
        int yy=fronds[i][1]*h/100;
        Pt start=P(a,y-h), end=P(a+xx,y-h+yy);
        Pt up=P(a+xx/2,y-h+yy/3-h/7), mid=P(a+xx/2,y-h+yy/3-h/18);
        tri(start,up,end,(i&1)?L(76d635,0b736e):L(b7ee3a,2ec98c));
        tri(start,mid,end,(i&1)?L(189d58,155060):L(3fb14c,207873));
        tri(start,P(a+xx/2,mid.y+h/12),end,i>=4?L(178350,0e2e54):L(208f46,142949));
    }
}
static void pine(int x,int y,int h,int seed,int night) {
    if(h<18) {
        int w=imax(2,h/4);
        tri(P(x-w,y),P(x,y-h),P(x+w,y),L(1e4663,0d2443));
        tri(P(x-w,y),P(x,y-h),P(x,y),L(468f85,1f6c8c));
        return;
    }
    box(x-h/29,y-h/4,imax(2,h/14),h/4,L(4e3a56,141633));
    for(int i=0;i<3;i++) {
        int a=y-h*(12+22*i)/100,w=h*(24-5*i)/100;
        int b=a-h*46/100;
        tri(P(x+w/4,a),P(x,b),P(x+w,a),i?L(225e71,113463):L(1e4663,0d2443));
        tri(P(x-w,a),P(x,b),P(x+w/4,a),seed&1?L(468f85,1f6c8c):L(47a0a2,156486));
        if(i==2) tri(P(x-w/2,a-(a-b)/2),P(x,b),P(x+w/3,a-(a-b)/2),L(a7e1dc,62d6df));
    }
}
static void balloon(int x,int y,int h,int s,int night) {
    int w=h*34/100, t=y-h, m=t+h/3, q=y-h/6;
    Ink a=(s&1)?C(ff5c43):C(ffc342), b=(s&1)?C(c73a4e):C(f48b3d);
    tri(P(x-w,m),P(x,t),P(x+w,m),a);
    quad(P(x-w,m),P(x-w*2/3,t+h/16),P(x+w*2/3,t+h/16),P(x+w,m),a);
    quad(P(x-w,m),P(x-w/4,q),P(x+w/4,q),P(x+w,m),b);
    quad(P(x-w,m),P(x-w/4,q),P(x,q),P(x+w/4,m),a);
    for(int i=-1;i<=1;i+=2) {
        int u=x+i*w/3;
        quad(P(u,t+1),P(x+i*w*2/3,m),P(x+i*w/6,q),P(x+i*w/3,m),i<0?WHITE:C(ffe5ad));
    }
    box(x-w/5,y-h/10,imax(2,w*2/5),imax(1,h/10),C(704452));
    if(night) flare(x,y-h/5,h/24,C(ff8029));
}
static void turbine(int x,int y,int h,int rot,int night) {
    int m=y-h,r=h*5/9;
    quad(P(x-h/18,y),P(x-1,m),P(x+1,m),P(x+h/18,y),L(e4eef2,718ac5));
    tri(P(x,m),P(x,y),P(x+h/18,y),L(7793af,373e7b));
    for(int j=0;j<3;j++) {
        int angle=rot+j*21845,sn=sinq(angle),cs=cosq(angle);
        int x1=x+(r*cs>>12), y1=m+(r*sn>>12);
        int x2=x+(r*(cs*3-sn)>>15),y2=m+(r*(sn*3+cs)>>15);
        tri(P(x,m),P(x1,y1),P(x2,y2),night?C(bde1fb):WHITE);
        tri(P(x,m),P(x1,y1),P(x+(r*(cs*4+sn)>>15),m+(r*(sn*4-cs)>>15)),L(b6daeb,658aad));
        if(h>40) line(x1,y1,(x1*7+x)/8,(y1*7+m)/8,ORANGE);
    }
    disc(x,m,imax(1,h/25),C(53758e));
    if(night) flare(x,m,h/32,C(ff516e));
}
static void lighthouse(int x,int y,int h,int night) {
    for(int i=0;i<5;i++) {
        int a=y-h*i/6, b=y-h*(i+1)/6;
        int w=h*(15-i)/100, q=h*(14-i)/100;
        quad(P(x-w,a),P(x-q,b),P(x+q,b),P(x+w,a),i&1?L(ff563d,be3361):L(ffffff,8d80ad));
        quad(P(x+w/3,a),P(x+q/3,b),P(x+q,b),P(x+w,a),i&1?L(c63a37,5c234d):L(c1d6db,514c80));
    }
    int top=y-h*5/6,w=imax(3,h/8);
    box(x-w,top-h/9,2*w,h/8,NAVY);
    box(x-w/2,top-h/11,w,h/14,C(ffe85a));
    box(x-w-1,top,2*w+2,imax(1,h/30),NAVY);
    tri(P(x-w-2,top-h/9),P(x,y-h-h/24),P(x+w+2,top-h/9),ORANGE);
    line(x,y-h,x,y-h-h/9,INK);
    if(night) flare(x,top-h/18,h/14,C(ffcf7b));
}
static Vec stand_vertex(const View *v,const Slice *s,int x,int y,int z) {
    Vec p=xyz(s,x,0);
    p.x-=(s->nz*z)>>12;
    p.z+=(s->nx*z)>>12;
    p.y=s->y+y;
    return to_view(v,p);
}
static void stands(const View *v,const Slice *s,const Prop *p,int ahead) {
    int dir=p->x<0?-1:1, front=dir*(s->edge+1240), back=front+dir*2048;
    int w=p->size*205;
    /* Long grandstands are aligned with the track, including their roof
       and supports. They must never face the camera across a turn. */
    #define V(a,b,c) stand_vertex(v,s,(a),(b),(c))
    scene_face(v,V(back,-3900,-w),V(front,-3900,-w),V(front,0,-w),V(back,1520,-w),C(435c74));
    scene_face(v,V(front,-3900,w),V(front,-3900,-w),V(front,0,-w),V(front,0,w),C(648199));
    scene_face(v,V(front,0,-w),V(front,0,w),V(back,1520,w),V(back,1520,-w),NAVY);
    scene_face(v,V(back,1520,-w),V(back,1520,w),V(back,2130,w),V(back,2130,-w),C(203c56));
    for(int j=0;j<4;j++) {
        int x=front+dir*(190+j*434), y=180+j*332;
        Vec a=V(x,y,-w), b=V(x,y,w);
        scene_face(v,a,b,V(x,y+198,w),V(x,y+198,-w),j%2?C(606c93):C(778bac));
        if(ahead<24 && a.z>300 && b.z>300) {
            static const Ink crowd[]={WHITE,GOLD,C(ee6756),C(7fcae6),C(d4deff)};
            for(int n=0;n<23;n++) {
                Vec pos=along(a,b,n*44+22);
                if(pos.z<650) continue;
                Pt q=project(v,pos);
                int h=imax(1,v->focal*160/pos.z);
                box(q.x-h/4,q.y-h,imax(1,h/2),h,crowd[(n*3+j+p->seed)%5]);
            }
        }
    }
    for(int n=0;n<3;n++) {
        int a=-w+(2*w*n)/3,b=-w+(2*w*(n+1))/3;
        Vec f=V(front,2340,a),g=V(front,2340,b);
        Vec h=V(back,2080,b),i=V(back,2080,a);
        scene_face(v,f,g,h,i,n==1?C(eee7d4):C(d74e3a));
        scene_face(v,f,g,V(front,2490,b),V(front,2490,a),n==1?WHITE:ORANGE);
        scene_face(v,V(front,0,a),V(front,0,a+70),V(front,2340,a+70),f,C(416281));
    }
    #undef V
}
static Vec anchor(const View *v,const Slice *s,int x,int y) {
    return to_view(v,xyz(s,x,y));
}

/* Each stay belongs to the section of deck at its foot. That keeps a cable
   in view even after the camera has passed the top of the tower. */
static void bridge_part(const View *v,const Slice *s,const Prop *prop,int ahead) {
    const Slice *tower=s-prop->x;
    int height=prop->size*256;
    int night=v->theme==2;
    Ink light=night?C(ffceb7):C(ffffec), shade=night?C(7463a3):C(6798ad);
    Ink paint=night?C(e74475):C(ff5a32);
    if(v->night) {
        light=C(6f78c6); shade=C(222959);
        paint=accent[1][v->theme];
    }
    if(prop->kind==STAY) {
        if(ahead>39 || (v->quality==0 && iabs(prop->x)%4)) return;
        for(int i=-1;i<=1;i+=2) {
            int foot=i*(s->edge+196),top=i*(tower->edge-470);
            Vec a=anchor(v,s,foot,-45);
            Vec b=anchor(v,tower,top,height-680+42*iabs(prop->x));
            if(a.z<NEAR_PLANE && b.z<NEAR_PLANE) continue;
            Ink ink=iabs(prop->x)%4 ? light : night?C(f78690):C(fb673a);
            if(v->night) ink=iabs(prop->x)%4?C(ff61c2):accent[1][v->theme];
            if(a.z>4800 && b.z>4800) {
                Pt p=project(v,a),q=project(v,b);
                smooth_line(p,q,ink);
            } else {
                Vec c=b,d=a;
                c.x+=46; d.x+=46;
                scene_face(v,a,b,c,d,ink);
            }
        }
        return;
    }
    if(ahead < -2) return;
    for(int i=-1;i<=1;i+=2) {
        int foot=i*(s->edge+336),top=i*(s->edge-470);
        #define B(x,y,z) stand_vertex(v,s,(x),(y),(z))
        scene_face(v,B(foot,-2200,228),B(top,height,228),B(top,height,-228),B(foot,-2200,-228),shade);
        scene_face(v,B(foot,-2200,-228),B(top,height,-228),B(top+i*465,height,-228),
                   B(foot+i*612,-2200,-228),light);
        scene_face(v,B(top,height,-228),B(top+i*465,height,-228),
                   B(top+i*581,height-1060,-228),B(top+i*105,height-1060,-228),paint);
        scene_face(v,B(foot,-225,-228),B(foot+620*i,-225,-228),
                   B(foot+602*i,585,-228),B(foot-154*i,585,-228),shade);
        scene_face(v,B(top,height,-228),B(top,height,228),
                   B(top+i*465,height,228),B(top+i*465,height,-228),WHITE);
        #undef B
    }
    int w=tower->edge-430;
    #define B(x,y,z) stand_vertex(v,tower,(x),(y),(z))
    scene_face(v,B(-w,height-960,-225),B(w,height-960,-225),
               B(w,height-960,225),B(-w,height-960,225),shade);
    scene_face(v,B(-w,height-960,-225),B(w,height-960,-225),
               B(w,height-526,-225),B(-w,height-526,-225),light);
    scene_face(v,B(-w,height-612,-227),B(w,height-612,-227),
               B(w,height-526,-227),B(-w,height-526,-227),paint);
    #undef B
}

static void rock_arch(const View *v,const Slice *s,int size) {
    int h=size*154;
    const Ink *stone=(const Ink[][5]){
        {C(315e7a),C(66849a),C(305572),C(88b0bc),C(bbdde0)},
        {C(b0584c),C(d77756),C(94434b),C(e98a5a),C(f8ad6d)},
        {C(383f70),C(696498),C(313758),C(8a7eae),C(ffdce4)},
        {C(161634),C(342253),C(1d2345),C(3b4272),C(8661b0)},
        {C(501949),C(842153),C(281338),C(75235a),C(f44269)},
        {C(17204f),C(223467),C(111739),C(276a8b),C(73dedb)}
    }[v->theme+v->night*3];
    for(int i=-1;i<=1;i+=2) {
        Vec a=anchor(v,s,i*METERS(10),-640);
        Vec b=anchor(v,s,i*METERS(9),h-620);
        Vec c=anchor(v,s,i*METERS(17),h);
        Vec d=anchor(v,s,i*METERS(21),-1120);
        scene_face(v,a,b,c,d,stone[0]);
        scene_tri(v,b,c,d,stone[1]);
        scene_tri(v,anchor(v,s,i*METERS(7),h),b,anchor(v,s,i*METERS(16),h*2/3),stone[2]);
    }
    scene_face(v,anchor(v,s,-4000,h-384),anchor(v,s,-4600,h+628),
               anchor(v,s,3400,h+920),anchor(v,s,4100,h-580),stone[3]);
    scene_tri(v,anchor(v,s,-3300,h+64),anchor(v,s,3400,h+920),anchor(v,s,4100,h-580),stone[4]);
}

void draw_props(const View *v,const Course *c,const Prop *p,int ahead) {
    const Slice *s=&c->path[p->slice];
    if(v->cx!=W/2 && (p->kind==STAND || ahead<3 || p->kind==FLAG || p->kind==LAMP)) return;
    if(p->kind>=TORII) { draw_landmark(v,s,p,ahead); return; }
    if(p->kind==PYLON || p->kind==STAY) { bridge_part(v,s,p,ahead); return; }
    if(p->kind==STAND) { if(ahead>=-1) stands(v,s,p,ahead); return; }
    if(p->kind==ARCH) { if(ahead>0) rock_arch(v,s,p->size); return; }
    Vec base=xyz(s,p->x*256,0);
    base.y=s->y+p->y*256;
    if(p->kind==FLAG || p->kind==LAMP) base=xyz(s,p->x*256,0);
    if(p->kind==BOAT) base.y=230;
    else if(p->kind!=FLAG && p->kind!=LAMP) base.y=imax(140,base.y);
    Vec pos=to_view(v,base);
    if(pos.z<1024 || iabs(pos.x)>pos.z*2+p->size*320) return;
    Pt u=project(v,pos);
    int x=u.x,y=u.y;
    int h=p->size*256*v->focal/pos.z;
    int seed=p->seed,night=v->night;
    if(h<3 || h>400 || x<-h*2 || x>W+h*2 || y<-10 || y>H+h*2) return;
    if(p->kind!=BALLOON && p->kind!=BOAT && p->kind!=FLAG && p->kind!=LAMP &&
       (s->flags&BRIDGE || iabs(p->x)>29)) {
        int w=imax(4,h*5/7);
        if(p->kind==CLIFF || p->kind==ROCK) {
            int clear=iabs(p->x)*256-s->edge-512;
            w=iclamp(clear*v->focal/pos.z,3,h);
        }
        Ink rock=(Ink[]){C(27958b),C(c76545),C(5a5483)}[v->theme];
        Ink lip=(Ink[]){C(f2d989),C(e89258),C(7d85a9)}[v->theme];
        Ink grass=(Ink[]){C(7ecf5a),C(feb467),C(65a1ac)}[v->theme];
        if(night) {
            rock=C(151b43);
            lip=v->theme==1?C(5c235b):C(303a77);
            grass=v->theme==1?C(eb356b):C(358da4);
        }
        int drop=iclamp(base.y*v->focal/pos.z,2,H+24);
        int bottom=y+drop;
        quad(P(x+w/6,y),P(x+w,y),P(x+w+w/4,bottom),P(x-w/5,bottom),rock);
        quad(P(x-w,y),P(x+w/6,y),P(x-w/5,bottom),P(x-w-w/3,bottom),lip);
        tri(P(x-w/4,y),P(x+w/6,y),P(x-w/5,bottom),rock);
        if(v->theme==0) box(x-w-w/3,bottom,w*2+w/2,imax(1,h/32),L(9be8d6,4bdedb));
        quad(P(x-w,y),P(x,y-h/9),P(x+w,y),P(x,y+h/15),grass);
    }
    if(!(s->flags&BRIDGE) && ahead<21 && iabs(p->x)<27 && h>6 &&
       (p->kind==TREE || p->kind==PINE || p->kind==CACTUS || p->kind==ROCK)) {
        int len=h/3, a=imax(1,h/15);
        Ink c=night?C(172146):(Ink[]){C(4d9761),C(bb5d45),C(4c6285)}[v->theme];
        quad(P(x-a,y),P(x+len,y-a),P(x+len+a,y-a),P(x+a,y+1),c);
    }
    switch(p->kind) {
    case CLIFF: case ROCK: {
        int clear=iabs(p->x)*256-s->edge-512;
        int width=iclamp(clear*v->focal/pos.z,3,h);
        ridge(x,y,width,h,v->theme,seed,night);
        break;
    }
    case TREE: palm(x,y,h,seed,night); break;
    case PINE: pine(x,y,h,seed,night); break;
    case TOWER: lighthouse(x,y,h,night); break;

    case BALLOON: balloon(x,y,h,seed,night); break;
    case TURBINE: turbine(x,y,h,seed*257+v->tick*83,night); break;
    case CACTUS: {
        int w=imax(1,h/10);
        box(x-w/2,y-h,w,h,L(267970,14223d));
        box(x-w/2,y-h,w/2,h,L(4bb577,238a90));
        box(x-w*2,y-6*w,w,w*3,L(31926b,234a66));
        box(x-w*2,y-4*w,2*w,w,L(267970,14223d));
        box(x+w,y-8*w,w,3*w,L(31926b,234a66));
        box(x,y-6*w,w*2,w,L(267970,14223d)); break;
    }
    case FLAG: {
        int top=y-h, w=imax(2,h/4);
        int dir=p->x>0?1:-1;
        box(x-1,top,imax(1,h/28),h,NAVY);
        quad(P(x,top),P(x+dir*w,top+h/13),P(x+dir*w,top+3*h/4),P(x,top+h*2/3),p->side?(night?C(ff3d83):ORANGE):NAVY);
        for(int j=0;j<3;j++)
            quad(P(x,top+h/9+j*h/8),P(x+dir*w,top+j*h/8),P(x+dir*w,top+h/14+j*h/8),
                 P(x,top+h/6+j*h/8),WHITE);
        break;
    }
    case LAMP:
        box(x,y-h,imax(1,h/24),h,L(26445f,131a39));
        box(x-1,y-h,imax(2,h/11),imax(3,h/3),accent[night][v->theme]);
        if(night && v->quality==ULTRA && h>=12) {
            int r=imin(19,h/3);
            light_pool(P(x,y-h),r,r,accent[night][v->theme],12);
        }
        if(night) flare(x,y-h,h/8,accent[night][v->theme]);
        break;
    case BOAT:
        if(night) flare(x,y-h,h/17,GOLD);
        tri(P(x-1,y-h),P(x-1,y-h/6),P(x-h/2,y-h/6),WHITE);
        tri(P(x+1,y-h*4/5),P(x+h/3,y-h/6),P(x+1,y-h/6),ORANGE);
        for(int i=0;i<3;i++) span(y+i*2+1,x-h/(i+2),x+h/(i+4),night?C(a77ba0):C(90ece8));
        quad(P(x-h/2,y-h/8),P(x+h/2,y-h/8),P(x+h/4,y),P(x-h/3,y),NAVY);
        break;
    }
}

static void plate(const View *v,const Slice *s,int l,int r,int y,int z,Ink c) {
    scene_face(v,anchor(v,s,l,y),anchor(v,s,r,y),anchor(v,s,r,z),anchor(v,s,l,z),c);
}
void draw_gate(const View *v,const Slice *s,int gate) {
    Ink highlight=gate==4?ORANGE:gate?C(00f0bd):GOLD;
    if(v->night && gate && gate!=4) highlight=accent[1][v->theme];
    int edge=s->edge-140;
    int top=METERS(7.55);
    Vec center=anchor(v,s,0,top-164);
    if(center.z>METERS(86)) {
        for(int side=-1;side<=1;side+=2)
            plate(v,s,side*edge,side*(edge+165),0,top,INK);
        plate(v,s,-edge-144,edge+144,top-510,top+164,INK);
        plate(v,s,-edge,edge,top-510,top-370,highlight);
        return;
    }
    for(int sign=-1;sign<=1;sign+=2) {
        int x=edge*sign;
        plate(v,s,x-sign*65,x+sign*144,0,top,NAVY);
        plate(v,s,x-sign*54,x+sign*4,92,top-134,highlight);
        scene_tri(v,anchor(v,s,x,top-640),anchor(v,s,x,top),anchor(v,s,x-sign*500,top),NAVY);
    }
    plate(v,s,-edge-144,edge+144,top-510,top+164,INK);
    plate(v,s,-edge-144,edge+144,top+112,top+164,highlight);
    plate(v,s,-edge-58,edge+58,top-510,top-458,highlight);
    if(center.z<NEAR_PLANE) return;
    if(v->quality==ULTRA && v->night) {
        for(int side=-1;side<=1;side+=2) {
            Vec end=anchor(v,s,side*edge,top-464);
            if(end.z<NEAR_PLANE) continue;
            Pt p=project(v,end);
            int radius=iclamp(245*v->focal/end.z,3,17);
            light_pool(p,radius,radius,highlight,15);
            light_pool(p,radius*2,2,WHITE,16);
        }
    }
    for(int side=-1;side<=1;side+=2) {
        for(int i=0;i<6;i++) for(int j=0;j<3;j++)
            if((i+j)&1) {
                int x=side*(edge-88-160*i);
                plate(v,s,x,x-side*156,top-416+j*160,top-256+j*160,WHITE);
            }
    }
    int height=460*v->focal/center.z;
    const Font *face=height>=28?&subhead:height>=20?&numerals:height>=13?&body:height>=10?&label:&small;
    Pt p=project(v,center);
    const char *title=(const char*[]){"START","01","02","03","FINISH"}[gate];
    if(height>=8) centered(face,p.x,p.y-face->size/2,WHITE,title);
}
void draw_sign(const View *v,const Slice *s,int dir) {
    int x=-dir*(s->edge+132);
    int lo=318,hi=820;
    plate(v,s,x-314,x+314,lo,hi,INK);
    plate(v,s,x-314,x+314,lo,lo+27,GOLD);
    for(int j=-1;j<=1;j+=2) {
        int start=x+dir*(j*144-102),mid=start+dir*143;
        for(int k=-1;k<=1;k+=2)
            scene_face(v,anchor(v,s,start,563+k*171),anchor(v,s,start+dir*107,563+k*171),
                       anchor(v,s,mid+dir*105,563),anchor(v,s,mid,563),GOLD);
    }
    plate(v,s,x-36,x+36,0,lo,INK);
}
