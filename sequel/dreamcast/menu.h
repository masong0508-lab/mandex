#ifndef GH_DC_MENU_H
#define GH_DC_MENU_H
#include "../core/market.h"
#include "../core/scene_text.h"

/* Private platform command, never passed to gh_step or a save file. */
enum { GH_DC_MENU=64, GH_DC_PLAY_KEYS=GH_LEFT|GH_RIGHT|GH_JUMP|GH_PUNCH|GH_USE };
typedef struct {
    unsigned previous,blocked;
    unsigned open,confirm,dirty;
} GhDcMenu;
static inline unsigned gh_dc_menu_input(GhDcMenu *m,unsigned raw){
    unsigned pressed=raw&~m->previous;
    m->previous=raw;
    m->blocked&=raw;
    /* Preserve the original explicit restart chord, even inside pause.
       Releasing only Y must not open the menu while START stays held. */
    if(raw&GH_RESTART){
        if(pressed&GH_RESTART){
            m->open=m->confirm=0;m->dirty=1;m->blocked=raw&GH_DC_PLAY_KEYS;
            return GH_RESTART;
        }
        return 0;
    }
    if(pressed&GH_DC_MENU){
        m->open=!m->open;m->confirm=0;m->dirty=1;
        m->blocked=raw&GH_DC_PLAY_KEYS;
        return m->open?GH_DC_MENU:0;
    }
    if(m->open){
        if(m->confirm){
            if(pressed&GH_JUMP){
                m->open=m->confirm=0;m->dirty=1;m->blocked=raw&GH_DC_PLAY_KEYS;
                return GH_RESTART;
            }
            if(pressed&GH_PUNCH){m->confirm=0;m->dirty=1;}
        }else{
            if(pressed&(GH_JUMP|GH_PUNCH)){
                m->open=0;m->dirty=1;m->blocked=raw&GH_DC_PLAY_KEYS;
                return 0;
            }
            if(pressed&GH_USE){m->confirm=1;m->dirty=1;}
        }
        return GH_DC_MENU;
    }
    return raw&GH_DC_PLAY_KEYS&~m->blocked;
}
static inline void gh_dc_menu_rect(uint16_t *dst,int x,int y,int w,int h,uint16_t c){
    /* Every caller uses fixed, in-bounds menu coordinates. */
    for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)dst[j*GH_WIDTH+i]=c;
}
#define GH_DC_RGB(r,g,b) ((uint16_t)(0x8000u|(r)|((g)<<5)|((b)<<10)))
static inline void gh_dc_draw_menu(uint16_t *dst,const GhDcMenu *m){
    const uint16_t ink=GH_DC_RGB(3,5,7),panel=GH_DC_RGB(5,8,10);
    const uint16_t slate=GH_DC_RGB(8,12,14),gold=GH_DC_RGB(31,24,13);
    const uint16_t mint=GH_DC_RGB(16,27,22),paper=GH_DC_RGB(29,30,27);
    /* The existing live image remains visible around the panel. No
       separate bitmap, render texture, or asset is allocated. */
    gh_dc_menu_rect(dst,18,22,224,150,ink);
    gh_dc_menu_rect(dst,16,19,224,150,panel);
    gh_dc_menu_rect(dst,16,19,224,2,gold);
    gh_text(dst,25,27,"GASTRONOMICAL HORRORS",mint,1);
    gh_text(dst,25,41,m->confirm?"RESTART?":"GAME PAUSED",paper,2);
    gh_dc_menu_rect(dst,25,62,206,1,slate);
    if(m->confirm){
        gh_text(dst,25,75,"Restart from the market?",paper,1);
        gh_text(dst,25,89,"Current run progress is lost.",gold,1);
        gh_dc_menu_rect(dst,25,112,96,25,slate);
        gh_dc_menu_rect(dst,130,112,101,25,slate);
        gh_text(dst,32,121,"A  CONFIRM",gold,1);
        gh_text(dst,137,121,"B  CANCEL",mint,1);
        gh_text(dst,25,151,"START  RESUME WITHOUT RESET",paper,1);
    }else{
        gh_dc_menu_rect(dst,25,71,206,23,slate);
        gh_text(dst,32,79,"A / START   RESUME",gold,1);
        gh_dc_menu_rect(dst,25,99,206,23,slate);
        gh_text(dst,32,107,"X           RESTART GAME",mint,1);
        gh_text(dst,25,130,"D-PAD / STICK  MOVE",paper,1);
        gh_text(dst,25,141,"A JUMP   B PUNCH   X USE",paper,1);
        gh_text(dst,25,152,"HOLD X TO CHARGE, RELEASE",paper,1);
    }
}
#undef GH_DC_RGB
#endif
