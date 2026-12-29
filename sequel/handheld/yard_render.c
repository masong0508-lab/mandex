/* Native handheld perspective renderer. Geometry and simulation identities
   are shared with Dreamcast; there is no browser runtime or copied engine.
   DS uses its geometry engine for clipping, projection and depth. The CPU
   backend uses clipped reciprocal-depth triangles for 3DS and host tests. */
#include "yard_render.h"
#include "yard_ui.h"
#include "yard_hands.h"
#include "../dreamcast/yard_construction.h"
#include <math.h>
#include <string.h>
#include <limits.h>
#if defined(GH_HANDHELD_DS) && defined(ARM9)
#define GH_DS_GPU 1
#include "../ds/yard_gpu.h"
#endif

enum { TILE=32,TEXELS=TILE*TILE,NORMAL_TEXELS=1024+256+64+16,MATERIALS=7 };
#ifdef GH_HANDHELD_DS
enum { MAX_PIXELS=128*96 };
#else
enum { MAX_PIXELS=256*192 };
#endif
typedef struct { int8_t u,v,n;uint8_t tone; } Normal;
static Normal normals[MATERIALS][NORMAL_TEXELS];
#ifndef GH_DS_GPU
static uint16_t depth[MAX_PIXELS],small_image[128*96];
#endif
#ifndef GH_DS_GPU
typedef struct { float x,y,z,u,v; } Vertex;
typedef struct { float x,y,q,uq,vq; } Projected;
#endif
typedef struct {
    uint16_t *pixels;
    int w,h,low,bump,limit,material_level,compact,has_moving_shells;
    float lens,hx,hy,sy,cy,sp,cp;
    Vec eye;
    Vec view[3];
#ifdef GH_DS_GPU
    int eye_fixed[3],view_fixed[3][3],origin_fixed[3],eye_relative[3];
    int object_cache,object_slot,stable_packets;
#endif
    GhYardRenderStats stats;
} Render;
static Render render;
static int material_ready;
static uint32_t render_clock(void){
#if defined(GH_HANDHELD_DS) && defined(ARM9)
    volatile uint16_t *timer=(volatile uint16_t *)0x04000100;uint16_t hi,lo;
    do{hi=timer[2];lo=timer[0];}while(hi!=timer[2]);
    return ((uint32_t)hi<<16)|lo;
#else
    return 0;
#endif
}
static float clampf(float x,float a,float b){return x<a?a:x>b?b:x;}
static int clampi(int x,int a,int b){return x<a?a:x>b?b:x;}
static Vec addv(Vec a,Vec b){return (Vec){a.x+b.x,a.y+b.y,a.z+b.z};}
static inline Vec subv(Vec a,Vec b){return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static inline Vec mulv(Vec a,float k){return (Vec){a.x*k,a.y*k,a.z*k};}
static inline float dotv(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
#ifndef GH_DS_GPU
static Vec camera(Vec p){
    p=subv(p,render.eye);
    float z=render.sy*p.x+render.cy*p.z;
    return (Vec){render.cy*p.x-render.sy*p.z,render.cp*p.y-render.sp*z,
        render.sp*p.y+render.cp*z};
}
#endif
static Vec local_rotate(Vec p,float sr,float cr,float st,float ct){
    float x=p.x*cr-p.y*sr,y=p.x*sr+p.y*cr;
    return (Vec){x,y*ct-p.z*st,p.z*ct+y*st};
}
static void view_basis(void){
    render.view[0]=(Vec){render.cy,-render.sp*render.sy,render.cp*render.sy};
    render.view[1]=(Vec){0,render.cp,render.sp};
    render.view[2]=(Vec){-render.sy,-render.sp*render.cy,render.cp*render.cy};
}
#ifndef GH_DS_GPU
static Vec view_direction(Vec p){
    return addv(addv(mulv(render.view[0],p.x),mulv(render.view[1],p.y)),mulv(render.view[2],p.z));
}
#else
/* IEEE single-to-fixed conversion without ARM9 software floating multiply.
   Coordinates are bounded by the scene; sub-pixel values round toward zero,
   exactly like the previous cast after multiplication by a power of two. */
static int fixed(float value,int fraction){
    union {float f;uint32_t u;} bits={value};
    int shift=(int)((bits.u>>23)&255)-127-23+fraction;
    if(shift< -24)return 0;
    unsigned mantissa=(bits.u&0x7fffff)|0x800000;
    unsigned magnitude=shift<0?mantissa>>-shift:mantissa<<shift;
    return bits.u>>31?-(int)magnitude:(int)magnitude;
}
static void relative_fixed(Vec p,int out[3]){
    out[0]=fixed(p.x,7)-render.eye_fixed[0];out[1]=fixed(p.y,7)-render.eye_fixed[1];out[2]=fixed(p.z,7)-render.eye_fixed[2];
}
static int visible_fixed(const int p[3],int radius,int far){
    /* The resident mission may be kilometres behind a streamed town.
       Reject those centres before matrix work; use wide intermediates so
       even a long journey cannot wrap a remote bay into this view. */
    int bound=2*far+radius;
    for(int a=0;a<3;a++)if(p[a]< -bound||p[a]>bound)return 0;
    int c[3];
    /* View coefficients are normalized and bounded by4096. The range
       rejection makes ordinary scene products provably fit signed32bit;
       retain wide arithmetic for exceptionally large enclosing bounds. */
    if((unsigned)bound<=INT_MAX/(3u*4096u)){
        for(int a=0;a<3;a++)c[a]=(render.view_fixed[0][a]*p[0]+render.view_fixed[1][a]*p[1]+render.view_fixed[2][a]*p[2])>>12;
    }else{
        for(int a=0;a<3;a++)c[a]=(int)(((int64_t)render.view_fixed[0][a]*p[0]+(int64_t)render.view_fixed[1][a]*p[1]+(int64_t)render.view_fixed[2][a]*p[2])>>12);
    }
    if(c[2]+radius<=23||c[2]-radius>=far)return 0;
    int x=c[0]<0?-c[0]:c[0],y=c[1]<0?-c[1]:c[1];
    return x-radius<(c[2]*2498>>12)&&y-radius<(c[2]*1873>>12);
}
#endif
int yard_handheld_height(int material,int u,int v){
    u&=31;v&=31;
    switch(material){
    case YM_BRICK:{
        int x=(u+((v>>3)&1)*8)&15,y=v&7;
        if(!x||!y)return 1;
        return x==1||x==15||y==1||y==7?5:11;
    }
    case YM_STEEL:{
        int x=u&7;
        if((u==3||u==27)&&(v==3||v==27))return 14;
        return x<2?2:x==2||x==7?5:10;
    }
    case YM_GLASS:
        return (u&15)<2||v<2?12:(u&15)==2||v==2?6:2;
    case YM_WOOD:{
        int seam=u&15,wave=(v+(u>>2))&15;
        return !seam?1:seam==1||seam==15?4:wave<2?7:wave<5?8:9;
    }
    case YM_TILE:{
        int x=u&15,y=v&15;
        return !x||!y?1:x==1||y==1||x==15||y==15?5:10;
    }
    case YM_STONE:{
        int x=(u+((v>>4)&1)*16)&31,y=v&15;
        return x<2||y<2?2:x==2||y==2||x==31||y==15?6:10;
    }
    default:{
        static const uint8_t wave[16]={5,5,6,7,8,8,7,6,5,4,3,3,3,4,4,5};
        return wave[(u+(v>>2))&15];
    }
    }
}
static void make_materials(void){
    if(material_ready)return;
    for(int m=0;m<MATERIALS;m++)for(int y=0;y<TILE;y++)for(int x=0;x<TILE;x++){
        int du=(yard_handheld_height(m,x-1,y)-yard_handheld_height(m,x+1,y))*7;
        int dv=(yard_handheld_height(m,x,y-1)-yard_handheld_height(m,x,y+1))*7;
        float inv=127.f/sqrtf((float)(du*du+dv*dv+4096));
        normals[m][y*TILE+x]=(Normal){(int8_t)(du*inv),(int8_t)(dv*inv),
            (int8_t)(64*inv),(uint8_t)(yard_handheld_height(m,x,y)<3?2:0)};
    }
    /* Filter the actual normals when their ridges become smaller than a
       pixel. This preserves broad lighting instead of distant glitter. */
    for(int m=0;m<MATERIALS;m++){
        int previous=0,current=TEXELS,side=TILE;
        for(int level=1;level<4;level++){
            int next=side/2;
            for(int y=0;y<next;y++)for(int x=0;x<next;x++){
                int u=0,v=0,n=0,tone=0;
                for(int yy=0;yy<2;yy++)for(int xx=0;xx<2;xx++){
                    Normal a=normals[m][previous+(y*2+yy)*side+x*2+xx];
                    u+=a.u;v+=a.v;n+=a.n;tone+=a.tone;
                }
                normals[m][current+y*next+x]=(Normal){u/4,v/4,n/4,(uint8_t)(tone/4)};
            }
            previous=current;current+=next*next;side=next;
        }
    }
    material_ready=1;
}
unsigned yard_handheld_material_sample(int material,int u,int v,int lu,int lv,int ln){
    make_materials();material=clampi(material,0,MATERIALS-1);
    const Normal *n=normals[material]+((v&31)*32+(u&31));
    int light=n->u*lu+n->v*lv+n->n*ln;
    return (unsigned)clampi(6+(light>>10)-n->tone,2,15);
}
unsigned yard_handheld_material_mip(int material,int level,int u,int v,int lu,int lv,int ln){
    static const int offset[]={0,1024,1280,1344};
    make_materials();material=clampi(material,0,MATERIALS-1);level=clampi(level,0,3);
    int side=32>>level,mask=side-1;
    const Normal *n=normals[material]+offset[level]+(v&mask)*side+(u&mask);
    return (unsigned)clampi(6+((n->u*lu+n->v*lv+n->n*ln)>>10)-n->tone,2,15);
}
#ifndef GH_DS_GPU
static float clip_distance(Vertex p,int plane){
    switch(plane){
    case 0:return p.z-.18f;
    case 1:return p.x+p.z*render.hx;
    case 2:return p.z*render.hx-p.x;
    case 3:return p.y+p.z*render.hy;
    default:return p.z*render.hy-p.y;
    }
}
static Vertex mixv(Vertex a,Vertex b,float f){
    return (Vertex){a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,a.z+(b.z-a.z)*f,
        a.u+(b.u-a.u)*f,a.v+(b.v-a.v)*f};
}
typedef struct {
    int64_t q0,qx,qy;
    float u0,ux,uy,v0,vx,vy;
    int material,lu,lv,ln,flat;
    const uint16_t *palette;
} Paint;
/* A clipped polygon and adjacent faces share one base pigment. Only
   the shade index depends on the normal, the view and the bump setting.
   A single entry also works for callers drawing triangles directly. */
static struct {unsigned color;int valid;uint16_t shades[16];} pigment;
static const uint16_t *shade_palette(unsigned color){
    if(pigment.valid&&pigment.color==color)return pigment.shades;
    for(unsigned i=0;i<16;i++){
        unsigned gain=55+14*i;
        unsigned rr=((color>>16)&255)*gain/255,gg=((color>>8)&255)*gain/255,bb=(color&255)*gain/255;
        if(rr>255)rr=255;
        if(gg>255)gg=255;
        if(bb>255)bb=255;
        pigment.shades[i]=ghh_rgb((rr<<16)|(gg<<8)|bb);
    }
    pigment.valid=1;pigment.color=color;
    return pigment.shades;
}
/* UV perspective correction is performed at both ends of each eight pixel
   block. The inner loop uses integer normal/light dot products and a palette.
   UVs are local to the rigid object, so the grooves travel with a throw. */
static void span(int y,int first,int end,const Paint *p){
    if(first<0)first=0;
    if(end>render.w)end=render.w;
    if(first>=end)return;
    int64_t q=p->q0+p->qx*first+p->qy*y;
    float uq=p->u0+p->ux*first+p->uy*y,vq=p->v0+p->vx*first+p->vy*y;
    unsigned offset=(unsigned)y*render.w+(unsigned)first;
    while(first<end){
        int count=end-first;if(count>8)count=8;
        int64_t qend=q+p->qx*count;
        float uqend=uq+p->ux*count,vqend=vq+p->vx*count;
        float inverse=q>0?65536.f/q:0,inverse_end=qend>0?65536.f/qend:inverse;
        int u=(int)(uq*inverse),v=(int)(vq*inverse);
        int ue=(int)(uqend*inverse_end),ve=(int)(vqend*inverse_end);
        int du=(ue-u)/count,dv=(ve-v)/count;
        int footprint=(du<0?-du:du)+(dv<0?-dv:dv),level=0;
        if(footprint>512)level=1;
        if(footprint>1024)level=2;
        if(footprint>2048)level=3;
        static const int mip_offset[]={0,1024,1280,1344};
        int side=32>>level,mask=side-1,shift=8+level;
        const Normal *material=normals[p->material]+mip_offset[level];
        for(int i=0;i<count;i++,offset++,q+=p->qx,u+=du,v+=dv){
            unsigned z=q<=0?0:q>=16776960?65535:(unsigned)(q>>8);
            if(z>depth[offset]){
                int shade=p->flat;
                const Normal *n=material+(((v>>shift)&mask)*side+((u>>shift)&mask));
                if(render.bump){
                    shade=clampi(6+((n->u*p->lu+n->v*p->lv+n->n*p->ln)>>10)-n->tone,2,15);
                    render.stats.bump_pixels++;
                }else shade=clampi(shade-n->tone,2,15);
                depth[offset]=(uint16_t)z;render.pixels[offset]=p->palette[shade];render.stats.pixels++;
            }
        }
        uq=uqend;vq=vqend;first+=count;
    }
}
static void edge_half(Projected a,Projected b,Projected left,Projected right,const Paint *paint){
    int top=(int)ceilf(a.y-.5f),bottom=(int)ceilf(b.y-.5f);
    if(top<0)top=0;
    if(bottom>render.h)bottom=render.h;
    if(top>=bottom || b.y-a.y<.0001f || right.y-left.y<.0001f)return;
    float short_step=(b.x-a.x)/(b.y-a.y),long_step=(right.x-left.x)/(right.y-left.y);
    int sx=(int)((a.x+(top+.5f-a.y)*short_step)*65536);
    int lx=(int)((left.x+(top+.5f-left.y)*long_step)*65536);
    int ds=bottom-top>1?(int)(short_step*65536):0,dl=bottom-top>1?(int)(long_step*65536):0;
    for(int y=top;y<bottom;y++,sx+=ds,lx+=dl){
        int x0=sx<lx?sx:lx,x1=sx<lx?lx:sx;
        span(y,(x0+32767)>>16,(x1+32767)>>16,paint);
    }
}
static void triangle(Projected a,Projected b,Projected c,unsigned color,int material,int lu,int lv,int ln){
    float area=(b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y);
    if(fabsf(area)<.03f)return;
    float inverse=1/area;
    float qx=((b.q-a.q)*(c.y-a.y)-(c.q-a.q)*(b.y-a.y))*inverse;
    float qy=((b.x-a.x)*(c.q-a.q)-(c.x-a.x)*(b.q-a.q))*inverse;
    float ux=((b.uq-a.uq)*(c.y-a.y)-(c.uq-a.uq)*(b.y-a.y))*inverse;
    float uy=((b.x-a.x)*(c.uq-a.uq)-(c.x-a.x)*(b.uq-a.uq))*inverse;
    float vx=((b.vq-a.vq)*(c.y-a.y)-(c.vq-a.vq)*(b.y-a.y))*inverse;
    float vy=((b.x-a.x)*(c.vq-a.vq)-(c.x-a.x)*(b.vq-a.vq))*inverse;
    Paint p={(int64_t)((a.q+qx*(.5f-a.x)+qy*(.5f-a.y))*256),(int64_t)(qx*256),(int64_t)(qy*256),
        a.uq+ux*(.5f-a.x)+uy*(.5f-a.y),ux,uy,
        a.vq+vx*(.5f-a.x)+vy*(.5f-a.y),vx,vy,
        clampi(material,0,MATERIALS-1),lu,lv,ln,clampi(6+(127*ln>>10),2,15),shade_palette(color)};
    if(b.y<a.y){Projected t=a;a=b;b=t;}if(c.y<a.y){Projected t=a;a=c;c=t;}if(c.y<b.y){Projected t=b;b=c;c=t;}
    edge_half(a,b,a,c,&p);edge_half(b,c,a,c,&p);render.stats.triangles++;
}
static void polygon(Vertex *v,int count,unsigned color,int material,int lu,int lv,int ln){
    if(render.stats.faces>=(unsigned)render.limit)return;
    unsigned outside=0,all_outside=31;
    for(int i=0;i<count;i++){
        float xz=v[i].z*render.hx,yz=v[i].z*render.hy;
        unsigned mask=(v[i].z<.18f?1u:0)|(v[i].x< -xz?2u:0)|(v[i].x>xz?4u:0)|
            (v[i].y< -yz?8u:0)|(v[i].y>yz?16u:0);
        outside|=mask;all_outside&=mask;
    }
    if(all_outside)return;
    Vertex work[2][12];int src=0;
    if(outside)memcpy(work[0],v,(size_t)count*sizeof *v);
    for(int plane=0;plane<5;plane++){
        if(!(outside&(1u<<plane)))continue;
        int n=0,clipped=0;
        Vertex last=work[src][count-1];float ld=clip_distance(last,plane);
        for(int i=0;i<count;i++){
            Vertex current=work[src][i];float cd=clip_distance(current,plane);
            if((cd>=0)!=(ld>=0))work[src^1][n++]=mixv(last,current,ld/(ld-cd));
            if(cd>=0)work[src^1][n++]=current;else clipped=1;
            last=current;ld=cd;
        }
        if(clipped)render.stats.clipped++;
        if(n<3)return;
        count=n;src^=1;
    }
    Projected projected[12];
    for(int i=0;i<count;i++){
        Vertex p=outside?work[src][i]:v[i];float q=1/p.z;
        projected[i]=(Projected){render.w*.5f+render.lens*p.x*q,
            render.h*.5f-render.lens*p.y*q,8192*q,p.u*8192*q,p.v*8192*q};
    }
    for(int i=1;i+1<count;i++)triangle(projected[0],projected[i],projected[i+1],color,material,lu,lv,ln);
    render.stats.faces++;
}
#endif
#ifndef GH_DS_GPU
static inline int visible_center(Vec c,Vec r,float far){
    float radius=r.x+r.y+r.z;
    return c.z+radius>.18f&&c.z-radius<far&&fabsf(c.x)-radius<c.z*render.hx&&fabsf(c.y)-radius<c.z*render.hy;
}
#endif
static int visible(Vec p,Vec r,float far){
#ifdef GH_DS_GPU
    int center[3];relative_fixed(p,center);
    return visible_fixed(center,fixed(r.x,7)+fixed(r.y,7)+fixed(r.z,7),fixed(far,7));
#else
    return visible_center(camera(p),r,far);
#endif
}
#ifdef GH_DS_GPU
/* One falling bay supplies many boxes with the same rotation. Reuse the
   exact Q12 basis and lighting, not just its sine/cosine coefficients.
   Misses retain the original unit-vector expression order. */
typedef struct { uint32_t roll,tilt;int16_t axis[3][3],light[3]; } BoxAxes;
enum { BOX_ROTATIONS=16 };
static BoxAxes box_axes_cache[BOX_ROTATIONS];
static __attribute__((noinline)) const BoxAxes *box_axes(float roll,float tilt){
    static const BoxAxes identity={.axis={{4096,0,0},{0,4096,0},{0,0,4096}},.light={-62,99,-49}};
    union {float f;uint32_t u;} r={roll},t={tilt};
    if(!((r.u|t.u)&0x7fffffffu))return &identity;
    unsigned key=(r.u^(r.u>>13)^(r.u>>28)^t.u^(t.u>>16)^(t.u>>28))&(BOX_ROTATIONS-1);
    BoxAxes *entry=box_axes_cache+key;
    if(entry->roll!=r.u||entry->tilt!=t.u){
        const YardRenderRotation *rotation=yard_construction_render_rotation(roll,tilt);
        for(int a=0;a<3;a++){
            Vec unit={a==0,a==1,a==2},v=yard_construction_render_turn(unit,rotation);
            entry->axis[a][0]=(int16_t)fixed(v.x,12);entry->axis[a][1]=(int16_t)fixed(v.y,12);
            entry->axis[a][2]=(int16_t)fixed(v.z,12);
            entry->light[a]=(int16_t)((-entry->axis[a][0]*62+entry->axis[a][1]*99-entry->axis[a][2]*49)>>12);
        }
        entry->roll=r.u;entry->tilt=t.u;
    }
    return entry;
}
/* Stable props and roof skins repeat the same quantized vertices every
   frame, including their authored rotation. Keep all six faces and the
   local axes so camera motion only changes which faces are submitted.
   Two ways per bucket bound collisions without allocation. */
typedef struct {
    unsigned identity,color;
    int material,detail,bump,center[3],extent[3],origin[3],uoff,voff;
    float roll,tilt;
} ObjectKey;
typedef struct { ObjectKey key;unsigned stamp;int16_t axis[3][3];GhDsGpuPacket face[6]; } ObjectPacket;
enum { OBJECT_BUCKETS=128,OBJECT_STABLE_PACKETS=256 };
static ObjectPacket object_packet[OBJECT_BUCKETS][2];
static unsigned object_stamp;
static int cached_static_box(int slot,const int center[3],const int extent[3],int detail,
                             unsigned color,int material,int uoff,int voff,float roll,float tilt){
    ObjectKey key={.identity=(unsigned)(render.object_cache*16+slot+1),.color=color,
        .material=material,.detail=detail,.bump=render.bump,.uoff=uoff,.voff=voff,.roll=roll,.tilt=tilt};
    for(int a=0;a<3;a++){
        key.center[a]=center[a]+render.eye_fixed[a];key.extent[a]=extent[a];key.origin[a]=render.origin_fixed[a];
        int relative=key.center[a]-key.origin[a];
        if(!roll&&!tilt&&(relative-extent[a]< -32768||relative+extent[a]>32767))return 1;
    }
    unsigned bucket=((unsigned)render.object_cache*13u+(unsigned)slot*37u)&(OBJECT_BUCKETS-1);
    ObjectPacket *pair=object_packet[bucket],*cache;
    if(pair[0].key.identity==key.identity)cache=pair;
    else if(pair[1].key.identity==key.identity)cache=pair+1;
    else{
        /* An entry used earlier in this draw must stay resident until the
           next frame. Extra identities use the original uncached path;
           a dense pile cannot churn the same two slots all frame long. */
        if(object_stamp&&pair[0].stamp==object_stamp&&pair[1].stamp==object_stamp)return 0;
        cache=pair+(pair[0].stamp>pair[1].stamp);
    }
    if(memcmp(&cache->key,&key,sizeof key)){
        cache->key=key;
        static const uint8_t faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
        int half[3][3],points[8][3];
        const BoxAxes *rotation=box_axes(roll,tilt);const int16_t *light=rotation->light;
        memcpy(cache->axis,rotation->axis,sizeof cache->axis);
        for(int a=0;a<3;a++){
            for(int j=0;j<3;j++)half[a][j]=(cache->axis[a][j]*extent[a])>>12;
        }
        for(int k=0;k<8;k++)for(int j=0;j<3;j++){
            int point=key.center[j]-key.origin[j]+(k&1?half[0][j]:-half[0][j])+
                (k&2?half[1][j]:-half[1][j])+(k&4?half[2][j]:-half[2][j]);
            if(point< -32768||point>32767){cache->key.identity=0;return 1;}
            points[k][j]=point;
        }
        for(int f=0;f<6;f++){
            int a=f/2,sign=f&1?1:-1,ua=a==0?2:0,va=a==1?2:1;
            int ru=extent[ua]*5/4,rv=extent[va]*5/4;GhDsFixedVertex v[4];
            for(int k=0;k<4;k++){
                int q=faces[f][k];
                v[k]=(GhDsFixedVertex){points[q][0],points[q][1],points[q][2],
                    (q&(1<<ua)?ru:-ru)+uoff,(q&(1<<va)?rv:-rv)+voff};
            }
            gh_ds_gpu_packet(cache->face+f,v,color,material,light[ua],light[va],sign*light[a],detail,render.bump);
        }
    }
    cache->stamp=object_stamp;
    for(int f=0;f<6&&render.stats.faces<(unsigned)render.limit;f++){
        int a=f/2,sign=f&1?1:-1,toward=-center[a];
        if(roll||tilt)toward=(-cache->axis[a][0]*center[0]-cache->axis[a][1]*center[1]-cache->axis[a][2]*center[2])>>12;
        if(sign*toward<=extent[a])continue;
        gh_ds_gpu_submit(cache->face+f);render.stats.faces++;render.stats.triangles+=2;
    }
    render.stats.boxes++;return 1;
}
/* The unrotated corners contain only six distinct coordinates. Check
   those endpoints once and emit the same face order directly, avoiding
   24 corner-component builds/checks and indexed per-vertex extraction.
   Keep this separate on ARM9 so its temporary vertices and branch code
   stay out of the frequently used cached-object path. */
static __attribute__((noinline)) void unrotated_box(const int center[3],const int extent[3],int detail,
                          unsigned color,int material,int uoff,int voff){
    int x=center[0]+render.eye_relative[0],y=center[1]+render.eye_relative[1],z=center[2]+render.eye_relative[2];
    int x0=x-extent[0],x1=x+extent[0],y0=y-extent[1],y1=y+extent[1],z0=z-extent[2],z1=z+extent[2];
    if((unsigned)x0+32768u>65535u||(unsigned)x1+32768u>65535u||
       (unsigned)y0+32768u>65535u||(unsigned)y1+32768u>65535u||
       (unsigned)z0+32768u>65535u||(unsigned)z1+32768u>65535u)return;
    int tx=extent[0]*5/4,ty=extent[1]*5/4,tz=extent[2]*5/4;
    int ux0=uoff-tx,ux1=uoff+tx,uz0=uoff-tz,uz1=uoff+tz;
    int vy0=voff-ty,vy1=voff+ty,vz0=voff-tz,vz1=voff+tz;
    if(center[0]>extent[0]&&render.stats.faces<(unsigned)render.limit){
        GhDsFixedVertex v[4]={{x0,y0,z0,uz0,vy0},{x0,y0,z1,uz1,vy0},
            {x0,y1,z1,uz1,vy1},{x0,y1,z0,uz0,vy1}};
        gh_ds_gpu_fixed_quad(v,color,material,-49,99,62,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    if(-center[0]>extent[0]&&render.stats.faces<(unsigned)render.limit){
        GhDsFixedVertex v[4]={{x1,y0,z0,uz0,vy0},{x1,y1,z0,uz0,vy1},
            {x1,y1,z1,uz1,vy1},{x1,y0,z1,uz1,vy0}};
        gh_ds_gpu_fixed_quad(v,color,material,-49,99,-62,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    if(center[1]>extent[1]&&render.stats.faces<(unsigned)render.limit){
        GhDsFixedVertex v[4]={{x0,y0,z0,ux0,vz0},{x1,y0,z0,ux1,vz0},
            {x1,y0,z1,ux1,vz1},{x0,y0,z1,ux0,vz1}};
        gh_ds_gpu_fixed_quad(v,color,material,-62,-49,-99,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    if(-center[1]>extent[1]&&render.stats.faces<(unsigned)render.limit){
        GhDsFixedVertex v[4]={{x0,y1,z0,ux0,vz0},{x0,y1,z1,ux0,vz1},
            {x1,y1,z1,ux1,vz1},{x1,y1,z0,ux1,vz0}};
        gh_ds_gpu_fixed_quad(v,color,material,-62,-49,99,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    if(center[2]>extent[2]&&render.stats.faces<(unsigned)render.limit){
        GhDsFixedVertex v[4]={{x0,y0,z0,ux0,vy0},{x0,y1,z0,ux0,vy1},
            {x1,y1,z0,ux1,vy1},{x1,y0,z0,ux1,vy0}};
        gh_ds_gpu_fixed_quad(v,color,material,-62,99,49,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    if(-center[2]>extent[2]&&render.stats.faces<(unsigned)render.limit){
        GhDsFixedVertex v[4]={{x0,y0,z1,ux0,vy0},{x1,y0,z1,ux1,vy0},
            {x1,y1,z1,ux1,vy1},{x0,y1,z1,ux0,vy1}};
        gh_ds_gpu_fixed_quad(v,color,material,-62,99,-49,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    render.stats.boxes++;
}
static void box_with_reach(Vec p,Vec r,float roll,float tilt,unsigned color,int material,Vec anchor,int reach){
    int slot=render.object_slot++;
    if(render.stats.faces>=(unsigned)render.limit)return;
    int center[3],extent[]={fixed(r.x,7),fixed(r.y,7),fixed(r.z,7)};relative_fixed(p,center);
    if(!visible_fixed(center,extent[0]+extent[1]+extent[2],reach*128))return;
    int64_t distance=(int64_t)center[0]*center[0]+(int64_t)center[1]*center[1]+(int64_t)center[2]*center[2];
    int detail=distance>48*48*128*128?3:distance>30*30*128*128?2:distance>18*18*128*128?1:0;
    if(render.material_level>=0)detail=render.material_level;
    int ax=fixed(anchor.x,7),ay=fixed(anchor.y,7),az=fixed(anchor.z,7);
    int uoff=(((ax*9+az*3)/128)&31)*8,voff=(((ay*7+az*5)/128)&31)*8;
    /* Reuse more settled geometry within the same fixed cache. Entries
       already used this frame are protected by cached_static_box; extra
       visible identities still take the identical uncached drawing path. */
    if(render.object_cache>=0&&slot<16&&
       (render.object_cache<Y_BODIES*3||render.stable_packets++<OBJECT_STABLE_PACKETS)){
        if(cached_static_box(slot,center,extent,detail,color,material,uoff,voff,roll,tilt))return;
    }
    if(!roll&&!tilt){unrotated_box(center,extent,detail,color,material,uoff,voff);return;}
    const BoxAxes *rotation=box_axes(roll,tilt);const int16_t (*axis)[3]=rotation->axis,*lighting=rotation->light;
    int toward[3];
    for(int a=0;a<3;a++)toward[a]=(-axis[a][0]*center[0]-axis[a][1]*center[1]-axis[a][2]*center[2])>>12;
    int point[8][3];
    {
        int half[3][3];
        for(int a=0;a<3;a++)for(int j=0;j<3;j++)half[a][j]=(axis[a][j]*extent[a])>>12;
        for(int k=0;k<8;k++)for(int j=0;j<3;j++)point[k][j]=center[j]+render.eye_relative[j]+(k&1?half[0][j]:-half[0][j])+
            (k&2?half[1][j]:-half[1][j])+(k&4?half[2][j]:-half[2][j]);
    }
    for(int k=0;k<8;k++)for(int j=0;j<3;j++)if(point[k][j]< -32768||point[k][j]>32767)return;
    static const uint8_t faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
    for(int f=0;f<6&&render.stats.faces<(unsigned)render.limit;f++){
        int a=f/2,sign=f&1?1:-1;if(sign*toward[a]<=extent[a])continue;
        int ua=a==0?2:0,va=a==1?2:1,ru=extent[ua]*5/4,rv=extent[va]*5/4;
        GhDsFixedVertex v[4];
        for(int k=0;k<4;k++){
            int index=faces[f][k];
            v[k]=(GhDsFixedVertex){point[index][0],point[index][1],point[index][2],
                (index&(1<<ua)?ru:-ru)+uoff,(index&(1<<va)?rv:-rv)+voff};
        }
        gh_ds_gpu_fixed_quad(v,color,material,lighting[ua],lighting[va],sign*lighting[a],detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    render.stats.boxes++;
}
#else
static void box_with_reach(Vec p,Vec r,float roll,float tilt,unsigned color,int material,Vec anchor,int reach){
    if(render.stats.faces>=(unsigned)render.limit)return;
    Vec center=camera(p),axis[3],projected_axis[3];
    if(!visible_center(center,r,reach))return;
    if(!roll&&!tilt){
        projected_axis[0]=mulv(render.view[0],r.x);projected_axis[1]=mulv(render.view[1],r.y);projected_axis[2]=mulv(render.view[2],r.z);
    }else{
        const YardRenderRotation *rotation=yard_construction_render_rotation(roll,tilt);
        float sr=rotation->sr,cr=rotation->cr,st=rotation->st,ct=rotation->ct;
        axis[0]=local_rotate((Vec){1,0,0},sr,cr,st,ct);
        axis[1]=local_rotate((Vec){0,1,0},sr,cr,st,ct);
        axis[2]=local_rotate((Vec){0,0,1},sr,cr,st,ct);
        projected_axis[0]=mulv(view_direction(axis[0]),r.x);
        projected_axis[1]=mulv(view_direction(axis[1]),r.y);
        projected_axis[2]=mulv(view_direction(axis[2]),r.z);
    }
    Vec points[8];
    /* Transform a centre andthree half-axes once, then reuse their sums.
       The old eight world transforms dominated soft-floatARM9 time. */
    points[0]=subv(subv(subv(center,projected_axis[0]),projected_axis[1]),projected_axis[2]);
    Vec twice[3]={addv(projected_axis[0],projected_axis[0]),addv(projected_axis[1],projected_axis[1]),addv(projected_axis[2],projected_axis[2])};
    points[1]=addv(points[0],twice[0]);points[2]=addv(points[0],twice[1]);points[3]=addv(points[1],twice[1]);
    points[4]=addv(points[0],twice[2]);points[5]=addv(points[1],twice[2]);points[6]=addv(points[2],twice[2]);points[7]=addv(points[3],twice[2]);
    static const uint8_t faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
    float extent[]={r.x,r.y,r.z};Vec toward=subv(render.eye,p);
    float towards[]={toward.x,toward.y,toward.z};
    int lighting[]={-62,99,-49};
    if(roll||tilt){
        const Vec sun={-.49f,.78f,-.39f};
        for(int i=0;i<3;i++)lighting[i]=(int)(dotv(axis[i],sun)*127);
    }
    int uoff=((int)(anchor.x*9+anchor.z*3))&31,voff=((int)(anchor.y*7+anchor.z*5))&31;
    for(int f=0;f<6;f++){
        int a=f/2,sign=f&1?1:-1;
        if(!roll&&!tilt){if(sign*towards[a]<=extent[a])continue;}
        else if(sign*dotv(axis[a],toward)<=extent[a])continue;
        int ua=a==0?2:0,va=a==1?2:1;
        Vertex v[4];
        for(int k=0;k<4;k++){
            int index=faces[f][k];Vec c=points[index];
            float u=(index&(1<<ua)?extent[ua]:-extent[ua])*20+uoff;
            float w=(index&(1<<va)?extent[va]:-extent[va])*20+voff;
            v[k]=(Vertex){c.x,c.y,c.z,u,w};
        }
        polygon(v,4,color,material,lighting[ua],lighting[va],sign*lighting[a]);
    }
    render.stats.boxes++;
}
#endif
static void box(Vec p,Vec r,float roll,float tilt,unsigned color,int material,Vec anchor){
#ifdef GH_DS_GPU
    box_with_reach(p,r,roll,tilt,color,material,anchor,105);
#else
    box_with_reach(p,r,roll,tilt,color,material,anchor,render.low?105:155);
#endif
}
/* Damaged skins and loose panels keep their authored diagonal cut. The
   intact path still uses the existing cached/axis-aligned box fast paths.
   Apply a falling bay after a member's rest pose, rather than adding two
   Euler rotations, which would flatten a roof on a turning storey. */
static void construction_box(YardMember m,Vec anchor,const Piece *parent){
    int moving=parent&&(parent->roll||parent->tilt);
    const YardRenderRotation *rotation=yard_construction_render_rotation(moving?parent->roll:0,moving?parent->tilt:0);
    float sr=rotation->sr,cr=rotation->cr,st=rotation->st,ct=rotation->ct;
    Vec center=m.p;
    if(moving)center=addv(parent->p,local_rotate(subv(center,parent->p),sr,cr,st,ct));
    if(m.shape==YC_BOX&&!m.restRoll&&!m.restTilt&&(!moving||(!m.roll&&!m.tilt))){
        box(center,m.r,m.roll+(moving?parent->roll:0),m.tilt+(moving?parent->tilt:0),m.color,m.material,anchor);
        return;
    }
    if(render.stats.faces>=(unsigned)render.limit||!visible(center,m.r,render.low?105:155))return;
    Vec world[8];yard_construction_vertices(&m,world);
#ifdef GH_DS_GPU
    int points[8][3],relative[3];relative_fixed(center,relative);
    int64_t distance=(int64_t)relative[0]*relative[0]+(int64_t)relative[1]*relative[1]+(int64_t)relative[2]*relative[2];
    int detail=distance>48*48*128*128?3:distance>30*30*128*128?2:distance>18*18*128*128?1:0;
    if(render.material_level>=0)detail=render.material_level;
    int ax=fixed(anchor.x,7),ay=fixed(anchor.y,7),az=fixed(anchor.z,7);
    int uoff=(((ax*9+az*3)/128)&31)*8,voff=(((ay*7+az*5)/128)&31)*8;
#else
    Vec points[8];
    int uoff=((int)(anchor.x*9+anchor.z*3))&31,voff=((int)(anchor.y*7+anchor.z*5))&31;
#endif
    for(int i=0;i<8;i++){
        if(moving)world[i]=addv(parent->p,local_rotate(subv(world[i],parent->p),sr,cr,st,ct));
#ifdef GH_DS_GPU
        points[i][0]=fixed(world[i].x,7)-render.origin_fixed[0];
        points[i][1]=fixed(world[i].y,7)-render.origin_fixed[1];
        points[i][2]=fixed(world[i].z,7)-render.origin_fixed[2];
        for(int a=0;a<3;a++)if(points[i][a]< -32768||points[i][a]>32767)return;
#else
        points[i]=camera(world[i]);
#endif
    }
    const Vec sun={-.49f,.78f,-.39f};
    YardBasis basis=yard_pose_basis(m.roll,m.tilt,m.restRoll,m.restTilt);
    for(int f=0;f<6&&render.stats.faces<(unsigned)render.limit;f++){
        const uint8_t *indices=yard_construction_faces[f];
        Vec a=world[indices[0]],u=subv(world[indices[1]],a),v=subv(world[indices[2]],a);
        Vec normal={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        if(dotv(normal,subv(render.eye,a))<=0)continue;
        int axis=f/2,ua=axis==0?2:0,va=axis==1?2:1;
        Vec du={ua==0,ua==1,ua==2},dv={va==0,va==1,va==2};
        du=yard_basis_vector(&basis,du);dv=yard_basis_vector(&basis,dv);
        if(moving){du=local_rotate(du,sr,cr,st,ct);dv=local_rotate(dv,sr,cr,st,ct);}
        int lu=(int)(127*dotv(du,sun)),lv=(int)(127*dotv(dv,sun));
        int ln=(int)(127*dotv(normal,sun)/sqrtf(dotv(normal,normal)));
#ifdef GH_DS_GPU
        GhDsFixedVertex q[4];
#else
        Vertex q[4];
#endif
        for(int k=0;k<4;k++){
            int index=indices[k];Vec local=yard_construction_corner(&m,index);
            float coordinate[]={local.x,local.y,local.z};
#ifdef GH_DS_GPU
            q[k]=(GhDsFixedVertex){points[index][0],points[index][1],points[index][2],
                fixed(coordinate[ua],7)*5/4+uoff,fixed(coordinate[va],7)*5/4+voff};
#else
            Vec p=points[index];q[k]=(Vertex){p.x,p.y,p.z,coordinate[ua]*20+uoff,coordinate[va]*20+voff};
#endif
        }
#ifdef GH_DS_GPU
        gh_ds_gpu_fixed_quad(q,m.color,m.material,lu,lv,ln,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
#else
        polygon(q,4,m.color,m.material,lu,lv,ln);
#endif
    }
    render.stats.boxes++;
}
static void member_box(YardMember m,Vec anchor){construction_box(m,anchor,NULL);}
static void ribbon(Vec from,Vec to,float width,unsigned color){
#ifdef GH_DS_GPU
    int a[3],b[3];relative_fixed(from,a);relative_fixed(to,b);
    int dx=0,dy=0;
    for(int j=0;j<3;j++){dx+=render.view_fixed[j][0]*(b[j]-a[j]);dy+=render.view_fixed[j][1]*(b[j]-a[j]);}
    dx>>=12;dy>>=12;
    volatile uint16_t *sqrt_control=(volatile uint16_t *)0x040002b0;
    *sqrt_control=0;*(volatile uint32_t *)0x040002b8=(unsigned)(dx*dx+dy*dy);
    while(*sqrt_control&0x8000){}
    int length=(int)*(volatile uint32_t *)0x040002b4;if(length<1)return;
    int radius=fixed(width,7),ox=dy*radius/length,oy=-dx*radius/length,offset[3];
    for(int j=0;j<3;j++){
        offset[j]=(render.view_fixed[j][0]*ox+render.view_fixed[j][1]*oy)>>12;
        a[j]+=render.eye_relative[j];b[j]+=render.eye_relative[j];
    }
    GhDsFixedVertex v[4]={{a[0]-offset[0],a[1]-offset[1],a[2]-offset[2],0,0},
        {a[0]+offset[0],a[1]+offset[1],a[2]+offset[2],8,0},
        {b[0]+offset[0],b[1]+offset[1],b[2]+offset[2],8,8},
        {b[0]-offset[0],b[1]-offset[1],b[2]-offset[2],0,8}};
    if(render.stats.faces<(unsigned)render.limit){
        gh_ds_gpu_fixed_quad(v,color,YM_CONCRETE,-62,99,99,3,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
#else
    Vec a=camera(from),b=camera(to);float dx=b.x-a.x,dy=b.y-a.y;
    float length=sqrtf(dx*dx+dy*dy);if(length<.001f)return;
    float ox=dy*width/length,oy=-dx*width/length;
    Vertex v[]={{a.x-ox,a.y-oy,a.z,0,0},{a.x+ox,a.y+oy,a.z,1,0},
        {b.x+ox,b.y+oy,b.z,1,1},{b.x-ox,b.y-oy,b.z,0,1}};
    polygon(v,4,color,YM_CONCRETE,-62,99,99);
#endif
}
#ifdef GH_DS_GPU
static void ground_surface(Vec p,Vec r,unsigned color,int material){
    int base_x=fixed(p.x,7),base_z=fixed(p.z,7),rx=fixed(r.x,7),rz=fixed(r.z,7),height=fixed(p.y+r.y,7);
    for(int detail=3;detail>=0&&render.stats.faces<(unsigned)render.limit;detail--){
        int x0=base_x-rx,x1=base_x+rx,z0=base_z-rz,z1=base_z+rz;
        if(detail<3){
            int reach=(detail==2?24:detail==1?16:8)*128;
            if(x0<render.eye_fixed[0]-reach)x0=render.eye_fixed[0]-reach;
            if(x1>render.eye_fixed[0]+reach)x1=render.eye_fixed[0]+reach;
            if(z0<render.eye_fixed[2]-reach)z0=render.eye_fixed[2]-reach;
            if(z1>render.eye_fixed[2]+reach)z1=render.eye_fixed[2]+reach;
        }
        if(x0>=x1||z0>=z1)continue;
        int yy=height+(3-detail)-render.origin_fixed[1];
        int xx0=x0-render.origin_fixed[0],xx1=x1-render.origin_fixed[0];
        int zz0=z0-render.origin_fixed[2],zz1=z1-render.origin_fixed[2];
        if(yy< -32768||yy>32767||xx0< -32768||xx1>32767||zz0< -32768||zz1>32767)continue;
        /* World-anchored UVs stay still while the filtering window follows
           the player. The one-quantum depth offsets avoid coplanar fighting. */
        int u0=(x0*5/4)&255,v0=(z0*5/4)&255,u1=u0+(x1-x0)*5/4,v1=v0+(z1-z0)*5/4;
        GhDsFixedVertex v[4]={{xx0,yy,zz0,u0,v0},{xx0,yy,zz1,u0,v1},
            {xx1,yy,zz1,u1,v1},{xx1,yy,zz0,u1,v0}};
        gh_ds_gpu_fixed_quad(v,color,material,-62,-49,99,detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
}
#endif
/* Project a short, tapered ground shadow away from the same sun used
   for the people and streets. Only standing street actors qualify. Keep
   it out of interiors and off the treads, where the ground plane would
   put the contact on the wrong surface. Each actor costs one quad.
   Defer these until after the solid ground and all interaction geometry,
   ahead of the distant facades. No second population or physics pass. */
enum { STREET_SHADOWS=12 };
typedef struct {uint8_t indices[STREET_SHADOWS],count;} StreetShadows;
static StreetShadows street_shadows;
static void street_contacts(const Yard *y,float road_x,float road_z){
    if(!street_shadows.count||render.stats.faces>=(unsigned)render.limit)return;
    /* Heights allow for the DS street's layered top patches and paint.
       The raised kerbs still win the depth test. Offsets are in Q7 metres
       and trace a 1.65m actor against the shared (-.49,.78,-.39) sun. */
    static const int8_t dx[]={-3,-43,93,122},dz[]={-43,10,126,85};
    for(int i=0;i<street_shadows.count&&render.stats.faces<(unsigned)render.limit;i++){
        Vec foot=y->people.active[street_shadows.indices[i]].p;
        int street=fabsf(foot.x-road_x)<9.f||fabsf(foot.z-road_z)<7.f;
        unsigned color=street?0x2b3847:0x334541;
#ifdef GH_DS_GPU
        int xx=fixed(foot.x,7)-render.origin_fixed[0],zz=fixed(foot.z,7)-render.origin_fixed[2];
        int yy=(street?7:0)-render.origin_fixed[1];
        if(xx< -32640||xx>32639||zz< -32640||zz>32639||yy< -32768||yy>32767)continue;
        GhDsFixedVertex q[4];
        for(int k=0;k<4;k++)q[k]=(GhDsFixedVertex){xx+dx[k],yy,zz+dz[k],0,0};
        gh_ds_gpu_fixed_quad(q,color,YM_CONCRETE,-62,-49,99,3,0);
        render.stats.faces++;render.stats.triangles+=2;
#else
        Vertex q[4];
        for(int k=0;k<4;k++){
            Vec c=camera((Vec){foot.x+dx[k]/128.f,street?.055f:0.f,foot.z+dz[k]/128.f});
            q[k]=(Vertex){c.x,c.y,c.z,dx[k]/8.f,dz[k]/8.f};
        }
        polygon(q,4,color,YM_CONCRETE,-62,-49,99);
#endif
    }
}
#ifndef GH_DS_GPU
/* Reserve three visible faces per box. Drawing the road after the city
   avoids shading the pavement through every solid roof in the pullback.
   The cross street is the uppermost surface and wins equal-depth ties. */
static void pavement(const Yard *y){
    float x=yard_cell(y->eye.x)*96.f,z=yard_cell(y->eye.z-4)*96.f+4;
    box((Vec){y->eye.x,-.028f,z},(Vec){180,.035f,7},0,0,0x485662,YM_CONCRETE,(Vec){0});
    box((Vec){x,-.035f,y->eye.z},(Vec){9,.035f,180},0,0,0x465665,YM_CONCRETE,(Vec){0});
    box((Vec){y->eye.x,-.3f,y->eye.z},(Vec){180,.25f,180},0,0,0x53645e,YM_STONE,(Vec){0});
}
#endif
static void ground(const Yard *y){
    if(render.stats.faces>=(unsigned)render.limit)return;
    int cell_x=yard_cell(y->eye.x),cell_z=yard_cell(y->eye.z-4);
    float x=cell_x*96.f,z=cell_z*96.f+4;
#ifdef GH_DS_GPU
    ground_surface((Vec){y->eye.x,-.3f,y->eye.z},(Vec){180,.25f,180},0x53645e,YM_STONE);
    ground_surface((Vec){x,-.035f,y->eye.z},(Vec){9,.035f,180},0x465665,YM_CONCRETE);
    ground_surface((Vec){y->eye.x,-.028f,z},(Vec){180,.035f,7},0x485662,YM_CONCRETE);
#endif
    for(int side=-1;side<=1;side+=2){
#ifdef GH_DS_GPU
        /* Keep the raised curb edges; only their distant normal response
           is averaged. The layered top patches supply close surface depth. */
        render.material_level=3;
        box((Vec){x+side*10,.08f,y->eye.z},(Vec){.6f,.08f,110},0,0,0xaab1a7,YM_TILE,(Vec){0});
        box((Vec){y->eye.x,.06f,z+side*8},(Vec){110,.06f,.6f},0,0,0xadb5aa,YM_TILE,(Vec){0});
        render.material_level=-1;
        ground_surface((Vec){x+side*10,.08f,y->eye.z},(Vec){.6f,.08f,110},0xaab1a7,YM_TILE);
        ground_surface((Vec){y->eye.x,.06f,z+side*8},(Vec){110,.06f,.6f},0xadb5aa,YM_TILE);
#else
        box((Vec){x+side*10,.08f,y->eye.z},(Vec){.6f,.08f,110},0,0,0xaab1a7,YM_TILE,(Vec){0});
        box((Vec){y->eye.x,.06f,z+side*8},(Vec){110,.06f,.6f},0,0,0xadb5aa,YM_TILE,(Vec){0});
#endif
    }
    int start=(int)floorf(y->eye.z/7)-7;
    for(int i=start;i<start+20;i++)box((Vec){x,.015f,i*7.f},(Vec){.10f,.025f,1.4f},0,0,0xf5cb83,YM_CONCRETE,(Vec){0});
    for(int i=0;i<Y_LAMPS&&render.stats.faces<(unsigned)render.limit;i++){
        Vec base=yard_lamp(i);float a=y->lamp[i];
        if(!visible(addv(base,(Vec){0,3,0}),(Vec){.5f,3,.5f},80))continue;
        float s=a?sinf(a):0,c=a?cosf(a):1;
        box(addv(base,(Vec){s*2.1f,c*2.1f,0}),(Vec){.09f,2.1f,.09f},-a,0,0x7c8a93,YM_STEEL,base);
        box(addv(base,(Vec){s*4.25f,c*4.25f,0}),(Vec){.3f,.2f,.3f},-a,0,0xffd487,YM_GLASS,base);
    }
    street_contacts(y,x,z);
}
static void vehicle(const Piece *b,int index){
    Vec anchor={(float)(index*3),0,0};
    box(b->p,b->r,b->roll,b->tilt,b->color,YM_STEEL,anchor);
    if(!visible(b->p,b->r,55))return;
    int train=b->kind==Y_TRAM||b->kind==Y_FREIGHT||b->kind==Y_PARKED_TRAM;
    int turned=b->roll||b->tilt;
    float sr=b->roll?sinf(b->roll):0,cr=b->roll?cosf(b->roll):1;
    float st=b->tilt?sinf(b->tilt):0,ct=b->tilt?cosf(b->tilt):1;
    if(train){
        for(int s=-1;s<=1;s+=2)for(int w=0;w<4;w++){
            Vec off={(w-1.5f)*1.85f,.25f,s*(b->r.z+.025f)};
            box(addv(b->p,turned?local_rotate(off,sr,cr,st,ct):off),(Vec){.67f,.65f,.035f},b->roll,b->tilt,
                0x91c4d0,YM_GLASS,anchor);
        }
        for(int s=-1;s<=1;s+=2)for(int w=-1;w<=1;w+=2){
            Vec off={w*b->r.x*.62f,-b->r.y,s*b->r.z*.77f};
            box(addv(b->p,turned?local_rotate(off,sr,cr,st,ct):off),
                (Vec){.46f,.30f,.21f},b->roll,b->tilt,0x283747,YM_STEEL,anchor);
        }
    }else{
        box(addv(b->p,turned?local_rotate((Vec){0,.68f,-.40f},sr,cr,st,ct):(Vec){0,.68f,-.40f}),(Vec){.83f,.43f,.92f},b->roll,b->tilt,
            0x9dc8d2,YM_GLASS,anchor);
        for(int s=-1;s<=1;s+=2)for(int z=-1;z<=1;z+=2){
            Vec off={s*.94f,-.5f,z*1.36f};
            box(addv(b->p,turned?local_rotate(off,sr,cr,st,ct):off),(Vec){.21f,.36f,.36f},
                b->roll,b->tilt,0x28303a,YM_STEEL,anchor);
        }
    }
}
static void objects(const Yard *y){
    for(int i=y->bridge;i<y->count&&render.stats.faces<(unsigned)render.limit;i++){
        const Piece *b=y->body+i;if(b->kind==Y_ROOM||b->state==Y_SPENT)continue;
        if(!visible(b->p,b->r,130))continue;
#ifdef GH_DS_GPU
        int moving_car=(y->express||y->job==Y_RUSH)&&i>=y->tram&&i<y->carsEnd;
        render.object_cache=b->state==Y_FIXED&&i!=y->taxi&&!moving_car?i:-1;
        render.object_slot=0;
#endif
        if(b->kind==Y_VAN||b->kind==Y_TRAM||b->kind==Y_FREIGHT||b->kind==Y_PARKED_TRAM)vehicle(b,i);
        else{
            int mat=b->kind==Y_CRATE?YM_WOOD:b->kind==Y_BELL||b->kind==Y_WEIGHT?YM_STEEL:b->material;
            box(b->p,b->r,b->roll,b->tilt,b->color,mat,(Vec){i*3.f,0,0});
            if(b->kind==Y_RAIL_SPAN||b->kind==Y_DECK){
                for(int side=-1;side<=1;side+=2)
                    box(addv(b->p,(Vec){0,b->r.y+.09f,side*1.15f}),(Vec){b->r.x,.07f,.065f},
                        b->roll,b->tilt,0xc7d4d6,YM_STEEL,(Vec){0});
            }
        }
    }
#ifdef GH_DS_GPU
    render.object_cache=-1;
#endif
}
static uint8_t room_band[Y_BODIES];
#ifdef GH_DS_GPU
static uint8_t room_shell_drawn[Y_BODIES];
typedef struct { Vec p,r;float roll,tilt; } FarPose;
typedef struct {
    const Yard *owner;
    int valid,first_visible,draw_pass,first,end,width,side;
    unsigned color;
    Vec p,r;
} MergedFacade;
static FarPose far_pose[Y_BODIES];
static MergedFacade merged_facade[Y_BUILDINGS];
static inline int same_float_bits(float a,float b){
    union {float f;uint32_t u;} x={a},y={b};return x.u==y.u;
}
static inline int same_vec_bits(Vec a,Vec b){
    return same_float_bits(a.x,b.x)&&same_float_bits(a.y,b.y)&&same_float_bits(a.z,b.z);
}
static void classify_merged_rooms(const Yard *y){
    for(int group=0;group<y->buildingCount;group++){
        const Facade *g=y->building+group;MergedFacade *cache=merged_facade+group;
        cache->first_visible=-1;
        if(g->first<0||g->end>y->count||g->width<=0||g->first>=g->end||
           (g->end-g->first)%g->width){cache->valid=0;continue;}
        unsigned color=yard_plan(g->plan).wall;
        int changed=!cache->valid||cache->owner!=y||cache->first!=g->first||cache->end!=g->end||
            cache->width!=g->width||cache->side!=g->side||cache->color!=color;
        int eligible=1,first=-1,draw_pass=3;
        for(int i=g->first;i<g->end;i++){
            const Piece *b=y->body+i;const FarPose *pose=far_pose+i;
            if(b->kind!=Y_ROOM||b->state!=Y_FIXED||b->broken||yard_construction_partial(b)||room_band[i]==0){eligible=0;break;}
            if(room_band[i]<draw_pass){first=i;draw_pass=room_band[i];}
            if(!changed&&(!same_vec_bits(b->p,pose->p)||!same_vec_bits(b->r,pose->r)||
                !same_float_bits(b->roll,pose->roll)||!same_float_bits(b->tilt,pose->tilt)))changed=1;
        }
        if(!eligible||first<0){cache->valid=0;continue;}
        if(changed){
            const Piece *start=y->body+g->first;int along=g->side?2:0;
            int base[]={fixed(start->p.x,7),fixed(start->p.y,7),fixed(start->p.z,7)};
            int extent[]={fixed(start->r.x,7),fixed(start->r.y,7),fixed(start->r.z,7)};
            /* Only a complete, touching grid has the same exterior as a
               single cuboid. Validate every authored transform before
               caching it, including direct test/restore mutations. */
            if(extent[along]!=192||extent[1]!=192)eligible=0;
            for(int i=g->first;i<g->end&&eligible;i++){
                const Piece *b=y->body+i;int local=i-g->first;
                int p[]={fixed(b->p.x,7),fixed(b->p.y,7),fixed(b->p.z,7)};
                int r[]={fixed(b->r.x,7),fixed(b->r.y,7),fixed(b->r.z,7)};
                if(b->roll||b->tilt){eligible=0;break;}
                for(int a=0;a<3;a++){
                    int expected=base[a]+(a==along?(local%g->width)*384:a==1?(local/g->width)*384:0);
                    if(p[a]!=expected||r[a]!=extent[a])eligible=0;
                }
                far_pose[i]=(FarPose){b->p,b->r,b->roll,b->tilt};
            }
            if(!eligible){cache->valid=0;continue;}
            int span[3]={0,((g->end-g->first)/g->width-1)*384,0};span[along]=(g->width-1)*384;
            cache->p=(Vec){(base[0]+span[0]/2)*(1.f/128),(base[1]+span[1]/2)*(1.f/128),(base[2]+span[2]/2)*(1.f/128)};
            cache->r=(Vec){(extent[0]+span[0]/2)*(1.f/128),(extent[1]+span[1]/2)*(1.f/128),(extent[2]+span[2]/2)*(1.f/128)};
            cache->owner=y;cache->first=g->first;cache->end=g->end;cache->width=g->width;
            cache->side=g->side;cache->color=color;cache->valid=1;
        }
        cache->first_visible=first;cache->draw_pass=draw_pass;
    }
}
#endif
static void classify_rooms(const Yard *y){
#ifndef GH_DS_GPU
    float near_limit=render.low?12.f:19.f,detail_limit=render.low?42.f:52.f;
#endif
    uint32_t pitched=0;
    for(int k=0;k<y->buildingCount;k++)if(yard_construction_pitched(y->building+k))pitched|=1u<<k;
    for(int i=0;i<y->count;i++){
        const Piece *b=y->body+i;room_band[i]=255;
#ifdef GH_DS_GPU
        room_shell_drawn[i]=0;
#endif
        if(b->kind!=Y_ROOM||b->state==Y_SPENT)continue;
        int roof=(unsigned)b->group<(unsigned)y->buildingCount&&(pitched&(1u<<b->group))&&
            i+y->building[b->group].width>=y->building[b->group].end;
#ifdef GH_DS_GPU
        int center[3];relative_fixed(b->p,center);
        int halfY=roof?fixed(b->r.y+1.1f,7):fixed(b->r.y,7);
        if(!visible_fixed(center,fixed(b->r.x,7)+halfY+fixed(b->r.z,7),96*128))continue;
        int64_t distance=(int64_t)center[0]*center[0]+(int64_t)center[1]*center[1]+(int64_t)center[2]*center[2];
        room_band[i]=(uint8_t)(i==y->interior||distance<12*12*128*128?0:distance<42*42*128*128?1:2);
#else
        Vec bounds=b->r;if(roof)bounds.y+=1.1f;
        if(!visible(b->p,bounds,render.low?96:144))continue;
        float dx=b->p.x-render.eye.x,dy=b->p.y-render.eye.y,dz=b->p.z-render.eye.z;
        float distance=dx*dx+dy*dy+dz*dz;
        room_band[i]=(uint8_t)(i==y->interior||distance<near_limit*near_limit?0:distance<detail_limit*detail_limit?1:2);
#endif
        /* Reserve a separate pass for the outline of a moving structure.
           Never fill a blown-out wall, a missing deck or the lobby door.
           Use the real camera here, including the impact-view pullback. */
        const unsigned shellParts=1u|(((1u<<19)-1u)&~((1u<<7)-1u)); /* deck 0 and slots 7..18 */
        if(b->state==Y_FALL&&i!=y->interior&&!(b->broken&shellParts)&&!yard_construction_partial(b)){
            const Facade *g=y->building+b->group;
            Vec v=subv(b->p,render.eye);
            if(i!=g->first+g->width/2&&v.x*v.x+v.y*v.y+v.z*v.z>81){
                room_band[i]=3;render.has_moving_shells=1;
            }
        }
    }
#ifdef GH_DS_GPU
    classify_merged_rooms(y);
#endif
}
#ifndef GH_DS_GPU
static void distant_window(const Facade *g,const Piece *b){
    for(int sign=-1;sign<=1;sign+=2){
        Vec p=b->p;p.y+=.12f;
        if(g->side){p.x+=sign*(b->r.x+.025f);if((render.eye.x-p.x)*sign<=0)continue;}
        else{p.z+=sign*(b->r.z+.025f);if((render.eye.z-p.z)*sign<=0)continue;}
        Vec center=camera(p),u=mulv(render.view[g->side?2:0],1.16f),v=mulv(render.view[1],.70f);
        Vec a=subv(subv(center,u),v),c=addv(a,addv(u,u)),d=addv(c,addv(v,v)),e=addv(a,addv(v,v));
        Vertex face[]={{a.x,a.y,a.z,0,0},{c.x,c.y,c.z,32,0},{d.x,d.y,d.z,32,32},{e.x,e.y,e.z,0,32}};
        polygon(face,4,0x7396a0,YM_GLASS,g->side?-49:-62,99,sign*(g->side?-62:-49));
    }
}
#else
/* Fixed display packets are cached only for intact, distant bay shells.
   Each cache record carries its actual position, extent, origin, color and
   material mode, so rebuilds, streamed towns and changing LOD invalidate it.
   Damaged members and nearby collidable fixtures always take the exact path. */
typedef struct {
    int key,center[3],extent[3],origin[3],side,detail,bump,first,end,width,neighbor[6];
    unsigned color;
    GhDsGpuPacket face[8];
} FarPacket;
enum { FAR_PACKETS=512 };
static FarPacket far_packet[FAR_PACKETS];
static int covered_room_face(const Yard *y,int neighbor,int axis,int sign,const int center[3],const int extent[3]){
    if(!neighbor)return 0;
    int adjacent=neighbor-1;if(!room_shell_drawn[adjacent])return 0;
    /* Only an already completed opaque shell can cover this face. An
       unsubmitted, near, damaged or falling neighbour never qualifies. */
    const Piece *other=y->body+adjacent;
    if(other->state!=Y_FIXED||other->broken||yard_construction_partial(other))return 0;
    const FarPacket *completed=far_packet+(adjacent&(FAR_PACKETS-1));
    if(completed->key!=neighbor)return 0;
    const int *p=completed->center,*r=completed->extent;
    if(p[axis]-sign*r[axis]!=center[axis]+sign*extent[axis])return 0;
    for(int a=0;a<3;a++)if(a!=axis&&
        (p[a]-r[a]>center[a]-extent[a]||p[a]+r[a]<center[a]+extent[a]))return 0;
    return 1;
}
static void window_packets(FarPacket *cache,const Facade *g,const int center[3],int depth){
    for(int s=0;s<2;s++){
        int sign=s?1:-1,a=g->side?0:2,u=g->side?2:0;GhDsFixedVertex v[4];
        for(int k=0;k<4;k++){
            int p[3];for(int j=0;j<3;j++)p[j]=center[j]-render.origin_fixed[j];
            p[a]+=sign*(depth+3);p[u]+=(k==1||k==2)?148:-148;p[1]+=15+(k>=2?90:-90);
            v[k]=(GhDsFixedVertex){p[0],p[1],p[2],(k==1||k==2)?256:0,k>=2?256:0};
        }
        gh_ds_gpu_packet(cache->face+6+s,v,0x7396a0,YM_GLASS,g->side?-49:-62,99,sign*(g->side?-62:-49),3,render.bump);
    }
}
/* The merged wall has already been submitted. Its individual windows
   use constant detail and only the depth axis of the bay extent. A
   negative key keeps a glass-only entry distinct from a complete bay
   after damage or a switch back to separate walls. */
static void merged_window(const Yard *y,int index){
    const Piece *b=y->body+index;const Facade *g=y->building+b->group;
    int a=g->side?0:2,depth=fixed(g->side?b->r.x:b->r.z,7);
    int center[]={fixed(b->p.x,7),fixed(b->p.y,7),fixed(b->p.z,7)};
    int toward=render.eye_fixed[a]-center[a];
    render.stats.boxes++;
    if((toward>=-depth-3&&toward<=depth+3)||render.stats.faces>=(unsigned)render.limit)return;
    FarPacket *cache=far_packet+(index&(FAR_PACKETS-1));
    if(cache->key!=-index-1||cache->bump!=render.bump||cache->side!=g->side||cache->extent[a]!=depth||
       memcmp(cache->center,center,sizeof center)||memcmp(cache->origin,render.origin_fixed,sizeof cache->origin)){
        cache->key=-index-1;cache->bump=render.bump;cache->side=g->side;cache->extent[a]=depth;
        memcpy(cache->center,center,sizeof center);memcpy(cache->origin,render.origin_fixed,sizeof cache->origin);
        window_packets(cache,g,center,depth);
    }
    gh_ds_gpu_submit(cache->face+6+(toward>0));render.stats.faces++;render.stats.triangles+=2;
}
static void cached_room(const Yard *y,int index,int pass){
    const Piece *b=y->body+index;const Facade *g=y->building+b->group;
    int center[]={fixed(b->p.x,7),fixed(b->p.y,7),fixed(b->p.z,7)};
    int extent[]={fixed(b->r.x,7),fixed(b->r.y,7),fixed(b->r.z,7)};
    int rel[]={center[0]-render.eye_fixed[0],center[1]-render.eye_fixed[1],center[2]-render.eye_fixed[2]};
    int64_t distance=(int64_t)rel[0]*rel[0]+(int64_t)rel[1]*rel[1]+(int64_t)rel[2]*rel[2];
    int detail=distance>48*48*128*128?3:distance>30*30*128*128?2:distance>18*18*128*128?1:0;
    unsigned color=yard_plan(g->plan).wall;FarPacket *cache=far_packet+(index&(FAR_PACKETS-1));
    if(cache->key!=index+1||cache->color!=color||cache->detail!=detail||cache->bump!=render.bump||cache->side!=g->side||
       cache->first!=g->first||cache->end!=g->end||cache->width!=g->width||
       memcmp(cache->center,center,sizeof center)||memcmp(cache->extent,extent,sizeof extent)||
       memcmp(cache->origin,render.origin_fixed,sizeof cache->origin)){
        cache->key=index+1;cache->color=color;cache->detail=detail;cache->bump=render.bump;cache->side=g->side;
        cache->first=g->first;cache->end=g->end;cache->width=g->width;
        memcpy(cache->center,center,sizeof center);memcpy(cache->extent,extent,sizeof extent);
        memcpy(cache->origin,render.origin_fixed,sizeof cache->origin);
        int point[8][3];
        for(int k=0;k<8;k++)for(int a=0;a<3;a++)point[k][a]=center[a]-render.origin_fixed[a]+(k&(1<<a)?extent[a]:-extent[a]);
        int uoff=(((center[0]*9+center[2]*3)/128)&31)*8,voff=(((center[1]*7+center[2]*5)/128)&31)*8;
        static const uint8_t faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
        static const int light[]={-62,99,-49};
        int column=(index-g->first)%g->width;
        for(int f=0;f<6;f++){
            int a=f/2,sign=f&1?1:-1,ua=a==0?2:0,va=a==1?2:1;
            int adjacent=a==1?index+sign*g->width:
                a==(g->side?2:0)&&column+sign>=0&&column+sign<g->width?index+sign:-1;
            cache->neighbor[f]=adjacent>=g->first&&adjacent<g->end?adjacent+1:0;
            GhDsFixedVertex v[4];
            for(int k=0;k<4;k++){
                int q=faces[f][k];v[k]=(GhDsFixedVertex){point[q][0],point[q][1],point[q][2],
                    (q&(1<<ua)?extent[ua]:-extent[ua])*5/4+uoff,
                    (q&(1<<va)?extent[va]:-extent[va])*5/4+voff};
            }
            gh_ds_gpu_packet(cache->face+f,v,color,YM_BRICK,light[ua],light[va],sign*light[a],detail,render.bump);
        }
        window_packets(cache,g,center,extent[g->side?0:2]);
    }
    for(int f=0;f<6&&render.stats.faces<(unsigned)render.limit;f++){
        int a=f/2,sign=f&1?1:-1;if(-sign*rel[a]<=extent[a])continue;
        if(covered_room_face(y,cache->neighbor[f],a,sign,center,extent))continue;
        gh_ds_gpu_submit(cache->face+f);render.stats.faces++;render.stats.triangles+=2;
    }
    if(pass==1)for(int s=0;s<2&&render.stats.faces<(unsigned)render.limit;s++){
        int sign=s?1:-1,a=g->side?0:2;if(-sign*rel[a]<=extent[a]+3)continue;
        gh_ds_gpu_submit(cache->face+6+s);render.stats.faces++;render.stats.triangles+=2;
    }
    room_shell_drawn[index]=(uint8_t)(render.stats.faces<(unsigned)render.limit);
    render.stats.boxes++;
}
#endif
static void distant_roof(const Yard *y,int index,int whole){
    const Piece *b=y->body+index;const Facade *g=y->building+b->group;
    if(!yard_construction_pitched(g))return;
    if(whole){index=g->end-g->width;b=y->body+index;}
    else if(index+g->width<g->end)return;
#ifdef GH_DS_GPU
    int previous=render.object_cache,previousSlot=render.object_slot;
    render.object_cache=Y_BODIES*2+index;render.object_slot=0;
#endif
    for(int part=0;part<2&&render.stats.faces<(unsigned)render.limit;part++){
        YardMember roof;
        if(!yard_construction_part(g,b,index,15,part,&roof))continue;
        if(whole){
            const Piece *last=y->body+g->end-1;
            if(g->side){roof.p.z=(b->p.z+last->p.z)*.5f;roof.r.z=g->width*1.5f+.03f;}
            else{roof.p.x=(b->p.x+last->p.x)*.5f;roof.r.x=g->width*1.5f+.03f;}
        }
        member_box(roof,roof.p);
    }
#ifdef GH_DS_GPU
    render.object_cache=previous;render.object_slot=previousSlot;
#endif
}
/* Keep the texture phase tied to the original bay, even on a near
   horizontal frame. Sampling the moving centre causes visible crawling. */
static Vec room_origin(const Facade *g,int i){
    int index=i-g->first;
    float u=(index%g->width-(g->width-1)*.5f)*3;
    return (Vec){g->x+(g->side?0:u),1.5f+3*(index/g->width),g->z+(g->side?u:0)};
}
static int facing_pane(const Facade *g,const Piece *b){
    Vec v=subv(render.eye,b->p);
    const YardRenderRotation *r=yard_construction_render_rotation(b->roll,b->tilt);
    /* Inverse of the bay's XY roll followed by YZ tilt. Side streets
       also exchange the local facade direction and the world X axis. */
    float across=g->side?-g->side*(v.x*r->cr+r->sr*(v.y*r->ct+v.z*r->st)):v.z*r->ct-v.y*r->st;
    return across<0?9:10;
}
static void moving_shells(const Yard *y){
    for(int i=0;i<y->count&&render.stats.faces<(unsigned)render.limit;i++)if(room_band[i]==3){
        const Piece *b=y->body+i;const Facade *g=y->building+b->group;
        Vec origin=room_origin(g,i);
        int slot=facing_pane(g,b);YardMember m;
        if(yard_member(g,b,i,slot,&m)){
            /* Draw near glass first so it wins ties in the 16-bit depth
               buffer. This also avoids shading the wall behind it. */
            float side=slot==9?-.09f:.09f;
            if(g->side)m.p.x-=g->side*side;else m.p.z+=side;
            if(m.material==YM_GLASS)m.color=0x41647a;
            construction_box(m,origin,b);
        }
        YardPlan plan=yard_plan(g->plan);
        box(b->p,b->r,b->roll,b->tilt,plan.wall,plan.kind==YP_OFFICE?YM_CONCRETE:YM_BRICK,origin);
        if(i+g->width>=g->end){
            int count=yard_construction_pitched(g)?2:1;
            for(int part=0;part<count;part++)if(yard_construction_part(g,b,i,15,part,&m))
                construction_box(m,origin,b);
        }
    }
}
static void room(const Yard *y,int i,int pass){
    const Piece *b=y->body+i;const Facade *g=y->building+b->group;
    /* The current bay and nearby collidable parts receive the face budget
       before distant shells. No furniture interaction identity is removed. */
    if(pass==0){
        YardFurnishing parts[Y_FURNITURE_SLOTS];int n=yard_furnishings_fixed(y,i,parts);
        for(int part=0;part<n&&render.stats.faces<(unsigned)render.limit;part++){
            const YardFurnishing *f=parts+part;if(f->state!=Y_FIXED)continue;
            /* The furniture range is strictly inside the normal draw
               distance. Make one frustum test and reuse its centre. */
            unsigned before=render.stats.faces;
            box_with_reach(f->p,f->r,f->roll,f->tilt,f->color,f->material,f->anchor,render.low?24:32);
            if(render.stats.faces>before)render.stats.furniture++;
        }
    }
    if(b->state!=Y_FIXED&&b->state!=Y_FALL){
        if(!b->broken)box(b->p,(Vec){b->r.x*.8f,.18f,b->r.z*.8f},b->roll,b->tilt,b->color,b->material,(Vec){i*2.f,0,0});
    }else if(!pass||(!render.low&&!render.compact&&pass==1)||b->broken||yard_construction_partial(b)||b->state==Y_FALL){
        Vec offset=b->state==Y_FALL?subv(room_origin(g,i),b->p):(Vec){0};
        int priorPane=pass&&render.compact?facing_pane(g,b):-1;
        for(int slot=0;slot<Y_MEMBER_COUNT&&render.stats.faces<(unsigned)render.limit;slot++){
            if(priorPane>=0&&(slot==0||slot==16||slot==priorPane))continue;
            if(slot>=19&&slot<=22)continue; /* Actual12treads are drawn by stairs(). */
            YardMember base;if(!yard_member(g,b,i,slot,&base))continue;
            int count=yard_construction_count_from_base(g,slot);
            int hidden=yard_construction_hidden_skin(b,slot,&base,render.eye);
            for(int part=0;part<count&&render.stats.faces<(unsigned)render.limit;part++){
                if(part==hidden)continue;
                YardMember m;
                if(!yard_construction_render_from_base(g,b,slot,part,&base,&m))continue;
                if(b->memberDamage[slot]>128||(b->layersHurt[slot]&(1u<<part)))
                    m.color=((m.color&0xfefefe)>>1)+((m.color&0xfcfcfc)>>2);
                construction_box(m,b->state==Y_FALL?addv(m.p,offset):m.p,b);
            }
        }
    }else{
        /* DS distant intact rooms use a shell and actual window plane.
           Entering their interaction range restores every authored member;
           a damaged bay always retains its exact surviving silhouette. */
#ifdef GH_DS_GPU
        cached_room(y,i,pass);
#else
        YardPlan plan=yard_plan(g->plan);
        int office=plan.kind==YP_OFFICE;
        if(pass==1||office)distant_window(g,b);
        box(b->p,b->r,0,0,plan.wall,office?YM_CONCRETE:YM_BRICK,b->p);
#endif
        distant_roof(y,i,0);
    }
}
#ifndef GH_DS_GPU
/* In the aerial view, eliminate internal faces of intact distant blocks.
   A single missing, rotated or misaligned room takes the ordinary path.
   No cache survives the frame, including after a hit or town change. */
static void aerial_blocks(const Yard *y){
    for(int k=0;k<y->buildingCount;k++){
        const Facade *g=&y->building[k];
        int n=g->end-g->first;
        if(g->width<=0||n<2||n%g->width||g->first<0||g->end>y->count)continue;
        const Piece *base=y->body+g->first;
        if(base->r.y!=1.5f||(g->side?base->r.z:base->r.x)!=1.5f)continue;
        int whole=1,seen=0;
        for(int i=g->first;i<g->end;i++){
            const Piece *b=y->body+i;
            int u=i-g->first;
            if(!room_band[i]||b->kind!=Y_ROOM||b->state!=Y_FIXED||b->broken||b->roll||b->tilt||
               yard_construction_partial(b)||b->r.x!=base->r.x||b->r.y!=base->r.y||b->r.z!=base->r.z||
               b->p.y!=base->p.y+3*(u/g->width)||b->p.x!=base->p.x+(g->side?0:3*(u%g->width))||
               b->p.z!=base->p.z+(g->side?3*(u%g->width):0)){whole=0;break;}
            seen|=room_band[i]!=255;
        }
        if(!whole||!seen)continue;
        if(render.limit-(int)render.stats.faces<12)break;
        YardPlan plan=yard_plan(g->plan);
        int office=plan.kind==YP_OFFICE;
        render.limit-=12;
        for(int i=g->first;i<g->end;i++){
            if(room_band[i]==1||(office&&room_band[i]==2))distant_window(g,y->body+i);
            room_band[i]=255;
        }
        render.limit+=12;
        const Vec span=mulv(subv(y->body[g->end-1].p,base->p),.5f);
        Vec p=addv(base->p,span);
        distant_roof(y,g->first,1);
        box(p,addv(base->r,span),0,0,plan.wall,office?YM_CONCRETE:YM_BRICK,base->p);
    }
}
#endif
static void rooms(const Yard *y,int pass){
    for(int i=0;i<y->count&&render.stats.faces<(unsigned)render.limit;i++)if(room_band[i]==pass&&i!=y->interior){
        /* Give damaged outlines their surviving panes and both landings
           before spending the remaining budget on studs and trim. */
        if(pass&&render.compact){
            const Piece *b=y->body+i;
            if(b->state!=Y_FIXED||b->broken||yard_construction_partial(b)){
                if(b->state!=Y_FALL&&b->state!=Y_FIXED)continue;
                const Facade *g=y->building+b->group;
                int slots[]={facing_pane(g,b),0,16};
                Vec offset=b->state==Y_FALL?subv(room_origin(g,i),b->p):(Vec){0};
                for(int k=0;k<3;k++){
                    int slot=slots[k];YardMember m;
                    if(!yard_member(g,b,i,slot,&m))continue;
                    if(b->memberDamage[slot]>128)m.color=((m.color&0xfefefe)>>1)+((m.color&0xfcfcfc)>>2);
                    construction_box(m,b->state==Y_FALL?addv(m.p,offset):m.p,b);
                }
                continue;
            }
        }
#ifdef GH_DS_GPU
        const MergedFacade *merged=merged_facade+y->body[i].group;
        if(pass>0&&merged->valid&&merged->first_visible>=0){
            if(i==merged->first_visible&&pass==merged->draw_pass){
                render.object_cache=Y_BODIES+y->body[i].group;render.object_slot=0;render.material_level=3;
                box(merged->p,merged->r,0,0,merged->color,YM_BRICK,merged->p);
                render.object_cache=-1;render.material_level=-1;
                distant_roof(y,i,1);
            }
            /* Window positions preserve each building's readable scale.
               Close interaction bays retain the full authored structure. */
            if(pass==1)merged_window(y,i);
            continue;
        }
#endif
        room(y,i,pass);
    }
}
#ifdef GH_DS_GPU
/* Bound all twelve tread tests before building any soft-float geometry.
   Centres are within 2.57 m along the run and 1.375 m vertically of
   mid-flight. The largest plane normal is 1.18 and a tread's Q7 radius
   is below 1.28 m. Six metres also covers the fixed-point rounding. */
static int flight_visible(const Facade *g,int floor){
    int center[]={fixed(g->x,7)-render.eye_fixed[0],floor*384+192-render.eye_fixed[1],
                  fixed(g->z,7)-render.eye_fixed[2]};
    if(!(g->width&1))center[g->side?2:0]+=192;
    return visible_fixed(center,6*128,105*128);
}
#endif
static void stairs(const Yard *y){
    for(int i=0;i<y->buildingCount&&render.stats.faces<(unsigned)render.limit;i++){
        const Facade *g=y->building+i;
        if(fabsf(g->x-y->eye.x)>22||fabsf(g->z-y->eye.z)>22)continue;
        int floor=(int)(y->eye.y/3);
        for(int f=floor-1;f<=floor+1;f++){
#ifdef GH_DS_GPU
            if(f<0||f>=g->standing-1||!flight_visible(g,f))continue;
#endif
            for(int step=0;step<12;step++){
                YardMember m;if(yard_stair(y,i,f,step,&m))member_box(m,m.p);
            }
        }
    }
}
static void population(const Yard *y){
    street_shadows.count=0;
    static const unsigned outfits[]={0x648c9c,0xc49169,0x779e76,0x926d9e,0xb2a66f};
    static const unsigned skins[]={0xe2b996,0xbc8966,0x946047,0x70483b};
    for(int i=0;i<y->people.count&&render.stats.faces<(unsigned)render.limit;i++){
        const YPerson *p=y->people.active+i;
        if(!visible(addv(p->p,(Vec){0,1,0}),(Vec){.7f,1,.7f},80))continue;
        Vec joints[Y_PEOPLE_JOINTS];yp_joints(y,p,joints);
        unsigned before=render.stats.faces;
        unsigned cloth=p->enemy?0x9e4c42:outfits[p->outfit%5],skin=skins[p->skin%4];
        if(!y->people.prefs.detail){
            ribbon(joints[YP_HIP],joints[YP_CHEST],.23f,cloth);
            ribbon(joints[YP_HIP],joints[YP_FOOT_A],.11f,0x334959);
            ribbon(joints[YP_HIP],joints[YP_FOOT_B],.11f,0x334959);
        }else for(int j=1;j<Y_PEOPLE_JOINTS;j++){
            float width=j==YP_CHEST?.20f:j==YP_HEAD?.14f:j==YP_KNEE_A||j==YP_KNEE_B?.10f:.075f;
            unsigned color=j==YP_HEAD||j==YP_HAND_A||j==YP_HAND_B?skin:j>=YP_KNEE_A?0x334959:cloth;
            ribbon(joints[yp_parent[j]],joints[j],width,color);
        }
        box(joints[YP_HEAD],(Vec){.14f,.16f,.13f},0,0,skin,YM_CONCRETE,(Vec){0});
        if(y->people.prefs.detail==2){
            box(addv(joints[YP_HEAD],(Vec){0,.13f,0}),(Vec){.15f,.06f,.14f},0,0,p->enemy?0x384252:0x493b35,YM_WOOD,(Vec){0});
            ribbon(joints[YP_SHOULDER_A],joints[YP_SHOULDER_B],.09f,p->enemy?0xe3b66c:0xc3c9ad);
            box(joints[YP_HAND_A],(Vec){.08f,.09f,.07f},0,0,skin,YM_CONCRETE,(Vec){0});
            box(joints[YP_HAND_B],(Vec){.08f,.09f,.07f},0,0,skin,YM_CONCRETE,(Vec){0});
        }
        if(render.stats.faces>before){
            render.stats.people++;
            if(street_shadows.count<STREET_SHADOWS&&p->state==YP_STANDING&&p->building<0&&
               p->p.y==0&&fabsf(p->p.x-render.eye.x)<22&&fabsf(p->p.z-render.eye.z)<22)
                street_shadows.indices[street_shadows.count++]=(uint8_t)i;
        }
    }
}
static const YFragment *selected_fragment(const Yard *y,int index,uint32_t serial){
    if((unsigned)index>=(unsigned)y->fragments.count||!serial)return NULL;
    const YFragment *f=y->fragments.body+index;
    return f->state&&f->serial==serial?f:NULL;
}
static void fragment_part(const YFragment *f,int index){
    if(!f||!f->state||render.stats.faces>=(unsigned)render.limit||
       fabsf(f->p.x-render.eye.x)>36||fabsf(f->p.z-render.eye.z)>36)return;
    YardMember member={.p=f->p,.r=f->r,.roll=f->roll,.tilt=f->tilt,.color=f->color,
        .material=f->material,.shape=f->shape,.restRoll=f->restRoll,.restTilt=f->restTilt};
    construction_box(member,(Vec){index*3.f,0,0},NULL);
}
static void fragment_parts(const Yard *y,int priority){
    const YFragment *held=selected_fragment(y,y->heldFragment,y->heldFragmentSerial);
    const YFragment *hook=selected_fragment(y,y->hookFragment,y->hookFragmentSerial);
    if(priority){
        fragment_part(held,y->heldFragment);
        if(hook!=held)fragment_part(hook,y->hookFragment);
        return;
    }
    for(int i=0;i<y->fragments.count&&render.stats.faces<(unsigned)render.limit;i++){
        const YFragment *f=y->fragments.body+i;
        if(f!=held&&f!=hook)fragment_part(f,i);
    }
}
static void fragments(const Yard *y){
    /* A thrown chair may have left its owner's visible room. Iterate the
       compact changed-part list so it remains visible and targetable. */
    for(unsigned i=0;i<y->furnitureChangedCount&&render.stats.faces<(unsigned)render.limit;i++){
        unsigned key=y->furnitureChanged[i];
        int owner=(int)(key/Y_FURNITURE_SLOTS),slot=(int)(key%Y_FURNITURE_SLOTS);
        if((unsigned)owner>=(unsigned)y->count)continue;
        int state=y->furnishings[owner][slot].state;
        if(state==Y_FIXED||state==Y_SPENT)continue;
        YardFurnishing f;if(!yard_furniture_at(y,owner,slot,&f))continue;
        unsigned before=render.stats.faces;
#ifdef GH_DS_GPU
        int stable=f.state==Y_REST||(f.state==Y_FALL&&
            ((y->furniturePendingStored[owner]&(UINT64_C(1)<<slot))||
             (y->body[owner].state!=Y_FALL&&y->body[owner].state!=Y_LOOSE)));
        render.object_cache=stable?Y_BODIES*3+(int)key:-1;render.object_slot=0;
#endif
        box(f.p,f.r,f.roll,f.tilt,f.color,f.material,f.anchor);
#ifdef GH_DS_GPU
        render.object_cache=-1;
#endif
        if(render.stats.faces>before)render.stats.furniture++;
    }
    fragment_parts(y,0);
    for(int i=0;i<Y_CHIPS&&render.stats.faces<(unsigned)render.limit;i++){
        const Chip *c=y->chips+i;if(c->life<=0)continue;
        box(c->p,(Vec){.055f,.055f,.055f},0,0,c->color,YM_CONCRETE,(Vec){0});
    }
}
typedef struct {const char *fixture,*room;} HudLabels;
static int can_grab_fragment(const Yard *y){
    return selected_fragment(y,y->targetFragment,y->targetFragmentSerial)&&y->targetDistance<=yard_grip_reach(y)&&
        !y->flying&&!y->charging&&fabsf(y->vy)<.5f;
}
static HudLabels hud_labels(const Yard *y){
    HudLabels labels={0};
    const YFragment *fragment=selected_fragment(y,y->targetFragment,y->targetFragmentSerial);
    if(fragment)labels.fixture=yard_construction_name(fragment->member,fragment->part);
    else if(y->targetPart>=0&&y->target>=0){
        YardFurnishing f;if(yard_furniture_at(y,y->target,y->targetPart,&f))labels.fixture=yard_furniture_name(f.fixture);
    }else if(y->targetLayer>=0&&y->targetMember>=0&&y->target>=0&&y->target<y->count){
        labels.fixture=yard_construction_name(y->targetMember,y->targetLayer);
    }
    if(y->interior>=0&&y->interior<y->count)labels.room=yard_room_name(y,y->interior);
    return labels;
}
#ifdef GH_DS_GPU
typedef struct {
    int job,score,chain,done,held,hook,interior,floor,persistence,guard,tools,charging,flying,power,stamina,diving;
    int heldFragment,hookFragment,story,canContinue;
    int hub,dispatch,talk,talkKind,talkVisible,hubLevels,hubMissions,hubSave;
    unsigned settings,charge,inflate,targetMode; /* Explicit word keeps the key free of pointer-alignment padding. */
    HudLabels labels;
} HudKey;
typedef struct {uint16_t *destination;int valid;HudKey key;} HudPage;
static HudPage hud_page[2];
static unsigned hud_next;
#endif
void yard_handheld_display_reset(void){
#ifdef GH_DS_GPU
    hud_page[0].valid=hud_page[1].valid=0;
#endif
}
static void hud_paint(uint16_t *dst,const Yard *y,HudLabels labels){
    if(yard_impact_active(y))return;
    char line[48];
    ghh_rect(dst,0,0,256,23,0x172639);ghh_text(dst,5,4,y->hub?"CITY HUB":ghh_jobs[y->job],0xffd18a,1);
    if(y->hub){
        snprintf(line,sizeof line,"%d/1001  %d/6",y->hubLevels,y->hubMissions);ghh_text(dst,145,4,line,0x91ead5,1);
    }else{snprintf(line,sizeof line,"%07d  X%d",y->score,y->chain);ghh_text(dst,177,4,line,0x91ead5,1);}
    ghh_text(dst,5,14,y->hub?(yard_hub_dispatch(y)?"Y DISPATCH: CAMPAIGN / STORY / JOBS":"FIND GOLD DISPATCH SIGN / Y TALK"):
        yard_can_continue(y)?(y->story==2?"CHECKPOINT EARNED - START CONTINUE":"JOB CLEARED - Y MENU / START CONTINUE"):
        y->done?"JOB CLEARED - Y / START JOBS":ghh_objectives[y->job],0xd7e5df,1);
    yard_handheld_hands(dst,y,render.low);
    int held=y->held>=0||selected_fragment(y,y->heldFragment,y->heldFragmentSerial);
    int hooked=y->hook>=0||selected_fragment(y,y->hookFragment,y->hookFragmentSerial);
    unsigned cross=held||hooked?0x78eed3:0xffeed4;
    ghh_rect(dst,119,95,5,1,cross);ghh_rect(dst,132,95,5,1,cross);
    ghh_rect(dst,127,87,1,5,cross);ghh_rect(dst,127,99,1,5,cross);
    if(labels.fixture){
        ghh_rect(dst,39,108,179,12,0x20344c);ghh_text(dst,45,111,labels.fixture,0xffd391,1);
    }
    if(labels.room){
        ghh_text(dst,5,28,labels.room,0xffe6ad,1);
        snprintf(line,sizeof line,"FLOOR %d",y->floor+1);ghh_text(dst,5,39,line,0xd4e3d5,1);
    }
    if(y->persistenceFull){ghh_rect(dst,4,123,248,24,0x342d40);ghh_text(dst,10,127,"THIS JOB'S TOWNS ARE FULL",0xffd28b,1);ghh_text(dst,10,138,"REBUILD OR PICK A NEW JOB TO TRAVEL",0xe4dfd1,1);}
    if(y->guardWarning>0){ghh_rect(dst,53,44,150,12,0x643d40);ghh_text(dst,59,47,"GUARDS ARE WATCHING YOU",0xffd199,1);}
    if(y->hub&&y->talkTicks>0){
        ghh_rect(dst,4,139,248,29,0x20344c);ghh_text(dst,10,143,yard_hub_name(y),0xffd391,1);
        ghh_text(dst,10,155,yard_hub_line(y),0xd7e5df,1);
    }
    if(!(y->settings&Y_HIDE_HINTS)){
        ghh_rect(dst,0,170,256,22,0x182a3b);
        const char *hint=y->hub?"Y TALK / DISPATCH   START OPTIONS":held?"RELEASE X TO THROW":hooked?"HOLD X TO CATCH":y->tools?(
            selected_fragment(y,y->targetFragment,y->targetFragmentSerial)?"HOLD X TO PULL / RELEASE TO THROW":
            yard_construction_target_layer(y)?"X PULL PART / B BREAK":"X PULL / B PULSE / Y JOBS"):
            can_grab_fragment(y)?"HOLD X TO GRAB / RELEASE TO THROW":
            y->charging?"HOLD X TO CHARGE - RELEASE TO FLY":y->flying?"PAD STEER / X AIR POWER OR DIVE":"A JUMP  B PUNCH  X SLING  Y JOBS";
        ghh_text(dst,5,175,hint,0xe0e8db,1);
        if(y->charge>0)ghh_rect(dst,5,186,(int)(246*y->charge),3,0x8aebd3);
        else{
            static const char *const powers[]={"BODY","BEANS","TOWEL","SPLAT","TURBO","QUAKE","BREAKER","BURP","AIR VALVE"};
            snprintf(line,sizeof line,"R %s   L SLOW   STAMINA %d",powers[clampi(y->power,0,8)],(int)y->stamina);
            ghh_text(dst,5,185,line,0xa9c9cc,1);
        }
    }
}
static void hud_direct(uint16_t *dst,const Yard *y){hud_paint(dst,y,hud_labels(y));}
#ifdef GH_DS_GPU
static void hud_cached(uint16_t *dst,const Yard *y){
    union {float f;unsigned u;} charge={y->charge},inflate={y->pose.inflate};
    HudKey key={.job=y->job,.score=y->score,.chain=y->chain,.done=y->done,.held=y->held,.hook=y->hook,
        .story=y->story,.canContinue=yard_can_continue(y),
        .heldFragment=!!selected_fragment(y,y->heldFragment,y->heldFragmentSerial),
        .hookFragment=!!selected_fragment(y,y->hookFragment,y->hookFragmentSerial),
        .hub=y->hub,.dispatch=yard_hub_dispatch(y),.talk=y->talk,.talkKind=y->talkKind,.talkVisible=y->talkTicks>0,
        .hubLevels=y->hubLevels,.hubMissions=y->hubMissions,.hubSave=y->hubSave,
        .targetMode=(selected_fragment(y,y->targetFragment,y->targetFragmentSerial)?2u:yard_construction_target_layer(y)?1u:0u)|
            (can_grab_fragment(y)?4u:0u)|(yard_impact_active(y)?8u:0u),
        .interior=y->interior,.floor=y->floor,.persistence=y->persistenceFull,.guard=y->guardWarning>0,
        .tools=y->tools,.charging=y->charging,.flying=y->flying,.power=y->power,.stamina=(int)y->stamina,
        .diving=y->flying?y->diving:0,.settings=y->settings,.charge=charge.u,
        .inflate=y->flying&&!(y->settings&Y_HIDE_MODEL)?inflate.u:0,.labels=hud_labels(y)};
    HudPage *page=hud_page;
    if(page->destination!=dst){
        page++;
        if(page->destination!=dst){page=hud_page+(hud_next++&1);page->destination=dst;page->valid=0;}
    }
    if(page->valid&&!memcmp(&page->key,&key,sizeof key))return;
    for(unsigned i=0;i<256*192/2;i++)((uint32_t *)dst)[i]=0;
    hud_direct(dst,y);page->key=key;page->valid=1;
}
#endif
void yard_handheld_draw(const Yard *y,uint16_t *dst,int low){
    uint32_t stage=render_clock();
    make_materials();
#ifdef GH_DS_GPU
    (void)low;
#elif defined(GH_HANDHELD_DS)
    low=1;
#endif
    if(y->board){yard_handheld_display_reset();memset(&render.stats,0,sizeof render.stats);ghh_draw_board(dst,y);return;}
#ifdef GH_DS_GPU
    render=(Render){.pixels=dst,.w=256,.h=192,.low=1,
        .bump=!(y->settings&Y_NO_BUMP),.limit=GH_DS_FACE_LIMIT,.material_level=-1,.object_cache=-1};
    if(!++object_stamp){memset(object_packet,0,sizeof object_packet);object_stamp=1;}
#else
    render=(Render){.pixels=low?small_image:dst,.w=low?128:256,.h=low?96:192,.low=low,
        .bump=!(y->settings&Y_NO_BUMP),.limit=low?1150:3400};
#endif
    render.stats.face_limit=(unsigned)render.limit;render.stats.width=(unsigned)render.w;render.stats.height=(unsigned)render.h;
    render.stats.scratch_bytes=sizeof normals+sizeof room_band+sizeof street_shadows+yard_handheld_hands_scratch()+YC_RENDER_ROTATION_BYTES;
#ifdef GH_DS_GPU
    render.stats.scratch_bytes+=sizeof box_axes_cache+sizeof far_packet+sizeof object_packet+sizeof object_stamp+sizeof room_shell_drawn+
        sizeof far_pose+sizeof merged_facade+sizeof hud_page+sizeof hud_next+gh_ds_gpu_scratch();
#endif
#ifndef GH_DS_GPU
    render.stats.scratch_bytes+=sizeof depth+sizeof small_image+sizeof pigment;
#endif
    render.lens=render.w*.82f;render.hx=render.w*.5f/render.lens;render.hy=render.h*.5f/render.lens;
    float cut=y->cutaway>0?clampf(fminf((yard_impact_duration(y)-y->cutaway)*2.8f,y->cutaway*1.8f),0,1):0;cut=cut*cut*(3-2*cut);
    float yaw,pitch;render.eye=yard_impact_view(y,cut,&yaw,&pitch);
    render.sy=sinf(yaw);render.cy=cosf(yaw);render.sp=sinf(pitch);render.cp=cosf(pitch);
    view_basis();
#ifdef GH_DS_GPU
    render.eye_fixed[0]=fixed(render.eye.x,7);render.eye_fixed[1]=fixed(render.eye.y,7);render.eye_fixed[2]=fixed(render.eye.z,7);
    for(int a=0;a<3;a++){
        int cell=render.eye_fixed[a]+96*64;cell=cell>=0?cell/(96*128):-((-cell+96*128-1)/(96*128));
        render.origin_fixed[a]=cell*(96*128);render.eye_relative[a]=render.eye_fixed[a]-render.origin_fixed[a];
    }
    for(int a=0;a<3;a++){
        render.view_fixed[a][0]=fixed(render.view[a].x,12);render.view_fixed[a][1]=fixed(render.view[a].y,12);render.view_fixed[a][2]=fixed(render.view[a].z,12);
    }
#endif
    unsigned top=y->job==Y_DOCKS?0x1d5365:y->job==Y_DAWN||y->job==Y_ARCADE?0x568fae:0x242b55;
    unsigned bottom=y->job==Y_DOCKS?0x92c6b6:y->job==Y_FOUNDRY?0xdd8d75:0xc4a797;
#ifdef GH_DS_GPU
    gh_ds_gpu_begin(render.view,render.eye_relative,top,bottom);
#else
    memset(depth,0,(size_t)render.w*render.h*sizeof *depth);
    for(int row=0;row<render.h;row++){
        unsigned rr=((top>>16)*(render.h-row)+(bottom>>16)*row)/(unsigned)render.h;
        unsigned gg=(((top>>8)&255)*(render.h-row)+((bottom>>8)&255)*row)/(unsigned)render.h;
        unsigned bb=((top&255)*(render.h-row)+(bottom&255)*row)/(unsigned)render.h;
        uint16_t c=ghh_rgb((rr<<16)|(gg<<8)|bb);
        for(int x=0;x<render.w;x++)render.pixels[row*render.w+x]=c;
    }
#endif
    classify_rooms(y);
    uint32_t now=render_clock();render.stats.stages[0]=now-stage;stage=now;
    /* A carried or reeled-in part must reach the GPU before nearby rooms
       and background debris consume the unchanged scene face budget. */
    fragment_parts(y,1);
    if(y->hub){
        box((Vec){0,.95f,-10},(Vec){.07f,.95f,.07f},0,0,0x36495a,YM_STEEL,(Vec){0});
        box((Vec){0,2.35f,-10},(Vec){.94f,.46f,.10f},0,0,0xffca61,YM_STEEL,(Vec){0});
        for(int letter=0;letter<8;letter++)for(int row=0;row<5;row++){
            unsigned bits=yard_dispatch_row(letter,row);
            for(int col=0;col<3;){
                if(!(bits&(4u>>col))){col++;continue;}
                int first=col++;while(col<3&&(bits&(4u>>col)))col++;
                box((Vec){-.75f+letter*.2f+(first+col-1)*.025f,2.49f-row*.07f,-10.12f},
                    (Vec){(col-first)*.025f,.035f,.012f},0,0,0x172639,YM_STEEL,(Vec){0});
            }
        }
    }
    /* A collapsing tower can fill the entire draw list with loose
       fittings. Keep room for moving actors, a solid street and the
       skyline, under exactly the same geometry cap. Held pieces and
       the current interior retain the first draw slots. */
    const int budget=render.limit;
    render.limit=budget-(render.low?680:1080);
    if(y->interior>=0&&y->interior<y->count&&room_band[y->interior]==0)room(y,y->interior,0);
    stairs(y);rooms(y,0);now=render_clock();render.stats.stages[1]=now-stage;stage=now;
    render.limit=budget-(render.low?620:900);
    fragments(y);now=render_clock();render.stats.fragments_ticks=now-stage;
    render.limit=budget-(render.low?540:780);
    uint32_t part=now;population(y);now=render_clock();render.stats.population_ticks=now-part;
    render.limit=budget-(render.low?460:660);
    part=now;objects(y);now=render_clock();render.stats.objects_ticks=now-part;
    render.stats.stages[2]=now-stage;stage=now;
    render.limit=budget;
#ifndef GH_DS_GPU
    render.limit-=9;
#endif
    ground(y);now=render_clock();render.stats.stages[3]=now-stage;stage=now;
    render.compact=render.stats.faces>(unsigned)budget/2;
    if(render.has_moving_shells)moving_shells(y);
#ifndef GH_DS_GPU
    if(render.eye.y>24&&render.sp<-.25f){
        render.compact=1;
        aerial_blocks(y);
    }
#endif
    rooms(y,1);rooms(y,2);
    if(render.compact){
        for(int i=0;i<y->count&&render.stats.faces<(unsigned)render.limit;i++){
            if((room_band[i]!=1&&room_band[i]!=2)||i==y->interior)continue;
            const Piece *b=y->body+i;
            if(b->state!=Y_FIXED||b->broken||yard_construction_partial(b))room(y,i,room_band[i]);
        }
    }
#ifndef GH_DS_GPU
    render.limit=budget;pavement(y);
#endif
    now=render_clock();render.stats.stages[4]=now-stage;stage=now;
#ifdef GH_DS_GPU
    hud_cached(dst,y);
#else
    if(low)for(int row=0;row<96;row++)for(int x=0;x<128;x++){
        uint16_t c=small_image[row*128+x];int off=row*512+x*2;
        dst[off]=dst[off+1]=dst[off+256]=dst[off+257]=c;
    }
    hud_direct(dst,y);
#endif
#ifdef GH_DS_GPU
    gh_ds_gpu_end();GhDsGpuStats hardware=gh_ds_gpu_stats();
    render.stats.hardware_vertices=hardware.vertices;render.stats.hardware_polygons=hardware.polygons;
    render.stats.hardware_overflow=hardware.overflow;
#endif
    render.stats.stages[5]=render_clock()-stage;
}
GhYardRenderStats yard_handheld_stats(void){return render.stats;}
