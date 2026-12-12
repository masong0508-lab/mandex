/* Feed the shipping Maple loop one poll at a time, observing the previous
   poll through the actual game world. The normal PVR host stub still draws. */
static int game_pad_step(void){
  static int frame=-1,men;
  static float x,y;
  MxMan *m=&world.man;
  memset(&game_pad,0,sizeof game_pad);
#define EXPECT(cond) do{if(!(cond)){fprintf(stderr,"DC input poll %d: %s\n",frame,#cond);exit(1);}}while(0)
  switch(++frame){
  case 0:
    title_lv=22;
    game_pad.buttons=CONT_A;
    break;
  case 1:
    EXPECT(!on_title && world.level==22 && m->mode==MAN_AIM);
    men=world.men;
    game_pad.joyx=-10;game_pad.joyy=11;
    break;
  case 2:
    EXPECT(m->x==MX_ANCHOR_X && m->y==MX_ANCHOR_Y);
    game_pad.joyx=-100;game_pad.joyy=8;
    break;
  case 3:
    EXPECT(m->y>MX_ANCHOR_Y && m->x<MX_ANCHOR_X);
    game_pad.joyx=-100;game_pad.joyy=48;game_pad.rtrig=155;
    break;
  case 4:
    x=m->x;y=m->y;
    EXPECT(x<MX_ANCHOR_X-6 && y>MX_ANCHOR_Y+2);
    game_pad.rtrig=120;
    break;
  case 5:
    EXPECT(m->x==x && m->y==y);
    game_pad.rtrig=220;game_pad.buttons=CONT_DPAD_UP;
    break;
  case 6:
    EXPECT(m->x==x && fabsf(m->y-y+MX_PULL_MAX/64)<0.0001f);
    y=m->y;
    game_pad.rtrig=220;game_pad.buttons=CONT_DPAD_UP;
    break;
  case 7:
    EXPECT(m->x==x && m->y==y && !m->seated);
    game_pad.rtrig=200;game_pad.joyx=127;game_pad.buttons=CONT_A;
    break;
  case 8:
    EXPECT(m->mode==MAN_FLY && m->vx>0 && m->vy<0 && world.men==men-1);
    game_pad.buttons=CONT_Y|CONT_A;
    break;
  case 9:
    EXPECT(m->mode==MAN_AIM && world.men==men);
    game_pad.rtrig=255;game_pad.joyx=-120;
    break;
  case 10:
    EXPECT(fabsf(m->x-MX_ANCHOR_X+MX_PULL_MAX)<0.001f);
    break;
  case 11:
    EXPECT(m->x==MX_ANCHOR_X && world.men==men);
    game_pad.buttons=CONT_START|CONT_B;game_pad.joyx=-127;
    break;
  case 12:
    EXPECT(paused && m->mode==MAN_AIM && world.men==men);
    game_pad.buttons=CONT_A;
    break;
  case 13:
    EXPECT(!paused && m->mode==MAN_AIM);
    game_pad.buttons=CONT_A;game_pad.joyx=-120;
    break;
  case 14:
    EXPECT(m->mode==MAN_AIM && world.men==men);
    mx_set_pull(&world,-10,5);mx_release(&world);
    for(int i=0;i<900 && m->mode!=MAN_WALK;i++)tick(0);
    EXPECT(m->mode==MAN_WALK);
    game_pad.joyx=-100;game_pad.buttons=CONT_DPAD_RIGHT;
    break;
  case 15:
    EXPECT(m->in_ax==1);
    game_pad.joyx=-50;
    break;
  case 16:
    EXPECT(m->in_ax==-1);
    game_pad.joyx=-37;
    break;
  case 17:
    EXPECT(m->in_ax==-1);
    game_pad.joyx=-25;
    break;
  case 18:
    EXPECT(m->in_ax==0);
    game_pad.joyx=70;game_pad.buttons=CONT_B;
    break;
  case 19:
    EXPECT(m->in_ax==1 && m->in_punch);
    return 0; /* unplug */
  case 20:
    EXPECT(!m->in_ax && !m->in_jump && !m->in_punch && !m->in_stomp);
    game_pad.buttons=CONT_B;
    break;
  case 21:
    EXPECT(!m->in_punch);
    break;
  case 22:
    game_pad.buttons=CONT_B;
    break;
  case 23:
    EXPECT(m->in_punch);
    game_pad.ltrig=game_pad.rtrig=240;
    break;
  case 24:
    EXPECT(m->mode==MAN_WALK);
    break;
  case 25:
    game_pad.ltrig=240;
    break;
  case 26:
    EXPECT(m->mode!=MAN_WALK);
    game_pad.buttons=CONT_Y;
    break;
  case 27:
    EXPECT(m->mode==MAN_AIM && aim_feel==DC_LINEAR);
    game_pad.buttons=CONT_START;
    break;
  case 28:case 30:
    game_pad.buttons=CONT_DPAD_UP;
    break;
  case 29:case 34:
    break;
  case 31:
    EXPECT(paused && pause_row==DC_PAUSE_AIM);
    game_pad.buttons=CONT_A;
    break;
  case 32:
    EXPECT(paused && aim_feel==DC_FINE);
    game_pad.buttons=CONT_A;
    break;
  case 33:
    EXPECT(paused && aim_feel==DC_FINE);
    game_pad.buttons=CONT_START;
    break;
  case 35:
    EXPECT(!paused && aim_feel==DC_FINE);
    game_pad.joyx=-68;game_pad.rtrig=240;
    break;
  case 36:
    EXPECT(dc_aim.steady && fabsf(m->x-MX_ANCHOR_X+MX_PULL_MAX*0.375f)<0.0001f);
    game_pad.buttons=CONT_B; /* same poll as R release */
    break;
  case 37:
    EXPECT(m->mode==MAN_FLY && m->vx>0 && !dc_aim.steady);
    for(int i=0;i<MX_VALVE_UNLOCK_LEVELS;i++)stats.stars[i]=1;
    game_pad.buttons=CONT_Y;
    break;
  case 38:
    EXPECT(mx_valve_unlocked(&stats) && aim_feel==DC_FINE);
    game_pad.buttons=CONT_DPAD_DOWN;game_pad.rtrig=200;
    break;
  case 39:
    EXPECT(!world.valve_ok && dc_aim.steady);
    break;
  case 40:
    game_pad.buttons=CONT_DPAD_DOWN;
    break;
  case 41:
    EXPECT(world.valve_ok);
    game_pad.buttons=CONT_DPAD_UP;
    break;
  case 42:
    EXPECT(m->seated);
    game_pad.rtrig=200;
    break;
  case 43:
    EXPECT(m->seated && !dc_aim.steady);
    puts("DC_GAMEPAD_PASS radial aim, hold, trim, launch, pause, walk, disconnect, triggers, sensitivity and valve");
    exit(0);
  default:abort();
  }
#undef EXPECT
  return 1;
}
