/* Actual renderer, independent stamp oracle and guarded framebuffers. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../ds/source/gfx.c"
static uint8_t got[256*192+64],expected[256*192+64];
static unsigned cases;
static uint32_t seed=0x86d1e3afu;
static uint32_t rnd(void){seed=seed*1664525u+1013904223u;return seed;}
static void reference(u8 *b,int x,int y,const char *s,u8 col,u8 outline,int sc){
  const int dx[6]={-1,1,0,0,1,0},dy[6]={0,0,-1,1,1,0};
  for(;*s;s++,x+=4*sc){
    int gi=glyph_index(*s);
    if(gi<0)continue;
    const unsigned g=FONT[gi];
    for(int p=0;p<6;p++)for(int r=0;r<5;r++)for(int k=0;k<3;k++){
      if(!(g&(1u<<(14-3*r-k))))continue;
      for(int sy=0;sy<sc;sy++)for(int sx=0;sx<sc;sx++){
        int X=x+k*sc+sx+dx[p],Y=y+r*sc+sy+dy[p];
        if((unsigned)X<256u&&(unsigned)Y<192u)b[Y*256+X]=p==5?col:outline;
      }
    }
  }
}
static int compare(int x,int y,const char *s,int sc,u8 col,u8 outline,int centered){
  memset(got,0xa7,sizeof got);memset(expected,0xa7,sizeof expected);
  int xx=x;
  if(centered){
    int n=(int)strlen(s);
    xx=x-(n?n*4*sc-sc:0)/2;
    gfx_text_c(got+32,x,y,s,col,outline,sc);
  }else gfx_text_o(got+32,x,y,s,col,outline,sc);
  reference(expected+32,xx,y,s,col,outline,sc);
  if(memcmp(got,expected,sizeof got)){
    fprintf(stderr,"OUTLINE_FAIL x=%d y=%d scale=%d text=%s\n",x,y,sc,s);return 0;
  }
  cases++;return 1;
}
static void reference_plain(u8 *b,int x,int y,const char *s,u8 col,int sc){
  for(;*s;s++,x+=4*sc){
    int gi=glyph_index(*s);if(gi<0)continue;
    unsigned g=FONT[gi];
    for(int r=0;r<5;r++)for(int k=0;k<3;k++)if(g&(1u<<(14-3*r-k)))
      for(int sy=0;sy<sc;sy++)for(int sx=0;sx<sc;sx++){
        int X=x+k*sc+sx,Y=y+r*sc+sy;
        if((unsigned)X<256u&&(unsigned)Y<192u)b[Y*256+X]=col;
      }
  }
}
static int compare_fit(int x,int y,const char *s,int sc,int width){
  memset(got,0xa7,sizeof got);memset(expected,0xa7,sizeof expected);
  gfx_text_fit(got+32,x,y,s,0xe1,sc,width);
  if(width>=3*sc){
    int cap=(width+sc)/(4*sc);if(cap>64)cap=64;
    char label[65];int n=(int)strlen(s);
    if(n<=cap)reference_plain(expected+32,x,y,s,0xe1,sc);
    else{
      int keep=cap>3?cap-3:0;
      memcpy(label,s,(size_t)keep);
      for(;keep<cap;keep++)label[keep]='.';
      label[cap]=0;
      reference_plain(expected+32,x,y,label,0xe1,sc);
    }
  }
  return !memcmp(got,expected,sizeof got);
}
int main(void){
  const char *glyphs="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.!-:+?/$',%<>";
  const int xs[]={-4,-1,0,1,2,128,250,251,252,253,254,255,256,260};
  const int ys[]={-6,-1,0,1,2,96,184,185,186,187,188,191,192,200};
  const char *strings[]={"MANDEX","LEVEL 1109: CONTRACT 456","AAAaaa WWWwww","+-25% $1,234.56","A A@A",""};
  for(const char *p=glyphs;*p;p++){
    char s[2]={*p,0};
    for(unsigned i=0;i<sizeof xs/sizeof xs[0];i++)for(unsigned j=0;j<sizeof ys/sizeof ys[0];j++)
      if(!compare(xs[i],ys[j],s,1,0xe1,9,0))return 1;
  }
  for(int i=0;i<4000;i++){
    int x=(int)(rnd()%340)-50,y=(int)(rnd()%240)-24;
    int sc=1+(int)(rnd()%3),centered=(int)(rnd()&1);
    const char *s=strings[rnd()%6];
    u8 col=(u8)rnd(),outline=(u8)rnd();
    if(!compare(x,y,s,sc,col,outline,centered))return 1;
  }
  unsigned extra=0;
  for(int i=0;i<4000;i++){
    int x=(int)(rnd()%800)-420,y=(int)(rnd()%450)-160,sc=1+(int)(rnd()%10);
    const char *s=strings[rnd()%6];
    if(!compare(x,y,s,sc,0xe1,9,0))return 1;
    memset(got,0xa7,sizeof got);memset(expected,0xa7,sizeof expected);
    gfx_text(got+32,x,y,s,0xe1,sc);
    reference_plain(expected+32,x,y,s,0xe1,sc);
    if(memcmp(got,expected,sizeof got)){fputs("PLAIN_CULL_FAIL\n",stderr);return 1;}
    extra+=2;
  }
  for(int i=0;i<1024;i++){
    int sc=1+(int)(rnd()%4),width=(int)(rnd()%260);
    if(!compare_fit((int)(rnd()%300)-22,(int)(rnd()%220)-14,strings[rnd()%6],sc,width)){
      fputs("HUD_FIT_FAIL\n",stderr);return 1;
    }
    extra++;
  }
  printf("DS_TEXT_OUTLINE_PASS guarded_framebuffers=%u glyphs=49\n",cases);
  printf("DS_TEXT_CULL_FIT_PASS cases=%u\n",extra);
  return 0;
}
