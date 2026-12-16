#include "race.h"
#include <string.h>

int medal(const Course *c,int t) {
    for(int i=0;i<3;i++) if(t>0 && t<=c->medals[i]) return i+1;
    return 0;
}

static void record(Race *r) {
    Trace *tr=&r->trace;
    if(complete(r)) tr->duration=r->time;
    else if(r->time & (tr->step-1)) return;
    if(tr->n==GHOST_CAP) {
        /* Preserve long runs by halving the sampling frequency as needed. */
        tr->n/=2;
        tr->step*=2;
        for(unsigned i=0;i<tr->n;i++) tr->frame[i]=tr->frame[2*i];
    }
    int lift=altitude(r)-surface(r->course,distance(r),offset(r));
    int action=r->braking?BRAKING:r->drifting?SLIDING:r->nitro?BOOSTING:COASTING;
    tr->frame[tr->n++]=(Sample){
        (distance(r)+tr->unit/2)/tr->unit, iclamp(offset(r)>>5,-127,127),
        iclamp(lift>>4,0,255), ((r->yaw>>8)&63)|(action<<6),
        (r->respawns&7)|(r->boost?8:0)|(((r->twist+2048)>>8)&240)
    };
}

int ghost_pose(const GhostPath *tr,int ticks,GhostPose *pose) {
    if(!tr->n || !tr->step || ticks<0 || (tr->duration && ticks>=tr->duration)) return 0;
    int index=(int)((unsigned)ticks/(unsigned)tr->step);
    if(index+1>=tr->n) return 0;
    const Sample *a=&tr->frame[index], *b=a+1;
    if((a->event^b->event)&7) return 0;
    int span=tr->step;
    if(index+2==tr->n && tr->duration)
        span=imin(span,tr->duration-(int)index*tr->step);
    if(span<=0) return 0;
    int t=((ticks & (tr->step-1))*1024)/span;
    pose->dist=mix(a->distance*tr->unit,b->distance*tr->unit,t);
    pose->x=mix(a->offset*32,b->offset*32,t);
    pose->lift=mix(a->air*16,b->air*16,t);
    int yaw0=(a->heading&31)-(a->heading&32),yaw1=(b->heading&31)-(b->heading&32);
    pose->yaw=mix(yaw0*256,yaw1*256,t);
    int roll0=(a->event&240)<<8,roll1=(b->event&240)<<8;
    pose->twist=(roll0+mix(0,anglediff(roll1,roll0),t))&65535;
    pose->boost=(t<512?a:b)->event&8;
    pose->action=(t<512?a:b)->heading>>6;
    pose->skin=tr->skin;
    pose->medal=tr->medal;
    return 1;
}

void race_init(Race *r,const Course *c) {
    memset(r,0,sizeof(*r));
    r->course=c;
    r->height=c->path->y*128;
    r->last_pad=-64;
    r->cells=1;
    r->countdown=START_TICKS;
    r->trace.step=16;
    r->trace.unit=sample_unit(c);
    record(r);
}

static void effect(Race *r,int kind,int ticks) {
    r->effect=kind;
    r->effect_time=ticks;
}

void race_recover(Race *r) {
    if(r->countdown || complete(r) || r->stun) return;
    int point=r->gate ? r->course->gates[r->gate-1] : 0;
    const Slice *s=&r->course->path[point];
    r->progress=point*STEP*128;
    r->height=s->y*128;
    r->speed=point ? 46*256 : 0;
    r->lateral=r->steer=r->side=r->yaw=r->vz=0;
    r->roll=s->bank;
    r->pitch=s->grade;
    r->airborne=r->boost=r->hit=r->drift_charge=r->drifting=r->sparks=0;
    r->nitro=r->twist=r->trick_time=r->trick_length=r->reward=0;
    r->last_pad=point-64;
    r->apex=0;
    r->stun=80;
    r->respawns++;
    effect(r,REJOIN,120);
}

static int approach(int value,int target,int amount) {
    return value + iclamp(target-value,-amount,amount);
}

/* Predict the touchdown against the actual ramp and landing profile. The
   trick is purely a rotation about the car's long axis, so the suspension
   and the jump still run on the standard ballistic trajectory. */
static int flight_left(const Race *r) {
    int pos=r->progress, height=r->height, velocity=r->vz;
    for(int t=1;t<=94;t++) {
        pos+=r->speed;
        velocity-=66;
        height+=velocity;
        int d=pos>>7;
        if(d>=r->course->count*STEP) return t;
        if(!(r->course->path[d>>10].flags&GAP) &&
           height<=surface(r->course,d,offset(r))*128) return t;
    }
    return 95;
}
static void stunt(Race *r,unsigned input) {
    if(!r->trick_length && (input&DRIFT) && r->vz>0) {
        int available=flight_left(r)-6;
        if(available>=45) {
            r->trick_dir=input&LEFT?-1:1;
            r->trick_length=imin(84,available);
        }
    }
    if(!r->trick_length || r->trick_time>=r->trick_length) return;
    int u=(++r->trick_time*1024)/r->trick_length;
    /* Cubic ease at takeoff and recovery. */
    int angle=(u*u*(3072-2*u))>>14;
    r->twist=(r->trick_dir*angle)&65535;
}

/* All timers, accelerations and ghost samples advance at the same 128 Hz
   rate as the RTC. Rendering can skip frames without changing the run. */
void race_step(Race *r,unsigned input) {
    if(r->countdown>0) { r->countdown--; return; }
    if(complete(r) || r->time>=MAX_TIME) return;
    r->time++;
    if(r->effect_time && !--r->effect_time) r->effect=NORMAL;
    if(r->boost) r->boost--;
    if(r->nitro) r->nitro--;
    if(r->reward) r->reward--;
    if(r->apex) r->apex--;
    if(r->shake) r->shake--;
    if(r->hit) r->hit--;
    if(r->sparks) r->sparks--;
    if(r->stun) { r->stun--; record(r); return; }

    int d=distance(r), k=d>>10, f=d&1023;
    const Slice *s=&r->course->path[k];
    int x=offset(r), width=mix(s->edge,s[1].edge,f)-250;
    int gas=!!(input&GAS), brake=!!(input&BRAKE);
    int turn=!!(input&RIGHT)-!!(input&LEFT);
    int speed=r->speed>>8;
    int grade=mix(s->grade,s[1].grade,f);
    int bank=mix(s->bank,s[1].bank,f);
    if((input&NITRO) && !r->nitro_latch && r->cells && !brake && !r->airborne && !r->nitro) {
        r->cells--;
        r->boost=r->nitro=104;
        r->speed=imin(92*256,r->speed+26*256);
        speed=r->speed>>8;
    }
    r->nitro_latch=!!(input&NITRO);
    int was_drifting=r->drifting;
    r->braking=brake;
    r->drifting=(input&DRIFT) && speed>17 && !r->airborne && (turn || iabs(r->steer)>620);

    /* Steering builds progressively. A short tap adjusts the racing line.
       The handbrake trades forward speed for tighter rotation. */
    r->steer=approach(r->steer,turn*1024,turn ? 68 : 112);
    if(!r->airborne) {
        int drag=(17*speed*speed)>>11;
        int throttle=brake ? -42 : gas ? 30 : -4;
        if(r->boost && gas && !brake) throttle=47;
        int accel=(throttle-drag)*2 - ((grade*40)>>12);
        if(r->drifting) accel-=12;
        if(iabs(x)>width-156 && speed>=16) accel-=32;
        r->speed=iclamp(r->speed+accel,0,92*256);

        if((s->flags&BOOST) && k-r->last_pad>5 && iabs(x-s->pad*256)<780) {
            r->last_pad=k;
            r->boost=104;
            r->speed=imin(92*256,imax(69*256,r->speed+19*256));
            effect(r,PAD,72);
        }
        /* Climb against gravity and accelerate down the far side.
           Magnetic rails retain contact at low speeds. A deliberate
           line through the illuminated crown earns an extra cell. */
        if(s->pitch || s[1].pitch) {
            int slope=(s[1].y-s->y)*4;
            r->speed=iclamp(r->speed-((slope*28)>>12),0,92*256);
            if(r->last_pad==k && s->pitch>=24576 && s->pitch<=40960 && !r->apex) {
                r->apex=110;
                r->cells=imin(3,r->cells+1);
            }
        }
        if(r->drifting) {
            r->drift_charge=imin(160,r->drift_charge+1);
        } else {
            if(was_drifting && r->drift_charge>=50 && gas && !brake) {
                r->speed=imin(92*256,r->speed+7*256);
                r->boost=imax(r->boost,48);
            }
            r->drift_charge=0;
        }
    }
    r->peak=imax(r->peak,r->speed);

    /* The car's lateral velocity is relative to the moving road frame.
       The curvature term is v squared over radius. Banking and tyre grip
       help at low speed. Fast, tight corners need countersteer or braking. */
    speed=r->speed>>8;
    int curve=anglediff(s[1].yaw,s->yaw);
    int outward=(curve*speed*speed)/20861;
    int grip=imin(140,4*speed);
    int steer_acc=(r->steer * (r->drifting ? grip+60 : grip)) >> 10;
    if(r->airborne) {
        r->side+=steer_acc/8-outward;
    } else {
        int force=steer_acc - (outward*9)/10 - ((bank*24)>>12);
        r->side+=force-(r->side*(r->drifting ? 3 : turn ? 4 : 5))/128;
    }
    int side_limit=imin(r->speed*3/4,28*256);
    r->side=iclamp(r->side,-side_limit,side_limit);
    r->lateral+=r->side;

    int yaw_target=r->side/2 + ((r->steer*(r->drifting ? 29 : 8))>>3);
    r->yaw=approach(r->yaw,iclamp(yaw_target,-6553,6553),166);
    /* Resolve forward velocity in road coordinates. Cutting toward the
       inside shortens the path through a bend. */
    int progress=r->speed-imin(r->speed/2,iabs(r->side)>>2);
    progress+=iclamp(((x*curve)>>8)*speed/165,-progress/5,progress/5);
    r->progress+=progress;
    r->wheel=(r->wheel+((progress*179)>>8))&65535;
    d=distance(r);
    x=offset(r);
    const Slice *p=r->course->path+(d>>10);
    f=d&1023;
    width=mix(p->edge,p[1].edge,f)-250;
    if(iabs(x)>width) {
        if(p->flags&OPEN || r->airborne) { race_recover(r); record(r); return; }
        int side=x>0 ? 1 : -1;
        r->lateral=side*width*128;
        x=offset(r);
        if(!r->hit && iabs(r->side)>135) {
            r->speed=r->speed*2/3;
            r->hit=51;
            r->scrapes++;
            r->shake=26;
            r->sparks=38;
            r->nitro=r->boost=r->drift_charge=0;
            effect(r,HIT,50);
            r->side=-side*imax(390,iabs(r->side)/3);
        } else {
            r->side=0;
            /* Keep enough drive to get off a banked wall under throttle. */
            if(!gas || brake || speed>=16) r->speed=imax(0,r->speed-40);
        }
    }

    int floor=surface(r->course,d,x)*128;
    int on_gap=p->flags&GAP;
    if(!r->airborne && (s->flags&RAMP) && !(p->flags&RAMP)) {
        r->airborne=1;
        r->vz=imax(0,(r->speed * s->grade)>>12);
        r->pitch=s->grade;
        effect(r,LAUNCH,96);
    }
    if(r->airborne) {
        stunt(r,input);
        r->vz-=66;
        r->height+=r->vz;
        r->pitch=approach(r->pitch,iclamp(r->vz/6,-1000,1000),16);
        if(!on_gap && r->height<=floor) {
            if(floor-r->height>2*32768 || ((s->flags&GAP) && r->vz>0)) {
                race_recover(r); record(r); return;
            }
            if(r->trick_length && r->trick_time>=r->trick_length) {
                r->rolls++;
                r->cells=imin(3,r->cells+1);
                r->reward=104;
            }
            r->twist=r->trick_time=r->trick_length=0;
            r->airborne=r->vz=0;
            r->shake=16;
            effect(r,LAND,48);
        } else if(r->height < floor-10*32768) {
            race_recover(r); record(r); return;
        }
    }
    if(!r->airborne) {
        if(on_gap) { race_recover(r); record(r); return; }
        r->height=floor;
        r->pitch=approach(r->pitch,grade,40);
        r->roll=approach(r->roll,bank+(r->steer>>3),36);
    }
    if(d>=r->course->gates[r->gate]*STEP) {
        r->splits[r->gate++]=r->time;
        if(!complete(r)) r->cells=imin(3,r->cells+1);
        effect(r, complete(r) ? FINISH : SPLIT,168);
    }
    record(r);
}
