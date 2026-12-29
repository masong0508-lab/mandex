#include <assert.h>
#include <stdio.h>
#include <string.h>
#define GH_HANDHELD_DS 1
#define ARM9 1
/* Count the real decoder and capture the actual GPU submissions. No world
   geometry, visibility, material calculation or furniture lookup is replaced. */
#include "yard_render.c"
#include "../dreamcast/yard_furniture.c"

typedef struct {
    GhDsFixedVertex vertex[4];
    unsigned color;
    int material,lu,lv,ln,detail,bump;
} FurnitureFace;
static FurnitureFace actual[2048],expected[2048];
static unsigned face_count,decode_count;
static Yard world,before;

void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *function,void *caller){
    (void)caller;if(function==(void *)decode_furnishing)decode_count++;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *function,void *caller){
    (void)function;(void)caller;
}
void gh_ds_gpu_fixed_quad(const GhDsFixedVertex v[4],unsigned color,int material,
                         int lu,int lv,int ln,int detail,int bump){
    assert(face_count<sizeof actual/sizeof *actual);
    FurnitureFace *f=actual+face_count++;memset(f,0,sizeof *f);
    memcpy(f->vertex,v,sizeof f->vertex);f->color=color;f->material=material;
    f->lu=lu;f->lv=lv;f->ln=ln;f->detail=detail;f->bump=bump;
}
void gh_ds_gpu_packet(GhDsGpuPacket *packet,const GhDsFixedVertex v[4],unsigned color,
                      int material,int lu,int lv,int ln,int detail,int bump){
    FurnitureFace f={0};memcpy(f.vertex,v,sizeof f.vertex);f.color=color;f.material=material;
    f.lu=lu;f.lv=lv;f.ln=ln;f.detail=detail;f.bump=bump;
    _Static_assert(sizeof f<=sizeof *packet,"recorded face fits packet");
    memset(packet,0,sizeof *packet);memcpy(packet,&f,sizeof f);
}
void gh_ds_gpu_submit(const GhDsGpuPacket *packet){
    FurnitureFace f;memcpy(&f,packet,sizeof f);
    gh_ds_gpu_fixed_quad(f.vertex,f.color,f.material,f.lu,f.lv,f.ln,f.detail,f.bump);
}
static void camera_for(const Piece *b,int bump,int limit){
    Vec eye={b->p.x,b->p.y+.3f,b->p.z-7};
    render=(Render){.eye=eye,.cy=1,.cp=1,.low=1,.bump=bump,.limit=limit,
        .material_level=-1,.object_cache=-1};
    view_basis();
    render.eye_fixed[0]=fixed(eye.x,7);render.eye_fixed[1]=fixed(eye.y,7);render.eye_fixed[2]=fixed(eye.z,7);
    for(int a=0;a<3;a++){
        int cell=render.eye_fixed[a]+96*64;
        cell=cell>=0?cell/(96*128):-((-cell+96*128-1)/(96*128));
        render.origin_fixed[a]=cell*(96*128);render.eye_relative[a]=render.eye_fixed[a]-render.origin_fixed[a];
        for(int j=0;j<3;j++){
            float v=j==0?render.view[a].x:j==1?render.view[a].y:render.view[a].z;
            render.view_fixed[a][j]=fixed(v,12);
        }
    }
    face_count=decode_count=0;
}
/* Pre-change room furnishing path. Architecture is suppressed in the
   fixture, so the renderer's remaining submissions are exactly these parts. */
static void reference_room(const Yard *y,int bay){
    YardFurnishing parts[Y_FURNITURE_SLOTS];int n=yard_furnishings(y,bay,parts);
    for(int i=0;i<n&&render.stats.faces<(unsigned)render.limit;i++){
        const YardFurnishing *f=parts+i;if(f->state!=Y_FIXED)continue;
        if(!visible(f->p,f->r,render.low?24:32))continue;
        unsigned old=render.stats.faces;
        box(f->p,f->r,f->roll,f->tilt,f->color,f->material,f->anchor);
        if(render.stats.faces>old)render.stats.furniture++;
    }
}
/* Pre-change changed-list path retains authored order and the same cache
   identity, visibility and GPU face budget. */
static void reference_fragments(const Yard *y){
    for(unsigned i=0;i<y->furnitureChangedCount&&render.stats.faces<(unsigned)render.limit;i++){
        unsigned key=y->furnitureChanged[i];YardFurnishing f;
        if(!yard_furniture_at(y,(int)(key/Y_FURNITURE_SLOTS),(int)(key%Y_FURNITURE_SLOTS),&f)||
           f.state==Y_FIXED||f.state==Y_SPENT)continue;
        unsigned old=render.stats.faces;
        int owner=(int)(key/Y_FURNITURE_SLOTS),slot=(int)(key%Y_FURNITURE_SLOTS);
        int stable=f.state==Y_REST||(f.state==Y_FALL&&
            ((y->furniturePendingStored[owner]&(UINT64_C(1)<<slot))||
             (y->body[owner].state!=Y_FALL&&y->body[owner].state!=Y_LOOSE)));
        render.object_cache=stable?Y_BODIES*3+(int)key:-1;render.object_slot=0;
        box(f.p,f.r,f.roll,f.tilt,f.color,f.material,f.anchor);render.object_cache=-1;
        if(render.stats.faces>old)render.stats.furniture++;
    }
    fragment_parts(y,0);
    for(int i=0;i<Y_CHIPS&&render.stats.faces<(unsigned)render.limit;i++){
        const Chip *c=y->chips+i;if(c->life<=0)continue;
        box(c->p,(Vec){.055f,.055f,.055f},0,0,c->color,YM_CONCRETE,(Vec){0});
    }
}
static void compare_frame(int bay,int changed,int bump,int limit,int required_decodes){
    camera_for(world.body+bay,bump,limit);
    if(changed)reference_fragments(&world);else reference_room(&world,bay);
    unsigned count=face_count;memcpy(expected,actual,count*sizeof *actual);
    GhYardRenderStats stats=render.stats;
    camera_for(world.body+bay,bump,limit);
    if(changed)fragments(&world);else room(&world,bay,0);
    assert(face_count==count&&!memcmp(actual,expected,count*sizeof *actual));
    assert(!memcmp(&stats,&render.stats,sizeof stats));
    assert(!memcmp(&world,&before,sizeof world));
    if(limit==1150&&decode_count!=(unsigned)required_decodes){
        fprintf(stderr,"FURNITURE_RENDER_DEAD_DECODE %s: decoded%u, required%d\n",
            changed?"changed-list":"room",decode_count,required_decodes);
        assert(decode_count==(unsigned)required_decodes);
    }
}
static void compare_fixed_query(int bay){
    YardFurnishing all[Y_FURNITURE_SLOTS],want[Y_FURNITURE_SLOTS],got[Y_FURNITURE_SLOTS];
    memset(want,0xa5,sizeof want);memset(got,0xa5,sizeof got);
    int count=yard_furnishings(&world,bay,all),fixed_count=0;
    for(int i=0;i<count;i++)if(all[i].state==Y_FIXED)want[fixed_count++]=all[i];
    decode_count=0;
    assert(yard_furnishings_fixed(&world,bay,got)==fixed_count);
    /* Include the untouched output tail, as well as every retained owner,
       authored slot, pose, material and bump-map anchor. */
    assert(!memcmp(want,got,sizeof got));
    assert(decode_count==(unsigned)fixed_count);
    assert(!memcmp(&world,&before,sizeof world));
}
int main(int argc,char **argv){
    int only_room=argc>1&&!strcmp(argv[1],"--room");
    unsigned cases=0,query_cases=0;
    for(int job=0;job<Y_JOBS;job++){
        memset(&world,0,sizeof world);yard_enter_story(&world,job,(YardPad){.connected=1});
        world.fragments.count=0;memset(world.chips,0,sizeof world.chips);
        for(int building=0;building<world.buildingCount;building++){
            const Facade *g=world.building+building;int bay=g->first;
            YardFurnishing original[Y_FURNITURE_SLOTS];int n=yard_furnishings(&world,bay,original);
            if(n<8)continue;
            Piece saved=world.body[bay];
            world.body[bay].broken=(1u<<Y_MEMBER_COUNT)-1;
            for(int pattern=0;pattern<3;pattern++){
                int fixed_count=0,changed_count=0;world.furnitureChangedCount=(unsigned)n+1;
                world.furniturePendingStored[bay]=0;
                for(int slot=0;slot<n;slot++){
                    YardFurnitureState *s=&world.furnishings[bay][slot];
                    int state=pattern==0?Y_FIXED:pattern==1?Y_SPENT:slot%6;
                    *s=(YardFurnitureState){.state=(uint8_t)state,
                        .x=(int32_t)(original[slot].p.x*64),.z=(int32_t)(original[slot].p.z*64),
                        .y=(int16_t)(original[slot].p.y*64),.roll=(int8_t)(slot%5-2),.tilt=(int8_t)(slot%7-3)};
                    if(state==Y_FALL&&slot%2)world.furniturePendingStored[bay]|=UINT64_C(1)<<slot;
                    world.furnitureChanged[slot]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
                    fixed_count+=state==Y_FIXED;changed_count+=state!=Y_FIXED&&state!=Y_SPENT;
                }
                /* The old accessor rejected an invalid changed identity;
                   the earlier state check must retain that safe rejection. */
                world.furnitureChanged[n]=UINT16_MAX;
                before=world;
                compare_fixed_query(bay);query_cases++;
                for(int bump=0;bump<2;bump++)for(int budget=0;budget<2;budget++){
                    int limit=budget?1150:5;
                    compare_frame(bay,0,bump,limit,fixed_count);
                    if(!only_room)compare_frame(bay,1,bump,limit,changed_count);
                    cases+=only_room?1:2;
                }
            }
            world.body[bay]=saved;
        }
        before=world;
        compare_fixed_query(-1);compare_fixed_query(world.count);compare_fixed_query(Y_BODIES);
        query_cases+=3;
    }
    printf("FURNITURE_RENDER_WORK_PASS %u exact packet/stats/world cases, %u complete query/slot/tail cases, all6 jobs, mixed finite states, bump and budgets\n",cases,query_cases);
    return 0;
}
