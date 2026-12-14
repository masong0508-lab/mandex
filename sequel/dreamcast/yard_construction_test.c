/* Check actual authored envelopes, complementary convex faces, finite
   identities and roof poses. The optional GPU mode records the production
   DS renderer's packets without touching geometry-engine registers. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef Y_CONSTRUCTION_GPU_TEST
#define GH_HANDHELD_DS 1
#define ARM9 1
#endif
#include "yard_construction.h"

#ifdef Y_CONSTRUCTION_GPU_TEST
#include "../handheld/yard_render.c"
static GhDsFixedVertex submitted[6][4];
static unsigned submittedColor[6];
static unsigned submissions;
void gh_ds_gpu_fixed_quad(const GhDsFixedVertex v[4],unsigned color,int material,
    int lu,int lv,int ln,int detail,int bump){
    (void)material;(void)lu;(void)lv;(void)ln;(void)detail;(void)bump;
    assert(submissions<6);submittedColor[submissions]=color;
    memcpy(submitted[submissions++],v,sizeof submitted[0]);
}
void gh_ds_gpu_packet(GhDsGpuPacket *packet,const GhDsFixedVertex v[4],unsigned color,
    int material,int lu,int lv,int ln,int detail,int bump){
    (void)packet;(void)v;(void)color;(void)material;(void)lu;(void)lv;(void)ln;(void)detail;(void)bump;
    assert(!"Unexpected cached packet for a shaped member");
}
void gh_ds_gpu_submit(const GhDsGpuPacket *packet){(void)packet;assert(!"Unexpected cached packet submission");}
static void geometry_view(Vec center,int side){
    Vec eye={center.x+(side?-5.f:3.f),center.y+2,center.z+(side?3.f:-5.f)};
    float yaw=atan2f(center.x-eye.x,center.z-eye.z),pitch=-.3f;
    render=(Render){.eye=eye,.sy=sinf(yaw),.cy=cosf(yaw),.sp=sinf(pitch),.cp=cosf(pitch),
        .limit=32,.low=1,.material_level=-1,.object_cache=-1};
    view_basis();
    render.eye_fixed[0]=fixed(eye.x,7);render.eye_fixed[1]=fixed(eye.y,7);render.eye_fixed[2]=fixed(eye.z,7);
    for(int a=0;a<3;a++){
        render.eye_relative[a]=render.eye_fixed[a];
        render.view_fixed[a][0]=fixed(render.view[a].x,12);
        render.view_fixed[a][1]=fixed(render.view[a].y,12);
        render.view_fixed[a][2]=fixed(render.view[a].z,12);
    }
}
static void fragment_priority(void){
    static Yard world;
    world.fragments.count=YF_CAP;
    for(int i=0;i<YF_CAP;i++)world.fragments.body[i]=(YFragment){.p={0,2,3},.r={.3f,.4f,.15f},
        .state=2,.serial=(uint32_t)i+1,.material=YM_WOOD,.color=0x806040};
    const int selected=YF_CAP-1;
    YFragment *part=world.fragments.body+selected;part->color=0xf13a91;
    for(int hook=0;hook<2;hook++){
        world.heldFragment=hook?-1:selected;world.hookFragment=hook?selected:-1;
        world.heldFragmentSerial=world.hookFragmentSerial=part->serial;
        part->state=hook?1:3;geometry_view(part->p,0);render.limit=3;submissions=0;
        fragment_parts(&world,1);fragment_parts(&world,0);
        assert(submissions>0&&submissions<=3&&render.stats.faces<=3);
        for(unsigned i=0;i<submissions;i++)assert(submittedColor[i]==part->color);
    }
}
int main(void){
    unsigned cases=0,cut_vertices=0;
    for(int side=0;side<2;side++)for(int shape=YC_BOX;shape<=YC_PANEL_RIGHT_REV;shape++)
    for(int pose=0;pose<8;pose++){
        /* Ordinary boxes already have exact packet parity coverage. Here
           exercise the new composed rest basis when using a box mesh. */
        if(shape==YC_BOX&&!(pose&4))continue;
        YardMember m={.p={.7f,2.5f,3},.r={side?.011f:.77f,1.25f,side?.77f:.011f},
            .shape=(uint8_t)shape,.material=YM_WOOD,.color=0xbc8b61,
            .roll=(pose&1)?.3f:0,.tilt=(pose&1)?-.22f:0,
            .restRoll=(pose&4)?-.27f:0,.restTilt=(pose&4)?.19f:0};
        Piece parent={.p={0,1.5f,3},.roll=(pose&2)?-.4f:0,.tilt=(pose&2)?.31f:0};
        Vec center=m.p;
        if(pose&2)center=addv(parent.p,yard_construction_rotate(subv(center,parent.p),parent.roll,parent.tilt));
        geometry_view(center,side);submissions=0;
        construction_box(m,m.p,&parent);
        assert(submissions>=1&&submissions<=4);
        Vec expected[8];yard_construction_vertices(&m,expected);
        for(int i=0;i<8;i++)if(pose&2)
            expected[i]=addv(parent.p,yard_construction_rotate(subv(expected[i],parent.p),parent.roll,parent.tilt));
        for(unsigned f=0;f<submissions;f++)for(int k=0;k<4;k++){
            const GhDsFixedVertex *v=&submitted[f][k];int found=-1;
            for(int i=0;i<8;i++)if(abs(v->x-fixed(expected[i].x,7))<=1&&
                abs(v->y-fixed(expected[i].y,7))<=1&&abs(v->z-fixed(expected[i].z,7))<=1){found=i;break;}
            assert(found>=0);
            Vec local=yard_construction_corner(&m,found);
            if(fabsf(side?local.z:local.x)<.76f)cut_vertices++;
        }
        assert(render.stats.faces==submissions);cases++;
    }
    assert(cut_vertices>=cases);
    fragment_priority();
    printf("YARD_CONSTRUCTION_GPU_PASS %u actual prism poses, %u visible cut vertices, parent/rest composition, held/hook priority\n",cases,cut_vertices);
    return 0;
}
#else
static unsigned assemblies,panels,roofs,samples;
static void stair_metadata(void){
    static Yard y;
    y.count=2;y.buildingCount=1;
    y.building[0]=(Facade){.first=0,.end=2,.width=1,.standing=2,.front=-1,.depth=7};
    y.body[0]=(Piece){.kind=Y_ROOM,.state=Y_FIXED};y.body[1]=y.body[0];
    for(int side=-1;side<=1;side++)for(int step=0;step<12;step++){
        y.building[0].side=side;YardMember m;memset(&m,0xa5,sizeof m);
        assert(yard_stair(&y,0,0,step,&m));
        assert(m.shape==YC_BOX&&!m.roll&&!m.tilt&&!m.restRoll&&!m.restTilt&&!m.layer&&!m.fastener);
    }
}
static Vec minus(Vec a,Vec b){return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static Vec cross(Vec a,Vec b){return (Vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static double dot(Vec a,Vec b){return (double)a.x*b.x+(double)a.y*b.y+(double)a.z*b.z;}
static double volume(const YardMember *m){
    Vec v[8];yard_construction_vertices(m,v);double result=0;
    for(int i=0;i<8;i++)v[i]=minus(v[i],m->p);
    for(int f=0;f<6;f++){
        const uint8_t *a=yard_construction_faces[f];
        result+=dot(v[a[0]],cross(v[a[1]],v[a[2]]))+dot(v[a[0]],cross(v[a[2]],v[a[3]]));
    }
    return result/6;
}
static int contains(const YardMember *m,Vec point){
    Vec v[8];yard_construction_vertices(m,v);
    for(int f=0;f<6;f++){
        const uint8_t *a=yard_construction_faces[f];
        Vec n=cross(minus(v[a[1]],v[a[0]]),minus(v[a[2]],v[a[0]]));
        double tolerance=(fabsf(n.x)+fabsf(n.y)+fabsf(n.z))*1.e-5;
        if(dot(n,minus(point,v[a[0]]))>tolerance)return 0;
    }
    return 1;
}
static void check_bounds(YardMember m){
    double original=volume(&m);assert(original>0);
    for(int pose=0;pose<7;pose++){
        m.roll=(pose-3)*.29f;m.tilt=(pose%3-1)*.44f;
        Vec r=yard_construction_bounds(&m),v[8];yard_construction_vertices(&m,v);
        for(int i=0;i<8;i++){
            Vec d=minus(v[i],m.p);
            assert(fabsf(d.x)<=r.x+.00002f&&fabsf(d.y)<=r.y+.00002f&&fabsf(d.z)<=r.z+.00002f);
        }
        assert(fabs(volume(&m)-original)<original*.001+.00001);
    }
}
static void wall(const Facade *g,Piece *b,int index,int slot,const YardMember *base){
    YardMember part[YC_PARTS];int normalX=base->r.x<base->r.z;
    float span=normalX?base->r.z:base->r.x;
    for(int p=0;p<YC_PARTS;p++){
        assert(yard_construction_part(g,b,index,slot,p,part+p));
        YardMember decoded;assert(yard_construction_part_from_base(g,b,slot,p,base,&decoded));
        assert(!memcmp(&decoded.p,&part[p].p,sizeof(Vec))&&!memcmp(&decoded.r,&part[p].r,sizeof(Vec)));
        assert(decoded.color==part[p].color&&decoded.material==part[p].material&&decoded.shape==part[p].shape);
        assert(decoded.layer==part[p].layer&&decoded.fastener==part[p].fastener);
        Vec vertices[8];yard_construction_vertices(part+p,vertices);
        for(int v=0;v<8;v++){
            Vec d=minus(vertices[v],base->p);
            assert(fabsf(d.x)<=base->r.x+.00002f&&fabsf(d.y)<=base->r.y+.00002f&&fabsf(d.z)<=base->r.z+.00002f);
        }
        assert(part[p].r.x>0&&part[p].r.y>0&&part[p].r.z>0);
        check_bounds(part[p]);panels++;
    }
    assert(part[0].fastener==YC_NAIL&&part[2].fastener==YC_SCREW&&part[4].fastener==YC_BOLT);
    assert(part[0].color==base->color&&part[2].color!=part[0].color&&part[4].color!=part[2].color);
    int kind=yard_plan(g->plan).kind,metal=kind==YP_OFFICE||kind==YP_INDUSTRIAL;
    assert(part[4].material==(metal?YM_STEEL:YM_WOOD));
    for(int skin=0;skin<2;skin++){
        YardMember *a=part+skin*2,*c=a+1;
        float thickness=2*(normalX?a->r.x:a->r.z);
        double expected=4*(double)span*base->r.y*thickness;
        assert(fabs(volume(a)+volume(c)-expected)<expected*.0005+.00001);
        for(int iy=-4;iy<=4;iy++)for(int ix=-4;ix<=4;ix++){
            float u=ix*.22f,v=iy*.21f,seam=(skin?-.16f:.16f)*v;
            if(fabsf(u-seam)<.001f)continue;
            Vec p=base->p;p.y+=v*base->r.y;
            if(normalX){p.x=a->p.x;p.z+=u*span;}else{p.z=a->p.z;p.x+=u*span;}
            assert(contains(a,p)==(u<seam));assert(contains(c,p)==(u>seam));samples++;
        }
    }
    assert(yard_construction_support(g,b,index,slot,0)==((1u<<4)|(1u<<5)));
    assert(yard_construction_support(g,b,index,slot,3)==((1u<<5)|(1u<<6)));
    assert(yard_construction_support(g,b,index,slot,7)==((1u<<4)|(1u<<5)|(1u<<6)));
    int draws=0;YardMember drawing;
    for(int p=0;p<8;p++)draws+=yard_construction_render_part(g,b,index,slot,p,&drawing);
    assert(draws==2); /* Two opaque skins hide their framing. */
    /* Every removed skin is wholly behind the retained opaque skin, even
       at its perimeter. Edge views and exposed assemblies keep both. */
    YardMember skin[2];
    assert(yard_construction_render_part(g,b,index,slot,0,skin));
    assert(yard_construction_render_part(g,b,index,slot,2,skin+1));
    for(int side=-1;side<=1;side+=2)for(int u=-1;u<=1;u++)for(int v=-1;v<=1;v++){
        Vec eye=base->p;eye.y+=v*base->r.y*.6f;
        if(normalX){eye.x+=side*(base->r.x+.5f);eye.z+=u*base->r.z*.6f;}
        else{eye.z+=side*(base->r.z+.5f);eye.x+=u*base->r.x*.6f;}
        int hidden=yard_construction_hidden_skin(b,slot,base,eye);assert(hidden==0||hidden==2);
        const YardMember *near=skin+(hidden?0:1),*far=skin+hidden/2;
        Vec points[8];yard_construction_vertices(far,points);
        float plane=(normalX?near->p.x:near->p.z)+side*(normalX?near->r.x:near->r.z);
        float start=normalX?eye.x:eye.z;
        for(int i=0;i<8;i++){
            float t=(plane-start)/((normalX?points[i].x:points[i].z)-start);
            assert(t>0&&t<1);
            Vec hit={eye.x+t*(points[i].x-eye.x),eye.y+t*(points[i].y-eye.y),eye.z+t*(points[i].z-eye.z)};
            assert(fabsf(hit.y-near->p.y)<=near->r.y+.00001f);
            assert(fabsf(normalX?hit.z-near->p.z:hit.x-near->p.x)<=(normalX?near->r.z:near->r.x)+.00001f);
        }
    }
    Vec edge=base->p;edge.y+=base->r.y+.01f;
    assert(yard_construction_hidden_skin(b,slot,base,edge)==-1);
    assert(yard_construction_hidden_skin(b,slot,base,base->p)==-1);
    for(int broken=0;broken<8;broken++){
        b->layersBroken[slot]=(uint16_t)(1u<<broken);
        assert(yard_construction_hidden_skin(b,slot,base,base->p)==-1);
        assert(yard_construction_count(g,b,index,slot)==8);
        for(int p=0;p<8;p++){
            assert(yard_construction_part(g,b,index,slot,p,&drawing)==(p!=broken));
            assert(yard_construction_part_from_base(g,b,slot,p,base,&drawing)==(p!=broken));
        }
        if(broken<4){
            draws=0;for(int p=0;p<8;p++)draws+=yard_construction_render_part(g,b,index,slot,p,&drawing);
            assert(draws==6);
        }
    }
    b->layersBroken[slot]=0;b->layersHurt[slot]=1;
    draws=0;for(int p=0;p<8;p++)draws+=yard_construction_render_part(g,b,index,slot,p,&drawing);
    assert(draws==3); /* A single bruised skin cannot tint its sound half. */
    b->layersHurt[slot]=0;assemblies++;
}
static void roof(const Facade *g,Piece *b,int index,const YardMember *base){
    float top=base->p.y-base->r.y;
    for(int part=0;part<8;part++){
        YardMember m;assert(yard_construction_part(g,b,index,15,part,&m));check_bounds(m);
        if(part<2){
            Vec slope=g->side?(Vec){m.r.x,0,0}:(Vec){0,0,m.r.z};
            slope=yard_construction_rotate(slope,m.roll,m.tilt);
            float lo=m.p.y-fabsf(slope.y),hi=m.p.y+fabsf(slope.y);
            assert(fabsf(lo-(top+.12f))<.00002f&&fabsf(hi-(top+1.05f))<.00002f);
            assert(m.fastener==YC_NAIL&&m.layer==YC_ROOF);
        }else assert(m.material==YM_WOOD&&m.fastener==YC_BOLT&&m.layer==YC_FRAME);
    }
    assert(yard_construction_support(g,b,index,15,0)==((1u<<2)|(1u<<4)|(1u<<6)));
    assert(yard_construction_support(g,b,index,15,1)==((1u<<3)|(1u<<5)|(1u<<6)));
    assert(yard_construction_support(g,b,index,15,6)==(15u<<2));
    for(int p=2;p<6;p++)assert(!yard_construction_support(g,b,index,15,p));
    assert(!yard_construction_support(g,b,index,15,7));
    if((index-g->first)%g->width+1<g->width){
        Piece next=*b;if(g->side)next.p.z+=3;else next.p.x+=3;
        YardMember a,c;assert(yard_construction_part(g,b,index,15,6,&a));
        assert(yard_construction_part(g,&next,index+1,15,6,&c));
        assert(a.p.y==c.p.y);
        assert(g->side?fabsf(a.p.z+a.r.z-(c.p.z-c.r.z))<.061f:
            fabsf(a.p.x+a.r.x-(c.p.x-c.r.x))<.061f);
    }
    roofs++;
}
int main(void){
    stair_metadata();
    for(int id=0;id<YP_COUNT;id++)for(int side=-1;side<=1;side++)for(int front=-1;front<=1;front+=2){
        YardPlan plan=yard_plan(id);
        Facade g={.first=40,.end=40+plan.width*plan.floors,.width=plan.width,.standing=plan.floors,
            .side=side,.front=front,.depth=(float)plan.depth,.plan=id,.x=21,.z=-17};
        for(int i=g.first;i<g.end;i++){
            float along=((i-g.first)%g.width-(g.width-1)*.5f)*3;
            Piece b={.p={21+(side?0:along),1.5f+3*((i-g.first)/g.width),-17+(side?along:0)},
                .r={side?plan.depth*.5f:1.5f,1.5f,side?1.5f:plan.depth*.5f},.kind=Y_ROOM,.state=Y_FIXED};
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                YardMember base,m;int exists=yard_member(&g,&b,i,slot,&base);
                int count=yard_construction_count(&g,&b,i,slot);
                int compound=yard_construction_wall(slot)||(slot==15&&yard_construction_pitched(&g));
                assert(count==(exists?(compound?8:1):0));
                if(!exists){assert(!yard_construction_part(&g,&b,i,slot,0,&m));continue;}
                if(yard_construction_wall(slot))wall(&g,&b,i,slot,&base);
                else if(count==8)roof(&g,&b,i,&base);
                else{
                    assert(yard_construction_part(&g,&b,i,slot,0,&m));
                    assert(!memcmp(&m.p,&base.p,sizeof(Vec))&&!memcmp(&m.r,&base.r,sizeof(Vec)));
                    assert(m.color==base.color&&m.material==base.material&&m.shape==YC_BOX&&m.fastener==YC_BOLT);
                    assert(!yard_construction_part(&g,&b,i,slot,1,&m));
                }
                b.broken|=1u<<slot;assert(!yard_construction_count(&g,&b,i,slot));
                assert(!yard_construction_part(&g,&b,i,slot,0,&m));
                assert(!yard_construction_part_from_base(&g,&b,slot,0,&base,&m));b.broken=0;
                assert(!yard_construction_part(&g,&b,i,slot,8,&m));
            }
        }
    }
    assert(assemblies>1000&&panels==assemblies*8&&roofs>100&&samples>100000);
    printf("YARD_CONSTRUCTION_PASS %u wall assemblies, %u convex parts, %u roof bays, %u complementary samples; openings/envelopes/masks/support/rotation\n",
        assemblies,panels,roofs,samples);
    return 0;
}
#endif
