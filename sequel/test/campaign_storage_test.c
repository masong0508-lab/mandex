#define _POSIX_C_SOURCE 200809L
/* Exercise the real campaign codec and journal through a byte-addressed
   storage boundary. Faults affect only device reads/writes, never progress. */
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../core/market.h"
#include "../core/campaign_storage.h"

enum { RECORD_BYTES=32 };
typedef struct {
    uint8_t bytes[2][RECORD_BYTES];
    int size[2],reads,writes,last_slot;
    int unavailable,read_fail_mask,write_fail,write_prefix,keep_length,lie,corrupt,readback_fail;
} Device;
static int failures;
#define CHECK(test) do { if(!(test)){ \
    fprintf(stderr,"FAIL %s:%d: %s\n",__func__,__LINE__,#test);++failures;return; \
} } while(0)

static uint32_t u32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void put32(uint8_t *p,uint32_t v){
    for(int i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));
}
static uint32_t crc32(const uint8_t *p,int count){
    uint32_t crc=UINT32_MAX;
    for(int i=0;i<count;i++){
        crc^=p[i];
        for(int b=0;b<8;b++)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    return ~crc;
}
/* Independent format fixtures are decoded by gh_campaign_restore(), not a
   mock. The expectations below name actual cursor/cart values after boot. */
static void checkpoint(uint8_t out[16],int cursor,int cart){
    memset(out,0,16);memcpy(out,"GHC1",4);out[4]=1;
    out[6]=(uint8_t)cursor;out[7]=(uint8_t)(cursor>>8);
    out[8]=(uint8_t)cart;out[9]=(uint8_t)(cart>>8);
    uint32_t h=2166136261u;
    for(int i=0;i<12;i++)h=(h^out[i])*16777619u;
    put32(out+12,h);
}
static void progress(int cursor,int cart){
    uint8_t data[16];checkpoint(data,cursor,cart);
    assert(gh_campaign_restore(data,sizeof data));
    assert(gh_campaign_cursor()==cursor);
}
static int cart(void){
    uint8_t data[16];gh_campaign_encode(data);
    return data[8]|((int)data[9]<<8);
}
static Device empty_device(void){
    Device d;memset(&d,0,sizeof d);d.write_prefix=-1;d.last_slot=-1;return d;
}
static void seed(Device *d,int slot,uint32_t generation,int cursor,int load){
    uint8_t *p=d->bytes[slot];
    memset(p,0,RECORD_BYTES);memcpy(p,"GHCJ",4);p[4]=1;p[5]=RECORD_BYTES;
    put32(p+8,generation);checkpoint(p+12,cursor,load);put32(p+28,crc32(p,28));
    d->size[slot]=RECORD_BYTES;
}
static int read_device(void *context,int slot,uint8_t out[GH_CAMPAIGN_RECORD_BYTES]){
    Device *d=context;assert(slot==0||slot==1);d->reads++;
    if(d->unavailable||(d->read_fail_mask&(1<<slot))||(d->readback_fail&&d->writes))return -1;
    int n=d->size[slot],copy=n>RECORD_BYTES?RECORD_BYTES:n;
    if(copy>0)memcpy(out,d->bytes[slot],(size_t)copy);
    return n;
}
static int write_device(void *context,int slot,const uint8_t data[GH_CAMPAIGN_RECORD_BYTES]){
    Device *d=context;assert(slot==0||slot==1);d->writes++;d->last_slot=slot;
    if(d->unavailable||d->write_fail)return 0;
    int n=d->write_prefix<0?RECORD_BYTES:d->write_prefix;
    assert(n>=0&&n<=RECORD_BYTES);
    memcpy(d->bytes[slot],data,(size_t)n);
    if(!d->keep_length||!d->size[slot])d->size[slot]=n;
    if(d->corrupt&&n)d->bytes[slot][n-1]^=0x80;
    return n==RECORD_BYTES||d->lie;
}
static void boot(GhCampaignStore *s,Device *d){
    gh_init();
    gh_campaign_store_open(s,(GhCampaignStoreIO){d,read_device,write_device});
}
static void cursor_zero_and_unchanged(void){
    Device d=empty_device();GhCampaignStore s;
    boot(&s,&d);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_MEMORY);
    CHECK(gh_campaign_store_take_io(&s)==1);
    CHECK(!gh_campaign_store_take_io(&s));
    gh_campaign_store_poll(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    CHECK(d.writes==1&&d.size[0]==RECORD_BYTES&&d.size[1]==0);
    CHECK(u32(d.bytes[0]+8)==1);
    CHECK(gh_campaign_store_take_io(&s)==1);
    for(int i=0;i<120;i++)gh_campaign_store_poll(&s);
    CHECK(d.writes==1&&!gh_campaign_store_take_io(&s));
    boot(&s,&d);
    CHECK(gh_campaign_cursor()==0&&cart()==0);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    (void)gh_campaign_store_take_io(&s);gh_campaign_store_poll(&s);
    CHECK(d.writes==1&&!gh_campaign_store_take_io(&s));
    puts("GH_STORAGE_PASS cursor zero is durable; unchanged polls perform no I/O");
}
static void latest_valid_decoded_checkpoint(void){
    Device d=empty_device();GhCampaignStore s;
    seed(&d,0,9,250,3);seed(&d,1,10,251,7);boot(&s,&d);
    CHECK(gh_campaign_cursor()==251&&cart()==7);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    d.bytes[1][20]^=1;boot(&s,&d);
    CHECK(gh_campaign_cursor()==250&&cart()==3);
    progress(252,9);gh_campaign_store_poll(&s);
    CHECK(d.last_slot==1&&u32(d.bytes[1]+8)==11);
    boot(&s,&d);CHECK(gh_campaign_cursor()==252&&cart()==9);
    /* A new record can legitimately contain zero; do not apply an older,
       higher-cursor candidate before asking the core to restore zero. */
    seed(&d,0,12,1007,24);seed(&d,1,13,0,0);boot(&s,&d);
    CHECK(gh_campaign_cursor()==0&&cart()==0);
    puts("GH_STORAGE_PASS newest valid generation; corrupt fallback; zero checkpoint selection");
}
static void invalid_inner_codec_falls_back(void){
    Device d=empty_device();GhCampaignStore s;
    seed(&d,0,4,500,2);seed(&d,1,5,1008,25);boot(&s,&d);
    CHECK(gh_campaign_cursor()==500&&cart()==2);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    /* Outer CRC alone is insufficient: reject corrupt inner payload too. */
    seed(&d,1,6,1007,24);d.bytes[1][12+5]=1;
    put32(d.bytes[1]+28,crc32(d.bytes[1],28));boot(&s,&d);
    CHECK(gh_campaign_cursor()==500&&cart()==2);
    d.size[0]=0;boot(&s,&d);
    CHECK(gh_campaign_cursor()==0&&cart()==0);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    puts("GH_STORAGE_PASS real codec bounds/reserved bytes are checked after envelope validation");
}
static void every_truncated_record(void){
    for(int length=0;length<RECORD_BYTES;length++){
        Device d=empty_device();GhCampaignStore s;
        seed(&d,0,2,251,4);seed(&d,1,3,502,8);d.size[1]=length;
        boot(&s,&d);CHECK(gh_campaign_cursor()==251&&cart()==4);
    }
    Device d=empty_device();GhCampaignStore s;
    seed(&d,0,2,251,4);seed(&d,1,3,502,8);d.size[1]=RECORD_BYTES+1;
    boot(&s,&d);CHECK(gh_campaign_cursor()==251&&cart()==4);
    puts("GH_STORAGE_PASS all 32 truncated lengths and oversized records preserve prior checkpoint");
}
static void every_torn_write(void){
    for(int prefix=0;prefix<RECORD_BYTES;prefix++){
        Device d=empty_device();GhCampaignStore s;uint8_t previous[RECORD_BYTES];
        seed(&d,0,7,250,2);seed(&d,1,8,251,3);memcpy(previous,d.bytes[1],sizeof previous);
        boot(&s,&d);progress(252,4);
        d.write_prefix=prefix;d.keep_length=1;gh_campaign_store_poll(&s);
        CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
        CHECK(!memcmp(previous,d.bytes[1],sizeof previous));
        boot(&s,&d);CHECK(gh_campaign_cursor()==251&&cart()==3);
        d.write_prefix=-1;progress(253,5);gh_campaign_store_poll(&s);
        CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
        boot(&s,&d);CHECK(gh_campaign_cursor()==253&&cart()==5);
    }
    puts("GH_STORAGE_PASS all 32 torn-write prefixes preserve last-good slot and recover after reboot");
}
static void no_retry_storm_after_failure(void){
    Device d=empty_device();GhCampaignStore s;boot(&s,&d);
    progress(1,2);gh_campaign_store_poll(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    uint8_t previous[RECORD_BYTES];memcpy(previous,d.bytes[0],sizeof previous);
    progress(2,3);d.write_fail=1;gh_campaign_store_poll(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(gh_campaign_store_take_io(&s)==1);
    int writes=d.writes,reads=d.reads;
    for(int i=0;i<120;i++)gh_campaign_store_poll(&s);
    CHECK(d.writes==writes&&d.reads==reads&&!gh_campaign_store_take_io(&s));
    CHECK(!memcmp(previous,d.bytes[0],sizeof previous));
    d.write_fail=0;progress(3,4);gh_campaign_store_poll(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(d.writes==writes&&d.reads==reads&&!gh_campaign_store_take_io(&s));
    gh_campaign_store_retry(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    CHECK(d.writes==writes+1&&d.reads==reads+3&&gh_campaign_store_take_io(&s)==1);
    CHECK(!memcmp(previous,d.bytes[0],sizeof previous));
    boot(&s,&d);CHECK(gh_campaign_cursor()==3&&cart()==4);
    puts("GH_STORAGE_PASS changed progress cannot retry uncertain media until explicit reconciliation");
}
static void readback_is_required(void){
    for(int fault=0;fault<3;fault++){
        Device d=empty_device();GhCampaignStore s;boot(&s,&d);
        progress(1,1);gh_campaign_store_poll(&s);
        uint8_t previous[RECORD_BYTES];memcpy(previous,d.bytes[0],sizeof previous);
        progress(2,2);
        if(fault==0){d.write_prefix=18;d.lie=1;}
        if(fault==1)d.corrupt=1;
        if(fault==2)d.readback_fail=1;
        gh_campaign_store_poll(&s);
        CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
        CHECK(!memcmp(previous,d.bytes[0],sizeof previous));
        CHECK(gh_campaign_store_take_io(&s)==1);
        int writes=d.writes;gh_campaign_store_poll(&s);
        CHECK(d.writes==writes&&!gh_campaign_store_take_io(&s));
        d.write_prefix=-1;d.lie=d.corrupt=d.readback_fail=0;
        progress(3,3);gh_campaign_store_poll(&s);
        CHECK(d.writes==writes&&!gh_campaign_store_take_io(&s));
        gh_campaign_store_retry(&s);
        CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
        boot(&s,&d);CHECK(gh_campaign_cursor()==3&&cart()==3);
    }
    puts("GH_STORAGE_PASS false write success, corrupt bytes and failed readback never acknowledge save");
}
static void generation_wrap(void){
    Device d=empty_device();GhCampaignStore s;
    seed(&d,0,UINT32_MAX,1004,7);seed(&d,1,0,1005,8);boot(&s,&d);
    CHECK(gh_campaign_cursor()==1005&&cart()==8);
    progress(1006,9);gh_campaign_store_poll(&s);
    CHECK(d.last_slot==0&&u32(d.bytes[0]+8)==1);
    boot(&s,&d);CHECK(gh_campaign_cursor()==1006&&cart()==9);
    puts("GH_STORAGE_PASS generation wrap preserves newest checkpoint");
}
static void unread_boot_slots_are_never_replaced(void){
    Device d=empty_device();GhCampaignStore s;uint8_t old[2][RECORD_BYTES];
    seed(&d,0,99,752,4);seed(&d,1,100,753,5);memcpy(old,d.bytes,sizeof old);
    d.unavailable=1;boot(&s,&d);gh_campaign_store_poll(&s);
    d.unavailable=0;
    gh_campaign_resume();CHECK(gh_campaign_begin_job(0)&&gh_campaign_complete_job(0));
    gh_campaign_store_poll(&s);
    CHECK(!memcmp(old,d.bytes,sizeof old));
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(d.writes==0);
    gh_campaign_suspend();gh_campaign_store_retry(&s);
    CHECK(gh_campaign_cursor()==753&&cart()==5);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    CHECK(d.writes==0&&!memcmp(old,d.bytes,sizeof old));
    boot(&s,&d);CHECK(gh_campaign_cursor()==753&&cart()==5);
    puts("GH_STORAGE_PASS unknown boot records survive lower progress and retry restores prior 753");
}
static void failed_recovery_and_active_retry_never_write(void){
    Device d=empty_device();GhCampaignStore s;uint8_t old[2][RECORD_BYTES];
    seed(&d,0,99,752,4);seed(&d,1,100,753,5);memcpy(old,d.bytes,sizeof old);
    d.read_fail_mask=2;boot(&s,&d);
    CHECK(gh_campaign_cursor()==752&&cart()==4);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    (void)gh_campaign_store_take_io(&s);
    int reads=d.reads;progress(754,6);gh_campaign_store_poll(&s);
    CHECK(d.writes==0&&d.reads==reads&&!gh_campaign_store_take_io(&s));
    gh_campaign_store_retry(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&d.writes==0);
    CHECK(gh_campaign_cursor()==754&&cart()==6&&d.reads==reads+2);
    CHECK(gh_campaign_store_take_io(&s)==1&&!memcmp(old,d.bytes,sizeof old));
    d.read_fail_mask=0;gh_campaign_resume();CHECK(gh_campaign_active());reads=d.reads;
    gh_campaign_store_retry(&s);gh_campaign_store_poll(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(d.writes==0&&d.reads==reads&&!gh_campaign_store_take_io(&s));
    CHECK(!memcmp(old,d.bytes,sizeof old));
    gh_campaign_suspend();gh_campaign_store_retry(&s);
    CHECK(gh_campaign_cursor()==754&&cart()==6&&d.writes==1&&d.last_slot==0);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    CHECK(!memcmp(old[1],d.bytes[1],RECORD_BYTES));
    boot(&s,&d);CHECK(gh_campaign_cursor()==754&&cart()==6);
    puts("GH_STORAGE_PASS one unread slot, failed recovery and active retry never overwrite records");
}
static void final_clear_retry_preserves_completion(void){
    for(int fault=0;fault<2;fault++){
        Device d=empty_device();GhCampaignStore s;uint8_t previous[RECORD_BYTES];
        seed(&d,0,19,1005,4);seed(&d,1,20,1006,5);memcpy(previous,d.bytes[1],sizeof previous);
        boot(&s,&d);gh_campaign_resume();
        CHECK(gh_campaign_begin_job(5)&&gh_campaign_complete_job(5));
        CHECK(gh_campaign_cursor()==1007);
        if(fault==0)d.write_fail=1;else d.readback_fail=1;
        gh_campaign_store_poll(&s);
        CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
        CHECK(!memcmp(previous,d.bytes[1],sizeof previous));
        CHECK(gh_campaign_store_take_io(&s)==1);
        int writes=d.writes,reads=d.reads;
        d.write_fail=d.readback_fail=0;
        for(int i=0;i<120;i++)gh_campaign_store_poll(&s);
        CHECK(d.writes==writes&&d.reads==reads&&!gh_campaign_store_take_io(&s));
        gh_campaign_suspend();gh_campaign_store_retry(&s);
        CHECK(gh_campaign_cursor()==1007&&gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
        CHECK(d.writes==writes+(fault==0)&&gh_campaign_store_take_io(&s)==1);
        CHECK(!memcmp(previous,d.bytes[1],sizeof previous));
        writes=d.writes;reads=d.reads;gh_campaign_store_poll(&s);
        CHECK(d.writes==writes&&d.reads==reads&&!gh_campaign_store_take_io(&s));
        boot(&s,&d);CHECK(gh_campaign_cursor()==1007&&cart()==5);
    }
    puts("GH_STORAGE_PASS final clear 1007 survives explicit write/readback-failure retries");
}
static void unavailable_storage_does_not_stop_play(void){
    Device d=empty_device();GhCampaignStore s;d.unavailable=1;boot(&s,&d);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    gh_campaign_resume();CHECK(gh_campaign_active()&&gh_campaign_job()==0);
    CHECK(gh_campaign_begin_job(0)&&gh_campaign_complete_job(0));
    gh_campaign_store_poll(&s);
    CHECK(gh_campaign_cursor()==1&&gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(gh_campaign_store_take_io(&s)==1);
    int writes=d.writes;gh_campaign_store_poll(&s);CHECK(d.writes==writes);
    d.unavailable=0;gh_campaign_suspend();gh_campaign_store_retry(&s);
    CHECK(gh_campaign_cursor()==1&&gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    /* Successful readback must work while a mission is active: calling the
       boot-only restore API as a validator would incorrectly reject it. */
    progress(251,4);gh_campaign_resume();
    CHECK(gh_campaign_job()==1);
    gh_campaign_store_poll(&s);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED&&gh_campaign_active());
    boot(&s,&d);CHECK(gh_campaign_cursor()==251&&cart()==4);
    puts("GH_STORAGE_PASS missing storage leaves real mission playable; active-game saves succeed");
}

/* Real stdio adapter, confined to a disposable directory in this process. */
static const char *sd_volume_root=".";
#define __3DS__ 1
#define GH_CAMPAIGN_SD_ROOT sd_volume_root
#define GH_CAMPAIGN_SD_PARENT "."
#define GH_CAMPAIGN_SD_DIRECTORY "."
#define gh_campaign_storage_init sd_init
#define gh_campaign_storage_poll sd_poll
#define gh_campaign_storage_retry sd_retry
#define gh_campaign_storage_did_io sd_take_io
#include "../3ds/campaign_save.h"
#undef gh_campaign_storage_init
#undef gh_campaign_storage_poll
#undef gh_campaign_storage_retry
#undef gh_campaign_storage_did_io
#undef __3DS__
static void sd_files_and_failure(void){
    char before[4096],directory[]="/tmp/gh-campaign-storage-XXXXXX";
    CHECK(getcwd(before,sizeof before)!=NULL&&mkdtemp(directory)!=NULL);
    CHECK(chdir(directory)==0);gh_init();sd_init();progress(251,4);sd_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    struct stat info;CHECK(!stat("campaign-a.sav",&info)&&info.st_size==RECORD_BYTES);
    CHECK(sd_take_io()==1&&!sd_take_io());sd_poll();CHECK(!sd_take_io());
    /* The alternate path is unwritable; preserve the first actual file. */
    CHECK(!mkdir("campaign-b.sav",0700));progress(502,6);sd_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(sd_take_io()==1);sd_poll();CHECK(!sd_take_io());
    CHECK(!rmdir("campaign-b.sav"));progress(503,7);sd_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&!sd_take_io());
    sd_retry();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    gh_init();sd_init();CHECK(gh_campaign_cursor()==503&&cart()==7);
    FILE *file=fopen("campaign-b.sav","wb");CHECK(file!=NULL);
    CHECK(fwrite("GHCJ",1,4,file)==4&&fclose(file)==0);
    gh_init();sd_init();CHECK(gh_campaign_cursor()==251&&cart()==4);
    progress(252,5);sd_poll();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    file=fopen("campaign-b.sav","wb");CHECK(file!=NULL&&fclose(file)==0);
    gh_init();sd_init();CHECK(gh_campaign_cursor()==251&&cart()==4);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    progress(253,6);sd_poll();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    gh_init();sd_init();CHECK(gh_campaign_cursor()==253&&cart()==6);
    CHECK(!unlink("campaign-a.sav")&&!unlink("campaign-b.sav"));
    CHECK(!chdir(before)&&!rmdir(directory));
    puts("GH_STORAGE_SD_PASS real files, explicit retry, known empty/truncated inactive-file recovery");
}
static void sd_missing_volume_preserves_unseen_progress(void){
    char before[4096],directory[]="/tmp/gh-campaign-volume-XXXXXX";
    CHECK(getcwd(before,sizeof before)!=NULL&&mkdtemp(directory)!=NULL);
    CHECK(chdir(directory)==0);sd_volume_root="./missing-volume";
    gh_init();sd_init();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(sd_take_io()==1);progress(1,0);
    for(int i=0;i<120;i++)sd_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&!sd_take_io());
    CHECK(access("campaign-a.sav",F_OK)<0&&access("campaign-b.sav",F_OK)<0);
    sd_retry();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(access("campaign-a.sav",F_OK)<0&&access("campaign-b.sav",F_OK)<0);
    /* Reattach a card containing a much later save. Normal polls remain
       blocked; the explicit retry must read it before replacing anything. */
    Device d=empty_device();seed(&d,0,99,752,4);seed(&d,1,100,753,5);
    for(int slot=0;slot<2;slot++){
        FILE *file=fopen(slot?"campaign-b.sav":"campaign-a.sav","wb");CHECK(file!=NULL);
        CHECK(fwrite(d.bytes[slot],1,RECORD_BYTES,file)==RECORD_BYTES&&fclose(file)==0);
    }
    sd_volume_root=".";(void)sd_take_io();sd_poll();
    CHECK(gh_campaign_cursor()==1&&!sd_take_io());
    sd_retry();CHECK(gh_campaign_cursor()==753&&cart()==5);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED&&sd_take_io()==1);
    for(int slot=0;slot<2;slot++){
        uint8_t data[RECORD_BYTES];FILE *file=fopen(slot?"campaign-b.sav":"campaign-a.sav","rb");
        CHECK(file!=NULL&&fread(data,1,sizeof data,file)==sizeof data&&fclose(file)==0);
        CHECK(!memcmp(data,d.bytes[slot],sizeof data));
    }
    gh_init();sd_init();CHECK(gh_campaign_cursor()==753&&cart()==5);
    CHECK(!unlink("campaign-a.sav")&&!unlink("campaign-b.sav"));
    CHECK(!chdir(before)&&!rmdir(directory));
    puts("GH_STORAGE_SD_PASS unavailable volume is unknown; explicit recovery preserves unseen 753");
}

/* KallistiOS public vmufs API: it allocates complete files, reports -2
   only for a missing filename, and reports setup/data errors separately.
   Journal selection, codec and production device checks remain real. */
typedef struct { struct { uint32_t functions; } info; } maple_device_t;
#define MAPLE_FUNC_MEMCARD 0x02000000u
#define VMUFS_OVERWRITE 1
static maple_device_t vmu_device;
static struct {
    uint8_t bytes[2][512];
    int size[2],exists[2],available,prefix,write_result,reads,writes,enum_calls;
    int read_error_mask,read_error_code,readback_fail;
} vmu;
static int vmu_slot(const char *name){
    return !strcmp(name,"GHCAMP_A")?0:!strcmp(name,"GHCAMP_B")?1:-1;
}
maple_device_t *maple_enum_dev(int port,int unit){
    assert(port==0&&unit==1);vmu.enum_calls++;
    return vmu.available?&vmu_device:NULL;
}
int vmufs_read(maple_device_t *device,const char *name,void **outbuf,int *outsize){
    int slot=vmu_slot(name);assert(device==&vmu_device&&slot>=0);
    assert(device->info.functions&MAPLE_FUNC_MEMCARD);vmu.reads++;
    if(!vmu.available)return -1;
    if(vmu.read_error_mask&(1<<slot))return vmu.read_error_code;
    if(vmu.readback_fail&&vmu.writes)return -3;
    if(!vmu.exists[slot])return -2;
    int size=vmu.size[slot];assert(size>=0&&size<=512);
    void *block=malloc(size?(size_t)size:1);assert(block!=NULL);
    memcpy(block,vmu.bytes[slot],(size_t)size);*outbuf=block;*outsize=size;return 0;
}
int vmufs_write(maple_device_t *device,const char *name,void *data,int size,int flags){
    int slot=vmu_slot(name);assert(device==&vmu_device&&slot>=0);
    assert(device->info.functions&MAPLE_FUNC_MEMCARD);
    assert(size==512&&flags==VMUFS_OVERWRITE);vmu.writes++;
    if(!vmu.available)return -1;
    if(vmu.write_result==-7)return -7; /* full card: SDK checks space first */
    int count=vmu.prefix<0?size:vmu.prefix;assert(count>=0&&count<=size);
    memset(vmu.bytes[slot],0,sizeof vmu.bytes[slot]);
    memcpy(vmu.bytes[slot],data,(size_t)count);vmu.exists[slot]=1;vmu.size[slot]=size;
    return count<size?-4:vmu.write_result;
}
#define __sh__ 1
#define gh_campaign_storage_init vmu_init
#define gh_campaign_storage_poll vmu_poll
#define gh_campaign_storage_retry vmu_retry
#define gh_campaign_storage_did_io vmu_take_io
#include "../dreamcast/campaign_save.h"
#undef gh_campaign_storage_init
#undef gh_campaign_storage_poll
#undef gh_campaign_storage_retry
#undef gh_campaign_storage_did_io
#undef __sh__
static void vmu_blocks_and_failure(void){
    memset(&vmu,0,sizeof vmu);vmu.available=1;vmu.prefix=-1;
    vmu_device.info.functions=MAPLE_FUNC_MEMCARD;
    gh_init();vmu_init();progress(251,4);vmu_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED&&vmu.size[0]==512);
    CHECK(vmu.writes==1&&vmu.reads==3);
    uint8_t previous[512];memcpy(previous,vmu.bytes[0],sizeof previous);
    progress(502,6);vmu.prefix=20;vmu_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(!memcmp(previous,vmu.bytes[0],sizeof previous));
    gh_init();vmu_init();CHECK(gh_campaign_cursor()==251&&cart()==4);
    vmu.prefix=-1;vmu.write_result=-6;progress(503,7);vmu_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(!memcmp(previous,vmu.bytes[0],sizeof previous));
    CHECK(vmu_take_io()==1);vmu_poll();CHECK(!vmu_take_io());
    vmu.write_result=0;progress(504,8);int writes=vmu.writes;vmu_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&vmu.writes==writes&&!vmu_take_io());
    vmu_retry();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    gh_init();vmu_init();CHECK(gh_campaign_cursor()==504&&cart()==8);
    memcpy(previous,vmu.bytes[0],sizeof previous);
    vmu.write_result=-7;progress(505,9);vmu_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(!memcmp(previous,vmu.bytes[0],sizeof previous));
    vmu.write_result=0;vmu_retry();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    gh_init();vmu_init();CHECK(gh_campaign_cursor()==505&&cart()==9);
    puts("GH_STORAGE_VMU_PASS SDK names/blocks, torn write, commit failure, full card and explicit retry");
}
static void vmu_missing_media_is_unknown(void){
    memset(&vmu,0,sizeof vmu);vmu.prefix=-1;
    gh_init();vmu_init();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(vmu.reads==0&&vmu.writes==0);
    CHECK(vmu_take_io()==1);progress(1,0);vmu_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&!vmu_take_io());
    vmu.available=1;vmu_device.info.functions=0;vmu_retry();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&vmu.reads==0&&vmu.writes==0);
    CHECK(vmu_take_io()==1);
    vmu_device.info.functions=MAPLE_FUNC_MEMCARD;vmu_retry();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED&&vmu.writes==1);
    gh_init();vmu_init();CHECK(gh_campaign_cursor()==1&&cart()==0);
    puts("GH_STORAGE_VMU_PASS missing/wrong media is unknown; confirmed absent files allow first save");
}
static void vmu_read_errors_preserve_higher_progress(void){
    for(int code=-1;code>=-3;code-=2){
        memset(&vmu,0,sizeof vmu);vmu.available=1;vmu.prefix=-1;
        vmu_device.info.functions=MAPLE_FUNC_MEMCARD;
        Device d=empty_device();seed(&d,0,99,752,4);seed(&d,1,100,753,5);
        for(int slot=0;slot<2;slot++){
            memcpy(vmu.bytes[slot],d.bytes[slot],RECORD_BYTES);
            vmu.size[slot]=512;vmu.exists[slot]=1;
        }
        uint8_t previous[2][512];memcpy(previous,vmu.bytes,sizeof previous);
        vmu.read_error_mask=3;vmu.read_error_code=code;
        gh_init();vmu_init();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
        CHECK(gh_campaign_cursor()==0&&vmu.writes==0);progress(1,0);
        (void)vmu_take_io();vmu_poll();CHECK(!vmu_take_io()&&vmu.writes==0);
        vmu_retry();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&vmu.writes==0);
        vmu.read_error_mask=0;vmu_retry();
        CHECK(gh_campaign_cursor()==753&&cart()==5);
        CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED&&vmu.writes==0);
        CHECK(!memcmp(previous,vmu.bytes,sizeof previous));
        /* A fully read malformed inactive file is replaceable, even when
           its SDK-reported size is zero. It is not an unknown I/O read. */
        vmu.size[0]=0;gh_init();vmu_init();CHECK(gh_campaign_cursor()==753);
        progress(754,6);vmu_poll();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
        gh_init();vmu_init();CHECK(gh_campaign_cursor()==754&&cart()==6);
    }
    puts("GH_STORAGE_VMU_PASS setup/data read failures preserve unseen 753; known malformed files recover");
}

/* Only the serial peripheral is simulated. The shipping DS read/write
   command sequence, offsets, page boundaries and readback are exercised. */
static struct {
    uint8_t bytes[8192];
    unsigned command,index,address,page;
    int selected,enabled,available,remaining,write_commands;
} cartridge;
void cart_bus_begin(void){cartridge.selected=0;}
void cart_bus_end(void){cartridge.selected=0;cartridge.command=0;}
int cart_bus_transfer(uint8_t value,int hold,uint8_t *result){
    *result=0;
    if(!cartridge.available){*result=255;return 1;}
    if(!cartridge.selected){
        cartridge.command=value;cartridge.index=cartridge.address=0;
        if(value==6)cartridge.enabled=1;
        if(value==2)cartridge.write_commands++;
    }else if(cartridge.command==5)*result=cartridge.enabled?2:0;
    else if(cartridge.command==3||cartridge.command==2){
        unsigned index=cartridge.index++;
        if(index==0)cartridge.address=(unsigned)value<<8;
        else if(index==1){cartridge.address|=value;cartridge.page=cartridge.address&~31u;}
        else{
            assert(cartridge.address<sizeof cartridge.bytes);
            if(cartridge.command==3)*result=cartridge.bytes[cartridge.address++];
            else{
                assert(cartridge.enabled);
                if(cartridge.remaining==0)return 0;
                if(cartridge.remaining>0)--cartridge.remaining;
                cartridge.bytes[cartridge.address]=value;
                cartridge.address=cartridge.page|((cartridge.address+1)&31u);
            }
        }
    }
    cartridge.selected=hold;
    if(!hold&&cartridge.command==2)cartridge.enabled=0;
    return 1;
}
#define ARM9 1
#define GH_HANDHELD_DS 1
#define GH_CAMPAIGN_DS_BEGIN() cart_bus_begin()
#define GH_CAMPAIGN_DS_END() cart_bus_end()
#define GH_CAMPAIGN_DS_TRANSFER(value,hold,result) cart_bus_transfer(value,hold,result)
#define gh_campaign_storage_init ds_init
#define gh_campaign_storage_poll ds_poll
#define gh_campaign_storage_retry ds_retry
#define gh_campaign_storage_did_io ds_take_io
#include "../ds/campaign_save.h"
#undef gh_campaign_storage_init
#undef gh_campaign_storage_poll
#undef gh_campaign_storage_retry
#undef gh_campaign_storage_did_io
#undef ARM9
#undef GH_HANDHELD_DS
static void ds_pages_and_original_save_protection(void){
    memset(&cartridge,0,sizeof cartridge);memset(cartridge.bytes,255,sizeof cartridge.bytes);
    memset(cartridge.bytes+64,0xa5,sizeof cartridge.bytes-64);
    cartridge.available=1;cartridge.remaining=-1;
    gh_init();ds_init();progress(250,3);ds_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED&&cartridge.write_commands==1);
    CHECK(ds_take_io()==1&&!ds_take_io());ds_poll();CHECK(!ds_take_io());
    uint8_t previous[32];memcpy(previous,cartridge.bytes,sizeof previous);
    progress(251,4);cartridge.remaining=13;ds_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(!memcmp(previous,cartridge.bytes,sizeof previous));
    cartridge.remaining=-1;gh_init();ds_init();
    CHECK(gh_campaign_cursor()==250&&cart()==3);
    progress(252,5);ds_poll();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    gh_init();ds_init();CHECK(gh_campaign_cursor()==252&&cart()==5);
    for(unsigned i=64;i<sizeof cartridge.bytes;i++)CHECK(cartridge.bytes[i]==0xa5);
    /* A loader exposing the original cartridge must never lose its save. */
    memset(cartridge.bytes,0x5a,sizeof cartridge.bytes);memcpy(cartridge.bytes,"MXS1",4);
    uint8_t original[8192];memcpy(original,cartridge.bytes,sizeof original);
    gh_init();ds_init();progress(1,0);int writes=cartridge.write_commands;ds_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(cartridge.write_commands==writes&&!memcmp(original,cartridge.bytes,sizeof original));
    puts("GH_STORAGE_DS_PASS real serial protocol, independent pages, torn write and original-save refusal");
}
static void ds_unavailable_retry_preserves_progress(void){
    memset(&cartridge,0,sizeof cartridge);memset(cartridge.bytes,255,sizeof cartridge.bytes);
    cartridge.remaining=-1;
    Device d=empty_device();seed(&d,0,99,752,4);seed(&d,1,100,753,5);
    memcpy(cartridge.bytes,d.bytes,sizeof d.bytes);
    uint8_t previous[64];memcpy(previous,cartridge.bytes,sizeof previous);
    gh_init();ds_init();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED);
    CHECK(gh_campaign_cursor()==0&&ds_take_io()==1);
    progress(1,0);cartridge.available=1;ds_poll();
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVE_FAILED&&!ds_take_io());
    CHECK(cartridge.write_commands==0&&!memcmp(previous,cartridge.bytes,sizeof previous));
    ds_retry();CHECK(gh_campaign_cursor()==753&&cart()==5);
    CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED&&ds_take_io()==1);
    CHECK(cartridge.write_commands==0&&!memcmp(previous,cartridge.bytes,sizeof previous));
    progress(754,6);ds_poll();CHECK(gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    CHECK(cartridge.write_commands==1&&!memcmp(previous+32,cartridge.bytes+32,32));
    gh_init();ds_init();CHECK(gh_campaign_cursor()==754&&cart()==6);
    puts("GH_STORAGE_DS_PASS unavailable EEPROM blocks writes until explicit higher-progress reconciliation");
}
int main(void){
    cursor_zero_and_unchanged();latest_valid_decoded_checkpoint();invalid_inner_codec_falls_back();
    every_truncated_record();every_torn_write();no_retry_storm_after_failure();
    readback_is_required();generation_wrap();unread_boot_slots_are_never_replaced();
    failed_recovery_and_active_retry_never_write();final_clear_retry_preserves_completion();
    unavailable_storage_does_not_stop_play();sd_files_and_failure();
    sd_missing_volume_preserves_unseen_progress();vmu_blocks_and_failure();
    vmu_missing_media_is_unknown();vmu_read_errors_preserve_higher_progress();
    ds_pages_and_original_save_protection();ds_unavailable_retry_preserves_progress();
    if(failures){fprintf(stderr,"GH_CAMPAIGN_STORAGE_FAIL %d groups\n",failures);return 1;}
    puts("GH_CAMPAIGN_STORAGE_PASS real codec, A/B recovery, readback and bounded retries");
    return 0;
}
