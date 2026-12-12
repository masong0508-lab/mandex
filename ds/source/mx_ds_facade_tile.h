#ifndef MX_DS_FACADE_TILE_H
#define MX_DS_FACADE_TILE_H
#include <stdint.h>
#include <string.h>
/* Uses the indexed C_* palette constants declared by gfx.h. A palette
   swap changes the colors in hardware, not these cached pixel indices. */
#define MX_FACADE_STRIDE 20
#define MX_FACADE_ROWS 21
static inline void mx_facade_stamp(uint8_t *t,int x,int y,int w,int h,uint8_t c){
    for(int j=0;j<h;j++)memset(t+(y+j)*MX_FACADE_STRIDE+x,c,(size_t)w);
}
static inline const uint8_t *mx_facade_tile(int p,int ww,int hh,uint8_t glass){
    static uint8_t tiles[24][MX_FACADE_ROWS*MX_FACADE_STRIDE];
    static uint32_t ready;
    int g=glass==C_GOLD2?0:glass==C_CITY2?1:glass==C_SKY0+9?2:-1;
    if((p!=3&&p!=4)||(ww!=3*p&&ww!=4*p)||(hh!=3*p&&hh!=4*p)||g<0)return 0;
    unsigned k=(unsigned)((((p-3)*2+(ww==4*p))*2+(hh==4*p))*3+g);
    uint8_t *t=tiles[k];
    if(!(ready&(1u<<k))){
        mx_facade_stamp(t,0,0,ww+4,hh+4,C_SHADOW);
        mx_facade_stamp(t,1,1,ww+2,hh+2,C_FENCE);
        mx_facade_stamp(t,2,2,ww,hh,glass);
        mx_facade_stamp(t,3,3,ww/3,hh/3,C_CLOUD);
        mx_facade_stamp(t,3,hh,ww-2,1,C_CITY2);
        mx_facade_stamp(t,2+ww/2,2,2,hh,C_WHITE);
        mx_facade_stamp(t,2,2+hh/2,ww,2,C_WHITE);
        mx_facade_stamp(t,2-p/2,hh+3,ww+p,2,C_FENCE2);
        mx_facade_stamp(t,2,4,1,hh-3,C_RED2);
        mx_facade_stamp(t,ww+1,4,1,hh-3,C_RED2);
        ready|=1u<<k;
    }
    return t;
}
/* Returns zero for an unknown art/zoom variant; caller uses the original
   painter then. All known tiles are opaque except outside the last sill
   row. Preserve the underlying scene at those two short-row edges. */
static inline int mx_ds_facade_blit(uint8_t *b,int x,int y,int p,int ww,int hh,uint8_t glass){
    const uint8_t *t=mx_facade_tile(p,ww,hh,glass);
    if(!t)return 0;
    int left=x-2,top=y-2,w=ww+4,h=hh+4;
    int a=left<0?-left:0,z=left+w>256?256-left:w;
    int j0=top<0?-top:0,j1=top+h>192?192-top:h;
    if(a<z&&j0<j1){
        if(a==0&&z==w){
            for(int j=j0;j<j1;j++){
                uint8_t *d=b+(top+j)*256+left;
                const uint8_t *s=t+j*MX_FACADE_STRIDE;
                if(w==20)memcpy(d,s,20);
                else if(w==16)memcpy(d,s,16);
                else memcpy(d,s,13);
            }
        }else for(int j=j0;j<j1;j++)
            memcpy(b+(top+j)*256+left+a,t+j*MX_FACADE_STRIDE+a,(size_t)(z-a));
    }
    /* One row below the shadow, only the sill is drawn. */
    int sy=top+h,sx=x-p/2,sw=ww+p;
    if((unsigned)sy<192u){
        int l=sx<0?-sx:0,r=sx+sw>256?256-sx:sw;
        if(l<r)memcpy(b+sy*256+sx+l,t+h*MX_FACADE_STRIDE+(2-p/2)+l,(size_t)(r-l));
    }
    return 1;
}
#endif
