#ifndef GH_DS_YARD_GPU_H
#define GH_DS_YARD_GPU_H
#include <stdint.h>
#include "../dreamcast/yard.h"

/* Town-local world positions at1/128 metre precision. The geometry engine
   receives these at1/32 scale; the hardware view matrix follows the camera. */
typedef struct { int16_t x,y,z,u,v; } GhDsFixedVertex;
typedef struct { unsigned vertices,polygons,overflow; } GhDsGpuStats;
enum { GH_DS_PACKET_WORDS=18,GH_DS_FACE_LIMIT=1150 };
typedef struct { uint32_t words[GH_DS_PACKET_WORDS]; } GhDsGpuPacket;
/* Prepare fixed lighting once during startup, before gameplay/input timing.
   The cache shares unused VRAM E space with the existing32-byte palette. */
void gh_ds_gpu_prepare(void);
void gh_ds_gpu_enter(void);
void gh_ds_gpu_leave(void);
void gh_ds_gpu_begin(const Vec view[3],const int eye[3],unsigned top,unsigned bottom);
void gh_ds_gpu_fixed_quad(const GhDsFixedVertex v[4],unsigned color,int material,
                         int lu,int lv,int ln,int detail,int bump);
void gh_ds_gpu_packet(GhDsGpuPacket *packet,const GhDsFixedVertex v[4],unsigned color,
                      int material,int lu,int lv,int ln,int detail,int bump);
void gh_ds_gpu_submit(const GhDsGpuPacket *packet);
void gh_ds_gpu_end(void);
GhDsGpuStats gh_ds_gpu_stats(void);
unsigned gh_ds_gpu_scratch(void);
#endif
