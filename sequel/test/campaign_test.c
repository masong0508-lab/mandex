/* Shared production controller and public-input property routes. The fixed
   checkpoint fixtures below were encoded independently, not by the codec. */
#include "../core/market.h"
#include "../core/campaign.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t before250[16]={71,72,67,49,1,0,250,0,24,0,0,0,13,233,175,60};
static const uint8_t after250[16]={71,72,67,49,1,0,251,0,24,0,0,0,228,29,14,56};
static const uint8_t before500[16]={71,72,67,49,1,0,245,1,24,0,0,0,253,166,29,166};
static const uint8_t before750[16]={71,72,67,49,1,0,240,2,24,0,0,0,157,198,114,218};
static const uint8_t before1000[16]={71,72,67,49,1,0,235,3,24,0,0,0,205,72,240,78};
static const uint8_t finalProperty[16]={71,72,67,49,1,0,237,3,24,0,0,0,207,57,167,59};
static const uint8_t finished[16]={71,72,67,49,1,0,239,3,24,0,0,0,233,104,152,93};
static const GhState *s;
static int properties,sections,ticks;

static void schedule(void){
    static const int jobs[]={0,251,502,753,1004,1006};
    int level=0,job=0;
    for(int cursor=0;cursor<1007;cursor++){
        int expected=job<6&&cursor==jobs[job];
        if(expected){assert(gh_campaign_mission_at(cursor)==job++);assert(!gh_campaign_property_at(cursor));}
        else{assert(gh_campaign_mission_at(cursor)==-1);assert(gh_campaign_property_at(cursor)==++level);}
    }
    assert(level==1001&&job==6);
    assert(!gh_campaign_property_at(-1)&&!gh_campaign_property_at(1007));
    assert(gh_campaign_mission_at(1007)==-1);
}

static void play_property(void){
    int number=s->wreck.number,cursor=gh_campaign_cursor(),last=0;
    assert(gh_campaign_active()&&s->area==GH_WRECK&&s->town.active);
    assert(number==gh_campaign_level());
    int count=gh_property_sections(s->town.route);
    assert(s->wreck.sections==count&&count>=5&&s->crowd.count>0);
    for(int tick=0;tick<15000&&gh_campaign_cursor()==cursor;tick++){
        const GhWreck *w=&s->wreck;
        assert(w->number==number&&w->section>=last&&w->section<=last+1);
        if(w->section!=last){assert(w->section==last+1);++sections;last=w->section;}
        int target=w->gate;
        if(w->done==w->count&&w->permit_taken<w->permit_required)
            for(int j=0;j<w->permit_required;j++)if(w->guard_phase[j]!=2){target=w->guard_x[j];break;}
        gh_step((s->x>target?GH_LEFT:GH_RIGHT)|GH_PUNCH);++ticks;
        assert(gh_town_total()==0&&gh_wreck_progress()==0);
        assert(!s->story_done&&!s->story_routes_done&&!s->jobs_completed);
    }
    if(gh_campaign_cursor()==cursor)fprintf(stderr,"Stuck property%d section%d x%d y%d done%d/%d permits%d/%d\n",number,s->wreck.section,s->x,s->y,s->wreck.done,s->wreck.count,s->wreck.permit_taken,s->wreck.permit_required);
    assert(gh_campaign_cursor()==cursor+1&&last==count-1);
    ++properties;++sections;
    gh_step(0);
    assert(gh_campaign_cleared()==number);
    assert(s->area==GH_WRECK?s->wreck.number==number+1:gh_campaign_job()>=0);
}

static void handshake(void){
    gh_init();s=gh_state();
    assert(!gh_campaign_active()&&!gh_campaign_cursor());
    assert(gh_campaign_job()==-1&&!gh_campaign_complete_job(0));
    gh_campaign_resume();
    assert(gh_campaign_active()&&gh_campaign_job()==0&&!gh_campaign_level());
    for(int i=0;i<20;i++)gh_step(GH_USE|GH_RIGHT);
    assert(!gh_campaign_cursor()&&gh_campaign_job()==0);
    assert(!gh_campaign_begin_job(-1)&&!gh_campaign_begin_job(1));
    assert(!gh_campaign_complete_job(0));
    assert(gh_campaign_begin_job(0));
    assert(!gh_campaign_complete_job(1)&&gh_campaign_complete_job(0));
    assert(gh_campaign_cursor()==1&&gh_campaign_missions()==1&&!gh_campaign_cleared());
    assert(!gh_campaign_complete_job(0));
    uint8_t saved[16];gh_campaign_encode(saved);
    /* Winning is already checkpointed before the Continue transition. */
    gh_init();assert(gh_campaign_restore(saved,16));
    gh_campaign_resume();assert(gh_campaign_level()==1&&s->area==GH_WRECK);
    play_property();assert(gh_campaign_cursor()==2);
    int progress=gh_campaign_cursor();
    gh_step(GH_RESTART);gh_step(0);
    assert(gh_campaign_active()&&gh_campaign_cursor()==progress&&s->wreck.number==2);
    gh_campaign_suspend();assert(!gh_campaign_active()&&s->area==GH_MARKET);
    assert(!gh_campaign_complete_job(1));
    gh_campaign_resume();assert(s->wreck.number==2&&s->wreck.section==0);
    gh_campaign_suspend();gh_step(GH_RESTART);gh_step(0);
    assert(gh_campaign_cursor()==progress&&!gh_campaign_active());
    assert(gh_campaign_title()[0]&&gh_campaign_brief()[0]);
}

static void boundaries(void){
    const uint8_t *fixtures[]={before250,before500,before750,before1000,finalProperty};
    const int numbers[]={250,500,750,1000,1001};
    for(int i=0;i<5;i++){
        gh_init();assert(gh_campaign_restore(fixtures[i],16));gh_campaign_resume();
        assert(s->wreck.number==numbers[i]);
        play_property();assert(gh_campaign_job()==i+1);
        uint8_t saved[16];gh_campaign_encode(saved);
        gh_campaign_suspend();assert(gh_campaign_restore(saved,16));gh_campaign_resume();
        assert(gh_campaign_job()==i+1&&!gh_campaign_complete_job(i+1));
        assert(gh_campaign_begin_job(i+1)&&gh_campaign_complete_job(i+1));
        assert(!gh_campaign_complete_job(i+1));
        gh_campaign_resume();
        if(i<4){assert(s->area==GH_WRECK&&s->wreck.number==numbers[i]+1);}
        else{assert(gh_campaign_complete()&&gh_campaign_cursor()==1007);assert(gh_campaign_cleared()==1001&&gh_campaign_missions()==6);}
    }
}

static void held_boundary(void){
    gh_init();assert(gh_campaign_restore(before250,16));gh_campaign_resume();
    int cursor=gh_campaign_cursor();
    for(int t=0;t<15000&&gh_campaign_cursor()==cursor;t++){
        const GhWreck *w=&s->wreck;int target=w->gate;
        if(w->done==w->count&&w->permit_taken<w->permit_required)
            for(int j=0;j<w->permit_required;j++)if(w->guard_phase[j]!=2){target=w->guard_x[j];break;}
        gh_step((s->x>target?GH_LEFT:GH_RIGHT)|GH_PUNCH);
    }
    assert(gh_campaign_job()==1);
    for(int t=0;t<8;t++)gh_step(GH_RIGHT|GH_PUNCH);
    assert(gh_campaign_active()&&gh_campaign_job()==1);
    gh_step(0);gh_step(GH_PUNCH);gh_step(0);
    assert(!gh_campaign_active()&&gh_campaign_cursor()==251);
}

static void checkpoint_validation(void){
    uint8_t data[16],before[16];
    gh_init();assert(gh_campaign_restore(after250,16));
    gh_campaign_encode(before);assert(!memcmp(before,after250,16));
    for(int i=0;i<16;i++){
        memcpy(data,after250,16);data[i]^=1;
        assert(!gh_campaign_restore(data,16));
        gh_campaign_encode(data);assert(!memcmp(data,before,16));
    }
    for(int n=0;n<16;n++)assert(!gh_campaign_restore(after250,n));
    assert(!gh_campaign_restore(0,16)&&!gh_campaign_restore(after250,17));
    assert(gh_campaign_restore(before250,16)&&gh_campaign_cursor()==251);
    gh_campaign_resume();assert(!gh_campaign_restore(finished,16));
    gh_campaign_suspend();assert(gh_campaign_restore(finished,16));
    gh_campaign_resume();assert(gh_campaign_complete());
    gh_campaign_set_save_status(GH_CAMPAIGN_SAVE_FAILED);
    assert(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    gh_campaign_set_save_status(999);assert(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
}

static void hub_districts(void){
    uint8_t before[16],after[16];
    gh_init();gh_wreck_restore(77);gh_town_restore(2,1);
    assert(gh_campaign_restore(before750,16));gh_campaign_resume();
    assert(s->town.district==7&&gh_campaign_active());
    gh_campaign_encode(before);
    gh_hub_districts();
    assert(s->area==GH_TOWN&&!gh_campaign_active());
    assert(s->town.district==0); /* Campaign travel must not unlock optional districts. */
    assert(gh_town_progress(2)==1&&gh_town_total()==1&&gh_wreck_progress()==77);
    assert(!s->story_done&&!s->jobs_completed&&!gh_campaign_complete_job(3));
    gh_campaign_encode(after);assert(!memcmp(before,after,sizeof before));
    gh_hub_districts();assert(s->area==GH_TOWN&&gh_town_total()==1);
    for(int i=0;i<64;i++)gh_step(GH_RIGHT);
    gh_step(0);gh_step(GH_USE);gh_step(0);
    assert(s->area==GH_WRECK&&s->wreck.number==1&&s->town.active);
    assert(!gh_campaign_active()&&gh_campaign_cursor()==752);
}

static void full_route(void){
    gh_init();gh_campaign_resume();
    int job=0;
    while(!gh_campaign_complete()){
        int j=gh_campaign_job();
        if(j>=0){
            assert(j==job++&&gh_campaign_begin_job(j));
            assert(gh_campaign_complete_job(j));gh_campaign_resume();
        }else play_property();
    }
    assert(job==6&&gh_campaign_cleared()==1001&&gh_campaign_missions()==6);
    assert(!s->won&&!s->story_done&&!s->jobs_completed&&!gh_town_total()&&!gh_wreck_progress());
    /* Ending exits through normal controls while earned progress remains. */
    gh_step(0);gh_step(GH_USE);gh_step(0);
    assert(!gh_campaign_active()&&gh_campaign_complete()&&s->area==GH_MARKET);
}

int main(int argc,char **argv){
    (void)argv;s=gh_state();schedule();handshake();boundaries();checkpoint_validation();held_boundary();hub_districts();
    if(argc>1)full_route();
    printf("GH_CAMPAIGN_PASS properties=%d sections=%d public_ticks=%d schedule=1007 boundary_jobs=6 save_validation=1 full=%d\n",properties,sections,ticks,argc>1);
    return 0;
}
