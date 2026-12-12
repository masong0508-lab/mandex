/* Direct differential checks of production rubble math against the
   previous formulas; integration A/B separately compares world state. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../core/mx.c"

static uint32_t seed=0x32156d2fu;
static uint32_t rnd(void){seed=seed*1664525u+1013904223u;return seed;}
static real sample(int x){
#ifdef MX_FIXED
  return (real)x;
#else
  return (real)x/4096.0f;
#endif
}
static int same(real a,real b){return !memcmp(&a,&b,sizeof a);}
static MxWorld span_world;
/* Compare ordered candidates against the actual solid_cell oracle,
   including negative coordinates and the infinite ground. */
static int check_static_spans(void){
  unsigned cases=0;
  for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++)
    span_world.grid[IDX(x,y)]=(uint8_t)(rnd()>>30);
  for(int j=-12;j<=MX_ROWS+12;j++)for(int x=-12;x<=MX_COLS+12;x++)
    for(int l=0;l<=1;l++)for(int r=0;r<=1;r++){
      int lo=x-l,hi=x+r,old[3],opt[3],a=0,b=0;
      for(int k=lo;k<=hi;k++)if(solid_cell(&span_world,k,j))old[a++]=k;
      if(rubble_static_span(j,&lo,&hi)){
        const uint8_t *row=j<MX_ROWS?&span_world.grid[j*MX_COLS]:0;
        for(int k=lo;k<=hi;k++)if(!row||row[k])opt[b++]=k;
      }
      if(a!=b||memcmp(old,opt,(size_t)a*sizeof *old)){
        fprintf(stderr,"STATIC_SPAN_FAIL x=%d y=%d\n",x,j);return 0;
      }
      ++cases;
    }
  printf("STATIC_SPAN_PASS cases=%u\n",cases);
  return 1;
}
int main(void){
  unsigned transforms=0,normals=0,scales=0;
  if(!check_static_spans())return 1;
  init_tables();
  for(int angle=0;angle<1024;angle++){
#ifdef MX_FIXED
    real sn=sintab[angle],cs=sintab[(angle+256)&1023];
#else
    real sn,cs;
    mx_sincos((real)angle*6.2831853f/1024.0f,&sn,&cs);
#endif
    for(int k=0;k<256;k++){
      real x=sample((int)(rnd()%1048576)-524288);
      real y=sample((int)(rnd()%1048576)-524288);
      real lx=sample((int)(rnd()%1048576)-524288);
      real ly=sample((int)(rnd()%1048576)-524288);
      real wx,wy;
      chunk_cell_world(x,y,cs,sn,lx,ly,&wx,&wy);
      if(!same(wx,x+rmul(cs,lx)-rmul(sn,ly))||
         !same(wy,y+rmul(sn,lx)+rmul(cs,ly))){
        fprintf(stderr,"RUBBLE_TRANSFORM_FAIL angle=%d sample=%d\n",angle,k);return 1;
      }
      transforms++;
    }
  }
  for(int d=0;d<=8192;d++)for(int k=-32;k<=32;k++){
    real n=sample(k*128),den=sample(d);
    if(!same(rubble_normal_component(n,den),rdiv(n,den))){
      fprintf(stderr,"RUBBLE_NORMAL_FAIL d=%d n=%d\n",d,k);return 1;
    }
    normals++;
  }
  for(int c=0;c<=262144;c++){
    if(!same(rubble_correction_scale(c),rdiv(R(0.9),RI(c)))){
      fprintf(stderr,"RUBBLE_SCALE_FAIL contacts=%d\n",c);return 1;
    }
    scales++;
  }
  printf("RUBBLE_MATH_PASS transforms=%u normal_components=%u correction_scales=%u\n",transforms,normals,scales);
  return 0;
}
