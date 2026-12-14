#include "yard.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Yard y;
static void rest_index_ok(void){
    uint8_t seen[Y_BODIES*Y_FURNITURE_SLOTS]={0};unsigned found=0;
    for(int bucket=0;bucket<Y_FURNITURE_BINS;bucket++){
        unsigned last=0;
        for(unsigned node=y.furnitureRestHead[bucket];node;node=y.furnitureRest[node-1]){
            assert(node>last&&node<=y.furnitureChangedCount);last=node;
            unsigned rank=node-1,id=y.furnitureChanged[rank];const YardFurnitureState *s=&y.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
            assert(s->state==Y_REST&&!seen[rank]);seen[rank]=1;found++;
            int x=(int)floorf(s->x/256.f),z=(int)floorf(s->z/256.f);assert(yf_hash(x,z)==bucket);
        }
    }
    for(unsigned rank=0;rank<y.furnitureChangedCount;rank++){
        unsigned id=y.furnitureChanged[rank];
        assert(seen[rank]==(y.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS].state==Y_REST));
    }
    assert(found==y.furnitureRestCount);
}
static void tick(unsigned keys,int n){while(n--){yard_update(&y,(YardPad){.connected=1,.keys=keys},1);rest_index_ok();}}
static void start(int job){memset(&y,0,sizeof y);yard_enter_story(&y,job,(YardPad){.connected=1});yp_configure(&y,0,0);yp_configure(&y,1,0);}
static void visit(int x,int z){y.eye=(Vec){x*96.f,1.86f,z*96.f+4};tick(0,1);}
static void inventory(void){
    start(Y_NIGHT);int bays=0,parts=0,supports=0,spans=0,cars=0;YardFurnishing f[Y_FURNITURE_SLOTS];
    for(int i=0;i<y.count;i++){
        if(y.body[i].kind==Y_ROOM){bays++;int n=yard_furnishings(&y,i,f);assert(n<=Y_FURNITURE_SLOTS);parts+=n;
            for(int a=0;a<n;a++){assert(f[a].owner==i&&f[a].slot==a&&f[a].state==Y_FIXED);assert(f[a].r.x>0&&f[a].r.y>0&&f[a].r.z>0);
                assert(fabsf(f[a].p.x-y.body[i].p.x)+f[a].r.x<=y.body[i].r.x+.5f);
                assert(fabsf(f[a].p.z-y.body[i].p.z)+f[a].r.z<=y.body[i].r.z+.5f);
                assert(f[a].r.x*f[a].r.x+f[a].r.y*f[a].r.y+f[a].r.z*f[a].r.z<Y_FURNITURE_RADIUS*Y_FURNITURE_RADIUS);}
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
static int fixture_reference(Vec from,Vec next,const YardFurnishing *f){
    Vec p=f->p,r=yard_furniture_bounds(f);float radius=.2f;
    if(p.y+r.y<=next.y+.11f||p.y-r.y>=next.y+1.94f)return 0;
    float dx=fabsf(next.x-p.x),dz=fabsf(next.z-p.z),rx=r.x+radius,rz=r.z+radius;
    if(dx>=rx||dz>=rz)return 0;
    float ox=fabsf(from.x-p.x),oz=fabsf(from.z-p.z);
    return !(ox<rx&&oz<rz&&((dx>ox+.00001f&&(from.x-p.x)*(next.x-p.x)>=0)||(dz>oz+.00001f&&(from.z-p.z)*(next.z-p.z)>=0)));
}
static void fixture_navigation(int bay,const YardFurnishing *f,int count,float foot){
    for(int sample=0;sample<8&&count;sample++){
        const YardFurnishing *part=f+(sample*7)%count;
        Vec from={part->p.x,foot,part->p.z},next=from;
        float sign=sample&1?-1.f:1.f;
        if(sample&2){from.x+=sign*(part->r.x+.27f);next.x+=sign*(part->r.x+.11f);}
        else{from.z+=sign*(part->r.z+.27f);next.z+=sign*(part->r.z+.11f);}
        if(sample&4)from=(Vec){part->p.x,foot,part->p.z};
        int expected=0;for(int i=0;i<count;i++)expected|=fixture_reference(from,next,f+i);
        assert(yard_furniture_blocks_walk(&y,bay,from,next,.2f)==expected);
    }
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
            for(int a=0;a<n;a++){
                assert(fabsf(f[a].p.x-y.body[i].p.x)+f[a].r.x<=y.body[i].r.x+.5f);
                assert(fabsf(f[a].p.z-y.body[i].p.z)+f[a].r.z<=y.body[i].r.z+.5f);
                assert(f[a].r.x*f[a].r.x+f[a].r.y*f[a].r.y+f[a].r.z*f[a].r.z<Y_FURNITURE_RADIUS*Y_FURNITURE_RADIUS);
            }
            fixture_navigation(i,f,n,(i/p.width)*3);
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
static void walls(void){
    start(Y_NIGHT);int bay=y.building[1].first;YardMember wall;
    assert(yard_member(y.building+1,y.body+bay,bay,13,&wall));
    y.eye=(Vec){-15,1.86f,-18.66f};y.yaw=0;y.pitch=0;
    tick(Y_UP,12);assert(y.eye.z<wall.p.z-wall.r.z);
    assert(!(y.body[bay].broken&(1u<<13)));
    Vec from={wall.p.x,0,wall.p.z-.03f},next={wall.p.x,0,wall.p.z+.12f};
    assert(yard_walk_blocked(&y,from,next,.2f,0));
    y.body[bay].broken|=1u<<13;tick(Y_UP,4);assert(y.eye.z>wall.p.z+wall.r.z);
    puts("YARD_CITY_WALL_PASS exterior radius, same-side escape, broken-wall passage");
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
    yf_spawn(&y.fragments,p,(Vec){.7f,.12f,.9f},(Vec){0},YM_BRICK,0xaabbcc,(Vec){0});
    YFragment *f=y.fragments.body;f->roll=.57f;f->tilt=-.71f;tick(0,300);
    float half=fabsf(sinf(f->roll)*cosf(f->tilt))*f->r.x+fabsf(cosf(f->roll)*cosf(f->tilt))*f->r.y+fabsf(sinf(f->tilt))*f->r.z;
    assert(f->state==2 && f->support && fabsf(f->p.y-3-half)<.001f);
    assert(fabsf(yf_bounds(f).y-half)<.00001f);
    y.body[bay].broken|=1u|(1u<<16);tick(0,60);assert(y.fragments.body[0].p.y<2.9f);
    puts("YARD_CITY_FRAGMENT_SUPPORT_PASS rotated rubble rests at actual slab height and wakes on break");
}
static void rest_impact(void){
    start(Y_NIGHT);int bay=y.building[1].first;
    yard_furniture_hold(&y,bay,0);int a=y.furnishings[bay][0].support-1;
    y.furnitureMotion[a].p=(Vec){70,2,-70};yard_furniture_throw(&y,bay,0,(Vec){0});
    for(int i=0;i<300;i++)yard_furniture_step(&y,1.f/60);
    YardFurnishing f;assert(yard_furniture_at(&y,bay,0,&f)&&f.state==Y_REST);
    Vec r=yard_furniture_bounds(&f),p={f.p.x-r.x-.05f,f.p.y,f.p.z},v={20,0,0};
    yard_furniture_impact(&y,p,(Vec){.2f,.2f,.2f},&v,20,-1,-1);
    assert(y.furnishings[bay][0].state==Y_LOOSE&&y.furnishings[bay][0].damage>0);
    assert(v.x<20&&v.x>0);puts("YARD_CITY_REST_IMPACT_PASS detached street furniture remains physical");
}
static void motion_budget(void){
    start(Y_NIGHT);int held=y.building[1].first;yard_furniture_hold(&y,held,0);
    for(int i=0;i<YF_CAP;i++)yf_spawn(&y.fragments,(Vec){0,10,0},(Vec){.1f,.1f,.1f},(Vec){0},YM_BRICK,0,(Vec){0});
    int released=0;
    for(int i=0;i<y.bridge&&released<1200;i++){
        YardFurnishing f[Y_FURNITURE_SLOTS];int n=yard_furnishings(&y,i,f);
        for(int s=0;s<n&&released<1200;s++)if(i!=held||s){
            yard_furniture_throw(&y,i,s,(Vec){0,1,0});released++;
            int active=YF_CAP;for(int k=0;k<y.furnitureActive;k++)active+=y.furnitureMotion[k].owner!=UINT16_MAX;
            assert(active<=Y_MOTION_ACTIVE);
        }
    }
    assert(released==1200&&y.furnishings[held][0].state==Y_HELD);
    int resting=0;for(unsigned k=0;k<y.furnitureChangedCount;k++){unsigned id=y.furnitureChanged[k];resting+=y.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS].state==Y_REST;}
    int capacity=Y_MOTION_ACTIVE-YF_CAP;if(capacity>Y_FURNITURE_ACTIVE)capacity=Y_FURNITURE_ACTIVE;
    assert(resting>=1201-capacity);
    rest_index_ok();
#ifdef GH_HANDHELD_DS
    for(int i=0;i<y.furnitureActive;i++)if(y.furnitureMotion[i].owner!=UINT16_MAX)y.furnitureMotion[i].p=y.eye;
    int far=y.building[Y_HOME_BUILDINGS-1].first;assert(y.furnishings[far][0].state==Y_FIXED);
    yard_furniture_throw(&y,far,0,(Vec){0,2,0});assert(y.furnishings[far][0].state==Y_REST);
    assert(y.furnishings[held][0].state==Y_HELD);
    YardFurnishing sleeping;assert(yard_furniture_at(&y,far,0,&sleeping));Vec box=yard_furniture_bounds(&sleeping);
    Vec strike={sleeping.p.x-box.x-.05f,sleeping.p.y,sleeping.p.z},velocity={20,0,0};
    yard_furniture_impact(&y,strike,(Vec){.2f,.2f,.2f},&velocity,20,-1,-1);
    assert(y.furnishings[far][0].state==Y_REST&&y.furnishings[far][0].damage>0);
    yard_furniture_hold(&y,far,0);assert(y.furnishings[far][0].state==Y_HELD&&y.furnishings[held][0].state==Y_HELD);rest_index_ok();
    YFragmentPool pool={0};
    for(int i=0;i<YF_CAP;i++)yf_spawn(&pool,(Vec){i,1,0},(Vec){.1f,.1f,.1f},(Vec){0},YM_BRICK,0,(Vec){0});
    yf_spawn(&pool,(Vec){1000,1,0},(Vec){.1f,.1f,.1f},(Vec){0},YM_BRICK,0,(Vec){0});assert(pool.body[YF_CAP-1].p.x==YF_CAP-1);
    yf_spawn(&pool,(Vec){0,1,0},(Vec){.1f,.1f,.1f},(Vec){0},YM_BRICK,0,(Vec){0});assert(pool.body[YF_CAP-1].p.x==0);
#endif
    printf("YARD_CITY_MOTION_PASS combined %d budget settles identities and preserves held parts\n",Y_MOTION_ACTIVE);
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
static void journal_bytes(void){
    start(Y_NIGHT);unsigned changed=0;
    for(int town=1;town<=32&&!y.persistenceFull;town++){
        visit(town*3,0);changed=0;
        for(int i=y.homeCount;i<y.count;i++){
            y.body[i].memberDamage[9]=1;YardFurnishing f[Y_FURNITURE_SLOTS];int n=yard_furnishings(&y,i,f);
            for(int s=0;s<n;s++){yard_furniture_damage(&y,i,s,1,(Vec){0});changed++;}
        }
        visit(0,0);
    }
    assert(y.persistenceFull&&y.townRecords<Y_TOWN_CACHE&&y.townBytes<=Y_TOWN_BYTES);
    unsigned records=y.townRecords,bytes=y.townBytes;int town=y.townX;Vec anchor=y.eye;
    for(int retry=0;retry<8;retry++){
        visit(0,0);assert(y.persistenceFull&&y.townX==town&&y.eye.x==anchor.x);
        assert(y.townRecords==records&&y.townBytes==bytes&&y.furnitureChangedCount==changed);
        for(unsigned k=0;k<y.furnitureChangedCount;k++){unsigned id=y.furnitureChanged[k];assert(id<Y_BODIES*Y_FURNITURE_SLOTS);assert(y.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS].state==Y_SPENT);}
    }
    puts("YARD_CITY_JOURNAL_BYTES_PASS arena exhaustion and repeated travel preserve every changed identity");
}
int main(void){inventory();plans();stairs();walls();finite_parts();structural_floor();input_winch();foreign_floor();rail();motion_budget();journal();journal_bytes();rest_impact();puts("YARD_CITY_PASS");return 0;}
