/* Production native impacts vs the frozen pre-clipping formulas.
   Exercise fixed/float, all materials, disabled wobble, edges and ground. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../core/mx.c"
static MxWorld a,b;
static uint32_t seed=0x715fae31u;
static uint32_t rnd(void){seed=1664525u*seed+1013904223u;return seed;}
static void ref_wob_kick(MxWorld *w, int cx, int cy, int r, real vx, real vy){
  if(!w->wob_enabled) return;
  for(int j = -r; j <= r; j++) for(int i = -r; i <= r; i++){
    int x = cx + i, y = cy + j, d2 = i * i + j * j;
    if(!INB(x, y) || y >= MX_ROWS - 1 || d2 > r * r) continue;
    int k = IDX(x, y);
    if(!w->grid[k]) continue;
    real f = RI(1) - rdiv(rsqrt(RI(d2)), RI(r + 1));
    wob_add(w, k, rmul(vx, f), rmul(vy, f));
  }
  w->wob_on = 1; w->wob_quiet = 0;
}
/* an outward pulse (explosions) */
static void ref_wob_blast(MxWorld *w, int cx, int cy, int r, real speed){
  if(!w->wob_enabled) return;
  for(int j = -r; j <= r; j++) for(int i = -r; i <= r; i++){
    int x = cx + i, y = cy + j, d2 = i * i + j * j;
    if(!INB(x, y) || y >= MX_ROWS - 1 || d2 > r * r) continue;
    int k = IDX(x, y);
    if(!w->grid[k]) continue;
    real d = rsqrt(RI(d2)), f = RI(1) - rdiv(d, RI(r + 1));
    real dx = d2 ? rdiv(RI(i), d) : 0, dy = d2 ? rdiv(RI(j), d) : -RI(1);
    real v = rmul(speed, f);
    wob_add(w, k, rmul(dx, v), rmul(dy, v));
  }
  w->wob_on = 1; w->wob_quiet = 0;
}


int main(void){
  static const int xs[]={-20,-1,0,1,59,118,119,120,135},ys[]={-20,-1,0,1,25,58,59,60,73},rs[]={0,2,4,5,6,14};
  init_tables();init_mats();
  unsigned checks=0;
  for(int f=0;f<8;f++){
    for(int i=0;i<MX_COLS*MX_ROWS;i++)a.grid[i]=(rnd()%8u<(unsigned)f)?(uint8_t)(1+rnd()%8u):0;
    for(unsigned x=0;x<sizeof xs/sizeof xs[0];x++)
    for(unsigned y=0;y<sizeof ys/sizeof ys[0];y++)
    for(unsigned r=0;r<sizeof rs/sizeof rs[0];r++)
    for(int blast=0;blast<2;blast++){
      for(int i=0;i<MX_COLS*MX_ROWS;i++){
        a.ovx[i]=rdiv(RI((int)(rnd()%81u)-40),RI(2));
        a.ovy[i]=rdiv(RI((int)(rnd()%81u)-40),RI(2));
      }
      a.wob_enabled=(checks%17u)!=0;a.wob_on=0;a.wob_quiet=9;
      memcpy(b.grid,a.grid,sizeof a.grid);
      memcpy(b.ovx,a.ovx,sizeof a.ovx);memcpy(b.ovy,a.ovy,sizeof a.ovy);
      b.wob_enabled=a.wob_enabled;b.wob_on=a.wob_on;b.wob_quiet=a.wob_quiet;
      real vx=rdiv(RI((int)(rnd()%101u)-50),RI(3)),vy=rdiv(RI((int)(rnd()%101u)-50),RI(4));
      if(blast){ref_wob_blast(&a,xs[x],ys[y],rs[r],vx);wob_blast(&b,xs[x],ys[y],rs[r],vx);}
      else{ref_wob_kick(&a,xs[x],ys[y],rs[r],vx,vy);wob_kick(&b,xs[x],ys[y],rs[r],vx,vy);}
      if(memcmp(a.ovx,b.ovx,sizeof a.ovx)||memcmp(a.ovy,b.ovy,sizeof a.ovy)||
         a.wob_on!=b.wob_on||a.wob_quiet!=b.wob_quiet){
        fprintf(stderr,"NATIVE_IMPACT_FAIL fixture=%u\n",checks);return 1;
      }
      checks++;
    }
  }
  printf("NATIVE_IMPACT_PASS cases=%u\n",checks);return 0;
}
