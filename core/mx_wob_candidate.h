#ifndef MX_WOB_CANDIDATE_H
#define MX_WOB_CANDIDATE_H
#include <stdint.h>
/* A cold cell with no hot neighbor cannot enter the spring list.
 * Empty cells may have stale hot bytes, so this is only a prefilter:
 * the caller still checks the original material and fracture links.
 * Caller indexes a non-floor row; the following row is always allocated.
 * The horizontal boundary checks also avoid false row-wrap candidates. */
static inline int mx_wob_candidate(const uint8_t *hot,int i,int x,int y,int cols){
  return hot[i] || hot[i+cols] ||
         (x+1<cols && hot[i+1]) || (x>0 && hot[i-1]) ||
         (y>0 && hot[i-cols]);
}
#endif
