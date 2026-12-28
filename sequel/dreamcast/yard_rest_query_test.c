/* Catch repeated eligible-head recipe work without changing stable contact
   order. Compiler function-entry hooks count the real private part lookup;
   no production instrumentation or mock recipe is used. */
#include "yard.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
void __cyg_profile_func_enter(void *,void *) __attribute__((no_instrument_function));
void __cyg_profile_func_exit(void *,void *) __attribute__((no_instrument_function));
#include "yard_furniture.c"
static unsigned measuring,part_calls;
void __cyg_profile_func_enter(void *function,void *caller){
    (void)caller;if(measuring&&function==(void *)part)part_calls++;
}
void __cyg_profile_func_exit(void *function,void *caller){(void)function;(void)caller;}

static Yard world;
static unsigned identities[512],identity_count;
static unsigned comparisons;

static void begin(void){
    memset(&world,0,sizeof world);yard_enter_story(&world,Y_ARCADE,(YardPad){.connected=1});
    yp_configure(&world,0,0);yp_configure(&world,1,0);identity_count=0;
    for(int bay=0;bay<world.bridge&&identity_count<512;bay++){
        const YFurnitureRecipe *r=recipe(&world,bay);if(!r)continue;
        for(int slot=0;slot<r->count&&identity_count<512;slot++)
            identities[identity_count++]=(unsigned)(bay*Y_FURNITURE_SLOTS+slot);
    }
    assert(identity_count==512);
}
static void put_rest(unsigned index,Vec position){
    unsigned id=identities[index];int bay=(int)(id/Y_FURNITURE_SLOTS),slot=(int)(id%Y_FURNITURE_SLOTS);
    YardFurnitureState *s=&world.furnishings[bay][slot];
    if(s->state==Y_REST)rest_remove(&world,bay,slot);
    assert(s->state==Y_FIXED||s->state==Y_REST||s->state==Y_SPENT);
    changed(&world,bay,slot);
    store_pose(s,position,0,0);s->support=0;s->state=Y_REST;rest_add(&world,bay,slot);
}
static void remove_rest(unsigned index){
    unsigned id=identities[index];int bay=(int)(id/Y_FURNITURE_SLOTS),slot=(int)(id%Y_FURNITURE_SLOTS);
    YardFurnitureState *s=&world.furnishings[bay][slot];assert(s->state==Y_REST);
    rest_remove(&world,bay,slot);s->state=Y_SPENT;s->support=0;
}
static Vec grid(unsigned i){return (Vec){((int)(i%8)-4)*4.f+.25f,1,((int)((i/8)%8)-4)*4.f+.25f};}
static void populate(unsigned n){for(unsigned i=0;i<n;i++)put_rest(i,grid(i));}

/* A full changed-rank scan is independent of the production bucket merge
   and its query-local cache. It follows the existing immutable recipe and
   Q6 sphere eligibility, so comparisons isolate ordering/invalidation. */
typedef struct {unsigned after,limit;int64_t low[3],high[3];const YFurniturePart *part;} Reference;
static Reference reference(const RestQuery *q){
    return (Reference){.limit=q->limit,.low={q->minX,q->minY,q->minZ},.high={q->maxX,q->maxY,q->maxZ}};
}
static int reference_next(Reference *q){
    for(unsigned rank=q->after;rank<q->limit;rank++){
        unsigned id=world.furnitureChanged[rank];
        const YardFurnitureState *s=&world.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
        if(s->state!=Y_REST)continue;
        const YFurniturePart *p=part(&world,(int)(id/Y_FURNITURE_SLOTS),(int)(id%Y_FURNITURE_SLOTS));if(!p)continue;
        int64_t v[]={s->x,s->y,s->z};int trim=(int)(Y_FURNITURE_RADIUS*64)-p->radius,inside=1;
        for(int a=0;a<3;a++)if(v[a]<q->low[a]||v[a]>q->high[a]||
            v[a]<q->low[a]+trim||v[a]>q->high[a]-trim)inside=0;
        if(inside){q->after=rank+1;q->part=p;return (int)id;}
    }
    return -1;
}
static int compare_next(RestQuery *q,Reference *r){
    int expected=reference_next(r),actual=rest_next(&world,q);assert(actual==expected);
    if(actual>=0){assert(q->after==r->after&&q->part==r->part);}
    comparisons++;return actual;
}
static void compare_all(Vec p,Vec r){
    RestQuery actual;rest_query(&world,&actual,p,r);Reference expected=reference(&actual);
    while(compare_next(&actual,&expected)>=0){}
    assert(compare_next(&actual,&expected)==-1);
}
static void static_queries(void){
    begin();populate(256);
    const Vec centers[]={{0,1,0},{-16,1,-16},{12,1,12},{-6.5f,1,7.5f},{80,0,-60},{0,-3,0}};
    const Vec radii[]={{20,20,20},{0,0,0},{.37f,.22f,1.1f},{4,2,4},{72,10,72}};
    for(unsigned p=0;p<sizeof centers/sizeof *centers;p++)for(unsigned r=0;r<sizeof radii/sizeof *radii;r++)compare_all(centers[p],radii[r]);
    for(unsigned i=3;i<256;i+=7)remove_rest(i);
    for(unsigned p=0;p<sizeof centers/sizeof *centers;p++)compare_all(centers[p],(Vec){20,20,20});
}
static void mutations(void){
    begin();populate(256);RestQuery actual;rest_query(&world,&actual,(Vec){0,1,0},(Vec){20,20,20});
    Reference expected=reference(&actual);assert(compare_next(&actual,&expected)==(int)identities[0]);
    remove_rest(50);assert(compare_next(&actual,&expected)==(int)identities[1]);
    /* An unconsumed bucket head moves out of the query; all previously
       validated heads must be reconsidered after the revision changes. */
    put_rest(77,(Vec){200,1,200});assert(compare_next(&actual,&expected)==(int)identities[2]);
    put_rest(100,(Vec){-120,1,-120});put_rest(100,(Vec){0,1,0});
    /* Reinsert a consumed identity and append a new identity. Neither may
       be returned: the query retains its after cursor and initial limit. */
    put_rest(0,(Vec){8,1,8});put_rest(300,(Vec){0,1,0});
    yard_furniture_reindex(&world);
    unsigned returned=3;while(compare_next(&actual,&expected)>=0)returned++;
    assert(returned==254);assert(compare_next(&actual,&expected)==-1);
    compare_all((Vec){0,1,0},(Vec){20,20,20});

    /* Public hold/release changes use the same reverse links and revision.
       A cached head cannot survive a wake, nor may a re-settled part vanish. */
    rest_query(&world,&actual,(Vec){0,1,0},(Vec){20,20,20});expected=reference(&actual);
    assert(compare_next(&actual,&expected)>=0);
    unsigned id=identities[8];int bay=(int)(id/Y_FURNITURE_SLOTS),slot=(int)(id%Y_FURNITURE_SLOTS);
    yard_furniture_hold(&world,bay,slot);assert(world.furnishings[bay][slot].state==Y_HELD);
    while(compare_next(&actual,&expected)>=0){}
    yard_furniture_throw(&world,bay,slot,(Vec){0});settle(&world,world.furnishings[bay][slot].support-1);
    compare_all((Vec){0,1,0},(Vec){20,20,20});

    world.furnitureRestRevision=UINT_MAX;
    rest_query(&world,&actual,(Vec){0,1,0},(Vec){20,20,20});expected=reference(&actual);
    assert(compare_next(&actual,&expected)>=0);put_rest(20,(Vec){4,1,4});
    assert(world.furnitureRestRevision<UINT_MAX);
    while(compare_next(&actual,&expected)>=0){}
}
static void empty_bucket_revision(void){
    /* A compact query must remember empty buckets too. Move an existing
       rank into that cell after the first result and expect it exactly once. */
    begin();put_rest(0,(Vec){.5f,1,.5f});put_rest(1,(Vec){54,1,54});
    RestQuery q;rest_query(&world,&q,(Vec){0,1,0},(Vec){1,1,1});
    Reference expected=reference(&q);
    assert(compare_next(&q,&expected)==(int)identities[0]);
    assert(!world.furnitureRestHead[yf_hash(-1,0)]);
    put_rest(1,(Vec){-.5f,1,.5f});
    assert(compare_next(&q,&expected)==(int)identities[1]);
    assert(compare_next(&q,&expected)==-1);
}
static void work_bound(void){
    begin();populate(192);RestQuery q;rest_query(&world,&q,(Vec){0,1,0},(Vec){20,20,20});
    part_calls=0;measuring=1;unsigned returned=0;
    while(rest_next(&world,&q)>=0)returned++;
    measuring=0;
    printf("YARD_REST_QUERY_WORK observed=%u returned=%u\n",part_calls,returned);fflush(stdout);
    assert(returned==192&&part_calls>0&&part_calls<=192);
}
int main(void){
    static_queries();mutations();empty_bucket_revision();
    printf("YARD_REST_QUERY_PARITY_PASS %u ordered results and termination checks; wake,move,append,reindex,revision wrap\n",comparisons);fflush(stdout);
    work_bound();puts("YARD_REST_QUERY_WORK_PASS one recipe lookup per eligible head across the complete query");return 0;
}
