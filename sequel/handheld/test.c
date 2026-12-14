#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "runtime.h"
#include "../ds/clock.h"
#include "../ds/heap_bounds.h"
/* Exercise private raster primitives with controlled occlusion geometry as
   well as the public native scene renderer. No alternative renderer is used. */
#include "yard_render.c"
static GhHandheld hh;
static struct { uint32_t before;uint16_t image[256*192];uint32_t after; } frame;
static uint16_t saved[256*192];
static uint32_t hash(const uint16_t *p){
    uint32_t h=2166136261u;for(int i=0;i<256*192;i++)h=(h^p[i])*16777619u;return h;
}
static void write_image(const char *dir,const char *name){
    if(!dir)return;
    char path[512];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);FILE *f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n256 192\n255\n");
    for(int i=0;i<256*192;i++){
        uint16_t c=frame.image[i];unsigned char rgb[3]={(unsigned char)((c&31)*255/31),
            (unsigned char)(((c>>5)&31)*255/31),(unsigned char)(((c>>10)&31)*255/31)};
        assert(fwrite(rgb,1,3,f)==3);
    }
    assert(!fclose(f));
}
static void update(unsigned keys,unsigned ticks){
    (void)ghh_update(&hh,(GhHandheldInput){.keys=keys},ticks);hh.dirty=0;
}
static void tap(unsigned keys){update(keys,1);update(0,1);}
static void controls(void){
    GhYardControls c={0};GhHandheldInput in={.keys=HH_UP|HH_RIGHT};
    YardPad p=ghh_yard_pad(&c,in,0,1);assert(p.keys==(Y_UP|Y_RIGHT)&&p.x==0&&p.y==0);
    in.keys|=HH_SELECT;p=ghh_yard_pad(&c,in,0,1);assert(!p.keys&&p.x>0&&p.y<0);
    in=(GhHandheldInput){.ctr=1,.move_x=-100,.move_y=100,.keys=HH_RIGHT};
    p=ghh_yard_pad(&c,in,0,1);assert(p.keys==(Y_UP|Y_LEFT)&&p.x>0&&p.y==0);
    p=ghh_yard_pad(&c,in,1,1);assert((p.keys&(Y_UP|Y_LEFT|Y_RIGHT))==(Y_UP|Y_LEFT|Y_RIGHT));
    c=(GhYardControls){0};in=(GhHandheldInput){.touch=1,.touch_x=80,.touch_y=75};
    p=ghh_yard_pad(&c,in,0,1);assert(!p.x&&!p.y);
    in.touch_x=90;in.touch_y=69;p=ghh_yard_pad(&c,in,0,0);assert(!p.x&&!p.y);
    in.touch=0;p=ghh_yard_pad(&c,in,0,1);assert(p.x>0&&p.y<0);
    p=ghh_yard_pad(&c,in,0,1);assert(!p.x&&!p.y);
    in=(GhHandheldInput){.touch=1,.touch_x=200,.touch_y=145};
    p=ghh_yard_pad(&c,in,0,1);assert(p.keys==Y_X);
    unsigned phase=0;assert(gh_ds_clock_steps32(&phase,GH_DS_TIMER_HZ/2)==4);
    assert(phase==4u*GH_DS_TIMER_HZ);
    assert(gh_ds_clock_steps32(&phase,UINT32_MAX)==4);assert(phase==4u*GH_DS_TIMER_HZ);
    uintptr_t brk=0;
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,8)==(void *)(uintptr_t)0x2000000&&brk==0x2000008);
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,0x10000)==(void *)UINTPTR_MAX&&brk==0x2000008);
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,-8)==(void *)(uintptr_t)0x2000008&&brk==0x2000000);
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,PTRDIFF_MIN)==(void *)UINTPTR_MAX&&brk==0x2000000);
    /* A half-second interval spans four old timer wraps and remains visible
       to the32bit clock instead of becoming a near-zero elapsed sample. */
    puts("HH_CONTROLS_PASS DS move/look/touch, CirclePad separation,32bit timing");
}
static void menus(void){
    gh_init();memset(&hh,0,sizeof hh);
    const int x=gh_state()->x,area=gh_state()->area;
    tap(HH_START);assert(hh.menu&&!hh.yard.active);
    tap(HH_DOWN);assert(hh.row==HH_CITY);
    update(HH_A,1);assert(hh.yard.active&&hh.yard.board);
    update(HH_A,3);assert(hh.yard.board);update(0,1);
    for(int job=0;job<Y_JOBS;job++){
        while(hh.yard.cursor!=job)tap(HH_DOWN);
        tap(HH_A);assert(hh.yard.active&&!hh.yard.board&&hh.yard.job==job);
        Vec start=hh.yard.eye;update(HH_UP,3);update(0,1);
        assert(fabsf(hh.yard.eye.x-start.x)+fabsf(hh.yard.eye.z-start.z)>.05f);
        update(HH_SELECT|HH_RIGHT,2);update(0,1);assert(fabsf(hh.yard.yaw)>.01f);
        tap(HH_Y);assert(hh.yard.board);
    }
    update(HH_B,1);assert(!hh.yard.active&&!hh.menu);
    update(HH_B,1);assert(!gh_state()->punch_ticks);
    assert(gh_state()->x==x&&gh_state()->area==area);
    update(0,1);tap(HH_B);assert(gh_state()->punch_ticks>0);
    /* A tap on the explicit entry row takes the same path as the buttons. */
    tap(HH_START);
    GhHandheldInput touch={.touch=1,.touch_x=80,.touch_y=82};
    ghh_update(&hh,touch,1);assert(hh.yard.active&&hh.yard.board);
    ghh_update(&hh,(GhHandheldInput){0},1);
    touch.touch_y=45+5*17+5;ghh_update(&hh,touch,1);assert(!hh.yard.board&&hh.yard.job==5);
    puts("HH_MENU_PASS explicitentry all6jobs,button/touch navigation,heldinput return");
}
static void story_transitions(void){
    for(int job=0;job<Y_JOBS;job++){
        gh_init();memset(&hh,0,sizeof hh);
        /* Seed only the completed campaign boundary. This unit test checks
           the adapter handoff; shared mission tests establish completion. */
        GhState *campaign=(GhState *)(void *)gh_state();
        campaign->story_done=job+2;campaign->wharf_done=1;
        campaign->area=GH_WHARF;campaign->x=GH_STORY_GATE;
        campaign->y=GH_GROUND;campaign->grounded=1;
        assert(gh_story_yard_job(campaign)==job);
        update(HH_X,1);update(HH_X,4);
        assert(hh.yard.active&&hh.yard.story&&!hh.yard.board&&hh.yard.job==job);
        assert(!hh.yard.charging&&campaign->area==GH_WHARF);
        update(0,1);tap(HH_Y);tap(HH_B);
        assert(!hh.yard.active&&!hh.yard.story&&campaign->story_done==job+2);
        assert(campaign->area==GH_WHARF);
        tap(HH_X);assert(hh.yard.active&&hh.yard.story);
        hh.yard.done=1; /* Completed-job result delivered to this adapter. */
        update(HH_START,1);
        assert(!hh.yard.active&&!hh.yard.story&&!hh.menu);
        assert(campaign->area==GH_WORKSITE&&campaign->work_story==job+3);
        update(HH_START,1);assert(!hh.menu);
        update(0,1);
    }
    puts("HH_STORY_ADAPTER_PASS all6 entry mappings, unfinished cancel, completed campaign return, held Start");
}
static float angle_delta(float wanted,float actual){
    float delta=wanted-actual;
    while(delta>3.14159265f)delta-=6.28318531f;
    while(delta< -3.14159265f)delta+=6.28318531f;
    return delta;
}
static void aim_control(float yaw,float pitch,float tolerance){
    for(int i=0;i<120;i++){
        float ey=angle_delta(yaw,hh.yard.yaw),ep=pitch-hh.yard.pitch;
        if(fabsf(ey)<=tolerance&&fabsf(ep)<=tolerance){update(0,4);return;}
        unsigned keys=HH_SELECT|HH_L;
        if(fabsf(ey)>tolerance)keys|=ey>0?HH_RIGHT:HH_LEFT;
        if(fabsf(ep)>tolerance)keys|=ep>0?HH_UP:HH_DOWN;
        update(keys,4);
    }
    fprintf(stderr,"aim stalled %.3f,%.3f -> %.3f,%.3f\n",hh.yard.yaw,hh.yard.pitch,yaw,pitch);assert(0);
}
static void walk_control(float x,float z,float tolerance){
    int stalled=0;
    for(int i=0;i<120;i++){
        float dx=x-hh.yard.eye.x,dz=z-hh.yard.eye.z,distance=sqrtf(dx*dx+dz*dz);
        if(distance<tolerance){update(0,4);return;}
        float yaw=atan2f(dx,dz);
        if(fabsf(angle_delta(yaw,hh.yard.yaw))>.11f)aim_control(yaw,hh.yard.pitch,.06f);
        Vec before=hh.yard.eye;
        update(HH_UP|(distance<1.25f?HH_L:0),4);
        if(before.x==hh.yard.eye.x&&before.z==hh.yard.eye.z)stalled++;else stalled=0;
        if(stalled>8)break;
    }
    fprintf(stderr,"walk stalled %.3f,%.3f,%.3f -> %.3f,%.3f\n",hh.yard.eye.x,hh.yard.eye.y,hh.yard.eye.z,x,z);assert(0);
}
static void rooms_through_controls(void){
    gh_init();memset(&hh,0,sizeof hh);tap(HH_START);tap(HH_DOWN);tap(HH_A);tap(HH_A);
    GhHandheldProbe probe={0};ghh_observe(&hh,&probe,0);
    float dx=probe.door_x/1000.f,dz=probe.door_z/1000.f,sx=probe.stair_x/1000.f,sz=probe.stair_z/1000.f;
    float lx=probe.landing_x/1000.f,lz=probe.landing_z/1000.f;
    walk_control(0,dz,.48f);walk_control(dx,dz,.48f);walk_control(sx,sz,.25f);
    assert(hh.yard.interior>=0);walk_control(lx,lz,.3f);assert(hh.yard.eye.y>4.3f);
    walk_control(sx,sz,.3f);assert(hh.yard.eye.y<2.4f);
    float fx=probe.fixture_x/1000.f,fy=probe.fixture_y/1000.f,fz=probe.fixture_z/1000.f;
    walk_control(sx,fz,.3f);walk_control(fminf(fx+2.1f,sx+1.f),fz,.3f);
    float vx=fx-hh.yard.eye.x,vz=fz-hh.yard.eye.z;
    aim_control(atan2f(vx,vz),atan2f(fy-hh.yard.eye.y,sqrtf(vx*vx+vz*vz)),.022f);
    assert(hh.yard.targetPart>=0);
    for(int i=0;i<10&&!probe.spent;i++){
        ghh_observe(&hh,&probe,0);
        fx=probe.fixture_x/1000.f;fy=probe.fixture_y/1000.f;fz=probe.fixture_z/1000.f;
        vx=fx-hh.yard.eye.x;vz=fz-hh.yard.eye.z;
        aim_control(atan2f(vx,vz),atan2f(fy-hh.yard.eye.y,sqrtf(vx*vx+vz*vz)),.022f);
        update(HH_B,4);for(int j=0;j<8;j++)update(0,4);ghh_observe(&hh,&probe,0);
    }
    if(!probe.spent)fprintf(stderr,"fixture wanted%d/%d state%d,aimtarget%d/%d eye %.3f %.3f %.3f yaw%.3f pitch%.3f\n",probe.fixture_bay,probe.fixture_slot,hh.yard.furnishings[probe.fixture_bay][probe.fixture_slot].state,hh.yard.target,hh.yard.targetPart,hh.yard.eye.x,hh.yard.eye.y,hh.yard.eye.z,hh.yard.yaw,hh.yard.pitch);
    assert(probe.spent>0);
    printf("HH_ROOM_CONTROLS_PASS publicmenu,doorway,stairs,finitefurniture spent=%u\n",probe.spent);
}
static void raster_reset(void){
    make_materials();memset(depth,0,sizeof depth);memset(frame.image,0,sizeof frame.image);
    render=(Render){.pixels=frame.image,.w=256,.h=192,.lens=200,.hx=.64f,.hy=.48f,
        .cy=1,.cp=1,.limit=100,.bump=1};
    view_basis();
}
static void raster(void){
    frame.before=0x13579bdf;frame.after=0x2468ace0;
    raster_reset();
    box((Vec){0,0,4},(Vec){1,1,.4f},0,0,0x2040e0,YM_TILE,(Vec){0});
    box((Vec){0,0,2},(Vec){.4f,.4f,.4f},0,0,0xe04020,YM_BRICK,(Vec){0});
    memcpy(saved,frame.image,sizeof saved);
    raster_reset();
    box((Vec){0,0,2},(Vec){.4f,.4f,.4f},0,0,0xe04020,YM_BRICK,(Vec){0});
    box((Vec){0,0,4},(Vec){1,1,.4f},0,0,0x2040e0,YM_TILE,(Vec){0});
    assert(!memcmp(saved,frame.image,sizeof saved));
    uint16_t center=frame.image[96*256+128];assert((center&31)>(center>>10&31));
    Vertex near[]={{-.6f,-.2f,.05f,0,0},{.6f,-.2f,.6f,32,0},{.5f,.7f,.7f,32,32},{-.7f,.5f,.02f,0,32}};
    polygon(near,4,0x70da90,YM_TILE,-62,99,49);
    assert(render.stats.clipped>0&&render.stats.triangles>2);
    /* A subpixel grazing face can have a steep reciprocal-depth gradient;
       its large off-triangle intercept must not overflow32bit arithmetic. */
    triangle((Projected){10,10.499f,45000,0,0},(Projected){250,10.501f,50,32*50,0},
        (Projected){250,10.499f,100,32*100,32*100},0xffaa44,YM_STEEL,60,20,80);
    assert(frame.before==0x13579bdf&&frame.after==0x2468ace0);
    for(int m=0;m<MATERIALS;m++){
        unsigned lo=99,hi=0,changes=0;
        for(int v=0;v<32;v++)for(int u=0;u<32;u++){
            unsigned a=yard_handheld_material_sample(m,u,v,100,60,70);
            unsigned b=yard_handheld_material_sample(m,u,v,-100,-60,70);
            if(a<lo)lo=a;
            if(a>hi)hi=a;
            changes+=a!=b;
            assert(a==yard_handheld_material_sample(m,u+32,v-64,100,60,70));
        }
        assert(hi>lo+1&&changes>40);
    }
    puts("HH_RASTER_PASS reciprocaldepth order,near/frustum clipping,anchored normaltiles");
}
static void scenes(const char *dir){
    static Yard y;uint32_t job_hash[Y_JOBS];clock_t start=clock();
    for(int job=0;job<Y_JOBS;job++){
        memset(&y,0,sizeof y);yard_enter_story(&y,job,(YardPad){.connected=1});
        for(int i=0;i<4;i++)yard_update(&y,(YardPad){.connected=1},1);
        for(int low=0;low<=1;low++){
            yard_handheld_draw(&y,frame.image,low);GhYardRenderStats s=yard_handheld_stats();
            assert(s.width==(low?128u:256u)&&s.faces>20&&s.faces<=s.face_limit&&s.pixels>1000&&s.bump_pixels>0);
            assert(frame.before==0x13579bdf&&frame.after==0x2468ace0);
            char name[64];snprintf(name,sizeof name,"%s-job-%d",low?"ds":"3ds",job+1);write_image(dir,name);
            if(!low)job_hash[job]=hash(frame.image);
            printf("HH_SCENE job=%d profile=%s faces=%u furniture=%u people=%u pixels=%u scratch=%u\n",job,low?"CPU-low":"3DS-CPU",s.faces,s.furniture,s.people,s.pixels,s.scratch_bytes);
        }
    }
    for(int a=0;a<Y_JOBS;a++)for(int b=a+1;b<Y_JOBS;b++)assert(job_hash[a]!=job_hash[b]);
    memset(&y,0,sizeof y);yard_enter_story(&y,0,(YardPad){.connected=1});
    int bay=y.building[1].first;
    y.eye=(Vec){-14.1f,1.86f,-17.34f};y.yaw=-1.5707963f;y.pitch=-.36f;
    y.interior=bay;y.floor=0;y.settings=Y_HIDE_HINTS|Y_HIDE_MODEL;
    yard_handheld_draw(&y,frame.image,0);GhYardRenderStats interior=yard_handheld_stats();
    assert(interior.furniture>0);write_image(dir,"room-bump-on");memcpy(saved,frame.image,sizeof saved);
    y.settings|=Y_NO_BUMP;yard_handheld_draw(&y,frame.image,0);write_image(dir,"room-bump-off");
    int different=0;for(int i=0;i<256*192;i++)different+=saved[i]!=frame.image[i];
    assert(different>500&&yard_handheld_stats().bump_pixels==0);
    y.settings&=~Y_NO_BUMP;int count=yard_furniture_remaining(&y,bay);assert(count>0);
    YardFurnishing parts[Y_FURNITURE_SLOTS];int n=yard_furnishings(&y,bay,parts);
    for(int i=0;i<n;i++)if(parts[i].state!=Y_SPENT)yard_furniture_damage(&y,bay,parts[i].slot,100,(Vec){0});
    assert(yard_furniture_remaining(&y,bay)<count);
    int remaining=yard_furniture_remaining(&y,bay);
    for(int i=0;i<n;i++)yard_furniture_damage(&y,bay,parts[i].slot,100,(Vec){0});
    assert(yard_furniture_remaining(&y,bay)<=remaining);
    yard_handheld_draw(&y,frame.image,0);write_image(dir,"room-damaged");
    assert(frame.before==0x13579bdf&&frame.after==0x2468ace0);
    printf("HH_SCENES_PASS all6jobs,rendered furnishings,finite inventory,bumpdelta=%d,hostseconds=%.3f\n",different,(double)(clock()-start)/CLOCKS_PER_SEC);
}
int main(int argc,char **argv){controls();menus();story_transitions();rooms_through_controls();raster();scenes(argc>1?argv[1]:NULL);return 0;}
