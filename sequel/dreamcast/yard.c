/* Native counterpart of web/salvage.js. No campaign state, allocations
   or renderer dependencies. Every physics tick has a bounded workload. */
#include "yard.h"
#include "../core/campaign.h"
#include "yard_construction.h"
#include "../core/structure_load.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

_Static_assert(Y_BODIES>=7*12+5*(5+8+6+6+4+8)+3+7+7+18,"yard capacity");
static float limit(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static float random01(Yard *y){
    y->seed=y->seed*1664525u+1013904223u;
    return (y->seed>>8)*(1.f/16777216);
}
static void advance(Vec *p,Vec v,float dt){
    p->x+=v.x*dt;p->y+=v.y*dt;p->z+=v.z*dt;
}
static int add(Yard *y,int kind,Vec p,Vec r,uint32_t color){
    int i=y->count++;
    y->body[i]=(Piece){.kind=kind,.p=p,.r=r,.color=color,.group=-1};
    return i;
}
/* Match the browser bay profiles. Store inverse strength for SH-4. */
static const struct { float mass,invStrength,delay,bounce; unsigned chip; } profile[]={
    [YM_CONCRETE]={4,1,.067f,.12f,0xc6beb0},
    [YM_BRICK]={3,1/.84f,.048f,.19f,0xb97151},
    [YM_GLASS]={2,1/.66f,.032f,.23f,0xb8ebff},
    [YM_STEEL]={5,1/1.45f,.074f,.17f,0xffb653},
    [YM_STONE]={4.5f,1/1.18f,.061f,.09f,0xd8c6a1}
};
/* Mission bay mass/strength still uses the five original profiles above.
   Contact surfaces also include the finite wood and tile construction. */
static const float surface_bounce[]={
    [YM_CONCRETE]=.12f,[YM_BRICK]=.19f,[YM_GLASS]=.23f,[YM_STEEL]=.17f,
    [YM_STONE]=.09f,[YM_WOOD]=.23f,[YM_TILE]=.10f
};
_Static_assert(sizeof surface_bounce/sizeof surface_bounce[0]==YM_TILE+1,"all construction rebounds");
static int chipped(Yard *y,Piece *b,float load){
    if(b->kind!=Y_ROOM || b->state!=Y_FIXED)return 0;
    if(load<=0)return 1;
    b->strain=limit(b->strain+load*profile[b->material].invStrength,0,1);
    b->hits=(int)(4096*b->strain);
    y->building[b->group].dirty=1;
    return b->strain<1;
}
static float city_run(const Facade *g){return fminf(5.6f,(g->depth?g->depth:7)-3.2f);}
static Vec city_axis(const Facade *g,Vec p){
    if(g->side){float u=p.x;p.x=-g->side*p.z;p.z=u;}return p;
}
static Vec city_point(const Facade *g,float t,float lateral){
    float u=(g->width/2-(g->width-1)*.5f)*3;
    Vec p={u+lateral,0,g->front*(.5f-t)*city_run(g)};p=city_axis(g,p);
    p.x+=g->x;p.z+=g->z;return p;
}
static float city_along(const Facade *g,Vec p){
    return .5f+(g->side?g->side*g->front*(p.x-g->x):-g->front*(p.z-g->z))/city_run(g);
}
static float city_across(const Facade *g,Vec p){
    float u=(g->width/2-(g->width-1)*.5f)*3;
    return (g->side?p.z-g->z:p.x-g->x)-u;
}
int yard_member(const Facade *g,const Piece *b,int index,int slot,YardMember *m){
    if((unsigned)slot>=Y_MEMBER_COUNT || (b->broken&(1u<<slot)))return 0;
    *m=(YardMember){0};
    YardPlan plan=yard_plan(g->plan);
    int row=(index-g->first)/g->width,col=(index-g->first)%g->width;
    int top=index+g->width>=g->end,core=col==g->width/2;
    float D=g->depth?g->depth:7,half=D*.5f,side=(slot&1)?-1.f:1.f;
    int office=plan.kind==YP_OFFICE,industrial=plan.kind==YP_INDUSTRIAL;
    float sill=office?.33f:industrial?.92f:.72f;
    float window=office?2.08f:plan.kind==YP_RETAIL&&!row?1.98f:1.35f;
    float width=office?2.53f:plan.kind==YP_RETAIL?2.38f:1.95f;
    Vec p={0},r={0};unsigned color=plan.wall;int material=YM_BRICK;
    if(slot==0 || (slot>=16 && slot<=18)){
        float run=city_run(g),landing=(D-run)*.5f,strip=(3-1.84f)*.5f;
        p.y=1.36f;color=0xb7b3aa;material=YM_CONCRETE;
        if(core&&!top){
            if(slot==0 || slot==16){p.z=(slot==0?-1:1)*(D-landing)*.5f;r=(Vec){1.495f,.14f,landing*.5f};}
            else {p.x=(slot==17?-1:1)*(3-strip)*.5f;r=(Vec){strip*.5f,.14f,run*.5f};}
        }else{
            if(slot==17||slot==18)return 0;
            p.z=(slot==0?-1:1)*D*.25f;r=(Vec){1.495f,.14f,D*.25f};
        }
    }else if(slot>=19 && slot<=22){
        if(!core||top)return 0;
        float t=(slot-19+.5f)*.25f;
        p=(Vec){0,3*t-1.5f,g->front*(.5f-t)*city_run(g)};
        r=(Vec){.92f,.375f,city_run(g)*.125f};color=0xc1b6a6;material=YM_CONCRETE;
    }else if(slot==23){
        if(row)return 0;
        p.y=-1.4f;r=(Vec){1.495f,.09f,half};color=0x99958b;material=YM_CONCRETE;
    }else if(slot<=4){
        p.x=(slot&1)?-1.27f:1.27f;p.z=(slot<3?-1.f:1.f)*(half-.24f);
        r=(Vec){.17f,1.325f,.18f};color=plan.trim;material=b->material==YM_STEEL?YM_STEEL:YM_CONCRETE;
    }else if(slot<=6){
        p.y=1.13f;p.z=side*(half-.24f);r=(Vec){1.495f,.125f,.175f};color=plan.trim;material=YM_STEEL;
    }else if(slot<=10){
        if(!row && col==g->width/2 && side==g->front)return 0;
        p.z=side*(half-.05f);
        if(slot<=8){p.y=-1.38f+sill*.5f;r=(Vec){1.33f,sill*.5f,.09f};}
        else if(industrial && !row && side==g->front){p.y=.09f;r=(Vec){1.235f,1.17f,.06f};color=0x7c8588;material=YM_STEEL;}
        else{p.y=-1.38f+sill+window*.5f;r=(Vec){width*.5f,window*.5f,.03f};color=office?0x718e9c:0x8ba3ab;material=YM_GLASS;}
    }else if(slot<=12){p.y=1.12f;p.z=side*(half-.05f);r=(Vec){1.33f,.235f,.09f};}
    else if(slot<=14){
        if((slot==13&&col!=0)||(slot==14&&col!=g->width-1))return 0;
        p.x=slot==13?-1.46f:1.46f;r=(Vec){.09f,1.34f,half-.18f};
    }else{
        if(!top)return 0;
        p.y=1.61f;r=(Vec){1.49f,.11f,half};color=plan.roof;material=YM_CONCRETE;
    }
    p=city_axis(g,p);if(g->side){float h=r.x;r.x=r.z;r.z=h;}
    m->p=(Vec){b->p.x+p.x,b->p.y+p.y,b->p.z+p.z};m->r=r;m->color=color;m->material=material;return 1;
}
/* Navigation repeatedly visits the same few static bays. Keep its cache
   separate from render traversal, and compare every geometry input so a
   reset, streamed town, or modified fixture cannot leave a stale shape. */
typedef struct { int minX,maxX,minY,maxY,minZ,maxZ; } NavigationBounds;
static int navigation_coordinate(float value){
    uint32_t bits;memcpy(&bits,&value,sizeof bits);
    return (bits&0x7fffffffu)<0x48000000u;
}
static NavigationBounds navigation_bounds(Vec p,Vec r){
    /* Q6 is only a rejection test. Four units cover truncation and float
       rounding throughout this range; more distant coordinates fall back
       to the original float test instead of overflowing a conversion. */
    if(!navigation_coordinate(p.x)||!navigation_coordinate(p.y)||!navigation_coordinate(p.z)||
       !navigation_coordinate(r.x)||!navigation_coordinate(r.y)||!navigation_coordinate(r.z))
        return (NavigationBounds){INT32_MIN,INT32_MAX,INT32_MIN,INT32_MAX,INT32_MIN,INT32_MAX};
    return (NavigationBounds){yard_trunc_scaled(p.x-r.x,6)-4,yard_trunc_scaled(p.x+r.x,6)+4,
        yard_trunc_scaled(p.y-r.y,6)-4,yard_trunc_scaled(p.y+r.y,6)+4,
        yard_trunc_scaled(p.z-r.z,6)-4,yard_trunc_scaled(p.z+r.z,6)+4};
}
static NavigationBounds navigation_query(Vec next,float radius){
    if(!navigation_coordinate(next.x)||!navigation_coordinate(next.y)||!navigation_coordinate(next.z)||
       !navigation_coordinate(radius))
        return (NavigationBounds){INT32_MIN,INT32_MAX,INT32_MIN,INT32_MAX,INT32_MIN,INT32_MAX};
    int x=yard_trunc_scaled(next.x,6),y=yard_trunc_scaled(next.y,6),z=yard_trunc_scaled(next.z,6),r=yard_trunc_scaled(radius,6)+1;
    return (NavigationBounds){x-r,x+r,y+7,y+125,z-r,z+r};
}
static int navigation_intersects(const NavigationBounds *a,const NavigationBounds *b){
    return a->maxX>=b->minX&&a->minX<=b->maxX&&a->maxZ>=b->minZ&&a->minZ<=b->maxZ&&
        a->maxY>=b->minY&&a->minY<=b->maxY;
}
typedef struct { uint32_t p,r;int low,high; } NavigationAxis;
typedef struct { NavigationAxis x,z,y;unsigned valid; } NavigationBody;
static NavigationBody navigationBodies[128];
typedef struct { NavigationAxis x,z;unsigned valid; } SupportFootprint;
static SupportFootprint supportFootprints[128];
static void navigation_axis_refresh(NavigationAxis *c,uint32_t pb,uint32_t rb){
    float p,r;memcpy(&p,&pb,sizeof p);memcpy(&r,&rb,sizeof r);c->p=pb;c->r=rb;
    if(navigation_coordinate(p)&&navigation_coordinate(r)){
        c->low=yard_trunc_scaled(p-r,6)-4;c->high=yard_trunc_scaled(p+r,6)+4;
    }else{c->low=INT32_MIN;c->high=INT32_MAX;}
}
static inline int navigation_axis(NavigationAxis *c,unsigned *valid,unsigned bit,float p,float r,int low,int high){
    uint32_t pb,rb;memcpy(&pb,&p,sizeof pb);memcpy(&rb,&r,sizeof rb);
    if(!(*valid&bit)||c->p!=pb||c->r!=rb){*valid|=bit;navigation_axis_refresh(c,pb,rb);}
    return high>=c->low&&low<=c->high;
}
static int navigation_body_intersects(const Piece *b,int index,const NavigationBounds *q){
    NavigationBody *c=navigationBodies+((unsigned)index&127);
    /* Each axis has its own exact input key. A distant X match needs no
       Y/Z validation, even if another coordinate moved during this tick. */
    return navigation_axis(&c->x,&c->valid,1,b->p.x,b->r.x,q->minX,q->maxX)&&
        navigation_axis(&c->z,&c->valid,2,b->p.z,b->r.z,q->minZ,q->maxZ)&&
        navigation_axis(&c->y,&c->valid,4,b->p.y,b->r.y,q->minY,q->maxY);
}
typedef struct {
    const Facade *facade;const Piece *body;
    uint32_t position[3],depth,computed,present;
    int index,first,end,width,side,front,plan,material;
    YardMember member[Y_MEMBER_COUNT];
    NavigationBounds bounds[Y_MEMBER_COUNT];
} NavigationMembers;
static NavigationMembers navigationMembers[16];
static unsigned navigationLast,navigationNext;
typedef struct {
    const Facade *facade;uint32_t x,z,depth;int width,side,minX,maxX,minZ,maxZ;
    float halfX,halfZ;
    NavigationBounds bounds;
} NavigationLot;
static NavigationLot navigationLots[Y_BUILDINGS];
static void navigation_lot_refresh(NavigationLot *c,const Facade *g,uint32_t x,uint32_t z,uint32_t depth){
    float d=(g->depth?g->depth:7)*.5f,w=g->width*1.5f,hx=g->side?d:w,hz=g->side?w:d;
    *c=(NavigationLot){.facade=g,.x=x,.z=z,.depth=depth,.width=g->width,.side=g->side,.halfX=hx,.halfZ=hz,
        .minX=(int)(g->x-hx)-1,.maxX=(int)(g->x+hx)+1,.minZ=(int)(g->z-hz)-1,.maxZ=(int)(g->z+hz)+1,
        .bounds=navigation_bounds((Vec){g->x,0,g->z},(Vec){hx,0,hz})};
}
static inline const NavigationLot *navigation_lot(const Facade *g,int index){
    NavigationLot *c=navigationLots+index;uint32_t x,z,depth;
    memcpy(&x,&g->x,sizeof x);memcpy(&z,&g->z,sizeof z);memcpy(&depth,&g->depth,sizeof depth);
    if(c->facade!=g||c->x!=x||c->z!=z||c->depth!=depth||c->width!=g->width||c->side!=g->side)
        navigation_lot_refresh(c,g,x,z,depth);
    return c;
}
enum { NAV_CELLS=64,NAV_BODY_WORDS=(Y_HOME_BODIES+31)/32,NAV_MOTION_WORDS=(Y_FURNITURE_ACTIVE+31)/32 };
typedef struct { uint32_t lots,body[NAV_BODY_WORDS],motion[NAV_MOTION_WORDS]; } NavigationCandidates;
static struct {
    const Yard *owner;
    NavigationCandidates cell[NAV_CELLS],wide;
    NavigationBounds body[Y_HOME_BODIES];
    NavigationLot lot[Y_BUILDINGS];
} navigationWorld;
static unsigned navigation_hash(int x,int z){return ((unsigned)x*73856093u^(unsigned)z*19349663u)&(NAV_CELLS-1);}
static int navigation_cell(int q){return q>=0?q/1024:-(int)(((unsigned)(-(int64_t)q)+1023)/1024);}
static int navigation_cells(const NavigationBounds *q,int *x0,int *x1,int *z0,int *z1){
    if(q->minX==INT32_MIN||q->maxX==INT32_MAX||q->minZ==INT32_MIN||q->maxZ==INT32_MAX)return 0;
    *x0=navigation_cell(q->minX);*x1=navigation_cell(q->maxX);
    *z0=navigation_cell(q->minZ);*z1=navigation_cell(q->maxZ);
    return *x1>=*x0&&*z1>=*z0&&*x1-*x0<4&&*z1-*z0<4;
}
static void navigation_mark(NavigationCandidates *c,int kind,int index){
    if(!kind)c->lots|=1u<<index;
    else if(kind==1)c->body[index>>5]|=1u<<(index&31);
    else c->motion[index>>5]|=1u<<(index&31);
}
static void navigation_insert(const NavigationBounds *q,int kind,int index){
    int x0,x1,z0,z1;
    if(!navigation_cells(q,&x0,&x1,&z0,&z1)){navigation_mark(&navigationWorld.wide,kind,index);return;}
    for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)navigation_mark(navigationWorld.cell+navigation_hash(x,z),kind,index);
}
void yard_walk_begin(const Yard *y){
    /* Population movement does not mutate world geometry. Build its
       conservative candidates once, then end the batch before physics can
       move or damage anything. Public queries outside this scope continue
       validating every cache key against the current world. */
    navigationWorld.owner=NULL;
    memset(navigationWorld.cell,0,sizeof navigationWorld.cell);
    memset(&navigationWorld.wide,0,sizeof navigationWorld.wide);
    for(int k=0;k<y->buildingCount;k++){
        const Facade *g=y->building+k;const NavigationLot *c=navigation_lot(g,k);navigationWorld.lot[k]=*c;
        if(!g->standing)continue;
        /* Both scoped grids reuse these exact bounds until an authored
           footprint key changes; no repeated soft-float conversion on DS. */
        navigation_insert(&c->bounds,0,k);
    }
    for(int i=y->bridge;i<y->homeCount;i++){
        const Piece *b=y->body+i;if(b->state==Y_SPENT||b->state==Y_HELD)continue;
        NavigationBody *c=navigationBodies+((unsigned)i&127);
        navigation_axis(&c->x,&c->valid,1,b->p.x,b->r.x,INT32_MIN,INT32_MAX);
        navigation_axis(&c->z,&c->valid,2,b->p.z,b->r.z,INT32_MIN,INT32_MAX);
        navigation_axis(&c->y,&c->valid,4,b->p.y,b->r.y,INT32_MIN,INT32_MAX);
        NavigationBounds *q=navigationWorld.body+i;
        *q=(NavigationBounds){c->x.low,c->x.high,c->y.low,c->y.high,c->z.low,c->z.high};
        navigation_insert(q,1,i);
    }
    for(int i=0;i<y->furnitureActive;i++){
        const YardFurnitureMotion *m=y->furnitureMotion+i;if(m->owner==UINT16_MAX)continue;
        NavigationBounds q=navigation_bounds(m->p,(Vec){Y_FURNITURE_RADIUS,Y_FURNITURE_RADIUS,Y_FURNITURE_RADIUS});
        navigation_insert(&q,2,i);
    }
    navigationWorld.owner=y;
}
void yard_walk_end(const Yard *y){if(navigationWorld.owner==y)navigationWorld.owner=NULL;}
static uint32_t navigation_world_lots(const Yard *y,const NavigationBounds *q){
    if(navigationWorld.owner!=y)return UINT32_MAX;
    int x0,x1,z0,z1;if(!navigation_cells(q,&x0,&x1,&z0,&z1))return UINT32_MAX;
    uint32_t mask=navigationWorld.wide.lots;
    for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)mask|=navigationWorld.cell[navigation_hash(x,z)].lots;
    return mask;
}
static void navigation_world_candidates(const NavigationBounds *q,NavigationCandidates *out){
    int x0,x1,z0,z1;
    if(!navigation_cells(q,&x0,&x1,&z0,&z1)){memset(out,255,sizeof *out);return;}
    *out=navigationWorld.wide;
    for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
        const NavigationCandidates *c=navigationWorld.cell+navigation_hash(x,z);
        for(int i=0;i<NAV_BODY_WORDS;i++)out->body[i]|=c->body[i];
        for(int i=0;i<NAV_MOTION_WORDS;i++)out->motion[i]|=c->motion[i];
    }
}
static struct {
    const Yard *owner;
    uint32_t cell[NAV_CELLS],wide;
    NavigationLot lot[Y_BUILDINGS];
    NavigationBounds body[Y_BODIES];
    uint32_t bodyReady[(Y_BODIES+31)/32];
} supportWorld;
static void support_begin(const Yard *y){
    /* Only the fragment/furnishing pass uses this snapshot. Those passes
       may remove or wake supports, but cannot move building footprints or
       stream a new town. Include every building, even one with no current
       fixed bays; live state and member damage still decide each result. */
    supportWorld.owner=NULL;supportWorld.wide=0;
    memset(supportWorld.cell,0,sizeof supportWorld.cell);
    memset(supportWorld.bodyReady,0,sizeof supportWorld.bodyReady);
    for(int k=0;k<y->buildingCount;k++){
        const Facade *g=y->building+k;const NavigationLot *c=navigation_lot(g,k);supportWorld.lot[k]=*c;
        int x0,x1,z0,z1;
        if(!navigation_cells(&c->bounds,&x0,&x1,&z0,&z1)){supportWorld.wide|=1u<<k;continue;}
        for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)supportWorld.cell[navigation_hash(x,z)]|=1u<<k;
    }
    supportWorld.owner=y;
}
static int support_body_intersects(const Yard *y,const Piece *b,int index,const NavigationBounds *q){
    if(supportWorld.owner!=y||(unsigned)index>=Y_BODIES)return navigation_body_intersects(b,index,q);
    unsigned word=(unsigned)index>>5,bit=1u<<((unsigned)index&31);
    if(!(supportWorld.bodyReady[word]&bit)){
        /* Fixed bays cannot move during this support/contact scope. Their
           live state is checked by the caller before this snapshot is used;
           fracture can remove a support but cannot create a new fixed pose.
           Cache lazily by full identity, avoiding hashed axis-cache churn. */
        supportWorld.body[index]=navigation_bounds(b->p,b->r);
        supportWorld.bodyReady[word]|=bit;
    }
    return navigation_intersects(q,supportWorld.body+index);
}
static uint32_t support_lots(const NavigationBounds *q){
    int x0,x1,z0,z1;if(!navigation_cells(q,&x0,&x1,&z0,&z1))return UINT32_MAX;
    uint32_t mask=supportWorld.wide;
    for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)mask|=supportWorld.cell[navigation_hash(x,z)];
    return mask;
}
uint32_t yard_impact_lots(const Yard *y,Vec p,Vec r){
    /* Furniture impacts share this tick's immutable footprint index.
       The original broad phase expands each lot by the body's radius
       and half a metre. Quantized bounds add enough margin for both
       truncation and the original soft-float addition order; all live
       standing/fixed checks and exact ordered contacts remain in place.
       Calls outside the snapshot, or outside its safe range, retain the
       complete original scan. */
    if(supportWorld.owner!=y||!navigation_coordinate(p.x)||!navigation_coordinate(p.z)||
       !navigation_coordinate(r.x)||!navigation_coordinate(r.z)||r.x<0||r.z<0)return UINT32_MAX;
    int x=yard_trunc_scaled(p.x,6),z=yard_trunc_scaled(p.z,6),rx=yard_trunc_scaled(r.x,6)+36,rz=yard_trunc_scaled(r.z,6)+36;
    NavigationBounds q={x-rx,x+rx,INT32_MIN,INT32_MAX,z-rz,z+rz};
    return support_lots(&q);
}
static NavigationMembers *navigation_members(const Facade *g,const Piece *b,int index){
    NavigationMembers *cache=navigationMembers+navigationLast;
    if(cache->body!=b||cache->facade!=g){
        unsigned i=0;while(i<16&&(navigationMembers[i].body!=b||navigationMembers[i].facade!=g))i++;
        if(i==16)i=navigationNext++&15;
        navigationLast=i;cache=navigationMembers+i;
    }
    uint32_t pos[3],depth;memcpy(pos,&b->p,sizeof pos);memcpy(&depth,&g->depth,sizeof depth);
    if(cache->body!=b||cache->facade!=g||cache->index!=index||cache->first!=g->first||cache->end!=g->end||cache->width!=g->width||
       cache->side!=g->side||cache->front!=g->front||cache->plan!=g->plan||cache->material!=b->material||cache->depth!=depth||
       cache->position[0]!=pos[0]||cache->position[1]!=pos[1]||cache->position[2]!=pos[2]){
        cache->facade=g;cache->body=b;cache->index=index;cache->first=g->first;cache->end=g->end;cache->width=g->width;
        cache->side=g->side;cache->front=g->front;cache->plan=g->plan;cache->material=b->material;cache->depth=depth;
        memcpy(cache->position,pos,sizeof pos);cache->computed=cache->present=0;
    }
    return cache;
}
static const YardMember *navigation_member(NavigationMembers *cache,const Facade *g,const Piece *b,int index,int slot){
    if((unsigned)slot>=Y_MEMBER_COUNT || (b->broken&(1u<<slot)))return NULL;
    uint32_t bit=1u<<slot;
    if(!(cache->computed&bit)){
        cache->computed|=bit;
        if(yard_member(g,b,index,slot,cache->member+slot)){
            cache->present|=bit;cache->bounds[slot]=navigation_bounds(cache->member[slot].p,cache->member[slot].r);
        }
    }
    return cache->present&bit?cache->member+slot:NULL;
}
int yard_lot_at(const Yard *y,Vec p){
    int x=(int)p.x,z=(int)p.z;
    int scoped=navigationWorld.owner==y;uint32_t lots=UINT32_MAX;
    if(scoped){NavigationBounds q=navigation_query(p,0);lots=navigation_world_lots(y,&q);
        if(y->buildingCount<32)lots&=y->buildingCount>0?(1u<<y->buildingCount)-1:0;}
    /* Visit the same candidate lots in their original ascending order.
       Public queries outside the immutable batch retain the full scan. */
    for(int i=0;scoped?lots!=0:i<y->buildingCount;i++){
        if(scoped){i=__builtin_ctz(lots);lots&=lots-1;}
        const Facade *g=y->building+i;if(!g->standing)continue;
        const NavigationLot *c=navigationWorld.owner==y?navigationWorld.lot+i:navigation_lot(g,i);
        if(x<c->minX||x>c->maxX||z<c->minZ||z>c->maxZ)continue;
        if(fabsf(p.x-g->x)<c->halfX && fabsf(p.z-g->z)<c->halfZ)return i;
    }return -1;
}
int yard_room_at(const Yard *y,Vec p){
    int k=yard_lot_at(y,p);if(k<0)return -1;const Facade *g=y->building+k;
    int row=(int)floorf((p.y+.035f)/3),col=(int)floorf(((g->side?p.z-g->z:p.x-g->x)+g->width*1.5f)/3);
    if(row<0||row>=g->standing||col<0||col>=g->width)return -1;
    return g->first+row*g->width+col;
}
Vec yard_door(const Yard *y,int building,float offset){
    if((unsigned)building>=(unsigned)y->buildingCount)return (Vec){0};
    const Facade *g=y->building+building;
    return city_point(g,.5f-((g->depth?g->depth:7)*.5f+offset)/city_run(g),0);
}
Vec yard_visit_target(const Yard *y,int building,int stop){
    if((unsigned)building>=(unsigned)y->buildingCount)return (Vec){0};
    const Facade *g=y->building+building;
    Vec p=stop<=0?yard_door(y,building,1.5f):city_point(g,stop==1?0:1.16f,0);
    if(stop>=2)p.y=3;
    return p;
}
static int city_section(const Yard *y,int group,int row,float t){
    const Facade *g=y->building+group;
    if(row<0 || row>=g->standing-1 || t<0 || t>1)return 0;
    int i=g->first+row*g->width+g->width/2,slot=19+(int)fminf(3,floorf(t*4));
    return y->body[i].state==Y_FIXED && !(y->body[i].broken&(1u<<slot));
}
int yard_stair(const Yard *y,int building,int floor,int step,YardMember *m){
    if((unsigned)building>=(unsigned)y->buildingCount || (unsigned)step>=12)return 0;
    const Facade *g=y->building+building;
    if(floor<0 || floor>=g->standing-1)return 0;
    /* Twelve integer treads have three centres in each support quarter.
       Avoid soft-float floor/min work for this exact discrete query; the
       arbitrary-position collision path still uses city_section(). */
    int i=g->first+floor*g->width+g->width/2,slot=19+step/3;
    if(y->body[i].state!=Y_FIXED || (y->body[i].broken&(1u<<slot)))return 0;
    float t=(step+.5f)/12;
    *m=(YardMember){0};
    Vec p=city_point(g,t,0);p.y=floor*3+(step+.5f)*.25f;
    m->p=p;m->r=g->side?(Vec){city_run(g)/24,.125f,.92f}:(Vec){.92f,.125f,city_run(g)/24};
    m->color=0xc1b6a6;m->material=YM_CONCRETE;return 1;
}
/* Surface height of an attached sloped roof panel. The upper face, not
   its enclosing box, is the walking/support plane. Static roof recipes
   rotate around one horizontal axis, so their projected footprint is a
   rectangle and this is exact for a point-sized foot. */
static int roof_surface(const YardMember *m,Vec p,Vec radius,float *height){
    float sr=m->roll?sinf(m->roll):0,cr=m->roll?cosf(m->roll):1;
    float st=m->tilt?sinf(m->tilt):0,ct=m->tilt?cosf(m->tilt):1;
    Vec normal={-sr,cr*ct,cr*st};if(normal.y<.2f)return 0;
    float cx=m->p.x+normal.x*m->r.y,cz=m->p.z+normal.z*m->r.y;
    float rx=fabsf(cr)*m->r.x,rz=fabsf(sr*st)*m->r.x+fabsf(ct)*m->r.z;
    if(fabsf(p.x-cx)>rx+radius.x||fabsf(p.z-cz)>rz+radius.z)return 0;
    float x=limit(p.x,cx-rx,cx+rx),z=limit(p.z,cz-rz,cz+rz);
    *height=m->p.y+m->r.y/normal.y-(normal.x*(x-m->p.x)+normal.z*(z-m->p.z))/normal.y;
    return 1;
}
int yard_support_alive(const Yard *y,unsigned support){
    if(!support)return 1;
    unsigned bay=yard_support_owner(support);if(bay>=(unsigned)y->count||y->body[bay].state!=Y_FIXED)return 0;
    const Piece *b=y->body+bay;
    if(support&Y_ROOF_SUPPORT){
        unsigned part=((support&~Y_ROOF_SUPPORT)-1)%8;
        return !(b->broken&(1u<<15))&&!(b->layersBroken[15]&(1u<<part));
    }
    return !(b->broken&(1u<<((support-1)%Y_MEMBER_COUNT)));
}
float yard_floor_below(const Yard *y,Vec p,Vec r,float bottom,int *support){
    float ceiling=bottom+.035f;
    int top=yard_floor_int(ceiling/3)-1;
    if(top<0){if(support)*support=0;return 0;}
    float height=0;int id=0;
    int x=(int)p.x,z=(int)p.z,rx=(int)r.x+1,rz=(int)r.z+1;
    uint32_t lots=UINT32_MAX;NavigationBounds footprint;int footprintReady=0;
    if(supportWorld.owner==y||navigationWorld.owner==y){
        footprint=navigation_query(p,fmaxf(r.x,r.z));footprintReady=1;
        lots=supportWorld.owner==y?support_lots(&footprint):navigation_world_lots(y,&footprint);
    }
    for(int k=0;k<y->buildingCount;k++){
        if(!(lots&(1u<<k)))continue;
        const Facade *g=y->building+k;if(!g->standing)continue;
        const NavigationLot *c=supportWorld.owner==y?supportWorld.lot+k:
            navigationWorld.owner==y?navigationWorld.lot+k:navigation_lot(g,k);
        if(x<c->minX-rx||x>c->maxX+rx||z<c->minZ-rz||z>c->maxZ+rz)continue;
        float hx=g->side?g->depth*.5f:g->width*1.5f,hz=g->side?g->width*1.5f:g->depth*.5f;
        if(fabsf(p.x-g->x)>hx+r.x+.04f || fabsf(p.z-g->z)>hz+r.z+.04f)continue;
        if(!footprintReady){footprint=navigation_query(p,fmaxf(r.x,r.z));footprintReady=1;}
        float depth=(g->depth?g->depth:7)*.5f,halfX=g->side?depth:1.5f,halfZ=g->side?1.5f:depth;
        int first=top;if(first>=g->standing)first=g->standing-1;
        for(int row=first;row>=0 && (row+1)*3>height;row--){
            for(int i=g->first+row*g->width;i<g->first+(row+1)*g->width;i++){
                const Piece *b=y->body+i;if(b->state!=Y_FIXED)continue;
                /* Every slab/landing/strip has this same top. Keep both
                   float additions in the original member evaluation order. */
                float plane=b->p.y+1.36f,h=plane+.14f;
                if(!(h<=ceiling&&h>height))continue;
                /* The whole authored slab footprint is conservative even
                   for the core's stair opening. Exact members still decide
                   holes, edge contacts and the first supporting identity. */
                SupportFootprint *bounds=supportFootprints+((unsigned)i&127);
                if(!navigation_axis(&bounds->x,&bounds->valid,1,b->p.x,halfX,footprint.minX,footprint.maxX)||
                   !navigation_axis(&bounds->z,&bounds->valid,2,b->p.z,halfZ,footprint.minZ,footprint.maxZ))continue;
                NavigationMembers *cache=navigation_members(g,b,i);
                for(int a=0;a<4;a++){
                    int slot=a?15+a:0;const YardMember *m=navigation_member(cache,g,b,i,slot);
                    if(!m)continue;
                    if(h>height && fabsf(p.x-m->p.x)<=m->r.x+r.x && fabsf(p.z-m->p.z)<=m->r.z+r.z){height=h;id=i*Y_MEMBER_COUNT+slot+1;}
                }
            }
        }
        if(yard_construction_pitched(g))for(int i=g->end-g->width;i<g->end;i++){
            const Piece *b=y->body+i;if(b->state!=Y_FIXED||b->p.y+1.6f>ceiling)continue;
            NavigationMembers *cache=navigation_members(g,b,i);
            const YardMember *base=navigation_member(cache,g,b,i,15);if(!base)continue;
            for(int part=0;part<YC_PARTS;part++){
                YardMember roof;float h;
                if(yard_construction_part_from_base(g,b,15,part,base,&roof)&&roof_surface(&roof,p,r,&h)&&h<=ceiling&&h>height){
                    height=h;id=Y_ROOF_SUPPORT|((i*8+part)+1);
                }
            }
        }
    }
    if(support)*support=id;
    return height;
}
float yard_walk_at(const Yard *y,Vec foot,int *building){
    int k=yard_lot_at(y,foot);if(building)*building=k;if(k<0)return 0;
    const Facade *g=y->building+k;float t=city_along(g,foot);
    if(t>=0 && t<=1 && fabsf(city_across(g,foot))<=.92f){
        int row=yard_floor_int((foot.y+.28f)/3-t);
        if(city_section(y,k,row,t))return 3*(row+t);
    }
    return yard_floor_below(y,foot,(Vec){0},foot.y+.23f,NULL);
}
float yard_walk_height(const Yard *y,Vec foot){return yard_walk_at(y,foot,NULL);}
static int city_overlap(Vec from,Vec next,float radius,Vec p,Vec r){
    if(p.y+r.y<=next.y+.11f || p.y-r.y>=next.y+1.94f)return 0;
    float dx=fabsf(next.x-p.x),dz=fabsf(next.z-p.z),rx=r.x+radius,rz=r.z+radius;
    if(dx>=rx||dz>=rz)return 0;
    float ox=fabsf(from.x-p.x),oz=fabsf(from.z-p.z);
    int awayX=dx>ox+.00001f && (from.x-p.x)*(next.x-p.x)>=0;
    int awayZ=dz>oz+.00001f && (from.z-p.z)*(next.z-p.z)>=0;
    return !(ox<rx && oz<rz && (awayX||awayZ));
}
static int navigation_motion_blocked(const Yard *y,int i,Vec from,Vec next,float radius){
    const YardFurnitureMotion *m=y->furnitureMotion+i;if(m->owner==UINT16_MAX)return 0;
    float reach=Y_FURNITURE_RADIUS+radius;
    if(fabsf(m->p.x-next.x)>reach||fabsf(m->p.z-next.z)>reach||
       m->p.y+Y_FURNITURE_RADIUS<=next.y+.11f||m->p.y-Y_FURNITURE_RADIUS>=next.y+1.94f)return 0;
    YardFurnishing f;return yard_furniture_at(y,m->owner,m->slot,&f)&&f.state!=Y_HELD&&f.state!=Y_SPENT&&
        city_overlap(from,next,radius,f.p,yard_furniture_bounds(&f));
}
int yard_walk_blocked(const Yard *y,Vec from,Vec next,float radius,int props){
    NavigationBounds query=navigation_query(next,radius);
    int x=(int)next.x,z=(int)next.z,reach=(int)radius+1;
    int scoped=navigationWorld.owner==y;uint32_t lots=navigation_world_lots(y,&query);
    if(scoped&&y->buildingCount<32)lots&=y->buildingCount>0?(1u<<y->buildingCount)-1:0;
    for(int k=0;scoped?lots!=0:k<y->buildingCount;k++){
        if(scoped){k=__builtin_ctz(lots);lots&=lots-1;}
        const Facade *g=y->building+k;
        if(!g->standing)continue;
        const NavigationLot *c=navigationWorld.owner==y?navigationWorld.lot+k:navigation_lot(g,k);
        if(x<c->minX-reach||x>c->maxX+reach||z<c->minZ-reach||z>c->maxZ+reach)continue;
        if(fabsf(next.x-g->x)>c->halfX+radius || fabsf(next.z-g->z)>c->halfZ+radius)continue;
        float t=city_along(g,next),across=city_across(g,next);
        int low=yard_floor_int((next.y-.3f)/3),high=yard_floor_int((next.y+1.94f)/3);if(low<0)low=0;if(high>=g->standing)high=g->standing-1;
        for(int row=low;row<=high;row++){
            if(t>0 && t<1){
                if(row>0 && fabsf(fabsf(across)-.96f)<radius+.03f){
                    const Piece *below=y->body+g->first+(row-1)*g->width+g->width/2;
                    int strip=across<0?17:18;if(below->state==Y_FIXED && !(below->broken&(1u<<strip)))return 1;
                }
                if(fabsf(across)<.92f+radius && city_section(y,k,row,t)){
                    float rise=3*(row+t)-next.y;
                    if(rise>-.95f && rise<2.16f && (fabsf(across)>.92f-radius||rise>.28f))return 1;
                }
            }
            for(int i=g->first+row*g->width;i<g->first+(row+1)*g->width;i++){
                const Piece *bay=y->body+i;
                if(bay->state!=Y_FIXED || fabsf(next.x-bay->p.x)>bay->r.x+radius+.5f ||
                   fabsf(next.z-bay->p.z)>bay->r.z+radius+.5f)continue;
                NavigationMembers *cache=navigation_members(g,bay,i);
                for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                    if(slot>=19)continue;
                    const YardMember *m=navigation_member(cache,g,bay,i,slot);if(!m)continue;
                    /* All wall children remain inside this cached envelope.
                       Reject a distant assembly before decoding its layers;
                       pitched roofs retain their full overhanging geometry. */
                    int pitched=slot==15&&yard_construction_pitched(g);
                    if(!pitched&&!navigation_intersects(&query,cache->bounds+slot))continue;
                    if((bay->layersBroken[slot]||pitched)&&yard_construction_count_from_base(g,slot)>1){
                        int count=yard_construction_count_from_base(g,slot);
                        for(int part=0;part<count;part++){
                            YardMember layer;if(!yard_construction_part_from_base(g,bay,slot,part,m,&layer))continue;
                            if(city_overlap(from,next,radius,layer.p,yard_construction_bounds(&layer)))return 1;
                        }
                        continue;
                    }
                    int floor=slot==0||(slot>=16&&slot<=18);
                    if(floor && m->p.y+m->r.y<=next.y+.28f)continue;
                    if(city_overlap(from,next,floor?0:radius,m->p,m->r))return 1;
                }
                if(yard_furniture_blocks_walk(y,i,from,next,radius))return 1;
            }
        }
    }
    /* Loose parts retain collision outside the room that owns their identity. */
    if(props){
        int batch=navigationWorld.owner==y;NavigationCandidates candidates;
        if(batch){
            navigation_world_candidates(&query,&candidates);
            for(int w=0;w<(y->furnitureActive+31)/32;w++)for(uint32_t mask=candidates.motion[w];mask;mask&=mask-1){
                int i=w*32+__builtin_ctz(mask);
                if(i<y->furnitureActive&&navigation_motion_blocked(y,i,from,next,radius))return 1;
            }
        }else for(int i=0;i<y->furnitureActive;i++)if(navigation_motion_blocked(y,i,from,next,radius))return 1;
        if(yard_furniture_rest_blocked(y,from,next,radius))return 1;
        if(batch){
            for(int w=y->bridge/32;w<(y->homeCount+31)/32;w++)for(uint32_t mask=candidates.body[w];mask;mask&=mask-1){
                int i=w*32+__builtin_ctz(mask);if(i<y->bridge||i>=y->homeCount)continue;
                const Piece *b=y->body+i;
                if(b->state!=Y_SPENT&&b->state!=Y_HELD&&navigation_intersects(&query,navigationWorld.body+i)&&
                   city_overlap(from,next,radius,b->p,b->r))return 1;
            }
        }else for(int i=y->bridge;i<y->homeCount;i++){
            const Piece *b=y->body+i;
            if(b->state!=Y_SPENT&&b->state!=Y_HELD&&navigation_body_intersects(b,i,&query)&&
               city_overlap(from,next,radius,b->p,b->r))return 1;
        }
    }
    return 0;
}
static float city_ceiling(const Yard *y,Vec p,float eye){
    int k=yard_lot_at(y,p);float top=1000;if(k<0)return top;
    const Facade *g=y->building+k;
    float depth=(g->depth?g->depth:7)*.5f+.1f,hx=g->side?depth:1.6f,hz=g->side?1.6f:depth;
    int horizontal=navigation_coordinate(p.x)&&navigation_coordinate(p.z),vertical=navigation_coordinate(eye);
    for(int i=g->first;i<g->end;i++)if(y->body[i].state==Y_FIXED){
        const Piece *b=y->body+i;
        /* Roof ridges extend above the original flat bay envelope;
           centre; horizontal limits include the projecting sill/end wall.
           The margins cover float rounding in this bounded coordinate
           range. Distant/custom coordinates retain the exact full scan. */
        if(vertical&&navigation_coordinate(b->p.y)&&(b->p.y+2.7f<eye-.001f||b->p.y-1.6f>top))continue;
        if(horizontal&&navigation_coordinate(b->p.x)&&navigation_coordinate(b->p.z)&&
           (fabsf(p.x-b->p.x)>hx||fabsf(p.z-b->p.z)>hz))continue;
        NavigationMembers *cache=navigation_members(g,b,i);
        for(int s=0;s<19;s++){
            const YardMember *base=navigation_member(cache,g,b,i,s);if(!base)continue;
            if((b->layersBroken[s]||(s==15&&yard_construction_pitched(g)))&&yard_construction_count_from_base(g,s)>1){
                int count=yard_construction_count_from_base(g,s);
                for(int part=0;part<count;part++){
                    YardMember m;if(!yard_construction_part_from_base(g,b,s,part,base,&m))continue;
                    Vec r=yard_construction_bounds(&m);float bottom=m.p.y-r.y-.09f;
                    if(s==15){
                        float h;if(!roof_surface(&m,p,(Vec){0},&h))continue;
                        bottom=h-2*m.r.y/(cosf(m.roll)*cosf(m.tilt))-.09f;
                    }
                    if(bottom>=eye-.001f&&bottom<top&&fabsf(p.x-m.p.x)<=r.x&&fabsf(p.z-m.p.z)<=r.z)top=bottom;
                }
                continue;
            }
            const YardMember *m=base;
            float bottom=m->p.y-m->r.y-.09f;
            if(bottom>=eye-.001f&&bottom<top&&fabsf(p.x-m->p.x)<=m->r.x&&fabsf(p.z-m->p.z)<=m->r.z)top=bottom;
        }
    }return top;
}

static void build(Yard *y,int id,float x,float z,int floors){
    int arcade=y->job==Y_ARCADE && id<2;
    int side=id && !arcade?(x<0?-1:1):0,width=arcade?3:side?5:7;
    static const unsigned char plans[Y_HOME_BUILDINGS]={YP_CIVIC,YP_SHOP,YP_APARTMENTS,YP_OFFICES,YP_SHOP,YP_OFFICES,YP_LODGING,YP_WORKSHOP,YP_CIVIC,YP_OFFICES,YP_SHOP,YP_SHOP,YP_CIVIC,YP_OFFICES,YP_SHOP};
    Facade *g=&y->building[id];
    *g=(Facade){.x=x,.z=z,.first=y->count,.width=width,.standing=floors,.side=side,
        .plan=arcade||(!id&&y->express)?YP_OFFICES:plans[id],
        .front=side?1:-1,.depth=7};
    for(int j=0;j<floors;j++)for(int i=0;i<width;i++){
        float u=3*(i-width/2);
        Vec p={x+(side?0:u),1.5f+j*3,z+(side?u:0)};
        Vec r={side?3.5f:1.5f,1.5f,side?1.5f:3.5f};
        int k=add(y,Y_ROOM,p,r,id%3==1?0xffd1ba:id%3==2?0xb2d5ff:0xfff5df);
        y->body[k].group=id;
        y->body[k].material=j%4==0?((!i || i==width-1)?YM_STEEL:YM_CONCRETE):
            arcade || id%3==2?YM_GLASS:j==1?YM_STONE:YM_BRICK;
    }
    g->end=y->count;
}

/* Collapse bursts can contain dozens of hits on a tick. Store at
   most one request per voice, with stereo position in camera space. */
static void cue(Yard *y,int id,float x,float z){
    if(y->events&(1u<<id))return;
    float side=(x-y->eye.x)*cosf(y->yaw)-(z-y->eye.z)*sinf(y->yaw);
    y->pan[id]=(uint8_t)limit(128+side*9,28,228);
    y->events|=1u<<id;
}
static void center(Yard *y,int id){cue(y,id,y->eye.x,y->eye.z);}
static void score(Yard *y,int points){
    if(y->chain<8)y->chain++;
    y->combo=1.8f;y->score+=y->chain*points;
}
static void burst(Yard *y,Vec p,uint32_t color){
    /* Keep visual effects out of the seeded contact sequence. */
    unsigned index=y->dustCount++;
    Chip *cloud=y->dust+index%Y_DUST;
    *cloud=(Chip){.p=p,.life=1,.v={(int)(index*7%13)*.32f-2,1+(index%4)*.4f,-1.8f}};
    if(p.y<6)for(int i=0;i<Y_LAMPS;i++){
        Vec base=yard_lamp(i);
        float dx=p.x-base.x,dz=p.z-base.z;
        if(!y->lamp[i] && dx*dx+dz*dz<13)y->lamp[i]=.08f;
    }
    for(int i=0;i<7;i++){
        Chip *c=&y->chips[y->chip++%Y_CHIPS];
        c->life=1;c->p=p;c->color=i<2?0xffc55d:color;
        c->v.x=random01(y)*17-8.5f;c->v.y=random01(y)*12;c->v.z=random01(y)*17-8.5f;
    }
}
/* A dock slab is pinned to a one-way hinge. Convert the impulse at
   the contact height to angular speed. Grazes below the catch do not
   trip the ratchet, and the same slab cannot award twice. */
static void tip(Yard *y,Piece *b,float speed,float height){
    if(b->state!=Y_FIXED || speed<4)return;
    b->state=Y_FALL;b->spin=limit(speed*limit(height,1,7.6f)*.016f,.5f,3.6f);
    score(y,150);cue(y,Y_BREAK,b->p.x,b->p.z);burst(y,b->p,b->color);
}
/* A detached slab or wall stays a visible rigid body. Long members are
   divided once so the spatial grid never receives an oversized shape.
   These fragments use their own deterministic pool, not the mission RNG. */
static void emit_member_part(Yard *y,const Piece *b,int member,int part,const YardMember *m,Vec velocity){
    int owner=(int)(b-y->body);
    int interactive=m->layer&&y->hook==owner&&y->hookMember==member&&y->hookLayer==part;
    Vec lever={m->p.x-b->p.x,m->p.y-b->p.y,m->p.z-b->p.z};
    int turned=b->roll||b->tilt;
    Vec center=m->p;
    if(turned){
        lever=yard_construction_rotate(lever,b->roll,b->tilt);
        center=(Vec){b->p.x+lever.x,b->p.y+lever.y,b->p.z+lever.z};
    }
    float dx=center.x-y->eye.x,dz=center.z-y->eye.z;
    if(!interactive&&dx*dx+dz*dz>96*96)return;
    int axis=m->r.x>m->r.z?0:2;
    float extent=axis==0?m->r.x:m->r.z;
    int count=m->layer?1:extent>2.5f?3:extent>1.5f?2:1;
    yard_furniture_reserve(y,count);
    if(count>1)yf_begin_emission(&y->fragments);
    for(int i=0;i<count;i++){
        Vec p=center,r=m->r,shift={0};
        float offset=extent*((2.f*i+1)/count-1);
        if(axis==0){shift.x=offset;r.x/=count;}
        else {shift.z=offset;r.z/=count;}
        if(m->roll||m->tilt)shift=yard_construction_rotate(shift,m->roll,m->tilt);
        if(turned)shift=yard_construction_rotate(shift,b->roll,b->tilt);
        p.x+=shift.x;p.y+=shift.y;p.z+=shift.z;
        Vec v=velocity;
        v.x+=lever.x*.7f;v.z+=lever.z*.7f;
        int k=interactive?yf_spawn_interactive(&y->fragments,p,r,v,m->material,m->color,lever):
            yf_spawn(&y->fragments,p,r,v,m->material,m->color,lever);
        if(k>=0){
            YFragment *f=y->fragments.body+k;
            f->owner=(uint16_t)owner;f->member=(uint8_t)member;f->part=(uint8_t)part;
            f->shape=m->shape;
            if(turned){f->roll=b->roll;f->tilt=b->tilt;f->restRoll=m->roll;f->restTilt=m->tilt;}
            else {f->roll=m->roll;f->tilt=m->tilt;}
            if(m->shape)f->invMass*=29.f/25.f; /* convex sheet area / bounding rectangle */
            if(interactive){y->hookFragment=k;y->hookFragmentSerial=f->serial;}
        }
    }
    if(interactive){
        /* A second impact may break this part before the tether finishes.
           Follow its pinned physical identity instead of a vacant layer. */
        y->hook=y->hookPart=y->hookMember=y->hookLayer=-1;y->pull=0;
    }
    if(count>1)yf_end_emission(&y->fragments);
}
static void release_structure(Yard *y,Piece *b,Vec velocity){
    const Facade *g=&y->building[b->group];
    int index=(int)(b-y->body);
    /* Plates, columns and beams are enough to convey a structural fall
       at the Dreamcast budget. Preserve the independent glazing release. */
    static const unsigned char slots[]={0,1,2,3,4,5,6,9,10,13,14,15};
    yf_begin_emission(&y->fragments);
    if(y->hook==index&&y->hookMember>=0){
        int slot=y->hookMember,part=y->hookLayer;YardMember m;
        if(yard_construction_part(g,b,index,slot,part,&m)){
            emit_member_part(y,b,slot,part,&m,velocity);
            b->layersBroken[slot]|=(uint16_t)(1u<<part);
        }
    }
    for(unsigned i=0;i<sizeof slots/sizeof *slots;i++){
        int slot=slots[i];YardMember base;
        /* Emitting children does not move this bay or change its recipe.
           Decode the primary once; every child still checks its live mask. */
        int count=g->width>0&&yard_member(g,b,index,slot,&base)?yard_construction_count_from_base(g,slot):0;
        for(int part=0;part<count;part++){
            YardMember m;
            if(yard_construction_part_from_base(g,b,slot,part,&base,&m))emit_member_part(y,b,slot,part,&m,velocity);
        }
        b->layersBroken[slot]=(uint16_t)((1u<<count)-1u);
    }
    yf_end_emission(&y->fragments);
    b->broken=(1u<<Y_MEMBER_COUNT)-1;
    yard_furniture_support_changed(y,(int)(b-y->body));
}
static void detach(Yard *y,Piece *b,Vec v){
    if(b->kind==Y_SLAB){tip(y,b,fabsf(v.z),b->p.y);return;}
    if(b->group>=0 && (b->state==Y_FIXED||b->state==Y_FALL)){yard_furniture_release(y,(int)(b-y->body),v);yard_furniture_support_changed(y,(int)(b-y->body));}
    yp_react(y,b->p,b->group>=0||b->kind==Y_RAIL_SUPPORT||b->kind==Y_RAIL_SPAN?YP_EVENT_STRUCTURE:YP_EVENT_IMPACT,fminf(3,(fabsf(v.x)+fabsf(v.y)+fabsf(v.z))/12));
    if(b->state==Y_FIXED || b->state==Y_FALL){
        cue(y,Y_BREAK,b->p.x,b->p.z);
        score(y,b->kind==Y_TRAM?350:b->kind==Y_VAN?100:50);
        burst(y,b->p,b->kind==Y_ROOM?profile[b->material].chip:b->color);
        if(b->group>=0){
            release_structure(y,b,v);
            y->building[b->group].dirty=1;
            b->r.x=b->r.z=1.425f;
        }
    }
    if(y->express && b->kind==Y_TRAM)y->trainDown=1;
    if(b==y->body+y->taxi && b->state==Y_FIXED)v.z+=b->v.z;
    b->thrown=0;b->state=Y_LOOSE;b->v=v;b->spin=random01(y)*4-2;b->age=0;
}
/* Keep the central mission resident; stream just one nearby settlement.
   Cache only modified towns, preserving the actual debris and load state. */
static void build_remote(Yard *y,const YardLot *lot){
    int id=y->buildingCount++;
    Facade *g=&y->building[id];
    YardPlan plan=yard_plan(lot->plan);
    *g=(Facade){.x=lot->x,.z=lot->z,.first=y->count,.width=plan.width,.standing=lot->floors,
        .plan=lot->plan,.front=lot->front,.depth=plan.depth};
    for(int j=0;j<lot->floors;j++)for(int i=0;i<plan.width;i++){
        int k=add(y,Y_ROOM,(Vec){lot->x+3*(i-(plan.width-1)*.5f),1.5f+j*3,lot->z},
            (Vec){1.5f,1.5f,plan.depth*.5f},plan.wall);
        Piece *b=&y->body[k];
        b->group=id;
        b->material=j%4==0?(i==0||i==plan.width-1?YM_STEEL:YM_CONCRETE):
            lot->skin==3?YM_GLASS:j==1?YM_STONE:YM_BRICK;
    }
    g->end=y->count;
}
/* Compact modified-room journal. No town is evicted: exhausting the fixed
   reservation stops a transition before identities can be overwritten. */
typedef struct { uint16_t facades,bays; } TownHeader;
typedef struct { uint16_t index,parts; Piece body; } TownBay;
static unsigned changed_parts(const Yard *y,int bay){
    unsigned n=0;for(int s=0;s<Y_FURNITURE_SLOTS;s++)if(y->furnishings[bay][s].state!=Y_FIXED||y->furnishings[bay][s].damage)n++;return n;
}
static int changed_bay(const Piece *b){
    if(b->state!=Y_FIXED||b->strain||b->broken)return 1;
    for(int i=0;i<Y_MEMBER_COUNT;i++)if(b->memberDamage[i]||b->layersBroken[i]||b->layersHurt[i])return 1;
    return 0;
}
static int save_town(Yard *y){
    if(y->count==y->homeCount)return 1;
    yard_furniture_park(y,y->homeCount);
    unsigned n=0,bytes=sizeof(TownHeader)+(y->buildingCount-Y_HOME_BUILDINGS)*sizeof(Facade);
    for(int i=y->homeCount;i<y->count;i++){
        unsigned parts=changed_parts(y,i);if(parts||changed_bay(y->body+i)){n++;bytes+=sizeof(TownBay)+parts*(1+sizeof(YardFurnitureState));}
    }
    if(!n)return 1;
    int old=-1;for(unsigned i=0;i<y->townRecords;i++)if(y->townRecord[i].x==y->townX&&y->townRecord[i].z==y->townZ){old=(int)i;break;}
    unsigned previous=old>=0?y->townRecord[old].length:0;
    if(bytes>Y_TOWN_BYTES-y->townBytes+previous || (old<0&&y->townRecords==Y_TOWN_CACHE))return 0;
    if(old>=0){
        YardTownRecord record=y->townRecord[old];
        memmove(y->townJournal+record.offset,y->townJournal+record.offset+record.length,y->townBytes-record.offset-record.length);
        for(unsigned i=0;i<y->townRecords;i++)if(y->townRecord[i].offset>record.offset)y->townRecord[i].offset-=record.length;
        y->townBytes-=record.length;
    }else old=(int)y->townRecords++;
    y->townRecord[old]=(YardTownRecord){y->townX,y->townZ,y->townBytes,bytes};
    unsigned char *out=y->townJournal+y->townBytes;
    TownHeader h={(uint16_t)(y->buildingCount-Y_HOME_BUILDINGS),(uint16_t)n};memcpy(out,&h,sizeof h);out+=sizeof h;
    memcpy(out,y->building+Y_HOME_BUILDINGS,h.facades*sizeof(Facade));out+=h.facades*sizeof(Facade);
    for(int i=y->homeCount;i<y->count;i++){
        unsigned count=changed_parts(y,i);if(!count&&!changed_bay(y->body+i))continue;
        TownBay b={.index=(uint16_t)(i-y->homeCount),.parts=(uint16_t)count,.body=y->body[i]};memcpy(out,&b,sizeof b);out+=sizeof b;
        for(int s=0;s<Y_FURNITURE_SLOTS;s++)if(y->furnishings[i][s].state!=Y_FIXED||y->furnishings[i][s].damage){
            *out++=(unsigned char)s;memcpy(out,&y->furnishings[i][s],sizeof(YardFurnitureState));out+=sizeof(YardFurnitureState);
        }
    }
    y->townBytes+=bytes;return 1;
}
static void load_town(Yard *y){
    for(unsigned k=0;k<y->townRecords;k++){
        const YardTownRecord *r=y->townRecord+k;if(r->x!=y->townX||r->z!=y->townZ)continue;
        const unsigned char *in=y->townJournal+r->offset;TownHeader h;memcpy(&h,in,sizeof h);in+=sizeof h;
        memcpy(y->building+Y_HOME_BUILDINGS,in,h.facades*sizeof(Facade));in+=h.facades*sizeof(Facade);
        for(unsigned j=0;j<h.bays;j++){
            TownBay b;memcpy(&b,in,sizeof b);in+=sizeof b;int bay=y->homeCount+b.index;y->body[bay]=b.body;
            for(unsigned p=0;p<b.parts;p++){
                int slot=*in++;memcpy(&y->furnishings[bay][slot],in,sizeof(YardFurnitureState));in+=sizeof(YardFurnitureState);
                y->furnitureChanged[y->furnitureChangedCount++]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
            }
        }return;
    }
}
static void country_stream(Yard *y){
    int cx=yard_cell(y->eye.x),cz=yard_cell(y->eye.z-4);
    if(cx==y->cellX && cz==y->cellZ){y->streamAnchor=y->eye;return;}
    int nx=((cx>=0?cx+1:cx-1)/3)*3,nz=((cz>=0?cz+1:cz-1)/3)*3;
    if(nx==y->townX && nz==y->townZ){y->cellX=cx;y->cellZ=cz;y->streamAnchor=y->eye;return;}
    if(y->held>=y->homeCount){
        if(y->heldPart>=0)yard_furniture_throw(y,y->held,y->heldPart,(Vec){0});
        else detach(y,&y->body[y->held],(Vec){0});
        y->held=y->heldPart=-1;
    }
    if(!save_town(y)){
        y->persistenceFull=1;y->eye=y->streamAnchor;y->velocity=(Vec){0};y->flying=0;y->vy=0;
        /* Rebuild the changed-identity index after an unsuccessful park. */
        for(int i=y->homeCount;i<y->count;i++)for(int s=0;s<Y_FURNITURE_SLOTS;s++)if(y->furnishings[i][s].state!=Y_FIXED||y->furnishings[i][s].damage)
            y->furnitureChanged[y->furnitureChangedCount++]=(uint16_t)(i*Y_FURNITURE_SLOTS+s);
        yard_furniture_reindex(y);
        return;
    }
    y->persistenceFull=0;y->cellX=cx;y->cellZ=cz;
    for(int i=0;i<y->fragments.count;i++){
        YFragment *f=y->fragments.body+i;
        if(f->owner>=y->homeCount)f->owner=UINT16_MAX;
        if(f->support&&yard_support_owner(f->support)>=(unsigned)y->homeCount){
            f->support=0;if(f->state!=3)yf_wake(&y->fragments,i,f->v);
        }
    }
    if(y->hook>=y->homeCount)y->hook=y->hookPart=y->hookMember=y->hookLayer=-1;
    if(y->target>=y->homeCount)y->target=y->targetPart=y->targetMember=-1;
    /* Sleeping home-owned pieces on a departing remote floor must wake. */
    for(unsigned i=0;i<y->furnitureChangedCount;i++){
        unsigned id=y->furnitureChanged[i];int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        YardFurnitureState *s=&y->furnishings[bay][slot];
        if(s->state==Y_REST&&s->support&&yard_support_owner(s->support)>=(unsigned)y->homeCount)yard_furniture_throw(y,bay,slot,(Vec){0});
    }
    memset(y->furnishings+y->homeCount,0,(Y_BODIES-y->homeCount)*sizeof y->furnishings[0]);
    memset(y->furnitureDirty+y->homeCount,0,Y_BODIES-y->homeCount);
    y->count=y->homeCount;y->buildingCount=Y_HOME_BUILDINGS;y->townX=nx;y->townZ=nz;
    if(nx||nz){YardLot lots[Y_REMOTE_BUILDINGS];int n=yard_lots(nx,nz,lots);for(int i=0;i<n;i++)build_remote(y,lots+i);load_town(y);}
    yard_furniture_reindex(y);
    y->streamAnchor=y->eye;yp_sync_zone(y);
}

static void country_bounds(Vec from,float *x,float *z){
    (void)from;*x=limit(*x,-24576,24576);*z=limit(*z,-24576,24576);
}
/* Gravity on a rod about one end gives 3g sin(theta)/(2L).
   The leading corner fires once as it crosses the next face. Visit
   back to front so a newly struck slab starts on the following tick. */
static void cascade(Yard *y,float dt){
    for(int i=9;i>=0;i--){
        Piece *b=&y->body[y->bridge+i];
        if(b->state!=Y_FALL || !b->spin)continue;
        float length=2*b->r.y;
        b->spin+=(30/length*sinf(b->tilt)-.22f*b->spin)*dt;
        b->tilt=limit(b->tilt+b->spin*dt,0,1.5707963f);
        float s=sinf(b->tilt),c=cosf(b->tilt);
        b->p.y=b->r.z+b->r.y*c;b->p.z=b->offset+b->r.y*s;
        int last=i%5==4;
        float front=b->offset+length*s+b->r.z*c;
        if(!b->hits && front>=(last?27.5f:b[1].offset-b[1].r.z)){
            b->hits=1;
            float height=length*c,impact=height*b->spin;
            if(!last)tip(y,b+1,impact,height);
            else{
                /* Two lanes shear overlapping bays out of the load path.
                   Let the normal support solver decide when it falls. */
                int side=i/5;
                y->lanes|=1<<side;
                for(int j=0;j<2;j++)for(int k=0;k<3;k++){
                    Piece *o=y->body+7*j+3+(side?1:-1)*k;
                    if(o->state==Y_FIXED)detach(y,o,(Vec){o->p.x,6+j*3,impact*.72f});
                }
                score(y,750);cue(y,Y_RUMBLE,b->p.x,27);
            }
            b->spin*=.52f;
        }
        if(b->tilt>=1.57f){
            b->spin=0;cue(y,Y_IMPACT,b->p.x,b->p.z);
            burst(y,b->p,b->color);
        }
    }
}
static void build_approaches(Yard *y){
    y->railFirst=y->count;
    if(y->job!=Y_ARCADE)for(int side=-1;side<=1;side+=2){
        int caps[4],spans[7];
        for(int i=0;i<4;i++){
            float x=side*(9+12*i);
            int previous=add(y,Y_RAIL_SUPPORT,(Vec){x,.38f,4},(Vec){.95f,.38f,1.95f},0x473851);
            for(int k=0;k<3;k++){
                int n=add(y,Y_RAIL_SUPPORT,(Vec){x,.76f+(k+.5f)*1.4f,4},(Vec){.65f,.7f,1.7f},0x763c50);
                y->body[n].railSupport[0]=previous+1;previous=n;
            }
            caps[i]=add(y,Y_RAIL_SUPPORT,(Vec){x,4.98f,4},(Vec){1.3f,.39f,1.9f},0xa6584f);
            y->body[caps[i]].railSupport[0]=previous+1;
        }
        for(int i=0;i<7;i++){
            spans[i]=add(y,Y_RAIL_SPAN,(Vec){side*(9+6*i),5.65f,4},(Vec){3,.35f,1.95f},0xbdc8dc);
            Piece *b=y->body+spans[i];b->offset=b->p.x;b->railSupport[0]=caps[i/2]+1;
            if(i&1)b->railSupport[1]=caps[i/2+1]+1;
        }
        if(y->job==Y_NIGHT)for(int i=0;i<3;i++){
            int car=add(y,Y_PARKED_TRAM,(Vec){side*(11.6f+10.3f*i),7.65f,4},(Vec){4.9f,1.325f,1.425f},0x9e7e8a),n=0;
            for(int j=0;j<7;j++)if(fabsf(y->body[car].p.x-y->body[spans[j]].p.x)<7.9f && n<3)y->body[car].railSupport[n++]=spans[j]+1;
        }
    }
    y->railEnd=y->count;
}
static void step_approaches(Yard *y){
    /* Supports precede spans and cars: the load path can fail completely
       on one fixed tick, independent of the renderer's visible budget. */
    for(int i=y->railFirst;i<y->railEnd;i++){
        Piece *b=y->body+i;if(b->state!=Y_FIXED)continue;
        for(int k=0;k<3;k++)if(b->railSupport[k] && y->body[b->railSupport[k]-1].state!=Y_FIXED){
            const Piece *s=y->body+b->railSupport[k]-1;detach(y,b,(Vec){s->v.x*.24f,-1,s->v.z*.24f});break;
        }
    }
}

static void rail(Yard *y){
    Piece *deck=&y->body[y->bridge+2];
    int left=deck[-2].state==Y_FIXED,right=deck[-1].state==Y_FIXED;
    if(deck->state==Y_FIXED && !(left && right)){
        /* A single surviving pier acts as a hinge before it tears out.
           Rotate the deck about that bearing, then release the load. */
        float side=right?1.f:-1.f;
        if(left || right){
            deck->roll=side*.64f*y->lean*y->lean;
            deck->p.x=side*5*(1-cosf(deck->roll));
            deck->p.y=5.65f-side*5*sinf(deck->roll);
        }
        if((!left && !right) || y->lean>=.76f){
            detach(y,deck,(Vec){0,-2,0});
            deck->spin=(left || right)?side*.8f:0;
        }
    }
    float phase=y->time*.53f-.26f;
    int moving=y->express || y->job==Y_RUSH;
    float pos=moving?13*sinf(phase):0,speed=moving?6.89f*cosf(phase):0;
    for(int i=y->tram;i<y->carsEnd;i++){
        Piece *car=&y->body[i];
        if(car->state!=Y_FIXED)continue;
        car->p.x=car->offset+pos;car->v.x=speed;
        if(deck->state!=Y_FIXED && fabsf(car->p.x)<5.7f)
            detach(y,car,(Vec){speed-deck->roll*8,-1,-2.5f});
        else if(moving && fabsf(car->p.x)>=5.7f){
            for(int k=y->railFirst;k<y->railEnd;k++){
                const Piece *span=y->body+k;
                if(span->kind==Y_RAIL_SPAN && fabsf(span->offset-car->p.x)<=span->r.x+.001f && span->state!=Y_FIXED){
                    detach(y,car,(Vec){speed,-1,-2.5f});break;
                }
            }
        }else if(!moving){
            car->roll=deck->roll;
            car->p.x=deck->p.x-2*sinf(car->roll);
            car->p.y=deck->p.y+2*cosf(car->roll);
        }
    }
}
static void reset(Yard *y,int job){
    int earned=y->cleared,campaignKit=y->campaignKit,tools=(earned||campaignKit) && y->tools;
    int campaignEarned=y->story==2&&y->job==job?y->campaignEarned:0;
    unsigned settings=y->settings;int story=y->story;YPeopleSettings prefs=y->people.prefs;
    memset(y,0,sizeof *y);y->settings=settings;y->story=story;y->people.prefs=prefs;yp_defaults(y);
    y->campaignEarned=campaignEarned;
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++)y->furnitureMotion[i].owner=UINT16_MAX;
    y->targetPart=y->targetMember=y->heldPart=y->hookPart=y->interior=-1;
    y->hookMember=y->hookLayer=-1;
    y->targetLayer=y->targetFragment=y->heldFragment=y->hookFragment=-1;
    y->cleared=earned;y->campaignKit=campaignKit;y->unlocked=!!(earned||campaignKit);y->tools=tools;y->stamina=100;
    int express=job==Y_DAWN;
    y->job=job;y->active=1;y->express=express;y->seed=1807;
    y->eye=(Vec){0,1.86f,-14};y->pitch=job==Y_DOCKS?.12f:job==Y_FOUNDRY?.2f:.319f;y->held=y->hook=-1;
#ifdef GH_HANDHELD_DS
    y->fragments.focus=y->eye;
#endif
    if(job==Y_ARCADE){
        /* The first charge meets the visible entrance beam above the
           open doorway, keeping both mirrored tower routes reachable. */
        y->yaw=-.196f;y->pitch=.078f;
        build(y,0,-5.75f,18.5f,9);build(y,1,5.75f,18.5f,11);
    }else{
        if(job==Y_RUSH){y->yaw=-.272f;y->pitch=-.04f;}
        build(y,0,0,31,express?8:job==Y_RUSH?10:12);
        build(y,1,-15,-11,5);
    }
    build(y,2,-15,12,8);build(y,3,-15,30,6);
    build(y,4,15,-11,6);build(y,5,15,12,4);build(y,6,15,30,8);
    static const int outer[Y_HOME_BUILDINGS-7][3]={{-33,-25,3},{-33,-9,6},{-33,15,4},{-33,32,3},{33,-25,3},{33,-9,4},{33,15,7},{33,32,3}};
    for(int i=0;i<Y_HOME_BUILDINGS-7;i++)build(y,i+7,outer[i][0],outer[i][1],outer[i][2]);
    y->bridge=y->count;
    if(job==Y_ARCADE)y->tram=-1;
    else if(job==Y_DOCKS){
        y->tram=-1;
        for(int side=-1;side<=1;side+=2)for(int j=0;j<5;j++){
            float z=-2+6*j;
            int k=add(y,Y_SLAB,(Vec){side*3.5f,4.28f,z},(Vec){1.65f,3.8f,.48f},
                      side<0?0xff9d34:0x23d6cb);
            y->body[k].offset=z;
        }
    }else if(job==Y_FOUNDRY){
        y->tram=-1;
        y->weight=add(y,Y_WEIGHT,(Vec){0,4.1f,-3},(Vec){1.05f,1.05f,1.05f},0xf95546);
        y->bell=y->count;
        for(int i=0;i<2;i++){
            float z=i?21:10;
            int k=add(y,Y_BELL,(Vec){i?5:-5,4.8f,z},(Vec){1.55f,1.62f,1.55f},i?0x3dccda:0xffac45);
            y->body[k].offset=z;
        }
    }else{
        for(int s=-1;s<=1;s+=2)add(y,Y_PIER,(Vec){s*5,2.65f,4},(Vec){.62f,2.65f,1.7f},0xde6545);
        add(y,Y_DECK,(Vec){0,5.65f,4},(Vec){6,.35f,1.95f},0x546483);
        Vec car={0,7.65f,4},size={4.7f,1.5f,1.5f};
        y->tram=add(y,Y_TRAM,car,size,express?0x20cabc:0xffab18);
        if(express || job==Y_RUSH)for(int i=-3;i<=3;i++)if(i)
            y->body[add(y,Y_FREIGHT,car,size,i%2?0xe0573b:0x66799d)].offset=i*10.35f;
        y->carsEnd=y->count;
        rail(y);
    }
    static const int vans[][3]={{-4,-7,0xff9643},{5,-1,0x34b5c6},{4,15,0xe95748},
        {-5,21,0xf5ce69},{6,25,0x939fc8},{-5,-17,0xc0473c},{5,-17,0x68bbac}};
    int firstVan=job==Y_DOCKS?4:(job==Y_ARCADE || job==Y_RUSH)?5:0;
    for(int i=firstVan;i<7;i++)add(y,Y_VAN,(Vec){vans[i][0],.8f,vans[i][1]},
                            (Vec){1.075f,.8f,2.05f},vans[i][2]);
    /* The cab brakes before the crosswalk. Detachment transfers
       control to the normal rigid-body integrator permanently. */
    y->taxi=y->count-1;
    y->body[y->taxi].v.z=5.5f;y->body[y->taxi].color=0xff9643;
    build_approaches(y);
    for(int s=-1;s<=1;s+=2)for(int j=0;j<3;j++)for(int i=0;i<3;i++)
        add(y,Y_CRATE,(Vec){s*(8.3f+i*.97f),.5f,j==0?-8:j==1?8:21},
            (Vec){.475f,.5f,.48f},i==1?0x50ac9d:0xe08338);
    y->homeCount=y->count;y->buildingCount=Y_HOME_BUILDINGS;y->streamAnchor=y->eye;yp_begin(y);
    y->target=job==Y_DOCKS?y->bridge:job==Y_FOUNDRY?y->weight:y->tram;
    y->aim=(Vec){sinf(y->yaw)*cosf(y->pitch),sinf(y->pitch),cosf(y->yaw)*cosf(y->pitch)};
}

static int slab(float mid,float radius,float inverse,float *lo,float *hi){
    if(!inverse)return fabsf(mid)<=radius;
    float a=mid*inverse,r=radius*fabsf(inverse);
    if(a-r>*lo)*lo=a-r;
    if(a+r<*hi)*hi=a+r;
    return *hi>=*lo;
}
static float reciprocal(float x){return fabsf(x)<.00001f?0:1/x;}
/* Convex selection follows the actual extruded sheet, so empty corners
   of a diagonal fracture cannot intercept a ray. The box fast path is
   retained for the much more common unrotated primary members. */
static int member_ray(const YardMember *m,Vec eye,Vec aim,float best,float *distance){
    float lo=0,hi=best;
    if(!m->shape&&!m->roll&&!m->tilt&&!m->restRoll&&!m->restTilt){
        if(!slab(m->p.x-eye.x,m->r.x,reciprocal(aim.x),&lo,&hi)||
           !slab(m->p.y-eye.y,m->r.y,reciprocal(aim.y),&lo,&hi)||
           !slab(m->p.z-eye.z,m->r.z,reciprocal(aim.z),&lo,&hi)||hi<=0||lo>=best)return 0;
        *distance=lo;return 1;
    }
    Vec vertices[8];yard_construction_vertices(m,vertices);
    for(int face=0;face<6;face++){
        const uint8_t *ids=yard_construction_faces[face];
        Vec a=vertices[ids[0]],b=vertices[ids[1]],c=vertices[ids[2]];
        Vec u={b.x-a.x,b.y-a.y,b.z-a.z},v={c.x-a.x,c.y-a.y,c.z-a.z};
        Vec n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        float side=n.x*(eye.x-a.x)+n.y*(eye.y-a.y)+n.z*(eye.z-a.z);
        float rate=n.x*aim.x+n.y*aim.y+n.z*aim.z;
        if(fabsf(rate)<.0000001f){if(side>.000001f)return 0;continue;}
        float t=-side/rate;
        if(rate<0){if(t>lo)lo=t;}else if(t<hi)hi=t;
        if(hi<lo)return 0;
    }
    if(hi<=0||lo>=best)return 0;
    *distance=lo;return 1;
}
static int fragment_valid(const Yard *y,int index,uint32_t serial){
    return index>=0&&index<y->fragments.count&&y->fragments.body[index].serial==serial;
}
static YardMember fragment_member(const YFragment *f){
    return (YardMember){.p=f->p,.r=f->r,.color=f->color,.material=f->material,
        .shape=f->shape,.roll=f->roll,.tilt=f->tilt,.restRoll=f->restRoll,.restTilt=f->restTilt};
}
static uint32_t fixed_ray_candidates(const Yard *y,Vec eye,Vec aim,float range,YardRayQuery *query){
    if(y->buildingCount<=0){
        if(query)for(int i=0;i<Y_BUILDINGS;i++){query->first[i]=0;query->end[i]=(uint16_t)y->count;}
        return UINT32_MAX;
    }
    float ix=reciprocal(aim.x),iy=reciprocal(aim.y),iz=reciprocal(aim.z);
    uint32_t mask=0;
    for(int i=0;i<y->buildingCount;i++){
        const Facade *g=y->building+i;
        if(g->width<=0){mask|=1u<<i;if(query){query->first[i]=0;query->end[i]=(uint16_t)y->count;}continue;}
        /* This encloses every original bay, including roof furnishings and
           the margin used by the individual room tests. The immutable
           footprint remains valid while upper rooms collapse or stream. */
        float width=g->width*1.5f,depth=(g->depth?g->depth:7)*.5f;
        float height=3.f*((g->end-g->first+g->width-1)/g->width);
        float lo=0,hi=range;
        if(slab(g->x-eye.x,(g->side?depth:width)+.52f,ix,&lo,&hi)&&
           slab(g->z-eye.z,(g->side?width:depth)+.52f,iz,&lo,&hi)&&
           slab(height*.5f-eye.y,height*.5f+1.52f,iy,&lo,&hi)){
            mask|=1u<<i;
            if(query){
                float a=eye.y+aim.y*lo,b=eye.y+aim.y*hi;
                if(a>b){float t=a;a=b;b=t;}
                if(!isfinite(a)||!isfinite(b)){query->first[i]=(uint16_t)g->first;query->end[i]=(uint16_t)g->end;continue;}
                /* A furnishing room test extends 1.5 m below its level
                   and 4.5 m above. Expand those bounds before converting
                   to rows; the original slab tests still decide all hits. */
                int rows=(g->end-g->first+g->width-1)/g->width;
                int low=(int)floorf(limit((a-4.6f)*(1.f/3),0,(float)rows));
                int high=(int)floorf(limit((b+1.6f)*(1.f/3),0,(float)rows));
                query->first[i]=(uint16_t)(g->first+low*g->width);
                query->end[i]=(uint16_t)(high>=rows?g->end:g->first+(high+1)*g->width);
            }
        }
    }
    return mask;
}
uint32_t yard_fixed_ray_mask(const Yard *y,Vec eye,Vec aim,float range){return fixed_ray_candidates(y,eye,aim,range,NULL);}
void yard_fixed_ray_query(const Yard *y,Vec eye,Vec aim,float range,YardRayQuery *query){
    query->mask=fixed_ray_candidates(y,eye,aim,range,query);
}
static float trace(Yard *y){
    Vec v=y->aim,p=y->eye;
    float ix=reciprocal(v.x),iy=reciprocal(v.y),iz=reciprocal(v.z);
    float best=86;
    YardRayQuery fixed;yard_fixed_ray_query(y,p,v,best,&fixed);
    y->target=y->targetPart=y->targetMember=y->targetLayer=y->targetFragment=-1;
    for(int i=0;i<y->count;i++){
        Piece *b=&y->body[i];
        float lo=0,hi=best;
        if((b->kind==Y_SLAB && b->state!=Y_FIXED) || (b->kind==Y_ROOM && b->broken && b->state!=Y_FIXED && b->state!=Y_FALL))continue;
        if(i!=y->held && b->group>=0 && b->state==Y_FIXED){
            if(!(fixed.mask&(1u<<b->group))||i<fixed.first[b->group]||i>=fixed.end[b->group])continue;
            Facade *g=&y->building[b->group];
            if(!slab(b->p.z-p.z,b->r.z+.04f,iz,&lo,&hi) || !slab(b->p.x-p.x,b->r.x+.04f,ix,&lo,&hi) ||
               !slab(b->p.y-p.y,b->r.y+1.25f,iy,&lo,&hi))continue;
            NavigationMembers *cache=navigation_members(g,b,i);
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                const YardMember *base=navigation_member(cache,g,b,i,slot);if(!base)continue;
                int count=yard_construction_count_from_base(g,slot);
                if(count>1&&slot!=15){
                    lo=0;hi=best;
                    if(!slab(base->p.x-p.x,base->r.x,ix,&lo,&hi)||
                       !slab(base->p.y-p.y,base->r.y,iy,&lo,&hi)||
                       !slab(base->p.z-p.z,base->r.z,iz,&lo,&hi))continue;
                }
                for(int part=0;part<count;part++){
                    YardMember m;
                    if(!yard_construction_part_from_base(g,b,slot,part,base,&m))continue;
                    Vec r=yard_construction_bounds(&m);lo=0;hi=best;
                    if(!slab(m.p.x-p.x,r.x,ix,&lo,&hi)||!slab(m.p.y-p.y,r.y,iy,&lo,&hi)||
                       !slab(m.p.z-p.z,r.z,iz,&lo,&hi)||hi<=0||lo>=best)continue;
                    if((!m.shape&&!m.roll&&!m.tilt&&!m.restRoll&&!m.restTilt)||member_ray(&m,p,v,best,&lo)){
                        y->target=i;y->targetMember=slot;y->targetLayer=part;best=lo;
                    }
                }
            }
            continue;
        }
        if(i!=y->held && slab(b->p.z-p.z,b->r.z,iz,&lo,&hi) &&
           slab(b->p.x-p.x,b->r.x,ix,&lo,&hi) && slab(b->p.y-p.y,b->r.y,iy,&lo,&hi)
           && hi>0 && lo<best){y->target=i;y->targetMember=y->targetLayer=-1;best=lo;}
    }
    best=yard_furniture_trace(y,p,v,best,&y->target,&y->targetPart);
    if(y->targetPart>=0)y->targetMember=y->targetLayer=-1;
    for(int i=0;i<y->fragments.count;i++){
        const YFragment *f=y->fragments.body+i;if(!f->state||f->state==3)continue;
        Vec r=yf_cached_bounds(&y->fragments,i);float lo=0,hi=best;
        if(!slab(f->p.x-p.x,r.x,ix,&lo,&hi)||!slab(f->p.y-p.y,r.y,iy,&lo,&hi)||
           !slab(f->p.z-p.z,r.z,iz,&lo,&hi)||hi<=0||lo>=best)continue;
        YardMember m=fragment_member(f);float distance;
        if(member_ray(&m,p,v,best,&distance)){
            best=distance;y->target=y->targetPart=y->targetMember=y->targetLayer=-1;
            y->targetFragment=i;y->targetFragmentSerial=f->serial;
        }
    }
    y->targetDistance=best;return best;
}
static float outside(float d,float r){return fabsf(d)>r?fabsf(d)-r:0;}
static float member_distance(Vec p,const YardMember *m){
    Vec q={p.x-m->p.x,p.y-m->p.y,p.z-m->p.z};
    if(m->restRoll||m->restTilt){
        YardBasis basis=yard_pose_basis(m->roll,m->tilt,m->restRoll,m->restTilt);
        q=(Vec){q.x*basis.x.x+q.y*basis.x.y+q.z*basis.x.z,
            q.x*basis.y.x+q.y*basis.y.y+q.z*basis.y.z,
            q.x*basis.z.x+q.y*basis.z.y+q.z*basis.z.z};
    }else if(m->roll||m->tilt){
        float st=sinf(m->tilt),ct=cosf(m->tilt),sr=sinf(m->roll),cr=cosf(m->roll);
        float y=q.y*ct+q.z*st,z=q.z*ct-q.y*st;
        q=(Vec){q.x*cr+y*sr,y*cr-q.x*sr,z};
    }
    if(!m->shape){
        float x=outside(q.x,m->r.x),y=outside(q.y,m->r.y),z=outside(q.z,m->r.z);
        return x*x+y*y+z*z;
    }
    int normalX=m->r.x<m->r.z,horizontal=normalX?4:1;
    int corners[]={0,horizontal,horizontal|2,2};float u=normalX?q.z:q.x,best=1e30f;int inside=1;
    for(int e=0;e<4;e++){
        Vec a=yard_construction_corner(m,corners[e]),b=yard_construction_corner(m,corners[(e+1)&3]);
        float au=normalX?a.z:a.x,bu=normalX?b.z:b.x,du=bu-au,dy=b.y-a.y;
        if(du*(q.y-a.y)-dy*(u-au)<0)inside=0;
        float t=limit(((u-au)*du+(q.y-a.y)*dy)/(du*du+dy*dy),0,1);
        float x=u-au-t*du,y=q.y-a.y-t*dy,d=x*x+y*y;if(d<best)best=d;
    }
    float depth=outside(normalX?q.x:q.z,normalX?m->r.x:m->r.z);
    return depth*depth+(inside?0:best);
}
static int damage_member_delta(Yard *y,Piece *b,int slot,const YardMember *m,int delta,float load,Vec velocity){
    if(delta<1||(b->broken&(1u<<slot)))return 0;
    int value=b->memberDamage[slot]+delta;
    b->memberDamage[slot]=(uint8_t)(value>255?255:value);
    if(slot<=6 || (slot>=16&&slot<=18))y->building[b->group].dirty=1;
    if(value<255)return 0;
    b->broken|=1u<<slot;
    yard_furniture_support_changed(y,(int)(b-y->body));
    yp_react(y,m->p,YP_EVENT_STRUCTURE,load);
    emit_member_part(y,b,slot,0,m,velocity);
    burst(y,m->p,m->color);
    score(y,slot>=1&&slot<=4?50:10);
    cue(y,Y_BREAK,m->p.x,m->p.z);
    return 1;
}
static int damage_member(Yard *y,Piece *b,int slot,const YardMember *m,float load,Vec velocity){
    static const float toughness[]={1.5f,.85f,.18f,3.2f,1.18f,.72f,.8f};
    return damage_member_delta(y,b,slot,m,(int)(load*(255.f/toughness[m->material])),load,velocity);
}
static void release_layer(Yard *y,Piece *b,int slot,int part,const YardMember *m,Vec velocity){
    uint16_t bit=(uint16_t)(1u<<part);if(b->layersBroken[slot]&bit)return;
    b->layersBroken[slot]|=bit;b->layersHurt[slot]|=bit;
    /* A single roof skin or exposed rafter can carry sleeping furniture.
       Notify its reverse support links even while the rest of the roof lives. */
    if(slot==15)yard_furniture_support_changed(y,(int)(b-y->body));
    emit_member_part(y,b,slot,part,m,velocity);
}
static int damage_construction(Yard *y,Piece *b,int slot,int part,const YardMember *m,float load,Vec velocity){
    const Facade *g=y->building+b->group;int index=(int)(b-y->body);
    int count=yard_construction_count(g,b,index,slot);
    if(!count)return 0;
    if(count<=1)return damage_member(y,b,slot,m,load,velocity);
    uint16_t bit=(uint16_t)(1u<<part);if(b->layersBroken[slot]&bit)return 0;
    /* Different attachments can fail while the main frame remains sound.
       The first serious sub-capacity hit weakens only the struck joint. */
    float capacity=m->fastener==YC_NAIL?.62f:m->fastener==YC_SCREW?1.05f:
        m->material==YM_STEEL?2.7f:1.85f;
    if(load<capacity*.3f)return 0;
    if(load<capacity&&!(b->layersHurt[slot]&bit)){b->layersHurt[slot]|=bit;return 0;}
    release_layer(y,b,slot,part,m,velocity);
    for(int pass=0;pass<count;pass++){
        int released=0;
        for(int n=0;n<count;n++){
            uint16_t supports=yard_construction_support(g,b,index,slot,n);
            if(!supports||(b->layersBroken[slot]&(1u<<n))||
               (b->layersBroken[slot]&supports)!=supports)continue;
            YardMember attached;
            if(yard_construction_part(g,b,index,slot,n,&attached)){
                release_layer(y,b,slot,n,&attached,velocity);released=1;
            }
        }
        if(!released)break;
    }
    if(b->layersBroken[slot]==(uint16_t)((1u<<count)-1u)){
        b->broken|=1u<<slot;yard_furniture_support_changed(y,index);
    }
    yp_react(y,m->p,YP_EVENT_STRUCTURE,fminf(load,2));
    burst(y,m->p,m->color);score(y,5);cue(y,Y_BREAK,m->p.x,m->p.z);
    return 1;
}
/* Apply a local impact to actual masonry, glazing and support members.
   Keep the mission bay as a coarse load-bearing group, not a solid hitbox. */
static int structural_strike(Yard *y,Piece *b,Vec p,float radius,float load,Vec v){
    if(b->group<0 || b->state!=Y_FIXED)return 0;
    Facade *g=&y->building[b->group];int index=(int)(b-y->body);
    float rr=radius*radius;
    int hit=-1,layer=0;float best=rr;
    YardMember selected={0};
    NavigationMembers *cache=navigation_members(g,b,index);
    for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
        const YardMember *base=navigation_member(cache,g,b,index,slot);if(!base)continue;
        int count=yard_construction_count_from_base(g,slot);
        for(int part=0;part<count;part++){
            YardMember m;
            if(!yard_construction_part_from_base(g,b,slot,part,base,&m))continue;
            float d=member_distance(p,&m);
            if(d<best){hit=slot;layer=part;best=d;selected=m;}
        }
    }
    if(hit>=0)damage_construction(y,b,hit,layer,&selected,load*(1-sqrtf(best)/radius),v);
    return b->group>=Y_HOME_BUILDINGS||(hit>=0&&selected.layer!=YC_PRIMARY);
}
static void pulse(Yard *y,float distance){
    center(y,Y_IMPACT);y->cool=.31f;y->flash=.14f;
    Vec hit=y->eye;advance(&hit,y->aim,y->target<0&&y->targetFragment<0?4:distance);
    yp_hit(y,hit,3.9f,18,y->aim);
    /* A pulse wakes local rubble, including pieces that have individually
       gone to sleep. Unrelated piles stay asleep. */
    for(int i=0;i<y->fragments.count;i++){
        YFragment *f=y->fragments.body+i;if(f->state==3)continue;
        float dx=f->p.x-hit.x,dy=f->p.y-hit.y,dz=f->p.z-hit.z,q=dx*dx+dy*dy+dz*dz;
        if(q>=3.9f*3.9f)continue;
        float amount=1-sqrtf(q)/3.9f;
        yf_wake(&y->fragments,i,(Vec){f->v.x+y->aim.x*9*amount,f->v.y+5*amount,f->v.z+y->aim.z*9*amount});
    }
    if(y->targetFragment>=0){burst(y,hit,0xe4dfd2);return;}
    if(y->target<0)return;
    if(y->targetPart>=0){
        yard_furniture_damage(y,y->target,y->targetPart,.56f,(Vec){y->aim.x*7,2+y->aim.y*7,y->aim.z*7});burst(y,hit,0xffb153);return;
    }
    for(int i=0;i<y->count;i++){
        Piece *b=&y->body[i];
        if(b->kind==Y_BELL)continue;
        Vec d={b->p.x-hit.x,b->p.y-hit.y,b->p.z-hit.z};
        float dz=outside(d.z,b->r.z);
        if(dz>3.9f)continue;
        float dx=outside(d.x,b->r.x),dy=outside(d.y,b->r.y),q=dz*dz+dx*dx+dy*dy;
        if(q>3.9f*3.9f)continue;
        float force=1-sqrtf(q)/3.9f;
        if(structural_strike(y,b,hit,.85f,force*(1/.46f),(Vec){y->aim.x*9,4,y->aim.z*9}))continue;
        if(chipped(y,b,force*(1/.46f)))continue;
        float k=9*force/limit(sqrtf(d.x*d.x+d.y*d.y+d.z*d.z),1,100);
        float vx=b->state==Y_FIXED?b->v.x:0;
        detach(y,b,(Vec){vx+d.x*k+y->aim.x*9,4+force*5+d.y*k,d.z*k+y->aim.z*9});
    }
    burst(y,hit,0xffb153);
}
static int fragment_winch(Yard *y,float dt,unsigned keys,unsigned pressed){
    if(y->heldFragment>=0&&!fragment_valid(y,y->heldFragment,y->heldFragmentSerial))y->heldFragment=-1;
    if(y->hookFragment>=0&&!fragment_valid(y,y->hookFragment,y->hookFragmentSerial))y->hookFragment=-1;
    yf_pin(&y->fragments,y->hookFragment>=0?y->hookFragmentSerial:0);
    if((pressed&Y_X)&&y->heldFragment<0&&y->hookFragment<0&&y->held<0&&y->hook<0&&
       fragment_valid(y,y->targetFragment,y->targetFragmentSerial)){
        y->hookFragment=y->targetFragment;y->hookFragmentSerial=y->targetFragmentSerial;
        yf_pin(&y->fragments,y->hookFragmentSerial);
        y->pull=0;center(y,Y_PULL);
    }
    if(y->heldFragment<0&&y->hookFragment<0)return 0;
    if(!(keys&Y_X)){
        if(y->heldFragment>=0){
            YFragment *f=y->fragments.body+y->heldFragment;
            Vec v={y->aim.x*28,4+y->aim.y*28,y->aim.z*28};
            f->state=2;yf_wake(&y->fragments,y->heldFragment,v);center(y,Y_THROW);
        }
        y->heldFragment=y->hookFragment=-1;yf_pin(&y->fragments,0);return 1;
    }
    if(y->hookFragment>=0){
        y->pull+=dt;
        if(y->pull>=.06f){
            y->heldFragment=y->hookFragment;y->heldFragmentSerial=y->hookFragmentSerial;y->hookFragment=-1;
            YFragment *f=y->fragments.body+y->heldFragment;f->state=3;f->v=(Vec){0};f->wr=f->wt=0;f->support=0;
            yf_pin(&y->fragments,0);
            center(y,Y_CATCH);
        }
    }
    if(y->heldFragment>=0){
        YFragment *f=y->fragments.body+y->heldFragment;Vec r=yf_bounds(f),grip=y->eye;
        advance(&grip,y->aim,2.4f+fmaxf(r.x,r.z));grip.y=fmaxf(r.y+.12f,grip.y-.35f);
        advance(&f->p,(Vec){grip.x-f->p.x,grip.y-f->p.y,grip.z-f->p.z},fminf(1,12*dt));
    }
    return 1;
}
static void winch(Yard *y,float dt,unsigned keys,unsigned pressed){
    if(fragment_winch(y,dt,keys,pressed))return;
    if((pressed&Y_X) && y->held<0 && y->hook<0){
        y->hook=y->express && y->trainDown && !y->delivered?y->tram:y->target;
        y->hookPart=y->hook==y->target?y->targetPart:-1;
        y->hookMember=y->hookLayer=-1;
        if(y->job==Y_FOUNDRY){
            if(!y->done && y->body[y->weight].state!=Y_FIXED){y->hook=y->weight;y->hookPart=-1;}
            else if(y->hook>=0 && y->body[y->hook].kind==Y_BELL)y->hook=-1;
        }
        if(y->hook>=0 && y->body[y->hook].kind==Y_SLAB)y->hook=-1;
        if(y->hook==y->target&&yard_construction_target_layer(y)){
            y->hookMember=y->targetMember;y->hookLayer=y->targetLayer;
        }
        if(y->hook>=0)center(y,Y_PULL);
        y->pull=0;
    }
    if(!(keys&Y_X)){
        if(y->held>=0){
            Piece *b=y->body+y->held;Vec v={0,((y->express&&y->held==y->tram)||b->kind==Y_WEIGHT)?8:4,0};advance(&v,y->aim,34);
            if(y->heldPart>=0)yard_furniture_throw(y,y->held,y->heldPart,v);else{detach(y,b,v);b->thrown=1;}
            center(y,Y_THROW);
        }
        y->hook=y->held=y->heldPart=y->hookPart=y->hookMember=y->hookLayer=-1;return;
    }
    if(y->hook>=0){
        if(y->hookMember>=0){
            Piece *b=y->body+y->hook;YardMember m;
            if((b->state!=Y_FIXED&&b->state!=Y_FALL)||b->group<0||
               !yard_construction_part(y->building+b->group,b,y->hook,y->hookMember,y->hookLayer,&m)){
                y->hook=y->hookPart=y->hookMember=y->hookLayer=-1;return;
            }
            y->pull+=dt;
            if(y->pull>=.34f){
                damage_construction(y,b,y->hookMember,y->hookLayer,&m,5,(Vec){0});
                /* The selected part was pinned before any dependent
                   skin emissions. The attached pull has already waited
                   its full catch delay, so take that same body now. */
                if(y->hookFragment>=0){y->pull=.06f;fragment_winch(y,dt,keys,0);}
                else y->hook=y->hookPart=y->hookMember=y->hookLayer=-1;
            }
            return;
        }
        Piece *b=y->body+y->hook;int state=y->hookPart>=0?y->furnishings[y->hook][y->hookPart].state:b->state;
        y->pull+=dt;
        if(y->pull>=(state==Y_FIXED?.34f:.06f)){
            y->held=y->hook;y->heldPart=y->hookPart;y->hook=y->hookPart=-1;
            if(y->heldPart>=0)yard_furniture_hold(y,y->held,y->heldPart);else{detach(y,b,(Vec){0});b->state=Y_HELD;}
            center(y,Y_CATCH);
        }
    }
    if(y->held>=0){
        Vec grip=y->eye;
        if(y->heldPart>=0){
            YardFurnishing f;yard_furniture_at(y,y->held,y->heldPart,&f);
            YardFurnitureState *state=&y->furnishings[y->held][y->heldPart];
            if(state->state!=Y_HELD){y->held=y->heldPart=-1;return;}
            YardFurnitureMotion *m=y->furnitureMotion+state->support-1;
            advance(&grip,y->aim,2.8f+fmaxf(f.r.x,f.r.z));grip.y=fmaxf(f.r.y+.1f,grip.y-.4f);
            advance(&m->p,(Vec){grip.x-m->p.x,grip.y-m->p.y,grip.z-m->p.z},fminf(1,12*dt));m->roll*=.85f;m->tilt*=.85f;
        }else{
            Piece *b=y->body+y->held;advance(&grip,y->aim,4+fmaxf(b->r.x,b->r.z));
            grip.y=limit(grip.y-(b->kind==Y_WEIGHT?1.68f:1.35f),.25f+b->r.y,40);
            advance(&b->p,(Vec){grip.x-b->p.x,grip.y-b->p.y,grip.z-b->p.z},9*dt);b->roll*=.85f;b->tilt*=.85f;
        }
    }
}

static unsigned structural_strength(const Piece *b,int slot){
    return b->broken&(1u<<slot)?0:255-b->memberDamage[slot];
}
/* A severed wing takes a moment about its last sound edge. The lower
   storey hands the motion to the next storey with a longer lever arm.
   A symmetric cut has no preferred side. Use the actual velocity of
   the failed support, not a random demolition direction. */
static Vec fall_velocity(Yard *y,const Facade *g,int index,Vec bias){
    int col=(index-g->first)%g->width,row=(index-g->first)/g->width;
    Piece *b=y->body+index;
    const Piece *lower=row?b-g->width:NULL;
    float u=g->width>1?(2.f*col-g->width+1)/(g->width-1):0;
    int cant=0;
    if(lower&&lower->state==Y_FALL&&lower->age==0){
        bias.x=lower->v.x*1.068f;bias.z=lower->v.z*1.068f;
        b->spin=lower->spin;
    }else{
        if(lower&&lower->state!=Y_FIXED){
            int left=col&&lower[-1].state==Y_FIXED;
            int right=col+1<g->width&&lower[1].state==Y_FIXED;
            cant=left-right;
            if(lower->state==Y_LOOSE||lower->state==Y_FALL){
                bias.x+=limit(lower->v.x*.23f,-4.8f,4.8f);
                bias.z+=limit(lower->v.z*.23f,-4.8f,4.8f);
            }
        }
        /* The broken span folds towards its unsupported centre. */
        b->spin=cant*1.6f-u*.92f;
        Vec edge=city_axis(g,(Vec){cant*1.35f-u*.28f,0,0});
        bias.x+=edge.x;bias.z+=edge.z;
    }
    bias.x=limit(bias.x,-8,8);bias.z=limit(bias.z,-8,8);return bias;
}

/* The fall solver rotates through at most a quarter turn. Evaluate the
   absolute rotating extents without four trigonometric calls per bay.
   These even/odd polynomials cover just that interval. */
static inline float fall_sin(float x){
    float u=x*x;return fabsf(x)*(1-u*(1.f/6-u*(1.f/120-u*(1.f/5040-u/362880))));
}
static inline float fall_cos(float x){
    float u=x*x;return 1-u*(.5f-u*(1.f/24-u*(1.f/720-u/40320)));
}
static Vec fall_bounds(const Piece *b){
    float sr=fall_sin(b->roll),cr=fall_cos(b->roll),st=fall_sin(b->tilt),ct=fall_cos(b->tilt);
    float h=sr*b->r.x+cr*b->r.y;
    return (Vec){cr*b->r.x+sr*b->r.y,ct*h+st*b->r.z,st*h+ct*b->r.z};
}
/* Resolve one closing contact against a fixed bay. Work is bounded by
   the lots containing this moving envelope and the rows it crosses.
   Damage is proportional to normal kinetic energy. A solid wall stops
   the leading section. A failed wall takes momentum out of it. */
static int fall_neighbour(Yard *y,Piece *b,const Facade *home,Vec previous,Vec extent,Vec prior,float bottom,float oldBottom){
    float vx=b->v.x,vz=b->v.z,down=-b->v.y;
    if(vx*vx+vz*vz<.04f&&down<3)return 0;
    float reachX=extent.x,reachZ=extent.z;
    for(int i=0;i<y->buildingCount;i++){
        Facade *g=y->building+i;
        if(g==home||g->standing<=0||!g->width||bottom>=g->standing*3)continue;
        float depth=(g->depth?g->depth:7)*.5f,half=g->width*1.5f;
        float dx=b->p.x-g->x,dz=b->p.z-g->z;
        float px=reachX+(g->side?depth:half)-fabsf(dx),pz=reachZ+(g->side?half:depth)-fabsf(dz);
        if(px<=0||pz<=0)continue;
        int col=(int)(((g->side?dz:dx)+half)*(1.f/3));
        col=col<0?0:col>=g->width?g->width-1:col;
        int top=(int)((b->p.y+extent.y-.001f)*(1.f/3));
        if(top>=g->standing)top=g->standing-1;
        for(int j=(int)(fmaxf(bottom,0)*(1.f/3));j<=top;j++){
            int k=g->first+j*g->width+col;
            if(k>=g->end)break;
            Piece *o=y->body+k;if(o->state!=Y_FIXED)continue;
            int roof=oldBottom>=3*(j+1)-.001f&&bottom<=3*(j+1);
            int axis=px<pz;
            float delta=axis?dx:dz,sign=delta>0?1.f:-1.f;
            float speed=roof?down:-(axis?vx:vz)*sign;
            float travel=fabsf(axis?b->p.x-previous.x:b->p.z-previous.z)+(axis?extent.x-prior.x:extent.z-prior.z);
            if(speed<.8f||(!roof&&(axis?px:pz)>travel+.07f))continue;
            float mass=profile[b->material].mass,other=profile[o->material].mass;
            float share=mass/(mass+other);
            float energy=mass*speed*speed*(1.f/148);
            Vec v={vx*share,-down*.18f*share,vz*share};
            if(roof)v.y=-speed*share;
            int survived=chipped(y,o,energy);
            if(survived){
                /* Use the nearest real column. A blow on the roof tests
                   the slab first and cantilevers may still survive. */
                float u=g->side?b->p.z-o->p.z:b->p.x-o->p.x;
                float d=g->side?-g->side*(b->p.x-o->p.x):b->p.z-o->p.z;
                int slot=roof?(d>0?16:0):1+(u>0)+2*(d>0);
                YardMember m;if(yard_member(g,o,k,slot,&m))damage_member(y,o,slot,&m,energy*1.65f,v);
            }else detach(y,o,v);
            if(roof)b->v.y=survived?0:b->v.y*share;
            else if(axis)b->v.x=survived?-vx*.12f:vx*share;
            else b->v.z=survived?-vz*.12f:vz*share;
            if(survived||energy>.38f){
                if(roof)b->p.y+=3*(j+1)-bottom;
                else if(axis)b->p.x+=sign*px;
                else b->p.z+=sign*pz;
                detach(y,b,(Vec){b->v.x*.76f,b->v.y*.22f,b->v.z*.76f});
                return 1;
            }
            return 0;
        }
    }
    return 0;
}
/* Squeeze the next storey on impact. A continuous column absorbs part
   of its downward velocity and buckles around the crushed joint. */
static void crush_joint(const Facade *g,Piece *b,int index,float speed){
    if(index+g->width>=g->end||speed<5)return;
    Piece *upper=b+g->width;
    if(upper->state!=Y_FALL||upper->p.y-b->p.y>3.48f||
       fabsf(upper->p.x-b->p.x)>2.8f||fabsf(upper->p.z-b->p.z)>2.8f)return;
    float share=profile[b->material].mass/(profile[b->material].mass+profile[upper->material].mass);
    float kick=fminf(speed,18)*share;
    upper->v.y=fminf(0,upper->v.y+kick*.66f);
    Vec impulse=city_axis(g,(Vec){b->spin*kick*.36f,0,0});
    upper->v.x=limit(upper->v.x*.72f+impulse.x,-10,10);
    upper->v.z=limit(upper->v.z*.72f+impulse.z,-10,10);
    upper->spin*=-.62f;
}

static void structural_fall(Yard *y,Facade *g,int index){
    Piece *b=y->body+index;int row=(index-g->first)/g->width,base=row;
    while(base>0&&y->body[index-(row-base+1)*g->width].state!=Y_FIXED)base--;
    /* The surviving columns below determine the initial overturning
       direction. Centre cuts have no invented sideways explosion. */
    const Piece *support=row?b-g->width:b;float x=0,z=0,total=0;
    for(int q=0;q<4;q++){
        float strength=(float)structural_strength(support,q+1);
        x+=(q&1)?strength:-strength;z+=(q&2)?strength:-strength;total+=strength;
    }
    Vec v={total?-x/total:0,0,total?-z/total:0};v=city_axis(g,v);
    v=fall_velocity(y,g,index,v);
    b->v=v;b->offset=base*3.f;b->age=0;b->state=Y_FALL;
    yard_furniture_release(y,index,v);yard_furniture_support_changed(y,index);
    yp_react(y,b->p,YP_EVENT_STRUCTURE,3);
    if(!g->direction){g->age=0;cue(y,Y_RUMBLE,b->p.x,b->p.z);}
    g->direction=1;
    if(g==y->building&&y->job==Y_NIGHT&&!y->tools&&y->eye.z>16&&!y->cutaway)y->cutaway=yard_impact_duration(y);
}
/* Only newly disconnected, still joined rooms can rock as a frame.
   A broken beam, a missing story or an earlier fall separates islands.
   Use the spare landing height (-1) while the room belongs to a pivot. */
static void swing_start(Yard *y,Facade *g,const GhStructureCell *cell){
    int w=g->width,n=g->end-g->first;
    if(g->standing||g->swing.axis||n<4*w)return;
    uint8_t seen[GS_CELLS]={0},queue[GS_CELLS];
    Piece *room=y->body+g->first;
    for(int root=0;root<n;root++){
        if(seen[root]||room[root].state!=Y_FALL||room[root].age!=0)continue;
        int count=1,low=root/w,high=low,feet=0,bearing=0,columns=0;float vx=0,vz=0,spread=0;
        queue[0]=(uint8_t)root;seen[root]=1;
        for(int a=0;a<count;a++){
            int k=queue[a],col=k%w;
            if(k/w>high)high=k/w;
            columns+=col;
            if(k/w==low){feet++;bearing+=col;}
            vx+=room[k].v.x;vz+=room[k].v.z;
            spread+=fabsf(room[k].v.x)+fabsf(room[k].v.z);
            const int next[]={col?k-1:-1,col+1<w?k+1:-1,k-w,k+w};
            for(int d=0;d<4;d++){
                int j=next[d];if(j<0||j>=n||seen[j]||room[j].state!=Y_FALL||room[j].age!=0)continue;
                if(d<2){
                    if(!(cell[k].beam[0]&&cell[j].beam[0])&&!(cell[k].beam[1]&&cell[j].beam[1]))continue;
                }else{
                    const uint8_t *p=cell[k>j?k:j].column;
                    if(!(p[0]|p[1]|p[2]|p[3]))continue;
                }
                seen[j]=1;queue[count++]=(uint8_t)j;
            }
        }
        if(high-low<3)continue;
        vx/=count;vz/=count;spread=spread/count-fabsf(vx)-fabsf(vz);
        /* Even when broken supports have stopped moving, a narrow
           remaining edge can be well outside the upper mass centre. */
        float eccentric=3*((float)columns/count-(float)bearing/feet);
        if(g->side)vz+=eccentric;else vx+=eccentric;
        float kick=fmaxf(fabsf(vx),fabsf(vz));
        /* A centred cut has no moment. A broad, evenly sheared base
           slides under a light hit; a narrow or split footing rocks. */
        if(kick<.08f||(feet==w&&spread<.12f&&kick<3))continue;
        int z=fabsf(vz)*.65f>fabsf(vx),sign=(z?vz:vx)<0?-1:1;
        int along=z==!!g->side;
        float toe=along?w*1.5f:(g->depth?g->depth:7)*.5f;
        float origin=(z?room[root].p.z:room[root].p.x)-(along?(root%w-(w-1)*.5f)*3:0);
        g->swing=(YardSwing){.axis=(z?2:1)*sign,.base=low*3,.height=(high-low+1)*3,
            .toe=toe,.origin=origin,.rate=feet==w?-.62f:-.89f,.drive=1.62f+fminf(kick*.17f,.95f)};
        for(int a=0;a<count;a++)room[queue[a]].offset=-1;
        return;
    }
}
/* A damped counter-swing loads the foot. Once it yields, rotate about
   its outer edge. Gravity accelerates the mass as its centre passes the
   bearing. Share one angular solve and one set of bounds across floors. */
static int swing_step(Yard *y,Facade *g,float dt){
    YardSwing *s=&g->swing;if(!s->axis)return 0;
    int z=s->axis==2||s->axis==-2,sign=s->axis<0?-1:1,along=z==!!g->side;
    float a=s->angle,oldS=fall_sin(a),oldC=fall_cos(a);
    const float stop=1.5707963f;
    int landed=a>=stop;
    float gap=s->base-10*s->clock*s->clock;
    s->clock+=dt;
    if(!landed){
        if(s->clock<.54f)s->rate+=(34*(.072f-a)-3.2f*s->rate)*dt;
        else s->rate+=(s->drive+(oldS-2*s->toe/s->height*oldC)*30/s->height)*dt;
        /* Arrest the first roll when the outer footing slams down. */
        if(s->base>3&&gap>0&&10*s->clock*s->clock>=s->base&&a<.24f)s->rate*=-.34f;
        a=s->angle=fminf(stop,a+s->rate*dt);
        if(a>=stop)s->clock=0;
    }
    float sn=fall_sin(a),cs=fall_cos(a),sine=a<0?-sn:sn,toe=a<0?-s->toe:s->toe;
    float base=a>=stop?0:fmaxf(0,s->base-10*s->clock*s->clock),inv=1/dt;
    float radius=along?1.5f:s->toe,across=along?(g->depth?g->depth:7)*.5f:1.5f;
    float reach=cs*radius+sn*1.5f,last=oldC*radius+oldS*1.5f;
    Vec extent={z?across:reach,sn*radius+cs*1.5f,z?reach:across};
    Vec prior={z?across:last,oldS*radius+oldC*1.5f,z?last:across};
    int left=0;
    for(int k=0;k<g->end-g->first;k++){
        Piece *b=y->body+g->first+k;
        if(b->state!=Y_FALL||b->offset>=0)continue;
        Vec previous=b->p;
        float u=along?sign*(k%g->width-(g->width-1)*.5f)*3:0;
        float h=k/g->width*3+1.5f-s->base;
        if(!landed){
            float pos=s->origin+sign*(toe+(u-toe)*cs+h*sine);
            if(z)b->p.z=pos;else b->p.x=pos;
            b->p.y=base+h*cs-(u-toe)*sine;
            b->v=(Vec){(b->p.x-previous.x)*inv,(b->p.y-previous.y)*inv,(b->p.z-previous.z)*inv};
            b->age+=dt;b->roll=z?0:-sign*a;b->tilt=z?sign*a:0;
            float bottom=b->p.y-extent.y;
            if(fall_neighbour(y,b,g,previous,extent,prior,bottom,previous.y-prior.y))continue;
            if(a<stop){left=1;continue;}
        }
        /* The leading edge stops first. A fracture travels back down
           the frame, carrying impact velocities into the loose debris. */
        float bottom=b->p.y-extent.y;
        float lag=(s->height-h)*.004f+fmaxf(0,bottom)*.012f;
        if(s->clock<lag){left=1;continue;}
        b->offset=0;b->p.y=fmaxf(b->r.y,b->p.y);
        detach(y,b,(Vec){b->v.x*.52f,bottom<.05f?-b->v.y*profile[b->material].bounce*.36f:b->v.y*.44f,b->v.z*.52f});
    }
    if(!left)s->axis=0;
    return left;
}

/* Rebuild only the damaged frame's small graph. Fixed buildings do no
   structural work. Continued overload is sampled at 10 Hz; breaking a
   connection wakes the next solve immediately, including during a fall. */
static void structural_loads(Yard *y,Facade *g){
    GhStructureCell cells[GS_CELLS];GhStructureResult result[GS_CELLS];
    int count=g->end-g->first,floors=count/g->width;
    if(count>GS_CELLS||g->width>GS_WIDTH||floors>GS_FLOORS)return;
    memset(cells,0,(unsigned)count*sizeof *cells);
    for(int k=0;k<count;k++){
        const Piece *b=y->body+g->first+k;GhStructureCell *c=cells+k;
        c->fixed=b->state==Y_FIXED;c->mass=(uint8_t)(profile[b->material].mass*16);c->steel=b->material==YM_STEEL;
        for(int q=0;q<4;q++)c->column[q]=(uint8_t)(structural_strength(b,q+1)*(1-.55f*b->strain));
        c->beam[0]=(uint8_t)structural_strength(b,5);c->beam[1]=(uint8_t)structural_strength(b,6);
        int core=k%g->width==g->width/2&&k+g->width<count;
        unsigned deck=gh_structure_min(structural_strength(b,0),structural_strength(b,16));
        c->deck[0]=(uint8_t)(core?structural_strength(b,17):deck);
        c->deck[1]=(uint8_t)(core?structural_strength(b,18):deck);
    }
    gh_structure_solve(g->width,floors,cells,result);g->dirty=0;
    int pending=0,fractured=0;
    for(int k=0;k<count;k++){
        Piece *b=y->body+g->first+k;if(b->state!=Y_FIXED)continue;
        if(!result[k].connected){structural_fall(y,g,g->first+k);fractured=1;continue;}
        int core=k%g->width==g->width/2&&k+g->width<count;
        const int slots[]={1,2,3,4,5,6,core?17:0,core?18:16};
        for(int q=0;q<8;q++)if(result[k].damage[q]){
            YardMember m;int slot=slots[q];
            if(!yard_member(g,b,g->first+k,slot,&m))continue;
            pending=1;fractured|=damage_member_delta(y,b,slot,&m,result[k].damage[q],.5f,(Vec){0,-.6f,0});
        }
    }
    g->standing=0;
    for(int k=0;k<count;k++)if(y->body[g->first+k].state==Y_FIXED)g->standing=k/g->width+1;
    if(fractured)swing_start(y,g,cells);
    g->dirty=fractured?1:pending?2:0;g->lean=pending?.1f:0;
}
static void structure(Yard *y,Facade *g,float dt){
    if(g->dirty==2){g->lean-=dt;if(g->lean<=.000001f)g->dirty=1;}
    if(g->dirty==1)structural_loads(y,g);
    if(!g->direction){
        if(g->standing<=1){
            if(g==y->building)y->towerDown=1;
            if(y->job==Y_ARCADE&&g-y->building<2&&!g->side)y->progress|=1u<<(g-y->building);
        }return;
    }
    g->age+=dt;int left=swing_step(y,g,dt);
    for(int index=g->first;index<g->end;index++){
        Piece *b=y->body+index;if(b->state!=Y_FALL||b->offset<0)continue;
        Vec previous=b->p;
        Vec prior=fall_bounds(b);float oldBottom=b->p.y-prior.y;
        b->age+=dt;
        float bend=limit((b->age-.2f)*3,0,1);
        Vec shear=city_axis(g,(Vec){b->spin*bend*2.2f,0,0});
        b->v.x=limit(b->v.x+(shear.x-b->roll*2.5f)*dt,-11,11);
        b->v.z=limit(b->v.z+(shear.z+b->tilt*2.5f)*dt,-11,11);
        advance(&b->p,b->v,dt);b->p.y-=10*dt*dt;b->v.y-=20*dt;
        b->roll=limit(b->roll-(b->v.x*.18f+b->roll*.38f)*dt,-1.18f,1.18f);
        b->tilt=limit(b->tilt+(b->v.z*.18f-b->tilt*.38f)*dt,-1.18f,1.18f);
        Vec extent=fall_bounds(b);float bottom=b->p.y-extent.y;
        if(fall_neighbour(y,b,g,previous,extent,prior,bottom,oldBottom))continue;
        /* Only a crossed deck can catch a section. Reproject the contact
           into the live floor plan as a bay drifts off its original stack. */
        int level=(int)((oldBottom+.0001f)*(1.f/3));
        Piece *below=NULL;
        if(level>0&&level<=g->standing&&bottom<=level*3){
            float dx=b->p.x-g->x,dz=b->p.z-g->z;
            float along=g->side?dz:dx,across=g->side?dx:dz;
            int col=(int)((along+g->width*1.5f)*(1.f/3));
            col=col<0?0:col>=g->width?g->width-1:col;
            int k=g->first+(level-1)*g->width+col;
            if(k<g->end&&fabsf(along)<g->width*1.5f+(g->side?extent.z:extent.x)-.1f&&
               fabsf(across)<(g->depth?g->depth:7)*.5f+(g->side?extent.x:extent.z)-.1f&&y->body[k].state==Y_FIXED)below=y->body+k;
        }
        if(!below&&bottom>0){left=1;continue;}
        b->offset=below?level*3.f:0;
        b->p.y+=b->offset-bottom;float speed=-b->v.y;
        crush_joint(g,b,index,speed);
        if(below&&speed>6){
            YardMember slab;
            static const unsigned char floors[]={0,16,17,18};
            for(unsigned q=0;q<sizeof floors;q++)if(yard_member(g,below,(int)(below-y->body),floors[q],&slab))
                damage_member(y,below,floors[q],&slab,speed*.11f,(Vec){b->v.x,-speed*.25f,b->v.z});
            if(!chipped(y,below,speed*.018f)){detach(y,below,(Vec){b->v.x,-speed*.2f,b->v.z});b->offset-=3;left=1;continue;}
        }
        detach(y,b,(Vec){b->v.x*.65f,speed*profile[b->material].bounce*.2f,b->v.z*.65f});
    }
    if(!left){
        g->direction=0;
        if(g==y->building&&g->standing<=1)y->towerDown=1;
        if(y->job==Y_ARCADE&&g-y->building<2&&!g->side&&g->standing<=1)y->progress|=1u<<(g-y->building);
    }
}
static Piece *overlap(Yard *y,Piece *b,int first,int end){
    for(int i=first;i<end;i++){
        Piece *o=&y->body[i];
        if(o->state==Y_FIXED && fabsf(o->p.z-b->p.z)<o->r.z+b->r.z+.04f &&
           fabsf(o->p.x-b->p.x)<o->r.x+b->r.x+.04f && fabsf(o->p.y-b->p.y)<o->r.y+b->r.y+1.25f){
            if(o->kind!=Y_ROOM)return o;
            const Facade *g=y->building+o->group;
            NavigationMembers *cache=navigation_members(g,o,i);
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                const YardMember *base=navigation_member(cache,g,o,i,slot);if(!base)continue;
                int expanded=o->layersBroken[slot]||(slot==15&&yard_construction_pitched(g));
                int count=expanded?yard_construction_count_from_base(g,slot):1;
                for(int part=0;part<count;part++){
                    YardMember m=*base;
                    if(expanded&&!yard_construction_part_from_base(g,o,slot,part,base,&m))continue;
                    Vec r=yard_construction_bounds(&m);
                    if(fabsf(m.p.x-b->p.x)<r.x+b->r.x && fabsf(m.p.y-b->p.y)<r.y+b->r.y && fabsf(m.p.z-b->p.z)<r.z+b->r.z)return o;
                }
            }
        }
    }
    return NULL;
}
static Piece *contact(Yard *y,Piece *b){
    for(int i=0;i<y->buildingCount;i++){
        Facade *g=&y->building[i];
        if(fabsf(b->p.z-g->z)>=b->r.z+(g->side?7.5f:g->depth?g->depth*.5f:3.5f) ||
           fabsf(b->p.x-g->x)>=b->r.x+(g->side?3.5f:g->width*1.5f))continue;
        int j=(int)limit((b->p.y-b->r.y-1.25f)/3,0,g->standing);
        int end=(int)limit((b->p.y+b->r.y)/3+1,0,g->standing);
        Piece *o=overlap(y,b,g->first+j*g->width,g->first+end*g->width);
        if(o)return o;
    }
    /* Fixed supports have priority over resting street props. Skip
       sleeping masonry to bound the scan even after every wall falls. */
    Piece *sleeper=NULL;
    for(int i=y->bridge;i<y->homeCount;i++){
        Piece *o=&y->body[i];
        if(o->state!=Y_FIXED && (sleeper || o->state!=Y_REST))continue;
        if(fabsf(b->p.z-o->p.z)>=b->r.z+o->r.z ||
           fabsf(b->p.x-o->p.x)>=b->r.x+o->r.x ||
           fabsf(b->p.y-o->p.y)>=b->r.y+o->r.y)continue;
        if(o->state==Y_FIXED)return o;
        float closing=(o->p.x-b->p.x)*b->v.x+(o->p.z-b->p.z)*b->v.z;
        if(closing>2)sleeper=o;
    }
    return sleeper;
}

/* A six-metre suspension link constrains each bell to an arc. Its
   clapper can only release the gallery on an actual throw or relay. */
static void swing(Yard *y,float dt){
    for(int i=0;i<2;i++){
        Piece *b=&y->body[y->bell+i];
        if(!b->spin && !b->tilt)continue;
        b->spin-=(20.f/6*sinf(b->tilt)+.72f*b->spin)*dt;
        b->tilt+=dt*b->spin;
        if(fabsf(b->spin)+fabsf(b->tilt)<.003f)b->spin=b->tilt=0;
        b->p.y=10.8f-6*cosf(b->tilt);
        b->p.z=b->offset-6*sinf(b->tilt);
    }
}
static void strike_bell(Yard *y,Piece *bell,float vz,int credit){
    int i=(int)(bell-y->body)-y->bell;
    float speed=vz+6*bell->spin*cosf(bell->tilt);
    bell->spin=limit(bell->spin-.046f*speed,-1.9f,1.9f);
    if(credit && fabsf(speed)>8){
        cue(y,i?Y_HIGH:Y_LOW,bell->p.x,bell->p.z);
        burst(y,bell->p,bell->color);
        if(!(y->rung&(1<<i))){
            y->rung|=1<<i;score(y,900);
            Facade *g=&y->building[i?5:2];
            for(int k=g->first;k<g->first+g->width;k++){
                Piece *o=&y->body[k];
                if(o->state==Y_FIXED)detach(y,o,(Vec){i?-6:6,5,-3});
            }
        }
    }
}
static void chime(Yard *y,Piece *b,Piece *bell){
    strike_bell(y,bell,b->v.z,b->thrown);
    b->v.x*=.55f;b->v.y*=.6f;b->v.z*=-.34f;b->age=0;b->thrown=0;
}
static float piece_mass(const Yard *y,const Piece *b){
    static const float mass[]={3,4,12,18,6,5,1,1,6,1,4,12,18};
    if(b->kind==Y_ROOM)return profile[b->material].mass;
    if(y->express && b->kind==Y_TRAM)return 36;
    return mass[b->kind];
}
/* Latest face entered this tick. Compare penetration / speed by cross
   multiplication so glancing and receding hits need no SH-4 divides. */
static void wall_hit(Yard *y,Piece *b,Piece *wall,float dt){
    float best=dt+.000001f,den=1,speed=0,depthBest=0;Vec normal={0};int selected=-1,selectedPart=0;
    YardMember surface={0};int index=(int)(wall-y->body);const Facade *g=y->building+wall->group;
    NavigationMembers *cache=navigation_members(g,wall,index);
    for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
      const YardMember *base=navigation_member(cache,g,wall,index,slot);if(!base)continue;
      int count=yard_construction_count_from_base(g,slot);
      for(int part=0;part<count;part++){
        YardMember m;if(!yard_construction_part_from_base(g,wall,slot,part,base,&m))continue;
        Vec bound=yard_construction_bounds(&m);
        float d[]={m.p.x-b->p.x,m.p.y-b->p.y,m.p.z-b->p.z};
        float r[]={bound.x+b->r.x,bound.y+b->r.y,bound.z+b->r.z};
        float v[]={b->v.x,b->v.y,b->v.z};
        if(fabsf(d[0])>=r[0]||fabsf(d[1])>=r[1]||fabsf(d[2])>=r[2])continue;
        for(int k=0;k<3;k++){
            float before=d[k]+v[k]*dt,closing=fabsf(v[k]);if(before*v[k]<=0||closing<.001f)continue;
            float sign=before<0?-1:1,depth=r[k]-d[k]*sign;
            if(depth>=0 && depth*den<=best*closing){
                selected=slot;selectedPart=part;surface=m;best=depth;depthBest=depth;den=speed=closing;
                normal=(Vec){0};if(!k)normal.x=sign;else if(k==1)normal.y=sign;else normal.z=sign;
            }
        }
      }
    }
    if(selected<0)return;
    float m=piece_mass(y,b),load=m*speed*speed*(1.f/600);
    /* The bay's aggregate load path still drives the original objectives;
       collision normals and local breakage come from the contacted member. */
    if(selected>=1&&selected<=4 && load>=.015f && !chipped(y,wall,load)){
        float mw=profile[wall->material].mass,k=1.1f*speed/(m+mw);Vec transfer={0};advance(&transfer,normal,k*m);
        detach(y,wall,transfer);wall->thrown=b->thrown;advance(&b->v,normal,-k*mw);return;
    }
    if(load>=.015f && damage_construction(y,wall,selected,selectedPart,&surface,load,b->v)){
        b->v.x*=.94f;b->v.y*=.94f;b->v.z*=.94f;return;
    }
    advance(&b->p,normal,-depthBest);
    advance(&b->v,normal,-speed*(1+surface_bounce[surface.material]));
    if(load>=.1f)cue(y,Y_IMPACT,b->p.x,b->p.z);
}

/* Moving salvage can meet in flight. Use the shallowest overlap as
   the contact normal. Only the normal component changes, so a glancing
   hit keeps its lateral momentum. Masses are relative to one crate. */
static void collide(Yard *y,Piece *a,Piece *b){
    float dz=b->p.z-a->p.z,pz=a->r.z+b->r.z-fabsf(dz);
    if(pz<=0)return;
    float dx=b->p.x-a->p.x,px=a->r.x+b->r.x-fabsf(dx);
    if(px<=0)return;
    float dy=b->p.y-a->p.y,py=a->r.y+b->r.y-fabsf(dy);
    if(py<=0)return;
    Vec n={0};
    float depth;
    if(pz<=px && pz<=py){n.z=dz<0?-1:1;depth=pz;}
    else if(px<=py){n.x=dx<0?-1:1;depth=px;}
    else{n.y=dy<0?-1:1;depth=py;}
    float closing=(a->v.x-b->v.x)*n.x+(a->v.y-b->v.y)*n.y+(a->v.z-b->v.z)*n.z;
    if(closing<=0)return;
    float ma=piece_mass(y,a),mb=piece_mass(y,b);
    float share=mb/(ma+mb);
    float impulse=closing*(closing>2?1.22f:1);
    advance(&a->v,n,-impulse*share);
    advance(&b->v,n,impulse*(1-share));
    /* Limit corrections in a dense pile. A chain of contacts must
       never push a piece through the ground. */
    float correction=limit((depth-.01f)*.65f,0,.25f);
    advance(&a->p,n,-correction*share);
    advance(&b->p,n,correction*(1-share));
    if(a->p.y<a->r.y)a->p.y=a->r.y;
    if(b->p.y<b->r.y)b->p.y=b->r.y;
    if(closing>7){
        float torque=limit((dx*n.z-dz*n.x)*.14f,-.5f,.5f)*closing;
        a->spin=limit(a->spin+torque*share,-5,5);
        b->spin=limit(b->spin-torque*(1-share),-5,5);
        if(a->thrown || b->thrown)a->thrown=b->thrown=1;
        cue(y,Y_IMPACT,b->p.x,b->p.z);
    }
}
static void moving_contacts(Yard *y){
    /* The widest Z extent is a 4.1 m van. Two touching centres must
       share a 5 m band or adjacent bands. Visit each pair once. */
    int16_t head[64]={0},next[Y_BODIES];
    for(int i=0;i<y->count;i++){
        Piece *a=&y->body[i];
        if(a->state!=Y_LOOSE || a->age<=.065f || (a->kind==Y_ROOM&&a->broken))continue;
        int lane=(int)floorf(a->p.z*.2f);
        for(int j=lane-1;j<=lane+1;j++)
            for(int k=head[(unsigned)j&63];k;k=next[k-1])collide(y,a,&y->body[k-1]);
        next[i]=head[(unsigned)lane&63];head[(unsigned)lane&63]=i+1;
    }
}

static void integrate(Yard *y,Piece *b,float dt){
    int express=y->express && b->kind==Y_TRAM;
    float front=b->p.z+b->r.z;
    b->age+=dt;b->v.y-=20*dt;advance(&b->p,b->v,dt);
    if(b->kind!=Y_ROOM || !b->broken)yard_furniture_impact(y,b->p,b->r,&b->v,piece_mass(y,b),-1,-1);
    b->roll+=b->spin*dt;b->tilt+=b->v.z*dt*.12f;
    if(express && !y->delivered && b->v.z>4 && front<26 && b->p.z+b->r.z>=26){
        float back=(b->p.z+b->r.z-26)/b->v.z;
        if(fabsf(b->p.x-back*b->v.x)<=5.6f && b->p.y-back*b->v.y<=7.8f){
            y->delivered=1;score(y,1500);
            for(int i=0;i<14;i++){
                Piece *o=&y->body[i];
                if(o->state==Y_FIXED && fabsf(o->p.x)<=6)detach(y,o,(Vec){o->p.x*1.4f,9,-11});
            }
            burst(y,(Vec){0,3.9f,26},0x51fdef);
        }
    }
    /* Only scan footprints when rubble crosses a three-metre floor.
       Fast impacts on neighbouring walls still go to the impact solver. */
    float floor=0;
    int support=0;
    if(b->kind==Y_ROOM && b->v.y<0){
        float bottom=b->p.y-b->r.y;
        int level=(int)((bottom-b->v.y*dt+.00001f)*(1.f/3));
        if(level>0 && bottom<=3*level){
            for(int k=0;k<y->buildingCount && !support;k++){
                Facade *g=y->building+k;
                if(level>g->standing || (k!=b->group && b->v.y < -12))continue;
                int first=g->first+(level-1)*g->width;
                for(int j=first;j<first+g->width;j++){
                    Piece *o=y->body+j;
                    if(o->state==Y_FIXED && !(o->broken&1u) && fabsf(o->p.x-b->p.x)<=o->r.x+b->r.x &&
                       fabsf(o->p.z-b->p.z)<=o->r.z+b->r.z){
                        floor=3*level;support=j+1;break;
                    }
                }
            }
        }
    }
    Vec v=b->v;
    if(!support && b->age>.065f && v.x*v.x+v.y*v.y+v.z*v.z>144){
        Piece *o=contact(y,b);
        if(o && o->kind==Y_ROOM)wall_hit(y,b,o,dt);
        else if(o && o->kind==Y_SLAB){
            tip(y,o,fabsf(v.z),b->p.y);
            b->v.z*=-.35f;
        }else if(o && o->kind==Y_BELL)chime(y,b,o);
        else if(o){
            int sleeping=o->state==Y_REST;
            float carry=sleeping?.56f:.64f;
            float railSpeed=o->state==Y_FIXED?o->v.x:0;
            /* The ground absorbs downward momentum. Keep a struck prop
               airborne long enough to clear the moving car. */
            float lift=3+(sleeping && v.y<0?0:v.y*.35f);
            detach(y,o,(Vec){railSpeed+v.x*carry,lift,v.z*carry});
            o->thrown=b->thrown;
            if(sleeping){
                burst(y,o->p,o->color);
                cue(y,Y_IMPACT,o->p.x,o->p.z);
            }
            float keep=express?.94f:sleeping?.57f:.43f;
            b->v=(Vec){v.x*keep,v.y*keep,v.z*keep};
        }
    }
    if(b->p.y<=floor+b->r.y && b->v.y<0){
        if(b->v.y<-8){burst(y,b->p,b->color);cue(y,Y_IMPACT,b->p.x,b->p.z);}
        if(y->job==Y_RUSH && (b->kind==Y_TRAM || b->kind==Y_FREIGHT) && fabsf(b->offset)<11){
            unsigned bit=b->offset<0?1:b->offset>0?4:2;
            if(!(y->progress&bit)){y->progress|=bit;score(y,500);center(y,Y_RUMBLE);}
        }else if(!y->express && b->kind==Y_TRAM && !y->trainDown){y->trainDown=1;score(y,500);}
        b->p.y=floor+b->r.y;
        if(b->v.y < -4){
            float bounce=b->kind==Y_CRATE?.42f:b->kind==Y_ROOM?profile[b->material].bounce:.32f;
            b->v.y*=-bounce;b->v.x*=.62f;b->v.z*=.62f;b->spin*=.6f;
        }else{
            /* Sliding friction removes speed per second, including
               in slow motion. Settle without any residual velocity. */
            b->v.y=0;
            float speed2=b->v.x*b->v.x+b->v.z*b->v.z;
            float drag=(b->kind==Y_ROOM?17:11)*dt;
            if(speed2>drag*drag){
                float f=1-drag/sqrtf(speed2);
                b->v.x*=f;b->v.z*=f;b->spin*=1-6*dt;
                b->roll*=1-9*dt;b->tilt*=1-9*dt;
            }else{
                b->state=Y_REST;b->v=(Vec){0};b->spin=b->roll=b->tilt=0;
                if(b->kind==Y_ROOM){
                    /* A stone lands on an edge, with its low face grounded.
                       Reuse its index for a stable fracture profile. */
                    int k=(int)(b-y->body);
                    b->tilt=((k*7)%13-6)*.056f;
                    b->roll=((k*11)%9-4)*.05f;
                    b->r.y=.175f+random01(y)*.4f;
                    b->support=support;
                    b->p.y=floor+b->r.y+.94f*(fabsf(b->roll)+fabsf(b->tilt));
                }
            }
        }
    }
    if(b->group>=Y_HOME_BUILDINGS){
        float x=y->townX*96.f,z=y->townZ*96.f+4;
        b->p.x=limit(b->p.x,x-64,x+64);b->p.z=limit(b->p.z,z-64,z+64);
        return;
    }
    float edge=(express || b->kind==Y_FREIGHT || b->kind==Y_RAIL_SUPPORT || b->kind==Y_RAIL_SPAN || b->kind==Y_PARKED_TRAM)?64:52;
    if((b->p.x<-edge && b->v.x<0) || (b->p.x>edge && b->v.x>0))b->v.x*=-.36f;
    if((b->p.z<-24 && b->v.z<0) || (b->p.z>40 && b->v.z>0))b->v.z*=-.36f;
    b->p.x=limit(b->p.x,-edge,edge);b->p.z=limit(b->p.z,-24,40);
}
/* Mandex is the projectile. A punch checks arm's reach and a launch
   tests the moving body against the actual rooms, cars and bells. */
static Piece *body_contact(Yard *y){
    Vec p=y->eye;
    p.y-=.4f;
    float r=y->flight==Y_VALVE?1.65f:.9f;
    for(int i=0;i<y->count;i++){
        Piece *b=y->body+i;
        /* Loose floor fragments should not cancel a rising launch. */
        if(b->kind==Y_ROOM && ((b->state==Y_REST && y->velocity.y>0) || (b->broken&&b->state!=Y_FIXED&&b->state!=Y_FALL)))continue;
        if(b->state==Y_LOOSE || (b->kind==Y_SLAB && b->state!=Y_FIXED) || fabsf(b->p.z-p.z)>b->r.z+r+.04f ||
           fabsf(b->p.x-p.x)>b->r.x+r+.04f || fabsf(b->p.y-p.y)>b->r.y+r+(b->group>=0?1.25f:0))continue;
        if(b->group>=0 && b->state==Y_FIXED){
            Facade *g=&y->building[b->group];
            NavigationMembers *cache=navigation_members(g,b,i);
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                const YardMember *base=navigation_member(cache,g,b,i,slot);if(!base)continue;
                int expanded=b->layersBroken[slot]||(slot==15&&yard_construction_pitched(g));
                int count=expanded?yard_construction_count_from_base(g,slot):1;
                for(int part=0;part<count;part++){
                    YardMember m=*base;
                    if((expanded&&!yard_construction_part_from_base(g,b,slot,part,base,&m))||member_distance(p,&m)>r*r)continue;
                    Vec d={m.p.x-p.x,m.p.y-p.y,m.p.z-p.z};
                    if(d.x*y->velocity.x+d.y*y->velocity.y+d.z*y->velocity.z>0)return b;
                }
            }
            continue;
        }
        Vec d={b->p.x-p.x,b->p.y-p.y,b->p.z-p.z};
        if(d.x*y->velocity.x+d.y*y->velocity.y+d.z*y->velocity.z>0)return b;
    }
    return NULL;
}
static void smash(Yard *y,Vec p,Piece *direct,int power,float radius,float force){
    Vec heading=y->flying?y->velocity:y->aim;
    float speed=sqrtf(heading.x*heading.x+heading.z*heading.z);
    if(speed<.01f)speed=1;
    heading.x/=speed;heading.z/=speed;
    yp_hit(y,p,radius,force,heading);
    Vec furnishingImpulse={heading.x*force,4,heading.z*force};
    yard_furniture_impact(y,p,(Vec){radius,radius,radius},&furnishingImpulse,8,-1,-1);
    for(int i=0;i<y->count;i++){
        Piece *b=y->body+i;
        float x=b->p.x-p.x,z=b->p.z-p.z,h=b->p.y-p.y;
        float dz=outside(z,b->r.z);
        if(b!=direct && dz>=radius)continue;
        float dx=outside(x,b->r.x),dy=outside(h,b->r.y);
        float d2=dx*dx+dy*dy+dz*dz;
        if(b!=direct && d2>=radius*radius)continue;
        float strength=b==direct?1:1-sqrtf(d2)/radius;
        if(b->kind==Y_BELL){
            if(b==direct)strike_bell(y,b,(heading.z<0?-1:1)*force,1);
            continue;
        }
        if(structural_strike(y,b,p,b==direct?1.6f:radius,strength*force*(1/9.f),
                         (Vec){heading.x*force,4,heading.z*force}))continue;
        if(b!=direct && chipped(y,b,strength*force*(1/9.f)))continue;
        float f=force*strength;
        float spread=b==direct?0:f/limit(sqrtf(x*x+z*z),1,60);
        Vec v={heading.x*f*.25f+x*spread,3+f*.28f,heading.z*f*.25f+z*spread};
        if(b->kind==Y_SLAB){
            tip(y,b,b==direct?f:f*.7f,p.y);
            continue;
        }
        if(b==direct)v=(Vec){heading.x*f,b->kind==Y_TRAM?1.8f:4+f*.12f,heading.z*f};
        detach(y,b,v);b->thrown=1;
    }
    burst(y,p,power==Y_SPLAT?0x91e448:power==Y_BURP?0xffad38:0xffca61);
    center(y,power==Y_SPLAT?Y_GOO:power==Y_BURP?Y_BELCH:force>=28?Y_RUMBLE:Y_IMPACT);
}
static void body_controls(Yard *y,unsigned keys,unsigned pressed,float dt){
    if((pressed&Y_PULSE) && !y->flying){
        do{y->power=(y->power+1)%Y_POWERS;}while(y->used&(1<<y->power));
        center(y,Y_CLICK);
    }
    if(!y->flying && (pressed&Y_X)){
        if(y->vy<=0 && fabsf(y->eye.y-1.86f-yard_walk_height(y,(Vec){y->eye.x,y->eye.y-1.86f,y->eye.z}))<.04f){y->charging=1;y->charge=0;center(y,Y_PULL);}
        else{y->flying=1;y->diving=1;y->flight=Y_BODY;y->velocity=(Vec){0,-30,0};}
    }
    if(y->charging){
        if(pressed&Y_B){
            y->charging=0;y->charge=0;y->cool=.18f;center(y,Y_CLICK);
        }else if(keys&Y_X)y->charge=limit(y->charge+dt/.6f,0,1);
        else{
            int power=y->power;
            if(power)y->used|=1<<power;
            y->power=Y_BODY;y->flight=power;y->airtime=0;
            y->flying=1;y->charging=y->diving=y->airAction=0;
            float speed=(14+20*y->charge)*(power==Y_TURBO?1.35f:power==Y_VALVE?.75f:1);
            y->velocity=(Vec){0,3+4*y->charge,0};
            advance(&y->velocity,y->aim,speed);
            y->charge=0;center(y,Y_THROW);
        }
    }else if(y->flying && !y->diving && (pressed&(Y_A|Y_X))){
        if(!y->airAction && y->flight==Y_BEANS){
            y->velocity.x*=1.55f;y->velocity.z*=1.55f;
            y->velocity.y=limit(y->velocity.y+6,7,35);
            y->airAction=1;center(y,Y_JET);
        }else if(!y->airAction && y->flight==Y_BURP){
            smash(y,y->eye,NULL,Y_BURP,6,32);y->airAction=1;
        }else{
            y->velocity.x*=.4f;y->velocity.z*=.4f;y->velocity.y=-30;y->diving=1;
            center(y,Y_THROW);
        }
    }
}
static void fly(Yard *y,float dt,int f,int strafe,float sy,float cy){
    int power=y->flight;
    y->airtime+=dt;
    if(!y->diving && (f || strafe)){
        /* Camera-relative steering. Keep the original ballistic arc
           with neutral input and cap the horizontal speed of a jet. */
        float steer=(power==Y_TOWEL?28:power==Y_VALVE?8:16)*dt;
        if(f && strafe)steer*=.7071068f;
        Vec *v=&y->velocity;
        v->x+=(sy*f+cy*strafe)*steer;v->z+=(cy*f-sy*strafe)*steer;
        float v2=v->x*v->x+v->z*v->z;
        if(v2>3136){float k=56/sqrtf(v2);v->x*=k;v->z*=k;}
    }
    y->velocity.y-=(power==Y_TOWEL && y->airtime<1.8f && !y->diving?6:20)*dt;
    Vec *p=&y->eye;
    Vec previous=*p;
    advance(p,y->velocity,dt);
    country_bounds(previous,&p->x,&p->z);
    country_stream(y);
    Piece *hit=body_contact(y);
    float ground=yard_floor_below(y,*p,(Vec){.15f,0,.15f},previous.y-1.86f,NULL);
    if(!hit && p->y>ground+1.86f)return;
    if(p->y<ground+1.86f)p->y=ground+1.86f;
    Vec centerPoint=*p;centerPoint.y-=.4f;
    float radius=y->diving?4.8f:hit?2.9f:2;
    float force=limit(sqrtf(y->velocity.x*y->velocity.x+y->velocity.z*y->velocity.z)+2,15,46);
    if(y->diving)force=36;
    if(power==Y_QUAKE){radius=y->diving?6:5;force=y->diving?52:44;}
    if(power==Y_SPLAT){radius=7;force=26;}
    if(power==Y_BURP && !y->airAction){radius=6;force=32;}
    if(power==Y_VALVE){radius=5;force=33;}
    smash(y,centerPoint,hit,power,radius,force);
    if(power==Y_BREAKER && hit && hit->kind==Y_ROOM && !y->airAction && p->y>1.86f){
        y->airAction=1;y->velocity.x*=.8f;y->velocity.z*=.8f;return;
    }
    /* A wall kicks Mandex back out of the falling facade. Use the
       impact heading, independent of where the player looks next. */
    int rebound=hit && hit->kind==Y_ROOM;
    if(rebound && hit->group<Y_HOME_BUILDINGS && !y->building[hit->group].side)y->cutaway=yard_impact_duration(y);
    y->impact=hit && hit->kind==Y_SLAB?.52f:rebound?.38f:0;y->vy=rebound?3:0;
    y->flying=y->diving=y->flight=0;
}

/* A moving mission prop can disturb one resting architectural part
   without waking the whole pile. The same response also lets debris
   transfer momentum back to crates and loose vehicles. */
static NavigationBounds fragment_bay_query(NavigationBounds q){
    /* The existing slab includes 1.25 m of roof headroom. Widen the
       conservative query in integer space instead of adding that height
       to every bay for every fragment on soft-float ARM9. */
    if(q.minY!=INT32_MIN)q.minY-=80;
    if(q.maxY!=INT32_MAX)q.maxY+=80;
    return q;
}
static int fragment_member_intersects(const Facade *g,int slot,const NavigationMembers *members,
    const NavigationBounds *query){
    /* Wall children stay inside their primary envelope. Pitched rafters
       and skins extend above the old flat roof, so retain their full test. */
    return (slot==15&&yard_construction_pitched(g))||navigation_intersects(query,members->bounds+slot);
}
#ifdef GH_HANDHELD_DS
/* Keep the detailed contact solver separate from the large tick loop. */
__attribute__((noinline))
#endif
static void fragment_structure_contact(Yard *y,int index,float dt){
    YFragment *f=y->fragments.body+index;
    if(!yf_active(f,y->eye))return;
    float speedSquared=f->v.x*f->v.x+f->v.y*f->v.y+f->v.z*f->v.z;
    if(speedSquared<.0001f)return;
    Vec inverse={0};int inverseReady=0;
    Vec extent=yf_cached_bounds(&y->fragments,index),start=f->p;advance(&start,f->v,-dt);
    Vec mid=start;advance(&mid,f->v,dt*.5f);
    Vec sweep={extent.x+fabsf(f->v.x)*dt*.5f,extent.y+fabsf(f->v.y)*dt*.5f,extent.z+fabsf(f->v.z)*dt*.5f};
    int gentle=speedSquared<36;
    NavigationBounds query=navigation_bounds(mid,sweep);
    NavigationBounds bayQuery=fragment_bay_query(query);
    uint32_t lots=supportWorld.owner==y?support_lots(&query):UINT32_MAX;
    float best=dt+.00001f,closing=0;int owner=-1,member=-1,layer=0;Vec normal={0};YardMember surface={0};
    int firstRow=yard_floor_int((mid.y-sweep.y-4.3f)/3),lastRow=yard_floor_int((mid.y+sweep.y+1.6f)/3);
    if(firstRow<0)firstRow=0;
    for(int k=0;k<y->buildingCount;k++){
        if(!(lots&(1u<<k)))continue;
        const Facade *g=y->building+k;if(!g->standing||g->width<=0)continue;
        int low=firstRow,high=lastRow;
        int rows=(g->end-g->first)/g->width;
        if(high>=rows)high=rows-1;
        for(int i=g->first+low*g->width;i<g->first+(high+1)*g->width;i++){
            Piece *b=y->body+i;if(b->state!=Y_FIXED)continue;
            if(f->owner==i&&(uint32_t)(y->fragments.clock-f->born)<6)continue;
            if(!support_body_intersects(y,b,i,&bayQuery))continue;
            /* Velocity is unchanged throughout the ordered search. Most
               sweeps need no slabs; the others share these three values. */
            if(!inverseReady){
                inverse=(Vec){reciprocal(f->v.x),reciprocal(f->v.y),reciprocal(f->v.z)};
                inverseReady=1;
            }
            float lo=0,hi=dt;
            if(!slab(b->p.x-start.x,b->r.x+extent.x,inverse.x,&lo,&hi)||
               !slab(b->p.z-start.z,b->r.z+extent.z,inverse.z,&lo,&hi)||
               !slab(b->p.y-start.y,b->r.y+1.25f+extent.y,inverse.y,&lo,&hi))continue;
            NavigationMembers *members=navigation_members(g,b,i);
            for(int slot=1;slot<=15;slot++){
                const YardMember *base=navigation_member(members,g,b,i,slot);
                if(!base)continue;
                if(!fragment_member_intersects(g,slot,members,&query))continue;
                int count=yard_construction_count_from_base(g,slot);
                YardMember compound;int compact=0;
                if(count>1&&yard_construction_wall(slot)){
                    compound=*base;
                    /* Most nearby rubble never reaches this particular
                       wall. Reject its unchanged compound before decoding
                       eight finite children and their rotated bounds. */
                    if(fabsf(mid.x-compound.p.x)>sweep.x+compound.r.x||
                       fabsf(mid.y-compound.p.y)>sweep.y+compound.r.y||
                       fabsf(mid.z-compound.p.z)>sweep.z+compound.r.z)continue;
                    /* Sound skins completely enclose this wall. Gentle
                       motion cannot fracture it and can use the compound;
                       any local opening immediately restores child contacts. */
                    float outsideSkin=compound.r.x<compound.r.z?
                        fabsf(start.x-compound.p.x)-compound.r.x-extent.x:
                        fabsf(start.z-compound.p.z)-compound.r.z-extent.z;
                    compact=gentle&&!b->layersBroken[slot]&&outsideSkin>=0;
                    if(compact)count=1;
                }
                for(int part=0;part<count;part++){
                    YardMember m;
                    if(compact||count==1){m=*base;m.fastener=YC_BOLT;}
                    else if(!yard_construction_part_from_base(g,b,slot,part,base,&m))continue;
                    Vec r=yard_construction_bounds(&m);r.x+=extent.x;r.y+=extent.y;r.z+=extent.z;
                    lo=0;hi=best;
                    if(!slab(m.p.x-start.x,r.x,inverse.x,&lo,&hi)||
                       !slab(m.p.y-start.y,r.y,inverse.y,&lo,&hi)||
                       !slab(m.p.z-start.z,r.z,inverse.z,&lo,&hi)||lo>dt||lo>=best||hi<=0)continue;
                    Vec at=start;advance(&at,f->v,lo);
                    float dx=m.p.x-at.x,dy=m.p.y-at.y,dz=m.p.z-at.z;Vec n={0};
                    if(fabsf(dx)*r.y>=fabsf(dy)*r.x&&fabsf(dx)*r.z>=fabsf(dz)*r.x)n.x=dx<0?-1:1;
                    else if(fabsf(dy)*r.z>=fabsf(dz)*r.y)n.y=dy<0?-1:1;
                    else n.z=dz<0?-1:1;
                    float speed=n.x*f->v.x+n.y*f->v.y+n.z*f->v.z;if(speed<=.1f)continue;
                    owner=i;member=slot;layer=part;surface=m;normal=n;best=lo;closing=speed;
                }
            }
        }
    }
    if(owner<0)return;
    Vec incoming=f->v;float load=closing*closing/(f->invMass*920);
    /* Keep the impacting identity pinned while breaking the struck part:
       the emitted body must never recycle the object still in contact. */
    f->state=3;
    /* Gentle rubble still collides. Only energetic closing motion can
       fracture the surviving surface. */
    int broken=closing>=6?damage_construction(y,y->body+owner,member,layer,&surface,load,incoming):0;
    f->state=1;f->quiet=0;f->recent=y->fragments.clock;
    if(broken){f->v.x*=.72f;f->v.y*=.72f;f->v.z*=.72f;return;}
    f->p=start;advance(&f->p,incoming,fmaxf(0,best-.0001f));
    advance(&f->v,normal,-closing*(1+f->bounce));
}
static void fragment_body_contacts(Yard *y,Vec playerMotion){
    for(int i=0;i<y->fragments.count;i++){
        YFragment *f=y->fragments.body+i;
        if(!f->state||f->state==3)continue;
        float dx=f->p.x-y->eye.x,dz=f->p.z-y->eye.z;
        if(dx*dx+dz*dz>96*96)continue;
        Vec r=yf_cached_bounds(&y->fragments,i);
        for(int j=y->bridge;j<y->homeCount;j++){
            Piece *b=y->body+j;
            if(b->state!=Y_LOOSE&&b->state!=Y_REST&&
               (b->state!=Y_FIXED||(b->kind!=Y_BELL&&(b->kind!=Y_VAN||!b->v.z))))continue;
            if(fabsf(f->p.x-b->p.x)>r.x+b->r.x||fabsf(f->p.y-b->p.y)>r.y+b->r.y||
               fabsf(f->p.z-b->p.z)>r.z+b->r.z)continue;
            if(b->kind==Y_BELL&&f->state==1&&fabsf(f->v.z)>8)strike_bell(y,b,f->v.z,1);
            YFragment proxy={.p=b->p,.v=b->v,.r=b->r,.state=b->state==Y_REST?2:1,.bounce=.14f,
                .invMass=b->state==Y_FIXED||b->kind==Y_TRAM?0:1/piece_mass(y,b)};
            if(yf_pair_extents(f,&proxy,r,b->r)){
                yf_wake(&y->fragments,i,f->v);
                if(b->state!=Y_FIXED&&b->kind!=Y_TRAM){b->p=proxy.p;b->v=proxy.v;b->age=0;b->state=Y_LOOSE;}
            }
        }
        if(f->state==2&&(playerMotion.x*playerMotion.x+playerMotion.z*playerMotion.z)>.04f&&
           fabsf(f->p.x-y->eye.x)<r.x+.28f&&fabsf(f->p.z-y->eye.z)<r.z+.28f&&
           fabsf(f->p.y-(y->eye.y-.94f))<r.y+.9f){
            yf_wake(&y->fragments,i,(Vec){playerMotion.x*.6f,.7f,playerMotion.z*.6f});
        }
    }
}
static float fragment_floor(const void *world,Vec p,Vec r,float bottom,int *support){
    return yard_floor_below((const Yard *)world,p,r,bottom,support);
}
static int fragment_supported(const void *world,unsigned support){
    return yard_support_alive(world,support);
}
static float stick(int val){
    if(!val)return 0;
    float n=limit((fabsf((float)val)-12)/115,0,1);
    return (val<0?-n:n)*(.48f+.52f*n);
}
static void tick(Yard *y,YardPad pad,unsigned pressed,int refreshTarget){
    unsigned keys=pad.keys;
    float dt=(keys&Y_FOCUS)?1.f/180:1.f/60;
    y->time+=dt;y->cool-=dt;y->flash-=dt;
    if(y->talkTicks>0)y->talkTicks--;
    if((y->combo-=dt)<=0)y->chain=0;
    float turn=(keys&Y_FOCUS)?.45f:1;
    y->yaw+=stick(pad.x)*.049f*turn;
    /* Blend to the impact view along the short arc. */
    if(y->yaw>3.14159265f)y->yaw-=6.28318531f;
    if(y->yaw< -3.14159265f)y->yaw+=6.28318531f;
    y->pitch=limit(y->pitch-stick(pad.y)*.019f*turn,-1.22f,1.35f);
    float sy,cy;
#ifdef GH_HANDHELD_DS
    /* A DS frame can step the same view four times. Cache by the actual
       angles, including signed zero, so teleports and edits to the camera
       are handled even with a neutral stick. */
    static struct {uint32_t yaw,pitch;int ready;float sy,cy;Vec aim;} view;
    uint32_t yawBits,pitchBits;
    memcpy(&yawBits,&y->yaw,sizeof yawBits);memcpy(&pitchBits,&y->pitch,sizeof pitchBits);
    if(view.ready&&view.yaw==yawBits&&view.pitch==pitchBits){
        sy=view.sy;cy=view.cy;y->aim=view.aim;
    }else
#endif
    {
        sy=sinf(y->yaw);cy=cosf(y->yaw);float cp=cosf(y->pitch);
        y->aim=(Vec){sy*cp,sinf(y->pitch),cy*cp};
#ifdef GH_HANDHELD_DS
        view.yaw=yawBits;view.pitch=pitchBits;view.ready=1;view.sy=sy;view.cy=cy;view.aim=y->aim;
#endif
    }
    yf_focus(&y->fragments,y->eye,y->aim);
    yard_furniture_begin_tick(y);
    int f=!!(keys&Y_UP)-!!(keys&Y_DOWN),s=!!(keys&Y_RIGHT)-!!(keys&Y_LEFT);
    Vec *p=&y->eye;
    Vec start=*p;
    if(y->cutaway>0){
        y->cutaway-=dt;
        if((y->settings&Y_NO_CAMERA) || y->cutaway<0 || y->tools || keys || stick(pad.x) || stick(pad.y))y->cutaway=0;
    }
    y->fist-=dt;y->impact-=dt;
    int debrisGrip=!y->tools&&(y->heldFragment>=0||y->hookFragment>=0);
    if(!y->tools&&!debrisGrip&&!y->flying&&!y->charging&&(pressed&Y_X)&&fabsf(y->vy)<.5f){
        float range=trace(y);
        debrisGrip=range<=yard_grip_reach(y)&&fragment_valid(y,y->targetFragment,y->targetFragmentSerial);
    }
    if(!y->tools&&!debrisGrip)body_controls(y,keys,pressed,dt);
    int gliding=y->flying && y->flight==Y_TOWEL && y->airtime+dt<1.8f && !y->diving;
    if(y->flying)fly(y,dt,f,s,sy,cy);
    else{
        Vec foot={p->x,p->y-1.86f,p->z};float ground=yard_walk_height(y,foot);
        if(!y->charging && (pressed&Y_A) && y->vy<=0 && fabsf(foot.y-ground)<.04f){y->vy=8.5f;center(y,Y_HOP);}
        if(f || s || y->impact>0){
            float step=dt*(f && s?6.364f:9),recoil=y->impact>0?y->impact*dt*1.8f:0;
            Vec next=foot;next.x+=(sy*f+cy*s)*step-y->velocity.x*recoil;next.z+=(cy*f-sy*s)*step-y->velocity.z*recoil;
            country_bounds(*p,&next.x,&next.z);
            Vec axis=foot;axis.x=next.x;
            if(!yard_walk_blocked(y,foot,axis,.2f,1))foot.x=axis.x;
            axis=foot;axis.z=next.z;
            if(!yard_walk_blocked(y,foot,axis,.2f,1))foot.z=axis.z;
            p->x=foot.x;p->z=foot.z;
            ground=yard_walk_height(y,foot);
        }
        /* The first floor query already covers an unmoved horizontal
           footprint. Jumping changes vy, not this foot or its geometry. */
        float ceiling=y->vy>0?city_ceiling(y,foot,p->y):1000;
        y->vy-=20*dt;p->y+=y->vy*dt;
        if(y->vy>0&&p->y>ceiling){p->y=ceiling;y->vy=0;}
        if(p->y<1.86f+ground){p->y=1.86f+ground;y->vy=0;}
    }
    country_stream(y);
    /* Avoid rebuilding the support grid on quiet streets. Tools and
       existing debris still get the index before contact. A new fracture
       can populate the pools later in this very tick. */
    if(y->fragments.count||y->furnitureActive||y->furnitureChangedCount||
       y->furniturePendingCount||y->tools||y->flying||(keys&(Y_B|Y_PULSE)))support_begin(y);
    else supportWorld.owner=NULL;
    float rate=1/dt;
    sling_step(&y->pose,dt,(p->x-start.x)*rate,y->flying?y->velocity.y:y->vy,(p->z-start.z)*rate,
        sy,cy,gliding?6:20,p->y>1.86f,y->charging,y->flying,y->diving,
        y->flying?(y->flight==Y_VALVE):y->power==Y_VALVE?y->charge:0);
    /* Intermediate catch-up ticks need a ray only when an action can
       consume it. The final tick refreshes the sight for presentation;
       movement, flight and physical contacts use their own queries. */
    float targetRange=(refreshTarget||y->tools||(keys&(Y_B|Y_X|Y_PULSE)))?trace(y):0;
    if(debrisGrip)fragment_winch(y,dt,keys,pressed);
    else if(y->tools){
        float range=targetRange;
        winch(y,dt,keys,pressed);
        if((keys&(Y_PULSE|Y_B)) && y->cool<=0 && y->held<0 && y->hook<0&&y->heldFragment<0&&y->hookFragment<0)pulse(y,range);
    }else if(!y->flying && !y->charging && (keys&Y_B) && y->cool<=0){
        float range=targetRange;
        y->fist=y->cool=.28f;
        if((y->target>=0||y->targetFragment>=0) && range<=3.4f){
            Vec punch=*p;advance(&punch,y->aim,range);
            if(fragment_valid(y,y->targetFragment,y->targetFragmentSerial)){
                yf_wake(&y->fragments,y->targetFragment,(Vec){y->aim.x*7,2+y->aim.y*7,y->aim.z*7});
                burst(y,punch,0xd3a875);center(y,Y_IMPACT);
            }else if(y->targetPart>=0){yard_furniture_damage(y,y->target,y->targetPart,.56f,(Vec){y->aim.x*7,2+y->aim.y*7,y->aim.z*7});burst(y,punch,0xd3a875);center(y,Y_IMPACT);}
            else if(y->targetMember>=0 && y->body[y->target].group>=0){
                Piece *b=y->body+y->target;YardMember m;
                int part=y->targetLayer<0?0:y->targetLayer;
                if(yard_construction_part(y->building+b->group,b,y->target,y->targetMember,part,&m))
                    damage_construction(y,b,y->targetMember,part,&m,y->targetMember>=19?2:1,(Vec){y->aim.x*7,3,y->aim.z*7});
                yp_hit(y,punch,1.1f,8,y->aim);
            }else smash(y,punch,y->body+y->target,Y_BODY,1.5f,25);
        }else{Vec hit=*p;advance(&hit,y->aim,1.8f);hit.y-=.65f;if(!yp_hit(y,hit,1.5f,25,y->aim))center(y,Y_THROW);}
    }
    Piece *cab=y->body+y->taxi;
    if(cab->state==Y_FIXED && cab->v.z>0){
        /* Keep the crossing clear while the player is in the lane,
           including a jump that might land on the next tick. */
        float next=cab->p.z+cab->v.z*dt;
        if(p->z<=cab->p.z || fabsf(p->x-cab->p.x)>=cab->r.x+.34f ||
           p->z-next>=cab->r.z+.34f)cab->p.z=next;
        cab->v.z=limit((-6-cab->p.z)*2,0,5.5f);
        if(cab->v.z<.02f)cab->v.z=0;
    }
    step_approaches(y);
    if(y->job==Y_DOCKS)cascade(y,dt);
    else if(y->job==Y_FOUNDRY)swing(y,dt);
    else if(y->tram>=0){
        if(y->body[y->bridge].state!=Y_FIXED || y->body[y->bridge+1].state!=Y_FIXED)y->lean+=dt;
        rail(y);
        if(((y->express && !y->trainDown) || (y->job==Y_RUSH && !y->done)) && (int)(y->time*2)!=(int)((y->time-dt)*2))
            cue(y,Y_RAIL,y->body[y->tram].p.x,4);
    }
    for(int i=0;i<y->buildingCount;i++)structure(y,&y->building[i],dt);
    int moving=0;
    for(int i=0;i<y->count;i++){
        Piece *b=y->body+i;
        if(b->state==Y_REST && b->support && y->body[b->support-1].state!=Y_FIXED){
            b->state=Y_LOOSE;b->support=0;b->age=0;
        }
        if(b->state==Y_LOOSE){moving=1;integrate(y,b,dt);}
    }
    if(moving){
    moving_contacts(y);
    }
    if(!supportWorld.owner&&(y->fragments.count||y->furnitureActive||
       y->furnitureChangedCount||y->furniturePendingCount))support_begin(y);
    yf_step_supported(&y->fragments,y->eye,dt,y,fragment_floor,fragment_supported);
    int fragments=y->fragments.count;
    for(int i=0;i<fragments;i++)fragment_structure_contact(y,i,dt);
    if(fragments)fragment_body_contacts(y,(Vec){(p->x-start.x)/dt,0,(p->z-start.z)/dt});
    for(int i=0;i<y->fragments.count;i++)if(yf_active(y->fragments.body+i,y->eye)){
        YFragment *f=y->fragments.body+i;yard_furniture_impact(y,f->p,yf_cached_bounds(&y->fragments,i),&f->v,1/f->invMass,-1,-1);
    }
    yard_furniture_step(y,dt);
    supportWorld.owner=NULL;
    yp_step(y,dt);
    y->interior=yard_room_at(y,(Vec){y->eye.x,y->eye.y-1.86f,y->eye.z});
    y->floor=y->interior<0?0:(int)fmaxf(0,floorf((y->eye.y-1.825f)/3));
    if(y->settings&Y_NO_CAMERA)y->cutaway=0;
    for(int i=0;i<Y_LAMPS;i++){
        float a=y->lamp[i];
        if(a>0 && a<1.54f)y->lamp[i]=limit(a+(1.1f+2*a)*dt,0,1.54f);
    }
    for(int i=0;i<Y_DUST;i++){
        Chip *cloud=y->dust+i;
        if(cloud->life<=0)continue;
        advance(&cloud->p,cloud->v,dt);
        cloud->life-=dt*.54f;
    }
    for(int i=0;i<Y_CHIPS;i++){
        Chip *c=&y->chips[i];
        if(c->life<=0)continue;
        advance(&c->p,c->v,dt);c->v.y-=22*dt;c->life-=dt;
        if(c->p.y<0){c->p.y=0;c->v.y*=-.4f;}
    }
    int complete=y->job==Y_ARCADE?y->progress==3:y->job==Y_RUSH?y->progress==7:
        y->job==Y_DOCKS?(y->lanes==3 && y->towerDown):y->job==Y_FOUNDRY?y->rung==3:y->trainDown && (y->express?y->delivered:y->towerDown);
    if(complete && !y->hub && !y->done){
        y->done=1;
        if(y->story==2)y->campaignKit=1;else y->cleared|=1<<y->job;
        y->unlocked=1;center(y,Y_WIN);
    }
}

int yard_hub_dispatch(const Yard *y){
    float dx=y->eye.x,dz=y->eye.z+10;
    return y->hub&&dx*dx+dz*dz<=3.5f*3.5f&&fabsf(y->eye.y-1.86f)<.35f&&fabsf(y->vy)<1.5f&&!y->flying;
}
int yard_hub_rows(const Yard *y){return y->hubSave==GH_CAMPAIGN_SAVE_FAILED?6:5;}
void yard_hub_next(const Yard *y,char text[40]){
    int cursor=y->hubLevels+y->hubMissions,job=gh_campaign_mission_at(cursor);
    if(cursor>=GH_CAMPAIGN_END)snprintf(text,40,"CAMPAIGN COMPLETE");
    else if(job>=0)snprintf(text,40,"NEXT: %s",gh_campaign_mission_title(job));
    else snprintf(text,40,"NEXT: PROPERTY %d",gh_campaign_property_at(cursor));
    for(char *p=text;*p;p++)if(*p>='a'&&*p<='z')*p+='A'-'a';
}
const char *yard_hub_name(const Yard *y){
    static const char *const names[]={"ROSA","MILO","JUNE","IVO","NELL","TARIQ","MINA","SOL"};
    return names[(unsigned)y->talk%8];
}
const char *yard_hub_line(const Yard *y){
    return y->talkKind==1?"EASY! GIVE US ROOM TO GET CLEAR.":
        y->talkKind==2?"GOOD WORK. DISPATCH HAS YOUR NEXT JOB.":
        "WELCOME. THE GOLD SIGN IS DISPATCH.";
}
/* Use the same construction, furniture and debris visibility query as the
   player's tools. A resident behind a wall cannot talk through it. */
static void hub_talk(Yard *y){
    int nearest=-1;float distance=3.01f;
    Vec aim=y->aim;
    int target=y->target,part=y->targetPart,member=y->targetMember,layer=y->targetLayer,fragment=y->targetFragment;
    unsigned serial=y->targetFragmentSerial;float range=y->targetDistance;
    for(int i=0;i<y->people.count;i++){
        const YPerson *p=y->people.active+i;
        if(p->enemy||!p->visible||p->state!=YP_STANDING)continue;
        Vec d={p->p.x-y->eye.x,p->p.y+1.45f-y->eye.y,p->p.z-y->eye.z};
        float n=sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);
        if(n<.05f||n>3||n>=distance||(d.x*aim.x+d.y*aim.y+d.z*aim.z)<n*.65f)continue;
        y->aim=(Vec){d.x/n,d.y/n,d.z/n};
        if(trace(y)+.12f<n)continue;
        nearest=i;distance=n;
    }
    y->aim=aim;y->target=target;y->targetPart=part;y->targetMember=member;y->targetLayer=layer;
    y->targetFragment=fragment;y->targetFragmentSerial=serial;y->targetDistance=range;
    if(nearest>=0){
        const YPerson *p=y->people.active+nearest;
        y->talk=p->id;y->talkKind=p->alarm>0||p->brace>0||p->evading>0||p->provoked>0||
            p->reaction==YP_FLEE||p->reaction==YP_DODGE?1:y->hubMissions>0||y->cleared?2:0;
        y->talkTicks=300;center(y,Y_CLICK);
    }
}
static void release_grip(Yard *y){
    if(y->held>=0){
        if(y->heldPart>=0)yard_furniture_throw(y,y->held,y->heldPart,(Vec){0});
        else detach(y,&y->body[y->held],(Vec){0});
    }
    y->held=y->hook=y->heldPart=y->hookPart=-1;
    y->hookMember=y->hookLayer=-1;
    if(fragment_valid(y,y->heldFragment,y->heldFragmentSerial)){
        y->fragments.body[y->heldFragment].state=2;yf_wake(&y->fragments,y->heldFragment,(Vec){0});
    }
    y->heldFragment=y->hookFragment=-1;
    yf_pin(&y->fragments,0);
}
static void hub_menu_reset(Yard *y,unsigned held){
    /* A menu interrupts the action, including X still held while opening
       it. Releasing in a menu must never become a launch or throw later. */
    y->charging=0;y->charge=y->pull=0;release_grip(y);
    y->previous=y->blocked=held;y->pressed=0;
}
void yard_enter(Yard *y,YardPad pad){
    y->story=0;reset(y,0);y->board=1;y->previous=y->blocked=pad.keys;
}
void yard_enter_story(Yard *y,int job,YardPad pad){
    y->story=1;reset(y,job);y->cursor=job;y->previous=y->blocked=pad.keys;
}
void yard_enter_hub(Yard *y,YardPad pad){
    /* Side-view trips leave this allocation untouched. Resume the physical
       city rather than rebuilding damaged rooms, furnishings and residents.
       A different 3D job still replaces it; Restart explicitly clears hub. */
    if(y->hub&&!y->active){
        y->story=0;y->active=1;y->board=y->cursor=y->request=0;
        y->campaignEarned=0;y->events=0;
        hub_menu_reset(y,pad.keys);
        return;
    }
    y->story=0;reset(y,Y_NIGHT);y->hub=1;y->pitch=0;y->aim=(Vec){0,0,1};
    y->previous=y->blocked=pad.keys;
}
void yard_update(Yard *y,YardPad pad,unsigned steps){
    y->events=0;
    if(!pad.connected){
        if(y->hub)hub_menu_reset(y,0);
        y->board=y->hub?2:1;y->cursor=y->job;y->previous=y->pressed=0;
        return;
    }
    unsigned pressed=pad.keys&~y->previous;
    y->previous=pad.keys;y->blocked&=pad.keys;
    if(y->board){
        if(y->hub&&y->board==4){
            int rows=yard_hub_rows(y);
            if(y->cursor>=rows)y->cursor=rows-1;
            if(pressed&(Y_UP|Y_DOWN))y->cursor=(y->cursor+(pressed&Y_DOWN?1:rows-1))%rows;
            if(pressed&(Y_B|Y_START)){y->board=0;hub_menu_reset(y,pad.keys);return;}
            if(pressed&(Y_A|Y_Y)){
                hub_menu_reset(y,pad.keys);
                if(y->cursor==2){yard_enter(y,pad);return;}
                if(y->cursor<2||y->cursor==3){y->request=y->cursor+1;y->active=0;}
                else if(y->cursor==4&&rows==6)y->request=5;
                else y->board=0;
                y->previous=y->blocked=pad.keys;
            }
            return;
        }
        /* Every adapter, including touch, must retain a required job. */
        if(y->story)y->cursor=y->job;
        if(pressed&(Y_LEFT|Y_RIGHT)){
            y->board=y->hub?(y->board==2?3:2):1+(y->board+(pressed&Y_RIGHT?0:1))%3;
            return;
        }
        if(y->board!=1){
            if(pressed&(Y_B|Y_Y|Y_START)){
                y->board=y->hub?0:1;
                if(y->hub)hub_menu_reset(y,pad.keys);else y->previous=y->blocked=pad.keys;
                return;
            }
            if(y->board==2){
                if(pressed&(Y_UP|Y_DOWN))y->option=(y->option+(pressed&Y_DOWN?1:9))%10;
                if(pressed&Y_A){
                    if(y->option<4)y->settings^=1u<<y->option;
                    else{static const unsigned char cap[]={4,4,3,3,5,4};int row=y->option-4;yp_configure(y,row,(yp_value(y,row)+1)%cap[row]);}
                    if(y->settings&Y_NO_CAMERA)y->cutaway=0;
                }
            }
            return;
        }
        if(yard_can_continue(y) && (pressed&Y_FOCUS)){y->request=Y_REQUEST_CONTINUE;y->active=0;return;}
        if(!y->story && y->done && (pressed&Y_FOCUS)){
            reset(y,(y->job+1)%Y_JOBS);
            y->previous=y->blocked=pad.keys;
            return;
        }
        if(!y->story && (pressed&(Y_DOWN|Y_UP)))y->cursor=(y->cursor+(pressed&Y_DOWN?1:Y_JOBS-1))%Y_JOBS;
        if((pressed&Y_PULSE) && y->unlocked && !y->flying)y->tools=!y->tools;
        if(pressed&Y_B){y->request=0;y->active=0;}
        else if(pressed&(Y_A|Y_START|Y_Y|Y_X)){
            if((pressed&Y_X) || y->cursor!=y->job)reset(y,y->cursor);
            y->charging=0;y->charge=0;
            /* Releasing while paused drops the piece safely on resume. */
            if(!(pad.keys&Y_X))release_grip(y);
            y->previous=y->blocked=pad.keys;y->board=0;
        }
        return;
    }
    if(y->hub&&(pressed&Y_Y)){
        if(yard_hub_dispatch(y)){hub_menu_reset(y,pad.keys);y->board=4;y->cursor=0;y->talkTicks=0;}
        else hub_talk(y);
        y->pressed=0;return;
    }
    if(y->hub&&(pressed&Y_START)){hub_menu_reset(y,pad.keys);y->board=2;return;}
    if(yard_can_continue(y) && (pressed&Y_START)){y->request=Y_REQUEST_CONTINUE;y->active=0;return;}
    if(pressed&(Y_START|Y_Y)){
        y->board=1;y->cursor=y->job;y->pressed=0;
        return;
    }
    pad.keys&=~y->blocked;
    y->pressed|=pressed&~y->blocked;
    for(unsigned i=0;i<steps;i++){
        YardPad effective=pad;
        effective.keys|=y->pressed&(Y_A|Y_B|Y_X|Y_PULSE|Y_UP|Y_DOWN|Y_LEFT|Y_RIGHT);
        tick(y,effective,y->pressed,i+1==steps);y->pressed=0;
    }
}
