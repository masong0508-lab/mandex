/* Drive the production ray and winch paths. A local construction pull
   must carry the selected finite part instead of the containing room. */
#include "yard.c"
#include <assert.h>
#include <stdio.h>
static Yard world;
static void fresh(int job){
    memset(&world,0,sizeof world);
    yard_enter_story(&world,job,(YardPad){.connected=1});
    world.tools=1;
}
static int shop_bay(int roof){
    const Facade *g=world.building+1;
    return roof?g->end-g->width:g->first;
}
static YardMember aim_at_layer(int index,int slot,int part,float above){
    Piece *b=world.body+index;const Facade *g=world.building+b->group;
    YardMember m;assert(yard_construction_part(g,b,index,slot,part,&m));
    world.eye=m.p;world.eye.y+=above;world.aim=(Vec){0};
    if(slot==15){world.eye.y+=3;world.aim.y=-1;}
    else if(m.r.x<m.r.z){
        float sign=m.p.x<b->p.x?-1.f:1.f;
        world.eye.x+=sign*2;world.aim.x=-sign;
    }else{
        float sign=m.p.z<b->p.z?-1.f:1.f;
        world.eye.z+=sign*2;world.aim.z=-sign;
    }
    yf_focus(&world.fragments,world.eye,world.aim);
    float distance=trace(&world);
    assert(distance>0&&distance<4);
    assert(world.target==index&&world.targetMember==slot&&world.targetLayer==part&&world.targetPart<0);
    assert(yard_construction_target_layer(&world));
    return m;
}
static void hold(int ticks,int pressed){
    for(int i=0;i<ticks;i++)winch(&world,1.f/60,Y_X,pressed&&!i?Y_X:0);
}
static YFragment *held_layer(int index,int slot,int part){
    assert(world.held<0&&world.hook<0&&world.heldFragment>=0&&world.hookFragment<0);
    assert(fragment_valid(&world,world.heldFragment,world.heldFragmentSerial));
    YFragment *f=world.fragments.body+world.heldFragment;
    assert(f->state==3&&f->owner==index&&f->member==slot&&f->part==part);
    return f;
}
static void pull_skin_and_throw(void){
    fresh(Y_NIGHT);int index=shop_bay(0);Piece *b=world.body+index;
    YardMember m=aim_at_layer(index,13,0,0);assert(m.material==YM_WOOD);
    hold(20,1);
    assert(b->state==Y_FIXED&&!b->layersBroken[13]&&world.heldFragment<0);
    hold(1,0);
    assert(b->state==Y_FIXED&&b->broken==0&&b->layersBroken[13]==1u);
    YFragment *f=held_layer(index,13,0);uint32_t serial=f->serial;
    assert(f->shape==m.shape&&f->material==m.material&&world.fragments.count==1);
    world.aim=(Vec){0,0,1};winch(&world,1.f/60,0,0);
    assert(world.heldFragment<0&&world.hookFragment<0&&f->serial==serial&&f->state==1&&f->v.z>27);
    assert(b->state==Y_FIXED&&b->layersBroken[13]==1u);
}
static void pull_roof_and_keep_target(void){
    fresh(Y_NIGHT);int index=shop_bay(1);Piece *b=world.body+index;
    YardMember m=aim_at_layer(index,15,0,0);assert(m.material==YM_TILE);
    hold(1,1);
    /* Looking at another panel during the tether may not retarget it. */
    aim_at_layer(index,15,1,0);hold(20,0);
    assert(b->state==Y_FIXED&&b->broken==0&&b->layersBroken[15]==1u);
    YFragment *f=held_layer(index,15,0);
    assert(f->material==YM_TILE&&f->roll==m.roll&&f->tilt==m.tilt);
    assert(world.fragments.count==1);
}
static void cancel_attached_pull(void){
    fresh(Y_NIGHT);int index=shop_bay(0);Piece *b=world.body+index;
    aim_at_layer(index,13,0,0);hold(4,1);winch(&world,1.f/60,0,0);
    assert(world.hook<0&&world.held<0&&world.hookFragment<0&&world.heldFragment<0);
    hold(30,0);
    assert(!b->broken&&!b->layersBroken[13]&&b->state==Y_FIXED&&world.fragments.count==0);
}
static void pause_cancel_attached_pull(void){
    fresh(Y_NIGHT);int index=shop_bay(0);Piece *b=world.body+index;
    aim_at_layer(index,13,0,0);hold(4,1);
    yard_update(&world,(YardPad){.connected=1,.keys=Y_X|Y_Y},1);
    assert(world.board==1&&world.hook==index&&world.hookMember==13&&world.hookLayer==0);
    yard_update(&world,(YardPad){.connected=1},1);
    yard_update(&world,(YardPad){.connected=1,.keys=Y_A},1);
    assert(!world.board&&world.hook<0&&world.hookMember<0&&world.hookLayer<0);
    assert(world.held<0&&world.heldFragment<0&&world.hookFragment<0);
    hold(30,0);
    assert(b->state==Y_FIXED&&!b->broken&&!b->layersBroken[13]&&world.fragments.count==0);
}
static void full_pool_and_dependents(void){
    fresh(Y_NIGHT);int index=shop_bay(0);Piece *b=world.body+index;
    /* Expose the centre stud through the left skin, and remove the far
       stud. Pulling the centre must also release the now-unborne right
       skins, while retaining the selected stud through those emissions. */
    b->layersBroken[13]=(1u<<0)|(1u<<6);
    aim_at_layer(index,13,5,.7f);
    for(int i=0;i<YF_CAP;i++)assert(yf_spawn(&world.fragments,world.eye,
        (Vec){.1f,.1f,.1f},(Vec){0},YM_CONCRETE,0,(Vec){0})>=0);
    hold(21,1);
    assert(b->state==Y_FIXED&&b->broken==0&&world.fragments.count==YF_CAP);
    assert(b->layersBroken[13]==((1u<<0)|(1u<<1)|(1u<<3)|(1u<<5)|(1u<<6)));
    YFragment *f=held_layer(index,13,5);uint32_t serial=f->serial;
    for(int i=0;i<YF_CAP+4;i++)yf_spawn(&world.fragments,world.eye,
        (Vec){.1f,.1f,.1f},(Vec){0},YM_CONCRETE,0,(Vec){0});
    assert(f->serial==serial&&f->state==3);
}
static void external_release_during_hook(void){
    fresh(Y_NIGHT);int index=shop_bay(0);Piece *b=world.body+index;
    YardMember m=aim_at_layer(index,13,0,0);hold(1,1);
    assert(damage_construction(&world,b,13,0,&m,5,(Vec){0,2,0}));
    hold(5,0);
    held_layer(index,13,0);
    assert(b->state==Y_FIXED&&b->layersBroken[13]==1u&&world.fragments.count==1);
}
static void bay_release_during_hook(void){
    fresh(Y_NIGHT);int index=shop_bay(0);Piece *b=world.body+index;
    /* This sill is outside the usual budgeted whole-bay emissions. A
       directly hooked identity still survives the external collapse. */
    aim_at_layer(index,7,0,0);hold(1,1);
    detach(&world,b,(Vec){0,-1,0});hold(5,0);
    held_layer(index,7,0);
    assert(b->state==Y_LOOSE&&b->broken==((1u<<Y_MEMBER_COUNT)-1));
    int copies=0;
    for(int i=0;i<world.fragments.count;i++){
        const YFragment *f=world.fragments.body+i;
        copies+=f->owner==index&&f->member==7&&f->part==0;
    }
    assert(copies==1);
}
static void primary_bay_pull(void){
    fresh(Y_NIGHT);int index=shop_bay(0);Piece *b=world.body+index;
    world.target=index;world.targetPart=-1;world.targetMember=1;world.targetLayer=0;
    assert(!yard_construction_target_layer(&world));
    hold(21,1);
    assert(world.held==index&&world.heldPart<0&&world.heldFragment<0&&b->state==Y_HELD);
}
static void mission_recalls(void){
    for(int foundry=0;foundry<2;foundry++){
        fresh(foundry?Y_FOUNDRY:Y_DAWN);int index=shop_bay(0);
        aim_at_layer(index,13,0,0);
        int expected=foundry?world.weight:world.tram;
        world.body[expected].state=Y_LOOSE;world.trainDown=!foundry;
        assert(!yard_construction_target_layer(&world));
        hold(5,1);
        assert(world.held==expected&&world.heldPart<0&&world.heldFragment<0);
        assert(world.body[index].state==Y_FIXED&&!world.body[index].layersBroken[13]);
    }
}
int main(void){
    pull_skin_and_throw();pull_roof_and_keep_target();cancel_attached_pull();pause_cancel_attached_pull();
    full_pool_and_dependents();external_release_during_hook();bay_release_during_hook();
    primary_bay_pull();mission_recalls();
    puts("YARD_LAYER_PULL_PASS wood and roof pulls, retained target, cancel/pause, full pool, external/dependent release, primary bays and mission recalls");
    return 0;
}
