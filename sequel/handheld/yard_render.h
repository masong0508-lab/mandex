#ifndef GH_HANDHELD_YARD_RENDER_H
#define GH_HANDHELD_YARD_RENDER_H
#include "../dreamcast/yard.h"
typedef struct {
    unsigned boxes,faces,triangles,pixels,bump_pixels,furniture,people,clipped;
    unsigned face_limit,width,height,scratch_bytes;
    uint32_t stages[6];
    unsigned hardware_vertices,hardware_polygons,hardware_overflow;
    uint32_t fragments_ticks,population_ticks,objects_ticks;
} GhYardRenderStats;
/* Native perspective renderer. CPU output is256x192 RGB555; low_resolution
   renders at128x96 then expands before full-size UI. On DS, hardware draws
   the world at256x192 and dst receives a transparent RGB555 HUD page. */
void yard_handheld_draw(const Yard *yard,uint16_t *dst,int low_resolution);
GhYardRenderStats yard_handheld_stats(void);
/* Call after the physical framebuffer mapping has been cleared or changed. */
void yard_handheld_display_reset(void);
/* Deterministic material height/normal probes used by the renderer tests. */
int yard_handheld_height(int material,int u,int v);
unsigned yard_handheld_material_sample(int material,int u,int v,
                                      int light_u,int light_v,int light_n);
unsigned yard_handheld_material_mip(int material,int level,int u,int v,
                                   int light_u,int light_v,int light_n);
#endif
