#ifndef GH_HANDHELD_YARD_RENDER_H
#define GH_HANDHELD_YARD_RENDER_H
#include "../dreamcast/yard.h"
typedef struct {
    unsigned boxes,faces,triangles,pixels,bump_pixels,furniture,people,clipped;
    unsigned face_limit,width,height,scratch_bytes;
} GhYardRenderStats;
/* A native perspective renderer. Output is always 256x192 RGB555;
   low_resolution renders the world at128x96 and expands it before UI. */
void yard_handheld_draw(const Yard *yard,uint16_t *dst,int low_resolution);
GhYardRenderStats yard_handheld_stats(void);
/* Deterministic material height/normal probes used by the renderer tests. */
int yard_handheld_height(int material,int u,int v);
unsigned yard_handheld_material_sample(int material,int u,int v,
                                      int light_u,int light_v,int light_n);
#endif
