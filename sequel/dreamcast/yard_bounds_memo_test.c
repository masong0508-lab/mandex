/* Repeated physical furniture shapes should share the bounded geometry
   memo even when the same chairs and fittings belong to different rooms.
   Instrument the production calculation, not a replacement cache. */
#include "yard_furniture.c"
#include <assert.h>
#include <stdio.h>

static unsigned measured,evaluations;
void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *function,void *caller){
    (void)caller;
    if(measured&&function==(void *)furniture_bounds_uncached)evaluations++;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *function,void *caller){
    (void)function;(void)caller;
}
static Vec original_bounds(const YardFurnishing *f){
    if(!f->roll&&!f->tilt)return f->r;
    float cr=fabsf(cosf(f->roll)),sr=fabsf(sinf(f->roll));
    float ct=fabsf(cosf(f->tilt)),st=fabsf(sinf(f->tilt));
    float y=sr*f->r.x+cr*f->r.y;
    return (Vec){cr*f->r.x+sr*f->r.y,ct*y+st*f->r.z,st*y+ct*f->r.z};
}
static void exact(const YardFurnishing *f){
    Vec expected=original_bounds(f);measured=1;
    Vec actual=yard_furniture_bounds(f);measured=0;
    assert(!memcmp(&actual,&expected,sizeof actual));
}
static void repeated_rooms(void){
    unsigned calls=0;evaluations=0;
    /* Authored component dimensions and the production settled-room angle
       increments, repeated across 32 distinct finite room identities. */
    for(int pass=0;pass<12;pass++)for(int bay=0;bay<32;bay++)for(int slot=0;slot<24;slot++){
        const YFurniturePart *p=furnitureParts+slot;
        YardFurnishing f={.owner=bay,.slot=slot,.state=Y_FALL,
            .r={p->r[0]/512.f,p->r[1]/512.f,p->r[2]/512.f},
            .roll=((bay%4)-2)*.05f,.tilt=((bay%4)-1)*.056f};
        exact(&f);calls++;
    }
    printf("YARD_BOUNDS_REUSE calls=%u calculations=%u\n",calls,evaluations);fflush(stdout);
    assert(evaluations<calls/3);
}
static void changed_inputs(void){
    unsigned checks=0;
    for(int n=0;n<4096;n++){
        const YFurniturePart *p=furnitureParts+(n%((int)(sizeof furnitureParts/sizeof *furnitureParts)));
        YardFurnishing f={.owner=n%Y_BODIES,.slot=n%Y_FURNITURE_SLOTS,
            .r={p->r[0]/512.f,p->r[1]/512.f,p->r[2]/512.f},
            .roll=(n%251-125)*.027f,.tilt=(n%257-128)*.019f};
        for(int mutation=0;mutation<8;mutation++){
            if(mutation==1)f.r.x=nextafterf(f.r.x,INFINITY);
            if(mutation==2)f.r.y+=.013f;
            if(mutation==3)f.r.z+=.017f;
            if(mutation==4)f.roll=nextafterf(f.roll,INFINITY);
            if(mutation==5)f.tilt-=.021f;
            if(mutation==6){f.owner=(f.owner+512)%Y_BODIES;f.slot=(f.slot+7)%Y_FURNITURE_SLOTS;}
            if(mutation==7){f.roll=-0.f;f.tilt=0.f;}
            exact(&f);exact(&f);checks++;
        }
    }
    printf("YARD_BOUNDS_EXACT_PASS %u dimension, angle and identity mutations match original float geometry\n",checks);
}
int main(void){repeated_rooms();changed_inputs();return 0;}
