#include "graphics.h"
#include <stddef.h>

Ink *screen;
void bind_frame(Ink *frame) { screen=frame; }

/* Fill [left,right). Use aligned word stores in the long interior,
   allowing a halfword at either end. */
typedef uint32_t __attribute__((__may_alias__)) Pair;
static inline void fill(Ink *dst,int length,Ink c) {
    if(length<=0) return;
    if(length<4) {
        dst[0]=c;
        if(length>=2) dst[1]=c;
        if(length==3) dst[2]=c;
        return;
    }
    if((uintptr_t)dst&2) { *dst++=c; length--; }
    uint32_t cc=c|((uint32_t)c<<16);
    Pair *p=(Pair*)dst;
    for(unsigned blocks=(unsigned)length>>4;blocks;blocks--) {
        p[0]=cc; p[1]=cc; p[2]=cc; p[3]=cc;
        p[4]=cc; p[5]=cc; p[6]=cc; p[7]=cc;
        p+=8;
    }
    if(length&8) { p[0]=cc; p[1]=cc; p[2]=cc; p[3]=cc; p+=4; }
    if(length&4) { p[0]=cc; p[1]=cc; p+=2; }
    if(length&2) *p++=cc;
    if(length&1) *(Ink*)p=c;
}

static inline void strip(int y,int x1,int x2,Ink col) {
    int a=imax(0,x1), b=imin(W,x2);
    if(b>a) fill(screen+y*W+a,b-a,col);
}
void span(int y,int x1,int x2,Ink col) {
    if((unsigned)y<H) strip(y,x1,x2,col);
}
void box(int x,int y,int w,int h,Ink c) {
    int a=imax(0,x), b=imin(W,x+w);
    if(b<=a) return;
    for(int row=imax(0,y);row<imin(y+h,H);row++) fill(screen+row*W+a,b-a,c);
}
void veil(int x,int y,int w,int h,Ink c,int alpha) {
    int a=imax(0,x), b=imin(W,x+w);
    for(int row=imax(0,y);row<imin(y+h,H);row++) {
        Ink *p=screen+row*W;
        for(int px=a;px<b;px++) p[px]=blend(p[px],c,alpha);
    }
}

void line(int x,int y,int a,int b,Ink c) {
    int dx=iabs(a-x), dy=-iabs(b-y), sx=x<a?1:-1, sy=y<b?1:-1;
    int e=dx+dy;
    for(;;) {
        point(x,y,c);
        if(x==a && y==b) break;
        int e2=2*e;
        if(e2>=dy) { e+=dy; x+=sx; }
        if(e2<=dx) { e+=dx; y+=sy; }
    }
}
void disc(int x,int y,int r,Ink c) {
    int dx=r;
    for(int j=0;j<=r;j++) {
        while(dx>0 && dx*dx+j*j>r*r) dx--;
        span(y-j,x-dx,x+dx+1,c);
        if(j) span(y+j,x-dx,x+dx+1,c);
    }
}

/* Coverage of a thin projected edge. Walk on the longer axis so a
   shallow line still covers every column. Clip before stepping. */
void smooth_line(Pt a,Pt b,Ink c) {
    if((a.x<0 && b.x<0) || (a.x>W && b.x>W) ||
       (a.y<0 && b.y<0) || (a.y>H && b.y>H)) return;
    int steep=iabs(b.y-a.y)>iabs(b.x-a.x);
    if(steep) { a=(Pt){a.y,a.x}; b=(Pt){b.y,b.x}; }
    if(a.x>b.x) { Pt tmp=a; a=b; b=tmp; }
    int lo=imax(0,a.x),hi=imin(steep?H:W,b.x);
    if(lo>=hi) return;
    int run=b.x-a.x;
    int dy=run<=4096 ? ((b.y-a.y)*(int)(reciprocals[run]>>12))>>6 :
                      (b.y-a.y)*4096/run;
    int y=a.y*4096+(lo-a.x)*dy+(dy>>1)-2048;
    int step=steep?1:W,limit=steep?W:H;
    for(int x=lo;x<hi;x++,y+=dy) {
        int j=y>>12,t=(y>>7)&31;
        if(j< -1 || j>=limit) continue;
        int k=steep?x*W+j:j*W+x;
        if(j>=0 && screen[k]!=c) screen[k]=blend(screen[k],c,32-t);
        if(j+1<limit && screen[k+step]!=c) screen[k+step]=blend(screen[k+step],c,t);
    }
}

/* Walk both boundaries of a convex polygon from its highest point.
   Coordinates are sampled at pixel centres and each bottom/right edge is
   exclusive, so adjacent road panels agree. */
static inline int step_x(Pt a,Pt b) {
    int dy=b.y-a.y,dx=b.x-a.x;
    if(!dy) return 0;
    if((unsigned)dy<=2*H && iabs(dx)<4096)
        return (dx*(int)(reciprocals[dy]>>12))>>6;
    return dx*4096/dy;
}

static inline int first_x(Pt a,int step,int y) {
    return a.x*4096+2048+(step>>1)+(y-a.y)*step;
}

typedef struct { int x,step,until,index; } Edge;
static inline void next_edge(Edge *e,const Pt *p,int n,int y,int dir) {
    int i=e->index,j;
    do {
        j=i;
        i+=dir;
        if(i==n) i=0;
        else if(i<0) i=n-1;
    } while(p[i].y<=y);
    Pt a=p[j],b=p[i];
    int step=step_x(a,b);
    e->index=i;
    e->until=b.y;
    e->step=step;
    e->x=first_x(a,step,y);
}
/* Only the detailed band above and below the horizon has many short
   runs. Cache that band as 32-pixel columns of a circular panorama. */
enum { BAND_TOP=64, BAND_END=208, TILE=32, COLUMNS=14, STRIDE=COLUMNS*TILE };
_Static_assert(SKY_W%STRIDE==0 && STRIDE>=W+TILE-1,"sky ring");
static _Alignas(32) Ink band[BAND_END-BAND_TOP][STRIDE];
static int tags[COLUMNS];

/* A low-pass copy of each sky tile for the rough road surface.
   Repeat the first viewport at the seam to keep the inner loop linear. */
enum { ENV_W=STRIDE/4, ENV_H=(BAND_END-BAND_TOP)/4 };
static Ink environment[ENV_H][ENV_W+W/4];
static int sky_start,filtered[COLUMNS];
static inline Ink average(Ink a,Ink b) {
    return (a&b)+(((a^b)&0xf7de)>>1);
}
static void filter_tile(int col) {
    for(int y=0;y<ENV_H;y++) {
        const Ink *u=band[4*y],*v=band[4*y+2];
        for(int x=col*TILE;x<(col+1)*TILE;x+=4) {
            Ink c=average(average(u[x],u[x+2]),average(v[x+1],v[x+3]));
            environment[y][x/4]=c;
            if(x<W) environment[y][x/4+ENV_W]=c;
        }
    }
}

/* Sample the immutable panorama, never the half-drawn road. A reflection
   cannot pick up a pad, a lane marker or another reflection. Bank shifts
   the reflected elevation twice as fast as the road horizon. */
static void reflected_strip(int y,int l,int r,Ink c,const Reflection *plane) {
    l=imax(0,l); r=imin(W,r);
    if(l>=r) return;
    int delta=y-plane->horizon;
    int slope=plane->bank*2;
    int strength=(plane->night?12:7)-imax(0,delta>>4);
    Ink *dst=screen+W*y;
    if(strength<2) { fill(dst+l,r-l,c); return; }
    /* Keep the sample grid continuous across adjoining polygons.
       Short first and last spans need the same reflection as their
       neighbours, even where a banked join cuts through a sample. */
    int x=l&~3;
    int row=(SKY_ZERO-BAND_TOP-((delta*3)>>2))*4096-slope*(x+2-W/2);
    if(x<l) {
        Ink ink=blend(c,environment[iclamp(row>>14,0,ENV_H-1)][sky_start+(x>>2)],strength);
        fill(dst+l,imin(x+4,r)-l,ink);
        row-=slope*4;
        x+=4;
    }
    const uint32_t mask=0x07e0f81f;
    uint32_t base=((c | ((uint32_t)c<<16))&mask)*(32-strength);
    for(int tx=sky_start+(x>>2);x+4<=r;x+=4,tx++,row-=slope*4) {
        int sy=iclamp(row>>14,0,ENV_H-1);
        uint32_t rgb=environment[sy][tx];
        rgb=(rgb|(rgb<<16))&mask;
        rgb=((base+rgb*strength)>>5)&mask;
        Pair value=rgb|(rgb<<16)|(rgb>>16);
        Pair *out=(Pair *)(dst+x);
        out[0]=value; out[1]=value;
    }
    if(x<r) {
        Ink ink=blend(c,environment[iclamp(row>>14,0,ENV_H-1)][sky_start+(x>>2)],strength);
        fill(dst+x,r-x,ink);
    }
}

/* A short penumbra follows the outline, including the nearly
   horizontal ends. The interior is one continuous shade. */
static void shadow_span(int y,int l,int r,int slope,Ink c,const RoadMask *clip) {
    int lo=0,hi=W;
    if(clip) { lo=clip->row[y].lo; hi=clip->row[y].hi; }
    l=imax(0,l); r=imin(W,r);
    if(l>=r || hi<=l || lo>=r) return;
    int feather=imin(2+imin(5,slope>>12),(r-l)>>1);
    int left=imax(l,lo),right=imin(r,hi);
    Ink *dst=screen+y*W;
    static const int weights[]={32,16,10,8,6,5,4,4};
    int step=weights[feather];
    for(int x=left;x<imin(l+feather,right);x++)
        dst[x]=blend(dst[x],c,(x-l+1)*step);
    strip(y,imax(l+feather,lo),imin(r-feather,hi),c);
    for(int x=imax(r-feather,left);x<right;x++)
        dst[x]=blend(dst[x],c,(r-x)*step);
}

static void polygon(const Pt *p,int n,Ink c,const Reflection *plane,
                    RoadMask *extend,const RoadMask *clip,int shadow) {
    int low=0,ymin=p[0].y,ymax=ymin,xmin=p[0].x,xmax=xmin;
    for(int i=1;i<n;i++) {
        if(p[i].y<ymin) { ymin=p[i].y; low=i; }
        ymax=imax(ymax,p[i].y);
        xmin=imin(xmin,p[i].x); xmax=imax(xmax,p[i].x);
    }
    if(xmax<=0 || xmin>=W || ymax<=0 || ymin>=H || ymin==ymax) return;
    int y=imax(0,ymin), bottom=imin(H,ymax);
    Edge a={0,0,y,low},b=a;
    while(y<bottom) {
        if(a.until<=y) next_edge(&a,p,n,y,1);
        if(b.until<=y) next_edge(&b,p,n,y,-1);
        int stop=imin(bottom,imin(a.until,b.until));
        for(;y<stop;y++,a.x+=a.step,b.x+=b.step) {
            int l=a.x>>12,r=b.x>>12;
            if(l>r) { int t=l; l=r; r=t; }
            if(extend) {
                if(l>=r || l>=W || r<=0) continue;
                Span *row=&extend->row[y];
                row->lo=imin(row->lo,imax(0,l));
                row->hi=imax(row->hi,imin(W,r));
            } else if(shadow) {
                shadow_span(y,l,r,imax(iabs(a.step),iabs(b.step)),c,clip);
            } else if(plane) reflected_strip(y,l,r,c,plane);
            else strip(y,l,r,c);
        }
    }
}
void poly(const Pt *p,int n,Ink c) { polygon(p,n,c,NULL,NULL,NULL,0); }
void gloss(const Pt *p,int n,Ink c,const Reflection *plane) {
    polygon(p,n,c,plane,NULL,NULL,0);
}
void mask_extend(RoadMask *mask,const Pt *p,int n) {
    polygon(p,n,0,NULL,mask,NULL,0);
}
void shadow_poly(const Pt *p,int n,Ink c,const RoadMask *mask) {
    polygon(p,n,c,NULL,NULL,mask,1);
}
/* A triangle or quad breaks into at most three trapezoids. Clip in Y
   once per pair of edges and keep the two X accumulators in registers. */
static void scan(int y,int end,int x,int u,int dx,int du,Ink ink) {
    Ink *dst=screen+y*W;
    for(;y<end;y++,x+=dx,u+=du,dst+=W) {
        int l=x>>12,r=u>>12;
        if(l>r) { int t=r; r=l; l=t; }
        if(l<0) l=0;
        if(r>W) r=W;
        if(l<r) fill(dst+l,r-l,ink);
    }
}
static inline void trapezoid(Pt a,int dx,Pt b,int du,int y,int end,Ink c) {
    y=imax(0,y);
    end=imin(H,end);
    if(y<end) scan(y,end,first_x(a,dx,y),first_x(b,du,y),dx,du,c);
}

void tri(Pt a,Pt b,Pt c,Ink color) {
    if((a.x<=0 && b.x<=0 && c.x<=0) || (a.x>=W && b.x>=W && c.x>=W)) return;
    if(a.y>b.y) { Pt t=a; a=b; b=t; }
    if(a.y>c.y) { Pt t=a; a=c; c=t; }
    if(b.y>c.y) { Pt t=b; b=c; c=t; }
    if(c.y<=0 || a.y>=H || a.y==c.y) return;
    int dx=step_x(a,c);
    trapezoid(a,dx,a,step_x(a,b),a.y,b.y,color);
    trapezoid(a,dx,b,step_x(b,c),b.y,c.y,color);
}
static inline void ordered(Pt a,Pt b,Pt c,Pt d,Ink color) {
    if(d.y<b.y) { Pt t=b; b=d; d=t; }
    if(a.y>=H || (c.y<=0 && d.y<=0) || (a.y==c.y && a.y==d.y)) return;
    if(c.y<b.y) {
        const Pt p[]={a,b,c,d};
        poly(p,4,color);
        return;
    }
    int ad=step_x(a,d);
    trapezoid(a,ad,a,step_x(a,b),a.y,b.y,color);
    if(c.y<d.y) {
        trapezoid(a,ad,b,step_x(b,c),b.y,c.y,color);
        trapezoid(a,ad,c,step_x(c,d),c.y,d.y,color);
    } else {
        int bc=step_x(b,c);
        trapezoid(a,ad,b,bc,b.y,d.y,color);
        trapezoid(d,step_x(d,c),b,bc,d.y,c.y,color);
    }
}
void quad(Pt a,Pt b,Pt c,Pt d,Ink color) {
    if((a.x<=0 && b.x<=0 && c.x<=0 && d.x<=0) ||
       (a.x>=W && b.x>=W && c.x>=W && d.x>=W)) return;
    if(a.y<=b.y && a.y<=c.y && a.y<=d.y) ordered(a,b,c,d,color);
    else if(b.y<=c.y && b.y<=d.y) ordered(b,c,d,a,color);
    else if(c.y<=d.y) ordered(c,d,a,b,color);
    else ordered(d,a,b,c,color);
}
void slant(int x,int y,int w,int h,int step,Ink col) {
    if(h<=0) return;
    int dx=step_x((Pt){step,0},(Pt){0,h});
    trapezoid((Pt){x+step,y},dx,(Pt){x+w+step,y},dx,y,y+h,col);
}

static void unpack(const Sky *sky,int row,int x,Ink *dst,int left) {
    const uint16_t *index=sky->lines+11*row;
    const Run *r=sky->run+index[x>>7];
    while(r->end<=x) r++;
    do {
        int b=r->end;
        int n=imin(left,b-x);
        fill(dst,n,r->col);
        dst+=n;
        left-=n;
        x=b;
        r++;
        if(x==SKY_W) { x=0; r=sky->run+index[0]; }
    } while(left);
}

/* SH-4 can stitch two consecutive halfwords with a single extract. */
static inline uint32_t middle_pair(uint32_t a,uint32_t b) {
#if defined(__sh__)
    __asm__("xtrct %1,%0" : "+r"(b) : "r"(a));
    return b;
#elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return (a<<16)|(b>>16);
#else
    return (a>>16)|(b<<16);
#endif
}
static inline void sky_copy(Ink *restrict out,const Ink *restrict in,int n) {
    if((uintptr_t)out&2) { *out++=*in++; n--; }
    Pair *dst=(Pair *)out;
    if(!((uintptr_t)in&2)) {
        const Pair *src=(const Pair *)in;
        while(n>=16) {
            dst[0]=src[0]; dst[1]=src[1]; dst[2]=src[2]; dst[3]=src[3];
            dst[4]=src[4]; dst[5]=src[5]; dst[6]=src[6]; dst[7]=src[7];
            dst+=8; src+=8; n-=16;
        }
        while(n>=2) { *dst++=*src++; n-=2; }
        if(n) *(Ink*)dst=*(const Ink*)src;
    } else {
        /* An odd camera offset still scrolls by exactly one pixel. */
        const Pair *src=(const Pair *)(in-1);
        while(n>16) {
            dst[0]=middle_pair(src[0],src[1]); dst[1]=middle_pair(src[1],src[2]);
            dst[2]=middle_pair(src[2],src[3]); dst[3]=middle_pair(src[3],src[4]);
            dst[4]=middle_pair(src[4],src[5]); dst[5]=middle_pair(src[5],src[6]);
            dst[6]=middle_pair(src[6],src[7]); dst[7]=middle_pair(src[7],src[8]);
            dst+=8; src+=8; n-=16;
        }
        while(n>2) { *dst++=middle_pair(src[0],src[1]); src++; n-=2; }
        const Ink *tail=(const Ink*)src+1;
        if(n) ((Ink*)dst)[0]=tail[0];
        if(n==2) ((Ink*)dst)[1]=tail[1];
    }
}
static void sky_view(int theme,int yaw,int horizon,int reflective,int inverted) {
    const Sky *sky=&skies[theme];
    int x=(((uint32_t)(uint16_t)yaw*SKY_W)>>16)-W/2;
    if(x<0) x+=SKY_W;
    for(int a=x/TILE;a<=(x+W-1)/TILE;a++) {
        int col=a%COLUMNS,src=(a*TILE)%SKY_W;
        int tag=theme*SKY_W+src+1;
        if(tags[col]!=tag) {
            for(int i=0;i<BAND_END-BAND_TOP;i++)
                unpack(sky,BAND_TOP+i,src,band[i]+col*TILE,TILE);
            tags[col]=tag;
        }
        if(reflective && filtered[col]!=tag) {
            filter_tile(col);
            filtered[col]=tag;
        }
    }
    int start=x%STRIDE,chunk=imin(W,STRIDE-start);
    sky_start=start/4;
    for(int j=0;j<H;j++) {
        int row=(inverted?horizon-j:j-horizon)+SKY_ZERO;
        Ink *dst=screen+j*W;
        if(row<0 || row>=SKY_H) {
            int y=row<0?0:SKY_H-1;
            fill(dst,W,sky->run[sky->lines[y*11]].col);
            continue;
        }
        if(row>=BAND_TOP && row<BAND_END) {
            const Ink *base=band[row-BAND_TOP];
            sky_copy(dst,base+start,chunk);
            if(chunk<W) sky_copy(dst+chunk,base,W-chunk);
        } else unpack(sky,row,x,dst,W);
    }
}
void panorama(int theme,int yaw,int horizon,int reflective) {
    sky_view(theme,yaw,horizon,reflective,0);
}
void loop_sky(int theme,int yaw,int horizon,int pitch,int focal) {
    int inverted=cosq(pitch)<0;
    int angle=anglediff(pitch,inverted?32768:0);
    int shift=(angle*focal)>>13;
    sky_view(theme,yaw+(inverted?32768:0),horizon+shift,0,inverted);
    if(inverted) {
        for(int y=0;y<H;y++) {
            Ink *row=screen+y*W;
            for(int i=0;i<W/2;i++) {
                Ink tmp=row[i]; row[i]=row[W-1-i]; row[W-1-i]=tmp;
            }
        }
    }
}


static const Glyph *glyph_for(const Font *font,unsigned ch) {
    return font->glyph+(ch>=32 && ch<96 ? ch-32 : 0);
}
int measure(const Font *font,const char *str) {
    int width=0;
    while(*str) width+=glyph_for(font,(uint8_t)*str++)->adv;
    return width;
}
void print_at(const Font *font,int x,int y,Ink col,const char *str) {
    while(*str) {
        const Glyph *g=glyph_for(font,(uint8_t)*str++);
        const uint8_t *pixels=font->data+g->start;
        int top=y+g->y,left=x+g->x;
        for(int j=0;j<g->h;j++) {
            if((unsigned)(top+j)>=H) continue;
            int pos=j*g->w;
            Ink *dst=screen+(top+j)*W;
            for(int i=0;i<g->w;i++,pos++) {
                unsigned q=pixels[pos>>1];
                int a=(pos&1)?(q&15):(q>>4);
                int xx=left+i;
                if(!a || (unsigned)xx>=W) continue;
                dst[xx]=a==15?col:blend(dst[xx],col,2*a+1);
            }
        }
        x+=g->adv;
    }
}
/* Numeric HUD text sits on a known flat background. Blend each coverage
   level once and visit only the non-zero texels, avoiding slow VRAM reads.
   tabular selects fixed-width digits and left alignment for the timer. */
void panel_number(const Font *f,int x,int y,Ink ink,Ink back,const char *s,int tabular) {
    Ink lut[16];
    for(int a=1;a<15;a++) lut[a]=blend(back,ink,2*a+1);
    lut[15]=ink;
    int digit=glyph_for(f,'0')->adv;
    if(!tabular) x-=measure(f,s);
    while(*s) {
        int ch=*s++;
        const Glyph *g=glyph_for(f,ch);
        int step=tabular && ch>='0' && ch<='9'?digit:g->adv;
        int left=x+g->x+step/2-g->adv/2,top=y+g->y;
        x+=step;
        if(!g->count || left<0 || top<0 || left+g->w>W || top+g->h>H) {
            if(ch!=' ') print_at(f,left-g->x,y,ink,(char[]){ch,0});
            continue;
        }
        Ink *dst=screen+top*W+left;
        const Stamp *p=f->stamp+g->first;
        for(int n=g->count;n>0;n--,p++) dst[p->index]=lut[p->alpha];
    }
}
void centered(const Font *font,int x,int y,Ink col,const char *str) {
    print_at(font,x-measure(font,str)/2,y,col,str);
}
void aligned(const Font *font,int x,int y,Ink col,const char *str) {
    print_at(font,x-measure(font,str),y,col,str);
}
void number(char *s,unsigned n,int digits) {
    char reverse[12];
    int len=0;
    do { reverse[len++]=(char)('0'+n%10); n/=10; } while(n || len<digits);
    for(int j=0;j<len;j++) s[j]=reverse[len-1-j];
    s[len]=0;
}
void duration(char *s,int ticks) {
    if(ticks<0) {
        const char empty[]="--:--.---";
        for(unsigned k=0;k<sizeof(empty);k++) s[k]=empty[k];
        return;
    }
    unsigned ms=((unsigned)ticks*1000+64)>>7;
    number(s,(ms/60000)%100,2);
    s[2]=':';
    number(s+3,(ms/1000)%60,2);
    s[5]='.';
    number(s+6,ms%1000,3);
}
