/* Original mono samples, mixed and panned by the AICA. Build them once
   before the first input poll. No file I/O, synthesis or allocation in play. */
#include <kos.h>
#include <math.h>
#include <string.h>
#include "sound.h"

enum { RATE=16000, MAX_SAMPLES=RATE*3/2 };
typedef struct { int ms,hz,end,volume,delay; } Tone;
static const Tone tones[Y_CUES]={
    [Y_CLICK]={70,730,1020,125,2},    [Y_HOP]={155,220,520,124,6},
    [Y_PULL]={350,115,480,144,8},     [Y_CATCH]={130,540,155,154,5},
    [Y_THROW]={260,295,70,151,5},     [Y_IMPACT]={245,148,46,177,6},
    [Y_BREAK]={175,410,84,147,5},     [Y_RUMBLE]={850,82,32,169,23},
    [Y_LOW]={1500,294,294,174,26},    [Y_HIGH]={1340,440,440,174,26},
    [Y_WIN]={775,392,784,153,40},     [Y_RAIL]={145,93,72,109,10},
    [Y_JET]={430,78,165,155,12},      [Y_BELCH]={580,185,54,165,12},
    [Y_GOO]={400,420,80,144,10}
};
static sfxhnd_t handle[Y_CUES];
static int cooldown[Y_CUES],enabled,available;
static float wave[256];

static void le32(unsigned char *p,unsigned v){
    p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;
}
static float sine(float cycles){return wave[(int)(cycles*256)&255];}

static int synth(int id,unsigned char *wav){
    const Tone *t=tones+id;
    int n=t->ms*(RATE/1000);
    memcpy(wav,"RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\0\0\0\0\0\0\0\0\2\0\x10\0data\0\0\0\0",44);
    le32(wav+4,n*2+36);le32(wav+24,RATE);le32(wav+28,RATE*2);le32(wav+40,n*2);
    unsigned seed=3823+id;
    float phase=0,low=0,step=1.f/n;
    for(int i=0;i<n;i++){
        float u=i*step,decay=1-u,env=decay*decay;
        if(i<32)env*=i/32.f;
        seed=1664525u*seed+1013904223u;
        float noise=(seed>>16)/32768.f-1;
        low+=(noise-low)*(id==Y_RUMBLE?.054f:.28f);
        float hz=t->hz+(t->end-t->hz)*u;
        if(id==Y_WIN){
            static const int notes[]={392,494,587,784};
            hz=notes[i*4/n];env=decay*(.9f-.5f*((i*4)%n)/n);
        }
        phase+=hz/RATE;
        float sample=sine(phase);
        switch(id){
        case Y_LOW:case Y_HIGH:
            /* Inharmonic partials decay faster than the bell's hum. */
            sample=.47f*sample+.17f*sine(phase*.5f)+decay*(.22f*sine(phase*2.39f)+
                   .12f*sine(phase*3.84f))+.12f*noise*(u<.014f);break;
        case Y_JET:case Y_BELCH:
            sample=(.55f*sample+.22f*sine(2*phase)+.44f*low)*
                   (.71f+.29f*sine(u*(id==Y_JET?14:8)));break;
        case Y_GOO:sample=.5f*sine(phase+low*.22f)+.55f*low+.23f*noise;break;
        case Y_RUMBLE:sample=.24f*sample+2.25f*low;break;
        case Y_IMPACT:case Y_RAIL:sample=.57f*sample+.75f*low+.26f*noise;break;
        case Y_BREAK:case Y_CATCH:sample=.46f*sample+.47f*noise+.25f*sine(phase*3.7f);break;
        case Y_THROW:sample=.24f*sample+1.21f*low;break;
        case Y_PULL:sample=.56f*sample+.23f*sine(phase*2.03f);break;
        default:sample=.65f*sample+.15f*sine(phase*2);
        }
        int v=(int)(env*sample*24600);
        unsigned pcm=(uint16_t)(v<-32767?-32767:v>32767?32767:v);
        wav[44+2*i]=pcm;wav[45+2*i]=pcm>>8;
    }
    return n;
}
void sound_init(void){
    static _Alignas(4) unsigned char wav[44+2*MAX_SAMPLES];
    if(snd_stream_init()<0)return;
    for(int i=0;i<256;i++)wave[i]=sinf(i*(6.2831853f/256));
    for(int i=0;i<Y_CUES;i++){
        synth(i,wav);
        handle[i]=snd_sfx_load_buf((char *)wav);
        if(handle[i]!=SFXHND_INVALID)available=enabled=1;
    }
}
void sound_tick(unsigned ticks){
    for(int i=0;i<Y_CUES;i++)
        cooldown[i]=ticks>=(unsigned)cooldown[i]?0:cooldown[i]-(int)ticks;
}
void sound_play(int id,int pan){
    if(!enabled || handle[id]==SFXHND_INVALID || cooldown[id])return;
    snd_sfx_play(handle[id],tones[id].volume,pan);
    cooldown[id]=tones[id].delay;
}
void sound_yard(const Yard *y){
    for(unsigned bits=y->events;bits;bits&=bits-1){
        int id=__builtin_ctz(bits);
        sound_play(id,y->pan[id]);
    }
}
void sound_toggle(void){if(available)enabled=!enabled;}
int sound_enabled(void){return enabled;}
