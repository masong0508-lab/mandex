/* Actual production unrotated renderer, including both atlases.
 * Compare complete framebuffer and guards with the old scan path. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../ds/source/gfx.c"
static unsigned char fb[256*192+64];
static uint64_t digest=1469598103934665603ull;
static unsigned cases,drawn;
static int test_frame(const MsFrame *fr,int x,int y,int ppc,int f,int rows,const ManJig *jg){
  memset(fb,0x57,sizeof fb);
  blit_frame(fb+32,fr,x,y,ppc,f,rows,jg);
  for(int k=0;k<32;k++)if(fb[k]!=0x57||fb[32+256*192+k]!=0x57){
    fprintf(stderr,"sprite framebuffer guard changed at case %u\n",cases);return 1;
  }
  for(size_t i=0;i<sizeof fb;i++){digest^=fb[i];digest*=1099511628211ull;}
  for(size_t i=32;i<32+256u*192u;i++)if(fb[i]!=0x57){drawn++;break;}
  cases++;return 0;
}
int main(void){
  gfx_init();
  const ManJig jig={.bx=4,.by=-3,.rx=-2,.ry=3,.sx=18,.sy=-15};
  const int px[]={-5,0,8,128,248,255,260};
  const int py[]={-5,0,8,96,184,191,196};
  for(int art=0;art<2;art++)for(int fr=0;fr<MSF_COUNT;fr++)
    for(int f=-1;f<=1;f+=2)for(int ppc=2;ppc<=4;ppc++){
      const MsFrame *frame=mx_man_frame(fr,art);
      const int pos=(fr+ppc+(f>0))%7;
      if(test_frame(frame,128,96,ppc,f,0,0)||
         test_frame(frame,px[pos],py[(pos+3)%7],ppc,f,0,0)||
         test_frame(frame,px[pos],py[(pos+3)%7],ppc,f,0,&jig)||
         test_frame(frame,128,96,ppc,f,0,&jig)||
         test_frame(frame,px[pos],py[(pos+3)%7],ppc,f,20,0))return 1;
    }
  if(!drawn||drawn==cases){fprintf(stderr,"expected visible and fully clipped fixtures\n");return 1;}
  printf("SPRITE_SCAN_PARITY hash=%016llx frames=%u drawn=%u\n",(unsigned long long)digest,cases,drawn);
  return 0;
}
