#ifndef GH_DC_CAMPAIGN_SAVE_H
#define GH_DC_CAMPAIGN_SAVE_H

/* Include after <kos.h> (which includes dc/vmufs.h), as the shipping
   adapter does. Host peripheral tests supply the same public SDK API. */
#if defined(__sh__) && !defined(GH_CAMPAIGN_NO_STORAGE)
#include "../core/campaign_storage.h"
#include <stdlib.h>
enum { GH_CAMPAIGN_VMU_BYTES=512 };
static const char *const gh_campaign_vmu_names[2]={
    "GHCAMP_A","GHCAMP_B"
};
static GhCampaignStore gh_campaign_vmu_store;
static inline maple_device_t *gh_campaign_vmu_device(void){
    maple_device_t *device=maple_enum_dev(0,1);
    return device&&(device->info.functions&MAPLE_FUNC_MEMCARD)?device:NULL;
}
static inline int gh_campaign_vmu_read(void *context,int slot,uint8_t out[GH_CAMPAIGN_RECORD_BYTES]){
    (void)context;
    if(slot<0||slot>1)return -1;
    maple_device_t *device=gh_campaign_vmu_device();
    if(!device)return -1;
    void *block=NULL;int size=0;
    int result=vmufs_read(device,gh_campaign_vmu_names[slot],&block,&size);
    /* fs_open loses these distinctions and can leave stale errno. The
       direct API reserves -2 for a confirmed absent filename; setup/read
       errors leave the slot unknown and therefore forbid replacement. */
    if(result<0)return result==-2?0:-1;
    if(!block)return -1;
    int count=GH_CAMPAIGN_RECORD_BYTES+1; /* known invalid file length */
    if(size==GH_CAMPAIGN_VMU_BYTES){
        memcpy(out,block,GH_CAMPAIGN_RECORD_BYTES);count=GH_CAMPAIGN_RECORD_BYTES;
    }
    free(block);return count;
}
static inline int gh_campaign_vmu_write(void *context,int slot,const uint8_t data[GH_CAMPAIGN_RECORD_BYTES]){
    (void)context;
    if(slot<0||slot>1)return 0;
    maple_device_t *device=gh_campaign_vmu_device();
    if(!device)return 0;
    uint8_t block[GH_CAMPAIGN_VMU_BYTES];memset(block,0,sizeof block);
    memcpy(block,data,GH_CAMPAIGN_RECORD_BYTES);
    /* Only the selected inactive filename may be replaced. The SDK checks
       available space and commits it; never delete the last-good file. */
    return vmufs_write(device,gh_campaign_vmu_names[slot],block,sizeof block,VMUFS_OVERWRITE)==0;
}
static inline void gh_campaign_storage_init(void){
    gh_campaign_store_open(&gh_campaign_vmu_store,
        (GhCampaignStoreIO){NULL,gh_campaign_vmu_read,gh_campaign_vmu_write});
}
static inline void gh_campaign_storage_poll(void){gh_campaign_store_poll(&gh_campaign_vmu_store);}
static inline void gh_campaign_storage_retry(void){gh_campaign_store_retry(&gh_campaign_vmu_store);}
static inline int gh_campaign_storage_did_io(void){return gh_campaign_store_take_io(&gh_campaign_vmu_store);}
#else
static inline void gh_campaign_storage_init(void){}
static inline void gh_campaign_storage_poll(void){}
static inline void gh_campaign_storage_retry(void){}
static inline int gh_campaign_storage_did_io(void){return 0;}
#endif
#endif
