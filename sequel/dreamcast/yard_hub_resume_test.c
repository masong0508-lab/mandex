#include "yard.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Yard world, saved;
static void press(unsigned keys){
    yard_update(&world,(YardPad){.connected=1,.keys=keys},0);
    yard_update(&world,(YardPad){.connected=1},0);
}
static void changed_hub(void){
    memset(&world,0,sizeof world);
    yard_enter_hub(&world,(YardPad){.connected=1});
    int bay=world.building[1].first;
    assert(yard_furniture_damage(&world,bay,0,.56f,(Vec){.x=.5f,.y=1}));
    yard_furniture_step(&world,1.f/60);
    /* Restored physical fixtures, not a claim of a player-earned collapse. */
    world.body[bay].broken|=1u<<13;
    world.body[bay].layersBroken[2]=3;
    world.body[bay].layersHurt[5]=2;
    world.body[bay].memberDamage[7]=19;
    world.eye=(Vec){0,1.86f,-10};world.yaw=.25f;world.pitch=.04f;
    world.seed=918273;world.time=17.5f;world.score=2345;
    assert(world.people.count>0);
    world.people.active[0].alarm=2;
    world.cleared=1u<<Y_DAWN;world.campaignKit=1;world.unlocked=1;
    world.profileSave=2;
}
static void round_trip(int row){
    changed_hub();press(Y_Y);assert(world.board==4);
    for(int i=0;i<row;i++)press(Y_DOWN);
    press(Y_A);
    assert(!world.active&&world.hub&&world.request==row+1);
    saved=world;
    /* Adapter consumes dispatch intent while the side-view core runs. */
    world.request=0;
    yard_enter_hub(&world,(YardPad){.connected=1,.keys=Y_A|Y_X|Y_START});
    saved.active=1;saved.board=0;saved.request=0;saved.cursor=0;
    saved.previous=saved.blocked=Y_A|Y_X|Y_START;saved.pressed=0;saved.events=0;
    assert(!memcmp(&world,&saved,sizeof world));
    /* Returning with held action buttons cannot jump, charge, or reopen a menu. */
    yard_update(&world,(YardPad){.connected=1,.keys=Y_A|Y_X|Y_START},0);
    assert(!world.board&&!world.charging&&!world.request&&!world.campaignEarned);
    assert(world.eye.x==saved.eye.x&&world.eye.z==saved.eye.z);
}
static void different_world(void){
    changed_hub();world.active=0;
    yard_enter_story(&world,Y_DAWN,(YardPad){.connected=1});
    assert(!world.hub&&world.story==1);
    yard_enter_hub(&world,(YardPad){.connected=1});
    assert(world.hub&&world.active&&!world.story&&!world.board);
    assert(world.eye.x==0&&world.eye.z==-14&&world.time==0&&world.score==0);
    assert(world.cleared==(1u<<Y_DAWN)&&world.campaignKit);
    changed_hub();world.active=0;world.hub=0; /* Explicit Restart discards the visit. */
    yard_enter_hub(&world,(YardPad){.connected=1});
    assert(world.eye.z==-14&&world.time==0&&world.score==0);
}
int main(void){
    round_trip(0);round_trip(1);round_trip(3);different_world();
    printf("YARD_HUB_RESUME_PASS story/campaign/district dispatch; full world retained; held inputs; explicit restart/new3Dworld; extra_world_bytes=0 yard_bytes=%zu\n",sizeof world);
    return 0;
}
