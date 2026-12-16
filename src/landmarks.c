#include "render.h"

#define C(hex) RGB(0x##hex)

/* A local basis per object, in quarter metres. Vertices, including the
   back of an arch, go through the same near clipper as the road. */
typedef struct {
    const View *v;
    Vec origin,right,up,forward;
    int detail,seed,base;
} Frame;

static inline Vec vertex(const Frame *f,int x,int y,int z) {
    return (Vec){f->origin.x+x*f->right.x+z*f->forward.x+y*f->up.x,
                 f->origin.y+x*f->right.y+z*f->forward.y+y*f->up.y,
                 f->origin.z+x*f->right.z+z*f->forward.z+y*f->up.z};
}
#define V(x,y,z) vertex(f,x,y,z)
#define FACE(a,b,c,d,col) scene_face(f->v,a,b,c,d,col)
#define TRI(a,b,c,col) scene_tri(f->v,a,b,c,col)

/* Tapered solid. Pick the visible side on each axis, then close the
   roof. The two horizontal sections need not have the same centre. */
static void solid(const Frame *f,int x,int y,int z,int w,int depth,
                  int dx,int h,int top,Ink front,Ink side,Ink roof) {
    int d=imax(1,depth*top/w);
    int dir=(f->origin.x+x*f->right.x)>0?-1:1;
    int face=f->forward.z>0?-1:1;
    int l=x-dir*w,r=x+dir*w,a=x+dx-dir*top,b=x+dx+dir*top;
    int u=z+face*depth,t=z+face*d;
    Vec p=V(r,y,u),q=V(b,y+h,t),s=V(a,y+h,t),k=V(b,y+h,2*z-t);
    FACE(V(l,y,u),p,q,s,front);
    FACE(p,V(r,y,2*z-u),k,q,side);
    if(f->detail && top && q.y<0) FACE(q,k,V(a,y+h,2*z-t),s,roof);
}
static void block(const Frame *f,int x,int y,int z,int w,int d,int h,Ink c,Ink shade) {
    solid(f,x,y,z,w,d,0,h,w,c,shade,blend(c,WHITE,7));
}
static void glow(const Frame *f,Vec a,int r,Ink c) {
    if(a.z<NEAR_PLANE) return;
    Pt p=project(f->v,a);
    if((unsigned)p.x>=W || (unsigned)p.y>=H) return;
    r=iclamp(r*f->v->focal/a.z,1,8);
    if(f->detail && f->v->quality==ULTRA) light_pool(p,3*r,2*r,c,16);
    disc(p.x,p.y,r,c);
    if(r>1) span(p.y,p.x-r*2,p.x+r*2+1,WHITE);
}
static void torii(const Frame *f,int span) {
    Ink red=f->v->night?C(c73056):C(f4421c),shade=C(761d39);
    for(int side=-1;side<=1;side+=2) {
        int x=side*span;
        block(f,x,-12,0,3,3,62,red,shade);
        block(f,x,-6,0,4,4,14,C(183849),C(112231));
        block(f,x,8,0,4,4,2,GOLD,red);
    }
    block(f,0,35,0,span+8,2,3,red,shade);
    block(f,0,46,0,span+14,4,4,red,shade);
    for(int side=-1;side<=1;side+=2) {
        int x=side*(span+21);
        FACE(V(0,50,-5),V(x,53,-5),V(x,57,-5),V(0,54,-5),C(103545));
        FACE(V(0,54,-5),V(x,57,-5),V(x,57,5),V(0,54,5),C(287572));
        if(!f->detail) continue;
        for(int j=0;j<3;j++) {
            int a=side*(span-9-j*8);
            block(f,a,29,-1,2,2,6,C(ff712d),C(e22c3d));
            glow(f,V(a,32,-4),96,C(ffdc72));
        }
    }
    block(f,0,36,-5,5,2,11,GOLD,shade);
    block(f,0,37,-7,4,1,9,INK,INK);
    FACE(V(-2,41,-9),V(0,44,-9),V(2,41,-9),V(0,38,-9),GOLD);
}
static void pagoda(const Frame *f,int h) {
    int n=f->detail?4:3;
    int step=h/n;
    block(f,0,-f->base,0,24,20,f->base+1,C(284656),C(153342));
    for(int j=0;j<n;j++) {
        int y=j*step,b=18-2*j;
        block(f,0,y,0,b,b,step,C(a93235),C(5e1d38));
        block(f,0,y+step/3,0,b+1,b+1,step/3,C(ffbd64),C(f27040));
        if(f->detail) for(int x=-b+2;x<b;x+=6)
            block(f,x,y, -b-2,1,1,step,C(682337),C(421936));
        solid(f,0,y+step-6,0,b+9,b+9,0,10,b-5,C(196674),C(112d49),C(43ad95));
        for(int side=-1;side<=1;side+=2)
            TRI(V(side*(b+8),y+step-7,-b-8),V(side*(b+14),y+step,-b-8),
                V(0,y+step-7,-b-8),C(ffe395));
    }
    block(f,0,h,0,1,1,14,GOLD,C(872b39));
}
static void gorge(const Frame *f,int h,int tree) {
    int w=tree?14:31;
    Ink cliff=f->v->night?C(153049):C(246058);
    solid(f,0,-f->base,0,w+6,w,0,tree?f->base:h+f->base,w,cliff,C(112f46),C(63c069));
    if(tree) {
        block(f,0,0,0,2,2,h*3/4,C(632e42),C(361c34));
        for(int j=-1;j<=1;j++) {
            int x=j*h/4,y=h*3/5+(j?0:h/4),r=h/3;
            solid(f,x,y-5,j*4,r/2,r/2,0,7,r,C(d43369),C(ac2961),C(ffb7bb));
            solid(f,x,y+2,j*4,r,r,2,r*2/3,r/2,f->v->night?C(d55f9a):C(ff98ab),C(ed447d),C(ffe0cf));
        }
        if(f->detail) for(int j=0;j<6;j++) {
            int t=(f->v->tick+j*149+f->seed)&255;
            int x=((sinq(t*380+j*16384)*25)>>12),y=h*(255-t)/256;
            TRI(V(x,y,-18),V(x+2,y+1,-18),V(x+1,y-1,-18),C(ffc9db));
        }
        return;
    }
    solid(f,0,h-6,0,w+3,w,0,10,w-4,C(56b764),C(197964),C(bedc6a));
    int dir=f->origin.x>0?-1:1;
    for(int side=0;side<2;side++) {
        int a=side?dir*33:0,z=side?0:-33;
        int b=side?0:1,d=side?1:0;
        FACE(V(a-b*13,h,z-d*13),V(a+b*13,h,z+d*13),
             V(a+b*15,-f->base,z+d*15),V(a-b*15,-f->base,z-d*15),C(28ccd2));
        if(f->detail) for(int j=-2;j<=2;j++) {
            int y=h-((f->v->tick*2+j*35+512)%96),q=j*5;
            FACE(V(a+b*q,y,z+d*q),V(a+b*(q+2),y,z+d*(q+2)),
                 V(a+b*(q+2),y-64,z+d*(q+2)),V(a+b*q,y-64,z+d*q),j&1?WHITE:C(86fff1));
        }
    }
}
static void foundry(const Frame *f,int h,int kind) {
    Ink dark=C(201b35),steel=C(503246),hot=C(ff5417);
    if(kind==GANTRY) {
        for(int i=-1;i<=1;i+=2) {
            int x=i*h;
            block(f,x,-24,0,5,6,73,steel,dark);
            FACE(V(x-5*i,18,-6),V(x-23*i,43,-6),V(x-18*i,43,-6),V(x-5*i,25,-6),C(f78119));
            block(f,x,3,-7,2,1,38,hot,GOLD);
        }
        block(f,0,42,0,h+8,6,10,dark,steel);
        block(f,0,43,-7,h+6,1,2,hot,GOLD);
        for(int j=-2;j<=2;j++) glow(f,V(j*12,48,-8),108,GOLD);
        return;
    }
    int w=kind==STACK?10:kind==LAVA?21:28;
    solid(f,0,-f->base,0,w+8,w+8,0,h+f->base,w,steel,dark,C(c3563a));
    if(kind==STACK) {
        for(int j=0;j<3;j++) block(f,0,h-8-j*14,0,w+2,w+2,4,j?ORANGE:GOLD,hot);
        for(int j=0;j<3;j++) {
            int flicker=(sinq(f->v->tick*1132+j*23112+f->seed)>>9);
            TRI(V(-9+j*4,h,-4),V(j*6-5,h+18+flicker,-4),V(4+j*3,h,-4),j?GOLD:hot);
        }
    } else if(kind==LAVA) {
        block(f,0,h-4,0,w+2,w+2,5,ORANGE,GOLD);
        for(int j=-1;j<=1;j++) {
            int x=j*9,y=h-((f->v->tick+j*37+128)&63);
            block(f,x,-f->base,-w-2,4,1,h+f->base-1,hot,ORANGE);
            block(f,x,y-46,-w-4,2,1,45,GOLD,hot);
        }
    } else {
        for(int j=0;j<4;j++) block(f,0,h-6-j*h/5,0,w+1,w+1,4,j?hot:GOLD,ORANGE);
        int y=h*3/5;
        block(f,0,y-22,-w-3,22,3,44,INK,dark);
        for(int j=0;j<(f->detail?8:4);j++) {
            int angle=f->v->tick*153+j*(f->detail?8192:16384);
            int x=sinq(angle)*20>>12,t=cosq(angle)*20>>12;
            TRI(V(0,y,-w-8),V(x,y+t,-w-8),V(x-t/3,y+t+x/3,-w-8),j&1?hot:GOLD);
        }
        glow(f,V(0,y,-w-10),310,C(ff7437));
    }
}
static Vec arc(const Frame *f,int a,int r,int z) {
    return V(sinq(a)*r>>12,8+(cosq(a)*r>>12),z);
}
static void orbital(const Frame *f,int h,int kind) {
    Ink neon=C(63ffff),violet=C(8441d1),blue=C(28337e);
    if(kind==HALO) {
        int step=f->detail?2048:4096;
        for(int a=-20480;a<20480;a+=step) {
            int b=a+step;
            Ink light=((a/step-(f->v->tick>>3))&3)?neon:C(ff59c7);
            FACE(arc(f,a,h,4),arc(f,b,h,4),arc(f,b,h,-4),arc(f,a,h,-4),violet);
            FACE(arc(f,a,h,-4),arc(f,b,h,-4),arc(f,b,h+6,-4),arc(f,a,h+6,-4),blue);
            FACE(arc(f,a,h,-4),arc(f,b,h,-4),arc(f,b,h+2,-4),arc(f,a,h+2,-4),light);
            if(f->detail && !(a&8191)) glow(f,arc(f,a,h+4,-5),95,light);
        }
    } else if(kind==CRYSTAL) {
        for(int j=-1;j<=1;j++) {
            int x=j*13,y=h-(j?22:0);
            solid(f,x,-60,0,5,6,j*4,y+42,11,j?blue:violet,C(322662),neon);
            solid(f,x+j*4,y-18,0,11,11,j*6,31,0,j?C(6d8fff):C(c2a2ff),C(5842d8),neon);
            if(f->detail) glow(f,V(x+j*10,y+13,0),80,neon);
        }
    } else {
        int y=kind==ORBITER?(sinq(f->v->tick*93+f->seed*255)>>9):h;
        if(kind==ARRAY) block(f,0,-130,0,3,3,h+130,blue,INK);
        block(f,0,y-7,0,8,8,14,SILVER,blue);
        int a=f->v->tick*52+f->seed*275;
        int sn=sinq(a),cs=cosq(a);
        for(int i=-1;i<=1;i+=2) {
            int n=f->detail?5:2;
            for(int j=0;j<n;j++) {
                int u=i*(9+j*36/n),v=i*(8+(j+1)*36/n);
                int x=sn*12>>12,z=cs*12>>12;
                FACE(V(u,y-x,-z),V(v,y-x,-z),V(v,y+x,z),V(u,y+x,z),j&1?blue:C(506be3));
                FACE(V(u,y+x,z),V(v,y+x,z),V(v,y+x+1,z),V(u,y+x+1,z),neon);
            }
        }
        glow(f,V(0,y,-9),145,C(ff62f4));
    }
}

/* Keep motion in world space so the flock, sparks and orbital traffic
   have parallax and a deterministic pose when scrubbing a replay. */
static void traffic(const Frame *f,int kind) {
    int t=f->v->tick;
    if(kind==VENT) {
        for(int j=0;j<10;j++) {
            int age=(t+j*59+f->seed)&127;
            int x=((j*7%17)-8)*age/48,y=age*(128-age)/72;
            int z=(j*11%15)-7;
            TRI(V(x-1,y,z),V(x+1,y,z),V(x,y+(64-age)/7,z),j&1?GOLD:ORANGE);
        }
        return;
    }
    if(kind==CRANES) {
        for(int i=-2;i<=2;i++) {
            int x=(sinq(t*34+f->seed*257)*105>>12)+i*14;
            int y=sinq(t*65+i*6151)>>9,z=iabs(i)*14;
            int flap=sinq(t*860+i*1934)>>10;
            for(int j=-1;j<=1;j+=2) {
                TRI(V(x,y,z-3),V(x+j*4,y+flap,z),V(x,y,z+4),WHITE);
                TRI(V(x+j*4,y+flap,z),V(x+j*8,y+flap*2-3,z+2),V(x,y,z+4),INK);
            }
        }
        return;
    }
    int phase=t*67+f->seed*257;
    int x=sinq(phase)*150>>12,y=cosq(phase*2)>>9;
    int dir=cosq(phase)>0?1:-1;
    for(int i=-1;i<=1;i+=2) {
        Vec tip=V(x+22*dir,y,0),wing=V(x-16*dir,y+2,i*20);
        Vec root=V(x-11*dir,y-3,i*4);
        TRI(tip,wing,root,C(6d74c0));
        TRI(tip,root,V(x-9*dir,y+6,0),WHITE);
        TRI(root,wing,V(x-14*dir,y,i*7),C(f7439c));
        TRI(root,V(x-32*dir,y-3,i*4),V(x-10*dir,y,i*4),MINT);
        if(f->detail) glow(f,root,104,C(64ffff));
    }
}

void draw_landmark(const View *v,const Slice *s,const Prop *p,int ahead) {
    if(ahead< -3) return;
    Vec pos=xyz(s,p->x*256,0);
    pos.y=s->y+p->y*256;
    Vec o=to_view(v,pos);
    int gate=p->kind==TORII || p->kind==GANTRY || p->kind==HALO;
    if(o.z<-(gate?780:3200) || iabs(o.x)>o.z*2+(p->kind>=CRANES?12000:5200)) return;
    if(!gate && ahead>38 && p->size<22) return;
    int detail=ahead<(v->quality==ULTRA?23:v->quality==FULL?18:12);
    Frame local={v,o,world_vector(v,(Vec){s->nx>>6,0,s->nz>>6}),
                 world_vector(v,(Vec){0,64,0}),world_vector(v,(Vec){-s->nz>>6,0,s->nx>>6}),
                 detail,p->seed,imax(12,(pos.y>>6)+6)};
    const Frame *f=&local;
    int h=gate?(s->edge>>6)+8:p->size*4;
    switch(p->kind) {
    case CRANES: case VENT: case SHUTTLE: traffic(f,p->kind); break;
    case TORII: torii(f,h); break;
    case PAGODA: pagoda(f,h); break;
    case BLOSSOM: case FALLS: gorge(f,h,p->kind==BLOSSOM); break;
    case STACK: case LAVA: case GANTRY: case SMELTER: foundry(f,h,p->kind); break;
    case HALO: case ORBITER: case ARRAY: case CRYSTAL: orbital(f,h,p->kind); break;
    }
}
