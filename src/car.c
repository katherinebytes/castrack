#include "render.h"
#include <string.h>

typedef struct { int16_t x,y,z; } ModelVertex;
typedef struct { uint16_t a,b,c,d; uint8_t mat, cull; } Panel;
typedef struct { uint16_t first,hub,end; int16_t x,y,z; } Wheel;
#include "car.inc"
#include "car_race.inc"
#include "car_chase.inc"
#include "car_ghost.inc"
#include "car_gt.inc"
#include "car_gt_race.inc"
#include "car_gt_chase.inc"
#include "car_gt_ghost.inc"

#define COUNT(z) ((int)(sizeof(z)/sizeof((z)[0])))
typedef struct {
    const ModelVertex *vertices;
    const Panel *panels;
    const Wheel *wheels;
    int nv,np;
} Model;
#define MODEL(v,p,w) {v,p,w,COUNT(v),COUNT(p)}
static const Model vehicles[][4]={
    {MODEL(shell_race,panels_race,tyres_race),MODEL(shell,panels,tyres),
     MODEL(shell_ghost,panels_ghost,NULL),MODEL(shell_chase,panels_chase,tyres_chase)},
    {MODEL(shell_gt_race,panels_gt_race,tyres_gt_race),MODEL(shell_gt,panels_gt,tyres_gt),
     MODEL(shell_gt_ghost,panels_gt_ghost,NULL),MODEL(shell_gt_chase,panels_gt_chase,tyres_gt_chase)}
};
static ModelVertex mesh[COUNT(shell)>COUNT(shell_gt)?COUNT(shell):COUNT(shell_gt)];
static uint16_t depth[W*H];

Ink car_paint(int paint) { return paints[0][paint][5]; }

/* Fixed-point reciprocals avoid software division for the small polygons
   which make up the chase car. Large triangles use the exact slow path. */
enum { RECIP_COUNT=768 };
static int inverse[RECIP_COUNT];
static inline int slope(int x,int y) {
    return y<RECIP_COUNT && iabs(x)<2000 ? (x*inverse[y])>>8 : (x*4096)/y;
}
static inline int depth_slope(int n,int area) {
    if(iabs(area)>=RECIP_COUNT) return n*64/area;
    int m=inverse[iabs(area)];
    return (int)(((int64_t)n*(area<0?-m:m))>>14);
}
static __attribute__((noinline)) void triangle(const ModelVertex *u,const ModelVertex *v,const ModelVertex *w,
                            Ink ink,int ghost,int cull) {
    int area=(v->x-u->x)*(w->y-u->y)-(w->x-u->x)*(v->y-u->y);
    if(!area || (cull && area<0)) return;
    if(u->y>v->y) { const ModelVertex *t=u; u=v;v=t; area=-area; }
    if(u->y>w->y) { const ModelVertex *t=u; u=w;w=t; area=-area; }
    if(v->y>w->y) { const ModelVertex *t=v; v=w;w=t; area=-area; }
    ModelVertex a=*u,b=*v,c=*w;
    if(a.y>=H || c.y<=0 || a.y==c.y) return;
    int x1=b.x-a.x, x2=c.x-a.x;
    int y1=b.y-a.y, y2=c.y-a.y;
    int dzdx=depth_slope((b.z-a.z)*y2-(c.z-a.z)*y1,area);
    int dzdy=depth_slope((c.z-a.z)*x1-(b.z-a.z)*x2,area);
    int big=slope(x2,y2);
    for(int h=0;h<2;h++) {
        ModelVertex p=h?b:a, q=h?c:b;
        int lo=imax(0,p.y), hi=imin(H,q.y);
        if(lo>=hi) continue;
        int small_edge=slope(q.x-p.x,q.y-p.y);
        int x=a.x*4096+big*(lo-a.y)+(big>>1)+2048;
        int ux=p.x*4096+small_edge*(lo-p.y)+(small_edge>>1)+2048;
        for(int y=lo;y<hi;y++,x+=big,ux+=small_edge) {
            int l=imax(0,imin(x,ux)>>12), end=imin(W,imax(x,ux)>>12);
            if(l>=end) continue;
            int z=a.z*64+dzdy*(y-a.y)+dzdx*(l-a.x)+((dzdy+dzdx)>>1);
            uint16_t *restrict row=depth+y*W;
            Ink *restrict out=screen+y*W;
            if(ghost) {
                for(int j=l;j<end;j++,z+=dzdx) {
                    if((z>>6)<row[j]) continue;
                    row[j]=z>>6;
                    if((j+y)&1) out[j]=ink;
                }
            } else for(int j=l;j<end;j++,z+=dzdx) {
                if((z>>6)<row[j]) continue;
                row[j]=z>>6;
                out[j]=ink;
            }
        }
    }
}

/* Turn both front wheels about their own centres. Only rotate the spokes:
   the light on the tyre tread stays fixed as the wheel rolls. */
static void wheel_pose(const Wheel *w,int steer,int spin) {
    if(w->z<0) steer=0;
    if(!steer && (!spin || w->hub==w->end)) return;
    int cs=cosq(steer),sn=sinq(steer);
    int roll=w->z>0?spin*116/104:spin;
    int cr=cosq(roll),sr=sinq(roll);
    for(int i=steer?w->first:w->hub;i<w->end;i++) {
        ModelVertex v=mesh[i];
        int x=v.x-w->x, z=v.z-w->z;
        if(i>=w->hub) {
            int y=v.y-w->y;
            v.y=w->y+((y*cr-z*sr+2048)>>12);
            z=(y*sr+z*cr+2048)>>12;
        }
        v.x=w->x+((x*cs+z*sn+2048)>>12);
        v.z=w->z+((z*cs-x*sn+2048)>>12);
        mesh[i]=v;
    }
}

/* Resolve the outer silhouette in both directions. Only soften a step
   where adjacent scanlines disagree, leaving straight edges and the
   interior details of the paint, lamps and wheels sharp. */
static void soften(int i,int delta,int across) {
    int d=depth[i-across]!=0;
    int e=depth[i+across]!=0;
    int weight=(2-d-e)*5;
    if(weight) screen[i]=blend(screen[i],screen[i+delta],weight);
    int j=i+delta;
    weight=((depth[j-across]!=0)+(depth[j+across]!=0))*5;
    if(weight) screen[j]=blend(screen[j],screen[i],weight);
}
static void silhouette(int l,int r,int top,int bottom) {
    /* The depth buffer is cleared only inside these bounds. */
    for(int y=top+1;y<bottom-1;y++) {
        int i=y*W+l,j=y*W+r-1;
        while(i<j && !depth[i]) i++;
        while(j>i && !depth[j]) j--;
        if(i>=j) continue;
        if(i>y*W+l) soften(i,-1,W);
        if(j<y*W+r-1) soften(j,1,W);
    }
    for(int x=l+1;x<r-1;x++) {
        int i=top*W+x,j=(bottom-1)*W+x;
        while(i<j && !depth[i]) i+=W;
        while(j>i && !depth[j]) j-=W;
        if(i>=j) continue;
        if(i>top*W+x) soften(i,-W,1);
        if(j<(bottom-1)*W+x) soften(j,W,1);
    }
}

/* Fold the visible rear bodywork into the road about the contact line.
   Use this frame's depth mask so holes in the wing stay transparent and
   neither the tyres nor the driver are overwritten on banked bends. */
static void reflect_body(const View *v,Vec o,Vec right,Vec forward,
                         int x0,int x1,int top,int bottom) {
    Pt ends[2];
    for(int i=0;i<2;i++) {
        int x=i?340:-340, z=v->gt?-526:-462;
        Vec p={o.x+((right.x*x+forward.x*z)>>12),o.y+((right.y*x+forward.y*z)>>12),
               o.z+((right.z*x+forward.z*z)>>12)};
        if(p.z<NEAR_PLANE) return;
        ends[i]=project(v,p);
    }
    int width=ends[1].x-ends[0].x;
    if(width<12) return;
    int slope=(ends[1].y-ends[0].y)*1024/width;
    /* The rear contact line ends at the rear corners. Extrapolating
       it across a side view used to leave a spike under the front wheel. */
    int power=v->night?16:7;
    int l=imax(x0,ends[0].x),r=imin(x1,ends[1].x);
    int foot=ends[0].y*1024+slope*(l-ends[0].x);
    for(int x=l;x<r;x++,foot+=slope) {
        int y=(foot+512)>>10;
        int fade=imin(power,imin(x-l,r-1-x)*2);
        int end=imin(imin(H-y,power*2),y-top);
        for(int j=0;j<end;j++) {
            int src=y-1-j;
            if(src>=bottom || !depth[src*W+x]) continue;
            if(y+j<bottom && depth[(y+j)*W+x]) continue;
            if(v->ground) {
                Span row=v->ground->row[y+j];
                if(x<row.lo || x>=row.hi) continue;
            }
            int offset=(y+j)*W+x;
            Ink reflection=screen[src*W+x];
            if(src>top && depth[(src-1)*W+x])
                reflection=blend(reflection,screen[(src-1)*W+x],10);
            screen[offset]=blend(screen[offset],reflection,imin(fade,power-(j>>1)));
        }
    }
}

/* Transform the indexed mesh into camera space once. Only the bounds of the
   car need a depth buffer. Road and scenery use ordered strips. */
void show_car(const View *v,Car car,int paint,int flags) {
    if(!inverse[1]) for(int i=1;i<RECIP_COUNT;i++) inverse[i]=((1<<20)+i/2)/i;
    int high=flags&SHOWROOM, ghost=flags&TRANSLUCENT;
    Ink tint=rival_color(flags>>GHOST_MEDAL_SHIFT);
    /* The normal chase camera never sees the underside or the nose.
       Restore the wider mesh for jumps, drifts and oblique replay shots. */
    int ultra=v->quality==ULTRA && !ghost;
    int chase=!(flags&ORBIT) && !car.twist && iabs(anglediff(v->yaw,car.yaw))<(ultra?1880:3200) &&
              iabs(car.grade)<1150 && iabs(car.bank)<1180;
    const Model *model=&vehicles[v->gt][ghost?2:high?1:chase?3:0];
    const Panel *faces=model->panels;
    int count=model->np;
    const ModelVertex *verts=model->vertices;
    int vertices=model->nv;
    const Ink (*mats)[8]=materials[v->night];
    const Ink *finish=paints[v->night][paint], *stripes=livery[v->night][paint];
    Vec o=to_view(v,car.pos);
    if(o.z<790) return;
    if(!ghost && (car.steer || (car.spin && (high || !chase)))) {
        const Wheel *wheels=model->wheels;
        memcpy(mesh,verts,vertices*sizeof(*mesh));
        for(int i=0;i<4;i++) wheel_pose(wheels+i,car.steer,car.spin);
        verts=mesh;
    }
    int cs=cosq(car.yaw),sn=sinq(car.yaw);
    Vec right=rotate(v,(Vec){cs,car.bank,-sn});
    Vec forward=rotate(v,(Vec){sn,car.grade,cs});
    Vec up=rotate(v,(Vec){(-cs*car.bank-sn*car.grade)>>12,4096,(sn*car.bank-cs*car.grade)>>12});

    if(car.incline) {
        Vec old=forward;
        int cr=cosq(car.incline),sr=sinq(car.incline);
        forward=(Vec){(old.x*cr+up.x*sr)>>12,(old.y*cr+up.y*sr)>>12,(old.z*cr+up.z*sr)>>12};
        up=(Vec){(up.x*cr-old.x*sr)>>12,(up.y*cr-old.y*sr)>>12,(up.z*cr-old.z*sr)>>12};
    }
    if(car.twist) {
        Vec old=up;
        int cr=cosq(car.twist),sr=sinq(car.twist);
        #define ROLL(k) do { \
            up.k=(old.k*cr+right.k*sr)>>12; \
            right.k=(right.k*cr-old.k*sr)>>12; \
            o.k+=((old.k-up.k)*150)>>12; \
        } while(0)
        ROLL(x); ROLL(y); ROLL(z);
        #undef ROLL
    }
    int top=H,bottom=0,left=W,rightedge=0;
    for(int k=0;k<vertices;k++) {
        ModelVertex p=verts[k];
        int x=o.x+((right.x*p.x+up.x*p.y+forward.x*p.z)>>12);
        int y=o.y+((right.y*p.x+up.y*p.y+forward.y*p.z)>>12);
        int z=imax(520,o.z+((right.z*p.x+up.z*p.y+forward.z*p.z)>>12));
        int iz=z<=4096?(int)(reciprocals[z]>>6):(1<<24)/z;
        int factor=(iz*v->focal)>>8;
        int px=v->cx+((x*factor+32768)>>16);
        int py=v->cy-((y*factor+32768)>>16);
        mesh[k]=(ModelVertex){px,py,iz};
        top=imin(py,top); bottom=imax(py,bottom);
        left=imin(px,left); rightedge=imax(px,rightedge);
    }
    left=imax(0,left);
    rightedge=imin(W,rightedge);
    if(left>=rightedge) return;
    for(int y=imax(0,top);y<imin(H,bottom);y++)
        memset(depth+y*W+left,0,(rightedge-left)*sizeof(*depth));
    int glint=0;
    Ink sky=WHITE;
    if(ultra) {
        int sun=skies[v->theme+v->night*COURSES].sun.x*65536/SKY_W;
        glint=(sinq(sun-car.yaw)*440)>>12;
        sky=v->night?(Ink[]){RGB(0x69efff),RGB(0xff9b6b),RGB(0x91f0ff),RGB(0x6cffcc),RGB(0xff8631),RGB(0xcc8cff)}[v->theme]:
                     (Ink[]){RGB(0xc4f8ff),RGB(0xffe9c6),RGB(0xffbada),RGB(0xffedc4),RGB(0xffc273),RGB(0x80ebff)}[v->theme];
    }
    for(int k=0;k<count;k++) {
        const Panel *p=faces+k;
        int color=p->mat>>3, shade=p->mat&7;
        Ink col=!color?finish[shade]:color==15?stripes[shade]:mats[color][shade];
        if(color==12) col=flags&BRAKELIGHT ? RGB(0xfff5b4) : flags&BOOSTLIGHT ? MINT :
            v->night?RGB(0xff2859):RGB(0xff2f23);
        if(ultra && (color==0 || color==9 || color==11 || color==15)) {
            /* Sweep a highlight across clear coat, visor and glass as the
               car turns. The diagonal offset follows the model's panels. */
            ModelVertex a=model->vertices[p->a],b=model->vertices[p->c];
            int stripe=((a.x+b.x)>>1)+((a.z+b.z)>>3);
            int light=imax(0,17-(iabs(stripe-glint)>>3));
            if(color==9 || color==11) light+=5;
            else light=(light*shade)>>3;
            if(light) col=blend(col,sky,light);
        }
        if(ghost) col=color==3?WHITE:blend(col,tint,22);
        const ModelVertex *a=mesh+p->a,*b=mesh+p->b,*c=mesh+p->c;
        triangle(a,b,c,col,ghost,p->cull);
        if(p->d!=p->c) triangle(a,c,mesh+p->d,col,ghost,p->cull);
    }
    if(!ghost && v->quality>=FULL)
        silhouette(left,rightedge,imax(0,top),imin(H,bottom));
    if(flags&REFLECT_CAR)
        reflect_body(v,o,right,forward,left,rightedge,imax(0,top),imin(H,bottom));
    if(ultra && !car.incline && (v->night || (flags&(BRAKELIGHT|BOOSTLIGHT))) && !car.twist) {
        /* Coordinates of the twin GT light clusters and the Formula strip. */
        int z=v->gt?-561:-477,h=v->gt?177:119;
        Ink lamp=flags&BRAKELIGHT?RGB(0xff4022):flags&BOOSTLIGHT?RGB(0x61ffff):RGB(0xff184e);
        int power=flags&BRAKELIGHT?18:10;
        for(int side=-1;side<=1;side+=2) {
            int x=side*(v->gt?172:94);
            Vec bulb={o.x+((right.x*x+forward.x*z+up.x*h)>>12),
                      o.y+((right.y*x+forward.y*z+up.y*h)>>12),
                      o.z+((right.z*x+forward.z*z+up.z*h)>>12)};
            if(bulb.z<NEAR_PLANE) continue;
            Pt p=project(v,bulb);
            int r=iclamp((v->focal*62)/bulb.z,3,13);
            light_pool(p,r*2,r,lamp,power);
            light_pool(p,r*3,2,flags&BRAKELIGHT?WHITE:lamp,power+3);
        }
    }
    if(ghost) {
        int upper=imax(0,top),lower=imin(H,bottom);
        for(int y=upper;y<lower;y++) {
            for(int x=left;x<rightedge;x++) {
                int i=y*W+x;
                if(!depth[i]) continue;
                if(x==left || x==rightedge-1 || y==upper || y==lower-1 ||
                  !depth[i-1] || !depth[i+1] || !depth[i-W] || !depth[i+W])
                    screen[i]=tint;
            }
        }
        int mid=(left+rightedge)/2;
        if(top>10 && top<bottom) {
            tri((Pt){mid-5,top-10},(Pt){mid+5,top-10},(Pt){mid,top-3},INK);
            tri((Pt){mid-3,top-9},(Pt){mid+3,top-9},(Pt){mid,top-5},tint);
        }
    }
}
