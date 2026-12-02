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
    if (s->area == GH_WORKSITE) return gh_chapter_name(s->site.theme + 1);
    if (s->area == GH_WHARF) return "Lantern Wharf";
    if (s->area == GH_BATH) return "After Hours bathhouse";
    return "Midnight Market";
}

/* The browser's ruler follows the player on the street and the selected
   record while the directory is open. Both ranges include their endpoints. */
int gh_route_percent(void) {
    const GhState *s = gh_state();
    if (s->board_open) return s->job_selected * 100 / (GH_JOB_COUNT - 1);
    return s->x * 100 / (gh_world_width(s) - 1);
}
