#include "yard.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Yard y;
static void tick(unsigned keys,int n){while(n--)yard_update(&y,(YardPad){.connected=1,.keys=keys},1);}
static void start(int job){memset(&y,0,sizeof y);yard_enter_story(&y,job,(YardPad){.connected=1});yp_configure(&y,0,0);yp_configure(&y,1,0);}
static void visit(int x,int z){y.eye=(Vec){x*96.f,1.86f,z*96.f+4};tick(0,1);}
static void inventory(void){
    start(Y_NIGHT);int bays=0,parts=0,supports=0,spans=0,cars=0;YardFurnishing f[Y_FURNITURE_SLOTS];
    for(int i=0;i<y.count;i++){
        if(y.body[i].kind==Y_ROOM){bays++;int n=yard_furnishings(&y,i,f);assert(n<=Y_FURNITURE_SLOTS);parts+=n;
            for(int a=0;a<n;a++){assert(f[a].owner==i&&f[a].slot==a&&f[a].state==Y_FIXED);assert(f[a].r.x>0&&f[a].r.y>0&&f[a].r.z>0);}
        }
        supports+=y.body[i].kind==Y_RAIL_SUPPORT;spans+=y.body[i].kind==Y_RAIL_SPAN;cars+=y.body[i].kind==Y_PARKED_TRAM;
    }
    assert(y.buildingCount==15&&bays==434&&parts==9693);assert(supports==40&&spans==14&&cars==6);
    assert(sizeof(Yard)<2*1024*1024);assert(sizeof(YardFurnitureState)==16);
    for(int x=-12;x<=12;x+=3)for(int z=-12;z<=12;z+=3){YardLot lots[16];int n=yard_lots(x,z,lots),sum=0;for(int i=0;i<n;i++)sum+=yard_plan(lots[i].plan).width*lots[i].floors;assert(sum<=Y_REMOTE_BODIES);}
    printf("YARD_CITY_INVENTORY_PASS bays=%d parts=%d state_bytes=%zu\n",bays,parts,sizeof y);
}
static Vec plan_point(const Facade *g,float t,float lateral,float foot){
    float run=fminf(5.6f,g->depth-3.2f),u=(g->width/2-(g->width-1)*.5f)*3+lateral,d=g->front*(.5f-t)*run;
    return (Vec){g->x+(g->side?-g->side*d:u),foot,g->z+(g->side?u:d)};
}
static void plans(void){
    static const int expected[]={47,97,137,121,92,63,167,180,180,294,460,331,207,179};
    for(int id=0;id<YP_COUNT;id++)for(int side=-1;side<=1;side++)for(int front=-1;front<=1;front+=2){
        memset(&y,0,sizeof y);YardPlan p=yard_plan(id);y.count=p.width*p.floors;y.buildingCount=1;
        Facade *g=y.building;*g=(Facade){.first=0,.end=y.count,.width=p.width,.standing=p.floors,.side=side,.plan=id,.front=front,.depth=p.depth};
        int total=0;
        for(int i=0;i<y.count;i++){
            float u=3*(i%p.width-(p.width-1)*.5f);y.body[i]=(Piece){.p={side?0:u,1.5f+(i/p.width)*3,side?u:0},.r={side?p.depth*.5f:1.5f,1.5f,side?1.5f:p.depth*.5f},.group=0,.kind=Y_ROOM};
            YardFurnishing f[Y_FURNITURE_SLOTS];int n=yard_furnishings(&y,i,f);total+=n;
            if(i%p.width!=p.width/2)assert(n>0&&yard_furniture_remaining(&y,i)>=3);
        }
        assert(total==expected[id]);
        if(p.floors>1){
            Vec from=plan_point(g,-.14f,0,0);
            for(int a=0;a<=65;a++){
                Vec next=plan_point(g,-.14f+a*.02f,0,from.y);
                if(yard_walk_blocked(&y,from,next,.2f,1)){fprintf(stderr,"blocked plan=%d side=%d front=%d ascent=%d y=%f\n",id,side,front,a,from.y);assert(0);}
                next.y=yard_walk_height(&y,next);from=next;
            }
            assert(from.y>2.99f);
            float route=g->width==2?-1.68f:1.68f;
            for(int a=1;a<=17;a++){Vec next=plan_point(g,1.16f,a*(route/17),3);assert(!yard_walk_blocked(&y,from,next,.2f,1));from=next;}
            for(int a=0;a<=65;a++){Vec next=plan_point(g,1.16f-a*.02f,route,3);assert(!yard_walk_blocked(&y,from,next,.2f,1));assert(yard_walk_height(&y,next)>2.99f);from=next;}
        }
    }
    puts("YARD_CITY_PLANS_PASS all 14 families, three rotations, both entrances, stair returns");
}
static void stairs(void){
    start(Y_NIGHT);Vec p=yard_door(&y,1,.5f);y.eye=(Vec){p.x,1.86f,p.z};y.yaw=-1.57079633f;y.pitch=0;
    tick(Y_UP,44);assert(y.eye.y>4.8f&&y.eye.y<4.9f);
    const Facade *g=y.building+1;int core=g->first+g->width/2;YardMember step;
    for(int i=0;i<12;i++)assert(yard_stair(&y,1,0,i,&step));
    y.body[core].broken|=1u<<20;assert(!yard_stair(&y,1,0,4,&step));
    Vec missing={-14.5f,1.0f,-11};assert(yard_walk_height(&y,missing)<.1f);
    int bay=g->first;Vec foot={y.body[bay].p.x,3,y.body[bay].p.z};
    assert(yard_walk_height(&y,foot)>2.99f);y.body[bay].broken|=1u|(1u<<16);assert(yard_walk_height(&y,foot)<.1f);
    puts("YARD_CITY_STAIRS_PASS reachable stairs, missing flights, floor holes");
}
static void finite_parts(void){
    start(Y_NIGHT);int bay=y.building[1].first;YardFurnishing f[Y_FURNITURE_SLOTS];int count=yard_furnishings(&y,bay,f);assert(count>20);
    assert(yard_furniture_damage(&y,bay,0,.56f,(Vec){0}));tick(0,1);
    assert(y.furnishings[bay][0].state!=Y_FIXED);int freed=0;for(int i=1;i<count;i++)freed+=y.furnishings[bay][i].state!=Y_FIXED;assert(freed>0);
    yard_furniture_hold(&y,bay,0);assert(y.furnishings[bay][0].state==Y_HELD);
    int active=y.furnishings[bay][0].support-1;y.furnitureMotion[active].p=(Vec){2000,4,-2000};
    yard_furniture_throw(&y,bay,0,(Vec){0});for(int i=0;i<300;i++)yard_furniture_step(&y,1.f/60);
    YardFurnishing loose;assert(yard_furniture_at(&y,bay,0,&loose));assert(fabsf(loose.p.x-2000)<.02f&&fabsf(loose.p.z+2000)<.02f);
    assert(yard_furniture_damage(&y,bay,0,.56f,(Vec){0}));assert(y.furnishings[bay][0].state==Y_SPENT);
    for(int i=0;i<50;i++)assert(!yard_furniture_damage(&y,bay,0,1,(Vec){1,1,1}));
    assert(yard_furnishings(&y,bay,f)==count);puts("YARD_CITY_FINITE_PASS assembly release, held identity, far poses, finite breakage");
}
static void input_winch(void){
    start(Y_NIGHT);y.tools=1;y.eye=(Vec){-14.1f,1.86f,-17.34f};y.yaw=-1.57079633f;y.pitch=-.36f;
    tick(0,1);assert(y.target>=0 && y.targetPart>=0);int owner=y.target,slot=y.targetPart;
    tick(Y_X,24);assert(y.held==owner&&y.heldPart==slot);assert(y.body[owner].state==Y_FIXED);
    assert(y.furnishings[owner][slot].state==Y_HELD);
    y.eye=(Vec){2000,1.86f,-2000};tick(Y_X,100);YardFurnishing f;yard_furniture_at(&y,owner,slot,&f);
    assert(f.p.x>1990&&f.p.z< -1990);tick(0,1);assert(y.held<0&&y.furnishings[owner][slot].state==Y_LOOSE);
    assert(y.body[owner].state==Y_FIXED);puts("YARD_CITY_INPUT_PASS trace, winch, held transport, release preserve owner bay");
}
static void foreign_floor(void){
    start(Y_NIGHT);int owner=y.building[1].first,land=y.building[2].first;
    yard_furniture_hold(&y,owner,0);int a=y.furnishings[owner][0].support-1;
    y.furnitureMotion[a].p=(Vec){y.body[land].p.x,5,y.body[land].p.z};
    yard_furniture_throw(&y,owner,0,(Vec){0});for(int i=0;i<600;i++)yard_furniture_step(&y,1.f/60);
    YardFurnishing f;yard_furniture_at(&y,owner,0,&f);assert(f.state==Y_REST);assert(f.p.y-yard_furniture_bounds(&f).y>2.95f);
    assert(y.furnishings[owner][0].support);int supporting=(y.furnishings[owner][0].support-1)/Y_MEMBER_COUNT;
    y.body[supporting].broken|=1u|(1u<<16)|(1u<<17)|(1u<<18);yard_furniture_support_changed(&y,supporting);
    yard_furniture_step(&y,1.f/60);assert(y.furnishings[owner][0].state==Y_LOOSE);
    puts("YARD_CITY_SUPPORT_PASS foreign floor sleep and support wake");
}
static void structural_floor(void){
    start(Y_NIGHT);int bay=y.building[2].first;Vec p={y.body[bay].p.x,5,y.body[bay].p.z};
    yf_spawn(&y.fragments,p,(Vec){.2f,.2f,.2f},(Vec){0},YM_BRICK,0xaabbcc,(Vec){0});tick(0,300);
    assert(y.fragments.body[0].state==2 && y.fragments.body[0].p.y>3.1f);
    y.body[bay].broken|=1u|(1u<<16);tick(0,60);assert(y.fragments.body[0].p.y<2.9f);
    puts("YARD_CITY_FRAGMENT_SUPPORT_PASS structural rubble sleeps on actual slab and wakes on break");
}
static void rail(void){
    start(Y_NIGHT);int foot=y.railFirst;assert(y.body[foot].kind==Y_RAIL_SUPPORT);y.body[foot].state=Y_LOOSE;y.body[foot].v=(Vec){0};tick(0,2);
    assert(y.body[foot+1].state!=Y_FIXED&&y.body[foot+4].state!=Y_FIXED);
    int spans=0,cars=0;for(int i=y.railFirst;i<y.railEnd;i++){spans+=y.body[i].kind==Y_RAIL_SPAN&&y.body[i].state!=Y_FIXED;cars+=y.body[i].kind==Y_PARKED_TRAM&&y.body[i].state!=Y_FIXED;}assert(spans&&cars);
    start(Y_DAWN);int span=-1;for(int i=y.railFirst;i<y.railEnd;i++)if(y.body[i].kind==Y_RAIL_SPAN&&y.body[i].offset>8){span=i;break;}
    assert(span>=0);y.body[span].state=Y_LOOSE;y.body[span].v=(Vec){0};int down=0;for(int t=0;t<180;t++){tick(0,1);for(int i=y.tram;i<y.carsEnd;i++)down|=y.body[i].state!=Y_FIXED;}
    assert(down);start(Y_ARCADE);assert(y.railFirst==y.railEnd);puts("YARD_CITY_RAIL_PASS physical side viaduct, parked cars, moving loss, open arcade");
}
static void journal(void){
    start(Y_NIGHT);for(int i=1;i<=6;i++){visit(i*3,0);assert(y.townX==i*3);int bay=y.homeCount;y.body[bay].broken|=1u<<9;yard_furniture_damage(&y,bay,0,1,(Vec){0});}
    visit(0,0);assert(y.townRecords==6);visit(3,0);assert(y.body[y.homeCount].broken&(1u<<9));assert(y.furnishings[y.homeCount][0].state==Y_SPENT);
    /* Real index exhaustion: record sixty-four distinct modified towns. */
    for(int i=7;i<=Y_TOWN_CACHE;i++){visit(i*3,0);y.body[y.homeCount].memberDamage[9]=1;}
    visit(0,0);assert(y.townRecords==Y_TOWN_CACHE);visit((Y_TOWN_CACHE+1)*3,0);y.body[y.homeCount].broken|=1u<<9;
    Vec before=y.eye;visit(0,0);assert(y.persistenceFull&&y.townX==(Y_TOWN_CACHE+1)*3);assert(y.eye.x==before.x);assert(y.body[y.homeCount].broken&(1u<<9));assert(y.townBytes<=Y_TOWN_BYTES);
    puts("YARD_CITY_JOURNAL_PASS six-town revisit, bounded journal exhaustion preserves current destruction");
}
int main(void){inventory();plans();stairs();finite_parts();structural_floor();input_winch();foreign_floor();rail();journal();puts("YARD_CITY_PASS");return 0;}
