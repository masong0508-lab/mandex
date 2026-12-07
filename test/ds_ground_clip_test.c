/* Actual production renderer vs the unculled ground scene. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "gfx.h"
static u8 got[256*192+64],expected[256*192+64];
static uint32_t seed=0x518eaf7bu;
static uint32_t rnd(void){seed=seed*1664525u+1013904223u;return seed;}
static void reference_ground(const View *v){
  int gy = MX_ROWS * v->ppc - v->cy;
  if(gy >= 192) return;
  gfx_rect(v->buf, 0, gy, 256, 2, C_GRASS);
  gfx_rect(v->buf, 0, gy + 2, 256, 2, C_GRASS2);
  static u8 rowtpl[2][16][256]; static int rowtpl_ok;                 /* the dirt rows only depend on (y - gy) & 4 and (y * 37) & 15: built once, then one memcpy per row */
  if(!rowtpl_ok){
    for(int b = 0; b < 2; b++) for(int o = 0; o < 16; o++){ memset(rowtpl[b][o], b ? C_DIRT2 : C_DIRT, 256); for(int x = o; x < 256; x += 23) rowtpl[b][o][x] = C_DIRT2; }   /* pebbles */
    rowtpl_ok = 1;
  }
  for(int y = gy < -4 ? 0 : gy + 4; y < 192; y++) memcpy(&v->buf[y * 256], rowtpl[((y - gy) & 4) ? 1 : 0][(y * 37) & 15], 256);
  /* grass blades and the odd flower along the edge (world anchored, so they scroll with the ground) */
  for(int x = 0; x < 256; x++){
    int wx = x + v->cx, hsh = (wx * 2654435761u) >> 28;
    if(hsh < 5) gfx_px(v->buf, x, gy - 1 - (hsh & 1), hsh & 1 ? C_GRASS : C_GRASS2);
    if(hsh == 15 && (wx % 7) == 3) gfx_px(v->buf, x, gy - 2, (wx / 7) & 1 ? C_FL1 : C_FL2);
  }
  /* the fence (cells 37..70) */
  int ppc = v->ppc, fx0 = 37 * ppc - v->cx, fx1 = 70 * ppc - v->cx;
  if(fx1 > 0 && fx0 < 256 && gy > 6){
    int ph = ppc * 5 / 2, step = ppc * 9 / 4 + 1;
    gfx_rect(v->buf, fx0, gy - ppc * 7 / 4, fx1 - fx0, ppc / 2 + 1, C_FENCE);
    gfx_rect(v->buf, fx0, gy - ppc * 3 / 4, fx1 - fx0, ppc / 2 + 1, C_FENCE);
    for(int px = fx0; px < fx1; px += step){
      gfx_rect(v->buf, px, gy - ph, ppc, ph, C_FENCE);
      gfx_rect(v->buf, px + ppc, gy - ph, 1, ph, C_FENCE2);
    }
  }
}


int main(void){
  for(int f=0;f<12000;f++){
    int ppc=2+(int)(rnd()%5),cx=(int)(rnd()%1600)-600,gy=(int)(rnd()%400)-160;
    View a={got+32,ppc,cx,MX_ROWS*ppc-gy},b={expected+32,ppc,cx,MX_ROWS*ppc-gy};
    memset(got,0x91,sizeof got);memset(expected,0x91,sizeof expected);
    reference_ground(&b);gfx_ground(&a);
    if(memcmp(got,expected,sizeof got)){
      fprintf(stderr,"GROUND_CLIP_FAIL ppc=%d cx=%d gy=%d\n",ppc,cx,gy);return 1;
    }
  }
  puts("GROUND_CLIP_PASS guarded_framebuffers=12000");return 0;
}
