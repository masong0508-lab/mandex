/* Renderer-independent counterpart of web/salvage.js::yardPopulation.
   No allocation, random-number consumption, or frame-rate-specific AI. */
#include "yard.h"
#include <float.h>
#include <math.h>
#include <string.h>

_Static_assert(Y_PEOPLE_ACTIVE>0&&Y_PEOPLE_ACTIVE<=192,"bounded active population");
_Static_assert(sizeof(YPResident)<=64,"compact resident budget");
_Static_assert(sizeof(YPIdentity)==16,"town identity budget");
static float clampf(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static float fade(float x,float dt){return x>dt?x-dt:0;}
static float length2(float x,float z){return sqrtf(x*x+z*z);}
static int valid_building(const Yard *y,int i){return i>=0&&i<y->buildingCount;}
static const Vec rest[Y_PEOPLE_JOINTS]={
    {0,.94f,0},{0,1.27f,0},{0,1.64f,0},{-.23f,1.31f,0},{-.32f,1.06f,0},{-.36f,.84f,0},
    {.23f,1.31f,0},{.32f,1.06f,0},{.36f,.84f,0},{-.14f,.52f,0},{-.14f,.1f,0},
    {.14f,.52f,0},{.14f,.1f,0}
};
static const float link_length[Y_PEOPLE_JOINTS]={
    0,.33f,.37f,.23345235f,.26570661f,.22360680f,
    .23345235f,.26570661f,.22360680f,.44271887f,.42f,.44271887f,.42f
};
enum { PT_DOWN,PT_COOL,PT_IMPACT,PT_ALARM,PT_BRACE,PT_EVADE,PT_MEMORY,
       PT_INVESTIGATE,PT_PROVOKED,PT_STARTLE };
static uint8_t pack_time(float t){return (uint8_t)clampf(ceilf(t*10-.0001f),0,255);}
/* Store expiry on a shared decisecond grid. Repeated coarse updates at
   180 Hz focus time must not round a short remaining timer up forever. */
static uint8_t pack_expiry(float now,float duration){
    if(duration<=0)return 0;
    return (uint8_t)clampf(ceilf((now+duration)*10-.0001f)-floorf(now*10+.0001f),0,255);
}
static float remaining(const YPResident *r,int timer,float now){
    return r->timer[timer]?fmaxf(0,(floorf(r->updated*10+.0001f)+r->timer[timer])*.1f-now):0;
}
static int16_t pack_pos(float p,float origin){
#if defined(GH_HANDHELD_DS) && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    /* The Q6 product is an exact power-of-two scale. Round its binary32
       significand directly, avoiding eight roundf/compare/conversion chains
       per resident on ARM9. The subtraction still rounds as before. */
    float delta=p-origin;uint32_t bits;memcpy(&bits,&delta,sizeof bits);
    unsigned exponent=(bits>>23)&255u;
    if(exponent<120u)return 0; /* Magnitude below one half of a Q6 unit. */
    if(exponent>=136u){
        /* Keep the original nonfinite path, including its NaN behavior. */
        if(exponent==255u)return (int16_t)clampf(roundf(delta*64),-32768,32767);
        return bits>>31?INT16_MIN:INT16_MAX;
    }
    unsigned shift=144u-exponent; /* 9..24: discard Q6 fractional bits. */
    uint32_t magnitude=(((bits&UINT32_C(0x7fffff))|UINT32_C(0x800000))+
        (UINT32_C(1)<<(shift-1)))>>shift;
    if(bits>>31)return (int16_t)-(int32_t)magnitude;
    return magnitude>INT16_MAX?INT16_MAX:(int16_t)magnitude;
#else
    return (int16_t)clampf(roundf((p-origin)*64),-32768,32767);
#endif
}
static float origin_x(const YardCrowd *c){return c->x*96.f;}
static float origin_z(const YardCrowd *c){return c->z*96.f+4;}
static void clear_rig(YardCrowd *c,YPerson *a){
    if(a->rig>=0&&a->rig<Y_PEOPLE_RIGS&&c->rig[a->rig].used){
        c->rig[a->rig].used=0;if(c->rigCount)c->rigCount--;
    }
    a->rig=-1;
}
void yp_defaults(Yard *y){
    YPeopleSettings *p=&y->people.prefs;
    if(p->initialized)return;
    *p=(YPeopleSettings){.pedestrians=1,.enemies=1,.detail=1,.ragdolls=1,.capacity=1,.initialized=1};
}
int yp_value(const Yard *y,int row){
    const YPeopleSettings *p=&y->people.prefs;
    return row==0?p->pedestrians:row==1?p->enemies:row==2?p->detail:
        row==3?p->ragdolls:row==4?p->multiplier:row==5?p->capacity:0;
}
int yp_rig_budget(const Yard *y){
    static const int scale[]={1,2,4,6};
    int level=y->people.prefs.capacity;
    if(level>3)level=3;
    return y->people.prefs.ragdolls?Y_PEOPLE_RIGS*scale[level]/6:0;
}
static void pose(const YPerson *a,Vec out[Y_PEOPLE_JOINTS]){
    float c=cosf(a->yaw),s=sinf(a->yaw),stride=sinf(a->phase);
    int shield=a->reaction==YP_BRACE||a->reaction==YP_DODGE||a->reaction==YP_FLEE;
    for(int i=0;i<Y_PEOPLE_JOINTS;i++){
        Vec p=rest[i];
        if(i>=9)p.z+=(i<=10?stride:-stride)*((i==10||i==12)?.22f:.1f);
        if(i>=3&&i<=8)p.z+=(i<=5?-stride:stride)*((i==5||i==8)?.15f:.07f);
        if(shield){
            if(i==YP_HEAD){p.y-=.1f;p.z+=.08f;}
            if(i==YP_ELBOW_A||i==YP_ELBOW_B){p.x=(i==YP_ELBOW_A?-1:1)*.38f;p.y=1.49f;p.z=.05f;}
            if(i==YP_HAND_A||i==YP_HAND_B){p.x=(i==YP_HAND_A?-1:1)*.2f;p.y=1.61f;p.z=.14f;}
        }else if(a->reaction==YP_GUARD||a->reaction==YP_ALERT){
            if(i==YP_HEAD)p.z+=.045f;
            if(i==YP_ELBOW_A||i==YP_ELBOW_B){p.x=(i==YP_ELBOW_A?-1:1)*.28f;p.y=1.13f;p.z=.17f;}
            if(i==YP_HAND_A||i==YP_HAND_B){p.x=(i==YP_HAND_A?-1:1)*.2f;p.y=1.31f;p.z=.29f;}
        }
        out[i]=(Vec){a->p.x+p.x*c+p.z*s,a->p.y+p.y,a->p.z-p.x*s+p.z*c};
    }
}
void yp_joints(const Yard *y,const YPerson *a,Vec out[Y_PEOPLE_JOINTS]){
    if(a->rig>=0&&a->rig<Y_PEOPLE_RIGS&&y->people.rig[a->rig].used){
        for(int i=0;i<Y_PEOPLE_JOINTS;i++)out[i]=y->people.rig[a->rig].joint[i].p;
        return;
    }
    pose(a,out);
    if(a->state==YP_FALLEN)for(int i=0;i<Y_PEOPLE_JOINTS;i++){
        float dy=out[i].y-a->p.y,dx=out[i].x-a->p.x;
        out[i].x=a->p.x+dy*.8f;out[i].y=a->p.y+.13f+dx*.25f;
    }
}
static void route(const Yard *y,YPerson *a){
    if(!valid_building(y,a->home)){a->a=a->b=a->p;return;}
    const Facade *g=y->building+a->home;
    uint32_t hash=(uint32_t)(a->id+1)*2654435761u;
    int mult=y->people.prefs.multiplier!=0;
    Vec d=yard_door(y,a->home,1.55f+(mult?(hash%9)*.24f:0));
    float span=mult&&(y->people.x||y->people.z)?fmaxf(2.1f,g->width*1.5f-.3f):2.1f;
    a->a=a->b=d;
    if(g->side){a->a.z-=span;a->b.z+=span;}
    else{a->a.x-=span;a->b.x+=span;}
    a->speed=a->enemy?2.1f:1+(a->id%5)*.12f;
}
static void store_person(YardCrowd *c,const YPerson *a){
    YPResident *r=c->resident+a->id;
    r->p=a->p;r->phase=a->phase;r->updated=c->elapsed;r->heard=a->heard;
    r->building=(int8_t)a->building;r->visit=(int8_t)a->visit;r->home=(int8_t)a->home;
    r->dir=a->dir;r->stop=a->stop;r->state=a->state;r->enemy=a->enemy;r->reaction=a->reaction;
    float ox=origin_x(c),oz=origin_z(c);
    r->danger[0]=pack_pos(a->dangerX,ox);r->danger[1]=pack_pos(a->dangerZ,oz);
    r->look[0]=pack_pos(a->lookX,ox);r->look[1]=pack_pos(a->lookZ,oz);
    r->lastSeen[0]=pack_pos(a->lastSeenX,ox);r->lastSeen[1]=pack_pos(a->lastSeenZ,oz);
    r->event[0]=pack_pos(a->eventX,ox);r->event[1]=pack_pos(a->eventZ,oz);
    r->evade[0]=(int8_t)(clampf(a->evadeX,-1,1)*127);
    r->evade[1]=(int8_t)(clampf(a->evadeZ,-1,1)*127);
    float timer[]={a->timer,a->cool,a->impactCooldown,a->alarm,a->brace,a->evading,a->memory,
        a->investigate,a->provoked,.85f-(c->elapsed-a->reactionAt)};
    for(int i=0;i<10;i++)r->timer[i]=pack_expiry(c->elapsed,timer[i]);
}
static void load_person(const Yard *y,int id,YPerson *a,float at){
    const YardCrowd *c=&y->people;const YPResident *r=c->resident+id;
    *a=(YPerson){.id=(uint16_t)id,.p=r->p,.phase=r->phase,.heard=r->heard,
        .building=r->building,.visit=r->visit,.home=r->home,.dir=r->dir,.stop=r->stop,
        .enemy=r->enemy,.state=r->state,.reaction=r->reaction,.rig=-1,
        .outfit=(uint8_t)(id%5),.skin=(uint8_t)(id%4),.best=FLT_MAX,
        .senseAt=c->elapsed+(id%6)*(1.f/60)};
    float t[10];
    for(int i=0;i<10;i++)t[i]=remaining(r,i,at);
    a->timer=t[PT_DOWN];a->cool=t[PT_COOL];a->impactCooldown=t[PT_IMPACT];a->alarm=t[PT_ALARM];
    a->brace=t[PT_BRACE];a->evading=t[PT_EVADE];a->memory=t[PT_MEMORY];
    a->investigate=t[PT_INVESTIGATE];a->provoked=t[PT_PROVOKED];
    a->reactionAt=at-.85f+t[PT_STARTLE];
    float ox=origin_x(c),oz=origin_z(c);
    a->dangerX=ox+r->danger[0]*(1.f/64);a->dangerZ=oz+r->danger[1]*(1.f/64);
    a->lookX=ox+r->look[0]*(1.f/64);a->lookZ=oz+r->look[1]*(1.f/64);
    a->lastSeenX=ox+r->lastSeen[0]*(1.f/64);a->lastSeenZ=oz+r->lastSeen[1]*(1.f/64);
    a->eventX=ox+r->event[0]*(1.f/64);a->eventZ=oz+r->event[1]*(1.f/64);
    a->evadeX=r->evade[0]*(1.f/127);a->evadeZ=r->evade[1]*(1.f/127);
    if(a->state==YP_FALLEN&&!a->timer){a->state=YP_STANDING;a->reaction=YP_WALK;}
    route(y,a);
}
static float distance_rank(const Yard *y,int id){
    Vec p=y->people.resident[id].p;
    float dx=p.x-y->eye.x,dz=p.z-y->eye.z;
    return dx*dx+dz*dz;
}
static int worse(float a,int ai,float b,int bi){return a>b||(a==b&&ai>bi);}
static void select_people(Yard *y){
    YardCrowd *c=&y->people;
    uint16_t id[Y_PEOPLE_ACTIVE];float rank[Y_PEOPLE_ACTIVE];int n=0;
    for(int i=0;i<c->count;i++)store_person(c,c->active+i);
    /* A bounded maximum heap selects the nearest cohort in O(N log K).
       Selection never sorts the whole city or changes resident identity. */
    for(int i=0;i<c->total;i++){
        float d=distance_rank(y,i);
        if(n==Y_PEOPLE_ACTIVE&&!worse(rank[0],id[0],d,i))continue;
        int k;
        if(n<Y_PEOPLE_ACTIVE){
            k=n++;id[k]=(uint16_t)i;rank[k]=d;
            while(k){int p=(k-1)/2;if(!worse(rank[k],id[k],rank[p],id[p]))break;
                uint16_t ti=id[k];float tr=rank[k];id[k]=id[p];rank[k]=rank[p];id[p]=ti;rank[p]=tr;k=p;}
        }else{
            id[0]=(uint16_t)i;rank[0]=d;k=0;
            while(k*2+1<n){int child=k*2+1;
                if(child+1<n&&worse(rank[child+1],id[child+1],rank[child],id[child]))child++;
                if(!worse(rank[child],id[child],rank[k],id[k]))break;
                uint16_t ti=id[k];float tr=rank[k];id[k]=id[child];rank[k]=rank[child];id[child]=ti;rank[child]=tr;k=child;}
        }
    }
    for(int i=1;i<n;i++){
        uint16_t next=id[i];int k=i;
        while(k&&id[k-1]>next){id[k]=id[k-1];k--;}
        id[k]=next;
    }
    int keep=0;
    for(int i=0;i<c->count;i++){
        YPerson *a=c->active+i;int found=0;
        for(int j=0;j<n;j++)if(id[j]==a->id){found=1;break;}
        c->resident[a->id].slot=0;
        if(found){if(keep!=i)c->active[keep]=*a;c->resident[a->id].slot=(uint8_t)(keep+1);keep++;}
        else clear_rig(c,a);
    }
    for(int j=0;j<n;j++)if(!c->resident[id[j]].slot){
        load_person(y,id[j],c->active+keep,c->elapsed);c->resident[id[j]].slot=(uint8_t)(++keep);
    }
    c->count=keep;c->selectX=y->eye.x;c->selectZ=y->eye.z;
}
static int home_list(const Yard *y,int out[Y_BUILDINGS]){
    int n=0,remote=y->townX!=0||y->townZ!=0;
    for(int i=0;i<y->buildingCount;i++){
        if(remote?(i<Y_HOME_BUILDINGS):(i>=Y_HOME_BUILDINGS||!y->building[i].side))continue;
        out[n++]=i;
    }
    return n;
}
static void spawn_zone(Yard *y){
    YardCrowd *c=&y->people;int homes[Y_BUILDINGS],lots=home_list(y,homes);
    /* The DS light preset leaves room for full-cadence reactions and
       movement. Normal/High densities and the selectable population
       multiplier remain the same authored populations on every port. */
#ifdef GH_HANDHELD_DS
    static const int civilians[]={0,4,16,28};
#else
    static const int civilians[]={0,8,16,28};
#endif
    static const int guards[]={0,2,5,8},scale[]={1,4,16,64,128};
    uint32_t seed;int tier=yard_town_tier(c->x,c->z,&seed);
    int cap=tier==2?128:tier==1?16:4,mult=scale[c->prefs.multiplier];if(mult>cap)mult=cap;
    c->civilians=lots?civilians[c->prefs.pedestrians]*mult:0;
    c->enemies=lots?guards[c->prefs.enemies]*mult:0;c->total=c->civilians+c->enemies;
    if(c->total>Y_PEOPLE_MAX)c->total=Y_PEOPLE_MAX;
    c->count=c->eventCount=c->rigCount=0;
    memset(c->rig,0,sizeof c->rig);
    for(int i=0;i<c->total;i++){
        uint32_t hash=(uint32_t)(i+1)*2654435761u;
        int enemy=i>=c->civilians,visit=(i<lots&&(i&1))||((c->x||c->z)&&enemy&&i%12==0&&i<c->civilians+24);
        YPerson a={.id=(uint16_t)i,.enemy=(uint8_t)enemy,.home=(int16_t)homes[i%lots],
            .building=-1,.visit=visit?(int16_t)homes[i%lots]:-1,.stop=(int8_t)!!visit,
            .dir=visit||(i&1)?1:-1,.phase=i*.73f,.rig=-1,.reactionAt=-1,.best=FLT_MAX};
        route(y,&a);
        float t=mult>1?(hash>>8)*(1.f/16777216):(i*7%11)*(1.f/11);
        a.p=(Vec){a.a.x+(a.b.x-a.a.x)*t,0,a.a.z+(a.b.z-a.a.z)*t};
        a.p.y=yard_walk_height(y,a.p);
        c->resident[i]=(YPResident){0};store_person(c,&a);
    }
    c->selectX=c->selectZ=FLT_MAX;
}
void yp_begin(Yard *y){
    yp_defaults(y);YPeopleSettings prefs=y->people.prefs;
    memset(&y->people,0,sizeof y->people);YardCrowd *c=&y->people;
    c->prefs=prefs;c->x=y->townX;c->z=y->townZ;c->initialized=1;
    spawn_zone(y);select_people(y);
}
static void cache_zone(YardCrowd *c,int nextX,int nextZ){
    int slot=-1;
    for(int i=0;i<Y_PEOPLE_ZONES;i++){
        if(!c->zone[i].valid){slot=i;break;}
        if(c->zone[i].x==nextX&&c->zone[i].z==nextZ)continue;
        if(slot<0||c->zone[i].stamp<c->zone[slot].stamp)slot=i;
    }
    if(slot<0)slot=0;
    YPZone *zone=c->zone+slot;
    zone->x=c->x;zone->z=c->z;zone->total=c->total;zone->civilians=c->civilians;zone->enemies=c->enemies;
    zone->valid=1;zone->stamp=++c->cacheClock;zone->savedAt=c->elapsed;
    float ox=origin_x(c),oz=origin_z(c);
    for(int i=0;i<c->count;i++){store_person(c,c->active+i);clear_rig(c,c->active+i);}
    for(int i=0;i<c->total;i++){
        const YPResident *r=c->resident+i;
        zone->identity[i]=(YPIdentity){.p={pack_pos(r->p.x,ox),pack_pos(r->p.y,0),pack_pos(r->p.z,oz)},
            .phase=(uint16_t)(fmodf(r->phase,6.283185307f)*10000),.dir=r->dir,.stop=r->stop,
            .visit=r->visit,.building=r->building,.enemy=r->enemy,.state=r->state,
            .down=pack_time(remaining(r,PT_DOWN,c->elapsed))};
    }
}
void yp_sync_zone(Yard *y){
    YardCrowd *c=&y->people;
    if(!c->initialized){yp_begin(y);return;}
    if(c->x==y->townX&&c->z==y->townZ)return;
    cache_zone(c,y->townX,y->townZ);c->x=y->townX;c->z=y->townZ;
    spawn_zone(y);
    for(int k=0;k<Y_PEOPLE_ZONES;k++){
        YPZone *zone=c->zone+k;
        if(!zone->valid||zone->x!=c->x||zone->z!=c->z||zone->total!=c->total)continue;
        float ox=origin_x(c),oz=origin_z(c),dt=c->elapsed-zone->savedAt;
        for(int i=0;i<c->total;i++){
            YPResident *r=c->resident+i;const YPIdentity *a=zone->identity+i;
            r->p=(Vec){ox+a->p[0]*(1.f/64),a->p[1]*(1.f/64),oz+a->p[2]*(1.f/64)};
            r->phase=a->phase*.0001f;r->dir=a->dir;r->stop=a->stop;r->visit=a->visit;
            r->building=(int8_t)yard_lot_at(y,r->p);r->state=a->state;
            r->timer[PT_DOWN]=pack_expiry(c->elapsed,fade(a->down*.1f,dt));r->updated=c->elapsed;
            if(r->state==YP_FALLEN&&!r->timer[PT_DOWN])r->state=YP_STANDING;
        }
        zone->valid=0;break;
    }
    select_people(y);
}
void yp_configure(Yard *y,int row,int value){
    yp_defaults(y);if(row<0||row>5)return;
    int max=row==4?4:(row<2||row==5)?3:2;
    value=(int)clampf((float)value,0,(float)max);
    if(value==yp_value(y,row))return;
    YPeopleSettings *p=&y->people.prefs;
    uint8_t *field=row==0?&p->pedestrians:row==1?&p->enemies:row==2?&p->detail:
        row==3?&p->ragdolls:row==4?&p->multiplier:&p->capacity;
    *field=(uint8_t)value;
    if((row<2||row==4)&&y->people.initialized){yp_begin(y);return;}
    int budget=yp_rig_budget(y);
    while(y->people.rigCount>budget){
        int far=-1;float rank=-1;
        for(int i=0;i<y->people.count;i++)if(y->people.active[i].rig>=0){
            float d=distance_rank(y,y->people.active[i].id);
            if(d>rank){rank=d;far=i;}
        }
        if(far<0)break;
        clear_rig(&y->people,y->people.active+far);
    }
}
static void expire_events(YardCrowd *c){
    int n=0;for(int i=0;i<c->eventCount;i++)if(c->event[i].until>c->elapsed)c->event[n++]=c->event[i];
    c->eventCount=n;
}
void yp_react(Yard *y,Vec p,int kind,float strength){
    if(!isfinite(p.x)||!isfinite(p.z))return;
    yp_sync_zone(y);YardCrowd *c=&y->people;expire_events(c);
    if(!isfinite(p.y))p.y=0;
    if(kind!=YP_EVENT_STRUCTURE&&kind!=YP_EVENT_FURNISHING)kind=YP_EVENT_IMPACT;
    strength=isfinite(strength)?clampf(strength,.25f,3):1;
    YPEvent *e=NULL;
    for(int i=c->eventCount-1;i>=0;i--){
        YPEvent *q=c->event+i;float x=q->p.x-p.x,z=q->p.z-p.z;
        if(q->kind==kind&&c->elapsed-q->last<.25f&&x*x+z*z<4){e=q;break;}
    }
    if(!e){
        if(c->eventCount==Y_PEOPLE_EVENTS){memmove(c->event,c->event+1,(Y_PEOPLE_EVENTS-1)*sizeof *c->event);c->eventCount--;}
        e=c->event+c->eventCount++;
        *e=(YPEvent){.p=p,.kind=(uint8_t)kind,.id=++c->eventId};
    }
    e->strength=fmaxf(strength,e->strength);e->last=c->elapsed;float s=e->strength;
    e->radius=kind==YP_EVENT_STRUCTURE?8+4*s:kind==YP_EVENT_FURNISHING?4+2*s:6+3*s;
    e->danger=kind==YP_EVENT_STRUCTURE?5+2*s:kind==YP_EVENT_FURNISHING?1.2f+.6f*s:2+1.2f*s;
    e->until=c->elapsed+2.2f+.4f*s;e->dangerUntil=c->elapsed+(kind==YP_EVENT_STRUCTURE?1.2f:.35f)+.3f*s;
}
static void startle(YardCrowd *c,YPerson *a,float x,float z){
    if(c->elapsed-a->reactionAt>.85f){a->brace=.2f+(a->id%3)*.025f;a->reactionAt=c->elapsed;}
    a->lookX=x;a->lookZ=z;
}
static void alert(YardCrowd *c,YPerson *a,float x,float z,float duration,int brace){
    if(brace&&!a->alarm)startle(c,a,x,z);
    if(!brace)a->brace=0;
    a->alarm=fmaxf(a->alarm,duration);a->dangerX=x;a->dangerZ=z;
    if(a->visit>=0&&a->building>=0){a->stop=1;a->dir=-1;}
}
static void hear(Yard *y,YPerson *a){
    YardCrowd *c=&y->people;const YPEvent *hazard=NULL;float nearest=FLT_MAX;
    for(int i=0;i<c->eventCount;i++){
        const YPEvent *e=c->event+i;
        float x=a->p.x-e->p.x,z=a->p.z-e->p.z,h=(a->p.y+.85f-e->p.y)*.45f,d=x*x+z*z+h*h;
        if(d>e->radius*e->radius)continue;
        if(e->id>a->heard){
            a->heard=e->id;startle(c,a,e->p.x,e->p.z);
            if(a->enemy){
                a->investigate=5+.5f*e->strength;a->eventX=e->p.x;a->eventZ=e->p.z;
                x=y->eye.x-e->p.x;z=y->eye.z-e->p.z;
                if(x*x+z*z<e->radius*e->radius)a->provoked=6+e->strength;
            }else alert(c,a,e->p.x,e->p.z,2.8f,1);
        }
        if(c->elapsed<e->dangerUntil&&d<e->danger*e->danger&&d<nearest){hazard=e;nearest=d;}
    }
    if(hazard)alert(c,a,hazard->p.x,hazard->p.z,.8f,0);
}
static void stand(Yard *y,YPerson *a){
    clear_rig(&y->people,a);a->state=YP_STANDING;a->reaction=YP_WALK;
    a->building=(int16_t)yard_lot_at(y,a->p);a->fall=0;a->cool=.4f;a->v=(Vec){0};
    if(a->building>=0){a->visit=a->building;a->stop=1;a->dir=-1;}
}
static int knock(Yard *y,YPerson *a,float dx,float dz,float force){
    YardCrowd *c=&y->people;
    if(a->impactCooldown>0)return 0;
    force=clampf(force,0,80);a->impactCooldown=.18f;
    if(a->state==YP_FALLEN){
        a->timer=fmaxf(a->timer,1.1f);
        if(a->rig>=0){
            YPRig *rig=c->rig+a->rig;
            for(int i=0;i<Y_PEOPLE_JOINTS;i++){
                YPJoint *p=rig->joint+i;
                Vec v={p->p.x-p->previous.x+dx*force*(.23f/60),
                    p->p.y-p->previous.y+(1.2f+force*.035f)/60,
                    p->p.z-p->previous.z+dz*force*(.23f/60)};
                float len=sqrtf(v.x*v.x+v.y*v.y+v.z*v.z),s=len>.38f?.38f/len:1;
                p->previous=(Vec){p->p.x-v.x*s,p->p.y-v.y*s,p->p.z-v.z*s};
            }
        }else{
            a->v.x=clampf(a->v.x+dx*force*.23f,-18,18);a->v.z=clampf(a->v.z+dz*force*.23f,-18,18);
            a->v.y=clampf(a->v.y+1.2f+force*.035f,-12,12);
        }
        return 1;
    }
    a->state=YP_FALLEN;a->timer=a->enemy?2.8f:2.2f;
    a->v=(Vec){dx*force*.23f,2.5f+force*.035f,dz*force*.23f};
    if(c->prefs.ragdolls&&c->rigCount<yp_rig_budget(y)&&(c->total<=36||a->visible)){
        for(int k=0;k<Y_PEOPLE_RIGS;k++)if(!c->rig[k].used){
            YPRig *rig=c->rig+k;Vec joints[Y_PEOPLE_JOINTS];pose(a,joints);
            *rig=(YPRig){.used=1,.owner=(int16_t)a->id};a->rig=(int16_t)k;c->rigCount++;
            for(int i=0;i<Y_PEOPLE_JOINTS;i++)rig->joint[i]=(YPJoint){.p=joints[i],
                .previous={joints[i].x-(a->v.x+(i%3-1)*.7f)/60,joints[i].y-a->v.y/60,joints[i].z-a->v.z/60}};
            break;
        }
    }
    a->reaction=YP_DOWN;return 1;
}
int yp_hit(Yard *y,Vec p,float radius,float force,Vec direction){
    if(!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)||!isfinite(radius)||!isfinite(force)||radius<0||force<=0)return 0;
    if(!isfinite(direction.x)||!isfinite(direction.z))direction=(Vec){0,0,1};
    float heading=length2(direction.x,direction.z);
    if(heading>.001f){direction.x/=heading;direction.z/=heading;}
    else direction=(Vec){0,0,1};
    yp_sync_zone(y);yp_react(y,p,YP_EVENT_IMPACT,force/12);
    YardCrowd *c=&y->people;int hits=0;float reach=radius+.32f;
    for(int id=0;id<c->total;id++){
        YPResident *r=c->resident+id;YPerson temporary,*a;
        if(r->slot)a=c->active+r->slot-1;
        else{
            float x=r->p.x-p.x,z=r->p.z-p.z;
            if(x*x+z*z>reach*reach)continue;
            load_person(y,id,&temporary,c->elapsed);a=&temporary;
        }
        float x=a->p.x-p.x,h=a->p.y+.9f-p.y,z=a->p.z-p.z,d=x*x+h*h+z*z;
        if(d>reach*reach)continue;
        float len=length2(x,z),s=fmaxf(.25f,1-sqrtf(d)/(radius+.4f));
        hits+=knock(y,a,len>.15f?x/len:direction.x,len>.15f?z/len:direction.z,force*s);
        store_person(c,a);
        /* A distant hit keeps its state but never consumes a solver. */
        if(a==&temporary)clear_rig(c,a);
    }
    return hits;
}

/* Bodies retain their own authoritative state. This small index stores
   references, not a second set of approximated collision shapes. Hash
   cells cap the number of candidate hazards checked for each resident. */
enum { TP_BUCKETS=128,TP_CELL=5,TP_CELL_CAP=24,
       TP_COUNT=Y_BODIES+YF_CAP+Y_FURNITURE_ACTIVE };
typedef struct {
    int16_t head[TP_BUCKETS],next[TP_COUNT];uint8_t count[TP_BUCKETS];
    int32_t x[TP_COUNT],z[TP_COUNT];
} ThreatGrid;
typedef struct { Vec p,v,r;int van; } Threat;
static unsigned threat_hash(int x,int z){return ((uint32_t)x*73856093u^(uint32_t)z*19349663u)&(TP_BUCKETS-1);}
static int velocity_nonzero(Vec v){
#if FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    /* ARM9 has no FPU. Fixed architecture accounts for most bodies, so
       test exact +/-zero before paying for five soft-float operations.
       memcpy keeps the representation read valid under strict aliasing. */
    uint32_t bits[3];memcpy(bits,&v,sizeof bits);
    return ((bits[0]|bits[1]|bits[2])&0x7fffffffu)!=0;
#else
    return v.x!=0||v.y!=0||v.z!=0;
#endif
}
static int threat_data(const Yard *y,int id,Threat *t,int shape){
    if(id<Y_BODIES){
        if(id>=y->count)return 0;
        const Piece *b=y->body+id;
        if(b->state==Y_HELD||b->state==Y_REST||b->state==Y_SPENT)return 0;
        /* Detached room proxies keep mission bookkeeping only. Their
           visible fragments, rather than an invisible room-sized box,
           supply the actual projectile hazards. */
        if(b->kind==Y_ROOM&&b->broken&&b->state!=Y_FIXED&&b->state!=Y_FALL)return 0;
        Vec v=b->v;
        if(!velocity_nonzero(v))return 0;
        if(v.x*v.x+v.y*v.y+v.z*v.z<12)return 0;
        *t=(Threat){.p=b->p,.v=v,.r=b->r,.van=b->kind==Y_VAN};return 1;
    }
    id-=Y_BODIES;
    if(id<YF_CAP){
        if(id>=y->fragments.count)return 0;
        const YFragment *f=y->fragments.body+id;
        if(f->state!=1||f->v.x*f->v.x+f->v.y*f->v.y+f->v.z*f->v.z<12)return 0;
        *t=(Threat){.p=f->p,.v=f->v,.r=f->r};
        if(shape)t->r.y=yf_half_y(f);
        return 1;
    }
    id-=YF_CAP;
    if(id>=y->furnitureActive)return 0;
    const YardFurnitureMotion *m=y->furnitureMotion+id;
    if(m->owner==UINT16_MAX||m->owner>=y->count||m->slot>=Y_FURNITURE_SLOTS||
       y->furnishings[m->owner][m->slot].state!=Y_LOOSE||
       m->v.x*m->v.x+m->v.y*m->v.y+m->v.z*m->v.z<12)return 0;
    *t=(Threat){.p=m->p,.v=m->v};
    if(shape){
        YardFurnishing f;if(!yard_furniture_at(y,m->owner,m->slot,&f))return 0;
        t->r=yard_furniture_bounds(&f);
    }
    return 1;
}
static void threats(const Yard *y,ThreatGrid *grid){
    memset(grid->head,0,sizeof grid->head);memset(grid->count,0,sizeof grid->count);
    const int first[]={0,Y_BODIES,Y_BODIES+YF_CAP};
    const int count[]={y->count,y->fragments.count,y->furnitureActive};
    for(int kind=0;kind<3;kind++)for(int id=first[kind];id<first[kind]+count[kind];id++){
        /* Attached structural bays cannot move independently. Reject them
           using adjacent metadata before loading their velocity cache line;
           old motion metadata must not turn a fixed wall into a projectile.
           Moving fixed vehicles and newly falling rooms remain eligible. */
        if(!kind){
            const Piece *b=y->body+id;
            if(b->state==Y_FIXED&&b->kind==Y_ROOM)continue;
            if(b->state!=Y_FALL&&!velocity_nonzero(b->v))continue;
        }
        Threat t;if(!threat_data(y,id,&t,0))continue;
        if(fabsf(t.p.x-y->eye.x)>68||fabsf(t.p.z-y->eye.z)>68)continue;
        int x=yard_floor_int(t.p.x/TP_CELL),z=yard_floor_int(t.p.z/TP_CELL);unsigned b=threat_hash(x,z);
        if(grid->count[b]>=TP_CELL_CAP)continue;
        grid->x[id]=x;grid->z[id]=z;
        grid->count[b]++;grid->next[id]=grid->head[b];grid->head[b]=(int16_t)(id+1);
    }
}
static void sense(Yard *y,YPerson *a,const ThreatGrid *grid){
    YardCrowd *c=&y->people;int scan=c->elapsed+.000001f>=a->senseAt;
    if(scan){
        a->senseAt=c->elapsed+.1f;hear(y,a);
        for(int i=0;i<y->buildingCount;i++){
            const Facade *g=y->building+i;
            if(!g->direction)continue;
            float half=g->depth?g->depth*.5f:3.5f;
            float rx=(g->side?half:g->width*1.5f)+9,rz=(g->side?g->width*1.5f:half)+9;
            if(fabsf(a->p.x-g->x)<rx&&fabsf(a->p.z-g->z)<rz){alert(c,a,g->x,g->z,.9f,0);break;}
        }
    }
    int cx=yard_floor_int(a->p.x/TP_CELL),cz=yard_floor_int(a->p.z/TP_CELL),horizon=scan?2:1;
    for(int j=-horizon;j<=horizon;j++)for(int i=-1;i<=1;i++){
        int x=cx+i,z=cz+j,checked=0;
        for(int node=grid->head[threat_hash(x,z)];node&&checked<TP_CELL_CAP;node=grid->next[node-1]){
            checked++;
            /* World bodies do not move during the population pass. A
               hash collision need not decode or rotate its geometry. */
            if(grid->x[node-1]!=x||grid->z[node-1]!=z)continue;
            Threat t;if(!threat_data(y,node-1,&t,1))continue;
            float speed2=t.v.x*t.v.x+t.v.y*t.v.y+t.v.z*t.v.z;
            float dx=a->p.x-t.p.x,dz=a->p.z-t.p.z,dy=a->p.y+.85f-t.p.y;
            float rx=t.r.x+.28f,rz=t.r.z+.28f,ry=t.r.y+.8f;
            if(fabsf(dx)<=rx&&fabsf(dz)<=rz&&fabsf(dy)<=ry){
                float h=length2(t.v.x,t.v.z);if(h<.001f)h=1;
                knock(y,a,t.v.x/h,t.v.z/h,fminf(42,sqrtf(speed2)));return;
            }
            if(!scan||(a->building>=0&&t.van))continue;
            float at=(dx*t.v.x+dz*t.v.z+dy*t.v.y)/speed2;
            if(at<=0||at>1||fabsf(dy-at*t.v.y)>ry+.4f||
                fabsf(dx-at*t.v.x)>rx+.45f||fabsf(dz-at*t.v.z)>rz+.45f)continue;
            if(t.van){a->evading=.86f;a->evadeX=dx<0?-1:1;a->evadeZ=0;}
            else{
                alert(c,a,t.p.x,t.p.z,1.1f,0);float h=length2(t.v.x,t.v.z);
                if(h>.2f){float side=(-t.v.z*dx+t.v.x*dz)<0?-1:1;
                    a->evading=.65f;a->evadeX=-t.v.z/h*side;a->evadeZ=t.v.x/h*side;}
            }
        }
    }
}
static int open_path(const Yard *y,const YPerson *a,float x,float z,int props){
    Vec next={x,a->p.y,z};
    if(yard_walk_blocked(y,a->p,next,.21f,props))return 0;
    if(a->p.y>.31f&&yard_walk_height(y,next)<a->p.y-.31f)return 0;
    if(props&&a->alarm&&a->building<0){
        float dx=x-a->dangerX,dz=z-a->dangerZ,ox=a->p.x-a->dangerX,oz=a->p.z-a->dangerZ;
        if(dx*dx+dz*dz<ox*ox+oz*oz-.01f)return 0;
    }
    return 1;
}
static int can_see(const Yard *y,const YPerson *a,float distance){
    int n=(int)ceilf(distance*(1.f/.26f));if(n<1)n=1;
    /* Called only within the eleven-metre perception radius: <=43
       probes, independent of world size and population multiplier. */
    if(n>43)return 0;
    for(int i=1;i<=n;i++){
        float t=(float)i/n;
        if(!open_path(y,a,a->p.x+(y->eye.x-a->p.x)*t,a->p.z+(y->eye.z-a->p.z)*t,0))return 0;
    }
    return 1;
}
static void walk(Yard *y,YPerson *a,float dt,int active){
    a->alarm=fade(a->alarm,dt);a->evading=fade(a->evading,dt);a->brace=fade(a->brace,dt);
    a->memory=fade(a->memory,dt);a->investigate=fade(a->investigate,dt);a->provoked=fade(a->provoked,dt);
    a->reaction=YP_WALK;
    if(a->visit>=0&&(!valid_building(y,a->visit)||!y->building[a->visit].standing))a->visit=-1;
    int building;float floor=yard_walk_at(y,a->p,&building);a->building=(int16_t)building;
    if(a->p.y>floor+.31f){a->fall+=20*dt;a->p.y=fmaxf(floor,a->p.y-a->fall*dt);return;}
    a->p.y=floor;a->fall=0;
    float d=0;
    int chase=active&&a->enemy&&!a->alarm&&!a->evading&&!a->brace&&
        (y->people.x||y->people.z||y->done||a->provoked);
    /* Only pursuit uses this distance. Keep its exact arithmetic after
       the earlier gates so civilians and unavailable guards need no root. */
    if(chase){
        d=length2(a->p.x-y->eye.x,a->p.z-y->eye.z);
        chase=d<(a->memory||a->investigate?11:7)&&fabsf(y->eye.y-a->p.y-1.86f)<1.2f&&can_see(y,a,d);
    }
    if(chase){a->memory=3.4f;a->lastSeenX=y->eye.x;a->lastSeenZ=y->eye.z;}
    int investigate=active&&a->enemy&&!a->alarm&&!a->evading&&(a->memory||a->investigate);
    Vec target=a->dir>0?a->b:a->a;float rate=1;
    if(a->evading){target.x=a->p.x+a->evadeX*2;target.z=a->p.z+a->evadeZ*2;rate=2.9f;a->reaction=YP_DODGE;}
    else if(a->brace){a->yaw=atan2f(a->lookX-a->p.x,a->lookZ-a->p.z);a->reaction=YP_BRACE;return;}
    else if(a->alarm&&a->building<0){
        target.x=2*a->p.x-a->dangerX;target.z=2*a->p.z-a->dangerZ;rate=2.15f;a->reaction=YP_FLEE;
        if(fabsf(target.x-a->p.x)+fabsf(target.z-a->p.z)<.2f)target.x+=a->dir;
    }else if(chase){
        target=y->eye;rate=1.35f;a->reaction=YP_GUARD;
        if(d<1.15f&&!a->cool){a->cool=1.2f;y->stamina=fmaxf(0,y->stamina-10);y->guardWarning=.48f;}
        if(d<.7f)return;
    }else if((a->visit>=0&&(!investigate||a->p.y>.31f))||(a->alarm&&a->building>=0)){
        if(a->visit<0){a->visit=a->building;a->stop=1;a->dir=-1;}
        if(a->alarm){a->stop=1;a->dir=-1;rate=2.15f;a->reaction=YP_FLEE;}
        if(a->stop>0)target=yard_visit_target(y,a->visit,a->stop);
    }else if(investigate){
        target.x=a->memory?a->lastSeenX:a->eventX;target.z=a->memory?a->lastSeenZ:a->eventZ;
        rate=1.16f;a->reaction=YP_ALERT;
    }
    float dx=target.x-a->p.x,dz=target.z-a->p.z,len=length2(dx,dz);
    if(len<.12f){
        if(investigate){a->reaction=YP_ALERT;a->yaw+=dt*.8f;}
        else if(!chase){
            if(a->visit>=0){if(a->stop==2)a->dir=-1;if(a->stop==0)a->dir=1;a->stop+=a->dir;}
            else a->dir=-a->dir;
        }
        a->trackX=a->trackZ=a->stalled=0;a->best=FLT_MAX;return;
    }
    if(chase||a->alarm||a->evading||len<a->best-.12f){a->best=len;a->stalled=0;}
    else if((a->stalled+=dt)>2.4f){
        a->best=FLT_MAX;a->stalled=a->trackX=a->trackZ=0;a->dir=-a->dir;
        if(a->visit>=0){if(a->building>=0){a->stop=1;a->dir=-1;}else{a->stop=0;a->visit=-1;}}
        return;
    }
    float speed=fminf(len,fminf(a->speed*rate*dt,.25f)),u=dx/len,v=dz/len;
    if(!open_path(y,a,a->p.x+u*speed,a->p.z+v*speed,active)){
        float bias=(a->id&1)?1:-1;
        float sx=a->trackX?a->trackX:dx?copysignf(1,dx):bias;
        float sz=a->trackZ?a->trackZ:dz?copysignf(1,dz):bias;
        if(fabsf(dx)>fabsf(dz)&&open_path(y,a,a->p.x+sx*speed,a->p.z,active)){u=sx;v=0;}
        else if(open_path(y,a,a->p.x,a->p.z+sz*speed,active)){u=0;v=sz;}
        else if(open_path(y,a,a->p.x+sx*speed,a->p.z,active)){u=sx;v=0;}
        else if(open_path(y,a,a->p.x-sx*speed,a->p.z,active)){u=-sx;v=0;}
        else if(open_path(y,a,a->p.x,a->p.z-sz*speed,active)){u=0;v=-sz;}
        else return;
        if(u)a->trackX=u;
        if(v)a->trackZ=v;
        a->clear=0;
    }else if((a->clear+=speed)>.38f)a->trackX=a->trackZ=0;
    a->p.x+=u*speed;a->p.z+=v*speed;a->yaw=atan2f(u,v);a->phase+=speed*4.6f;
    a->p.y=yard_walk_at(y,a->p,&building);a->building=(int16_t)building;
}
static void coarse(Yard *y,int id){
    YardCrowd *c=&y->people;YPResident *r=c->resident+id;YPerson a;
    float dt=fminf(.6f,fmaxf(0,c->elapsed-r->updated));
    if(dt<=0)return;
    /* Start from the previous coarse instant; walk/fallen then advances
       its timers and movement by exactly this elapsed interval. */
    load_person(y,id,&a,r->updated);
    a.cool=fade(a.cool,dt);a.impactCooldown=fade(a.impactCooldown,dt);
    if(a.state==YP_FALLEN){a.timer=fade(a.timer,dt);if(!a.timer)stand(y,&a);}
    else if(a.visit>=0||a.building>=0||a.p.y>0||a.alarm||a.evading||a.brace||a.memory||a.investigate||a.provoked)
        walk(y,&a,dt,0);
    else{
        Vec t=a.dir>0?a.b:a.a;float x=t.x-a.p.x,z=t.z-a.p.z,len=length2(x,z);
        if(len<.12f)a.dir=-a.dir;
        else{float move=fminf(len,a.speed*dt);a.p.x+=x/len*move;a.p.z+=z/len*move;
            a.phase+=move*4.6f;a.yaw=atan2f(x,z);}
    }
    store_person(c,&a);
}
static void rag_tick(Yard *y,YPerson *a){
    YPRig *rig=y->people.rig+a->rig;
    for(int i=0;i<Y_PEOPLE_JOINTS;i++){
        YPJoint *p=rig->joint+i;Vec old=p->p;
        Vec v={(p->p.x-p->previous.x)*.98f,(p->p.y-p->previous.y)*.98f-20.f/(60*60),
            (p->p.z-p->previous.z)*.98f};
        float d=v.x*v.x+v.y*v.y+v.z*v.z,s=d>.38f*.38f?.38f/sqrtf(d):1;
        p->p=(Vec){p->p.x+v.x*s,p->p.y+v.y*s,p->p.z+v.z*s};p->previous=old;
    }
    int passes=y->people.prefs.ragdolls==2?3:1;
    for(int pass=0;pass<passes;pass++){
        for(int i=1;i<Y_PEOPLE_JOINTS;i++){
            YPJoint *p=rig->joint+yp_parent[i],*q=rig->joint+i;
            float dx=q->p.x-p->p.x,dy=q->p.y-p->p.y,dz=q->p.z-p->p.z;
            float len=sqrtf(dx*dx+dy*dy+dz*dz),k=.5f*(1-link_length[i]/fmaxf(.001f,len));
            p->p.x+=dx*k;p->p.y+=dy*k;p->p.z+=dz*k;
            q->p.x-=dx*k;q->p.y-=dy*k;q->p.z-=dz*k;
        }
        for(int i=0;i<Y_PEOPLE_JOINTS;i++){
            YPJoint *p=rig->joint+i;
            Vec foot={p->p.x,p->previous.y,p->p.z};float floor=yard_walk_height(y,foot)+.075f;
            if(p->p.y<floor){p->p.y=p->previous.y=floor;
                p->previous.x=p->p.x-(p->p.x-p->previous.x)*.56f;
                p->previous.z=p->p.z-(p->p.z-p->previous.z)*.56f;}
        }
    }
    a->p.x=rig->joint[YP_HIP].p.x;a->p.z=rig->joint[YP_HIP].p.z;
    a->p.y=fmaxf(0,rig->joint[YP_HIP].p.y-.94f);
}
static void fallen(Yard *y,YPerson *a,float dt,int visible){
    a->reaction=YP_DOWN;
    if(!visible){clear_rig(&y->people,a);a->timer=fade(a->timer,dt);if(!a->timer)stand(y,a);return;}
    if(a->rig>=0&&y->people.prefs.ragdolls){
        YPRig *rig=y->people.rig+a->rig;rig->clock=fminf(.1f,rig->clock+dt);
        while(rig->clock+.000001f>=1.f/60){rig->clock=fmaxf(0,rig->clock-1.f/60);rag_tick(y,a);}
    }else{
        clear_rig(&y->people,a);a->v.y-=20*dt;
        Vec next={a->p.x+a->v.x*dt,a->p.y,a->p.z+a->v.z*dt};
        if(!yard_walk_blocked(y,a->p,next,.21f,1)){a->p.x=next.x;a->p.z=next.z;}
        else{a->v.x*=.4f;a->v.z*=.4f;}
        float floor=yard_walk_height(y,a->p);a->p.y=fmaxf(floor,a->p.y+a->v.y*dt);
        if(a->p.y==floor){a->v.y=0;float drag=fmaxf(0,1-6*dt);a->v.x*=drag;a->v.z*=drag;}
    }
    a->timer=fade(a->timer,dt);if(!a->timer)stand(y,a);
}
void yp_step(Yard *y,float dt){
    if(!isfinite(dt)||dt<=0)return;
    yp_sync_zone(y);YardCrowd *c=&y->people;
    /* Adapters supply fixed simulation ticks, but the public controller
       also handles 30/60/120 Hz and focus time without changing its clocks. */
    dt=fminf(dt,.1f);c->elapsed+=dt;c->tick++;
    y->stamina=fminf(100,y->stamina+dt*6);y->guardWarning=fade(y->guardWarning,dt);
    expire_events(c);
    if(!c->total){c->count=0;return;}
    yard_walk_begin(y);
    if(c->tick%8==0||fabsf(y->eye.x-c->selectX)>8||fabsf(y->eye.z-c->selectZ)>8)select_people(y);
    for(int id=(int)(c->tick%12);id<c->total;id+=12)if(!c->resident[id].slot)coarse(y,id);
    ThreatGrid grid;threats(y,&grid);
    for(int i=0;i<c->count;i++){
        YPerson *a=c->active+i;float x=a->p.x-y->eye.x,z=a->p.z-y->eye.z;
        int visible=x*x+z*z<=64*64;a->visible=(uint8_t)visible;
        a->cool=fade(a->cool,dt);a->impactCooldown=fade(a->impactCooldown,dt);
        if(a->state==YP_FALLEN)fallen(y,a,dt,visible);
        else{if(visible)sense(y,a,&grid);if(a->state==YP_STANDING)walk(y,a,dt,visible);}
        store_person(c,a);
    }
    yard_walk_end(y);
}
