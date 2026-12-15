/* Opaque streets and a bounded translucent dust list. The texture atlas is resident
   across jobs. Generate its lettering with the campaign's own font. */
#include <kos.h>
#include <math.h>
#include <stdio.h>
#include "yard.h"
#include "../core/campaign.h"
#include "yard_construction.h"
#include "yard_furniture_view.h"
#include "../core/scene_text.h"

enum { WHITE, WINDOW, DARK, STORE, VAN, CARGO, PIER, FREIGHT, TRAM, EXPRESS, ROAD, CROWN, DEPOT, FOUNDRY, SKYLINE, STONE, LANTERN, GLASS, OPEN_BAY, BRICK, PLATE, WOOD, TILE, CONCRETE };
enum { INK3=0x10192c, GOLD3=0xffca61, MINT3=0x64fff0, PAPER3=0xfff6de };
typedef struct { int x,y,w,h; } Tile;
static const Tile tile[]={
    {0,0,1,1},{64,0,64,64},{128,0,64,64},{192,0,64,64},
    {0,64,64,64},{64,64,64,64},{128,64,64,32},{192,64,64,32},
    {0,128,128,40},{128,128,128,40},{0,192,256,64},{0,12,64,12},{0,28,64,12},{0,42,64,12},{2,2,60,9},{0,55,64,9},{0,24,16,4},{128,96,64,32},{192,96,64,32},{0,0,1,1},{0,0,1,1},{0,0,1,1},{0,0,1,1},{0,0,1,1}
};
typedef struct { float l,r,t,b; } UV;
static UV coords[sizeof tile/sizeof *tile];
static _Alignas(32) uint16_t atlas[256*256];
static pvr_poly_hdr_t header,dustHeader;
static pvr_ptr_t texture;
static uint16_t rgb(unsigned c){return 0x8000|((c>>9)&0x7c00)|((c>>6)&0x3e0)|((c>>3)&31);}
static void paint(int x,int y,int w,int h,unsigned color){
    uint16_t c=rgb(color);
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)atlas[256*j+i]=c;
}
/* Ten material profiles in one twiddled PowerVR bump texture.
   S (high byte) is elevation, R (low byte) is the tangent azimuth.
   Reuse the staging atlas once the colour upload is complete. */
static pvr_ptr_t bumpTexture;
static pvr_poly_hdr_t bumpHeader;
static unsigned spread6(unsigned v){
    v=(v|(v<<4))&0x0f0f;
    v=(v|(v<<2))&0x3333;
    return (v|(v<<1))&0x5555;
}
enum { B_WINDOW, B_GLASS, B_BRICK, B_CARGO, B_STONE, B_STEEL, B_ROAD,
       B_WOOD, B_TILE, B_CONCRETE, B_COUNT, B_TEXTURE_SIZE=256 };
static const Tile bumpTile[B_COUNT]={
    {0,0,64,64},{64,0,64,32},{64,32,64,32},{0,64,64,64},
    {64,64,64,16},{64,80,64,16},{64,96,64,32},
    {128,0,64,32},{128,32,64,32},{128,64,64,32}
};
static int surface_height(int mat,int x,int y){
    Tile t=bumpTile[mat];
    x&=t.w-1;y&=t.h-1;
    switch(mat){
    case B_WINDOW:
        if(y<8 || y>=54)return y<5 || (y>=54 && y<58)?6:2;
        if(x>=5 && x<59 && y>=12){
            int u=x-8,v=y-15;
            return u<0 || v<0 || u>=47 || v>=35 || u%25>=22 || v%18==17?6:1;
        }
        return y%6==0 || (x+((y/6)&1)*8)%16==2?0:4;
    case B_GLASS:
        /* One mullion per painted frame. The reflected skyline is flat. */
        return x%21<2 || x%21>=20 || y<3 || y==9 || y>=25?6:1;
    case B_BRICK:{
        int u=(x+(y&8))&15,v=y&7;
        if(!u || !v)return 0;
        return u==1 || u==15 || v==1 || v==7?3:5;
    }
    case B_CARGO:
        if(x<4 || x>59 || y<3 || y>60)return 1;
        if(x>=16 && x<48 && y>=14 && y<49)return 5;
        return (x-4)%9>=2 && (x-4)%9<5?1:5;
    case B_STONE:
        return x%12==0 || !y?1:5;
    case B_STEEL:
        if(y<=1 || y>=14 || x%32<2)return 1;
        return (y==4 || y==11) && (x%32==5 || x%32==28)?6:4;
    case B_WOOD:
        /* Joined boards with a broad, continuous grain ridge. */
        if((y&15)<2 || ((x+((y>>4)&1)*24)&63)<2)return 1;
        return ((x+y/4)&15)<2?4:5;
    case B_TILE:
        if((x&15)<2 || (y&15)<2)return 1;
        return (x&15)==2 || (x&15)==15 || (y&15)==2 || (y&15)==15?3:5;
    case B_CONCRETE:
        if(x<2 || y<2)return 1;
        return ((x==6 || x==57) && (y==6 || y==25))?2:4;
    default:{
        /* Shallow waves with continuous crests, no random per-pixel grit. */
        int wave=(y+(x<32?x:63-x)/8)&15;
        return wave<3?2:wave<6?3:wave<9?5:wave<12?4:3;
    }
    }
}
static void make_bump(void){
    bumpTexture=pvr_mem_malloc(B_TEXTURE_SIZE*B_TEXTURE_SIZE*2);
    if(!bumpTexture)return;
    /* Quantized slopes only need a small polar lookup, never atan2
       or a square root per pixel in the frame loop. */
    uint16_t polar[13][13];
    for(int y=-6;y<=6;y++)for(int x=-6;x<=6;x++){
        float q=atan2f(y,x);
        if(q<0)q+=6.28318531f;
        int s=255-(int)(atanf(sqrtf(x*x+y*y)*.21f)*162.338f);
        polar[y+6][x+6]=(uint16_t)((s<<8)|(int)(q*40.5845f));
    }
    for(unsigned i=0;i<B_TEXTURE_SIZE*B_TEXTURE_SIZE;i++)atlas[i]=0xff00;
    for(int m=0;m<B_COUNT;m++){
        Tile t=bumpTile[m];
        for(int y=0;y<t.h;y++)for(int x=0;x<t.w;x++){
            int u=surface_height(m,x-1,y)-surface_height(m,x+1,y);
            int v=surface_height(m,x,y-1)-surface_height(m,x,y+1);
            atlas[spread6(t.y+y)|(spread6(t.x+x)<<1)]=polar[v+6][u+6];
        }
    }
    pvr_txr_load(atlas,bumpTexture,B_TEXTURE_SIZE*B_TEXTURE_SIZE*2);
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_BUMP,B_TEXTURE_SIZE,B_TEXTURE_SIZE,bumpTexture,PVR_FILTER_BILINEAR);
    c.gen.culling=PVR_CULLING_NONE;c.gen.specular=1;
    c.txr.env=PVR_TXRENV_MODULATE;c.txr.uv_clamp=PVR_UVCLAMP_UV;
    c.blend.src=PVR_BLEND_ZERO;c.blend.dst=PVR_BLEND_SRCALPHA;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL;c.depth.write=PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&bumpHeader,&c);
}
static void make_atlas(void){
    for(unsigned i=0;i<sizeof tile/sizeof *tile;i++){
        Tile t=tile[i];
        coords[i]=(UV){(t.x+.5f)/256,(t.x+t.w-.5f)/256,
                       (t.y+.5f)/256,(t.y+t.h-.5f)/256};
    }
    paint(0,0,256,256,0xffffff);
    paint(0,12,64,12,INK3);paint(0,28,64,12,INK3);
    gh_text(atlas,5,15,"C R O W N",rgb(GOLD3),1);
    gh_text(atlas,4,31,"FEAST BAY",rgb(MINT3),1);
    paint(0,24,16,4,INK3);
    paint(0,24,16,3,0xa77c76);
    paint(2,24,12,3,0xffdbbb);
    paint(5,24,5,3,0xffffff);
    paint(3,25,10,1,0xfff4eb);
    paint(0,42,64,12,INK3);
    gh_text(atlas,11,45,"FOUNDRY",rgb(GOLD3),1);
    paint(2,2,60,9,0x554b70);
    for(int j=0;j<4;j++)for(int i=0;i<10;i++)
        paint(3+i*6,3+j*2,3,1,((i*5+j*7)%9)<3?0xffbc84:0x71678d);
    for(int i=0;i<64;i++){
        paint(i,55,1,9,(i%12)?0x89626b:0x4a344c);
        paint(i,59,1,1,0x4a344c);paint(i,55,1,1,0xe1a674);
    }
    for(int i=1;i<4;i++){
        int x=64*i;
        paint(x,0,64,64,0x96596a);
        for(int a=0;a<64;a+=6){
            paint(x,a,64,1,0x673e58);
            for(int b=(a%12?2:10);b<64;b+=16)paint(x+b,a,1,4,0x773d52);
        }
        paint(x,0,64,5,0xe0af90);paint(x,4,64,4,0x462e49);
        paint(x+5,12,54,43,INK3);paint(x+3,54,58,4,0xf29d71);
        for(int a=0;a<2;a++)for(int b=0;b<2;b++){
            int l=x+8+25*a,t=15+18*b;
            int lit=i==1 || (i==3 && a);
            paint(l,t,22,17,lit?0xffac64:0x394770);
            paint(l,t+7,22,10,lit?0xffda84:0x49577e);
            paint(l,t+13,22,4,lit?0xffeaad:0x5d6585);
        }
        if(i==3){
            for(int a=0;a<8;a++)paint(x+8*a,8,8,13,a%2?0xffb058:0xbd4242);
            paint(x+6,41,52,12,INK3);
            gh_text(atlas,x+9,44,"NIGHT OWL",rgb(GOLD3),1);
        }
    }
    paint(0,64,64,64,INK3);paint(2,65,60,55,0xffffff);
    paint(6,68,52,25,0x263448);paint(8,70,48,7,0x516580);
    paint(3,108,58,8,INK3);paint(22,110,20,4,0x98a6a9);
    for(int i=0;i<2;i++)paint(4+45*i,102,11,9,0xfff0c2);
    for(int i=1;i<4;i++){
        int x=64*i;
        paint(x,64,64,64,0x9790a4);paint(x+4,67,56,58,0xffffff);
        for(int j=6;j<59;j+=9)paint(x+j,68,3,56,i==2?0xe3c1ad:0xccb6b3);
        if(i!=2){
            paint(x+16,78,32,35,0x3e4059);
            gh_text(atlas,x+22,82,i==1?"+":"M",rgb(PAPER3),4);
        }
    }
    for(int x=0;x<=128;x+=128){
        paint(x,128,128,40,INK3);paint(x+2,130,124,35,x?0x1ecec1:0xffb22e);
        paint(x+2,131,124,1,0xfff4ca);
        paint(x+3,134,122,15,INK3);
        for(int i=0;i<10;i++){
            int a=x+5+12*i;
            paint(a,135,9,12,x?0x365581:0xffb445);
            paint(a,141,9,6,x?0x5089a0:0xffe49e);
        }
        if(x)paint(x+4,150,120,13,0x152744);
        gh_text(atlas,x+31,153,x?"EXPRESS 08":"MIDNIGHT 07",rgb(x?MINT3:INK3),1);
        for(int a=0;a<2;a++){
            paint(x+6+a*105,154,11,4,INK3);
            paint(x+7+a*105,155,9,2,PAPER3);
        }
        paint(x+2,163,124,2,x?MINT3:PAPER3);
    }
    /* Share the corrugated freight and pier tiles with the new bays. */
    paint(128,96,64,32,0x384f61);
    for(int k=0;k<3;k++){
        int x=130+k*21;
        for(int j=0;j<22;j++){
            int v=j<15?j*6:45-(j-15)*4;
            paint(x,99+j,18,1,0x496584+v*0x10101);
        }
        paint(x,99,1,22,0xe9faff);paint(x,105,18,1,INK3);
        for(int j=0;j<4;j++)paint(x+j*4,120-(j*3+k)%6,4,(j*3+k)%6+1,0x395472);
    }
    paint(128,96,64,2,0xdcd8ca);paint(128,122,64,3,0xffe7bd);
    paint(128,125,64,1,INK3);
    paint(192,96,64,32,0x17182b);paint(194,100,60,21,0x544650);
    paint(198,113,19,9,0x8e6650);paint(197,112,22,2,0xb89c85);
    paint(232,103,13,18,0x191825);paint(207,100,15,1,0xffeda2);
    paint(192,122,64,3,0x807776);
    paint(0,168,256,24,INK3);
    for(int i=0;i<96;i++){
        char c[]={(char)(i+32),0};
        gh_text(atlas,8*(i%32),168+8*(i/32),c,rgb(0xffffff),1);
    }
    /* Baked pools of reflected light and broken lane paint. */
    unsigned seed=37;
    for(int j=0;j<64;j++)for(int i=0;i<256;i++){
        seed=seed*1664525u+1013904223u;
        int v=seed>>30,lane=i%64;
        int offset=lane-25+((j>>2)&1);
        int light=14-(offset<0?-offset:offset);
        if(light<0)light=0;
        unsigned c=0x242b41 + v*0x10101+light*0x20101;
        if((i==126 || i==130) && j<43)c=0xc0764a;
        if((i<27 || i>228))c=0x554359+(v/2)*0x10101;
        if(i==27 || i==228)c=0xb78575;
        if(i>29 && i<226 && j>=6 && j<10 && i%12<7)c=0xc9c2b8;
        if((i==95 || i==160) && j%31<14)c=0xcbbfa8;
        if(((i>30 && i<80) || (i>180 && i<225)) && j>11 && i%18<8)c+=0x0b1113;
        paint(i,192+j,1,1,c);
    }
    pvr_txr_load(atlas,texture,sizeof atlas);
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context,PVR_LIST_OP_POLY,PVR_TXRFMT_ARGB1555|PVR_TXRFMT_NONTWIDDLED,
                     256,256,texture,PVR_FILTER_NONE);
    context.gen.culling=PVR_CULLING_NONE;context.txr.uv_clamp=PVR_UVCLAMP_UV;
    pvr_poly_compile(&header,&context);
    pvr_poly_cxt_col(&context,PVR_LIST_TR_POLY);
    context.gen.culling=PVR_CULLING_NONE;
    pvr_poly_compile(&dustHeader,&context);
    make_bump();
}

static _Alignas(32) pvr_vertex_t batch[512];
static int used,sceneVertices,faceLimit;
enum { Y_WORLD_VERTEX_LIMIT=8000, Y_FRAGMENT_VERTEX_LIMIT=1000 };
static float sy,cy,sp,cp;
static Vec eye;
static const float lens=348,nearZ=.32f;
static void flush(void){
    if(used)pvr_prim(batch,used*sizeof *batch);
    used=0;
}
static inline void vertex(float x,float y,float z,float u,float v,unsigned color,int last){
    pvr_vertex_t *out=batch+used++;sceneVertices++;
    out->flags=last?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX;
    out->x=x;out->y=y;out->z=z;out->u=u;out->v=v;
    out->argb=0xff000000|color;out->oargb=0;
    if(used==512)flush();
}
static Vec rotate(Vec d){
    float z=d.z*cy+d.x*sy;
    return (Vec){d.x*cy-d.z*sy,d.y*cp-z*sp,z*cp+d.y*sp};
}
static inline Vec sum(Vec p,Vec d){return (Vec){p.x+d.x,p.y+d.y,p.z+d.z};}
static inline Vec sub(Vec p,Vec d){return (Vec){p.x-d.x,p.y-d.y,p.z-d.z};}
static inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline Vec scale(Vec p,float f){return (Vec){p.x*f,p.y*f,p.z*f};}
/* The vast majority of scenery is upright. Rotate the three axes
   once per camera, including the support radii for all five planes. */
static Vec axisX,axisY,axisZ,extent[5];
static const float halfX=.921f,halfY=.691f;
static Vec support(Vec v){
    return (Vec){fabsf(dot(axisX,v)),fabsf(dot(axisY,v)),fabsf(dot(axisZ,v))};
}
static void view_axes(void){
    axisX=rotate((Vec){1,0,0});axisY=rotate((Vec){0,1,0});axisZ=rotate((Vec){0,0,1});
    extent[0]=support((Vec){0,0,1});
    extent[1]=support((Vec){1,0,-halfX});extent[2]=support((Vec){-1,0,-halfX});
    extent[3]=support((Vec){0,1,-halfY});extent[4]=support((Vec){0,-1,-halfY});
}
static inline void project(Vec p,float u,float v,unsigned color,int last){
    float z=1/p.z;
    vertex(320+lens*p.x*z,240-lens*p.y*z,z,u,v,color,last);
}
typedef struct {Vec p;float u,v;} Corner;
static inline int strip_index(int i,int n){return i&1?(i+1)/2:(i?n-i/2:0);}
/* Reuse opaque strip positions and reciprocal depths. Reserve the budget
   for nearby visible surfaces, independent of mesh submission order. */
enum { B_FACES=32, B_VERTS=128 };
static _Alignas(32) pvr_vertex_t raised[B_VERTS];
typedef struct {
    pvr_vertex_t v[5];
    Vec mid,right,up;
    float area,priority;
    int count,profile;
} BumpFace;
static BumpFace candidates[B_FACES];
static int nRaised,bumpEnabled,nCandidates,weakest;
static void queue_bump(const pvr_vertex_t *v,int n,int material,Vec mid,Vec right,Vec up,const Corner *clip){
    int profile;
    switch(material){
        case WINDOW:case DARK:case STORE:profile=B_WINDOW;break;
        case GLASS:profile=B_GLASS;break;
        case CARGO:case PIER:case FREIGHT:profile=B_CARGO;break;
        case STONE:profile=B_STONE;break;
        case BRICK:profile=B_BRICK;break;
        case PLATE:profile=B_STEEL;break;
        case WOOD:profile=B_WOOD;break;
        case TILE:profile=B_TILE;break;
        case CONCRETE:profile=B_CONCRETE;break;
        case ROAD:profile=B_ROAD;break;
        default:return;
    }
    float x0=640,x1=0,y0=480,y1=0,area=0;
    for(int i=0;i<n;i++){
        float x=v[i].x,y=v[i].y;
        if(x<x0)x0=x;
        if(x>x1)x1=x;
        if(y<y0)y0=y;
        if(y>y1)y1=y;
        if(i>=2)area+=.5f*fabsf((v[i-1].x-x)*(v[i-2].y-y)-(v[i-2].x-x)*(v[i-1].y-y));
    }
    if(x1<=x0 || y1<=y0)return;
    float box=(x1-x0)*(y1-y0);
    if(area>box)area=box;
    if(area<700)return;
    float priority=profile==B_ROAD?(area>60000?550.f:fminf(1800.f,area*.25f)):area;
    int slot=nCandidates;
    if(slot==B_FACES){
        if(priority<=candidates[weakest].priority)return;
        slot=weakest;
    }else ++nCandidates;
    BumpFace *f=candidates+slot;
    f->count=n;f->profile=profile;f->area=area;f->priority=priority;
    f->mid=mid;f->right=right;f->up=up;
    if(slot==weakest){
        for(int j=0;j<nCandidates;j++)if(candidates[j].priority<candidates[weakest].priority)weakest=j;
    }else if(priority<candidates[weakest].priority)weakest=slot;
    Tile t=bumpTile[profile];
    for(int i=0;i<n;i++){
        pvr_vertex_t *out=f->v+i;
        *out=v[i];
        float s=clip?clip[strip_index(i,n)].u:(float)(i&1);
        float r=clip?clip[strip_index(i,n)].v:(float)(i>=2);
        out->u=(t.x+.5f+s*(t.w-1))/B_TEXTURE_SIZE;
        out->v=(t.y+.5f+r*(t.h-1))/B_TEXTURE_SIZE;
        out->argb=0xffffffff;
    }
}
/* Offset colour bytes K1, K2, K3, Q drive the PVR's polar bump unit.
   Both axes and lights are in camera space. Increasing texture V is down.
   A fixed world light therefore stays put as the view turns, while a
   tumbling beam turns through it. Avoid inverse trig for the elevation. */
static unsigned bump_coefficients(const BumpFace *f,Vec light){
    Vec u=f->right,v=scale(f->up,-1);
    float x=dot(light,u)/sqrtf(dot(u,u)+1.e-12f);
    float y=dot(light,v)/sqrtf(dot(v,v)+1.e-12f);
    Vec normal={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    float z=dot(light,normal)/sqrtf(dot(normal,normal)+1.e-12f);
    if(dot(normal,f->mid)>0)z=-z;
    /* Sky fill on the shaded side, then project the incident light onto
       the UV plane. The unit's multiplicative pass cannot add radiance. */
    z=z>0?.42f+z:.42f;
    float grazing=sqrtf(x*x+y*y);
    int weight=f->profile==B_ROAD?102:154;
    if(f->area<2400)weight=(int)(weight*f->area/2400);
    float scaleK=weight/sqrtf(z*z+grazing*grazing);
    float q=atan2f(y,x);
    if(q<0)q+=6.28318531f;
    return ((255u-weight)<<24)|((unsigned)(scaleK*z+.5f)<<16)|
           ((unsigned)(scaleK*grazing+.5f)<<8)|(unsigned)(q*40.58451f+.5f);
}
static void light_faces(const Yard *y,int day,Vec sun){
    Vec lamps[Y_LAMPS];int count=0;
    if(!day)for(int i=0;i<Y_LAMPS;i++)if(!y->lamp[i]){
        Vec lamp=yard_lamp(i);
        lamp.x+=lamp.x<0?1.45f:-1.45f;lamp.y=5.76f;
        lamps[count++]=rotate(sub(lamp,eye));
    }
    Vec key=day?scale(sun,.79f):rotate((Vec){.36f,.43f,-.26f});
    Vec pulseOrigin=rotate(sub(y->eye,eye));
    float area=0;
    for(int k=0;k<nCandidates && nRaised+3<=B_VERTS;k++){
        int best=0;
        for(int i=1;i<nCandidates;i++)if(candidates[i].priority>candidates[best].priority)best=i;
        BumpFace *f=candidates+best;
        f->priority=-1;
        /* Allow a single close-up to fill the screen. Smaller faces share
           the original budget of 132,000 projected pixels. */
        if(nRaised+f->count>B_VERTS || (nRaised && area+f->area>132000))continue;
        area+=f->area;
        Vec light=key;
        for(int i=0;i<count;i++){
            Vec d=sub(lamps[i],f->mid);
            float d2=dot(d,d);
            if(d2<144)light=sum(light,scale(d,8.f*(1-d2/144)/(8.f+d2)));
        }
        if(y->flash>0){
            Vec d=sub(pulseOrigin,f->mid);
            light=sum(light,scale(d,110.f*y->flash/(4.f+dot(d,d))));
        }
        unsigned coefficients=bump_coefficients(f,light);
        for(int i=0;i<f->count;i++){
            raised[nRaised]=f->v[i];
            raised[nRaised++].oargb=coefficients;
        }
        if(area>=132000)break;
    }
}
static void face(Vec mid,Vec right,Vec up,int material,unsigned color){
    /* Never truncate a triangle strip. Clipping can emit five vertices. */
    if(faceLimit && sceneVertices+5>faceLimit)return;
    float bound=fabsf(right.z)+fabsf(up.z);
    if(mid.z+bound<nearZ)return;
    /* Test the face itself before projection. A box touching a screen
       edge can still have two wholly invisible faces. */
    float dx=fabsf(mid.x)-halfX*mid.z,dy=fabsf(mid.y)-halfY*mid.z;
    if(dx>0){
        float h=mid.x<0?-halfX:halfX;
        if(dx>fabsf(right.x-h*right.z)+fabsf(up.x-h*up.z))return;
    }
    if(dy>0){
        float h=mid.y<0?-halfY:halfY;
        if(dy>fabsf(right.y-h*right.z)+fabsf(up.y-h*up.z))return;
    }
    UV uv=coords[material];
    float l=uv.l,r=uv.r,a=uv.t,b=uv.b;
    Vec top=sum(mid,up),bottom=sub(mid,up);
    if(mid.z-bound>=nearZ){
        if(used>=508)flush();
        int first=used;
        project(sub(top,right),l,a,color,0);project(sum(top,right),r,a,color,0);
        project(sub(bottom,right),l,b,color,0);project(sum(bottom,right),r,b,color,1);
        if(bumpEnabled && mid.z<32)queue_bump(batch+first,4,material,mid,right,up,NULL);
        return;
    }
    Corner quad[4]={{sub(top,right),0,0},{sum(top,right),1,0},
                    {sum(bottom,right),1,1},{sub(bottom,right),0,1}};
    /* Clip before division, interpolating texture coordinates at
       the new vertices. A cut quad can have three to five corners. */
    Corner q[6],prev=quad[3];
    int n=0;
    for(int i=0;i<4;i++){
        Corner next=quad[i];
        if((next.p.z>=nearZ)!=(prev.p.z>=nearZ)){
            float f=(nearZ-prev.p.z)/(next.p.z-prev.p.z);
            Vec p=sum(prev.p,scale(sub(next.p,prev.p),f));p.z=nearZ;
            q[n++]=(Corner){p,prev.u+f*(next.u-prev.u),prev.v+f*(next.v-prev.v)};
        }
        if(next.p.z>=nearZ)q[n++]=next;
        prev=next;
    }
    if(n<3)return;
    if(used+n>=512)flush();
    int start=used;
    for(int i=0;i<n;i++){
        Corner c=q[strip_index(i,n)];
        project(c.p,l+(r-l)*c.u,a+(b-a)*c.v,color,i==n-1);
    }
    if(bumpEnabled && mid.z<32)queue_bump(batch+start,n,material,mid,right,up,q);
}
static unsigned shade(unsigned color){
    return ((color&0xfefefe)>>1)+((color&0xfcfcfc)>>2);
}
/* A cut panel is a convex prism, not its enclosing box. Clip its actual
   face before perspective division; the same four/five-vertex strips and
   bounded bump list as ordinary boxes remain in use. */
static void construction_face(const Corner source[4],int material,unsigned color){
    if(faceLimit&&sceneVertices+5>faceLimit)return;
    unsigned outside=31;
    Vec mid={0};
    for(int i=0;i<4;i++){
        Vec p=source[i].p;mid=sum(mid,scale(p,.25f));
        outside&=(p.z<nearZ?1u:0)|(p.x< -p.z*halfX?2u:0)|(p.x>p.z*halfX?4u:0)|
            (p.y< -p.z*halfY?8u:0)|(p.y>p.z*halfY?16u:0);
    }
    if(outside)return;
    Corner clipped[6],previous=source[3];int n=0;
    for(int i=0;i<4;i++){
        Corner current=source[i];
        if((current.p.z>=nearZ)!=(previous.p.z>=nearZ)){
            float t=(nearZ-previous.p.z)/(current.p.z-previous.p.z);
            Vec p=sum(previous.p,scale(sub(current.p,previous.p),t));p.z=nearZ;
            clipped[n++]=(Corner){p,previous.u+t*(current.u-previous.u),previous.v+t*(current.v-previous.v)};
        }
        if(current.p.z>=nearZ)clipped[n++]=current;
        previous=current;
    }
    if(n<3)return;
    if(used+n>=512)flush();
    UV uv=coords[material];int first=used;
    for(int i=0;i<n;i++){
        Corner c=clipped[strip_index(i,n)];
        project(c.p,uv.l+(uv.r-uv.l)*c.u,uv.t+(uv.b-uv.t)*c.v,color,i==n-1);
    }
    if(bumpEnabled&&mid.z<32){
        float u=source[1].u-source[0].u,v=source[1].v-source[0].v;
        float a=source[3].u-source[0].u,b=source[3].v-source[0].v,den=u*b-v*a;
        if(fabsf(den)>.0001f){
            Vec x=sub(source[1].p,source[0].p),y=sub(source[3].p,source[0].p);
            Vec right=scale(sub(scale(x,b),scale(y,v)),.5f/den);
            Vec up=scale(sub(scale(y,u),scale(x,a)),-.5f/den);
            queue_bump(batch+first,n,material,mid,right,up,clipped);
        }
    }
}
static void solid(Vec p,Vec r,float roll,float tilt,int mat,unsigned color,int hidden){
    Vec d=sub(p,eye),mid=rotate(d);
    float dx,dy,dz;
    Vec x,y,z;
    if(!roll && !tilt){
        if(mid.z<nearZ && mid.z+dot(r,extent[0])<nearZ)return;
        float u=fabsf(mid.x)-mid.z*halfX,v=fabsf(mid.y)-mid.z*halfY;
        if((u>0 && u>dot(r,extent[mid.x<0?2:1])) ||
           (v>0 && v>dot(r,extent[mid.y<0?4:3])))return;
        dx=d.x;dy=d.y;dz=d.z;
        x=scale(axisX,r.x);y=scale(axisY,r.y);z=scale(axisZ,r.z);
    }else{
        float radius=r.x+r.y+r.z;
        if(mid.z+radius<nearZ || fabsf(mid.x)>mid.z*halfX+radius*1.37f ||
           fabsf(mid.y)>mid.z*halfY+radius*1.23f)return;
        /* Adjacent roof slopes and falling bays repeat a small set of
           world rotations. Camera-space axes remain live every frame. */
        const YardRenderRotation *rotation=yard_construction_render_rotation(roll,tilt);
        float c=rotation->cr,s=rotation->sr,a=rotation->ct,b=rotation->st;
        x=(Vec){c,s*a,s*b};y=(Vec){-s,c*a,c*b};z=(Vec){0,-b,a};
        dx=dot(d,x);dy=dot(d,y);dz=dot(d,z);
        x=rotate(scale(x,r.x));y=rotate(scale(y,r.y));z=rotate(scale(z,r.z));
    }
    if(!(hidden&4) && fabsf(dz)>r.z)
        face(dz>0?sub(mid,z):sum(mid,z),dz>0?x:scale(x,-1),y,mat,color);
    if(!(hidden&1) && fabsf(dx)>r.x){
        int side=mat==TRAM || mat==EXPRESS || mat==VAN?DARK:mat;
        face(dx>0?sub(mid,x):sum(mid,x),dx>0?scale(z,-1):z,y,side,shade(color));
    }
    if(!(hidden&2) && fabsf(dy)>r.y){
        unsigned roof=mat==WHITE?color:shade(color);
        int top=mat==WOOD || mat==TILE || mat==PLATE || mat==BRICK || mat==CONCRETE || mat==STONE?mat:WHITE;
        face(dy>0?sub(mid,y):sum(mid,y),x,z,top,dy>0?shade(roof):roof);
    }
}
static void box(Vec p,Vec r,float roll,float tilt,int mat,unsigned color){
    solid(p,r,roll,tilt,mat,color,0);
}
static void construction_solid(YardMember m,const Piece *parent,int material,unsigned color){
    int moving=parent&&(parent->roll||parent->tilt);
    const YardRenderRotation *rotation=yard_construction_render_rotation(moving?parent->roll:0,moving?parent->tilt:0);
    Vec center=m.p;
    if(moving)center=sum(parent->p,yard_construction_render_turn(sub(center,parent->p),rotation));
    if(m.shape==YC_BOX&&!m.restRoll&&!m.restTilt&&(!moving||(!m.roll&&!m.tilt))){
        solid(center,m.r,m.roll+(moving?parent->roll:0),m.tilt+(moving?parent->tilt:0),material,color,0);
        return;
    }
    Vec mid=rotate(sub(center,eye));float radius=m.r.x+m.r.y+m.r.z;
    if(mid.z+radius<nearZ||fabsf(mid.x)>mid.z*halfX+radius*1.37f||
       fabsf(mid.y)>mid.z*halfY+radius*1.23f)return;
    Vec point[8];yard_construction_vertices(&m,point);
    for(int i=0;i<8;i++){
        if(moving)point[i]=sum(parent->p,yard_construction_render_turn(sub(point[i],parent->p),rotation));
        point[i]=rotate(sub(point[i],eye));
    }
    for(int faceIndex=0;faceIndex<6;faceIndex++){
        const uint8_t *indices=yard_construction_faces[faceIndex];
        Vec a=point[indices[0]],u=sub(point[indices[1]],a),v=sub(point[indices[2]],a);
        Vec normal={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        if(dot(normal,a)>=0)continue;
        int axis=faceIndex/2,ua=axis==0?2:0,va=axis==1?2:1;
        float extent[]={m.r.x,m.r.y,m.r.z};Corner q[4];
        for(int k=0;k<4;k++){
            Vec local=yard_construction_corner(&m,indices[k]);float coordinate[]={local.x,local.y,local.z};
            q[k]=(Corner){point[indices[k]],.5f+.5f*coordinate[ua]/extent[ua],.5f-.5f*coordinate[va]/extent[va]};
        }
        construction_face(q,material,axis==0||(axis==1&&!(faceIndex&1))?shade(color):color);
    }
}
/* Rooms share their inner walls. Only omit the camera-facing side if
   its adjacent room is still attached and flush with the same grid. */
static int covered(const Yard *y,const Piece *b){
    const Facade *g=&y->building[b->group];
    int i=(int)(b-y->body),width=g->width,col=(i-g->first)%width;
    int side=(g->side?eye.z>b->p.z:eye.x>b->p.x)?1:-1;
    int hidden=0;
    if((unsigned)(col+side)<(unsigned)width && b[side].state==Y_FIXED)
        hidden=g->side?4:1;
    int step=eye.y>b->p.y?width:-width;
    if(i+step>=g->first && i+step<g->end && b[step].state==Y_FIXED)hidden|=2;
    return hidden;
}
static void block(float x,float y,float z,float w,float h,float d,unsigned color){
    box((Vec){x,y,z},(Vec){w*.5f,h*.5f,d*.5f},0,0,WHITE,color);
}
static void bell_part(const Piece *b,float offset,float w,float h,unsigned tint){
    Vec p=b->p;p.y+=cosf(b->tilt)*offset;p.z+=sinf(b->tilt)*offset;
    box(p,(Vec){w*.5f,h*.5f,w*.5f},0,b->tilt,WHITE,tint);
}
static void foundry_bell(const Piece *b,int rung){
    unsigned light=rung?0x94ffcc:0xfff1aa;
    block(b->p.x,11,b->offset,5,.5f,.68f,INK3);
    block(b->p.x,10.8f,b->offset-.35f,5,.08f,.08f,b->color);
    for(int s=-1;s<=1;s+=2)block(b->p.x+s*2.35f,5.5f,b->offset,.24f,11,.32f,0x693c46);
    bell_part(b,3.86f,.17f,4.28f,INK3);
    bell_part(b,1.63f,.72f,.65f,light);
    bell_part(b,1.16f,1.54f,.55f,0xa15839);
    bell_part(b,.56f,2.05f,.83f,b->color);
    bell_part(b,.14f,2.16f,.14f,light);
    bell_part(b,-.35f,2.37f,.87f,b->color);
    bell_part(b,-.86f,2.67f,.28f,shade(b->color));
    bell_part(b,-1.14f,3.1f,.36f,light);
    bell_part(b,-1.49f,.76f,.5f,0xb35a44);
}
/* Six triangles per puff. Limit total fill as well as particle count. */
static void draw_dust(const Yard *y){
    static const float dx[]={1,.5f,-.5f,-1,-.5f,.5f,1};
    static const float dy[]={0,.88f,.88f,0,-.88f,-.88f,0};
    float area=0;
    int started=0;
    if(nRaised){
        pvr_list_begin(PVR_LIST_TR_POLY);
        pvr_prim(&bumpHeader,sizeof bumpHeader);
        pvr_prim(raised,nRaised*sizeof *raised);
    }
    for(int i=0;i<Y_DUST;i++){
        const Chip *c=y->dust+i;
        if(c->life<=0)continue;
        Vec p=rotate(sub(c->p,eye));
        float size=.6f+(1-c->life)*3.5f;
        if(p.z<size || fabsf(p.x)>p.z*halfX+size || fabsf(p.y)>p.z*halfY+size)continue;
        float z=1/p.z,k=lens*z,r=size*k,x=320+k*p.x,h=240-k*p.y;
        if(r*r+area>76000)continue;
        area+=r*r;
        if(!started){
            if(!nRaised)pvr_list_begin(PVR_LIST_TR_POLY);
            pvr_prim(&dustHeader,sizeof dustHeader);started=1;
        }
        unsigned tint=c->life>.88f?0xffcc87:0xc5afa3,alpha=(unsigned)(c->life*178);
        for(int j=0;j<6;j++){
            if(used+3>=512)flush();
            vertex(x,h,z,0,0,tint,0);batch[used-1].argb=tint|(alpha<<24);
            vertex(x+dx[j]*r,h+dy[j]*r,z,0,0,tint,0);batch[used-1].argb=tint;
            vertex(x+dx[j+1]*r,h+dy[j+1]*r,z,0,0,tint,1);batch[used-1].argb=tint;
        }
    }
    if(started || nRaised){flush();pvr_list_finish();}
}
/* Only nearby cells submit terrain and foliage. Town buildings themselves
   are rendered from the live rigid bodies below, never duplicate scenery. */
static void country_ground(float x,float z,float rx,float rz,float h,unsigned color,int mat){
    face(rotate(sub((Vec){x,h,z},eye)),scale(axisX,rx),scale(axisZ,rz),mat,color);
}
static void country_draw(const Yard *y,int daylight){
    int cx=yard_cell(eye.x),cz=yard_cell(eye.z-4);
    for(int dz=-1;dz<=1;dz++)for(int dx=-1;dx<=1;dx++){
        int ix=cx+dx,iz=cz+dz;
        float x=ix*96.f,z=iz*96.f+4;
        uint32_t seed;
        int tier=yard_town_tier(ix,iz,&seed);
        unsigned grass=daylight?0x668c54:0x364c42;
        if(tier>=0)grass=daylight?0x9f997d:0x53574f;
        if(!ix && !iz)grass=daylight?0xa4a092:0x555c59;
        for(int j=-1;j<=1;j+=2)for(int i=-1;i<=1;i+=2)
            country_ground(x+i*24,z+j*24,24,24,-.08f,grass,WHITE);
        unsigned road=daylight?0x747a80:0x404451;
        country_ground(x,z,48,4,-.04f,road,WHITE);
        country_ground(x+23,z,4,48,-.04f,road,WHITE);
        country_ground(x-23,z,4,48,-.04f,road,WHITE);
        if(!ix && !iz)continue;
        if(tier>=0){
            if(ix!=y->townX || iz!=y->townZ)continue;
            YardLot lots[Y_REMOTE_BUILDINGS];
            int n=yard_lots(ix,iz,lots);
            for(int i=0;i<n;i++){
                YardPlan plan=yard_plan(lots[i].plan);
                float w=plan.width*1.5f,d=plan.depth*.5f;
                country_ground(lots[i].x,lots[i].z,w+1.1f,d+1.5f,-.015f,daylight?0xbcb4a3:0x70736f,WHITE);
                float front=lots[i].front,z=lots[i].z+front*(d+1);
                if(plan.kind==YP_HOUSE){
                    country_ground(lots[i].x,z,w+.4f,.75f,.005f,0x59754b,WHITE);
                    country_ground(lots[i].x,z,.6f,1.3f,.01f,0xb8b0a0,WHITE);
                }else if(fabsf(lots[i].x-eye.x)<60 && fabsf(z-eye.z)<60){
                    for(int stripe=-1;stripe<=1;stripe++)
                        country_ground(lots[i].x+stripe*2.6f,z,.038f,1.f,.005f,0xd9d6bd,WHITE);
                }
            }
        }else{
            for(int i=0;i<14;i++){
                float tx=(float)(yard_cell_rand(&seed)*86-43),tz=(float)(yard_cell_rand(&seed)*86-43);
                if(fabsf(tx-23)<8 || fabsf(tx+23)<8 || fabsf(tz)<8)continue;
                float h=3+(float)yard_cell_rand(&seed)*5;
                unsigned color=yard_cell_rand(&seed)<.5?0x426f39:0x6a8b45;
                float xx=x+tx,zz=z+tz,ex=xx-eye.x,ez=zz-eye.z;
                if(ex*ex+ez*ez>96*96)continue;
                if(!daylight)color=shade(color);
                block(xx,h*.35f,zz,.48f,h*.7f,.48f,0x70513d);
                block(xx,h*.75f,zz,h*.64f,h*.52f,h*.64f,color);
            }
        }
    }
}
/* The live native facade and hit tests share member dimensions.
   Distant, undamaged floors use their original single-bay LOD only. */
static int native_material(int material){
    static const uint8_t map[]={CONCRETE,BRICK,GLASS,PLATE,STONE,WOOD,TILE};
    return (unsigned)material<sizeof map?map[material]:WHITE;
}
static int structural_band(const Piece *b){
    float dx=b->p.x-eye.x,dy=b->p.y-eye.y,dz=b->p.z-eye.z,dist=dx*dx+dy*dy+dz*dz;
    if(dist>180.f*180.f)return -1;
    if(b->state!=Y_FIXED && b->state!=Y_FALL && b->broken)return -1;
    Vec mid=rotate(sub(b->p,eye));
    float radius=b->r.x+b->r.y+b->r.z+1.1f;
    if(mid.z+radius<nearZ || fabsf(mid.x)>mid.z*halfX+radius*1.37f ||
       fabsf(mid.y)>mid.z*halfY+radius*1.23f)return -1;
    return dist<28.f*28.f?0:dist<52.f*52.f?1:2;
}
static void structural_building(const Yard *y,const Piece *b,int index,int allowance){
    const Facade *g=&y->building[b->group];
    float dx=b->p.x-eye.x,dy=b->p.y-eye.y,dz=b->p.z-eye.z,dist=dx*dx+dy*dy+dz*dz;
    if(dist>180.f*180.f)return;
    if(b->state!=Y_FIXED && b->state!=Y_FALL){
        /* The old mission proxy is not an additional solid cube. Only
           test-injected debris that did not release members needs a fallback. */
        if(!b->broken)box(b->p,(Vec){b->r.x*.8f,.18f,b->r.z*.8f},b->roll,b->tilt,STONE,b->color);
        return;
    }
    if(b->state==Y_FIXED && !b->broken && !yard_construction_partial(b) &&
       (dist>36.f*36.f || (dist>12.f*12.f && allowance<100))){
        solid(b->p,b->r,0,0,WINDOW,b->color,covered(y,b));
        if(index+g->width>=g->end&&yard_construction_pitched(g))for(int part=0;part<2;part++){
            YardMember roof;
            if(yard_construction_part(g,b,index,15,part,&roof))
                construction_solid(roof,NULL,native_material(roof.material),roof.color);
        }
        return;
    }
    /* Cull once for the complete storey before member submission. */
    Vec mid=rotate(sub(b->p,eye));
    float radius=b->r.x+b->r.y+b->r.z+1.1f;
    if(mid.z+radius<nearZ || fabsf(mid.x)>mid.z*halfX+radius*1.37f ||
       fabsf(mid.y)>mid.z*halfY+radius*1.23f)return;
    for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
        /* Distant broken frames retain their floor and support silhouette. */
        if((dist>36.f*36.f || allowance<100) && slot>=5 && slot!=9 && slot!=10 && slot!=15 &&
           !b->layersBroken[slot])continue;
        YardMember base;if(!yard_member(g,b,index,slot,&base))continue;
        int count=yard_construction_count_from_base(g,slot);
        int hidden=yard_construction_hidden_skin(b,slot,&base,eye);
        for(int part=0;part<count&&sceneVertices+5<=faceLimit;part++){
            if(part==hidden)continue;
            YardMember m;
            if(!yard_construction_render_from_base(g,b,slot,part,&base,&m))continue;
            unsigned color=m.color;
            if(b->memberDamage[slot]>128||(b->layersHurt[slot]&(1u<<part)))color=shade(color);
            construction_solid(m,b,native_material(m.material),color);
        }
    }
    /* Fixed parts use the authored room recipe. Detached parts have their
       own world positions and are submitted separately, including pieces
       carried away from their original room. Never replace a visited room
       with a solid proxy merely because the detail budget is nearly full. */
    if(dist<24.f*24.f && sceneVertices+5<=faceLimit){
        YardFurnishing parts[Y_FURNITURE_SLOTS];
        int n=yard_furnishings_fixed(y,index,parts);
        for(int i=0;i<n && sceneVertices+5<=faceLimit;i++){
            const YardFurnishing *p=parts+i;
            if(p->state!=Y_FIXED)continue;
            box(p->p,p->r,p->roll,p->tilt,native_material(p->material),p->color);
        }
    }
}
static void street(const Yard *y){
    int daylight=y->express || y->job==Y_ARCADE;
    country_draw(y,daylight);
    if(fabsf(y->eye.x)<=10.7f && y->eye.z>=-21 && y->eye.z<=38){
    /* Silhouettes beyond the breakable blocks keep a skyline after a
       collapse. All layers use the player's actual perspective. */
    for(int i=-6;i<=6;i++)for(int s=-1;s<=1;s+=2){
        float h=15+((i+9)*23+s*9)%39;
        box((Vec){i*10,h*.5f,10+s*(49+(i&3)*2)},(Vec){4.9f,h*.5f,4},0,0,SKYLINE,
            daylight?0xcbe8ff:y->job==Y_FOUNDRY?0xff967e:0xae94e7);
    }
    for(int i=-3;i<=3;i++)for(int s=-1;s<=1;s+=2){
        float h=18+((i+6)*17+s*4)%25;
        box((Vec){s*43,h*.5f,10+i*12},(Vec){5,h*.5f,5.98f},0,0,SKYLINE,0xb894cb);
    }
    }
    for(int j=-3;j<5;j++)face(rotate(sub((Vec){0,0,j*12},eye)),rotate((Vec){13,0,0}),
                             rotate((Vec){0,0,6}),ROAD,daylight?0xffedde:0xcfcfff);
    if(y->job!=Y_ARCADE && y->building[0].standing==(y->express?8:12)){
        float roof=y->express?24:36;
        block(0,roof+.7f,27.5f,9.4f,1.8f,.5f,INK3);
        face(rotate(sub((Vec){0,roof+.7f,27.2f},eye)),rotate((Vec){4.5f,0,0}),
             rotate((Vec){0,.84f,0}),y->express?DEPOT:y->job==Y_FOUNDRY?FOUNDRY:CROWN,0xffffff);
        block(0,roof+1.65f,27.4f,9.45f,.12f,.7f,y->express?MINT3:GOLD3);
    }
    for(int i=0;i<y->count;i++){
        const Piece *b=&y->body[i];
        if(b->kind==Y_ROOM || b->state==Y_SPENT)continue;
        int mat=WHITE;
        unsigned color=b->color;
        switch(b->kind){
        case Y_BELL:foundry_bell(b,y->rung&(1<<(i-y->bell)));continue;
        case Y_SLAB:{
            /* Hinge and safety stripes follow the same axis as the slab. */
            box(b->p,b->r,0,b->tilt,WHITE,b->hits?shade(color):color);
            float c=cosf(b->tilt),s=sinf(b->tilt);
            for(int j=-1;j<=1;j++){
                Vec mid={b->p.x,b->p.y+j*3.31f*c,b->p.z+j*3.31f*s};
                box(mid,(Vec){1.68f,j?.13f:.28f,.5f},0,b->tilt,WHITE,j?INK3:0xfff1b5);
            }
            /* Pips ride on the broad face, offset from the paint to
               avoid z-fighting as the slab swings down. */
            Vec up={0,c,s},normal={0,-s,c};
            float depth=dot(sub(eye,b->p),normal)>0?.5f:-.5f;
            for(int j=-1;j<=1;j+=2){
                Vec mark=sum(sum(b->p,scale(up,j*1.72f)),scale(normal,depth));
                face(rotate(sub(mark,eye)),scale(axisX,.32f),rotate(scale(up,.32f)),WHITE,INK3);
                mark=sum(mark,scale(normal,.02f*depth));
                face(rotate(sub(mark,eye)),scale(axisX,.16f),rotate(scale(up,.16f)),WHITE,PAPER3);
            }
            block(b->p.x,.42f,b->offset,3.78f,.84f,1.2f,INK3);
            continue;
        }
        case Y_WEIGHT:
            if(b->state==Y_FIXED){
                block(0,7.1f,-3,.12f,4,.14f,INK3);
                block(0,9.1f,-3,24,.3f,.5f,0x74343c);
            }
            box(b->p,b->r,b->roll,b->tilt,CARGO,0xff7751);
            box(b->p,(Vec){1.08f,.12f,1.08f},b->roll,b->tilt,WHITE,0xffdd65);
            continue;
        case Y_TRAM:mat=y->express?EXPRESS:TRAM;color=0xffffff;break;
        case Y_PARKED_TRAM:mat=TRAM;color=0xffffff;break;
        case Y_RAIL_SUPPORT:mat=CONCRETE;break;
        case Y_RAIL_SPAN:mat=PLATE;break;
        case Y_VAN:{
            int wreck=b->state!=Y_FIXED;
            Vec up={-sinf(b->roll),cosf(b->roll)*cosf(b->tilt),cosf(b->roll)*sinf(b->tilt)};
            box(sub(b->p,scale(up,.16f)),(Vec){1.08f,.47f,2.05f},b->roll,b->tilt,WHITE,color);
            box(sum(b->p,scale(up,wreck?.3f:.53f)),(Vec){.96f,wreck?.17f:.33f,1.28f},b->roll,b->tilt,WHITE,wreck?0x263043:0x48627b);
            box(sum(b->p,scale(up,wreck?.49f:.9f)),(Vec){.99f,.07f,1.33f},b->roll,b->tilt,WHITE,color);
            if(!wreck){
                if(color==0xff9643)block(b->p.x,1.86f,b->p.z,.82f,.22f,.39f,0xffda86);
                block(b->p.x,.59f,b->p.z-2.08f,.96f,.26f,.1f,0x1a2331);
                block(b->p.x,.36f,b->p.z-2.09f,2.16f,.13f,.11f,0xb6b8bf);
            }
            break;
        }
        case Y_PIER:mat=PIER;break;
        case Y_CRATE:mat=CARGO;break;
        case Y_FREIGHT:mat=y->job==Y_RUSH && fabsf(b->offset)<11?TRAM:FREIGHT;if(mat==TRAM)color=0xffffff;break;
        }
        if(b->kind!=Y_VAN)solid(b->p,b->r,b->roll,b->tilt,mat,color,0);
        if(b->kind==Y_VAN && b->state==Y_FIXED){
            block(b->p.x,.025f,b->p.z,2.45f,.04f,4.55f,INK3);
            for(int k=-1;k<=1;k+=2){
                block(b->p.x,.32f,b->p.z+1.29f*k,2.32f,.6f,.63f,INK3);
                block(b->p.x+.71f*k,.55f,b->p.z-2.08f,.37f,.21f,.12f,0xfff7ad);
            }
        }
        if((b->kind==Y_FREIGHT || b->kind==Y_TRAM) && b->state==Y_FIXED && !b->roll){
            for(int k=-1;k<=1;k+=2){
                block(b->p.x+3.26f*k,6.23f,4,1.89f,.5f,3.16f,INK3);
                block(b->p.x+4.48f*k,8.9f,2.43f,.19f,.26f,.19f,0xfffacd);
            }
        }
        if(b->kind==Y_PIER && b->state==Y_FIXED){
            block(b->p.x,4.94f,4,2.14f,.72f,3.82f,0xff9255);
            block(b->p.x,.57f,4,1.76f,1.14f,3.78f,0x5b4760);
            block(b->p.x,2.9f,2.28f,.37f,3.38f,.11f,GOLD3);
        }
    }
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<5;j++){
            int id=j+(s>0?5:0);
            Vec foot=yard_lamp(id);
            float a=y->lamp[id]*s,c=a?cosf(a):1,sn=a?sinf(a):0;
            Vec p={foot.x-2.85f*sn,.19f+2.85f*c,foot.z};
            box(p,(Vec){.085f,2.85f,.085f},a,0,WHITE,INK3);
            p.x=foot.x-5.7f*sn-s*.74f*c;p.y=.19f+5.7f*c-s*.74f*sn;
            box(p,(Vec){.79f,.08f,.09f},a,0,WHITE,0x42334c);
            p.x-=s*.69f*c;p.y-=s*.69f*sn+.14f;
            box(p,(Vec){.41f,.12f,.25f},a,0,WHITE,a?0x555567:0xffe6ad);
            if(daylight){
                block(s*9.9f,1.65f,p.z+2,.37f,3.3f,.37f,0x563535);
                box((Vec){s*9.9f,3.9f,p.z+2},(Vec){1.47f,1.59f,1.68f},.37f,-.44f,WHITE,0x23584c);
                box((Vec){s*9.45f,4.9f,p.z+2},(Vec){1.4f,1.1f,1.27f},-.28f,.36f,WHITE,0x57935b);
            }
        }
        if(y->express && !y->delivered){
            block(s*5.6f,3.9f,26,.24f,7.8f,.3f,MINT3);
            for(int k=0;k<3;k++)for(int h=-1;h<=1;h+=2)
                box((Vec){s*(3.1f+k*.84f),3.9f+h*.32f,25.8f},(Vec){.08f,.47f,.09f},
                    -s*h*.65f,0,WHITE,MINT3);
        }
    }
    if(y->express && !y->delivered)block(0,7.8f,26,11.4f,.28f,.3f,MINT3);
    /* Tangent ribbons join at the ends of the parabolic wire.
       A shaded camera-facing lantern replaces two tiny opaque boxes. */
    for(int j=0;j<2;j++){
        float z=-3+19*j;
        Vec wire=fabsf(eye.z-z)>fabsf(eye.y-9)?axisY:axisZ;
        for(int i=-5;i<=5;i++){
            float h=9+i*i*.055f;
            Vec mid=rotate(sub((Vec){i*2,h,z},eye));
            face(mid,sum(axisX,scale(axisY,i*.055f)),scale(wire,.048f),WHITE,INK3);
            face(sub(mid,scale(axisY,.43f)),(Vec){.225f,0,0},(Vec){0,.42f,0},
                 LANTERN,i%2?0xff8950:0xffdb69);
        }
    }
    for(int i=0;i<Y_CHIPS;i++){
        const Chip *c=&y->chips[i];
        if(c->life<=0)continue;
        Vec p=rotate(sub(c->p,eye));
        if(p.z<nearZ || fabsf(p.x)>p.z*halfX+.55f || fabsf(p.y)>p.z*halfY+.55f)continue;
        /* Taper hot sparks along their projected flight. A shard needs
           one reciprocal depth and one triangle, even near the camera. */
        Vec v=rotate(c->v);
        float z=1/p.z,k=z*lens,x=320+k*p.x,y=240-k*p.y,uv=.5f/256;
        int hot=c->color==0xffc55d;
        float radius=(.03f+c->life*.115f)*k;
        float u=v.x+.18f,w=-v.y+.11f;
        float f=radius/(fabsf(u)+fabsf(w)+.01f);
        float dx=u*f,dy=w*f;
        float tx=hot?k*.021f*u:dx,ty=hot?k*.021f*w:dy;
        float width=hot?.38f:.88f;
        unsigned tip=hot && c->life>.5f?0xfff3ba:c->color;
        vertex(x+dx,y+dy,z,uv,uv,tip,0);
        vertex(x-tx-dy*width,y-ty+dx*width,z,uv,uv,shade(c->color),0);
        vertex(x-tx+dy*width,y-ty-dx*width,z,uv,uv,hot?0xff6a2a:c->color,1);
    }
}

/* Render mission props and terrain first. Distribute the remaining world
   vertices among visible building bays, not a fixed cutoff in array order.
   Reserve one coarse box (three clipped faces) for each later bay whenever
   possible, then spend spare geometry on the closest architectural detail. */
typedef struct { int id; float distance; } DrawCandidate;
static void insert_candidate(DrawCandidate *list,int *count,int limit,int id,float distance){
    int i=*count;
    if(i==limit){if(distance>=list[i-1].distance)return;--i;}else ++*count;
    while(i && list[i-1].distance>distance){list[i]=list[i-1];--i;}
    list[i]=(DrawCandidate){id,distance};
}
static int furnishing_range_visible(const YardFurnitureRange *q){
    YardViewInterval d[3],v[3];if(!yard_furniture_view_range(q,eye,sy,cy,sp,cp,d,v))return 1;
    Vec nearest={yard_view_nearest(d[0]),yard_view_nearest(d[1]),yard_view_nearest(d[2])};
    float distance=yard_view_outward(yard_view_outward(yard_view_outward(nearest.x*nearest.x,0)+
        yard_view_outward(nearest.y*nearest.y,0),0)+yard_view_outward(nearest.z*nearest.z,0),0);
    if(!isfinite(distance))return 1;
    YardViewInterval r={q->radius/128.f,q->radius/128.f};
    YardViewInterval x=yard_view_add(yard_view_scale(v[2],halfX),yard_view_scale(r,1.37f));
    YardViewInterval y=yard_view_add(yard_view_scale(v[2],halfY),yard_view_scale(r,1.23f));
    return !(distance>52*52||yard_view_add(v[2],r).hi<nearZ||
        yard_view_nearest(v[0])>x.hi||yard_view_nearest(v[1])>y.hi);
}
static void moved_furniture(const Yard *y,int limit){
    DrawCandidate list[96];int count=0;
    uint32_t tested[(Y_BODIES+31)/32]={0},accepted[(Y_BODIES+31)/32]={0};
    for(unsigned i=0;i<y->furnitureChangedCount;i++){
        int id=y->furnitureChanged[i],bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        if((unsigned)bay>=(unsigned)y->count)continue;
        int state=y->furnishings[bay][slot].state;
        if(state==Y_FIXED || state==Y_SPENT)continue;
        YardFurnitureRange range;
        if(state==Y_FALL&&!(y->furniturePendingStored[bay]&(UINT64_C(1)<<slot))){
            unsigned word=(unsigned)bay>>5;uint32_t bit=UINT32_C(1)<<(bay&31);
            if(!(tested[word]&bit)){
                tested[word]|=bit;
                if(!yard_furniture_render_range(y,bay,-1,&range)||furnishing_range_visible(&range))accepted[word]|=bit;
            }
            if(!(accepted[word]&bit))continue;
        }else if(yard_furniture_render_range(y,bay,slot,&range)&&!furnishing_range_visible(&range))continue;
        YardFurnishing p;
        if(!yard_furniture_at(y,bay,slot,&p))continue;
        Vec d=sub(p.p,eye),v=rotate(d);float distance=dot(d,d),r=p.r.x+p.r.y+p.r.z;
        if(distance>52*52 || v.z+r<nearZ || fabsf(v.x)>v.z*halfX+r*1.37f || fabsf(v.y)>v.z*halfY+r*1.23f)continue;
        insert_candidate(list,&count,96,id,state==Y_HELD?0:distance);
    }
    faceLimit=limit;
    for(int i=0;i<count && sceneVertices+5<=limit;i++){
        int id=list[i].id;YardFurnishing p;
        if(yard_furniture_at(y,id/Y_FURNITURE_SLOTS,id%Y_FURNITURE_SLOTS,&p))
            box(p.p,p.r,p.roll,p.tilt,native_material(p.material),p.color);
    }
}
static void stairs(const Yard *y,int limit){
    faceLimit=limit;
    for(int b=0;b<y->buildingCount && sceneVertices+5<=limit;b++){
        const Facade *g=y->building+b;
        float dx=g->x-eye.x,dz=g->z-eye.z;
        if(dx*dx+dz*dz>28*28)continue;
        int floors=(g->end-g->first)/g->width;
        for(int f=0;f<floors-1;f++){
            if(fabsf(f*3+1.5f-eye.y)>5)continue;
            for(int s=0;s<12 && sceneVertices+5<=limit;s++){
                YardMember m;
                if(yard_stair(y,b,f,s,&m))box(m.p,m.r,0,0,native_material(m.material),m.color);
            }
        }
    }
}
/* Two tapered, camera-facing sides give limbs volume without twelve
   independently rotated boxes per actor. The endpoints come from the
   same 13-joint solver as collision, falls and brace/dodge poses. */
static void person_link(Vec a,Vec b,float radius,unsigned color){
    Vec mid=rotate(sub(scale(sum(a,b),.5f),eye));
    Vec up=rotate(scale(sub(b,a),.5f));
    float planar=sqrtf(up.x*up.x+up.y*up.y);
    if(planar<.001f)return;
    Vec side={up.y*radius/planar,-up.x*radius/planar,0};
    face(sum(mid,(Vec){0,0,-radius*.3f}),side,up,WHITE,color);
    face(sum(mid,side),(Vec){0,0,radius*.55f},up,WHITE,shade(color));
}
static void population(const Yard *y,int limit){
    static const unsigned clothes[]={0xc97c57,0x4b93a0,0x8a7cac,0x65915a,0xd3ae63,0xbb5c73,0x5688b7,0x849385};
    static const unsigned skin[]={0xf2c7a4,0xd9a47e,0xbd805d,0x8d5841,0x624538};
    DrawCandidate list[48];int count=0;
    for(int i=0;i<y->people.count;i++){
        const YPerson *p=y->people.active+i;
        Vec d=sub(p->p,eye),v=rotate(sum(d,(Vec){0,.9f,0}));float distance=dot(d,d);
        if(distance>72*72 || v.z+2<nearZ || fabsf(v.x)>v.z*halfX+2.8f || fabsf(v.y)>v.z*halfY+2.5f)continue;
        insert_candidate(list,&count,48,i,distance);
    }
    faceLimit=limit;
    for(int i=0;i<count && sceneVertices+25<=limit;i++){
        const YPerson *p=y->people.active+list[i].id;
        Vec joints[Y_PEOPLE_JOINTS];yp_joints(y,p,joints);
        unsigned shirt=p->enemy?0x3c5875:clothes[p->outfit%8],faceColor=skin[p->skin%5];
        if(p->reaction==YP_GUARD)shirt=0x7e4b45;
        person_link(joints[YP_HIP],joints[YP_CHEST],.21f,shirt);
        box(joints[YP_HEAD],(Vec){.135f,.17f,.13f},0,0,WHITE,faceColor);
        if(y->people.prefs.detail && list[i].distance<30*30 && sceneVertices+85<=limit){
            for(int j=YP_SHOULDER_A;j<Y_PEOPLE_JOINTS;j++){
                int arm=j<=YP_HAND_B;
                unsigned color=j==YP_HAND_A || j==YP_HAND_B?faceColor:arm?shirt:0x303e50;
                person_link(joints[yp_parent[j]],joints[j],arm?.055f:.073f,color);
            }
            if(p->enemy)box(sum(joints[YP_HEAD],(Vec){0,.15f,0}),(Vec){.16f,.045f,.15f},0,0,WHITE,0x253449);
            if(y->people.prefs.detail==2 && list[i].distance<12*12){
                float c=cosf(p->yaw),s=sinf(p->yaw);
                for(int side=-1;side<=1;side+=2){
                    Vec q=sum(joints[YP_HEAD],(Vec){s*.134f+c*side*.056f,.035f,c*.134f-s*side*.056f});
                    box(q,(Vec){.018f,.018f,.018f},0,0,WHITE,0x2c2933);
                }
                person_link(joints[YP_HIP],sum(joints[YP_HIP],(Vec){0,.07f,0}),.225f,0x253144);
            }
        }else{
            person_link(joints[YP_HIP],joints[YP_FOOT_A],.065f,0x303e50);
            person_link(joints[YP_HIP],joints[YP_FOOT_B],.065f,0x303e50);
        }
    }
}
static int coarse_reservation(const Yard *y,const Piece *b){
    if(b->state!=Y_FIXED || b->broken||yard_construction_partial(b))return 15;
    Vec d=sub(b->p,eye);int hidden=covered(y,b),faces=0;
    if(!(hidden&1) && fabsf(d.x)>b->r.x)faces++;
    if(!(hidden&2) && fabsf(d.y)>b->r.y)faces++;
    if(!(hidden&4) && fabsf(d.z)>b->r.z)faces++;
    /* A floor in the middle of a facade usually exposes one face, not
       three. Over-reserving all three for hundreds of distant bays can
       otherwise starve the actual room the player is standing in. */
    const Facade *g=y->building+b->group;
    int roof=(int)(b-y->body)+g->width>=g->end&&yard_construction_pitched(g);
    return faces*5+(roof?30:0);
}
static const YFragment *selected_fragment(const Yard *y,int index,uint32_t serial){
    if((unsigned)index>=(unsigned)y->fragments.count||!serial)return NULL;
    const YFragment *f=y->fragments.body+index;
    return f->state&&f->serial==serial?f:NULL;
}
static int fragment_solid(const YFragment *f){
    if(!f||!f->state)return 0;
    Vec d=sub(f->p,eye);if(dot(d,d)>52*52)return 0;
    int before=sceneVertices;
    YardMember member={.p=f->p,.r=f->r,.roll=f->roll,.tilt=f->tilt,.shape=f->shape,
        .restRoll=f->restRoll,.restTilt=f->restTilt};
    construction_solid(member,NULL,native_material(f->material),f->color);
    return sceneVertices>before;
}
static void architecture(const Yard *y){
    DrawCandidate rooms[Y_BODIES];int remaining=0,reserve=0;
    for(int i=0;i<y->count;i++){
        const Piece *b=y->body+i;
        if(b->kind!=Y_ROOM || b->group<0 || structural_band(b)<0)continue;
        Vec d=sub(b->p,eye);insert_candidate(rooms,&remaining,Y_BODIES,i,dot(d,d));
        reserve+=coarse_reservation(y,b);
    }
    int count=remaining,urgent=0;
    const YFragment *held=selected_fragment(y,y->heldFragment,y->heldFragmentSerial);
    const YFragment *hook=selected_fragment(y,y->hookFragment,y->hookFragmentSerial);
    /* Protect visible carry feedback as well as the underlying identity.
       Charge these faces to the existing fragment/world budget. */
    int priorityStart=sceneVertices;
    faceLimit=sceneVertices+60;
    if(faceLimit>Y_WORLD_VERTEX_LIMIT)faceLimit=Y_WORLD_VERTEX_LIMIT;
    int priorityDrawn=fragment_solid(held);
    if(hook!=held)priorityDrawn+=fragment_solid(hook);
    int priorityVertices=sceneVertices-priorityStart;
    /* The occupied bay and adjacent interaction rooms must never lose
       their collidable furniture to a reservation for distant scenery. */
    for(int pass=0;pass<2;pass++)for(int i=0;i<count && urgent<4;i++){
        int id=rooms[i].id;if(id<0)continue;
        const Piece *b=y->body+id;
        if(pass==0?id!=y->interior:
           (rooms[i].distance>8*8 || fabsf(b->p.y-eye.y)>1.6f))continue;
        int available=Y_WORLD_VERTEX_LIMIT-sceneVertices;
        if(available<5)break;
        int allowance=available>900?900:available;
        faceLimit=sceneVertices+allowance;structural_building(y,b,id,allowance);
        reserve-=coarse_reservation(y,b);rooms[i].id=-1;remaining--;urgent++;
    }
    /* Remaining detail stays within the established world-vertex cap. */
    int spare=Y_WORLD_VERTEX_LIMIT-sceneVertices-reserve;
    if(spare<0)spare=0;
    moved_furniture(y,sceneVertices+(spare>650?650:spare));
    spare=Y_WORLD_VERTEX_LIMIT-sceneVertices-reserve;
    if(spare>0)stairs(y,sceneVertices+(spare>500?500:spare));
    spare=Y_WORLD_VERTEX_LIMIT-sceneVertices-reserve;
    if(spare>0)population(y,sceneVertices+(spare>1000?1000:spare));
    spare=Y_WORLD_VERTEX_LIMIT-sceneVertices-reserve;
    if(spare>0){
        int available=Y_FRAGMENT_VERTEX_LIMIT-priorityVertices;
        faceLimit=sceneVertices+(spare>available?available:spare);
        for(int i=y->fragments.count-1,drawn=priorityDrawn;i>=0 && drawn<110 && sceneVertices+5<=faceLimit;i--){
            const YFragment *f=y->fragments.body+i;
            if(f!=held&&f!=hook)drawn+=fragment_solid(f);
        }
    }
    for(int i=0;i<count;i++){
        if(rooms[i].id<0)continue;
        int available=Y_WORLD_VERTEX_LIMIT-sceneVertices;
        if(available<5)break;
        reserve-=coarse_reservation(y,y->body+rooms[i].id);
        int allowance=available-reserve;
        if(allowance<15)allowance=available/remaining;
        int maximum=rooms[i].distance<12*12?600:rooms[i].distance<24*24?360:160;
        if(allowance>maximum)allowance=maximum;
        --remaining;if(allowance<5)continue;
        faceLimit=sceneVertices+allowance;
        structural_building(y,y->body+rooms[i].id,rooms[i].id,allowance);
    }
    faceLimit=0;
}
static void panel(float x,float y,float w,float h,float z,unsigned top,unsigned bottom){
    float uv=.5f/256;
    vertex(x,y,z,uv,uv,top,0);vertex(x+w,y,z,uv,uv,top,0);
    vertex(x,y+h,z,uv,uv,bottom,0);vertex(x+w,y+h,z,uv,uv,bottom,1);
}
static void bar(int x,int y,int w,int h,unsigned color){
    panel(x,y,w,h,6,color,color);
}
static void label(int x,int y,const char *s,int size,unsigned color){
    for(;*s;s++,x+=size*6){
        int i=*s-32;
        if(i<=0 || i>=96)continue;
        float u=(i%32)*8.f/256,v=(168+(i/32)*8.f)/256;
        float r=x+5*size,b=y+7*size;
        vertex(x,y,8,u,v,color,0);vertex(r,y,8,u+5.f/256,v,color,0);
        vertex(x,b,8,u,v+7.f/256,color,0);vertex(r,b,8,u+5.f/256,v+7.f/256,color,1);
    }
}
/* The job ticket is a small pixel-art skyline. Only the paused board
   submits it, so changing selection never needs a new texture. */
static void ticket(int job,unsigned accent){
    static const unsigned skies[]={0x38306a,0x2693ae,0x883867,0x197382,0x407bc2,0x743769};
    const int x=326,y=116;
    panel(x,y,246,111,6,skies[job],job==Y_ARCADE?0x8bede3:0xffac66);
    for(int i=-4;i<=4;i++){
        int r=24-i*i;
        panel(x+172-r,y+31+i*5,2*r,5,6.1f,PAPER3,0xffde91);
    }
    for(int i=0;i<12;i++){
        int h=14+(i*31+job*11)%44;
        panel(x+i*21,y+111-h,15,h,6.2f,0x674966,0x2c3151);
    }
    if(job==Y_NIGHT || job==Y_ARCADE){
        for(int k=0;k<1+(job==Y_ARCADE);k++)for(int i=0;i<7;i++){
            int cx=x+(k?145:40)+i*(k?1:3),cy=y+98-i*13;
            panel(cx,cy,68,13,6.4f,0x18233c,0x24203a);
            for(int j=0;j<4;j++)panel(cx+5+j*15,cy+2,12,8,6.6f,
                k?MINT3:PAPER3,k?0x2dcab8:GOLD3);
        }
    }else if(job==Y_FOUNDRY){
        for(int k=0;k<2;k++){
            int cx=x+68+k*110,cy=y+30;
            unsigned c=k?MINT3:GOLD3;
            panel(cx-5,cy-20,10,92,6.3f,INK3,INK3);
            panel(cx-6,cy+56,12,12,6.4f,c,c);
            for(int i=0;i<7;i++){
                int r=i==0?12:i==1?20:i<5?24:30+(i-5)*6;
                panel(cx-r,cy+i*8,2*r,8,6.5f,c,c);
            }
            panel(cx-18,cy+16,6,16,6.6f,PAPER3,PAPER3);
        }
        panel(x,y+8,246,9,6.6f,INK3,INK3);
    }else if(job==Y_DOCKS){
        for(int i=0;i<6;i++){
            int cx=x+14+i*38,cy=y+38+(i%3)*7;
            unsigned c=i<3?GOLD3:MINT3;
            panel(cx,cy,24,60,6.5f,c,shade(c));
            panel(cx,cy+12,24,6,6.6f,INK3,INK3);
        }
    }else{
        for(int i=0;i<2;i++)panel(x+28+i*168,y+72,16,39,6.4f,INK3,INK3);
        panel(x,y+65,246,11,6.5f,INK3,INK3);
        for(int i=0;i<3;i++){
            int cx=x+4+i*81;
            unsigned c=job==Y_RUSH?GOLD3:i==1?MINT3:0xfa7462;
            panel(cx,y+31,74,32,6.6f,c,shade(c));
            for(int j=0;j<4;j++)panel(cx+5+17*j,y+36,13,14,6.7f,INK3,0x413452);
            panel(cx,y+56,74,3,6.7f,PAPER3,PAPER3);
        }
    }
    panel(x,y+106,246,5,7,accent,accent);
}
static void board(const Yard *y){
    if(y->hub&&y->board==4){
        panel(36,23,568,434,5,0x232441,0x10172b);bar(36,23,568,4,GOLD3);
        label(66,45,"CITY DISPATCH",3,GOLD3);
        char status[64];snprintf(status,sizeof status,"%d / 1001 PROPERTIES   %d / 6 MISSIONS",y->hubLevels,y->hubMissions);
        label(66,87,status,2,MINT3);
        label(66,111,y->hubSave==GH_CAMPAIGN_SAVED?"CAMPAIGN SAVED":y->hubSave==GH_CAMPAIGN_SAVE_FAILED?"SAVE FAILED - PROGRESS IN MEMORY":"SESSION PROGRESS",2,PAPER3);
        int count=yard_hub_rows(y);
        const char *const rows[]={y->hubLevels||y->hubMissions?"CONTINUE CAMPAIGN":"START CAMPAIGN",
            "ORIGINAL STORY","PRACTICE JOBS","DISTRICT STREETS",count==6?"RETRY SAVE":"KEEP EXPLORING","KEEP EXPLORING"};
        for(int i=0;i<count;i++){
            bar(66,145+i*39,508,33,i==y->cursor?0x314b65:0x1d2840);
            label(88,156+i*39,rows[i],2,i==y->cursor?GOLD3:PAPER3);
        }
        label(66,401,"A SELECT   B EXPLORE",2,MINT3);
        yard_hub_next(y,status);label(66,428,status,2,PAPER3);return;
    }
    static const char *const title[]={"MIDNIGHT SALVAGE","DAWN EXPRESS","FOUNDRY CHIMES","DOMINO DOCKS","GLASS ARCADE","RUSH HOUR"};
    static const char *const hint[][3]={
        {"DROP THE TRAM","THEN AIM LOW AT","CROWN TOWER"},
        {"HIT THE TEAL CAR","SEND IT THROUGH","BAY 08"},
        {"RING BOTH BELLS","TO BRING DOWN","THE GALLERIES"},
        {"TIP BOTH ROWS","TO TOPPLE THE","WAREHOUSE"},
        {"HIT BOTH TOWERS","AT STREET LEVEL","IN EITHER ORDER"},
        {"BREAK THE SPAN","DROP ALL THREE","GOLD CARS"}
    };
    static const unsigned hue[]={GOLD3,MINT3,0xff9870,0x8af5bf,0x80dbff,0xff93b0};
    int n=y->cursor;
    panel(36,23,568,434,5,0x232441,0x10172b);
    bar(36,23,568,4,GOLD3);
    for(int i=0;i<3;i++)for(int j=0;j<5;j++)bar(59+11*i-j*2,40+5*j,7,5,i==2?GOLD3:0xfa7058);
    label(102,42,y->hub?"CITY HUB":y->story==2?"CAMPAIGN":"WRECK RUN",3,PAPER3);
    if(!y->hub)label(282,42,"3D",3,GOLD3);
    int done=0;
    for(int i=0;i<Y_JOBS;i++){
        int won=y->cleared&(1<<i);
        done+=!!won;
        bar(410+i*28,60,24,5,won?MINT3:0x49516e);
    }
    char progress[]="0 / 6 CLEARED";progress[0]+=done;
    label(410,39,progress,2,MINT3);
    static const char *const tabs[]={"JOBS","OPTIONS","CONTROLS"};
    label(60,82,"<",2,MINT3);label(568,82,">",2,MINT3);
    for(int i=0;i<3;i++){
        int x=84+159*i,selected=y->board==i+1;
        if(y->hub&&!i)continue;
        bar(x,75,153,28,selected?0x2a4d62:0x23304a);
        if(selected)panel(x,100,153,3,7,MINT3,MINT3);
        label(x+22,82,tabs[i],2,selected?GOLD3:PAPER3);
    }
    if(y->board==2){
        static const char *const names[]={"CORNER MODEL","IMPACT CAMERA","CONTROL HINTS","BUMP MAPPING","PEDESTRIANS","ENEMIES","CROWD DETAIL","RAGDOLLS","POPULATION","RAGDOLL CAPACITY"};
        static const char *const help[]={"SHOW MANDEX DURING A LAUNCH","PULL BACK WHEN A TOWER FALLS","SHOW THE BOTTOM BUTTON GUIDE","LIGHT SURFACE GROOVES AND SEAMS","CIVILIANS VISIT AND REACT","GUARDS HEAR AND INVESTIGATE","DETAIL NEAR THE PLAYER","ARTICULATED IMPACT BODIES","PERSISTENT LOCAL IDENTITIES","SIMULTANEOUS IMPACT BODIES"};
        static const char *const level[]={"OFF","LOW","MEDIUM","HIGH"};
        static const char *const detail[]={"LOW","MEDIUM","HIGH"};
        static const char *const ragdolls[]={"OFF","RELAXED","FULL"};
        static const char *const multiplier[]={"1X","4X","16X","64X","128X"};
        static const char *const capacity[]={"32","64","128","192"};
        int first=y->option<5?0:y->option-4;
        for(int rowIndex=0;rowIndex<5;rowIndex++){
            int i=first+rowIndex,row=114+rowIndex*49;
            const char *value;
            if(i<4)value=y->settings&(1u<<i)?"OFF":"ON";
            else{
                int v=yp_value(y,i-4);
                value=i<6?level[v]:i==6?detail[v]:i==7?ragdolls[v]:i==8?multiplier[v]:capacity[v];
            }
            bar(66,row,508,45,y->option==i?0x28475f:0x1e2840);
            if(y->option==i){panel(66,row,5,45,7,GOLD3,GOLD3);label(78,row+9,">",2,GOLD3);}
            label(98,row+8,names[i],2,PAPER3);
            label(98,row+29,help[i],1,0xb5c5d6);
            label(464,row+8,value,2,MINT3);
        }
        label(91,369,y->option<5?"1-5 OF 10   DOWN FOR MORE":"SCROLL UP FOR DISPLAY OPTIONS",2,GOLD3);
        label(91,390,"SETTINGS LAST UNTIL POWER OFF",1,0xb5c5d6);
        bar(66,404,508,36,0x273d54);
        label(100,415,"UP DOWN SELECT   A CHANGE   B BACK",2,MINT3);
        return;
    }
    if(y->board==3){
        static const char *const keys[]={"D-PAD","STICK","HOLD X","X IN AIR","A   /   B","R   /   L","Y OR START","WINCH KIT","HOLD X","B"};
        static const char *const action[]={"MOVE","LOOK AND AIM","RELEASE TO LAUNCH","DIVE OR USE AIR POWER","JUMP   /   PUNCH","POWER  /   SLOW MOTION","PAUSE AND OPEN MENU","CLEAR A JOB TO UNLOCK","PULL AND RELEASE TO THROW","PULSE"};
        for(int i=0;i<10;i++){
            int row=116+27*i;
            bar(66,row,508,25,i==7?0x314b65:i%2?0x202d43:0x1b233a);
            label(88,row+6,keys[i],2,i==7?GOLD3:MINT3);
            label(248,row+6,action[i],2,PAPER3);
        }
        label(89,415,"B BACK TO JOBS",2,GOLD3);return;
    }
    for(int i=0;i<Y_JOBS;i++){
        int row=116+i*37,sel=i==n;
        char number[]="01";number[1]+=i;
        bar(63,row,251,33,sel?0x314b65:0x1d2840);
        panel(63,row,sel?6:3,33,7,hue[i],hue[i]);
        label(76,row+10,y->cleared&(1<<i)?"OK":number,2,hue[i]);
        label(108,row+10,title[i],2,sel?GOLD3:PAPER3);
    }
    ticket(n,hue[n]);
    label(338,239,y->cleared&(1<<n)?"JOB CLEARED":n==y->job && y->time>0?"IN PROGRESS":"YOUR JOB",2,hue[n]);
    for(int i=0;i<3;i++)label(338,263+i*21,hint[n][i],2,PAPER3);
    bar(63,342,509,2,0x52627a);
    label(77,356,yard_can_continue(y)?"L CONTINUE":!y->story&&y->done?"L PLAY NEXT JOB":y->tools?"HOLD X PULL   RELEASE TO THROW":"HOLD X CHARGE   RELEASE TO FLY",2,PAPER3);
    label(77,379,!y->unlocked?"CLEAR A JOB TO UNLOCK THE WINCH":y->flying?"LAND TO CHANGE KIT":
        y->tools?"R SWITCH TO MANDEX":"R EQUIP WINCH AND PULSE",2,0xffba83);
    bar(63,406,510,36,0x243e54);
    label(78,417,y->cursor==y->job && y->time>0?"A RESUME":"A PLAY",2,MINT3);
    label(218,417,y->story==1?"X REBUILD    B LEAVE":"X REBUILD    B CITY HUB",2,PAPER3);
}
static void sight(int x,int y,int length,int gap,unsigned color){
    bar(x-length,y-1,length-gap,3,color);bar(x+gap,y-1,length-gap,3,color);
    bar(x-1,y-length,3,length-gap,color);bar(x-1,y+gap,3,length-gap,color);
}
/* The serving fork uses its own depth range between the near plane
   and the HUD so that a carried tram cannot cover the winch. */
static void fork_bar(float x,float y,float w,float h,float z,unsigned color){
    float u=.5f/256;
    vertex(x,y,z,u,u,color,0);vertex(x+w,y-.6f*w,z,u,u,color,0);
    vertex(x+h*.85f,y+h,z,u,u,shade(color),0);
    vertex(x+w+h*.85f,y-.6f*w+h,z,u,u,shade(color),1);
}
static void serving_fork(const Yard *y,int attached){
    int x=459,h=370+(int)(y->flash>0?y->flash*90:0);
    unsigned light=attached?MINT3:GOLD3;
    fork_bar(x+12,h+16,78,144,4,INK3);
    fork_bar(x+18,h+18,66,144,4.05f,0x9e5141);
    fork_bar(x+31,h+21,41,140,4.1f,0x482e4b);
    for(int i=0;i<3;i++){
        int a=x-44+40*i,b=h-46-24*i;
        fork_bar(a,b,19,74,4.15f,INK3);
        fork_bar(a+3,b+1,12,70,4.2f,0xd8723f);
        fork_bar(a+3,b+1,8,31,4.25f,light);
    }
    fork_bar(x-1,h+11,116,34,4.3f,INK3);
    fork_bar(x+3,h+13,109,26,4.35f,0xe68549);
    fork_bar(x+9,h+14,98,15,4.4f,0x632f40);
    fork_bar(x+39,h-3,40,12,4.45f,light);
}
#include "../core/sling_hands.h"
static float modelX,modelY,modelScale;
static inline void model_vertex(SlingPoint p,unsigned color,int last){
    const float uv=.5f/256;
    vertex(modelX-modelScale*p.x,modelY-modelScale*p.y,4.1f+p.z*.03f,uv,uv,color,last);
}
static inline void sling_quad(SlingPoint a,SlingPoint b,SlingPoint c,SlingPoint d,unsigned color){
    model_vertex(a,color,0);model_vertex(b,color,0);model_vertex(c,color,0);model_vertex(d,color,1);
}
static void fists(const Yard *y){
    int power=y->flying?y->flight:y->power;
    static const unsigned cuffs[Y_POWERS]={0xd23842,0x84ad39,MINT3,0x91e448,0xff612d,
                                           0xc161b2,0x648cdf,0xffad38,0x38c6fa};
    unsigned cuff=cuffs[power];
    const SlingPose *p=&y->pose;
    if(!(y->settings&Y_HIDE_MODEL) && (y->flying || y->charging || (p->show>0 && y->fist<=0))){
        modelScale=4.35f;
        modelX=524+5*y->charge;modelY=329+5*y->charge;
        sling_model(p,y->charge,y->diving,cuff,0);
        return;
    }
    modelX=320;modelY=240;modelScale=3.84f;
    float reach=y->fist>0?sinf(y->fist*11.22f):0;
    sling_hands(p,reach,cuff,0,4.f/3);
    if(y->pitch<-.18f){
        int top=478+(int)((y->pitch+.18f)*108-14*p->belly.x);
        int mid=320+(int)(p->sway.x*18);
        for(int i=-4;i<=4;i++)panel(mid-17+34*i,top+i*i*4,34,140,4,0xffcc98,0xc96551);
        panel(mid-8,top+45,16,7,4.1f,0x964142,0xca604e);
        panel(mid-104,top+96,208,23,4.1f,0xff759b,0xe42b48);
    }
}
static void hud(const Yard *y){
    if(y->hub){
        panel(28,24,584,69,5,INK3,0x1d283c);bar(28,24,4,69,GOLD3);
        label(44,35,"CITY HUB",2,GOLD3);
        label(44,61,yard_hub_dispatch(y)?"Y DISPATCH: CAMPAIGN / STORY / PRACTICE":"FIND THE GOLD DISPATCH SIGN - Y TO TALK",2,PAPER3);
        char progress[48];snprintf(progress,sizeof progress,"%d / 1001   %d / 6",y->hubLevels,y->hubMissions);
        label(350,35,progress,2,MINT3);
        if(y->tools)serving_fork(y,y->held>=0||y->hook>=0);else fists(y);
        sight(320,240,11,5,PAPER3);
        if(y->talkTicks>0){
            panel(48,337,544,71,5,INK3,0x1d283c);label(64,349,yard_hub_name(y),2,GOLD3);
            label(64,378,yard_hub_line(y),2,PAPER3);
        }
        if(y->guardWarning>0)label(44,109,"GUARDS ALERT",2,0xff9983);
        if(!(y->settings&Y_HIDE_HINTS)){
            bar(48,424,544,30,INK3);label(64,432,"Y TALK / DISPATCH   START OPTIONS",2,PAPER3);
        }
        return;
    }
    int foundry=y->job==Y_FOUNDRY;
    int docks=y->job==Y_DOCKS,arcade=y->job==Y_ARCADE,rush=y->job==Y_RUSH;
    unsigned accent=docks?0x80f3db:y->express?MINT3:foundry?0xff9377:GOLD3;
    const char *goal=yard_can_continue(y)?(y->story==2?"START: CONTINUE CAMPAIGN":"START: CONTINUE STORY"):y->done?"JOB COMPLETE":arcade?
        (y->progress==1?"TOPPLE EAST TOWER":y->progress==2?"TOPPLE WEST TOWER":"TOPPLE BOTH TOWERS"):
        rush?(y->body[y->bridge+2].state==Y_FIXED?"BREAK A RED PIER":"DROP THE GOLD CARS"):docks?
        (y->lanes==3?"BRING DOWN CROWN":y->lanes==1?"TIP THE TEAL ROW":y->lanes==2?"TIP THE GOLD ROW":"TIP BOTH ROWS"):foundry?
        (y->rung==1?"RING THE TEAL BELL":y->rung==2?"RING THE GOLD BELL":"RING BOTH BELLS"):
        !y->trainDown?
        (y->express?"HIT EXPRESS 08":"DROP THE NIGHT TRAM"):
        (y->express?"DELIVER TO FEAST DEPOT":"TOPPLE CROWN TOWER");
    panel(28,24,306,61,5,INK3,0x1d283c);bar(28,24,4,61,accent);
    label(44,35,arcade?"05 / GLASS ARCADE":rush?"06 / RUSH HOUR":docks?"04 / DOMINO DOCKS":foundry?"03 / FOUNDRY CHIMES":y->express?"02 / DAWN EXPRESS":"01 / MIDNIGHT SALVAGE",2,accent);
    label(44,60,goal,2,PAPER3);
    if(!y->done){
        int next=y->bridge;
        if(docks)while(next<y->bridge+10 && y->body[next].state!=Y_FIXED)next++;
        Vec target=arcade?(Vec){y->building[y->progress&1].x,1.5f,15}:
            rush?(y->body[y->bridge+2].state==Y_FIXED?y->body[y->bridge].p:(Vec){0,6,4}):docks?(next==y->bridge+10?(Vec){0,3,27}:y->body[next].p):foundry?y->body[y->bell+(y->rung&1)].p:!y->trainDown?y->body[y->tram].p:(Vec){0,y->express?3.9f:1.5f,26};
        Vec p=rotate(sub(target,eye));
        if(p.z<=0 || fabsf(p.x)*lens>p.z*290)
            label(p.x<0?28:590,225,p.x<0?"<":">",4,accent);
    }
    panel(440,24,172,38,5,INK3,0x1d283c);
    char digits[]="0000000  X0";
    int score=y->score;
    for(int i=6;i>=0;i--){digits[i]+=(score%10);score/=10;}
    digits[10]+=y->chain;label(460,36,digits,2,accent);
    if(y->guardWarning>0){
        bar(440,68,172,25,INK3);label(451,76,"GUARDS ALERT",2,0xff9983);
    }
    if(y->stamina<99.f){
        float stamina=y->stamina<0?0:y->stamina>100?1:y->stamina*.01f;
        bar(440,96,172,6,INK3);bar(442,98,(int)(168*stamina),2,MINT3);
    }
    if(y->persistenceFull){
        bar(73,101,494,39,INK3);
        label(88,110,"TOWN DAMAGE RECORD FULL",2,GOLD3);
        label(88,128,"REBUILD THIS JOB TO EXPLORE FURTHER",1,PAPER3);
    }
    if(y->interior>=0 && y->interior<y->count && y->body[y->interior].kind==Y_ROOM && !(y->settings&Y_HIDE_HINTS)){
        int floor=y->floor<0?0:y->floor;
        int bay=y->interior;
        {
            char location[40];
            const char *room=yard_room_name(y,bay);
            int n=0;for(;room[n] && n<27;n++)location[n]=room[n];
            location[n++]=' ';location[n++]='/';location[n++]=' ';location[n++]='F';
            if(floor+1>=10)location[n++]='0'+(floor+1)/10;
            location[n++]='0'+(floor+1)%10;location[n]=0;
            bar(28,89,306,24,INK3);label(44,97,location,1,MINT3);
            if(!yard_furniture_remaining(y,bay))label(269,97,"CLEARED",1,GOLD3);
        }
    }
    if(y->cutaway>.25f && y->cutaway<2.95f)return;
    if(arcade || rush){
        int n=arcade?2:3;
        for(int i=0;i<n;i++){
            int on=y->progress&(1<<i);
            bar(44+i*276/n,80,276/n-5,4,on?MINT3:0x49627c);
            if(on || y->tools)continue;
            Vec mark;
            if(arcade)mark=(Vec){y->building[i].x,1.5f,15};
            else if(y->body[y->bridge+2].state==Y_FIXED){
                if(i==2)continue;
                mark=y->body[y->bridge+i].p;
            }else mark=y->body[y->tram+(i==0?3:i==1?0:4)].p;
            Vec p=rotate(sub(mark,eye));
            if(p.z>1 && fabsf(p.x)*lens<300*p.z && fabsf(p.y)*lens<200*p.z)
                sight(320+lens*p.x/p.z,240-lens*p.y/p.z,16,10,i?MINT3:GOLD3);
        }
    }
    if(docks)for(int i=0;i<10;i++){
        const Piece *b=y->body+y->bridge+i;
        unsigned color=i<5?GOLD3:MINT3;
        bar(44+i*27+(i>=5?8:0),80,24,4,b->state==Y_FIXED?0x49627c:color);
        if(i%5 && b[-1].state==Y_FIXED)continue;
        if(b->state!=Y_FIXED)continue;
        Vec p=rotate(sub(b->p,eye));
        if(p.z>nearZ)sight(320+lens*p.x/p.z,240-lens*p.y/p.z,16,10,color);
    }
    if(foundry)for(int i=0;i<2;i++){
        int on=y->rung&(1<<i);
        bar(44+i*143,80,136,4,on?MINT3:0x49627c);
        if(on || (y->tools && y->held<0))continue;
        Vec p=rotate(sub(y->body[y->bell+i].p,eye));
        if(p.z>nearZ)sight(320+lens*p.x/p.z,240-lens*p.y/p.z,18,12,i?MINT3:GOLD3);
    }
    int held=y->held>=0||selected_fragment(y,y->heldFragment,y->heldFragmentSerial);
    int hooked=y->hook>=0||selected_fragment(y,y->hookFragment,y->hookFragmentSerial);
    int attached=held||hooked;
    if(y->tools)serving_fork(y,attached);else if(!y->cutaway || y->cutaway>2.95f || y->cutaway<.25f)fists(y);
    if(y->tools && (attached || y->flash>0)){
        for(int j=0;j<14;j++)bar(330+j*12,250+j*10,7,5,attached?MINT3:GOLD3);
    }
    if(y->express && y->trainDown && !y->done){
        Vec dock=rotate(sub((Vec){0,3.9f,26},eye));
        if(dock.z>nearZ){
            int x=320+lens*dock.x/dock.z,h=240-lens*dock.y/dock.z;
            sight(x,h,16,11,MINT3);
        }
    }
    sight(320,240,13,4,INK3);sight(320,240,11,5,attached?MINT3:PAPER3);
    bar(319,239,3,3,accent);
    if(y->settings&Y_HIDE_HINTS)return;
    const YFragment *fragment=selected_fragment(y,y->targetFragment,y->targetFragmentSerial);
    if(fragment||(y->targetLayer>=0&&y->targetMember>=0&&y->target>=0&&y->target<y->count)){
        const char *name=fragment?yard_construction_name(fragment->member,fragment->part):
            yard_construction_name(y->targetMember,y->targetLayer);
        int n=0;while(name[n])n++;
        int width=n*6+18;if(width<162)width=162;
        bar(320-width/2,292,width,36,INK3);label(320-n*3,299,name,1,PAPER3);
        label(253,313,fragment?"LOOSE COMPONENT":"BREAK TO RELEASE",1,MINT3);
    }else if(y->targetPart>=0 && y->target>=0){
        YardFurnishing part;
        if(yard_furniture_at(y,y->target,y->targetPart,&part) && part.state!=Y_SPENT){
            const char *name=yard_furniture_name(part.fixture);int n=0;
            while(name[n])n++;
            int width=n*6+18;if(width<162)width=162;
            bar(320-width/2,292,width,36,INK3);
            label(320-n*3,299,name,1,PAPER3);
            label(253,313,part.state==Y_FIXED?"BREAK TO RELEASE":"LOOSE COMPONENT",1,MINT3);
        }
    }
    if(!y->tools){
        static const char *const names[Y_POWERS]={"BODY SLING","BEANS","TOWEL","SPLAT","TURBO","QUAKE","BREAKER","BURP","AIR VALVE"};
        static const char *const tips[Y_POWERS]={"HOLD X TO LAUNCH","X IN AIR FOR JET","GLIDE FURTHER",
            "GOO ON IMPACT","FASTER LAUNCH","DIVE FOR QUAKE","PIERCE ONE WALL","X IN AIR TO BURP","WIDER BODY HIT"};
        int mode=y->flying?y->flight:y->power;
        int grab=fragment&&y->targetDistance<=4&&!y->flying&&!y->charging&&fabsf(y->vy)<.5f;
        const char *prompt=held?"RELEASE X TO THROW":hooked?"HOLD X TO CATCH":grab?"HOLD X TO GRAB":
            y->diving?"BELLY SLAM":y->flying?
            (!y->airAction && mode==Y_BEANS?"X FART JET":!y->airAction && mode==Y_BURP?"X BURP":"X BELLY SLAM"):
            y->charging?(y->charge>=1?"FULL   RELEASE X":
                y->express && !y->trainDown?"CHARGE TO FULL":"RELEASE X TO FLY"):
            y->done && !mode?"Y OPEN JOB MENU":tips[mode];
        panel(213,357,214,61,5,INK3,0x22283f);
        label(229,367,held?"CARRYING PART":hooked?"GRABBING PART":grab?"LOOSE COMPONENT":names[mode],2,GOLD3);
        label(223,392,prompt,2,PAPER3);
        if(y->charge>0)bar(213,413,(int)(214*y->charge),5,MINT3);
        bar(75,424,490,30,INK3);
        label(90,432,attached?"RELEASE X THROW   A JUMP   Y JOBS":
             y->charging?"B CANCEL   R POWER   L SLOW   Y JOBS":
             y->flying?"PAD STEER   X AIR MOVE   L SLOW   Y JOBS":
             "A JUMP  B PUNCH  R POWER  L SLOW  Y JOBS",2,PAPER3);
        return;
    }
    const char *hint=held?"RELEASE X TO THROW":hooked?"WINCHING":
        fragment?"HOLD X TO PULL":
        y->express && y->trainDown && !y->done?"HOLD X TO RECALL":
        foundry && !y->done && y->body[y->weight].state!=Y_FIXED?"HOLD X TO RECALL":
        y->targetPart>=0||yard_construction_target_layer(y)?"X PULL PART  B BREAK":
        foundry && y->target==y->weight?"HOLD X FOR WEIGHT":
        foundry && y->target>=0 && y->body[y->target].kind==Y_BELL?"HIT WITH A THROW":
        docks && y->target>=0 && y->body[y->target].kind==Y_SLAB?"B TIP SLAB":
        y->tram>=0 && y->target==y->tram?"HOLD X TO CATCH":y->target>=0?"X PULL  B PULSE":"";
    if(*hint){
        int len=0;
        while(hint[len])len++;
        int top=foundry?339:270;
        bar(312-len*6,top,len*12+16,26,INK3);label(321-len*6,top+6,hint,2,accent);
        if(hooked)bar(264,top+26,(int)(y->pull*325),4,MINT3);
    }
    bar(75,424,490,30,INK3);
    label(90,432,"PAD MOVE   STICK LOOK   L FOCUS   Y JOBS",2,PAPER3);
}
void yard_draw(const Yard *y){
    if(!texture){
        texture=pvr_mem_malloc(sizeof atlas);
        if(!texture)return;
        make_atlas();
    }
    sceneVertices=faceLimit=0;
    pvr_scene_begin();pvr_list_begin(PVR_LIST_OP_POLY);
    pvr_prim(&header,sizeof header);
    float t=y->cutaway;
    float cut=t>0?fminf(1,fminf((3.1f-t)*2.8f,t*1.8f)):0;
    cut=cut*cut*(3-2*cut);
    float yaw=y->yaw*(1-cut),pitch=y->pitch*(1-cut)+.24f*cut;
    sy=sinf(yaw);cy=cosf(yaw);sp=sinf(pitch);cp=cosf(pitch);
    eye=(Vec){y->eye.x*(1-.55f*cut),y->eye.y+4.3f*cut,y->eye.z-16*cut};
    view_axes();
    int foundry=y->job==Y_FOUNDRY;
    int day=y->express || y->job==Y_ARCADE;
    panel(0,0,640,480,.001f,y->job==Y_DOCKS?0x0a3650:day?0x4b94cf:foundry?0x502c65:0x151938,
          y->job==Y_DOCKS?0x52bcae:day?0xffdea3:foundry?0xff8650:0xb86184);
    Vec sun=rotate((Vec){-.52f,.59f,1});
    if(sun.z>.4f){
        float x=320+lens*sun.x/sun.z,h=240-lens*sun.y/sun.z;
        unsigned light=foundry?0xffcc74:day?0xffede2:0xffdda5;
        for(int i=-9;i<=9;i++){
            float w=sqrtf(96-i*i)*3;
            panel(x-w,h+i*3,2*w,3,.003f,light,light);
        }
    }
    if(y->job==Y_NIGHT)for(int i=0;i<57;i++){
        int x=(i*281)%640,h=(i*i*49)%300;
        panel(x,h,2,2,.002f,0xfadabc,PAPER3);
    }
    nRaised=nCandidates=weakest=0;
    bumpEnabled=bumpTexture && !y->board && !(y->settings&Y_NO_BUMP);
    street(y);
    if(y->hub){
        box((Vec){0,.95f,-10},(Vec){.07f,.95f,.07f},0,0,PLATE,0x36495a);
        box((Vec){0,2.35f,-10},(Vec){.94f,.46f,.10f},0,0,PLATE,GOLD3);
        for(int letter=0;letter<8;letter++)for(int row=0;row<5;row++){
            unsigned bits=yard_dispatch_row(letter,row);
            for(int col=0;col<3;){
                if(!(bits&(4u>>col))){col++;continue;}
                int first=col++;while(col<3&&(bits&(4u>>col)))col++;
                box((Vec){-.75f+letter*.2f+(first+col-1)*.025f,2.49f-row*.07f,-10.12f},
                    (Vec){(col-first)*.025f,.035f,.012f},0,0,WHITE,INK3);
            }
        }
    }
    architecture(y);
    if(nCandidates)light_faces(y,day,sun);
    if(y->board)board(y);
    else hud(y);
    flush();
    pvr_list_finish();
    if((nRaised || y->dustCount) && !y->board)draw_dust(y);
    pvr_scene_finish();
}
