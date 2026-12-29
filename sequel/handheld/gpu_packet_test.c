#include <assert.h>
#include <float.h>
#include <stdio.h>
#include <string.h>
#define GH_HANDHELD_DS 1
#define ARM9 1
/* Compare the actual static packet path with the uncached geometry path.
   The only substitution records GPU submissions instead of writing MMIO. */
#include "yard_render.c"
typedef struct {
    GhDsFixedVertex vertex[4];
    unsigned color;
    int material,lu,lv,ln,detail,bump;
} RecordedFace;
static RecordedFace recorded[6];
static unsigned recorded_count,generated;
static Yard adjoining;
void gh_ds_gpu_fixed_quad(const GhDsFixedVertex v[4],unsigned color,int material,
                         int lu,int lv,int ln,int detail,int bump){
    assert(recorded_count<6);
    RecordedFace *face=recorded+recorded_count++;
    memcpy(face->vertex,v,sizeof face->vertex);
    face->color=color;face->material=material;face->lu=lu;face->lv=lv;
    face->ln=ln;face->detail=detail;face->bump=bump;
}
void gh_ds_gpu_packet(GhDsGpuPacket *packet,const GhDsFixedVertex v[4],unsigned color,
                      int material,int lu,int lv,int ln,int detail,int bump){
    RecordedFace face={0};memcpy(face.vertex,v,sizeof face.vertex);
    face.color=color;face.material=material;face.lu=lu;face.lv=lv;
    face.ln=ln;face.detail=detail;face.bump=bump;
    _Static_assert(sizeof face<=sizeof *packet,"recorded face fits a packet");
    memcpy(packet,&face,sizeof face);generated++;
}
void gh_ds_gpu_submit(const GhDsGpuPacket *packet){
    RecordedFace face;memcpy(&face,packet,sizeof face);
    gh_ds_gpu_fixed_quad(face.vertex,face.color,face.material,face.lu,face.lv,face.ln,face.detail,face.bump);
}
static void view(Vec eye,float yaw,float pitch,int bump){
    render=(Render){.eye=eye,.sy=sinf(yaw),.cy=cosf(yaw),.sp=sinf(pitch),.cp=cosf(pitch),
        .bump=bump,.limit=1150,.material_level=-1,.object_cache=-1};
    view_basis();
    render.eye_fixed[0]=fixed(eye.x,7);render.eye_fixed[1]=fixed(eye.y,7);render.eye_fixed[2]=fixed(eye.z,7);
    for(int a=0;a<3;a++){
        int cell=render.eye_fixed[a]+96*64;
        cell=cell>=0?cell/(96*128):-((-cell+96*128-1)/(96*128));
        render.origin_fixed[a]=cell*(96*128);render.eye_relative[a]=render.eye_fixed[a]-render.origin_fixed[a];
        render.view_fixed[a][0]=fixed(render.view[a].x,12);
        render.view_fixed[a][1]=fixed(render.view[a].y,12);
        render.view_fixed[a][2]=fixed(render.view[a].z,12);
    }
}
static void shared_faces(void){
    adjoining.count=4;adjoining.buildingCount=1;
    adjoining.building[0]=(Facade){.first=0,.end=4,.width=2,.standing=2};
    for(int i=0;i<4;i++)adjoining.body[i]=(Piece){.p={(i%2)*3.f,1.5f+(i/2)*3.f,0},
        .r={1.5f,1.5f,3.5f},.kind=Y_ROOM,.state=Y_FIXED};
    far_packet[0]=(FarPacket){.key=1,.center={0,192,0},.extent={192,192,448}};
    int center[]={384,192,0},extent[]={192,192,448};
    memset(room_shell_drawn,0,sizeof room_shell_drawn);
    assert(!covered_room_face(&adjoining,1,0,-1,center,extent));
    room_shell_drawn[0]=1;
    assert(covered_room_face(&adjoining,1,0,-1,center,extent));
    assert(!covered_room_face(&adjoining,1,0,1,center,extent));
    assert(!covered_room_face(&adjoining,1,2,-1,center,extent));
    adjoining.body[0].broken=1;
    assert(!covered_room_face(&adjoining,1,0,-1,center,extent));
    adjoining.body[0].broken=0;adjoining.body[0].layersBroken[7]=1;
    assert(!covered_room_face(&adjoining,1,0,-1,center,extent));
    adjoining.body[0].layersBroken[7]=0;adjoining.body[0].state=Y_FALL;
    assert(!covered_room_face(&adjoining,1,0,-1,center,extent));
    adjoining.body[0].state=Y_FIXED;adjoining.body[0].r.z=3.4f;
    far_packet[0].extent[2]=fixed(3.4f,7);
    assert(!covered_room_face(&adjoining,1,0,-1,center,extent));
    adjoining.body[0].r.z=3.5f;adjoining.body[0].p.x=.01f;
    far_packet[0].extent[2]=448;far_packet[0].center[0]=fixed(.01f,7);
    assert(!covered_room_face(&adjoining,1,0,-1,center,extent));
    adjoining.body[0].p.x=0;far_packet[0].center[0]=0;center[0]=0;center[1]=576;
    assert(covered_room_face(&adjoining,1,1,-1,center,extent));
    far_packet[0].key=513;
    assert(!covered_room_face(&adjoining,1,1,-1,center,extent));
    far_packet[0].key=1;
    room_shell_drawn[0]=0;
    assert(!covered_room_face(&adjoining,1,1,-1,center,extent));
}
static void merged_rooms(void){
    for(int i=0;i<4;i++){
        adjoining.body[i]=(Piece){.p={(i%2)*3.f,1.5f+(i/2)*3.f,0},
            .r={1.5f,1.5f,3.5f},.kind=Y_ROOM,.state=Y_FIXED};
        room_band[i]=2;
    }
    adjoining.building[0]=(Facade){.first=0,.end=4,.width=2,.standing=2};
    classify_merged_rooms(&adjoining);
    MergedFacade *mesh=merged_facade;
    assert(mesh->valid&&mesh->first_visible==0&&mesh->p.x==1.5f&&mesh->p.y==3);
    assert(mesh->r.x==3&&mesh->r.y==3&&mesh->r.z==3.5f);
    classify_merged_rooms(&adjoining);assert(mesh->valid);
    adjoining.body[1].p.x+=.1f;
    classify_merged_rooms(&adjoining);assert(!mesh->valid);
    adjoining.body[1].p.x=3;
    classify_merged_rooms(&adjoining);assert(mesh->valid);
    adjoining.body[2].broken=1;
    classify_merged_rooms(&adjoining);assert(!mesh->valid);
    adjoining.body[2].broken=0;adjoining.body[2].layersBroken[7]=1;
    classify_merged_rooms(&adjoining);assert(!mesh->valid);
    adjoining.body[2].layersBroken[7]=0;adjoining.body[2].state=Y_FALL;
    classify_merged_rooms(&adjoining);assert(!mesh->valid);
    adjoining.body[2].state=Y_FIXED;room_band[3]=1;
    classify_merged_rooms(&adjoining);assert(mesh->valid&&mesh->draw_pass==1&&mesh->first_visible==3);
    room_band[3]=0;
    classify_merged_rooms(&adjoining);assert(!mesh->valid);
    room_band[3]=2;adjoining.body[3].roll=.01f;
    classify_merged_rooms(&adjoining);assert(!mesh->valid);
    adjoining.body[3].roll=0;adjoining.body[3].r.z=3.6f;
    classify_merged_rooms(&adjoining);assert(!mesh->valid);
    adjoining.body[3].r.z=3.5f;
    for(int i=0;i<4;i++){
        adjoining.body[i].p.x=96;adjoining.body[i].p.z=(i%2)*3.f;
        adjoining.body[i].r.x=3.5f;adjoining.body[i].r.z=1.5f;
    }
    adjoining.building[0].side=1;
    classify_merged_rooms(&adjoining);
    assert(mesh->valid&&mesh->p.x==96&&mesh->p.z==1.5f&&mesh->r.x==3.5f&&mesh->r.z==3);
}
static void rotation_angles(int i,float *roll,float *tilt){
    float edge=asinf(((i*29)%8191-4095)*(1.f/4096));
    if(i%11==0)edge=(i%9-4)*1.5707963267948966f;
    if(i%3==0)edge=nextafterf(edge,-INFINITY);
    else if(i%3==2)edge=nextafterf(edge,INFINITY);
    *roll=(i%257-128)*.013f;*tilt=((i*7)%257-128)*.019f;
    switch(i%8){
    case 0:*roll=*tilt=0;break;
    case 1:*roll=*tilt=-0.f;break;
    case 2:*roll=FLT_MIN;*tilt=-FLT_MIN;break;
    case 3:*roll=edge;*tilt=0;break;
    case 4:*roll=0;*tilt=edge;break;
    case 5:*roll=edge;*tilt=-edge;break;
    }
}
static void rotation_cache(void){
    /* Roof slopes alternate signs, while falling bays share one pose.
       Include adjacent floats at Q12 and quadrant boundaries, signed zero,
       tiny angles, warm entries and all direct-mapped cache buckets. */
    assert(sizeof box_axes_cache==512);
    unsigned buckets=0;
    for(int i=0;i<3072;i++){
        float roll,tilt;rotation_angles(i,&roll,&tilt);
        const YardRenderRotation *r=yard_construction_render_rotation(roll,tilt);
        assert(r->sr==(roll?sinf(roll):0)&&r->cr==(roll?cosf(roll):1));
        assert(r->st==(tilt?sinf(tilt):0)&&r->ct==(tilt?cosf(tilt):1));
        Vec p={.3f,-1.2f,.7f},expected=local_rotate(p,r->sr,r->cr,r->st,r->ct);
        Vec actual=yard_construction_render_turn(p,r);assert(!memcmp(&expected,&actual,sizeof expected));
        assert(yard_construction_render_rotation(roll,tilt)==r);
        const BoxAxes *axes=box_axes(roll,tilt);
        for(int a=0;a<3;a++){
            Vec unit={a==0,a==1,a==2},v=local_rotate(unit,r->sr,r->cr,r->st,r->ct);
            int x=fixed(v.x,12),y=fixed(v.y,12),z=fixed(v.z,12);
            assert(axes->axis[a][0]==x&&axes->axis[a][1]==y&&axes->axis[a][2]==z);
            assert(axes->light[a]==(-x*62+y*99-z*49)>>12);
        }
        BoxAxes before=*axes;
        assert(box_axes(roll,tilt)==axes&&!memcmp(&before,axes,sizeof before));
        if(roll||tilt)buckets|=1u<<(axes-box_axes_cache);
    }
    assert(buckets==0xffffu);
}
/* Keep the original generic corner/face construction as an independent
   reference for both paths, including their signed-16 rejection. */
static void reference_box(Vec p,Vec r,float roll,float tilt,unsigned color,int material,Vec anchor){
    render.object_slot++;
    if(render.stats.faces>=(unsigned)render.limit)return;
    int center[3],extent[]={fixed(r.x,7),fixed(r.y,7),fixed(r.z,7)};
    relative_fixed(p,center);
    if(!visible_fixed(center,extent[0]+extent[1]+extent[2],105*128))return;
    int64_t distance=(int64_t)center[0]*center[0]+(int64_t)center[1]*center[1]+(int64_t)center[2]*center[2];
    int detail=distance>48*48*128*128?3:distance>30*30*128*128?2:distance>18*18*128*128?1:0;
    if(render.material_level>=0)detail=render.material_level;
    int ax=fixed(anchor.x,7),ay=fixed(anchor.y,7),az=fixed(anchor.z,7);
    int uoff=(((ax*9+az*3)/128)&31)*8,voff=(((ay*7+az*5)/128)&31)*8;
    int point[8][3],toward[3]={-center[0],-center[1],-center[2]},light[]={-62,99,-49};
    int axis[3][3]={{4096,0,0},{0,4096,0},{0,0,4096}};
    if(roll||tilt){
        float sr=roll?sinf(roll):0,cr=roll?cosf(roll):1,st=tilt?sinf(tilt):0,ct=tilt?cosf(tilt):1;
        for(int a=0;a<3;a++){
            Vec unit={a==0,a==1,a==2},v=local_rotate(unit,sr,cr,st,ct);
            axis[a][0]=fixed(v.x,12);axis[a][1]=fixed(v.y,12);axis[a][2]=fixed(v.z,12);
            toward[a]=(-axis[a][0]*center[0]-axis[a][1]*center[1]-axis[a][2]*center[2])>>12;
            light[a]=(-axis[a][0]*62+axis[a][1]*99-axis[a][2]*49)>>12;
        }
        int half[3][3];
        for(int a=0;a<3;a++)for(int j=0;j<3;j++)half[a][j]=(axis[a][j]*extent[a])>>12;
        for(int k=0;k<8;k++)for(int a=0;a<3;a++)
            point[k][a]=center[a]+render.eye_relative[a]+(k&1?half[0][a]:-half[0][a])+
                (k&2?half[1][a]:-half[1][a])+(k&4?half[2][a]:-half[2][a]);
    }else for(int k=0;k<8;k++)for(int a=0;a<3;a++)
        point[k][a]=center[a]+render.eye_relative[a]+(k&(1<<a)?extent[a]:-extent[a]);
    for(int k=0;k<8;k++)for(int a=0;a<3;a++)
        if(point[k][a]< -32768||point[k][a]>32767)return;
    static const uint8_t face[6][4]={{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}};
    for(int f=0;f<6&&render.stats.faces<(unsigned)render.limit;f++){
        int a=f/2,sign=f&1?1:-1;if(sign*toward[a]<=extent[a])continue;
        int ua=a==0?2:0,va=a==1?2:1,ru=extent[ua]*5/4,rv=extent[va]*5/4;
        GhDsFixedVertex v[4];
        for(int k=0;k<4;k++){
            int q=face[f][k];
            v[k]=(GhDsFixedVertex){point[q][0],point[q][1],point[q][2],
                (q&(1<<ua)?ru:-ru)+uoff,(q&(1<<va)?rv:-rv)+voff};
        }
        gh_ds_gpu_fixed_quad(v,color,material,light[ua],light[va],sign*light[a],detail,render.bump);
        render.stats.faces++;render.stats.triangles+=2;
    }
    render.stats.boxes++;
}
static unsigned unrotated_boundaries(void){
    const Vec shapes[]={{.79f,.45f,1.77f},{0,0,0},{-.79f,.45f,1.77f},
        {210.f,.45f,1.77f},{.79f,-.45f,-1.77f}};
    unsigned cases=0,visible=0;
    for(int axis=0;axis<3;axis++)for(int side=0;side<2;side++)for(int endpoint=0;endpoint<2;endpoint++)
    for(int delta=-1;delta<=1;delta++)for(unsigned shape=0;shape<sizeof shapes/sizeof *shapes;shape++)
    for(int budget=0;budget<=6;budget++){
        Vec eye={96,0,-96},p={100,3,-84},r=shapes[shape],anchor={-13.375f,4.625f,7.875f};
        view(eye,0,0,budget&1);
        int center[3],extent[]={fixed(r.x,7),fixed(r.y,7),fixed(r.z,7)};
        relative_fixed(p,center);
        int edge=(side?32767:-32768)+delta;
        render.eye_relative[axis]=edge-center[axis]-(endpoint?extent[axis]:-extent[axis]);
        render.origin_fixed[axis]=render.eye_fixed[axis]-render.eye_relative[axis];
        render.limit=budget;render.material_level=budget%5-1;
        render.stats.faces=budget>2?budget-2:0;
        render.stats.triangles=render.stats.faces*2;render.stats.boxes=7;
        Render before=render;RecordedFace expected[6];recorded_count=0;
        reference_box(p,r,0,0,0x713f85,shape%7,anchor);
        unsigned expected_count=recorded_count;GhYardRenderStats expected_stats=render.stats;
        int expected_slot=render.object_slot;
        memcpy(expected,recorded,expected_count*sizeof *expected);
        render=before;recorded_count=0;
        box(p,r,0,0,0x713f85,shape%7,anchor);
        assert(recorded_count==expected_count);
        assert(!memcmp(recorded,expected,expected_count*sizeof *expected));
        assert(!memcmp(&render.stats,&expected_stats,sizeof expected_stats));
        assert(render.object_slot==expected_slot);
        if(expected_count)visible++;
        cases++;
    }
    assert(visible>100);
    return cases;
}
static void frame_residency(void){
    Vec p={2,1,12},r={.7f,1.2f,.5f},anchor={3,0,0};
    const unsigned color=0x92764fu;float roll=.37f,tilt=-.19f;
    view((Vec){0,1.86f,0},0,0,1);
    memset(object_packet,0,sizeof object_packet);object_stamp=17;
    recorded_count=0;reference_box(p,r,roll,tilt,color,YM_WOOD,anchor);
    RecordedFace expected[6];unsigned count=recorded_count;
    assert(count>0);memcpy(expected,recorded,count*sizeof *expected);
    /* These three independent identities collide in one two-way bucket.
       The third must draw correctly without evicting either used entry. */
    for(int i=0;i<3;i++){
        memset(&render.stats,0,sizeof render.stats);render.object_cache=20+i*OBJECT_BUCKETS;render.object_slot=0;
        recorded_count=generated=0;box(p,r,roll,tilt,color,YM_WOOD,anchor);
        assert(recorded_count==count&&!memcmp(recorded,expected,count*sizeof *expected));
        assert(generated==(i<2?6u:0u));
    }
    for(int i=0;i<2;i++){
        memset(&render.stats,0,sizeof render.stats);render.object_cache=20+i*OBJECT_BUCKETS;render.object_slot=0;
        recorded_count=generated=0;box(p,r,roll,tilt,color,YM_WOOD,anchor);
        assert(!generated&&recorded_count==count&&!memcmp(recorded,expected,count*sizeof *expected));
    }
    /* A later frame may admit that third identity, and a cold entry beyond
       the previous 96-part limit can now reuse the existing storage. */
    object_stamp++;
    memset(&render.stats,0,sizeof render.stats);render.object_cache=20+2*OBJECT_BUCKETS;render.object_slot=0;
    recorded_count=generated=0;box(p,r,roll,tilt,color,YM_WOOD,anchor);
    assert(generated==6&&recorded_count==count&&!memcmp(recorded,expected,count*sizeof *expected));
    object_stamp++;
    memset(&render.stats,0,sizeof render.stats);render.object_cache=Y_BODIES*3+997;render.object_slot=0;
    render.stable_packets=OBJECT_STABLE_PACKETS-1;
    recorded_count=generated=0;box(p,r,roll,tilt,color,YM_WOOD,anchor);
    assert(generated==6&&recorded_count==count&&!memcmp(recorded,expected,count*sizeof *expected));
    puts("HH_GPU_RESIDENCY_PASS same-frame collision fallback, retained warm entries, next-frame admission and expanded reuse; identical geometry");
}
static void contact_packets(void){
    view((Vec){96.f,1.86f,0.f},0,0,0);
    adjoining.people.active[0].p=(Vec){97.f,0.f,7.f};
    street_shadows=(StreetShadows){.indices={0,0},.count=2};
    recorded_count=0;render.limit=1;
    street_contacts(&adjoining,96,4);
    assert(recorded_count==1&&render.stats.faces==1);
    assert(recorded[0].vertex[0].x==125&&recorded[0].vertex[0].z==853);
    for(int i=0;i<4;i++)assert(recorded[0].vertex[i].y==7);
    adjoining.people.active[0].p=(Vec){117.f,0.f,19.f};
    render.limit=2;
    street_contacts(&adjoining,96,4);
    assert(recorded_count==2&&render.stats.faces==2);
    for(int i=0;i<4;i++)assert(recorded[1].vertex[i].y==0);
    assert(recorded[1].color!=recorded[0].color);
    street_shadows.count=0;
}
int main(void){
    contact_packets();
    shared_faces();
    merged_rooms();
    rotation_cache();
    frame_residency();
    unsigned boundary_cases=unrotated_boundaries();
    unsigned visible=0,hits=0,cases=0;
    for(int i=0;i<3072;i++){
        int identity=(i*17)%97,phase=i/97,bump=phase&1;
        Vec eye={(phase%5-2)*96.f+((i%3)-1)*.19f,1.86f+(i%4)*3.f,(phase%3-1)*96.f};
        Vec p={eye.x+(identity%11-5)*7.25f,1.6f+(identity%8)*3.f,eye.z+4+(identity%13)*6.1f};
        Vec r={.1f+(identity%7)*.25f,.1f+(identity%5)*.6f,.1f+(identity%9)*.3f};
        Vec anchor={(float)(identity*3),0,(float)(phase%7)};
        float roll,tilt;rotation_angles(i,&roll,&tilt);
        unsigned color=0x723f81u+(unsigned)(phase%4)*0x111111u;
        int material=identity%7;
        view(eye,(phase%5-2)*.4f,(phase%3-1)*.12f,bump);
        recorded_count=0;reference_box(p,r,roll,tilt,color,material,anchor);
        unsigned expected_count=recorded_count;RecordedFace expected[6];
        memcpy(expected,recorded,expected_count*sizeof *expected);
        GhYardRenderStats expected_stats=render.stats;
        if(expected_count)visible++;
        for(int repeat=-1;repeat<2;repeat++){
            render.object_cache=repeat<0?-1:identity;render.object_slot=identity%13;
            memset(&render.stats,0,sizeof render.stats);recorded_count=generated=0;object_stamp++;
            box(p,r,roll,tilt,color,material,anchor);
            assert(recorded_count==expected_count);
            assert(!memcmp(recorded,expected,expected_count*sizeof *expected));
            assert(render.stats.faces==expected_stats.faces&&render.stats.boxes==expected_stats.boxes);
            if(repeat==1&&expected_count){assert(generated==0);hits++;}
            cases++;
        }
        if(i%13==0){
            render.object_cache=Y_BODIES*3+identity;render.object_slot=0;render.stable_packets=OBJECT_STABLE_PACKETS;
            memset(&render.stats,0,sizeof render.stats);recorded_count=generated=0;
            box(p,r,roll,tilt,color,material,anchor);
            assert(recorded_count==expected_count&&!generated);
            assert(!memcmp(recorded,expected,expected_count*sizeof *expected));
        }
    }
    assert(visible>1000&&hits>1000);
    printf("HH_GPU_PACKETS_PASS %u original-arithmetic geometry cases, %u unchanged hits, %u signed-16/UV/budget cases, 3072 Q12 basis cases, camera/material/pose invalidation, covered faces, intact far meshes\n",cases,hits,boundary_cases);
    return 0;
}
