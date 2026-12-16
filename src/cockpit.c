#include "render.h"

#define P(x,y) ((Pt){(x),(y)})
#define C(hex) RGB(0x##hex)

/* The wheel revolves about the steering column, while the shift lights
   and gear readout stay fixed to the instrument binnacle. */
static void controls(const Race *r,int gt,Ink paint) {
    int theta=r->steer*(gt?5:3);
    int sn=sinq(theta),cs=cosq(theta);
    #define AT(x,y) P(198+(((x)*cs-(y)*sn)>>12),225+(((x)*sn+(y)*cs)>>12))
    Ink carbon=C(0b1020),dark=C(171f32),metal=C(4d6278);
    for(int side=-1;side<=1;side+=2) {
        int x=side*70;
        quad(AT(x,-2),AT(x,-32),AT(side*50,-45),AT(side*11,-2),carbon);
        quad(AT(x,-25),AT(side*37,-25),AT(side*22,-4),AT(x,-4),metal);
        quad(AT(x,-19),AT(side*34,-19),AT(side*25,-6),AT(x,-6),dark);
        Pt led=AT(side*46,-14);
        disc(led.x,led.y,3,side>0?ORANGE:MINT);
        led=AT(side*55,-14);
        disc(led.x,led.y,2,GOLD);
        /* Padded rim and knuckle guards. */
        Ink soft=blend(paint,SHADOW,16);
        quad(AT(side*85,8),AT(side*78,-36),AT(side*62,-37),AT(side*62,8),soft);
        quad(AT(side*85,8),AT(side*78,-36),AT(side*70,-29),AT(side*78,8),paint);
        quad(AT(side*78,-36),AT(side*62,-37),AT(side*61,-30),AT(side*73,-27),paint);
        quad(AT(side*80,-11),AT(side*69,-14),AT(side*70,-10),AT(side*81,-7),WHITE);
    }
    if(gt) {
        for(int i=-7;i<7;i++) {
            int a=i*1480,b=a+1480;
            #define ARC(t,w) AT((sinq(t)*(w))>>12,10-((cosq(t)*(w))>>12))
            quad(ARC(a,81),ARC(b,81),ARC(b,72),ARC(a,72),i==0?paint:carbon);
            quad(ARC(a,82),ARC(b,82),ARC(b,80),ARC(a,80),i==0?WHITE:metal);
            #undef ARC
        }
    } else {
        quad(AT(-71,-43),AT(71,-43),AT(71,-34),AT(-71,-34),carbon);
        quad(AT(-62,-43),AT(62,-43),AT(62,-41),AT(-62,-41),metal);
        quad(AT(-5,-43),AT(5,-43),AT(5,-34),AT(-5,-34),paint);
    }
    #undef AT
    box(151,184,94,40,carbon);
    box(154,187,88,37,C(152d41));
    int k=kmh(r->speed);
    int gear=imin(7,k/47+1);
    int rev=(k-(gear-1)*47)*15/47;
    for(int i=0;i<15;i++) {
        Ink color=i<7?MINT:i<11?GOLD:ORANGE;
        if(r->nitro) color=C(ff83f3);
        box(161+i*5,189,4,3,i<rev || r->boost ? color:C(34435a));
    }
    box(157,196,18,24,r->braking?ORANGE:SHADOW);
    centered(&numerals,166,199,WHITE,(char[]){k?'0'+gear:'N',0});
    char text[12];
    number(text,k,1);
    Ink speed=r->braking?ORANGE:r->nitro?C(ff83f3):r->boost?MINT:WHITE;
    panel_number(&numerals,213,199,speed,C(152d41),text,0);
    print_at(&small,219,197,MUTED,"KM");
    print_at(&small,219,208,MUTED,"/H");
}

/* Tyre surface in driver coordinates. The two front tyres turn around
   their own hubs. Each strip is a facet of a circular tread. */
static void front_wheel(const View *v,int side,int angle,Ink rim) {
    int cs=cosq(angle),sn=sinq(angle);
    int x=side*524;
    int focal=v->focal;
    Pt last[4]={{0,0}};
    for(int i=0;i<=6;i++) {
        int a=-4608+i*3100;
        int z=-((217*sinq(a))>>12),y=508-((217*cosq(a))>>12);
        Pt ring[4];
        for(int j=0;j<4;j++) {
            int u=(int[]){-115,-91,91,115}[j];
            int d=920+((z*cs-u*sn)>>12);
            int dx=x+((z*sn+u*cs)>>12);
            ring[j]=P(v->cx+dx*focal/d,99+(y+(j==0 || j==3?24:0))*focal/d);
        }
        if(i) for(int j=1;j<4;j++) {
            Ink lit=(Ink[]){0,C(455269),C(343c52),C(272e44),C(161d33),C(10162b),C(090e1d)}[i];
            if(j==1 || j==3) lit=i==1?rim:blend(lit,rim,6);
            quad(last[j-1],last[j],ring[j],ring[j-1],lit);
        }
        for(int j=0;j<4;j++) last[j]=ring[j];
    }
}
/* The side mirrors are only 40 pixels wide. Sample eight receding sections
   of the real track behind the car, then project a pursuing ghost into the
   same rearward view. The two mirrors look slightly outwards. */
static void rear_mirror(const View *v,const Race *r,int side,Ink rim,const GhostPose *behind) {
    int cx=v->cx+side*(v->gt?171:158),cy=v->gt?139:143;
    int d=distance(r),night=v->night;
    Ink sky=night?C(314888):C(9ee8ff);
    Ink ground=night?C(19254a):C(4d7284);
    Ink edge=night?MINT:WHITE;
    Ink kerb=night?C(ff4981):ORANGE;
    Ink road=night?C(323b67):C(696c84);
    slant(cx-25,cy-12,47,24,3,SHADOW);
    slant(cx-24,cy-11,45,22,3,rim);
    span(cy-10,cx-20,cx+21,blend(rim,WHITE,15));
    box(cx-21,cy-9,42,18,SHADOW);
    box(cx-20,cy-8,40,16,sky);
    int eye=cx-side*6;
    for(int x=-20;x<20;x+=4) {
        int h=2+((sinq(v->yaw+x*1310+side*8500)+4096)>>11);
        box(cx+x,cy-h,4,h,blend(sky,ground,21));
    }
    box(cx-20,cy,40,8,ground);
    /* Inverse depth makes the nearest road samples several times larger
       than those at the horizon. Use the driver's yaw for both mirrors. */
    Vec origin=car_position(r->course,d,offset(r));
    for(int y=0;y<8;y++) {
        int back=(64*256)/(y+1),along_track=imax(0,d-back);
        const Slice *s=r->course->path+(along_track>>10);
        if(s->flags&GAP) continue;
        Vec delta=minus(car_position(r->course,along_track,0),origin);
        int dx=d<back?-offset(r):(v->cos*delta.x-v->sin*delta.z)>>12;
        int mid=eye+((dx*(y+1))>>9),w=(s->edge*(y+1))>>9;
        int l=imax(cx-20,mid-w),u=imin(cx+20,mid+w);
        if(u<=l) continue;
        span(cy+y,l,u,s->flags&BOOST?C(008c9c):road);
        Ink color=(along_track>>10)&1?kerb:edge;
        if(l==mid-w) span(cy+y,l,imin(l+2,u),color);
        if(u==mid+w) span(cy+y,imax(l,u-2),u,color);
        if((along_track>>11)&1 && mid>=l && mid<u) point(mid,cy+y,edge);
    }
    if(!behind) return;
    int back=imax(6*256,d-behind->dist);
    Vec delta=minus(car_position(r->course,behind->dist,behind->x),origin);
    int dx=(v->cos*delta.x-v->sin*delta.z)>>12;
    int x=eye+32*dx/back,y=cy+imin(8,(64*256-behind->lift*32)/back);
    int w=iclamp(46*256/back,2,6);
    if(iabs(x-cx)+w>20 || y<cy-4) return;
    Ink color=rival_color(behind->medal);
    box(x-w,y-3,w*2,3,SHADOW);
    box(x-w+1,y-4,2*w-2,3,color);
    point(x-w,y-2,WHITE); point(x+w-1,y-2,WHITE);
}

void cockpit(const View *v,const Race *r,int paint,const GhostPose *behind) {
    Ink base=car_paint(paint);
    Ink shadow=blend(base,SHADOW,v->night?23:16);
    Ink lit=blend(base,WHITE,v->night?4:9);
    if(v->night) base=blend(base,INK,6);
    Ink trim=(paint==3 || paint==4)?SHADOW:WHITE;
    int cx=W/2;
    if(v->gt) {
        /* Foreshortened hood, sculpted fenders and windshield pillars. */
        quad(P(24,170),P(372,170),P(421,210),P(-25,210),base);
        for(int side=-1;side<=1;side+=2) {
            #define Q(dx,y) P(cx+side*(dx),(y))
            quad(Q(70,170),Q(146,158),Q(182,165),Q(199,197),base);
            tri(Q(86,171),Q(146,158),Q(180,166),lit);
            quad(Q(42,185),Q(119,169),Q(142,167),Q(89,188),shadow);
            quad(Q(3,170),Q(20,170),Q(31,192),Q(4,192),trim);
            for(int j=0;j<3;j++) {
                int x=67+j*9;
                quad(Q(x,176),Q(x+5,176),Q(x-10,181),Q(x-14,181),INK);
            }
            quad(Q(160,-6),Q(187,-6),Q(222,159),Q(203,166),C(0c1222));
            quad(Q(160,-6),Q(164,-6),Q(206,156),Q(201,148),shadow);
            if(v->quality==ULTRA)
                quad(Q(175,141),Q(198,147),Q(198,155),Q(181,149),SHADOW);
            else {
                quad(Q(174,122),Q(198,114),Q(198,155),Q(182,155),SHADOW);
                quad(Q(179,126),Q(198,119),Q(198,149),Q(185,149),C(537998));
                quad(Q(179,126),Q(198,119),Q(198,131),Q(183,135),v->night?C(45679d):C(8fddef));
            }
            quad(Q(0,190),Q(200,176),Q(200,240),Q(0,240),C(152032));
            quad(Q(0,190),Q(200,176),Q(200,179),Q(0,193),C(687c90));
            #undef Q
        }
    } else {
        for(int side=-1;side<=1;side+=2) {
            #define Q(dx,y) P(cx+side*(dx),(y))
            quad(Q(0,191),Q(112,164),Q(116,171),Q(0,198),C(152035));
            quad(Q(27,210),Q(114,177),Q(114,183),Q(29,217),C(141928));
            front_wheel(v,side,r->steer*2,base);
            quad(Q(30,211),Q(157,144),Q(161,148),Q(49,216),C(15192c));
            if(v->quality!=ULTRA) {
                quad(Q(132,137),Q(178,128),Q(184,151),Q(142,156),base);
                quad(Q(137,139),Q(176,132),Q(180,148),Q(143,152),v->night?C(214074):C(72b8d1));
                /* The direction in the mirrors follows the road behind. */
                int d=distance(r);
                int bend=anglediff(tangent(r->course,imax(0,d-24*256)),tangent(r->course,d));
                int road=iclamp(155+(bend*side>>9)-(offset(r)*side>>8),148,170);
                quad(Q(142,146),Q(road,141),Q(174,147),Q(144,151),C(485576));
                tri(Q(road,141),Q(155,150),Q(159,149),v->night?MINT:WHITE);
            }
            quad(Q(17,159),Q(54,180),Q(130,233),Q(25,237),shadow);
            quad(Q(5,159),Q(16,158),Q(58,189),Q(3,188),base);
            tri(Q(16,158),Q(28,163),Q(62,188),lit);
            quad(Q(0,159),Q(5,159),Q(16,196),Q(0,197),trim);
            quad(Q(0,192),Q(95,182),Q(130,230),Q(0,230),C(11182c));
            quad(Q(55,187),Q(95,182),Q(108,198),Q(94,191),base);
            #undef Q
        }
    }
    if(v->quality==ULTRA) {
        for(int side=-1;side<=1;side+=2) rear_mirror(v,r,side,base,behind);
        int x=(sinq(v->yaw-skies[v->theme].sun.x*65536/SKY_W)*120)>>12;
        Ink glint=r->boost?MINT:v->night?C(76d4fe):C(fff5b8);
        if(v->gt) light_pool(P(cx+x,174),38,3,glint,10);
        else light_pool(P(cx+x/8,171),18,2,glint,12);
    }
    controls(r,v->gt,base);
}
