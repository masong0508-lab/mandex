#ifndef MX_RADIAL_CACHE_H
#define MX_RADIAL_CACHE_H
/* Include after the native real, RI, rdiv and rsqrt declarations.
   The radius-7 damage blast and radius-14 spring blast are the common
   TNT paths. Cache the original arithmetic, not a quantized substitute. */
static inline const real *mx_damage_falloff7(int radius){
    static real factors[50];
    static int ready;
    if(radius!=7)return 0;
    if(!ready){
        for(int d2=0;d2<=49;d2++)
            factors[d2]=RI(1)-rdiv(rsqrt(RI(d2)),RI(7));
        ready=1;
    }
    return factors;
}
typedef struct {real falloff,x,y;} MxRadialSample;
/* Magnitudes are identical in reflected/octant-swapped positions. The
   fixed divider truncates toward zero; float negation is exact too.
   Center uses the original special downward impulse. Only populated
   octants are initialized, avoiding a large first-explosion setup. */
static inline MxRadialSample mx_wob_radial14(int x,int y){
    static MxRadialSample samples[120];
    static unsigned char ready[120];
    if(!x&&!y)return (MxRadialSample){RI(1),0,-RI(1)};
    int ax=x<0?-x:x,ay=y<0?-y:y;
    int swap=ax<ay,hi=swap?ay:ax,lo=swap?ax:ay;
    int k=hi*(hi+1)/2+lo;
    MxRadialSample *s=&samples[k];
    if(!ready[k]){
        real d=rsqrt(RI(hi*hi+lo*lo));
        s->falloff=RI(1)-rdiv(d,RI(15));
        s->x=rdiv(RI(hi),d);s->y=rdiv(RI(lo),d);
        ready[k]=1;
    }
    real dx=swap?s->y:s->x,dy=swap?s->x:s->y;
    return (MxRadialSample){s->falloff,x<0?-dx:dx,y<0?-dy:dy};
}
#endif
