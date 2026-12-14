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
static void support_test_lot_keys(void){
    /* Rebuild each scope from the former uncached expression. Mutating one
       input at a time catches a missing footprint key, including reuse of
       the same world/address while streaming and zero-depth fallback. */
    Yard *y=&support_test_yard;memset(y,0,sizeof *y);y->buildingCount=1;
    Facade *g=y->building;*g=(Facade){.width=3,.standing=1,.depth=7};
    unsigned cases=0;
    for(int pass=0;pass<512;pass++){
        switch(pass%6){
        case 0:g->x=pass%4?-8192.015625f+pass:180000.f-pass;break;
        case 1:g->z=pass%4?8192.015625f-pass:-180000.f+pass;break;
        case 2:g->depth=pass%5?3.125f+(pass%19):0;break;
        case 3:g->width=1+pass%11;break;
        case 4:g->side=(pass%3)-1;break;
        default:g->standing=!g->standing;break;
        }
        float d=(g->depth?g->depth:7)*.5f,w=g->width*1.5f;
        NavigationBounds expected=navigation_bounds((Vec){g->x,0,g->z},
            (Vec){g->side?d:w,0,g->side?w:d});
        const NavigationLot *cached=navigation_lot(g,0);
        assert(!memcmp(&expected,&cached->bounds,sizeof expected));
        uint32_t cells[NAV_CELLS]={0},wide=0;int x0,x1,z0,z1;
        if(!navigation_cells(&expected,&x0,&x1,&z0,&z1))wide=1;
        else for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)cells[navigation_hash(x,z)]=1;
        support_begin(y);yard_walk_begin(y);
        assert(supportWorld.wide==wide);
        assert(navigationWorld.wide.lots==(g->standing?wide:0));
        for(int i=0;i<NAV_CELLS;i++){
            assert(supportWorld.cell[i]==cells[i]);
            assert(navigationWorld.cell[i].lots==(g->standing?cells[i]:0));
        }
        supportWorld.owner=NULL;yard_walk_end(y);cases++;
    }
    printf("YARD_LOT_BOUNDS_PASS %u changed-key and scoped-mask comparisons\n",cases);
}
static void impact_lot_boundaries(void){
    static const float origins[]={0,-.015625f,8192,-8192,130900,-130900,180000,-180000};
    static const float radii[]={0,.137f,1.25f,7.5f,31.99f,64,130900};
    Yard *y=&support_test_yard;unsigned cases=0,retained=0;
    for(int plan=0;plan<YP_COUNT;plan++)for(int side=-1;side<=1;side++)
        for(unsigned o=0;o<sizeof origins/sizeof *origins;o++)for(int fallback=0;fallback<2;fallback++){
            support_test_fixture(plan,side,origins[o]);
            if(fallback)for(int k=0;k<y->buildingCount;k++)y->building[k].depth=0;
            support_begin(y);
            const Facade *g=y->building;
            float half=(g->depth?g->depth:7)*.5f,width=g->width*1.5f;
            for(unsigned ri=0;ri<sizeof radii/sizeof *radii;ri++){
                Vec r={radii[ri],.5f,radii[(ri+2)%(sizeof radii/sizeof *radii)]};
                for(int sx=-1;sx<=1;sx+=2)for(int sz=-1;sz<=1;sz+=2)
                    for(int ex=-1;ex<=1;ex++)for(int ez=-1;ez<=1;ez++){
                        Vec p={g->x+sx*(r.x+(g->side?half:width)+.5f),0,
                            g->z+sz*(r.z+(g->side?width:half)+.5f)};
                        if(ex)p.x=nextafterf(p.x,ex<0?-INFINITY:INFINITY);
                        if(ez)p.z=nextafterf(p.z,ez<0?-INFINITY:INFINITY);
                        uint32_t mask=yard_impact_lots(y,p,r);
                        for(int k=0;k<y->buildingCount;k++){
                            const Facade *lot=y->building+k;
                            float h=(lot->depth?lot->depth:7)*.5f,w=lot->width*1.5f;
                            if(lot->standing&&fabsf(p.x-lot->x)<=r.x+(lot->side?h:w)+.5f&&
                               fabsf(p.z-lot->z)<=r.z+(lot->side?w:h)+.5f){
                                assert(mask&(1u<<k));retained++;
                            }
                        }
                        cases++;
                    }
            }
            supportWorld.owner=NULL;
            assert(yard_impact_lots(y,(Vec){0},(Vec){0})==UINT32_MAX);
        }
    support_begin(y);
    assert(yard_impact_lots(y,(Vec){INFINITY,0,0},(Vec){0})==UINT32_MAX);
    assert(yard_impact_lots(y,(Vec){0},(Vec){-1,0,0})==UINT32_MAX);
    supportWorld.owner=NULL;
    printf("YARD_IMPACT_LOTS_PASS %u boundary queries retain %u original lot candidates; far, zero-depth and unscoped fallbacks\n",cases,retained);
}
int main(void){
    support_test_boundaries();support_test_mutations();support_test_lot_keys();impact_lot_boundaries();
    printf("YARD_SUPPORT_PASS %u exact height/identity cases; boundaries, live damage/state, cache aliases, far coordinates\n",support_test_cases);
    return 0;
}
