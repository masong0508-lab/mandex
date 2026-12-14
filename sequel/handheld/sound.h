#ifndef GH_HANDHELD_SOUND_H
#define GH_HANDHELD_SOUND_H
#include "yard_audio.h"
#include <string.h>
typedef struct { int handle,id,left,total; } GhHandheldVoice;
static struct {
    int available,muted,next,cooldown[Y_CUES];
    GhHandheldVoice voice[GH_YARD_AUDIO_VOICES];
#ifndef GH_HANDHELD_DS
    int16_t *allocation,*sample[Y_CUES];
    ndspWaveBuf buffer[GH_YARD_AUDIO_VOICES];
#endif
} gh_audio;
static inline void ghh_audio_init(void){
#ifdef GH_HANDHELD_DS
    soundEnable();gh_audio.available=1;
    for(int i=0;i<GH_YARD_AUDIO_VOICES;i++)gh_audio.voice[i].handle=-1;
#else
    if(ndspInit()!=0)return;
    unsigned total=0;for(int i=0;i<Y_CUES;i++)total+=(unsigned)gh_yard_tones[i].ms*(GH_YARD_AUDIO_RATE/1000);
    gh_audio.allocation=linearAlloc(total*sizeof(int16_t));
    if(!gh_audio.allocation){ndspExit();return;}
    float wave[256];for(int i=0;i<256;i++)wave[i]=sinf(i*(6.2831853f/256));
    int16_t *at=gh_audio.allocation;
    for(int i=0;i<Y_CUES;i++){gh_audio.sample[i]=at;gh_audio_pcm(i,at,wave);at+=gh_yard_tones[i].ms*(GH_YARD_AUDIO_RATE/1000);}
    DSP_FlushDataCache(gh_audio.allocation,total*sizeof(int16_t));ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    for(int i=0;i<GH_YARD_AUDIO_VOICES;i++){
        ndspChnReset(i);ndspChnSetInterp(i,NDSP_INTERP_LINEAR);ndspChnSetRate(i,GH_YARD_AUDIO_RATE);ndspChnSetFormat(i,NDSP_FORMAT_MONO_PCM16);
    }
    gh_audio.available=1;
#endif
}
static inline void ghh_audio_tick(unsigned elapsed,int muted){
    if(elapsed>240)elapsed=240;
    gh_audio.muted=muted;
    for(int i=0;i<Y_CUES;i++)gh_audio.cooldown[i]=elapsed>=(unsigned)gh_audio.cooldown[i]?0:gh_audio.cooldown[i]-(int)elapsed;
    for(int i=0;i<GH_YARD_AUDIO_VOICES;i++){
        GhHandheldVoice *v=gh_audio.voice+i;
        if(v->left<=0)continue;
        v->left=muted||elapsed>=(unsigned)v->left?0:v->left-(int)elapsed;
#ifdef GH_HANDHELD_DS
        if(v->handle>=0){
            if(!v->left){soundKill(v->handle);v->handle=-1;}
            else{const GhYardTone *tone=gh_yard_tones+v->id;int hz=tone->end+(tone->hz-tone->end)*v->left/v->total;
                soundSetFreq(v->handle,(u16)(v->id==Y_BREAK||v->id==Y_RUMBLE?hz*16:hz));}
        }
#else
        if(!v->left&&muted)ndspChnWaveBufClear(i);
#endif
    }
#ifdef GH_HANDHELD_DS
    soundPump();
#endif
}
static inline void ghh_audio_play(int id,int pan){
    if(!gh_audio.available||gh_audio.muted||(unsigned)id>=Y_CUES||gh_audio.cooldown[id])return;
    int slot=gh_audio.next++%GH_YARD_AUDIO_VOICES;GhHandheldVoice *v=gh_audio.voice+slot;
    const GhYardTone *tone=gh_yard_tones+id;
#ifdef GH_HANDHELD_DS
    if(v->handle>=0)soundKill(v->handle);
    int noise=id==Y_BREAK||id==Y_RUMBLE;
    v->handle=noise?soundPlayNoise((u16)(tone->hz*16),(u8)(tone->volume/3),(u8)(pan/2)):
        soundPlayPSG(DutyCycle_50,(u16)tone->hz,(u8)(tone->volume/3),(u8)(pan/2));
#else
    ndspChnWaveBufClear(slot);float mix[12]={0};
    float volume=tone->volume/255.f;mix[0]=volume*(255-pan)/255.f;mix[1]=volume*pan/255.f;ndspChnSetMix(slot,mix);
    ndspWaveBuf *buffer=gh_audio.buffer+slot;memset(buffer,0,sizeof *buffer);
    buffer->data_vaddr=gh_audio.sample[id];buffer->nsamples=(unsigned)tone->ms*(GH_YARD_AUDIO_RATE/1000);buffer->looping=false;
    ndspChnWaveBufAdd(slot,buffer);
#endif
    v->id=id;v->left=v->total=(tone->ms*60+999)/1000;gh_audio.cooldown[id]=tone->delay;
}
static inline void ghh_audio_yard(const Yard *y){
    /* At mostthree starts per poll, even during a whole building collapse. */
    static const uint8_t priority[]={Y_WIN,Y_LOW,Y_HIGH,Y_IMPACT,Y_BREAK,Y_JET,Y_BELCH,Y_RUMBLE,Y_CATCH,Y_THROW,Y_PULL,Y_RAIL,Y_GOO,Y_HOP,Y_CLICK};
    int n=0;for(unsigned i=0;i<sizeof priority;i++)if(y->events&(1u<<priority[i])){
        int id=priority[i];if(gh_audio.cooldown[id])continue;ghh_audio_play(id,y->pan[id]);if(++n==3)break;
    }
}
static inline void ghh_audio_close(void){
#ifndef GH_HANDHELD_DS
    if(gh_audio.available){ndspExit();linearFree(gh_audio.allocation);gh_audio.allocation=NULL;gh_audio.available=0;}
#endif
}
#endif
