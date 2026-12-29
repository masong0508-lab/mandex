#ifndef GH_PROFILE_H
#define GH_PROFILE_H
#include <stdint.h>

/* Legacy story, all five 5,000-contact ledgers, and optional records.
   This is independent of the existing required-campaign checkpoint.
   Transient actor, physics and current encounter data are never saved. */
enum { GH_PROFILE_META_BYTES=144, GH_PROFILE_CONTACT_BYTES=3125,
       GH_PROFILE_BYTES=GH_PROFILE_META_BYTES+GH_PROFILE_CONTACT_BYTES+4 };
enum { GH_PROFILE_MEMORY, GH_PROFILE_SAVED, GH_PROFILE_FAILED,
       GH_PROFILE_SAVING, GH_PROFILE_CAPACITY };
void gh_profile_key(uint8_t out[GH_PROFILE_META_BYTES]);
void gh_profile_encode(uint8_t out[GH_PROFILE_BYTES]);
int gh_profile_valid(const uint8_t *data,int size);
/* Merge earned progress monotonically. Preserve changed local crowd
   preferences during explicit recovery from previously unread media. */
int gh_profile_restore(const uint8_t *data,int size,int keep_preferences);
/* Native adapters opt into keeping durable progress on Restart Scene.
   gh_init remains a genuinely fresh game for browser/tests/new sessions. */
void gh_profile_keep_on_restart(void);
#endif
