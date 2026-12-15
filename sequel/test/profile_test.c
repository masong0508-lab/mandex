/* Independent byte fixtures and real core state. No storage mock replaces
   the production codec, merging rules or native Restart behavior. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../core/market.h"
#include "../core/profile_storage.h"
static void put16(uint8_t *p,unsigned n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static void put32(uint8_t *p,uint32_t n){for(int i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));}
static void seal(uint8_t *p){
    uint32_t h=2166136261u;for(int i=0;i<3273-4;i++)h=(h^p[i])*16777619u;
    put32(p+3273-4,h);
}
static void fixture(uint8_t *p){
    memset(p,0,3273);memcpy(p,"GHP1",4);put16(p+6,3273);
    p[124]=p[125]=p[126]=p[127]=p[129]=1;seal(p);
}
static void full_fixture(uint8_t *p){
    fixture(p);p[8]=15;p[9]=p[10]=p[12]=p[13]=3;p[11]=7;p[14]=3;p[15]=2;
    p[16]=10;p[18]=34;p[19]=3;p[20]=p[21]=8;p[22]=p[23]=p[24]=p[25]=255;
    put16(p+26,65535);put16(p+28,1023);put16(p+30,1001);put32(p+32,UINT32_MAX);put32(p+36,7750);p[40]=24;
    for(int i=0;i<16;i++)put16(p+42+2*i,(unsigned)(100+i));
    memset(p+74,20,50);p[123]=21;
    const uint8_t prefs[]={3,2,2,0,4,3};memcpy(p+124,prefs,6);
    for(int i=0;i<5;i++)put16(p+130+2*i,5000);
    memset(p+144,255,3125);seal(p);
}
static void complete_ledgers_and_restart(void){
    uint8_t p[3273],out[3273],campaign[16],after[16];full_fixture(p);
    gh_init();assert(gh_profile_restore(p,sizeof p,0));
    const GhState *s=gh_state();
    assert(s->story_done==10&&s->story_stage==0&&s->story_routes_done==34);
    assert(s->won&&s->bath_complete&&s->bench_seen&&s->wharf_done&&s->wharf_bell==2);
    assert(s->jobs_completed==5000&&s->jobs_mastered==5000&&s->jobs_wrecked==5000&&s->jobs_sky==5000&&s->jobs_paced==5000);
    assert(s->watch_gold==65535&&s->watch_best[0]==100&&s->watch_best[15]==115);
    assert(s->crises_done==255&&s->crises_clean==255&&s->chapters_watched==1023);
    assert(s->duel.best[0]==8&&s->duel.best[1]==8&&s->best_heat==7750&&s->silas_visits==3);
    assert(gh_wreck_progress()==1001&&gh_town_total()==1001&&gh_town_progress(49)==21&&s->town.cart==24);
    assert(s->area==GH_MARKET&&s->x==32&&!s->duel.active&&!s->crisis.active&&!s->work_finished);
    for(int i=0;i<5000;i++)assert(gh_contact_done(s,i)&&gh_contact_mastered(s,i)&&gh_contact_wrecked(s,i)&&gh_contact_sky(s,i)&&gh_contact_paced(s,i));
    gh_profile_encode(out);assert(!memcmp(p,out,sizeof p));
    gh_campaign_encode(campaign);gh_profile_keep_on_restart();gh_step(GH_RIGHT);gh_step(GH_RESTART);
    gh_profile_encode(out);gh_campaign_encode(after);
    assert(!memcmp(p,out,sizeof p)&&!memcmp(campaign,after,sizeof after));
    assert(s->area==GH_MARKET&&s->x==32);
    gh_init();assert(!gh_state()->jobs_completed&&!gh_state()->story_done); /* Fresh remains fresh. */
    puts("GH_PROFILE_CORE_PASS literal complete ledgers, optional records, native restart, unchanged campaign");
}
static void corruptions_are_atomic(void){
    uint8_t good[3273],bad[3273],before[3273],after[3273];full_fixture(good);
    gh_init();gh_profile_encode(before);
    for(int n=0;n<3273;n++)assert(!gh_profile_restore(good,n,0));
    assert(!gh_profile_valid(good,3274)&&!gh_profile_valid(NULL,3273));
    for(int i=0;i<3273;i++){
        memcpy(bad,good,sizeof bad);bad[i]^=1;assert(!gh_profile_restore(bad,sizeof bad,0));
    }
    static const struct {int offset,value;} invalid[]={
        {4,1},{6,0},{8,16},{9,4},{11,8},{15,3},{16,11},{17,1},{18,33},{19,4},{20,9},
        {29,255},{31,4},{36,255},{37,255},{40,25},{41,1},
        {74,21},{123,22},{124,4},{126,3},{128,5},{129,4},{130,0},{140,10},{141,1}
    };
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++){
        memcpy(bad,good,sizeof bad);bad[invalid[i].offset]=(uint8_t)invalid[i].value;seal(bad);
        assert(!gh_profile_restore(bad,sizeof bad,0));
    }
    fixture(bad);bad[144+625]=1;put16(bad+132,1);seal(bad);assert(!gh_profile_restore(bad,sizeof bad,0));
    fixture(bad);bad[26]=1;seal(bad);assert(!gh_profile_restore(bad,sizeof bad,0));
    fixture(bad);put16(bad+42,100);seal(bad);assert(!gh_profile_restore(bad,sizeof bad,0));
    memcpy(bad,good,sizeof bad);put16(bad+42,65535);seal(bad);assert(!gh_profile_restore(bad,sizeof bad,0));
    fixture(bad);bad[123]=21;seal(bad);assert(!gh_profile_restore(bad,sizeof bad,0));
    fixture(bad);bad[23]=1;seal(bad);assert(!gh_profile_restore(bad,sizeof bad,0));
    gh_profile_encode(after);assert(!memcmp(before,after,sizeof after));
    puts("GH_PROFILE_CORE_PASS every truncation/byte corruption and resealed invalid domain leaves state untouched");
}
static void monotonic_union_and_checkpoint(void){
    uint8_t a[3273],b[3273],out[3273];fixture(a);fixture(b);
    a[8]=9;a[16]=9;a[17]=3;a[18]=33;a[140]=10;a[74]=3;a[40]=4;
    a[24]=1;put16(a+42,125);a[144]=1;put16(a+130,1);a[124]=3;seal(a);
    b[8]=9;b[16]=2;b[18]=2;b[75]=2;b[40]=7;
    b[24]=1;b[26]=1;put16(b+42,100);b[144+624]=128;put16(b+130,1);
    b[144+625+624]=128;put16(b+132,1);b[124]=0;seal(b);
    gh_init();assert(gh_profile_restore(a,sizeof a,0));assert(gh_profile_restore(b,sizeof b,1));
    const GhState *s=gh_state();
    assert(s->story_done==9&&s->story_stage==3&&s->story_routes_done==33&&s->crisis_pending==10);
    assert(s->jobs_completed==2&&s->jobs_mastered==1&&gh_contact_done(s,0)&&gh_contact_done(s,4999));
    assert(s->watch_best[0]==100&&s->watch_gold==1&&s->crowd.pedestrians==3);
    assert(s->town.total==5&&s->town.cart==4&&s->town.progress[0]==3&&s->town.progress[1]==2);
    gh_profile_encode(out);assert(gh_profile_valid(out,sizeof out));
    uint8_t key[144];gh_profile_key(key);assert(!memcmp(key,out,sizeof key));
    puts("GH_PROFILE_CORE_PASS progress union, best-time minimum, local preference preservation and pending crisis checkpoint");
}
int main(void){
    assert(GH_PROFILE_BYTES==3273&&GH_PROFILE_META_BYTES==144&&sizeof(GhProfileStore)<4096);
    complete_ledgers_and_restart();corruptions_are_atomic();monotonic_union_and_checkpoint();
    printf("GH_PROFILE_PASS core=%d journal=%d store=%zu bytes\n",GH_PROFILE_BYTES,GH_PROFILE_RECORD_BYTES,sizeof(GhProfileStore));
    return 0;
}
