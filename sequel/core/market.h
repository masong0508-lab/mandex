#ifndef GH_MARKET_H
#define GH_MARKET_H
#include <stdint.h>

/* World and actor coordinates are pixels, measured at the actor's feet.
   Each step advances one 60 Hz tick. All ports draw the same RGB555 image
   (red in bits 0..4, green 5..9, blue 10..14, bit 15 set). */
enum { GH_WIDTH=256, GH_HEIGHT=192, GH_GROUND=159, GH_ROOF=95,
       GH_MARKET_WIDTH=768, GH_BATH_WIDTH=512,
       GH_STALL_A=78, GH_STALL_B=164, GH_STALL_C=288,
       GH_BATH_DOOR=227, GH_SHUTTER=362, GH_LADDER=397, GH_SLING=475,
       GH_LANDING=580, GH_POT=661, GH_BATH_EXIT=34, GH_TOWEL=82, GH_BATHER=140,
       GH_BRICKS=207, GH_VENT=343, GH_BALCONY=401, GH_WALL_HITS=3 };
enum { GH_LEFT=1, GH_RIGHT=2, GH_JUMP=4, GH_PUNCH=8, GH_USE=16, GH_RESTART=32 };
enum { GH_MARKET, GH_BATH };
enum { GH_WALK, GH_AIR, GH_CHARGE, GH_STEAM, GH_CLIMB };
/* Remaining ticks at each beat, at 60 Hz. The central 492 ticks retain
   their durations; new framing adds 240 lead-in and 120 outro ticks. */
enum { GH_BENCH_OUTRO=120, GH_BENCH_RETURN=60,
       GH_BENCH_CORE=492+GH_BENCH_OUTRO,
       GH_BENCH_DANCE=436+GH_BENCH_OUTRO, GH_BENCH_ROCK=328+GH_BENCH_OUTRO,
       GH_BENCH_STEAM=176+GH_BENCH_OUTRO, GH_BENCH_KISS=80+GH_BENCH_OUTRO,
       GH_BENCH_PAT=48+GH_BENCH_OUTRO, GH_BENCH_STAND=20+GH_BENCH_OUTRO,
       GH_BENCH_REPLY=GH_BENCH_CORE+90, GH_BENCH_GREETING=GH_BENCH_REPLY+90,
       GH_BENCH_TOTAL=GH_BENCH_GREETING+60 };
typedef struct {
  int x,y,vx,vy,camera,area,frame,facing,mode,grounded;
  int shutter_hits,brick_hits,visits,won,bath_complete,charge,punch_ticks;
  int message_ticks,bath_bare,kiss_ticks;
  int bench_ticks,bench_seen;
  const char *message;
  /* Grounded travel distance, appended to preserve observed field offsets. */
  int walk_distance;
  /* Input forgiveness counters; appended after the observed state prefix. */
  int jump_buffer, ledge_grace;
} GhState;
void gh_init(void);
void gh_step(unsigned buttons);
const GhState *gh_state(void);
const char *gh_prompt(void);
void gh_draw(void);
uint16_t *gh_pixels(void);
#endif
