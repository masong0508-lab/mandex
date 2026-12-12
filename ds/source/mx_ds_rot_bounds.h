#ifndef MX_DS_ROT_BOUNDS_H
#define MX_DS_ROT_BOUNDS_H
/* Tight conservative inverse-rotation bounds. For the Q12 sine/cosine
   pair with D >= 4092*4096, the inverse scale 4096/D <= 1/4092.
   Bound both accepted source-coordinate intervals, then expand for the
   exact signed truncation of squash and the maximum local displacement.
   Only narrow the old scan box; unsupported transforms use that box. */
static inline int mx_rot_abs(int x){return x<0?-x:x;}
static inline int mx_rot_extent(int n,int scale,int pad){
    int e=(n+4091)/4092;
    if(scale!=256)e=((e+1)*scale+255)/256;
    return e+pad;
}
static inline void mx_ds_rot_bounds(int w,int h,int ax,int ay,int inv,int sn,int cs,
                            int ss,int st,int padx,int pady,int *l,int *r,int *t,int *b){
    if(w<=0||h<=0||w>512||h>512||inv<1024||inv>16384||
       sn < -4096||sn>4096||cs < -4096||cs>4096||
       sn*sn+cs*cs<4092*4096||ss<1||ss>512||st<1||st>512||
       padx<0||padx>512||pady<0||pady>512)return;
    const int u=(w*4096+inv-1)/inv-ax,v=(h*4096+inv-1)/inv-ay;
    if(ax<0||ay<0||u<0||v<0)return;
    const int ac=mx_rot_abs(cs),as=mx_rot_abs(sn);
    int xl=ac*(cs>=0?ax:u)+as*(sn>=0?v:ay);
    int xr=ac*(cs>=0?u:ax)+as*(sn>=0?ay:v);
    int yt=as*(sn>=0?ax:u)+ac*(cs>=0?ay:v);
    int yb=as*(sn>=0?u:ax)+ac*(cs>=0?v:ay);
    xl=mx_rot_extent(xl,ss,padx);xr=mx_rot_extent(xr,ss,padx);
    yt=mx_rot_extent(yt,st,pady);yb=mx_rot_extent(yb,st,pady);
    if(*l < -xl)*l=-xl;
    if(*r > xr)*r=xr;
    if(*t < -yt)*t=-yt;
    if(*b > yb)*b=yb;
}
#endif
