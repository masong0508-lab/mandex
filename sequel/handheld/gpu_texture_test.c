#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "yard_render.h"

/* Exercise the shipping bank-switch/cache code against guarded physical
   banks. The normal sampler below remains the production implementation. */
enum { GUARD=32,A_BYTES=128*1024,E_BYTES=64*1024,HUD_BYTES=256*256*4 };
static _Alignas(4) uint8_t bank_a[A_BYTES+2*GUARD],bank_e[E_BYTES+2*GUARD];
static _Alignas(4) uint8_t hud[HUD_BYTES+2*GUARD],registers[0x700];
static unsigned samples,waits;
static uintptr_t test_address(uintptr_t address){
    if(address>=0x04000000&&address<0x04000700)return (uintptr_t)(registers+address-0x04000000);
    if(address>=0x06800000&&address<0x06820000){
        assert(registers[0x240]==0x80);return (uintptr_t)(bank_a+GUARD+address-0x06800000);
    }
    if(address>=0x06880000&&address<0x06890000){
        assert(registers[0x244]==0x80);return (uintptr_t)(bank_e+GUARD+address-0x06880000);
    }
    if(address>=0x06000000&&address<0x06040000){
        assert(registers[0x241]==0x81&&registers[0x243]==0x89);
        return (uintptr_t)(hud+GUARD+address-0x06000000);
    }
    assert(!"unexpected GPU register or bank");return 0;
}
static unsigned counted_sample(int material,int level,int u,int v,int lu,int lv,int ln){
    samples++;return yard_handheld_material_mip(material,level,u,v,lu,lv,ln);
}
#define GH_DS_GPU_ADDRESS(a) test_address(a)
#define yard_handheld_material_mip counted_sample
#include "../ds/yard_gpu.c"
#undef yard_handheld_material_mip

void swiWaitForVBlank(void){waits++;}

static void untouched(const uint8_t *p,unsigned count){
    for(unsigned i=0;i<count;i++)assert(p[i]==0xa5);
}
static void canaries(void){
    untouched(bank_a,GUARD);untouched(bank_a+GUARD+A_BYTES,GUARD);
    untouched(bank_e,GUARD);untouched(bank_e+GUARD+E_BYTES,GUARD);
    untouched(hud,GUARD);untouched(hud+GUARD+HUD_BYTES,GUARD);
    untouched(bank_e+GUARD+PALETTE_BYTES+ATLAS_BYTES,E_BYTES-PALETTE_BYTES-ATLAS_BYTES);
}
/* Independent texel addressing reconstructs the previous uncached atlas.
   It catches palette overlap, byte ordering, mip offsets and bad copies. */
static void reference(uint8_t atlas[43008],uint16_t palette[16],uint8_t average[224]){
    static const int8_t xx[]={1,1,0,-1,-1,-1,0,1},yy[]={0,1,1,1,0,-1,-1,-1};
    static const int height[]={-104,-40,40,104};
    memset(atlas,0,43008);
    for(int material=0;material<7;material++)for(int d=0;d<32;d++){
        int band=d/8,angle=d%8,r=band==0||band==3?73:120;
        if(angle%2)r=r*181/256;
        int lu=xx[angle]*r,lv=yy[angle]*r,ln=height[band];
        unsigned sum=0;
        for(int level=0;level<3;level++){
            int side=level?8:16,offset=level==0?0:level==1?128:160;
            for(int y=0;y<side;y++)for(int x=0;x<side;x++){
                int u=level==2?x/2:x,v=level==2?y/2:y;
                unsigned shade=yard_handheld_material_mip(material,level+1,u,v,lu,lv,ln);
                unsigned texel=(unsigned)(y*side+x),at=(unsigned)(material*32+d)*192+offset+texel/2;
                atlas[at]|=(uint8_t)(shade<<((texel%2)*4));
                if(level==2)sum+=shade;
            }
        }
        average[material*32+d]=(uint8_t)((sum+32)/64);
    }
    for(unsigned i=0;i<16;i++){
        unsigned shade=(55+14*i)*31/255;if(shade>31)shade=31;
        palette[i]=(uint16_t)(0x8000|shade|shade<<5|shade<<10);
    }
}
int main(void){
    static uint8_t expected[43008],average[224];static uint16_t palette[16];
    memset(bank_a,0xa5,sizeof bank_a);memset(bank_e,0xa5,sizeof bank_e);memset(hud,0xa5,sizeof hud);
    R8(0x04000243)=0x84;R8(0x04000244)=0x85;
    gh_ds_gpu_prepare();
    assert(samples==86016&&waits==0&&R8(0x04000244)==0x85);
    reference(expected,palette,average);
    assert(!memcmp(bank_e+GUARD,palette,sizeof palette));
    assert(!memcmp(bank_e+GUARD+PALETTE_BYTES,expected,sizeof expected));
    assert(!memcmp(light_average,average,sizeof average));
    untouched(bank_a,sizeof bank_a);untouched(hud,sizeof hud);canaries();
    for(int visit=0;visit<24;visit++){
        unsigned mapping=visit%3==0?0:visit%3==1?0x80:0x83;
        R8(0x04000244)=mapping;R8(0x04000243)=0x84;
        memset(bank_a+GUARD,0xa5,A_BYTES);memset(hud+GUARD,0xa5,HUD_BYTES);
        gh_ds_gpu_prepare();assert(R8(0x04000244)==mapping);
        gh_ds_gpu_enter();
        assert(samples==86016&&R8(0x04000244)==0x83&&R8(0x04000240)==0x83);
        assert(!memcmp(bank_a+GUARD,expected,sizeof expected));
        untouched(bank_a+GUARD+ATLAS_BYTES,A_BYTES-ATLAS_BYTES);
        assert(!memcmp(bank_e+GUARD,palette,sizeof palette));
        assert(!memcmp(bank_e+GUARD+PALETTE_BYTES,expected,sizeof expected));
        for(unsigned i=0;i<HUD_BYTES;i++)assert(!hud[GUARD+i]);
        canaries();gh_ds_gpu_leave();
        assert(R8(0x04000244)==mapping&&R8(0x04000243)==0x84&&R8(0x04000240)==0x81);
        assert(!memcmp(bank_e+GUARD+PALETTE_BYTES,expected,sizeof expected));canaries();
    }
    assert(waits==48);
    /* Direct callers retain a cold-entry fallback; startup uses prepare. */
    atlas_ready=0;memset(bank_e+GUARD,0xa5,E_BYTES);R8(0x04000244)=0;
    gh_ds_gpu_enter();assert(samples==172032&&!memcmp(bank_a+GUARD,expected,sizeof expected));
    gh_ds_gpu_leave();assert(R8(0x04000244)==0);canaries();
    puts("HH_GPU_TEXTURE_CACHE_PASS 43008 byte-identical atlas,32-byte palette,224 averages,24 enter/leave cycles,mapping restoration,guarded VRAM,no warm regeneration");
    return 0;
}
