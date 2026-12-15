/* A released component must retain the exact geometry rendered on its
   tilted bay. Exercise the production emitter, ray and distance helpers. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "yard.c"

static Yard world;
static Vec difference(Vec a,Vec b){return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static Vec product(Vec a,Vec b){return (Vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static Vec offset(Vec p,Vec n,float distance){return (Vec){p.x+n.x*distance,p.y+n.y*distance,p.z+n.z*distance};}
static float length(Vec p){return sqrtf(p.x*p.x+p.y*p.y+p.z*p.z);}
static void near(Vec a,Vec b){assert(length(difference(a,b))<.00003f);}
static void cache_bounds(int index){
    YFragment *f=world.fragments.body+index;
    for(int change=0;change<5;change++){
        if(change==1)f->restRoll+=.13f;
        if(change==2)f->restTilt-=.17f;
        if(change==3)f->roll+=.11f;
        if(change==4)f->tilt-=.19f;
        Vec direct=yf_bounds(f),cached=yf_cached_bounds(&world.fragments,index);
        assert(!memcmp(&direct,&cached,sizeof direct));
        cached=yf_cached_bounds(&world.fragments,index);assert(!memcmp(&direct,&cached,sizeof direct));
        assert(fabsf(yf_half_y(f)-direct.y)<.000001f);
        YardMember member=fragment_member(f);Vec vertices[8];yard_construction_vertices(&member,vertices);
        Vec memberBounds=yard_construction_bounds(&member);near(memberBounds,direct);
        for(int i=0;i<8;i++){
            Vec v=difference(vertices[i],f->p);
            assert(fabsf(v.x)<=direct.x+.00003f&&fabsf(v.y)<=direct.y+.00003f&&fabsf(v.z)<=direct.z+.00003f);
        }
    }
}
int main(void){
    world.count=world.homeCount=world.bridge=world.buildingCount=1;
    world.held=world.heldPart=world.hook=world.hookPart=-1;
    Facade *g=world.building;Piece *b=world.body;
    *g=(Facade){.first=0,.end=1,.width=1,.standing=1,.front=-1,.plan=YP_COTTAGE,.depth=7,.x=8,.z=-6};
    *b=(Piece){.p={8,7,-6},.r={1.5f,1.5f,3.5f},.kind=Y_ROOM,.state=Y_FALL,.group=0};
    world.eye=b->p;
    unsigned cases=0,rayCases=0;
    for(int side=-1;side<=1;side++)for(int pose=0;pose<4;pose++){
        g->side=side;b->r=side?(Vec){3.5f,1.5f,1.5f}:(Vec){1.5f,1.5f,3.5f};
        b->roll=(pose&1)?.47f:0;b->tilt=(pose&2)?-.39f:0;
        for(int slot=13;slot<=15;slot++)for(int part=0;part<8;part++){
            YardMember attached;assert(yard_construction_part(g,b,0,slot,part,&attached));
            Vec before[8];yard_construction_vertices(&attached,before);
            for(int i=0;i<8;i++){
                Vec turned=yard_construction_rotate(difference(before[i],b->p),b->roll,b->tilt);
                before[i]=(Vec){b->p.x+turned.x,b->p.y+turned.y,b->p.z+turned.z};
            }
            world.fragments=(YFragmentPool){0};
            emit_member_part(&world,b,slot,part,&attached,(Vec){1,2,3});
            assert(world.fragments.count==1);
            const YFragment *f=world.fragments.body;
            assert(f->owner==0&&f->member==slot&&f->part==part&&f->shape==attached.shape);
            YardMember released=fragment_member(f);Vec after[8];yard_construction_vertices(&released,after);
            for(int i=0;i<8;i++)near(before[i],after[i]);
            for(int face=0;face<6;face++){
                const uint8_t *ids=yard_construction_faces[face];Vec middle={0};
                for(int i=0;i<4;i++)middle=offset(middle,before[ids[i]],.25f);
                Vec n=product(difference(before[ids[1]],before[ids[0]]),difference(before[ids[2]],before[ids[0]]));
                float scale=1/length(n);n=(Vec){n.x*scale,n.y*scale,n.z*scale};
                Vec eye=offset(middle,n,2),aim={-n.x,-n.y,-n.z};float distance=0;
                assert(member_ray(&released,eye,aim,4,&distance)&&fabsf(distance-2)<.0003f);
                assert(fabsf(member_distance(offset(middle,n,.2f),&released)-.04f)<.00003f);
                rayCases++;
            }
            cache_bounds(0);cases++;
        }
    }
    printf("YARD_DETACH_POSE_PASS %u wall/roof releases, %u face rays, exact rest-then-bay vertices and live bounds cache\n",cases,rayCases);
    return 0;
}
