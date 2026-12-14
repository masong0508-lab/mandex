/* Native handheld perspective rasterizer. Geometry and simulation identities
   are shared with Dreamcast; there is no browser runtime or copied engine.
   Near/frustum clipping precedes projection, and reciprocal depth is tested
   for every sample, including articulated people and loose furniture. */
#include "yard_render.h"
#include "yard_ui.h"
#include <math.h>
#include <string.h>
#include <limits.h>

enum { TILE=32,TEXELS=TILE*TILE,NORMAL_TEXELS=1024+256+64+16,MATERIALS=7 };
#ifdef GH_HANDHELD_DS
enum { MAX_PIXELS=128*96 };
#else
enum { MAX_PIXELS=256*192 };
#endif
typedef struct { int8_t u,v,n;uint8_t tone; } Normal;
static Normal normals[MATERIALS][NORMAL_TEXELS];
static uint16_t depth[MAX_PIXELS],small_image[128*96];
typedef struct { float x,y,z,u,v; } Vertex;
typedef struct { float x,y,q,uq,vq; } Projected;
typedef struct {
    uint16_t *pixels;
    int w,h,low,bump,limit;
    float lens,hx,hy,sy,cy,sp,cp;
    Vec eye;
    GhYardRenderStats stats;
} Render;
static Render render;
static int material_ready;
static float clampf(float x,float a,float b){return x<a?a:x>b?b:x;}
static int clampi(int x,int a,int b){return x<a?a:x>b?b:x;}
static Vec addv(Vec a,Vec b){return (Vec){a.x+b.x,a.y+b.y,a.z+b.z};}
static Vec subv(Vec a,Vec b){return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static Vec mulv(Vec a,float k){return (Vec){a.x*k,a.y*k,a.z*k};}
static float dotv(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static Vec camera(Vec p){
    p=subv(p,render.eye);
    float z=render.sy*p.x+render.cy*p.z;
    return (Vec){render.cy*p.x-render.sy*p.z,render.cp*p.y-render.sp*z,
        render.sp*p.y+render.cp*z};
}
static Vec local_rotate(Vec p,float sr,float cr,float st,float ct){
    float x=p.x*cr-p.y*sr,y=p.x*sr+p.y*cr;
    return (Vec){x,y*ct-p.z*st,p.z*ct+y*st};
}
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
    int q0,qx,qy;
    float u0,ux,uy,v0,vx,vy;
    int material,lu,lv,ln,flat;
    uint16_t palette[16];
} Paint;
/* UV perspective correction is performed at both ends of each eight pixel
   block. The inner loop uses integer normal/light dot products and a palette.
   UVs are local to the rigid object, so the grooves travel with a throw. */
static void span(int y,int first,int end,const Paint *p){
    if(first<0)first=0;
    if(end>render.w)end=render.w;
    if(first>=end)return;
    int q=p->q0+p->qx*first+p->qy*y;
    float uq=p->u0+p->ux*first+p->uy*y,vq=p->v0+p->vx*first+p->vy*y;
    unsigned offset=(unsigned)y*render.w+(unsigned)first;
    while(first<end){
        int count=end-first;if(count>8)count=8;
        int qend=q+p->qx*count;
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
            unsigned z=(unsigned)(q>0?q>>8:0);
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
    int ds=(int)(short_step*65536),dl=(int)(long_step*65536);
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
    Paint p={(int)((a.q+qx*(.5f-a.x)+qy*(.5f-a.y))*256),(int)(qx*256),(int)(qy*256),
        a.uq+ux*(.5f-a.x)+uy*(.5f-a.y),ux,uy,
        a.vq+vx*(.5f-a.x)+vy*(.5f-a.y),vx,vy,
        clampi(material,0,MATERIALS-1),lu,lv,ln,clampi(6+(127*ln>>10),2,15),{0}};
    for(unsigned i=0;i<16;i++){
        unsigned gain=55+14*i;
        unsigned rr=((color>>16)&255)*gain/255,gg=((color>>8)&255)*gain/255,bb=(color&255)*gain/255;
        if(rr>255)rr=255;
        if(gg>255)gg=255;
        if(bb>255)bb=255;
        p.palette[i]=ghh_rgb((rr<<16)|(gg<<8)|bb);
    }
    if(b.y<a.y){Projected t=a;a=b;b=t;}if(c.y<a.y){Projected t=a;a=c;c=t;}if(c.y<b.y){Projected t=b;b=c;c=t;}
    edge_half(a,b,a,c,&p);edge_half(b,c,a,c,&p);render.stats.triangles++;
}
static void polygon(Vertex *v,int count,unsigned color,int material,Vec tangent,Vec bitangent,Vec normal){
    if(render.stats.faces>=(unsigned)render.limit)return;
    Vertex work[2][12];memcpy(work[0],v,(size_t)count*sizeof *v);int src=0;
    for(int plane=0;plane<5;plane++){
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
    static const Vec light={-.49f,.78f,-.39f};
    int lu=(int)(dotv(tangent,light)*127),lv=(int)(dotv(bitangent,light)*127),ln=(int)(dotv(normal,light)*127);
    Projected projected[12];
    for(int i=0;i<count;i++){
        Vertex p=work[src][i];float q=1/p.z;
        projected[i]=(Projected){render.w*.5f+render.lens*p.x*q,
            render.h*.5f-render.lens*p.y*q,8192*q,p.u*8192*q,p.v*8192*q};
    }
    for(int i=1;i+1<count;i++)triangle(projected[0],projected[i],projected[i+1],color,material,lu,lv,ln);
    render.stats.faces++;
}
static int visible(Vec p,Vec r,float far){
    Vec c=camera(p);float radius=r.x+r.y+r.z;
    return c.z+radius>.18f&&c.z-radius<far&&fabsf(c.x)-radius<c.z*render.hx&&fabsf(c.y)-radius<c.z*render.hy;
}
static void box(Vec p,Vec r,float roll,float tilt,unsigned color,int material,Vec anchor){
    if(render.stats.faces>=(unsigned)render.limit||!visible(p,r,render.low?105:155))return;
    float sr=roll?sinf(roll):0,cr=roll?cosf(roll):1,st=tilt?sinf(tilt):0,ct=tilt?cosf(tilt):1;
    Vec axis[3]={local_rotate((Vec){1,0,0},sr,cr,st,ct),local_rotate((Vec){0,1,0},sr,cr,st,ct),
        local_rotate((Vec){0,0,1},sr,cr,st,ct)};
    Vec points[8];
    for(int i=0;i<8;i++)points[i]=camera(addv(p,local_rotate((Vec){i&1?r.x:-r.x,i&2?r.y:-r.y,i&4?r.z:-r.z},sr,cr,st,ct)));
    static const uint8_t faces[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
    float extent[]={r.x,r.y,r.z};Vec toward=subv(render.eye,p);
    int uoff=((int)(anchor.x*9+anchor.z*3))&31,voff=((int)(anchor.y*7+anchor.z*5))&31;
    for(int f=0;f<6;f++){
        int a=f/2;Vec normal=mulv(axis[a],f&1?1:-1);
        if(dotv(normal,toward)<=extent[a])continue;
        int ua=a==0?2:0,va=a==1?2:1;
        Vertex v[4];
        for(int k=0;k<4;k++){
            int index=faces[f][k];Vec c=points[index];
            float u=(index&(1<<ua)?extent[ua]:-extent[ua])*20+uoff;
            float w=(index&(1<<va)?extent[va]:-extent[va])*20+voff;
            v[k]=(Vertex){c.x,c.y,c.z,u,w};
        }
        polygon(v,4,color,material,axis[ua],axis[va],normal);
    }
    render.stats.boxes++;
}
static void member_box(YardMember m,Vec anchor){box(m.p,m.r,0,0,m.color,m.material,anchor);}
static void ribbon(Vec from,Vec to,float width,unsigned color){
    Vec a=camera(from),b=camera(to);float dx=b.x-a.x,dy=b.y-a.y;
    float length=sqrtf(dx*dx+dy*dy);if(length<.001f)return;
    float ox=dy*width/length,oy=-dx*width/length;
    Vertex v[]={{a.x-ox,a.y-oy,a.z,0,0},{a.x+ox,a.y+oy,a.z,1,0},
        {b.x+ox,b.y+oy,b.z,1,1},{b.x-ox,b.y-oy,b.z,0,1}};
    polygon(v,4,color,YM_CONCRETE,(Vec){1,0,0},(Vec){0,1,0},(Vec){0,1,0});
}
static void ground(const Yard *y){
    int cell_x=yard_cell(y->eye.x),cell_z=yard_cell(y->eye.z-4);
    float x=cell_x*96.f,z=cell_z*96.f+4;
    box((Vec){y->eye.x,-.3f,y->eye.z},(Vec){180,.25f,180},0,0,0x53645e,YM_STONE,(Vec){0});
    box((Vec){x,-.035f,y->eye.z},(Vec){9,.035f,180},0,0,0x465665,YM_CONCRETE,(Vec){0});
    box((Vec){y->eye.x,-.028f,z},(Vec){180,.035f,7},0,0,0x485662,YM_CONCRETE,(Vec){0});
    for(int side=-1;side<=1;side+=2){
        box((Vec){x+side*10,.08f,y->eye.z},(Vec){.6f,.08f,110},0,0,0xaab1a7,YM_TILE,(Vec){0});
        box((Vec){y->eye.x,.06f,z+side*8},(Vec){110,.06f,.6f},0,0,0xadb5aa,YM_TILE,(Vec){0});
    }
    int start=(int)floorf(y->eye.z/7)-7;
    for(int i=start;i<start+20;i++)box((Vec){x,.015f,i*7.f},(Vec){.10f,.025f,1.4f},0,0,0xf5cb83,YM_CONCRETE,(Vec){0});
    for(int i=0;i<Y_LAMPS;i++){
        Vec base=yard_lamp(i);float a=y->lamp[i];
        if(!visible(addv(base,(Vec){0,3,0}),(Vec){.5f,3,.5f},80))continue;
        float s=sinf(a),c=cosf(a);
        box(addv(base,(Vec){s*2.1f,c*2.1f,0}),(Vec){.09f,2.1f,.09f},-a,0,0x7c8a93,YM_STEEL,base);
        box(addv(base,(Vec){s*4.25f,c*4.25f,0}),(Vec){.3f,.2f,.3f},-a,0,0xffd487,YM_GLASS,base);
    }
}
static void vehicle(const Piece *b,int index){
    Vec anchor={(float)(index*3),0,0};
    box(b->p,b->r,b->roll,b->tilt,b->color,YM_STEEL,anchor);
    if(!visible(b->p,b->r,55))return;
    int train=b->kind==Y_TRAM||b->kind==Y_FREIGHT||b->kind==Y_PARKED_TRAM;
    float sr=sinf(b->roll),cr=cosf(b->roll),st=sinf(b->tilt),ct=cosf(b->tilt);
    if(train){
        for(int s=-1;s<=1;s+=2)for(int w=0;w<4;w++){
            Vec off={(w-1.5f)*1.85f,.25f,s*(b->r.z+.025f)};
            box(addv(b->p,local_rotate(off,sr,cr,st,ct)),(Vec){.67f,.65f,.035f},b->roll,b->tilt,
                0x91c4d0,YM_GLASS,anchor);
        }
        for(int s=-1;s<=1;s+=2)for(int w=-1;w<=1;w+=2)
            box(addv(b->p,local_rotate((Vec){w*b->r.x*.62f,-b->r.y,s*b->r.z*.77f},sr,cr,st,ct)),
                (Vec){.46f,.30f,.21f},b->roll,b->tilt,0x283747,YM_STEEL,anchor);
    }else{
        box(addv(b->p,local_rotate((Vec){0,.68f,-.40f},sr,cr,st,ct)),(Vec){.83f,.43f,.92f},b->roll,b->tilt,
            0x9dc8d2,YM_GLASS,anchor);
        for(int s=-1;s<=1;s+=2)for(int z=-1;z<=1;z+=2)
            box(addv(b->p,local_rotate((Vec){s*.94f,-.5f,z*1.36f},sr,cr,st,ct)),(Vec){.21f,.36f,.36f},
                b->roll,b->tilt,0x28303a,YM_STEEL,anchor);
    }
}
static void objects(const Yard *y){
    for(int i=y->bridge;i<y->count;i++){
        const Piece *b=y->body+i;if(b->kind==Y_ROOM||b->state==Y_SPENT)continue;
        if(!visible(b->p,b->r,130))continue;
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
}
static void rooms(const Yard *y,int pass){
    float near_limit=render.low?12.f:19.f,detail_limit=render.low?30.f:52.f;
    for(int i=0;i<y->count;i++){
        const Piece *b=y->body+i;if(b->kind!=Y_ROOM||b->state==Y_SPENT)continue;
        float dx=b->p.x-y->eye.x,dy=b->p.y-y->eye.y,dz=b->p.z-y->eye.z;
        float distance=dx*dx+dy*dy+dz*dz;
        int band=distance<near_limit*near_limit?0:distance<detail_limit*detail_limit?1:2;
        if(band!=pass||!visible(b->p,b->r,render.low?96:144))continue;
        const Facade *g=y->building+b->group;
        if(b->state!=Y_FIXED){
            if(b->broken!=((1u<<Y_MEMBER_COUNT)-1))box(b->p,b->r,b->roll,b->tilt,b->color,b->material,(Vec){i*2.f,0,0});
        }else if(pass<2){
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                YardMember m;if(yard_member(g,b,i,slot,&m))member_box(m,m.p);
            }
        }else{
            /* Far bays retain their actual missing members. An intact bay
               may use one box; damaged bays keep their structural silhouette. */
            if(!b->broken)box(b->p,b->r,0,0,yard_plan(g->plan).wall,YM_BRICK,b->p);
            else for(int slot=0;slot<7;slot++){YardMember m;if(yard_member(g,b,i,slot,&m))member_box(m,m.p);}
        }
        if(pass==0){
            YardFurnishing parts[Y_FURNITURE_SLOTS];int n=yard_furnishings(y,i,parts);
            for(int part=0;part<n;part++){
                const YardFurnishing *f=parts+part;if(f->state!=Y_FIXED)continue;
                if(!visible(f->p,f->r,near_limit+12))continue;
                unsigned before=render.stats.faces;
                box(f->p,f->r,f->roll,f->tilt,f->color,f->material,f->anchor);
                if(render.stats.faces>before)render.stats.furniture++;
            }
        }
    }
}
static void stairs(const Yard *y){
    for(int i=0;i<y->buildingCount;i++){
        const Facade *g=y->building+i;
        if(fabsf(g->x-y->eye.x)>22||fabsf(g->z-y->eye.z)>22)continue;
        int floor=(int)(y->eye.y/3);
        for(int f=floor-1;f<=floor+1;f++)for(int step=0;step<12;step++){
            YardMember m;if(yard_stair(y,i,f,step,&m))member_box(m,m.p);
        }
    }
}
static void population(const Yard *y){
    static const unsigned outfits[]={0x648c9c,0xc49169,0x779e76,0x926d9e,0xb2a66f};
    static const unsigned skins[]={0xe2b996,0xbc8966,0x946047,0x70483b};
    for(int i=0;i<y->people.count;i++){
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
        if(render.stats.faces>before)render.stats.people++;
    }
}
static void fragments(const Yard *y){
    /* A thrown chair may have left its owner's visible room. Iterate the
       compact changed-part list so it remains visible and targetable. */
    for(unsigned i=0;i<y->furnitureChangedCount;i++){
        unsigned key=y->furnitureChanged[i];YardFurnishing f;
        if(!yard_furniture_at(y,(int)(key/Y_FURNITURE_SLOTS),(int)(key%Y_FURNITURE_SLOTS),&f)||
           f.state==Y_FIXED||f.state==Y_SPENT)continue;
        unsigned before=render.stats.faces;
        box(f.p,f.r,f.roll,f.tilt,f.color,f.material,f.anchor);
        if(render.stats.faces>before)render.stats.furniture++;
    }
    for(int i=0;i<y->fragments.count;i++){
        const YFragment *f=y->fragments.body+i;
        if(fabsf(f->p.x-y->eye.x)>36||fabsf(f->p.z-y->eye.z)>36)continue;
        box(f->p,f->r,f->roll,f->tilt,f->color,f->material,(Vec){i*3.f,0,0});
    }
    for(int i=0;i<Y_CHIPS;i++){
        const Chip *c=y->chips+i;if(c->life<=0)continue;
        box(c->p,(Vec){.055f,.055f,.055f},0,0,c->color,YM_CONCRETE,(Vec){0});
    }
}
/* The exact shared sculpted hands and airborne body are projected into a
   small foreground viewport. All platform editions use the same poses. */
#include "../core/sling_hands.h"
static float model_x,model_y,model_scale;
static uint16_t *model_destination;
static void screen_triangle(SlingPoint a,SlingPoint b,SlingPoint c,unsigned color){
    int ax=(int)(model_x+a.x*model_scale),ay=(int)(model_y-a.y*model_scale);
    int bx=(int)(model_x+b.x*model_scale),by=(int)(model_y-b.y*model_scale);
    int cx=(int)(model_x+c.x*model_scale),cy=(int)(model_y-c.y*model_scale);
    int miny=clampi(ay<by?(ay<cy?ay:cy):(by<cy?by:cy),0,191);
    int maxy=clampi(ay>by?(ay>cy?ay:cy):(by>cy?by:cy),0,191);
    uint16_t ink=ghh_rgb(color);
    for(int y=miny;y<=maxy;y++){
        int xs[3],n=0,xx[]={ax,bx,cx},yy[]={ay,by,cy};
        for(int e=0;e<3;e++){
            int j=(e+1)%3;
            if((yy[e]<=y&&yy[j]>y)||(yy[j]<=y&&yy[e]>y))xs[n++]=xx[e]+(xx[j]-xx[e])*(y-yy[e])/(yy[j]-yy[e]);
        }
        if(n<2)continue;
        int lo=xs[0]<xs[1]?xs[0]:xs[1],hi=xs[0]>xs[1]?xs[0]:xs[1];
        lo=clampi(lo,0,255);hi=clampi(hi,0,255);
        for(int x=lo;x<=hi;x++)model_destination[y*256+x]=ink;
    }
}
static inline void sling_quad(SlingPoint a,SlingPoint b,SlingPoint c,SlingPoint d,unsigned rgb){
    screen_triangle(a,b,c,rgb);screen_triangle(c,b,d,rgb);
}
static void hud(uint16_t *dst,const Yard *y){
    char line[48];
    ghh_rect(dst,0,0,256,23,0x172639);ghh_text(dst,5,4,ghh_jobs[y->job],0xffd18a,1);
    snprintf(line,sizeof line,"%07d  X%d",y->score,y->chain);ghh_text(dst,177,4,line,0x91ead5,1);
    ghh_text(dst,5,14,y->done?"JOB CLEARED - Y MENU / START NEXT":ghh_objectives[y->job],0xd7e5df,1);
    model_destination=dst;
    if(y->tools){
        ghh_rect(dst,180,145,12,47,0x477f89);ghh_rect(dst,175,141,22,7,0xd1dad1);
        for(int i=0;i<3;i++)ghh_rect(dst,175+i*9,123,4,21,0xd2e7dc);
    }else{
        model_x=128;model_y=111;model_scale=.67f;
        float reach=y->fist>0?sinf((.28f-y->fist)*11.2f)*.7f:y->charge*.35f;
        sling_hands(&y->pose,reach,0x3b8c8b,render.low,4.f/3);
        if(y->flying&&!(y->settings&Y_HIDE_MODEL)){
            model_x=227;model_y=137;model_scale=.62f;
            sling_model(&y->pose,y->charge,y->diving,0x3b8c8b,render.low);
        }
    }
    unsigned cross=y->held>=0||y->hook>=0?0x78eed3:0xffeed4;
    ghh_rect(dst,119,95,5,1,cross);ghh_rect(dst,132,95,5,1,cross);
    ghh_rect(dst,127,87,1,5,cross);ghh_rect(dst,127,99,1,5,cross);
    if(y->targetPart>=0&&y->target>=0){
        YardFurnishing f;
        if(yard_furniture_at(y,y->target,y->targetPart,&f)){
            ghh_rect(dst,39,108,179,12,0x20344c);ghh_text(dst,45,111,yard_furniture_name(f.fixture),0xffd391,1);
        }
    }
    if(y->interior>=0&&y->interior<y->count){
        ghh_text(dst,5,28,yard_room_name(y,y->interior),0xffe6ad,1);
        snprintf(line,sizeof line,"FLOOR %d",y->floor+1);ghh_text(dst,5,39,line,0xd4e3d5,1);
    }
    if(y->persistenceFull){ghh_rect(dst,4,123,248,24,0x342d40);ghh_text(dst,10,127,"THIS JOB'S TOWNS ARE FULL",0xffd28b,1);ghh_text(dst,10,138,"REBUILD OR PICK A NEW JOB TO TRAVEL",0xe4dfd1,1);}
    if(y->guardWarning>0){ghh_rect(dst,53,44,150,12,0x643d40);ghh_text(dst,59,47,"GUARDS ARE WATCHING YOU",0xffd199,1);}
    if(!(y->settings&Y_HIDE_HINTS)){
        ghh_rect(dst,0,170,256,22,0x182a3b);
        const char *hint=y->tools?(y->held>=0?"RELEASE X TO THROW":y->hook>=0?"HOLD X - WINCHING":"X PULL / B PULSE / Y JOBS"):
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
void yard_handheld_draw(const Yard *y,uint16_t *dst,int low){
    make_materials();
#ifdef GH_HANDHELD_DS
    low=1;
#endif
    if(y->board){memset(&render.stats,0,sizeof render.stats);ghh_draw_board(dst,y);return;}
    render=(Render){.pixels=low?small_image:dst,.w=low?128:256,.h=low?96:192,.low=low,
        .bump=!(y->settings&Y_NO_BUMP),.limit=low?1150:3400};
    render.stats.face_limit=(unsigned)render.limit;render.stats.width=(unsigned)render.w;render.stats.height=(unsigned)render.h;
    render.stats.scratch_bytes=sizeof normals+sizeof depth+sizeof small_image;
    render.lens=render.w*.82f;render.hx=render.w*.5f/render.lens;render.hy=render.h*.5f/render.lens;
    float cut=y->cutaway>0?clampf(fminf((3.1f-y->cutaway)*2.8f,y->cutaway*1.8f),0,1):0;cut=cut*cut*(3-2*cut);
    float yaw=y->yaw*(1-cut),pitch=y->pitch*(1-cut)+.24f*cut;
    render.sy=sinf(yaw);render.cy=cosf(yaw);render.sp=sinf(pitch);render.cp=cosf(pitch);
    render.eye=(Vec){y->eye.x*(1-.55f*cut),y->eye.y+4.3f*cut,y->eye.z-16*cut};
    memset(depth,0,(size_t)render.w*render.h*sizeof *depth);
    unsigned top=y->job==Y_DOCKS?0x1d5365:y->job==Y_DAWN||y->job==Y_ARCADE?0x568fae:0x242b55;
    unsigned bottom=y->job==Y_DOCKS?0x92c6b6:y->job==Y_FOUNDRY?0xdd8d75:0xc4a797;
    for(int row=0;row<render.h;row++){
        unsigned rr=((top>>16)*(render.h-row)+(bottom>>16)*row)/(unsigned)render.h;
        unsigned gg=(((top>>8)&255)*(render.h-row)+((bottom>>8)&255)*row)/(unsigned)render.h;
        unsigned bb=((top&255)*(render.h-row)+(bottom&255)*row)/(unsigned)render.h;
        uint16_t c=ghh_rgb((rr<<16)|(gg<<8)|bb);
        for(int x=0;x<render.w;x++)render.pixels[row*render.w+x]=c;
    }
    ground(y);objects(y);rooms(y,0);stairs(y);population(y);fragments(y);rooms(y,1);rooms(y,2);
    if(low)for(int row=0;row<96;row++)for(int x=0;x<128;x++){
        uint16_t c=small_image[row*128+x];int off=row*512+x*2;
        dst[off]=dst[off+1]=dst[off+256]=dst[off+257]=c;
    }
    hud(dst,y);
}
GhYardRenderStats yard_handheld_stats(void){return render.stats;}
