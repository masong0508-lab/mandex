/* Frozen eighth loop bodies are independent of the new mask traversal.
   Both paths share only unchanged shape/narrow-phase helpers. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "yard.c"

static int reference_lot_at(const Yard *y,Vec p){
    int x=(int)p.x,z=(int)p.z;
    uint32_t lots=UINT32_MAX;
    if(navigationWorld.owner==y){NavigationBounds q=navigation_query(p,0);lots=navigation_world_lots(y,&q);}
    for(int i=0;i<y->buildingCount;i++){
        if(!(lots&(1u<<i)))continue;
        const Facade *g=y->building+i;if(!g->standing)continue;
        const NavigationLot *c=navigationWorld.owner==y?navigationWorld.lot+i:navigation_lot(g,i);
        if(x<c->minX||x>c->maxX||z<c->minZ||z>c->maxZ)continue;
        if(fabsf(p.x-g->x)<c->halfX && fabsf(p.z-g->z)<c->halfZ)return i;
    }return -1;
}

static int reference_walk_blocked(const Yard *y,Vec from,Vec next,float radius,int props){
    NavigationBounds query=navigation_query(next,radius);
    int x=(int)next.x,z=(int)next.z,reach=(int)radius+1;
    uint32_t lots=navigation_world_lots(y,&query);
    for(int k=0;k<y->buildingCount;k++){
        if(!(lots&(1u<<k)))continue;
        const Facade *g=y->building+k;
        if(!g->standing)continue;
        const NavigationLot *c=navigationWorld.owner==y?navigationWorld.lot+k:navigation_lot(g,k);
        if(x<c->minX-reach||x>c->maxX+reach||z<c->minZ-reach||z>c->maxZ+reach)continue;
        if(fabsf(next.x-g->x)>c->halfX+radius || fabsf(next.z-g->z)>c->halfZ+radius)continue;
        float t=city_along(g,next),across=city_across(g,next);
        int low=yard_floor_int((next.y-.3f)/3),high=yard_floor_int((next.y+1.94f)/3);if(low<0)low=0;if(high>=g->standing)high=g->standing-1;
        for(int row=low;row<=high;row++){
            if(t>0 && t<1){
                if(row>0 && fabsf(fabsf(across)-.96f)<radius+.03f){
                    const Piece *below=y->body+g->first+(row-1)*g->width+g->width/2;
                    int strip=across<0?17:18;if(below->state==Y_FIXED && !(below->broken&(1u<<strip)))return 1;
                }
                if(fabsf(across)<.92f+radius && city_section(y,k,row,t)){
                    float rise=3*(row+t)-next.y;
                    if(rise>-.95f && rise<2.16f && (fabsf(across)>.92f-radius||rise>.28f))return 1;
                }
            }
            for(int i=g->first+row*g->width;i<g->first+(row+1)*g->width;i++){
                const Piece *bay=y->body+i;
                if(bay->state!=Y_FIXED || fabsf(next.x-bay->p.x)>bay->r.x+radius+.5f ||
                   fabsf(next.z-bay->p.z)>bay->r.z+radius+.5f)continue;
                NavigationMembers *cache=navigation_members(g,bay,i);
                for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                    if(slot>=19)continue;
                    const YardMember *m=navigation_member(cache,g,bay,i,slot);if(!m)continue;
                    /* All wall children remain inside this cached envelope.
                       Reject a distant assembly before decoding its layers;
                       pitched roofs retain their full overhanging geometry. */
                    int pitched=slot==15&&yard_construction_pitched(g);
                    if(!pitched&&!navigation_intersects(&query,cache->bounds+slot))continue;
                    if((bay->layersBroken[slot]||pitched)&&yard_construction_count_from_base(g,slot)>1){
                        int count=yard_construction_count_from_base(g,slot);
                        for(int part=0;part<count;part++){
                            YardMember layer;if(!yard_construction_part_from_base(g,bay,slot,part,m,&layer))continue;
                            if(city_overlap(from,next,radius,layer.p,yard_construction_bounds(&layer)))return 1;
                        }
                        continue;
                    }
                    int floor=slot==0||(slot>=16&&slot<=18);
                    if(floor && m->p.y+m->r.y<=next.y+.28f)continue;
                    if(city_overlap(from,next,floor?0:radius,m->p,m->r))return 1;
                }
                if(yard_furniture_blocks_walk(y,i,from,next,radius))return 1;
            }
        }
    }
    /* Loose parts retain collision outside the room that owns their identity. */
    if(props){
        int batch=navigationWorld.owner==y;NavigationCandidates candidates;
        if(batch){
            navigation_world_candidates(&query,&candidates);
            for(int w=0;w<(y->furnitureActive+31)/32;w++)for(uint32_t mask=candidates.motion[w];mask;mask&=mask-1){
                int i=w*32+__builtin_ctz(mask);
                if(i<y->furnitureActive&&navigation_motion_blocked(y,i,from,next,radius))return 1;
            }
        }else for(int i=0;i<y->furnitureActive;i++)if(navigation_motion_blocked(y,i,from,next,radius))return 1;
        if(yard_furniture_rest_blocked(y,from,next,radius))return 1;
        if(batch){
            for(int w=y->bridge/32;w<(y->homeCount+31)/32;w++)for(uint32_t mask=candidates.body[w];mask;mask&=mask-1){
                int i=w*32+__builtin_ctz(mask);if(i<y->bridge||i>=y->homeCount)continue;
                const Piece *b=y->body+i;
                if(b->state!=Y_SPENT&&b->state!=Y_HELD&&navigation_intersects(&query,navigationWorld.body+i)&&
                   city_overlap(from,next,radius,b->p,b->r))return 1;
            }
        }else for(int i=y->bridge;i<y->homeCount;i++){
            const Piece *b=y->body+i;
            if(b->state!=Y_SPENT&&b->state!=Y_HELD&&navigation_body_intersects(b,i,&query)&&
               city_overlap(from,next,radius,b->p,b->r))return 1;
        }
    }
    return 0;
}

static Yard scene,foreign;
static unsigned lot_checks,obstacle_checks,hits,misses,first_hits;
static void prepare(float origin,int count,int coincident){
    memset(&scene,0,sizeof scene);scene.buildingCount=count;scene.count=scene.homeCount=scene.bridge=count*2;
    for(int i=0;i<count;i++){
        float x=origin+(coincident?0:(i%5-2)*16),z=-origin+(coincident?0:(i/5-3)*16);
        Facade *g=scene.building+i;
        *g=(Facade){.x=x,.z=z,.first=i*2,.end=i*2+2,.width=1,.standing=2,
            .side=i%2,.front=1,.plan=YP_CIVIC,.depth=7};
        for(int row=0;row<2;row++){
            int b=i*2+row;scene.body[b]=(Piece){.kind=Y_ROOM,.group=i,.state=Y_FIXED,
                .p={x,1.5f+row*3,z},.r=g->side?(Vec){3.5f,1.5f,1.5f}:(Vec){1.5f,1.5f,3.5f}};
            for(int s=0;s<Y_FURNITURE_SLOTS;s++)scene.furnishings[b][s].state=Y_SPENT;
        }
    }
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++)scene.furnitureMotion[i].owner=UINT16_MAX;
}
static void force_mask(uint32_t mask){
    navigationWorld.wide.lots=0;
    for(int i=0;i<NAV_CELLS;i++)navigationWorld.cell[i].lots=mask;
}
static void compare(Vec from,Vec next,float radius,int props){
    int expected=reference_lot_at(&scene,next),actual=yard_lot_at(&scene,next);
    if(actual!=expected){fprintf(stderr,"lot mismatch mask case=%u expected=%d actual=%d\n",lot_checks,expected,actual);assert(0);}
    lot_checks++;first_hits+=actual>=0;
    expected=reference_walk_blocked(&scene,from,next,radius,props);
    actual=yard_walk_blocked(&scene,from,next,radius,props);
    if(actual!=expected){fprintf(stderr,"obstacle mismatch case=%u expected=%d actual=%d\n",obstacle_checks,expected,actual);assert(0);}
    obstacle_checks++;hits+=actual!=0;misses+=actual==0;
}
static void overlapping_masks(void){
    static const uint32_t masks[]={0,1,2,3,UINT32_C(0x40000000),UINT32_C(0x80000000),
        UINT32_C(0x80000001),UINT32_C(0x55555555),UINT32_C(0xaaaaaaaa),UINT32_MAX};
    static const int counts[]={0,1,2,15,30,Y_BUILDINGS};
    static const float origin[]={0,-16,16,-8192,8192,-180000,180000};
    for(unsigned o=0;o<sizeof origin/sizeof *origin;o++)for(unsigned c=0;c<sizeof counts/sizeof *counts;c++){
        prepare(origin[o],counts[c],1);
        if(scene.buildingCount>1){scene.building[0].standing=0;scene.body[2].broken|=1u<<13;}
        for(int scope=0;scope<3;scope++){
            if(scope==1)yard_walk_begin(&scene);
            else if(scope==2){memset(&foreign,0,sizeof foreign);yard_walk_begin(&foreign);}
            else yard_walk_end(&scene);
            for(unsigned m=0;m<sizeof masks/sizeof *masks;m++){
                if(scope==1)force_mask(masks[m]);
                for(int edge=0;edge<9;edge++){
                    float dx=(edge-4)*.45f;
                    if(edge==0)dx=nextafterf(-1.5f,-INFINITY);
                    if(edge==1)dx=-1.5f;
                    if(edge==2)dx=nextafterf(-1.5f,INFINITY);
                    if(edge==6)dx=nextafterf(1.5f,-INFINITY);
                    if(edge==7)dx=1.5f;
                    if(edge==8)dx=nextafterf(1.5f,INFINITY);
                    Vec next={origin[o]+dx,edge%3*.8f,-origin[o]+(edge%2?0:3.2f)};
                    Vec from={next.x+.8f,next.y,next.z};
                    compare(from,next,edge%2?.21f:0,edge%2);
                }
            }
            if(scope==1)yard_walk_end(&scene);else if(scope==2)yard_walk_end(&foreign);
        }
    }
}
static void authored_grid(void){
    static const float offsets[]={0,-16,16,-130900,130900,-180000,180000};
    for(unsigned o=0;o<sizeof offsets/sizeof *offsets;o++){
        prepare(offsets[o],Y_BUILDINGS,0);
        /* A partial wall and an absent earlier lot must not hide a later
           overlapping obstacle or make a high candidate bit unreachable. */
        scene.building[1].standing=0;
        scene.body[6].layersBroken[13]=1;
        for(int scope=0;scope<2;scope++){
            if(scope)yard_walk_begin(&scene);
            for(int lot=0;lot<scene.buildingCount;lot++)for(int axis=0;axis<2;axis++)for(int side=-1;side<=1;side+=2){
                const Facade *g=scene.building+lot;
                float half=axis?(g->side?1.5f:3.5f):(g->side?3.5f:1.5f);
                for(int edge=-1;edge<=1;edge++){
                    float offset=side*half;
                    if(edge)offset=nextafterf(offset,edge<0?-INFINITY:INFINITY);
                    Vec next={g->x,.4f,g->z};if(axis)next.z+=offset;else next.x+=offset;
                    Vec from=next;if(axis)from.z+=side*.8f;else from.x+=side*.8f;
                    compare(from,next,.21f,1);
                }
            }
            if(scope)yard_walk_end(&scene);
        }
    }
}
static void count_boundaries(void){
    /* Production has 31 lots. Exercise the 32-bit bound without creating
       or dereferencing a nonexistent 32nd facade: empty masks, then an
       immediate first-lot hit. No shift by 32 is permitted. */
    prepare(0,1,1);yard_walk_begin(&scene);scene.buildingCount=32;
    force_mask(0);compare((Vec){2,.4f,0},(Vec){1.4f,.4f,0},.21f,0);
    force_mask(1);compare((Vec){2,.4f,0},(Vec){1.4f,.4f,0},.21f,0);
    assert(yard_lot_at(&scene,(Vec){0,0,0})==0);
    yard_walk_end(&scene);scene.buildingCount=1;
    /* At a coincident center the lowest live candidate wins, even when
       high bits outside buildingCount are set. */
    prepare(0,Y_BUILDINGS,1);yard_walk_begin(&scene);
    force_mask(UINT32_C(0xc0000000));assert(yard_lot_at(&scene,(Vec){0,0,0})==30);
    force_mask(UINT32_C(0x80000006));assert(yard_lot_at(&scene,(Vec){0,0,0})==1);
    scene.building[1].standing=0;assert(yard_lot_at(&scene,(Vec){0,0,0})==2);
    force_mask(UINT32_C(0x80000000));assert(yard_lot_at(&scene,(Vec){0,0,0})==-1);
    yard_walk_end(&scene);
}
int main(void){
    overlapping_masks();authored_grid();count_boundaries();assert(hits&&misses&&first_hits);
    printf("YARD_NAVIGATION_MASK_PASS %u exact lot and %u obstacle comparisons; %u blocked, %u clear, %u lot hits; sparse/high/overlapping masks, scoped/unscoped/far fallback, count 0/32\n",
        lot_checks,obstacle_checks,hits,misses,first_hits);return 0;
}
