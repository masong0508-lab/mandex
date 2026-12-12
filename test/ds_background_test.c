/* Compare the real palette-indexed backdrop+ground with a guarded reference.
   The copy counter isolates the background phase of the real world draw. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef MX_BACKGROUND_COUNT_WORK
#include "../ds/source/ds_copy_pixels.h"
static unsigned background_rows;
static int count_background;
/* Count whole sky rows at the renderer boundary. The real transfer may
   use four aligned blocks or a single library copy for the same row. */
static void count_row_copy(uint8_t *dest,const uint8_t *src,size_t size){
  if(count_background&&size==256)background_rows++;
  ds_copy_pixels(dest,src,size);
}
#define ds_copy_pixels count_row_copy
#endif
#include "../ds/source/gfx.c"
#undef ds_copy_pixels
#define main ds_game_main
#include "../ds/source/main.c"
#undef main

#ifdef MX_BACKGROUND_COUNT_WORK
void ds_perf_layer(int stage){count_background=stage==0;}
#endif

enum { WIDTH=256, HEIGHT=192, GUARD=32 };
static u8 actual[GUARD+WIDTH*HEIGHT+GUARD];
static u8 expected[sizeof actual];

static void reference_bg(const View *v,int parallax){
  int xoff=parallax?gfx_clamp(v->cx>>1,0,BGW-WIDTH-4):0;
  int yoff=parallax?gfx_clamp(v->cy>>2,0,BGH-HEIGHT):0;
  for(int y=0;y<HEIGHT;y++)memcpy(v->buf+y*WIDTH,bgs[0]+(y+yoff)*BGW+xoff,WIDTH);
}

static void reference_rect(const View *v,int x,int y,int w,int h,u8 color){
  for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)
    if((unsigned)i<WIDTH&&(unsigned)j<HEIGHT)v->buf[j*WIDTH+i]=color;
}

static void reference_ground(const View *v){
  int p=v->ppc,gy=MX_ROWS*p-v->cy;
  if(gy>=HEIGHT)return;
  for(int y=0;y<HEIGHT;y++){
    int depth=y-gy;
    if(depth<0)continue;
    for(int x=0;x<WIDTH;x++){
      u8 color=depth<2?C_GRASS:depth<4?C_GRASS2:(depth&4)?C_DIRT2:C_DIRT;
      int pebble=x-((y*37)&15);
      if(depth>=4&&pebble>=0&&pebble%23==0)color=C_DIRT2;
      v->buf[y*WIDTH+x]=color;
    }
  }
  for(int x=0;x<WIDTH;x++){
    int wx=x+v->cx,h=(wx*2654435761u)>>28;
    if(h<5)reference_rect(v,x,gy-1-(h&1),1,1,h&1?C_GRASS:C_GRASS2);
    if(h==15&&wx%7==3)reference_rect(v,x,gy-2,1,1,(wx/7)&1?C_FL1:C_FL2);
  }
  int left=37*p-v->cx,right=70*p-v->cx;
  if(left>=WIDTH||right<=0||gy<=6)return;
  reference_rect(v,left,gy-p*7/4,right-left,p/2+1,C_FENCE);
  reference_rect(v,left,gy-p*3/4,right-left,p/2+1,C_FENCE);
  int height=p*5/2;
  for(int x=left;x<right;x+=p*9/4+1){
    reference_rect(v,x,gy-height,p,height,C_FENCE);
    reference_rect(v,x+p,gy-height,1,height,C_FENCE2);
  }
}

static int background_parity(void){
  const int scroll_x[]={-13,-8,0,2,4,6,7,17,115,235,512};
  const int horizons[]={-9,-4,-3,0,1,2,3,4,6,7,149,155,160,165,179,184,189,191,192,193,240};
  unsigned cases=0;
  for(int p=2;p<=4;p++)for(int scroll=0;scroll<=1;scroll++)
  for(unsigned x=0;x<sizeof scroll_x/sizeof *scroll_x;x++)
  for(unsigned y=0;y<sizeof horizons/sizeof *horizons;y++){
    View got={actual+GUARD,p,scroll_x[x],MX_ROWS*p-horizons[y]};
    View want=got;want.buf=expected+GUARD;
    memset(actual,0xa1,sizeof actual);
    memset(expected,0xa1,sizeof expected);
    gfx_bg(&got,scroll);
    reference_bg(&want,scroll);
    if(memcmp(actual,expected,sizeof actual)){
      fprintf(stderr,"DS full backdrop differs at ppc=%d scroll=%d x=%d horizon=%d\n",p,scroll,got.cx,horizons[y]);
      return 1;
    }
    memset(actual,0xa1,sizeof actual);
    gfx_bg_before_ground(&got,scroll);
    gfx_ground(&got);
    reference_ground(&want);
    if(memcmp(actual,expected,sizeof actual)){
      fprintf(stderr,"DS ground backdrop differs at ppc=%d scroll=%d x=%d horizon=%d\n",p,scroll,got.cx,horizons[y]);
      return 1;
    }
    /* The touch HUD fully covers these excluded rows. All other rows
       must match, even if the horizon or a fence crosses a boundary. */
    for(int aim=0;aim<2;aim++){
      int lo=aim?12:0,hi=aim?149:164;
      memset(actual,0xa1,sizeof actual);
      gfx_sky_window(&got,scroll,lo,hi);
      gfx_ground_window(&got,lo,hi);
      if(memcmp(got.buf+lo*WIDTH,want.buf+lo*WIDTH,(hi-lo)*WIDTH) ||
         memcmp(actual,expected,GUARD) ||
         memcmp(actual+sizeof actual-GUARD,expected+sizeof expected-GUARD,GUARD)){
        fprintf(stderr,"Touch scenery differs at ppc=%d y=%d aim=%d\n",p,horizons[y],aim);
        return 1;
      }
    }
    cases++;
  }
  printf("DS guarded full and ground backdrops: %u identical pairs\n",cases);
  return 0;
}

int main(int argc,char **argv){
  gfx_init();
  if(argc>1&&!strcmp(argv[1],"--bench")){
    const View overview={actual+GUARD,2,-8,-40},aim={actual+GUARD,4,0,56};
    for(int i=0;i<100;i++){gfx_bg_before_ground(&overview,0);gfx_ground(&overview);}
    clock_t start=clock();
    for(int i=0;i<20000;i++){
      const View *v=i&1?&aim:&overview;
      gfx_bg_before_ground(v,i&1);gfx_ground(v);
    }
    printf("DS 20000 combined backdrop draws: %.2f ms\n",1000.0*(clock()-start)/CLOCKS_PER_SEC);
    return 0;
  }
#ifdef MX_BACKGROUND_COUNT_WORK
  const View overview={buf_top,2,-8,-40},aim={buf_top,4,0,56};
  draw_world(&overview,0);
  unsigned overview_rows=background_rows;
  background_rows=0;
  draw_world(&aim,1);
  unsigned aim_rows=background_rows;
  background_rows=0;
  draw_world_window(&aim,1,12,149);
  unsigned visible_rows=background_rows;
  background_rows=aim_rows;
  printf("DS copied backdrop rows: overview %u, aim %u\n",overview_rows,background_rows);
  int reference=argc>1&&!strcmp(argv[1],"--reference");
  printf("DS aiming sky rows behind touch HUD: %u\n",visible_rows);
  if(visible_rows!=(reference?192u:137u))return 1;
  if(overview_rows!=(reference?192u:160u)||background_rows!=(reference?192u:184u)){
    fprintf(stderr,"DS world did not limit the backdrop copy to sky rows\n");return 1;
  }
#endif
  return background_parity();
}
