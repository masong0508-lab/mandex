/* Frozen 746f3f9 decoder and complete ordered trace: the oracle uses the
   previous decode + separate bounds path. Only unchanged recipe/transform,
   broad-phase and bounds helpers are shared with the candidate. */
#include "yard.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
void __cyg_profile_func_enter(void *,void *) __attribute__((no_instrument_function));
void __cyg_profile_func_exit(void *,void *) __attribute__((no_instrument_function));
#include "yard_furniture.c"
static unsigned measuring,bounds_calls;
void __cyg_profile_func_enter(void *fn,void *caller){
    (void)caller;if(measuring&&fn==(void *)yard_furniture_bounds)bounds_calls++;
}
void __cyg_profile_func_exit(void *fn,void *caller){(void)fn;(void)caller;}

static inline void reference_decode(const Yard *y,int bay,int slot,const YFurniturePart *p,YardFurnishing *f,int visual){
    const Piece *b=y->body+bay;const Facade *g=y->building+b->group;
    const YardFurnitureState *s=&y->furnishings[bay][slot];
    int attached=s->state==Y_FIXED||(s->state==Y_FALL&&!(y->furniturePendingStored[bay]&(UINT64_C(1)<<slot)));
    Vec d={0};if(visual||attached)d=axis(g,(Vec){authored_q9(p->p[0]),authored_q9(p->p[1]),authored_q9(p->p[2])});
    Vec r={authored_q9(p->r[0]),authored_q9(p->r[1]),authored_q9(p->r[2])};if(g->side){float a=r.x;r.x=r.z;r.z=a;}
    *f=(YardFurnishing){.r=r,.material=p->material,.owner=bay,.slot=slot,.state=s->state};
    if(visual){
        Vec anchor=authored_anchor(g,bay);
        anchor.x+=d.x;anchor.y+=d.y;anchor.z+=d.z;
        f->anchor=anchor;f->color=p->color;f->fixture=p->fixture;
    }
    if(attached){
        d=rotated(d,b->roll,b->tilt);f->p=(Vec){b->p.x+d.x,b->p.y+d.y,b->p.z+d.z};f->roll=b->roll;f->tilt=b->tilt;
        /* Unselected components travel with their falling section. Once
           its coarse body rests, keep them above that same supporting
           plane until their independent motion is admitted. */
        if(s->state==Y_FALL&&b->state==Y_REST){
            float floor=0;
            if(b->support>0&&b->support<=y->count&&y->body[b->support-1].state==Y_FIXED)floor=y->body[b->support-1].p.y+1.5f;
            float bottom=floor+yard_furniture_bounds(f).y;if(f->p.y<bottom)f->p.y=bottom;
        }
    }
    else if((s->state==Y_LOOSE||s->state==Y_HELD) && s->support && s->support<=Y_FURNITURE_ACTIVE){
        const YardFurnitureMotion *m=y->furnitureMotion+s->support-1;
        f->p=m->p;f->roll=m->roll;f->tilt=m->tilt;
    }else{
        f->p=(Vec){s->x/64.f,s->y/64.f,s->z/64.f};f->roll=s->roll*(3.14159265f/128);f->tilt=s->tilt*(3.14159265f/128);
    }
}
static void reference_collider_at(const Yard *y,int bay,int slot,const YFurniturePart *p,YardFurnishing *f){
    reference_decode(y,bay,slot,p,f,0);
}
static int reference_collider(const Yard *y,int bay,int slot,YardFurnishing *f){
    const YFurniturePart *p=part(y,bay,slot);if(!p)return 0;
    reference_decode(y,bay,slot,p,f,0);return 1;
}
float reference_trace(const Yard *y,Vec eye,Vec aim,float best,int *bay,int *slot){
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
            YardFurnishing f;reference_collider_at(y,i,a,furnitureParts+furnitureIndices[r->first+a],&f);Vec extent=yard_furniture_bounds(&f);lo=0;hi=best;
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
        YardFurnishing f;if(!reference_collider(y,i,a,&f))continue;Vec r=yard_furniture_bounds(&f);float lo=0,hi=best;
        if(ray_axis(f.p.x-eye.x,r.x,aim.x,&lo,&hi)&&ray_axis(f.p.y-eye.y,r.y,aim.y,&lo,&hi)&&ray_axis(f.p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
    }return best;
}

static Yard world,snapshot;
static unsigned decoded,queries,hits,clamps,ties,edits;
static int candidate_collider(int bay,int slot,YardFurnishing *f,Vec *extent){
#ifdef GH_EXTENT_BASELINE
    /* Build this test on the previous source to observe the duplicate-work
       assertion fail, without requiring the new private entry point. */
    int found=furniture_collider_at(&world,bay,slot,f);
    if(found)*extent=yard_furniture_bounds(f);
    return found;
#else
    return furniture_collider_extent_at(&world,bay,slot,f,extent);
#endif
}
static void decoded_equal(int bay,int slot){
    YardFurnishing expected,actual,legacy,visual,old_visual;
    memset(&expected,0,sizeof expected);memset(&actual,0,sizeof actual);
    Vec before={-81,-82,-83},after=before;
    int a=reference_collider(&world,bay,slot,&expected),b=candidate_collider(bay,slot,&actual,&after);
    assert(a==b);
    if(a){
        before=yard_furniture_bounds(&expected);
        assert(!memcmp(&actual,&expected,sizeof actual));
        assert(!memcmp(&after,&before,sizeof after));
        assert(furniture_collider_at(&world,bay,slot,&legacy));
        assert(!memcmp(&legacy,&expected,sizeof legacy));
        const YFurniturePart *p=part(&world,bay,slot);
        reference_decode(&world,bay,slot,p,&old_visual,1);
        assert(yard_furniture_at(&world,bay,slot,&visual));
        assert(!memcmp(&visual,&old_visual,sizeof visual));
        const YardFurnitureState *s=&world.furnishings[bay][slot];
        const Piece *body=world.body+bay;
        if(s->state==Y_FALL&&body->state==Y_REST&&!(world.furniturePendingStored[bay]&(UINT64_C(1)<<slot))){
            float floor=0;
            if(body->support>0&&body->support<=world.count&&world.body[body->support-1].state==Y_FIXED)
                floor=world.body[body->support-1].p.y+1.5f;
            assert(actual.p.y>=floor+after.y);clamps++;
        }
    }else assert(!memcmp(&after,&before,sizeof after));
    decoded++;
}
static int trace_equal(Vec eye,Vec aim,float best){
    int old_bay=-137,old_slot=-138,bay=old_bay,slot=old_slot;
    float expected=reference_trace(&world,eye,aim,best,&old_bay,&old_slot);
    float actual=yard_furniture_trace(&world,eye,aim,best,&bay,&slot);
    if(memcmp(&expected,&actual,sizeof actual)||bay!=old_bay||slot!=old_slot){
        fprintf(stderr,"extent trace mismatch #%u: distance %.9g/%.9g owner %d/%d part %d/%d\n",
            queries,actual,expected,bay,old_bay,slot,old_slot);assert(0);
    }
    queries++;hits+=bay>=0;return bay>=0?bay*Y_FURNITURE_SLOTS+slot:-1;
}
static void fixture(unsigned layout,int side,int mode){
    memset(&world,0,sizeof world);
    const YFurnitureLayout *l=furnitureLayouts+layout;
    world.buildingCount=1;world.count=world.homeCount=world.bridge=3*l->width+1;
    Facade *g=world.building;
    *g=(Facade){.first=0,.end=3*l->width,.width=l->width,.standing=3,.side=side,
        .front=layout&1?-1:1,.plan=l->plan,.depth=l->depth,.x=13.25f,.z=-21.375f};
    int support=g->end;
    world.body[support]=(Piece){.group=-1,.state=mode%3==0?Y_SPENT:Y_FIXED,.p={0,1.75f,0}};
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++)world.furnitureMotion[i].owner=UINT16_MAX;
    world.held=world.hook=world.target=world.heldPart=world.hookPart=world.targetPart=-1;
    for(int bay=0;bay<g->end;bay++){
        int row=bay/g->width,col=bay%g->width;
        float across=3*(col-(g->width-1)*.5f);
        int parent=mode==1?Y_FALL:mode==2||mode==3?Y_REST:mode==6||mode==10?Y_LOOSE:Y_FIXED;
        if(mode==9){static const int states[]={Y_FIXED,Y_FALL,Y_LOOSE,Y_REST};parent=states[bay%4];}
        Piece *body=world.body+bay;
        *body=(Piece){.group=0,.kind=Y_ROOM,.state=parent,.material=YM_CONCRETE,
            .p={g->x+(side?0:across),parent==Y_REST?.125f+bay*.03125f:row*3+1.5f,g->z+(side?across:0)},
            .r=side?(Vec){g->depth*.5f,1.5f,1.5f}:(Vec){1.5f,1.5f,g->depth*.5f},
            .v={.25f,-3,.75f},.roll=mode?.13f*(bay%3-1):0,.tilt=mode?-.17f*(bay%5-2):0,
            .support=(uint16_t)(bay%3==0?0:bay%3==1?support+1:world.count+1)};
        const YFurnitureRecipe *r=recipe(&world,bay);assert(r);
        for(int slot=0;slot<r->count;slot++){
            unsigned rank=world.furnitureChangedCount;
            int state=mode==0?Y_FIXED:mode==4?Y_LOOSE:mode==5?Y_HELD:mode==6?Y_REST:mode==7?Y_SPENT:Y_FALL;
            if(mode==9){static const int states[]={Y_FIXED,Y_FALL,Y_LOOSE,Y_HELD,Y_REST,Y_SPENT};state=states[rank%6];}
            if((state==Y_LOOSE&&world.furnitureActive==Y_FURNITURE_ACTIVE)||(state==Y_HELD&&world.held>=0))state=Y_REST;
            YardFurnitureState *s=&world.furnishings[bay][slot];
            *s=(YardFurnitureState){.state=(uint8_t)state,.x=(int16_t)(bay*37-193),.y=(int16_t)(slot*11+17),
                .z=(int16_t)(slot*23-171),.roll=(int8_t)(slot*7-63),.tilt=(int8_t)(bay*11-39),.damage=(uint8_t)(rank%240)};
            if(state==Y_FALL&&(mode==3||(mode==9&&slot%2)))world.furniturePendingStored[bay]|=UINT64_C(1)<<slot;
            if(state==Y_LOOSE||state==Y_HELD){
                unsigned motion=world.furnitureActive++;
                world.furnitureMotion[motion]=(YardFurnitureMotion){.owner=(uint16_t)bay,.slot=(uint8_t)slot,
                    .p={bay*.35f-3,slot*.17f+.25f,slot*.23f-3},.roll=.03125f*slot,.tilt=-.027f*bay};
                s->support=(uint16_t)(motion+1);
                if(state==Y_HELD){world.held=bay;world.heldPart=slot;}
            }
            world.furnitureChanged[rank]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
            world.furnitureRank[bay*Y_FURNITURE_SLOTS+slot]=(uint16_t)(rank+1);world.furnitureChangedCount++;
        }
    }
}
static void scene_queries(void){
    const Facade *g=world.building;
    YardFurnishing target;assert(reference_collider(&world,0,0,&target));
    Vec r=yard_furniture_bounds(&target),p=target.p;
    trace_equal((Vec){g->x,1.86f,g->z-14},(Vec){0,0,1},86);
    trace_equal((Vec){p.x,p.y,p.z-4},(Vec){0,0,1},86);
    trace_equal(p,(Vec){1,0,0},86);
    trace_equal((Vec){p.x+r.x,p.y,p.z-4},(Vec){0,0,1},86);
    trace_equal((Vec){nextafterf(p.x+r.x,INFINITY),p.y,p.z-4},(Vec){0,0,1},86);
    trace_equal((Vec){p.x-4,p.y,p.z-4},(Vec){.6f,0,.8f},86);
    trace_equal((Vec){g->x-4,3,g->z-14},(Vec){.2f,.3f,1.1f},500);
    trace_equal((Vec){g->x,3,g->z-14},(Vec){0,0,1},0);
}
static void states_and_recipes(void){
    for(unsigned l=0;l<sizeof furnitureLayouts/sizeof *furnitureLayouts;l++)for(int side=-1;side<=1;side++)for(int mode=0;mode<11;mode++){
        fixture(l,side,mode);memcpy(&snapshot,&world,sizeof world);
        for(unsigned rank=0;rank<world.furnitureChangedCount;rank++){
            unsigned id=world.furnitureChanged[rank];decoded_equal(id/Y_FURNITURE_SLOTS,id%Y_FURNITURE_SLOTS);
        }
        decoded_equal(0,-1);decoded_equal(0,Y_FURNITURE_SLOTS);decoded_equal(-1,0);decoded_equal(world.count,0);
        scene_queries();assert(!memcmp(&snapshot,&world,sizeof world));
    }
}
static void edited_inputs(void){
    fixture(0,0,2);
    for(int change=0;change<14;change++){
        Facade *g=world.building;Piece *b=world.body;
        if(change==1)g->front=-g->front;
        if(change==2)g->side=1;
        if(change==3)g->side=-1;
        if(change==4){g->x+=.0625f;g->z-=.125f;}
        if(change==5){b->p.x=nextafterf(b->p.x,INFINITY);b->p.y-=.3f;b->p.z+=.125f;}
        if(change==6){b->roll=nextafterf(b->roll,INFINITY);b->tilt=-.41f;}
        if(change==7)b->support=world.count;
        if(change==8)world.body[world.count-1].state=Y_SPENT;
        if(change==9)world.furniturePendingStored[0]=UINT64_MAX;
        if(change==10){g->width=0;decoded_equal(0,0);edits++;continue;}
        if(change==11){g->width=3;g->plan=255;decoded_equal(0,0);edits++;continue;}
        if(change>=12){
            const YFurnitureLayout *l=furnitureLayouts+(change==12?7:0);
            g->plan=l->plan;g->width=l->width;g->depth=l->depth;g->end=g->width*2;
        }
        const YFurnitureRecipe *r=recipe(&world,0);assert(r);
        for(int slot=0;slot<r->count;slot++)decoded_equal(0,slot);
        scene_queries();edits++;
    }
}
static void ordered_ties(void){
    fixture(0,0,7);
    int first=-1,second=-1;
    for(unsigned a=0;a<world.furnitureChangedCount&&first<0;a++)for(unsigned b=a+1;b<world.furnitureChangedCount;b++){
        unsigned x=world.furnitureChanged[a],z=world.furnitureChanged[b];
        const YFurniturePart *p=part(&world,x/Y_FURNITURE_SLOTS,x%Y_FURNITURE_SLOTS);
        const YFurniturePart *q=part(&world,z/Y_FURNITURE_SLOTS,z%Y_FURNITURE_SLOTS);
        if(!memcmp(p->r,q->r,sizeof p->r)){first=(int)x;second=(int)z;break;}
    }
    assert(first>=0&&second>=0);
    for(int pass=0;pass<2;pass++){
        int a=pass?first:second,b=pass?second:first;
        world.furnitureChangedCount=2;world.furnitureChanged[0]=(uint16_t)a;world.furnitureChanged[1]=(uint16_t)b;
        world.furnishings[a/Y_FURNITURE_SLOTS][a%Y_FURNITURE_SLOTS]=(YardFurnitureState){.state=Y_REST,.y=64};
        world.furnishings[b/Y_FURNITURE_SLOTS][b%Y_FURNITURE_SLOTS]=(YardFurnitureState){.state=Y_REST,.y=64};
        assert(trace_equal((Vec){0,1,-4},(Vec){0,0,1},86)==a);ties++;
    }
}
static void reuse_work(void){
    fixture(0,0,2);
    /* A long ray deliberately retains the unchanged full-scan fallback.
       Every pending attached piece has a resting parent, so the frozen
       decoder + caller computes the same bounds exactly twice per piece. */
    for(int bay=0;bay<world.building[0].end;bay++)world.body[bay].state=Y_REST;
    int a=-1,b=-1;bounds_calls=0;measuring=1;
    float expected=reference_trace(&world,(Vec){13,1,-40},(Vec){0,0,1},500,&a,&b);
    measuring=0;unsigned old=bounds_calls;
    int c=-1,d=-1;bounds_calls=0;measuring=1;
    float actual=yard_furniture_trace(&world,(Vec){13,1,-40},(Vec){0,0,1},500,&c,&d);
    measuring=0;unsigned current=bounds_calls;
    assert(!memcmp(&actual,&expected,sizeof actual)&&a==c&&b==d);
    printf("YARD_EXTENT_REUSE parts=%u before=%u after=%u reused=%u\n",world.furnitureChangedCount,old,current,old-current);fflush(stdout);
    assert(old==2*world.furnitureChangedCount);
    assert(current==world.furnitureChangedCount);
}
int main(void){
    states_and_recipes();edited_inputs();ordered_ties();
    assert(clamps>100&&hits>100&&ties==2&&edits==14);
    printf("YARD_EXTENT_PARITY_PASS decodes=%u traces=%u hits=%u clamps=%u ties=%u edits=%u; exact legacy/visual geometry, extents, rays and selected identities\n",
        decoded,queries,hits,clamps,ties,edits);fflush(stdout);
    reuse_work();return 0;
}
