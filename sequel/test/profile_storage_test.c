/* Storage/peripheral boundary only: real profile codec, change keys,
   recovery and active-write state machine run in every test. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../core/market.h"
#include "../core/profile_storage.h"
enum { RECORD=3584, CORE=3273 };
static const uint8_t defaults[12]={0,1,1,1,1,0,1,0,0,0,0,0};
static void put16(uint8_t *p,unsigned n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);}
static void put32(uint8_t *p,uint32_t n){for(int i=0;i<4;i++)p[i]=(uint8_t)(n>>(i*8));}
static uint32_t crc(const uint8_t *p,int n){
    uint32_t c=~0u;for(int i=0;i<n;i++){
        c^=p[i];for(int j=0;j<8;j++)c=(c>>1)^((0u-(c&1))&0xedb88320u);
    }return ~c;
}
static void seed_bytes(uint8_t *p,uint32_t generation,int visit,int contact,int setting){
    memset(p,0,RECORD);memcpy(p,"GHPJ\1\0\0\16",8);put32(p+8,generation);
    memcpy(p+12,defaults,12);p[12]=(uint8_t)setting;
    uint8_t *q=p+24;memcpy(q,"GHP1",4);put16(q+6,CORE);q[11]=(uint8_t)visit;
    q[124]=q[125]=q[126]=q[127]=q[129]=1;
    if(contact>=0){
        q[8]=9;q[9]=q[12]=q[13]=3;q[14]=3;q[16]=2;q[18]=2;
        q[144+(contact>>3)]=(uint8_t)(1u<<(contact&7));put16(q+130,1);
    }
    uint32_t h=2166136261u;for(int i=0;i<CORE-4;i++)h=(h^q[i])*16777619u;put32(q+CORE-4,h);
    put32(p+RECORD-4,crc(p,RECORD-4));
}
typedef struct {
    uint8_t bytes[2][RECORD];
    int size[2],reads,writes,pages,unavailable,read_mask,prefix,step,offset,corrupt_readback,capacity;
} Device;
static int read_slot(void *context,int slot,uint8_t *out){
    Device *d=context;assert(slot==0||slot==1);d->reads++;
    if(d->capacity)return -2;
    if(d->unavailable||(d->read_mask&(1<<slot)))return -1;
    int n=d->size[slot];if(n>0&&n<=RECORD)memcpy(out,d->bytes[slot],(size_t)n);
    if(n==RECORD&&d->corrupt_readback&&d->writes){out[12]^=1;put32(out+RECORD-4,crc(out,RECORD-4));}
    return n;
}
static int write_slot(void *context,int slot,const uint8_t *data,int begin){
    Device *d=context;assert(slot==0||slot==1);
    if(begin){d->writes++;d->offset=0;}
    d->pages++;
    if(d->unavailable)return -1;
    int n=d->step?d->step:RECORD;
    if(n>RECORD-d->offset)n=RECORD-d->offset;
    if(d->prefix>=0&&n>d->prefix-d->offset)n=d->prefix-d->offset;
    assert(n>=0);memcpy(d->bytes[slot]+d->offset,data+d->offset,(size_t)n);d->offset+=n;d->size[slot]=RECORD;
    if(d->prefix>=0&&d->offset==d->prefix&&d->prefix<RECORD)return -1;
    return d->offset==RECORD?1:0;
}
static GhProfileStoreIO io(Device *d){return (GhProfileStoreIO){d,read_slot,write_slot};}
static Device empty(void){Device d;memset(&d,0,sizeof d);d.prefix=-1;return d;}
static void seed(Device *d,int slot,uint32_t generation,int visit,int contact,int setting){
    seed_bytes(d->bytes[slot],generation,visit,contact,setting);d->size[slot]=RECORD;
}
static void eel(void){for(int i=0;i<22;i++)gh_step(GH_RIGHT);gh_step(0);gh_step(GH_USE);gh_step(0);assert(gh_state()->visits&1);}
static void dumpling(void){
    while(gh_state()->x<164)gh_step(GH_RIGHT);
    gh_step(0);gh_step(GH_USE);gh_step(0);assert((gh_state()->visits&3)==3);
}
static void new_save_and_no_frame_writes(void){
    Device d=empty();GhProfileStore s;uint8_t options[12];memcpy(options,defaults,12);
    gh_init();gh_profile_store_open(&s,io(&d),options);assert(s.status==GH_PROFILE_MEMORY&&d.writes==0);
    (void)gh_profile_store_take_io(&s);
    for(int i=0;i<120;i++)gh_profile_store_poll(&s,options);
    assert(!d.writes&&!gh_profile_store_take_io(&s));
    eel();gh_profile_store_poll(&s,options);assert(s.status==GH_PROFILE_SAVED&&s.slot==0&&s.generation==1);
    assert(d.writes==1&&d.pages==1);uint8_t before[RECORD];memcpy(before,d.bytes[0],RECORD);
    for(int i=0;i<120;i++)gh_profile_store_poll(&s,options);
    assert(d.writes==1&&!memcmp(before,d.bytes[0],RECORD));
    gh_init();gh_profile_store_open(&s,io(&d),options);assert(gh_state()->visits==1&&s.status==GH_PROFILE_SAVED);
    assert(d.writes==1);
    puts("GH_PROFILE_STORAGE_PASS earned visit, cold restore, zero idle writes");
}
static void every_torn_write_keeps_last_good(void){
    Device base=empty();seed(&base,0,17,1,-1,0);
    for(int cut=0;cut<RECORD;cut++){
        Device d=base;d.prefix=cut;GhProfileStore s;uint8_t options[12];memcpy(options,defaults,12);
        gh_init();gh_profile_store_open(&s,io(&d),options);options[0]=8;
        gh_profile_store_poll(&s,options);assert(s.status==GH_PROFILE_FAILED&&s.unread);
        assert(!memcmp(d.bytes[0],base.bytes[0],RECORD));
        gh_init();d.prefix=-1;memcpy(options,defaults,12);gh_profile_store_open(&s,io(&d),options);
        assert(s.status==GH_PROFILE_SAVED&&s.slot==0&&gh_state()->visits==1&&options[0]==0);
    }
    puts("GH_PROFILE_STORAGE_PASS all 3584 byte-cut positions preserve the last valid slot");
}
static void corruption_fallback_and_generation(void){
    Device d=empty();GhProfileStore s;uint8_t options[12];memcpy(options,defaults,12);
    seed(&d,0,UINT32_MAX,1,-1,4);seed(&d,1,0,3,4999,8);
    gh_init();gh_profile_store_open(&s,io(&d),options);
    assert(s.slot==1&&s.generation==0&&gh_state()->jobs_completed==1&&options[0]==8);
    d.bytes[1][24+144]^=1;gh_init();memcpy(options,defaults,12);gh_profile_store_open(&s,io(&d),options);
    assert(s.slot==0&&s.generation==0&&gh_state()->visits==1&&options[0]==4);
    options[0]=1;gh_profile_store_poll(&s,options);
    assert(s.status==GH_PROFILE_SAVED&&s.slot==1&&s.generation==1);
    d.size[1]=0;gh_init();gh_profile_store_open(&s,io(&d),options);assert(s.slot==0&&options[0]==4);
    puts("GH_PROFILE_STORAGE_PASS corrupt newest/empty inactive fallback and generation wrap");
}
static void readback_and_unknown_media(void){
    Device d=empty();GhProfileStore s;uint8_t options[12];memcpy(options,defaults,12);
    gh_init();gh_profile_store_open(&s,io(&d),options);eel();d.corrupt_readback=1;
    gh_profile_store_poll(&s,options);assert(s.status==GH_PROFILE_FAILED&&s.unread);
    int writes=d.writes;dumpling();
    for(int i=0;i<120;i++)gh_profile_store_poll(&s,options);
    assert(d.writes==writes);d.corrupt_readback=0;gh_profile_store_retry(&s,options);
    assert(s.status==GH_PROFILE_SAVED&&gh_state()->visits==3&&d.writes==writes+1);
    d=empty();seed(&d,0,5,4,4999,8);seed(&d,1,6,4,4998,4);d.unavailable=1;
    gh_init();memcpy(options,defaults,12);gh_profile_store_open(&s,io(&d),options);
    assert(s.status==GH_PROFILE_FAILED&&s.unread);eel();options[0]=2;
    for(int i=0;i<120;i++)gh_profile_store_poll(&s,options);
    assert(!d.writes);gh_profile_store_retry(&s,options);assert(!d.writes&&s.unread);
    d.unavailable=0;gh_profile_store_poll(&s,options);assert(!d.writes);
    uint8_t newest[RECORD];memcpy(newest,d.bytes[1],RECORD);
    gh_profile_store_retry(&s,options);
    assert(s.status==GH_PROFILE_SAVED&&gh_state()->visits==5&&gh_contact_done(gh_state(),4998)&&options[0]==2);
    assert(!memcmp(newest,d.bytes[1],RECORD)&&d.writes==1);
    gh_init();memcpy(options,defaults,12);gh_profile_store_open(&s,io(&d),options);
    assert(options[0]==2&&gh_state()->visits==5&&gh_state()->jobs_completed==1);
    /* One unread slot is also unknown, even when another is valid. */
    d.read_mask=2;gh_init();gh_profile_store_open(&s,io(&d),options);
    assert(s.unread&&s.status==GH_PROFILE_FAILED);options[0]=1;writes=d.writes;gh_profile_store_poll(&s,options);assert(d.writes==writes);
    d.read_mask=0;gh_profile_store_retry(&s,options);assert(s.status==GH_PROFILE_SAVED&&options[0]==1);
    puts("GH_PROFILE_STORAGE_PASS expected-CRC readback, no retry storm, unknown-media reconciliation and local Options");
}
static void pending_snapshot_and_status(void){
    Device d=empty();d.step=32;GhProfileStore s;uint8_t options[12];memcpy(options,defaults,12);
    gh_init();gh_profile_store_open(&s,io(&d),options);eel();gh_profile_store_poll(&s,options);
    assert(s.pending&&s.status==GH_PROFILE_SAVING&&d.pages==1);
    dumpling();options[0]=9;options[7]=33;
    for(int i=1;i<112;i++)gh_profile_store_poll(&s,options);
    assert(!s.pending&&d.writes==1&&d.pages==112&&s.status==GH_PROFILE_SAVING);
    assert(d.bytes[0][24+11]==1&&d.bytes[0][12]==0);
    for(int i=0;i<112;i++)gh_profile_store_poll(&s,options);
    assert(!s.pending&&d.writes==2&&d.pages==224&&d.bytes[1][24+11]==3&&d.bytes[1][12]==9);
    gh_init();memcpy(options,defaults,12);gh_profile_store_open(&s,io(&d),options);
    assert(gh_state()->visits==3&&options[0]==9&&options[7]==33);
    int writes=d.writes;options[5]=5;gh_profile_store_poll(&s,options);assert(s.status==GH_PROFILE_FAILED&&d.writes==writes);
    d.capacity=1;gh_init();memcpy(options,defaults,12);gh_profile_store_open(&s,io(&d),options);
    assert(s.status==GH_PROFILE_CAPACITY&&s.unread);eel();gh_profile_store_poll(&s,options);assert(d.writes==writes);
    puts("GH_PROFILE_STORAGE_PASS 112-page snapshots, changes queued during writing, bounds and unsupported capacity");
}
int main(void){
    new_save_and_no_frame_writes();every_torn_write_keeps_last_good();corruption_fallback_and_generation();
    readback_and_unknown_media();pending_snapshot_and_status();
    puts("GH_PROFILE_STORAGE_PASS real codec and A/B state machine");return 0;
}
