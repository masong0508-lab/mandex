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
typedef struct {int left,facing,bob,nod,gesture,blink,mouth;} GhCinePose;
static inline GhCinePose gh_cine_pose(int role,int tick,int duration){
    if(duration<2)duration=2;
    if(tick<0)tick=0;
    if(tick>duration)tick=duration;
    int lead=role==GH_CINE_MANDEX,clock=tick+role*7;
    int emphasis=gh_support_wave(tick,duration,12);
    return (GhCinePose){lead?7:145,lead?1:-1,
        gh_support_wave(tick,duration,2),gh_support_wave(tick,duration,3),
        emphasis,clock%79>=75,emphasis>2 && clock%13<6};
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
