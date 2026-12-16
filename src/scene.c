#include "render.h"


#define METERS(u) ((int)((u)*256))
#define PX(x,y) ((Pt){x,y})

/* Clip in view space before perspective division. Normal road strips take
   the all-in-front path. Only panels touching the camera need intersections. */
static int clip_points(const View *v,const Vec *src,int n,Pt *p) {
    int count=0;
    for(int i=0,j=n-1;i<n;j=i++) {
        Vec a=src[j], b=src[i];
        if((a.z<NEAR_PLANE)!=(b.z<NEAR_PLANE)) {
            /* Adjacent faces traverse a shared edge in opposite directions.
               Always round the intersection from the same endpoint. */
            Vec lo=a.z<b.z?a:b, hi=a.z<b.z?b:a;
            int f=((NEAR_PLANE-lo.z)*1024)/(hi.z-lo.z);
            Vec near=along(lo,hi,f);
            near.z=NEAR_PLANE;
            p[count++]=project(v,near);
        }
        if(b.z>=NEAR_PLANE) p[count++]=project(v,b);
    }
    return count;
}
static void clipped(const View *v,const Vec *src,int n,Ink ink) {
    Pt p[8];
    int count=clip_points(v,src,n,p);
    if(count>=3) poly(p,count,ink);
}
void scene_face(const View *v,Vec a,Vec b,Vec c,Vec d,Ink col) {
    if(a.z>=NEAR_PLANE && b.z>=NEAR_PLANE && c.z>=NEAR_PLANE && d.z>=NEAR_PLANE)
        quad(project(v,a),project(v,b),project(v,c),project(v,d),col);
    else if(a.z>=NEAR_PLANE || b.z>=NEAR_PLANE || c.z>=NEAR_PLANE || d.z>=NEAR_PLANE) {
        Vec p[4]={a,b,c,d};
        clipped(v,p,4,col);
    }
}
/* Only cover the exposed long edges. Filtering the joins as well
   would draw a seam across each pair of consecutive road panels. */
static void stripe(const View *v,Vec a,Vec b,Vec c,Vec d,Ink ink) {
    if(a.z<NEAR_PLANE || b.z<NEAR_PLANE || c.z<NEAR_PLANE || d.z<NEAR_PLANE) {
        scene_face(v,a,b,c,d,ink);
        return;
    }
    Pt p=project(v,a),q=project(v,b),r=project(v,c),s=project(v,d);
    quad(p,q,r,s,ink);
    smooth_line(p,s,ink);
    smooth_line(q,r,ink);
}
void scene_tri(const View *v,Vec a,Vec b,Vec c,Ink col) {
    if(a.z>=NEAR_PLANE && b.z>=NEAR_PLANE && c.z>=NEAR_PLANE)
        tri(project(v,a),project(v,b),project(v,c),col);
    else if(a.z>=NEAR_PLANE || b.z>=NEAR_PLANE || c.z>=NEAR_PLANE) {
        Vec p[3]={a,b,c};
        clipped(v,p,3,col);
    }
}

typedef struct { Vec center,axis,up; int width; } Ring;
static Ring new_ring(const View *v,const Slice *s) {
    Vec up={0,4096,-v->tilt};
    if(s->pitch || v->pitch) {
        int sn=sinq(s->pitch);
        up=world_vector(v,(Vec){(s->nz*sn)>>12,cosq(s->pitch),-(s->nx*sn>>12)});
    }
    return (Ring){to_view(v,xyz(s,0,0)),world_vector(v,(Vec){s->nx,s->bank,s->nz}),up,s->edge};
}
static inline Vec position(const Ring *r,int dx,int dy) {
    return (Vec){r->center.x+((r->axis.x*dx+r->up.x*dy)>>12),
                 r->center.y+((r->axis.y*dx+r->up.y*dy)>>12),
                 r->center.z+((r->axis.z*dx+r->up.z*dy)>>12)};
}
static void ribbon(const View *v,const Ring *a,const Ring *b,int x,int y,int x1,int y1,Ink col) {
    scene_face(v,position(a,x,y),position(a,x1,y1),position(b,x1,y1),position(b,x,y),col);
}
static void trim(const View *v,const Ring *a,const Ring *b,int side,int x,int y,int x1,int y1,Ink col) {
    scene_face(v,position(a,side*(a->width+x),y),position(a,side*(a->width+x1),y1),
               position(b,side*(b->width+x1),y1),position(b,side*(b->width+x),y),col);
}

/* The fourth colour is the reflection from the barrier. These bands follow
   the mesh, including its camber, instead of being painted over the frame. */
typedef struct {
    Ink tarmac[4], terrain[4], lamp, kerb, stripe;
} Light;
static const Light lighting[2][COURSES]={
    {
        {{RGB(0x536780),RGB(0x50637d),RGB(0x495f7a),RGB(0x628998)},
         {RGB(0x59bc73),RGB(0x92d355),RGB(0xc5e961),RGB(0x409270)},RGB(0x00ffda),ORANGE,WHITE},
        {{RGB(0x665767),RGB(0x625465),RGB(0x574b5c),RGB(0x8c726a)},
         {RGB(0xdf7d4d),RGB(0xffaf5d),RGB(0xffcc7b),RGB(0xab4f48)},GOLD,ORANGE,WHITE},
        {{RGB(0x4e5078),RGB(0x4a4c73),RGB(0x43436a),RGB(0x796485)},
         {RGB(0x667699),RGB(0x9cabbc),RGB(0xc5c5c9),RGB(0x445382)},RGB(0xff73b4),RGB(0xf34768),WHITE},
        {{RGB(0x384f62),RGB(0x364b5d),RGB(0x263c49),RGB(0x36796c)},
         {RGB(0x3c8465),RGB(0x489873),RGB(0x82b85f),RGB(0x1e6263)},RGB(0x5dffdf),RGB(0xec4933),RGB(0xfff3bc)},
        {{RGB(0x41354b),RGB(0x46384e),RGB(0x342a3d),RGB(0x9b4035)},
         {RGB(0x602c39),RGB(0x763741),RGB(0x983943),RGB(0x391e36)},RGB(0xffa527),RGB(0xff5426),RGB(0xfff3b2)},
        {{RGB(0x373656),RGB(0x3b395e),RGB(0x282a4d),RGB(0x694398)},
         {RGB(0x382360),RGB(0x523690),RGB(0x867ae7),RGB(0x24245c)},RGB(0x66fbff),RGB(0xf847bd),RGB(0xbceaff)}
    },{
        {{RGB(0x222748),RGB(0x252a4e),RGB(0x191f40),RGB(0x214e6b)},
         {RGB(0x173856),RGB(0x17516b),RGB(0x206580),RGB(0x0c1a38)},RGB(0x45fff6),RGB(0xff4093),RGB(0x434678)},
        {{RGB(0x2c1d40),RGB(0x302146),RGB(0x241738),RGB(0x6a3752)},
         {RGB(0x572554),RGB(0x7a3162),RGB(0x95396a),RGB(0x271733)},RGB(0xffab49),RGB(0xff446b),RGB(0x623b6a)},
        {{RGB(0x172641),RGB(0x1a2a4b),RGB(0x141f3c),RGB(0x23446d)},
         {RGB(0x1b315d),RGB(0x284570),RGB(0x316488),RGB(0x122349)},RGB(0x49ffd1),RGB(0xb369ff),RGB(0x394d87)},
        {{RGB(0x122744),RGB(0x162b45),RGB(0x0c2038),RGB(0x11516b)},
         {RGB(0x0c2a3b),RGB(0x153f47),RGB(0x23535c),RGB(0x132b3d)},RGB(0x54ffd8),RGB(0xff5365),RGB(0x26667f)},
        {{RGB(0x221531),RGB(0x2b1936),RGB(0x1b112d),RGB(0x76203e)},
         {RGB(0x3b1731),RGB(0x542136),RGB(0x8e2138),RGB(0x25112a)},RGB(0xffba3a),RGB(0xff3725),RGB(0x852544)},
        {{RGB(0x131838),RGB(0x171b40),RGB(0x101131),RGB(0x4e2474)},
         {RGB(0x0c1032),RGB(0x1b1945),RGB(0x332869),RGB(0x191433)},RGB(0x32fdff),RGB(0xff47d9),RGB(0x472ca0)}
    }
};
static inline const Light *light(const View *v) { return &lighting[v->night][v->theme]; }

static inline int verge(const Ring *ring,int k) {
    return ring->width+METERS(23)+((sinq(k*1660)*300)>>12);
}

static int outside_edge(const View *v,const Ring *r,int side,int inset) {
    Vec p=position(r,side*(r->width-inset),0);
    return side*p.x*v->focal > (W/2+4)*p.z &&
           r->axis.x*v->focal > side*r->axis.z*(W/2+4);
}

static void shoulder(const View *v,const Ring *a,const Ring *b,int side,int k,int high,int bridge,int detail) {
    const Ink *tints=light(v)->terrain;
    if(!bridge && a->axis.x>3400 && b->axis.x>3400 &&
       outside_edge(v,a,side,0) && outside_edge(v,b,side,0)) return;
    if(bridge) {
        if(!detail) return;
        trim(v,a,b,side,0,0,102,-100,v->night?light(v)->stripe:RGB(0xadc3cd));
        if(k%8==0 && detail && v->cx==W/2) {
            int wall=a->width*side;
            scene_face(v,position(a,wall,-72),position(a,wall,-6600),
                         position(b,wall,-6600),position(b,wall,-72),v->night?INK:RGB(0x537694));
        }
        return;
    }
    int end=METERS(30);
    Vec inside=position(a,a->width*side,-9), inside2=position(b,b->width*side,-9);
    /* The far edge of this panel is the near edge of the next strip. */
    Vec edge=position(a,verge(a,k)*side,-165);
    Vec edge2=position(b,verge(b,high)*side,-165);
    scene_face(v,inside,edge,edge2,inside2,tints[(k>>1)&1]);
    if(detail) {
        scene_tri(v,inside,edge,edge2,tints[(k&2)?1:2]);
        scene_face(v,edge,position(a,(a->width+end)*side,-3330),
                   position(b,(b->width+end)*side,-3330),edge2,tints[3]);
    }
}

static void barrier(const View *v,const Ring *a,const Ring *b,int side,int k,int open,int near) {
    const Light *lit=light(v);
    int night=v->night;
    if(night && v->quality==ULTRA && a->center.z<METERS(30)) {
        /* Alternating kerb colours spill onto the banked surface. */
        Ink glow=blend(lit->lamp,(k&1)?lit->kerb:lit->lamp,21);
        trim(v,a,b,side,-644,1,-282,1,blend(lit->tarmac[0],glow,6));
        trim(v,a,b,side,-478,1,-300,1,blend(lit->tarmac[0],glow,12));
        trim(v,a,b,side,-360,1,-295,1,blend(lit->tarmac[0],glow,20));
    } else if(night) trim(v,a,b,side,-644,1,-282,1,lit->tarmac[3]);
    Ink border=night?lit->lamp:RGB(0xfffcdd);
    trim(v,a,b,side,-259,1,-44,1,(k&1)?lit->kerb:lit->stripe);
    stripe(v,position(a,side*(a->width-314),1),position(a,side*(a->width-259),1),
           position(b,side*(b->width-259),1),position(b,side*(b->width-314),1),border);
    if(open) {
        trim(v,a,b,side,-54,0,24,0,BLACK);
        return;
    }
    trim(v,a,b,side,-45,0,-45,188,night?SHADOW:(k&2)?RGB(0x172d44):RGB(0x20364a));
    if(near) {
        trim(v,a,b,side,-45,night?85:127,-45,160,lit->lamp);
        trim(v,a,b,side,-45,188,32,188,night?lit->stripe:RGB(0xd8e7ea));
    }
}

static void tunnel(const View *v,const Ring *a,const Ring *b,int k,int portal,int near) {
    /* Seven planes make up the bore, with the cross section following
       both the heading and the bank of the road. */
    const Light *lights=&lighting[1][v->theme];
    Ink lamp=lights->lamp, edge=lights->kerb;
    Ink wall=blend(lights->tarmac[0],SHADOW,13);
    Ink panel=blend(lights->tarmac[3],INK,12);
    Ink ceiling=(k&2)?RGB(0x10162e):RGB(0x161b36);
    int w=a->width-1190, w1=b->width-1190;
    scene_face(v,position(a,-w,2350),position(a,w,2350),
        position(b,w1,2350),position(b,-w1,2350),ceiling);
    for(int side=-1;side<=1;side+=2) {
        trim(v,a,b,side,108,-120,108,1320,(k&2)?wall:panel);
        trim(v,a,b,side,108,1320,-1190,2350,(k&2)?panel:wall);
        if(near) {
            trim(v,a,b,side,106,703,106,845,(k&3)?edge:WHITE);
            trim(v,a,b,side,-944,2155,-1096,2276,(k&3)?lamp:WHITE);
            if(!(k&1)) {
                trim(v,a,b,side,106,326,106,438,panel);
                trim(v,a,b,side,-437,1752,-616,1895,ceiling);
            }
        }
        if(!portal && (k%4!=0 || !near)) continue;
        int width=portal?482:135;
        Ink c=portal?RGB(0x151937):RGB(0x384977);
        int x=side*a->width;
        #define PT(u,h) position(a,x+side*(u),h)
        scene_face(v,PT(-13,0),PT(width,0),PT(width,1420),PT(-13,1280),c);
        scene_face(v,PT(-13,1280),PT(width,1420),PT(-1190,2320+width),PT(-1190,2200),c);
        if(portal) {
            scene_face(v,PT(15,0),PT(162,0),PT(162,1360),PT(15,1310),edge);
            scene_face(v,PT(15,1310),PT(162,1360),PT(-1190,2400),PT(-1190,2250),lamp);
        }
        #undef PT
    }
    if(portal || (k%4==0 && near)) {
        scene_face(v,position(a,-w,2200),position(a,w,2200),
                   position(a,w,portal?2802:2455),position(a,-w,portal?2802:2455),RGB(0x202547));
        scene_face(v,position(a,-w,2250),position(a,w,2250),
                   position(a,w,2400),position(a,-w,2400),portal?lamp:edge);
    }
}

static void checker(const View *v,const Ring *a,const Ring *b,int finish) {
    int step=(a->width-260)/10;
    ribbon(v,a,b,-step*10,6,step*10,6,WHITE);
    for(int lane=-10;lane<10;lane++) {
        Vec l=position(a,lane*step,7), r=position(a,(lane+1)*step,7);
        Vec l1=position(b,lane*step,7), r1=position(b,(lane+1)*step,7);
        for(int i=lane&1;i<4;i+=2)
            scene_face(v,along(l,l1,i*256),along(r,r1,i*256),along(r,r1,(i+1)*256),along(l,l1,(i+1)*256),finish?BLACK:NAVY);
    }
}

static void arrow_pad(const View *v,const Ring *a,const Ring *b,int lane,int w,int ramp,int k) {
    Ink bottom=ramp?RGB(0xe45922):v->night?RGB(0x04668d):RGB(0x097692);
    Ink bright=ramp?RGB(0xffd14b):MINT;
    int offset=lane*256, tip=ramp?350:274;
    Vec l=position(a,offset-w,3),r=position(a,offset+w,3);
    Vec l1=position(b,offset-w,3),r1=position(b,offset+w,3);
    if(l.z>=NEAR_PLANE && r.z>=NEAR_PLANE && l1.z>=NEAR_PLANE && r1.z>=NEAR_PLANE) {
        Pt u=project(v,l1),t=project(v,r1);
        u.y--; t.y--;
        quad(project(v,l),project(v,r),t,u,bottom);
    } else scene_face(v,l,r,r1,l1,bottom);
    for(int i=-1;i<=1;i+=2) {
        int x=offset+i*w;
        ribbon(v,a,b,x,3,x-i*82,3,bright);
        stripe(v,position(a,x-i*44,4),position(a,x-i*63,4),
               position(b,x-i*63,4),position(b,x-i*44,4),WHITE);
        Vec end=position(a,x-i*121,4);
        Vec top=position(b,x-i*121,4);
        Vec center=position(a,offset,4), center2=position(b,offset,4);
        stripe(v,end,along(end,top,tip),along(center,center2,432+tip),
               along(center,center2,432),((k-(v->tick>>3))&3)?bright:WHITE);
    }
}

/* Paint the headlight footprint into the asphalt before adding road
   markings. The centre is measured from the vehicle's axis at each road
   sample so the cones sweep over banked corners when the driver turns. */
typedef struct { Vec origin; int sn,cs,dist; } Lamps;
static int beam_axis(const Lamps *l,const Slice *s) {
    return ((l->origin.x-s->x)*l->cs-(l->origin.z-s->z)*l->sn)>>12;
}
static int beam_width(int d,int layer) {
    if(d<=0 || d>=7168) return 0;
    int width=imin(imin(d*2/5+180,(7168-d)*3/10),1160);
    return imax(0,width-layer*226);
}
static void headlights(const View *v,const Lamps *l,const Slice *s,
                       const Ring *a,const Ring *b,int k,Ink asphalt) {
    int d=k*STEP-l->dist;
    if(d < -STEP || d>=7168) return;
    int u=beam_axis(l,s),w=beam_axis(l,s+1);
    int bound=a->width-340,bound1=b->width-340;
    Ink ice=v->theme==1?RGB(0xffdfbd):RGB(0xb9f4ff);
    for(int i=0;i<4;i++) {
        int core=i>1,side=i==2?-1:1;
        int shift=core?side*196:0;
        int ra=beam_width(d,core?2:i)>>core,rb=beam_width(d+STEP,core?2:i)>>core;
        if(!(ra|rb)) break;
        int x=iclamp(u+shift-ra,-bound,bound),y=iclamp(u+shift+ra,-bound,bound);
        int x1=iclamp(w+shift-rb,-bound1,bound1),y1=iclamp(w+shift+rb,-bound1,bound1);
        if(x==y && x1==y1) continue;
        Vec start=position(a,x,0),end=position(a,y,0);
        Vec left=position(b,x1,0),right=position(b,y1,0);
        Ink color=blend(asphalt,ice,core?7:2+i*2);
        if(rb && left.z>=NEAR_PLANE && right.z>=NEAR_PLANE &&
           start.z>=NEAR_PLANE && end.z>=NEAR_PLANE &&
           !(s[1].flags&(GAP|RAMP|BOOST|GATE))) {
            /* Each narrower cone extends one pixel beyond its parent.
               Otherwise rounded banked edges punch dots through the beam. */
            Pt p=project(v,left),q=project(v,right);
            p.y-=1+imin(i,2);
            q.y-=1+imin(i,2);
            quad(project(v,start),project(v,end),q,p,color);
        } else scene_face(v,start,end,right,left,color);
    }
}

/* Each beacon is fixed to the road normal. The nearest pair passes
   over the player's shoulders as the car goes through the inversion. */
static void loop_beacon(const View *v,const Ring *a,int side,int k) {
    const Light *lit=light(v);
    int x=side*(a->width+90);
    int h=(k&4)?750:1110;
    Ink c=((k/4-(v->tick>>4))&3)?lit->lamp:WHITE;
    Vec p=position(a,x,-288),q=position(a,x+side*140,-288);
    Vec u=position(a,x+side*290,h),t=position(a,x+side*130,h);
    scene_face(v,p,q,u,t,lit->terrain[3]);
    scene_face(v,t,u,position(a,x+side*300,h+185),position(a,x+side*120,h+185),c);
    if(t.z>=NEAR_PLANE && t.z<13000) {
        Pt at=project(v,t);
        int r=iclamp(10800/t.z,1,5);
        if(v->quality==ULTRA) light_pool(at,r*3,r*3,c,15);
        disc(at.x,at.y,r,WHITE);
    }
}

static void road(const View *v,const Slice *s,int k,const Ring *a,const Ring *b,int near,int finish,
                 const Lamps *lamps) {
    if(s->flags&GAP) return;
    const Light *lit=light(v);
    Ink asphalt=lit->tarmac[(k>>1)&1];
    Vec left=position(a,-a->width,0),right=position(a,a->width,0);
    Vec left1=position(b,-b->width,0),right1=position(b,b->width,0);
    if(near && v->quality==ULTRA && !v->pitch && !s->pitch && !s[1].pitch && !(s->flags&TUNNEL)) {
        int sn=sinq(v->yaw-s->yaw),cs=cosq(v->yaw-s->yaw);
        int grade=(cs*s->grade+sn*s->bank)>>12, bank=(cs*s->bank-sn*s->grade)>>12;
        Reflection plane={v->cy-(((v->tilt+grade)*v->focal)>>12),bank,v->night};
        Pt projected[8];
        int count=clip_points(v,(Vec[]){left,right,right1,left1},4,projected);
        if(count>=3) gloss(projected,count,asphalt,&plane);
    } else {
        scene_face(v,left,right,right1,left1,asphalt);
        if(s->pitch || s[1].pitch) {
            for(int side=-1;side<=1;side+=2) {
                trim(v,a,b,side,0,-380,0,0,lit->terrain[3]);
                trim(v,a,b,side,0,-190,0,-55,(k&3)?lit->lamp:WHITE);
                if(!(k&3)) loop_beacon(v,a,side,k);
                if(near) trim(v,a,b,side,-640,2,-596,2,
                    ((k-(v->tick>>3))&3)?lit->lamp:WHITE);
            }
        }
        if(near && v->quality==ULTRA && (s->flags&TUNNEL)) {
            /* The strips in the ceiling have matching footprints on
               the deck. They share the tunnel's bank and panel spacing. */
            Ink lamp=(k&3)?lit->lamp:WHITE;
            for(int side=-1;side<=1;side+=2) {
                if(outside_edge(v,a,side,1180) && outside_edge(v,b,side,1180)) continue;
                trim(v,a,b,side,-1180,0,-666,0,blend(asphalt,lamp,2));
                trim(v,a,b,side,-1030,0,-854,0,blend(asphalt,lamp,4));
            }
        }
    }
    if(near) {
        /* Dark tyre paths, stencilled lane markers and the start boxes. */
        for(int side=-1;side<=1;side+=2)
            ribbon(v,a,b,side*766,1,side*(v->quality==ULTRA?854:908),1,lit->tarmac[2]);
        if(v->night && lamps) headlights(v,lamps,s,a,b,k,lit->tarmac[0]);
        if(k%3==2) for(int side=-1;side<=1;side+=2) {
            Ink paint=v->night?RGB(0x879cce):RGB(0xfff6d8);
            Vec l=position(a,side*1070,2),r=position(a,side*1118,2);
            Vec l1=position(b,side*1070,2),r1=position(b,side*1118,2);
            stripe(v,l,r,r1,l1,paint);
        }
        if(k==1 || k==4) {
            for(int side=-1;side<=1;side+=2) {
                Vec l=position(a,side*670,4), r=position(a,side*1312,4);
                scene_face(v,l,r,along(r,position(b,side*1312,4),38),along(l,position(b,side*670,4),38),WHITE);
            }
        }
    }
    if(!near && (s->flags&(RAMP|BOOST))) {
        int ramp=s->flags&RAMP, x=s->pad*256, w=ramp?1410:780;
        ribbon(v,a,b,x-w,3,x+w,3,ramp?GOLD:MINT);
    }
    else if(s->flags&BOOST) arrow_pad(v,a,b,s->pad,780,0,k);
    else if(s->flags&RAMP) arrow_pad(v,a,b,0,1410,1,k);
    if((k==0 || k==finish-1) && near) checker(v,a,b,k>0);
    if(near && ((s->flags&GATE) || k==6) && !(s->flags&(RAMP|BOOST))) {
        /* The gantry casts a diagonal band across the road. */
        Vec l=position(a,-a->width,6),right=position(a,a->width,6);
        Vec l2=position(b,-b->width,6),right2=position(b,b->width,6);
        scene_face(v,l,along(right,right2,360),along(right,right2,996),
                   along(l,l2,644),blend(asphalt,INK,12));
    }
    for(int side=-1;side<=1;side+=2) {
        if(near) {
            /* If the innermost stripe is off the same side of the display
               at both ends, the entire barrier is clipped. */
            if(v->cx==W/2 && outside_edge(v,a,side,648) && outside_edge(v,b,side,648)) continue;
        }
        if(near) barrier(v,a,b,side,k,s->flags&OPEN,near);
        else trim(v,a,b,side,-245,2,8,100,(k&1)?lit->kerb:v->night?lit->lamp:WHITE);
    }
}

/* Only the connected deck under the tyres receives contact effects.
   Stop at the lip of a jump, even when the landing is visible behind it.
   A scanline interval is enough for this short section of road. */
static void contact_mask(View *v,const Course *c,int d,int x,int lift) {
    static RoadMask mask;
    int k=d>>10;
    if(c->path[k].edge-iabs(x)>1450 && lift<512 &&
       !(c->path[k].flags&OPEN)) return;
    for(int y=0;y<H;y++) mask.row[y]=(Span){W,0};
    int start=k,end=k+1;
    while(start>0 && start>k-2 && !(c->path[start-1].flags&GAP)) start--;
    while(end<k+3 && !(c->path[end].flags&GAP)) end++;
    Ring a=new_ring(v,c->path+start);
    for(int i=start;i<end;i++) {
        Ring b=new_ring(v,c->path+i+1);
        int l=a.width-55,r=b.width-55;
        Vec corners[]={position(&a,-l,0),position(&a,l,0),position(&b,r,0),position(&b,-r,0)};
        Pt p[8];
        int n=clip_points(v,corners,4,p);
        if(n>=3) mask_extend(&mask,p,n);
        a=b;
    }
    v->ground=&mask;
}

static void shadow(const View *v,Car car,int lift,int wide) {
    Vec o=to_view(v,car.pos);
    int sine=sinq(car.yaw),cosine=cosq(car.yaw);
    Vec x=rotate(v,(Vec){cosine,car.bank,-sine});
    Vec z=rotate(v,(Vec){sine,car.grade,cosine});
    int w=wide?395:353;
    int sun_x=23+lift/6,sun_z=-33;
    if(wide && v->quality==ULTRA && !v->night) {
        int angle=car.yaw-skies[v->theme].sun.x*65536/SKY_W;
        sun_x=(sinq(angle)*(148+lift))>>12;
        sun_z=-(cosq(angle)*(138+lift))>>12;
    }
    static const int8_t corners[][2]={{-6,-9},{-4,-11},{4,-11},{6,-9},{6,8},{4,11},{-4,11},{-6,8}};
    Pt p[8];
    for(int k=0;k<8;k++) {
        int dx=corners[k][0]*w/6+sun_x, dz=corners[k][1]*55+sun_z;
        Vec a={o.x+((x.x*dx+z.x*dz)>>12),o.y+((x.y*dx+z.y*dz)>>12),o.z+((x.z*dx+z.z*dz)>>12)};
        if(a.z<NEAR_PLANE) return;
        p[k]=project(v,a);
    }
    shadow_poly(p,8,v->night?(wide?RGB(0x101733):RGB(0x060b1b)):
        lift>600?RGB(0x39475b):wide?RGB(0x344056):RGB(0x172233),v->ground);
}

/* At the back of the view, reject whole road sections before
   clipping the individual wall panels, lamps and ribbons. */
static int behind(const View *v,const Ring *r,int tunnel) {
    int extent=r->width+(tunnel?520:128);
    int depth=r->center.z+((iabs(r->axis.z)*extent)>>12);
    int height=tunnel?2810:200;
    depth+=imax((-v->tilt*height)>>12,(v->tilt*120)>>12);
    return depth<NEAR_PLANE-2;
}

/* Space distant rings farther apart while preserving boundaries at bridges,
   jumps, boost pads, portals, the start and the finish. Never skip a prop,
   sign or gate just because it lies between two road samples. */
static void world(const View *v,const Course *c,int d,const GhostPose *ghost,const Car *player) {
    int base=d>>10, quality=v->quality;
    int start=imax(0,base-4), end=imin(c->count+TAIL,base+(int[]){43,65,84,108}[quality]);
    /* Keep the return leg from being drawn across the near arc. */
    if(v->pitch) {
        int limit=base;
        while(limit<end && c->path[limit].pitch && limit-base<25) limit++;
        if(limit<end && c->path[limit].pitch) end=limit;
    } else if(end<c->count && c->path[end].pitch) {
        /* The top and return arc can sit closer than the entry. Reveal
           the whole silhouette together, down to the exit apron. */
        while(end<c->count && c->path[end].pitch) end++;
        end=imin(c->count,end+4);
    }
    int full=(int[]){7,10,13,14}[quality], props=(int[]){17,30,41,57}[quality];
    int lo=0,hi=c->prop_count;
    while(lo<hi) {
        int mid=(lo+hi)/2;
        if(c->props[mid].slice<end) lo=mid+1;
        else hi=mid;
    }
    int p=lo-1;
    Ring b=new_ring(v,c->path+end);
    View dark=*v;
    dark.night=1;
    Lamps lamps;
    if(player) lamps=(Lamps){player->pos,sinq(player->yaw),cosq(player->yaw),d};
    int ghost_k=ghost?imax(0,(ghost->dist-672)>>10):-1;
    for(int high=end;high>start;) {
        int k=high-1;
        int dist=k-base;
        int stride=dist>74?8:dist>45?5:dist>26?3:dist>=full?2:1;
        if(c->path[k].pitch) stride=dist>26?2:1;
        const int boundaries=GAP|BRIDGE|TUNNEL|OPEN|GATE|RAMP|BOOST;
        /* Round to fixed indices to keep the outline steady as it approaches. */
        int stop=imax(base+full,k-k%stride);
        while(k>stop && !!c->path[k].pitch==!!c->path[k-1].pitch &&
              !((c->path[k-1].flags^c->path[k].flags)&boundaries)) k--;
        const Slice *s=c->path+k;
        Ring a=new_ring(v,s);
        int distance=k-base;
        int near=distance<full;
        int visible=a.center.z>-4600 && iabs(a.center.x)<a.center.z*2+12500;
        int underground=s->flags&TUNNEL;
        if(visible && !(s->flags&GAP) && v->cx==W/2 && !underground && !s->pitch && !s[1].pitch) {
            for(int side=-1;side<=1;side+=2)
                shoulder(v,&a,&b,side,k,high,s->flags&BRIDGE,near && distance<10);
        }
        while(p>=0 && c->props[p].slice>=k) {
            const Prop *object=c->props+p--;
            if(underground || (v->pitch && (v->pc<3200 || v->ps>0))) continue;
            int ahead=object->slice-base;
            if(ahead<props || object->size>=14 || object->kind==BALLOON)
                draw_props(v,c,object,ahead);
        }
        if(v->pitch && v->pc<3200 && !s->pitch && !s[1].pitch) visible=0;
        if((s->pitch || s[1].pitch) && a.center.y>0 && b.center.y>0 &&
           (a.center.y-4000)*v->focal>(v->cy+4)*(a.center.z+3600) &&
           (b.center.y-4000)*v->focal>(v->cy+4)*(b.center.z+3600)) visible=0;
        if(distance<0 && behind(v,&a,underground) && behind(v,&b,underground)) visible=0;
        if(visible) {
            if(underground) tunnel(v,&a,&b,k,!(s[-1].flags&TUNNEL),near);
            road(underground?&dark:v,s,k,&a,&b,near,c->count,player?&lamps:0);
            if(distance>0 && distance<37) for(int j=k;j<high;j++) {
                const Slice *sign=c->path+j;
                if(sign->flags&CHEVRON) draw_sign(v,sign,sign->bank<0?1:-1);
            }
            if(((s->flags&GATE) || k==6) && v->cx==W/2 && k*STEP>d+240) {
                int index=0;
                for(int j=0;j<STAGES;j++) if(k==c->gates[j]) index=j+1;
                draw_gate(v,s,index);
            }
        }
        /* The order includes the near edge of the ghost's rear wing. */
        if(ghost && k<=ghost_k && ghost_k<high) {
            const Slice *under=c->path+(ghost->dist>>10);
            Car g={car_position(c,ghost->dist,ghost->x),tangent(c,ghost->dist)+ghost->yaw,under->grade,under->bank,0,0,ghost->twist,
                   anglediff(loop_pitch(c,ghost->dist),v->pitch)};
            g.pos.y+=ghost->lift;
            View rival=*v;
            if(ghost->skin) rival.gt=ghost->skin>PAINTS;
            int paint=ghost->skin?(ghost->skin-1)%PAINTS:0;
            show_car(&rival,g,paint,TRANSLUCENT|(ghost->medal<<GHOST_MEDAL_SHIFT));
        }
        b=a;
        high=k;
    }
    if(start==0) {
        Ring a=b;
        a.center=plus(a.center,rotate(v,(Vec){c->path[0].nz*2,0,-c->path[0].nx*2}));
        scene_face(v,position(&a,-a.width,0),position(&b,-b.width,0),position(&b,b.width,0),
            position(&a,a.width,0),light(v)->tarmac[0]);
        for(int side=-1;side<=1;side+=2) barrier(v,&a,&b,side,0,0,1);
    }
}

static void trails(const Race *r,const View *v,Car car) {
    if(!((r->boost && !r->braking) || r->drifting || r->sparks) || r->stun || r->twist) return;
    Vec o=to_view(v,car.pos);
    Vec side=rotate(v,(Vec){cosq(car.yaw),car.bank,-sinq(car.yaw)});
    Vec along_car=rotate(v,(Vec){sinq(car.yaw),car.grade,cosq(car.yaw)});
    for(int sign=-1;sign<=1;sign+=2) for(int i=0;i<7;i++) {
        int age=(v->tick+(i*13))%41;
        int dx=sign*(245+age*2+(i%3)*22),dz=-310-age*13;
        Vec p={o.x+((side.x*dx+along_car.x*dz)>>12),o.y+((side.y*dx+along_car.y*dz)>>12)+14,
               o.z+((side.z*dx+along_car.z*dz)>>12)};
        if(p.z<NEAR_PLANE) continue;
        if(r->sparks) p.y+=((i*35+age*7)%95);
        else if(r->drifting) p.y+=age*3;
        else if(!r->boost) continue;
        Pt a=project(v,p);
        if(r->drifting && !r->sparks)
            disc(a.x,a.y,1+age/8,i%2?RGB(0xc9cfdb):RGB(0x919cae));
        else {
            int h=r->sparks?2:7;
            line(a.x,a.y,a.x+sign*h,a.y+h,r->sparks?GOLD:i%2?(r->nitro?RGB(0xfc72fc):MINT):WHITE);
        }
    }
}

/* The two exhaust ports move with the car. Project the jets in car space so
   their length and position follow camera changes, jumps and banking. */
static void exhaust(const Race *r,const View *v,Car car) {
    if(r->stun || r->braking || r->twist || !r->boost) return;
    Ring base={to_view(v,car.pos),rotate(v,(Vec){cosq(car.yaw),car.bank,-sinq(car.yaw)}),
               {0,4096,-v->tilt},0};
    Vec forward=rotate(v,(Vec){sinq(car.yaw),car.grade,cosq(car.yaw)});
    int z=v->gt?-558:-505, off=v->gt?171:111;
    for(int side=-1;side<=1;side+=2) {
        int length=(r->nitro?324:236)+(sinq(v->tick*2436+side*8000)>>6);
        Vec center=position(&base,off*side,87);
        Vec a={center.x+((forward.x*z)>>12),center.y+((forward.y*z)>>12),center.z+((forward.z*z)>>12)};
        Vec tip={a.x-((forward.x*length)>>12),a.y-((forward.y*length)>>12),a.z-((forward.z*length)>>12)};
        if(a.z<NEAR_PLANE || tip.z<NEAR_PLANE) continue;
        Pt start=project(v,a), end=project(v,tip);
        int radius=iclamp((v->focal*36)/a.z,2,6);
        for(int i=0;i<3;i++) {
            int w=imax(1,radius-i);
            int x=mix(end.x,start.x,245*i),y=mix(end.y,start.y,245*i);
            Ink c=i==0?(r->nitro?RGB(0x8b39ff):RGB(0x009bff)):
                  i==1?(r->nitro?RGB(0xff61bc):RGB(0x28ffed)):WHITE;
            tri(PX(start.x-w,start.y),PX(start.x+w,start.y),PX(x,y),c);
            span(start.y-1,start.x-w+1,start.x+w,c);
        }
    }
}

/* Brief peripheral streaks on a pad, confined to the edges of the screen. */
static void wind(const Race *r,const View *v) {
    if(!r->boost || r->stun || r->braking) return;
    for(int side=-1;side<=1;side+=2) for(int k=0;k<7;k++) {
        int u=(v->tick*4+k*41+side*13)&127;
        int distance=103+u;
        int slope=(((k*47+side*30)&127)-57);
        int x=v->cx+side*distance, y=97+((slope*distance)>>7);
        if((unsigned)x>=W || y<34 || y>=H) continue;
        int streak=12+((v->tick+k*17)&31);
        smooth_line(PX(x,y),PX(x+side*streak,y+((slope*streak)>>7)),
                    blend(screen[y*W+x],k&1?WHITE:MINT,9+(u>>3)));
    }
}

/* Shade a small elliptical pool in screen space after projecting the
   contact points onto the track. Blend with the pad or tarmac beneath it. */
static void pool(Pt p,int w,int h,Ink col,int power,const RoadMask *mask) {
    int top=imax(-h,-p.y),base=imin(h,H-p.y);
    int xscale=65536/(w*w),yscale=65536/(h*h);
    int start=imax(-w,-p.x),end=imin(w,W-p.x);
    for(int y=top;y<base;y++) {
        int value=65536-y*y*yscale;
        Ink *dst=screen+(p.y+y)*W;
        int l=start,r=end;
        if(mask) {
            Span row=mask->row[p.y+y];
            l=imax(l,row.lo-p.x);
            r=imin(r,row.hi-p.x);
        }
        for(int x=l;x<r;x++) {
            int q=value-x*x*xscale;
            int lum=(power*q)>>16;
            if(lum<=0) continue;
            int i=p.x+x;
            dst[i]=blend(dst[i],col,lum);
        }
    }
}

void light_pool(Pt p,int w,int h,Ink col,int power) {
    pool(p,w,h,col,power,0);
}

/* Keep the flare attached to the panorama. Test the core after the world
   pass so pylons, mountains and the tunnel roof can hide the sun. */
static void sunlight(const View *v,int horizon) {
    const Sky *sky=skies+v->theme+COURSES*v->night;
    int azimuth=((uint32_t)(uint16_t)v->yaw*SKY_W)>>16;
    int x=sky->sun.x-azimuth;
    if(x < -SKY_W/2) x+=SKY_W;
    int y=horizon+sky->sun.y-SKY_ZERO;
    if(iabs(x)>=W/2-3 || y<1 || y>=H/2) return;
    Pt sun=PX(W/2+x,y);
    Ink core=screen[y*W+sun.x];
    if((core>>11)<26 || (core&0x7e0)<0x500) return;
    Ink gold=v->night?RGB(0xffaccc):RGB(0xffedab);
    if(v->theme==2 && v->night) gold=RGB(0x9ff5ff);
    light_pool(sun,57,3,gold,v->night?12:19);
    light_pool(sun,33,12,WHITE,v->night?7:11);
    if(v->night) return;
    int dy=y-H/2;
    /* Coated lens ghosts drift across the optical axis on a turn. */
    light_pool(PX(W/2+x*3/5,H/2+dy*3/5),7,7,RGB(0xffbe72),8);
    light_pool(PX(W/2-x/3,H/2-dy/3),13,13,RGB(0x80ffff),7);
    light_pool(PX(W/2-x*3/4,H/2-dy*3/4),5,5,RGB(0xffecb8),10);
}

static void underglow(const View *v,Car car,int boost,int brake) {
    Vec o=to_view(v,car.pos);
    Vec x=rotate(v,(Vec){cosq(car.yaw),car.bank,-sinq(car.yaw)});
    Vec z=rotate(v,(Vec){sinq(car.yaw),car.grade,cosq(car.yaw)});
    int d=(v->gt?-595:-540)-(boost?82:0);
    int spacing=v->gt?169:111;
    for(int i=-1;i<=1;i+=2) {
        int offset=spacing*i;
        Vec q={o.x+((x.x*offset+z.x*d)>>12),o.y+((x.y*offset+z.y*d)>>12),o.z+((x.z*offset+z.z*d)>>12)};
        if(q.z<NEAR_PLANE) continue;
        int w=iclamp((v->focal*134)/q.z,4,25);
        pool(project(v,q),w,boost?w+3:w*2/3,brake?RGB(0xff3044):boost>104?RGB(0xf952ff):boost?RGB(0x00edff):RGB(0xff2462),
             brake?24:boost?18:11,v->ground);
    }
}

/* Replay cutaway. Sight along the axle from the entrance side so the
   far end of the helical deck can be painted before the near end. */
static void loop_director(const Race *r,const Look *look,Car car,int pitch) {
    const Course *c=r->course;
    int start=distance(r)>>10,end=start;
    while(start>0 && c->path[start].pitch) start--;
    while(end<c->count && c->path[end].pitch) end++;
    const Slice *s=c->path+start,*exit=c->path+end;
    Vec base=along(xyz(s,0,0),xyz(exit,0,0),512);
    int radius=(c->path[(start+end)/2].y-base.y)/2;
    base.y+=radius;
    int dir=((exit->x-s->x)*s->nx+(exit->z-s->z)*s->nz)>0?1:-1;
    int angle=s->yaw+dir*(12900+pitch/12);
    int follow=(cosq(pitch)+4096)>>4;
    int back=radius*3+600-((follow*radius)>>10);
    Vec focus=along(base,car.pos,190+follow);
    Vec cam={focus.x-((sinq(angle)*back)>>12),focus.y+1320,
             focus.z-((cosq(angle)*back)>>12)};
    View v={cam,angle,sinq(angle),cosq(angle),206,232,W/2,H/2,(int)(c-courses),
            look->quality,r->time,look->night,look->gt,0,0,0,4096};
    panorama(v.theme+v.night*COURSES,angle,v.cy-12,0);
    const Light *lit=light(&v);
    /* Foundation, triangular steel braces and floodlights. */
    for(int side=-1;side<=1;side+=2) {
        int i=side<0?start+(end-start)/4:end-(end-start)/4;
        Vec top=xyz(c->path+i,0,0);
        Vec foot=base;
        foot.y=s->y-11500;
        for(int j=-1;j<=1;j+=2) {
            Vec a=foot,b=foot;
            a.x+=((side*radius+j*3000)*s->nz)>>12;
            b.x+=((side*radius+j*3000+840)*s->nz)>>12;
            a.z-=((side*radius+j*3000)*s->nx)>>12;
            b.z-=((side*radius+j*3000+840)*s->nx)>>12;
            scene_tri(&v,to_view(&v,a),to_view(&v,b),to_view(&v,top),lit->terrain[3]);
        }
    }
    /* A cropped entry or exit would look like a floating strip. Extend
       the straight approaches out of shot and include the adjoining
       inversion in Orbital's double loop. */
    int first=start,last=end;
    if(c->path[start-19].pitch) {
        first=start-19;
        while(first>0 && c->path[first].pitch) first--;
    }
    if(c->path[end+19].pitch) {
        last=end+19;
        while(last<c->count && c->path[last].pitch) last++;
    }
    Ring b=new_ring(&v,c->path+last);
    Vec step=rotate(&v,(Vec){-s->nz,0,s->nx});
    b.center=plus(b.center,(Vec){step.x*13,step.y*13,step.z*13});
    for(int i=last;i>=first-1;i--) {
        Ring a=new_ring(&v,c->path+imax(first,i));
        if(i<first) a.center=minus(a.center,(Vec){step.x*13,step.y*13,step.z*13});
        scene_face(&v,position(&a,-a.width,0),position(&a,a.width,0),
                   position(&b,b.width,0),position(&b,-b.width,0),lit->tarmac[(i>>1)&1]);
        if(i>=first && i<last && (c->path[i].flags&BOOST)) arrow_pad(&v,&a,&b,c->path[i].pad,780,0,i);
        for(int side=-1;side<=1;side+=2) {
            trim(&v,&a,&b,side,0,-610,0,-120,lit->terrain[3]);
            trim(&v,&a,&b,side,0,-135,0,20,(i&1)?lit->lamp:lit->kerb);
            trim(&v,&a,&b,side,-210,6,0,6,(i&1)?lit->stripe:lit->kerb);
            if(i>=first && i<last && !(i&3)) loop_beacon(&v,&a,side,i);
        }
        b=a;
    }
    Vec o=to_view(&v,car.pos);
    if(o.z>NEAR_PLANE) {
        Pt at=project(&v,o);
        light_pool(at,11,9,lit->lamp,12);
        for(int j=0;j<3;j++) span(at.y-13+j,at.x-3+j,at.x+4-j,WHITE);
    }
    car.incline=pitch;
    show_car(&v,car,look->paint,SHOWROOM);
}

/* Q10 smoothstep. Round once so the camera never backs up by a tick
   when the slope flattens at the end of a shot. */
static int ease_camera(int t) {
    return (t*t*(3072-2*t)+(1<<19))>>20;
}

void race_view(const Race *r,const Look *look) {
    const Course *c=r->course;
    int d=distance(r), x=offset(r);
    const Slice *s=&c->path[d>>10];
    int yaw=tangent(c,d);
    Vec ground_pos=car_position(c,d,x);
    Car car={ground_pos,yaw+r->yaw,r->pitch,r->roll,r->steer*2,r->wheel,r->twist,0};
    car.pos.y=altitude(r);
    int speed=r->speed>>8;
    int angle=yaw+anglediff(tangent(c,d+METERS(11)),yaw)/2+r->yaw/5;
    /* Replay shots depend only on the recorded time. Seeking back to the
       same tick gives the same camera position, even at half speed. */
    enum { TRACK_LEFT=DIRECTOR+1, TRACK_RIGHT, CRANE };
    int camera=look->camera;
    int phase=0;
    if(camera==DIRECTOR) {
        static const int shots[8]={TRACK_LEFT,LOW,CRANE,TRACK_RIGHT,DRIVER,WIDE,TRACK_RIGHT,CHASE};
        int elapsed=r->time%(3*HZ);
        phase=ease_camera(elapsed*1024/(3*HZ));
        camera=shots[r->time/(3*HZ)%8];
        /* A crane or trackside shot must clear the whole portal before
           lifting out of the tunnel, including the camera's setback. */
        if(camera>DIRECTOR) {
            for(int i=imax(0,(d-METERS(16))>>10);i<=d>>10;i++)
                if(c->path[i].flags&TUNNEL) camera=LOW;
        }
    }
    int pitch=loop_pitch(c,d);
    if(look->camera==DIRECTOR && pitch && s->pitch) {
        loop_director(r,look,car,pitch);
        return;
    }
    if(look->camera==DIRECTOR && (pitch || c->path[(d>>10)+4].pitch ||
        c->path[imax(0,(d>>10)-4)].pitch)) camera=CHASE;
    int low=camera==LOW, far=camera==WIDE;
    int driver=camera==DRIVER && !r->trick_length && !r->twist;
    int height=low?METERS(2.6):far?METERS(6.25):METERS(4.20);
    int back=low?METERS(6.7):far?METERS(10.65):METERS(7.95);
    int fov=(low?226:far?215:220)-speed/3-(r->boost>0?8:0);
    if(r->nitro) fov-=6;
    int grade=(surface(c,d+METERS(10),x)-ground_pos.y)*16/10;
    if(pitch || s[1].pitch || s[2].pitch || s[3].pitch) grade=0;
    if(r->airborne) grade=iclamp(r->pitch/2,-260,240);
    grade=iclamp(grade,-980,980);
    int tilt=(low?389:far?1020:792)-grade;
    if(driver) {
        height=look->gt?METERS(1.54):METERS(1.40);
        back=METERS(.46);
        angle=yaw+r->yaw*3/4+anglediff(tangent(c,d+METERS(9)),yaw)/5;
        fov=196-speed/4-(r->boost?9:0);
        tilt=210-grade;
    } else if(camera>DIRECTOR) {
        if(camera==CRANE) {
            height=mix(3390,1664,phase);
            back=mix(3820,2380,phase);
            fov=245;
            angle=yaw+mix(-1536,1536,phase);
        } else {
            int side=camera==TRACK_LEFT?1:-1;
            int travel=side>0?phase:1024-phase;
            height=mix(529,897,travel);
            back=mix(1536,2048,travel);
            fov=mix(227,205,travel);
            int space=imax(0,s->edge+side*x-385);
            int swing=imin(mix(7440,2120,travel),space*10240/back);
            angle=yaw+side*swing;
        }
        tilt=(height-152)*4096/back-288-grade;
    } else if(r->airborne) tilt+=168;
    int shake=r->shake>0?(r->time*3%7-3)*r->shake/16:0;
    Vec cam={car.pos.x-((sinq(angle)*back)>>12),
             car.pos.y+height-((grade*back)>>12),
             car.pos.z-((cosq(angle)*back)>>12)};
    if(pitch) {
        angle=yaw;
        int sn=sinq(pitch),cs=cosq(pitch);
        int setback=(cs*back+sn*height)>>12;
        cam=(Vec){car.pos.x-((sinq(angle)*setback)>>12),
                  car.pos.y+((cs*height-sn*back)>>12),
                  car.pos.z-((cosq(angle)*setback)>>12)};
    } else if(!driver) {
        const Slice *p=c->path+imax(0,(d-back+STEP/2)>>10);
        int off=((cam.x-p->x)*p->nx+(cam.z-p->z)*p->nz)>>12;
        int tunnel=(s->flags|p->flags)&TUNNEL;
        int margin=p->edge-(tunnel?(far?1130:870):320);
        int shift=iclamp(off,-margin,margin)-off;
        cam.x+=(p->nx*shift)>>12;
        cam.z+=(p->nz*shift)>>12;
        cam.y+=(p->bank*shift)>>12;
        angle+=iclamp(-shift*4,-2200,2200);
    }
    View v={cam,angle,sinq(angle),cosq(angle),tilt,fov,W/2,H/2+shake,
            (int)(c-courses),look->quality,r->time+START_TICKS-r->countdown,look->night,look->gt,0,pitch,sinq(pitch),cosq(pitch)};
    int horizon=v.cy-((v.tilt*v.focal)>>12);
    if(pitch) loop_sky(v.theme+v.night*COURSES,v.yaw,horizon,pitch,fov);
    else panorama(v.theme+v.night*COURSES,v.yaw,horizon,v.quality==ULTRA);

    GhostPose ghost;
    int rival=look->ghost && ghost_pose(look->ghost,r->time,&ghost);
    int has_ghost=rival &&
        (ghost.dist>d+420 || (ghost.dist>=d-384 && iabs(ghost.x-x)>800))
        && ghost.dist<d+METERS(90) && ghost.dist<=c->count*STEP;
    world(&v,c,d,has_ghost?&ghost:0,v.quality && !r->airborne?&car:0);
    if(v.quality==ULTRA && !pitch && !(s->flags&TUNNEL)) sunlight(&v,horizon);
    if(s->flags&TUNNEL) v.night=1;
    if(driver) {
        if(v.quality) wind(r,&v);
        int behind=rival && ghost.dist<d-256 && ghost.dist>d-METERS(66);
        cockpit(&v,r,look->paint,behind?&ghost:0);
        return;
    }
    int lift=imax(0,car.pos.y-ground_pos.y);
    if(!(s->flags&GAP)) {
        contact_mask(&v,c,d,x,lift);
        Car shade={ground_pos,car.yaw,mix(s->grade,s[1].grade,d&1023),
                   mix(s->bank,s[1].bank,d&1023),0,0,0,0};
        if(v.quality>0) shadow(&v,shade,lift,1);
        shadow(&v,shade,lift,0);
    }
    if((v.night || r->braking || r->boost) && !r->airborne && !(s->flags&GAP))
        underglow(&v,car,r->braking?0:r->nitro?105:r->boost,r->braking);
    if(v.quality) wind(r,&v);
    trails(r,&v,car);
    int lights=r->braking?BRAKELIGHT:r->boost?BOOSTLIGHT:0;
    if(v.quality==ULTRA && !r->airborne && !(s->flags&GAP)) lights|=REFLECT_CAR;
    show_car(&v,car,look->paint,lights);
    exhaust(r,&v,car);
}

/* Once a run is saved, coast along the run-off while the camera turns.
   This never advances the race clock or edits the recorded trace. */
void finish_view(const Race *r,int paint,int quality,int phase,int night,int gt) {
    const Course *c=r->course;
    int u=iclamp(phase,0,1024);
    int ease=ease_camera(u);
    int coast=u*(2048-u)>>10;
    int d=distance(r)+((r->speed*coast)>>11);
    int x=mix(offset(r),offset(r)/2,ease);
    const Slice *s=c->path+(d>>10);
    int yaw=tangent(c,d);
    Car car={car_position(c,d,x),yaw+mix(r->yaw,0,ease),s->grade,s->bank,
             mix(r->steer*2,0,ease),(r->wheel+(d-distance(r))*90)&65535,0,0};
    int angle=yaw+mix(r->yaw/5,offset(r)>0?8750:-8750,ease);
    int back=mix(2035,1510,ease);
    Vec cam={car.pos.x-((sinq(angle)*back)>>12),
             car.pos.y+mix(1040,556,ease)-((s->grade*back)>>12),
             car.pos.z-((cosq(angle)*back)>>12)};
    View v={cam,angle,sinq(angle),cosq(angle),mix(792,1040,ease)-s->grade,
            mix(220-(r->speed>>8)/3,244,ease),W/2,H/2,(int)(c-courses),quality,r->time+u/8,night,gt,0,0,0,4096};
    panorama(v.theme+v.night*COURSES,v.yaw,v.cy-((v.tilt*v.focal)>>12),quality==ULTRA);
    world(&v,c,d,0,&car);
    contact_mask(&v,c,d,x,0);
    if(quality) shadow(&v,car,0,1);
    shadow(&v,car,0,0);
    if(night) underglow(&v,car,0,0);
    /* The orbit stays in the race mesh's visibility cone. Keep its
       wheel detail throughout the shot without loading the garage mesh. */
    show_car(&v,car,paint,ORBIT|(quality==ULTRA?REFLECT_CAR:0));
}

static void studio(const View *v,int paint) {
    /* Skylights and two inset strips above a curved, illuminated podium. */
    Ink c=car_paint(paint);
    Ink rim=blend(c,WHITE,13);
    int cy=118;
    for(int y=0;y<H;y++) {
        Ink ink=y<74?blend(RGB(0x0c1126),RGB(0x2d4869),y*32/74):
                      blend(RGB(0x263b60),RGB(0x080e20),imin(32,(y-74)*32/134));
        span(y,0,W,ink);
    }
    for(int i=0;i<8;i++) {
        int x=i*55-10;
        slant(x,0,5,73,18,RGB(0x17253e));
        slant(x+2,32,2,41,10,RGB(0x435e84));
    }
    box(0,65,W,12,RGB(0x111c37));
    box(0,67,W,3,blend(c,INK,11));
    box(0,68,W,1,rim);
    for(int side=-1;side<=1;side+=2) {
        for(int k=0;k<3;k++) {
            int x=198+side*(142+k*13);
            slant(x,36,7,23,8*side,RGB(0x47739c));
            slant(x+1,36,4,22,8*side,RGB(0xbeeeff));
            slant(x+1,85,5,42,-17*side,RGB(0x345574));
        }
        for(int k=0;k<3;k++) {
            int x=198+side*(153+k*21);
            line(x,77,x+side*60,H,RGB(0x27395a));
        }
    }
    /* Find the radius at each height once. The layered edge shares
       endpoints with the platform even at the nearly vertical sides. */
    int half[54],w=176;
    for(int y=0;y<=53;y++) {
        while(w>0 && w*w*2809+y*y*30976>30976*2809) w--;
        half[y]=w;
    }
    for(int y=-53;y<=53;y++) {
        int u=half[iabs(y)];
        span(cy+y+10,198-u,198+u,SHADOW);
        span(cy+y+5,198-u,198+u,blend(c,BLACK,8));
        span(cy+y+3,198-u,198+u,rim);
    }
    for(int y=-53;y<=53;y++) {
        w=half[iabs(y)];
        int x=W/2;
        span(cy+y,x-w,x+w,RGB(0x819db7));
        Ink floor=blend(RGB(0x566981),RGB(0x243852),((y+53)*32)/106);
        span(cy+y,x-w+3,x+w-3,floor);
        int u=w*9/10;
        span(cy+y,x-u,x-u+1,RGB(0x5b7795));
        span(cy+y,x+u-1,x+u,RGB(0x5b7795));
    }
    for(int j=0;j<60;j++) {
        int x=cosq(j*65536/60+v->yaw), y=sinq(j*65536/60+v->yaw);
        line(198+((x*166)>>12),cy+((y*50)>>12),198+((x*(j%5?170:174))>>12),
             cy+((y*(j%5?51:52))>>12),j%5?RGB(0x7995ad):WHITE);
    }
}

void preview_view(int track,int paint,int angle,int garage,int night,int gt) {
    const Course *c=courses+track;
    int k=9;
    const Slice *s=c->path+k;
    Car car={xyz(s,0,0),s->yaw,s->grade,s->bank,0,0,0,0};
    int yaw=s->yaw+angle;
    int radius=garage ? METERS(5.82) : METERS(5.75);
    Vec cam={car.pos.x-((sinq(yaw)*radius)>>12),car.pos.y+(garage?611:590),
             car.pos.z-((cosq(yaw)*radius)>>12)};
    View v={cam,yaw,sinq(yaw),cosq(yaw),garage?1160:837,garage?249:243,garage?W/2:286,garage?86:105,track,2,16,night,gt,0,0,0,4096};
    int horizon=v.cy-((v.tilt*v.focal)>>12);
    if(!garage) {
        panorama(track+night*COURSES,yaw,horizon,0);
        world(&v,c,k*STEP,0,&car);
    } else {
        car.grade=car.bank=0;
        studio(&v,paint);
    }
    shadow(&v,car,0,1);
    shadow(&v,car,0,0);
    if(night) underglow(&v,car,0,0);
    show_car(&v,car,paint,SHOWROOM);
}
