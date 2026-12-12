#ifndef MX_TILE_ROWS_H
#define MX_TILE_ROWS_H
#include "mx.h"
#include <string.h>

/* Renderer-owned, zero-initialized. Two eyes and the lower camera may
   see the same masonry, but project it differently. Index only occupied
   columns. Positions, materials, cracks and HP still come from the world. */
typedef struct {
    uint8_t snapshot[MX_ROWS * MX_COLS];
    uint8_t columns[MX_ROWS][MX_COLS], count[MX_ROWS];
} MxTileRows;

static inline void mx_tile_rows_sync(MxTileRows *rows,const uint8_t *grid){
    if(!memcmp(rows->snapshot,grid,sizeof rows->snapshot))return;
    for(int y=0;y<MX_ROWS;y++){
        const uint8_t *src=grid+y*MX_COLS;
        uint8_t *dst=rows->snapshot+y*MX_COLS;
        if(!memcmp(src,dst,MX_COLS))continue;
        memcpy(dst,src,MX_COLS);
        int n=0;
        for(int x=0;x<MX_COLS;x++)if(src[x])rows->columns[y][n++]=(uint8_t)x;
        rows->count[y]=(uint8_t)n;
    }
}
#endif
