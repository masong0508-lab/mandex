#ifndef GH_CAMPAIGN_RUN_H
#define GH_CAMPAIGN_RUN_H
/* Included once by market.c after the actual property builder. */
int gh_campaign_cursor(void){return state.campaign.cursor;}
int gh_campaign_cleared(void){
    return state.campaign.cursor-gh_campaign_jobs_before(state.campaign.cursor);
}
int gh_campaign_missions(void){return gh_campaign_jobs_before(state.campaign.cursor);}
int gh_campaign_level(void){return gh_campaign_property_at(state.campaign.cursor);}
int gh_campaign_active(void){return state.campaign.active;}
int gh_campaign_complete(void){return state.campaign.cursor==GH_CAMPAIGN_END;}
int gh_campaign_job(void){
    return state.campaign.active&&state.area==GH_CAMPAIGN?
        gh_campaign_mission_at(state.campaign.cursor):-1;
}
int gh_campaign_save_status(void){return state.campaign.save_status;}
void gh_campaign_set_save_status(int status){
    if(status>=GH_CAMPAIGN_MEMORY&&status<=GH_CAMPAIGN_SAVE_FAILED)
        state.campaign.save_status=status;
}
const char *gh_campaign_title(void){
    int job=gh_campaign_mission_at(state.campaign.cursor);
    if(job>=0)return gh_campaign_mission_title(job);
    int n=gh_campaign_level();
    if(n)return gh_town_property(gh_town_route(n),gh_town_address(n)-1);
    return "The Grand Banquet";
}
const char *gh_campaign_brief(void){
    static const char *const briefs[]={
        "Drop the tram and Crown Tower to open the first 250 properties.",
        "Send Express 08 into its depot. Clear the way to properties 251-500.",
        "Ring both foundry bells with debris to open properties 501-750.",
        "Bring down the dockside structures to reach properties 751-1000.",
        "Collapse both towers. The final estate is waiting beyond the arcade.",
        "Drop the elevated line and three marked cars. Deliver the feast."};
    int job=gh_campaign_mission_at(state.campaign.cursor);
    if(job>=0)return briefs[job];
    if(gh_campaign_complete())return "The city route is open. Every permit and all six jobs are complete.";
    return "Clear each building court, recover its permits, then cross the right gate.";
}
void gh_campaign_resume(void){
    GhCampaign *c=&state.campaign;
    c->active=1;c->ticket=0;
    state.town.active=0;
    int n=gh_campaign_level();
    if(n){
        int route=gh_town_route(n);
        state.town.active=1;state.town.route=route;
        state.town.district=route/GH_TOWN_STREETS;
        wreck_begin(n,0);
        say(gh_campaign_brief());
    }else{
        enter_street(GH_CAMPAIGN,32);
        state.crowd.count=state.crowd.menu=0;
        say(gh_campaign_brief());
    }
    /* Preserve the held edge when a physical exit calls this during step.
       Platform adapters separately block the input used to open menus. */
}
void gh_campaign_suspend(void){
    if(!state.campaign.active)return;
    state.campaign.active=state.campaign.ticket=0;
    state.town.active=0;
    enter_street(GH_MARKET,32);
    state.facing=1;
    say("Campaign checkpoint kept. Continue from the hub's dispatch sign.");
}
void gh_hub_districts(void){
    /* Explicit hub travel must not replay Use in an unrelated paused scene.
       Campaign travel also must not bypass the optional district locks. */
    int district=clamp(state.town.district,0,GH_TOWN_DISTRICTS-1);
    while(district&&!gh_town_unlocked(&state.town,district,state.story_done))--district;
    gh_campaign_suspend();
    town_enter(district,GH_TOWN_EXIT,GH_MARKET);
}
int gh_campaign_begin_job(int job){
    if(job<0||job>=GH_CAMPAIGN_JOBS||gh_campaign_job()!=job||state.campaign.ticket)return 0;
    state.campaign.ticket=job+1;
    return 1;
}
int gh_campaign_complete_job(int job){
    if(job<0||job>=GH_CAMPAIGN_JOBS||gh_campaign_job()!=job||state.campaign.ticket!=job+1)return 0;
    state.campaign.ticket=0;
    ++state.campaign.cursor;
    /* The adapter still owns the completed yard. Continue will call resume;
       encode can already persist this clear before that button is pressed. */
    return 1;
}
static uint32_t campaign_checksum(const uint8_t *data){
    uint32_t h=2166136261u;
    for(int i=0;i<12;i++)h=(h^data[i])*16777619u;
    return h;
}
void gh_campaign_encode(uint8_t out[GH_CAMPAIGN_SAVE_BYTES]){
    if(!out)return;
    static const uint8_t header[6]={'G','H','C','1',1,0};
    for(int i=0;i<6;i++)out[i]=header[i];
    out[6]=(uint8_t)state.campaign.cursor;out[7]=(uint8_t)(state.campaign.cursor>>8);
    out[8]=(uint8_t)state.campaign.cart;out[9]=(uint8_t)(state.campaign.cart>>8);
    out[10]=out[11]=0;
    uint32_t sum=campaign_checksum(out);
    for(int i=0;i<4;i++)out[12+i]=(uint8_t)(sum>>(i*8));
}
int gh_campaign_restore(const uint8_t *data,int size){
    if(!data||size!=GH_CAMPAIGN_SAVE_BYTES||state.campaign.active)return 0;
    if(data[0]!='G'||data[1]!='H'||data[2]!='C'||data[3]!='1'||data[4]!=1||
       data[5]||data[10]||data[11])return 0;
    uint32_t sum=0;
    for(int i=0;i<4;i++)sum|=(uint32_t)data[12+i]<<(i*8);
    if(sum!=campaign_checksum(data))return 0;
    int cursor=data[6]|(data[7]<<8),cart=data[8]|(data[9]<<8);
    if(cursor>GH_CAMPAIGN_END||cart>GH_WRECK_CAP)return 0;
    if(cursor>state.campaign.cursor){state.campaign.cursor=cursor;state.campaign.cart=cart;}
    else if(cursor==state.campaign.cursor&&cart>state.campaign.cart)state.campaign.cart=cart;
    return 1;
}
#endif
