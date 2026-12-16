#ifndef CASTRACK_RECORDS_H
#define CASTRACK_RECORDS_H
#include "race.h"

enum { SLOTS=10, SAVE_BYTES=58000 };
typedef struct {
    uint32_t time, id;
    uint16_t date, peak;
    uint8_t resets, hits;
} Result;
typedef struct {
    Result top[SLOTS], last[SLOTS];
    unsigned finishes, splits[STAGES];
    Trace best;
} Board;
typedef struct {
    uint8_t paint, camera, detail, ghost, auto_gas, show_fps, track, night, gt;
} Options;
typedef struct {
    Board boards[COURSES];
    Options options;
    uint32_t serial;
} Book;

void records_new(Book *book);
int records_add(Book *book,int track,const Race *race,uint16_t date);
int records_load(Book *book);
int records_save(Book *book);

/* The calculator implementation switches to the OS for BFile access. */
int read_slot(int slot,void *buf,int limit);
int write_slot(int slot,const void *buf,int len);
#endif
