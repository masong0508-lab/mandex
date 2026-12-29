#ifndef GH_DC_YARD_H
#define GH_DC_YARD_H
#include <stdint.h>
#include <math.h>
#include "yard_numeric.h"
#include "../core/sling_pose.h"

/* Metres, seconds, positive Z down the street. Stable indices let the
   winch and the bridge refer to the same piece throughout a collapse. */
enum { Y_ROOM, Y_PIER, Y_DECK, Y_TRAM, Y_FREIGHT, Y_VAN, Y_CRATE, Y_BELL, Y_WEIGHT, Y_SLAB, Y_RAIL_SUPPORT, Y_RAIL_SPAN, Y_PARKED_TRAM };
enum { YM_CONCRETE, YM_BRICK, YM_GLASS, YM_STEEL, YM_STONE, YM_WOOD, YM_TILE };
enum { Y_BODY, Y_BEANS, Y_TOWEL, Y_SPLAT, Y_TURBO, Y_QUAKE, Y_BREAKER, Y_BURP, Y_VALVE, Y_POWERS };
enum { Y_NIGHT, Y_DAWN, Y_FOUNDRY, Y_DOCKS, Y_ARCADE, Y_RUSH, Y_JOBS };
enum { Y_CLICK, Y_HOP, Y_PULL, Y_CATCH, Y_THROW, Y_IMPACT, Y_BREAK, Y_RUMBLE,
       Y_LOW, Y_HIGH, Y_WIN, Y_RAIL, Y_JET, Y_BELCH, Y_GOO, Y_CUES };
enum { Y_HIDE_MODEL=1, Y_NO_CAMERA=2, Y_HIDE_HINTS=4, Y_NO_BUMP=8 };
enum { Y_FIXED, Y_FALL, Y_LOOSE, Y_HELD, Y_REST, Y_SPENT };
enum { Y_HOME_BUILDINGS=15, Y_HOME_BODIES=576, Y_REMOTE_BUILDINGS=16, Y_REMOTE_BODIES=224,
       Y_BUILDINGS=Y_HOME_BUILDINGS+Y_REMOTE_BUILDINGS, Y_BODIES=Y_HOME_BODIES+Y_REMOTE_BODIES,
       Y_TOWN_CACHE=64, Y_TOWN_BYTES=262144, Y_CHIPS=128, Y_DUST=24, Y_LAMPS=10 };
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
enum { Y_REQUEST_CONTINUE=6 }; /* Requests 1-5 are Hub dispatch actions. */
typedef struct { int connected,x,y; unsigned keys; } YardPad;
typedef struct { float x,y,z; } Vec;
typedef struct { Vec x,y,z; } YardBasis;
static inline Vec yard_basis_vector(const YardBasis *b,Vec p){
    return (Vec){b->x.x*p.x+b->y.x*p.y+b->z.x*p.z,
        b->x.y*p.x+b->y.y*p.y+b->z.y*p.z,b->x.z*p.x+b->y.z*p.y+b->z.z*p.z};
}
/* Keep authored member orientation separate from a moving bay/body pose.
   Multiplying the two bases preserves roof pitch through a falling turn. */
static inline YardBasis yard_pose_basis(float roll,float tilt,float restRoll,float restTilt){
    float sr=roll?sinf(roll):0,cr=roll?cosf(roll):1;
    float st=tilt?sinf(tilt):0,ct=tilt?cosf(tilt):1;
    YardBasis moving={{cr,sr*ct,sr*st},{-sr,cr*ct,cr*st},{0,-st,ct}};
    if(!restRoll&&!restTilt)return moving;
    sr=restRoll?sinf(restRoll):0;cr=restRoll?cosf(restRoll):1;
    st=restTilt?sinf(restTilt):0;ct=restTilt?cosf(restTilt):1;
    YardBasis rest={{cr,sr*ct,sr*st},{-sr,cr*ct,cr*st},{0,-st,ct}};
    return (YardBasis){yard_basis_vector(&moving,rest.x),yard_basis_vector(&moving,rest.y),
        yard_basis_vector(&moving,rest.z)};
}
static inline Vec yard_basis_bounds(const YardBasis *b,Vec r){
    return (Vec){fabsf(b->x.x)*r.x+fabsf(b->y.x)*r.y+fabsf(b->z.x)*r.z,
        fabsf(b->x.y)*r.x+fabsf(b->y.y)*r.y+fabsf(b->z.y)*r.z,
        fabsf(b->x.z)*r.x+fabsf(b->y.z)*r.y+fabsf(b->z.z)*r.z};
}
typedef struct Yard Yard;
#include "yard_people.h"
#include "yard_fragments.h"
typedef struct {
    Vec p,v,r; /* centre, velocity and half extents */
    float roll,tilt,spin,age,offset;
    uint32_t color;
    int kind,state,group,hits,thrown,material;
    float strain;
    int support; /* one-based supporting bay, zero for street */
    uint32_t broken; uint8_t memberDamage[24];
    uint16_t layersBroken[24],layersHurt[24]; /* finite secondary construction identities */
    int railSupport[3]; /* one-based support identities; zero means foundation */
} Piece;
typedef struct {
    int axis; /* signed world X (1) or Z (2) */
    float base,height,toe,origin,rate,angle,drive,clock;
} YardSwing;
typedef struct {
    int first,end,width,standing,dirty,side,direction;
    float x,z,age,lean;
    int plan,front;float depth;
    YardSwing swing;
} Facade;
/* Stable member indices: slab, four load-bearing columns, two beams,
   two sills, two glazed/roller-door panels, lintels, end walls and roof.
   Recreate static geometry on demand; persist only fracture state. */
enum { Y_MEMBER_COUNT=24, Y_COLUMN_MASK=0x001e };
enum { Y_ROOF_SUPPORT=0x8000 };
static inline unsigned yard_support_owner(unsigned id){
    if(!id)return UINT32_MAX;
    return id&Y_ROOF_SUPPORT?((id&~Y_ROOF_SUPPORT)-1)/8:(id-1)/Y_MEMBER_COUNT;
}
enum { YC_BOX, YC_PANEL_LEFT, YC_PANEL_RIGHT, YC_PANEL_LEFT_REV, YC_PANEL_RIGHT_REV };
enum { YC_NAIL, YC_SCREW, YC_BOLT };
typedef struct { Vec p,r; unsigned color; int material;
    uint8_t shape,layer,fastener; float roll,tilt,restRoll,restTilt;
} YardMember;
int yard_member(const Facade *g,const Piece *b,int index,int slot,YardMember *m);
/* Parts are authored once by stable bay/slot identity. Fixed geometry is
   procedural; only changed transforms and damage occupy persistent state. */
#ifndef Y_FURNITURE_LIMIT
#ifdef GH_HANDHELD_DS
/* ARM9 timing tier; finite authored parts retain their deferred or resting
   state outside this detailed-motion pool. Held interactions retain priority. */
#define Y_FURNITURE_LIMIT 48
#else
#define Y_FURNITURE_LIMIT 768
#endif
#endif
#ifndef Y_MOTION_LIMIT
#ifdef GH_HANDHELD_DS
#define Y_MOTION_LIMIT (Y_FURNITURE_LIMIT+YF_CAP)
#else
#define Y_MOTION_LIMIT 768
#endif
#endif
enum { Y_FURNITURE_SLOTS=40, Y_FURNITURE_ACTIVE=Y_FURNITURE_LIMIT,
       Y_MOTION_ACTIVE=Y_MOTION_LIMIT, Y_FURNITURE_RADIUS=2, Y_FURNITURE_BINS=128 };
#ifdef GH_HANDHELD_DS
enum { Y_FURNITURE_ADMIT=12, Y_FURNITURE_DEPEND=8 };
#else
enum { Y_FURNITURE_ADMIT=64, Y_FURNITURE_DEPEND=32 };
#endif
typedef struct {
    Vec p,r,anchor; float roll,tilt; uint32_t color;
    int material,owner,slot,state,fixture;
} YardFurnishing;
typedef struct {
    int32_t x,z; int16_t y;
    int8_t roll,tilt;
    uint16_t support; /* floor identity, active slot+1, or deferred X/Z velocity */
    uint8_t state,damage;
} YardFurnitureState;
typedef struct {
    Vec p,v; float roll,tilt,wr,wt;
    uint16_t owner; uint8_t slot,quiet;
    uint16_t recent;uint8_t priority;
} YardFurnitureMotion;
typedef struct {
    int x,z; unsigned offset,length;
} YardTownRecord;
typedef struct { Vec p,v; float life; uint32_t color; } Chip;
struct Yard {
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
    /* Hub state shares this world allocation. Campaign kit entitlement is
       independent of the optional practice completion stamps. */
    int hub,request,campaignKit,hubLevels,hubMissions,hubSave;
    int talk,talkKind,talkTicks;
    int homeCount,buildingCount,cellX,cellZ,townX,townZ;
    unsigned townClock;
    YardCrowd people;
    float stamina,guardWarning;
    YardFurnitureState furnishings[Y_BODIES][Y_FURNITURE_SLOTS];
    YardFurnitureMotion furnitureMotion[Y_FURNITURE_ACTIVE];
    int furnitureActive,furnitureCursor;
    int furniturePriorityIndex,furniturePriorityValid;
    unsigned furniturePriorityScore;
    float furniturePriorityTime;
    uint16_t furnitureChanged[Y_BODIES*Y_FURNITURE_SLOTS];
    unsigned furnitureChangedCount;
    uint16_t furnitureRest[Y_BODIES*Y_FURNITURE_SLOTS];
    uint16_t furnitureRestHead[Y_FURNITURE_BINS];
    unsigned furnitureRestCount,furnitureRestRevision; /* sorted changed-rank links, rank+1 */
    uint8_t furnitureDirty[Y_BODIES];
    /* Changed-rank lookup avoids quadratic insertion during a collapse.
       Support links contain only sleepers on that bay. Deferred parts use
       their state support field and reverse-link entry for compact velocity. */
    uint16_t furnitureRank[Y_BODIES*Y_FURNITURE_SLOTS];
    uint16_t furnitureSupportNext[Y_BODIES*Y_FURNITURE_SLOTS];
    uint16_t furnitureSupportHead[Y_BODIES];
    uint32_t furnitureSupportDirty[(Y_BODIES+31)/32];
    uint64_t furniturePending[Y_BODIES],furniturePendingStored[Y_BODIES];
    uint16_t furniturePendingBorn[Y_BODIES];
    unsigned furniturePendingCount,furnitureTick;
    unsigned furnitureAdmissions,furnitureAttempts,furnitureDependencyWork,furnitureWakeWork;
    int furnitureTickOpen,furnitureDependencyCursor;
    int targetPart,targetMember,heldPart,hookPart;
    int hookMember,hookLayer; /* fixed construction identity, independent of the sight */
    int targetLayer,targetFragment,heldFragment,hookFragment;
    uint32_t targetFragmentSerial,heldFragmentSerial,hookFragmentSerial;
    float targetDistance;
    int interior,floor;
    int railFirst,railEnd;
    YardTownRecord townRecord[Y_TOWN_CACHE];
    unsigned townRecords,townBytes;
    unsigned char townJournal[Y_TOWN_BYTES];
    int persistenceFull;
    Vec streamAnchor;
    YFragmentPool fragments;
    /* Transient acceptance for this required job; never part of a save. */
    int campaignEarned;
    /* Appended native profile status; all earlier observer offsets stay stable. */
    int profileSave;
};

/* Keep the longer ground pickup while looking down. Aiming above
   the horizon favours launching past rubble beyond punching range. */
static inline float yard_grip_reach(const Yard *y){return y->pitch>0?3.4f:4.f;}

static inline float yard_impact_duration(const Yard *y){return y->job==Y_ARCADE?4.2f:3.1f;}
static inline int yard_impact_active(const Yard *y){
    return y->cutaway>.25f&&y->cutaway<yard_impact_duration(y)-.15f;
}

/* Frame both roofs and the landing strip from outside the arc of a
   falling tower. This changes the view only. Input cancels the cut. */
static inline Vec yard_impact_view(const Yard *y,float blend,float *yaw,float *pitch){
    float live=1-blend;
    *yaw=y->yaw*live;*pitch=y->pitch*live;
    if(y->job==Y_ARCADE&&blend>0){
        float follow=(3.1f-y->cutaway)*.5f;
        follow=follow<0?0:follow>1?1:follow;
        *yaw+=.235f*blend;*pitch-=(.436f+.23f*follow*follow*(3-2*follow))*blend;
        return (Vec){y->eye.x*live-10*blend,y->eye.y*live+39*blend,y->eye.z*live-26*blend};
    }
    *pitch+=.24f*blend;
    return (Vec){y->eye.x*(1-.55f*blend),y->eye.y+4.3f*blend,y->eye.z-16*blend};
}

static inline int yard_can_continue(const Yard *y){
    return y->story==2?y->campaignEarned:y->story==1&&y->done;
}

static inline Vec yard_lamp(int i){
    static const float row[]={-19,-6,9,24,37};
    return (Vec){i<5?-7.9f:7.9f,0,row[i%5]};
}
float yard_walk_height(const Yard *y,Vec foot);
float yard_walk_at(const Yard *y,Vec foot,int *building);
/* Bracket a read-only geometry query pass; end before world mutation. */
void yard_walk_begin(const Yard *y);
void yard_walk_end(const Yard *y);
int yard_walk_blocked(const Yard *y,Vec from,Vec next,float radius,int include_props);
int yard_lot_at(const Yard *y,Vec foot);
int yard_room_at(const Yard *y,Vec foot);
Vec yard_door(const Yard *y,int building,float offset);
Vec yard_visit_target(const Yard *y,int building,int stop);
int yard_stair(const Yard *y,int building,int floor,int step,YardMember *out);
int yard_furnishings(const Yard *y,int bay,YardFurnishing out[Y_FURNITURE_SLOTS]);
/* Fixed render parts in authored order; each result retains its original slot. */
int yard_furnishings_fixed(const Yard *y,int bay,YardFurnishing out[Y_FURNITURE_SLOTS]);
int yard_furniture_at(const Yard *y,int bay,int slot,YardFurnishing *out);
const char *yard_room_name(const Yard *y,int bay);
const char *yard_furniture_name(int fixture);
int yard_furniture_remaining(const Yard *y,int bay);
int yard_furniture_damage(Yard *y,int bay,int slot,float amount,Vec velocity);
void yard_furniture_release(Yard *y,int bay,Vec velocity);
void yard_furniture_begin_tick(Yard *y);
void yard_furniture_step(Yard *y,float dt);
void yard_furniture_support_changed(Yard *y,int bay);
void yard_furniture_impact(Yard *y,Vec p,Vec radius,Vec *velocity,float mass,int skipBay,int skipSlot);
Vec yard_furniture_bounds(const YardFurnishing *f);
int yard_furniture_blocks_walk(const Yard *y,int bay,Vec from,Vec next,float radius);
int yard_furniture_rest_blocked(const Yard *y,Vec from,Vec next,float radius);
void yard_furniture_hold(Yard *y,int bay,int slot);
void yard_furniture_throw(Yard *y,int bay,int slot,Vec velocity);
void yard_furniture_park(Yard *y,int first);
void yard_furniture_reindex(Yard *y);
void yard_furniture_reserve(Yard *y,int extra);
float yard_furniture_trace(const Yard *y,Vec eye,Vec aim,float best,int *bay,int *slot);
/* Conservative authored-building candidates for fixed structural/furniture
   rays. Detached pieces must still be queried by their current identities. */
uint32_t yard_fixed_ray_mask(const Yard *y,Vec eye,Vec aim,float range);
typedef struct {uint32_t mask;uint16_t first[Y_BUILDINGS],end[Y_BUILDINGS];} YardRayQuery;
void yard_fixed_ray_query(const Yard *y,Vec eye,Vec aim,float range,YardRayQuery *query);
float yard_floor_below(const Yard *y,Vec p,Vec radius,float bottom,int *support);
uint32_t yard_impact_lots(const Yard *y,Vec p,Vec radius);
int yard_support_alive(const Yard *y,unsigned support);
void yard_enter(Yard *y,YardPad pad);
void yard_enter_story(Yard *y,int job,YardPad pad);
void yard_enter_hub(Yard *y,YardPad pad);
int yard_hub_dispatch(const Yard *y);
int yard_hub_rows(const Yard *y);
void yard_hub_next(const Yard *y,char text[40]);
/* Fixed 3x5 DISPATCH lettering for the in-world sign. A contiguous row
   becomes one thin stroke, keeping both renderers within their face cap. */
static inline unsigned yard_dispatch_row(int letter,int row){
    static const uint8_t glyph[8][5]={{6,5,5,5,6},{7,2,2,2,7},{7,4,7,1,7},{6,5,6,4,4},
        {2,5,7,5,5},{7,2,2,2,2},{3,4,4,4,3},{5,5,7,5,5}};
    return glyph[letter][row];
}
const char *yard_hub_name(const Yard *y);
const char *yard_hub_line(const Yard *y);
void yard_update(Yard *y,YardPad pad,unsigned steps);
void yard_draw(const Yard *y);
#endif
