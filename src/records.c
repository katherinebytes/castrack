#include "records.h"
#include "performance.h"
#include <string.h>

static _Alignas(4) uint8_t data[SAVE_BYTES];
static const uint8_t signature[8]={'C','T','R','K','S','A','V',1};

void records_new(Book *book) {
    memset(book,0,sizeof(*book));
    book->options=(Options){.ghost=1,.detail=DETAIL_AUTO};
}

/* Return the 1-based rank, or zero outside the ten fastest. Equal times
   retain their original order and the existing best ghost. */
int records_add(Book *book,int track,const Race *r,uint16_t date) {
    if(track<0 || track>=COURSES || !complete(r) || !r->time || r->course!=courses+track) return 0;
    Board *b=&book->boards[track];
    Result result={(unsigned)r->time,++b->finishes,date,kmh(r->peak),
                   imin(255,r->respawns),imin(255,r->scrapes)};
    for(int i=SLOTS-1;i>0;i--) b->last[i]=b->last[i-1];
    b->last[0]=result;
    int idx=0;
    while(idx<SLOTS && b->top[idx].time && b->top[idx].time<=result.time) idx++;
    if(idx==SLOTS) return 0;
    for(int i=SLOTS-1;i>idx;i--) b->top[i]=b->top[i-1];
    b->top[idx]=result;
    if(idx==0) {
        for(int i=0;i<STAGES;i++) b->splits[i]=r->splits[i];
        b->best=r->trace;
        b->best.skin=1+book->options.paint+PAINTS*book->options.gt;
    }
    return idx+1;
}

/* Fixed endian format shared with the simulator. It contains only the
   samples that were recorded. No CPU setting is ever serialized. */
static uint8_t *put16(uint8_t *p,unsigned x) { *p++=x>>8; *p++=x; return p; }
static uint8_t *put32(uint8_t *p,uint32_t x) { return put16(put16(p,x>>16),x); }
static uint16_t get16(const uint8_t *p) { return (uint16_t)((p[0]<<8)|p[1]); }
static uint32_t get32(const uint8_t *p) { return ((uint32_t)get16(p)<<16) | get16(p+2); }

static uint32_t crc(const uint8_t *p,int n) {
    uint32_t state=~0u;
    for(int i=0;i<n;i++) {
        state^=p[i];
        for(int bit=0;bit<8;bit++) state=(state>>1)^(0xedb88320u & (0u-(state&1)));
    }
    return ~state;
}
enum { HEADER=20, BOARD_HEADER=4+STAGES*4+SLOTS*28+4, EVENTS=4, APPEARANCE=8, EXTENDED=16, STYLES=COURSES };
_Static_assert(HEADER+8+COURSES*(BOARD_HEADER+6*GHOST_CAP)+STYLES<=SAVE_BYTES,"save buffer");
static int encode(const Book *book,unsigned serial) {
    memcpy(data,signature,8);
    put32(data+8,serial);
    uint8_t *p=data+HEADER;
    const Options *o=&book->options;
    *p++=o->paint; *p++=o->camera; *p++=o->detail; *p++=o->ghost;
    *p++=o->auto_gas; *p++=o->show_fps; *p++=o->track; *p++=o->night | (o->gt<<1) | EVENTS | APPEARANCE | EXTENDED;
    for(int i=0;i<COURSES;i++) {
        const Board *b=&book->boards[i];
        p=put32(p,b->finishes);
        for(int j=0;j<STAGES;j++) p=put32(p,b->splits[j]);
        for(int j=0;j<2*SLOTS;j++) {
            const Result *r=j<SLOTS ? &b->top[j] : &b->last[j-SLOTS];
            p=put32(put32(p,r->time),r->id);
            p=put16(put16(p,r->date),r->peak);
            *p++=r->resets; *p++=r->hits;
        }
        const Trace *t=&b->best;
        if(t->n>GHOST_CAP) return 0;
        p=put16(put16(p,t->n),t->step);
        for(int j=0;j<t->n;j++) {
            const Sample *f=&t->frame[j];
            p=put16(p,f->distance);
            *p++=f->offset; *p++=f->air; *p++=f->heading; *p++=f->event;
        }
    }
    for(int i=0;i<STYLES;i++) *p++=i<COURSES?book->boards[i].best.skin:0;
    int len=(int)(p-data);
    put32(data+12,len);
    put32(data+16,0);
    put32(data+16,crc(data,len));
    return len;
}

static int valid(int len) {
    if(len<HEADER+8 || len>SAVE_BYTES || memcmp(data,signature,8) ||
       !get32(data+8) || get32(data+12)!=(uint32_t)len) return 0;
    uint32_t check=get32(data+16);
    put32(data+16,0);
    uint32_t actual=crc(data,len);
    put32(data+16,check);
    if(check!=actual) return 0;
    const uint8_t *p=data+HEADER,*end=data+len;
    int count=p[7]&EXTENDED?COURSES:3;
    if(p[0]>=PAINTS || p[1]>3 || p[2]>=DETAILS || p[3]>1 || p[4]>1 || p[5]>1 || p[6]>=count || p[7]>31) return 0;
    int styles=p[7]&APPEARANCE;
    p+=8;
    for(int i=0;i<count;i++) {
        if(end-p<BOARD_HEADER) return 0;
        unsigned finishes=get32(p);
        p+=4;
        unsigned previous=0;
        for(int j=0;j<STAGES;j++,p+=4) {
            unsigned t=get32(p);
            if(t>MAX_TIME || (finishes?t<=previous:t!=0)) return 0;
            previous=t;
        }
        unsigned fastest=get32(p);
        if(previous!=fastest) return 0;
        previous=0;
        for(int j=0;j<SLOTS*2;j++,p+=14) {
            unsigned t=get32(p),id=get32(p+4);
            if((unsigned)(j%SLOTS)>=finishes) { if(t || id) return 0; continue; }
            if(t<fastest || t>MAX_TIME || !id || id>finishes || get16(p+10)>340) return 0;
            if(j<SLOTS && t<previous) return 0;
            if(j>=SLOTS && id!=finishes-(j-SLOTS)) return 0;
            previous=t;
        }
        unsigned frames=get16(p),step=get16(p+2);
        p+=4;
        if(frames>GHOST_CAP || (unsigned)(end-p)<frames*6) return 0;
        if(finishes && (!frames || step<16 || step>512 || (step&(step-1)))) return 0;
        /* Early files have only regular samples. New runs always include
           the finish, even when it falls between two regular samples. */
        if(finishes && frames!=fastest/step+1 && frames!=(fastest+step-1)/step+1) return 0;
        if(!finishes && (frames || step)) return 0;
        for(unsigned j=0;j<frames;j++,p+=6)
            if(get16(p)>courses[i].count*(STEP/sample_unit(&courses[i]))+16) return 0;
    }
    if(styles) {
        if(end-p!=(count==3?4:STYLES)) return 0;
        for(int i=0;i<count;i++) if(p[i]>2*PAINTS) return 0;
        p+=count==3?4:STYLES;
    }
    return p==end;
}

static void decode(Book *book) {
    records_new(book);
    book->serial=get32(data+8);
    const uint8_t *p=data+HEADER;
    /* Original traces stored just the recovery count in the event byte. */
    int count=p[7]&EXTENDED?COURSES:3;
    int event_mask=p[7]&EVENTS ? 255 : 7;
    int styles=p[7]&APPEARANCE,heading_mask=styles?255:63;
    book->options=(Options){p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7]&1,(p[7]>>1)&1};
    p+=8;
    for(int i=0;i<count;i++) {
        Board *b=&book->boards[i];
        b->finishes=get32(p);p+=4;
        for(int j=0;j<STAGES;j++,p+=4) b->splits[j]=get32(p);
        for(int j=0;j<SLOTS*2;j++,p+=14) {
            Result *r=j<SLOTS ? &b->top[j] : &b->last[j-SLOTS];
            *r=(Result){get32(p),get32(p+4),get16(p+8),get16(p+10),p[12],p[13]};
        }
        Trace *t=&b->best;
        t->unit=sample_unit(&courses[i]);
        t->n=get16(p); t->step=get16(p+2);
        t->duration=b->top[0].time;
        p+=4;
        for(int j=0;j<t->n;j++,p+=6)
            t->frame[j]=(Sample){get16(p),p[2],p[3],p[4]&heading_mask,p[5]&event_mask};
    }
    for(int i=0;i<count;i++) book->boards[i].best.skin=styles?p[i]:0;
}

int records_load(Book *book) {
    records_new(book);
    int damaged=0;
    for(int i=0;i<2;i++) {
        int len=read_slot(i,data,sizeof(data));
        if(len==-1) continue;
        if(!valid(len) || (get32(data+8)&1)!=(unsigned)i) { damaged++; continue; }
        if(!book->serial || (int32_t)(get32(data+8)-book->serial)>0) decode(book);
    }
    return damaged;
}

int records_save(Book *book) {
    /* Alternate files. A short write, full storage or an interrupted save
       leaves the previous complete run intact. Verify before advancing. */
    unsigned next=book->serial+1;
    if(!next) next=2;
    int n=encode(book,next);
    if(!n || !valid(n)) return 0;
    uint32_t expected=get32(data+16);
    int slot=next&1;
    if(!write_slot(slot,data,n)) return 0;
    memset(data,0,n);
    if(read_slot(slot,data,sizeof(data))!=n || !valid(n) || get32(data+16)!=expected) return 0;
    book->serial=next;
    return 1;
}
