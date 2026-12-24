/* Close shots restored from 003e96c228004a643438bbe569e015f273510e1b.
   Dialogue poses from c355e573afb4fdb5987239cd17785692c6454c5c. */
#define front_face nov_front_face
#define nape_face nov_nape_face
#define silver_face nov_silver_face
#define chest_close nov_chest_close
#define back_close nov_back_close
#define close_cel nov_close_cel
#define close_hand nov_close_hand
#define close_arm nov_close_arm
#define close_leg nov_close_leg
#define portrait_face nov_portrait_face
#define close_backdrop nov_close_backdrop
#define close_beat nov_close_beat
#define close_guest nov_close_guest
#define front_shot nov_front_shot
#define rear_shot nov_rear_shot
#define shoulder_shot nov_shoulder_shot
#define small_turn_cel nov_small_turn_cel
#define approach_turn nov_approach_turn
#define close_towel nov_close_towel
#define close_dance nov_close_dance
#define CloseBeat nov_CloseBeat
#define invitation_portrait nov_invitation_portrait
#include "november_cels.h"
static void invitation_portrait(int guest,int tick,int duration,int farewell) {
    const Color *p=guest?lover_colors:man_colors;
    const char *const *head=guest?lover_head:head_cel;
    int direction=guest?-1:1, cx=guest?158:98;
    int bob=swell(tick+5,47,4)+ease(5,0,tick,15);
    int hx=cx-24, hy=44+bob;
    rect(18,23,220,139,INK);
    rect(20,25,216,135,DEEP);
    for(int y=27;y<159;y+=12) {
        rect(22,y,212,1,SHADE);
        int shift=(y/12&1)?13:0;
        for(int x=24+shift;x<230;x+=26) rect(x,y+1,1,11,SHADE);
    }
    sconce(guest?45:211,55,tick);
    arched_window(guest?33:177,72,43,65,TEAL,PLUM);
    int shoulder_y=hy+47;
    for(int j=0;j<57;++j) {
        int w=21+j/2;
        rect(cx-w,shoulder_y+j,2*w+1,1,INK);
        rect(cx-w+2,shoulder_y+j,2*w-3,1,guest?TEAL:WINE);
        rect(cx-w+4,shoulder_y+j,2,1,guest?JADE:ROSE);
    }
    rect(cx-9,hy+43,18,10,p[MID]);
    line(cx-17,shoulder_y+3,cx,shoulder_y+18,guest?AQUA:PEACH);
    line(cx+17,shoulder_y+3,cx,shoulder_y+18,guest?JADE:ROSE);
    int blink=(tick+17)%61<5;
    for(int y=0;y<13;++y)for(int i=0;head[y][i];++i) {
        char ch=head[y][i];
        if(ch==' ') continue;
        int xx=hx+(direction<0?12-i:i)*4;
        Color color=blink && y>=6 && y<=7 && ch=='w'?p[LOW]:p[ink_index(ch)];
        rect(xx,hy+y*4,4,4,color);
    }
    int gesture=swell(tick,duration,9);
    int hand=cx+direction*41, hand_y=119-gesture;
    stroke(cx+direction*24,shoulder_y+25,hand,hand_y,8,INK);
    stroke(cx+direction*24,shoulder_y+25,hand,hand_y,5,guest?JADE:ROSE);
    brush(hand,hand_y,9,INK); brush(hand,hand_y,6,p[SKIN]);
    rect(hand-2,hand_y-3,3,2,p[LIGHT]);
    if(farewell) {
        plot(cx+direction*29,hy+14,CREAM);
        plot(cx+direction*31,hy+12,GOLD);
    }
    rect(18,23,220,1,BRASS);
    rect(18,161,220,1,TEAL);
}


#undef front_face
#undef nape_face
#undef silver_face
#undef chest_close
#undef back_close
#undef close_cel
#undef close_hand
#undef close_arm
#undef close_leg
#undef portrait_face
#undef close_backdrop
#undef close_beat
#undef close_guest
#undef front_shot
#undef rear_shot
#undef shoulder_shot
#undef small_turn_cel
#undef approach_turn
#undef close_towel
#undef close_dance
#undef CloseBeat
#undef invitation_portrait
