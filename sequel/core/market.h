#ifndef GH_MARKET_H
#define GH_MARKET_H
#include <stdint.h>
#include "districts.h"
#include "watch_trials.h"
#include "briefing.h"
#include "chapter_story.h"
#include "physics.h"
#include "ragdoll.h"
#include "nightlife.h"
#include "crisis.h"
#include "campaign.h"
#include "profile.h"

/* World and actor coordinates are pixels, measured at the actor's feet.
   Each step advances one 60 Hz tick. All ports draw the same RGB555 image
   (red in bits 0..4, green 5..9, blue 10..14, bit 15 set). */
enum { GH_WIDTH=256, GH_HEIGHT=192, GH_GROUND=159, GH_ROOF=95,
       GH_MARKET_WIDTH=768, GH_BATH_WIDTH=512,
       GH_STALL_A=78, GH_STALL_B=164, GH_STALL_C=288,
       GH_BATH_DOOR=227, GH_SHUTTER=362, GH_LADDER=397, GH_SLING=475,
       GH_LANDING=580, GH_POT=661, GH_BATH_EXIT=34, GH_TOWEL=82, GH_BATHER=140,
       GH_BRICKS=207, GH_VENT=343, GH_BALCONY=401, GH_WALL_HITS=3,
       GH_TAKEOFF_LEFT=374, GH_TAKEOFF_RIGHT=493, GH_LANDING_RIGHT=740,
       GH_MAX_CHARGE=36, GH_IMPACT_TICKS=18,
       GH_WHARF_WIDTH=896, GH_WHARF_DOOR=748, GH_WHARF_EXIT=34, GH_TOWN_WHARF=64,
       GH_FOREMAN=95, GH_GATE_A=254, GH_WHARF_LADDER=432,
       GH_CATWALK_LEFT=405, GH_CATWALK_RIGHT=520, GH_TAG_A=474,
       GH_GATE_B=574, GH_TAG_B=690, GH_SIGNAL=816,
       GH_CLAPPER_RACK=308, GH_SLING_DECK=360, GH_DECK_HALF_WIDTH=16,
       GH_FOG_BELL=508, GH_BELL_RING_TICKS=48,
       GH_CONTACT_BOARD=146, GH_STORY_GATE=869, GH_WATCH_BOARD=754 };
enum { GH_SILAS=120, GH_RAFE=198 };
enum { GH_BELL_MISSING, GH_BELL_CARRIED, GH_BELL_FITTED };
enum { GH_LEFT=1, GH_RIGHT=2, GH_JUMP=4, GH_PUNCH=8, GH_USE=16, GH_RESTART=32 };
enum { GH_MARKET, GH_BATH, GH_WHARF, GH_WORKSITE, GH_WRECK, GH_TOWN, GH_CAMPAIGN };
#include "town.h"
#include "wreck.h"
#include "street_people.h"
static inline int gh_area_width(int area) {
  return area==GH_TOWN?GH_TOWN_WIDTH:area==GH_WORKSITE?GH_SITE_MAX_WIDTH:area==GH_WHARF?GH_WHARF_WIDTH:
         area==GH_BATH?GH_BATH_WIDTH:GH_MARKET_WIDTH;
}
enum { GH_WALK, GH_AIR, GH_CHARGE, GH_STEAM, GH_CLIMB };
/* Remaining ticks at each cut, counting down at 60 Hz. */
enum { GH_KISS_TICKS=72, GH_BENCH_RETURN=60, GH_BENCH_OUTRO=GH_BENCH_RETURN+60,
       GH_BENCH_STAND=GH_BENCH_OUTRO+20, GH_BENCH_PAT=GH_BENCH_STAND+28,
       GH_BENCH_KISS=GH_BENCH_PAT+32, GH_BENCH_STEAM=GH_BENCH_KISS+360,
       GH_BENCH_ROCK=GH_BENCH_STEAM+152, GH_BENCH_DANCE=GH_BENCH_ROCK+108,
       GH_BENCH_CORE=GH_BENCH_DANCE+56,
       GH_BENCH_SETTLE=GH_BENCH_CORE+120, GH_BENCH_WELCOME=GH_BENCH_SETTLE+120,
       GH_BENCH_REPLY=GH_BENCH_WELCOME+90, GH_BENCH_GREETING=GH_BENCH_REPLY+90,
       GH_BENCH_TOTAL=GH_BENCH_GREETING+60 };
typedef struct {
  int x,y,vx,vy,camera,area,frame,facing,mode,grounded;
  int shutter_hits,brick_hits,visits,won,bath_complete,charge,punch_ticks;
  int message_ticks,bath_bare,kiss_ticks;
  int bench_ticks,bench_seen;
  const char *message;
  /* Grounded travel distance, appended to preserve observed field offsets. */
  int walk_distance;
  /* Input forgiveness counters; appended after the observed state prefix. */
  int jump_buffer, ledge_grace;
  /* World-anchored cosmetic feedback from the last actual barrier hit. */
  int impact_ticks, impact_y, impact_face, impact_break;
  /* New district progress follows the existing observed state prefix. */
  int impact_x, wharf_gate_a, wharf_gate_b, wharf_tags, wharf_done;
  /* Appended fields keep all previous console/browser observer offsets. */
  int story_done, board_open, job_selected, jobs_completed;
  int work_id, work_story, work_hits[2], work_tags, work_finished;
  GhDistrictLayout site;
  const uint8_t *job_bits;
  /* New sector progress stays separate from contact completion and old
     emulator-observed field offsets. */
  int story_stage, work_stage, story_routes_done;
  int work_bonus, jobs_mastered;
  const uint8_t *master_bits;
  /* Appended transient simulation; older observer offsets stay fixed. */
  GhPhysics physics;
  int jobs_wrecked;
  const uint8_t *wreck_bits;
  GhRagdoll ragdoll;
  int work_sky,jobs_sky;
  const uint8_t *sky_bits;
  int briefing_ticks;
  uint32_t briefings_seen;
  int work_elapsed,work_par,work_pace,jobs_paced;
  const uint8_t *pace_bits;
  int slam_active,slam_ticks,slam_x,slam_y;
  int wharf_bell,bell_ring_ticks;
  int chapter_scene,chapter_ticks;
  uint16_t chapters_watched;
  int work_watch,watch_selected;
  uint8_t watch_done;
  /* Optional nightlife and demolition records; existing offsets unchanged. */
  GhDuel duel;
  GhHeat heat;
  int best_heat,silas_visits;
  /* Finales are tracked independently of routes and the contact catalogue. */
  GhCrisis crisis;
  int crisis_pending;
  uint8_t crises_done,crises_clean;
  /* Keep the original watch byte and all observed field offsets. */
  uint8_t watch_extra_done;
  /* Appended session-only time trial records; older offsets stay fixed. */
  uint16_t watch_gold,watch_best[GH_WATCH_COUNT];
  /* Keep the emulator-visible story prefix intact. */
  GhWreck wreck;
  GhTown town; /* appended; existing observer offsets stay fixed */
  GhCrowd crowd; /* transient residents and session settings */
  GhCampaign campaign; /* appended; original observer/save fields unchanged */
} GhState;
static inline int gh_wreck_entrance(const GhState *s){
    return s->area==GH_MARKET && s->grounded && s->y==GH_GROUND && s->x>=19 && s->x<=49;
}
static inline int gh_wreck_pad(const GhState *s){
    if(s->area!=GH_WRECK || s->wreck.selecting || s->wreck.delivered)return -1;
    if(s->mode==GH_CHARGE)return s->wreck.loaded;
    if(s->grounded && s->y==GH_GROUND)
        for(int i=0;i<s->wreck.count;++i)
            if(gh_phys_abs(s->x-s->wreck.pad[i])<=20)return i;
    return -1;
}
int gh_wreck_progress(void);
int gh_wreck_number(void);
void gh_wreck_restore(int cleared);
int gh_town_progress(int route);
void gh_town_restore(int route,int count);
int gh_town_total(void);
int gh_town_mode(void);
/* Original story bridges remain separate from the ordered campaign. All
   current sequel adapters support these physical exits. */
static inline int gh_story_yard_job(const GhState *s){
    if(s->campaign.active || s->story_done<2 || s->story_done>7 || !s->grounded || s->y!=GH_GROUND ||
       s->board_open || s->crisis.active || s->duel.active)return -1;
    int target;
    if(s->area==GH_WHARF && s->wharf_done)target=GH_STORY_GATE;
    else if(s->area==GH_WORKSITE && s->work_finished && !s->work_watch &&
            s->work_story==s->story_done)
        target=s->site.mode==GH_JOB_RETURN?GH_WORK_CONTACT_X:s->site.terminal;
    else return -1;
    return gh_phys_abs(s->x-target)<=15?s->story_done-2:-1;
}
static inline unsigned gh_watch_completed_mask(const GhState *s){
  return (unsigned)s->watch_done|((unsigned)s->watch_extra_done<<8);
}
enum { GH_SLAM_FX_TICKS=14, GH_SLAM_SPEED=12 };
static inline int gh_relay_site(const GhState *s) {
  return s->area==GH_WORKSITE && s->work_story && s->work_stage==GH_SECTOR_RELAY;
}
static inline int gh_site_signal_height(const GhState *s,int i){
  return s->work_watch?gh_watch_height(s->watch_selected,i):gh_relay_height(s->site.theme,i);
}
static inline int gh_contact_sky(const GhState *s,int id){
  return s->sky_bits && id>=0 && id<GH_JOB_COUNT &&
         ((s->sky_bits[id>>3]>>(id&7))&1);
}
static inline int gh_contact_paced(const GhState *s,int id){
  return s->pace_bits && id>=0 && id<GH_JOB_COUNT &&
         ((s->pace_bits[id>>3]>>(id&7))&1);
}
static inline int gh_contact_wrecked(const GhState *s,int id){
  return s->wreck_bits && id>=0 && id<GH_JOB_COUNT &&
         ((s->wreck_bits[id>>3]>>(id&7))&1);
}
static inline int gh_wreck_goal(int id){return 3+gh_job_wrap(id)%3;}
static inline int gh_wreck_ready(const GhState *s){
  return gh_phys_ruins(&s->physics)==2 &&
         gh_phys_destroyed(&s->physics)>=gh_wreck_goal(s->work_id);
}
static inline int gh_contact_mastered(const GhState *s,int id) {
  return s->master_bits && id>=0 && id<GH_JOB_COUNT &&
         ((s->master_bits[id>>3]>>(id&7))&1);
}
static inline int gh_repair_site(const GhState *s) {
  return s->area==GH_WORKSITE && s->work_story && s->work_stage==GH_SECTOR_REPAIR;
}
static inline int gh_freight_site(const GhState *s) {
  return s->area==GH_WORKSITE && s->work_story && s->work_stage==GH_SECTOR_FREIGHT;
}
static inline int gh_carrying_crate(const GhState *s) {
  return gh_freight_site(s) && (s->work_tags&2) && !s->work_finished;
}
static inline int gh_can_slam(const GhState *s){
  return s->area==GH_WORKSITE && !s->work_finished && !s->grounded &&
         s->mode==GH_AIR && s->y<=GH_GROUND-8 && !gh_carrying_crate(s);
}
static inline int gh_can_launch_cargo(const GhState *s){
  return s->area==GH_WORKSITE && !s->work_finished && s->grounded &&
         s->mode==GH_WALK && !gh_carrying_crate(s);
}
static inline int gh_world_width(const GhState *s) {
  if(s->area==GH_WRECK && s->wreck.width>0)return s->wreck.width;
  return s->area==GH_WORKSITE && s->site.width>0?s->site.width:gh_area_width(s->area);
}
static inline int gh_contact_done(const GhState *s,int id) {
  return s->job_bits && id>=0 && id<GH_JOB_COUNT &&
         ((s->job_bits[id>>3]>>(id&7))&1);
}
/* A directory shortcut never changes a mission or any progress record.
   Prefer the current district, then wrap across the remaining districts.
   The current job is a valid fallback if it is the sole matching entry. */
/* Search eight packed records at once. Clip each range to the district
   boundary so a shared boundary byte cannot skip into another district. */
static inline unsigned gh_contact_mask(const GhState *s,int byte,int rewards){
    unsigned done=s->job_bits?s->job_bits[byte]:0;
    if(!rewards)return (~done)&255u;
    unsigned all=(s->master_bits?s->master_bits[byte]:0)&
                 (s->wreck_bits?s->wreck_bits[byte]:0)&
                 (s->sky_bits?s->sky_bits[byte]:0)&
                 (s->pace_bits?s->pace_bits[byte]:0);
    return done&~all;
}
static inline int gh_contact_range(const GhState *s,int first,int end,int rewards){
    for(int byte=first>>3;first<end&&byte<=(end-1)>>3;++byte){
        int lo=first-byte*8,hi=end-byte*8;
        if(lo<0)lo=0;
        if(hi>8)hi=8;
        unsigned mask=gh_contact_mask(s,byte,rewards)&
            ((1u<<hi)-1u)&(~0u<<lo);
        if(mask)return byte*8+(int)__builtin_ctz(mask);
    }
    return -1;
}
static inline int gh_contact_seek(const GhState *s,int selected,int rewards){
    selected=gh_job_wrap(selected);
    int district=selected/GH_JOBS_PER_DISTRICT;
    int base=district*GH_JOBS_PER_DISTRICT,end=base+GH_JOBS_PER_DISTRICT;
    int id=gh_contact_range(s,selected+1,end,rewards);
    if(id<0)id=gh_contact_range(s,base,selected+1,rewards);
    if(id>=0)return id;
    for(int group=1;group<GH_CHAPTERS;++group){
        base=((district+group)%GH_CHAPTERS)*GH_JOBS_PER_DISTRICT;
        id=gh_contact_range(s,base,base+GH_JOBS_PER_DISTRICT,rewards);
        if(id>=0)return id;
    }
    return -1;
}
static inline int gh_work_ready(const GhState *s) {
  return s->work_hits[0]>=s->site.strength[0] &&
         s->work_hits[1]>=s->site.strength[1] &&
         (s->work_tags&s->site.required)==s->site.required;
}

/* A neutral-input launch preview, sharing speed, gravity and platform
   bounds with live movement. Only computed while charging the sling. */
enum { GH_TRACE_MAX=17 };
typedef struct {
  int x[GH_TRACE_MAX],y[GH_TRACE_MAX],count,ticks,roof;
} GhSlingTrace;
static inline int gh_market_roof_at(int x) {
  return (x>=GH_TAKEOFF_LEFT && x<=GH_TAKEOFF_RIGHT) ||
         (x>=GH_LANDING && x<=GH_LANDING_RIGHT);
}
static inline int gh_launch_speed(int charge) {
  if(charge<0)charge=0;
  if(charge>GH_MAX_CHARGE)charge=GH_MAX_CHARGE;
  return 3+charge/12;
}
static inline void gh_gravity_tick(int *vy,int *phase) {
  *phase^=1;
  if(!*phase)++*vy;
}
static inline void gh_sling_trace(int charge,GhSlingTrace *out) {
  int speed=gh_launch_speed(charge),x=GH_SLING,y=GH_ROOF,vy=-speed,phase=0;
  out->count=out->ticks=out->roof=0;
  for(int tick=1;tick<=64;++tick) {
    int old_y=y;
    x+=speed;
    if(x>GH_MARKET_WIDTH-9)x=GH_MARKET_WIDTH-9;
    y+=vy;
    gh_gravity_tick(&vy,&phase);
    int land=0;
    if(vy>=0) {
      if(old_y<=GH_ROOF && y>=GH_ROOF && gh_market_roof_at(x)) {
        y=GH_ROOF;out->roof=1;land=1;
      } else if(y>=GH_GROUND) {y=GH_GROUND;land=1;}
    }
    if(tick%4==0 || land) {
      int i=out->count++;
      out->x[i]=x;out->y[i]=y;
    }
    out->ticks=tick;
    if(land)return;
  }
}
/* Presentation cache is local to a console adapter, never a save field.
   The directory has no time-dependent pixels. Its complete visible key is
   the selected record, five totals and five earned flags. Other scenes
   remain animated at the actual simulation cadence. */
typedef struct {
    int shown,selected;
    int totals[5];
    unsigned marks;
} GhPresentCache;
static inline int gh_present_needed(GhPresentCache *cache,const GhState *s,unsigned ticks){
    if(cache->shown&&!ticks)return 0;
    int board=s->board_open && s->area!=GH_WRECK && s->area!=GH_TOWN &&
        !s->crisis.active &&
        !(s->chapter_ticks&&s->chapter_scene>=1&&s->chapter_scene<=GH_CHAPTERS);
    if(!board){
        cache->shown=1;cache->selected=-1;
        return 1;
    }
    const int id=s->job_selected;
    const int totals[5]={s->jobs_completed,s->jobs_mastered,s->jobs_wrecked,s->jobs_sky,s->jobs_paced};
    const unsigned marks=(unsigned)gh_contact_done(s,id)|
        ((unsigned)gh_contact_mastered(s,id)<<1)|
        ((unsigned)gh_contact_wrecked(s,id)<<2)|
        ((unsigned)gh_contact_sky(s,id)<<3)|
        ((unsigned)gh_contact_paced(s,id)<<4);
    int changed=!cache->shown||cache->selected!=id||cache->marks!=marks;
    for(int i=0;i<5;++i){
        changed|=cache->totals[i]!=totals[i];
        cache->totals[i]=totals[i];
    }
    cache->shown=1;cache->selected=id;cache->marks=marks;
    return changed;
}
void gh_init(void);
void gh_step(unsigned buttons);
const GhState *gh_state(void);
const char *gh_prompt(void);
#ifdef GH_DS_VRAM
/* A word-aligned, hidden 256 x 192 RGB555 display page. */
void gh_draw_page(uint16_t *page);
#else
void gh_draw(void);
uint16_t *gh_pixels(void);
#endif
#endif
