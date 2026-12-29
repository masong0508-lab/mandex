/* Production population regression. YP_NAV_FIXTURE permits the crowd to be
   checked while other native modules are built; the normal target links
   the real Yard navigation, controller actions and furniture solver. */
#include "yard.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static Yard y;
#ifdef YP_NAV_FIXTURE
static int wall;
float yard_walk_height(const Yard *w,Vec p){(void)w;(void)p;return 0;}
int yard_walk_blocked(const Yard *w,Vec a,Vec b,float r,int props){
    (void)w;(void)a;(void)props;
    return wall&&fabsf(b.x-3)<.25f+r&&fabsf(b.z)<20;
}
int yard_lot_at(const Yard *w,Vec p){(void)w;(void)p;return -1;}
Vec yard_door(const Yard *w,int b,float d){(void)d;return (Vec){w->building[b].x-4,0,w->building[b].z};}
Vec yard_visit_target(const Yard *w,int b,int stop){(void)stop;return yard_door(w,b,0);}
int yard_furniture_at(const Yard *w,int b,int slot,YardFurnishing *out){
    (void)w;(void)b;(void)slot;(void)out;return 0;
}
Vec yard_furniture_bounds(const YardFurnishing *f){return f->r;}
#endif
static void advance(int hz,float seconds){
    for(int i=0;i<(int)lroundf(seconds*hz);i++)yp_step(&y,1.f/hz);
}
static void position(YPerson *a,float x,float z){
    a->p=(Vec){x,0,z};a->a=a->b=a->p;a->visit=a->building=-1;
    a->dir=1;a->state=YP_STANDING;a->reaction=YP_WALK;
    a->alarm=a->brace=a->memory=a->investigate=a->provoked=a->evading=0;
    a->v=(Vec){0};a->timer=a->cool=0;a->rig=-1;
}
static YPerson *prepare(int hz){
    (void)hz;
    memset(&y,0,sizeof y);y.eye=(Vec){0,1.86f,-12};
    y.buildingCount=Y_HOME_BUILDINGS;
    for(int i=0;i<Y_HOME_BUILDINGS;i++)
        y.building[i]=(Facade){.x=15,.z=40,.side=1,.standing=3,.width=3,.front=-1};
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++)y.furnitureMotion[i].owner=UINT16_MAX;
    yp_defaults(&y);yp_configure(&y,3,0);yp_begin(&y);y.stamina=100;
#ifdef GH_HANDHELD_DS
    assert(y.people.count==6&&y.people.civilians==4&&y.people.enemies==2);
#else
    assert(y.people.count==10&&y.people.civilians==8&&y.people.enemies==2);
#endif
    for(int i=0;i<y.people.count;i++)position(y.people.active+i,1000+i,1000);
    position(y.people.active,3,0);position(y.people.active+1,28,0);
    YPerson *guard=NULL;
    for(int i=0;i<y.people.count;i++)if(y.people.active[i].enemy){guard=y.people.active+i;break;}
    assert(guard);position(guard,10,0);
    /* Keep the deliberately controlled cohort selected until it is stored
       by the first real step; no private crowd helper is used by the test. */
    y.people.selectX=y.eye.x;y.people.selectZ=y.eye.z;
#ifdef YP_NAV_FIXTURE
    wall=0;
#endif
    return guard;
}
static void reactions(int hz){
    prepare(hz);Vec before[13],after[13];YPerson *p=y.people.active;
    yp_joints(&y,p,before);
    yp_react(&y,(Vec){0,1,0},YP_EVENT_FURNISHING,1);
    advance(hz,.1f);yp_joints(&y,p,after);
    assert(p->reaction==YP_BRACE);
    assert(after[YP_HAND_A].y>before[YP_HAND_A].y+.35f);
    assert(after[YP_HAND_B].y>before[YP_HAND_B].y+.35f);
    advance(hz,1.9f);assert(p->p.x>5.5f);
    advance(hz,7);assert(!p->alarm&&p->reaction==YP_WALK);
    assert(!y.people.eventCount&&y.stamina==100);
}
static void perception(int hz){
    YPerson *g=prepare(hz);y.eye=(Vec){g->p.x+.6f,1.86f,0};
    advance(hz,.2f);assert(y.stamina==100);
    y.eye=(Vec){-5,1.86f,0};
    yp_react(&y,(Vec){0,1,0},YP_EVENT_IMPACT,2);
    advance(hz,1);assert(g->p.x<9&&g->reaction==YP_ALERT);
    float x=g->p.x;y.eye.x=x+4;advance(hz,.2f);
    assert(g->p.x>x&&g->reaction==YP_GUARD);
    position(g,1,0);g->provoked=5;g->memory=3.4f;g->lastSeenX=2;g->lastSeenZ=0;
#ifdef YP_NAV_FIXTURE
    wall=1;y.eye.x=8;advance(hz,.3f);
#else
    /* A real end wall on an actual native room must obstruct sight. */
    y.buildingCount=y.count=1;
    y.building[0]=(Facade){.x=3,.z=0,.first=0,.end=1,.width=1,.standing=1,
        .depth=40,.plan=YP_WAREHOUSE,.front=-1};
    y.body[0]=(Piece){.kind=Y_ROOM,.state=Y_FIXED,.group=0,.p={3,1.5f,0},.r={1.5f,1.5f,20}};
    y.eye.x=8;advance(hz,.3f);
#endif
    assert(g->lastSeenX==2&&g->memory>0&&y.stamina==100);
    y.eye.x=60;advance(hz,12);
    assert(!g->memory&&!g->investigate&&!g->provoked);
}
static void dodge(int hz){
    YPerson *g=prepare(hz);position(g,0,0);y.done=1;y.eye=(Vec){6,1.86f,0};
    advance(hz,.2f);float z=g->p.z;
    for(int invisible=0;invisible<2;invisible++){
        y.count=1;y.body[0]=(Piece){.kind=invisible?Y_CRATE:Y_ROOM,
            .state=invisible?Y_SPENT:Y_LOOSE,.broken=1,.group=0,
            .p={g->p.x+2,.85f,0},.r={.2f,.2f,.2f},.v={-8,0,0}};
        advance(hz,.2f);assert(g->reaction!=YP_DODGE&&!g->evading&&g->state==YP_STANDING);
    }
    y.count=1;y.body[0]=(Piece){.kind=Y_CRATE,.state=Y_LOOSE,
        .p={g->p.x+2,.85f,0},.r={.2f,.2f,.2f},.v={-8,0,0}};
    advance(hz,.2f);assert(g->reaction==YP_DODGE&&fabsf(g->p.z-z)>.25f);
    y.count=0;
    y.building[0]=(Facade){.x=g->p.x+2,.z=g->p.z,.standing=1,.direction=1,.width=1,.depth=2};
    float cx=y.building[0].x,cz=y.building[0].z;
    float before=hypotf(g->p.x-cx,g->p.z-cz);advance(hz,2);
    assert(g->alarm>0&&hypotf(g->p.x-cx,g->p.z-cz)>before+1);
    y.building[0].direction=0;y.eye.x=60;advance(hz,12);
    assert(!g->evading&&!g->alarm&&g->reaction==YP_WALK);
}
static void stationary_and_falling(int hz){
    YPerson *a=prepare(hz);position(a,0,0);y.eye=(Vec){6,1.86f,0};
    y.count=1;y.body[0]=(Piece){.kind=Y_ROOM,.state=Y_FIXED,.group=0,
        .p={0,.85f,0},.r={.2f,.2f,.2f},.v={-0.f,0,-0.f}};
    yp_step(&y,1.f/hz);assert(a->state==YP_STANDING);
    /* An attached structural room has no independent motion. Retained
       velocity metadata cannot turn it into a projectile; fixed-state
       vehicles still have authoritative moving velocities. */
    y.body[0].v.x=8;
    yp_step(&y,1.f/hz);assert(a->state==YP_STANDING);
    y.body[0].v=(Vec){0};
    /* Each detached section now has its own physical velocity. An old
       facade clock must not make a newly released section hit early. */
    y.body[0].state=Y_FALL;y.building[0].age=1;
    yp_step(&y,1.f/hz);assert(a->state==YP_STANDING);
    y.body[0].v.y=-20;
    yp_step(&y,1.f/hz);assert(a->state==YP_FALLEN);
    a=prepare(hz);position(a,0,0);y.eye=(Vec){6,1.86f,0};
    y.count=1;y.body[0]=(Piece){.kind=Y_VAN,.state=Y_FIXED,
        .p={0,.85f,0},.r={.2f,.2f,.2f},.v={8,0,0}};
    yp_step(&y,1.f/hz);assert(a->state==YP_FALLEN);
}
static void bounds_and_recovery(int hz){
    prepare(hz);yp_configure(&y,3,2);
    YPerson *p=y.people.active;Vec origin=p->p;origin.y=.9f;
    assert(yp_hit(&y,origin,.6f,24,(Vec){1,0,0})==1);
    assert(p->state==YP_FALLEN&&y.people.rigCount==1);
    advance(hz,.6f);Vec joints[13];yp_joints(&y,p,joints);
    for(int j=0;j<13;j++)assert(isfinite(joints[j].x+joints[j].y+joints[j].z)&&joints[j].y>=0);
    yp_configure(&y,3,0);assert(!y.people.rigCount);
    advance(hz,4);assert(p->state==YP_STANDING&&!y.people.rigCount);
    for(int i=0;i<1000;i++)yp_react(&y,(Vec){0,1,0},YP_EVENT_STRUCTURE,1);
    assert(y.people.eventCount==1);
    for(int i=0;i<100;i++)yp_react(&y,(Vec){i*4.f,1,i*4.f},i%3,3);
    assert(y.people.eventCount<=12);advance(hz,8);assert(!y.people.eventCount);
    yp_configure(&y,0,0);yp_configure(&y,1,0);assert(!y.people.total&&!y.people.count);
}
static void rig_clock(void){
    Vec reference[13];
    for(int run=0;run<4;run++){
        int hz=run==0?60:run==1?30:run==2?120:180;
        prepare(hz);yp_configure(&y,3,2);YPerson *a=y.people.active;
        Vec p=a->p;p.y+=.9f;
        assert(yp_hit(&y,p,.6f,24,(Vec){1,0,0})==1);
        advance(hz,.6f);Vec joints[13];yp_joints(&y,a,joints);
        if(!run)memcpy(reference,joints,sizeof reference);
        else for(int i=0;i<13;i++){
            assert(fabsf(reference[i].x-joints[i].x)<.0001f);
            assert(fabsf(reference[i].y-joints[i].y)<.0001f);
            assert(fabsf(reference[i].z-joints[i].z)<.0001f);
        }
    }
}
static void population_budget(void){
    prepare(60);int x=0,z=0;uint32_t seed;
    for(int a=3;a<=12&&!x;a+=3)for(int b=0;b<=12;b+=3)
        if(yard_town_tier(a,b,&seed)==2){x=a;z=b;break;}
    assert(x);y.townX=x;y.townZ=z;y.eye=(Vec){x*96.f,1.86f,z*96.f+4};
    y.buildingCount=Y_HOME_BUILDINGS+1;
    y.building[Y_HOME_BUILDINGS]=(Facade){.x=x*96.f,.z=z*96.f+4,.width=3,.standing=3,.front=-1,.depth=7};
    yp_configure(&y,0,3);yp_configure(&y,1,3);yp_configure(&y,4,4);
    yp_configure(&y,3,2);yp_configure(&y,5,3);yp_step(&y,1.f/60);
    assert(y.people.total==4608&&y.people.count==Y_PEOPLE_ACTIVE);
    for(int i=0;i<y.people.count;i++){
        YPerson *a=y.people.active+i;assert(y.people.resident[a->id].slot==i+1);
        for(int j=0;j<i;j++)assert(a->id!=y.people.active[j].id);
    }
    yp_hit(&y,(Vec){y.eye.x,.9f,y.eye.z},30,20,(Vec){0,0,1});
    assert(y.people.rigCount==yp_rig_budget(&y));
    yp_configure(&y,5,0);assert(y.people.rigCount==yp_rig_budget(&y));
    yp_configure(&y,3,0);assert(!y.people.rigCount);
    advance(180,.3f);
    /* A compact, non-selected identity must recover in focus time too.
       Quantizing a remaining timer after every coarse step used to make
       values below 0.1 seconds round up indefinitely at this cadence. */
    int distant=y.people.total-1;
    assert(!y.people.resident[distant].slot);
    Vec far={y.eye.x+1000,.9f,y.eye.z};y.people.resident[distant].p=(Vec){far.x,0,far.z};
    assert(yp_hit(&y,far,.1f,24,(Vec){1,0,0})==1);
    assert(y.people.resident[distant].state==YP_FALLEN);
    advance(180,4);assert(y.people.resident[distant].state==YP_STANDING);
    Vec before=y.people.active[0].p;yp_configure(&y,2,2);
    assert(y.people.active[0].p.x==before.x&&y.people.active[0].p.z==before.z);
    yp_configure(&y,0,0);yp_configure(&y,1,0);assert(!y.people.total&&!y.people.count);
}
static void identity_cache(void){
    prepare(60);YPerson *a=y.people.active;position(a,9.25f,1.3f);yp_step(&y,1.f/60);
    Vec before=a->p;
    for(int visit=0;visit<3;visit++){
        y.townX=visit<2?(visit+1)*3:0;y.townZ=0;
        y.buildingCount=Y_HOME_BUILDINGS+1;
        y.building[Y_HOME_BUILDINGS]=(Facade){.x=y.townX*96.f,.z=4,.width=3,.standing=3,.front=-1,.depth=7};
        y.eye=(Vec){y.townX*96.f,1.86f,4};yp_sync_zone(&y);
    }
    assert(y.people.x==0&&y.people.z==0);
    const YPResident *r=y.people.resident;
    assert(fabsf(r->p.x-before.x)<.02f&&fabsf(r->p.z-before.z)<.02f);
    assert(!r->timer[3]&&!r->timer[6]&&!r->heard);
}
static void guard_contact(void){
    YPerson *g=prepare(60);y.eye=(Vec){g->p.x+.6f,1.86f,0};
    yp_react(&y,(Vec){0,1,0},YP_EVENT_IMPACT,2);advance(60,.6f);
    assert(y.stamina<100&&y.guardWarning>0&&g->reaction==YP_GUARD);
}
#ifndef YP_NAV_FIXTURE
static void controller_impacts(void){
    for(int tools=0;tools<2;tools++){
        memset(&y,0,sizeof y);yard_enter_story(&y,Y_NIGHT,(YardPad){.connected=1});
        y.tools=tools;y.eye=(Vec){0,1.86f,-12};y.yaw=0;y.pitch=-1.1f;
        for(int i=0;i<y.people.count;i++)position(y.people.active+i,1000+i,1000);
        YPerson *a=y.people.active;position(a,0,-11.1f);
        unsigned action=tools?Y_PULSE:Y_B;
        yard_update(&y,(YardPad){.connected=1,.keys=action},1);
        assert(y.target<0&&a->state==YP_FALLEN&&y.people.eventCount>0);
        assert(y.people.rigCount<=yp_rig_budget(&y));
    }
}
static void supported_floor(void){
    prepare(60);y.count=6;y.buildingCount=1;
    y.building[0]=(Facade){.first=0,.end=6,.width=3,.standing=2,.depth=7,.front=-1,.plan=YP_TOWER};
    for(int row=0;row<2;row++)for(int col=0;col<3;col++)
        y.body[row*3+col]=(Piece){.kind=Y_ROOM,.state=Y_FIXED,.group=0,
            .p={(col-1)*3.f,1.5f+row*3,0},.r={1.5f,1.5f,3.5f}};
    YPerson *a=y.people.active;position(a,-3,0);a->p.y=a->a.y=a->b.y=3;
    y.eye=(Vec){-3,4.86f,0};advance(60,.2f);assert(fabsf(a->p.y-3)<.01f);
    y.body[0].broken=(1u<<0)|(1u<<16)|(1u<<17)|(1u<<18);
    advance(60,1);assert(a->p.y<.1f);
}
static int loose_fixture(int *owner,int *slot){
    for(int bay=0;bay<y.homeCount;bay++){
        if(y.body[bay].kind!=Y_ROOM)continue;
        for(int s=0;s<Y_FURNITURE_SLOTS;s++){
            YardFurnishing f;
            if(!yard_furniture_at(&y,bay,s,&f)||f.state!=Y_FIXED||f.r.x<.35f||f.r.z<.25f||f.r.y<.1f)continue;
            yard_furniture_throw(&y,bay,s,(Vec){0});
            int index=y.furnishings[bay][s].support-1;
            assert(index>=0&&index<y.furnitureActive);
            *owner=bay;*slot=s;return index;
        }
    }
    assert(!"No authored furnishing could be released");return -1;
}
static void fixtures_and_visits(void){
    memset(&y,0,sizeof y);yard_enter_story(&y,Y_NIGHT,(YardPad){.connected=1});
    y.eye=(Vec){0,1.86f,-2};
    for(int i=0;i<y.people.count;i++)position(y.people.active+i,1000+i,1000);
    YPerson *a=y.people.active;position(a,0,0);a->b.z=4;a->speed=1;
    int owner,slot,index=loose_fixture(&owner,&slot);
    YardFurnitureMotion *motion=y.furnitureMotion+index;motion->p=(Vec){0,.8f,2};
    motion->roll=motion->tilt=0;
    YardFurnishing f;assert(yard_furniture_at(&y,owner,slot,&f));
    float lateral=0;
    for(int i=0;i<60*6;i++){yp_step(&y,1.f/60);lateral=fmaxf(lateral,fabsf(a->p.x));}
    assert(lateral>f.r.x+.18f&&a->p.z>2.5f);
    position(a,0,2);a->a.x=a->b.x=2;
    advance(60,1.5f);
    assert(a->p.x>f.r.x+.25f);
    position(a,3,2);
    assert(yard_furniture_damage(&y,owner,slot,1,(Vec){0}));
    advance(60,.1f);assert(a->reaction==YP_BRACE);
    assert(y.furnishings[owner][slot].state==Y_SPENT);

    memset(&y,0,sizeof y);yard_enter_story(&y,Y_NIGHT,(YardPad){.connected=1});
    for(int i=0;i<y.people.count;i++)position(y.people.active+i,1000+i,1000);
    a=y.people.active;Vec door=yard_door(&y,1,1.55f);
    position(a,door.x,door.z);a->home=a->visit=1;a->stop=1;a->dir=1;a->speed=1.2f;
    y.eye=(Vec){door.x,1.86f,door.z};float top=0;int returned=0;
    for(int i=0;i<60*24;i++){
        yp_step(&y,1.f/60);top=fmaxf(top,a->p.y);
        if(top>2.6f&&a->p.y<.1f){returned=1;break;}
    }
    assert(top>2.6f&&returned);
}
static void adapter_clock(void){
    Vec reference={0};float elapsed=0;
    for(int mode=0;mode<4;mode++){
        memset(&y,0,sizeof y);yard_enter_story(&y,Y_NIGHT,(YardPad){.connected=1});
        int hz=mode==0?60:mode==1?30:mode==2?120:60;
        int frames=hz*(mode==3?3:1);
        for(int i=0;i<frames;i++){
            unsigned steps=mode==1?2:mode==2?(unsigned)(i&1):1;
            yard_update(&y,(YardPad){.connected=1,.keys=mode==3?Y_FOCUS:0},steps);
        }
        YPerson *a=y.people.active;
        if(!mode){reference=a->p;elapsed=y.people.elapsed;}
        else{
            assert(fabsf(y.people.elapsed-elapsed)<.0001f);
            /* Focus changes the physics step, not the speed in metres
               per simulated second. Contact tolerances stay sub-step. */
            assert(hypotf(a->p.x-reference.x,a->p.z-reference.z)<.12f);
        }
    }
}
#endif
int main(void){
    for(int i=0;i<3;i++){int hz=i==0?30:i==1?60:120;
        reactions(hz);perception(hz);dodge(hz);stationary_and_falling(hz);bounds_and_recovery(hz);
    }
    rig_clock();population_budget();identity_cache();guard_contact();
#ifndef YP_NAV_FIXTURE
    controller_impacts();supported_floor();fixtures_and_visits();adapter_clock();
#endif
    printf("Native crowd: reactions, sight, dodge, recovery, 12 events, 30/60/120 Hz; bytes=%zu active=%d\n",sizeof(YardCrowd),Y_PEOPLE_ACTIVE);
    return 0;
}
