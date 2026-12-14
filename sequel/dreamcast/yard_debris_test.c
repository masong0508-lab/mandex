/* Exercise production selection and winch paths, including independent
   architectural pieces far from the bay that originally owned them. */
#include "yard.c"
#include <assert.h>
#include <stdio.h>
static Yard world;
static void fresh(void){
    memset(&world,0,sizeof world);
    yard_enter_story(&world,Y_NIGHT,(YardPad){.connected=1});
    world.eye=(Vec){3,1.86f,-33};world.aim=(Vec){0,-1,0};
    yf_focus(&world.fragments,world.eye,world.aim);
}
static void pickup_throw(void){
    fresh();
    yf_spawn(&world.fragments,(Vec){3,.18f,-33},(Vec){.7f,.08f,.5f},(Vec){0},YM_CONCRETE,0xe4d9c6,(Vec){0});
    assert(world.fragments.count==1);
    float hit=trace(&world);
    assert(hit>1.5f&&hit<1.7f); /* the detached panel, not its former bay */
    assert(world.targetFragment==0&&world.target==-1);
    uint32_t serial=world.fragments.body[0].serial;
    for(int i=0;i<5;i++)winch(&world,1.f/60,Y_X,i?0:Y_X);
    assert(world.heldFragment==0&&world.fragments.body[0].state==3);
    for(int i=0;i<YF_CAP+4;i++)yf_spawn(&world.fragments,world.eye,(Vec){.1f,.1f,.1f},(Vec){0},YM_WOOD,0,(Vec){0});
    assert(world.fragments.body[0].serial==serial&&world.fragments.count==YF_CAP);
    world.aim=(Vec){0,0,1};winch(&world,1.f/60,0,0);
    assert(world.heldFragment==-1&&world.fragments.body[0].state==1);
    assert(world.fragments.body[0].serial==serial&&world.fragments.body[0].v.z>27);
}
static void local_wake(void){
    fresh();
    for(int i=0;i<2;i++){
        int k=yf_spawn(&world.fragments,(Vec){3+30.f*i,.18f,-33},(Vec){.7f,.08f,.5f},(Vec){0},YM_WOOD,0,(Vec){0});
        world.fragments.body[k].state=2;
    }
    trace(&world);pulse(&world,1.6f);
    assert(world.fragments.body[0].state==1&&world.fragments.body[0].v.y>0);
    assert(world.fragments.body[1].state==2);
    world.fragments.body[0].state=2;
    int crate=world.homeCount-1;Piece *b=world.body+crate;
    b->kind=Y_CRATE;b->state=Y_LOOSE;b->p=(Vec){2.25f,.18f,-33};b->r=(Vec){.2f,.2f,.2f};b->v=(Vec){5,0,0};
    fragment_body_contacts(&world,(Vec){0});
    assert(world.fragments.body[0].state==1&&world.fragments.body[0].v.x>0);
    assert(world.fragments.body[1].state==2);
}
static void hook_survives_emission(void){
    for(int cached=0;cached<2;cached++){
        fresh();
        int k=yf_spawn(&world.fragments,(Vec){3,.18f,-33},(Vec){.7f,.08f,.5f},(Vec){0},YM_WOOD,0,(Vec){0});
        assert(k==0);trace(&world);
        uint32_t serial=world.fragments.body[k].serial;
        winch(&world,1.f/60,Y_X,Y_X);
        assert(world.hookFragment==k&&world.heldFragment<0);
        if(cached)yf_begin_emission(&world.fragments);
        for(int i=0;i<YF_CAP+4;i++)
            yf_spawn(&world.fragments,world.eye,(Vec){.1f,.1f,.1f},(Vec){0},YM_WOOD,0,(Vec){0});
        assert(world.fragments.count==YF_CAP&&world.fragments.body[k].serial==serial);
        for(int i=0;i<4;i++)winch(&world,1.f/60,Y_X,0);
        assert(world.heldFragment==k&&world.fragments.body[k].state==3);
        winch(&world,1.f/60,0,0);
        if(cached)yf_end_emission(&world.fragments);

        /* Cancelling before catch must release the pin, including a cached
           emission that already ranked the remaining pool. */
        fresh();
        k=yf_spawn(&world.fragments,(Vec){3,.18f,-33},(Vec){.7f,.08f,.5f},(Vec){0},YM_WOOD,0,(Vec){0});
        trace(&world);serial=world.fragments.body[k].serial;
        winch(&world,1.f/60,Y_X,Y_X);
        if(cached)yf_begin_emission(&world.fragments);
        for(int i=0;i<YF_CAP+4;i++)
            yf_spawn(&world.fragments,world.eye,(Vec){.1f,.1f,.1f},(Vec){0},YM_WOOD,0,(Vec){0});
        winch(&world,1.f/60,0,0);
        assert(world.hookFragment<0&&world.heldFragment<0);
        assert(yf_spawn(&world.fragments,world.eye,(Vec){.1f,.1f,.1f},(Vec){0},YM_WOOD,0,(Vec){0})==k);
        assert(world.fragments.body[k].serial!=serial);
        if(cached)yf_end_emission(&world.fragments);
    }
}
static void body_kit_grip(void){
    fresh();world.yaw=0;world.pitch=-1.1f;
    Vec aim={0,sinf(world.pitch),cosf(world.pitch)};
    Vec pos=world.eye;advance(&pos,aim,2);
    int k=yf_spawn(&world.fragments,pos,(Vec){.25f,.08f,.25f},(Vec){0},YM_WOOD,0,(Vec){0});
    assert(k==0&&!world.tools&&!world.unlocked);
    for(int i=0;i<6;i++)yard_update(&world,(YardPad){.connected=1,.keys=Y_X},1);
    assert(world.heldFragment==0&&!world.charging);
    yard_update(&world,(YardPad){.connected=1},1);
    assert(world.heldFragment==-1&&world.fragments.body[0].state==1);
    fresh();world.yaw=0;world.pitch=0;
    yf_spawn(&world.fragments,(Vec){3,1.86f,-20},(Vec){.25f,.08f,.25f},(Vec){0},YM_WOOD,0,(Vec){0});
    yard_update(&world,(YardPad){.connected=1,.keys=Y_X},1);
    assert(world.heldFragment<0&&world.charging);
}
static void finite_layers(void){
    fresh();
    Facade *g=world.building;Piece *b=world.body+g->first;int slot=13,index=g->first;
    YardMember skin,inner,stud;
    assert(yard_construction_count(g,b,index,slot)==8);
    assert(yard_construction_part(g,b,index,slot,0,&skin));
    assert(yard_construction_part(g,b,index,slot,2,&inner));
    assert(yard_construction_part(g,b,index,slot,4,&stud));
    world.eye=skin.p;world.eye.y+=2;yf_focus(&world.fragments,world.eye,(Vec){0,-1,0});
    assert(damage_construction(&world,b,slot,0,&skin,1,(Vec){0,3,2}));
    assert(b->layersBroken[slot]==1&&!(b->broken&(1u<<slot))&&b->state==Y_FIXED);
    assert(yard_construction_part(g,b,index,slot,2,&inner));
    assert(yard_construction_part(g,b,index,slot,4,&stud));
    int count=world.fragments.count;assert(count==1);
    assert(world.fragments.body[0].owner==index&&world.fragments.body[0].member==slot&&world.fragments.body[0].part==0);
    for(int repeat=0;repeat<50;repeat++)assert(!damage_construction(&world,b,slot,0,&skin,5,(Vec){0}));
    assert(world.fragments.count==count);
    assert(!damage_construction(&world,b,slot,2,&inner,1,(Vec){0}));
    assert(!(b->layersBroken[slot]&(1u<<2)));
    assert(!damage_construction(&world,b,slot,4,&stud,1,(Vec){0}));
    for(int part=4;part<=5;part++){
        YardMember bearing;assert(yard_construction_part(g,b,index,slot,part,&bearing));
        damage_construction(&world,b,slot,part,&bearing,5,(Vec){0});
    }
    assert(b->layersBroken[slot]&(1u<<2)); /* lining loses both bearings */
    assert(!(b->layersBroken[slot]&(1u<<1))); /* opposite side retains a stud */
    assert(changed_bay(b));
    for(int part=0;part<YC_PARTS;part++){
        YardMember remaining;
        if(yard_construction_part(g,b,index,slot,part,&remaining))
            damage_construction(&world,b,slot,part,&remaining,5,(Vec){0});
    }
    assert(b->layersBroken[slot]==255&&(b->broken&(1u<<slot)));
    uint32_t serial=world.fragments.serial;
    for(int repeat=0;repeat<50;repeat++)assert(!damage_construction(&world,b,slot,0,&skin,5,(Vec){0}));
    assert(world.fragments.serial==serial);
}
static void shaped_selection(void){
    fresh();Facade *g=world.building;Piece *b=world.body+g->first;YardMember m;
    assert(yard_construction_part(g,b,g->first,13,0,&m));
    int normalX=m.r.x<m.r.z;Vec eye=m.p,aim={0};float distance=0;
    eye.y-=m.r.y*.9f;
    if(normalX){eye.x+=1;eye.z+=m.r.z*.8f;aim.x=-1;}
    else{eye.z+=1;eye.x+=m.r.x*.8f;aim.z=-1;}
    assert(!member_ray(&m,eye,aim,2,&distance));
    if(normalX)eye.z=m.p.z-m.r.z*.8f;else eye.x=m.p.x-m.r.x*.8f;
    assert(member_ray(&m,eye,aim,2,&distance)&&distance>.8f&&distance<1.1f);
}
static void slow_wall_contact(void){
    fresh();Facade *g=world.building;Piece *b=world.body+g->first;YardMember wall;
    assert(yard_construction_part(g,b,g->first,13,0,&wall));
    int normalX=wall.r.x<wall.r.z;Vec p=wall.p,v={0};
    if(normalX){p.x+=.12f;v.x=-2;}else{p.z+=.12f;v.z=-2;}
    world.eye=p;
    int k=yf_spawn(&world.fragments,p,(Vec){.025f,.025f,.025f},v,YM_WOOD,0,(Vec){0});
    YFragment *f=world.fragments.body+k;f->v=v;f->wr=f->wt=0;
    float plane=normalX?wall.p.x:wall.p.z;
    for(int i=0;i<8;i++){
        yf_step_supported(&world.fragments,world.eye,1.f/60,&world,fragment_floor,fragment_supported);
        fragment_structure_contact(&world,k,1.f/60);
    }
    assert((normalX?f->p.x:f->p.z)>plane);
    assert((normalX?f->v.x:f->v.z)>=0);
    assert(!b->broken&&!b->layersBroken[13]);
}
static void actual_support(void){
    fresh();Facade *g=world.building;int index=g->first;Piece *b=world.body+index;YardMember m;
    assert(yard_member(g,b,index,0,&m));
    Vec pos=m.p;pos.y+=m.r.y+.08f;world.eye=pos;
    int k=yf_spawn(&world.fragments,pos,(Vec){.2f,.08f,.2f},(Vec){0},YM_WOOD,0,(Vec){0});
    YFragment *f=world.fragments.body+k;f->state=2;f->support=(uint16_t)(index*Y_MEMBER_COUNT+1);
    yf_step_supported(&world.fragments,world.eye,1.f/60,&world,fragment_floor,fragment_supported);
    assert(f->state==2);
    b->broken|=1u;
    yf_step_supported(&world.fragments,world.eye,1.f/60,&world,fragment_floor,fragment_supported);
    assert(f->state==1&&f->v.y<0);
}
static void low_energy_prop_rebound(void){
    static const struct {int slot,part,material;float bounce;} cases[]={
        {13,0,YM_WOOD,.23f},{13,4,YM_WOOD,.23f},
        {15,0,YM_TILE,.10f},{15,2,YM_WOOD,.23f}
    };
    for(unsigned n=0;n<sizeof cases/sizeof cases[0];n++){
        fresh();Facade *g=world.building+1;
        int index=g->end-g->width,slot=cases[n].slot,part=cases[n].part;
        Piece *bay=world.body+index;YardMember surface;
        assert(yard_construction_part(g,bay,index,slot,part,&surface));
        assert(surface.material==cases[n].material);
        bay->broken=((1u<<Y_MEMBER_COUNT)-1u)&~(1u<<slot);
        bay->layersBroken[slot]=(uint16_t)(255u^(1u<<part));
        Vec extent=yard_construction_bounds(&surface);
        Piece prop={.kind=Y_CRATE,.state=Y_LOOSE,.group=-1,.p=surface.p,.r={.03f,.03f,.03f}};
        int axis=slot==15?1:surface.r.x<surface.r.z?0:2;
        float *position=axis==0?&prop.p.x:axis==1?&prop.p.y:&prop.p.z;
        float *velocity=axis==0?&prop.v.x:axis==1?&prop.v.y:&prop.v.z;
        float radius=axis==0?extent.x:axis==1?extent.y:extent.z;
        *position+=radius+.03f-.005f;*velocity=-.5f;
        wall_hit(&world,&prop,bay,1.f/60);
        assert(isfinite(*velocity)&&fabsf(*velocity-.5f*cases[n].bounce)<.000001f);
        assert(bay->layersBroken[slot]==(255u^(1u<<part))&&!bay->layersHurt[slot]);
        assert(!world.fragments.count&&bay->state==Y_FIXED);
    }
}
static void conservative_bay_rejection(void){
    /* Compare the actual cached rejection against the former floating
       swept-slab gate, including negative/far coordinates, cache aliases,
       changing bay dimensions and contacts on both sides of a boundary. */
    static const float origins[]={0,8192,-8192,130900,-130900,180000,-180000};
    unsigned seed=71419,accepted=0,rejected=0,cases=0;
    for(unsigned o=0;o<sizeof origins/sizeof origins[0];o++)for(int i=0;i<6000;i++){
        float value[12];
        for(int n=0;n<12;n++){seed=seed*1664525u+1013904223u;value[n]=(seed>>8)*(1.f/16777216);}
        Piece bay={.p={origins[o]+value[0]*8-4,value[1]*30,origins[o]+value[2]*8-4},
            .r={1+value[3]*6,1+value[4]*2,1+value[5]*7}};
        Vec extent={.01f+value[6]*3,.01f+value[7],.01f+value[8]*3};
        Vec velocity={(value[9]-.5f)*60,(value[10]-.5f)*60,(value[11]-.5f)*60};
        float dt=1.f/60,side=(i&1)?1:-1;
        Vec start={bay.p.x+side*(bay.r.x+extent.x)+(value[10]-.5f)*.7f,
            bay.p.y+(value[11]-.5f)*(bay.r.y+extent.y+1.25f)*2,
            bay.p.z+(value[9]-.5f)*(bay.r.z+extent.z)*2};
        Vec mid=start;advance(&mid,velocity,dt*.5f);
        Vec sweep={extent.x+fabsf(velocity.x)*dt*.5f,extent.y+fabsf(velocity.y)*dt*.5f,
            extent.z+fabsf(velocity.z)*dt*.5f};
        NavigationBounds q=fragment_bay_query(navigation_bounds(mid,sweep));
        int candidate=navigation_body_intersects(&bay,i&255,&q);
        float lo=0,hi=dt;
        int contact=slab(bay.p.x-start.x,bay.r.x+extent.x,reciprocal(velocity.x),&lo,&hi)&&
            slab(bay.p.z-start.z,bay.r.z+extent.z,reciprocal(velocity.z),&lo,&hi)&&
            slab(bay.p.y-start.y,bay.r.y+1.25f+extent.y,reciprocal(velocity.y),&lo,&hi);
        assert(!contact||candidate);accepted+=contact;rejected+=!candidate;cases++;
    }
    assert(accepted>1000&&rejected>1000);
    printf("YARD_FRAGMENT_BROADPHASE_PASS %u cases, %u old slab contacts retained, %u distant candidates rejected\n",cases,accepted,rejected);
}
static void contact_snapshot_lifetime(void){
    fresh();unsigned cases=0;
    for(int pass=0;pass<12;pass++){
        /* Reuse one world and aliased legacy-cache indices with new poses,
           as rebuilding or streaming a town does between contact passes. */
        for(int i=0;i<world.count;i++){
            world.body[i].p=(Vec){(float)(i%17)*3+pass*17000.f,(float)(i%11)*3,-(float)(i%23)*3-pass*17000.f};
            world.body[i].r=(Vec){.03f+(i%7),.2f+(i%3),.05f+(i%5)};
        }
        support_begin(&world);
        for(int repeat=0;repeat<3;repeat++)for(int i=0;i<world.count;i++){
            Piece *b=world.body+i;
            Vec p=b->p;p.x+=repeat?b->r.x+repeat*.08f:0;
            NavigationBounds query=fragment_bay_query(navigation_bounds(p,(Vec){.03f,.03f,.03f}));
            int expected=navigation_body_intersects(b,i,&query);
            assert(support_body_intersects(&world,b,i,&query)==expected);cases++;
        }
        supportWorld.owner=NULL;
        Piece *b=world.body;NavigationBounds query=fragment_bay_query(navigation_bounds(b->p,(Vec){.03f,.03f,.03f}));
        b->p.x+=100;
        assert(support_body_intersects(&world,b,0,&query)==navigation_body_intersects(b,0,&query));cases++;
    }
    printf("YARD_CONTACT_SNAPSHOT_PASS %u same-scope, rebuilt, aliased and out-of-scope comparisons\n",cases);
}
static void conservative_member_rejection(void){
    static const float origins[]={0,8192,-8192,130900,-130900,180000,-180000};
    static const float radii[]={0,.2f,.45f};
    unsigned cases=0,contacts=0,roofOutside=0,walkCases=0,walkContacts=0,walkRoofOutside=0;
    for(int plan=0;plan<YP_COUNT;plan++)for(int side=-1;side<=1;side++)for(int front=-1;front<=1;front+=2)
        for(unsigned origin=0;origin<sizeof origins/sizeof *origins;origin++){
            YardPlan recipe=yard_plan(plan);
            Facade g={.first=0,.end=recipe.width*3,.width=recipe.width,.standing=3,
                .x=origins[origin],.z=-origins[origin],.depth=recipe.depth,.side=side,.front=front,.plan=plan};
            for(int column=0;column<g.width;column++){
                int index=g.width*2+column;float across=3*(column-(g.width-1)*.5f);
                Piece bay={.kind=Y_ROOM,.state=Y_FIXED,.material=YM_BRICK,
                    .p={g.x+(side?0:across),7.5f,g.z+(side?across:0)}};
                NavigationMembers *cache=navigation_members(&g,&bay,index);
                for(int slot=1;slot<=15;slot++){
                    const YardMember *base=navigation_member(cache,&g,&bay,index,slot);if(!base)continue;
                    int count=yard_construction_count_from_base(&g,slot);
                    for(int part=0;part<count;part++){
                        YardMember m;if(!yard_construction_part_from_base(&g,&bay,slot,part,base,&m))continue;
                        Vec extent={.03f,.05f,.07f},r=yard_construction_bounds(&m);
                        for(int axis=0;axis<3;axis++)for(int sign=-1;sign<=1;sign+=2)for(int edge=-1;edge<=1;edge++){
                            Vec start=m.p,velocity={0};float dt=1.f/60;
                            float *p=axis==0?&start.x:axis==1?&start.y:&start.z;
                            float *v=axis==0?&velocity.x:axis==1?&velocity.y:&velocity.z;
                            *p+=sign*((axis==0?r.x:axis==1?r.y:r.z)+(axis==0?extent.x:axis==1?extent.y:extent.z));
                            if(edge)*p=nextafterf(*p,edge<0?-INFINITY:INFINITY);
                            *v=-sign*.25f;
                            Vec mid=start;advance(&mid,velocity,dt*.5f);
                            Vec sweep={extent.x+fabsf(velocity.x)*dt*.5f,extent.y+fabsf(velocity.y)*dt*.5f,
                                extent.z+fabsf(velocity.z)*dt*.5f};
                            NavigationBounds query=navigation_bounds(mid,sweep);
                            float lo=0,hi=dt;
                            int hit=slab(m.p.x-start.x,r.x+extent.x,reciprocal(velocity.x),&lo,&hi)&&
                                slab(m.p.y-start.y,r.y+extent.y,reciprocal(velocity.y),&lo,&hi)&&
                                slab(m.p.z-start.z,r.z+extent.z,reciprocal(velocity.z),&lo,&hi);
                            int candidate=fragment_member_intersects(&g,slot,cache,&query);
                            assert(!hit||candidate);
                            roofOutside+=hit&&slot==15&&yard_construction_pitched(&g)&&
                                !navigation_intersects(&query,cache->bounds+slot);
                            cases++;contacts+=hit;
                        }
                        /* The same parent envelope now rejects damaged wall
                           assemblies before their child walking tests. Compare
                           it with the original float overlap at both horizontal
                           faces and both foot/head boundaries, including escape
                           direction, sub-ULP edges and distant fallback poses. */
                        for(unsigned ri=0;ri<sizeof radii/sizeof *radii;ri++)
                            for(int axis=0;axis<3;axis++)for(int sign=-1;sign<=1;sign+=2)for(int edge=-1;edge<=1;edge++){
                                float radius=radii[ri];Vec next=m.p;next.y-=.85f;
                                float *coordinate=axis==0?&next.x:axis==1?&next.y:&next.z;
                                if(axis==1)*coordinate=m.p.y+sign*r.y-(sign<0?1.94f:.11f);
                                else *coordinate+=sign*((axis==0?r.x:r.z)+radius);
                                if(edge)*coordinate=nextafterf(*coordinate,edge<0?-INFINITY:INFINITY);
                                Vec from=next;if(axis==0)from.x+=sign*.25f;if(axis==2)from.z+=sign*.25f;
                                int hit=city_overlap(from,next,radius,m.p,r);
                                NavigationBounds query=navigation_query(next,radius);
                                int envelope=navigation_intersects(&query,cache->bounds+slot);
                                int pitched=slot==15&&yard_construction_pitched(&g);
                                assert(!hit||pitched||envelope);
                                walkRoofOutside+=hit&&pitched&&!envelope;
                                walkCases++;walkContacts+=hit;
                            }
                    }
                }
            }
        }
    assert(contacts>10000&&roofOutside>100);
    printf("YARD_MEMBER_REJECTION_PASS %u boundary cases retain %u child contacts and %u outlying roof contacts\n",cases,contacts,roofOutside);
    assert(walkContacts>10000&&walkRoofOutside>100);
    printf("YARD_WALK_MEMBER_REJECTION_PASS %u boundary cases retain %u walking contacts and %u outlying roof contacts\n",walkCases,walkContacts,walkRoofOutside);
}
static void sloped_roof_support(void){
    fresh();
    int index=world.building[1].end-world.building[1].width;
    Facade *g=world.building+1;Piece *b=world.body+index;YardMember roof;
    assert(yard_construction_part(g,b,index,15,0,&roof));
    Vec p=roof.p;float actual=0;int support=0;
    assert(roof_surface(&roof,p,(Vec){0},&actual));
    float expected=roof.p.y+roof.r.y/(cosf(roof.roll)*cosf(roof.tilt));
    assert(fabsf(actual-expected)<.00001f);
    float floor=yard_floor_below(&world,p,(Vec){0},actual+.01f,&support);
    assert(fabsf(floor-actual)<.00001f&&(support&Y_ROOF_SUPPORT));
    assert(yard_support_owner((unsigned)support)==(unsigned)index&&yard_support_alive(&world,(unsigned)support));
    p.y=actual+.08f;world.eye=p;
    int k=yf_spawn(&world.fragments,p,(Vec){.08f,.08f,.08f},(Vec){0},YM_WOOD,0,(Vec){0});
    YFragment *f=world.fragments.body+k;f->state=2;f->support=(uint16_t)support;
    b->layersBroken[15]|=1u;
    assert(!yard_support_alive(&world,(unsigned)support));
    yf_step_supported(&world.fragments,p,1.f/60,&world,fragment_floor,fragment_supported);
    assert(f->state==1&&f->v.y<0);
    /* The narrow gap between the two inclined upper faces is carried by
       the ridge. Once a skin is peeled, its actual rafters also carry feet. */
    assert(yard_construction_part(g,b,index,15,6,&roof));
    p=roof.p;expected=roof.p.y+roof.r.y;
    floor=yard_floor_below(&world,p,(Vec){0},expected+.01f,&support);
    assert(fabsf(floor-expected)<.00001f&&support==(Y_ROOF_SUPPORT|(index*8+7)));
    assert(yard_construction_part(g,b,index,15,2,&roof));
    p=roof.p;assert(roof_surface(&roof,p,(Vec){0},&expected));
    floor=yard_floor_below(&world,p,(Vec){0},expected+.01f,&support);
    assert(fabsf(floor-expected)<.00001f&&support==(Y_ROOF_SUPPORT|(index*8+3)));
}
static void journal_layers(void){
    fresh();world.eye=(Vec){864,1.86f,868};country_stream(&world);
    assert(world.buildingCount>Y_HOME_BUILDINGS);
    int index=world.building[Y_HOME_BUILDINGS].first;
    world.body[index].layersBroken[13]=1;world.body[index].layersHurt[13]=5;
    world.eye=(Vec){0,1.86f,0};country_stream(&world);
    world.eye=(Vec){864,1.86f,868};country_stream(&world);
    assert(world.body[index].layersBroken[13]==1&&world.body[index].layersHurt[13]==5);
}
int main(void){
    conservative_bay_rejection();contact_snapshot_lifetime();conservative_member_rejection();low_energy_prop_rebound();hook_survives_emission();pickup_throw();local_wake();body_kit_grip();finite_layers();shaped_selection();slow_wall_contact();actual_support();sloped_roof_support();journal_layers();
    puts("YARD_DEBRIS_PASS finite layers, shaped rays, pickup/throw, held/hook-safe pool, seven-material contacts, support and town return");
    return 0;
}
