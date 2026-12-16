#ifndef CASTRACK_RENDER_H
#define CASTRACK_RENDER_H
#include "race.h"
#include "graphics.h"
#define NEAR_PLANE 128

typedef struct {
    Vec pos;
    int yaw,sin,cos,tilt,focal,cx,cy;
    int theme,quality,tick,night,gt;
    const RoadMask *ground;
    int pitch,ps,pc; /* eye frame for vertical loops */
} View;

enum { LIGHT, STANDARD, FULL, ULTRA, QUALITIES };
typedef struct {
    int quality;
    int paint, camera;
    const GhostPath *ghost;
    int night,gt;
} Look;

typedef struct {
    Vec pos;
    int yaw,grade,bank,steer,spin,twist,incline;
} Car;

static inline Vec plus(Vec a,Vec b) { return (Vec){a.x+b.x,a.y+b.y,a.z+b.z}; }
static inline Vec minus(Vec a,Vec b) { return (Vec){a.x-b.x,a.y-b.y,a.z-b.z}; }
static inline Vec xyz(const Slice *s,int x,int y) {
    return (Vec){s->x+((x*s->nx)>>12),road_y(s,x)+y,s->z+((x*s->nz)>>12)};
}
static inline Vec rotate(const View *v,Vec p) {
    int x=(v->cos*p.x-v->sin*p.z)>>12, z=(v->sin*p.x+v->cos*p.z)>>12;
    return (Vec){x,p.y+((z*v->tilt)>>12),z-((p.y*v->tilt)>>12)};
}
/* World points pitch about the camera's right axis. The player car and
   its contact effects already use the road's local tangent frame. */
static inline Vec world_vector(const View *v,Vec p) {
    if(!v->pitch) return rotate(v,p);
    int x=(v->cos*p.x-v->sin*p.z)>>12,z=(v->sin*p.x+v->cos*p.z)>>12;
    int y=(v->pc*p.y-v->ps*z)>>12;
    z=(v->ps*p.y+v->pc*z)>>12;
    return (Vec){x,y+((z*v->tilt)>>12),z-((y*v->tilt)>>12)};
}
static inline Vec to_view(const View *v,Vec p) { return world_vector(v,minus(p,v->pos)); }
static inline Pt project(const View *v,Vec p) {
    /* Full Q8 depth close to the camera. Coarser bins in the distance
       keep the error below one pixel without a division per vertex. */
    unsigned z=(unsigned)p.z;
    unsigned q=z<=4096?reciprocals[z]:z<=32768?reciprocals[(z+4)>>3]>>3:
                reciprocals[(z+32)>>6]>>6;
    int scale=(v->focal*q+255)>>8;
    int x=(int)(((int64_t)p.x*scale+0x200000)>>22);
    int y=(int)(((int64_t)p.y*scale+0x200000)>>22);
    return (Pt){v->cx+x,v->cy-y};
}
static inline Vec along(Vec a,Vec b,int f) {
    return (Vec){mix(a.x,b.x,f),mix(a.y,b.y,f),mix(a.z,b.z,f)};
}
static inline Vec car_position(const Course *course,int d,int x) {
    const Slice *s=course->path+(d>>10);
    return along(xyz(s,x,0),xyz(s+1,x,0),d&1023);
}
enum { SHOWROOM=1, BRAKELIGHT=2, BOOSTLIGHT=4, TRANSLUCENT=8, REFLECT_CAR=16, ORBIT=32, GHOST_MEDAL_SHIFT=6 };
void show_car(const View *v,Car car,int paint,int flags);
Ink car_paint(int paint);
enum { CHASE, LOW, WIDE, DRIVER, CAMERAS, DIRECTOR=CAMERAS };
void cockpit(const View *v,const Race *r,int paint,const GhostPose *behind);
void light_pool(Pt p,int w,int h,Ink col,int power);
void race_view(const Race *r,const Look *look);
void finish_view(const Race *r,int paint,int quality,int phase,int night,int gt);
void preview_view(int track,int paint,int angle,int garage,int night,int gt);
void draw_landmark(const View *v,const Slice *s,const Prop *p,int ahead);
void draw_props(const View *v,const Course *c,const Prop *p,int k);
void draw_gate(const View *v,const Slice *s,int gate);
void draw_sign(const View *v,const Slice *s,int dir);
void scene_face(const View *v,Vec a,Vec b,Vec c,Vec d,Ink col);
void scene_tri(const View *v,Vec a,Vec b,Vec c,Ink col);
#endif
