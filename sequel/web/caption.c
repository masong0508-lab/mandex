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
    return state->message_ticks > 0 ? state->message : 0;
}

int gh_area(void) {
    return gh_state()->area;
}

int gh_board_selection(void) {
    const GhState *state=gh_state();
    return state->board_open?state->job_selected:-1;
}
