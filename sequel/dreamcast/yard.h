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
typedef struct { float x,z; int floors,skin; } YardLot;
static inline int yard_lots(int x,int z,YardLot *lots){
    uint32_t state;
    int tier=yard_town_tier(x,z,&state);
    if(tier<0)return 0;
    static const int street[3][4]={{-13,1},{-35,-12,4},{-36,-12,2,37}};
    static const int row[4]={-34,-14,14,34};
    int n=0;
    for(int i=0;i<tier+2;i++)for(int j=0;j<(tier?4:2);j++){
        int floors=1+2*tier+(int)(yard_cell_rand(&state)*(tier+2));
        int skin=1+(int)(yard_cell_rand(&state)*3);
        lots[n++]=(YardLot){x*96.f+street[tier][i],z*96.f+4+(tier?row[j]:j?18:-18),floors,skin};
    }
    return n;
}
enum { Y_A=1, Y_B=2, Y_X=4, Y_Y=8, Y_START=16, Y_UP=32, Y_DOWN=64,
       Y_LEFT=128, Y_RIGHT=256, Y_FOCUS=512, Y_PULSE=1024 };
typedef struct { int connected,x,y; unsigned keys; } YardPad;
typedef struct { float x,y,z; } Vec;
typedef struct {
    Vec p,v,r; /* centre, velocity and half extents */
    float roll,tilt,spin,age,offset;
    uint32_t color;
    int kind,state,group,hits,thrown,material;
    float strain;
    int support; /* one-based supporting bay, zero for street */
} Piece;
typedef struct {
    int first,end,width,standing,dirty,side,direction;
    float x,z,age,lean;
} Facade;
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
