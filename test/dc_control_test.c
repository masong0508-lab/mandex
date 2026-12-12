#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../dreamcast/dc_controls.h"

static float magnitude(DcAim a){return sqrtf(a.x*a.x+a.y*a.y);}
static void check_pull(void){
  for(int y=-128;y<=127;y++)for(int x=-128;x<=127;x++){
    DcAim a={0};
    float r=sqrtf((float)(x*x+y*y));
    float linear=fminf(1,fmaxf(0,(r-16)/104));
    for(int p=0;p<DC_FEEL_COUNT;p++){
      dc_pull(&a,x,y,p);
      float power=magnitude(a);
      assert(isfinite(power) && power<=1.000001f);
      if(r<=16)assert(!a.x && !a.y);
      if(r>=120)assert(fabsf(power-1)<0.000001f);
      if(p==DC_LINEAR)assert(fabsf(power-linear)<0.000001f);
      if(p==DC_FINE)assert(power<=linear+0.000001f);
      if(p==DC_QUICK)assert(power>=linear-0.000001f);
      assert(fabsf(a.x*y-a.y*x)<0.00003f);
      assert(a.x*x>=0 && a.y*y>=0);
    }
  }
  for(int p=0;p<DC_FEEL_COUNT;p++){
    float last=0;
    for(int x=0;x<=127;x++){
      DcAim a={0};
      dc_pull(&a,x,0,p);
      assert(a.x+0.000001f>=last);
      if(x>16&&x<=120)assert(a.x>last);
      last=a.x;
    }
  }
}
static void check_hold(void){
  for(unsigned step=1;step<=4;step++){
    DcAim a={0};
    dc_aim_poll(&a,0,0,DC_LINEAR,1,1,1,0,0);
    assert(a.steady && a.x==1.0f/64 && a.y==0);
    for(unsigned t=step;t<=240;t+=step){
      dc_aim_poll(&a,-127,48,DC_LINEAR,0,1,1,0,step);
      assert(a.x==(1+(t>=15?1+(t-15)/4:0))/64.0f && a.y==0);
    }
    for(int n=0;n<200;n++)dc_aim_poll(&a,0,0,DC_LINEAR,0,1,1,1,step);
    assert(fabsf(magnitude(a)-1)<0.000001f);
    dc_aim_poll(&a,0,0,DC_LINEAR,0,0,0,0,step);
    assert(!a.steady && !a.x && !a.y);
  }
}
int main(void){
  check_pull();check_hold();
  for(int axis=-128;axis<=127;axis++)for(int prev=-1;prev<=1;prev++){
    int state=prev;
    assert(dc_horizontal(axis,1,0,&state)==-1 && !state);
    assert(dc_horizontal(axis,0,1,&state)==1 && !state);
    assert(dc_horizontal(axis,1,1,&state)==0 && !state);
    state=prev;
    int expected=axis>40?1:axis< -40?-1:prev*axis>28?prev:0;
    assert(dc_horizontal(axis,0,0,&state)==expected && state==expected);
    assert(dc_axis(axis,prev,90,70)==(axis>90?1:axis< -90?-1:prev*axis>70?prev:0));
  }
  for(int v=0;v<256;v++){
    assert(dc_trigger(v,0)==(v>=129));
    assert(dc_trigger(v,1)==(v>=97));
  }
  puts("DC_CONTROLS_PASS 65536 stick positions x 3 curves, 4 tick rates, walking, triggers");
}
