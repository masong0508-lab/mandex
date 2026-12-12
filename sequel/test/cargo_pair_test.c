/* Exact contact-phase regression against the frozen original pair
   traversal, including sparse slots, chain impulses and debris order. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../core/physics.h"
static int reference_pairs(GhPhysics *p,int moving){
    int active=0,reference=0;
    if(reference||moving)for(int i=0;i<p->prop_count;++i){
        GhBody *a=&p->props[i];
        if(!reference && !a->hp)continue;
        for(int j=i+1;j<p->prop_count;++j){
            GhBody *b=&p->props[j];
            /* A fatal contact retains its impulse and debris, but that
               source cannot transfer momentum again after destruction. */
            if(!a->hp){if(!reference)break;continue;}
            if(!b->hp)continue;
            int rel=a->vx-b->vx;
            if(!reference && !rel)continue;
            int dx=b->x-a->x,dy=b->y-a->y;
            if(gh_phys_abs(dx)>(a->size+b->size)*GH_PHYS_Q ||
               gh_phys_abs(dy)>8*GH_PHYS_Q || !rel ||
               (dx>0&&rel<0)||(dx<0&&rel>0))continue;
            int av=a->vx,bv=b->vx;
            a->vx=(int16_t)((av+3*bv)/4);b->vx=(int16_t)((bv+3*av)/4);
            if(gh_phys_abs(rel)>=32){
                if(--a->hp==0)gh_phys_break_prop(p,a,rel>0?-1:1);
                if(--b->hp==0)gh_phys_break_prop(p,b,rel>0?1:-1);
            }
            active=1;
        }
    }
    return active;
}
static uint32_t seed=0xa40e176bu;
static uint32_t rnd(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
  unsigned cases=0,broken=0;
  for(int pattern=0;pattern<3;pattern++)
  for(int mask=0;mask<1024;mask++)for(int f=0;f<64;f++){
    GhPhysics a;memset(&a,0,sizeof a);a.prop_count=GH_PROPS;a.active=1;
    int dead=0;
    unsigned moving=0,live=0;
    if(f%3==0)gh_phys_burst(&a,250,120,1,2,1);
    for(int i=0;i<GH_PROPS;i++){
      GhBody *b=&a.props[i];
      b->hp=(uint8_t)((mask&(1<<i))?1+rnd()%3:0);
      b->life=b->hp?1:0;b->size=(uint8_t)(1+rnd()%7);b->material=(uint8_t)(rnd()%4);
      b->x=(int16_t)((240+i*(f%3?2:14))*GH_PHYS_Q+(int)(rnd()%33)-16);
      b->y=(int16_t)((100+(int)(rnd()%11))*GH_PHYS_Q);
      int vx=f%7?(int)(rnd()%193)-96:0;
      if(pattern && i!=f%GH_PROPS && (pattern!=2||i!=(f+3)%GH_PROPS))vx=0;
      b->vx=(int16_t)vx;b->vy=(int16_t)((int)(rnd()%65)-32);
      if(b->hp){live|=1u<<i;if(b->vx)moving|=1u<<i;}else dead++;
    }
    GhPhysics b,c,d;
    memcpy(&b,&a,sizeof a);memcpy(&c,&a,sizeof a);memcpy(&d,&a,sizeof a);
    int x=reference_pairs(&a,!!moving),y=gh_phys_cargo_pairs(&b,!!moving,dead,0);
    int z=gh_phys_cargo_pairs_selected(&c,moving,dead,0);
    int m=gh_phys_masked_pairs(&d,live,moving);
    if(x!=y||x!=z||x!=m||memcmp(&a,&b,sizeof a)||memcmp(&a,&c,sizeof a)||memcmp(&a,&d,sizeof a)){
      fprintf(stderr,"CARGO_PAIR_FAIL pattern=%d mask=%d fixture=%d\n",pattern,mask,f);return 1;
    }
    for(int i=0;i<GH_PROPS;i++)if((mask&(1<<i))&&!a.props[i].hp)broken++;
    cases++;
  }
  if(!broken)return 1;
  printf("GH_CARGO_PAIRS_PASS cases=%u fractured=%u\n",cases,broken);return 0;
}
