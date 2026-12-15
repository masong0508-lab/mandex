/* Defer only reciprocal preparation; preserve the old ordered contact
   traversal, responses and finite emissions byte for byte. The oracle is
   frozen from a650cc8e9781afcb2c787bde8862787645a71815 and calls the real
   production helpers. Returning early, reordering equal hits, recomputing
   per bay or skipping a response must fail these behavioral/work checks. */
#include "yard.c"
#include <assert.h>
#include <stdio.h>

typedef struct {
    unsigned reciprocals,slabs,bayChecks,members,damage,emissions;
} ContactWork;
static ContactWork *measuring;
void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *function,void *caller){
    (void)caller;
    if(!measuring)return;
    if(function==(void *)reciprocal)measuring->reciprocals++;
    else if(function==(void *)slab)measuring->slabs++;
    else if(function==(void *)support_body_intersects)measuring->bayChecks++;
    else if(function==(void *)navigation_member)measuring->members++;
    else if(function==(void *)damage_construction)measuring->damage++;
    else if(function==(void *)emit_member_part)measuring->emissions++;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *function,void *caller){
    (void)function;(void)caller;
}
typedef struct {
    unsigned eligible,bays,contacts;
    int owner,member,part,fractured;
    float time;
} ContactObservation;
static ContactObservation observed;

/* The only additions to the pre-change solver below are test-local
   observations. In particular its reciprocal evaluation remains eager. */
static void eager_fragment_structure_contact(Yard *y,int index,float dt){
    YFragment *f=y->fragments.body+index;
    if(!yf_active(f,y->eye))return;
    float speedSquared=f->v.x*f->v.x+f->v.y*f->v.y+f->v.z*f->v.z;
    if(speedSquared<.0001f)return;
    observed.eligible=1;
    Vec inverse={reciprocal(f->v.x),reciprocal(f->v.y),reciprocal(f->v.z)};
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
            observed.bays++;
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
                    observed.contacts++;
                    owner=i;member=slot;layer=part;surface=m;normal=n;best=lo;closing=speed;
                }
            }
        }
    }
    observed.owner=owner;observed.member=member;observed.part=layer;observed.time=best;
    if(owner<0)return;
    Vec incoming=f->v;float load=closing*closing/(f->invMass*920);
    /* Keep the impacting identity pinned while breaking the struck part:
       the emitted body must never recycle the object still in contact. */
    f->state=3;
    /* Gentle rubble still collides. Only energetic closing motion can
       fracture the surviving surface. */
    int broken=closing>=6?damage_construction(y,y->body+owner,member,layer,&surface,load,incoming):0;
    observed.fractured=broken;
    f->state=1;f->quiet=0;f->recent=y->fragments.clock;
    if(broken){f->v.x*=.72f;f->v.y*=.72f;f->v.z*=.72f;return;}
    f->p=start;advance(&f->p,incoming,fmaxf(0,best-.0001f));
    advance(&f->v,normal,-closing*(1+f->bounce));
}

static Yard initial,expected,actual;
static unsigned cases,eligibleCases,rejectedCases,contactCases,fractures;
static unsigned oldReciprocals,newReciprocals,workFailures,oneBay,manyBays;
static ContactWork oldWork,newWork;
static const float step=1.f/60;

static void scope(Yard *y,int indexed){
    /* Test isolation only: no production cache or geometry is substituted.
       Both solvers start with identical cold cache conditions. */
    supportWorld.owner=NULL;navigationWorld.owner=NULL;
    memset(navigationBodies,0,sizeof navigationBodies);
    memset(navigationMembers,0,sizeof navigationMembers);
    memset(navigationLots,0,sizeof navigationLots);
    navigationLast=navigationNext=0;
    if(indexed)support_begin(y);
}
static ContactObservation compare(const char *name,int fragment,float dt,int indexed){
    memcpy(&expected,&initial,sizeof expected);memcpy(&actual,&initial,sizeof actual);
    observed=(ContactObservation){.owner=-1,.member=-1,.part=-1};
    oldWork=(ContactWork){0};newWork=(ContactWork){0};
    scope(&expected,indexed);measuring=&oldWork;
    eager_fragment_structure_contact(&expected,fragment,dt);measuring=NULL;
    ContactObservation result=observed;
    scope(&actual,indexed);measuring=&newWork;
    fragment_structure_contact(&actual,fragment,dt);measuring=NULL;
    supportWorld.owner=NULL;
    if(memcmp(&expected,&actual,sizeof actual)){
        const unsigned char *a=(const unsigned char *)&actual,*e=(const unsigned char *)&expected;
        size_t byte=0;while(byte<sizeof actual&&a[byte]==e[byte])byte++;
        fprintf(stderr,"fragment contact state mismatch %s indexed%d case%u byte%zu actual%u expected%u\n",
            name,indexed,cases,byte,a[byte],e[byte]);
        assert(0);
    }
    assert(oldWork.reciprocals==(result.eligible?3u:0u));
    assert(oldWork.slabs==newWork.slabs&&oldWork.bayChecks==newWork.bayChecks&&
        oldWork.members==newWork.members&&oldWork.damage==newWork.damage&&oldWork.emissions==newWork.emissions);
    unsigned wanted=result.bays?3u:0u;
    if(newWork.reciprocals!=wanted){
        if(workFailures<8)fprintf(stderr,
            "fragment contact reciprocal work %s indexed%d: eager%u actual%u expected%u surviving_bays%u\n",
            name,indexed,oldWork.reciprocals,newWork.reciprocals,wanted,result.bays);
        workFailures++;
    }
    cases++;eligibleCases+=result.eligible;rejectedCases+=result.eligible&&!result.bays;
    oneBay+=result.bays==1;manyBays+=result.bays>1;
    contactCases+=result.owner>=0;fractures+=result.fractured!=0;
    oldReciprocals+=oldWork.reciprocals;newReciprocals+=newWork.reciprocals;
    return result;
}
static ContactObservation compare_both(const char *name,int fragment,float dt){
    ContactObservation result={0};
    for(int indexed=0;indexed<2;indexed++)result=compare(name,fragment,dt,indexed);
    return result;
}
static void fixture(int plan,int side,int width,int floors,float x,float z){
    memset(&initial,0,sizeof initial);
    YardPlan recipe=yard_plan(plan);
    initial.count=initial.homeCount=initial.bridge=width*floors;initial.buildingCount=1;
    Facade *g=initial.building;
    *g=(Facade){.first=0,.end=initial.count,.width=width,.standing=floors,
        .x=x,.z=z,.plan=plan,.depth=recipe.depth,.front=1,.side=side};
    for(int i=0;i<initial.count;i++){
        float across=3*(i%width-(width-1)*.5f);
        initial.body[i]=(Piece){.kind=Y_ROOM,.state=Y_FIXED,.group=0,.material=YM_BRICK,
            .p={x+(side?0:across),1.5f+3*(i/width),z+(side?across:0)},
            .r=side?(Vec){recipe.depth*.5f,1.5f,1.495f}:(Vec){1.495f,1.5f,recipe.depth*.5f}};
    }
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++)initial.furnitureMotion[i].owner=UINT16_MAX;
    initial.held=initial.hook=initial.target=initial.heldPart=initial.hookPart=initial.targetPart=-1;
    initial.heldFragment=initial.hookFragment=initial.targetFragment=-1;
    initial.hookMember=initial.hookLayer=initial.targetMember=initial.targetLayer=-1;
    initial.interior=-1;initial.seed=0x719a08b3u;initial.time=17.25f;initial.furnitureTick=1035;
    initial.score=213;initial.events=0x205;initial.progress=0x35;initial.pull=.43f;
    initial.campaignKit=5;initial.hubLevels=117;initial.story=1;
    initial.townJournal[0]=0x91;initial.townJournal[Y_TOWN_BYTES-1]=0x6b;
    initial.eye=(Vec){x,1.86f,z};initial.aim=(Vec){0,0,1};
    initial.fragments.clock=113;yf_focus(&initial.fragments,initial.eye,initial.aim);
}
static int fragment(Vec position,Vec velocity){
    int index=yf_spawn(&initial.fragments,position,(Vec){.04f,.04f,.04f},velocity,YM_STONE,0x817263,(Vec){0});
    assert(index>=0);
    YFragment *f=initial.fragments.body+index;
    f->v=velocity;f->invMass=1;f->wr=f->wt=0;f->born=initial.fragments.clock-20;
    initial.eye=position;yf_focus(&initial.fragments,initial.eye,initial.aim);
    return index;
}
static void isolate(int bay,int slot){
    for(int i=0;i<initial.count;i++)if(i!=bay)initial.body[i].state=Y_SPENT;
    initial.body[bay].broken=((1u<<Y_MEMBER_COUNT)-1u)&~(1u<<slot);
}
static int strike(int bay,int slot,int part,float speed){
    const Piece *b=initial.body+bay;YardMember m;
    assert(yard_construction_part(initial.building+b->group,b,bay,slot,part,&m));
    Vec radius=yard_construction_bounds(&m),start=m.p,velocity={.125f,.25f,-.375f};
    int axis=slot==15?1:m.r.x<m.r.z?0:2;
    float sign=axis==1?1:(axis==0?m.p.x-b->p.x:m.p.z-b->p.z)<0?-1:1;
    float gap=speed*step*.15f;
    if(axis==0){start.x+=sign*(radius.x+.04f+gap);velocity.x=-sign*speed;}
    else if(axis==1){start.y+=radius.y+.04f+gap;velocity.y=-speed;}
    else {start.z+=sign*(radius.z+.04f+gap);velocity.z=-sign*speed;}
    advance(&start,velocity,step);
    return fragment(start,velocity);
}

static void rejected_sweeps(void){
    /* All three finite velocity components are nonzero: eliminating
       these function entries also eliminates three real divisions. */
    static const char *names[]={"empty","destroyed lot","no fixed bay","distant lot","distant bay","above rows","below rows","invalid width"};
    for(unsigned mode=0;mode<sizeof names/sizeof *names;mode++){
        fixture(YP_COTTAGE,0,1,1,0,0);
        Vec position={0,1.5f,0},velocity={1.25f,-2.5f,3.75f};
        if(mode==0)initial.buildingCount=0;
        if(mode==1)initial.building[0].standing=0;
        if(mode==2)initial.body[0].state=Y_FALL;
        if(mode==3){initial.building[0].x=400;initial.body[0].p.x=400;}
        if(mode==4)position.x=7.5f;
        if(mode==5)position.y=150;
        if(mode==6)position.y=-20;
        if(mode==7)initial.building[0].width=0;
        int index=fragment(position,velocity);
        ContactObservation result=compare_both(names[mode],index,step);
        assert(result.eligible&&!result.bays&&result.owner<0&&oldWork.reciprocals==3);
    }
}
static void surviving_sweeps(void){
    fixture(YP_COTTAGE,0,1,1,0,0);initial.body[0].broken=(1u<<Y_MEMBER_COUNT)-1u;
    int index=fragment((Vec){0,1.5f,0},(Vec){1.25f,-2.5f,3.75f});
    ContactObservation result=compare_both("one surviving empty bay",index,step);
    assert(result.bays==1&&result.owner<0&&newWork.slabs==3);
    fixture(YP_COTTAGE,0,5,1,0,0);
    for(int i=0;i<initial.count;i++)initial.body[i].broken=(1u<<Y_MEMBER_COUNT)-1u;
    index=fragment((Vec){8,1.5f,0},(Vec){960,.25f,.5f});
    result=compare_both("five surviving bays",index,step);
    assert(result.bays==5&&result.owner<0&&newWork.slabs==15);
    fixture(YP_COTTAGE,0,1,1,0,0);
    index=fragment((Vec){0,1.75f,6},(Vec){180,15,180});
    result=compare_both("surviving bay misses slabs",index,step);
    assert(result.bays==1&&result.owner<0&&newWork.slabs==2);
}
static void early_exits(void){
    for(int mode=0;mode<6;mode++){
        fixture(YP_COTTAGE,0,1,1,0,0);
        int index=fragment((Vec){0,1.5f,0},(Vec){1.25f,-2.5f,3.75f});
        YFragment *f=initial.fragments.body+index;
        if(mode<3)f->state=(uint8_t)(mode==0?0:mode==1?2:3);
        if(mode==3)initial.eye.x+=97;
        if(mode==4)f->v=(Vec){0};
        if(mode==5)f->v=(Vec){.001f,-.002f,.003f};
        ContactObservation result=compare_both("ineligible or stationary",index,step);
        assert(!result.eligible&&!result.bays&&!oldWork.reciprocals&&!newWork.reciprocals);
        assert(!memcmp(&initial,&actual,sizeof initial));
    }
    fixture(YP_COTTAGE,0,1,1,0,0);
    int index=fragment((Vec){0,1.5f,0},(Vec){1.25f,-2.5f,3.75f});initial.eye.x-=96;
    ContactObservation result=compare_both("active distance boundary",index,step);
    assert(result.eligible&&result.bays==1);
}
static void owner_age(void){
    for(int wrap=0;wrap<2;wrap++)for(unsigned age=0;age<=6;age++){
        fixture(YP_COTTAGE,0,1,1,0,0);isolate(0,13);
        int index=strike(0,13,0,5);YFragment *f=initial.fragments.body+index;
        initial.fragments.clock=wrap?3:113;f->born=initial.fragments.clock-age;f->owner=0;
        ContactObservation result=compare_both("newborn owner boundary",index,step);
        assert(result.eligible&&result.bays==(age==6?1u:0u));
        assert((result.owner==0)==(age==6));
        if(age<6)assert(!memcmp(&initial.fragments.body[index],&actual.fragments.body[index],sizeof *f));
        else assert(actual.fragments.body[index].v.x<0);
    }
}
static void geometry_matrix(void){
    for(int plan=0;plan<YP_COUNT;plan++)for(int side=-1;side<=1;side++)
        for(int slot=13;slot<=15;slot++)for(int partial=0;partial<2;partial++)for(int energetic=0;energetic<2;energetic++){
            YardPlan recipe=yard_plan(plan);fixture(plan,side,recipe.width,3,13.25f,-21.375f);
            int bay=slot==14?initial.count-1:initial.count-recipe.width;isolate(bay,slot);
            initial.building[0].front=energetic?-1:1;
            Piece *b=initial.body+bay;int part=0;
            if(partial&&yard_construction_wall(slot)){b->layersBroken[slot]=3;part=2;}
            else if(partial&&yard_construction_pitched(initial.building)){b->layersBroken[slot]=1;part=2;}
            else if(partial)b->memberDamage[slot]=173;
            int index=strike(bay,slot,part,energetic?60:5);
            Vec incoming=initial.fragments.body[index].v;
            ContactObservation result=compare_both("wall/roof geometry",index,step);
            assert(result.owner==bay&&result.member==slot);
            assert(result.fractured==energetic);
            if(energetic){
                assert(actual.score>initial.score&&actual.fragments.serial>initial.fragments.serial);
                assert(actual.fragments.body[index].v.x==incoming.x*.72f&&
                    actual.fragments.body[index].v.y==incoming.y*.72f&&actual.fragments.body[index].v.z==incoming.z*.72f);
            }else{
                assert(actual.score==initial.score&&actual.fragments.serial==initial.fragments.serial);
                assert(memcmp(&actual.fragments.body[index].v,&incoming,sizeof incoming));
            }
        }
}
static void contact_order(void){
    for(int nearer=0;nearer<2;nearer++){
        fixture(YP_COTTAGE,0,1,1,0,0);isolate(0,13);
        initial.count=initial.homeCount=initial.bridge=2;initial.buildingCount=2;
        initial.body[1]=initial.body[0];initial.body[1].group=1;
        initial.building[1]=initial.building[0];initial.building[1].first=1;initial.building[1].end=2;
        if(nearer){initial.body[1].p.x-=.15f;initial.building[1].x-=.15f;}
        int index=strike(0,13,0,60);
        ContactObservation result=compare_both(nearer?"nearer later bay":"equal-time bays",index,step);
        assert(result.bays==2&&result.owner==nearer&&result.member==13&&result.part==0&&result.fractured);
        assert(result.contacts==(nearer?2u:1u));
        assert(actual.body[nearer].layersBroken[13]==1&&!actual.body[!nearer].layersBroken[13]);
    }
    fixture(YP_COTTAGE,0,1,1,0,0);isolate(0,13);
    int index=strike(0,13,0,60);
    /* Both exterior skins have the same plane and overlap at their seam;
       the strict equal-time comparison must retain the first child. */
    initial.fragments.body[index].p.z=initial.body[0].p.z;
    ContactObservation result=compare_both("equal-time skin children",index,step);
    assert(result.owner==0&&result.member==13&&result.part==0&&result.fractured);
    assert(actual.body[0].layersBroken[13]==1);
}
static NavigationBounds sweep_query(int index,float dt){
    const YFragment *f=initial.fragments.body+index;Vec mid=f->p,extent=yf_bounds(f);
    advance(&mid,f->v,-dt*.5f);
    Vec sweep={extent.x+fabsf(f->v.x)*dt*.5f,extent.y+fabsf(f->v.y)*dt*.5f,extent.z+fabsf(f->v.z)*dt*.5f};
    return navigation_bounds(mid,sweep);
}
static void range_fallbacks(void){
    static const float origins[]={0,8192,-8192,130900,-130900,180000,-180000};
    for(unsigned n=0;n<sizeof origins/sizeof *origins;n++)for(int side=-1;side<=1;side++){
        fixture(YP_COTTAGE,side,1,1,origins[n],-origins[n]);isolate(0,13);
        int index=strike(0,13,0,5);NavigationBounds q=sweep_query(index,step);int x0,x1,z0,z1;
        assert(navigation_cells(&q,&x0,&x1,&z0,&z1)==(n<5));
        ContactObservation result=compare_both("coordinate range fallback",index,step);
        assert(result.owner==0&&result.member==13&&!result.fractured);
    }
    fixture(YP_COTTAGE,0,1,1,0,0);initial.body[0].broken=(1u<<Y_MEMBER_COUNT)-1u;
    int index=fragment((Vec){0,1.5f,0},(Vec){8400,.25f,.5f});
    NavigationBounds q=sweep_query(index,step);int x0,x1,z0,z1;
    assert(!navigation_cells(&q,&x0,&x1,&z0,&z1));
    ContactObservation result=compare_both("wide sweep fallback",index,step);
    assert(result.bays==1&&result.owner<0);
    fixture(YP_COTTAGE,0,1,1,0,0);initial.building[0].depth=100;initial.body[0].r.z=50;
    initial.body[0].broken=(1u<<Y_MEMBER_COUNT)-1u;
    index=fragment((Vec){0,1.5f,40},(Vec){1.25f,-2.5f,3.75f});
    scope(&initial,1);assert(supportWorld.wide==1);supportWorld.owner=NULL;
    result=compare_both("wide indexed lot",index,step);assert(result.bays==1&&result.owner<0);
}
static void pool_pressure(void){
    for(int mode=0;mode<6;mode++){
        fixture(YP_COTTAGE,0,1,1,0,0);isolate(0,13);
        int index=strike(0,13,0,60);assert(index==0);
        int count=mode==0?1:mode==1?YF_CAP-1:YF_CAP;
        for(int i=1;i<count;i++){
            Vec p={initial.eye.x+30+(i%5),initial.eye.y+2,initial.eye.z+20};
            int next=yf_spawn(&initial.fragments,p,(Vec){.1f,.1f,.1f},(Vec){1,-2,3},YM_WOOD,0,(Vec){0});
            assert(next==i);initial.fragments.body[i].recent=initial.fragments.clock-60;
            if(mode==4)initial.fragments.body[i].state=3;
        }
        if(count>2){
            initial.fragments.body[1].state=3;initial.heldFragment=1;
            initial.heldFragmentSerial=initial.fragments.body[1].serial;
            yf_pin(&initial.fragments,initial.fragments.body[2].serial);
        }
        if(mode==3||mode==5){unsigned least;yf_begin_emission(&initial.fragments);yf_admission_victim(&initial.fragments,&least);}
        if(mode==5){initial.hook=0;initial.hookMember=13;initial.hookLayer=0;}
        ContactObservation result=compare_both("full pool, pins and recycling",index,step);
        assert(result.owner==0&&result.fractured&&actual.body[0].layersBroken[13]==1);
        assert(actual.fragments.count==(mode==0?2:YF_CAP));
        assert(actual.fragments.body[0].serial==initial.fragments.body[0].serial&&actual.fragments.body[0].state==1);
        if(count>2){
            assert(actual.fragments.body[1].serial==initial.fragments.body[1].serial&&actual.fragments.body[1].state==3);
            assert(actual.fragments.body[2].serial==initial.fragments.body[2].serial);
        }
        if(mode==4)assert(actual.fragments.serial==initial.fragments.serial);
        else assert(actual.fragments.serial==initial.fragments.serial+1);
        if(mode==5){
            assert(actual.hook==-1&&actual.hookFragment>2);
            assert(actual.hookFragmentSerial==actual.fragments.pinnedSerial&&
                actual.fragments.body[actual.hookFragment].serial==actual.hookFragmentSerial);
        }
    }
}
static void rebound_sequence(void){
    fixture(YP_COTTAGE,0,1,1,0,0);isolate(0,13);
    int index=strike(0,13,0,5);unsigned hits=0;
    for(int frame=0;frame<12;frame++){
        ContactObservation result=compare_both("integrated rebound sequence",index,step);hits+=result.owner>=0;
        memcpy(&initial,&actual,sizeof initial);
        yf_step_supported(&initial.fragments,initial.eye,step,&initial,fragment_floor,fragment_supported);
    }
    assert(hits&&initial.fragments.body[index].v.x<0&&!initial.body[0].layersBroken[13]);
    /* Nonuniform and near-zero components retain the original slab edge
       handling. This is independent from the all-nonzero work fixtures. */
    static const float components[]={0,-0.0f,.000009f,-.000009f,.00001f,-.00001f};
    for(unsigned n=0;n<sizeof components/sizeof *components;n++){
        fixture(YP_COTTAGE,0,1,1,0,0);isolate(0,13);index=strike(0,13,0,5);
        initial.fragments.body[index].v.y=components[n];initial.fragments.body[index].v.z=-components[n];
        ContactObservation result=compare_both("parallel slab components",index,step);
        assert(result.owner==0&&actual.fragments.body[index].v.x<0);
    }
}
static void populated_world(void){
    memset(&initial,0,sizeof initial);yard_enter_story(&initial,Y_NIGHT,(YardPad){.connected=1});
    int bay=initial.building[1].end-initial.building[1].width;
    int index=strike(bay,13,0,60);
    ContactObservation result=compare_both("authored populated mission fracture",index,step);
    assert(result.owner>=0&&result.fractured&&actual.fragments.serial>initial.fragments.serial);
}
int main(void){
    rejected_sweeps();surviving_sweeps();early_exits();owner_age();geometry_matrix();contact_order();
    range_fallbacks();pool_pressure();rebound_sequence();populated_world();
    assert(rejectedCases>=40&&oneBay>500&&manyBays>=6&&contactCases>500&&fractures>200);
    printf("YARD_FRAGMENT_CONTACT_EXACT_PASS %u full-Yard comparisons; contacts%u fractures%u; eager work%u candidate work%u; eligible%u rejected%u one_bay%u many_bays%u\n",
        cases,contactCases,fractures,oldReciprocals,newReciprocals,eligibleCases,rejectedCases,oneBay,manyBays);fflush(stdout);
    if(workFailures)fprintf(stderr,"YARD_FRAGMENT_CONTACT_WORK_FAIL %u sweeps prepared reciprocals without a surviving bay\n",workFailures);
    assert(!workFailures);
    assert(newReciprocals+3*rejectedCases==oldReciprocals);
    printf("YARD_FRAGMENT_CONTACT_WORK_PASS rejected eligible sweeps3->0; one/many surviving bays3 once; ineligible0; removed%u real reciprocal entries\n",oldReciprocals-newReciprocals);
    return 0;
}
