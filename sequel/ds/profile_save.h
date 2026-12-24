#ifndef GH_DS_PROFILE_SAVE_H
#define GH_DS_PROFILE_SAVE_H
#include "../handheld/native_profile.h"
#if defined(ARM9) && defined(GH_HANDHELD_DS) && !defined(GH_PROFILE_NO_STORAGE) && !defined(GH_CAMPAIGN_NO_STORAGE)
#include "campaign_save.h"
static GhProfileStore gh_profile_ds_store;
static int gh_profile_ds_capacity,gh_profile_ds_offset;
/* Capacity probing alone cannot distinguish a one-byte backup protocol.
   These single-byte transactions also support a read-only narrow probe.
   The only wide address beyond our image is 0x5fff, which aliases unused
   tail padding on 8 KiB and all smaller two-byte EEPROMs. */
static inline int gh_profile_ds_byte(unsigned address,int narrow,int write,uint8_t *value){
    uint8_t ignored,status;GH_CAMPAIGN_DS_BEGIN();int ok=gh_campaign_ds_idle();
    if(ok&&write){
        GH_CAMPAIGN_DS_END();GH_CAMPAIGN_DS_BEGIN();
        ok=GH_CAMPAIGN_DS_TRANSFER(6,0,&ignored)&&gh_campaign_ds_status(&status)&&(status&2);
    }
    if(ok)ok=GH_CAMPAIGN_DS_TRANSFER(write?2:3,1,&ignored);
    if(ok&&!narrow)ok=GH_CAMPAIGN_DS_TRANSFER((uint8_t)(address>>8),1,&ignored);
    if(ok)ok=GH_CAMPAIGN_DS_TRANSFER((uint8_t)address,1,&ignored);
    if(ok)ok=GH_CAMPAIGN_DS_TRANSFER(write?*value:0,0,write?&ignored:value);
    if(ok&&write)ok=gh_campaign_ds_idle();
    GH_CAMPAIGN_DS_END();return ok;
}
static inline int gh_profile_ds_probe(void){
    uint8_t prefix[4];
    if(gh_campaign_ds_read_bytes(0,prefix,4)!=4||!memcmp(prefix,"MXS",3)||!memcmp(prefix,"MXJ",3))return -1;
    for(unsigned i=0;i<4;i++)if(!gh_profile_ds_byte(i,1,0,prefix+i))return -1;
    if(!memcmp(prefix,"MXS",3)||!memcmp(prefix,"MXJ",3))return -1;
    uint8_t before,other,after,check;
    if(!gh_profile_ds_byte(0x5fff,0,0,&before)||!gh_profile_ds_byte(0x5fdf,0,0,&other))return -1;
    /* On a narrow EEPROM the two address bytes would be interpreted as
       address 95 and data 255. Save every possible page-wrap destination
       for power-of-two pages; all are outside campaign bytes 0..63. */
    static const uint8_t narrow_address[]={95,94,92,88,80,64,96};
    uint8_t narrow_before[sizeof narrow_address];
    for(unsigned i=0;i<sizeof narrow_address;i++)
        if(!gh_profile_ds_byte(narrow_address[i],1,0,narrow_before+i))return -1;
    uint8_t marker=(uint8_t)(before^0xa5);
    int wrote=gh_profile_ds_byte(0x5fff,0,1,&marker);
    int readable=wrote&&gh_profile_ds_byte(0x5fff,0,0,&after)&&gh_profile_ds_byte(0x5fdf,0,0,&check);
    int wide=readable&&after==marker&&check==other;
    int restored=gh_profile_ds_byte(0x5fff,0,1,&before);
    if(!wide){
        /* Narrow restores contain no data byte on a two-byte device.
           They therefore cannot modify an EEPROM using the wide protocol. */
        for(unsigned i=0;i<sizeof narrow_address;i++){
            int ok=gh_profile_ds_byte(narrow_address[i],1,1,narrow_before+i);
            restored&=ok;
        }
        return wrote&&readable&&restored?2:-1;
    }
    if(!restored||!gh_profile_ds_byte(0x5fff,0,0,&check)||check!=before)return -1;
    /* Now two-byte addressing is proved. The last byte of every tested
       capacity lies outside the old 64-byte journal. Restore the marker
       before accepting or rejecting an aliasing 512B/1K/2K/4K device. */
    static const unsigned address[]={511,1023,2047,4095,8191};
    uint8_t saved[5];
    for(int i=0;i<5;i++)if(gh_campaign_ds_read_bytes(address[i],saved+i,1)!=1)return -1;
    marker=(uint8_t)(saved[4]^0xa5);
    wrote=gh_campaign_ds_write_bytes(8191,&marker,1);
    int distinct=wrote;readable=1;
    for(int i=0;i<5;i++){
        int ok=gh_campaign_ds_read_bytes(address[i],&check,1)==1;
        readable&=ok;distinct&=ok&&check==(i==4?marker:saved[i]);
    }
    restored=gh_campaign_ds_write_bytes(8191,saved+4,1);
    if(!wrote||!readable||!restored||gh_campaign_ds_read_bytes(8191,&check,1)!=1||check!=saved[4])return -1;
    return distinct?1:2;
}
static inline int gh_profile_ds_read(void *context,int slot,uint8_t out[GH_PROFILE_RECORD_BYTES]){
    (void)context;if(slot<0||slot>1)return -1;
    if(!gh_profile_ds_capacity)gh_profile_ds_capacity=gh_profile_ds_probe();
    if(gh_profile_ds_capacity!=1)return gh_profile_ds_capacity==2?-2:-1;
    return gh_campaign_ds_read_bytes(slot?4096:64,out,GH_PROFILE_RECORD_BYTES);
}
static inline int gh_profile_ds_write(void *context,int slot,const uint8_t data[GH_PROFILE_RECORD_BYTES],int begin){
    (void)context;if(slot<0||slot>1||gh_profile_ds_capacity!=1)return -1;
    if(begin)gh_profile_ds_offset=0;
    if(gh_profile_ds_offset<0||gh_profile_ds_offset>=GH_PROFILE_RECORD_BYTES)return -1;
    unsigned offset=(unsigned)gh_profile_ds_offset,address=(slot?4096u:64u)+offset;
    uint8_t check[32];
    if(!gh_campaign_ds_write_bytes(address,data+offset,32)||
       gh_campaign_ds_read_bytes(address,check,32)!=32||memcmp(check,data+offset,32))return -1;
    gh_profile_ds_offset+=32;
    return gh_profile_ds_offset==GH_PROFILE_RECORD_BYTES?1:0;
}
static inline void gh_profile_storage_init(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    gh_profile_ds_capacity=gh_profile_ds_offset=0;
    gh_profile_store_open(&gh_profile_ds_store,(GhProfileStoreIO){NULL,gh_profile_ds_read,gh_profile_ds_write},options);
}
static inline void gh_profile_storage_poll(const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){gh_profile_store_poll(&gh_profile_ds_store,options);}
static inline void gh_profile_storage_retry(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){
    if(!gh_profile_ds_store.pending)gh_profile_ds_capacity=0;
    gh_profile_store_retry(&gh_profile_ds_store,options);
}
static inline int gh_profile_storage_status(void){return gh_profile_ds_store.status;}
static inline int gh_profile_storage_did_io(void){return gh_profile_store_take_io(&gh_profile_ds_store);}
#else
static inline void gh_profile_storage_init(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline void gh_profile_storage_poll(const uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline void gh_profile_storage_retry(uint8_t options[GH_PROFILE_OPTIONS_BYTES]){(void)options;}
static inline int gh_profile_storage_status(void){return GH_PROFILE_MEMORY;}
static inline int gh_profile_storage_did_io(void){return 0;}
#endif
#endif
