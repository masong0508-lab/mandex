#ifndef GH_PROFILE_STORAGE_H
#define GH_PROFILE_STORAGE_H
#include "profile.h"
#include "campaign_storage.h"

/* Seven VMU blocks, or 112 independent DS EEPROM pages. DS slots occupy
   [64,3648) and [4096,7680), leaving the old campaign pages untouched.
   One buffer is both the pending write and boot/recovery scratch space.
   0..11 GHPJ/version/length/generation; 12..23 native options;
   24..3296 core profile; zero padding; final four bytes CRC32. */
enum { GH_PROFILE_OPTIONS_BYTES=12, GH_PROFILE_RECORD_BYTES=3584,
       GH_PROFILE_PAYLOAD_OFFSET=24,
       GH_PROFILE_KEY_BYTES=GH_PROFILE_META_BYTES+GH_PROFILE_OPTIONS_BYTES };
typedef struct {
    void *context;
    /* Exact record size, zero for known absence, -1 for unread media,
       -2 for a confirmed unsupported backup capacity. */
    int (*read)(void *,int,uint8_t[GH_PROFILE_RECORD_BYTES]);
    /* begin is true exactly once per new inactive-slot write. Return
       -1 on failure, 0 while a bounded page write is pending, 1 complete. */
    int (*write)(void *,int,const uint8_t[GH_PROFILE_RECORD_BYTES],int begin);
} GhProfileStoreIO;
typedef struct {
    GhProfileStoreIO io;
    uint8_t record[GH_PROFILE_RECORD_BYTES],key[GH_PROFILE_KEY_BYTES];
    uint32_t generation,expected_crc;
    int slot,target,pending,status,unread,did_io,have_saved;
} GhProfileStore;
static inline int gh_profile_options_valid(const uint8_t *p){
    return p[0]<=15&&p[1]<=3&&p[2]<=3&&p[3]<=2&&p[4]<=2&&p[5]<=4&&p[6]<=3&&
        p[7]<=63&&p[8]<=1&&p[9]<=2&&!p[10]&&!p[11];
}
static inline void gh_profile_store_key(uint8_t key[GH_PROFILE_KEY_BYTES],const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    gh_profile_key(key);memcpy(key+GH_PROFILE_META_BYTES,options,GH_PROFILE_OPTIONS_BYTES);
}
static inline int gh_profile_store_header(const uint8_t *p){
    return !memcmp(p,"GHPJ",4)&&p[4]==1&&!p[5]&&p[6]==0&&p[7]==14;
}
static inline int gh_profile_store_valid(const uint8_t *p,int size){
    if(size!=GH_PROFILE_RECORD_BYTES||!gh_profile_store_header(p)||
       !gh_profile_options_valid(p+12)||
       gh_campaign_store_get32(p+size-4)!=gh_campaign_store_crc(p,size-4)||
       !gh_profile_valid(p+GH_PROFILE_PAYLOAD_OFFSET,GH_PROFILE_BYTES))return 0;
    for(int i=GH_PROFILE_PAYLOAD_OFFSET+GH_PROFILE_BYTES;i<size-4;i++)if(p[i])return 0;
    return 1;
}
static inline void gh_profile_store_pack(GhProfileStore *s,const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    memset(s->record,0,sizeof s->record);memcpy(s->record,"GHPJ",4);
    s->record[4]=1;s->record[7]=14;
    gh_campaign_store_put32(s->record+8,++s->generation);
    memcpy(s->record+12,options,GH_PROFILE_OPTIONS_BYTES);
    gh_profile_encode(s->record+GH_PROFILE_PAYLOAD_OFFSET);
    s->expected_crc=gh_campaign_store_crc(s->record,GH_PROFILE_RECORD_BYTES-4);
    gh_campaign_store_put32(s->record+GH_PROFILE_RECORD_BYTES-4,s->expected_crc);
}
static inline void gh_profile_store_record_key(GhProfileStore *s){
    memcpy(s->key,s->record+GH_PROFILE_PAYLOAD_OFFSET,GH_PROFILE_META_BYTES);
    memcpy(s->key+GH_PROFILE_META_BYTES,s->record+12,GH_PROFILE_OPTIONS_BYTES);
}
/* Read all candidates before selecting/replacing any. Unknown slots block
   writes even if the other slot is valid. Re-read the winner because no
   second 3.5 KiB buffer is reserved in DS main memory. */
static inline void gh_profile_store_read(GhProfileStore *s,uint8_t options[GH_PROFILE_OPTIONS_BYTES],int recovering){
    uint32_t generation[2]={0,0};int valid[2]={0,0},seen=recovering,bad=0,capacity=0;
    uint8_t current[GH_PROFILE_KEY_BYTES];gh_profile_store_key(current,options);
    int keep_crowd=recovering&&memcmp(current+124,s->key+124,6);
    int keep_options=recovering&&memcmp(options,s->key+GH_PROFILE_META_BYTES,7);
    keep_options|=recovering&&memcmp(options+8,s->key+GH_PROFILE_META_BYTES+8,4);
    s->slot=-1;s->have_saved=s->unread=0;
    if(!s->io.read){s->status=GH_PROFILE_MEMORY;return;}
    for(int slot=0;slot<2;slot++){
        s->did_io=1;int size=s->io.read(s->io.context,slot,s->record);
        if(size<0){s->unread=1;bad=1;capacity|=size==-2;continue;}
        if(size>GH_PROFILE_RECORD_BYTES){bad=1;continue;}
        if(!size)continue;
        if(size>=12&&gh_profile_store_header(s->record)){
            generation[slot]=gh_campaign_store_get32(s->record+8);
            if(!seen||gh_campaign_store_newer(generation[slot],s->generation)){
                s->generation=generation[slot];seen=1;
            }
        }
        valid[slot]=gh_profile_store_valid(s->record,size);
        if(!valid[slot]&&!gh_campaign_store_blank(s->record,size))bad=1;
    }
    int winner=valid[1]&&(!valid[0]||gh_campaign_store_newer(generation[1],generation[0]));
    if(valid[winner]){
        s->did_io=1;int size=s->io.read(s->io.context,winner,s->record);
        if(!gh_profile_store_valid(s->record,size)||
           generation[winner]!=gh_campaign_store_get32(s->record+8)){
            s->unread=1;s->status=GH_PROFILE_FAILED;return;
        }
        (void)gh_profile_restore(s->record+GH_PROFILE_PAYLOAD_OFFSET,GH_PROFILE_BYTES,keep_crowd);
        uint8_t cleared=options[7];
        if(!keep_options)memcpy(options,s->record+12,GH_PROFILE_OPTIONS_BYTES);
        options[7]|=(uint8_t)(cleared|s->record[19]);
        gh_profile_store_record_key(s);s->slot=winner;s->have_saved=1;
        gh_profile_store_key(current,options);
        s->status=s->unread?(capacity?GH_PROFILE_CAPACITY:GH_PROFILE_FAILED):
            memcmp(current,s->key,sizeof current)?GH_PROFILE_SAVING:GH_PROFILE_SAVED;
    }else s->status=capacity?GH_PROFILE_CAPACITY:bad?GH_PROFILE_FAILED:GH_PROFILE_MEMORY;
}
static inline void gh_profile_store_open(GhProfileStore *s,GhProfileStoreIO io,uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    memset(s,0,sizeof *s);s->io=io;s->slot=-1;
    gh_profile_keep_on_restart();gh_profile_store_key(s->key,options);
    gh_profile_store_read(s,options,0);
}
static inline void gh_profile_store_poll(GhProfileStore *s,const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    if(!s->io.write||s->unread)return;
    int begin=0;
    if(!s->pending){
        uint8_t current[GH_PROFILE_KEY_BYTES];gh_profile_store_key(current,options);
        if(!memcmp(current,s->key,sizeof current))return;
        if(!gh_profile_options_valid(options)){s->status=GH_PROFILE_FAILED;return;}
        gh_profile_store_pack(s,options);s->target=s->slot==0?1:0;s->pending=1;begin=1;
    }
    s->did_io=1;
    int result=s->io.write(s->io.context,s->target,s->record,begin);
    if(!result){s->status=GH_PROFILE_SAVING;return;}
    s->pending=0;
    if(result<0){s->unread=1;s->status=GH_PROFILE_FAILED;return;}
    /* Page adapters also compare every written byte before advancing.
       Whole-record readback verifies version, length, generation, core
       semantics and the exact expected CRC without another full buffer. */
    int size=s->io.read(s->io.context,s->target,s->record);
    if(!gh_profile_store_valid(s->record,size)||
       gh_campaign_store_get32(s->record+8)!=s->generation||
       gh_campaign_store_get32(s->record+GH_PROFILE_RECORD_BYTES-4)!=s->expected_crc){
        s->unread=1;s->status=GH_PROFILE_FAILED;return;
    }
    gh_profile_store_record_key(s);s->slot=s->target;s->have_saved=1;
    uint8_t current[GH_PROFILE_KEY_BYTES];gh_profile_store_key(current,options);
    /* Finishing an older snapshot does not mean changes made during its
       page writes are durable. Keep SAVING until the next snapshot lands;
       the next poll, rather than this one, services its first page. */
    s->status=memcmp(current,s->key,sizeof current)?GH_PROFILE_SAVING:GH_PROFILE_SAVED;
}
static inline void gh_profile_store_retry(GhProfileStore *s,uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    if(s->pending)return;
    gh_profile_store_read(s,options,1);
    if(!s->unread&&!s->have_saved){
        /* Explicit retry may commit a new/known-damaged store even when
           no persistent value changed after boot. */
        s->key[4]=255;
    }
    gh_profile_store_poll(s,options);
}
static inline int gh_profile_store_take_io(GhProfileStore *s){int touched=s->did_io;s->did_io=0;return touched;}
#endif
