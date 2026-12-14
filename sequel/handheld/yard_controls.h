#ifndef GH_HANDHELD_YARD_CONTROLS_H
#define GH_HANDHELD_YARD_CONTROLS_H
#include "../dreamcast/yard.h"

/* The first twelve HID bits are identical on DS and libctru. Keep the
   platform adapters thin, and do not use libctru's combined KEY_LEFT
   aliases here: the Circle Pad moves while the D-pad looks on 3DS. */
enum { HH_A=1,HH_B=2,HH_SELECT=4,HH_START=8,HH_RIGHT=16,HH_LEFT=32,
       HH_UP=64,HH_DOWN=128,HH_R=256,HH_L=512,HH_X=1024,HH_Y=2048 };
typedef struct {
    unsigned keys;
    int move_x,move_y;       /* Circle Pad, zero on DS. Positive Y is up. */
    int touch,touch_x,touch_y;
    int ctr;
} GhHandheldInput;
typedef struct { int touching,x,y,look_x,look_y;unsigned touch_previous; } GhYardControls;
static inline int ghh_clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static inline unsigned ghh_navigation(GhHandheldInput in){
    unsigned k=in.keys;
    if(in.move_x< -32)k|=HH_LEFT;
    if(in.move_x>32)k|=HH_RIGHT;
    if(in.move_y>32)k|=HH_UP;
    if(in.move_y< -32)k|=HH_DOWN;
    return k;
}
static inline unsigned ghh_touch_buttons(int x,int y){
    if(y<129 || y>=168)return 0;
    if(x>=16&&x<87)return HH_A;
    if(x>=93&&x<163)return HH_B;
    if(x>=169&&x<240)return HH_X;
    return 0;
}
static inline YardPad ghh_yard_pad(GhYardControls *c,GhHandheldInput in,
                                    int board,unsigned ticks){
    unsigned k=in.keys;
    int look_x=0,look_y=0;
    if(in.touch && !board)k|=ghh_touch_buttons(in.touch_x,in.touch_y);
    int moving_touch=in.touch&&!board&&in.touch_x>=16&&in.touch_x<240&&
        in.touch_y>=43&&in.touch_y<121;
    if(moving_touch){
        if(c->touching){
            c->look_x=ghh_clamp(c->look_x+(in.touch_x-c->x)*12,-254,254);
            c->look_y=ghh_clamp(c->look_y+(in.touch_y-c->y)*12,-254,254);
        }
        c->x=in.touch_x;c->y=in.touch_y;
    }
    c->touching=moving_touch;
    unsigned movement=0;
    if(board)movement=ghh_navigation(in);
    else if(in.ctr){
        if(in.move_x< -24)movement|=HH_LEFT;
        if(in.move_x>24)movement|=HH_RIGHT;
        if(in.move_y>24)movement|=HH_UP;
        if(in.move_y< -24)movement|=HH_DOWN;
        look_x=(!!(k&HH_RIGHT)-!!(k&HH_LEFT))*104;
        look_y=(!!(k&HH_DOWN)-!!(k&HH_UP))*104;
    }else if(k&HH_SELECT){
        look_x=(!!(k&HH_RIGHT)-!!(k&HH_LEFT))*104;
        look_y=(!!(k&HH_DOWN)-!!(k&HH_UP))*104;
    }else movement=k;
    if(ticks){
        int dx=c->look_x/(int)ticks,dy=c->look_y/(int)ticks;
        /* Touch has no noisy analogue centre. Compensate the simulation's
           stick dead zone so a one-pixel correction survives a slow frame. */
        look_x+=dx+(dx<0?-13:dx>0?13:0);
        look_y+=dy+(dy<0?-13:dy>0?13:0);
        c->look_x=c->look_y=0;
    }
    unsigned keys=(k&HH_A?Y_A:0)|(k&HH_B?Y_B:0)|(k&HH_X?Y_X:0)|
        (k&HH_Y?Y_Y:0)|(k&HH_START?Y_START:0)|(k&HH_L?Y_FOCUS:0)|
        (k&HH_R?Y_PULSE:0)|(movement&HH_UP?Y_UP:0)|(movement&HH_DOWN?Y_DOWN:0)|
        (movement&HH_LEFT?Y_LEFT:0)|(movement&HH_RIGHT?Y_RIGHT:0);
    return (YardPad){1,ghh_clamp(look_x,-127,127),ghh_clamp(look_y,-127,127),keys};
}
#endif
