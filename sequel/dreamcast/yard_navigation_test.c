#include "yard.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Yard y,other;
static unsigned checks;
static void blocked(Vec from,Vec next,int expected){
    assert(yard_walk_blocked(&y,from,next,.2f,1)==expected);checks++;
    yard_walk_begin(&y);assert(yard_walk_blocked(&y,from,next,.2f,1)==expected);yard_walk_end(&y);checks++;
}
static void prop_bounds(void){
    static const float offsets[]={0,-8192,8192,-130900,130900,-180000,180000};
    for(unsigned n=0;n<sizeof offsets/sizeof *offsets;n++){
        memset(&y,0,sizeof y);y.count=y.homeCount=1;
        float x=offsets[n],z=-x;Piece *b=y.body;
        *b=(Piece){.kind=Y_CRATE,.p={x,.5f,z},.r={.5f,.5f,.5f}};
        Vec from={x+1,0,z},next={x+.6f,0,z};
        blocked(from,next,1);blocked(from,next,1);
        /* Each axis may change after another axis rejected the body. */
        b->p.x=x+12;blocked(from,next,0);
        b->p.z=z+12;blocked(from,next,0);
        b->p.x=x;blocked(from,next,0);
        b->p.z=z;blocked(from,next,1);
        b->p.y=8;blocked(from,next,0);b->p.y=.5f;blocked(from,next,1);
        b->r.x=.1f;blocked(from,next,0);b->r.x=.5f;blocked(from,next,1);
        b->state=Y_HELD;blocked(from,next,0);b->state=Y_SPENT;blocked(from,next,0);
        b->state=Y_FIXED;blocked(from,next,1);
        /* Escape is allowed on the same side; crossing the centre remains
           blocked even when the destination is farther from the centre. */
        blocked((Vec){x+.1f,0,z},(Vec){x+.3f,0,z},0);
        blocked((Vec){x-.1f,0,z},(Vec){x+.3f,0,z},1);
        blocked((Vec){x+1,0,z},(Vec){x+.8f,0,z},0);
    }
}
static void rooms(void){
    memset(&y,0,sizeof y);y.count=y.homeCount=y.bridge=6;y.buildingCount=1;
    Facade *g=y.building;
    *g=(Facade){.width=3,.standing=2,.end=6,.front=1,.plan=YP_CIVIC,.depth=7};
    for(int i=0;i<6;i++){
        y.body[i]=(Piece){.kind=Y_ROOM,.group=0,.p={(i%3-1)*3,1.5f+(i/3)*3,0},.r={1.5f,1.5f,3.5f}};
        for(int s=0;s<Y_FURNITURE_SLOTS;s++)y.furnishings[i][s].state=Y_SPENT;
    }
    YardMember wall;assert(yard_member(g,y.body,0,13,&wall));
    Vec from={wall.p.x-.5f,.5f,0},next={wall.p.x-.2f,.5f,0};
    blocked(from,next,1);y.body[0].broken|=1u<<13;blocked(from,next,0);
    y.body[0].broken=0;blocked(from,next,1);
    y.body[0].p.x+=10;blocked(from,next,0);y.body[0].p.x-=10;blocked(from,next,1);
    Vec p={-3,3,0};int support,lot;
    assert(fabsf(yard_floor_below(&y,p,(Vec){0},3.23f,&support)-3)<.00001f&&support);
    y.body[0].broken|=1u|(1u<<16);
    assert(yard_floor_below(&y,p,(Vec){0},3.23f,&support)==0&&!support);
    y.body[0].broken=0;
    assert(fabsf(yard_walk_at(&y,p,&lot)-3)<.00001f&&lot==0);
    assert(yard_walk_height(&y,p)==yard_walk_at(&y,p,NULL));
    p.z=4;assert(yard_lot_at(&y,p)==-1);
    g->depth=11;for(int i=0;i<6;i++)y.body[i].r.z=5.5f;
    assert(fabsf(yard_walk_at(&y,p,&lot)-3)<.00001f&&lot==0);
    g->standing=0;assert(yard_walk_at(&y,p,&lot)==0&&lot==-1);
    g->standing=2;yard_walk_begin(&y);
    other.buildingCount=1;other.building[0]=*g;other.building[0].x=200;
    assert(yard_lot_at(&other,(Vec){200,0,0})==0);
    assert(fabsf(yard_walk_at(&y,p,&lot)-3)<.00001f&&lot==0);yard_walk_end(&y);
    checks+=10;
}
static void moving_furniture(void){
    memset(&y,0,sizeof y);yard_enter_story(&y,Y_NIGHT,(YardPad){.connected=1});
    int bay=y.building[1].first;yard_furniture_hold(&y,bay,0);assert(y.furnishings[bay][0].state==Y_HELD);
    yard_furniture_throw(&y,bay,0,(Vec){0});
    int active=y.furnishings[bay][0].support-1;assert((unsigned)active<Y_FURNITURE_ACTIVE);
    YardFurnitureMotion *m=y.furnitureMotion+active;m->p=(Vec){500,.5f,500};m->roll=m->tilt=0;
    YardFurnishing f;assert(yard_furniture_at(&y,bay,0,&f));
    Vec from={f.p.x+f.r.x+.4f,0,f.p.z},next={f.p.x+f.r.x+.1f,0,f.p.z};
    blocked(from,next,1);m->p.z+=50;blocked(from,next,0);m->p.z-=50;blocked(from,next,1);
    y.furnishings[bay][0].state=Y_HELD;blocked(from,next,0);
    y.furnishings[bay][0].state=Y_SPENT;blocked(from,next,0);
}
static void jumping_ceiling(void){
    for(int broken=0;broken<2;broken++){
        memset(&y,0,sizeof y);yard_enter_story(&y,Y_NIGHT,(YardPad){.connected=1});
        yp_configure(&y,0,0);yp_configure(&y,1,0);y.eye=(Vec){-6,4.86f,31};
        int above=y.building[0].first+y.building[0].width+1;
        if(broken)y.body[above].broken|=1u|(1u<<16);
        float highest=y.eye.y;
        for(int tick=0;tick<20;tick++){
            yard_update(&y,(YardPad){.connected=1,.keys=tick?0:Y_A},1);
            if(y.eye.y>highest)highest=y.eye.y;
        }
        assert(broken?highest>6.3f:highest>5.5f&&highest<5.64f);checks++;
    }
}
int main(void){prop_bounds();rooms();moving_furniture();jumping_ceiling();printf("YARD_NAVIGATION_PASS %u cache, escape, floor and far-coordinate checks\n",checks);return 0;}
