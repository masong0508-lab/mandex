/* Small DS geometry-engine backend. Register layouts and texture formats
   follow devkitPro/libnds include/nds/arm9/{video.h,videoGL.h}. No libnds
   allocator or second engine copy is required by the bare-metal runtime. */
#include "yard_gpu.h"
#include "../handheld/yard_render.h"
#include <nds.h>

/* Host verification supplies guarded register/VRAM storage through this
   address seam; ROMs still issue the same direct volatile accesses. */
#ifndef GH_DS_GPU_ADDRESS
#define GH_DS_GPU_ADDRESS(a) ((uintptr_t)(a))
#endif
#define R8(a) (*(volatile uint8_t *)GH_DS_GPU_ADDRESS(a))
#define R16(a) (*(volatile uint16_t *)GH_DS_GPU_ADDRESS(a))
#define R32(a) (*(volatile uint32_t *)GH_DS_GPU_ADDRESS(a))
#define G_CONTROL R16(0x04000060)
#define G_STATUS R32(0x04000600)
#define G_MATRIX R32(0x04000440)
#define G_IDENTITY R32(0x04000454)
#define G_LOAD R32(0x04000458)
#define G_COLOR R32(0x04000480)
#define G_TEXCOORD R32(0x04000488)
#define G_VERTEX R32(0x0400048c)
#define G_POLY R32(0x040004a4)
#define G_TEXTURE R32(0x040004a8)
#define G_PALETTE R32(0x040004ac)
#define G_BEGIN R32(0x04000500)
#define G_END R32(0x04000504)
#define G_FLUSH R32(0x04000540)
enum { MATERIALS=7,DIRECTIONS=32,TEXTURE_BYTES=192,
       PALETTE_BYTES=32,ATLAS_BYTES=MATERIALS*DIRECTIONS*TEXTURE_BYTES,
       PALETTE_BANK_BYTES=64*1024,
       POLY_OPAQUE=(31<<16)|(3<<6),TEXTURE_FLAGS=(3<<26)|(3<<16) };
_Static_assert(PALETTE_BYTES+ATLAS_BYTES<=PALETTE_BANK_BYTES,
               "DS lighting cache must fit beside the VRAM E palette");
static uint8_t saved_d,saved_e,atlas_ready;
static GhDsGpuStats stats;
static uint8_t light_average[MATERIALS*DIRECTIONS];

static unsigned rgb15(unsigned c){return ((c>>19)&31)|((c>>6)&992)|((c<<7)&31744);}
static int bounded(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
static uint32_t packed(int x,int y){return (uint16_t)x|((uint32_t)(uint16_t)y<<16);}
static void vertex(int x,int y,int z){G_VERTEX=packed(x,y);G_VERTEX=(uint16_t)z;}
static void matrix(unsigned mode,const int32_t m[16]){
    G_MATRIX=mode;for(int i=0;i<16;i++)G_LOAD=(uint32_t)m[i];
}
static void direction(int d,int *u,int *v,int *n){
    static const int8_t xx[]={1,1,0,-1,-1,-1,0,1},yy[]={0,1,1,1,0,-1,-1,-1};
    static const int8_t height[]={-104,-40,40,104};
    int band=d>>3,angle=d&7,r=(band==0||band==3)?73:120;
    if(angle&1)r=(r*181)>>8;
    *u=xx[angle]*r;*v=yy[angle]*r;*n=height[band];
}
static int direction_index(int u,int v,int n){
    int au=u<0?-u:u,av=v<0?-v:v,angle;
    if(av*256<au*106)angle=u<0?4:0;
    else if(au*256<av*106)angle=v<0?6:2;
    else angle=v<0?(u<0?5:7):(u<0?3:1);
    return (n< -64?0:n<0?1:n<64?2:3)*8+angle;
}
static void textures(volatile uint16_t *atlas,volatile uint16_t *palette){
    /* Four-bit lighting indices retain the same 16 response levels as the
       CPU path. Filtered normals, rather than random color grain, generate
       all three mip levels. 43,008 texture bytes and one 32-byte palette. */
    for(int m=0;m<MATERIALS;m++)for(int d=0;d<DIRECTIONS;d++){
        int lu,lv,ln;direction(d,&lu,&lv,&ln);
        unsigned average=0;
        unsigned at=(unsigned)(m*DIRECTIONS+d)*TEXTURE_BYTES/2;
        for(int level=0;level<3;level++){
            int side=level?8:16;
            for(int y=0;y<side;y++)for(int x=0;x<side;x+=4){
                unsigned word=0;
                for(int k=0;k<4;k++){
                    int u=level==2?(x+k)/2:x+k,v=level==2?y/2:y;
                    unsigned shade=yard_handheld_material_mip(m,level+1,u,v,lu,lv,ln);
                    if(level==2)average+=shade;
                    word|=shade<<(k*4);
                }
                atlas[at++]=(uint16_t)word;
            }
        }
        light_average[m*DIRECTIONS+d]=(uint8_t)((average+32)/64);
    }
    for(unsigned i=0;i<16;i++){
        unsigned gray=(55+14*i)*31/255;if(gray>31)gray=31;
        palette[i]=(uint16_t)(0x8000|gray|(gray<<5)|(gray<<10));
    }
}
void gh_ds_gpu_prepare(void){
    if(atlas_ready)return;
    /* The market uses A/B/C. E's first32 bytes are the existing palette;
       its otherwise unused tail retains the exact43,008-byte atlas across
       2D visits. Generate once before gameplay, without a main-RAM copy.
       Disabled/LCDC/texture-palette mappings retain the bank's contents. */
    uint8_t previous_e=R8(0x04000244);
    R8(0x04000244)=0x80;
    textures((volatile uint16_t *)GH_DS_GPU_ADDRESS(0x06880000+PALETTE_BYTES),
             (volatile uint16_t *)GH_DS_GPU_ADDRESS(0x06880000));
    R8(0x04000244)=previous_e;atlas_ready=1;
}
void gh_ds_gpu_enter(void){
    gh_ds_gpu_prepare();
    swiWaitForVBlank();
    saved_d=R8(0x04000243);saved_e=R8(0x04000244);
    R32(0x04000000)|=1<<7; /* blank while the shared VRAM map changes */
    R16(0x04000304)|=0x000c;
    G_STATUS=1u<<29; /* empty FIFO; no stack operations are used below */
    while(G_STATUS&(1u<<27)){}
    R8(0x04000240)=0x80;R8(0x04000244)=0x80;
    volatile uint32_t *atlas=(volatile uint32_t *)GH_DS_GPU_ADDRESS(0x06800000);
    const volatile uint32_t *cached=(const volatile uint32_t *)GH_DS_GPU_ADDRESS(0x06880000+PALETTE_BYTES);
    for(unsigned i=0;i<ATLAS_BYTES/4;i++)atlas[i]=cached[i];
    R8(0x04000240)=0x83;R8(0x04000244)=0x83;
    R8(0x04000241)=0x81;R8(0x04000243)=0x89;
    /* B and D are transparent RGB555 HUD pages. Bank C/sub stays intact. */
    volatile uint32_t *hud=(volatile uint32_t *)GH_DS_GPU_ADDRESS(0x06000000);
    for(unsigned i=0;i<2u*256*256/2;i++)hud[i]=0;
    G_CONTROL=1;G_TEXTURE=0;G_PALETTE=0;G_POLY=POLY_OPAQUE;
    R16(0x04000354)=0x7fff;R16(0x04000340)=0;
    R32(0x04000580)=0xbfff0000; /* viewport(0,0,255,191) */
    G_MATRIX=3;G_IDENTITY=0;
    R16(0x04000008)=1; /* 3D BG0 behind opaque HUD pixels in BG3 */
    R16(0x0400000e)=0x4084;
    R32(0x04000000)=0x0001090d;
}
void gh_ds_gpu_leave(void){
    swiWaitForVBlank();
    R32(0x04000000)|=1<<7;
    while(G_STATUS&(1u<<27)){}
    G_TEXTURE=0;G_CONTROL=0;
    R8(0x04000240)=0x81;R8(0x04000241)=0x89;
    R8(0x04000243)=saved_d;R8(0x04000244)=saved_e;
    R16(0x04000304)&=(uint16_t)~0x000c;
    R16(0x0400000e)=0x4084;R32(0x04000000)=0x00010805;
}
void gh_ds_gpu_begin(const Vec view[3],const int eye[3],unsigned top,unsigned bottom){
    static const int32_t projection[16]={6717,0,0,0,0,8957,0,0,0,0,4106,4096,0,0,-46,0};
    int32_t camera[16]={0};
    for(int i=0;i<3;i++){
        camera[i*4]=(int32_t)(view[i].x*4096);
        camera[i*4+1]=(int32_t)(view[i].y*4096);
        camera[i*4+2]=(int32_t)(view[i].z*4096);
    }
    for(int a=0;a<3;a++)camera[12+a]=-(camera[a]*eye[0]+camera[4+a]*eye[1]+camera[8+a]*eye[2])>>12;
    camera[15]=4096;
    R32(0x04000350)=rgb15(top)|(31u<<16)|(63u<<24);
    G_MATRIX=0;G_IDENTITY=0;G_MATRIX=2;G_IDENTITY=0;
    G_TEXTURE=0;G_POLY=POLY_OPAQUE|(63u<<24);G_BEGIN=1;
    G_COLOR=rgb15(bottom);vertex(-4096,-4096,4095);vertex(4096,-4096,4095);
    G_COLOR=rgb15(top);vertex(4096,4096,4095);vertex(-4096,4096,4095);G_END=0;
    matrix(0,projection);matrix(2,camera);G_POLY=POLY_OPAQUE;
}
static uint32_t surface_values(unsigned color,int material,int lu,int lv,int ln,int detail,int bump,unsigned *rgb){
    uint32_t texture;
    if(bump&&detail<3){
        int d=direction_index(lu,lv,ln),level=bounded(detail,0,2);
        unsigned offset=(unsigned)(bounded(material,0,6)*DIRECTIONS+d)*TEXTURE_BYTES+(level==0?0:level==1?128:160);
        texture=TEXTURE_FLAGS|(offset>>3)|(level?0:(1u<<20)|(1u<<23));
    }else{
        int shade=bump?light_average[bounded(material,0,6)*DIRECTIONS+direction_index(lu,lv,ln)]:bounded(6+((127*ln)>>10),2,15);
        int gain=55+14*shade;
        unsigned r=bounded((int)((color>>16)&255)*gain/255,0,255);
        unsigned g=bounded((int)((color>>8)&255)*gain/255,0,255);
        unsigned b=bounded((int)(color&255)*gain/255,0,255);
        color=(r<<16)|(g<<8)|b;texture=0;
    }
    *rgb=rgb15(color);return texture;
}
void gh_ds_gpu_fixed_quad(const GhDsFixedVertex v[4],unsigned color,int material,
                         int lu,int lv,int ln,int detail,int bump){
    unsigned rgb;G_TEXTURE=surface_values(color,material,lu,lv,ln,detail,bump,&rgb);
    G_COLOR=rgb;G_BEGIN=1;
    for(int i=0;i<4;i++){
        G_TEXCOORD=packed(detail?v[i].u/2:v[i].u,detail?v[i].v/2:v[i].v);
        vertex(v[i].x,v[i].y,v[i].z);
    }
    G_END=0;
}
void gh_ds_gpu_packet(GhDsGpuPacket *packet,const GhDsFixedVertex v[4],unsigned color,
                      int material,int lu,int lv,int ln,int detail,int bump){
    uint32_t *p=packet->words;unsigned rgb;
    p[2]=surface_values(color,material,lu,lv,ln,detail,bump,&rgb);
    p[0]=0x22402a20;p[1]=rgb;p[3]=1;
    /* libnds warns against packed END; BEGIN resets the next quad. */
    p[5]=0x22232223;p[12]=0x00232223;
    static const unsigned uv[]={4,8,11,15},xy[]={6,9,13,16};
    for(int i=0;i<4;i++){
        p[uv[i]]=packed(detail?v[i].u/2:v[i].u,detail?v[i].v/2:v[i].v);
        p[xy[i]]=packed(v[i].x,v[i].y);p[xy[i]+1]=(uint16_t)v[i].z;
    }
}
void gh_ds_gpu_submit(const GhDsGpuPacket *packet){
    const uint32_t *p=packet->words;
    for(int i=0;i<GH_DS_PACKET_WORDS;i++)R32(0x04000400)=p[i];
}
void gh_ds_gpu_end(void){
    /* Complete the current list before inspecting hardware allocation.
       No swap command is pending here, so this wait cannot wait on VBlank. */
    while(G_STATUS&(1u<<27)){}
    uint32_t used=R32(0x04000604);
    stats=(GhDsGpuStats){(used>>16)&8191,used&2047,(G_CONTROL>>12)&3};
    G_CONTROL=1|(3<<12);G_FLUSH=0;
}
GhDsGpuStats gh_ds_gpu_stats(void){return stats;}
unsigned gh_ds_gpu_scratch(void){return sizeof stats+sizeof saved_d+sizeof saved_e+sizeof atlas_ready+sizeof light_average;}
