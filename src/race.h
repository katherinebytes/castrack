#ifndef CASTRACK_RACE_H
#define CASTRACK_RACE_H
#include "course.h"

enum { HZ=128, START_TICKS=3*HZ, GHOST_CAP=1536, MAX_TIME=60*60*HZ-1, PAINTS=6 };
enum { LEFT=1, RIGHT=2, GAS=4, BRAKE=8, DRIFT=16, NITRO=32 };
enum { NORMAL, HIT, LAUNCH, LAND, PAD, REJOIN, SPLIT, FINISH };
enum { COASTING, BRAKING, SLIDING, BOOSTING };

typedef struct {
    uint16_t distance;           /* course sample units, 1/16 or 1/8 m */
    int8_t offset;               /* 1/8 m */
    uint8_t air;                 /* 1/16 m */
    uint8_t heading;            /* signed 6-bit yaw in 1/256 turns + driving effect */
    uint8_t event;              /* reset serial, boost and stunt angle */
} Sample;

typedef struct {
    uint16_t n, step;
    Sample frame[GHOST_CAP];
    int duration;   /* The last sample can be a fraction of one step. */
    int unit;
    int skin;       /* 1..6 Formula, 7..12 GT. Older replays use the garage. */
} Trace;

/* Personal replays live in writable storage. The medal runs point
   directly at their samples in ROM and need no full-size RAM buffers. */
typedef struct {
    const Sample *frame;
    int n, step, duration, skin, medal, unit;
} GhostPath;

typedef struct {
    GhostPath path;
    unsigned splits[STAGES];
} Rival;

extern const Rival rivals[COURSES][3];
static inline GhostPath saved_path(const Trace *t) {
    return (GhostPath){t->frame,t->n,t->step,t->duration,t->skin,0,t->unit};
}

typedef struct {
    const Course *course;
    int progress, lateral, height; /* Q15 metres */
    int speed, side, vz;           /* Q8 metres per second */
    int steer, pitch, roll, yaw;
    int time, peak, gate, splits[STAGES], countdown;
    int boost, stun, hit, drifting, airborne, respawns, scrapes, last_pad;
    int effect, effect_time, wheel, shake, braking;
    int drift_charge, sparks;
    int cells,nitro_latch,nitro,apex;
    int twist,trick_time,trick_length,trick_dir,rolls,reward;
    Trace trace;
} Race;

typedef struct { int dist, x, lift, yaw, twist, boost, action, skin, medal; } GhostPose;

static inline int distance(const Race *r) { return r->progress >> 7; }
static inline int offset(const Race *r) { return r->lateral >> 7; }
static inline int altitude(const Race *r) { return r->height >> 7; }
static inline int kmh(int speed) { return (speed * 36 + 1280) / 2560; }
static inline int complete(const Race *r) { return r->gate==STAGES; }

void race_init(Race *r,const Course *course);
void race_step(Race *r,unsigned input);
void race_recover(Race *r);
int ghost_pose(const GhostPath *tr,int ticks,GhostPose *pose);
int medal(const Course *course,int time);

static inline unsigned elapsed(unsigned now,unsigned before) {
    return now-before + (now<before ? 24u*60*60*HZ : 0u);
}

#endif
