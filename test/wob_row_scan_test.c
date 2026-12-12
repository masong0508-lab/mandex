/* Independent active-cell scan: sparse/full rows, directional fracture
   bits, cold neighbors, bottom boundary and budget truncation. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../core/mx.c"

static MxWorld w;
static uint8_t hot[MX_ROWS*MX_COLS];
static uint32_t seed=0x98e513f7u;
static unsigned rnd(void){seed=seed*1664525u+1013904223u;return seed>>16;}
/* Compare a live, expanding patch to an unrestricted scan on every
   tick, including a second impact, a budget change and a sleep/reset. */
static MxWorld full;
static int live_patch(void){
  mx_load(&w,39);
  for(int i=0;i<MX_ROWS*MX_COLS;i++){
    w.grid[i]=MX_WOOD;w.hp[i]=RI(50);w.brk[i]=0;
  }
  for(int t=0;t<160;t++){
    if(t==0||t==97)wob_kick(&w,3,5,3,RI(10),RI(-6));
    if(t==37)wob_blast(&w,119,58,6,RI(50));
    if(t==70)wob_blast(&w,64,12,5,RI(35));
    if(t==96){mx_set_wobble(&w,0);mx_set_wobble(&w,1);}
    w.wob_budget=t<45?12:180;w.sand_t=t;
    full=w;full.wob_indexed=0;
    wob_list(&full);
    uint16_t indices[360];uint8_t links[360];
    int count=wob_nact;
    memcpy(indices,wob_act,count*sizeof *indices);memcpy(links,wob_nb,count);
    wob_list(&w);
    if(count!=wob_nact||full.wob_shift!=w.wob_shift||
       memcmp(indices,wob_act,count*sizeof *indices)||memcmp(links,wob_nb,count))return 1;
    if(t==0&&(!w.wob_indexed||w.wob_end[5]>8||w.wob_end[40]))return 1;
    mx_update(&w,R(1.0/60.0));
  }
  return 0;
}
int main(void){
  if(live_patch()){fprintf(stderr,"LIVE_PATCH_FAIL\n");return 1;}
  static const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
  unsigned long long checked=0;
  for(int f=0;f<768;f++){
    memset(&w,0,sizeof w);
    w.wob_shift=f%7;w.wob_budget=(f%4==0)?0:(f%4==1)?1:(f%4==2)?250:10000;
    w.sand_t=f;
    const real cv=MX_WOB_COLD_V*(1<<w.wob_shift),co=MX_WOB_COLD_O*(1<<w.wob_shift);
    for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
      const int i=IDX(x,y);
      w.grid[i]=(rnd()%101<(unsigned)((f*17)%101))?MX_WOOD:0;
      w.brk[i]=(uint8_t)(rnd()&15);
      w.ovx[i]=RI((int)(rnd()%33)-16);
      w.ovy[i]=R(0.01)*(int)(rnd()%9);
      w.ox[i]=R(0.002)*(int)(rnd()%50);
      w.oy[i]=0;
      /* Additional fixtures exercise rows far from activity, including
         an otherwise still world with a hot floor sentinel. */
      if(f>=256 && (f%2==0 || y!=(f% (MX_ROWS-1))))
        w.ovx[i]=w.ovy[i]=w.ox[i]=0;
      /* A narrow hot band leaves long cold stretches within eligible rows. */
      if(f>=512 && (x<(f%MX_COLS)-2 || x>(f%MX_COLS)+2))
        w.ovx[i]=w.ovy[i]=w.ox[i]=0;
      /* The legacy bottom row is never recomputed by wob_list. */
      hot[i]=wob_hot[i]=(uint8_t)(rnd()&1);
      if(y<MX_ROWS-1&&w.grid[i])
        hot[i]=(rabs(w.ovx[i])+rabs(w.ovy[i])>cv)||(rabs(w.ox[i])+rabs(w.oy[i])>co);
    }
    const int initial_shift=w.wob_shift;
    wob_list(&w);
    int n=0;
    for(int y=0;y<MX_ROWS-1;y++)for(int x=0;x<MX_COLS;x++){
      const int i=IDX(x,y);
      if(!w.grid[i])continue;
      unsigned nb=0;int active=hot[i];
      for(int d=0;d<4;d++){
        int nx=x+dx[d],ny=y+dy[d];
        if(!INB(nx,ny)||(w.brk[i]&(1u<<d)))continue;
        int j=IDX(nx,ny);
        if(!w.grid[j])continue;
        nb|=1u<<d;active|=hot[j];
      }
      if(!active)continue;
      /* All entries, including those beyond the budget, are populated
         before truncating the count, just as in the original list. */
      if(wob_act[n]!=i||wob_nb[n]!=nb||wob_cx[n]!=x||wob_cy[n]!=y){
        fprintf(stderr,"WOB_ROW_FAIL fixture=%d entry=%d cell=%d\n",f,n,i);return 1;
      }
      n++;checked++;
    }
    int shift=initial_shift,count=n;
    if(w.wob_budget){
      if(n>2*w.wob_budget&&shift<5)shift+=2;
      else if(n>w.wob_budget&&shift<6)shift++;
      else if(n<w.wob_budget/2&&shift>0&&(w.sand_t&7)==0)shift--;
      if(shift>6)shift=6;
      if(count>2*w.wob_budget)count=2*w.wob_budget;
    }else shift=0;
    if(count!=wob_nact||shift!=w.wob_shift){
      fprintf(stderr,"WOB_ROW_BUDGET_FAIL fixture=%d\n",f);return 1;
    }
  }
  printf("WOB_ROW_PASS fixtures=768 active_entries=%llu\n",checked);
  return 0;
}
