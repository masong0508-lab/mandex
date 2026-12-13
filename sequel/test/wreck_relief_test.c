/* Use the shipping RGB555 renderer, including clipping at either edge. */
#include "../core/scene.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static GhState state;
const GhState *gh_state(void){return &state;}
const char *gh_prompt(void){return "";}
int main(void){
    for(int material=0;material<4;material++){
        memset(surface,0,sizeof surface);
        wreck_relief(0,0,16,8,material,0);
        int lighter=0,darker=0;
        for(int y=0;y<8;y++)for(int x=0;x<16;x++){
            Color c=surface[y*GH_WIDTH+x];
            assert(c&0x8000);
            lighter+=(c&31)>(wreck_paint[material].mid&31);
            darker+=(c&31)<(wreck_paint[material].mid&31);
        }
        assert(lighter && darker);
        Color first=surface[GH_WIDTH+5];
        wreck_relief(-5,-1,16,8,material,0);
        assert(surface[0]==first);
        wreck_relief(251,190,16,8,material,1);
        assert(surface[GH_WIDTH*GH_HEIGHT-1]&0x8000);
    }
    puts("Wreck Run RGB555 normal lighting and edge clipping passed.");
}
