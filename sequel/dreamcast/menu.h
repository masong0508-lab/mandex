#ifndef GH_DC_MENU_H
#define GH_DC_MENU_H
#include "../core/market.h"
#include "../core/scene_text.h"

/* Private platform command, never passed to gh_step or a save file. */
enum { GH_DC_MENU=64, GH_DC_UP=128, GH_DC_DOWN=256, GH_DC_LAUNCH=512,
       GH_DC_PLAY_KEYS=GH_LEFT|GH_RIGHT|GH_JUMP|GH_PUNCH|GH_USE };
/* A deliberate tilt selects one row. Hysteresis prevents a noisy stick
   near the activation threshold from generating repeated menu presses. */
static inline unsigned gh_dc_menu_vertical(int y,unsigned previous){
    if(y<=-64)return GH_DC_UP;
    if(y>=64)return GH_DC_DOWN;
    if(previous==GH_DC_UP&&y<-32)return GH_DC_UP;
    if(previous==GH_DC_DOWN&&y>32)return GH_DC_DOWN;
    return 0;
}
enum { GH_DC_RESUME, GH_DC_GUIDE, GH_DC_RETRY, GH_DC_YARD, GH_DC_DISPLAY, GH_DC_ROWS };
enum { GH_DC_PIXEL, GH_DC_TV_SAFE, GH_DC_FULL, GH_DC_SCALES };
typedef struct {
    unsigned previous,blocked;
    unsigned open,confirm,dirty,row,guide,scale,trigger,muted;
} GhDcMenu;
static inline unsigned gh_dc_menu_close(GhDcMenu *m,unsigned raw,unsigned action){
    m->open=m->confirm=m->guide=0;m->dirty=1;
    m->blocked=raw&GH_DC_PLAY_KEYS;
    return action;
}
static inline unsigned gh_dc_menu_input(GhDcMenu *m,unsigned raw){
    unsigned pressed=raw&~m->previous;
    m->previous=raw;
    m->blocked&=raw;
    /* The original restart chord remains an explicit global shortcut. */
    if(raw&GH_RESTART){
        if(pressed&GH_RESTART)return gh_dc_menu_close(m,raw,GH_RESTART);
        return 0;
    }
    if(pressed&GH_DC_MENU){
        if(m->open)return gh_dc_menu_close(m,raw,0);
        m->open=1;m->confirm=m->guide=0;m->row=GH_DC_RESUME;m->dirty=1;
        m->blocked=raw&GH_DC_PLAY_KEYS;
        return GH_DC_MENU;
    }
    if(m->open){
        if(m->confirm){
            if(pressed&GH_JUMP)return gh_dc_menu_close(m,raw,GH_RESTART);
            if(pressed&GH_PUNCH){m->confirm=0;m->dirty=1;}
        }else if(m->guide){
            if(pressed&(GH_JUMP|GH_PUNCH|GH_USE)){m->guide=0;m->dirty=1;}
        }else if(pressed&GH_PUNCH)return gh_dc_menu_close(m,raw,0);
        else if(pressed&GH_USE){m->row=GH_DC_RETRY;m->confirm=1;m->dirty=1;}
        else if(pressed&(GH_DC_UP|GH_DC_DOWN)){
            m->row=(m->row+((pressed&GH_DC_DOWN)?1:GH_DC_ROWS-1))%GH_DC_ROWS;
            m->dirty=1;
        }else if(pressed&GH_JUMP){
            if(m->row==GH_DC_RESUME)return gh_dc_menu_close(m,raw,0);
            if(m->row==GH_DC_YARD)return gh_dc_menu_close(m,raw,GH_DC_LAUNCH);
            if(m->row==GH_DC_GUIDE)m->guide=1;
            else if(m->row==GH_DC_DISPLAY)m->scale=(m->scale+1u)%GH_DC_SCALES;
            else m->confirm=1;
            m->dirty=1;
        }
        return GH_DC_MENU;
    }
    return raw&GH_DC_PLAY_KEYS&~m->blocked;
}
/* Preserve exact 4:3 geometry. Only the default mode uses a uniform
   integer scale; optional larger viewports trade that for screen area. */
typedef struct { int x,y,w,h; } GhDcViewport;
static inline GhDcViewport gh_dc_viewport(unsigned scale){
    if(scale==GH_DC_FULL)return (GhDcViewport){0,0,640,480};
    if(scale==GH_DC_TV_SAFE)return (GhDcViewport){32,24,576,432};
    return (GhDcViewport){64,48,512,384};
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
    gh_text(dst,25,41,m->confirm?"RESTART?":m->guide?"FIELD GUIDE":"GAME PAUSED",paper,2);
    gh_dc_menu_rect(dst,25,62,206,1,slate);
    if(m->confirm){
        gh_text(dst,25,75,"Restart from the market?",paper,1);
        gh_text(dst,25,89,"Current run progress is lost.",gold,1);
        gh_dc_menu_rect(dst,25,112,96,25,slate);
        gh_dc_menu_rect(dst,130,112,101,25,slate);
        gh_text(dst,32,121,"A  CONFIRM",gold,1);
        gh_text(dst,137,121,"B  CANCEL",mint,1);
        gh_text(dst,25,151,"START  RESUME WITHOUT RESET",paper,1);
    }else if(m->guide){
        gh_text(dst,25,73,"D-PAD / STICK  MOVE",mint,1);
        gh_text(dst,25,85,"A JUMP   B PUNCH   X USE",paper,1);
        gh_text(dst,25,97,"MARKET: X ENTER DISTRICTS",paper,1);
        gh_text(dst,25,109,"A + X ENTER WRECK RUN",gold,1);
        gh_text(dst,25,121,"AT PADS: HOLD X TO CHARGE",paper,1);
        gh_text(dst,25,133,"RELEASE X TO LAUNCH",paper,1);
        gh_text(dst,25,151,"A / B  BACK    START  RESUME",mint,1);
    }else{
        const char *const sizes[]={"DISPLAY  2X PIXEL","DISPLAY  TV SAFE","DISPLAY  FULL SCREEN"};
        const char *const rows[]={"RESUME GAME","FIELD GUIDE","RESTART GAME","WRECK RUN 3D",
                                  sizes[m->scale<GH_DC_SCALES?m->scale:0]};
        for(unsigned i=0;i<GH_DC_ROWS;++i){
            int y=66+(int)i*16,active=i==m->row;
            gh_dc_menu_rect(dst,25,y,206,14,active?GH_DC_RGB(11,15,16):slate);
            if(active)gh_dc_menu_rect(dst,25,y,3,14,gold);
            gh_text(dst,33,y+4,rows[i],active?gold:paper,1);
            if(active)gh_text(dst,217,y+4,">",gold,1);
        }
        gh_text(dst,25,151,"PAD/STICK SELECT  A CONFIRM",mint,1);
        gh_text(dst,25,161,m->muted?"B BACK  X RESTART  L SOUND OFF":"B BACK  X RESTART  L SOUND ON",paper,1);
    }
}
#undef GH_DC_RGB
#endif
