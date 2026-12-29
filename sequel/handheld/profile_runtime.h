#ifndef GH_HANDHELD_PROFILE_RUNTIME_H
#define GH_HANDHELD_PROFILE_RUNTIME_H
/* Include after a platform's campaign_save.h and profile_save.h. */
static inline void ghh_storage_init(GhHandheld *h){
    uint8_t options[GH_PROFILE_OPTIONS_BYTES];
    gh_campaign_storage_init();gh_native_options(&h->yard,h->muted,0,options);
    gh_profile_storage_init(options);gh_native_apply(&h->yard,options);h->muted=options[8];
    h->yard.profileSave=gh_profile_storage_status();
    (void)gh_campaign_storage_did_io();(void)gh_profile_storage_did_io();
}
static inline int ghh_storage_poll(GhHandheld *h){
    uint8_t options[GH_PROFILE_OPTIONS_BYTES];
    gh_native_options(&h->yard,h->muted,0,options);
    int retry=h->yard.request==5;
    if(retry){
        h->yard.request=0;gh_campaign_storage_retry();gh_profile_storage_retry(options);
        gh_native_apply(&h->yard,options);h->muted=options[8];h->dirty=1;
    }
    gh_campaign_storage_poll();
    /* Retry already services the first page. Keep one profile page per
       input poll even on this explicit recovery action. */
    if(!retry)gh_profile_storage_poll(options);
    int profile=gh_profile_storage_status();
    if(h->yard.profileSave!=profile){h->yard.profileSave=profile;h->dirty=1;}
    /* Evaluate both: one completed save must not hide another's I/O. */
    return gh_campaign_storage_did_io()|gh_profile_storage_did_io();
}
#endif
