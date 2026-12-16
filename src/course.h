#ifndef CASTRACK_COURSE_H
#define CASTRACK_COURSE_H
#include <stdint.h>

/* Road samples are 4 m apart. Positions are Q8 metres, axes and slopes Q12.
   One turn is 65536 heading units, increasing clockwise from north (+Z). */
enum { COURSES = 6, CHECKS = 3, STAGES = CHECKS + 1, STEP_M = 4,
       STEP = STEP_M * 256, TAIL = 24, MAX_SAMPLES = 1536 };
enum { GAP=1, RAMP=2, BOOST=4, GATE=8, OPEN=16, BRIDGE=32, CHEVRON=64, TUNNEL=128 };
enum { TREE=1, CLIFF, TOWER, FLAG, BALLOON, BOAT, TURBINE, ARCH, STAND, ROCK,
       CACTUS, LAMP, PINE, PYLON, STAY,
       TORII, BLOSSOM, PAGODA, FALLS, GANTRY, STACK, SMELTER, LAVA, HALO, ARRAY, CRYSTAL, ORBITER, CRANES, VENT, SHUTTLE };

typedef struct {
    int32_t x,z;
    int16_t y, nx,nz, bank, grade, yaw;   /* nx,nz = right vector */
    uint16_t edge;
    int8_t pad;                         /* centre of the boost lane in metres */
    uint8_t flags;
    uint16_t pitch; /* vertical loop tangent, one turn = 65536 */
} Slice;

typedef struct { uint16_t slice; int8_t x, y; uint8_t kind, size, seed, side; } Prop;
typedef struct { int16_t u,v; } MapPoint;
typedef struct {
    const char *name, *place, *level;
    const Slice *path;
    const Prop *props;
    const MapPoint *map;
    uint16_t count, gates[STAGES], medals[3], prop_count, map_count;
} Course;
extern const Course courses[COURSES];

static inline int sample_unit(const Course *c) {
    return c->count>=1024 ? 32 : 16;
}
static inline int imin(int a,int b) { return a < b ? a : b; }
static inline int imax(int a,int b) { return a > b ? a : b; }
static inline int iclamp(int a,int lo,int hi) { return a < lo ? lo : a > hi ? hi : a; }
static inline int iabs(int a) { return a < 0 ? -a : a; }
static inline int mix(int a,int b,int t) { return a + (((b - a) * t) >> 10); }
static inline int anglediff(int a,int b) { return (int16_t)(a-b); }
static inline int road_y(const Slice *s,int x) { return s->y + ((s->bank * x) >> 12); }
static inline int surface(const Course *course,int dist,int x) {
    const Slice *s = course->path + (dist >> 10);
    return mix(road_y(s,x),road_y(s+1,x),dist & 1023);
}
static inline int loop_pitch(const Course *c,int dist) {
    const Slice *s=c->path+(dist>>10);
    return (uint16_t)(s->pitch+mix(0,anglediff(s[1].pitch,s->pitch),dist&1023));
}
static inline int tangent(const Course *course,int dist) {
    const Slice *s = course->path + (dist >> 10);
    return (int16_t)(s->yaw + mix(0,anglediff(s[1].yaw,s->yaw),dist & 1023));
}
#endif
