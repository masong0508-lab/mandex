#ifndef GH_CAMPAIGN_H
#define GH_CAMPAIGN_H
#include <stdint.h>

enum { GH_CAMPAIGN_LEVELS=1001, GH_CAMPAIGN_JOBS=6,
       GH_CAMPAIGN_END=1007, GH_CAMPAIGN_SAVE_BYTES=16 };
enum { GH_CAMPAIGN_MEMORY, GH_CAMPAIGN_SAVED, GH_CAMPAIGN_SAVE_FAILED };
typedef struct {
    int cursor,cart,active,ticket,save_status;
} GhCampaign;

static inline int gh_campaign_mission_at(int cursor){
    static const int positions[GH_CAMPAIGN_JOBS]={0,251,502,753,1004,1006};
    for(int i=0;i<GH_CAMPAIGN_JOBS;i++)if(cursor==positions[i])return i;
    return -1;
}
static inline int gh_campaign_jobs_before(int cursor){
    static const int positions[GH_CAMPAIGN_JOBS]={0,251,502,753,1004,1006};
    int n=0;
    for(int i=0;i<GH_CAMPAIGN_JOBS;i++)n+=cursor>positions[i];
    return n;
}
static inline int gh_campaign_property_at(int cursor){
    return cursor<0||cursor>=GH_CAMPAIGN_END||gh_campaign_mission_at(cursor)>=0?
        0:cursor-gh_campaign_jobs_before(cursor)+1;
}
static inline const char *gh_campaign_mission_title(int job){
    static const char *const names[]={"Midnight Salvage","Dawn Express","Foundry Chimes",
        "Domino Docks","Glass Arcade","Rush Hour"};
    return job>=0&&job<GH_CAMPAIGN_JOBS?names[job]:"The Grand Banquet";
}

int gh_campaign_cursor(void);
int gh_campaign_cleared(void);
int gh_campaign_missions(void);
int gh_campaign_level(void);
int gh_campaign_job(void);
int gh_campaign_active(void);
int gh_campaign_complete(void);
const char *gh_campaign_title(void);
const char *gh_campaign_brief(void);
void gh_campaign_resume(void);
void gh_campaign_suspend(void);
void gh_hub_districts(void);
int gh_campaign_begin_job(int job);
int gh_campaign_complete_job(int job);
void gh_campaign_encode(uint8_t out[GH_CAMPAIGN_SAVE_BYTES]);
int gh_campaign_restore(const uint8_t *data,int size);
int gh_campaign_save_status(void);
void gh_campaign_set_save_status(int status);
#endif
