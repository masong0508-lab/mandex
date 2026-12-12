/* Compare the actual cached base poses to the original procedural painter.
   Include transparent gaps, all four destination alignments and fallback. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../ds/source/gfx.c"

static u8 expected[32 + 256*192 + 32], actual[sizeof expected];

static void check(int x,int y,int p,int ph,int scared,int moving,int hit){
  memset(expected,0xa6,sizeof expected);
  memcpy(actual,expected,sizeof actual);
  paint_landlord(expected+32,x,y,p,ph,scared,moving);
  if(hit) assert(blit_landlord(actual+32,x,y,p,ph,scared,moving));
  else spr_landlord_impl(actual+32,x,y,p,ph,scared,moving);
  if(memcmp(actual,expected,sizeof actual)){
    fprintf(stderr,"landlord mismatch x=%d y=%d ppc=%d phase=%d scared=%d moving=%d\n",
            x,y,p,ph,scared,moving);
    assert(0);
  }
}

int main(void){
  check(128,96,4,0,0,0,0); /* callers can draw before gfx_init */
  gfx_init();
  unsigned cached=0,edges=0;
  for(int p=2;p<=4;p+=2)for(int ph=0;ph<32;ph++)
  for(int scared=0;scared<=1;scared++)for(int moving=0;moving<=1;moving++){
    for(int x=124;x<128;x++){
      check(x,96,p,ph,scared,moving,1);
      cached++;
    }
    for(int i=-12;i<=22;i++){
      check(i,96,p,ph,scared,moving,0);
      check(255-i,96,p,ph,scared,moving,0);
      check(128,i,p,ph,scared,moving,0);
      check(128,191-i,p,ph,scared,moving,0);
      edges+=4;
    }
  }
  for(int p=1;p<=9;p++)check(100,120,p,24,1,0,0);
  gfx_init();
  check(128,96,4,0,0,0,1);
  printf("DS_LANDLORD_CACHE_PASS cached=%u edges=%u\n",cached,edges);
}
