#include "market.h"

/* Expose area and dialogue to assistive technology without coupling the
   browser UI to the C struct's memory layout. */
const char *gh_caption(void) {
    const GhState *state = gh_state();
    return state->message_ticks > 0 ? state->message : 0;
}

int gh_area(void) {
    return gh_state()->area;
}
