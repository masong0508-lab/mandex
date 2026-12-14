#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Exercise the actual private pass scope as well as the public query. */
#include "yard.c"

static Yard support_test_yard;
static unsigned support_test_cases;
static float reference_floor(const Yard *y,Vec p,Vec r,float bottom,int *support){
    float height=0;*support=0;
    for(int k=0;k<y->buildingCount;k++){
        const Facade *g=y->building+k;if(!g->standing)continue;
        float hx=g->side?g->depth*.5f:g->width*1.5f,hz=g->side?g->width*1.5f:g->depth*.5f;
        if(fabsf(p.x-g->x)>hx+r.x+.04f||fabsf(p.z-g->z)>hz+r.z+.04f)continue;
        int top=(int)floorf((bottom+.035f)/3)-1;if(top>=g->standing)top=g->standing-1;
        for(int row=top;row>=0&&(row+1)*3>height;row--)
            for(int i=g->first+row*g->width;i<g->first+(row+1)*g->width;i++){
                if(y->body[i].state!=Y_FIXED)continue;
                static const int slots[]={0,16,17,18};
                for(unsigned s=0;s<sizeof slots/sizeof *slots;s++){
                    YardMember m;if(!yard_member(g,y->body+i,i,slots[s],&m))continue;
                    float h=m.p.y+m.r.y;
                    if(h<=bottom+.035f&&h>height&&fabsf(p.x-m.p.x)<=m.r.x+r.x&&fabsf(p.z-m.p.z)<=m.r.z+r.z){
                        height=h;*support=i*Y_MEMBER_COUNT+slots[s]+1;
                    }
                }
            }
        /* Same authored surfaces, deliberately without candidate masks,
           cached footprints or row rejection. The separate roof/debris
           tests check the geometric plane and per-skin wake behavior. */
        if(yard_construction_pitched(g))for(int i=g->end-g->width;i<g->end;i++){
            if(y->body[i].state!=Y_FIXED)continue;
            for(int part=0;part<YC_PARTS;part++){
                YardMember roof;float h;
                if(yard_construction_part(g,y->body+i,i,15,part,&roof)&&roof_surface(&roof,p,r,&h)&&h<=bottom+.035f&&h>height){
                    height=h;*support=Y_ROOF_SUPPORT|((i*8+part)+1);
                }
            }
        }
    }
    return height;
}
static void support_test_query(Vec p,Vec r,float bottom){
    int expected_id,actual_id;float expected=reference_floor(&support_test_yard,p,r,bottom,&expected_id);
    float actual=yard_floor_below(&support_test_yard,p,r,bottom,&actual_id);
    if(memcmp(&expected,&actual,sizeof expected)||expected_id!=actual_id){
        fprintf(stderr,"support mismatch %u: (%g,%g,%g) radius(%g,%g) bottom%g height%.9g/%.9g id%d/%d scope%d\n",
            support_test_cases,p.x,p.y,p.z,r.x,r.z,bottom,actual,expected,actual_id,expected_id,
            supportWorld.owner==&support_test_yard);
        assert(0);
    }
    support_test_cases++;
}
static void support_test_fixture(int plan,int side,float origin){
    Yard *y=&support_test_yard;memset(y,0,sizeof *y);
    YardPlan p=yard_plan(plan);y->buildingCount=2;y->count=y->homeCount=y->bridge=128+3*p.width;
    for(int k=0;k<2;k++){
        Facade *g=y->building+k;
        *g=(Facade){.first=k*128,.end=k*128+3*p.width,.width=p.width,.standing=3,
            .x=origin,.z=-origin,.depth=p.depth,.side=side,.front=k?-1:1,.plan=plan};
        for(int i=g->first;i<g->end;i++){
            int row=(i-g->first)/g->width,col=(i-g->first)%g->width;
            float across=3*(col-(g->width-1)*.5f);
            y->body[i]=(Piece){.kind=Y_ROOM,.group=k,.state=Y_FIXED,
                .p={origin+(side?0:across),1.5f+row*3,-origin+(side?across:0)}};
        }
    }
}
static void support_test_boundaries(void){
    static const float origins[]={0,8192,-8192,130900,-130900,180000,-180000};
    static const int slots[]={0,16,17,18};
    Yard *y=&support_test_yard;
    for(int plan=0;plan<YP_COUNT;plan++)for(int side=-1;side<=1;side++)
        for(unsigned o=0;o<sizeof origins/sizeof *origins;o++){
            support_test_fixture(plan,side,origins[o]);Facade *g=y->building;
            for(int scope=0;scope<2;scope++){
                if(scope)support_begin(y);
                for(int i=g->first;i<g->end;i++)for(unsigned s=0;s<sizeof slots/sizeof *slots;s++){
                    YardMember m;if(!yard_member(g,y->body+i,i,slots[s],&m))continue;
                    for(int axis=0;axis<2;axis++)for(int sign=-1;sign<=1;sign+=2)
                        for(int edge=-1;edge<=1;edge++){
                            Vec r={.137f,0,.219f},p=m.p;
                            float *coordinate=axis?&p.z:&p.x;
                            *coordinate+=sign*((axis?m.r.z:m.r.x)+(axis?r.z:r.x));
                            if(edge)*coordinate=nextafterf(*coordinate,edge<0?-INFINITY:INFINITY);
                            support_test_query(p,r,m.p.y+m.r.y+.04f);
                        }
                    Vec p=m.p;p.y=m.p.y+m.r.y;
                    float boundary=p.y-.035f;
                    support_test_query(p,(Vec){0},nextafterf(boundary,-INFINITY));
                    support_test_query(p,(Vec){0},boundary);
                    support_test_query(p,(Vec){0},nextafterf(boundary,INFINITY));
                    support_test_query(p,(Vec){64,0,64},p.y+.04f);
                }
                support_test_query((Vec){g->x,0,g->z},(Vec){0},.23f);
                supportWorld.owner=NULL;
            }
        }
}
static void support_test_mutations(void){
    Yard *y=&support_test_yard;support_test_fixture(YP_CIVIC,0,0);
    /* The two buildings use aliased cache indices and identical support
       planes. The original first-member identity must win every tie. */
    Vec p={-3,3,0};support_begin(y);support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    y->body[0].broken=1u|(1u<<16);support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    y->body[128].state=Y_FALL;support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    y->body[0].broken=0;support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    y->body[128].state=Y_FIXED;y->body[128].p.y+=.015f;support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    y->body[0].p.x+=.2f;y->body[128].p.z+=.2f;support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    y->building[0].standing=0;support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    y->building[1].standing=0;support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    supportWorld.owner=NULL;support_begin(y);
    y->building[1].standing=3;support_test_query(p,(Vec){.1f,0,.1f},3.23f);
    supportWorld.owner=NULL;
    /* Public queries outside a pass must validate changed footprint keys. */
    y->building[1].depth=17;support_test_query((Vec){-3,3,7},(Vec){0},3.23f);
    y->building[1].x+=8;support_test_query(p,(Vec){0},3.23f);
}
int main(void){
    support_test_boundaries();support_test_mutations();
    printf("YARD_SUPPORT_PASS %u exact height/identity cases; boundaries, live damage/state, cache aliases, far coordinates\n",support_test_cases);
    return 0;
}
