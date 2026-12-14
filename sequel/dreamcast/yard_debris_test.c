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
    pickup_throw();local_wake();body_kit_grip();finite_layers();shaped_selection();slow_wall_contact();actual_support();sloped_roof_support();journal_layers();
    puts("YARD_DEBRIS_PASS finite layers, shaped rays, pickup/throw, held-safe pool, local contacts, support and town return");
    return 0;
}
