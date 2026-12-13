#ifndef GH_DC_YARD_H
#define GH_DC_YARD_H
#include <stdint.h>

/* Metres, seconds, positive Z down the street. Stable indices let the
   winch and the bridge refer to the same piece throughout a collapse. */
enum { Y_ROOM, Y_PIER, Y_DECK, Y_TRAM, Y_FREIGHT, Y_VAN, Y_CRATE, Y_BELL, Y_WEIGHT };
enum { Y_NIGHT, Y_DAWN, Y_FOUNDRY, Y_JOBS };
enum { Y_CLICK, Y_HOP, Y_PULL, Y_CATCH, Y_THROW, Y_IMPACT, Y_BREAK, Y_RUMBLE,
       Y_LOW, Y_HIGH, Y_WIN, Y_RAIL, Y_CUES };
enum { Y_FIXED, Y_FALL, Y_LOOSE, Y_HELD, Y_REST };
enum { Y_BUILDINGS=7, Y_BODIES=320, Y_CHIPS=128 };
enum { Y_A=1, Y_B=2, Y_X=4, Y_Y=8, Y_START=16, Y_UP=32, Y_DOWN=64,
       Y_LEFT=128, Y_RIGHT=256, Y_FOCUS=512, Y_PULSE=1024 };
typedef struct { int connected,x,y; unsigned keys; } YardPad;
typedef struct { float x,y,z; } Vec;
typedef struct {
    Vec p,v,r; /* centre, velocity and half extents */
    float roll,tilt,spin,age,offset;
    uint32_t color;
    int kind,state,group,hits,thrown;
} Piece;
typedef struct {
    int first,end,width,standing,dirty,side,direction;
    float x,z,age;
} Facade;
typedef struct { Vec p,v; float life; uint32_t color; } Chip;
typedef struct {
    Piece body[Y_BODIES];
    Facade building[Y_BUILDINGS];
    Chip chips[Y_CHIPS];
    int count,bridge,tram,carsEnd,chip;
    Vec eye,aim;
    float yaw,pitch,vy,time,pull,cool,combo,flash,lean;
    int held,hook,target,chain,score,express,trainDown,towerDown,delivered,done;
    unsigned seed,previous,blocked,pressed;
    int board,cursor,active,job,bell,weight,rung;
    unsigned events;
    uint8_t pan[Y_CUES];
} Yard;

void yard_enter(Yard *y,YardPad pad);
void yard_update(Yard *y,YardPad pad,unsigned steps);
void yard_draw(const Yard *y);
#endif
