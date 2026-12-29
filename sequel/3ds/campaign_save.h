#ifndef GH_3DS_CAMPAIGN_SAVE_H
#define GH_3DS_CAMPAIGN_SAVE_H

#if defined(__3DS__) && !defined(GH_CAMPAIGN_NO_STORAGE)
#include "../core/campaign_storage.h"
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#ifndef GH_CAMPAIGN_SD_ROOT
#define GH_CAMPAIGN_SD_ROOT "sdmc:/"
#endif

#ifndef GH_CAMPAIGN_SD_PARENT
#define GH_CAMPAIGN_SD_PARENT "sdmc:/3ds"
#endif
#ifndef GH_CAMPAIGN_SD_DIRECTORY
#define GH_CAMPAIGN_SD_DIRECTORY "sdmc:/3ds/gastronomical-horrors"
#endif
static const char *const gh_campaign_sd_paths[2]={
    GH_CAMPAIGN_SD_DIRECTORY "/campaign-a.sav",
    GH_CAMPAIGN_SD_DIRECTORY "/campaign-b.sav"
};
static GhCampaignStore gh_campaign_sd_store;
static inline int gh_campaign_sd_read(void *context,int slot,uint8_t out[GH_CAMPAIGN_RECORD_BYTES]){
    (void)context;
    if(slot<0||slot>1)return -1;
    FILE *file=fopen(gh_campaign_sd_paths[slot],"rb");
    if(!file){
        if(errno!=ENOENT)return -1;
        /* ENOENT may also mean the card/mount is unavailable. A confirmed
           accessible volume distinguishes a new save from unseen media. */
        struct stat root;
        return !stat(GH_CAMPAIGN_SD_ROOT,&root)&&S_ISDIR(root.st_mode)?0:-1;
    }
    size_t count=fread(out,1,GH_CAMPAIGN_RECORD_BYTES,file);
    int extra=fgetc(file),error=ferror(file),closed=fclose(file);
    if(error||closed)return -1;
    /* A successfully read empty/truncated file is known damaged storage,
       not an unreadable slot. It is safe to replace after A/B selection. */
    if(count!=GH_CAMPAIGN_RECORD_BYTES)return (int)count;
    return extra==EOF?GH_CAMPAIGN_RECORD_BYTES:GH_CAMPAIGN_RECORD_BYTES+1;
}
static inline int gh_campaign_sd_write(void *context,int slot,const uint8_t data[GH_CAMPAIGN_RECORD_BYTES]){
    (void)context;
    if(slot<0||slot>1)return 0;
    if(mkdir(GH_CAMPAIGN_SD_PARENT,0777)&&errno!=EEXIST)return 0;
    if(mkdir(GH_CAMPAIGN_SD_DIRECTORY,0777)&&errno!=EEXIST)return 0;
    FILE *file=fopen(gh_campaign_sd_paths[slot],"wb");
    if(!file)return 0;
    size_t count=fwrite(data,1,GH_CAMPAIGN_RECORD_BYTES,file);
    int flushed=fflush(file),closed=fclose(file);
    return count==GH_CAMPAIGN_RECORD_BYTES&&!flushed&&!closed;
}
static inline void gh_campaign_storage_init(void){
    gh_campaign_store_open(&gh_campaign_sd_store,
        (GhCampaignStoreIO){NULL,gh_campaign_sd_read,gh_campaign_sd_write});
}
static inline void gh_campaign_storage_poll(void){gh_campaign_store_poll(&gh_campaign_sd_store);}
static inline void gh_campaign_storage_retry(void){gh_campaign_store_retry(&gh_campaign_sd_store);}
static inline int gh_campaign_storage_did_io(void){return gh_campaign_store_take_io(&gh_campaign_sd_store);}
#else
/* Host SDK stubs never open paths on the host filesystem. */
static inline void gh_campaign_storage_init(void){}
static inline void gh_campaign_storage_poll(void){}
static inline void gh_campaign_storage_retry(void){}
static inline int gh_campaign_storage_did_io(void){return 0;}
#endif
#endif
