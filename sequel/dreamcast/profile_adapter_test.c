#define _POSIX_C_SOURCE 200809L
/* Execute the shipping Dreamcast main in two fresh processes. Only KOS
   device/display/audio boundaries are simulated; gameplay and saves are
   real, and the controller earns every record used by this route. */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define maple_device_t StubControllerDevice
#define maple_enum_type unused_controller_enum
#define maple_dev_status unused_controller_status
#include <kos.h>
#undef maple_device_t
#undef maple_enum_type
#undef maple_dev_status
typedef struct {struct {uint32_t functions;} info;} maple_device_t;
enum { MAPLE_FUNC_MEMCARD=0x02000000,VMUFS_OVERWRITE=1,
       DM_640x480=1,PM_RGB565=2,PVR_LIST_OP_POLY=0,PVR_FILTER_NONE=0,VID_PAL=8 };
static struct {unsigned flags;} display,*vid_mode=&display;
static unsigned frame;
static void vid_set_mode(int mode,int format){assert(mode==DM_640x480&&format==PM_RGB565);}
static void vid_waitvbl(void){}
static unsigned pvr_get_vbl_count(void){return frame;}
maple_device_t *maple_enum_type(int port,int function);
void *maple_dev_status(maple_device_t *device);
maple_device_t *maple_enum_dev(int port,int unit);
int vmufs_read(maple_device_t *device,const char *name,void **out,int *size);
int vmufs_write(maple_device_t *device,const char *name,void *data,int size,int flags);
#define __sh__ 1
#define main gh_dc_program
#include "main.c"
#undef main
#undef __sh__
int stub_snd_plays;
enum { TRIGGER_L=1u<<20 };
static struct {unsigned keys;int frames;} commands[256];
static int command_count,command_index,remaining,phase,vertices;
static float first_vertex_x;
static unsigned held;
static maple_device_t controller,card={{MAPLE_FUNC_MEMCARD}};
static cont_state_t pad;
static const Yard *observed_yard;
static void command(unsigned keys,int frames){assert(command_count<256);commands[command_count].keys=keys;commands[command_count++].frames=frames;}
static void press(unsigned keys){command(keys,2);command(0,2);}
static void finish(void){
    assert(gh_state()->visits==1&&observed_yard&&observed_yard->settings==15);
    const int expected[]={3,2,2,2,3,3};
    for(int i=0;i<6;i++)assert(yp_value(observed_yard,i)==expected[i]);
    assert(observed_yard->profileSave==GH_PROFILE_SAVED&&!sound_enabled()&&first_vertex_x==32);
    if(phase)assert(gh_state()->x==32);
    _exit(0);
}
maple_device_t *maple_enum_type(int port,int function){
    assert(port==0&&function==MAPLE_FUNC_CONTROLLER);
    if(!remaining){
        if(command_index==command_count)finish();
        held=commands[command_index].keys;remaining=commands[command_index++].frames;
    }
    remaining--;frame++;
    pad=(cont_state_t){.buttons=held&~TRIGGER_L,.ltrig=held&TRIGGER_L?255:0};
    return &controller;
}
void *maple_dev_status(maple_device_t *device){assert(device==&controller);return &pad;}
maple_device_t *maple_enum_dev(int port,int unit){assert(port==0&&unit==1);return &card;}
int vmufs_read(maple_device_t *device,const char *name,void **out,int *size){
    assert(device==&card);FILE *f=fopen(name,"rb");if(!f)return errno==ENOENT?-2:-1;
    if(fseek(f,0,SEEK_END)){fclose(f);return -1;}long n=ftell(f);
    assert(n==512||n==3584);rewind(f);*out=malloc((size_t)n);assert(*out);
    size_t got=fread(*out,1,(size_t)n,f);int closed=fclose(f);*size=(int)n;
    if(got!=(size_t)n||closed){free(*out);*out=NULL;return -1;}return 0;
}
int vmufs_write(maple_device_t *device,const char *name,void *data,int size,int flags){
    assert(device==&card&&flags==VMUFS_OVERWRITE&&(size==512||size==3584));
    FILE *f=fopen(name,"wb");if(!f)return -1;size_t written=fwrite(data,1,(size_t)size,f);
    int flushed=fflush(f),closed=fclose(f);return written==(size_t)size&&!flushed&&!closed?0:-1;
}
void pvr_init_defaults(void){}
pvr_ptr_t pvr_mem_malloc(size_t n){return calloc(1,n);}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,int list,int format,int w,int h,pvr_ptr_t p,int filter){
    (void)list;(void)format;(void)w;(void)h;(void)filter;memset(c,0,sizeof *c);c->txr.ptr=p;
}
void pvr_poly_compile(pvr_poly_hdr_t *h,pvr_poly_cxt_t *c){h->ptr=c->txr.ptr;}
void pvr_txr_load(const void *src,pvr_ptr_t dst,uint32 n){memcpy(dst,src,n);}
void pvr_wait_ready(void){}
void pvr_scene_begin(void){vertices=0;}
void pvr_list_begin(int list){assert(list==PVR_LIST_OP_POLY);}
int pvr_prim(void *data,int size){
    if(size==(int)sizeof(pvr_vertex_t)){if(!vertices)first_vertex_x=((pvr_vertex_t *)data)->x;vertices++;}
    return 0;
}
void pvr_list_finish(void){}
void pvr_scene_finish(void){}
void yard_draw(const Yard *y){observed_yard=y;}
static void enter_city(int configure){
    press(CONT_START);
    if(configure){
        press(TRIGGER_L);for(int i=0;i<4;i++)press(CONT_DPAD_DOWN);
        press(CONT_A);press(CONT_DPAD_UP); /* TV-safe display, back to City. */
    }else for(int i=0;i<3;i++)press(CONT_DPAD_DOWN);
    press(CONT_A);
}
static void run_process(int reload){
    phase=reload;command_count=0;
    if(!reload){command(CONT_DPAD_RIGHT,22);press(CONT_X);command(0,4);}
    else{command(CONT_DPAD_RIGHT,4);press(CONT_START|CONT_Y);command(0,4);}
    enter_city(!reload);
    if(!reload){
        press(CONT_START);
        for(int i=0;i<4;i++){press(CONT_A);press(CONT_DPAD_DOWN);}
        press(CONT_A);press(CONT_A);press(CONT_DPAD_DOWN);
        for(int i=0;i<3;i++){press(CONT_A);press(CONT_DPAD_DOWN);}
        press(CONT_A);press(CONT_A);press(CONT_A);press(CONT_DPAD_DOWN);
        press(CONT_A);press(CONT_A);
    }
    command(0,4);
    pid_t child=fork();assert(child>=0);
    if(!child){gh_dc_program();_exit(2);}
    int status;assert(waitpid(child,&status,0)==child&&WIFEXITED(status)&&WEXITSTATUS(status)==0);
}
static void read_record(const char *name,uint8_t *out,size_t n){
    FILE *f=fopen(name,"rb");assert(f&&fread(out,1,n,f)==n&&fgetc(f)==EOF&&!fclose(f));
}
int main(void){
    char before[4096],dir[]="/tmp/gh-dc-profile-XXXXXX";
    assert(getcwd(before,sizeof before)&&mkdtemp(dir)&&!chdir(dir));
    run_process(0);uint8_t saved[2][3584],after[2][3584],campaign[512],campaign_after[512];
    read_record("GHPROF_A",saved[0],3584);read_record("GHPROF_B",saved[1],3584);read_record("GHCAMP_A",campaign,512);
    run_process(1);read_record("GHPROF_A",after[0],3584);read_record("GHPROF_B",after[1],3584);read_record("GHCAMP_A",campaign_after,512);
    assert(!memcmp(saved,after,sizeof saved)&&!memcmp(campaign,campaign_after,sizeof campaign));
    assert(!unlink("GHPROF_A")&&!unlink("GHPROF_B")&&!unlink("GHCAMP_A")&&!chdir(before)&&!rmdir(dir));
    puts("GH_DC_PROFILE_ADAPTER_PASS actual main, public earned visit/ten Options/mute/display, fresh-process reload and native Restart; unchanged VMU bytes");
    return 0;
}
