#ifndef GH_DC_PROFILE_SAVE_H
#define GH_DC_PROFILE_SAVE_H
#include "../handheld/native_profile.h"
#if defined(__sh__) && !defined(GH_PROFILE_NO_STORAGE) && !defined(GH_CAMPAIGN_NO_STORAGE)
#include "campaign_save.h"
static GhProfileStore gh_profile_vmu_store;
static const char *const gh_profile_vmu_names[2]={"GHPROF_A","GHPROF_B"};
static inline int gh_profile_vmu_read(void *context,int slot,uint8_t out[GH_PROFILE_RECORD_BYTES]){
    (void)context;if(slot<0||slot>1)return -1;
    maple_device_t *device=gh_campaign_vmu_device();if(!device)return -1;
    void *block=NULL;int size=0;
    int result=vmufs_read(device,gh_profile_vmu_names[slot],&block,&size);
    if(result<0)return result==-2?0:-1;
    if(!block)return -1;
    int count=GH_PROFILE_RECORD_BYTES+1;
    if(size==GH_PROFILE_RECORD_BYTES){memcpy(out,block,GH_PROFILE_RECORD_BYTES);count=GH_PROFILE_RECORD_BYTES;}
    free(block);return count;
}
static inline int gh_profile_vmu_write(void *context,int slot,const uint8_t data[GH_PROFILE_RECORD_BYTES],int begin){
    (void)context;(void)begin;if(slot<0||slot>1)return -1;
    maple_device_t *device=gh_campaign_vmu_device();if(!device)return -1;
    return vmufs_write(device,gh_profile_vmu_names[slot],(void *)data,GH_PROFILE_RECORD_BYTES,VMUFS_OVERWRITE)==0?1:-1;
}
static inline void gh_profile_storage_init(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    gh_profile_store_open(&gh_profile_vmu_store,(GhProfileStoreIO){NULL,gh_profile_vmu_read,gh_profile_vmu_write},options);
}
static inline void gh_profile_storage_poll(const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){gh_profile_store_poll(&gh_profile_vmu_store,options);}
static inline void gh_profile_storage_retry(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){gh_profile_store_retry(&gh_profile_vmu_store,options);}
static inline int gh_profile_storage_status(void){return gh_profile_vmu_store.status;}
static inline int gh_profile_storage_did_io(void){return gh_profile_store_take_io(&gh_profile_vmu_store);}
#else
static inline void gh_profile_storage_init(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline void gh_profile_storage_poll(const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline void gh_profile_storage_retry(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline int gh_profile_storage_status(void){return GH_PROFILE_MEMORY;}
static inline int gh_profile_storage_did_io(void){return 0;}
#endif
#endif
