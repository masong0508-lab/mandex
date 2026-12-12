#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mx_ds_wall_rip.h"
static uint8_t ref[1024],actual[1024],paper[9];
int main(void){
    unsigned cases=0;
    for(int y=0;y<3;y++)for(int x=0;x<3;x++)for(unsigned bits=0;bits<512;bits++)for(int pal=0;pal<4;pal++){
        for(int i=0;i<9;i++)paper[i]=(bits>>i)&1;
        uint8_t base=(uint8_t)(80+pal),accent=(uint8_t)(90+pal);
        memset(ref,0x75,sizeof ref);memset(actual,0x75,sizeof actual);
        for(int j=0;j<4;j++)for(int i=0;i<4;i++)ref[j*256+i]=actual[j*256+i]=(i==3&&j==3)?accent:base;
        /* Original second-pass pixel writes. */
        int i=y*3+x;
        if(x>0&&!paper[i-1]){ref[256]=accent;ref[768]=accent;}
        if(x+1<3&&!paper[i+1]){ref[515]=accent;ref[771]=accent;}
        if(y>0&&!paper[i-3]){ref[1]=accent;ref[2]=accent;}
        if(y+1<3&&!paper[i+3])ref[769]=accent;
        mx_ds_wall_rip(actual,paper+i,x,y,3,3,accent);
        assert(!memcmp(ref,actual,sizeof ref));
        /* The same cell can belong to overlapping room rectangles:
           repainting its base and accents yields the same final image. */
        for(int j=0;j<4;j++)for(int k=0;k<4;k++)actual[j*256+k]=(k==3&&j==3)?accent:base;
        mx_ds_wall_rip(actual,paper+i,x,y,3,3,accent);
        assert(!memcmp(ref,actual,sizeof ref));++cases;
    }
    printf("DS_WALL_FUSE_PASS tile_cases=%u\n",cases);return 0;
}
