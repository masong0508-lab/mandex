#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "yard.h"
static int recorded_lookup(const Yard *y,int bay,int slot,YardFurnishing *out);
#define yard_furniture_at recorded_lookup
#include "yard_pvr.c"
#undef yard_furniture_at
#include "yard_furniture.c"

static Yard world,before;
static pvr_vertex_t actual[4096],expected[4096],expected_raised[B_VERTS];
static BumpFace expected_candidates[B_FACES];
static int selected[96],expected_selected[96];
static unsigned vertex_count,decode_count,anchor_count,rotation_count,range_count,recipe_count,selected_count;
static unsigned reference_work,actual_work,range_work,recipe_work;
#include "yard_furniture_view_test.h"
static int recorded_lookup(const Yard *y,int bay,int slot,YardFurnishing *out){
    int found=yard_furniture_at(y,bay,slot,out);
    if(faceLimit&&found){assert(selected_count<96);selected[selected_count++]=bay*Y_FURNITURE_SLOTS+slot;}
    return found;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *function,void *caller){
    (void)caller;if(function==(void *)decode_furnishing)decode_count++;
    if(function==(void *)authored_anchor)anchor_count++;
    if(function==(void *)rotated)rotation_count++;
    if(function==(void *)yard_furniture_render_range)range_count++;
    if(function==(void *)furniture_recipe_range)recipe_count++;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *function,void *caller){
    (void)function;(void)caller;
}
int pvr_prim(void *data,int size){
    assert(size>=0&&size%(int)sizeof(pvr_vertex_t)==0);
    unsigned n=(unsigned)size/sizeof(pvr_vertex_t);assert(vertex_count+n<sizeof actual/sizeof *actual);
    memcpy(actual+vertex_count,data,(size_t)size);vertex_count+=n;return 0;
}
static void camera_view(FurnitureTestCamera v){
    float cut=v.cut>0?fminf(1,fminf((3.1f-v.cut)*2.8f,v.cut*1.8f)):0;cut=cut*cut*(3-2*cut);
    float yaw=v.yaw*(1-cut),pitch=v.pitch*(1-cut)+.24f*cut;
    eye=(Vec){v.eye.x*(1-.55f*cut),v.eye.y+4.3f*cut,v.eye.z-16*cut};
    sy=sinf(yaw);cy=cosf(yaw);sp=sinf(pitch);cp=cosf(pitch);view_axes();used=sceneVertices=faceLimit=0;
    nRaised=nCandidates=weakest=0;bumpEnabled=v.bump;
    memset(candidates,0,sizeof candidates);memset(raised,0,sizeof raised);
    vertex_count=decode_count=anchor_count=rotation_count=range_count=recipe_count=selected_count=0;
}
static void camera_for(Vec origin,int bump){
    camera_view((FurnitureTestCamera){.eye=origin,.bump=bump});
}
/* The original traversal and insertion are independent of the optimized
   entry point. Retain strict distance ties and the held priority key. */
static void reference_moved(const Yard *y,int limit){
    DrawCandidate list[96];int count=0;
    for(unsigned i=0;i<y->furnitureChangedCount;i++){
        int id=y->furnitureChanged[i],bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        if((unsigned)bay>=(unsigned)y->count){YardFurnishing invalid;assert(!yard_furniture_at(y,bay,slot,&invalid));continue;}
        int state=y->furnishings[bay][slot].state;
        if(state==Y_FIXED||state==Y_SPENT)continue;
        YardFurnishing p;if(!yard_furniture_at(y,bay,slot,&p))continue;
        Vec d=sub(p.p,eye),v=rotate(d);float distance=dot(d,d),r=p.r.x+p.r.y+p.r.z;
        if(distance>52*52||v.z+r<nearZ||fabsf(v.x)>v.z*halfX+r*1.37f||fabsf(v.y)>v.z*halfY+r*1.23f)continue;
        if(state==Y_HELD)distance=0;
        int at=count;
        if(at==96){if(distance>=list[at-1].distance)continue;--at;}else ++count;
        while(at&&list[at-1].distance>distance){list[at]=list[at-1];--at;}
        list[at]=(DrawCandidate){id,distance};
    }
    faceLimit=limit;
    for(int i=0;i<count&&sceneVertices+5<=limit;i++){
        int id=list[i].id;YardFurnishing p;
        if(recorded_lookup(y,id/Y_FURNITURE_SLOTS,id%Y_FURNITURE_SLOTS,&p))
            box(p.p,p.r,p.roll,p.tilt,native_material(p.material),p.color);
    }
}
static unsigned compare_visibility(const char *name,FurnitureTestCamera view,int work){
    camera_view(view);reference_moved(&world,view.limit);flush();light_faces(&world,0,rotate((Vec){-.52f,.59f,1}));
    unsigned count=vertex_count,drawn=selected_count,decoded=decode_count,anchors=anchor_count,rotations=rotation_count;
    int vertices=sceneVertices,bumps=nCandidates,lit=nRaised,weak=weakest;
    memcpy(expected,actual,count*sizeof *actual);memcpy(expected_selected,selected,drawn*sizeof *selected);
    memcpy(expected_candidates,candidates,sizeof candidates);memcpy(expected_raised,raised,sizeof raised);
    camera_view(view);moved_furniture(&world,view.limit);flush();light_faces(&world,0,rotate((Vec){-.52f,.59f,1}));
    if(vertex_count!=count||memcmp(actual,expected,count*sizeof *actual))fprintf(stderr,"PVR_FURNITURE_PARITY_CASE %s\n",name);
    assert(vertex_count==count&&!memcmp(actual,expected,count*sizeof *actual));
    assert(selected_count==drawn&&!memcmp(selected,expected_selected,drawn*sizeof *selected));
    assert(vertices==sceneVertices&&bumps==nCandidates&&lit==nRaised&&weak==weakest);
    assert(!memcmp(candidates,expected_candidates,sizeof candidates)&&!memcmp(raised,expected_raised,sizeof raised));
    assert(!memcmp(&world,&before,sizeof world));
    assert(decode_count<=decoded&&anchor_count<=anchors&&rotation_count<=rotations);
    if(work==0)assert(!decode_count&&!anchor_count&&!rotation_count);
    if(work==-2)assert(decode_count==decoded&&anchor_count==anchors&&rotation_count==rotations);
    unsigned owners=0;uint8_t seen[Y_BODIES]={0};
    for(unsigned i=0;i<world.furnitureChangedCount;i++){
        unsigned id=world.furnitureChanged[i],bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        if(bay>=(unsigned)world.count)continue;
        if(world.furnishings[bay][slot].state==Y_FALL&&!(world.furniturePendingStored[bay]&(UINT64_C(1)<<slot))&&!seen[bay]){
            seen[bay]=1;owners++;
        }
    }
    assert(recipe_count<=owners);if(work==0)assert(recipe_count==owners);
    reference_work+=decoded;actual_work+=decode_count;range_work+=range_count;recipe_work+=recipe_count;return count;
}
int main(void){
    /* Real UV/material choices, with only the PVR transport replaced. */
    for(unsigned i=0;i<sizeof coords/sizeof *coords;i++){
        Tile t=tile[i];coords[i]=(UV){(t.x+.5f)/256,(t.x+t.w-.5f)/256,(t.y+.5f)/256,(t.y+t.h-.5f)/256};
    }
    yard_enter_story(&world,Y_NIGHT,(YardPad){.connected=1});
    int bay=world.building[0].first;
    YardFurnishing all[Y_FURNITURE_SLOTS];int n=yard_furnishings(&world,bay,all);assert(n>8);
    world.body[bay].p=(Vec){0,1.5f,-250};world.body[bay].roll=.31f;world.body[bay].tilt=-.22f;
    world.body[bay].state=Y_FALL;world.furnitureChangedCount=(unsigned)n;
    for(int slot=0;slot<n;slot++){
        world.furnishings[bay][slot].state=Y_FALL;
        world.furnitureChanged[slot]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
    }
    before=world;camera_for((Vec){0,1.8f,0},1);reference_moved(&world,1150);flush();
    assert(!vertex_count&&decode_count==(unsigned)n&&anchor_count==(unsigned)n&&rotation_count==(unsigned)n);
    unsigned count=vertex_count;memcpy(expected,actual,count*sizeof *actual);
    camera_for((Vec){0,1.8f,0},1);moved_furniture(&world,1150);flush();
    assert(vertex_count==count&&!memcmp(actual,expected,count*sizeof *actual));
    assert(!memcmp(&world,&before,sizeof world));
    if(decode_count||anchor_count||rotation_count){
        fprintf(stderr,"PVR_FURNITURE_PREDECODE_MISSING: invisible attached owner decoded%u anchors%u rotations%u; required0\n",
            decode_count,anchor_count,rotation_count);
        assert(!decode_count&&!anchor_count&&!rotation_count);
    }
    visibility_all_cases();
    printf("PVR_FURNITURE_RENDER_WORK_PASS cases%u decoded-bound checks%u, exact selected identities/vertices/materials/bump candidates/world, original decodes%u actual%u, range queries%u raw recipe scans%u\n",
        visibility_cases,range_checks,reference_work,actual_work,range_work,recipe_work);
    return 0;
}
