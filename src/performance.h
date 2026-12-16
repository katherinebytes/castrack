#ifndef CASTRACK_PERFORMANCE_H
#define CASTRACK_PERFORMANCE_H

#include "race.h"

/* Stored in CTIME. Append new modes so older saves keep their settings. */
enum { DETAIL_LIGHT, DETAIL_STANDARD, DETAIL_AUTO, DETAIL_FULL, DETAIL_ULTRA, DETAILS };
enum { SPEED_TEST_TICKS=15*HZ };

typedef struct {
    int mhz,bus,average10,low;
} SpeedResult;

typedef struct {
    int frames,oldest,low;
    uint16_t history[HZ+1];
} Meter;

/* Internal level 2 is the full geometry. Downgrade on a short burst of
   slow frames but require sustained headroom to add distant scenery back. */
typedef struct {
    int level,window,frames,headroom;
} Detail;

void detail_step(Detail *d,int ticks);
void meter_push(Meter *m,int now);
int meter_average10(const Meter *m,int now);
unsigned demonstration(const Race *r);

#endif
