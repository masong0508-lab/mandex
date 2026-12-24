#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../clock.h"

typedef struct { uint32_t now,previous;unsigned phase; } Clock;
static unsigned checked_polls;
static uint32_t seed=UINT32_C(0x584bb713);
static uint32_t random32(void){seed=seed*UINT32_C(1664525)+UINT32_C(1013904223);return seed;}

/* Independent arithmetic oracle for the existing four-step/eight-debt
   policy. The production clock still decides each tested step count. */
static unsigned reference_steps(unsigned *phase,uint32_t elapsed){
    uint64_t due=(uint64_t)*phase+(uint64_t)elapsed*60u;
    const uint64_t limit=(uint64_t)GH_DS_MAX_DEBT*GH_DS_TIMER_HZ;
    if(due>limit)due=limit;
    unsigned ticks=(unsigned)(due/GH_DS_TIMER_HZ);
    if(ticks>GH_DS_MAX_STEPS)ticks=GH_DS_MAX_STEPS;
    *phase=(unsigned)(due-(uint64_t)ticks*GH_DS_TIMER_HZ);
    return ticks;
}

/* Same timing order as the DS loop: sample, update work, optional storage,
   then the remaining presentation/wait work. A callback that reports no
   device I/O keeps its CPU cost in elapsed time. */
static unsigned frame(Clock *c,uint32_t work,uint32_t before_io,
                      uint32_t callback,int did_io){
    assert(before_io<=work);
    uint32_t elapsed=c->now-c->previous;
    unsigned expected_phase=c->phase;
    unsigned expected=reference_steps(&expected_phase,elapsed);
    unsigned ticks=gh_ds_clock_steps32(&c->phase,elapsed);
    assert(ticks==expected&&c->phase==expected_phase);
    assert(ticks<=GH_DS_MAX_STEPS&&c->phase<=4u*GH_DS_TIMER_HZ);
    c->previous=c->now;
    c->now+=before_io;
    uint32_t started=c->now;
    c->now+=callback;
    if(did_io)gh_ds_clock_exclude_io(&c->previous,started,c->now);
    c->now+=work-before_io;
    return ticks;
}

static unsigned same_frame(Clock *plain,Clock *storage,uint32_t work,
                           uint32_t before_io,uint32_t callback,int did_io){
    /* The control omits only the callback marked as I/O. It retains all
       update/render work and any ordinary no-I/O polling CPU cost. */
    unsigned want=frame(plain,work+(did_io?0:callback),before_io,0,0);
    unsigned got=frame(storage,work,before_io,callback,did_io);
    assert(got==want&&storage->phase==plain->phase);
    assert(storage->now-storage->previous==plain->now-plain->previous);
    checked_polls++;
    return got;
}

static void rates_and_pages(void){
    for(unsigned hz=20;hz<=144;++hz){
        Clock plain={UINT32_MAX-4096u,UINT32_MAX-4096u,GH_DS_TIMER_HZ},storage=plain;
        unsigned ticks=0;
        for(unsigned i=0;i<=hz*10;++i){
            uint32_t work=(uint32_t)(((uint64_t)(i+1)*GH_DS_TIMER_HZ/hz)-
                                     ((uint64_t)i*GH_DS_TIMER_HZ/hz));
            /* One complete profile is 112 pages. None may discard the
               update preceding it or the fractional tick already earned. */
            uint32_t io=i<112?1u+(random32()&UINT32_C(0x3ffff)):0;
            ticks+=same_frame(&plain,&storage,work,work*3u/5u,io,i<112);
        }
        assert(ticks==601); /* opening tick plus ten active seconds */
    }
}

static void mixed_gaps_and_wraps(void){
    const uint32_t io[]={0,1,65535,65536,GH_DS_TIMER_HZ/2,
                         GH_DS_TIMER_HZ*5,UINT32_C(0x7fffffff),UINT32_MAX};
    const unsigned phases[]={0,1,GH_DS_TIMER_HZ-1,GH_DS_TIMER_HZ+17,
                              4u*GH_DS_TIMER_HZ};
    for(unsigned p=0;p<sizeof phases/sizeof phases[0];++p){
        Clock plain={UINT32_MAX-73u,UINT32_MAX-73u,phases[p]},storage=plain;
        for(unsigned i=0;i<20000;++i){
            uint32_t work=random32()%(GH_DS_TIMER_HZ/5u);
            if(i%29u==0)work=4u*GH_DS_TIMER_HZ; /* existing debt clamp */
            if(i%31u==0)work=0;
            uint32_t before=work?random32()%(work+1u):0;
            int did_io=i%5u!=0;
            uint32_t callback=did_io?io[random32()%8u]:random32()%500u;
            same_frame(&plain,&storage,work,before,callback,did_io);
        }
    }
}

static void boundaries(void){
    /* The callback crosses 32-bit wrap while earlier physics remains due. */
    uint32_t previous=UINT32_MAX-100u,started=UINT32_MAX-20u,finished=41u;
    gh_ds_clock_exclude_io(&previous,started,finished);
    assert(finished-previous==80u);
    assert((uint32_t)(finished+120u)-previous==200u);
    const uint32_t gap[]={0,1,GH_DS_TIMER_HZ/60u,GH_DS_TIMER_HZ/2u,UINT32_MAX};
    for(unsigned i=0;i<sizeof gap/sizeof gap[0];++i){
        unsigned a=GH_DS_TIMER_HZ-1,b=a;
        assert(gh_ds_clock_steps32(&a,gap[i])==reference_steps(&b,gap[i]));
        assert(a==b);
    }
}

int main(void){
    boundaries();rates_and_pages();mixed_gaps_and_wraps();
    printf("DS_STORAGE_CLOCK_PASS %u matching poll sequences, 112-page saves at 20..144 Hz, "
           "fractional phase, before/after work, no-I/O CPU, 32-bit wrap and unchanged 4/8 bounds\n",checked_polls);
    return 0;
}
