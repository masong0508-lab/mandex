#ifndef GH_NATIVE_YARD_AUDIO_H
#define GH_NATIVE_YARD_AUDIO_H
#include "../dreamcast/yard.h"
/* The native cue specifications are shared by the portable PCM synthesizer
   and the DS hardware-tone adapter. Rates and contour match the AICA cues. */
typedef struct { int ms,hz,end,volume,delay; } GhYardTone;
static const GhYardTone gh_yard_tones[Y_CUES]={
    [Y_CLICK]={70,730,1020,125,2},[Y_HOP]={155,220,520,124,6},
    [Y_PULL]={350,115,480,144,8},[Y_CATCH]={130,540,155,154,5},
    [Y_THROW]={260,295,70,151,5},[Y_IMPACT]={245,148,46,177,6},
    [Y_BREAK]={175,410,84,147,5},[Y_RUMBLE]={850,82,32,169,23},
    [Y_LOW]={1500,294,294,174,26},[Y_HIGH]={1340,440,440,174,26},
    [Y_WIN]={775,392,784,153,40},[Y_RAIL]={145,93,72,109,10},
    [Y_JET]={430,78,165,155,12},[Y_BELCH]={580,185,54,165,12},
    [Y_GOO]={400,420,80,144,10}
};
enum { GH_YARD_AUDIO_RATE=16000,GH_YARD_AUDIO_VOICES=8 };
#ifndef GH_HANDHELD_DS
static inline float gh_audio_sine(const float *wave,float cycles){return wave[(int)(cycles*256)&255];}
static inline void gh_audio_pcm(int id,int16_t *pcm,const float wave[256]){
    const GhYardTone *t=gh_yard_tones+id;int n=t->ms*(GH_YARD_AUDIO_RATE/1000);
    unsigned seed=3823u+(unsigned)id;float phase=0,low=0;
    for(int i=0;i<n;i++){
        float u=(float)i/n,decay=1-u,env=decay*decay;
        if(i<32)env*=i/32.f;
        seed=1664525u*seed+1013904223u;float noise=(seed>>16)/32768.f-1;
        low+=(noise-low)*(id==Y_RUMBLE?.054f:.28f);
        float hz=t->hz+(t->end-t->hz)*u;
        if(id==Y_WIN){static const int notes[]={392,494,587,784};hz=notes[i*4/n];env=decay*(.9f-.5f*((i*4)%n)/n);}
        phase+=hz/GH_YARD_AUDIO_RATE;float sample=gh_audio_sine(wave,phase);
        switch(id){
        case Y_LOW:case Y_HIGH:sample=.47f*sample+.17f*gh_audio_sine(wave,phase*.5f)+decay*(.22f*gh_audio_sine(wave,phase*2.39f)+.12f*gh_audio_sine(wave,phase*3.84f))+.12f*noise*(u<.014f);break;
        case Y_JET:case Y_BELCH:sample=(.55f*sample+.22f*gh_audio_sine(wave,2*phase)+.44f*low)*(.71f+.29f*gh_audio_sine(wave,u*(id==Y_JET?14:8)));break;
        case Y_GOO:sample=.5f*gh_audio_sine(wave,phase+low*.22f)+.55f*low+.23f*noise;break;
        case Y_RUMBLE:sample=.24f*sample+2.25f*low;break;
        case Y_IMPACT:case Y_RAIL:sample=.57f*sample+.75f*low+.26f*noise;break;
        case Y_BREAK:case Y_CATCH:sample=.46f*sample+.47f*noise+.25f*gh_audio_sine(wave,phase*3.7f);break;
        case Y_THROW:sample=.24f*sample+1.21f*low;break;
        case Y_PULL:sample=.56f*sample+.23f*gh_audio_sine(wave,phase*2.03f);break;
        default:sample=.65f*sample+.15f*gh_audio_sine(wave,phase*2);
        }
        int v=(int)(env*sample*24600);pcm[i]=(int16_t)(v< -32767?-32767:v>32767?32767:v);
    }
}
#endif
#endif
