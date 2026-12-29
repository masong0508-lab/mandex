#include "market.h"

/* Expose area and dialogue to assistive technology without coupling the
   browser UI to the C struct's memory layout. */
const char *gh_caption(void) {
    const GhState *state = gh_state();
    static char contact[32];
    if(state->board_open){
        gh_contact_name(state->job_selected,contact);
        return contact;
    }
    if(state->chapter_ticks)return gh_chapter_beat(state->chapter_scene,
        gh_chapter_beat_index(state->chapter_scene,state->chapter_ticks)).line;
    return state->message_ticks > 0 ? state->message : 0;
}

int gh_area(void) {
    return gh_state()->area;
}

int gh_board_selection(void) {
    const GhState *state=gh_state();
    return state->board_open?state->job_selected:-1;
}

const char *gh_location_name(void) {
    const GhState *s = gh_state();
    if (s->board_open) return "Contact directory";
    if (s->area == GH_CAMPAIGN) return gh_campaign_title();
    if (s->area == GH_TOWN) return gh_chapter_name(s->town.district+1);
    if (s->area == GH_WRECK) return s->town.active?gh_town_name(s->town.route):gh_chapter_name(s->wreck.theme + 1);
    if (s->area == GH_WORKSITE) return gh_chapter_name(s->site.theme + 1);
    if (s->area == GH_WHARF) return "Lantern Wharf";
    if (s->area == GH_BATH) return "After Hours bathhouse";
    return "Midnight Market";
}

/* The browser mirrors the same proximity and charge tests as the game.
   No position thresholds, struct offsets or translated prompt parsing in JS. */
int gh_wreck_controls(void) {
    const GhState *s = gh_state();
    if (s->area != GH_WRECK) return gh_wreck_entrance(s) ? 1 : 0;
    if (s->wreck.selecting) return 6;
    if (s->wreck.delivered) return 7;
    if (s->wreck.tension >= GH_WINCH_PULL) return s->wreck.lob ? 9 : 8;
    if (s->mode == GH_CHARGE) return s->charge >= GH_MAX_CHARGE ? 4 : 3;
    if (s->mode == GH_AIR) return 5;
    return gh_wreck_pad(s) >= 0 ? 2 : 0;
}

/* The browser's ruler follows the player on the street and the selected
   record while the directory is open. Both ranges include their endpoints. */
int gh_route_percent(void) {
    const GhState *s = gh_state();
    if (s->board_open) return s->job_selected * 100 / (GH_JOB_COUNT - 1);
    if (s->area == GH_WRECK && s->wreck.selecting)
        return (s->wreck.number - 1) * 100 / (GH_WRECK_AREAS - 1);
    if (s->area == GH_WRECK){
        int local=gh_phys_clamp((s->x-GH_WRECK_ARCH)*100/(s->wreck.gate-GH_WRECK_ARCH),0,100);
        return s->wreck.sections>0?(s->wreck.section*100+local)/s->wreck.sections:local;
    }
    return s->x * 100 / (gh_world_width(s) - 1);
}

int gh_story_yard_dispatch(void){return gh_story_yard_job(gh_state());}

/* The browser copies one bounded checkpoint through Wasm-owned memory;
   callers never need GhState offsets or an allocator. */
uint8_t *gh_campaign_save_buffer(void){
    static uint8_t bytes[GH_CAMPAIGN_SAVE_BYTES];
    return bytes;
}

uint8_t *gh_profile_save_buffer(void){
    static uint8_t bytes[GH_PROFILE_BYTES];
    return bytes;
}
int gh_profile_save_size(void){return GH_PROFILE_BYTES;}
int gh_profile_key_size(void){return GH_PROFILE_META_BYTES;}
