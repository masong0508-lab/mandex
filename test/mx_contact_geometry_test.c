#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include "mx_contact_geometry.h"
static int32_t old_delta(int32_t pos,int k){
    int32_t lo=k*4096,hi=(k+1)*4096;
    int32_t q=pos<lo?lo:pos>hi?hi:pos;
    return pos-q;
}
static int32_t sq(int32_t d){return (int32_t)(((int64_t)d*d)>>12);}
static uint32_t seed=0x9d4ab72u;
static uint32_t rnd(void){seed=1664525u*seed+1013904223u;return seed;}
int main(void){
    unsigned axes=0,contacts=0,inside=0,near=0;
    for(int cell=-32;cell<=160;cell++)for(int f=0;f<4096;f++)for(int s=-1;s<=1;s++){
        assert(old_delta(cell*4096+f,cell+s)==mx_contact_axis_delta(f,s));++axes;
    }
    for(unsigned i=0;i<200000;i++){
        int gx=(int)(rnd()%180)-30,gy=(int)(rnd()%120)-30;
        int32_t fx=(int32_t)(rnd()&4095u),fy=(int32_t)(rnd()&4095u);
        if((i&31u)==0)fx=(i&32u)?2048:0;
        if((i&63u)==0)fy=(i&64u)?2048:4095;
        for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++){
            int32_t dx=old_delta(gx*4096+fx,gx+k),dy=old_delta(gy*4096+fy,gy+j);
            int32_t x=mx_contact_axis_delta(fx,k),y=mx_contact_axis_delta(fy,j);
            assert(dx==x&&dy==y);
            int32_t ref=sq(dx)+sq(dy),opt=sq(x)+sq(y);
            assert(ref==opt && (ref>=1024)==(opt>=1024) && (ref>2)==(opt>2));
            inside+=ref<=2;near+=ref<1024;++contacts;
        }
    }
    printf("MX_CONTACT_GEOMETRY_PASS axis_checks=%u contacts=%u inside=%u overlapping=%u\n",axes,contacts,inside,near);
    return 0;
}
