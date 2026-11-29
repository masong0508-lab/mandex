/* Compare the real base painter with a per-pixel oracle and count writes in
   framebuffer column units. Build timings without the copy instrumentation. */
#include <time.h>
#include <string.h>

#ifdef MX_BACKGROUND_COUNT_WORK
static unsigned column_copies;
static void *count_column_copy(void *dest,const void *src,size_t size){
  if(size==240*3)column_copies++;
  return memcpy(dest,src,size);
}
#define memcpy count_column_copy
#endif
#define main n3ds_game_main
#include "../3ds/main.c"
#undef main
#undef memcpy

enum { WIDTH=400, HEIGHT=240, GUARD=32 };
static u8 actual[GUARD+WIDTH*HEIGHT*3+GUARD];
static u8 expected[sizeof actual];

/* Compute the final color for each visible row. The old two-row bands start
   on even rows, and the soil is painted after the bands at/after the horizon. */
static void reference_base(Scr *s,int horizon,int night,int altitude){
  for(int y=0;y<s->h;y++){
    float r=100,g=68,b=40;
    if(y<horizon){
      float t=(float)(y&~1)/(float)horizon;
      if(altitude){
        r=35+100*t;g=58+100*t;b=99+95*t;
        if(altitude>=1600){r+=18;g+=20;b+=18;}
      }else if(cel_active){
        r=night?35+125*t:87+159*t;
        g=night?28+79*t:84+130*t;
        b=night?57+53*t:119+42*t;
      }else if(night){
        r=11+30*t;g=16+28*t;b=41+42*t;
      }else if(t<.55f){
        float u=t/.55f;
        r=61+79*u;g=143+59*u;b=232+15*u;
      }else{
        float u=(t-.55f)/.45f;
        r=140+115*u;g=202+34*u;b=247-44*u;
      }
    }
    for(int x=0;x<s->w;x++){
      u8 *pixel=s->fb+(x*s->h+s->h-1-y)*3;
      pixel[0]=(u8)b;pixel[1]=(u8)g;pixel[2]=(u8)r;
    }
  }
}

static int base_parity(void){
  const int horizons[]={-25,-1,0,1,2,3,19,196,207,208,209,238,239,240,241,287};
  const int altitudes[]={0,200,1400,1600,2200};
  unsigned cases=0;
  for(int w=320;w<=400;w+=80)for(int cel=0;cel<=1;cel++)for(int night=0;night<=1;night++)
  for(unsigned a=0;a<sizeof altitudes/sizeof *altitudes;a++)
  for(unsigned h=0;h<sizeof horizons/sizeof *horizons;h++){
    Scr got={actual+GUARD,w,HEIGHT},want={expected+GUARD,w,HEIGHT};
    memset(actual,0xa1,sizeof actual);
    memset(expected,0xa1,sizeof expected);
    cel_active=cel;
    reference_base(&want,horizons[h],night,altitudes[a]);
    draw_sky_base(&got,horizons[h],night,altitudes[a]);
    if(memcmp(actual,expected,sizeof actual)){
      fprintf(stderr,"3DS base bytes differ at width=%d cel=%d night=%d altitude=%d horizon=%d\n",
              w,cel,night,altitudes[a],horizons[h]);
      return 1;
    }
    cases++;
  }
  printf("3DS guarded sky bases: %u identical\n",cases);
  return 0;
}

static void draw_sky_views(void){
  Scr top_view={actual+GUARD,WIDTH,HEIGHT},bottom_view={actual+GUARD,320,HEIGHT};
  View high={&top_view,3,20,28,0,0},low={&bottom_view,4,0,0,-24,0};
  g_sl=1.f;
  g_sgn=-1;draw_sky(&high);
  g_sgn=1; draw_sky(&high);
  draw_sky(&low);
}

int main(int argc,char **argv){
  if(argc>1&&!strcmp(argv[1],"--bench")){
    for(int i=0;i<40;i++){frame=i;draw_sky_views();}
    clock_t start=clock();
    for(int i=0;i<800;i++){
      world.level=i&1?MX_CH3_START:0;
      cel_active=(i>>1)&1;
      frame=i;draw_sky_views();
    }
    printf("3DS 800 stereo+bottom sky draws: %.2f ms\n",1000.0*(clock()-start)/CLOCKS_PER_SEC);
    return 0;
  }
#ifdef MX_BACKGROUND_COUNT_WORK
  column_copies=0;
  draw_sky_views();
  printf("3DS base work: original 122400 column runs, observed %u contiguous column copies\n",column_copies);
  const unsigned wanted=argc>1&&!strcmp(argv[1],"--reference")?0:1120;
  if(column_copies!=wanted){fprintf(stderr,"3DS sky did not paint by column\n");return 1;}
#endif
  return base_parity();
}
