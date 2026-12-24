#ifndef GH_3DS_PROFILE_SAVE_H
#define GH_3DS_PROFILE_SAVE_H
#include "../handheld/native_profile.h"
#if defined(__3DS__) && !defined(GH_PROFILE_NO_STORAGE) && !defined(GH_CAMPAIGN_NO_STORAGE)
#include "campaign_save.h"
static GhProfileStore gh_profile_sd_store;
static const char *const gh_profile_sd_paths[2]={
    GH_CAMPAIGN_SD_DIRECTORY "/profile-a.sav",GH_CAMPAIGN_SD_DIRECTORY "/profile-b.sav"
};
static inline int gh_profile_sd_read(void *context,int slot,uint8_t out[GH_PROFILE_RECORD_BYTES]){
    (void)context;if(slot<0||slot>1)return -1;
    FILE *file=fopen(gh_profile_sd_paths[slot],"rb");
    if(!file){
        if(errno!=ENOENT)return -1;
        struct stat root;
        return !stat(GH_CAMPAIGN_SD_ROOT,&root)&&S_ISDIR(root.st_mode)?0:-1;
    }
    size_t count=fread(out,1,GH_PROFILE_RECORD_BYTES,file);
    int extra=fgetc(file),error=ferror(file),closed=fclose(file);
    if(error||closed)return -1;
    return count==GH_PROFILE_RECORD_BYTES&&extra!=EOF?GH_PROFILE_RECORD_BYTES+1:(int)count;
}
static inline int gh_profile_sd_write(void *context,int slot,const uint8_t data[GH_PROFILE_RECORD_BYTES],int begin){
    (void)context;(void)begin;if(slot<0||slot>1)return -1;
    if(mkdir(GH_CAMPAIGN_SD_PARENT,0777)&&errno!=EEXIST)return -1;
    if(mkdir(GH_CAMPAIGN_SD_DIRECTORY,0777)&&errno!=EEXIST)return -1;
    FILE *file=fopen(gh_profile_sd_paths[slot],"wb");if(!file)return -1;
    size_t count=fwrite(data,1,GH_PROFILE_RECORD_BYTES,file);
    int flushed=fflush(file),closed=fclose(file);
    return count==GH_PROFILE_RECORD_BYTES&&!flushed&&!closed?1:-1;
}
static inline void gh_profile_storage_init(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    gh_profile_store_open(&gh_profile_sd_store,(GhProfileStoreIO){NULL,gh_profile_sd_read,gh_profile_sd_write},options);
}
static inline void gh_profile_storage_poll(const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){gh_profile_store_poll(&gh_profile_sd_store,options);}
static inline void gh_profile_storage_retry(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){gh_profile_store_retry(&gh_profile_sd_store,options);}
static inline int gh_profile_storage_status(void){return gh_profile_sd_store.status;}
static inline int gh_profile_storage_did_io(void){return gh_profile_store_take_io(&gh_profile_sd_store);}
#else
static inline void gh_profile_storage_init(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline void gh_profile_storage_poll(const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline void gh_profile_storage_retry(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline int gh_profile_storage_status(void){return GH_PROFILE_MEMORY;}
static inline int gh_profile_storage_did_io(void){return 0;}
#endif
#endif
