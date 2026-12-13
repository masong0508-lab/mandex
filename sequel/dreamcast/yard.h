#ifndef GH_DC_YARD_H
#define GH_DC_YARD_H
#include <stdint.h>
#include <math.h>
#include "../core/sling_pose.h"

/* Metres, seconds, positive Z down the street. Stable indices let the
   winch and the bridge refer to the same piece throughout a collapse. */
enum { Y_ROOM, Y_PIER, Y_DECK, Y_TRAM, Y_FREIGHT, Y_VAN, Y_CRATE, Y_BELL, Y_WEIGHT, Y_SLAB };
enum { YM_CONCRETE, YM_BRICK, YM_GLASS, YM_STEEL, YM_STONE };
enum { Y_BODY, Y_BEANS, Y_TOWEL, Y_SPLAT, Y_TURBO, Y_QUAKE, Y_BREAKER, Y_BURP, Y_VALVE, Y_POWERS };
enum { Y_NIGHT, Y_DAWN, Y_FOUNDRY, Y_DOCKS, Y_ARCADE, Y_RUSH, Y_JOBS };
enum { Y_CLICK, Y_HOP, Y_PULL, Y_CATCH, Y_THROW, Y_IMPACT, Y_BREAK, Y_RUMBLE,
       Y_LOW, Y_HIGH, Y_WIN, Y_RAIL, Y_JET, Y_BELCH, Y_GOO, Y_CUES };
enum { Y_HIDE_MODEL=1, Y_NO_CAMERA=2, Y_HIDE_HINTS=4, Y_NO_BUMP=8 };
enum { Y_FIXED, Y_FALL, Y_LOOSE, Y_HELD, Y_REST };
enum { Y_HOME_BUILDINGS=7, Y_HOME_BODIES=320, Y_REMOTE_BUILDINGS=16, Y_REMOTE_BODIES=384,
       Y_BUILDINGS=Y_HOME_BUILDINGS+Y_REMOTE_BUILDINGS, Y_BODIES=Y_HOME_BODIES+Y_REMOTE_BODIES,
       Y_TOWN_CACHE=4, Y_CHIPS=128, Y_DUST=24, Y_LAMPS=10 };
/* Same integer cell hash and independent generator as the web countryside.
   Generation must not consume the physics RNG. */
static inline int yard_cell(float value){return (int)floorf((value+48.f)*(1.f/96));}
static inline uint32_t yard_cell_seed(int x,int z){
    return (uint32_t)x*73856093u ^ (uint32_t)z*19349663u ^ 1807u;
}
static inline double yard_cell_rand(uint32_t *state){
    *state=*state*1664525u+1013904223u;
    return *state*(1.0/4294967296.0);
}
static inline int yard_town_tier(int x,int z,uint32_t *state){
    *state=yard_cell_seed(x,z);
    if((!x && !z) || x%3 || z%3)return -1;
    int a=x<0?-x:x,b=z<0?-z:z;
    return (a/3+2*(b/3)+(int)(yard_cell_rand(state)*3))%3;
}
/* Authored plans shared with web/salvage.js. Seed selects settlement
   tier, not the shape or purpose of every individual building. */
enum { YP_HOUSE, YP_RETAIL, YP_INDUSTRIAL, YP_OFFICE, YP_HOTEL };
enum { YP_COTTAGE, YP_FARM, YP_TERRACE, YP_SHOP, YP_MARKET, YP_WORKSHOP,
       YP_WAREHOUSE, YP_CLINIC, YP_CIVIC, YP_OFFICES, YP_TOWER, YP_LODGING,
       YP_APARTMENTS, YP_ARCADE, YP_COUNT };
typedef struct { int width,floors,depth,skin,kind; uint32_t wall,trim,roof; } YardPlan;
static inline YardPlan yard_plan(int id){
    static const YardPlan plans[YP_COUNT]={
        {2,2,7,2,YP_HOUSE,0xc29a7c,0xe8ddc6,0x795549},
        {3,2,9,2,YP_HOUSE,0xc6b28d,0xe6dfcd,0x7b5140},
        {3,3,8,2,YP_HOUSE,0xb77a61,0xe0c9ac,0x4d515c},
        {3,2,9,1,YP_RETAIL,0xc49e86,0xdbcbb1,0x635b58},
        {4,1,12,1,YP_RETAIL,0xb8b6ab,0x406e74,0x5b6366},
        {3,1,11,2,YP_INDUSTRIAL,0xa3907c,0x636c6d,0x656b70},
        {4,2,13,2,YP_INDUSTRIAL,0xaaa8a1,0x5e727d,0x62676a},
        {3,3,10,3,YP_OFFICE,0xd7d3c7,0x7d969c,0x656b70},
        {3,3,10,1,YP_OFFICE,0xc9b99f,0xe1d7c5,0x69646a},
        {3,5,11,3,YP_OFFICE,0xc1c8c7,0x657a8b,0x59616b},
        {3,8,11,3,YP_OFFICE,0xb3c3c9,0x526f86,0x5e6871},
        {3,6,11,1,YP_HOTEL,0xc9b399,0x937763,0x635b63},
        {3,4,10,2,YP_HOUSE,0xbe947d,0xe2d5c0,0x615b65},
        {3,3,9,3,YP_RETAIL,0xc8c2ae,0x739296,0x66686e}
    };
    return plans[(unsigned)id<YP_COUNT?id:0];
}
typedef struct { float x,z; int floors,skin,plan,front; } YardLot;
static inline int yard_lots(int x,int z,YardLot *lots){
    uint32_t state;
    int tier=yard_town_tier(x,z,&state);
    if(tier<0)return 0;
    static const int8_t layout[3][16][3]={
        {{-13,-18,YP_COTTAGE},{1,-18,YP_SHOP},{-13,18,YP_FARM},{1,18,YP_WORKSHOP}},
        {{-36,-34,YP_WAREHOUSE},{-12,-34,YP_TERRACE},{4,-34,YP_APARTMENTS},
         {-36,-14,YP_WORKSHOP},{-12,-14,YP_SHOP},{4,-14,YP_CLINIC},
         {-36,14,YP_MARKET},{-12,14,YP_CIVIC},{4,14,YP_OFFICES},
         {-36,34,YP_WAREHOUSE},{-12,34,YP_TERRACE},{4,34,YP_APARTMENTS}},
        {{-36,-34,YP_WAREHOUSE},{-12,-34,YP_APARTMENTS},{4,-34,YP_LODGING},{37,-34,YP_CLINIC},
         {-36,-14,YP_MARKET},{-12,-14,YP_OFFICES},{4,-14,YP_TOWER},{37,-14,YP_ARCADE},
         {-36,14,YP_WAREHOUSE},{-12,14,YP_TOWER},{4,14,YP_OFFICES},{37,14,YP_CIVIC},
         {-36,34,YP_WORKSHOP},{-12,34,YP_APARTMENTS},{4,34,YP_LODGING},{37,34,YP_SHOP}}
    };
    int n=tier==0?4:tier==1?12:16;
    for(int i=0;i<n;i++){
        const int8_t *p=layout[tier][i];YardPlan plan=yard_plan(p[2]);
        lots[i]=(YardLot){x*96.f+p[0],z*96.f+4+p[1],plan.floors,plan.skin,p[2],p[1]<0?1:-1};
    }
    return n;
}
enum { Y_A=1, Y_B=2, Y_X=4, Y_Y=8, Y_START=16, Y_UP=32, Y_DOWN=64,
       Y_LEFT=128, Y_RIGHT=256, Y_FOCUS=512, Y_PULSE=1024 };
typedef struct { int connected,x,y; unsigned keys; } YardPad;
typedef struct { float x,y,z; } Vec;
#include "yard_fragments.h"
typedef struct {
    Vec p,v,r; /* centre, velocity and half extents */
    float roll,tilt,spin,age,offset;
    uint32_t color;
    int kind,state,group,hits,thrown,material;
    float strain;
    int support; /* one-based supporting bay, zero for street */
    uint16_t broken; uint8_t memberDamage[16];
} Piece;
typedef struct {
    int first,end,width,standing,dirty,side,direction;
    float x,z,age,lean;
    int plan,front;float depth;
} Facade;
/* Stable member indices: slab, four load-bearing columns, two beams,
   two sills, two glazed/roller-door panels, lintels, end walls and roof.
   Recreate static geometry on demand; persist only fracture state. */
enum { Y_MEMBER_COUNT=16, Y_COLUMN_MASK=0x001e };
typedef struct { Vec p,r; unsigned color; int material; } YardMember;
static inline int yard_member(const Facade *g,const Piece *b,int index,int slot,YardMember *m){
    if((unsigned)slot>=Y_MEMBER_COUNT || (b->broken&(1u<<slot)))return 0;
    YardPlan plan=yard_plan(g->plan);
    int row=(index-g->first)/g->width,col=(index-g->first)%g->width;
    float half=g->depth?g->depth*.5f:3.5f,side=(slot&1)?-1.f:1.f;
    int office=plan.kind==YP_OFFICE,industrial=plan.kind==YP_INDUSTRIAL;
    float sill=office?.33f:industrial?.92f:.72f;
    float window=office?2.08f:plan.kind==YP_RETAIL&&!row?1.98f:1.35f;
    float width=office?2.53f:plan.kind==YP_RETAIL?2.38f:1.95f;
    Vec p={0},r={0};unsigned color=plan.wall;int material=YM_BRICK;
    if(!slot){p.y=1.36f;r=(Vec){1.495f,.14f,half};color=0xb7b3aa;material=YM_CONCRETE;}
    else if(slot<=4){
        p.x=(slot&1)?-1.27f:1.27f;p.z=(slot<3?-1.f:1.f)*(half-.24f);
        r=(Vec){.17f,1.325f,.18f};color=plan.trim;material=b->material==YM_STEEL?YM_STEEL:YM_CONCRETE;
    }else if(slot<=6){
        p.y=1.13f;p.z=side*(half-.24f);r=(Vec){1.495f,.125f,.175f};color=plan.trim;material=YM_STEEL;
    }else if(slot<=10){
        int entrance=!row && col==g->width/2 && side==g->front;
        if(entrance)return 0;
        p.z=side*(half-.05f);
        if(slot<=8){p.y=-1.38f+sill*.5f;r=(Vec){1.33f,sill*.5f,.09f};}
        else if(industrial && !row && side==g->front){
            p.y=.09f;r=(Vec){1.235f,1.17f,.06f};color=0x7c8588;material=YM_STEEL;
        }else{p.y=-1.38f+sill+window*.5f;r=(Vec){width*.5f,window*.5f,.03f};color=office?0x718e9c:0x8ba3ab;material=YM_GLASS;}
    }else if(slot<=12){
        p.y=1.12f;p.z=side*(half-.05f);r=(Vec){1.33f,.235f,.09f};
    }else if(slot<=14){
        if((slot==13 && col!=0)||(slot==14 && col!=g->width-1))return 0;
        p.x=slot==13?-1.46f:1.46f;r=(Vec){.09f,1.34f,half-.18f};
    }else{
        if(index+g->width<g->end)return 0;
        p.y=1.61f;r=(Vec){1.49f,.11f,half};color=plan.roof;material=YM_CONCRETE;
    }
    if(g->side){
        float u=p.x;p.x=p.z;p.z=u;
        float h=r.x;r.x=r.z;r.z=h;
    }
    m->p=(Vec){b->p.x+p.x,b->p.y+p.y,b->p.z+p.z};m->r=r;m->color=color;m->material=material;
    return 1;
}
typedef struct { Vec p,v; float life; uint32_t color; } Chip;
typedef struct {
    Piece body[Y_REMOTE_BODIES];
    Facade building[Y_REMOTE_BUILDINGS];
    int valid,x,z,count,facades;
    unsigned stamp;
} YardTownCache;
typedef struct {
    Piece body[Y_BODIES];
    Facade building[Y_BUILDINGS];
    Chip chips[Y_CHIPS];
    int count,bridge,tram,carsEnd,chip;
    Vec eye,aim;
    float yaw,pitch,vy,time,pull,cool,combo,flash,lean;
    int held,hook,target,chain,score,express,trainDown,towerDown,delivered,done;
    unsigned seed,previous,blocked,pressed;
    int board,cursor,active,job,bell,weight,rung;
    unsigned events;
    uint8_t pan[Y_CUES];
    /* Start with a zero-initialized yard. The options, kit and job clears
       survive rebuilding or re-entering the 3D jobs this session. */
    int unlocked,tools,power,flight,used,airAction,diving,flying;
    Vec velocity;
    float charge,airtime,fist,impact;
    int charging,lanes,cleared;
    SlingPose pose;
    unsigned progress;
    float cutaway,lamp[Y_LAMPS];
    Chip dust[Y_DUST];
    unsigned dustCount;
    int taxi,option;
    unsigned settings;
    int story;
    int homeCount,buildingCount,cellX,cellZ,townX,townZ;
    unsigned townClock;
    YardTownCache townCache[Y_TOWN_CACHE];
    YFragmentPool fragments;
} Yard;

static inline Vec yard_lamp(int i){
    static const float row[]={-19,-6,9,24,37};
    return (Vec){i<5?-7.9f:7.9f,0,row[i%5]};
}
void yard_enter(Yard *y,YardPad pad);
void yard_enter_story(Yard *y,int job,YardPad pad);
void yard_update(Yard *y,YardPad pad,unsigned steps);
void yard_draw(const Yard *y);
#endif
