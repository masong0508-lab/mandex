#ifndef GH_PROFILE_RUN_H
#define GH_PROFILE_RUN_H
/* Included once by market.c. The compact key contains every persistent
   scalar and each monotonic bitset's count. Production bitset mutations
   only set new bits and increment those counts, so unchanged keys skip
   the 3,125-byte bitset copy/hash in the ordinary native frame loop. */
#include "profile.h"
static unsigned profile_get16(const uint8_t *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static uint32_t profile_get32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void profile_put16(uint8_t *p,unsigned n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static void profile_put32(uint8_t *p,uint32_t n){for(int i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));}
static uint32_t profile_checksum(const uint8_t *p,int n){
    uint32_t sum=2166136261u;
    for(int i=0;i<n;i++)sum=(sum^p[i])*16777619u;
    return sum;
}
static unsigned profile_count(uint8_t bits){
    unsigned n=0;for(;bits;bits&=(uint8_t)(bits-1))n++;return n;
}
void gh_profile_keep_on_restart(void){profile_restart=1;}
void gh_profile_key(uint8_t out[GH_PROFILE_META_BYTES]){
    /* Match the renderer's freestanding bulk-memory convention: browser
       builds have no libc headers or WASI imports. */
    __builtin_memset(out,0,GH_PROFILE_META_BYTES);
    out[0]='G';out[1]='H';out[2]='P';out[3]='1';
    profile_put16(out+6,GH_PROFILE_BYTES);
    out[8]=(uint8_t)((!!state.won)|((!!state.bath_complete)<<1)|((!!state.bench_seen)<<2)|((!!state.wharf_done)<<3));
    out[9]=(uint8_t)state.shutter_hits;out[10]=(uint8_t)state.brick_hits;
    out[11]=(uint8_t)state.visits;out[12]=(uint8_t)state.wharf_gate_a;
    out[13]=(uint8_t)state.wharf_gate_b;out[14]=(uint8_t)state.wharf_tags;
    out[15]=(uint8_t)state.wharf_bell;out[16]=(uint8_t)state.story_done;
    out[17]=(uint8_t)state.story_stage;out[18]=(uint8_t)state.story_routes_done;
    out[19]=(uint8_t)state.silas_visits;out[20]=(uint8_t)state.duel.best[0];out[21]=(uint8_t)state.duel.best[1];
    out[22]=state.crises_done;out[23]=state.crises_clean;
    out[24]=state.watch_done;out[25]=state.watch_extra_done;
    profile_put16(out+26,state.watch_gold);profile_put16(out+28,state.chapters_watched);
    profile_put16(out+30,(unsigned)state.wreck.cleared);
    profile_put32(out+32,state.briefings_seen);profile_put32(out+36,(uint32_t)state.best_heat);
    out[40]=(uint8_t)state.town.cart;
    for(int i=0;i<GH_WATCH_COUNT;i++)profile_put16(out+42+i*2,state.watch_best[i]);
    __builtin_memcpy(out+74,state.town.progress,GH_TOWN_ROUTES);
    for(int i=0;i<6;i++)out[124+i]=(uint8_t)gh_people_value(&state.crowd,i);
    const int counts[]={state.jobs_completed,state.jobs_mastered,state.jobs_wrecked,state.jobs_sky,state.jobs_paced};
    for(int i=0;i<5;i++)profile_put16(out+130+i*2,(unsigned)counts[i]);
    out[140]=(uint8_t)state.crisis_pending;
}
void gh_profile_encode(uint8_t out[GH_PROFILE_BYTES]){
    gh_profile_key(out);
    const uint8_t *bits[]={completed_jobs,mastered_jobs,wrecked_jobs,sky_jobs,pace_jobs};
    for(int i=0;i<5;i++)__builtin_memcpy(out+GH_PROFILE_META_BYTES+i*GH_JOB_BYTES,bits[i],GH_JOB_BYTES);
    profile_put32(out+GH_PROFILE_BYTES-4,profile_checksum(out,GH_PROFILE_BYTES-4));
}
int gh_profile_valid(const uint8_t *p,int size){
    if(!p||size!=GH_PROFILE_BYTES||p[0]!='G'||p[1]!='H'||p[2]!='P'||p[3]!='1'||p[4]||p[5]||
       profile_get16(p+6)!=GH_PROFILE_BYTES||p[41]||p[141]||p[142]||p[143]||
       profile_get32(p+size-4)!=profile_checksum(p,size-4))return 0;
    if(p[8]>15||p[9]>GH_WALL_HITS||p[10]>GH_WALL_HITS||p[11]>7||
       p[12]>GH_WALL_HITS||p[13]>GH_WALL_HITS||p[14]>3||p[15]>GH_BELL_FITTED||
       p[16]>GH_CHAPTERS||p[17]>=GH_STORY_SECTORS||p[18]>GH_STORY_ROUTE_COUNT||
       p[19]>3||p[20]>GH_DUEL_ROUNDS||p[21]>GH_DUEL_ROUNDS||
       (p[23]&~p[22])||profile_get16(p+28)>1023||profile_get16(p+30)>GH_WRECK_AREAS||
       profile_get32(p+36)>7750||p[40]>GH_WRECK_CAP)return 0;
    unsigned routes=p[16]<2?p[16]:2+(p[16]-2)*GH_STORY_SECTORS+p[17];
    if(p[18]!=routes||((p[16]<2||p[16]==GH_CHAPTERS)&&p[17])||
       (!!(p[8]&1)!=(p[16]>=1))|| (!!(p[8]&8)!=(p[16]>=2)))return 0;
    if(p[140]&&(p[140]<3||p[140]>10||p[140]!=p[16]+1||p[17]!=GH_SECTOR_RELAY))return 0;
    unsigned watched=(unsigned)p[24]|((unsigned)p[25]<<8);
    if(profile_get16(p+26)&~watched)return 0;
    for(int i=0;i<GH_WATCH_COUNT;i++){
        unsigned best=profile_get16(p+42+2*i);
        if(best==65535||(best&&!(watched&(1u<<i))))return 0;
    }
    int total=0;
    for(int i=0;i<GH_TOWN_ROUTES;i++){
        if(p[74+i]>gh_town_count(i))return 0;
        total+=p[74+i];
    }
    if(p[123]==21&&total!=1001)return 0;
    for(int i=0;i<6;i++)if(p[124+i]>(i==4?4:(i<2||i==5)?3:2))return 0;
    const uint8_t *done=p+GH_PROFILE_META_BYTES;
    for(int kind=0;kind<5;kind++){
        unsigned count=0;const uint8_t *bits=done+kind*GH_JOB_BYTES;
        for(int i=0;i<GH_JOB_BYTES;i++){
            if(kind&&(bits[i]&~done[i]))return 0;
            count+=profile_count(bits[i]);
        }
        if(count!=profile_get16(p+130+kind*2))return 0;
    }
    return 1;
}
int gh_profile_restore(const uint8_t *p,int size,int keep_preferences){
    if(!gh_profile_valid(p,size))return 0;
    state.won|=!!(p[8]&1);state.bath_complete|=!!(p[8]&2);
    state.bench_seen|=!!(p[8]&4);state.wharf_done|=!!(p[8]&8);
    if(p[9]>state.shutter_hits)state.shutter_hits=p[9];
    if(p[10]>state.brick_hits)state.brick_hits=p[10];
    state.visits|=p[11];
    if(p[12]>state.wharf_gate_a)state.wharf_gate_a=p[12];
    if(p[13]>state.wharf_gate_b)state.wharf_gate_b=p[13];
    state.wharf_tags|=p[14];if(p[15]>state.wharf_bell)state.wharf_bell=p[15];
    if(p[18]>state.story_routes_done){
        state.story_done=p[16];state.story_stage=p[17];state.story_routes_done=p[18];
        state.crisis_pending=p[140];
    }else if(p[18]==state.story_routes_done&&p[140])state.crisis_pending=p[140];
    if(p[19]>state.silas_visits)state.silas_visits=p[19];
    for(int i=0;i<2;i++)if(p[20+i]>state.duel.best[i])state.duel.best[i]=p[20+i];
    state.crises_done|=p[22];state.crises_clean|=p[23];
    state.watch_done|=p[24];state.watch_extra_done|=p[25];
    state.watch_gold|=(uint16_t)profile_get16(p+26);state.chapters_watched|=(uint16_t)profile_get16(p+28);
    if((int)profile_get16(p+30)>state.wreck.cleared)state.wreck.cleared=(int)profile_get16(p+30);
    state.briefings_seen|=profile_get32(p+32);
    if((int)profile_get32(p+36)>state.best_heat)state.best_heat=(int)profile_get32(p+36);
    /* Supplies are checkpoint cargo; prefer the route with more permits. */
    int total=0;for(int i=0;i<GH_TOWN_ROUTES;i++)total+=p[74+i];
    if(total>state.town.total)state.town.cart=p[40];
    for(int i=0;i<GH_WATCH_COUNT;i++){
        unsigned best=profile_get16(p+42+2*i);
        if(best&&(!state.watch_best[i]||best<state.watch_best[i]))state.watch_best[i]=(uint16_t)best;
    }
    state.town.total=0;
    for(int i=0;i<GH_TOWN_ROUTES;i++){
        if(p[74+i]>state.town.progress[i])state.town.progress[i]=p[74+i];
        state.town.total+=state.town.progress[i];
    }
    if(!keep_preferences)for(int i=0;i<6;i++)gh_people_set(&state.crowd,i,p[124+i]);
    uint8_t *bits[]={completed_jobs,mastered_jobs,wrecked_jobs,sky_jobs,pace_jobs};
    int *counts[]={&state.jobs_completed,&state.jobs_mastered,&state.jobs_wrecked,&state.jobs_sky,&state.jobs_paced};
    for(int kind=0;kind<5;kind++){
        *counts[kind]=0;
        for(int i=0;i<GH_JOB_BYTES;i++){
            bits[kind][i]|=p[GH_PROFILE_META_BYTES+kind*GH_JOB_BYTES+i];
            *counts[kind]+=(int)profile_count(bits[kind][i]);
        }
    }
    return 1;
}
#if defined(__wasm__)
/* Browser legacy district keys contain permits without cargo. A matching
   validated profile may supply that cargo at boot or explicit recovery.
   The caller protects a genuinely changed local checkpoint; the shared
   native merge above retains its existing higher-permit rule. */
int gh_profile_restore_browser(const uint8_t *p,int size,int keep_preferences,int keep_cargo){
    if(!gh_profile_valid(p,size))return 0;
    int matching=!keep_cargo;
    for(int i=0;i<GH_TOWN_ROUTES;i++)if(p[74+i]!=state.town.progress[i])matching=0;
    if(!gh_profile_restore(p,size,keep_preferences))return 0;
    if(matching)state.town.cart=p[40];
    return 1;
}
#endif
#endif
