/* Compare packed persistent records with the original floating-point path.
   Include the production module to exercise its private packing operation. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static unsigned round_calls;
static float observed_roundf(float value);
#define roundf observed_roundf
#include "yard_people.c"
#undef roundf
static float observed_roundf(float value){round_calls++;return roundf(value);}
static unsigned position_cases,resident_cases;
static int16_t reference_pos(float p,float origin){
    float value=roundf((p-origin)*64);
    return (int16_t)(value<-32768?-32768:value>32767?32767:value);
}
static void check_position(float p,float origin){
    unsigned before=round_calls;
    int16_t actual=pack_pos(p,origin),expected=reference_pos(p,origin);
    if(actual!=expected){
        fprintf(stderr,"position pack mismatch p=%a origin=%a: %d != %d\n",
            (double)p,(double)origin,actual,expected);assert(0);
    }
#if defined(GH_HANDHELD_DS) && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    assert(round_calls==before+(unsigned)!isfinite(p-origin));
#else
    assert(round_calls==before+1);
#endif
    position_cases++;
}
static float from_bits(uint32_t bits){float value;memcpy(&value,&bits,sizeof value);return value;}
static uint32_t next_bits(uint32_t *seed){
    *seed^=*seed<<13;*seed^=*seed>>17;*seed^=*seed<<5;return *seed;
}
static void quantization_boundaries(void){
    static const float origins[]={0,-96,96,-96000,96000,-983040,983040};
    /* Both adjacent binary32 values around every signed rounding tie,
       including the positive and negative saturation boundaries. */
    for(int value=-32769;value<=32768;value++){
        float edge=(value+.5f)*(1.f/64);
        for(unsigned i=0;i<sizeof origins/sizeof origins[0];i++){
            float at=origins[i]+edge;
            check_position(nextafterf(at,-INFINITY),origins[i]);
            check_position(at,origins[i]);
            check_position(nextafterf(at,INFINITY),origins[i]);
        }
    }
    for(int value=INT16_MIN;value<=INT16_MAX;value++)check_position(value*(1.f/64),0);
    check_position(0,0);check_position(-0.f,0);
    check_position(1.f/128,0);check_position(-1.f/128,0);
    assert(pack_pos(1.f/128,0)==1&&pack_pos(-1.f/128,0)==-1);
    assert(pack_pos(511.9921875f,0)==INT16_MAX&&pack_pos(-511.9921875f,0)==INT16_MIN);
}
static void exponent_and_difference_cases(void){
    static const uint32_t mantissas[]={0,1,2,UINT32_C(0x3fffff),UINT32_C(0x400000),
        UINT32_C(0x400001),UINT32_C(0x7ffffd),UINT32_C(0x7ffffe),UINT32_C(0x7fffff)};
    for(unsigned exponent=0;exponent<255;exponent++)for(unsigned sign=0;sign<2;sign++)
        for(unsigned i=0;i<sizeof mantissas/sizeof mantissas[0];i++){
            float value=from_bits((sign<<31)|(exponent<<23)|mantissas[i]);
            check_position(value,0);check_position(0,value);check_position(value,-value);
        }
    uint32_t seed=UINT32_C(0x928e61a3);
    for(unsigned i=0;i<1048576;i++){
        uint32_t bits=next_bits(&seed);
        /* All sixteen nonsaturating exponent ranges, both signs and a
           deterministic spread of every fractional significand bit. */
        uint32_t local=(bits&UINT32_C(0x807fffff))|((120u+(next_bits(&seed)&15u))<<23);
        check_position(from_bits(local),0);
        if(!(i&3u)){
            uint32_t other=next_bits(&seed);
            if((bits&UINT32_C(0x7f800000))==UINT32_C(0x7f800000))bits^=UINT32_C(0x00800000);
            if((other&UINT32_C(0x7f800000))==UINT32_C(0x7f800000))other^=UINT32_C(0x00800000);
            check_position(from_bits(bits),from_bits(other));
        }
    }
    /* Infinities have defined clamped results; NaN retains the old fallback
       rather than asserting a value for its undefined float-to-int cast. */
    check_position(INFINITY,0);check_position(-INFINITY,0);
    check_position(0,INFINITY);check_position(0,-INFINITY);
}
static void reference_store(YPResident *r,const YardCrowd *c,const YPerson *a){
    r->p=a->p;r->phase=a->phase;r->updated=c->elapsed;r->heard=a->heard;
    r->building=(int8_t)a->building;r->visit=(int8_t)a->visit;r->home=(int8_t)a->home;
    r->dir=a->dir;r->stop=a->stop;r->state=a->state;r->enemy=a->enemy;r->reaction=a->reaction;
    float ox=origin_x(c),oz=origin_z(c);
    r->danger[0]=reference_pos(a->dangerX,ox);r->danger[1]=reference_pos(a->dangerZ,oz);
    r->look[0]=reference_pos(a->lookX,ox);r->look[1]=reference_pos(a->lookZ,oz);
    r->lastSeen[0]=reference_pos(a->lastSeenX,ox);r->lastSeen[1]=reference_pos(a->lastSeenZ,oz);
    r->event[0]=reference_pos(a->eventX,ox);r->event[1]=reference_pos(a->eventZ,oz);
    r->evade[0]=(int8_t)(clampf(a->evadeX,-1,1)*127);
    r->evade[1]=(int8_t)(clampf(a->evadeZ,-1,1)*127);
    float timer[]={a->timer,a->cool,a->impactCooldown,a->alarm,a->brace,a->evading,a->memory,
        a->investigate,a->provoked,.85f-(c->elapsed-a->reactionAt)};
    for(int i=0;i<10;i++)r->timer[i]=pack_expiry(c->elapsed,timer[i]);
}
static void resident_records(void){
    static YardCrowd crowd;
    uint32_t seed=UINT32_C(0x1eac27b9);
    for(unsigned i=0;i<8192;i++){
        crowd.x=(int)(i%17)-8;crowd.z=(int)(i%23)-11;crowd.elapsed=i*(1.f/60);
        float ox=origin_x(&crowd),oz=origin_z(&crowd);
        float edge=((int)(next_bits(&seed)&UINT32_C(0xffff))-32768+.5f)*(1.f/64);
        float low=nextafterf(edge,-INFINITY),high=nextafterf(edge,INFINITY);
        YPerson a={.id=(uint16_t)(i%Y_PEOPLE_MAX),.p={ox+edge,high,oz+low},.phase=i*.1f,
            .heard=i,.building=(int16_t)(i%12),.visit=-1,.home=(int16_t)(i%8),
            .dir=(uint8_t)(i%2),.stop=(uint8_t)(i%5),.state=(uint8_t)(i%2),
            .enemy=(uint8_t)(i%2),.reaction=(uint8_t)(i%8),
            .dangerX=ox+edge,.dangerZ=oz-edge,.lookX=ox+low,.lookZ=oz-low,
            .lastSeenX=ox+high,.lastSeenZ=oz-high,.eventX=ox+edge*3,.eventZ=oz-edge*3,
            .evadeX=edge,.evadeZ=-edge,.timer=i%40*.13f,.cool=i%9*.7f,
            .impactCooldown=i%6*.02f,.alarm=i%4*.9f,.brace=i%7*.04f,
            .evading=i%8*.05f,.memory=i%30*.31f,.investigate=i%5*.01f,
            .provoked=i%19*.13f,.reactionAt=crowd.elapsed-(i%11)*.12f};
        YPResident expected;memset(&expected,0xa5,sizeof expected);
        memcpy(crowd.resident+a.id,&expected,sizeof expected);
        reference_store(&expected,&crowd,&a);store_person(&crowd,&a);
        assert(!memcmp(&expected,crowd.resident+a.id,sizeof expected));resident_cases++;
    }
}
int main(void){
    quantization_boundaries();exponent_and_difference_cases();resident_records();
    printf("YARD_PEOPLE_PACKING_PASS %u exact signed/tie/saturation cases; %u byte-exact resident records\n",
        position_cases,resident_cases);
    return 0;
}
