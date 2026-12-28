#ifndef GH_CINEMA_H
#define GH_CINEMA_H
#include <stdint.h>
#include "support_pose.h"

/* Pure, bounded shot choreography shared by every renderer. */
enum { GH_CINE_MANDEX, GH_CINE_STEW, GH_CINE_FOREMAN, GH_CINE_RAFE,
       GH_CINE_MARA, GH_CINE_ELIAS, GH_CINE_TESS, GH_CINE_NELL,
       GH_CINE_ORIN, GH_CINE_IVY, GH_CINE_KIT, GH_CINE_CROWN,
       GH_CINE_COUNT };
enum { GH_CINE_PANEL_W=104 };
static inline int gh_cine_role(const char *speaker){
    static const char *const names[GH_CINE_COUNT]={
        "MANDEX","THE STEW","DOCK FOREMAN","RAFE","MARA FROST","ELIAS GLASS",
        "TESS RAIL","NELL WATERS","ORIN COAL","IVY GREEN","KIT HIGH","CHEF CROWN"
    };
    for(int i=0;i<GH_CINE_COUNT;++i){
        const char *a=speaker,*b=names[i];
        while(*a && *a==*b){++a;++b;}
        if(*a==*b)return i;
    }
    return GH_CINE_MANDEX;
}
/* Both actors share the cut clock. Shoulder, face and reaction cues are
   staggered so the listener answers an accent after it lands. */
typedef struct {
    int left,facing,bob,nod,gesture,blink,mouth;
    int lean,brow,gaze,hand,phase;
    int speaking,question,accent,follow,smile;
} GhCinePose;

enum { GH_CINE_PALM, GH_CINE_POINT, GH_CINE_HEART, GH_CINE_FIST };
static inline int gh_cine_pulse(int t,int start,int hold,int stop,int size){
    return gh_support_ease(0,size,t-start,hold-start)-
           gh_support_ease(0,size,t-hold,stop-hold);
}

/* Two phrases, with a break at the line boundary. Sample letters in
   groups to avoid the rapid chatter of a per-character flipbook. */
static inline int gh_cine_mouth(const char *line,int t,int role){
    if(t<7||t>=112||(t>=53&&t<61))return 0;
    int second=t>=61;
    if(!line || !*line)return (t+role)%17<8?1:3;
    const char *next=line;
    while(*next&&*next!='\n')++next;
    if(*next&&second)line=next+1;
    int single=!*next;
    int start=single?7:second?61:7;
    int span=single?105:second?51:46;
    int n=0;
    while(line[n]&&line[n]!='\n')++n;
    if(!n)return 0;
    int slot=(t-start)/5;
    char ch=line[(slot*5*n)/span];
    if(ch>='A'&&ch<='Z')ch=(char)(ch-'A'+'a');
    if(ch==' '||ch=='m'||ch=='p'||ch=='b'||ch=='.'||ch==',')return 0;
    if(ch=='o'||ch=='u')return 2;
    if(ch=='a'||ch=='e'||ch=='i')return 3;
    return (slot+role)%3?1:0;
}

static inline GhCinePose gh_cine_act(int role,int tick,int duration,int beat,int speaking,const char *line){
    if(duration<2)duration=2;
    if(tick<0)tick=0;
    if(tick>duration)tick=duration;
    int t=tick*120/duration,lead=role==GH_CINE_MANDEX;
    int key=(role*7+beat*11)%17;
    int question=0,exclaim=0;
    if(line)for(const char *ch=line;*ch;++ch){
        if(*ch=='?')question=1;
        if(*ch=='!')exclaim=1;
    }
    int reaction=gh_cine_pulse(t,34+key,54+key,88+key,4);
    int emphasis=gh_cine_pulse(t,6,26+key,57,4);
    int reply=gh_cine_pulse(t,60,82,118,4);
    int eye=t-(42+key*2);
    int blink=eye<0||eye>7?0:eye<=1||eye>=6?1:2;
    int gesture=speaking?gh_cine_pulse(t,6,28+key,66,20)+gh_cine_pulse(t,64,82+key,118,14):0;
    /* A raised question pitches the head up at the end. Loose details
       (tips of hair, pendants and cloth) settle after the shoulders.
       Sample the same motion at two phases so seeking and skipped
       frames give identical results on all four platforms. */
    int accent=speaking?emphasis+reply:reaction;
    int follow=speaking?gh_cine_pulse(t,12,32+key,65,4)+gh_cine_pulse(t,66,88,120,4):
                       gh_cine_pulse(t,40+key,60+key,96+key,4);
    int lift=question?gh_cine_pulse(t,70,98,120,3):0;
    int cue=(role+beat)%4;
    if(exclaim)cue=GH_CINE_FIST;
    else if(question)cue=GH_CINE_PALM;
    return (GhCinePose){
        lead?7:145,lead?1:-1,
        speaking?reply/2-emphasis/2:reaction/2,
        speaking?gh_cine_pulse(t,28,47,62,3)-reply/2-lift:reaction-lift,
        gesture,blink,speaking?gh_cine_mouth(line,t,role):0,
        speaking?emphasis+reply:reaction/2,
        speaking?emphasis-reply/2+lift:reaction/2+lift,
        t>=60+key&&t<79+key?0:1,cue,t,
        speaking,question,accent,follow-accent,
        !question&&(exclaim||role==GH_CINE_RAFE||role==GH_CINE_IVY||beat>=4)
    };
}
static inline GhCinePose gh_cine_pose(int role,int tick,int duration){
    return gh_cine_act(role,tick,duration,0,1,0);
}
/* A one-tile halo prevents an opaque moving edge being discarded at a
   destination tile boundary. It preserves the contiguous-span fast path. */
static inline unsigned gh_cine_portrait_mask(const uint16_t *rows,int row,int count,int columns){
    unsigned bits=rows[row];
    if(row>0)bits|=rows[row-1];
    if(row+1<count)bits|=rows[row+1];
    return (bits|(bits<<1)|(bits>>1))&((1u<<columns)-1u);
}
#endif
