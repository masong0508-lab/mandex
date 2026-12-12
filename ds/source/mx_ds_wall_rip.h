#ifndef MX_DS_WALL_RIP_H
#define MX_DS_WALL_RIP_H
#include <stdint.h>
/* Only fully visible 4x4 wallpaper tiles use these accents. Neighbor
   checks intentionally include paper behind standing masonry. */
static inline void mx_ds_wall_rip(uint8_t *d,const uint8_t *paper,int x,int y,int cols,int rows,uint8_t accent){
    if(x>0&&!paper[-1]){d[256]=accent;d[768]=accent;}
    if(x+1<cols&&!paper[1]){d[515]=accent;d[771]=accent;}
    if(y>0&&!paper[-cols]){d[1]=accent;d[2]=accent;}
    if(y+1<rows&&!paper[cols])d[769]=accent;
}
#endif
