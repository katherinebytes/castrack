/* Which panels are ever visible from a chase camera? Sample a wider cone
   than the playable views. Do not occlude anything with a steering wheel.
   The rotating garage and the finish camera keep the complete meshes. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { N=192, LIMIT=4096 };
typedef struct { float x,y,z; } Pt;
typedef struct { int a,b,c,d,cull,mobile; } Panel;
static Pt vertex[LIMIT], view[LIMIT];
static Panel panel[LIMIT];
static float depth[N*N];
static unsigned short owner[N*N];
static int visible[LIMIT];

static float edge(Pt a,Pt b,float x,float y) {
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}
static int clip(float x) { return x<0?0:x>=N?N-1:(int)x; }
static void triangle(Pt a,Pt b,Pt c,int id) {
    float area=edge(a,b,c.x,c.y);
    if(fabsf(area)<.001f || (area<0 && panel[id].cull)) return;
    int x0=clip(fminf(a.x,fminf(b.x,c.x))), x1=clip(fmaxf(a.x,fmaxf(b.x,c.x)));
    int y0=clip(fminf(a.y,fminf(b.y,c.y))), y1=clip(fmaxf(a.y,fmaxf(b.y,c.y)));
    for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) {
        float u=edge(a,b,x+.5f,y+.5f)/area;
        float v=edge(b,c,x+.5f,y+.5f)/area;
        if(u<0 || v<0 || u+v>1) continue;
        float z=u*c.z+v*a.z+(1-u-v)*b.z;
        if(z>depth[y*N+x]) {
            depth[y*N+x]=z;
            owner[y*N+x]=id+1;
        }
    }
}
int main(int argc,char **argv) {
    (void)argv;
    int driving=argc>1;
    int n,m;
    if(scanf("%d%d",&n,&m)!=2 || n>=LIMIT || m>=LIMIT) return 1;
    for(int i=0;i<n;i++)
        if(scanf("%f%f%f",&vertex[i].x,&vertex[i].y,&vertex[i].z)!=3) return 1;
    for(int i=0;i<m;i++) {
        Panel *p=panel+i;
        if(scanf("%d%d%d%d%d%d",&p->a,&p->b,&p->c,&p->d,&p->cull,&p->mobile)!=6) return 1;
        if(p->mobile) visible[i]=1;
    }
    /* Use a tighter, more densely sampled cone for the common chase
       angles. The other group also covers the underside during rolls. */
    int wide=driving?24:54,low=driving?2:-54,high=driving?42:54;
    int step=driving?4:6;
    for(int yaw=-wide;yaw<=wide;yaw+=step) for(int pitch=low;pitch<=high;pitch+=step) {
        float a=yaw*.017453293f,b=pitch*.017453293f;
        for(int i=0;i<n;i++) {
            Pt p=vertex[i];
            float x=p.x*cosf(a)-p.z*sinf(a), z=p.z*cosf(a)+p.x*sinf(a);
            float y=(p.y-155)*cosf(b)+z*sinf(b);
            float iz=1/(2020+z*cosf(b)-(p.y-155)*sinf(b));
            view[i]=(Pt){N*.5f+221*x*iz,N*.5f-221*y*iz,iz};
        }
        for(int i=0;i<N*N;i++) { depth[i]=0; owner[i]=0; }
        for(int j=0;j<m;j++) {
            Panel p=panel[j];
            if(p.mobile) continue;
            triangle(view[p.a],view[p.b],view[p.c],j);
            if(p.c!=p.d) triangle(view[p.a],view[p.c],view[p.d],j);
        }
        for(int i=0;i<N*N;i++) if(owner[i]) visible[owner[i]-1]=1;
    }
    for(int j=0;j<m;j++) if(visible[j]) printf("%d\n",j);
    return 0;
}
