#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../core/market.h"
#include "../core/profile_storage.h"
static const uint8_t defaults[12]={0,1,1,1,1,0,1,0,0,0,0,0};
static void eel(void){for(int i=0;i<22;i++)gh_step(GH_RIGHT);gh_step(0);gh_step(GH_USE);gh_step(0);assert(gh_state()->visits&1);}
static void dumpling(void){while(gh_state()->x<164)gh_step(GH_RIGHT);gh_step(0);gh_step(GH_USE);gh_step(0);assert((gh_state()->visits&3)==3);}

/* Use the real 3DS file adapter with an isolated temporary volume. */
static const char *sd_root=".";
#define __3DS__ 1
#define GH_CAMPAIGN_SD_ROOT sd_root
#define GH_CAMPAIGN_SD_PARENT "."
#define GH_CAMPAIGN_SD_DIRECTORY "."
#define gh_campaign_storage_init sd_campaign_init
#define gh_campaign_storage_poll sd_campaign_poll
#define gh_campaign_storage_retry sd_campaign_retry
#define gh_campaign_storage_did_io sd_campaign_take_io
#define gh_profile_storage_init sd_init
#define gh_profile_storage_poll sd_poll
#define gh_profile_storage_retry sd_retry
#define gh_profile_storage_status sd_status
#define gh_profile_storage_did_io sd_take_io
#include "../3ds/profile_save.h"
#undef __3DS__
#undef gh_campaign_storage_init
#undef gh_campaign_storage_poll
#undef gh_campaign_storage_retry
#undef gh_campaign_storage_did_io
#undef gh_profile_storage_init
#undef gh_profile_storage_poll
#undef gh_profile_storage_retry
#undef gh_profile_storage_status
#undef gh_profile_storage_did_io
static void sd_files(void){
    char before[4096],dir[]="/tmp/gh-profile-sd-XXXXXX";
    assert(getcwd(before,sizeof before)&&mkdtemp(dir)&&!chdir(dir));
    uint8_t options[12];memcpy(options,defaults,12);gh_init();sd_campaign_init();sd_init(options);
    eel();sd_campaign_poll();sd_poll(options);assert(sd_status()==GH_PROFILE_SAVED);
    struct stat info;assert(!stat("profile-a.sav",&info)&&info.st_size==3584);
    uint8_t campaign[32],unchanged[32];FILE *f=fopen("campaign-a.sav","rb");
    assert(f&&fread(campaign,1,32,f)==32&&!fclose(f));
    assert(!mkdir("profile-b.sav",0700));options[0]=8;sd_poll(options);
    assert(sd_status()==GH_PROFILE_FAILED);(void)sd_take_io();dumpling();sd_poll(options);assert(!sd_take_io());
    assert(!rmdir("profile-b.sav"));sd_retry(options);assert(sd_status()==GH_PROFILE_SAVED);
    gh_init();memcpy(options,defaults,12);sd_init(options);assert(gh_state()->visits==3&&options[0]==8);
    f=fopen("campaign-a.sav","rb");assert(f&&fread(unchanged,1,32,f)==32&&!fclose(f));
    assert(!memcmp(campaign,unchanged,32));
    f=fopen("profile-b.sav","wb");assert(f&&fwrite("GHPJ",1,4,f)==4&&!fclose(f));
    gh_init();memcpy(options,defaults,12);sd_init(options);assert(gh_state()->visits==1&&options[0]==0);
    assert(!unlink("profile-a.sav")&&!unlink("profile-b.sav")&&!unlink("campaign-a.sav"));
    sd_root="./missing-volume";gh_init();sd_init(options);assert(sd_status()==GH_PROFILE_FAILED);
    eel();sd_poll(options);assert(access("profile-a.sav",F_OK)<0);sd_retry(options);assert(access("profile-a.sav",F_OK)<0);
    sd_root=".";sd_retry(options);assert(sd_status()==GH_PROFILE_SAVED&&gh_state()->visits==1);
    assert(!unlink("profile-a.sav")&&!chdir(before)&&!rmdir(dir));
    puts("GH_PROFILE_SD_PASS real A/B files, campaign-byte preservation, unwritable/truncated file and absent-volume recovery");
}

/* The serial device varies addressing width, capacity and physical page
   size. Shipping read/write/probe code runs unchanged above this bus. */
static struct {
    uint8_t bytes[32768];
    unsigned command,index,address,page,capacity,width,page_size;
    int selected,enabled,available,remaining,writes,bytes_written,low_writes;
} cartridge;
static void bus_begin(void){cartridge.selected=0;}
static void bus_end(void){cartridge.selected=0;cartridge.command=0;}
static int bus_transfer(uint8_t value,int hold,uint8_t *result){
    *result=0;if(!cartridge.available){*result=255;return 1;}
    if(!cartridge.selected){
        cartridge.command=value;cartridge.index=cartridge.address=0;
        if(value==6)cartridge.enabled=1;
        if(value==2)cartridge.writes++;
    }else if(cartridge.command==5)*result=cartridge.enabled?2:0;
    else if(cartridge.command==2||cartridge.command==3){
        unsigned index=cartridge.index++;
        if(index<cartridge.width){
            cartridge.address=((cartridge.address<<8)|value)%cartridge.capacity;
            if(index+1==cartridge.width)cartridge.page=cartridge.address&~(cartridge.page_size-1);
        }else if(cartridge.command==3){
            *result=cartridge.bytes[cartridge.address];cartridge.address=(cartridge.address+1)%cartridge.capacity;
        }else{
            assert(cartridge.enabled);
            if(!cartridge.remaining)return 0;
            if(cartridge.remaining>0)--cartridge.remaining;
            if(cartridge.address<64)cartridge.low_writes++;
            cartridge.bytes_written++;cartridge.bytes[cartridge.address]=value;
            cartridge.address=(cartridge.page|((cartridge.address+1)&(cartridge.page_size-1)))%cartridge.capacity;
        }
    }
    cartridge.selected=hold;if(!hold&&cartridge.command==2)cartridge.enabled=0;return 1;
}
#define ARM9 1
#define GH_HANDHELD_DS 1
#define GH_CAMPAIGN_DS_BEGIN() bus_begin()
#define GH_CAMPAIGN_DS_END() bus_end()
#define GH_CAMPAIGN_DS_TRANSFER(value,hold,result) bus_transfer(value,hold,result)
#define gh_campaign_storage_init ds_campaign_init
#define gh_campaign_storage_poll ds_campaign_poll
#define gh_campaign_storage_retry ds_campaign_retry
#define gh_campaign_storage_did_io ds_campaign_take_io
#define gh_profile_storage_init ds_init
#define gh_profile_storage_poll ds_poll
#define gh_profile_storage_retry ds_retry
#define gh_profile_storage_status ds_status
#define gh_profile_storage_did_io ds_take_io
#include "../ds/profile_save.h"
#undef ARM9
#undef GH_HANDHELD_DS
#undef gh_campaign_storage_init
#undef gh_campaign_storage_poll
#undef gh_campaign_storage_retry
#undef gh_campaign_storage_did_io
#undef gh_profile_storage_init
#undef gh_profile_storage_poll
#undef gh_profile_storage_retry
#undef gh_profile_storage_status
#undef gh_profile_storage_did_io
static void cart_reset(unsigned capacity,unsigned width,unsigned page){
    memset(&cartridge,0,sizeof cartridge);cartridge.capacity=capacity;cartridge.width=width;
    cartridge.page_size=page;cartridge.available=1;cartridge.remaining=-1;
    for(unsigned i=0;i<sizeof cartridge.bytes;i++)cartridge.bytes[i]=(uint8_t)(i*17u+13u);
}
static void ds_capacity_and_narrow_protocol(void){
    uint8_t options[12],before[32768];
    for(unsigned capacity=512;capacity<=32768;capacity*=2){
        cart_reset(capacity,2,32);memcpy(before,cartridge.bytes,sizeof before);
        gh_init();memcpy(options,defaults,12);ds_init(options);
        assert(gh_profile_ds_capacity==(capacity<8192?2:1));
        assert(!cartridge.low_writes&&!memcmp(before,cartridge.bytes,sizeof before));
        if(capacity<8192){
            assert(ds_status()==GH_PROFILE_CAPACITY);int writes=cartridge.writes;
            eel();for(int i=0;i<120;i++)ds_poll(options);assert(cartridge.writes==writes);
        }
    }
    for(unsigned page=1;page<=256;page*=2){
        cart_reset(512,1,page);memcpy(before,cartridge.bytes,sizeof before);
        gh_init();memcpy(options,defaults,12);ds_init(options);
        assert(gh_profile_ds_capacity==2&&ds_status()==GH_PROFILE_CAPACITY);
        assert(!cartridge.low_writes&&!memcmp(before,cartridge.bytes,sizeof before));
    }
    for(unsigned width=1;width<=2;width++)for(int original=0;original<2;original++){
        cart_reset(width==1?512:8192,width,32);memcpy(cartridge.bytes,original?"MXJ1":"MXS1",4);memcpy(before,cartridge.bytes,sizeof before);
        gh_init();ds_init(options);assert(ds_status()==GH_PROFILE_FAILED&&!cartridge.writes);
        assert(!memcmp(before,cartridge.bytes,sizeof before));
    }
    puts("GH_PROFILE_DS_PASS 512B..32KiB capacities, narrow 1..256B pages, exact probe restoration and original-save refusal");
}
static void ds_interrupted_probes(void){
    uint8_t options[12],before[32768],profile[3584];
    cart_reset(8192,2,32);memset(cartridge.bytes,255,sizeof cartridge.bytes);
    gh_init();memcpy(options,defaults,12);ds_init(options);eel();
    for(int i=0;i<112;i++)ds_poll(options);
    assert(ds_status()==GH_PROFILE_SAVED);memcpy(before,cartridge.bytes,sizeof before);
    memcpy(profile,cartridge.bytes+64,sizeof profile);
    /* The four wide probe data writes are marker/restore for address
       width and marker/restore for capacity. An interruption may leave
       unused tail padding changed, but never either journal record. */
    for(int cut=0;cut<4;cut++){
        memcpy(cartridge.bytes,before,sizeof before);cartridge.remaining=cut;
        cartridge.low_writes=0;gh_init();ds_init(options);
        assert(ds_status()==GH_PROFILE_FAILED&&!cartridge.low_writes);
        assert(!memcmp(before,cartridge.bytes,7680));
        cartridge.remaining=-1;ds_retry(options);assert(ds_status()==GH_PROFILE_SAVED&&gh_state()->visits==1);
        assert(!memcmp(profile,cartridge.bytes+64,sizeof profile)&&!memcmp(before,cartridge.bytes,64));
    }
    for(int cut=0;cut<11;cut++){
        cart_reset(512,1,16);memcpy(before,cartridge.bytes,sizeof before);cartridge.remaining=cut;
        gh_init();ds_init(options);assert(ds_status()!=GH_PROFILE_SAVED&&!cartridge.low_writes);
        assert(!memcmp(before,cartridge.bytes,64));
        cartridge.remaining=-1;ds_retry(options);
        assert(ds_status()==GH_PROFILE_CAPACITY&&!memcmp(before,cartridge.bytes,64));
    }
    puts("GH_PROFILE_DS_PASS interrupted width/capacity probes preserve both full-size journals and every legacy campaign byte");
}
static void ds_pages_and_campaign(void){
    cart_reset(8192,2,32);memset(cartridge.bytes,255,sizeof cartridge.bytes);
    uint8_t options[12],campaign[64],saved[3584];memcpy(options,defaults,12);
    gh_init();ds_campaign_init();gh_campaign_resume();assert(gh_campaign_begin_job(0)&&gh_campaign_complete_job(0));
    gh_campaign_suspend();ds_campaign_poll();assert(gh_campaign_cursor()==1&&gh_campaign_save_status()==GH_CAMPAIGN_SAVED);
    memcpy(campaign,cartridge.bytes,64);cartridge.low_writes=0;
    ds_init(options);eel();
    for(int i=0;i<112;i++){
        int pages=cartridge.writes,bytes=cartridge.bytes_written;ds_poll(options);
        assert(cartridge.writes==pages+1&&cartridge.bytes_written==bytes+32);
        assert(!memcmp(campaign,cartridge.bytes,64)&&!cartridge.low_writes);
    }
    assert(ds_status()==GH_PROFILE_SAVED);memcpy(saved,cartridge.bytes+64,sizeof saved);
    dumpling();options[0]=8;cartridge.remaining=13;ds_poll(options);
    assert(ds_status()==GH_PROFILE_FAILED&&!memcmp(saved,cartridge.bytes+64,sizeof saved));
    assert(!memcmp(campaign,cartridge.bytes,64));cartridge.remaining=-1;
    ds_retry(options);for(int i=1;i<112;i++)ds_poll(options);
    assert(ds_status()==GH_PROFILE_SAVED&&!memcmp(saved,cartridge.bytes+64,sizeof saved));
    gh_init();ds_campaign_init();memcpy(options,defaults,12);ds_init(options);
    assert(gh_campaign_cursor()==1&&gh_state()->visits==3&&options[0]==8);
    assert(!memcmp(campaign,cartridge.bytes,64)&&!cartridge.low_writes);
    puts("GH_PROFILE_DS_PASS exact campaign bytes, one verified 32B page/poll, torn inactive write and cold restore");
}

/* KallistiOS vmufs is the only mocked boundary. The seven-block profile
   and old one-block campaign keep distinct real production filenames. */
typedef struct {struct {uint32_t functions;} info;} maple_device_t;
#define MAPLE_FUNC_MEMCARD 0x02000000u
#define VMUFS_OVERWRITE 1
static maple_device_t vmu_device;
static struct {uint8_t bytes[4][3584];int size[4],exists[4],available,prefix,error,writes,read_error;} vmu;
static int vmu_slot(const char *name){
    static const char *const names[]={"GHCAMP_A","GHCAMP_B","GHPROF_A","GHPROF_B"};
    for(int i=0;i<4;i++)if(!strcmp(name,names[i]))return i;
    assert(!"unexpected VMU filename");return -1;
}
maple_device_t *maple_enum_dev(int port,int unit){assert(port==0&&unit==1);return vmu.available?&vmu_device:NULL;}
int vmufs_read(maple_device_t *device,const char *name,void **out,int *size){
    assert(device==&vmu_device);int slot=vmu_slot(name);
    if(vmu.read_error)return vmu.read_error;
    if(!vmu.exists[slot])return -2;
    *size=vmu.size[slot];*out=malloc(*size?(size_t)*size:1);assert(*out);
    memcpy(*out,vmu.bytes[slot],(size_t)*size);return 0;
}
int vmufs_write(maple_device_t *device,const char *name,void *data,int size,int flags){
    assert(device==&vmu_device&&flags==VMUFS_OVERWRITE);int slot=vmu_slot(name);
    assert(size==(slot<2?512:3584));vmu.writes++;
    if(vmu.error)return vmu.error;
    int count=vmu.prefix>=0?vmu.prefix:size;assert(count<=size);
    memcpy(vmu.bytes[slot],data,(size_t)count);vmu.size[slot]=size;vmu.exists[slot]=1;
    return count<size?-4:0;
}
#define __sh__ 1
#define gh_campaign_storage_init vmu_campaign_init
#define gh_campaign_storage_poll vmu_campaign_poll
#define gh_campaign_storage_retry vmu_campaign_retry
#define gh_campaign_storage_did_io vmu_campaign_take_io
#define gh_profile_storage_init vmu_init
#define gh_profile_storage_poll vmu_poll
#define gh_profile_storage_retry vmu_retry
#define gh_profile_storage_status vmu_status
#define gh_profile_storage_did_io vmu_take_io
#include "../dreamcast/profile_save.h"
#undef __sh__
#undef gh_campaign_storage_init
#undef gh_campaign_storage_poll
#undef gh_campaign_storage_retry
#undef gh_campaign_storage_did_io
#undef gh_profile_storage_init
#undef gh_profile_storage_poll
#undef gh_profile_storage_retry
#undef gh_profile_storage_status
#undef gh_profile_storage_did_io
static void vmu_files(void){
    memset(&vmu,0,sizeof vmu);vmu.available=1;vmu.prefix=-1;vmu_device.info.functions=MAPLE_FUNC_MEMCARD;
    uint8_t options[12],campaign[512],good[3584];memcpy(options,defaults,12);
    gh_init();vmu_campaign_init();vmu_init(options);eel();vmu_campaign_poll();vmu_poll(options);
    assert(vmu_status()==GH_PROFILE_SAVED&&vmu.size[0]==512&&vmu.size[2]==3584);
    memcpy(campaign,vmu.bytes[0],512);memcpy(good,vmu.bytes[2],3584);
    dumpling();options[0]=8;vmu.prefix=250;vmu_poll(options);assert(vmu_status()==GH_PROFILE_FAILED);
    assert(!memcmp(good,vmu.bytes[2],3584)&&!memcmp(campaign,vmu.bytes[0],512));
    vmu.prefix=-1;vmu.error=-7;vmu_retry(options);assert(vmu_status()==GH_PROFILE_FAILED);
    assert(!memcmp(good,vmu.bytes[2],3584));vmu.error=0;vmu_retry(options);assert(vmu_status()==GH_PROFILE_SAVED);
    gh_init();memcpy(options,defaults,12);vmu_init(options);assert(gh_state()->visits==3&&options[0]==8);
    vmu.read_error=-3;gh_init();vmu_init(options);assert(vmu_status()==GH_PROFILE_FAILED);
    int writes=vmu.writes;eel();vmu_poll(options);assert(vmu.writes==writes);
    vmu.read_error=0;vmu_retry(options);assert(vmu_status()==GH_PROFILE_SAVED&&gh_state()->visits==3&&vmu.writes==writes);
    vmu.available=0;gh_init();vmu_init(options);assert(vmu_status()==GH_PROFILE_FAILED);
    vmu.available=1;vmu_device.info.functions=0;vmu_retry(options);assert(vmu_status()==GH_PROFILE_FAILED);
    vmu_device.info.functions=MAPLE_FUNC_MEMCARD;vmu_retry(options);assert(vmu_status()==GH_PROFILE_SAVED);
    assert(!memcmp(campaign,vmu.bytes[0],512));
    puts("GH_PROFILE_VMU_PASS seven-block names, old campaign preservation, torn/full card, missing/wrong device and read-error recovery");
}
int main(void){sd_files();ds_capacity_and_narrow_protocol();ds_interrupted_probes();ds_pages_and_campaign();vmu_files();puts("GH_PROFILE_DEVICES_PASS actual SD/DS/VMU adapters");return 0;}
