#include "market.h"

enum {
    WALK_SPEED = 2, USE_REACH = 15, PUNCH_REACH = 26, WALL_CLEARANCE = 13,
    MAX_CHARGE = GH_MAX_CHARGE, JUMP_BUFFER_TICKS = 6, LEDGE_GRACE_TICKS = 5,
    GALLERY_LEFT = 72, GALLERY_RIGHT = 470
};

enum Interest {
    NONE, WRECK_RUN, WRECK_PICK, EEL_STALL, DUMPLING_STALL, BUTCHER_STALL, BATH_DOOR, MARKET_DOOR,
    TOWEL, BATHER, SHUTTER, BRICKS, LADDER, SLING, VENT, POT,
    WHARF_DOOR, WHARF_EXIT, FOREMAN, GATE_A, GATE_B, WHARF_LADDER,
    TAG_A, TAG_B, SIGNAL, CLAPPER_RACK, FOG_BELL, CONTACT_BOARD, STORY_GATE,
    WORK_EXIT, WORK_CONTACT, WORK_LADDER, WORK_GATE, WORK_TAG_A,
    WORK_TAG_B, WORK_TAG_C, WORK_FINISH, WORK_SKY, WATCH_BOARD, SILAS, RAFE, TOWN_STOP
};

static GhState state;
static unsigned previous_buttons;
static int ladder_target, sling_speed, gravity_phase;
static uint32_t visit_seed;
static int visit_index, invitation_slot, invited;
static uint8_t completed_jobs[GH_JOB_BYTES], mastered_jobs[GH_JOB_BYTES], wrecked_jobs[GH_JOB_BYTES], sky_jobs[GH_JOB_BYTES], pace_jobs[GH_JOB_BYTES];
static int board_dir, board_repeat;
static int profile_restart;

static int clamp(int n, int low, int high)
{
    if (n < low) return low;
    if (n > high) return high;
    return n;
}

static void update_walk_distance(void)
{
    int distance = state.vx < 0 ? -state.vx : state.vx;
    state.walk_distance = distance ? (state.walk_distance + distance) % 40 : 0;
}

static int close_to(int x, int reach)
{
    return state.x >= x - reach && state.x <= x + reach;
}

static void say(const char *line)
{
    state.message = line;
    state.message_ticks = 210;
}

static void update_camera(void)
{
    int width = gh_world_width(&state);
    state.camera = clamp(state.x - 110, 0, width - GH_WIDTH);
}

static void enter_street(int area, int x)
{
    gh_phys_clear(&state.physics);
    gh_r_reset(&state.ragdoll);
    gh_duel_cancel(&state.duel);
    state.crisis=(GhCrisis){0};
    state.heat=(GhHeat){0};
    state.area = area;
    state.x = x;
    state.y = GH_GROUND;
    state.vx = 0;
    state.vy = 0;
    state.mode = GH_WALK;
    state.grounded = 1;
    state.charge = 0;
    state.punch_ticks = 0;
    state.impact_ticks = state.impact_x = state.impact_y = state.impact_face = state.impact_break = 0;
    state.walk_distance = 0;
    state.jump_buffer = state.ledge_grace = 0;
    state.kiss_ticks = 0;
    state.bench_ticks = 0;
    state.slam_active=state.slam_ticks=state.slam_x=state.slam_y=0;
    state.briefing_ticks = 0;
    state.chapter_scene=state.chapter_ticks=0;
    state.board_open = 0;
    state.bell_ring_ticks = 0;
    ladder_target = 0;
    sling_speed = 0;
    gravity_phase = 0;
    update_camera();
}

void gh_init(void)
{
    profile_restart=0;
    previous_buttons = 0;
    state.campaign=(GhCampaign){0};
    state.wreck=(GhWreck){0};
    state.town=(GhTown){0};
    gh_people_defaults(&state.crowd);
    state.crowd.count=state.crowd.menu=0;
    state.frame = 0;
    state.duel=(GhDuel){0};
    state.best_heat=state.silas_visits=0;
    state.crisis_pending=state.crises_done=state.crises_clean=0;
    state.facing = 1;
    state.shutter_hits = 0;
    state.brick_hits = 0;
    state.visits = 0;
    state.won = 0;
    state.bath_complete = 0;
    state.bath_bare = 0;
    state.bench_seen = 0;
    state.briefings_seen = 0;
    state.chapters_watched=0;
    state.work_watch=state.watch_done=state.watch_extra_done=0;state.watch_selected=-1;
    state.watch_gold=0;
    for(int i=0;i<GH_WATCH_COUNT;++i)state.watch_best[i]=0;
    state.wharf_gate_a=state.wharf_gate_b=state.wharf_tags=state.wharf_done=0;
    state.wharf_bell=GH_BELL_MISSING;
    state.story_done=state.board_open=state.job_selected=state.jobs_completed=0;
    state.work_id=state.work_story=state.work_hits[0]=state.work_hits[1]=0;
    state.work_tags=state.work_finished=0;
    state.story_stage=state.work_stage=state.story_routes_done=0;
    state.work_bonus=state.jobs_mastered=0;
    state.job_bits=completed_jobs;state.master_bits=mastered_jobs;
    state.jobs_wrecked=0;state.wreck_bits=wrecked_jobs;
    state.jobs_sky=state.work_sky=0;state.sky_bits=sky_jobs;
    state.jobs_paced=state.work_pace=state.work_elapsed=state.work_par=0;
    state.pace_bits=pace_jobs;
    for(int i=0;i<GH_JOB_BYTES;++i)completed_jobs[i]=mastered_jobs[i]=wrecked_jobs[i]=sky_jobs[i]=pace_jobs[i]=0;
    board_dir=board_repeat=0;
    visit_seed = 0;
    visit_index = 0;
    invited = 0;
    enter_street(GH_MARKET, 32);
    say("Midnight market. Follow your nose.");
}

const GhState *gh_state(void)
{
    return &state;
}

static void next_story(void);
static void return_work(void);
#include "wreck_run.h"
#include "campaign_run.h"
#include "profile_run.h"

static enum Interest nearby(void)
{
    if (!state.grounded) return NONE;
    if(state.area==GH_WORKSITE) {
        const GhDistrictLayout *p=&state.site;
        if(gh_relay_site(&state)){
            if(close_to(GH_WORK_EXIT_X,USE_REACH))return WORK_EXIT;
            if(close_to(GH_WORK_CONTACT_X,USE_REACH))return WORK_CONTACT;
            if(close_to(p->terminal,USE_REACH))return WORK_FINISH;
            return NONE;
        }
        if(!state.work_story && state.physics.loft.phase==GH_FRAME_STANDING &&
           state.physics.frame.phase==GH_FRAME_STANDING && state.y==gh_phys_deck_y(&state.physics.loft) &&
           close_to(state.physics.loft.x,12))return WORK_SKY;
        if((state.y==GH_GROUND || state.y==GH_ROOF) && close_to(p->ladder,USE_REACH))return WORK_LADDER;
        if(state.y==GH_ROOF)return close_to(p->tag[0],USE_REACH)?WORK_TAG_A:NONE;
        if(state.y!=GH_GROUND)return NONE;
        if(close_to(GH_WORK_EXIT_X,USE_REACH))return WORK_EXIT;
        if(close_to(GH_WORK_CONTACT_X,USE_REACH))return WORK_CONTACT;
        for(int i=0;i<2;++i)
            if(state.work_hits[i]<p->strength[i] && close_to(p->gate[i],PUNCH_REACH))return WORK_GATE;
        if(close_to(p->tag[1],USE_REACH))return WORK_TAG_B;
        if((p->required&4) && close_to(p->tag[2],USE_REACH))return WORK_TAG_C;
        if(close_to(p->terminal,USE_REACH))return WORK_FINISH;
        return NONE;
    }
    if (state.area == GH_WHARF) {
        if (close_to(GH_WHARF_LADDER,USE_REACH)) return WHARF_LADDER;
        if (state.y==GH_ROOF) {
            if (close_to(GH_CLAPPER_RACK,USE_REACH)) return CLAPPER_RACK;
            if (close_to(GH_FOG_BELL,USE_REACH)) return FOG_BELL;
            return close_to(GH_TAG_A,USE_REACH)?TAG_A:NONE;
        }
        if (state.y==GH_GROUND && close_to(GH_TOWN_WHARF,10)) return TOWN_STOP;
        if (close_to(GH_WHARF_EXIT,USE_REACH)) return WHARF_EXIT;
        if (close_to(GH_FOREMAN,USE_REACH)) return FOREMAN;
        if (close_to(GH_CONTACT_BOARD,USE_REACH)) return CONTACT_BOARD;
        if (state.y==GH_GROUND && close_to(GH_RAFE,26)) return RAFE;
        if (close_to(GH_STORY_GATE,USE_REACH)) return STORY_GATE;
        if (state.story_done==GH_CHAPTERS && close_to(GH_WATCH_BOARD,USE_REACH)) return WATCH_BOARD;
        if (close_to(GH_GATE_A,PUNCH_REACH) && state.wharf_gate_a<GH_WALL_HITS) return GATE_A;
        if (close_to(GH_GATE_B,PUNCH_REACH) && state.wharf_gate_b<GH_WALL_HITS) return GATE_B;
        if (close_to(GH_TAG_B,USE_REACH)) return TAG_B;
        if (close_to(GH_SIGNAL,USE_REACH)) return SIGNAL;
        return NONE;
    }
    if (state.area == GH_BATH) {
        if (state.y != GH_GROUND) return NONE;
        if (close_to(GH_BATH_EXIT, USE_REACH)) return MARKET_DOOR;
        if (close_to(GH_TOWEL, USE_REACH)) return TOWEL;
        if (close_to(GH_BATHER, USE_REACH)) return BATHER;
        if (close_to(GH_BRICKS, PUNCH_REACH) && state.brick_hits < GH_WALL_HITS) return BRICKS;
        if (close_to(GH_VENT, USE_REACH)) return VENT;
        return NONE;
    }

    if(gh_wreck_entrance(&state))return WRECK_RUN;
    if(state.area==GH_MARKET && state.y==GH_GROUND && state.x<19)return WRECK_PICK;
    if (close_to(GH_LADDER, USE_REACH)) return LADDER;
    if (state.y == GH_ROOF) {
        if (close_to(GH_SLING, USE_REACH)) return SLING;
        if (close_to(GH_POT, USE_REACH)) return POT;
        return NONE;
    }

    if (close_to(GH_WHARF_DOOR,USE_REACH)) return WHARF_DOOR;
    if (close_to(GH_STALL_A, USE_REACH)) return EEL_STALL;
    if (close_to(GH_STALL_B, USE_REACH)) return DUMPLING_STALL;
    if (state.y==GH_GROUND && close_to(GH_SILAS,12)) return SILAS;
    if (close_to(GH_STALL_C, USE_REACH)) return BUTCHER_STALL;
    if (close_to(GH_BATH_DOOR, USE_REACH)) return BATH_DOOR;
    if (close_to(GH_SHUTTER, PUNCH_REACH) && state.shutter_hits < GH_WALL_HITS) return SHUTTER;
    return NONE;
}

/* A completed hand-in can lead directly through a district demolition
   stretch. Use always preserves the original story path. */
static int wreck_link_available(void){
    if(!state.grounded || state.y!=GH_GROUND || state.story_done>=GH_CHAPTERS)return 0;
    if(state.area==GH_WHARF)return state.wharf_done && close_to(GH_STORY_GATE,USE_REACH);
    if(state.area!=GH_WORKSITE || !state.work_story || state.work_watch || !state.work_finished)return 0;
    return close_to(state.site.mode==GH_JOB_RETURN?GH_WORK_CONTACT_X:state.site.terminal,USE_REACH);
}

const char *gh_prompt(void)
{
    if(state.area==GH_CAMPAIGN)return gh_campaign_complete()?
        "USE  Return to hub":"USE  Enter mission    PUNCH  Hub";
    if(state.area==GH_WRECK)return wreck_prompt();
    if(state.area==GH_TOWN)return town_prompt();
    if(state.crisis.active){
        if(state.grounded && close_to(gh_crisis_exit(state.site.width),12))
            return "USE  Return to wharf";
        if(state.crisis.stun)return "Recovering - jump over the surge";
        int action=gh_crisis_action(state.work_story,&state.crisis);
        return action==GH_CRISIS_VALVE?"USE  Active valve":
            action==GH_CRISIS_FUSE?"JUMP  Overhead fuse":
            gh_crisis_open(&state.crisis)?"PUNCH  Exposed clamp":"Wait for the clamp to open";
    }
    if(state.duel.active)return "Punch or jump on cue. Use to leave.";
    if(state.board_open)return "L/R browse. Jump district. Jump+R new, Jump+L rewards. Use accept. Punch back.";
    if(state.briefing_ticks)return "Move or press USE to leave briefing";
    if(state.chapter_ticks)return "CHAPTER COMPLETE - MOVE OR USE TO CONTINUE";
    if(wreck_link_available())return "USE  Continue / PUNCH wreck route";
    if(gh_can_slam(&state))return state.slam_active?"Ground slam!":"Hold JUMP + PUNCH to slam";
    if (state.bench_ticks) return "Move or press USE to leave";
    if (state.kiss_ticks) return "Walk to step away";
    if (state.mode == GH_CHARGE)
        return state.charge == MAX_CHARGE ? "Release USE to fly!" : "Hold USE to pull back";
    if (ladder_target) return state.area==GH_WORKSITE?"Worksite ladder":
        state.area==GH_WHARF?"Wharf catwalk ladder":"Kitchen ladder";
    switch (nearby()) {
    case WRECK_RUN:      return "USE  District hub / JUMP+USE arcade";
    case WRECK_PICK:     return "USE  Arcade area selection";
    case EEL_STALL:      return "USE  Eel seller";
    case DUMPLING_STALL: return "USE  Dumpling stall";
    case BUTCHER_STALL:  return "USE  Butcher";
    case BATH_DOOR:      return "USE  After Hours baths";
    case MARKET_DOOR:    return "USE  Midnight market";
    case TOWEL:          return state.bath_bare ? "USE  Put towel on" : "USE  Hang up towel";
    case BATHER:         return invited ? (state.bath_bare?"Sex?  USE to join":"Dance in my lap?  USE to join") : "Kiss me?  USE to kiss";
    case SHUTTER:        return "PUNCH  Buckled shutter";
    case BRICKS:         return "PUNCH  Bricked dumbwaiter";
    case LADDER:         return state.y == GH_ROOF ? "USE  Climb down" : "USE  Climb ladder";
    case SLING:          return "Hold USE at the sling";
    case VENT:           return "USE  Ride the steam";
    case POT:            return state.won ? "USE  Taste again" : "USE  Lift the lid";
    case WHARF_DOOR:     return state.won?"USE  Lantern Wharf":"USE  Wharf gate (locked)";
    case WHARF_EXIT:     return "USE  Return to market";
    case TOWN_STOP:      return "USE  Wharf district routes";
    case FOREMAN:        return "USE  Dock foreman";
    case SILAS:          return "USE  Talk to Silas";
    case RAFE:           return state.duel.best[0]>=GH_DUEL_UNLOCK?
        "USE  Spar / Jump+Use elite":"USE  Spar with Rafe";
    case GATE_A:         return "PUNCH  Jammed freight gate";
    case GATE_B:         return "PUNCH  Rusted flood gate";
    case WHARF_LADDER:   return state.y==GH_ROOF?"USE  Climb down":"USE  Climb catwalk";
    case TAG_A:          return state.wharf_tags&1?"USE  Manifest stamped":"USE  Stamp manifest";
    case TAG_B:          return state.wharf_tags&2?"USE  Cargo seal recovered":"USE  Recover cargo seal";
    case CLAPPER_RACK:   return state.wharf_bell==GH_BELL_MISSING?"USE  Take brass clapper":"USE  Empty parts rack";
    case FOG_BELL:
        if(state.wharf_bell==GH_BELL_MISSING)return "USE  Inspect fog bell";
        return state.wharf_bell==GH_BELL_CARRIED?"USE  Fit brass clapper":"USE  Ring fog bell";
    case SIGNAL:         return state.wharf_done?"USE  Signal lit":"USE  Signal lantern";
    case CONTACT_BOARD:  return state.wharf_done?"USE  Contact directory":"USE  Directory (ferry first)";
    case STORY_GATE:     return state.story_done==GH_CHAPTERS?"USE  Replay finale":state.wharf_done?"USE  Continue campaign":"USE  Ferry gate (locked)";
    case WATCH_BOARD:    return "USE Patrol / Jump+Use medals";
    case WORK_EXIT:      return state.work_watch?"USE Exit / Jump+Use retry":"USE  Return to Lantern Wharf";
    case WORK_CONTACT:
        if(state.work_watch)return "USE Tips / Jump+Use retry";
        if(state.site.mode==GH_JOB_RETURN && (state.work_finished||gh_work_ready(&state)))
            return state.work_finished?"USE  Continue":"USE  Deliver to contact";
        return state.work_story?"USE  Story briefing":"USE  Speak to contact";
    case WORK_LADDER:    return state.y==GH_ROOF?"USE  Climb down":"USE  Climb worksite ladder";
    case WORK_GATE:      return "PUNCH  Jammed gate";
    case WORK_TAG_A:
        if(gh_repair_site(&state))return state.work_tags&1?"USE  Relay online":"USE  Enable roof relay";
        return state.work_tags&1?"USE  Roof tag secured":"USE  Recover roof tag";
    case WORK_TAG_B:
        if(gh_repair_site(&state))return state.work_tags&2?"USE  Output online":"USE  Enable output";
        if(gh_freight_site(&state))return state.work_tags&2?"USE  Crate collected":"USE  Lift supply crate";
        return state.work_tags&2?"USE  Ground tag secured":"USE  Recover ground tag";
    case WORK_TAG_C:
        if(gh_repair_site(&state))return state.work_tags&4?"USE  Main power online":"USE  Restore main power";
        return state.work_tags&4?"USE  Inspection stamped":"USE  Stamp inspection";
    case WORK_SKY:       return state.work_sky?"Cache secured":"USE  Recover sky cache";
    case WORK_FINISH:
        if(state.work_watch)return state.work_finished?"USE Return / Jump+Use replay":"USE Finish / Jump+Use retry";
        return state.work_finished?"USE  Continue":
            state.site.mode==GH_JOB_RETURN?"USE  Check dispatch":"USE  Finish assignment";
    default:
        return gh_can_launch_cargo(&state) &&
            gh_phys_launch_candidate(&state.physics,state.x,state.y,state.facing)>=0?
            "USE + PUNCH  Launch cargo":"";

    }
}

static void visit_stall(enum Interest stall)
{
    static const char *const first[] = {
        "Like it slippery? Baths past dumplings.",
        "Shutter's stuck, sugar. Give it a fist.",
        "My broth boils across the rooftop gap."
    };
    static const char *const again[] = {
        "Like it slippery, handsome?", "Pinch my dumplings gently.", "Take the bone home, darling."
    };
    int index = stall - EEL_STALL;
    int bit = 1 << index;
    say((state.visits & bit) ? again[index] : first[index]);
    state.visits |= bit;
}

/* Each group of eight eligible entries contains one invitation. The first
   taste seeds the draw, so holding Use or revisiting the bench cannot reroll. */
static void choose_bath_visit(void)
{
    invited = 0;
    if (!state.won || state.bench_seen) return;
    if (visit_index == 0) {
        visit_seed = visit_seed * 1664525u + 1013904223u;
        invitation_slot = (int)(visit_seed >> 29);
    }
    invited = visit_index == invitation_slot;
    visit_index = (visit_index + 1) & 7;
}

static void start_work_route(int id,int chapter,int stage,int watch)
{
    state.work_stage=stage;
    state.work_watch=watch;
    if(watch)gh_watch_layout(state.watch_selected,&state.site);
    else if(chapter)gh_story_sector_layout(chapter,state.work_stage,&state.site);
    else gh_job_layout(id,&state.site);
    state.work_id=gh_job_wrap(id);
    state.work_story=chapter;
    state.work_hits[0]=state.work_hits[1]=state.work_tags=state.work_finished=0;
    state.work_bonus=state.work_sky=0;
    state.work_elapsed=state.work_pace=0;
    state.work_par=watch?gh_watch_trial_par(&state.site):chapter?0:gh_job_par_ticks(&state.site);
    enter_street(GH_WORKSITE,GH_WORK_EXIT_X+24);
    /* Two independent optional collapse sites. Vary span placement and
       material without changing the gates, tags or required roof geometry. */
    int shift=4*(state.work_id%3);
    int near_x=state.site.gate[0]+80+shift,far_x=state.site.gate[1]+84+shift;
    int mat=state.site.theme%4;
    gh_phys_frame_init(&state.physics.frame_b,near_x,GH_GROUND,mat);
    gh_phys_frame(&state.physics,far_x,GH_GROUND,(mat+1)%4);
    gh_phys_prop(&state.physics,near_x-8,GH_GROUND,mat);
    gh_phys_prop(&state.physics,near_x+8,GH_GROUND,(mat+1)%4);
    gh_phys_prop(&state.physics,far_x-16,GH_GROUND,(mat+2)%4);
    gh_phys_prop(&state.physics,far_x,GH_GROUND,(mat+3)%4);
    gh_phys_prop(&state.physics,far_x+16,GH_GROUND,mat);
    gh_phys_prop(&state.physics,state.site.width-76,GH_GROUND,(mat+1)%4);
    if(!chapter){
        gh_phys_loft(&state.physics,(mat+2)%4);
        gh_phys_prop(&state.physics,far_x-8,gh_phys_deck_y(&state.physics.frame),(mat+2)%4);
        gh_phys_prop(&state.physics,far_x+8,gh_phys_deck_y(&state.physics.loft),(mat+3)%4);
        /* The existing loading-yard crate supports two additional bodies.
           Story geometry is untouched, and all contact IDs stay stable. */
        gh_phys_stack(&state.physics,5,(mat+2)%4);
        gh_phys_stack(&state.physics,8,(mat+3)%4);
    }
    state.facing=1;
    say(watch?(gh_watch_ordered(state.watch_selected)?"Circuit: light hoops in numbered order.":"Night watch: renew all three signals."):chapter?
        (state.work_stage?gh_sector_intro(chapter,state.work_stage):gh_story_intro(chapter)):
        gh_job_hint(state.site.mode));
}
static void start_work(int id,int chapter)
{
    start_work_route(id,chapter,chapter?state.story_stage:GH_SECTOR_STREET,0);
}
static void start_watch_route(int index)
{
    state.watch_selected=gh_watch_index(index);
    int chapter=gh_watch_chapter(state.watch_selected);
    int id=gh_watch_ordered(state.watch_selected)?gh_watch_job_id(state.watch_selected):
        gh_story_sector_id(chapter,GH_SECTOR_RELAY);
    start_work_route(id,chapter,GH_SECTOR_RELAY,1);
}
static void start_watch(int medals)
{
    unsigned completed=gh_watch_completed_mask(&state);
    int next=medals?gh_watch_medal_next(completed,state.watch_gold,state.watch_selected):
        gh_watch_resume(completed,state.watch_selected);
    if(next<0){say("No cleared patrol needs a gold medal.");return;}
    start_watch_route(next);
}
/* Restart only the current patrol, never the story or a contact job. */
static int watch_retry_interest(enum Interest object){
    return state.area==GH_WORKSITE && state.work_watch &&
        (object==WORK_EXIT || object==WORK_CONTACT || object==WORK_FINISH);
}

static void return_work(void)
{
    int story=state.work_story,watch=state.work_watch;
    enter_street(GH_WHARF,watch?GH_WATCH_BOARD:story?GH_STORY_GATE:GH_CONTACT_BOARD);
    state.work_watch=0;
    state.facing=-1;
    say("Back at Lantern Wharf.");
}

/* Start a narrative resolution only after a real chapter completes.
   No new progression dependency. Direction or a fresh action leaves
   the cinematic and performs the normal requested action. */
static void chapter_resolution(int chapter)
{
    state.chapter_scene=chapter;
    state.chapter_ticks=gh_chapter_duration(chapter);
    state.vx=state.vy=state.walk_distance=0;
}
/* The original relay is the checkpoint. Leaving the arena never loses
   completed campaign sectors, nor consumes a contact assignment. */
static void begin_crisis(void){
    state.crisis=(GhCrisis){0};
    state.crisis.active=1;
    state.crisis_pending=state.work_story;
    state.x=gh_crisis_left(state.site.width)+32;
    state.y=GH_GROUND;state.grounded=1;state.mode=GH_WALK;state.facing=1;
    state.vx=state.vy=state.punch_ticks=state.walk_distance=0;
    state.jump_buffer=state.ledge_grace=0;
    gravity_phase=ladder_target=sling_speed=0;
    gh_r_reset(&state.ragdoll);
    update_camera();
    say(gh_crisis_script(state.work_story)->intro);
}
static void next_story(void)
{
    int chapter=state.story_done+1;
    if(chapter<3)chapter=3;
    if(chapter>GH_CHAPTERS){say("All ten chapters completed!");chapter_resolution(GH_CHAPTERS);return;}
    start_work(gh_story_sector_id(chapter,state.story_stage),chapter);
    if(state.story_stage==GH_SECTOR_RELAY && state.crisis_pending==chapter){
        state.work_tags=state.site.required;
        begin_crisis();
    }
}

static void complete_work(void)
{
    if(state.work_finished) {
        if(state.work_story && !state.work_watch && state.story_done<GH_CHAPTERS)next_story();
        else return_work();
        return;
    }
    if(!gh_work_ready(&state)){
        say(gh_relay_site(&state)?"Jump through all three hoops.":
            gh_repair_site(&state)?"Restore main, roof and output relays.":
            gh_freight_site(&state)?"Secure the roof permit and supply crate.":gh_job_hint(state.site.mode));return;
    }
    if(gh_relay_site(&state) && !state.work_watch &&
       !(state.crises_done&(1u<<(state.work_story-3)))){
        begin_crisis();return;
    }
    state.work_finished=1;
    state.heat.combo=state.heat.timer=0;
    if(state.work_watch){
        int index=state.watch_selected;
        if(index>=0 && index<GH_WATCH_COUNT){
            if(index<GH_WATCH_ORIGINAL)state.watch_done|=(uint8_t)(1u<<index);
            else state.watch_extra_done|=(uint8_t)(1u<<(index-GH_WATCH_ORIGINAL));
        }
        state.work_pace=state.work_par>0 && state.work_elapsed<=state.work_par;
        int personal=0;
        if(index>=0 && index<GH_WATCH_COUNT){
            personal=gh_watch_record(&state.watch_best[index],state.work_elapsed);
            if(state.work_pace)state.watch_gold|=(uint16_t)(1u<<index);
        }
        unsigned completed=gh_watch_completed_mask(&state);
        say(completed==GH_WATCH_ALL?
            (state.work_pace?"All sixteen clear! Gold pace.":"All sixteen patrols complete!"):
            completed==255?"First circuit clear. Ordered patrols await!":
            state.work_pace?(personal?"Gold! New best. Use to return.":"Gold pace! Use to return."):
            personal?"Patrol complete. Best time recorded.":"Patrol complete. Use to return.");
        return;
    }
    if(state.work_story){
        ++state.story_routes_done;
        if(state.work_stage+1<GH_STORY_SECTORS){
            state.story_stage=state.work_stage+1;
            say(state.work_stage==GH_SECTOR_STREET?"Street clear. Next: control room.":
                state.work_stage==GH_SECTOR_REPAIR?"Systems online. Next: freight depot.":
                "Cargo delivered. Next: signal run.");
        }else{
            state.story_stage=0;
            if(state.story_done<state.work_story)state.story_done=state.work_story;
            say(gh_story_finish(state.work_story));
            chapter_resolution(state.work_story);
        }
    }else{
        /* Explicitly bound the index before all contact bitset writes. */
        int id=gh_job_wrap(state.work_id);
        if((unsigned)id>=GH_JOB_COUNT)return;
        if(!gh_contact_done(&state,id)){
            completed_jobs[id>>3]|=(uint8_t)(1u<<(id&7));
            ++state.jobs_completed;
        }
        if(state.work_bonus && !gh_contact_mastered(&state,id)){
            mastered_jobs[id>>3]|=(uint8_t)(1u<<(id&7));
            ++state.jobs_mastered;
        }
        int wreck=gh_wreck_ready(&state);
        if(wreck && !gh_contact_wrecked(&state,id)){
            wrecked_jobs[id>>3]|=(uint8_t)(1u<<(id&7));
            ++state.jobs_wrecked;
        }
        if(state.work_sky && !gh_contact_sky(&state,id)){
            sky_jobs[id>>3]|=(uint8_t)(1u<<(id&7));++state.jobs_sky;
        }
        state.work_pace=state.work_par>0 && state.work_elapsed<=state.work_par;
        if(state.work_pace && !gh_contact_paced(&state,id)){
            pace_jobs[id>>3]|=(uint8_t)(1u<<(id&7));++state.jobs_paced;
        }
        say(state.work_sky?(wreck?"Sky cache + wreck stamp! Use to return.":"Sky cache delivered. Use to return."):
            wreck?(state.work_bonus?"Mastery + wreck stamp! Use to return.":"Wreck stamp earned. Use to return."):
            state.work_bonus?"Mastery earned. Use to return.":
            state.work_pace?"Pace stamp earned. Use to return.":"Assignment complete. Use to return.");
    }
}

static void collect_work_tag(int index)
{
    int bit=1<<index;
    if(state.work_tags&bit){say("Already secured.");return;}
    if(gh_repair_site(&state)){
        if(index==0 && !(state.work_tags&4)){say("Restore main power first.");return;}
        if(index==1 && !(state.work_tags&1)){say("Enable the roof relay first.");return;}
        state.work_tags|=bit;
        if(index==2){state.work_hits[0]=state.site.strength[0];say("Main power on. First gate released.");}
        else if(index==0){state.work_hits[1]=state.site.strength[1];say("Roof relay on. Second gate released.");}
        else say("Output restored. Check the terminal.");
        return;
    }
    if(gh_freight_site(&state) && index==1 && !(state.work_tags&1)){
        say("Secure the roof permit before lifting cargo.");return;
    }
    if((state.site.mode==GH_JOB_ROOF_FIRST && index==1 && !(state.work_tags&1)) ||
       (state.site.mode==GH_JOB_GROUND_FIRST && index==0 && !(state.work_tags&2))){
        say(gh_job_hint(state.site.mode));return;
    }
    state.work_tags|=bit;
    say(gh_freight_site(&state)&&index==1?"Crate loaded. Return to the contact.":
        index==2?"Inspection stamped.":"Cargo tag secured.");
}

static void board_step(unsigned buttons,unsigned pressed)
{
    if(pressed&GH_PUNCH){state.board_open=0;say("Directory closed.");return;}
    int dir=!!(buttons&GH_RIGHT)-!!(buttons&GH_LEFT);
    if((buttons&GH_JUMP)&&dir){
        if(pressed&(GH_JUMP|GH_LEFT|GH_RIGHT)){
            int id=gh_contact_seek(&state,state.job_selected,dir<0);
            if(id>=0){state.job_selected=id;say(dir<0?"Contact with rewards left.":"Next unfinished contact.");}
            else say(dir<0?"No cleared contact has rewards left.":"Every contact is complete.");
        }
        board_dir=dir;board_repeat=0;
        return;
    }
    if(pressed&GH_JUMP)state.job_selected=gh_job_wrap(state.job_selected+GH_JOBS_PER_DISTRICT);
    if(!dir){board_dir=board_repeat=0;}
    else if(dir!=board_dir){
        board_dir=dir;board_repeat=0;
        state.job_selected=gh_job_wrap(state.job_selected+dir);
    }else{
        if(board_repeat<120)++board_repeat;
        if(board_repeat>=12 && (board_repeat%4)==0){
            int step=board_repeat>=120?25:board_repeat>=60?10:1;
            state.job_selected=gh_job_wrap(state.job_selected+dir*step);
            /* Saturated repeat keeps its four-tick rhythm. */
            if(board_repeat==120)board_repeat=116;
        }
    }
    if(pressed&GH_USE)start_work(state.job_selected,0);
}

static void use(void)
{
    enum Interest object = nearby();
    /* On the DS, A is sampled on ARM9 while X arrives through ARM7's
       frame mailbox. A simultaneous Jump+Use can therefore arrive one
       or two simulation ticks apart. Honor the intended arcade shortcut
       during the first 12 pixels of a rising jump at the market door,
       but not ordinary airborne Use or a late jump elsewhere. */
    if(object==NONE && (previous_buttons&GH_JUMP) &&
       state.area==GH_MARKET && state.mode==GH_AIR && !state.grounded &&
       state.vy<0 && state.y>=GH_GROUND-12 && state.y<GH_GROUND &&
       state.x>=19 && state.x<=49)
        object=WRECK_RUN;
    if((previous_buttons&GH_JUMP)&&watch_retry_interest(object)){
        start_watch_route(state.watch_selected);
        say("Patrol restarted. Set a new best!");
        return;
    }
    switch (object) {
    case WRECK_RUN:
        if(previous_buttons&GH_JUMP){state.town.active=0;wreck_begin(clamp(state.wreck.cleared+1,1,GH_WRECK_AREAS),0);}
        else town_enter(state.town.district,GH_TOWN_EXIT,GH_MARKET);
        break;
    case WRECK_PICK:
        state.town.active=0;
        wreck_select(clamp(state.wreck.cleared+1,1,GH_WRECK_AREAS));
        break;
    case EEL_STALL:
    case DUMPLING_STALL:
    case BUTCHER_STALL:
        visit_stall(object);
        break;
    case SILAS:
        if(state.duel.best[1]>=GH_DUEL_UNLOCK)
            say("Silas: The whole wharf knows you. Save me a seat?");
        else if(state.duel.best[0]>=GH_DUEL_UNLOCK)
            say("Silas: Rafe says you're good with your hands. Coffee?");
        else if(state.silas_visits==0)
            say("Silas: You look like trouble. That's a compliment.");
        else if(state.won)
            say("Silas: You survived that kitchen. Drinks on me.");
        else
            say("Silas: Keep that jacket. It suits you.");
        if(state.silas_visits<3)++state.silas_visits;
        break;
    case RAFE:
        gh_duel_start(&state.duel,!!(previous_buttons&GH_JUMP));
        state.x=GH_RAFE+(state.x>GH_RAFE?26:-26);
        state.facing=state.x<GH_RAFE?1:-1;
        state.vx=state.vy=state.walk_distance=state.punch_ticks=0;
        state.jump_buffer=state.ledge_grace=0;
        update_camera();
        say(state.duel.tier?"Rafe: Late shift. Let's see your timing.":
            "Rafe: Eight rounds, handsome. Match my cue.");
        break;
    case BATH_DOOR:
        enter_street(GH_BATH, GH_BATH_EXIT);
        choose_bath_visit();
        state.facing = 1;
        say("Wet footprints stop under the balcony.");
        break;
    case MARKET_DOOR:
        enter_street(GH_MARKET, GH_BATH_DOOR);
        say("Lantern oil, grill smoke, night air.");
        break;
    case TOWEL:
        state.bath_bare = !state.bath_bare;
        say(state.bath_bare ? "Towel on the hook. Steam on bare skin." : "You wrap the warm towel at your hip.");
        break;
    case BATHER:
        state.facing = 1;
        if (invited) {
            invited = 0;
            state.bench_seen = 1;
            state.bench_ticks = GH_BENCH_TOTAL;
            state.vx = 0;
            state.walk_distance = 0;
            state.punch_ticks = 0;
            say("The market noise fades behind you.");
        } else {
            state.x = GH_BATHER - 10;
            state.kiss_ticks = GH_KISS_TICKS;
            say("A thumb under your chin. Salt and steam.");
        }
        break;
    case LADDER:
        ladder_target = state.y == GH_GROUND ? GH_ROOF : GH_GROUND;
        state.x = GH_LADDER;
        state.grounded = 0;
        state.mode = GH_CLIMB;
        break;
    case SLING:
        state.mode = GH_CHARGE;
        state.x = GH_SLING;
        state.vx = 0;
        state.charge = 1;
        state.facing = 1;
        break;
    case VENT:
        state.mode = GH_STEAM;
        state.grounded = 0;
        state.x = GH_VENT;
        state.facing = 1;
        say("Roast drippings hiss on the boiler.");
        break;
    case WHARF_DOOR:
        if(!state.won){say("Find the rooftop stew first.");break;}
        enter_street(GH_WHARF,GH_WHARF_EXIT);state.facing=1;
        say("Lantern Wharf. Find the missing cargo.");
        break;
    case TOWN_STOP:
        town_enter(1,GH_TOWN_EXIT,GH_WHARF);break;
    case WHARF_EXIT:
        if(previous_buttons&GH_JUMP){town_enter(1,GH_TOWN_EXIT,GH_WHARF);break;}
        enter_street(GH_MARKET,GH_WHARF_DOOR);state.facing=-1;
        say("Back under the market lanterns.");
        break;
    case FOREMAN:
        say(state.wharf_done?"The boat is ready. Good work!":"Open both gates. Find both cargo tags.");
        break;
    case WHARF_LADDER:
        ladder_target=state.y==GH_GROUND?GH_ROOF:GH_GROUND;
        state.x=GH_WHARF_LADDER;state.grounded=0;state.mode=GH_CLIMB;
        break;
    case TAG_A:
        say(state.wharf_tags&1?"Manifest already stamped.":"Manifest stamped. One of two tags.");
        state.wharf_tags|=1;break;
    case TAG_B:
        say(state.wharf_tags&2?"Cargo seal already secured.":"Cargo seal recovered. Check the signal.");
        state.wharf_tags|=2;break;
    case CLAPPER_RACK:
        if(state.wharf_bell==GH_BELL_MISSING){
            state.wharf_bell=GH_BELL_CARRIED;
            say("Brass clapper. The bell hangs east.");
        }else say("Only an empty hook left on the rack.");
        break;
    case FOG_BELL:
        if(state.wharf_bell==GH_BELL_MISSING){
            say("No clapper. Try the parts rack out west.");
        }else{
            say(state.wharf_bell==GH_BELL_CARRIED?"Clapper fitted. The fog bell rings!":
                "Across the fog, a trawler answers.");
            state.wharf_bell=GH_BELL_FITTED;
            state.bell_ring_ticks=GH_BELL_RING_TICKS;
        }
        break;
    case SIGNAL:
        if(state.wharf_tags!=3 || state.wharf_gate_a!=GH_WALL_HITS ||
           state.wharf_gate_b!=GH_WALL_HITS){say("Need both cargo tags and both gates.");break;}
        say(state.wharf_done?"The signal is still shining.":"Lantern lit! The night ferry is saved.");
        state.wharf_done=1;
        if(state.story_done<2){state.story_done=2;state.story_routes_done=2;chapter_resolution(2);}
        break;
    case CONTACT_BOARD:
        if(!state.wharf_done){say("Light the ferry signal first.");break;}
        state.board_open=1;state.vx=state.vy=0;state.walk_distance=0;
        board_dir=board_repeat=0;break;
    case STORY_GATE:
        if(!state.wharf_done){say("Finish the wharf chapter first.");break;}
        next_story();break;
    case WATCH_BOARD:
        if(state.story_done==GH_CHAPTERS)start_watch(!!(previous_buttons&GH_JUMP));
        break;
    case WORK_EXIT:
        return_work();break;
    case WORK_CONTACT:
        if(state.work_watch){say(gh_watch_ordered(state.watch_selected)?
            "Follow the numbered signal order.":"Light all three night-watch signals.");break;}
        if(state.site.mode==GH_JOB_RETURN && (gh_work_ready(&state)||state.work_finished))complete_work();
        else if(state.work_story && !state.work_finished){
            state.briefing_ticks=GH_BRIEF_TOTAL;
            state.vx=state.vy=state.walk_distance=0;
            say(gh_brief_context(state.work_story,state.work_stage));
        }else if(gh_relay_site(&state))say("Jump through all three hoops.");
        else if(gh_repair_site(&state))say("Restore main, roof and output relays.");
        else if(gh_freight_site(&state))say("Get the roof permit, then carry the crate.");
        else say(gh_job_hint(state.site.mode));
        break;
    case WORK_LADDER:
        ladder_target=state.y==GH_GROUND?GH_ROOF:GH_GROUND;
        state.x=state.site.ladder;state.grounded=0;state.mode=GH_CLIMB;break;
    case WORK_TAG_A: collect_work_tag(0);break;
    case WORK_TAG_B: collect_work_tag(1);break;
    case WORK_TAG_C: collect_work_tag(2);break;
    case WORK_SKY:
        if(!state.work_finished){state.work_sky=1;say("Sky cache secured. Finish the assignment.");}
        break;
    case WORK_FINISH:
        if(state.site.mode==GH_JOB_RETURN)say("Bring the tags back to your contact.");
        else complete_work();
        break;
    case POT:
        say(state.won ? "Something in the broth licks back." : "You lift the lid. The broth winks.");
        if (!state.won) visit_seed = (uint32_t)(state.frame + 1) * 2654435761u;
        state.won = 1;
        if(state.story_done<1){state.story_done=1;state.story_routes_done=1;chapter_resolution(1);}
        break;
    default:
        break;
    }
}

static void bench_scene(void)
{
    int remaining = --state.bench_ticks;
    state.vx = 0;
    if (remaining < GH_BENCH_CORE && remaining > GH_BENCH_DANCE) {
        state.vx = clamp(GH_BATHER - 10 - state.x, -1, 1);
        state.x += state.vx;
        update_walk_distance();
    } else {
        state.walk_distance = 0;
    }
    switch (remaining) {
    case GH_BENCH_GREETING: say("You came back."); break;
    case GH_BENCH_REPLY: say("You saved me a seat."); break;
    case GH_BENCH_WELCOME: say(state.bath_bare?"Want to have sex?":"Want to stay after closing?"); break;
    case GH_BENCH_SETTLE: say(state.bath_bare?"Yes. Slowly, handsome.":"Yes. Take my hand."); break;
    case GH_BENCH_CORE: say("Here. Let me turn around."); break;
    case GH_BENCH_DANCE: say("A little closer?"); break;
    case GH_BENCH_ROCK:  say("Right there."); break;
    case GH_BENCH_ROCK-76: say("\"Closer,\" he murmurs."); break;
    case GH_BENCH_STEAM: say("Follow my lead."); break;
    case GH_BENCH_STEAM-132: say("Slow down a little."); break;
    case GH_BENCH_STEAM-264: say("Like this? Yes."); break;
    case GH_BENCH_KISS:  say(state.bath_bare?"Stay here a minute.":"Just one more dance."); break;
    case GH_BENCH_PAT:   say("The last train just left."); break;
    case GH_BENCH_STAND: say("We can walk."); break;
    case GH_BENCH_OUTRO: say("Same time tomorrow?"); break;
    case GH_BENCH_RETURN: say("Who said I was leaving?"); break;
    case 0:              say("Warm tile underfoot. The pipes hum."); break;
    default: break;
    }
}

static int wall_x(void)
{
    if(state.area==GH_WORKSITE){
        for(int i=0;i<2;++i)if(state.work_hits[i]<state.site.strength[i])return state.site.gate[i];
        return -1;
    }
    if(state.area==GH_WHARF){
        if(state.wharf_gate_a<GH_WALL_HITS)return GH_GATE_A;
        if(state.wharf_gate_b<GH_WALL_HITS)return GH_GATE_B;
        return -1;
    }
    if (state.area == GH_BATH) return state.brick_hits < GH_WALL_HITS ? GH_BRICKS : -1;
    return state.shutter_hits < GH_WALL_HITS ? GH_SHUTTER : -1;
}

static void punch(void)
{
    int wall = wall_x();
    int *hits, limit=GH_WALL_HITS;
    static const char *const shutters[] = {
        "The shutter bows inward.", "The last rivet squeals.", "The shutter gives. A ladder!"
    };
    static const char *const bricks[] = {
        "Mortar powders your knuckles.", "Hot gravy seeps through the crack.", "Bricks tumble into a dead kitchen."
    };

    static const char *const gates[]={
        "Rust flakes from the hinge.","The warped braces buckle.","The freight passage opens."
    };
    state.punch_ticks = 12;
    if (wall < 0 || state.y <= GH_ROOF || !close_to(wall, PUNCH_REACH) ||
        (wall - state.x) * state.facing <= 0) {
        if(gh_phys_punch_frame(&state.physics,state.x,state.y,GH_GROUND,state.facing))
            say(state.physics.frame.phase==GH_FRAME_TIPPING || state.physics.frame_b.phase==GH_FRAME_TIPPING?
                "The canopy is losing support!":"The upright cracks.");
        else if(gh_phys_punch_prop(&state.physics,state.x,state.y,state.facing))
            say("Loose cargo takes the hit!");
        return;
    }
    if(gh_repair_site(&state)){say("Powered gate. Find its control relay.");return;}
    if(state.area==GH_WORKSITE){
        int i=wall==state.site.gate[0]?0:1;
        hits=&state.work_hits[i];limit=state.site.strength[i];
        say(*hits+1==limit?"The worksite gate opens.":"The worksite gate buckles.");
    }else if(state.area==GH_WHARF){
        hits=wall==GH_GATE_A?&state.wharf_gate_a:&state.wharf_gate_b;
        say(gates[*hits]);
    }else{
        hits=state.area==GH_BATH?&state.brick_hits:&state.shutter_hits;
        say(state.area==GH_BATH?bricks[*hits]:shutters[*hits]);
    }
    ++*hits;
    state.impact_ticks=GH_IMPACT_TICKS;
    state.impact_x=wall;
    state.impact_y=clamp(state.y-22,GH_ROOF+4,GH_GROUND-5);
    state.impact_face=state.facing;
    state.impact_break=*hits==limit;
    int mat=state.area==GH_BATH?GH_MAT_BRICK:
        state.area==GH_WORKSITE?state.site.theme%4:GH_MAT_METAL;
    gh_phys_burst(&state.physics,wall,state.impact_y,state.facing,mat,state.impact_break);
    if(state.area!=GH_BATH)gh_phys_kick(&state.physics,-state.facing,state.impact_break?16:9);
    if(state.area==GH_WORKSITE && state.impact_break)
        gh_r_hit(&state.ragdoll,-state.facing*16,-10);
}

static int on_roof(void)
{
    if(state.area==GH_WORKSITE)return state.x>=state.site.roof_l && state.x<=state.site.roof_r;
    if(state.area==GH_WHARF)return (state.x>=GH_CATWALK_LEFT && state.x<=GH_CATWALK_RIGHT) ||
        close_to(GH_CLAPPER_RACK,GH_DECK_HALF_WIDTH) || close_to(GH_SLING_DECK,GH_DECK_HALF_WIDTH);
    if (state.area == GH_BATH) return state.x >= GALLERY_LEFT && state.x <= GALLERY_RIGHT;
    return gh_market_roof_at(state.x);
}

static int optional_deck(int old_y,int new_y){
    if(state.area!=GH_WORKSITE || state.work_story)return -1;
    const GhFrame *f=gh_phys_deck(&state.physics,state.x*GH_PHYS_Q,
        old_y*GH_PHYS_Q,new_y*GH_PHYS_Q);
    return f?gh_phys_deck_y(f):-1;
}
static int standing_support(void){
    return state.y==GH_GROUND || (state.y==GH_ROOF && on_roof()) ||
        optional_deck(state.y,state.y)==state.y;
}
static void horizontal(int velocity)
{
    int wall = wall_x();
    int width = gh_world_width(&state);
    int next = state.crisis.active?
        clamp(state.x+velocity,gh_crisis_left(width)+8,gh_crisis_right(width)):
        clamp(state.x + velocity, 8, width - 9);
    if (wall >= 0 && state.y > GH_ROOF) {
        if (state.x < wall && next > wall - WALL_CLEARANCE) next = wall - WALL_CLEARANCE;
        if (state.x > wall && next < wall + WALL_CLEARANCE) next = wall + WALL_CLEARANCE;
    }
    state.vx = next - state.x;
    state.x = next;
}

static void touch_down(int y)
{
    int slammed=state.slam_active && state.area==GH_WORKSITE;
    if(slammed){
        int hits=gh_phys_slam(&state.physics,state.x,y,GH_GROUND,state.facing);
        state.slam_active=0;state.slam_ticks=GH_SLAM_FX_TICKS;
        state.slam_x=state.x;state.slam_y=y;
        say(hits?"Ground slam: wreckage everywhere!":"Ground slam!");
    }
    if(state.mode==GH_AIR && state.vy>=8 && state.area!=GH_BATH){
        gh_phys_kick(&state.physics,state.facing,gh_phys_clamp(state.vy,8,18));
        if(state.area==GH_WORKSITE && state.vy>=10)
            gh_r_hit(&state.ragdoll,state.facing*8,16);
        if(!slammed && y==GH_GROUND && gh_phys_stomp_prop(&state.physics,state.x,GH_GROUND,state.facing,state.vy))
            say("Cargo smashed by the landing!");
    }
    state.y = y;
    state.grounded = 1;
    state.mode = GH_WALK;
    state.vy = 0;
    state.vx = 0;
    gravity_phase = 0;
    sling_speed = 0;
    state.ledge_grace = 0;
}

static void ride(void)
{
    if (ladder_target) {
        int remaining = ladder_target - state.y;
        state.vx = 0;
        state.vy = clamp(remaining, -2, 2);
        state.y += state.vy;
        if (state.y == ladder_target) {
            touch_down(ladder_target);
            ladder_target = 0;
        }
        return;
    }

    state.vx = clamp(GH_BALCONY - state.x, 0, 2);
    state.vy = clamp(GH_ROOF - state.y, -2, 0);
    state.x += state.vx;
    state.y += state.vy;
    if (state.x == GH_BALCONY && state.y == GH_ROOF) {
        touch_down(GH_ROOF);
        state.bath_complete = 1;
        say("Over the tiles. Left to the market.");
    }
}

static void move_actor(int direction, int jump)
{
    int old_y = state.y;
    horizontal(sling_speed ? sling_speed + direction :
        direction * (gh_carrying_crate(&state)?1:WALK_SPEED));
    if (jump && !sling_speed) state.jump_buffer = JUMP_BUFFER_TICKS;
    /* A fresh press shortly before landing survives until the next grounded
       tick; a short roof-edge grace window allows one late takeoff. */
    if (state.jump_buffer && (state.grounded || state.ledge_grace) && !sling_speed) {
        state.jump_buffer = state.ledge_grace = 0;
        state.vy = gh_carrying_crate(&state)?-4:-6;
        state.walk_distance = 0;
        state.mode = GH_AIR;
        state.grounded = 0;
        gravity_phase = 0;
    } else if (state.grounded) {
        if (standing_support()) {
            state.ledge_grace = 0;
            state.jump_buffer = 0;
            update_walk_distance();
            return;
        }
        state.walk_distance = 0;
        state.mode = GH_AIR;
        state.grounded = 0;
        state.ledge_grace = LEDGE_GRACE_TICKS;
        gravity_phase = 0;
    }
    if (state.jump_buffer > 0) --state.jump_buffer;
    if (state.ledge_grace > 0) --state.ledge_grace;
    state.y += state.vy;
    gh_gravity_tick(&state.vy,&gravity_phase);
    if (state.vy < 0) return;
    int deck=optional_deck(old_y,state.y);
    int roof=old_y<=GH_ROOF && state.y>=GH_ROOF && on_roof();
    if(roof && (deck<0 || GH_ROOF<deck))touch_down(GH_ROOF);
    else if(deck>=0)touch_down(deck);
    else if (state.y >= GH_GROUND) {
        if (sling_speed) say("Short of the roof. Try a deeper pull.");
        touch_down(GH_GROUND);
    }
}

/* These aerial pickups use the true simulation foot position, not the
   rendered frame or an RNG draw. No collision is added to normal jobs. */
static void signal_pickups(void)
{
    if(state.area!=GH_WORKSITE || state.work_finished || state.grounded ||
       state.mode!=GH_AIR)return;
    if(gh_relay_site(&state)){
        for(int i=0;i<3;++i){
            int bit=1<<i;
            if(!(state.work_tags&bit) && close_to(state.site.tag[i],9) &&
               state.y<=GH_GROUND-gh_site_signal_height(&state,i)){
                if(state.work_watch && !gh_watch_signal_open(state.watch_selected,state.work_tags,i)){
                    /* Inactive hoops remain visible but never register out of order. */
                    continue;
                }
                state.work_tags|=bit;
                say(state.work_tags==7?"All signals lit. Reach the terminal.":"Signal registered!");
            }
        }
    }else if(!state.work_story && !state.work_bonus &&
             close_to(gh_bonus_x(&state.site),9) &&
             state.y<=GH_GROUND-gh_bonus_height(&state.site)){
        state.work_bonus=1;
        say("Bonus seal! Finish to earn mastery.");
    }
}

/* Live movement and jump physics are shared with the campaign. A surge
   is a recoverable stagger, never a death, inventory loss or route reset.
   Only the highlighted node can advance the current authored phase. */
static void crisis_step(unsigned pressed,int direction){
    GhCrisis *c=&state.crisis;
    int chapter=state.work_story,width=state.site.width;
    if((pressed&GH_USE) && state.grounded && close_to(gh_crisis_exit(width),12)){
        return_work();return;
    }
    int old_x=state.x,old_y=state.y;
    c->tick=(c->tick+1)%GH_CRISIS_CLOCK;
    if(c->stun>0){--c->stun;direction=0;pressed=0;}
    if(direction)state.facing=direction;
    move_actor(direction,!!(pressed&GH_JUMP));
    int wave=gh_crisis_wave_x(width,chapter,c);
    if(wave>=0 && !c->stun && state.y>GH_GROUND-17 && close_to(wave,12)){
        c->stun=GH_CRISIS_STUN;
        if(c->faults<999)++c->faults;
        gh_r_hit(&state.ragdoll,state.facing*12,-8);
        say("Surge! Jump above the bright floor wave.");
    }
    if(!c->stun){
        int action=gh_crisis_action(chapter,c);
        int target=gh_crisis_node_x(width,chapter,c->phase,c->node);
        int hit=0;
        if(pressed&GH_PUNCH)state.punch_ticks=12;
        if(action==GH_CRISIS_VALVE)
            hit=state.grounded && close_to(target,15) && (pressed&GH_USE);
        else if(action==GH_CRISIS_FUSE)
            hit=!state.grounded && state.y<=GH_GROUND-gh_crisis_fuse_height(chapter,c->phase,c->node) && close_to(target,10);
        else if((pressed&GH_PUNCH) && close_to(target,26) && state.y>GH_GROUND-30 &&
                (target-state.x)*state.facing>0){
            hit=gh_crisis_open(c);
            if(!hit)say("Shield closed. Wait for the green clamp.");
        }
        if(hit){
            int phase=c->phase;
            if(gh_crisis_advance(c)){
                unsigned bit=1u<<(chapter-3);
                state.crises_done|=(uint8_t)bit;
                if(!c->faults)state.crises_clean|=(uint8_t)bit;
                state.crisis_pending=0;
                state.x=state.site.terminal;state.y=GH_GROUND;
                state.grounded=1;state.mode=GH_WALK;
                state.vx=state.vy=state.punch_ticks=state.walk_distance=0;
                state.jump_buffer=state.ledge_grace=0;
                gravity_phase=0;gh_r_reset(&state.ragdoll);
                update_camera();complete_work();return;
            }
            say(phase!=c->phase?gh_crisis_script(chapter)->phase[c->phase]:
                action==GH_CRISIS_STRIKE?"Clamp broken. Next target.":
                action==GH_CRISIS_FUSE?"Fuse secured. Next target.":"Valve balanced. Next target.");
        }
    }
    gh_r_tick(&state.ragdoll,clamp(state.x-old_x,-6,6),
              clamp(state.y-old_y,-12,12),state.grounded?0:GH_GROUND-state.y);
    update_camera();
}

void gh_step(unsigned buttons)
{
    unsigned pressed = buttons & ~previous_buttons;
    int direction = !!(buttons & GH_RIGHT) - !!(buttons & GH_LEFT);
    int was_charging = state.mode == GH_CHARGE;
    int old_x=state.x,old_y=state.y,old_area=state.area;
    previous_buttons = buttons;
    if (pressed & GH_RESTART) {
        if(state.campaign.active){
            gh_campaign_resume();previous_buttons=buttons;return;
        }
        GhCampaign campaign=state.campaign;
        if(profile_restart){
            uint8_t progress[GH_PROFILE_BYTES];
            gh_profile_encode(progress);gh_init();
            (void)gh_profile_restore(progress,sizeof progress,0);
            gh_profile_keep_on_restart();
        }else gh_init();
        state.campaign=campaign;
        previous_buttons = buttons;
        return;
    }

    state.frame = (state.frame + 1) & 0x7fff;
    if (state.message_ticks > 0 && --state.message_ticks == 0) state.message = "";
    if (state.punch_ticks > 0) --state.punch_ticks;
    if (state.impact_ticks > 0) --state.impact_ticks;
    if (state.bell_ring_ticks > 0) --state.bell_ring_ticks;
    if(state.slam_ticks>0)--state.slam_ticks;
    if(state.area==GH_CAMPAIGN){
        if(pressed&GH_PUNCH)gh_campaign_suspend();
        else if((pressed&GH_USE)&&gh_campaign_complete())gh_campaign_suspend();
        else if((pressed&GH_USE)&&gh_campaign_level())gh_campaign_resume();
        return;
    }
    if(state.area==GH_WRECK){wreck_step(buttons,pressed,direction);return;}
    if(state.area==GH_TOWN){town_step(buttons,pressed,direction);return;}
    if(state.crisis.active){crisis_step(pressed,direction);return;}
    if(state.duel.active){
        if(pressed&GH_USE){
            gh_duel_cancel(&state.duel);
            say("Rafe: No pressure. Come back anytime.");
        }else{
            unsigned action=(pressed&GH_PUNCH?GH_DUEL_STRIKE:0)|
                            (pressed&GH_JUMP?GH_DUEL_DODGE:0);
            if(action==GH_DUEL_STRIKE && !state.duel.judged)state.punch_ticks=12;
            if(gh_duel_step(&state.duel,action)){
                say(state.duel.score==GH_DUEL_ROUNDS?
                    "Rafe: Perfect. You've got my attention.":
                    state.duel.score>=GH_DUEL_UNLOCK?
                    (state.duel.tier?"Rafe: That's some serious style.":"Rafe: Nice work. Jump+Use for elite sparring."):
                    "Rafe: Good effort. Let's go again sometime.");
            }
        }
        return;
    }
    if(state.board_open){board_step(buttons,pressed);return;}
    if(state.chapter_ticks){
        if(direction || (pressed&(GH_USE|GH_JUMP|GH_PUNCH))){
            /* The chapter is already credited. A new Use at its hand-in
               point continues normally, avoiding an extra required tap. */
            state.chapter_ticks=state.chapter_scene=0;
        }else{
            if(--state.chapter_ticks==0){
                state.chapters_watched|=(uint16_t)(1u<<(state.chapter_scene-1));
                state.chapter_scene=0;
            }
            return;
        }
    }
    if(state.briefing_ticks){
        /* Direction cancels and resumes movement on this same tick.
           A fresh action only dismisses; it cannot also punch or jump. */
        if(direction || (pressed&(GH_USE|GH_PUNCH|GH_JUMP))){
            state.briefing_ticks=0;
            pressed&=~(GH_USE|GH_PUNCH|GH_JUMP);
            say(gh_brief_plan(state.work_stage,state.site.mode));
        }else{
            --state.briefing_ticks;
            if(!state.briefing_ticks){
                state.briefings_seen|=gh_brief_bit(state.work_story,state.work_stage);
                say(gh_brief_plan(state.work_stage,state.site.mode));
            }else if(state.briefing_ticks==2*GH_BRIEF_BEAT)
                say(gh_brief_plan(state.work_stage,state.site.mode));
            else if(state.briefing_ticks==GH_BRIEF_BEAT)
                say(gh_brief_finish(state.work_stage,state.site.mode));
            return;
        }
    }
    if((pressed&GH_PUNCH) && !(buttons&(GH_JUMP|GH_USE)) && wreck_link_available()){
        /* Tie story jobs to the location and purpose of the sector. */
        int district=state.area==GH_WHARF?1:clamp(state.work_story-1,0,9);
        int family=state.area==GH_WHARF?GH_TOWN_FREIGHT:clamp(state.work_stage+1,1,4);
        int route=district*GH_TOWN_STREETS+family,job=gh_town_next(&state.town,route);
        state.town.active=1;state.town.route=route;state.town.district=route/5;state.town.origin=GH_WHARF;
        wreck_begin(job?job:gh_town_first(route),0);
        state.wreck.link=1;
        return;
    }
    if (state.bench_ticks) {
        if (!(pressed & (GH_LEFT | GH_RIGHT | GH_USE | GH_PUNCH | GH_JUMP))) {
            bench_scene();
            update_camera();
            return;
        }
        state.bench_ticks = 0;
        state.walk_distance = 0;
        state.jump_buffer = state.ledge_grace = 0;
        state.vx = state.vy = state.punch_ticks = 0;
        /* A fresh movement direction resumes walking immediately; an action
           used to dismiss the scene must not punch, jump, or accept again. */
        pressed &= ~(GH_USE | GH_PUNCH | GH_JUMP);
        say("You stand and stretch your legs.");
    }
    if (state.kiss_ticks > 0) {
        if (direction || (pressed & (GH_PUNCH | GH_JUMP))) state.kiss_ticks = 0;
        else --state.kiss_ticks;
    }
    /* Contact clocks retain their original one-tick-past-par saturation.
       Patrol clocks continue so a late completion can set a personal best. */
    if(state.area==GH_WORKSITE && !state.work_finished && state.work_par>0){
        if(state.work_watch)state.work_elapsed=gh_watch_time_tick(state.work_elapsed);
        else if(!state.work_story && state.work_elapsed<=state.work_par)++state.work_elapsed;
    }
    if (!ladder_target && state.mode != GH_STEAM && !was_charging) {
        if (direction) state.facing = direction;
        if(pressed&GH_PUNCH){
            if((buttons&GH_JUMP) && gh_can_slam(&state)){
                if(!state.slam_active){
                    state.slam_active=1;
                    state.vy=state.vy<GH_SLAM_SPEED?GH_SLAM_SPEED:state.vy;
                    state.jump_buffer=state.ledge_grace=state.punch_ticks=0;
                    gravity_phase=0;
                    gh_r_hit(&state.ragdoll,state.facing*5,12);
                }
            }else if((buttons&GH_USE) && gh_can_launch_cargo(&state) &&
                     gh_phys_launch_prop(&state.physics,state.x,state.y,state.facing)){
                state.punch_ticks=12;
                pressed&=~GH_USE;
                say("Cargo launched! Aim for the supports.");
            }else if(!state.slam_active)punch();
        }
        if ((pressed & GH_USE) && !state.kiss_ticks){
            enum Interest object=nearby();
            int watch_shortcut=(buttons&GH_JUMP)&&(object==WATCH_BOARD||watch_retry_interest(object));
            use();
            if(watch_shortcut)pressed&=~GH_JUMP;
        }
    }
    if(state.area==GH_WRECK || state.area==GH_TOWN || state.board_open || state.briefing_ticks || state.chapter_ticks || state.duel.active || state.crisis.active)return;

    if (ladder_target || state.mode == GH_STEAM) {
        state.jump_buffer = state.ledge_grace = 0;
        ride();
    } else if (state.mode == GH_CHARGE) {
        state.jump_buffer = state.ledge_grace = 0;
        if (buttons & GH_USE) {
            if (was_charging && state.charge < MAX_CHARGE) ++state.charge;
        } else {
            sling_speed = gh_launch_speed(state.charge);
            state.vy = -sling_speed;
            state.charge = 0;
            state.grounded = 0;
            state.mode = GH_AIR;
            gravity_phase = 0;
            move_actor(direction, 0);
        }
    } else if (!state.bench_ticks) {
        move_actor(direction, state.slam_active?0:pressed & GH_JUMP);
    }
    signal_pickups();
    /* Use the same roof and intact gate geometry as the live actor. */
    if(state.physics.active){
        int l=1,r=0;
        if(state.area==GH_WORKSITE){l=state.site.roof_l;r=state.site.roof_r;}
        else if(state.area==GH_WHARF){l=GH_CATWALK_LEFT;r=GH_CATWALK_RIGHT;}
        else if(state.area==GH_BATH){l=GALLERY_LEFT;r=GALLERY_RIGHT;}
        else if(state.area==GH_MARKET){
            /* Market impacts occur at the shutter, below the kitchen roof. */
            l=GH_TAKEOFF_LEFT;r=GH_TAKEOFF_RIGHT;
        }
        gh_phys_tick(&state.physics,gh_world_width(&state),GH_GROUND,GH_ROOF,l,r,wall_x());
        if(state.area==GH_WORKSITE && !state.work_finished){
            if(gh_r_cargo_contact(&state.ragdoll,&state.physics,state.x,state.y))
                say("Moving cargo clips you!");
            else if(gh_r_beam_contact(&state.ragdoll,&state.physics.frame,state.x,state.y) ||
                    gh_r_beam_contact(&state.ragdoll,&state.physics.frame_b,state.x,state.y) ||
                    gh_r_beam_contact(&state.ragdoll,&state.physics.loft,state.x,state.y))
                say("Watch the falling span!");
        }
    }
    if(state.area==GH_WORKSITE){
        if(!state.work_finished){
            gh_heat_step(&state.heat,gh_phys_destroyed(&state.physics),
                gh_phys_ruins(&state.physics)+(state.physics.loft.phase==GH_FRAME_RUIN));
            if(state.heat.score>state.best_heat)state.best_heat=state.heat.score;
        }
        int dx=old_area==state.area?state.x-old_x:0;
        int dy=old_area==state.area?state.y-old_y:0;
        gh_r_tick(&state.ragdoll,clamp(dx,-6,6),clamp(dy,-12,12),state.grounded?0:GH_GROUND-state.y);
    }
    update_camera();
}
