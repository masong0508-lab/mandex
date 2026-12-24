/* Compare accelerated targeting with the original ordered full scan.
   This translation unit includes the production file to exercise its
   private trace directly; gameplay continues to call it through tick. */
#include "yard.c"
#include <assert.h>
#include <stdio.h>
static Yard world;
static Yard reference;
static unsigned cases, random_state=0x74931u;
static float random_unit(void){random_state=random_state*1664525u+1013904223u;return (random_state>>8)*(1.f/16777216);}
static int original_axis(float d,float r,float v,float *lo,float *hi){
    if(fabsf(v)<.00001f)return fabsf(d)<=r;
    float a=(d-r)/v,b=(d+r)/v;if(a>b){float c=a;a=b;b=c;}
    if(a>*lo)*lo=a;
    if(b<*hi)*hi=b;
    return *hi>=*lo;
}
static float original_furniture(const Yard *y,Vec eye,Vec aim,float best,int *bay,int *slot){
    for(int i=0;i<y->count;i++){
        const Piece *b=y->body+i;if(b->kind!=Y_ROOM||b->state!=Y_FIXED)continue;
        float lo=0,hi=best;
        if(!original_axis(b->p.x-eye.x,b->r.x+.5f,aim.x,&lo,&hi)||
           !original_axis(b->p.z-eye.z,b->r.z+.5f,aim.z,&lo,&hi)||
           !original_axis(b->p.y-eye.y,b->r.y+1.5f,aim.y,&lo,&hi))continue;
        YardFurnishing furniture[Y_FURNITURE_SLOTS];int n=yard_furnishings(y,i,furniture);
        for(int a=0;a<n;a++)if(y->furnishings[i][a].state==Y_FIXED){
            const YardFurnishing *f=furniture+a;Vec r=yard_furniture_bounds(f);lo=0;hi=best;
            if(original_axis(f->p.x-eye.x,r.x,aim.x,&lo,&hi)&&original_axis(f->p.y-eye.y,r.y,aim.y,&lo,&hi)&&
               original_axis(f->p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
        }
    }
    for(unsigned j=0;j<y->furnitureChangedCount;j++){
        unsigned id=y->furnitureChanged[j];int i=id/Y_FURNITURE_SLOTS,a=id%Y_FURNITURE_SLOTS;
        const YardFurnitureState *s=&y->furnishings[i][a];if(s->state==Y_FIXED||s->state==Y_SPENT||s->state==Y_HELD)continue;
        YardFurnishing f;if(!yard_furniture_at(y,i,a,&f))continue;Vec r=yard_furniture_bounds(&f);float lo=0,hi=best;
        if(original_axis(f.p.x-eye.x,r.x,aim.x,&lo,&hi)&&original_axis(f.p.y-eye.y,r.y,aim.y,&lo,&hi)&&
           original_axis(f.p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
    }
    return best;
}
static float original_trace(Yard *y){
    Vec v=y->aim,p=y->eye;
    float ix=reciprocal(v.x),iy=reciprocal(v.y),iz=reciprocal(v.z),best=86;
    y->target=y->targetPart=y->targetMember=y->targetLayer=y->targetFragment=-1;
    for(int i=0;i<y->count;i++){
        Piece *b=y->body+i;float lo=0,hi=best;
        if((b->kind==Y_SLAB&&b->state!=Y_FIXED)||(b->kind==Y_ROOM&&b->broken&&b->state!=Y_FIXED&&b->state!=Y_FALL))continue;
        if(i!=y->held&&b->group>=0&&b->state==Y_FIXED){
            Facade *g=y->building+b->group;
            if(!slab(b->p.z-p.z,b->r.z+.04f,iz,&lo,&hi)||!slab(b->p.x-p.x,b->r.x+.04f,ix,&lo,&hi)||
               !slab(b->p.y-p.y,b->r.y+1.25f,iy,&lo,&hi))continue;
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                int count=yard_construction_count(g,b,i,slot);
                for(int part=0;part<count;part++){
                    YardMember m;if(!yard_construction_part(g,b,i,slot,part,&m))continue;
                    if(member_ray(&m,p,v,best,&lo)){y->target=i;y->targetMember=slot;y->targetLayer=part;best=lo;}
                }
            }
            continue;
        }
        if(i!=y->held&&slab(b->p.z-p.z,b->r.z,iz,&lo,&hi)&&slab(b->p.x-p.x,b->r.x,ix,&lo,&hi)&&
           slab(b->p.y-p.y,b->r.y,iy,&lo,&hi)&&hi>0&&lo<best){y->target=i;y->targetMember=y->targetLayer=-1;best=lo;}
    }
    best=original_furniture(y,p,v,best,&y->target,&y->targetPart);
    if(y->targetPart>=0)y->targetMember=y->targetLayer=-1;
    for(int i=0;i<y->fragments.count;i++){
        const YFragment *f=y->fragments.body+i;if(!f->state||f->state==3)continue;
        YardMember m=fragment_member(f);float distance;
        if(member_ray(&m,p,v,best,&distance)){
            best=distance;y->target=y->targetPart=y->targetMember=y->targetLayer=-1;
            y->targetFragment=i;y->targetFragmentSerial=f->serial;
        }
    }
    return best;
}
static void compare(Vec eye,Vec aim){
    world.eye=eye;world.aim=aim;
    float expected=original_trace(&world);int body=world.target,part=world.targetPart,member=world.targetMember;
    int layer=world.targetLayer,fragment=world.targetFragment;
    float actual=trace(&world);cases++;
    if(actual!=expected||world.target!=body||world.targetPart!=part||world.targetMember!=member||
       world.targetLayer!=layer||world.targetFragment!=fragment){
        fprintf(stderr,"Ray mismatch case=%u eye=%g,%g,%g aim=%g,%g,%g actual=%g/%d/%d/%d expected=%g/%d/%d/%d\n",
            cases,eye.x,eye.y,eye.z,aim.x,aim.y,aim.z,actual,world.target,world.targetPart,world.targetMember,expected,body,part,member);
        assert(0);
    }
}
static void rays(float x,float z){
    for(int i=0;i<360;i++){
        Vec eye={x-70+140*random_unit(),.1f+45*random_unit(),z-65+145*random_unit()};
        float yaw=random_unit()*6.2831853f,pitch=(random_unit()-.5f)*2.6f;
        Vec aim={sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
        if(i%12<6){int axis=i%3,sign=i%2?1:-1;aim=(Vec){axis==0?sign:0,axis==1?sign:0,axis==2?sign:0};}
        compare(eye,aim);
    }
    for(int b=0;b<world.count;b++)if(world.body[b].kind==Y_ROOM&&world.body[b].state==Y_FIXED){
        YardFurnishing f[Y_FURNITURE_SLOTS];int n=yard_furnishings(&world,b,f);if(!n)continue;
        const YardFurnishing *p=f+(b%n);
        compare((Vec){p->p.x+4,p->p.y,p->p.z},(Vec){-1,0,0});
        compare((Vec){p->p.x,p->p.y+4,p->p.z},(Vec){0,-1,0});
    }
}
static void batch_targets(void){
    static const unsigned keys[]={0,Y_UP,Y_RIGHT,Y_A,0,Y_X,Y_X,0,0,Y_B,Y_B,Y_FOCUS,0};
    unsigned batches=0;
    for(int job=0;job<Y_JOBS;job++)for(int tools=0;tools<2;tools++){
        memset(&world,0,sizeof world);yard_enter_story(&world,job,(YardPad){.connected=1});
        world.tools=tools;memcpy(&reference,&world,sizeof world);
        for(int i=0;i<104;i++){
            YardPad pad={.connected=1,.keys=keys[(i/2)%(sizeof keys/sizeof *keys)],.x=i%7==0?18:0};
            yard_update(&world,pad,4);
            /* The old controller performed this same ordered four-step
               batch, querying the target on every intermediate tick. */
            reference.events=0;
            unsigned pressed=pad.keys&~reference.previous;
            reference.previous=pad.keys;reference.blocked&=pad.keys;
            pad.keys&=~reference.blocked;reference.pressed|=pressed&~reference.blocked;
            for(unsigned n=0;n<4;n++){
                YardPad effective=pad;
                effective.keys|=reference.pressed&(Y_A|Y_B|Y_X|Y_PULSE|Y_UP|Y_DOWN|Y_LEFT|Y_RIGHT);
                tick(&reference,effective,reference.pressed,1);reference.pressed=0;
            }
            /* Compare the whole state, including targets, simulation,
               residents, journal, action events and the random stream. */
            if(memcmp(&world,&reference,sizeof world)){
                fprintf(stderr,"Batch target mismatch job=%d tools=%d batch=%d\n",job,tools,i);
                assert(0);
            }
            batches++;
        }
    }
    printf("YARD_TRACE_BATCH_PASS %u four-tick batches match the original full-query state\n",batches);
}
int main(void){
    for(int job=0;job<Y_JOBS;job++){
        memset(&world,0,sizeof world);yard_enter_story(&world,job,(YardPad){.connected=1});
        rays(0,0);
        int first=world.building[1].first;YardFurnishing f;
        assert(yard_furniture_at(&world,first,0,&f));
        yard_furniture_hold(&world,first,0);
        yard_furniture_throw(&world,first,0,(Vec){8,6,4});
        for(int n=0;n<12;n++)yard_update(&world,(YardPad){.connected=1},1);
        for(int b=0;b<world.count;b+=7)if(world.body[b].kind==Y_ROOM)world.body[b].broken|=(1u<<9)|(1u<<10);
        rays(0,0);
    }
    memset(&world,0,sizeof world);yard_enter_story(&world,Y_NIGHT,(YardPad){.connected=1});
    world.eye=(Vec){864,1.86f,868};yard_update(&world,(YardPad){.connected=1},1);
    assert(world.buildingCount>Y_HOME_BUILDINGS);rays(864,868);
    printf("YARD_TRACE_PASS %u exact ordered rays, six jobs, interiors, roof parts, moved parts and streamed town\n",cases);
    batch_targets();
    return 0;
}
