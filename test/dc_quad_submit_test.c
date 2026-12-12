#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t uint32;
typedef struct { uint32 flags; float x,y,z,u,v; uint32 argb,oargb; } pvr_vertex_t;
#define PVR_CMD_VERTEX 0xe0000000u
#define PVR_CMD_VERTEX_EOL 0xf0000000u
static pvr_vertex_t got[4];
static unsigned calls,used,total;
static int pvr_prim(void *data,size_t size){
    assert(((uintptr_t)data&31u)==0);
    assert(size==32||size==128);
    assert(used+size/32<=4);
    memcpy(got+used,data,size);used+=(unsigned)(size/32);calls++;total++;
    return 0;
}
#include "dc_quad_submit.h"
static uint32_t seed=0xf84a359du;
static uint32_t next(void){seed=1664525u*seed+1013904223u;return seed;}
static float coord(void){return (float)((int)(next()%200001u)-100000)/64.f;}
static void check(const pvr_vertex_t *want){
    assert(used==4);assert(calls==(MX_DC_BATCH_QUADS?1u:4u));
    assert(!memcmp(got,want,sizeof got));
}
int main(void){
    for(unsigned i=0;i<100000;i++){
        float x=coord(),y=coord(),w=coord(),h=coord(),z=coord(),u0=coord(),v0=coord(),u1=coord(),v1=coord();
        uint32 ct=next(),cb=next();
        pvr_vertex_t want[4]={
            {PVR_CMD_VERTEX,x,y,z,u0,v0,ct,0},
            {PVR_CMD_VERTEX,x+w,y,z,u1,v0,ct,0},
            {PVR_CMD_VERTEX,x,y+h,z,u0,v1,cb,0},
            {PVR_CMD_VERTEX_EOL,x+w,y+h,z,u1,v1,cb,0}
        };
        used=calls=0;dc_submit_rect(x,y,w,h,z,u0,v0,u1,v1,ct,cb);check(want);
        DC_QUAD_PACKET(q);
        for(int k=0;k<4;k++){
            float px=coord(),py=coord(),pz=coord(),pu=coord(),pv=coord();uint32 c=next();
            want[k]=(pvr_vertex_t){k==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,px,py,pz,pu,pv,c,0};
            q[k]=dc_make_vertex(px,py,pz,pu,pv,c,k==3);
        }
        used=calls=0;dc_submit_quad(q);check(want);
    }
    printf("DC_QUAD_PACKET_PASS mode=%d quads=200000 vertices=800000 calls=%u\n",MX_DC_BATCH_QUADS,total);
    return 0;
}
