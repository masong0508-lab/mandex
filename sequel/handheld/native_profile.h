#ifndef GH_NATIVE_PROFILE_H
#define GH_NATIVE_PROFILE_H
#include "../core/profile_storage.h"
#include "../dreamcast/yard.h"
static inline void gh_native_options(Yard *y,int muted,unsigned scale,uint8_t out[GH_PROFILE_OPTIONS_BYTES]){
    yp_defaults(y);memset(out,0,GH_PROFILE_OPTIONS_BYTES);
    out[0]=(uint8_t)y->settings;
    for(int i=0;i<6;i++)out[1+i]=(uint8_t)yp_value(y,i);
    out[7]=(uint8_t)y->cleared;out[8]=(uint8_t)!!muted;out[9]=(uint8_t)scale;
}
static inline void gh_native_apply(Yard *y,const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    y->settings=options[0];
    for(int i=0;i<6;i++)yp_configure(y,i,options[1+i]);
    y->cleared|=options[7];if(y->cleared||y->campaignKit)y->unlocked=1;
}
static inline int gh_native_save_status(int campaign,int profile){
    if(campaign==GH_CAMPAIGN_SAVE_FAILED||profile==GH_PROFILE_FAILED||profile==GH_PROFILE_CAPACITY)
        return GH_CAMPAIGN_SAVE_FAILED;
    if(profile==GH_PROFILE_SAVING)return GH_PROFILE_SAVING;
    return campaign==GH_CAMPAIGN_SAVED&&profile==GH_PROFILE_SAVED?GH_CAMPAIGN_SAVED:GH_CAMPAIGN_MEMORY;
}
static inline const char *gh_native_profile_label(int status){
    return status==GH_PROFILE_CAPACITY?"PROFILE NEEDS 8 KIB SAVE":
        status==GH_PROFILE_FAILED?"PROFILE NOT SAVED - RETRY IN HUB":
        status==GH_PROFILE_SAVING?"SAVING - KEEP POWER ON":
        status==GH_PROFILE_SAVED?"PROFILE AND OPTIONS SAVED":"PROFILE CHANGES SAVE AUTOMATICALLY";
}
#endif
