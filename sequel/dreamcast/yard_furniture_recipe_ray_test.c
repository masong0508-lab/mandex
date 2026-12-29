/* Compare against the complete prefilter-free e306c33 trace. Recipe-space
   rejection must not change distances, finite identities or tie order. */
#define GH_RECIPE_RAY_TEST 1
#include "yard_furniture.c"
#include <assert.h>
#include <stdio.h>
#include <time.h>

static unsigned measuring,decodes;
void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *fn,void *caller){
    (void)caller;if(measuring&&fn==(void *)decode_furnishing)decodes++;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *fn,void *caller){(void)fn;(void)caller;}
static float reference_trace(const Yard *y,Vec eye,Vec aim,float best,int *bay,int *slot){
    /* Fixed furniture is queried only in intersected rooms. Detached pieces
       are queried by identity, even after being thrown into another street. */
    YardRayQuery fixed;yard_fixed_ray_query(y,eye,aim,best,&fixed);
    for(int i=0;i<y->count;i++){
        const Piece *b=y->body+i;if(b->kind!=Y_ROOM||b->state!=Y_FIXED)continue;
        if(b->group>=0&&(!(fixed.mask&(1u<<b->group))||i<fixed.first[b->group]||i>=fixed.end[b->group]))continue;
        float lo=0,hi=best;
        if(!ray_axis(b->p.x-eye.x,b->r.x+.5f,aim.x,&lo,&hi)||!ray_axis(b->p.z-eye.z,b->r.z+.5f,aim.z,&lo,&hi)||!ray_axis(b->p.y-eye.y,b->r.y+1.5f,aim.y,&lo,&hi))continue;
        const YFurnitureRecipe *r=recipe(y,i);if(!r)continue;
        for(int a=0;a<r->count;a++)if(y->furnishings[i][a].state==Y_FIXED){
            YardFurnishing f;collider_at(y,i,a,furnitureParts+furnitureIndices[r->first+a],&f);Vec extent=yard_furniture_bounds(&f);lo=0;hi=best;
            if(ray_axis(f.p.x-eye.x,extent.x,aim.x,&lo,&hi)&&ray_axis(f.p.y-eye.y,extent.y,aim.y,&lo,&hi)&&ray_axis(f.p.z-eye.z,extent.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
        }
    }
    float length2=aim.x*aim.x+aim.y*aim.y+aim.z*aim.z;
    int coarse=best>=0&&best<=128&&length2>.99f&&length2<1.01f&&
        fabsf(eye.x)<1000000&&fabsf(eye.y)<1000000&&fabsf(eye.z)<1000000;
    int32_t eq[3]={0},aq[3]={0};int reach=0;
    if(coarse){
        eq[0]=yard_trunc_scaled(eye.x,6);eq[1]=yard_trunc_scaled(eye.y,6);eq[2]=yard_trunc_scaled(eye.z,6);
        aq[0]=yard_trunc_scaled(aim.x,12);aq[1]=yard_trunc_scaled(aim.y,12);aq[2]=yard_trunc_scaled(aim.z,12);
        reach=yard_trunc_scaled(best*1.01f+Y_FURNITURE_RADIUS*2+1,6);
    }
    /* Deferred parts still attached to one bay have the same conservative
       broad bound. This read-only query cannot move their parent: test it
       once, then retain the original ordered per-part narrow phase. Stored
       pending poses and independent moving/resting parts never share it. */
    uint32_t tested[(Y_BODIES+31)/32]={0},accepted[(Y_BODIES+31)/32]={0};
    for(unsigned j=0;j<y->furnitureChangedCount;j++){
        unsigned id=y->furnitureChanged[j];int i=id/Y_FURNITURE_SLOTS,a=id%Y_FURNITURE_SLOTS;
        const YardFurnitureState *s=&y->furnishings[i][a];if(s->state==Y_FIXED||s->state==Y_SPENT||s->state==Y_HELD)continue;
        if(coarse){
            if(s->state==Y_FALL&&!(y->furniturePendingStored[i]&(UINT64_C(1)<<a))){
                unsigned word=(unsigned)i>>5;uint32_t bit=UINT32_C(1)<<(i&31);
                if(!(tested[word]&bit)){
                    tested[word]|=bit;
                    if(changed_ray_near(y,s,i,a,eq,aq,reach))accepted[word]|=bit;
                }
                if(!(accepted[word]&bit))continue;
            }else if(!changed_ray_near(y,s,i,a,eq,aq,reach))continue;
        }
        YardFurnishing f;Vec r;if(!furniture_collider_extent_at(y,i,a,&f,&r))continue;float lo=0,hi=best;
        if(ray_axis(f.p.x-eye.x,r.x,aim.x,&lo,&hi)&&ray_axis(f.p.y-eye.y,r.y,aim.y,&lo,&hi)&&ray_axis(f.p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
    }return best;
}
static Yard world;
static unsigned queries,hits,rejected,reference_decodes,candidate_decodes;
static uint32_t seed=3910483;
static float random_unit(void){seed=seed*1664525u+1013904223u;return (seed>>8)*(1.f/16777216);}
static void compare(Vec eye,Vec aim,float reach){
    int old_bay=-1,old_slot=-1,bay=-1,slot=-1;
    decodes=0;measuring=1;
    float expected=reference_trace(&world,eye,aim,reach,&old_bay,&old_slot);
    measuring=0;unsigned before=decodes;reference_decodes+=before;
    decodes=0;measuring=1;
#ifdef GH_RECIPE_RAY_BASELINE
    float actual=reference_trace(&world,eye,aim,reach,&bay,&slot);
#else
    float actual=yard_furniture_trace(&world,eye,aim,reach,&bay,&slot);
#endif
    measuring=0;candidate_decodes+=decodes;assert(decodes<=before);rejected+=before-decodes;
    if(memcmp(&expected,&actual,sizeof actual)||bay!=old_bay||slot!=old_slot){
        fprintf(stderr,"recipe ray mismatch %u: %.9g / %.9g, owner %d / %d, slot %d / %d\n",queries,actual,expected,bay,old_bay,slot,old_slot);assert(0);
    }
    queries++;hits+=bay>=0;
}
static void actual_jobs(void){
    for(int job=0;job<6;job++){
        memset(&world,0,sizeof world);yard_enter_story(&world,job,(YardPad){.connected=1});
        for(int n=0;n<900;n++){
            Vec eye={(random_unit()-.5f)*120,random_unit()*38,(random_unit()-.5f)*90};
            float yaw=random_unit()*6.2831853f,pitch=(random_unit()-.5f)*2.6f;
            Vec aim={sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
            compare(eye,aim,86);
        }
        for(int bay=0;bay<world.count;bay++){
            if(world.body[bay].kind!=Y_ROOM||world.body[bay].state!=Y_FIXED)continue;
            const YFurnitureRecipe *r=recipe(&world,bay);if(!r)continue;
            for(int slot=0;slot<r->count;slot+=7){
                YardFurnishing f;assert(yard_furniture_at(&world,bay,slot,&f));
                compare((Vec){f.p.x-4,f.p.y,f.p.z},(Vec){1,0,0},86);
                compare((Vec){f.p.x,f.p.y+4,f.p.z},(Vec){0,-1,0},86);
                compare((Vec){f.p.x,f.p.y,f.p.z-4},(Vec){0,0,1},86);
                compare((Vec){f.p.x-f.r.x,f.p.y+f.r.y,f.p.z-4},(Vec){0,0,1},86);
            }
        }
    }
}
static void moved_and_turned(void){
    memset(&world,0,sizeof world);yard_enter_story(&world,Y_ARCADE,(YardPad){.connected=1});
    for(int mode=0;mode<8;mode++){
        for(int k=0;k<world.buildingCount;k++){
            Facade *g=world.building+k;float dx=mode==1?30000:mode==2?-60000:mode==3?30000:0;
            g->x+=dx;g->z-=dx;
            for(int i=g->first;i<g->end;i++){
                Piece *b=world.body+i;b->p.x+=dx;b->p.z-=dx;
                b->roll=mode==4?.3f:0;b->tilt=mode==5?-.2f:0;
                const YFurnitureRecipe *r=recipe(&world,i);if(!r)continue;
                for(int s=0;s<r->count;s+=11){
                    YardFurnitureState *part=&world.furnishings[i][s];
                    if(mode>=6){
                        part->state=Y_REST;part->x=(int16_t)((i%20-10)*64);part->y=(int16_t)((s%5)*64);part->z=(int16_t)((i%15-7)*64);
                        changed(&world,i,s);
                    }
                }
                for(int s=0;s<r->count;s+=13){
                    YardFurnishing f;assert(yard_furniture_at(&world,i,s,&f));
                    compare((Vec){f.p.x-4,f.p.y+.002f,f.p.z},(Vec){1,0,0},86);
                    compare((Vec){f.p.x,f.p.y+4,f.p.z+.001f},(Vec){0,-1,0},86);
                    compare((Vec){f.p.x,f.p.y,f.p.z-4},(Vec){0,0,2},86);
                    compare((Vec){f.p.x,f.p.y,f.p.z-4},(Vec){0,0,1},129);
                }
            }
        }
    }
}
static void rejection_edges(void){
    unsigned checked=0,intersections=0;
    for(unsigned layout=0;layout<sizeof furnitureLayouts/sizeof *furnitureLayouts;layout++){
        const YFurnitureLayout *l=furnitureLayouts+layout;
        for(int side=-1;side<=1;side++)for(int front=-1;front<=1;front+=2){
            Facade g={.first=0,.end=l->width*4,.width=l->width,.depth=l->depth,.plan=l->plan,.side=side,.front=front};
            const YFurnitureRecipe *recipe=furnitureRecipes+l->recipe[0];
            for(int trial=0;trial<120;trial++){
                const YFurniturePart *part=furnitureParts+furnitureIndices[recipe->first+trial%recipe->count];
                Piece b={.p={(random_unit()-.5f)*65530,(random_unit()-.5f)*65530,(random_unit()-.5f)*65530}};
                /* Exercise cancellation at the exact guarded extremes as
                   well as the random spread. Rays that start beyond the
                   guard use the original path; inward starts still test
                   the conservative box near the binary32 spacing change. */
                if(trial%5==0){
                    float edge=nextafterf(32768.f,0);
                    b.p=(Vec){trial&1?edge:-edge,trial&2?edge:-edge,trial&4?edge:-edge};
                }
                Vec offset=axis(&g,(Vec){authored_q9(part->p[0]),authored_q9(part->p[1]),authored_q9(part->p[2])});
                Vec p={b.p.x+offset.x,b.p.y+offset.y,b.p.z+offset.z};
                Vec r={authored_q9(part->r[0]),authored_q9(part->r[1]),authored_q9(part->r[2])};
                if(side){float swap=r.x;r.x=r.z;r.z=swap;}
                Vec aim={(random_unit()-.5f)*2,(random_unit()-.5f)*2,(random_unit()-.5f)*2};
                float reach=random_unit()*128,t=reach*.75f;
                if(trial%9==0)aim=(Vec){0,0,1};
                if(trial%9==1)aim=(Vec){.000009f,-.000009f,1};
                if(trial%9==2)aim=(Vec){0,0,0};
                Vec eye={p.x-aim.x*t,p.y-aim.y*t,p.z-aim.z*t};
                if(trial%3==0)eye.x+=r.x;
                if(trial%4==0)eye.y-=r.y;
                float lo=0,hi=reach;
                int hit=ray_axis(p.x-eye.x,r.x,aim.x,&lo,&hi)&&ray_axis(p.y-eye.y,r.y,aim.y,&lo,&hi)&&ray_axis(p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<reach;
                FurnitureRecipeRay query=recipe_ray_begin(eye,aim,reach),ray=recipe_ray(&g,&b,&query);
                if(hit){assert(recipe_ray_near(&ray,part));intersections++;}
                checked++;
            }
        }
    }
    assert(intersections>1000);printf("YARD_RECIPE_RAY_EDGES %u comparisons, %u exact intersections retained\n",checked,intersections);
    Facade g={.front=1};Piece b={0};Vec eye={0},aim={0,0,1};
    assert(!recipe_ray_begin(eye,aim,129).valid);
    assert(!recipe_ray_begin((Vec){INFINITY,0,0},aim,86).valid);
    assert(!recipe_ray_begin(eye,(Vec){NAN,0,1},86).valid);
    FurnitureRecipeRay query=recipe_ray_begin(eye,aim,86);
    b.roll=.1f;assert(!recipe_ray(&g,&b,&query).valid);
    b.roll=0;g.side=2;assert(!recipe_ray(&g,&b,&query).valid);
}
int main(void){
    rejection_edges();actual_jobs();moved_and_turned();
    printf("YARD_RECIPE_RAY_PARITY %u queries, %u hits, decodes %u -> %u, rejected %u\n",queries,hits,reference_decodes,candidate_decodes,rejected);fflush(stdout);
    assert(hits>1000);
#ifdef GH_HANDHELD_DS
    /* The measured ARM9 regression is excluded from the shipped DS path. */
    assert(!rejected&&reference_decodes==candidate_decodes);
#else
    assert(rejected>reference_decodes/2);
#endif
    return 0;
}
