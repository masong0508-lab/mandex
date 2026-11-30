/* Shared script called at the real handheld input/frame boundary. Constants
   in each adapter describe the screen artwork independently of the picker. */
static unsigned result_baseline[PROBE_H][PROBE_W];
static int probe_frame,probe_case;
static void result_expect(int ok,const char *what){
  if(!ok){fprintf(stderr,"FAIL %s case %d frame %d: %s\n",PROBE_PORT,probe_case,probe_frame,what);exit(1);}
}
static void result_snapshot(void){
  for(int y=0;y<PROBE_H;y++)for(int x=0;x<PROBE_W;x++)result_baseline[y][x]=probe_pixel(x,y);
}
static void result_changed(int mask){
  int counts[MX_RB_COUNT]={0};
  for(int y=0;y<PROBE_H;y++)for(int x=0;x<PROBE_W;x++){
    if(result_baseline[y][x]==probe_pixel(x,y))continue;
    int u=x-PROBE_X,v=y-PROBE_Y,s=PROBE_SCALE;
    int region=-1;
    if(results.body.rear && v>7*s && v<14*s && abs(u)>s && abs(u)<16*s)
      region=u<0?MX_RB_CHEEK_L:MX_RB_CHEEK_R;
    if(!results.body.rear && v>0 && v<10*s && abs(u)<7*s)region=MX_RB_BELLY;
    if(!results.body.rear && v> -10*s && v< -s && abs(u)>7*s && abs(u)<16*s)
      region=u<0?MX_RB_PIT_L:MX_RB_PIT_R;
    result_expect(region>=0 && (mask&(1<<region)),"changed pixel outside held part");
    counts[region]++;
  }
  for(int i=0;i<MX_RB_COUNT;i++)if(mask&(1<<i))result_expect(counts[i]>6,"held part moves visible pixels");
}
static void result_touch(int x,int y){g_keys|=KEY_TOUCH;g_touch.px=x;g_touch.py=y;}
static void result_grab(int x,int y){result_touch(PROBE_X+x*PROBE_SCALE,PROBE_Y+y*PROBE_SCALE);}
static const int result_outfits[]={0,11,12,9};
static void probe_outcome(int clip){
  app=ST_PLAY;load_level(0);was_state=MX_PLAY;
  world.score=728+(clip&3);world.pw_sel=0;
  for(int i=0;i<MX_STORY_LEVELS;i++)stats.stars[i]=1;
  if(clip==4){world.men=0;world.man.mode=MAN_NONE;world.loseT=RI(2);}
  else{world.ntargets=0;world.men=2;world.winT=RI(2);}
}
/* Skip only uneventful ticks between observed framebuffer samples. The
   following main-loop iteration must paint the exact next expected sample. */
static void probe_advance_to(int tick){
  result_expect(results.tick<=tick && !results.body.moving,"forward-only unheld fixture");
  uint32_t rng=world.rng;int score=world.score;
  for(int t=results.tick;t<tick;t++)mx_result_controls_tick(&results);
  result_expect(world.rng==rng && world.score==score,"presentation keeps simulation RNG and score intact");
  result_expect(results.tick==tick,"advanced to next rendering checkpoint");
}
static void probe_displayed(int tick,int frame){
  result_expect(results.tick==tick && probe_frame_id()==frame,"displayed timeline and art sample");
  result_expect(probe_art_pixels(frame),"actor pixels match the selected neutral atlas frame");
  int side_hint=0,belly_hint=0;
  for(int y=0;y<7;y++)for(int x=3;x<50;x++){
    side_hint+=probe_pixel(x,PROBE_HINT_Y+y)==PROBE_HINT_GOLD;
    belly_hint+=probe_pixel(x,PROBE_BELLY_Y+y)==PROBE_HINT_INK;
  }
  result_expect((side_hint>0)==(frame==MSF_FLEX_A || frame==MSF_BACK_C) &&
                (belly_hint>0)==(frame==MSF_FLEX_A),"visible control hints follow contact eligibility");
}
static void probe_ordinary_clip(int f){
  int simple=(int[]){0,1,2,4}[probe_case%4];
  int ends=(int[]){159,165,181,144}[probe_case%4];
  if(f==0){
    probe_outcome(simple);
    probe_style(probe_case/4,result_outfits[probe_case%4]);probe_setup();
    return;
  }
  if(f==1){
    result_expect(world.state==(simple==4?MX_LOSE:MX_WIN) &&
                  world.score==728+(simple&3)+(simple==4?0:6000),"production outcome and remaining-men bonus");
    probe_displayed(0,simple==4?MSF_SAD:MSF_IDLE_A);
    probe_advance_to(51);g_keys=KEY_X|KEY_L;result_grab(0,1);
    return;
  }
  if(f==2){
    probe_displayed(52,(int[]){MSF_BK_B,MSF_FLEX_B,MSF_POSE_A,MSF_SAD}[probe_case%4]);
    result_expect(!results.body.moving && !results.body.rear,"montage rejects touches and shoulder");
    probe_advance_to(ends-1);g_keys=KEY_L;result_grab(0,1);
    return;
  }
  if(f==3){
    probe_displayed(ends,MSF_FLEX_A);
    result_expect(!results.body.moving,"early held shoulder and stylus need a new edge");
    return;
  }
}

static void probe_front_controls(int f){
  if(f==1){
    const int y=PROBE_BAR_Y,w=PROBE_W*122/256;
    for(int i=0;i<2;i++){
      int x=(4+126*i)*PROBE_W/256;
      result_expect(probe_pixel(x,y)==PROBE_BORDER && probe_pixel(x+w-1,y)==PROBE_BORDER &&
                    probe_pixel(x,y-1)!=PROBE_BORDER && probe_pixel(x+w,y)!=PROBE_BORDER,"painted button bounds");
      result_expect(mx_result_button_at(x,y,PROBE_W)==i &&
                    mx_result_button_at(x+w,y,PROBE_W)==MX_RC_NO_ACTION,"button border and gutter agree");
    }
    result_expect(probe_warning(),"visible save warning");
    result_snapshot();probe_capture("front");
    result_grab(0,1);
  }else if(f==2){
    result_expect(results.body.region[MX_RB_BELLY].owner==MX_RC_STYLUS,"stylus picked belly");
    /* First spring update produces y=192. Stereo and rendering must not integrate again. */
    result_expect(results.body.region[MX_RB_BELLY].y==192,"one spring tick per displayed frame");
    result_touch(PROBE_W/4,PROBE_H-10);
  }else if(f<=7){
    result_touch(PROBE_W/4,PROBE_H-10);
  }else if(f==8){
    result_expect(app==ST_PLAY && world.state!=MX_PLAY,"drag across Continue stays captured");
    result_changed(1<<MX_RB_BELLY);
  }else if(f==9){
    result_expect(!results.body.region[MX_RB_BELLY].owner,"stylus released");
    result_grab(-10,-6);
  }else if(f==10){
    result_expect(results.body.region[MX_RB_PIT_L].owner==MX_RC_STYLUS,"left pit stylus hit");
    g_keys=KEY_L|KEY_R;result_grab(10,-6);
  }else if(f==11){
    result_expect(results.body.region[MX_RB_PIT_L].owner==MX_RC_STYLUS &&
                  results.body.region[MX_RB_PIT_R].owner==MX_RC_RIGHT,"crossing and pad cannot steal stylus");
    g_keys=KEY_L|KEY_R;
  }else if(f==12){
    result_expect(!results.body.region[MX_RB_PIT_L].owner,"failed shoulder grab requires a new edge");
    g_keys=KEY_R;result_grab(10,-6);
  }else if(f==13){
    result_expect(mx_rb_owner_region(&results.body,MX_RC_STYLUS)==MX_RB_NONE,"stylus cannot steal right shoulder");
  }else if(f==16){
    if(probe_case<3)result_grab(-13,-4); /* transparent arm edge on the Classic atlas */
  }else if(f==17){
    result_expect(mx_rb_owner_region(&results.body,MX_RC_STYLUS)==MX_RB_NONE,"transparent texel rejects touch");
  }else if(f==18){
    g_keys=KEY_R;
  }else if(f==19){
    result_grab(10,-6); /* same scan as the shoulder release */
  }else if(f==20){
    result_expect(results.body.region[MX_RB_PIT_R].owner==MX_RC_STYLUS,"fresh stylus can take released shoulder");
    g_keys=KEY_R; /* same scan as stylus release */
  }else if(f==21){
    result_expect(results.body.region[MX_RB_PIT_R].owner==MX_RC_RIGHT,"fresh shoulder can take released stylus");
  }else if(f<68){
    /* Let all springs return to their exact neutral coordinates. */
  }else if(f==68){
    result_expect(!mx_result_body_active(&results.body),"front pokes settle");
    result_changed(0);g_keys=KEY_L|KEY_R|PROBE_PULL;
  }else if(f<=74){
    g_keys=KEY_L|KEY_R|PROBE_PULL;
  }else if(f==75){
    result_changed((1<<MX_RB_PIT_L)|(1<<MX_RB_PIT_R));
    g_keys=KEY_X|KEY_L|KEY_R;
  }else if(f==76){
    result_expect(!results.body.rear && results.body.region[MX_RB_PIT_L].owner==MX_RC_LEFT &&
                  results.body.region[MX_RB_PIT_R].owner==MX_RC_RIGHT,"X during front hold preserves owners");
    g_keys=KEY_START|KEY_X|PROBE_PULL;
  }
}

static void probe_turn_entry(int f){
  if(f==0){
    result_expect(app==ST_PLAY && world.state==MX_PLAY && world.level==(probe_case%4!=3) &&
                  !results.body.moving && !world.pw_sel && !pad_used,"advance or retry while front shoulders are held");
    probe_outcome(3);probe_setup();
    return;
  }
  if(f==1){
    result_expect(world.state==MX_WIN && world.score==6731,"core victory added the remaining-men bonus");
    probe_displayed(0,MSF_SPIN_0);
    probe_advance_to(55);
  }else if(f==2){
    probe_displayed(56,MSF_SPIN_12);
    g_keys=KEY_X|KEY_L;result_grab(-9,10);
  }else if(f==3){
    probe_displayed(57,MSF_BACK_C);
    result_expect(!results.body.moving,"turn presses cannot grab next frame");
    g_keys=KEY_L;result_grab(-9,10);
  }else if(f==4){
    probe_displayed(58,MSF_BACK_C);
    result_expect(!results.body.moving,"held invalid inputs cannot capture after reveal");
    probe_advance_to(163);
  }else if(f==5){
    probe_displayed(164,MSF_BACK_C);
    result_expect(world.pw_sel==0 && probe_shortcuts_clear(),"result controls leave power/debug intact");
    result_snapshot();probe_capture("rear");
    result_expect(probe_pick(PROBE_X,PROBE_Y+10*PROBE_SCALE)==MX_RB_NONE,"pinned rear center misses");
    result_grab(-9,10);
  }
}

static void probe_rear_controls(int f){
  static int held_target;
  result_expect(results.tick==164 && results.body.rear,"captured last painted rear sample stays frozen");
  if(f==0){
    result_expect(results.body.region[MX_RB_CHEEK_L].owner==MX_RC_STYLUS,"visible crest acquired by stylus");
    g_keys=KEY_X;result_grab(-9,10);
  }else if(f==1){
    result_expect(results.body.region[MX_RB_CHEEK_L].owner==MX_RC_STYLUS,"visible outer crest captures left cheek");
    result_grab(5,10);
  }else if(f>=2 && f<8){
    result_expect(results.body.region[MX_RB_CHEEK_L].owner==MX_RC_STYLUS,"crossing keeps left cheek");
    result_grab(5,10);
  }else if(f==8){
    result_changed(1<<MX_RB_CHEEK_L);probe_capture("compressed");
  }else if(f==9){
    result_grab(5,10);
  }else if(f==10){
    result_expect(results.body.region[MX_RB_CHEEK_R].owner==MX_RC_STYLUS,"picked right cheek");
  }else if(f>=11 && f<=18){
    g_keys=KEY_L|KEY_R|PROBE_PULL;
  }else if(f==19){
    result_expect(results.body.region[MX_RB_CHEEK_L].x<0 && results.body.region[MX_RB_CHEEK_R].x>0,"opposing rear pulls");
    result_changed((1<<MX_RB_CHEEK_L)|(1<<MX_RB_CHEEK_R));probe_capture("pulled");
    int y=PROBE_Y+10*PROBE_SCALE;
    for(int side=-1;side<=1;side+=2){
      int newly_painted=0;
      unsigned background=probe_pixel(PROBE_X+side*18*PROBE_SCALE,y);
      for(int distance=8*PROBE_SCALE;distance<16*PROBE_SCALE;distance++){
        int x=PROBE_X+side*distance;
        if(result_baseline[y][x]==background && probe_pixel(x,y)!=background &&
           probe_pick(x,y)==(side<0?MX_RB_CHEEK_L:MX_RB_CHEEK_R))newly_painted++;
      }
      result_expect(newly_painted>=2,"newly painted outer edge is pickable on each side");
    }
    held_target=results.body.region[MX_RB_CHEEK_R].tx;
    g_keys=KEY_R|PROBE_PULL;
  }else if(f==20){
    result_expect(results.body.region[MX_RB_CHEEK_R].tx==held_target,"releasing left preserves the opposing right pull");
    result_expect(!results.body.region[MX_RB_CHEEK_L].owner && results.body.region[MX_RB_CHEEK_R].owner==MX_RC_RIGHT,"independent release");
    g_keys=KEY_R|PROBE_PULL;result_grab(-5,10);
  }else if(f==21){
    result_expect(results.body.region[MX_RB_CHEEK_L].owner==MX_RC_STYLUS,"stylus captures the released left cheek");
    g_keys=KEY_L|KEY_R|PROBE_PULL;result_grab(-5,10);
  }else if(f==22){
    result_expect(results.body.region[MX_RB_CHEEK_L].owner==MX_RC_STYLUS &&
                  results.body.region[MX_RB_CHEEK_R].owner==MX_RC_RIGHT,"denied shoulder leaves both owners intact");
    result_expect(held_target>0 && results.body.region[MX_RB_CHEEK_R].tx==held_target,
                  "denied left shoulder preserves the opposing right pull");
    g_keys=KEY_R|PROBE_PULL;
  }else if(f==23){
    g_keys=KEY_X|KEY_R|PROBE_PULL;result_touch(PROBE_W/2,PROBE_H-10);
  }else if(f==24){
    result_expect(results.body.rear && results.body.region[MX_RB_CHEEK_R].owner==MX_RC_RIGHT &&
                  app==ST_PLAY,"X and blank gutter preserve existing owner");

  }
}

static void probe_return_and_navigation(int f){
  if(f==1){probe_displayed(165,MSF_SPIN_R11);probe_advance_to(220);}
  else if(f==2){probe_displayed(221,MSF_SPIN_0);}
  else if(f==3){probe_displayed(222,MSF_DANCE_A);probe_advance_to(230);}
  else if(f==4){probe_displayed(231,MSF_DANCE_B);probe_advance_to(239);}
  else if(f==5){probe_displayed(240,MSF_FLEX_A);g_keys=KEY_SELECT|PROBE_PULL;}
  else if(f==6){
    result_expect(results.body.region[MX_RB_BELLY].owner==MX_RC_BELLY,"SELECT front belly");
    result_expect(world.score==6731 && PROBE_WORLD_DRAWS==0,"result score and covered world");
    if(probe_case%3==0)result_touch(PROBE_W/4,PROBE_H-10); /* fresh Continue/Retry */
    else g_keys=(probe_case%3==1?KEY_A:KEY_START)|KEY_X|PROBE_PULL;
  }else if(f==7){
    result_expect(app==ST_PLAY && world.state==MX_PLAY && world.level==1 &&
                  !results.body.moving && !results.body.warped && !pad_used && !dragging &&
                  !world.pw_sel,"fresh Continue/Retry loads and clears ownership");
    world.state=MX_LOSE;was_state=MX_LOSE;mx_result_controls_begin(&results,0,world.level,world.score);
    result_grab(-10,-6);
  }else if(f==8){
    g_keys=KEY_B|KEY_START|KEY_A|KEY_R|KEY_L|KEY_X|PROBE_PULL;
  }else if(f==9){
    result_expect(app==ST_TITLE && world.state==MX_PLAY && !results.body.moving &&
                  !dragging && !pad_used && !world.pw_sel,"B wins without same-frame gameplay inputs");
  }else if(f==10){
    result_expect(probe_shortcuts_clear(),"shoulder release on title is quiet");
    app=ST_PLAY;world.state=MX_LOSE;was_state=MX_LOSE;mx_result_controls_begin(&results,0,world.level,world.score);
    result_touch(5*PROBE_W/6,PROBE_H-10);
  }else if(f==11){
    result_expect(app==ST_TITLE,"fresh Menu button returns to title");
    /* Continue directly into an unseen chapter closer as a part is held. */
    app=ST_PLAY;load_level(MX_CH2_START-1);world.state=MX_WIN;was_state=MX_WIN;
    end_seen=0;
    mx_result_controls_begin(&results,1,world.level,world.score);
    for(int i=0;i<240;i++)mx_result_controls_tick(&results);
    g_keys=KEY_SELECT;
  }else if(f==12){
    result_expect(results.body.region[MX_RB_BELLY].owner==MX_RC_BELLY,"pre-cutscene hold");
    g_keys=KEY_START|KEY_X|KEY_L;
  }else if(f==13){
    result_expect(app==ST_INTRO && intro_level==MX_CH2_START &&
                  !results.body.moving && !results.body.warped,"chapter closer clears result hold and consumes other inputs");
    printf("%s outcome clips, displayed pixels, frozen captures and navigation passed (art=%d outfit=%d)\n",
           PROBE_PORT,probe_case/4,result_outfits[probe_case%4]);
    if(++probe_case==8)exit(0);
    probe_frame=0;
  }
}

static void result_probe_step(void){
  enum { FRONT_START=3, TURN_START=80, REAR_START=86, RECOVERY_START=111 };
  static int settled;
  int f=probe_frame++;
  g_keys=0;
  if(f==0)settled=0;
  if(f<=FRONT_START)probe_ordinary_clip(f);
  else if(f<TURN_START)probe_front_controls(f-FRONT_START);
  else if(f<REAR_START)probe_turn_entry(f-TURN_START);
  else if(f<RECOVERY_START)probe_rear_controls(f-REAR_START);
  else if(!settled){
    result_expect(!results.body.moving || f-RECOVERY_START+1<240,"rear recovery still moving 240 frames after release");
    result_expect(results.tick==164 && results.body.rear,"release freezes the painted sample through recoil");
    if(f==RECOVERY_START+2)probe_capture("recoil");
    if(!results.body.moving){
      result_changed(0);probe_capture("settled");settled=f;
    }
  }else probe_return_and_navigation(f-settled);
}
