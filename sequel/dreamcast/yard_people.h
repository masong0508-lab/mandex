#ifndef GH_YARD_PEOPLE_H
#define GH_YARD_PEOPLE_H
/* Shared first-person population. Include after Vec and the Yard forward
   declaration. Positions are metres and p.y is the actor's foot height.
   Detailed contacts and articulated bodies belong only to the selected
   cohort; all other residents retain a compact identity and patrol. */
#ifndef Y_PEOPLE_ACTIVE
#define Y_PEOPLE_ACTIVE 48
#endif
enum { Y_PEOPLE_MAX=4608, Y_PEOPLE_EVENTS=12, Y_PEOPLE_JOINTS=13,
       Y_PEOPLE_ZONES=2, Y_PEOPLE_RIGS=Y_PEOPLE_ACTIVE };
enum { YP_EVENT_IMPACT, YP_EVENT_FURNISHING, YP_EVENT_STRUCTURE };
enum { YP_WALK, YP_BRACE, YP_FLEE, YP_DODGE, YP_ALERT, YP_GUARD, YP_DOWN };
enum { YP_STANDING, YP_FALLEN };
enum { YP_HIP, YP_CHEST, YP_HEAD, YP_SHOULDER_A, YP_ELBOW_A, YP_HAND_A,
       YP_SHOULDER_B, YP_ELBOW_B, YP_HAND_B, YP_KNEE_A, YP_FOOT_A,
       YP_KNEE_B, YP_FOOT_B };
typedef struct {
    uint8_t pedestrians,enemies,detail,ragdolls,multiplier,capacity,initialized;
} YPeopleSettings;
typedef struct {
    Vec p,v,a,b;
    float yaw,phase,speed,timer,cool,impactCooldown,alarm,brace,evading;
    float memory,investigate,provoked,senseAt,reactionAt,fall,clear,stalled,best;
    float dangerX,dangerZ,lookX,lookZ,lastSeenX,lastSeenZ,eventX,eventZ;
    float evadeX,evadeZ,trackX,trackZ;
    uint32_t heard;
    uint16_t id;
    int16_t building,visit,home,rig;
    int8_t dir,stop;
    uint8_t enemy,state,reaction,outfit,skin,visible;
} YPerson;
/* Ten decisecond counters and local Q6 remembered points are sufficient
   for a demoted identity. Detailed actors retain full floating precision.
   The coarse clock uses elapsed time rather than counting rendered frames. */
typedef struct {
    Vec p;
    float phase,updated;
    uint32_t heard;
    int16_t danger[2],look[2],lastSeen[2],event[2];
    uint8_t timer[10];
    int8_t building,visit,home,dir,stop,evade[2];
    uint8_t slot,enemy,state,reaction;
} YPResident;
typedef struct { Vec p,previous; } YPJoint;
typedef struct {
    YPJoint joint[Y_PEOPLE_JOINTS];
    float clock;
    int16_t owner;
    uint8_t used;
} YPRig;
typedef struct {
    Vec p;
    float strength,radius,danger,last,until,dangerUntil;
    uint32_t id;
    uint8_t kind;
} YPEvent;
/* A cache entry preserves every resident in its town, not just the people
   that happened to be visible. Fear and perception are cleared on re-entry,
   matching the browser; downed residents recover against elapsed time. */
typedef struct {
    int16_t p[3];
    uint16_t phase;
    int8_t dir,stop,visit,building;
    uint8_t down,enemy,state,unused;
} YPIdentity;
typedef struct {
    YPIdentity identity[Y_PEOPLE_MAX];
    int x,z,total,civilians,enemies,valid;
    unsigned stamp;
    float savedAt;
} YPZone;
typedef struct {
    YPeopleSettings prefs;
    YPResident resident[Y_PEOPLE_MAX];
    YPerson active[Y_PEOPLE_ACTIVE];
    YPRig rig[Y_PEOPLE_RIGS];
    YPEvent event[Y_PEOPLE_EVENTS];
    YPZone zone[Y_PEOPLE_ZONES];
    int count,total,civilians,enemies,eventCount,rigCount,x,z,initialized;
    unsigned tick,eventId,cacheClock;
    float elapsed,selectX,selectZ;
} YardCrowd;
/* The renderer connects these links and shades torso/head separately.
   This is also the exact constraint tree used by the dynamic solver. */
static const uint8_t yp_parent[Y_PEOPLE_JOINTS]={
    0,YP_HIP,YP_CHEST,YP_CHEST,YP_SHOULDER_A,YP_ELBOW_A,
    YP_CHEST,YP_SHOULDER_B,YP_ELBOW_B,YP_HIP,YP_KNEE_A,
    YP_HIP,YP_KNEE_B
};
void yp_defaults(Yard *y);
void yp_configure(Yard *y,int row,int value);
int yp_value(const Yard *y,int row);
int yp_rig_budget(const Yard *y);
void yp_begin(Yard *y);
void yp_sync_zone(Yard *y);
void yp_react(Yard *y,Vec origin,int kind,float strength);
int yp_hit(Yard *y,Vec origin,float radius,float force,Vec direction);
void yp_step(Yard *y,float dt);
void yp_joints(const Yard *y,const YPerson *person,Vec out[Y_PEOPLE_JOINTS]);
#endif
