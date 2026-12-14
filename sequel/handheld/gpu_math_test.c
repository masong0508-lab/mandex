/* Exercise the actual DS fixed geometry helpers without touching MMIO.
   Uncalled hardware draw sections are removed by --gc-sections. */
#include <assert.h>
#include <stdio.h>
#define ARM9 1
#define GH_HANDHELD_DS 1
#include "yard_render.c"

static void basis(float yaw,float pitch){
    render.sy=sinf(yaw);render.cy=cosf(yaw);render.sp=sinf(pitch);render.cp=cosf(pitch);view_basis();
    for(int a=0;a<3;a++){
        render.view_fixed[a][0]=fixed(render.view[a].x,12);
        render.view_fixed[a][1]=fixed(render.view[a].y,12);
        render.view_fixed[a][2]=fixed(render.view[a].z,12);
    }
}
int main(void){
    for(int i=-4096;i<=4096;i++){
        float v=i*.03125f;
        assert(fixed(v,7)==(int)(v*128));assert(fixed(v,12)==(int)(v*4096));
    }
    unsigned checked=0;
    for(int angle=0;angle<16;angle++)for(int pitch=-3;pitch<=3;pitch++){
        float yaw=angle*.3926990817f,tilt=pitch*.18f;basis(yaw,tilt);
        for(int x=-45;x<=45;x+=3)for(int y=-24;y<=24;y+=3)for(int z=4;z<100;z+=7){
            /* Invert the view basis to place a point well inside the
               software frustum. Conservative integer culling must retain it. */
            if(fabsf((float)x)>z*.609f-.08f||fabsf((float)y)>z*.457f-.08f)continue;
            float wx=render.view[0].x*x+render.view[0].y*y+render.view[0].z*z;
            float wy=render.view[1].x*x+render.view[1].y*y+render.view[1].z*z;
            float wz=render.view[2].x*x+render.view[2].y*y+render.view[2].z*z;
            int p[]={fixed(wx,7),fixed(wy,7),fixed(wz,7)};
            assert(visible_fixed(p,128,105*128));checked++;
        }
        for(int cell=-8192;cell<=8192;cell+=1024)if(cell){
            int home[]={(-cell-33)*128,0,53*128};
            assert(!visible_fixed(home,7*128,96*128));checked++;
        }
    }
    basis(0,0);int behind[]={0,0,-20*128},far[]={0,0,400*128};
    assert(!visible_fixed(behind,128,105*128));assert(!visible_fixed(far,128,105*128));
    printf("HH_GPU_MATH_PASS %u frustum cases, kilometre travel, fixed precision\n",checked);
    return 0;
}
