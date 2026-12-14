/* Admission cost, finite identity retention and local sleeping/wake work.
   Floor instrumentation wraps the production furniture solver only. */
#include "yard.h"
#include "yard_construction.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned floor_calls;
static float observed_floor(const Yard *,Vec,Vec,float,int *);
#define yard_floor_below observed_floor
#include "yard_furniture.c"
#undef yard_floor_below
static float observed_floor(const Yard *y,Vec p,Vec r,float bottom,int *support){
    floor_calls++;return yard_floor_below(y,p,r,bottom,support);
}
static Yard world;
static void begin(void){
    memset(&world,0,sizeof world);yard_enter_story(&world,Y_ARCADE,(YardPad){.connected=1});
    yp_configure(&world,0,0);yp_configure(&world,1,0);
}
static unsigned moving(void){
    unsigned n=0;for(int i=0;i<world.furnitureActive;i++)n+=world.furnitureMotion[i].owner!=UINT16_MAX;return n;
}
static void indices(void){
    unsigned resting=0,pending=0,supported=0;
    uint8_t seen[Y_BODIES*Y_FURNITURE_SLOTS]={0};
    for(unsigned rank=0;rank<world.furnitureChangedCount;rank++){
        unsigned id=world.furnitureChanged[rank];assert(id<Y_BODIES*Y_FURNITURE_SLOTS&&!seen[id]);seen[id]=1;
        assert(world.furnitureRank[id]==rank+1);
        unsigned bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        const YardFurnitureState *s=&world.furnishings[bay][slot];
        resting+=s->state==Y_REST;pending+=s->state==Y_FALL;supported+=s->state==Y_REST&&s->support!=0;
        assert(!!(world.furniturePending[bay]&(UINT64_C(1)<<slot))==(s->state==Y_FALL));
    }
    assert(resting==world.furnitureRestCount&&pending==world.furniturePendingCount);
    memset(seen,0,sizeof seen);unsigned links=0;
    for(unsigned bay=0;bay<Y_BODIES;bay++)for(unsigned node=world.furnitureSupportHead[bay];node;node=world.furnitureSupportNext[node-1]){
        unsigned id=node-1;assert(id<Y_BODIES*Y_FURNITURE_SLOTS&&!seen[id]);seen[id]=1;links++;
        const YardFurnitureState *s=&world.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
        assert(s->state==Y_REST&&s->support&&yard_support_owner(s->support)==bay);
    }
    assert(links==supported);
}
static void release_spike(void){
    begin();unsigned released=0;
    floor_calls=0;yard_furniture_begin_tick(&world);
    for(int bay=0;bay<world.building[0].end;bay++){
        YardFurnishing f[Y_FURNITURE_SLOTS];released+=(unsigned)yard_furnishings(&world,bay,f);
        world.body[bay].state=Y_FALL;world.body[bay].v=(Vec){0,-2,0};
        yard_furniture_release(&world,bay,(Vec){0,-2,0});
    }
    assert(released>400&&world.furniturePendingCount==released);
    assert(!floor_calls&&!moving()&&!world.furnitureAdmissions);
    unsigned ids=world.furnitureChangedCount;assert(ids==released);indices();
    for(int tick=0;tick<60;tick++){
        floor_calls=0;yard_furniture_step(&world,1.f/60);
        assert(world.furnitureAttempts<=Y_FURNITURE_ADMIT&&world.furnitureAdmissions<=Y_FURNITURE_ADMIT);
        assert(world.furnitureDependencyWork<=Y_FURNITURE_DEPEND&&moving()<=Y_FURNITURE_ACTIVE);
        /* Every floor query belongs to a moving part or one of the bounded
           dependency rooms, never hundreds of rejected pool entrants. */
        assert(floor_calls<=2*Y_FURNITURE_ACTIVE+Y_FURNITURE_DEPEND*Y_FURNITURE_SLOTS);
        assert(world.furnitureChangedCount>=ids);indices();
    }
    printf("YARD_RELEASE_BUDGET_PASS %u parts queue without floor work; %d admissions/tick, finite identities\n",released,Y_FURNITURE_ADMIT);
}
static void pressure_and_priority(void){
    begin();unsigned keys[Y_FURNITURE_ACTIVE+1];int count=0;
    for(int bay=0;bay<world.bridge&&count<Y_FURNITURE_ACTIVE+1;bay++){
        YardFurnishing f[Y_FURNITURE_SLOTS];int n=yard_furnishings(&world,bay,f);
        for(int slot=0;slot<n&&count<Y_FURNITURE_ACTIVE+1;slot++)keys[count++]=(unsigned)(bay*Y_FURNITURE_SLOTS+slot);
    }
    assert(count==Y_FURNITURE_ACTIVE+1);world.eye=(Vec){0,2,0};world.aim=(Vec){0,0,1};
    world.target=world.hook=-1;
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++){
        unsigned id=keys[i];yard_furniture_throw(&world,(int)(id/Y_FURNITURE_SLOTS),(int)(id%Y_FURNITURE_SLOTS),(Vec){2,-3,4});
        YardFurnitureState *s=&world.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
        YardFurnitureMotion *m=world.furnitureMotion+s->support-1;
        m->p=(Vec){0,12,-20.f-i};m->priority=1;m->recent=0;
    }
    unsigned held=keys[0],visible=keys[1],last=keys[Y_FURNITURE_ACTIVE-1],incoming=keys[Y_FURNITURE_ACTIVE];
    yard_furniture_hold(&world,(int)(held/Y_FURNITURE_SLOTS),(int)(held%Y_FURNITURE_SLOTS));
    YardFurnitureState *view=&world.furnishings[visible/Y_FURNITURE_SLOTS][visible%Y_FURNITURE_SLOTS];
    world.furnitureMotion[view->support-1].p=(Vec){0,12,70};
    YardFurnitureState *victim=&world.furnishings[last/Y_FURNITURE_SLOTS][last%Y_FURNITURE_SLOTS];
    Vec before=world.furnitureMotion[victim->support-1].p;
    world.furnitureTick=120;priority_changed(&world);floor_calls=0;
    yard_furniture_hold(&world,(int)(incoming/Y_FURNITURE_SLOTS),(int)(incoming%Y_FURNITURE_SLOTS));
    assert(!floor_calls&&victim->state==Y_FALL);
    assert(world.furnishings[held/Y_FURNITURE_SLOTS][held%Y_FURNITURE_SLOTS].state==Y_HELD);
    assert(view->state==Y_LOOSE&&world.furnishings[incoming/Y_FURNITURE_SLOTS][incoming%Y_FURNITURE_SLOTS].state==Y_HELD);
    YardFurnishing frozen;assert(yard_furniture_at(&world,(int)(last/Y_FURNITURE_SLOTS),(int)(last%Y_FURNITURE_SLOTS),&frozen));
    assert(fabsf(frozen.p.x-before.x)<.016f&&fabsf(frozen.p.y-before.y)<.016f&&fabsf(frozen.p.z-before.z)<.016f);
    Vec v=pending_speed(&world,(int)(last/Y_FURNITURE_SLOTS),(int)(last%Y_FURNITURE_SLOTS));
    assert(v.x==2&&v.y==-3&&v.z==4);indices();
    puts("YARD_PRIORITY_PASS held and visible pieces survive pressure; deferred pose/velocity retained without floor snap");
}
static void support_wake(void){
    begin();int owner[2]={world.building[1].first,world.building[2].first};
    int land[2]={world.building[3].first,world.building[4].first},slot[2];
    for(int i=0;i<2;i++){
        YardFurnishing f[Y_FURNITURE_SLOTS];slot[i]=yard_furnishings(&world,owner[i],f)-1;assert(slot[i]>=0);
        yard_furniture_hold(&world,owner[i],slot[i]);YardFurnitureState *s=&world.furnishings[owner[i]][slot[i]];
        int index=s->support-1;YardFurnitureMotion *m=world.furnitureMotion+index;
        m->p=(Vec){world.body[land[i]].p.x,5,world.body[land[i]].p.z};m->roll=.27f;m->tilt=-.19f;
        yard_furniture_throw(&world,owner[i],slot[i],(Vec){0});settle(&world,index);
        assert(s->state==Y_REST&&s->support);
    }
    yard_furniture_step(&world,1.f/60);assert(!moving()&&!world.furniturePendingCount);
    YardFurnitureState saved[2]={world.furnishings[owner[0]][slot[0]],world.furnishings[owner[1]][slot[1]]};
    floor_calls=0;
    for(int tick=0;tick<180;tick++){yard_furniture_step(&world,1.f/60);assert(!world.furnitureWakeWork);}
    assert(!floor_calls&&!memcmp(&saved[0],&world.furnishings[owner[0]][slot[0]],sizeof saved[0]));
    assert(!memcmp(&saved[1],&world.furnishings[owner[1]][slot[1]],sizeof saved[1]));
    unsigned support=yard_support_owner(saved[0].support);world.body[support].broken|=1u|(1u<<16)|(1u<<17)|(1u<<18);
    YardFurnishing f;yard_furniture_at(&world,owner[0],slot[0],&f);world.eye=f.p;world.target=owner[0];world.targetPart=slot[0];
    yard_furniture_support_changed(&world,(int)support);yard_furniture_step(&world,1.f/60);
    assert(world.furnitureWakeWork==1&&world.furnishings[owner[0]][slot[0]].state==Y_LOOSE);
    assert(!memcmp(&saved[1],&world.furnishings[owner[1]][slot[1]],sizeof saved[1]));indices();
    puts("YARD_LOCAL_SLEEP_PASS sleepers do zero floor work; one broken foreign support wakes only its rider");
}
static void roof_support_wake(void){
    begin();int building=-1;
    for(int i=0;i<world.buildingCount;i++)if(yard_construction_pitched(world.building+i)){building=i;break;}
    assert(building>=0);Facade *g=world.building+building;
    int roofBay=g->end-g->width,owner[2]={world.building[0].first,world.building[1].first},slot[2]={-1,-1};
    YardMember roof[2];
    for(int i=0;i<2;i++){
        assert(yard_construction_part(g,world.body+roofBay,roofBay,15,i,roof+i));
        YardFurnishing furnishings[Y_FURNITURE_SLOTS];int count=yard_furnishings(&world,owner[i],furnishings);
        for(int a=count-1;a>=0;a--)if(furnishings[a].r.x<.4f&&furnishings[a].r.z<.4f){
            int bearing=0;
            for(int n=a+1;n<count;n++){const YFurniturePart *p=part(&world,owner[i],n);
                bearing|=!!(((uint64_t)p->parents|((uint64_t)p->parentsHi<<32))&(UINT64_C(1)<<a));}
            if(!bearing){slot[i]=a;break;}
        }
        assert(slot[i]>=0);yard_furniture_hold(&world,owner[i],slot[i]);
        YardFurnitureState *s=&world.furnishings[owner[i]][slot[i]];int index=s->support-1;
        YardFurnitureMotion *m=world.furnitureMotion+index;m->p=roof[i].p;m->p.y+=2;
        if(g->side)m->p.z+=.35f;else m->p.x+=.35f;
        m->roll=m->tilt=0;yard_furniture_throw(&world,owner[i],slot[i],(Vec){0});settle(&world,index);
        assert(s->state==Y_REST&&s->support==(Y_ROOF_SUPPORT|(roofBay*8+i+1)));
    }
    yard_furniture_step(&world,1.f/60);assert(!moving()&&!world.furniturePendingCount);
    YardFurnitureState other=world.furnishings[owner[1]][slot[1]];
    /* Aim at bare skin beside the first rider. The public punch path must
       notify its exact supporting identity without disturbing the other slope. */
    Vec hit=roof[0].p;if(g->side)hit.z-=.55f;else hit.x-=.55f;
    hit.y=yard_floor_below(&world,hit,(Vec){0},hit.y+2,NULL);
    world.yaw=g->side?1.5707963268f:0;world.pitch=-1.22f;
    Vec aim={sinf(world.yaw)*cosf(world.pitch),sinf(world.pitch),cosf(world.yaw)*cosf(world.pitch)};
    world.eye=(Vec){hit.x-aim.x*2,hit.y-aim.y*2,hit.z-aim.z*2};world.vy=0;
    world.cool=0;world.previous=world.blocked=0;
    yard_update(&world,(YardPad){.connected=1,.keys=Y_B},1);
    assert(world.body[roofBay].layersBroken[15]&1u);
    assert(!(world.body[roofBay].layersBroken[15]&2u));
    assert(world.furnishings[owner[0]][slot[0]].state==Y_LOOSE);
    assert(!memcmp(&other,&world.furnishings[owner[1]][slot[1]],sizeof other));indices();
    puts("YARD_ROOF_WAKE_PASS aimed roof-skin punch wakes its furniture rider; opposite slope remains asleep");
}
static unsigned fragment_floor_calls;
static float street(const void *unused,Vec p,Vec r,float bottom,int *support){
    (void)unused;(void)p;(void)r;(void)bottom;fragment_floor_calls++;*support=0;return 0;
}
static void fragments_sleep(void){
    YFragmentPool p={0};yf_focus(&p,(Vec){0},(Vec){0,0,1});
    int a=yf_spawn(&p,(Vec){0,3,0},(Vec){.2f,.2f,.2f},(Vec){0},YM_WOOD,0,(Vec){0});
    int b=yf_spawn(&p,(Vec){4,3,0},(Vec){.2f,.2f,.2f},(Vec){0},YM_TILE,0,(Vec){0});assert(a==0&&b==1);
    for(int tick=0;tick<600;tick++)yf_step_supported(&p,(Vec){0},1.f/60,NULL,street,NULL);
    assert(p.body[a].state==2&&p.body[b].state==2);YFragment first=p.body[a],second=p.body[b];
    fragment_floor_calls=0;for(int tick=0;tick<180;tick++)yf_step_supported(&p,(Vec){0},1.f/60,NULL,street,NULL);
    assert(!fragment_floor_calls&&!memcmp(&first,p.body+a,sizeof first)&&!memcmp(&second,p.body+b,sizeof second));
    int moving=yf_spawn(&p,(Vec){-.49f,.2f,0},(Vec){.2f,.2f,.2f},(Vec){10,0,0},YM_BRICK,0,(Vec){0});
    yf_step_supported(&p,(Vec){0},1.f/60,NULL,street,NULL);
    assert(p.body[a].state==1&&p.body[b].state==2);
    p.body[moving].p=(Vec){200,5,0};YFragment distant=p.body[moving];assert(!yf_active(&distant,(Vec){0}));
    p.body[a].state=3;first=p.body[a];yf_step_supported(&p,(Vec){0},1.f/60,NULL,street,NULL);
    assert(!memcmp(&distant,p.body+moving,sizeof distant)&&!memcmp(&first,p.body+a,sizeof first));
    uint32_t serial=p.body[moving].serial;yf_wake(&p,moving,(Vec){1,2,3});assert(p.body[moving].serial==serial&&p.body[moving].quiet==0);
    puts("YARD_FRAGMENT_SLEEP_PASS wood/tile, zero-work rest, local collision wake, held and distant eligibility");
}
static void wide_fragment_pair(void){
    YFragmentPool p={0};
    int a=yf_spawn(&p,(Vec){4.9f,3,0},(Vec){3.25f,.4f,.2f},(Vec){1,0,0},YM_WOOD,0,(Vec){0});
    int b=yf_spawn(&p,(Vec){11.38f,3,0},(Vec){3.25f,.4f,.2f},(Vec){0},YM_WOOD,0,(Vec){0});
    p.body[a].v.x=1;yf_step_supported(&p,(Vec){8,0,0},1.f/60,NULL,street,NULL);
    assert(p.body[b].v.x>0);
    /* The longest layered frames stay whole: warehouse end-wall plates
       span 12.64 m, and market roof ties span 12 m. Their centres can be
       two old eight-metre cells apart while their actual ends overlap. */
    for(int roof=0;roof<2;roof++){
        YardPlan plan=yard_plan(roof?YP_MARKET:YP_WAREHOUSE);
        Facade g={.first=0,.end=plan.width,.width=plan.width,.standing=1,
            .side=1,.front=-1,.plan=roof?YP_MARKET:YP_WAREHOUSE,.depth=plan.depth};
        Piece bay={.p={0,1.5f,0},.r={plan.depth*.5f,1.5f,1.5f},.kind=Y_ROOM,.state=Y_FIXED};
        YardMember m;assert(yard_construction_part(&g,&bay,0,roof?15:13,7,&m));
        assert(m.layer==YC_FRAME&&m.r.x>5.9f&&m.r.x<6.5f);
        p=(YFragmentPool){0};float left=7.9f,right=left+2*m.r.x-.02f;
        assert((int)floorf(right/8)-(int)floorf(left/8)==2);
        a=yf_spawn(&p,(Vec){left,10,0},m.r,(Vec){1,0,0},m.material,m.color,(Vec){0});
        b=yf_spawn(&p,(Vec){right,10,0},m.r,(Vec){0},m.material,m.color,(Vec){0});
        p.body[a].v.x=1;yf_step_supported(&p,(Vec){12,10,0},1.f/60,NULL,street,NULL);
        assert(p.body[b].v.x>0);
    }
    /* Guard the geometric assumption behind the bounded neighbor query
       against future changes to any authored construction recipe. */
    for(int planId=0;planId<YP_COUNT;planId++){
        YardPlan plan=yard_plan(planId);
        Facade g={.first=0,.end=plan.width,.width=plan.width,.standing=1,
            .front=-1,.plan=planId,.depth=plan.depth};
        Piece bay={.p={0,1.5f,0},.r={1.5f,1.5f,plan.depth*.5f},.kind=Y_ROOM,.state=Y_FIXED};
        for(int slot=0;slot<Y_MEMBER_COUNT;slot++)for(int part=0;part<YC_PARTS;part++){
            YardMember m;if(!yard_construction_part(&g,&bay,0,slot,part,&m))continue;
            assert(4*(m.r.x*m.r.x+m.r.y*m.r.y+m.r.z*m.r.z)<YF_CELL*YF_CELL);
        }
    }
    puts("YARD_WIDE_FRAGMENT_PASS actual full wall plates, roof ties and half-panels meet across old cell gaps");
}
static void fragment_admission_parity(void){
    YFragmentPool scan={0},batch={0};unsigned admitted=0,rejected=0;
    yf_focus(&scan,(Vec){0,2,0},(Vec){0,0,1});yf_focus(&batch,scan.focus,scan.forward);
    for(int i=0;i<YF_CAP;i++){
        Vec pos={(float)(i%9-4),2,(float)(i/9+2)};
        int a=yf_spawn(&scan,pos,(Vec){.2f,.1f,.3f},(Vec){0},YM_WOOD,(uint32_t)i,(Vec){0});
        int b=yf_spawn(&batch,pos,(Vec){.2f,.1f,.3f},(Vec){0},YM_WOOD,(uint32_t)i,(Vec){0});
        assert(a==b);
    }
    for(int round=0;round<12;round++){
        scan.clock+=37;batch.clock=scan.clock;
        Vec eye={(float)(round-6),2,(float)(round*2)},aim={round&1?.7f:0,0,round&1?-.7f:1};
        yf_focus(&scan,eye,aim);yf_focus(&batch,eye,aim);
        int held=round%YF_CAP;scan.body[held].state=batch.body[held].state=3;
        uint32_t serial=scan.body[held].serial;
        yf_begin_emission(&batch);
        for(int offer=0;offer<96;offer++){
            Vec pos={(float)((offer*17+round)%47-23),1+(float)(offer%5),
                (float)((offer*31+round*7)%73-30)};
            Vec speed={1,(float)(offer%4),-2},lever={.4f,.1f,-.2f};
            int material=offer%7;
            int a=yf_spawn(&scan,pos,(Vec){.2f,.1f,.3f},speed,material,(uint32_t)offer,lever);
            yf_begin_emission(&batch); /* an emitter nested in a bay release */
            int b=yf_spawn(&batch,pos,(Vec){.2f,.1f,.3f},speed,material,(uint32_t)offer,lever);
            yf_end_emission(&batch);
            assert(a==b&&scan.count==batch.count&&scan.serial==batch.serial);
            assert(!memcmp(scan.body,batch.body,sizeof scan.body));
            assert(scan.body[held].serial==serial&&scan.body[held].state==3);
            if(a>=0)admitted++;else rejected++;
            if(offer==47){
                int wake=(held+1)%YF_CAP;
                yf_wake(&scan,wake,(Vec){1,2,3});yf_wake(&batch,wake,(Vec){1,2,3});
            }
        }
        yf_end_emission(&batch);assert(!batch.admissionDepth&&!batch.admissionValid);
        yf_wake(&scan,held,(Vec){0});yf_wake(&batch,held,(Vec){0});
        /* Direct nearby interaction remains available after rejected
           background emissions; it has no per-tick admission quota. */
        int a=yf_spawn(&scan,eye,(Vec){.1f,.1f,.1f},(Vec){3,4,5},YM_TILE,0,(Vec){0});
        int b=yf_spawn(&batch,eye,(Vec){.1f,.1f,.1f},(Vec){3,4,5},YM_TILE,0,(Vec){0});
        assert(a>=0&&a==b&&!memcmp(scan.body,batch.body,sizeof scan.body));
    }
    /* Saturate either platform tier with equally fresh visible pieces,
       then reject a whole far-behind burst without changing any identity. */
    yf_focus(&scan,(Vec){0,2,0},(Vec){0,0,1});yf_focus(&batch,scan.focus,scan.forward);
    for(int i=0;i<YF_CAP;i++){
        scan.body[i].p=batch.body[i].p=(Vec){0,2,2};
        scan.body[i].recent=batch.body[i].recent=scan.clock;
    }
    yf_begin_emission(&batch);
    for(int i=0;i<128;i++){
        assert(yf_spawn(&scan,(Vec){0,2,-20000},(Vec){.1f,.1f,.1f},(Vec){0},YM_WOOD,0,(Vec){0})<0);
        assert(yf_spawn(&batch,(Vec){0,2,-20000},(Vec){.1f,.1f,.1f},(Vec){0},YM_WOOD,0,(Vec){0})<0);
        assert(scan.serial==batch.serial&&!memcmp(scan.body,batch.body,sizeof scan.body));rejected++;
    }
    yf_end_emission(&batch);
    assert(admitted>20&&rejected>100);
    printf("YARD_FRAGMENT_ADMISSION_PASS %u accepted, %u rejected offers; exact scan parity, held identity and direct interaction\n",admitted,rejected);
}
int main(void){
    release_spike();pressure_and_priority();support_wake();roof_support_wake();fragments_sleep();wide_fragment_pair();fragment_admission_parity();
    printf("YARD_BUDGET_PASS state_bytes=%zu\n",sizeof world);return 0;
}
