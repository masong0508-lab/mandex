#include "yard_numeric.h"
#include <assert.h>
#include <stdio.h>

static float from_bits(uint32_t bits){float value;memcpy(&value,&bits,sizeof value);return value;}
int main(void){
    uint32_t seed=UINT32_C(0x8ad551ce);unsigned cases=0;
    for(unsigned fraction=0;fraction<=16;fraction++)for(unsigned i=0;i<100000;i++){
        seed=seed*UINT32_C(1664525)+UINT32_C(1013904223);
        float value=from_bits((seed&UINT32_C(0x807fffff))|((i%(158-fraction))<<23));
        volatile float expected=value*(float)(1u<<fraction);
        assert(yard_trunc_scaled(value,fraction)==(int)expected);cases++;
    }
    for(unsigned i=0;i<1000000;i++){
        seed=seed*UINT32_C(1664525)+UINT32_C(1013904223);
        float value=from_bits((seed&UINT32_C(0x807fffff))|((i%158)<<23));
        volatile float expected=floorf(value);
        assert(yard_floor_int(value)==(int)expected);cases++;
    }
    for(int i=-65536;i<=65536;i++){
        float values[]={nextafterf((float)i,-INFINITY),(float)i,nextafterf((float)i,INFINITY)};
        for(unsigned k=0;k<3;k++){
            volatile float expected=floorf(values[k]);
            assert(yard_floor_int(values[k])==(int)expected);cases++;
        }
    }
    for(unsigned fraction=0;fraction<=16;fraction++){
        float boundary=ldexpf(1,31-(int)fraction);
        float values[]={0,-0.f,-boundary,nextafterf(-boundary,0),nextafterf(boundary,0)};
        for(unsigned i=0;i<sizeof values/sizeof *values;i++){
            volatile float expected=values[i]*(float)(1u<<fraction);
            assert(yard_trunc_scaled(values[i],fraction)==(int)expected);cases++;
        }
    }
    for(unsigned fraction=17;fraction<=30;fraction++){
        volatile float expected=ldexpf(-.5f,(int)fraction);
        assert(yard_trunc_scaled(-.5f,fraction)==(int)expected);cases++;
    }
    float last=-2147483648.f;
    assert(yard_floor_int(last)==(int)floorf(last));cases++;
    printf("YARD_NUMERIC_PASS %u exact scaled truncation and signed floor cases; subnormals, adjacent boundaries, negative endpoint and fallback\n",cases);
    return 0;
}
