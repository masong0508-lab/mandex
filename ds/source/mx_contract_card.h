/* Shared native preflight. Render horizontal material runs directly from
   the selected preview already in memory; no extra map or textures. */
#ifndef MX_CONTRACT_CARD_H
#define MX_CONTRACT_CARD_H
#include "mx.h"
#include <string.h>
typedef void (*MxCardRect)(void *,int,int,int,int,int);
/* Tube markers occupy MX_CARD_TUBE through MX_CARD_TUBE+ntubes-1. */
enum { MX_CARD_TARGET=MX_NMAT, MX_CARD_PAD, MX_CARD_TUBE };
static inline void mx_contract_plan(const MxWorld *w,MxCardRect rect,void *screen){
  for(int y=0;y<MX_ROWS;y++){
    for(int x=0;x<MX_COLS;){
      int m=w->grid[y*MX_COLS+x],end=x+1;
      while(end<MX_COLS&&w->grid[y*MX_COLS+end]==m)end++;
      if(m)rect(screen,x,y,end-x,1,m);
      x=end;
    }
  }
  for(int i=0;i<w->npads;i++)rect(screen,w->pads[i].x,w->pads[i].y,w->pads[i].w,1,MX_CARD_PAD);
  for(int i=0;i<w->ntubes;i++){
    const MxTube *t=&w->tubes[i];
    rect(screen,rfloor(t->ax)-1,rfloor(t->ay)-1,3,3,MX_CARD_TUBE+i);
    rect(screen,rfloor(t->bx)-1,rfloor(t->by)-1,3,3,MX_CARD_TUBE+i);
  }
  for(int i=0;i<w->ntargets;i++)rect(screen,rfloor(w->targets[i].x)-1,rfloor(w->targets[i].y)-2,3,3,MX_CARD_TARGET);
}
/* Wrap at word boundaries for the native fixed-width title fonts. */
static inline const char *mx_brief_line(const char *s,char *out,int cols){
  int n=0,space=-1;
  while(s[n]&&n<cols){if(s[n]==' ')space=n;n++;}
  if(s[n]&&space>0)n=space;
  memcpy(out,s,n);out[n]='\0';s+=n;while(*s==' ')s++;
  return s;
}
#endif
