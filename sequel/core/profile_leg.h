#ifndef GH_PROFILE_LEG_H
#define GH_PROFILE_LEG_H

/* Covered standing/travel pose only. Scanlines share the same knee center,
   taper from seven to four pixels, and overlap the costume and shoe. */
typedef struct { int left, width; } GhLegSpan;
static inline GhLegSpan gh_leg_span(int hip, int knee, int ankle, int top, int middle, int bottom, int row) {
    int upper = row <= middle;
    int from = upper ? hip : knee, to = upper ? knee : ankle;
    int n = upper ? middle-top : bottom-middle;
    int t = row-(upper ? top : middle);
    int d = (to-from)*t;
    int center = from+(d+(d<0?-n/2:n/2))/n;
    int width = upper ? 7-2*t/n : 5-t/n;
    GhLegSpan s = {center-width/2,width};
    return s;
}
#endif
