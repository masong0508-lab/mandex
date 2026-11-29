/* Exercise the production collision paths in both numeric modes. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../core/mx.c"
#include "mx_meta.h"
#include "mx_tool_feedback.h"

static MxWorld w;


static void scene(int power, int speed){
  memset(&w, 0, sizeof w);
  w.state = MX_PLAY;
  w.man.mode = MAN_FLY;
  w.man.x = w.man.y = R(20.5);
  w.man.rad = MAN_R0;
  w.man.vx = RI(speed);
  w.man.pwr = power;
}

static void hit(int power, int moving, int partial){
  const int speed = partial ? 20 : 40;
  const double energy = 0.5 * speed * speed;
  const double cost = 17.19 * (power == PW_BREAKER ? .65 : 1.0);
  scene(power, speed);
  int at = IDX(20, 20);
  MxChunk *ch = &w.chunks[0];
  MxCell *a = &ch->cells[0];
  if(moving){
    ch->active = ch->count = 1;
    ch->x = a->wx = w.man.x;
    ch->y = a->wy = w.man.y;
    ch->hitCd = RI(1);
    a->m = MX_TNT;
    a->h = RI(32);
  }else{
    w.grid[at] = MX_TNT;
    w.hp[at] = RI(32);
  }
  man_plow(&w);
  if(partial){
    assert(fabs(RTOF(moving ? a->h : w.hp[at]) - (32 - energy / cost)) < .02);
    assert(w.nexpl == 0 && w.man.mode == MAN_STUCK);
  }else{
    assert(moving ? a->dead : !w.grid[at]);
    assert(w.nexpl == 1);
    assert(fabs(RTOF(w.man.vx) - sqrt(2 * (energy - 32 * cost))) < .03);
  }
}

int main(void){
  assert(PW_BREAKER == 6 && MX_TOOL_BREAKER == 7);
  init_tables(); init_mats();
  for(int moving = 0; moving < 2; moving++){
    for(int partial = 0; partial < 2; partial++){
      hit(PW_NONE, moving, partial);
      hit(PW_BREAKER, moving, partial);
    }
  }
  /* A low-speed frontal shield block is still resolved by bat_block. */
  scene(PW_BREAKER, 20);
  tgtr(&w, 21, 21, LK_SHIELD, 0);
  MxTarget *t = &w.targets[0];
  t->x = w.man.x + R(.5); t->y = w.man.y; t->face = -1;
  man_plow(&w);
  assert(t->alive && t->armor && t->hp == 2 && w.man.vx < 0);

  assert(mx_tool_power(MX_TOOL_BREAKER) == PW_BREAKER);
  assert(!strcmp(mx_tool_name(MX_TOOL_BREAKER), "BREAKER"));
  assert(!strcmp(mx_power_name(PW_BREAKER), "BREAKER"));
  assert(strlen(mx_tool_effect(PW_BREAKER)) > 0);
  assert(sizeof w.st_pw == 4 * sizeof(int));
  mx_load(&w, 0);
  assert(!w.pw_sel && mx_tool_stock(&w, PW_BREAKER) == 1);
  int counters[4] = {11, 22, 33, 44};
  memcpy(w.st_pw, counters, sizeof counters);
  mx_select_power(&w, PW_BREAKER);
  mx_set_pull(&w, RI(-1), 0); mx_release(&w);
  assert(w.man.mode == MAN_AIM && w.pw_sel == PW_BREAKER);
  mx_set_pull(&w, RI(-8), 0); mx_release(&w); mx_release(&w);
  assert(w.man.pwr == PW_BREAKER && !w.pw_sel);
  assert(!mx_tool_stock(&w, PW_BREAKER) && !memcmp(w.st_pw, counters, sizeof counters));
  mx_load(&w, 0);
  w.pw_left[PW_BREAKER] = 0;
  mx_select_power(&w, PW_BREAKER);
  assert(!w.pw_sel);
  w.pw_sel = PW_BREAKER;
  mx_set_pull(&w, RI(-8), 0); mx_release(&w);
  assert(w.man.mode == MAN_FLY && w.man.pwr == PW_NONE && !w.pw_sel);
  puts("RECOVERY_TOOL_PASS energy=standing,moving stock=guarded counters=4 armor=shield tnt=single");
  return 0;
}
