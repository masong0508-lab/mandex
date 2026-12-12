#ifndef MX_WOB_FALLOFF_H
#define MX_WOB_FALLOFF_H
/* Include after real, RI, rdiv and rsqrt are declared. All cached values
   use the original precision and arithmetic. No world/save fields. */
static inline const real *mx_wob_falloff(int r){
    static real values[85];
    static unsigned ready;
    int off;
    switch(r){case 2:off=0;break;case 4:off=5;break;case 5:off=22;break;case 6:off=48;break;default:return 0;}
    unsigned bit=1u<<r;
    if(!(ready&bit)){
        for(int d2=0;d2<=r*r;d2++)values[off+d2]=RI(1)-rdiv(rsqrt(RI(d2)),RI(r+1));
        ready|=bit;
    }
    return values+off;
}
#endif
