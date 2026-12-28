/* Admission cost, finite identity retention and local sleeping/wake work.
   Floor instrumentation wraps the production furniture solver only. */
#include "yard.h"
#include "yard_construction.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned floor_calls,priority_calls;
static float observed_floor(const Yard *,Vec,Vec,float,int *);
static unsigned observed_nearness(Vec,Vec);
#define yard_floor_below observed_floor
#define yf_nearness observed_nearness
#include "yard_furniture.c"
#undef yf_nearness
#undef yard_floor_below
static unsigned observed_nearness(Vec p,Vec eye){priority_calls++;return yf_nearness(p,eye);}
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
    /* With no free motion slot the stored high item still follows gravity,
       then lands on a real deck and drops again when that support goes. */
    int bay=(int)(last/Y_FURNITURE_SLOTS),slot=(int)(last%Y_FURNITURE_SLOTS);
    for(int t=0;t<12;t++)pending_gravity(&world,1.f/60);
    assert(yard_furniture_at(&world,bay,slot,&frozen));
    assert(victim->state==Y_FALL&&frozen.p.y>10.8f&&frozen.p.y<11.2f);
    assert(frozen.p.x>.3f&&frozen.p.x<.5f&&frozen.p.z>before.z+.6f&&frozen.p.z<before.z+1);
    Piece *base=&world.body[world.building[0].first];
    float half=yard_furniture_bounds(&frozen).y;
    store_pose(victim,(Vec){base->p.x,4.5f+half,base->p.z},frozen.roll,frozen.tilt);
    pending_velocity(&world,bay,slot,(Vec){0},1);
    for(int t=0;t<48;t++)pending_gravity(&world,1.f/60);
    assert(yard_furniture_at(&world,bay,slot,&frozen));
    assert(victim->state==Y_FALL&&fabsf(frozen.p.y-half-3)<.02f);
    world.building[0].standing=0;
    for(int t=0;t<12;t++)pending_gravity(&world,1.f/60);
    assert(yard_furniture_at(&world,bay,slot,&frozen));
    assert(frozen.p.y-half>2.4f&&frozen.p.y-half<2.8f);
    indices();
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
/* The pre-optimization contact resolver is deliberately independent of the
   in-place helper: compare complete fragment states, including individual
   sleep timers, while furniture can use the same impulses without proxies. */
static int reference_pair(YFragment *a,YFragment *b,Vec ar,Vec br){
    if(a->state==3||b->state==3||(a->state==2&&b->state==2))return 0;
    float dx=b->p.x-a->p.x,dz=b->p.z-a->p.z,dy=b->p.y-a->p.y;
    float px=ar.x+br.x-fabsf(dx),pz=ar.z+br.z-fabsf(dz);
    if(px<=0||pz<=0)return 0;
    float ay=ar.y,by=br.y,py=ay+by-fabsf(dy);
    if(py<=0)return 0;
    Vec n={0};float depth;
    if(py<=px&&py<=pz){n.y=dy<0?-1:1;depth=py;}
    else if(px<=pz){n.x=dx<0?-1:1;depth=px;}
    else {n.z=dz<0?-1:1;depth=pz;}
    float closing=(a->v.x-b->v.x)*n.x+(a->v.y-b->v.y)*n.y+(a->v.z-b->v.z)*n.z;
    if(closing<=0)return 0;
    if(closing<1.25f&&(a->state==2||b->state==2))return 0;
    float den=a->invMass+b->invMass;
    float J=(1+fminf(a->bounce,b->bounce))*closing/den;
    float av=J*a->invMass,bv=J*b->invMass;
    a->v.x-=av*n.x;a->v.y-=av*n.y;a->v.z-=av*n.z;
    b->v.x+=bv*n.x;b->v.y+=bv*n.y;b->v.z+=bv*n.z;
    float correction=yf_clamp((depth-.015f)*.4f,0,.18f)/den;
    a->p.x-=correction*a->invMass*n.x;a->p.y-=correction*a->invMass*n.y;a->p.z-=correction*a->invMass*n.z;
    b->p.x+=correction*b->invMass*n.x;b->p.y+=correction*b->invMass*n.y;b->p.z+=correction*b->invMass*n.z;
    if(a->p.y<ay)a->p.y=ay;
    if(b->p.y<by)b->p.y=by;
    if(closing>=1.25f||a->state==2||b->state==2)a->quiet=b->quiet=0;
    a->state=b->state=1;return 1;
}
static uint32_t parity_seed=17;
static float parity_float(float lo,float hi){
    parity_seed=parity_seed*1664525u+1013904223u;
    return lo+(hi-lo)*(float)(parity_seed>>8)*(1.f/16777216);
}
static void pair_motion_parity(void){
    unsigned hits=0,slow=0,rejected=0;
    for(int i=0;i<20000;i++){
        YFragment original[2];memset(original,0,sizeof original);
        for(int b=0;b<2;b++){
            YFragment *f=original+b;
            f->p=(Vec){parity_float(-3,3),parity_float(0,5),parity_float(-3,3)};
            f->r=(Vec){parity_float(.1f,4),parity_float(.1f,3),parity_float(.1f,4)};
            f->v=(Vec){parity_float(-8,8),parity_float(-8,8),parity_float(-8,8)};
            f->invMass=parity_float(.01f,9);f->bounce=parity_float(0,.7f);
            f->state=(uint8_t)(1+(b?i/3:i)%3);f->quiet=(uint8_t)(7+b);f->serial=(uint32_t)(2*i+b+1);
        }
        if(i%16==0)original[1].p.x=original[0].p.x+original[0].r.x+original[1].r.x;
        if(i%17==0)original[1].v=original[0].v;
        if(i%19==0)original[0].invMass=0;
        YFragment expected[2],actual[2];memcpy(expected,original,sizeof expected);memcpy(actual,original,sizeof actual);
        int reference=reference_pair(expected,expected+1,expected[0].r,expected[1].r);
        FurniturePairBounds qa,qb;furniture_pair_bounds(&qa,actual[0].p,actual[0].r);furniture_pair_bounds(&qb,actual[1].p,actual[1].r);
        int near=furniture_pair_near(&qa,&qb);rejected+=!near;
        int response=near?yf_pair_extents(actual,actual+1,actual[0].r,actual[1].r):0;
        assert(reference==response&&!memcmp(expected,actual,sizeof expected));
        if(original[0].state==1&&original[1].state==1){
            int direct=yf_pair_motion(&original[0].p,&original[0].v,original[0].invMass,original[0].bounce,1,
                &original[1].p,&original[1].v,original[1].invMass,original[1].bounce,1,original[0].r,original[1].r);
            assert(!!direct==reference);
            assert(!memcmp(&expected[0].p,&original[0].p,2*sizeof(Vec)));
            assert(!memcmp(&expected[1].p,&original[1].p,2*sizeof(Vec)));
            slow+=direct==1;
        }
        hits+=(unsigned)response;
    }
    assert(hits>500&&slow>10&&rejected>1000);
    printf("YARD_PAIR_MOTION_PASS 20000 exact contact comparisons; %u impulses, %u slow contacts, %u conservative integer rejections\n",hits,slow,rejected);
}
static void pair_bounds_mutation(void){
    enum { COUNT=32 };YFragment expected[COUNT]={0},actual[COUNT];FurniturePairBounds bounds[COUNT];unsigned hits=0,rejected=0;
    for(int i=0;i<COUNT;i++){
        expected[i]=(YFragment){.p={(i%4)*.7f,1+(i%3)*.35f,(i/4)*.6f},.v={i&1?1.4f:-1.4f,-1+(i%3)*.9f,i&2?1.6f:-1.6f},
            .r={.4f,.3f,.45f},.invMass=.5f+(i%4)*.2f,.bounce=.15f,.state=1,.serial=(uint32_t)i+1};
        furniture_pair_bounds(bounds+i,expected[i].p,expected[i].r);
    }
    memcpy(actual,expected,sizeof actual);
    for(int tick=0;tick<160;tick++){
        if(tick%7==0){
            int slot=(tick*13)%COUNT;expected[slot].p=(Vec){(tick%4)*.7f,1.1f,(tick%8)*.6f};
            expected[slot].r=(Vec){.35f+(tick%3)*.2f,.4f,.45f};expected[slot].serial++;
            expected[slot].v=(Vec){tick&1?2:-2,tick&2?1:-1,tick&4?2:-2};
            actual[slot]=expected[slot];furniture_pair_bounds(bounds+slot,actual[slot].p,actual[slot].r);
        }
        for(int i=0;i<COUNT;i++){
            /* Keep pressure on the pile so later contacts repeatedly see
               earlier positional corrections, rather than drifting apart. */
            expected[i].v=(Vec){(.9f-expected[i].p.x)*.7f,(1.2f-expected[i].p.y)*.7f,(2-expected[i].p.z)*.7f};
            actual[i].v=expected[i].v;
            expected[i].p.x+=expected[i].v.x/60;expected[i].p.y+=expected[i].v.y/60;expected[i].p.z+=expected[i].v.z/60;
            actual[i].p.x+=actual[i].v.x/60;actual[i].p.y+=actual[i].v.y/60;actual[i].p.z+=actual[i].v.z/60;
            furniture_pair_bounds(bounds+i,actual[i].p,actual[i].r);
            for(int j=0;j<i&&j<20;j++){
                int a=reference_pair(expected+i,expected+j,expected[i].r,expected[j].r),b=0;
                if(furniture_pair_near(bounds+i,bounds+j))b=yf_pair_extents(actual+i,actual+j,actual[i].r,actual[j].r);else rejected++;
                assert(a==b);
                if(b){furniture_pair_bounds(bounds+i,actual[i].p,actual[i].r);furniture_pair_bounds(bounds+j,actual[j].p,actual[j].r);hits++;}
            }
            assert(!memcmp(expected,actual,sizeof actual));
        }
    }
    const float positions[]={-65536,-65535.996f,-.015624f,0,.015624f,65535.996f,65536,1000000};
    for(unsigned a=0;a<sizeof positions/sizeof *positions;a++)for(int axis=0;axis<3;axis++){
        Vec p={positions[a],positions[a],positions[a]},r={.03f,.03f,.03f};FurniturePairBounds q;
        furniture_pair_bounds(&q,p,r);float *v=axis==0?&p.x:axis==1?&p.y:&p.z;*v+=.059f;
        furniture_pair_bounds(bounds,p,r);assert(furniture_pair_near(&q,bounds));
    }
    furniture_pair_bounds(bounds,(Vec){NAN,INFINITY,-INFINITY},(Vec){1,1,1});
    furniture_pair_bounds(bounds+1,(Vec){100,200,-300},(Vec){1,1,1});assert(furniture_pair_near(bounds,bounds+1));
    if(!(hits>100&&rejected>10000))fprintf(stderr,"pair bounds coverage: hits=%u rejected=%u\n",hits,rejected);
    assert(hits>100&&rejected>10000);
    printf("YARD_PAIR_BOUNDS_PASS 160 dense correction/reuse steps byte-identical; %u impulses, %u rejections, quantization/far/nonfinite boundaries\n",hits,rejected);
}
static void collider_decode_parity(void){
    begin();unsigned checked=0;YardFurnitureMotion savedMotion=world.furnitureMotion[0];
    for(int bay=0;bay<world.count;bay++){
        const YFurnitureRecipe *q=recipe(&world,bay);if(!q)continue;
        Piece savedBody=world.body[bay];const Facade *g=world.building+savedBody.group;
        for(int slot=0;slot<q->count;slot++){
            YardFurnitureState saved=world.furnishings[bay][slot];
            uint64_t stored=world.furniturePendingStored[bay],bit=UINT64_C(1)<<slot;
            const YFurniturePart *p=furnitureParts+furnitureIndices[q->first+slot];
            Vec d=axis(g,(Vec){p->p[0]/512.f,p->p[1]/512.f,p->p[2]/512.f});
            int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
            Vec anchor={g->x+(g->side?0:3*(col-(g->width-1)*.5f)),row*3+1.5f,g->z+(g->side?3*(col-(g->width-1)*.5f):0)};
            anchor.x+=d.x;anchor.y+=d.y;anchor.z+=d.z;
            for(int mode=0;mode<8;mode++){
                static const uint8_t states[]={Y_FIXED,Y_FALL,Y_FALL,Y_FALL,Y_REST,Y_SPENT,Y_LOOSE,Y_HELD};
                YardFurnitureState *s=&world.furnishings[bay][slot];
                s->state=states[mode];s->x=977;s->y=115;s->z=-691;s->roll=-34;s->tilt=61;s->support=mode>=6?1:0;
                world.furniturePendingStored[bay]=mode==3?stored|bit:stored&~bit;
                world.body[bay].roll=.23f;world.body[bay].tilt=-.37f;world.body[bay].support=0;
                world.body[bay].state=mode==2?Y_REST:mode==1?Y_FALL:Y_FIXED;
                world.furnitureMotion[0]=(YardFurnitureMotion){.p={7,9,-3},.v={1,-2,3},.roll=.72f,.tilt=-.84f,.owner=(uint16_t)bay,.slot=(uint8_t)slot};
                YardFurnishing visual,collider;
                assert(yard_furniture_at(&world,bay,slot,&visual)&&furniture_collider_at(&world,bay,slot,&collider));
                assert(!memcmp(&visual.p,&collider.p,sizeof(Vec))&&!memcmp(&visual.r,&collider.r,sizeof(Vec)));
                assert(visual.roll==collider.roll&&visual.tilt==collider.tilt&&visual.material==collider.material);
                assert(visual.owner==collider.owner&&visual.slot==collider.slot&&visual.state==collider.state);
                assert(!memcmp(&visual.anchor,&anchor,sizeof(Vec))&&visual.color==p->color&&visual.fixture==p->fixture);
                Vec a=yard_furniture_bounds(&visual),b=yard_furniture_bounds(&collider);assert(!memcmp(&a,&b,sizeof a));checked++;
            }
            world.furnishings[bay][slot]=saved;world.furniturePendingStored[bay]=stored;
        }
        world.body[bay]=savedBody;
    }
    world.furnitureMotion[0]=savedMotion;assert(checked>10000);
    printf("YARD_COLLIDER_DECODE_PASS %u poses retain exact physics and public renderer metadata across all eight state paths\n",checked);
}
static void authored_q9_parity(void){
    for(int value=INT16_MIN;value<=INT16_MAX;value++){
        volatile int16_t original=(int16_t)value;
        float expected=original/512.f,actual=authored_q9((int16_t)value);
        assert(!memcmp(&expected,&actual,sizeof expected));
    }
    puts("YARD_AUTHORED_Q9_PASS all 65536 signed recipe coordinates retain exact float representation");
}
static void reference_memo_admit_pending(Yard *y){
    if(!y->furniturePendingCount)return;
    uint64_t attempted[Y_BODIES]={0};
    uint32_t scores[Y_BODIES];uint8_t selected[Y_BODIES];memset(selected,255,sizeof selected);
    uint32_t pendingBays[(Y_BODIES+31)/32]={0};
    for(int bay=0;bay<y->count;bay++)if(y->furniturePending[bay])pendingBays[bay>>5]|=1u<<(bay&31);
    /* During this admission pass the camera, age and pending poses stay
       fixed. An admission can remove its own candidate or defer an active
       piece into any bay; reselect from the live mask each time, but only
       repeat the soft-float priority calculation when that slot changes.
       The small bay bitset avoids scanning every empty room for every
       attempt; tracked deferrals add newly pending bays immediately.
       No cache survives integration, an interaction or a town transition. */
    while(y->furnitureAttempts<Y_FURNITURE_ADMIT){
        int bestBay=-1,bestSlot=-1;unsigned best=0;
        for(unsigned word=0;word<(unsigned)(y->count+31)/32;word++)for(uint32_t bays=pendingBays[word];bays;bays&=bays-1){
            int bay=(int)(word*32+(unsigned)__builtin_ctz(bays));
            uint64_t mask=y->furniturePending[bay]&~attempted[bay];if(!mask)continue;
            int slot=(int)__builtin_ctzll(mask);
            if(y->target==bay&&y->targetPart>=0&&(mask&(UINT64_C(1)<<y->targetPart)))slot=y->targetPart;
            if(y->hook==bay&&y->hookPart>=0&&(mask&(UINT64_C(1)<<y->hookPart)))slot=y->hookPart;
            if(selected[bay]!=slot){
                const YardFurnitureState *s=&y->furnishings[bay][slot];
                Vec p=y->furniturePendingStored[bay]&(UINT64_C(1)<<slot)?(Vec){s->x/64.f,s->y/64.f,s->z/64.f}:y->body[bay].p;
                unsigned priority=y->furnitureSupportNext[bay*Y_FURNITURE_SLOTS+slot]>>14;
                scores[bay]=furniture_priority(y,p,bay,slot,priority,y->furniturePendingBorn[bay]);selected[bay]=(uint8_t)slot;
            }
            unsigned score=scores[bay];
            if(bestBay<0||score>best){best=score;bestBay=bay;bestSlot=slot;}
        }
        if(bestBay<0)break;
        attempted[bestBay]|=UINT64_C(1)<<bestSlot;y->furnitureAttempts++;
        Vec v=pending_speed(y,bestBay,bestSlot);
        if(!(y->furniturePendingStored[bestBay]&(UINT64_C(1)<<bestSlot))&&
           (y->body[bestBay].state==Y_FALL||y->body[bestBay].state==Y_LOOSE))v=y->body[bestBay].v;
        YardFurnitureMotion *m=motion_tracked(y,bestBay,bestSlot,F_RELEASE,pendingBays,NULL);if(!m)continue;
        m->v=v;m->wr=fc(v.y*.15f-v.x*.11f,-4,4);m->wt=fc(v.z*.13f-v.y*.08f,-4,4);
    }
}


/* Compare the seventh admission algorithm with its original global minimum
   cache against the pass-local score memo. Both use the same pending-bay
   candidate cache, so the operation difference isolates active-slot scores. */
static void admission_memo_parity(void){
    static Yard reference;
    unsigned oldCalls=0,newCalls=0,admissions=0,compared=0,heldKept=0;
    for(unsigned scenario=0;scenario<12;scenario++){
        begin();
        unsigned keys[Y_FURNITURE_ACTIVE+2*Y_FURNITURE_ADMIT];int count=0;
        for(int bay=0;bay<world.bridge&&count<(int)(sizeof keys/sizeof *keys);bay++){
            const YFurnitureRecipe *r=recipe(&world,bay);if(!r)continue;
            for(int slot=0;slot<r->count&&count<(int)(sizeof keys/sizeof *keys);slot++)
                keys[count++]=(unsigned)(bay*Y_FURNITURE_SLOTS+slot);
        }
        assert(count==(int)(sizeof keys/sizeof *keys));
        world.eye=(Vec){0,2,0};world.aim=(Vec){0,0,1};world.target=world.hook=-1;
        for(int i=0;i<Y_FURNITURE_ACTIVE;i++){
            unsigned id=keys[i];int bay=(int)(id/Y_FURNITURE_SLOTS),slot=(int)(id%Y_FURNITURE_SLOTS);
            yard_furniture_throw(&world,bay,slot,(Vec){2,-3,4});
            YardFurnitureState *s=&world.furnishings[bay][slot];
            YardFurnitureMotion *m=world.furnitureMotion+s->support-1;
            m->p=(Vec){0,12,-200-(scenario&1?i:0)};m->priority=1;m->recent=0;
            if(scenario==4||((scenario==2||scenario==7)&&i%7==0)){
                s->state=Y_HELD;heldKept++;
            }
        }
        world.furnitureTick=scenario==8?65534:120;
        world.time=scenario*.125f;
        if(scenario==3||scenario==9){
            for(int i=0;i<Y_FURNITURE_ACTIVE;i+=13)defer_motion(&world,i,NULL,NULL);
        }
        if(scenario==5||scenario==6){
            world.fragments.count=12;
            for(int i=0;i<world.fragments.count;i++)world.fragments.body[i].state=(uint8_t)(i&1?1:3);
        }
        for(int i=Y_FURNITURE_ACTIVE;i<count;i++){
            unsigned id=keys[i];int bay=(int)(id/Y_FURNITURE_SLOTS),slot=(int)(id%Y_FURNITURE_SLOTS);
            YardFurnitureState *s=&world.furnishings[bay][slot];
            changed(&world,bay,slot);store_pose(s,(Vec){0,4,2+(i-Y_FURNITURE_ACTIVE)*.25f},0,0);
            pending_add(&world,bay,slot,1,(Vec){1,-2,3},1+(scenario==10?(unsigned)i%3:0));
        }
        if(scenario==7){
            unsigned target=keys[2],hook=keys[Y_FURNITURE_ACTIVE+3];
            world.target=(int)(target/Y_FURNITURE_SLOTS);world.targetPart=(int)(target%Y_FURNITURE_SLOTS);
            world.hook=(int)(hook/Y_FURNITURE_SLOTS);world.hookPart=(int)(hook%Y_FURNITURE_SLOTS);
        }
        if(scenario==11){world.eye=(Vec){-17,8,14};world.aim=(Vec){.7f,-.1f,-.7f};}
        yard_furniture_begin_tick(&world);
        if(scenario==1||scenario==6){unsigned score;priority_choice(&world,&score,NULL);}
        if(scenario==6)world.time+=.25f;
        memcpy(&reference,&world,sizeof world);
        priority_calls=0;reference_memo_admit_pending(&reference);unsigned old=priority_calls;
        priority_calls=0;admit_pending(&world);unsigned current=priority_calls;
        if(memcmp(&reference,&world,sizeof world)){
            fprintf(stderr,"admission memo mismatch scenario=%u\n",scenario);assert(0);
        }
        assert(current<=old);oldCalls+=old;newCalls+=current;
        assert(world.furnitureAdmissions<=Y_FURNITURE_ADMIT);
        if(scenario==0){assert(world.furnitureAdmissions==Y_FURNITURE_ADMIT);assert(current*2<old);}
        if(scenario==4)assert(world.furnitureAdmissions==0);
        admissions+=world.furnitureAdmissions;compared++;indices();
        /* A fresh pass must observe changed camera/age, held state and motion
           priorities; no score can outlive the local admission call. */
        for(int pass=0;pass<3;pass++){
            world.eye=reference.eye=(Vec){(float)(pass*19-11),3,(float)(pass*7-13)};
            world.aim=reference.aim=(Vec){pass&1?-.8f:.2f,0,pass&1?-.2f:.8f};
            world.time=reference.time=world.time+.016f;
            for(int i=0;i<world.furnitureActive;i++)if(world.furnitureMotion[i].owner!=UINT16_MAX){
                world.furnitureMotion[i].p.x+=.25f;reference.furnitureMotion[i].p.x+=.25f;
                world.furnitureMotion[i].priority=(uint8_t)(1+(i+pass)%3);
                reference.furnitureMotion[i].priority=world.furnitureMotion[i].priority;
            }
            yard_furniture_begin_tick(&world);yard_furniture_begin_tick(&reference);
            priority_calls=0;reference_memo_admit_pending(&reference);old=priority_calls;
            priority_calls=0;admit_pending(&world);current=priority_calls;
            assert(!memcmp(&reference,&world,sizeof world));assert(current<=old);
            oldCalls+=old;newCalls+=current;admissions+=world.furnitureAdmissions;compared++;indices();
        }
    }
    assert(compared==48&&admissions>4*Y_FURNITURE_ADMIT&&heldKept&&newCalls*2<oldCalls);
    printf("YARD_ADMISSION_MEMO_PASS %u whole-world comparisons, %u admissions; priority calls %u -> %u; holds, ties, holes, reuse, global cache and scope changes\n",
        compared,admissions,oldCalls,newCalls);
}

static void reference_admit_pending(Yard *y){
    if(!y->furniturePendingCount)return;
    uint64_t attempted[Y_BODIES]={0};
    while(y->furnitureAttempts<Y_FURNITURE_ADMIT){
        int bestBay=-1,bestSlot=-1;unsigned best=0;
        for(int bay=0;bay<y->count;bay++){
            uint64_t mask=y->furniturePending[bay]&~attempted[bay];if(!mask)continue;
            int slot=(int)__builtin_ctzll(mask);
            if(y->target==bay&&y->targetPart>=0&&(mask&(UINT64_C(1)<<y->targetPart)))slot=y->targetPart;
            if(y->hook==bay&&y->hookPart>=0&&(mask&(UINT64_C(1)<<y->hookPart)))slot=y->hookPart;
            const YardFurnitureState *s=&y->furnishings[bay][slot];
            Vec p=y->furniturePendingStored[bay]&(UINT64_C(1)<<slot)?(Vec){s->x/64.f,s->y/64.f,s->z/64.f}:y->body[bay].p;
            unsigned priority=y->furnitureSupportNext[bay*Y_FURNITURE_SLOTS+slot]>>14;
            unsigned score=furniture_priority(y,p,bay,slot,priority,y->furniturePendingBorn[bay]);
            if(bestBay<0||score>best){best=score;bestBay=bay;bestSlot=slot;}
        }
        if(bestBay<0)break;
        attempted[bestBay]|=UINT64_C(1)<<bestSlot;y->furnitureAttempts++;
        Vec v=pending_speed(y,bestBay,bestSlot);
        if(!(y->furniturePendingStored[bestBay]&(UINT64_C(1)<<bestSlot))&&
           (y->body[bestBay].state==Y_FALL||y->body[bestBay].state==Y_LOOSE))v=y->body[bestBay].v;
        YardFurnitureMotion *m=motion(y,bestBay,bestSlot,F_RELEASE);if(!m)continue;
        m->v=v;m->wr=fc(v.y*.15f-v.x*.11f,-4,4);m->wt=fc(v.z*.13f-v.y*.08f,-4,4);
    }
}
static void pending_priority_parity(void){
    static Yard reference;begin();
    for(int bay=0;bay<world.building[1].end;bay++){
        world.body[bay].state=Y_FALL;world.body[bay].v=(Vec){1,-2,-1};
        yard_furniture_release(&world,bay,world.body[bay].v);
    }
    assert(world.furniturePendingCount>Y_FURNITURE_ACTIVE);
    memcpy(&reference,&world,sizeof world);unsigned admissions=0;
    for(int tick=0;tick<80;tick++){
        Vec eye={(float)(tick%13-6),4,(float)(tick%23-11)},aim={tick&1?.7f:0,0,tick&1?-.7f:1};
        world.eye=reference.eye=eye;world.aim=reference.aim=aim;
        world.time=reference.time=(float)tick/60;
        world.target=reference.target=tick%world.building[1].end;world.targetPart=reference.targetPart=tick%3;
        world.hook=reference.hook=(tick*3)%world.building[1].end;world.hookPart=reference.hookPart=tick%4;
        if(tick%11==0){
            int bay=(tick*7)%world.building[1].end;
            yard_furniture_hold(&world,bay,0);yard_furniture_hold(&reference,bay,0);
        }
        yard_furniture_begin_tick(&world);yard_furniture_begin_tick(&reference);
        reference_admit_pending(&reference);admit_pending(&world);
        assert(!memcmp(&reference,&world,sizeof world));admissions+=world.furnitureAdmissions;
        yard_furniture_step(&world,1.f/60);yard_furniture_step(&reference,1.f/60);
        assert(!memcmp(&reference,&world,sizeof world));indices();
    }
    assert(admissions>Y_FURNITURE_ACTIVE);
    printf("YARD_PENDING_PRIORITY_PASS 80 whole-world admission/physics comparisons; %u admissions preserve exact priority, holds and finite state\n",admissions);
    /* Start with only one pending bay. The first admitted piece evicts a
       motion into a previously empty bay, which must immediately compete
       in this same pass rather than disappear from the temporary index. */
    begin();unsigned keys[Y_FURNITURE_ACTIVE+1];int count=0;
    for(int bay=0;bay<world.bridge&&count<Y_FURNITURE_ACTIVE+1;bay++){
        const YFurnitureRecipe *q=recipe(&world,bay);if(!q)continue;
        for(int slot=0;slot<q->count&&count<Y_FURNITURE_ACTIVE+1;slot++)keys[count++]=(unsigned)(bay*Y_FURNITURE_SLOTS+slot);
    }
    assert(count==Y_FURNITURE_ACTIVE+1);
    world.eye=(Vec){0,2,0};world.aim=(Vec){0,0,1};world.target=world.hook=-1;
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++){
        unsigned id=keys[i];yard_furniture_throw(&world,(int)(id/Y_FURNITURE_SLOTS),(int)(id%Y_FURNITURE_SLOTS),(Vec){0});
        YardFurnitureState *s=&world.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
        YardFurnitureMotion *m=world.furnitureMotion+s->support-1;m->p=(Vec){0,12,i?-200:-1000};m->priority=1;m->recent=0;
    }
    unsigned incoming=keys[Y_FURNITURE_ACTIVE],first=keys[0];assert(incoming/Y_FURNITURE_SLOTS!=first/Y_FURNITURE_SLOTS);
    world.furnitureTick=120;priority_changed(&world);
    release_one(&world,(int)(incoming/Y_FURNITURE_SLOTS),(int)(incoming%Y_FURNITURE_SLOTS),(Vec){0});
    assert(world.furniturePendingCount==1&&!world.furniturePending[first/Y_FURNITURE_SLOTS]);
    memcpy(&reference,&world,sizeof world);
    yard_furniture_begin_tick(&world);yard_furniture_begin_tick(&reference);
    reference_admit_pending(&reference);admit_pending(&world);
    assert(!memcmp(&reference,&world,sizeof world)&&world.furnitureAdmissions>1);indices();
    printf("YARD_PENDING_BAY_REFRESH_PASS %u admissions include a newly deferred bay in the same ordered pass\n",world.furnitureAdmissions);
}
static void reference_dependency_work(Yard *y){
    int current=y->interior;
    if(current>=0&&current<y->count&&y->furnitureDirty[current]){dependencies(y,current);y->furnitureDependencyWork++;}
    int start=y->furnitureDependencyCursor;
    for(int n=0;n<y->count&&y->furnitureDependencyWork<Y_FURNITURE_DEPEND;n++){
        int bay=(start+n)%y->count;
        if(!y->furnitureDirty[bay])continue;
        dependencies(y,bay);y->furnitureDependencyWork++;y->furnitureDependencyCursor=(bay+1)%y->count;
    }
}
static void dependency_cursor_parity(void){
    static Yard reference;begin();
    for(int round=0;round<48;round++){
        for(int bay=0;bay<world.count;bay++)world.furnitureDirty[bay]=(uint8_t)(round%3!=0&&((bay+round)%17==0||round%3==2));
        world.furnitureDependencyWork=0;world.furnitureDependencyCursor=(round*47)%(2*world.count+1);
        world.interior=round&1?round%world.count:-1;
        memcpy(&reference,&world,sizeof world);reference_dependency_work(&reference);dependency_work(&world);
        assert(!memcmp(&reference,&world,sizeof world));
    }
    world.count=0;world.interior=-1;memcpy(&reference,&world,sizeof world);
    reference_dependency_work(&reference);dependency_work(&world);assert(!memcmp(&reference,&world,sizeof world));
    puts("YARD_DEPENDENCY_CURSOR_PASS 49 exact whole-world comparisons across empty, sparse, dense and wrapped scans");
}
static void check_furniture_grid(float v){
    volatile float quotient=v/5;
    assert(furniture_cell(v)==(int)floorf(quotient));
    assert(rest_q6(v)==(int64_t)(v*64));
}
static void furniture_grid_parity(void){
    unsigned checks=0;
    /* Both sides of each local bucket boundary, plus the wider switch
       points and subnormals where division can underflow to signed zero. */
    for(int cell=-65536;cell<=65536;cell++){
        float at=(float)cell*5;
        check_furniture_grid(nextafterf(at,-INFINITY));
        check_furniture_grid(at);
        check_furniture_grid(nextafterf(at,INFINITY));checks+=3;
    }
    uint32_t seed=UINT32_C(0x207db6c7);
    for(unsigned exponent=0;exponent<160;exponent++)for(unsigned i=0;i<4096;i++){
        seed=seed*1664525u+1013904223u;
        uint32_t bits=(seed&0x807fffffu)|(exponent<<23);float value;
        memcpy(&value,&bits,sizeof value);
        check_furniture_grid(value);checks++;
    }
    const uint32_t edges[]={0,1,2,3,4,5,0x02000000u,0x4b800000u,0x4c000000u};
    for(unsigned i=0;i<sizeof edges/sizeof edges[0];i++)for(unsigned sign=0;sign<2;sign++){
        uint32_t bits=edges[i]|(sign<<31);float at;memcpy(&at,&bits,sizeof at);
        check_furniture_grid(nextafterf(at,-INFINITY));
        check_furniture_grid(at);
        check_furniture_grid(nextafterf(at,INFINITY));checks+=3;
    }
    printf("YARD_FURNITURE_GRID_PASS %u exact 5 m cells and Q6 coordinates, including negative boundaries and underflow\n",checks);
}
static void fragment_cell_parity(void){
    unsigned checks=0;
    for(int cell=-65536;cell<=65536;cell++){
        float at=(float)cell*YF_CELL;
        float values[]={nextafterf(at,-INFINITY),at,nextafterf(at,INFINITY)};
        for(unsigned i=0;i<sizeof values/sizeof values[0];i++){
            volatile float quotient=values[i]/YF_CELL;
            assert(yf_cell(values[i])==(int)floorf(quotient));checks++;
        }
    }
    uint32_t seed=UINT32_C(0xa11c5ed3);
    for(unsigned exponent=0;exponent<162;exponent++)for(unsigned i=0;i<4096;i++){
        seed=seed*UINT32_C(1664525)+UINT32_C(1013904223);
        uint32_t bits=(seed&UINT32_C(0x807fffff))|(exponent<<23);float value;
        memcpy(&value,&bits,sizeof value);volatile float quotient=value/YF_CELL;
        assert(yf_cell(value)==(int)floorf(quotient));checks++;
    }
    /* The division can round tiny negative subnormals to signed zero;
       these use the original fallback instead of a blanket negative -1. */
    for(uint32_t tiny=0;tiny<=40;tiny++)for(unsigned sign=0;sign<2;sign++){
        uint32_t bits=tiny|(sign<<31);float value;memcpy(&value,&bits,sizeof value);
        volatile float quotient=value/YF_CELL;assert(yf_cell(value)==(int)floorf(quotient));checks++;
    }
    float boundary[]={-34359738368.f,nextafterf(34359738368.f,0),0,-0.f};
    for(unsigned i=0;i<sizeof boundary/sizeof boundary[0];i++){
        volatile float quotient=boundary[i]/YF_CELL;
        assert(yf_cell(boundary[i])==(int)floorf(quotient));checks++;
    }
    printf("YARD_FRAGMENT_CELL_PASS %u exact signed grid boundaries, exponent ranges and underflow cases\n",checks);
}
static Vec reference_anchor(const Facade *g,int bay){
    int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
    return (Vec){g->x+(g->side?0:3*(col-(g->width-1)*.5f)),row*3+1.5f,
        g->z+(g->side?3*(col-(g->width-1)*.5f):0)};
}
static void authored_anchor_parity(void){
    static const float origins[]={0,-0.f,1.25f,-1.25f,96,96000,-983040};
    unsigned checks=0;
    for(int width=1;width<=7;width++)for(int row=0;row<12;row++)for(int col=0;col<width;col++)
        for(int side=-1;side<=1;side++)for(unsigned i=0;i<sizeof origins/sizeof origins[0];i++){
            Facade g={.x=origins[i],.z=origins[(i+3)%7],.width=width,.side=side,.first=13};
            int bay=g.first+row*width+col;
            /* Repeated calls exercise hits; each subsequent change isolates
               an input that must invalidate or preserve the exact key. */
            for(int change=0;change<8;change++){
                if(change==2)g.x=nextafterf(g.x,INFINITY);
                if(change==3)g.z=nextafterf(g.z,-INFINITY);
                if(change==4)bay++;
                if(change==5)g.first++;
                if(change==6)g.width++;
                if(change==7)g.side=!g.side;
                Vec expected=reference_anchor(&g,bay),actual=authored_anchor(&g,bay);
                assert(!memcmp(&expected,&actual,sizeof actual));checks++;
            }
        }
    printf("YARD_AUTHORED_ANCHOR_PASS %u byte-exact cache hit/key-mutation cases including signed zero\n",checks);
}
static const YFurnitureRecipe *reference_recipe(const Yard *y,int bay){
    if((unsigned)bay>=(unsigned)y->count||y->body[bay].group<0)return NULL;
    const Facade *g=y->building+y->body[bay].group;if(g->width<=0)return NULL;
    int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
    if(col<0||col>=7||row<0)return NULL;
    if(row>11)row=11;
    for(unsigned i=0;i<sizeof furnitureLayouts/sizeof *furnitureLayouts;i++){
        const YFurnitureLayout *l=furnitureLayouts+i;
        if(l->plan==g->plan&&l->width==g->width&&l->depth==(int)g->depth)
            return furnitureRecipes+l->recipe[(row*7+col)*2+(bay+g->width>=g->end)];
    }
    return NULL;
}
static void recipe_lookup_parity(void){
    memset(&world,0,sizeof world);world.count=Y_BODIES;
    unsigned checks=0;
    for(unsigned layout=0;layout<sizeof furnitureLayouts/sizeof *furnitureLayouts;layout++){
        const YFurnitureLayout *l=furnitureLayouts+layout;
        for(int row=0;row<16;row++)for(int col=0;col<l->width;col++){
            int bay=100+row*l->width+col;
            Facade original={.first=100,.end=bay+l->width+1,.width=l->width,.depth=l->depth,.plan=l->plan};
            for(int change=0;change<15;change++){
                Facade *g=world.building;*g=original;world.body[bay].group=0;
                switch(change){
                    case 2:g->first++;break;
                    case 3:g->width++;break;
                    case 4:g->plan++;break;
                    case 5:g->depth+=.5f;break;
                    case 6:g->depth+=1;break;
                    case 7:g->end=bay+g->width;break;
                    case 8:g->first=bay+1;break;
                    case 9:g->first=bay+g->width;break;
                    case 10:g->depth=-0.f;break;
                    case 11:g->width=0;break;
                    case 12:world.body[bay].group=-1;break;
                    case 13:world.count=bay;break;
                    case 14:world.building[1]=*g;world.body[bay].group=1;break;
                }
                /* First lookup visits the changed key; the second must
                   retain the same identity on a hit, including NULL. */
                const YFurnitureRecipe *expected=reference_recipe(&world,bay);
                assert(recipe(&world,bay)==expected);assert(recipe(&world,bay)==expected);checks+=2;
                world.count=Y_BODIES;world.body[bay].group=0;*g=original;
                expected=reference_recipe(&world,bay);
                assert(recipe(&world,bay)==expected);checks++;
            }
        }
    }
    assert(!recipe(&world,-1)&&!recipe(&world,Y_BODIES));
    printf("YARD_RECIPE_LOOKUP_PASS %u exact authored, clamped-row, top-floor, changed-key and live-owner guard cases\n",checks+2);
}
static Vec reference_furniture_bounds(const YardFurnishing *f){
    if(!f->roll&&!f->tilt)return f->r;
    float cr=fabsf(cosf(f->roll)),sr=fabsf(sinf(f->roll)),ct=fabsf(cosf(f->tilt)),st=fabsf(sinf(f->tilt));
    float y=sr*f->r.x+cr*f->r.y;
    return (Vec){cr*f->r.x+sr*f->r.y,ct*y+st*f->r.z,st*y+ct*f->r.z};
}
static void furniture_bounds_angles_parity(void){
    static const float angles[]={0,-0.f,1.e-8f,-1.e-8f,.17f,-.31f,1.5707963268f,-1.5707963268f,
        3.1415926536f,-3.1415926536f,6.283185307f,100000};
    unsigned checks=0;
    for(unsigned a=0;a<sizeof angles/sizeof *angles;a++)for(unsigned b=0;b<sizeof angles/sizeof *angles;b++){
        YardFurnishing f={.roll=angles[a],.tilt=angles[b]};
        for(unsigned part=0;part<sizeof furnitureParts/sizeof *furnitureParts;part+=13){
            const YFurniturePart *p=furnitureParts+part;
            f.r=(Vec){p->r[0]/512.f,p->r[1]/512.f,p->r[2]/512.f};
            Vec expected=reference_furniture_bounds(&f),actual=furniture_bounds_uncached(&f);
            assert(!memcmp(&expected,&actual,sizeof actual));checks++;
            /* Reusing dimensions with either adjacent angle must invalidate
               the coefficient key, then restoring it must reproduce it. */
            YardFurnishing changed=f;changed.roll=nextafterf(f.roll,INFINITY);
            expected=reference_furniture_bounds(&changed);actual=furniture_bounds_uncached(&changed);
            assert(!memcmp(&expected,&actual,sizeof actual));checks++;
            changed=f;changed.tilt=nextafterf(f.tilt,-INFINITY);
            expected=reference_furniture_bounds(&changed);actual=furniture_bounds_uncached(&changed);
            assert(!memcmp(&expected,&actual,sizeof actual));checks++;
            expected=reference_furniture_bounds(&f);actual=furniture_bounds_uncached(&f);
            assert(!memcmp(&expected,&actual,sizeof actual));checks++;
        }
    }
    printf("YARD_FURNITURE_ANGLES_PASS %u byte-exact dimensions, shared/adjacent angles, signed-zero and quadrant cases\n",checks);
}
static void furniture_bounds_cache_parity(void){
    static const float angles[]={0,-0.f,.17f,-.31f,1.5707963268f,-3.1415926536f,6.283185307f,100000};
    unsigned checks=0;
    for(unsigned bucket=0;bucket<1024;bucket++)for(unsigned change=0;change<8;change++){
        YardFurnishing original={.owner=bucket/Y_FURNITURE_SLOTS,.slot=bucket%Y_FURNITURE_SLOTS,
            .r={.125f+(bucket%7)*.25f,.25f+(bucket%5)*.125f,.375f+(bucket%11)*.125f},
            .roll=angles[bucket%8],.tilt=angles[(bucket/8)%8]};
        YardFurnishing sequence[6]={original,original,original,original,original,original};
        /* These identities collided in the old 512-slot table, while a
           +1024 identity still replaces the same entry. Equal raw geometry
           may share its result; different dimensions/angles never may. */
        unsigned id=bucket+512;sequence[1].owner=id/Y_FURNITURE_SLOTS;sequence[1].slot=id%Y_FURNITURE_SLOTS;
        id=bucket+1024;sequence[2].owner=id/Y_FURNITURE_SLOTS;sequence[2].slot=id%Y_FURNITURE_SLOTS;
        sequence[2].r.y+=.125f;sequence[2].tilt=nextafterf(original.tilt,INFINITY);
        /* Reuse the original finite identity after a collision, then edit
           each key field in place, including adjacent and signed-zero
           angles. The final two queries test restoration and an exact hit. */
        switch(change){
            case 0:sequence[3].r.x=nextafterf(original.r.x,INFINITY);break;
            case 1:sequence[3].r.y=nextafterf(original.r.y,INFINITY);break;
            case 2:sequence[3].r.z=nextafterf(original.r.z,INFINITY);break;
            case 3:sequence[3].roll=nextafterf(original.roll,INFINITY);break;
            case 4:sequence[3].tilt=nextafterf(original.tilt,-INFINITY);break;
            case 5:sequence[3].roll=-0.f;sequence[3].tilt=.17f;break;
            case 6:sequence[3].roll=.17f;sequence[3].tilt=-0.f;break;
            case 7:sequence[3].roll=-0.f;sequence[3].tilt=0.f;break;
        }
        for(unsigned i=0;i<sizeof sequence/sizeof *sequence;i++){
            Vec expected=reference_furniture_bounds(sequence+i),actual=yard_furniture_bounds(sequence+i);
            assert(!memcmp(&expected,&actual,sizeof actual));checks++;
        }
    }
    printf("YARD_FURNITURE_BOUNDS_CACHE_PASS %u byte-exact old/new collisions, identity reuse, key mutations and repeated hits\n",checks);
}
/* Original unfiltered fragment step retained for differential testing. */
static unsigned fragment_reference_candidates,fragment_reference_rejections,fragment_reference_contacts;
static void reference_fragment_step(YFragmentPool *p,Vec eye,float dt,const void *world,
    float (*floor_at)(const void *,Vec,Vec,float,int *),int (*support_alive)(const void *,unsigned)){
    p->focus=eye;p->clock++;p->admissionValid=0;
    int awake=0;
    for(int i=0;i<p->count;i++){
        YFragment *f=p->body+i;if(f->state==3)continue;
        float dx=f->p.x-eye.x,dz=f->p.z-eye.z;if(dx*dx+dz*dz>96*96)continue;
        if(f->support&&support_alive&&!support_alive(world,f->support)){
            f->state=1;f->quiet=0;f->support=0;f->recent=p->clock;
        }
        awake+=f->state==1;
    }
    /* Static rubble needs only support validity. It performs no bounds,
       floor, spatial-hash or pair work until an actual local wake. */
    if(!awake)return;
    int16_t head[YF_BINS]={0},next[YF_CAP];Vec bounds[YF_CAP],starts[YF_CAP];
    uint8_t advanced[YF_CAP]={0},quietBefore[YF_CAP];int cellX[YF_CAP],cellZ[YF_CAP];
    for(int i=0;i<p->count;i++){
        YFragment *f=p->body+i;if(f->state==3)continue;
        float dx=f->p.x-eye.x,dz=f->p.z-eye.z;
        if(dx*dx+dz*dz>96*96)continue;
        Vec extent=yf_cached_bounds(p,i);
        if(yf_active(f,eye)){
            starts[i]=f->p;advanced[i]=1;quietBefore[i]=f->quiet;
            float previous=f->p.y-extent.y;
            f->v.y-=20*dt;f->p.x+=f->v.x*dt;f->p.y+=f->v.y*dt;f->p.z+=f->v.z*dt;
            f->roll+=f->wr*dt;f->tilt+=f->wt*dt;
            if(f->wr||f->wt)extent=yf_cached_bounds(p,i);
            if(f->v.y<0){
                float h=extent.y;int support=0;
                float ground=floor_at?floor_at(world,f->p,extent,previous+.035f,&support):0;f->support=(uint16_t)support;
                if(f->p.y<ground+h){
                    f->p.y=ground+h;float speed=fabsf(f->v.y);
                    f->v.y=f->v.y<-2.5f?speed*f->bounce:0;
                    float drag=f->v.y>0?.63f:yf_clamp(1-9*dt,0,1);
                    f->v.x*=drag;f->v.z*=drag;f->wr*=drag;f->wt*=drag;
                }
            }
        }
        bounds[i]=extent;
        int x=yf_cell(f->p.x),z=yf_cell(f->p.z),checked=0,moved=0;
        for(int dz0=-1;dz0<=1&&checked<20;dz0++)for(int dx0=-1;dx0<=1&&checked<20;dx0++){
            int cx=x+dx0,cz=z+dz0;
            for(int j=head[yf_hash(cx,cz)];j&&checked<20;j=next[j-1]){
                YFragment *b=p->body+j-1;
                if(cellX[j-1]!=cx||cellZ[j-1]!=cz)continue;
                fragment_reference_candidates++;
                YFPairBounds qa,qb;yf_pair_bounds(&qa,f->p,extent);yf_pair_bounds(&qb,b->p,bounds[j-1]);
                fragment_reference_rejections+=!yf_pair_near(&qa,&qb);
                if(yf_pair_extents(f,b,extent,bounds[j-1])){
                    fragment_reference_contacts++;
                    f->recent=b->recent=p->clock;
                    cellX[j-1]=yf_cell(b->p.x);cellZ[j-1]=yf_cell(b->p.z);moved=1;
                }
                checked++;
            }
        }
        cellX[i]=moved?yf_cell(f->p.x):x;cellZ[i]=moved?yf_cell(f->p.z):z;
        int bucket=yf_hash(x,z);next[i]=head[bucket];head[bucket]=(int16_t)(i+1);
    }
    for(int i=0;i<p->count;i++)if(advanced[i]){
        YFragment *f=p->body+i;if(f->state!=1)continue;
        float dx=f->p.x-starts[i].x,dy=f->p.y-starts[i].y,dz=f->p.z-starts[i].z;
        float energy=f->v.x*f->v.x+f->v.z*f->v.z+f->wr*f->wr+f->wt*f->wt;
        if(energy<.045f&&fabsf(f->v.y)<.75f&&dx*dx+dy*dy+dz*dz<.000625f){
            f->quiet=(uint8_t)(quietBefore[i]+1);
            if(f->quiet>=8){f->state=2;f->v=(Vec){0};f->wr=f->wt=0;}
        }else f->quiet=0;
    }
}

static void fragment_pair_filter_parity(void){
    static YFragmentPool reference,filtered;
    unsigned comparisons=0,wakes=0;
    /* More than twenty same-cell sleepers separate the moving part from
       an early overlapping sleeper. Rejected candidates still consume the
       original limit, so this deliberately unreachable contact stays out. */
    memset(&reference,0,sizeof reference);yf_focus(&reference,(Vec){0,10,0},(Vec){0,0,1});
    for(int i=0;i<23;i++){
        Vec p=i==0?(Vec){1,10,1}:i==22?(Vec){.8f,10,1}:(Vec){12,10,12};
        int at=yf_spawn(&reference,p,(Vec){.1f,.1f,.1f},(Vec){0},YM_WOOD,0,(Vec){0});assert(at==i);
        reference.body[i].state=i==22?1:2;reference.body[i].v=(Vec){i==22?4:0,0,0};
        reference.body[i].wr=reference.body[i].wt=0;
    }
    memcpy(&filtered,&reference,sizeof filtered);
    reference_fragment_step(&reference,(Vec){0,10,0},1.f/60,NULL,street,NULL);
    yf_step_supported(&filtered,(Vec){0,10,0},1.f/60,NULL,street,NULL);
    assert(!memcmp(&reference,&filtered,sizeof filtered)&&filtered.body[0].state==2);comparisons++;
    static const float origins[]={0,15.9921875f,-16.0078125f,65535.96875f,-65535.96875f,1000000,-1000000};
    for(unsigned round=0;round<28;round++){
        memset(&reference,0,sizeof reference);
        Vec eye={origins[round%7],2,origins[(round+3)%7]};
        yf_focus(&reference,eye,(Vec){0,0,1});
        for(int i=0;i<32;i++){
            Vec p={eye.x+(i%8)*.38f,1+(i%3)*.13f,eye.z+(i/8)*.38f};
            Vec r={.15f+(i%5)*.07f,.16f+(i%3)*.09f,.17f+(i%4)*.08f};
            if(i==7)r=(Vec){6.5f,.07f,.08f};
            Vec v={(i%3-1)*4.f,(i%4)*.3f,(i%5-2)*1.5f};
            int at=yf_spawn(&reference,p,r,v,i%7,(uint32_t)i,(Vec){.2f,.1f,.3f});assert(at==i);
            YFragment *f=reference.body+i;
            f->state=i%11==0?3:i%2==0?2:1;f->quiet=f->state==2?8:0;
            f->roll=(i%4-2)*.17f;f->tilt=(i%3-1)*.11f;
            if(f->state!=1){f->v=(Vec){0};f->wr=f->wt=0;}
        }
        memcpy(&filtered,&reference,sizeof filtered);
        for(int tick=0;tick<120;tick++){
            if(tick%17==0){
                int at=(tick*7+(int)round)%32;Vec v={7,2,-4};
                yf_wake(&reference,at,v);yf_wake(&filtered,at,v);
            }
            uint8_t states[32];for(int i=0;i<32;i++)states[i]=reference.body[i].state;
            unsigned before=fragment_floor_calls;
            reference_fragment_step(&reference,eye,1.f/60,NULL,street,NULL);
            unsigned expected=fragment_floor_calls-before;before=fragment_floor_calls;
            yf_step_supported(&filtered,eye,1.f/60,NULL,street,NULL);
            assert(fragment_floor_calls-before==expected);
            if(memcmp(&reference,&filtered,sizeof filtered)){
                fprintf(stderr,"fragment filter mismatch round=%u tick=%d\n",round,tick);assert(0);
            }
            for(int i=0;i<32;i++)wakes+=states[i]==2&&filtered.body[i].state==1;
            comparisons++;
        }
    }
    assert(fragment_reference_contacts>100&&fragment_reference_rejections>1000&&wakes>10);
    printf("YARD_FRAGMENT_FILTER_PASS %u byte-exact pool steps; %u original candidates, %u conservative rejections, %u contacts, %u late wakes; original20-candidate limit\n",
        comparisons,fragment_reference_candidates,fragment_reference_rejections,fragment_reference_contacts,wakes);
}

int main(void){
    release_spike();pressure_and_priority();support_wake();roof_support_wake();fragments_sleep();wide_fragment_pair();fragment_admission_parity();
    pair_motion_parity();pair_bounds_mutation();authored_q9_parity();collider_decode_parity();pending_priority_parity();dependency_cursor_parity();
    furniture_grid_parity();fragment_cell_parity();authored_anchor_parity();recipe_lookup_parity();furniture_bounds_angles_parity();fragment_pair_filter_parity();
    admission_memo_parity();furniture_bounds_cache_parity();
    printf("YARD_BUDGET_PASS state_bytes=%zu\n",sizeof world);return 0;
}
