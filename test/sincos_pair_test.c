/* Paired trig must match both original results, not approximate them. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mx.h"
static MxWorld w;
int main(void){
  mx_load(&w,0);
  unsigned cases=0;
  for(int i=-32768;i<32768;++i){
#ifdef MX_FIXED
    real a=(real)(i*31);
#else
    real a=(real)i*0.007568359375f;
#endif
    real sn,cs,s=rsin(a),c=rcos(a);mx_sincos(a,&sn,&cs);
    if(memcmp(&sn,&s,sizeof sn)||memcmp(&cs,&c,sizeof cs))return 1;
    ++cases;
  }
  printf("SINCOS_PAIR_PASS cases=%u exact=1\n",cases);
  return 0;
}
