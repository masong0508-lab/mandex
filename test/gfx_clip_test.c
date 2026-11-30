/* Pixel-for-pixel regression for invisible-work culling in shared DS/3DS/DC art.
 * The reference routines below are the pre-optimization versions. */
#include <stdio.h>
#include <string.h>
#include "../ds/source/gfx.h"
#define W 256
#define H 192
#define N (W*H)
static unsigned char want[N+64],have[N+64];
static unsigned seed=0x57bada55u;
static unsigned rand32(void){seed=seed*1664525u+1013904223u;return seed;}
static int pick(int lo,int hi){return lo+(int)(rand32()%(unsigned)(hi-lo+1));}
static unsigned ref_isq(unsigned n){
  unsigned r=0,b=1u<<30;
  while(b>n)b>>=2;
  while(b){if(n>=r+b){n-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}
  return r;
}
static void ref_hspan(u8 *b,int x0,int x1,int y,u8 c){
  if((unsigned)y>=192u)return;
  if(x0<0)x0=0;if(x1>255)x1=255;
  if(x1>=x0)memset(&b[y*256+x0],c,(size_t)(x1-x0+1));
}
static void ref_rect(u8 *b,int x,int y,int w,int h,u8 c){
  int x1=x+w,y1=y+h;
  if(x<0)x=0;if(y<0)y=0;
  if(x1>256)x1=256;if(y1>192)y1=192;
  if(x1<=x||y1<=y)return;
  for(int j=y;j<y1;j++)memset(&b[j*256+x],c,(size_t)(x1-x));
}
static void ref_ell(u8 *b,int cx,int cy,int rx,int ry,u8 c){
  if(rx<=0||ry<=0){if(rx>0||ry>0)gfx_px(b,cx,cy,c);return;}
  int D=ry*ry+ry,den=8*ry;
  for(int j=-ry;j<=ry;j++){
    int e=(int)(((unsigned)rx*ref_isq((unsigned)(D-j*j)*64u))/(unsigned)den);
    if(e>rx)e=rx;
    ref_hspan(b,cx-e,cx+e,cy+j,c);
  }
}
static void ref_tri(u8 *b,int x0,int y0,int x1,int y1,int x2,int y2,u8 c){
  int t;
  if(y1<y0){t=y0;y0=y1;y1=t;t=x0;x0=x1;x1=t;}
  if(y2<y0){t=y0;y0=y2;y2=t;t=x0;x0=x2;x2=t;}
  if(y2<y1){t=y1;y1=y2;y2=t;t=x1;x1=x2;x2=t;}
  if(y2==y0){
    int a=x0<x1?x0:x1,e=x0>x1?x0:x1;
    if(x2<a)a=x2;if(x2>e)e=x2;
    gfx_rect(b,a,y0,e-a+1,1,c);return;
  }
  for(int y=y0;y<=y2;y++){
    int xa=x0+(x2-x0)*(y-y0)/(y2-y0),xb;
    if(y<y1)xb=x0+(x1-x0)*(y-y0)/(y1-y0);
    else xb=y2==y1?x1:x1+(x2-x1)*(y-y1)/(y2-y1);
    if(xa>xb){t=xa;xa=xb;xb=t;}
    gfx_rect(b,xa,y,xb-xa+1,1,c);
  }
}
/* Original Bresenham paths, used as the literal output oracle for
   offscreen AABB rejection in thin and thick line drawing. */
static void ref_line(u8 *b,int x0,int y0,int x1,int y1,u8 c){
  int dx=x1>x0?x1-x0:x0-x1,dy=y1>y0?y0-y1:y1-y0;
  int sx=x0<x1?1:-1,sy=y0<y1?1:-1,err=dx+dy;
  for(int n=0;n<600;n++){
    gfx_px(b,x0,y0,c);
    if(x0==x1&&y0==y1)break;
    int e2=2*err;
    if(e2>=dy){err+=dy;x0+=sx;}
    if(e2<=dx){err+=dx;y0+=sy;}
  }
}
static void ref_tline(u8 *b,int x0,int y0,int x1,int y1,int th,u8 c){
  if(th<=1){ref_line(b,x0,y0,x1,y1,c);return;}
  int dx=x1>x0?x1-x0:x0-x1,dy=y1>y0?y0-y1:y1-y0;
  int sx=x0<x1?1:-1,sy=y0<y1?1:-1,err=dx+dy,h=th/2;
  for(int n=0;n<600;n++){
    ref_rect(b,x0-h,y0-h,th,th,c);
    if(x0==x1&&y0==y1)break;
    int e2=2*err;
    if(e2>=dy){err+=dy;x0+=sx;}
    if(e2<=dx){err+=dx;y0+=sy;}
  }
}
static void ref_dither(u8 *b,int x,int y,int w,int h,u8 c){
  for(int j=y;j<y+h;j++)for(int i=x+((j^x)&1);i<x+w;i+=2)gfx_px(b,i,j,c);
}
static void reset(void){memset(want,0x5a,sizeof want);memset(have,0x5a,sizeof have);}
static int check(const char *name,int case_no){
  if(memcmp(want,have,sizeof want)){
    for(int i=0;i<(int)sizeof want;i++)if(want[i]!=have[i]){
      fprintf(stderr,"%s case %d mismatch at byte %d: expected %u got %u\n",
              name,case_no,i,(unsigned)want[i],(unsigned)have[i]);break;
    }
    return 1;
  }
  return 0;
}
int main(void){
  for(int k=0;k<480;k++){
    int x=pick(-320,550),y=pick(-320,490);
    int w=pick(-10,600),h=pick(-10,480);
    if(k%7==0){x=0;y=pick(-30,100);w=256;h=pick(20,220);}
    if(k%29==0){x=-22;y=-15;w=300;h=220;}
    reset();ref_rect(want+32,x,y,w,h,40);gfx_rect(have+32,x,y,w,h,40);
    if(check("rectangle",k))return 1;
  }
  /* Tiny vertical accents are the hot rectangle path on dense façades.
     Exercise clipping and 1-4px writes independently of larger boxes. */
  for(int k=0;k<2048;k++){
    int x=pick(-12,264),y=pick(-30,225),w=pick(1,4),h=pick(1,215);
    if((k&31)==0){x=-2;y=191;w=4;h=10;}
    reset();ref_rect(want+32,x,y,w,h,23);gfx_rect(have+32,x,y,w,h,23);
    if(check("tiny_rectangle",k))return 1;
  }
  for(int k=0;k<480;k++){
    int x=pick(-320,550),y=pick(-320,490);
    int rx=pick(0,210),ry=pick(0,210);
    if((k&15)==0){x=pick(-5,260);y=pick(-5,200);rx=pick(50,180);ry=pick(50,170);}
    reset();ref_ell(want+32,x,y,rx,ry,77);gfx_ell(have+32,x,y,rx,ry,77);
    if(check("ellipse",k))return 1;
  }
  for(int k=0;k<480;k++){
    int x0=pick(-330,550),x1=pick(-330,550),x2=pick(-330,550);
    int y0=pick(-300,480),y1=pick(-300,480),y2=pick(-300,480);
    if(k%13==0)y1=y0=y2;
    reset();ref_tri(want+32,x0,y0,x1,y1,x2,y2,31);
    gfx_tri(have+32,x0,y0,x1,y1,x2,y2,31);
    if(check("triangle",k))return 1;
  }
  for(int k=0;k<480;k++){
    int x=pick(-350,510),y=pick(-350,420);
    int w=pick(-10,550),h=pick(-10,500);
    if((k&7)==0){x=0;y=0;w=256;h=192;}
    reset();ref_dither(want+32,x,y,w,h,121);
    gfx_dither(have+32,x,y,w,h,121);
    if(check("dither",k))return 1;
  }
  /* Verify fully offscreen line rejection is byte-exact, including thick
     strokes which may touch the frame even when their centerlines don't. */
  for(int k=0;k<1400;k++){
    int x0=pick(-650,950),y0=pick(-650,750),x1=pick(-650,950),y1=pick(-650,750);
    if(k%11==0){x0=pick(-40,-1);x1=pick(-40,-1);y0=pick(-5,196);y1=pick(-5,196);}
    if(k%13==0){y0=pick(192,230);y1=pick(192,230);x0=pick(-4,260);x1=pick(-4,260);}
    reset();ref_line(want+32,x0,y0,x1,y1,14);
    gfx_line(have+32,x0,y0,x1,y1,14);
    if(check("line",k))return 1;
  }
  /* Exercise the unchecked inner loop for entirely visible lines, in all
     octants and both endpoint orders, including frame corners. */
  for(int k=0;k<1024;k++){
    int x0=pick(0,255),y0=pick(0,191),x1=pick(0,255),y1=pick(0,191);
    if(k%8==0){x0=0;y0=191;x1=255;y1=0;}
    if(k%8==1){x0=255;y0=0;x1=0;y1=191;}
    reset();ref_line(want+32,x0,y0,x1,y1,14);
    gfx_line(have+32,x0,y0,x1,y1,14);
    if(check("visible_line",k))return 1;
  }
  for(int k=0;k<512;k++){
    int x0=pick(-550,820),y0=pick(-490,680),x1=pick(-550,820),y1=pick(-490,680);
    int th=pick(2,12);
    if(k%7==0){x0=x1=-th/2;y0=pick(0,190);y1=pick(0,190);}
    if(k%9==0){y0=y1=192+th/2-1;x0=pick(0,250);x1=pick(0,250);}
    reset();ref_tline(want+32,x0,y0,x1,y1,th,105);
    gfx_tline(have+32,x0,y0,x1,y1,th,105);
    if(check("thick_line",k))return 1;
  }
  /* Deliberately exercise the 600-point cap in BOTH directions, even
     when the first 600 points are completely outside the frame. */
  const int starts[]={-1000,-620,-599,-20,0,1,191,192,255,256,610,1000};
  const int centers[]={-8,-1,0,1,95,191,192,255,256,263};
  unsigned axis_cases=0;
  for(int axis=0;axis<2;axis++)for(unsigned a=0;a<sizeof starts/sizeof starts[0];a++)
    for(unsigned b=0;b<sizeof starts/sizeof starts[0];b++)
      for(unsigned k=0;k<sizeof centers/sizeof centers[0];k++){
        int x0=axis?centers[k]:starts[a],y0=axis?starts[a]:centers[k];
        int x1=axis?centers[k]:starts[b],y1=axis?starts[b]:centers[k];
        reset();ref_line(want+32,x0,y0,x1,y1,17);gfx_line(have+32,x0,y0,x1,y1,17);
        if(check("axis_line",(int)axis_cases++))return 1;
        for(int th=2;th<=5;th++){
          reset();ref_tline(want+32,x0,y0,x1,y1,th,31);gfx_tline(have+32,x0,y0,x1,y1,th,31);
          if(check("axis_thick_line",(int)axis_cases++))return 1;
        }
      }
  /* Sample each opaque tile from its fully visible blit, then compare the
     clipped call against the same source pixels through the old gfx_px.
     Test partial and completely invisible positions, all three zooms,
     both material and paper layers, plus framebuffer guard bytes. */
  gfx_init();
  unsigned tile_cases=0;
  for(int n=2;n<=4;n++){
    const int xx[]={-5,-4,-3,-2,-1,0,1,252,253,254,255,256,257};
    const int yy[]={-5,-4,-3,-2,-1,0,1,188,189,190,191,192,193};
    for(int layer=0;layer<2;layer++)for(int material=1;material<MX_NMAT;material++){
      u8 src[16];
      View sample={have+32,n,0,0};
      reset();
      if(layer)gfx_wall(&sample,material,32,32);
      else gfx_tile(&sample,material,material%3,material&1,32,32);
      for(int j=0;j<n;j++)for(int i=0;i<n;i++)src[j*n+i]=have[32+(32+j)*W+32+i];
      for(unsigned x=0;x<sizeof xx/sizeof xx[0];x++)for(unsigned y=0;y<sizeof yy/sizeof yy[0];y++){
        reset();
        for(int j=0;j<n;j++)for(int i=0;i<n;i++)gfx_px(want+32,xx[x]+i,yy[y]+j,src[j*n+i]);
        if(layer)gfx_wall(&sample,material,xx[x],yy[y]);
        else gfx_tile(&sample,material,material%3,material&1,xx[x],yy[y]);
        if(check("clipped_tile",(int)tile_cases++))return 1;
      }
    }
  }
  printf("ok: primitive pixels and guards unchanged; %u axis strokes and %u edge tiles compared\n",axis_cases,tile_cases);
  return 0;
}
