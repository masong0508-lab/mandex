#ifndef GH_DS_CAMPAIGN_SAVE_H
#define GH_DS_CAMPAIGN_SAVE_H

/* The DS/DSi compatibility ROM uses the bare cartridge backup bus, not an
   SD filesystem. Two 32-byte pages are independent within its 8 KiB EEPROM.
   Keep the original game's shared, zero-offset save routines untouched. */
#if defined(ARM9) && defined(GH_HANDHELD_DS) && !defined(GH_CAMPAIGN_NO_STORAGE)
#include "../core/campaign_storage.h"
enum { GH_CAMPAIGN_CART_BYTES=8192,GH_CAMPAIGN_CART_PAGE=32 };
typedef char GhCampaignCartRecordFitsPage[(int)GH_CAMPAIGN_RECORD_BYTES<=(int)GH_CAMPAIGN_CART_PAGE?1:-1];

/* The protocol below depends only on three serial bus operations. Host
   peripheral tests replace these operations; ROMs use the same registers
   and commands as ds/bare/hw9.c, with bounded transfer waits. */
#ifndef GH_CAMPAIGN_DS_TRANSFER
#define GH_CAMPAIGN_DS_REG16(address) (*(volatile uint16_t *)(uintptr_t)(address))
static uint16_t gh_campaign_ds_owner;
static inline void gh_campaign_ds_hw_begin(void){
    gh_campaign_ds_owner=GH_CAMPAIGN_DS_REG16(0x04000204)&0x0800u;
    GH_CAMPAIGN_DS_REG16(0x04000204)&=(uint16_t)~0x0800u;
}
static inline void gh_campaign_ds_hw_end(void){
    GH_CAMPAIGN_DS_REG16(0x040001a0)=0;
    GH_CAMPAIGN_DS_REG16(0x04000204)=
        (GH_CAMPAIGN_DS_REG16(0x04000204)&(uint16_t)~0x0800u)|gh_campaign_ds_owner;
}
static inline int gh_campaign_ds_hw_transfer(uint8_t value,int hold,uint8_t *result){
    GH_CAMPAIGN_DS_REG16(0x040001a0)=(uint16_t)(0xa000u|(hold?0x40u:0u));
    GH_CAMPAIGN_DS_REG16(0x040001a2)=value;
    for(unsigned tries=0;tries<131072;tries++){
        if(!(GH_CAMPAIGN_DS_REG16(0x040001a0)&0x80u)){
            *result=(uint8_t)GH_CAMPAIGN_DS_REG16(0x040001a2);return 1;
        }
    }
    return 0;
}
#define GH_CAMPAIGN_DS_BEGIN() gh_campaign_ds_hw_begin()
#define GH_CAMPAIGN_DS_END() gh_campaign_ds_hw_end()
#define GH_CAMPAIGN_DS_TRANSFER(value,hold,result) gh_campaign_ds_hw_transfer(value,hold,result)
#endif
static inline int gh_campaign_ds_status(uint8_t *status){
    uint8_t ignored;
    return GH_CAMPAIGN_DS_TRANSFER(5,1,&ignored)&&GH_CAMPAIGN_DS_TRANSFER(0,0,status);
}
static inline int gh_campaign_ds_idle(void){
    for(unsigned tries=0;tries<400000;tries++){
        uint8_t status;
        if(!gh_campaign_ds_status(&status)||status==255)return 0;
        if(!(status&1))return 1;
    }
    return 0;
}
static inline int gh_campaign_ds_read_bytes(unsigned offset,uint8_t *out,unsigned length){
    if(!out||!length||length>GH_CAMPAIGN_CART_BYTES||offset>GH_CAMPAIGN_CART_BYTES-length)return -1;
    uint8_t ignored;GH_CAMPAIGN_DS_BEGIN();
    int ok=gh_campaign_ds_idle()&&GH_CAMPAIGN_DS_TRANSFER(3,1,&ignored)&&
        GH_CAMPAIGN_DS_TRANSFER((uint8_t)(offset>>8),1,&ignored)&&
        GH_CAMPAIGN_DS_TRANSFER((uint8_t)offset,1,&ignored);
    for(unsigned i=0;ok&&i<length;i++)
        ok=GH_CAMPAIGN_DS_TRANSFER(0,i+1<length,out+i);
    GH_CAMPAIGN_DS_END();return ok?(int)length:-1;
}
static inline int gh_campaign_ds_write_bytes(unsigned offset,const uint8_t *data,unsigned length){
    if(!data||!length||length>GH_CAMPAIGN_CART_BYTES||offset>GH_CAMPAIGN_CART_BYTES-length)return 0;
    uint8_t ignored,status;GH_CAMPAIGN_DS_BEGIN();
    if(!gh_campaign_ds_idle())goto failed;
    for(unsigned i=0;i<length;){
        unsigned address=offset+i,count=GH_CAMPAIGN_CART_PAGE-(address&(GH_CAMPAIGN_CART_PAGE-1));
        if(count>length-i)count=length-i;
        /* WRITE ENABLE must begin with SPI disabled, including on DeSmuME. */
        GH_CAMPAIGN_DS_END();GH_CAMPAIGN_DS_BEGIN();
        if(!GH_CAMPAIGN_DS_TRANSFER(6,0,&ignored)||!gh_campaign_ds_status(&status)||!(status&2))
            goto failed;
        if(!GH_CAMPAIGN_DS_TRANSFER(2,1,&ignored)||
           !GH_CAMPAIGN_DS_TRANSFER((uint8_t)(address>>8),1,&ignored)||
           !GH_CAMPAIGN_DS_TRANSFER((uint8_t)address,1,&ignored))goto failed;
        for(unsigned j=0;j<count;j++)
            if(!GH_CAMPAIGN_DS_TRANSFER(data[i+j],j+1<count,&ignored))goto failed;
        if(!gh_campaign_ds_idle())goto failed;
        i+=count;
    }
    GH_CAMPAIGN_DS_END();return 1;
failed:
    GH_CAMPAIGN_DS_END();return 0;
}
static GhCampaignStore gh_campaign_ds_store;
static inline int gh_campaign_ds_read(void *context,int slot,uint8_t out[GH_CAMPAIGN_RECORD_BYTES]){
    (void)context;
    return slot>=0&&slot<2?
        gh_campaign_ds_read_bytes((unsigned)slot*GH_CAMPAIGN_CART_PAGE,out,GH_CAMPAIGN_RECORD_BYTES):-1;
}
static inline int gh_campaign_ds_write(void *context,int slot,const uint8_t data[GH_CAMPAIGN_RECORD_BYTES]){
    (void)context;
    if(slot<0||slot>1)return 0;
    /* GHME is a distinct ROM/save identity. Also refuse the original game's
       signature if a loader nevertheless exposes its cartridge backing. */
    uint8_t prefix[4];
    if(gh_campaign_ds_read_bytes(0,prefix,sizeof prefix)!=(int)sizeof prefix||
       !memcmp(prefix,"MXS",3)||!memcmp(prefix,"MXJ",3))return 0;
    return gh_campaign_ds_write_bytes((unsigned)slot*GH_CAMPAIGN_CART_PAGE,data,GH_CAMPAIGN_RECORD_BYTES);
}
static inline void gh_campaign_storage_init(void){
    gh_campaign_store_open(&gh_campaign_ds_store,
        (GhCampaignStoreIO){NULL,gh_campaign_ds_read,gh_campaign_ds_write});
}
static inline void gh_campaign_storage_poll(void){gh_campaign_store_poll(&gh_campaign_ds_store);}
static inline void gh_campaign_storage_retry(void){gh_campaign_store_retry(&gh_campaign_ds_store);}
static inline int gh_campaign_storage_did_io(void){return gh_campaign_store_take_io(&gh_campaign_ds_store);}
#else
static inline void gh_campaign_storage_init(void){}
static inline void gh_campaign_storage_poll(void){}
static inline void gh_campaign_storage_retry(void){}
static inline int gh_campaign_storage_did_io(void){return 0;}
#endif
#endif
