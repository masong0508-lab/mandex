/* Actual DS renderer, full pixel reference including guards and clipping. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../ds/source/gfx.c"
#if !MX_DS_ELLIPSE_TABLE
#include "../ds/source/mx_ellipse_spans.h"
#endif
static uint8_t actual[256*192+64],expected[256*192+64];
static int extent(int rx,int ry,int j){
  int e=(int)(((unsigned)rx*isq((unsigned)(ry*ry+ry-j*j)*64u))/(unsigned)(8*ry));
  return e>rx?rx:e;
}
static void ref(uint8_t *b,int cx,int cy,int rx,int ry,uint8_t color){
  if(rx<=0||ry<=0){if(rx>0||ry>0)gfx_px(b,cx,cy,color);return;}
  for(int j=-ry;j<=ry;++j){
    int e=extent(rx,ry,j);
    for(int x=cx-e;x<=cx+e;++x)gfx_px(b,x,cy+j,color);
  }
}
int main(void){
  unsigned extents=0,cases=0;uint32_t hash=2166136261u;
  for(int rx=1;rx<=16;++rx)for(int ry=1;ry<=16;++ry){
    const uint8_t *spans=mx_ds_ellipse_span(rx,ry);
    if(!spans)return 1;
    for(int j=0;j<=ry;++j){
      if(spans[j]!=extent(rx,ry,j))return 2;
      hash=(hash^spans[j])*16777619u;++extents;
    }
  }
  if(extents!=2432||hash!=0x013710a8u||mx_ds_ellipse_span(17,1)||mx_ds_ellipse_span(1,17))return 3;
  const int xs[]={-25,-1,0,128,255,256,280};
  const int ys[]={-25,-1,0,96,191,192,216};
  for(int rx=0;rx<=20;++rx)for(int ry=0;ry<=20;++ry)
    for(unsigned x=0;x<sizeof xs/sizeof xs[0];++x)for(unsigned y=0;y<sizeof ys/sizeof ys[0];++y){
      memset(actual,0x5a,sizeof actual);memset(expected,0x5a,sizeof expected);
      ref(expected+32,xs[x],ys[y],rx,ry,0xc1);
      gfx_ell(actual+32,xs[x],ys[y],rx,ry,0xc1);
      if(memcmp(actual,expected,sizeof actual)){
        fprintf(stderr,"ellipse mismatch %d,%d @ %d,%d\n",rx,ry,xs[x],ys[y]);return 4;
      }
      ++cases;
    }
  printf("DS_ELLIPSE_SPAN_PASS extents=%u framebuffer_cases=%u table_bytes=%zu\n",extents,cases,sizeof mx_ds_ellipse_spans);
  return 0;
}
