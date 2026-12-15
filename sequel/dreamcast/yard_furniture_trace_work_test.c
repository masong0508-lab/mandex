/* Deferred fittings in one bay share a broad-phase query. Compare the
   actual targeted fixture/distance with an independent ordered full scan
   while counting production broad-phase calls, including live mutations. */
#include "yard_furniture.c"
#include <assert.h>
#include <stdio.h>

static Yard world;
static unsigned measured,coarse_calls,hits;
void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *function,void *caller){
    (void)caller;
    if(measured&&function==(void *)changed_ray_near)coarse_calls++;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *function,void *caller){
    (void)function;(void)caller;
}
static int original_axis(float d,float r,float v,float *lo,float *hi){
    if(fabsf(v)<.00001f)return fabsf(d)<=r;
    float a=(d-r)/v,b=(d+r)/v;if(a>b){float c=a;a=b;b=c;}
    if(a>*lo)*lo=a;
    if(b<*hi)*hi=b;
    return *hi>=*lo;
}
static float original_trace(Vec eye,Vec aim,float best,int *bay,int *slot){
    for(unsigned rank=0;rank<world.furnitureChangedCount;rank++){
        unsigned id=world.furnitureChanged[rank];int owner=id/Y_FURNITURE_SLOTS,part=id%Y_FURNITURE_SLOTS;
        int state=world.furnishings[owner][part].state;
        if(state==Y_FIXED||state==Y_SPENT||state==Y_HELD)continue;
        YardFurnishing f;assert(yard_furniture_at(&world,owner,part,&f));
        Vec r=yard_furniture_bounds(&f);float lo=0,hi=best;
        if(original_axis(f.p.x-eye.x,r.x,aim.x,&lo,&hi)&&original_axis(f.p.y-eye.y,r.y,aim.y,&lo,&hi)&&
           original_axis(f.p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=owner;*slot=part;}
    }
    return best;
}
static void setup(int side){
    memset(&world,0,sizeof world);world.count=24;world.buildingCount=1;
    world.building[0]=(Facade){.first=0,.end=24,.width=3,.depth=11,.plan=YP_TOWER,.side=side,.front=-1};
    for(int bay=0;bay<world.count;bay++){
        Piece *b=world.body+bay;
        *b=(Piece){.kind=Y_ROOM,.state=Y_FALL,.group=0,
            .p={side?0:3.f*(bay%3-1),1.5f+3.f*(bay/3),side?3.f*(bay%3-1):0},
            .r={side?5.5f:1.5f,1.5f,side?1.5f:5.5f},.roll=(bay%3-1)*.05f,.tilt=(bay%7-3)*.056f};
        YardFurnishing parts[Y_FURNITURE_SLOTS];int n=yard_furnishings(&world,bay,parts);
        for(int slot=0;slot<n;slot++){
            world.furnishings[bay][slot].state=Y_FALL;
            world.furnitureChanged[world.furnitureChangedCount++]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
        }
    }
    assert(world.furnitureChangedCount>(unsigned)world.count*16);
}
static void compare(Vec eye,Vec aim,float reach){
    int original_bay=-1,original_slot=-1,bay=-1,slot=-1;
    float expected=original_trace(eye,aim,reach,&original_bay,&original_slot);
    measured=1;float actual=yard_furniture_trace(&world,eye,aim,reach,&bay,&slot);measured=0;
    assert(actual==expected&&bay==original_bay&&slot==original_slot);
    if(slot>=0)hits++;
}
static void bounded(void){
    setup(0);coarse_calls=0;
    compare((Vec){0,1.86f,-14},(Vec){0,0,1},86);
    printf("YARD_FURNITURE_TRACE_REUSE parts=%u bays=%d broad_queries=%u\n",world.furnitureChangedCount,world.count,coarse_calls);fflush(stdout);
    assert(coarse_calls<=(unsigned)world.count);
}
static void mutations(void){
    unsigned queries=0;
    for(int side=-1;side<=1;side++)for(int mode=0;mode<4;mode++){
        setup(side);
        for(unsigned rank=0;rank<world.furnitureChangedCount;rank++){
            unsigned id=world.furnitureChanged[rank];int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
            YardFurnitureState *s=&world.furnishings[bay][slot];
            if(mode>=1&&slot%7==0){
                s->x=(slot-12)*64;s->y=(bay%4)*64;s->z=(bay%5-2)*64;
                s->roll=(int8_t)(slot*3);s->tilt=(int8_t)(bay*5);
                world.furniturePendingStored[bay]|=UINT64_C(1)<<slot;
            }
            if(mode>=2&&slot%11==0)s->state=Y_REST;
            if(mode>=3&&rank<Y_FURNITURE_ACTIVE){
                s->state=Y_LOOSE;s->support=(uint16_t)(rank+1);
                world.furnitureMotion[rank]=(YardFurnitureMotion){.owner=(uint16_t)bay,.slot=(uint8_t)slot,
                    .p={12.f-(float)rank*.5f,2+(rank%5)*.5f,-5+(rank%9)*.3f},.roll=.13f,.tilt=-.27f};
            }
        }
        for(int n=0;n<64;n++){
            if(n==16)for(int bay=0;bay<world.count;bay++){world.body[bay].state=Y_REST;world.body[bay].p.y=.7f;}
            if(n==32)for(int bay=0;bay<world.count;bay++){world.body[bay].p.x+=8;world.body[bay].roll+=.3f;world.body[bay].tilt-=.17f;}
            if(n==48)for(int bay=0;bay<world.count;bay++)world.furniturePendingStored[bay]^=UINT64_C(1)<<1;
            float yaw=n*.371f,pitch=(n%17-8)*.11f;
            Vec aim={sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
            Vec eye={(n%11-5)*2.3f,.2f+(n%19)*.9f,(n%13-6)*1.7f};
            compare(eye,aim,86);queries++;
            if(n%8==0){compare(eye,(Vec){aim.x*2,aim.y*2,aim.z*2},180);queries++;}
        }
        /* Direct rays through physical parts complement the free camera
           rays above, including exact coordinate-axis edge handling. */
        for(unsigned rank=0;rank<world.furnitureChangedCount;rank+=19){
            unsigned id=world.furnitureChanged[rank];YardFurnishing f;
            assert(yard_furniture_at(&world,id/Y_FURNITURE_SLOTS,id%Y_FURNITURE_SLOTS,&f));
            compare((Vec){f.p.x-4,f.p.y,f.p.z},(Vec){1,0,0},86);queries++;
            compare((Vec){f.p.x,f.p.y+4,f.p.z},(Vec){0,-1,0},86);queries++;
        }
    }
    assert(hits>100);
    printf("YARD_FURNITURE_TRACE_EXACT_PASS %u rays, %u hits with stored, moving and resting parts, changed parent poses and query fallback\n",queries,hits);
}
int main(void){bounded();mutations();return 0;}
