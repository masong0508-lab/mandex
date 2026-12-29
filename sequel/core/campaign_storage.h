#ifndef GH_CAMPAIGN_STORAGE_H
#define GH_CAMPAIGN_STORAGE_H
#include "campaign.h"
#include <string.h>

/* One independent DS EEPROM page. SD uses the same bytes; a VMU adapter
   pads them to one disk block. Core checkpoints remain platform neutral.
     0..3   "GHCJ"
     4..7   journal version, byte length, two zero reserved bytes
     8..11  little-endian generation
    12..27  core checkpoint, including its own version/checksum
    28..31  CRC32 over the complete journal header and core checkpoint */
enum { GH_CAMPAIGN_RECORD_BYTES=GH_CAMPAIGN_SAVE_BYTES+16 };
typedef struct {
    void *context;
    /* Read returns exact bytes, zero for absent, negative for I/O error.
       Write returns one only after all bytes and the close/flush succeed.
       The backend must replace ONLY the requested independent slot. */
    int (*read)(void *,int,uint8_t[GH_CAMPAIGN_RECORD_BYTES]);
    int (*write)(void *,int,const uint8_t[GH_CAMPAIGN_RECORD_BYTES]);
} GhCampaignStoreIO;
typedef struct {
    GhCampaignStoreIO io;
    uint8_t saved[GH_CAMPAIGN_SAVE_BYTES],attempted[GH_CAMPAIGN_SAVE_BYTES];
    uint32_t generation;
    int slot,have_saved,have_attempt,status,did_io,unread;
} GhCampaignStore;

static inline uint32_t gh_campaign_store_get32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static inline void gh_campaign_store_put32(uint8_t *p,uint32_t value){
    for(int i=0;i<4;i++)p[i]=(uint8_t)(value>>(i*8));
}
static inline uint32_t gh_campaign_store_crc(const uint8_t *data,int length){
    uint32_t crc=UINT32_MAX;
    for(int i=0;i<length;i++){
        crc^=data[i];
        for(int bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);
    }
    return ~crc;
}
static inline int gh_campaign_store_newer(uint32_t a,uint32_t b){
    uint32_t distance=a-b;
    return distance!=0&&distance<0x80000000u;
}
static inline int gh_campaign_store_header(const uint8_t *data){
    return !memcmp(data,"GHCJ",4)&&data[4]==1&&
        data[5]==GH_CAMPAIGN_RECORD_BYTES&&!data[6]&&!data[7];
}
static inline void gh_campaign_store_pack(uint8_t out[GH_CAMPAIGN_RECORD_BYTES],
                                         const uint8_t payload[GH_CAMPAIGN_SAVE_BYTES],
                                         uint32_t generation){
    memcpy(out,"GHCJ",4);out[4]=1;out[5]=GH_CAMPAIGN_RECORD_BYTES;out[6]=out[7]=0;
    gh_campaign_store_put32(out+8,generation);
    memcpy(out+12,payload,GH_CAMPAIGN_SAVE_BYTES);
    gh_campaign_store_put32(out+GH_CAMPAIGN_RECORD_BYTES-4,
        gh_campaign_store_crc(out,GH_CAMPAIGN_RECORD_BYTES-4));
}
static inline int gh_campaign_store_unpack(uint8_t payload[GH_CAMPAIGN_SAVE_BYTES],
                                           uint32_t *generation,const uint8_t *data,int length){
    if(length!=GH_CAMPAIGN_RECORD_BYTES||!gh_campaign_store_header(data)||
       gh_campaign_store_get32(data+length-4)!=gh_campaign_store_crc(data,length-4))return 0;
    memcpy(payload,data+12,GH_CAMPAIGN_SAVE_BYTES);
    *generation=gh_campaign_store_get32(data+8);return 1;
}
static inline int gh_campaign_store_blank(const uint8_t *data,int length){
    int zero=1,erased=1;
    for(int i=0;i<length;i++){zero&=data[i]==0;erased&=data[i]==255;}
    return zero||erased;
}
static inline void gh_campaign_store_status(GhCampaignStore *s,int status){
    s->status=status;gh_campaign_set_save_status(status);
}
/* Boot or deliberate inactive-encounter recovery: the core rejects restore
   while a campaign is active. Try the
   newest envelope first, and validate its actual core payload before use.
   Never apply an older checkpoint merely to validate a candidate. */
static inline void gh_campaign_store_open(GhCampaignStore *s,GhCampaignStoreIO io){
    memset(s,0,sizeof *s);s->io=io;s->slot=-1;
    gh_campaign_store_status(s,GH_CAMPAIGN_MEMORY);
    if(!io.read)return;
    uint8_t record[GH_CAMPAIGN_RECORD_BYTES],payload[2][GH_CAMPAIGN_SAVE_BYTES];
    uint32_t generation[2]={0,0};int valid[2]={0,0},seen=0,bad=0;
    for(int slot=0;slot<2;slot++){
        s->did_io=1;
        int length=io.read(io.context,slot,record);
        if(length<0){s->unread=1;bad=1;continue;}
        if(length>GH_CAMPAIGN_RECORD_BYTES){bad=1;continue;}
        if(!length)continue;
        if(length>=12&&gh_campaign_store_header(record)){
            uint32_t candidate=gh_campaign_store_get32(record+8);
            /* A failed replacement may leave a new header with an old CRC.
               Advance beyond every observed generation, not only valid ones. */
            if(!seen||gh_campaign_store_newer(candidate,s->generation)){
                s->generation=candidate;seen=1;
            }
        }
        valid[slot]=gh_campaign_store_unpack(payload[slot],&generation[slot],record,length);
        if(!valid[slot]&&!gh_campaign_store_blank(record,length))bad=1;
    }
    int first=valid[1]&&(!valid[0]||gh_campaign_store_newer(generation[1],generation[0]));
    for(int attempt=0;attempt<2;attempt++){
        int slot=first^attempt;
        if(!valid[slot])continue;
        if(!gh_campaign_restore(payload[slot],GH_CAMPAIGN_SAVE_BYTES)){bad=1;continue;}
        s->slot=slot;s->have_saved=s->have_attempt=1;
        memcpy(s->saved,payload[slot],GH_CAMPAIGN_SAVE_BYTES);
        memcpy(s->attempted,payload[slot],GH_CAMPAIGN_SAVE_BYTES);
        uint8_t current[GH_CAMPAIGN_SAVE_BYTES];gh_campaign_encode(current);
        gh_campaign_store_status(s,s->unread?GH_CAMPAIGN_SAVE_FAILED:
            !memcmp(current,s->saved,sizeof current)?GH_CAMPAIGN_SAVED:GH_CAMPAIGN_MEMORY);
        return;
    }
    if(bad)gh_campaign_store_status(s,GH_CAMPAIGN_SAVE_FAILED);
}
/* Per-poll work is one 16-byte encode/compare. A failed device waits for a
   deliberate retry and re-read, never a display-frame write loop. Every
   attempted generation is consumed. The last valid slot stays untouched. */
static inline void gh_campaign_store_poll(GhCampaignStore *s){
    /* A failed boot read does not prove the slot is empty. Until an explicit
       recovery reads both slots, protect any unseen, possibly newer save. */
    if(s->unread){gh_campaign_store_status(s,GH_CAMPAIGN_SAVE_FAILED);return;}
    uint8_t payload[GH_CAMPAIGN_SAVE_BYTES];gh_campaign_encode(payload);
    if(s->have_saved&&!memcmp(payload,s->saved,sizeof payload)){
        gh_campaign_store_status(s,GH_CAMPAIGN_SAVED);return;
    }
    if(s->have_attempt&&!memcmp(payload,s->attempted,sizeof payload)){
        gh_campaign_set_save_status(s->status);return;
    }
    memcpy(s->attempted,payload,sizeof payload);s->have_attempt=1;
    if(!s->io.read||!s->io.write){gh_campaign_store_status(s,GH_CAMPAIGN_MEMORY);return;}
    uint8_t record[GH_CAMPAIGN_RECORD_BYTES],check[GH_CAMPAIGN_RECORD_BYTES];
    uint8_t decoded[GH_CAMPAIGN_SAVE_BYTES];uint32_t read_generation=0;
    int slot=s->slot==0?1:0;
    ++s->generation;gh_campaign_store_pack(record,payload,s->generation);
    s->did_io=1;
    if(s->io.write(s->io.context,slot,record)!=1){
        s->unread=1;
        gh_campaign_store_status(s,GH_CAMPAIGN_SAVE_FAILED);return;
    }
    int length=s->io.read(s->io.context,slot,check);
    if(!gh_campaign_store_unpack(decoded,&read_generation,check,length)||
       read_generation!=s->generation||memcmp(payload,decoded,sizeof payload)){
        s->unread=1;
        gh_campaign_store_status(s,GH_CAMPAIGN_SAVE_FAILED);return;
    }
    /* The bytes exactly match a checkpoint emitted by the real encoder.
       Do not call boot-only restore here: gameplay may still be active. */
    memcpy(s->saved,payload,sizeof payload);s->have_saved=1;s->slot=slot;
    gh_campaign_store_status(s,GH_CAMPAIGN_SAVED);
}
/* A deliberate hub action, never a frame-based retry. Reconcile the device
   again before replacing a slot; the core's monotonic restore retains newer
   session progress or restores a higher checkpoint found after recovery.
   Hub adapters suspend the encounter before allowing this action. */
static inline void gh_campaign_store_retry(GhCampaignStore *s){
    if(gh_campaign_active()){
        gh_campaign_store_status(s,GH_CAMPAIGN_SAVE_FAILED);return;
    }
    GhCampaignStoreIO io=s->io;
    gh_campaign_store_open(s,io);
    gh_campaign_store_poll(s);
}
static inline int gh_campaign_store_take_io(GhCampaignStore *s){
    int touched=s->did_io;s->did_io=0;return touched;
}
#endif
