/*
 * Host harness: runs the REAL ds/source/main.c game loop (title -> play -> flings -> win/lose)
 * against the stub libnds, feeding it scripted stylus/button input, and dumps both screens
 * as PPM files at chosen frames.  Also counts sound-channel use.
 *
 *   gcc -DMX_FIXED -Istubs -I../core -I../ds/source ds_render.c ../ds/source/gfx.c ../ds/source/sfx.c ../core/mx.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <stdint.h>
#include "nds.h"

u16 BG_PALETTE[256], BG_PALETTE_SUB[256]; u8 BG_GFX[65536], BG_GFX_SUB[65536];

/* ---- stub hardware ---- */
static int g_down, g_held, g_up, g_prev, g_keys; static touchPosition g_touch;
void lcdMainOnBottom(void){} void videoSetMode(int m){(void)m;} void videoSetModeSub(int m){(void)m;}
void vramSetBankA(int m){(void)m;} void vramSetBankC(int m){(void)m;}
int bgInit(int a,int b,int c,int d,int e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
int bgInitSub(int a,int b,int c,int d,int e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
void soundEnable(void){}
void scanKeys(void){ g_down = g_keys & ~g_prev; g_up = g_prev & ~g_keys; g_held = g_keys; g_prev = g_keys; }
int keysDown(void){return g_down;} int keysHeld(void){return g_held;} int keysUp(void){return g_up;}
void touchRead(touchPosition*t){ *t = g_touch; }
static int psg_used[16], noise_used[16], nextid = 1, sound_calls, sound_dropped, psg_peak, noise_peak;
static int count(int *a){ int n = 0; for(int i = 0; i < 16; i++) n += a[i] != 0; return n; }
int soundPlayPSG(int d,u16 f,u8 v,u8 p){
  (void)d;(void)f;(void)v;(void)p; sound_calls++;
  if(count(psg_used) >= 6){ sound_dropped++; return -1; }
  for(int i = 0; i < 16; i++){
    if(psg_used[i]) continue;
    psg_used[i] = nextid++;
    if(count(psg_used) > psg_peak) psg_peak = count(psg_used);
    return i;
  }
  return -1;
}
int soundPlayNoise(u16 f,u8 v,u8 p){
  (void)f;(void)v;(void)p; sound_calls++;
  if(count(noise_used) >= 2){ sound_dropped++; return -1; }
  for(int i = 0; i < 16; i++){
    if(noise_used[i]) continue;
    noise_used[i] = nextid++;
    if(count(noise_used) > noise_peak) noise_peak = count(noise_used);
    return 100 + i;
  }
  return -1;
}
static int wave_used[8], wave_peak, wave_vol_calls, wave_bad_vol;
int soundPlayWave(const signed char *t,u16 f,u8 v,u8 p){                 /* PCM channels 0..7 (the two music voices and the soft-tone effects) */
  (void)p; sound_calls++;
  if(!t || ((unsigned long)t & 3) || f < 50 || f > 1700 || v == 0 || v > 127){ wave_bad_vol++; }
  for(int i = 0; i < 8; i++){ if(wave_used[i]) continue; wave_used[i] = 1; int n = 0; for(int k = 0; k < 8; k++) n += wave_used[k]; if(n > wave_peak) wave_peak = n; return 200 + i; }
  sound_dropped++; return -1;
}
void soundSetVol(int id,u8 v){ if(id < 200 || id >= 208 || !wave_used[id-200] || v > 127) wave_bad_vol++; wave_vol_calls++; }
void soundKill(int id){ if(id >= 200) wave_used[id-200] = 0; else if(id >= 100) noise_used[id-100] = 0; else if(id >= 0) psg_used[id] = 0; }
void soundSetFreq(int id,int f){(void)id;(void)f;}
void dmaCopy(const void*a,void*b,u32 n){memcpy(b,a,n);} void DC_FlushRange(const void*a,u32 n){(void)a;(void)n;}
static u32 g_ticks = 100000;      /* what the stub profiler reports for the physics step (a test raises it to look slow) */
void cpuStartTiming(int t){(void)t;} u32 cpuEndTiming(void){ return g_ticks; }

/* ---- the real game ---- */
#define main ds_main
#include "../ds/source/main.c"
#undef main
#ifdef MX_NATIVE_POLISH_WORK
#define REPLAY_PORT "DS"
#define REPLAY_OPTIONS opt
#define REPLAY_SAVE save_sync
#include "native_replay_probe.h"
#endif

static int ds_guide_visible(void){
  static u8 pixels[256*192];
  View view={pixels,2,-8,-40};
  memset(pixels,0,sizeof pixels);
  draw_aim_dots(&view);
  return memchr(pixels,C_WHITE,sizeof pixels)!=NULL;
}

#ifdef MX_NATIVE_POLISH_WORK
static void ds_native_menu_step(void){
  static int step,failed;
  static u8 pixels[sizeof buf_bot];
  switch(step++){
  case 0:
    app=ST_PLAY;load_level(0);world.banner=0;g_keys=KEY_START;
    break;
  case 1:
    if(app!=ST_PAUSE)failed=1;
    break;
  case 2:
    ds_bottom_world_draws=0;g_keys=KEY_X;
    break;
  case 3:
    memcpy(pixels,buf_bot,sizeof pixels);
    memset(buf_bot,0x9a,sizeof buf_bot);options_bottom(buf_bot);
    printf("DS_MENU_WORK pause_options_world_draws=%u compared_bytes=%zu\n",ds_bottom_world_draws,sizeof pixels);
    if(!opt_open || memcmp(pixels,buf_bot,sizeof pixels) || ds_bottom_world_draws){
      fputs("FAIL: DS pause Options must match every lower pixel and skip its covered world\n",stderr);failed=1;
    }
    ds_bottom_world_draws=0;g_keys=KEY_B;
    break;
  case 4:
    if(opt_open || app!=ST_PAUSE || ds_bottom_world_draws!=1){
      fputs("FAIL: DS returns to the frozen world when Options closes\n",stderr);failed=1;
    }
    exit(failed);
  }
}
static int ds_record_label_pixels(void){
  int lit=0;
  for(int y=150;y<157;y++)for(int x=100;x<156;x++)lit+=buf_top[y*256+x]==C_PINK;
  return lit;
}
static void ds_native_record_step(void){
  static const struct { int previous,score,shows; } cases[]={
    {0,100,1}, {100,200,1}, {200,200,0}, {200,100,0}
  };
  static int step,failed;
  const int scenario=step/4,phase=step++%4;
  int prior=cases[scenario].previous,score=cases[scenario].score,shows=cases[scenario].shows;
  if(phase==0){
    app=ST_PLAY;load_level(0);
    stats.best[0]=prior;world.state=MX_WIN;world.score=score;
  }else if(phase==1){
    if(stats.best[0]!=(unsigned)(score>prior?score:prior)){
      fputs("FAIL: DS win transition did not record the expected best\n",stderr);failed=1;
    }
    end_t=61;frame=(frame&~31)+15;
  }else{
    const int pixels=ds_record_label_pixels();
    printf("DS_RECORD_LABEL previous=%d at_win=%d latest_score=%d pink_pixels=%d\n",
           prior,score,world.score,pixels);
    if((pixels>20)!=shows){
      fputs("FAIL: DS NEW BEST label must come from a strict win-time snapshot\n",stderr);failed=1;
    }
    if(phase==2)world.score=shows?700:300; /* A late score changes the display only. */
    else if(scenario==3)exit(failed);
  }
}
#endif

#ifdef MX_DS_PROFILE_HOST
/* Actual host CPU microseconds, never DS clock cycles or hardware FPS.
   These functions instrument the shared game loop but are built out of ROMs. */
static uint64_t ds_marks[7],ds_phase_sum[6],ds_phase_max[6];
static unsigned ds_frame_hash=2166136261u,ds_hash_samples;
static void ds_hash_frame(void){
  /* Entire two-screen image: captures every pixel from the real DS game
     loop with deterministic controller inputs, not a synthetic test sprite. */
  for(int i=0;i<256*192;i++){
    ds_frame_hash=(ds_frame_hash^buf_top[i])*16777619u;
    ds_frame_hash=(ds_frame_hash^buf_bot[i])*16777619u;
  }
  ds_hash_samples++;
}

static uint64_t ds_perf_nsec(void);
static uint64_t ds_layer_stamp,ds_layer_sum[9],ds_layer_max[9];
static unsigned ds_layer_frames;
static int ds_layer_prev=-1;
void ds_perf_layer(int stage){
  uint64_t now=ds_perf_nsec();
  if(stage==0){ds_layer_prev=0;ds_layer_stamp=now;return;}
  if(stage>0&&stage<=9&&ds_layer_prev==stage-1){
    uint64_t dt=now-ds_layer_stamp;
    ds_layer_sum[stage-1]+=dt;
    if(dt>ds_layer_max[stage-1])ds_layer_max[stage-1]=dt;
    if(stage==9)ds_layer_frames++;
  }
  ds_layer_stamp=now;ds_layer_prev=stage;
}
static unsigned ds_phase_frames;
static uint64_t ds_perf_nsec(void){
  struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
  return (uint64_t)t.tv_sec*1000000000ull+t.tv_nsec;
}
void ds_perf_mark(int stage){
  ds_marks[stage]=ds_perf_nsec();
  if(stage==6&&app==ST_PLAY&&(frame%23)==0)ds_hash_frame();
  if(stage==6&&app==ST_PLAY&&ds_marks[1]>=ds_marks[0]&&ds_marks[2]>=ds_marks[1]&&
     ds_marks[3]>=ds_marks[2]&&ds_marks[4]>=ds_marks[3]&&
     ds_marks[5]>=ds_marks[4]&&ds_marks[6]>=ds_marks[5]){
    uint64_t spans[6]={
      ds_marks[1]-ds_marks[0],ds_marks[2]-ds_marks[1],
      ds_marks[3]-ds_marks[2],ds_marks[4]-ds_marks[3],
      ds_marks[5]-ds_marks[4],ds_marks[6]-ds_marks[5]};
    for(int k=0;k<6;k++){ds_phase_sum[k]+=spans[k];if(spans[k]>ds_phase_max[k])ds_phase_max[k]=spans[k];}
    ds_phase_frames++;
  }
}
static void ds_perf_report(void){
  if(!ds_phase_frames){fputs("DS_HOST_PROFILE no play frames\n",stderr);exit(1);}
  printf("DS_FRAME_HASH checksum=%08x screen_samples=%u\n",ds_frame_hash,ds_hash_samples);
  static const char*const labels[6]={"input","physics","events","top_draw","bottom_draw","vblank_dma"};
  uint64_t total=0;for(int k=0;k<6;k++)total+=ds_phase_sum[k];
  printf("DS_HOST_PROFILE level=%d name=%s samples=%u cpu_frame_mean_us=%.1f sim_updates=%u\n",
         world.level+1,mx_level_name(world.level),ds_phase_frames,
         (double)total/ds_phase_frames/1000.0,ds_phase_frames);
  for(int k=0;k<6;k++)printf("DS_PHASE phase=%s mean_us=%.1f peak_us=%.1f share_pct=%.1f\n",
       labels[k],(double)ds_phase_sum[k]/ds_phase_frames/1000.0,
       (double)ds_phase_max[k]/1000.0,total?100.*(double)ds_phase_sum[k]/total:0.);
  if(ds_layer_frames){
    static const char*const layers[9]={
      "background","ground_props","wallpaper_facades","masonry_voxels",
      "roof_trim","rubble_chunks","targets_props","man_and_aim","particles"};
    uint64_t total_layers=0;for(int k=0;k<9;k++)total_layers+=ds_layer_sum[k];
    for(int k=0;k<9;k++)
      printf("DS_TOP_LAYER name=%s mean_us=%.2f max_us=%.2f share_pct=%.1f\n",
         layers[k],(double)ds_layer_sum[k]/ds_layer_frames/1000.,
         (double)ds_layer_max[k]/1000.,
         total_layers?100.*(double)ds_layer_sum[k]/total_layers:0.);
  }
#ifdef MX_HOST_PHYS_PROFILE
  { extern void mx_profile_dump(void); mx_profile_dump(); }
#endif
  puts("DS_HOST_PROFILE measured_on=linux_x86_64 NOT_DS_HARDWARE_FPS");
}
#endif
#include "intro.h"

static void dump(const u8 *buf, const u16 *pal, const char *fn){
  FILE *f = fopen(fn, "wb"); fprintf(f, "P6\n256 192\n255\n");
  for(int i = 0; i < 256 * 192; i++){ u16 c = pal[buf[i]]; unsigned char rgb[3] = { (c & 31) << 3, ((c >> 5) & 31) << 3, ((c >> 10) & 31) << 3 }; fwrite(rgb, 1, 3, f); }
  fclose(f);
}
static const char *OUT = "/tmp/dsr";
static void shot(const char *name){
  char p[256]; snprintf(p, sizeof p, "%s_%s_top.ppm", OUT, name); dump(BG_GFX_SUB, BG_PALETTE_SUB, p);
  snprintf(p, sizeof p, "%s_%s_bot.ppm", OUT, name); dump(BG_GFX, BG_PALETTE, p);
}

/* ---- scripted player ---- */
static int vf;                       /* vblank counter */
static int stat_max_nev, stat_max_parts, stat_frames_play;
static int shots_taken, launches, max_frames = 9000;
static int aim_phase = -1, aim_t;    /* stylus drag state machine */
#define POL(a) { -11.5 * cos((a) * 3.14159265 / 180), 11.5 * sin((a) * 3.14159265 / 180) }
static const struct { double dx, dy; } SHOTS[] = { POL(18), POL(26), POL(34), POL(22), POL(44), POL(30) };
static int start_clicks;


/* ---- stub cartridge chip: a file named by MX_SAVE_PATH (8192 bytes, erased = 0xFF); no variable = no chip ---- */
#include "mx_meta.h"
static int sv_reads, sv_writes;
int card_save_read(u8 *d, int n){
  const char *p = getenv("MX_SAVE_PATH"); if(!p) return 0;
  memset(d, 0xFF, n); FILE *f = fopen(p, "rb"); if(f){ size_t r = fread(d, 1, n, f); (void)r; fclose(f); }
  sv_reads++; return 1;
}
int card_save_write(const u8 *s, int n){
  const char *p = getenv("MX_SAVE_PATH"); if(!p) return 0;
  u8 chip[8192]; memset(chip, 0xFF, sizeof chip); FILE *f = fopen(p, "rb"); if(f){ size_t r = fread(chip, 1, sizeof chip, f); (void)r; fclose(f); }
  memcpy(chip, s, n); f = fopen(p, "wb"); if(!f) return 0; fwrite(chip, 1, sizeof chip, f); fclose(f); sv_writes++; return 1;
}
static void save_report(void){
  const char *p = getenv("MX_SAVE_PATH"); if(!p) return;
  u8 b[MX_SAVE_MAX]; MxStats s; int o = 0; mx_meta_init(&s); card_save_read(b, MX_SAVE_MAX); sv_reads--;
  MxOptions op = { 9, 9 };
  int ok = mx_meta_unpack_opt(&s, &o, &op, b, MX_SAVE_MAX);
  printf("save: chip reads=%d writes=%d file_valid=%d wins=%d best[0]=%u stars[0]=%d opt_collapse=%d opt_tool=%d\n", sv_reads, sv_writes, ok, ok ? s.wins : -1, ok ? (unsigned)s.best[0] : 0u, ok ? s.stars[0] : -1, ok ? op.collapse : -1, ok ? op.tool : -1);
}
static void summary(void){
  printf("play frames=%d  max events/frame=%d  max live particles=%d/%d\n", stat_frames_play, stat_max_nev, stat_max_parts, NPART);
  printf("final: level=%d state=%d men=%d manmode=%d launches=%d aim_phase=%d targets=%d/%d\n", world.level + 1, world.state, world.men, world.man.mode, launches, aim_phase, mx_targets_alive(&world), world.ntargets);
  for(int c = 0; c < MX_MAX_CHUNKS; c++) if(world.chunks[c].active){ const MxChunk *k = &world.chunks[c]; printf("  chunk %d: cells=%d x=%.1f y=%.1f vx=%.3f vy=%.3f w=%.3f sleep=%.2f age=%.1f ang=%.2f\n", c, k->count, RTOF(k->x), RTOF(k->y), RTOF(k->vx), RTOF(k->vy), RTOF(k->w), RTOF(k->sleep), RTOF(k->age), RTOF(k->ang)); }
  printf("sound calls=%d dropped(no free channel)=%d  peak PSG=%d/6  peak noise=%d/2  music wave channels peak=%d (fades=%d, bad=%d)  substeps=%d\n", sound_calls, sound_dropped, psg_peak, noise_peak, wave_peak, wave_vol_calls, wave_bad_vol, world.substeps);
  save_report();
}
#ifdef MX_RESULT_TEST
#define PROBE_PORT "DS"
#define PROBE_W 256
#define PROBE_H 192
#define PROBE_X 128
#define PROBE_Y 86
#define PROBE_SCALE 3
#define PROBE_HINT_Y 64
#define PROBE_BELLY_Y 106
#define PROBE_HINT_GOLD C_GOLD
#define PROBE_HINT_INK C_UILINE
#define PROBE_BAR_Y 170
#define PROBE_BORDER C_UILINE
#define PROBE_PULL KEY_LEFT
#define PROBE_WORLD_DRAWS ds_bottom_world_draws
static int probe_frame_id(void){return result_pose().frame;}
static unsigned probe_pixel(int x,int y){return buf_bot[y*256+x];}
static int probe_art_pixels(int frame){
  static u8 expected[256*192];
  memset(expected,C_UIBG,sizeof expected);
  spr_man_frame(expected,PROBE_X,PROBE_Y,12,1,frame,NULL);
  for(int y=PROBE_Y-15*PROBE_SCALE;y<=PROBE_Y+12*PROBE_SCALE;y++)
    if(memcmp(expected+y*256+PROBE_X-12*PROBE_SCALE,
              buf_bot+y*256+PROBE_X-12*PROBE_SCALE,24*PROBE_SCALE))return 0;
  return 1;
}
static MxRbRegion probe_pick(int x,int y){
  MxResultIndexedPose pose=result_pose();
  return spr_man_result_pick(&results.body,&pose,x,y);
}
static void probe_style(int cel,int outfit){opt.art_style=cel;outfit_sel=outfit;apply_outfit(outfit);}
static void probe_setup(void){save_off=1;end_t=70;ds_bottom_world_draws=0;debug_on=0;}
static int probe_warning(void){
  int count=0;
  for(int y=161;y<166;y++)for(int x=66;x<190;x++)count+=buf_top[y*256+x]==C_RED;
  return count>25;
}
static int probe_shortcuts_clear(void){return !debug_on;}
static void probe_capture(const char *pose){
  const char *dir=getenv("MX_RESULT_SHOTS");if(!dir)return;
  char path[512];snprintf(path,sizeof path,"%s/ds-%d-%d-%s.ppm",dir,cel_pal_active,outfit_sel,pose);
  dump(buf_bot,BG_PALETTE,path);
  if(!strcmp(pose,"front")){
    snprintf(path,sizeof path,"%s/ds-%d-%d-status.ppm",dir,cel_pal_active,outfit_sel);dump(buf_top,BG_PALETTE_SUB,path);
  }
}
#include "native_result_body_handheld_probe.h"
#endif
void swiWaitForVBlank(void){
#ifdef MX_RESULT_TEST
  if(getenv("DS_RESULT_PROBE")){result_probe_step();return;}
#endif
  vf++;
  g_keys = 0; /* default: nothing held; script sets below */
#ifdef MX_NATIVE_POLISH_WORK
  if(getenv("DS_NATIVE_MENU_PROBE")){ds_native_menu_step();return;}
  if(getenv("DS_NATIVE_RECORD_PROBE")){ds_native_record_step();return;}
#endif
#ifdef MX_DS_PROFILE_HOST
  if(getenv("DS_PERF_BENCH")){
    /* Optional screenshot taps for art review only: the normal timed host
       probe remains untouched and no extra work enters console ROMs. */
    if(getenv("DS_ART_REVIEW")){
      if(vf==180)shot("aim");
      if(vf==330)shot("post_launch");
    }
    if(vf==1){intro_seen=1;wolf_seen=1;end_seen=6;}
    for(int k=0;k<start_clicks;k++)if(vf==8+k*2)g_keys|=KEY_RIGHT;
    if(vf==8+start_clicks*2+8)g_keys|=KEY_A;
    if(vf==48+start_clicks*2&&app==ST_PLAY){
      world.banner=0;mx_set_pull(&world,R(-9),R(5));mx_release(&world);
    }
    if(vf>=max_frames){ds_perf_report();exit(0);}
    return;
  }
#endif
  int mode = world.man.mode;
  if(vf == 1 && !getenv("INTRO_TEST") && !getenv("INTRO_SKIP")) intro_seen = 1;
  if(vf == 1 && !getenv("END_TEST")) end_seen = 6;                  /* the other scripted runs press A on the title and expect level 1 at once */
  if(getenv("PAUSE_TOUCH_TEST")){
    static int fails, starting_men;
#define PAUSE_TOUCH_CHECK(c,msg) do{if(!(c)){fprintf(stderr,"FAIL: %s\n",msg);fails++;}else printf("ok: %s\n",msg);}while(0)
    if(vf==2){
      app=ST_PLAY;load_level(0);world.banner=0;
      starting_men=world.men;
      PAUSE_TOUCH_CHECK(pause_touch_action(&(touchPosition){.px=46,.py=175})==0,
                        "resume button is tappable at its center");
      PAUSE_TOUCH_CHECK(pause_touch_action(&(touchPosition){.px=128,.py=175})==1,
                        "restart button is tappable at its center");
      PAUSE_TOUCH_CHECK(pause_touch_action(&(touchPosition){.px=210,.py=175})==2,
                        "menu button is tappable at its center");
      PAUSE_TOUCH_CHECK(pause_touch_action(&(touchPosition){.px=128,.py=140})<0,
                        "blank area cannot accidentally select an action");
    }
    if(vf==3) g_keys|=KEY_START;
    if(vf==4){
      PAUSE_TOUCH_CHECK(app==ST_PAUSE,"START enters the pause screen");
      g_keys|=KEY_TOUCH;g_touch.px=46;g_touch.py=175;
    }
    if(vf==5){
      PAUSE_TOUCH_CHECK(app==ST_PLAY && world.men==starting_men,
                        "tap RESUME preserves progress and returns to play");
      world.score=1234;g_keys|=KEY_START;
    }
    if(vf==6){
      PAUSE_TOUCH_CHECK(app==ST_PAUSE,"reopen pause for touch restart");
      g_keys|=KEY_TOUCH;g_touch.px=128;g_touch.py=175;
    }
    if(vf==7){
      PAUSE_TOUCH_CHECK(app==ST_PLAY && world.score==0 && world.men==starting_men,
                        "tap RESTART resets the level instead of resuming stale game state");
      g_keys|=KEY_START;
    }
    if(vf==8){
      PAUSE_TOUCH_CHECK(app==ST_PAUSE,"reopen pause for touch menu");
      g_keys|=KEY_TOUCH;g_touch.px=210;g_touch.py=175;
    }
    if(vf==9){
      PAUSE_TOUCH_CHECK(app==ST_TITLE && sel_level==0,
                        "tap MENU safely returns to the title screen");
      printf(fails?"pause touchscreen: %d FAILED\n":"pause touchscreen: all passed\n",fails);
      exit(fails!=0);
    }
  } else if(getenv("PAUSE_DRAG_TEST")){
    static int fails, initial_men, initial_music;
#define PAUSE_CHECK(c,msg) do{if(!(c)){printf("FAIL: %s\n",msg);fails++;}else printf("ok: %s\n",msg);}while(0)
    /* Exercise real title-to-play input handling, not a simulated press
       handler: START while the stylus is pulling must cancel without a
       launch; START to resume must restore the chosen soundtrack. */
    if(vf==2){
      app=ST_PLAY;load_level(0);world.banner=0;
      initial_men=world.men;initial_music=music_pref;
      PAUSE_CHECK(initial_music==1,"test begins with music enabled");
    }
    if(vf==3){g_keys|=KEY_TOUCH;g_touch.px=64;g_touch.py=125;}
    if(vf==4){g_keys|=KEY_TOUCH;g_touch.px=20;g_touch.py=145;}
    if(vf==5){
      PAUSE_CHECK(dragging && world.man.mode==MAN_AIM,
                  "stylus pulled the sling before pausing");
      g_keys|=KEY_TOUCH|KEY_START;
      g_touch.px=20;g_touch.py=145;
    }
    if(vf==6){
      PAUSE_CHECK(app==ST_PAUSE && !dragging && !pad_used,
                  "START pauses and clears the touch/D-pad input latch");
      PAUSE_CHECK(world.man.mode==MAN_AIM && world.men==initial_men &&
                  world.man.x==MX_ANCHOR_X && world.man.y==MX_ANCHOR_Y,
                  "pausing a stylus pull safely returns to anchor without firing");
    }
    if(vf==8)g_keys|=KEY_START;
    if(vf==9)PAUSE_CHECK(app==ST_PLAY && music_pref==initial_music,
                        "START resumes play without changing sound preference");
    if(vf==10){g_keys|=KEY_TOUCH;g_touch.px=64;g_touch.py=125;}
    if(vf==11){g_keys|=KEY_TOUCH;g_touch.px=20;g_touch.py=145;}
    if(vf==12)PAUSE_CHECK(dragging,"a fresh stylus grab works after resuming");
    if(vf==13){
      PAUSE_CHECK(!dragging && world.man.mode==MAN_FLY && world.men==initial_men-1,
                  "releasing a new pull after resume launches exactly once");
      printf(fails?"pause and stylus drag: %d FAILED\n":"pause and stylus drag: all passed\n",fails);
      exit(fails!=0);
    }
  } else if(getenv("OPTIONS_LOAD")){                                      /* second boot after OPTIONS_TEST: the options come back from the chip (collapse off, splat) */
    if(vf == 3){ int ok=opt.collapse==0 && opt.tool==MX_TOOL_SPLAT && opt.profile==3 && opt.eco && opt.shake==1 && opt.no_guide && opt.music_off && opt.sfx_off && opt.monitor && !music_pref; printf(ok ? "ok: options loaded from the chip at boot\n" : "FAIL: options not loaded (collapse=%d tool=%d)\n", opt.collapse, opt.tool); exit(!ok); }
  } else if(getenv("TOOLBAR_TEST")){
    static int fails;
#define TCHECK(c,msg) do{if(!(c)){printf("FAIL: %s\n",msg);fails++;}else printf("ok: %s\n",msg);}while(0)
    if(vf==2){
      stats.stars[0]=stats.stars[1]=stats.stars[2]=1;
      app=ST_PLAY;load_level(0);
      TCHECK(!world.valve_ok&&!valve_equipped,"air valve is absent by default");
      TCHECK(aim_tool_at(&(touchPosition){.px=12,.py=158})==0,"DS AIR touch target fits within lower screen");
      TCHECK(aim_tool_at(&(touchPosition){.px=110,.py=180})==4,"DS TURBO has a distinct tappable slot");
      TCHECK(aim_tool_at(&(touchPosition){.px=165,.py=180})==5,"DS QUAKE has a distinct tappable slot");
    }
    if(vf==4){g_keys|=KEY_TOUCH;g_touch.px=20;g_touch.py=158;}
    if(vf==5){
      TCHECK(world.valve_ok&&valve_equipped,"tapping AIR reveals the valve");
      TCHECK(mx_valve_seat(&world) && !ds_guide_visible(),"seating on the valve hides the DS trajectory");
      mx_set_pull(&world,RI(-9),RI(5));
      TCHECK(ds_guide_visible(),"pulling away from the valve restores the DS trajectory");
      mx_set_pull(&world,0,0);
    }
    if(vf==8){g_keys|=KEY_TOUCH;g_touch.px=110;g_touch.py=180;}
    if(vf==9)TCHECK(!world.valve_ok&&!valve_equipped&&world.pw_sel==PW_TURBO,"TURBO replaces AIR and arms one shot");
    if(vf==12){g_keys|=KEY_TOUCH;g_touch.px=165;g_touch.py=180;}
    if(vf==13)TCHECK(world.pw_sel==PW_QUAKE,"QUAKE selected from touchscreen");
    if(vf==16){g_keys|=KEY_TOUCH;g_touch.px=20;g_touch.py=158;}
    if(vf==17)TCHECK(world.valve_ok&&world.pw_sel==0,"AIR selection disarms QUAKE");
    if(vf==20){g_keys|=KEY_TOUCH;g_touch.px=20;g_touch.py=158;}
    if(vf==21)TCHECK(!world.valve_ok&&!valve_equipped,"AIR can be turned off before normal aiming");
    if(vf==23){g_keys|=KEY_TOUCH;g_touch.px=225;g_touch.py=180;}
    if(vf==24)TCHECK(world.pw_sel==PW_BREAKER && mx_tool_stock(&world,PW_BREAKER)==1 && !dragging,
                     "BREAKER can be tapped without grabbing the sling or spending stock");
    if(vf==25){printf(fails?"toolbar: %d FAILED\n":"toolbar: all passed\n",fails);exit(fails!=0);}
  } else if(getenv("OPTIONS_TEST")){                                       /* port 13: the options screen, the start tool, the speed safety net, saving */
    static int fails, st, men0, f0;
#define PCHECK(c, msg) do{ if(!(c)){ printf("FAIL: %s\n", msg); fails++; } else printf("ok: %s\n", msg); }while(0)
    if(vf == 2){ stats.stars[0]=stats.stars[1]=stats.stars[2]=1; PCHECK(opt.collapse==0 && opt.tool==MX_TOOL_NONE && !opt_open,"fresh boot defaults"); }
    if(vf == 4){g_keys|=KEY_TOUCH;g_touch.px=130;g_touch.py=180;}
    if(vf == 7){PCHECK(opt_open && opt_menu.page==MX_OPT_GAME && opt_menu.row==0 && app==ST_TITLE,"title opens gameplay settings without launching");shot("opt1");}
    if(vf == 8){g_keys|=KEY_TOUCH;g_touch.px=100;g_touch.py=45;}
    if(vf == 10){PCHECK(opt.collapse==1 && world.collapse==1,"touch collapse applies to world");shot("opt2");}
    if(vf == 11)g_keys|=KEY_DOWN;
    if(vf == 13)PCHECK(opt_menu.row==1,"down selects landlord AI");
    if(vf == 14)g_keys|=KEY_A;
    if(vf == 16)PCHECK(opt.nofight==1 && world.nofight==1,"A disables landlord attacks");
    if(vf == 17)g_keys|=KEY_A;
    if(vf == 19)PCHECK(!opt.nofight && !world.nofight,"A restores landlord attacks");
    if(vf == 20)g_keys|=KEY_DOWN;
    if(vf == 22)PCHECK(opt_menu.row==2,"down selects starting tool");
    if(vf == 23)g_keys|=KEY_A;
    if(vf == 25)PCHECK(opt.tool==MX_TOOL_VALVE,"A cycles NONE to AIR");
    if(vf == 26)g_keys|=KEY_RIGHT;
    if(vf == 28)PCHECK(opt.tool==MX_TOOL_BEANS,"right cycles to beans");
    if(vf == 29)g_keys|=KEY_LEFT;
    if(vf == 31)PCHECK(opt.tool==MX_TOOL_VALVE,"left cycles to AIR");
    if(vf == 32)g_keys|=KEY_LEFT;
    if(vf == 34)PCHECK(opt.tool==MX_TOOL_NONE,"left cycles to NONE");
    if(vf == 35)g_keys|=KEY_LEFT;
    if(vf == 37)PCHECK(opt.tool==MX_TOOL_BREAKER,"reverse wrap selects Breaker");
    if(vf == 38){g_keys|=KEY_TOUCH;g_touch.px=180;g_touch.py=100;}
    if(vf == 40)PCHECK(opt.tool==MX_TOOL_NONE,"tool touch cycles forward");
    if(vf == 41)g_keys|=KEY_RIGHT;
    if(vf == 43)PCHECK(opt.tool==MX_TOOL_VALVE,"right selects AIR again");
    if(vf == 44)g_keys|=KEY_RIGHT;
    if(vf == 46)PCHECK(opt.tool==MX_TOOL_BEANS,"right selects beans again");
    if(vf == 47)g_keys|=KEY_R;
    if(vf == 49){PCHECK(opt_menu.page==MX_OPT_PERF && opt_menu.row==0,"R opens performance tab");shot("opt3");}
    if(vf == 50)g_keys|=KEY_A;
    if(vf == 52)PCHECK(opt.profile==1,"quality profile changes on A");
    if(vf == 53)g_keys|=KEY_R;
    if(vf == 55){PCHECK(opt_menu.page==MX_OPT_AUDIO && opt_menu.row==0,"R opens audio tab");shot("opt4");}
    if(vf == 56)g_keys|=KEY_A;
    if(vf == 58)PCHECK(!music_pref && opt.music_off,"A disables music");
    if(vf == 59)g_keys|=KEY_A;
    if(vf == 61)PCHECK(music_pref && !opt.music_off,"A restores music");
    if(vf == 62){opt.tool=MX_TOOL_TOWEL;opt.profile=0;}
    if(vf == 63){g_keys|=KEY_TOUCH;g_touch.px=20;g_touch.py=175;}
    if(vf == 65)PCHECK(!opt_open && app==ST_TITLE,"BACK returns to title");
    if(vf == 66) g_keys |= KEY_A;                                                                         /* play */
    if(vf == 70){
      PCHECK(app == ST_PLAY && world.collapse == 1, "the level starts with collapsible buildings on");
      PCHECK(world.valve_ok == 0, "a power-up start tool hides the air valve (valve locked out even though the stub save has it unlocked)");
      PCHECK(world.pw_sel == PW_TOWEL, "the start tool (towel) is pre-armed when he is in the sling"); st = 1; }
    if(st == 1 && vf == 72){ mx_set_pull(&world, -RI(8), RI(4)); men0 = world.men; mx_release(&world); }
    if(st == 1 && vf == 74){ PCHECK(world.man.mode == MAN_FLY && world.man.pwr == PW_TOWEL && world.pw_left[PW_TOWEL] == 0, "the launch used the pre-armed towel"); st = 2; }
    if(st == 2 && world.man.mode == MAN_AIM && world.state == MX_PLAY && world.men < men0 && vf > 74){
      PCHECK(world.pw_sel == 0, "back in the sling with no towel left: nothing is armed again"); st = 3; f0 = vf; }
    if(st == 3 && vf == f0 + 2){                                                                          /* apply_options(): the valve is only there when it is the start tool */
      opt.tool=MX_TOOL_VALVE;apply_options();PCHECK(world.valve_ok==0,"title option never auto-spawns the valve");
      valve_equipped=1;apply_options();PCHECK(world.valve_ok==1,"AIR toolbar selection equips the unlocked valve");
      valve_equipped=0;apply_options();PCHECK(world.valve_ok==0,"deselection hides the valve");
      valve_equipped=1;apply_options();
      st = 30; f0 = vf; }                                                                                 /* first the stylus-on-the-valve check, then the slow solver */
    if(st == 30){                                                                                         /* drag the man with the stylus, back onto the valve */
      int vpx = (int)(RTOF(MX_VALVE_X) * 4), vpy = (int)(RTOF(MX_VALVE_Y) * 4) - 56, mpx = (int)(RTOF(MX_ANCHOR_X) * 4), mpy = (int)(RTOF(MX_ANCHOR_Y) * 4) - 56;
      if(vf == f0 + 1){ g_keys |= KEY_TOUCH; g_touch.px = mpx; g_touch.py = mpy; }                        /* grab him in the sling */
      if(vf == f0 + 2){ g_keys |= KEY_TOUCH; g_touch.px = (mpx + vpx) / 2; g_touch.py = (mpy + vpy) / 2; PCHECK(!world.man.seated && world.valve_ok, "stylus drag: half way back he is not on the valve yet"); }
      if(vf == f0 + 3){ g_keys |= KEY_TOUCH; g_touch.px = vpx + 6; g_touch.py = vpy - 5; }               /* the stylus arrives near the nozzle */
      if(vf == f0 + 4){ g_keys |= KEY_TOUCH; g_touch.px = vpx + 6; g_touch.py = vpy - 5; PCHECK(world.man.seated && world.man.vlv, "stylus drag: pulling the sling all the way back drops him onto the air valve"); }
      if(vf == f0 + 6){ PCHECK(world.man.seated, "stylus lifted on the valve: he stays seated and keeps filling"); st = 4; f0 = vf; g_ticks = 400000; } }   /* the solver now looks slow */
    if(st == 4 && vf == f0 + 3){ PCHECK(world.wob_budget < DS_WOB_MAX && world.collapse == 1 && world.substeps == MX_DS_MAX_SUBSTEPS, "slow solver: one slow frame at a time shrinks the wobble cap first, nothing else is touched yet"); st = 41; }
    if(st == 41 && vf == f0 + 7){ PCHECK(world.wob_budget == DS_WOB_MIN, "...wobble reaches its floor");
      PCHECK(world.collapse == 1 && opt.collapse == 1, "opted-in building collapse survives sustained overload");
      PCHECK(world.substeps == 2 && world.wob_enabled, "reduce chunk substeps before disabling wobble"); st = 5; f0 = vf; }
    if(st == 5 && vf == f0 + 2){ PCHECK(!world.wob_enabled && world.collapse == 1, "only wobble is disabled in final fallback"); st = 7; f0 = vf; g_ticks = 100000; }
    if(st == 7 && vf == f0 + 130){ PCHECK(world.wob_enabled && world.substeps == 2 && world.collapse == 1, "wobble returns under headroom, collapse stays ON"); st = 8; f0 = vf; }
    if(st == 8 && vf == f0 + 125){ PCHECK(world.substeps == MX_DS_MAX_SUBSTEPS && world.collapse == 1, "full substeps recover after headroom"); st = 9; f0 = vf; }
    if(st == 9 && vf == f0 + 125){ PCHECK(world.collapse == 1, "collapse never auto-shed even after recovery");
      load_level(world.level); PCHECK(world.collapse == 1, "level reload preserves collapse preference");
      mx_opt_open(&opt_menu); opt_change(1); PCHECK(opt.collapse == 0 && world.collapse == 0, "user OFF explicitly disables collapse");
      opt_change(1); PCHECK(opt.collapse == 1 && world.collapse == 1, "user ON restores collapse");
      opt.collapse=0; opt.tool=MX_TOOL_SPLAT; opt.profile=3; opt.eco=1; opt.shake=1; opt.no_guide=1; opt.music_off=1; opt.sfx_off=1; opt.monitor=1; save_off=0; save_sync(); st=10;
      printf(fails ? "options: %d FAILED\n" : "options: all passed\n", fails); save_report(); exit(fails != 0); }
  } else if(getenv("INTRO_TEST")){                                         /* the opening cutscene played start to finish with no input, photographed as it goes */
    static int fails, lf, last_sc = -1, played;
#define ICHECK(c, msg) do{ if(!(c)){ printf("FAIL: %s\n", msg); fails++; } else printf("ok: %s\n", msg); }while(0)
    uint8_t sh0[6][3], shw[6][3]; mx_outfit_shades(0, sh0); mx_outfit_shades(2, shw);
    u16 classic = RGB15(sh0[0][0] >> 3, sh0[0][1] >> 3, sh0[0][2] >> 3), worn = RGB15(shw[0][0] >> 3, shw[0][1] >> 3, shw[0][2] >> 3);
    if(vf == 1){ outfit_sel = 2; apply_outfit(2); }                                                      /* he wears Banana on the title, so the restore is visible */
    if(vf == 2){ int ok = 1; for(int s = 0; s < INTRO_SCENES; s++) if(intro_text_rows(s) >= 9) ok = 0;
      ICHECK(ok, "the narration of every scene fits the bottom screen (under 9 rows)");
      ICHECK(app == ST_TITLE && !intro_seen && sel_level == 0 && classic != worn, "fresh boot: on the title at level 1, cutscene not seen yet"); g_keys |= KEY_A; }
    if(vf == 5){ ICHECK(app == ST_INTRO && intro_seen && intro_scene() == 0, "A on the title at level 1 starts the cutscene instead of the level"); ICHECK(BG_PALETTE[C_MAN0 + 5] == classic, "...and the story is told in the classic outfit"); }
    if(app == ST_INTRO){
      if(intro_scene() != last_sc){ last_sc = intro_scene(); lf = 0; }
      lf++; played++;
      static const int LFS[] = { 15, 70, 130, 200, 260, 320, 380, 430 };
      for(unsigned i = 0; i < sizeof LFS / sizeof LFS[0]; i++) if(lf == LFS[i]){ char nm[32]; snprintf(nm, sizeof nm, "intro_s%d_%03d", last_sc, lf); shot(nm); }
    }
    if(vf > 10 && app == ST_PLAY){
      ICHECK(last_sc == INTRO_SCENES - 1 && played > 2400, "all eight scenes played out on their own");
      ICHECK(world.level == 0 && world.state == MX_PLAY && world.man.mode == MAN_AIM, "...and handed over to level 1, ready to aim");
      ICHECK(BG_PALETTE[C_MAN0 + 5] == worn, "...with the worn outfit's colours back");
      printf(fails ? "intro: %d FAILED\n" : "intro: all passed\n", fails); exit(fails != 0); }
  } else if(getenv("WOLF_TEST")){                                          /* chapter 3 wolfman cutscene: starts from level 40 on the title, plays out alone, hands over to level 40 */
    static int fails, lf, last_sc = -1, played;
#define WCHECK(c, msg) do{ if(!(c)){ printf("FAIL: %s\n", msg); fails++; } else printf("ok: %s\n", msg); }while(0)
    if(vf == 1){ sel_level = MX_CH3_START; load_level(sel_level); }
    if(vf == 2){ int ok = 1; for(int s = 0; s < WOLF_SCENES; s++){ intro_start_wolf(); (void)s; } intro_start_wolf(); ok = intro_count() == WOLF_SCENES; WCHECK(ok, "seven wolf scenes");
      for(int s = 0; s < WOLF_SCENES; s++) if(intro_text_rows(s) >= 9) ok = 0;
      WCHECK(ok, "the narration of every wolf scene fits the bottom screen"); app = ST_TITLE; wolf_seen = 0; g_keys |= KEY_A; }
    if(vf == 5) WCHECK(app == ST_INTRO && wolf_seen && intro_scene() == 0, "A on the title at level 41 starts the wolf cutscene");
    if(app == ST_INTRO){
      if(intro_scene() != last_sc){ last_sc = intro_scene(); lf = 0; }
      lf++; played++;
      static const int LFS[] = { 15, 100, 190, 260, 330 };
      for(unsigned i = 0; i < sizeof LFS / sizeof LFS[0]; i++) if(lf == LFS[i]){ char nm[32]; snprintf(nm, sizeof nm, "wolf_s%d_%03d", last_sc, lf); shot(nm); }
    }
    if(vf > 10 && app == ST_PLAY){
      WCHECK(last_sc == WOLF_SCENES - 1 && played > 1500, "all seven scenes played out on their own");
      WCHECK(world.level == MX_CH3_START && world.state == MX_PLAY, "...and handed over to the first chapter 3 level");
      printf(fails ? "wolf: %d FAILED\n" : "wolf: all passed\n", fails); exit(fails != 0); }
  } else if(getenv("END_TEST")){                                           /* the closing cutscenes of chapter 1 / 2 (END_TEST=1|2): fit, play out alone, hand over (chapter 2's also runs the wolfman cutscene) */
    static int fails, lf, last_sc = -1, played, wolf_after;
    int ch = atoi(getenv("END_TEST"));
#define ECHECK(c, msg) do{ if(!(c)){ printf("FAIL: %s\n", msg); fails++; } else printf("ok: %s\n", msg); }while(0)
    if(vf == 2){ int ok = 1; for(int c = 1; c <= 2; c++){ intro_start_end(c); if(intro_count() != END_SCENES) ok = 0; for(int s = 0; s < END_SCENES; s++) if(intro_text_rows(s) >= 9) ok = 0; }
      ECHECK(ok, "four scenes each, and the narration of every closing scene fits the bottom screen");
      wolf_seen = 0; intro_level = ch == 1 ? MX_CH2_START : MX_CH3_START; sel_level = intro_level; load_level(intro_level); app = ST_INTRO; intro_start_end(ch); }
    if(app == ST_INTRO){
      if(intro_mode() >= 2 && intro_scene() != last_sc){ last_sc = intro_scene(); lf = 0; }
      if(intro_mode() == 1) wolf_after = 1;
      lf++; played++;
      static const int LFS[] = { 15, 100, 190, 260, 330 };
      for(unsigned i = 0; i < sizeof LFS / sizeof LFS[0]; i++) if(intro_mode() >= 2 && lf == LFS[i]){ char nm[32]; snprintf(nm, sizeof nm, "end%d_s%d_%03d", ch, last_sc, lf); shot(nm); }
    }
    if(vf > 10 && app == ST_PLAY){
      ECHECK(last_sc == END_SCENES - 1 && played > 800, "all four closing scenes played out on their own");
      ECHECK(ch == 1 ? !wolf_after : wolf_after, ch == 1 ? "chapter 1's closer goes straight to the next level" : "chapter 2's closer hands over to the wolfman cutscene");
      ECHECK(world.level == intro_level && world.state == MX_PLAY, "...and then the first level of the next chapter is loaded");
      printf(fails ? "end: %d FAILED\n" : "end: all passed\n", fails); exit(fails != 0); }
  } else if(getenv("INTRO_SKIP")){                                         /* A, SKIP, START, and when the cutscene does NOT play */
    static int fails;
    if(vf == 2) g_keys |= KEY_A;
    if(vf == 5) ICHECK(app == ST_INTRO && intro_scene() == 0, "the cutscene starts");
    if(vf == 20) g_keys |= KEY_A;
    if(vf == 23) ICHECK(app == ST_INTRO && intro_scene() == 0, "first A only finishes the typing, still scene 1");
    if(vf == 25) g_keys |= KEY_A;
    if(vf == 28) ICHECK(app == ST_INTRO && intro_scene() == 1, "second A goes on to scene 2");
    if(vf == 30){ g_keys |= KEY_TOUCH; g_touch.px = 200; g_touch.py = 180; }                                  /* the SKIP >> button */
    if(vf == 33) ICHECK(app == ST_PLAY && world.level == 0 && world.state == MX_PLAY, "SKIP goes straight to level 1");
    if(vf == 35){ app = ST_TITLE; sel_level = 0; load_level(0); }
    if(vf == 38) g_keys |= KEY_A;
    if(vf == 41) ICHECK(app == ST_PLAY && world.level == 0, "starting level 1 again in the same session skips the story");
    if(vf == 43){ app = ST_TITLE; sel_level = 0; load_level(0); intro_seen = 0; }
    if(vf == 46) g_keys |= KEY_A;
    if(vf == 49) ICHECK(app == ST_INTRO, "(forced replay) the cutscene starts again");
    if(vf == 50) g_keys |= KEY_START;
    if(vf == 53) ICHECK(app == ST_PLAY && world.level == 0, "START skips straight to level 1");
    if(vf == 55){ app = ST_TITLE; sel_level = 1; load_level(1); intro_seen = 0; }
    if(vf == 58) g_keys |= KEY_A;
    if(vf == 61){ ICHECK(app == ST_PLAY && world.level == 1 && !intro_seen, "starting any other level never plays the cutscene");
      printf(fails ? "intro skip: %d FAILED\n" : "intro skip: all passed\n", fails); exit(fails != 0); }
  } else if((app == ST_TITLE) && getenv("CHEAT_TEST")){                    /* L+R+SELECT: unlock-all toggles, whatever order the keys go down in, without tripping the profiler or the outfit cycle */
    static int fails;
#define KCHECK(c, msg) do{ if(!(c)){ printf("FAIL: %s\n", msg); fails++; } else printf("ok: %s\n", msg); }while(0)
    if(vf == 2) stats.kills = 25;                                                   /* owns outfits 0 and 2, so the R cycle is visible */
    if(vf == 3) g_keys |= KEY_L | KEY_R | KEY_SELECT;
    if(vf == 6){ KCHECK(stats.unlock_all == 1 && cheat_t > 0, "L+R+SELECT together: unlock_all on, message up"); KCHECK(!debug_on && outfit_sel == 0, "...profiler and outfit untouched"); shot("cheat"); }
    if(vf == 7) g_keys |= KEY_L | KEY_R | KEY_SELECT;
    if(vf == 10){ KCHECK(stats.unlock_all == 0, "the combo again: unlock_all off"); }
    if(vf == 11) g_keys |= KEY_L;                                                   /* staggered: L, then R, then SELECT */
    if(vf == 12) g_keys |= KEY_L | KEY_R;
    if(vf == 13) g_keys |= KEY_L | KEY_R | KEY_SELECT;
    if(vf == 17){ KCHECK(stats.unlock_all == 1, "staggered L, R, SELECT: unlock_all on"); KCHECK(!debug_on && outfit_sel == 0, "...and no profiler toggle or outfit change from the earlier presses"); }
    if(vf == 18) g_keys |= KEY_L;
    if(vf == 21){ KCHECK(debug_on == 1 && stats.unlock_all == 1, "a plain L tap still toggles the profiler"); debug_on = 0; }
    if(vf == 22) g_keys |= KEY_R;
    if(vf == 25){ KCHECK(outfit_sel == 2, "a plain R tap still cycles to the next owned outfit");
      printf(fails ? "cheat combo: %d FAILED\n" : "cheat combo: all passed\n", fails); exit(fails != 0); }
  } else if((app == ST_TITLE) && getenv("OUTFIT_SHOTS")){                  /* the outfits screen: open it, walk the cursor, wear, tap a locked one, go back */
    static int fails;
#define OCHECK(c, msg) do{ if(!(c)){ printf("FAIL: %s\n", msg); fails++; } else printf("ok: %s\n", msg); }while(0)
    if(vf == 2){ stats.kills = 25; stats.stars[0] = 3; stats.pops = 1; outfit_sel = 2; apply_outfit(2);   /* Navy, Banana and Mint owned, Banana worn */
      OCHECK(mx_outfit_unlocked(&stats, 1) && mx_outfit_unlocked(&stats, 2) && mx_outfit_unlocked(&stats, 3) && !mx_outfit_unlocked(&stats, 4), "test stats own outfits 0-3 only"); }
    if(vf == 4){ g_keys |= KEY_TOUCH; g_touch.px = 10; g_touch.py = 180; }                              /* the OUTFITS button on the title */
    if(vf == 7){ shot("out1"); OCHECK(out_open && out_cur == 2, "OUTFITS button opens the screen on the worn outfit"); }
    if(vf == 8) g_keys |= KEY_DOWN;
    if(vf == 10){ shot("out2"); OCHECK(out_cur == 6 && !mx_outfit_unlocked(&stats, out_cur), "d-pad down moves a row, onto a locked outfit"); }
    if(vf == 11) g_keys |= KEY_A;
    if(vf == 13){ OCHECK(outfit_sel == 2, "A on a locked outfit does not wear it"); }
    if(vf == 14) g_keys |= KEY_LEFT | 0;
    if(vf == 16){ OCHECK(out_cur == 5, "d-pad left moves along the list"); }
    if(vf == 17){ g_keys |= KEY_TOUCH; g_touch.px = 69 + 10; g_touch.py = 18 + 20; }                    /* tap Navy Stripes */
    if(vf == 19){ shot("out3"); OCHECK(out_cur == 1 && outfit_sel == 1, "tapping an owned swatch wears it"); OCHECK(BG_PALETTE[C_MAN0 + 5] == RGB15(47 >> 3, 79 >> 3, 168 >> 3), "...and the man's boxers palette entry changed to navy"); }
    if(vf == 20){ g_keys |= KEY_TOUCH; g_touch.px = 8 + 10; g_touch.py = 65 + 20; }                     /* tap Camo Dad (locked) */
    if(vf == 22){ shot("out4"); OCHECK(out_cur == 4 && outfit_sel == 1, "tapping a locked swatch highlights it but does not wear it"); }
    if(vf == 23) g_keys |= KEY_UP;                                                                       /* up from row 1 col 0 -> row 0 col 0 */
    if(vf == 25){ OCHECK(out_cur == 0, "d-pad up moves a row"); }
    if(vf == 26) g_keys |= KEY_UP;
    if(vf == 28){ OCHECK(out_cur == 12, "d-pad up from the top row wraps to the bottom row"); }
    if(vf == 29){ g_keys |= KEY_TOUCH; g_touch.px = 20; g_touch.py = 175; }                              /* BACK */
    if(vf == 31){ OCHECK(!out_open && app == ST_TITLE, "BACK returns to the title without starting a level");
      OCHECK(gfx_pal[C_SW0 + 2] == RGB15(47 >> 3, 79 >> 3, 168 >> 3) && gfx_pal[C_SW0 + 3] == RGB15(242 >> 3, 242 >> 3, 242 >> 3), "swatch palette holds the outfit colours (Navy boxers + towel)"); }
    if(vf == 32) g_keys |= KEY_TOUCH, g_touch.px = 10, g_touch.py = 180;
    if(vf == 34) g_keys |= KEY_B;
    if(vf == 36){ OCHECK(!out_open, "B closes the screen"); shot("out5");
      printf(fails ? "outfits screen: %d FAILED\n" : "outfits screen: all passed\n", fails); exit(fails != 0); }
  } else if(getenv("WALK_TEST") && app == ST_PLAY){                      /* chapter 2: walk levels (22 = Walk-Up Wreckage), fight-back landlords (25 Collection Day, 26 Batter Up) */
    static int fails, st, f0, x0, y0, music_before, debug_before;
#define WCHECK(c, msg) do{ if(!(c)){ printf("FAIL: %s\n", msg); fails++; } else printf("ok: %s\n", msg); }while(0)
    int wt = atoi(getenv("WALK_TEST"));
    if(wt == 1){                                                       /* Walk-Up Wreckage */
      if(st == 0 && world.banner <= 0 && world.man.mode == MAN_AIM){ world.men--; world.man.mode = MAN_FLY; world.man.x = RI(64); world.man.y = R(54); world.man.vx = RI(3); world.man.vy = RI(10); world.man.gt = 0; st = 1; f0 = vf; }
      if(st == 1 && world.man.mode == MAN_WALK){
        WCHECK(1, "he lands on his feet on the walk level");
        WCHECK(gfx_text_w(DS_WALK_HELP,1) <= 252,
               "walking controls help fits the native 256-pixel DS display");
        st = 2; f0 = vf;
      }
      if(st == 2 && vf == f0 + 40){ shot("walk0"); x0 = world.man.x; g_keys |= KEY_RIGHT; }
      if(st == 2 && vf > f0 + 40 && vf < f0 + 100) g_keys |= KEY_RIGHT;
      if(st == 2 && vf == f0 + 100){ WCHECK(world.man.x - x0 > RI(8), "D-pad right walks him along"); shot("walk1"); st = 3; f0 = vf; y0 = world.man.y; }
      if(st == 3 && vf == f0 + 1) g_keys |= KEY_A;
      if(st == 3 && vf == f0 + 8){ WCHECK(world.man.y < y0 - RI(1), "A jumps"); shot("walkjump"); st = 4; f0 = vf; }
      if(st == 4 && vf == f0 + 40){ g_keys |= KEY_B; world.man.pCd = 0; }
      if(st == 4 && vf == f0 + 43){ WCHECK(world.man.pT > 0, "B punches"); shot("punch"); st = 7; f0 = vf; }
      if(st == 7 && vf == f0 + 20){
        /* A second punch on Y must NOT silence the backing music. */
        music_before=music_pref;
        world.man.pCd=0;
        g_keys |= KEY_Y;
      }
      if(st == 7 && vf == f0 + 23){
        WCHECK(world.man.pT > 0, "Y punches while on foot");
        WCHECK(music_pref == music_before, "Y punch does not toggle music preference");
        st = 5; f0 = vf;
      }
      if(st == 5 && vf == f0 + 30){ g_keys |= KEY_TOUCH; g_touch.px = 70; g_touch.py = 176; }                      /* the JUMP button */
      if(st == 5 && vf == f0 + 31){ g_keys |= KEY_TOUCH; g_touch.px = 70; g_touch.py = 176; y0 = world.man.y; }
      if(st == 5 && vf == f0 + 38){ WCHECK(world.man.y < y0 - R(0.5) || !world.man.gr, "the touch JUMP button jumps"); shot("walkbtn"); st = 6; f0 = vf; }
      if(st == 6 && vf == f0 + 40){ debug_before=debug_on; g_keys |= KEY_L; }
      if(st == 6 && vf == f0 + 44){
        WCHECK(world.man.mode != MAN_WALK, "L gives up the walk");
        WCHECK(debug_on == debug_before, "L exit does not toggle the debug overlay");
        printf(fails ? "walk: %d FAILED\n" : "walk: all passed\n", fails); exit(fails != 0);
      }
    } else {                                                           /* fight-back levels: just watch for 12 s and photograph the first of each kind of thing */
      static int sh_case, sh_throw, sh_swing;
      for(int i = 0; i < world.nev; i++){ int ty = world.ev[i].type; if(ty == EV_THROW) sh_throw++; if(ty == EV_SWING) sh_swing++; }
      for(int i = 0; i < MX_MAX_CASES; i++) if(world.cases[i].active && !sh_case){ sh_case = 1; shot("case"); }
      /* The level intro banner lasts well past frame 120. Photograph the
         actual moving enemies after it clears so art review is useful. */
      if(vf == 260) shot("lords");
      if(vf == 780){ printf("fight: throws=%d swings=%d case_shot=%d hurt_dazed=%d\n", sh_throw, sh_swing, sh_case, world.man.stun > 0); WCHECK(wt == 3 || sh_throw > 0 || sh_swing > 0, "something fought back within 13 s");
        printf(fails ? "fight: %d FAILED\n" : "fight: all passed\n", fails); exit(fails != 0); }
    }
  } else if(app == ST_TITLE && getenv("TITLE_SHOTS")){                    /* just sit on the title and photograph the pan: logo end, mid glide, the man */
    if(title_t == 30) shot("tpan0");
    if(title_t == 170) shot("tpan1");
    if(title_t == 330){ shot("tpan2"); printf("title pan shots taken\n"); exit(0); }
  } else if(app == ST_TITLE){
    if(vf == 6) shot("title");
    for(int k = 0; k < start_clicks; k++) if(vf == 8 + k * 2) g_keys |= KEY_RIGHT;
    if(vf == 8 + start_clicks * 2 + 4) shot("title2");
    if(vf == 8 + start_clicks * 2 + 8) g_keys |= KEY_A;
  } else if(app == ST_PLAY){
    stat_frames_play++;
    if(world.nev > stat_max_nev) stat_max_nev = world.nev;
    int np = 0; for(int i = 0; i < NPART; i++) np += parts[i].life > 0; if(np > stat_max_parts) stat_max_parts = np;
    if(world.state != MX_PLAY){
      static int endshot;
      if(end_t == 100 && !endshot){ endshot = 1; shot(world.state == MX_WIN ? "win" : "lose"); }
      if(end_t > 140){ printf("level %d ended: %s after %d frames, score=%d\n", world.level + 1, world.state == MX_WIN ? "WIN" : "LOSE", vf, world.score); shot("end2"); summary(); exit(0); }
    } else if(mode == MAN_AIM){
      if(getenv("IDLE_SHOTS")){                                   /* just stand there: photograph every frame of every gag, once */
        static unsigned char seen[256]; static int lg = -2, ls = -2, cnt, forced;
        if(!forced && getenv("FORCE_GAG") && world.banner <= 0 && mi.gag < 0 && mi.total > 0){ forced = 1; mi.gag = atoi(getenv("FORCE_GAG")); mi.step = 0; mi.t = 0; }
        if(mi.gag >= 0 && (mi.gag != lg || mi.step != ls)){
          int fr = mi_frame(&mi, vf);
          if(!seen[fr]){ seen[fr] = 1; char nm[48]; snprintf(nm, sizeof nm, "idle%02d_f%02d", cnt++, fr); shot(nm); printf("  idle shot gag=%d step=%d frame=%d\n", mi.gag, mi.step, fr); }
        }
        lg = mi.gag; ls = mi.step;
        if(mi.fx) printf("  fx %d at vf=%d (live particles so far max %d)\n", mi.fx, vf, stat_max_parts);
      } else
      if(aim_phase < 0 && world.time > RI(1) && launches < 12){ aim_phase = 0; aim_t = 0; }
      if(aim_phase >= 0){
        View av = { buf_bot, 4, 0, 56 };
        double dx = SHOTS[launches % 6].dx, dy = SHOTS[launches % 6].dy;
        int tx = (int)((16 + dx) * 4 - av.cx), ty = (int)((45.25 + dy) * 4 - av.cy);
        int mx0 = vx(&av, MX_ANCHOR_X), my0 = vy(&av, MX_ANCHOR_Y);
        aim_t++;
        if(aim_t < 3){ g_keys |= KEY_TOUCH; g_touch.px = mx0; g_touch.py = my0; }
        else if(aim_t < 20){ g_keys |= KEY_TOUCH; g_touch.px = mx0 + (tx - mx0) * (aim_t - 3) / 17; g_touch.py = my0 + (ty - my0) * (aim_t - 3) / 17; }
        else if(aim_t < 24){ g_keys |= KEY_TOUCH; g_touch.px = tx; g_touch.py = ty; if(aim_t == 22 && launches == 0) shot("aim"); }
        else { aim_phase = -1; launches++; shots_taken = 0; /* lift = no KEY_TOUCH */ }
      }
    } else if(mode == MAN_FLY){
      shots_taken++;
      if(launches == 1){ if(shots_taken == 20) shot("fly1"); if(shots_taken == 45) shot("fly2"); }
      if(launches == 2 && shots_taken == 18) g_keys |= KEY_TOUCH, g_touch.px = 128, g_touch.py = 80;   /* belly flop tap */
      if(launches == 2 && shots_taken == 40) shot("dive");
    } else if(mode == MAN_STUCK){
      static int ss; if(++ss == 25) shot("stuck");
    }
    static int dd[8]; (void)dd;
    /* grab interesting moments */
    static int boom_shot, tgt_shot;
    { static int land_wait, land_done, ring_peak;                       /* a hard landing: dust puffs now, the ring a few frames later */
      for(int i = 0; i < world.nev; i++) if(world.ev[i].type == EV_LAND && world.ev[i].m && !land_done && !land_wait) land_wait = 7;
      if(land_wait && --land_wait == 0){ land_done = 1; shot("land"); }
      int rings = 0; for(int i = 0; i < NPART; i++) rings += parts[i].life > 0 && parts[i].type == PT_RING;
      if(rings > ring_peak){ ring_peak = rings; printf("  rings alive: %d (land shot %s)\n", rings, land_done ? "taken" : "pending"); } }
    for(int i = 0; i < world.nev; i++){
      if(world.ev[i].type == EV_BOOM && !boom_shot){ boom_shot = 1; shot("boom"); }
      if(world.ev[i].type == EV_TARGET && !tgt_shot){ tgt_shot = 1; shot("target"); }
    }
    if(world.banner > R(1.9) && world.banner < R(2.0)) shot("banner");
    { static int wob_shot, crack_shot, bounce_shot;
      if(world.wob_on && !wob_shot && launches >= 1){
        real mo = 0; for(int i = 0; i < MX_ROWS * MX_COLS; i++) if(world.grid[i] && rabs(world.ox[i]) > mo) mo = rabs(world.ox[i]);
        if(mo > R(0.6)){ wob_shot = 1; shot("wobble"); printf("  wobble shot: max sway %.2f cells\n", (double)mo / 4096.0); }
      }
      for(int i = 0; i < world.nev; i++){
        if(world.ev[i].type == EV_CRACK && !crack_shot){ crack_shot = 1; shot("crack"); }
        if(world.ev[i].type == EV_BOUNCE && !bounce_shot){ bounce_shot = 1; shot("bounce"); }
      }
    }
  }
  if(vf > max_frames){ printf("max frames reached\n"); shot("final"); summary(); exit(0); }
}

/* Verify dynamic Landlord HQ districts ALSO invalidate the facade cache.
   This is more stringent than the normal per-level sampled framebuffer test:
   levels remain 39 while all rooms are replaced twice. */
static int facade_district_probe(void){
  gfx_init(); mx_meta_init(&stats); mx_options_default(&opt);
  load_level(39);
  for(int d=0;d<3;d++){
    if(world.district!=d){fprintf(stderr,"District advance failed %d != %d\n",world.district,d);return 1;}
    memset(buf_top,0,sizeof buf_top);
    View v={buf_top,4,200,18};
    draw_rooms(&v);draw_facades(&v);
    unsigned h=2166136261u;
    for(size_t i=0;i<sizeof buf_top;i++)h=(h^buf_top[i])*16777619u;
    printf("DS_FACADE_DISTRICT district=%d hash=%08x rooms=%d\n",d,h,world.nrooms);
    if(d<2){
      for(int k=0;k<world.ntargets;k++)world.targets[k].alive=0;
      world.winT=RI(2);
      mx_update(&world,DT);
      on_events(); /* EV_DISTRICT must rebuild the facade descriptors */
    }
  }
  return 0;
}
/* Deterministic damage-edge camera sweep: run against original and clipped
   DS rip renderer, comparing every visible pixel and non-empty torn edges. */
/* A/B wallpaper traversal across normal and smashed rooms, camera edges,
   and HQ district changes. No allocations or new runtime data structures. */
static int room_scan_probe(void){
  static const int levels[]={0,9,21,29,39,40,50,59};
  static const int cams[][2]={{-5,-3},{0,0},{96,24},{244,67},{400,20},{-1,55}};
  unsigned total_lit=0;
  gfx_init();mx_meta_init(&stats);mx_options_default(&opt);
  for(unsigned l=0;l<sizeof levels/sizeof levels[0];l++){
    load_level(levels[l]);
    for(int stage=0;stage<2;stage++){
      if(stage){
        /* Cause holes in existing paper, mirroring damage removal; the
           exported room bounds remain unchanged during actual gameplay. */
        for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
          int i=y*MX_COLS+x;
          if(world.paper[i]&&((3*x+7*y)%13==0))world.paper[i]=0;
        }
      }
      for(unsigned k=0;k<sizeof cams/sizeof cams[0];k++){
        View v={buf_top,4,cams[k][0],cams[k][1]};
        memset(buf_top,0,sizeof buf_top);
        draw_rooms(&v);
        unsigned hash=2166136261u,lit=0;
        for(size_t i=0;i<sizeof buf_top;i++){
          hash=(hash^buf_top[i])*16777619u;
          lit+=(buf_top[i]!=0);
        }
        total_lit+=lit;
        printf("DS_ROOM_HASH level=%d damaged=%d camera=%u checksum=%08x pixels=%u\n",levels[l]+1,stage,k,hash,lit);
      }
    }
  }
  if(!total_lit){fputs("FAIL: room probe drew no wallpaper\n",stderr);return 1;}
  printf("DS_ROOM_PASS pixels=%u\n",total_lit);
  return 0;
}
static int rip_clip_probe(void){
  static const int levels[]={0,9,39,59};
  static const int cameras[][2]={{-3,-5},{0,0},{80,24},{160,40},{252,48},{400,52}};
  unsigned any=0;
  gfx_init();mx_meta_init(&stats);mx_options_default(&opt);
  for(unsigned l=0;l<sizeof levels/sizeof levels[0];l++)for(int pattern=0;pattern<3;pattern++){
    load_level(levels[l]);
    for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
      int i=y*MX_COLS+x;
      if(world.paper[i]&&((pattern==0&&(x+5*y)%11==0)||
         (pattern==1&&(x/5+y/3)%7==0)||(pattern==2&&x%23==0)))
        world.paper[i]=0;
    }
    world.paper_torn=1;
    for(unsigned k=0;k<sizeof cameras/sizeof cameras[0];k++){
      View v={buf_top,4,cameras[k][0],cameras[k][1]};
      memset(buf_top,0,sizeof buf_top);
      draw_room_rips(&v);
      unsigned hash=2166136261u,lit=0;
      for(size_t p=0;p<sizeof buf_top;p++){
        hash=(hash^buf_top[p])*16777619u;
        lit+=(buf_top[p]!=0);
      }
      any+=lit;
      printf("DS_RIP_HASH level=%d damage=%d camera=%u hash=%08x pixels=%u\n",levels[l]+1,pattern,k,hash,lit);
    }
  }
  if(!any){fputs("FAIL: rip probe drew no damage edges\n",stderr);return 1;}
  printf("DS_RIP_PASS visible_pixels=%u\n",any);
  return 0;
}
/* Offscreen landlord fast-path parity: exercise every NPC kind, walking,
   winding, attacking, dazed, armored, damaged, and escaped poses, at all
   DS scales and around every screen edge. Exact RGB-index framebuffer
   hash against MX_DS_CULL_TARGETS=0, no artificial graphic compromises. */
static int target_visibility_probe(void){
  static const int anchors_x[]={
    -360,-200,-100,-70,-45,-20,-1,0,1,40,128,240,255,256,275,310,360,500
  };
  static const int anchors_y[]={
    -260,-170,-95,-70,-48,-20,-1,0,1,96,190,191,192,218,255,320
  };
  unsigned hash=2166136261u, samples=0, painted=0;
  gfx_init(); mx_meta_init(&stats); mx_options_default(&opt);
  load_level(39);
  if(world.ntargets<=0){fputs("DS_TARGET_CULL_FAIL no HQ landlord\n",stderr);return 1;}
  world.ntargets=1;
  MxTarget *t=&world.targets[0];
  t->alive=1; t->x=RI(40); t->y=RI(25); t->vy=0;
  for(int ppc=2;ppc<=4;ppc++)for(int kind=0;kind<=7;kind++)
  for(int variant=0;variant<6;variant++)for(int facing=0;facing<2;facing++){
    t->kind=(uint8_t)kind;
    t->face=facing?-1:1;
    t->mv=(uint8_t)(variant%3);
    t->wk=RI(15+variant*7);
    t->hpmax=(uint8_t)(variant==5?12:(variant&1)?3:1);
    t->hp=t->hpmax;
    t->armor=(uint8_t)(variant&1);
    t->stun=variant==1?RI(1):0;
    t->wind=variant==2?RI(1):0;
    t->swing=variant==3?RI(1):0;
    t->pan=variant==4?RI(1):0;
    t->collapse_rolled=(uint8_t)(variant==5?2:0);
    for(unsigned axis=0;axis<2;axis++){
      unsigned count=axis?
        sizeof anchors_y/sizeof anchors_y[0]:
        sizeof anchors_x/sizeof anchors_x[0];
      for(unsigned pos=0;pos<count;pos++){
        int ax=axis?128:anchors_x[pos];
        int ay=axis?anchors_y[pos]:96;
        View view={buf_top,ppc,40*ppc-ax,25*ppc-ay};
        frame=(int)(samples*17u);
        memset(buf_top,0,sizeof buf_top);
        draw_targets(&view);
        unsigned ink=0;
        for(unsigned i=0;i<sizeof buf_top;i++){
          hash=(hash^(unsigned)buf_top[i])*16777619u;
          ink+=(buf_top[i]!=0);
        }
#if !MX_DS_CULL_TARGETS
        /* Reference painter must NOT produce ink in a region rejected
           by the culler. Diagnose the exact pose/edge if it does. */
        if(ink){
          real ox,oy; mx_target_offset(&world,t,&ox,&oy);
          int sx=vx(&view,t->x+ox),sy=vy(&view,t->y+oy);
          int pad=ppc*10;
          if(t->hpmax>1){
            int bar=(t->hpmax*(ppc*7/8>1?ppc*7/8:1))/2+3;
            if(bar>pad)pad=bar;
          }
          int pad_bottom=(t->collapse_rolled==2 && ppc>=3)?ppc*13:
            (world.state==MX_PLAY && mx_targets_alive(&world)==1 &&
             t->collapse_rolled!=2 && ppc>=2)?ppc*11:ppc*8;
          if(sx < -pad || sx >= 256+pad ||
             sy < -ppc*12 || sy >= 192+pad_bottom){
            fprintf(stderr,"DS_TARGET_BOUNDS_LEAK ppc=%d kind=%d variant=%d facing=%d axis=%u pos=%u anchor=(%d,%d) sprite=(%d,%d) pad=%d pixels=%u\n",
                    ppc,kind,variant,facing,axis,pos,ax,ay,sx,sy,pad,ink);
            return 1;
          }
        }
#endif
        painted+=(ink!=0);
        samples++;
      }
    }
  }
  if(!painted){fputs("DS_TARGET_CULL_FAIL no rendered landlord pixels\n",stderr);return 1;}
  printf("DS_TARGET_CULL_HASH samples=%u visible=%u checksum=%08x\n",
         samples,painted,hash);
  return 0;
}

/* Edge-quality regression: all 14 effects across three zoom levels,
   six ages, four screen edges and deliberately offscreen anchors. The
   reference build has NO view culling, while the fast build skips only
   effects proven not to touch a pixel. Hash EVERY pixel in each frame. */
static int particle_edge_probe(void){
  static const int xpos[]={-48,-32,-24,-17,-12,-9,-8,-4,-1,0,1,255,256,259,264,272,288};
  static const int ypos[]={-48,-32,-24,-17,-12,-9,-8,-4,-1,0,1,191,192,196,200,208,232};
  static const int ages[]={0,1,20,50,75,95};
  unsigned hash=2166136261u, ncase=0, visible=0, exterior_visible=0;
  unsigned ring_edge_visible=0;
  gfx_init();
  /* mx_load also initializes the fixed-point sine/cosine LUT: testing
     rings without it silently collapses their points to the center. */
  mx_load(&world,0);
  memset(parts,0,sizeof parts);
  part_high_water=1;
  Part *q=&parts[0];
  q->x=100*64; q->y=50*64; q->max=100; q->r=10*64;
  q->col=C_GOLD; q->vx=1;
  for(int zoom=2;zoom<=4;zoom++)for(int type=0;type<14;type++)
  for(unsigned a=0;a<sizeof ages/sizeof ages[0];a++){
    q->type=(u8)type;
    q->life=(short)(q->max-ages[a]);
    for(int axis=0;axis<2;axis++){
      const int *coords=axis?ypos:xpos;
      unsigned limit=axis?sizeof ypos/sizeof ypos[0]:sizeof xpos/sizeof xpos[0];
      for(unsigned k=0;k<limit;k++){
        int sx=axis?128:coords[k], sy=axis?coords[k]:96;
        View v={buf_top,zoom,100*zoom-sx,50*zoom-sy};
        frame=(int)(ncase*7u);
        memset(buf_top,0,sizeof buf_top);
        draw_parts(&v);
        unsigned ink=0;
        for(unsigned j=0;j<sizeof buf_top;j++){
          hash=(hash^buf_top[j])*16777619u;
          ink+=(buf_top[j]!=0);
        }
        if(ink){
          visible++;
          if(sx < -8 || sx > 264 || sy < -8 || sy > 200){
            exterior_visible++;
            if(type==PT_RING) ring_edge_visible++;
          }
        }
        ncase++;
      }
    }
  }
  if(!exterior_visible || !ring_edge_visible){
    fprintf(stderr,"DS_PARTICLE_EDGE_FAIL clipped effects=%u rings=%u\n",
            exterior_visible,ring_edge_visible);
    return 1;
  }
  printf("DS_PARTICLE_EDGE_HASH cases=%u visible=%u edge_visible=%u ring_edge=%u checksum=%08x\n",
         ncase,visible,exterior_visible,ring_edge_visible,hash);
  return 0;
}

/* Compare the optimized high-water particle scan against the full-pool
   reference build (MX_DS_PARTICLE_BOUNDS=0). Both binaries run the same
   deterministic burst, expiration, ring and view-scale sequence. The printed
   hash covers ALL pixels of both 256x192 buffers on every probe frame. */
static int particle_pool_probe(void){
  unsigned hash=2166136261u, peak=0, total_live=0;
  gfx_init();
  mx_load(&world,0); /* initialize real sine/cosine for 420-frame ring parity */
  memset(parts,0,sizeof parts);
  memset(pops,0,sizeof pops);
  part_high_water=0;
#if MX_DS_PARTICLE_HINT
  part_free_hint=0;
#endif
  for(int f=0;f<420;f++){
    frame=f;
    /* Exercise the real pool reset used by level and HQ transitions. */
    if(f==220){
      memset(parts,0,sizeof parts);
      part_high_water=0;
#if MX_DS_PARTICLE_HINT
      part_free_hint=0;
#endif
    }
    int burst=f<90?5:(f<140?0:(f%5==0?3:1));
    for(int k=0;k<burst;k++){
      int type=(f*7+k*11)%14;
      int x=4+(f*19+k*17)%90, y=3+(f*13+k*7)%38;
      int vx=((f+k*5)%17)-8,vy=-((f+k)%9);
      int life=4+(f*3+k*7)%75;
      spawn(type,RI(x),RI(y),vx,vy,C_GOLD,life);
    }
    if(f%19==0)spawn_ring(RI(10+(f%40)),RI(15+(f%20)),4+f%5,C_GOLD);
    update_parts();
    int expected=0,live=0;
    for(int i=0;i<NPART;i++)if(parts[i].life>0){expected=i+1;live++;}
    if(expected!=part_high_water){
      fprintf(stderr,"FAIL: particle high-water frame %d: got %d, highest live slot %d\n",f,part_high_water,expected);
      return 1;
    }
    if((unsigned)expected>peak)peak=(unsigned)expected;
    total_live+=(unsigned)live;
    memset(buf_top,0,sizeof buf_top);
    memset(buf_bot,0,sizeof buf_bot);
    View top={buf_top,4,(f%7)*5,(f%3)*4};
    View bot={buf_bot,2,(f%11)*3,(f%5)*2};
    draw_parts(&top);
    draw_parts(&bot);
    for(unsigned i=0;i<sizeof buf_top;i++){
      hash=(hash^buf_top[i])*16777619u;
      hash=(hash^buf_bot[i])*16777619u;
    }
    hash=(hash^(unsigned)part_high_water)*16777619u;
    hash=(hash^(unsigned)live)*16777619u;
  }
  if(!peak||!total_live){fputs("FAIL: particle test never populated the pool\n",stderr);return 1;}
  printf("DS_PARTICLE_BOUND parity=%08x peak=%u live_frames=%u frames=420\n",hash,peak,total_live);
  return 0;
}
/* Every 20.12 distance in the common 0..480-cell gait range must
   select the EXACT same animation phase as the original float expression.
   Test all 1,966,080 values rather than sample a few frames. */
static int walk_phase_probe(void){
  unsigned long count=0;
  for(int wk=0;wk<RI(480);wk++){
    int old_phase=(int)(RTOF(wk)*14.0f);
    int new_phase=ds_target_walk_phase((real)wk);
#if MX_DS_INTEGER_WALK_PHASE
    if(new_phase!=old_phase){
      fprintf(stderr,"DS_WALK_PHASE_FAIL wk=%d old=%d new=%d\n",
              wk,old_phase,new_phase);
      return 1;
    }
#endif
    count++;
  }
  /* Uncommon accumulated distances and negative corrupted values use the
     original path, including its exact float-rounding behavior. */
  static const real edge[]={-RI(13),-1,RI(480),RI(640),RI(1000)};
  for(unsigned i=0;i<sizeof edge/sizeof edge[0];i++){
    real wk=edge[i];
    if(ds_target_walk_phase(wk)!=(int)(RTOF(wk)*14.0f)){
      fprintf(stderr,"DS_WALK_PHASE_FAIL fallback wk=%d\n",(int)wk);
      return 1;
    }
  }
  printf("DS_WALK_PHASE_PASS inputs=%lu exact_float_parity=1\n",count);
  return 0;
}
/* Render the real DS rubble painter against three synthetic fragmented
   building slabs, for both DS cameras and all screen edges. The reference
   build (MX_DS_CHUNK_VIEW_CULL=0) must hash to EXACTLY the same pixels. */
static int chunk_visibility_probe(void){
  static const int ax[]={-220,-130,-90,-60,-25,-4,-1,0,1,48,128,242,255,256,270,310,390};
  static const int ay[]={-180,-110,-70,-40,-14,-2,0,1,80,180,191,192,200,240,300};
  unsigned hash=2166136261u,scenes=0,visible=0,offscreen=0;
  gfx_init();
  for(int m=1;m<MX_NMAT;m++){
    MAXHP[m]=mx_material_hp(m);
#if MX_DS_DAMAGE_THRESH
    HP_33[m]=MAXHP[m]/3; HP_67[m]=MAXHP[m]*2/3;
#endif
  }
  memset(world.chunks,0,sizeof world.chunks);
  for(int c=0;c<3;c++){
    MxChunk *ch=&world.chunks[c];
    ch->active=1;ch->count=240;ch->x=RI(40+c*7);ch->y=RI(25+c*5);
    ch->rad=RI(50); /* all fixture cells lie strictly within this radius */
    for(int k=0;k<ch->count;k++){
      MxCell *a=&ch->cells[k];
      a->wx=ch->x+RI(((k*37+c*11)%61)-30);
      a->wy=ch->y+RI(((k*19+c*7)%53)-26);
      a->m=(uint8_t)(1+(k+c)%(MX_NMAT-1));
      a->h=RI(MAXHP[a->m]*(k%4+1)/4); /* pristine, chipped and cracked */
      a->dead=(uint8_t)(k%19==0);
      if(a->m==MX_TNT)a->fuse=(uint8_t)(k&1?8:24);
    }
  }
  /* Explicitly place an armed tile just below the bottom edge: its
     white spark is visible even though no tile pixel is on-screen. */
  MxCell *spark=&world.chunks[0].cells[0];
  spark->dead=0;spark->m=MX_TNT;spark->fuse=8;spark->h=RI(MAXHP[MX_TNT]);
  spark->wx=world.chunks[0].x;spark->wy=world.chunks[0].y;
  View edge={buf_top,4,40*4-100,25*4-196};
  int saved_count=world.chunks[0].count;
  world.chunks[0].count=1;world.chunks[1].active=world.chunks[2].active=0;
  memset(buf_top,0,sizeof buf_top);draw_chunks(&edge);
  if(buf_top[191*256+100]!=C_WHITE){fputs("FAIL: fuse spark below DS viewport vanished\n",stderr);return 1;}
  world.chunks[0].count=saved_count;world.chunks[1].active=world.chunks[2].active=1;
  /* Vary the world-camera separation and zoom without moving a single cell:
     this catches partial chunks, isolated edge pixels, and entirely
     invisible chunks (where the optimized path saves the most work). */
  for(int ppc=2;ppc<=4;ppc++){
    for(unsigned x=0;x<sizeof ax/sizeof ax[0];x++)
    for(unsigned y=0;y<sizeof ay/sizeof ay[0];y++){
      View view={buf_top,ppc,40*ppc-ax[x],25*ppc-ay[y]};
      memset(buf_top,0,sizeof buf_top);
      draw_chunks(&view);
      unsigned ink=0;
      for(unsigned i=0;i<sizeof buf_top;i++){
        hash=(hash^(unsigned)buf_top[i])*16777619u;
        ink+=(buf_top[i]!=0);
      }
      visible+=(ink!=0);offscreen+=(ink==0);scenes++;
    }
  }
  if(!visible||!offscreen){fputs("FAIL: rubble visibility fixture lacks edge cases\n",stderr);return 1;}
  printf("DS_CHUNK_VIEW_HASH scenes=%u visible=%u offscreen=%u checksum=%08x\n",scenes,visible,offscreen,hash);
  return 0;
}
/* Compose both opaque HUD windows over identical debris and standing
   masonry. Test the actual production painters at three zooms, shifted
   cameras, fractional wobble, damaged tiles and active fuse sparks. */
static int hud_clip_probe(void){
  static const int windows[2][2]={{0,164},{12,149}};
  static const int cameras[]={-11,0,29,61,103,151,197};
  unsigned checks=0;
  gfx_init();
  memset(&world,0,sizeof world);
  for(int m=1;m<MX_NMAT;m++){
    MAXHP[m]=mx_material_hp(m);
#if MX_DS_DAMAGE_THRESH
    HP_33[m]=MAXHP[m]/3;HP_67[m]=MAXHP[m]*2/3;
#endif
  }
  for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
    int i=y*MX_COLS+x,m=1+(x*7+y*11)%(MX_NMAT-1);
    if((x*13+y*7)%5==0)continue;
    world.grid[i]=(uint8_t)m;world.hp[i]=RI(1+MAXHP[m]*(i%4)/4);
    world.brk[i]=(uint8_t)(i%9==0);
    world.ox[i]=R(((i*17)%24577-12288)/4096.0);
    world.oy[i]=R(((i*31)%24577-12288)/4096.0);
  }
  world.nrooms=3;world.paper_torn=1;
  world.rooms[0]=(MxRoom){1,2,35,23,0};
  world.rooms[1]=(MxRoom){31,18,46,31,1};
  world.rooms[2]=(MxRoom){76,28,42,29,2};
  for(int r=0;r<world.nrooms;r++){
    const MxRoom *rm=&world.rooms[r];
    for(int y=rm->y;y<rm->y+rm->h;y++)for(int x=rm->x;x<rm->x+rm->w;x++)
      if((x*7+y*11)%9)world.paper[y*MX_COLS+x]=(uint8_t)(r+1);
  }
  for(int c=0;c<3;c++){
    MxChunk *ch=&world.chunks[c];
    ch->active=1;ch->count=240;ch->x=RI(40+c*7);ch->y=RI(25+c*5);
    ch->rad=RI(50);
    for(int k=0;k<ch->count;k++){
      MxCell *a=&ch->cells[k];
      a->wx=ch->x+RI((k*37+c*11)%61-30);
      a->wy=ch->y+RI((k*19+c*7)%53-26);
      a->m=(uint8_t)(1+(k+c)%(MX_NMAT-1));
      a->h=RI(1+MAXHP[a->m]*(k%4)/4);
      a->dead=(uint8_t)(k%19==0);
      if(a->m==MX_TNT)a->fuse=(uint8_t)(k&1?8:24);
    }
  }
  for(int wob=0;wob<=1;wob++){
    world.wob_on=wob;
    for(int p=2;p<=4;p++)for(unsigned x=0;x<sizeof cameras/sizeof *cameras;x++)
    for(unsigned y=0;y<sizeof cameras/sizeof *cameras;y++)
    for(int mode=0;mode<2;mode++){
      int lo=windows[mode][0],hi=windows[mode][1];
      View ref={buf_top,p,cameras[x],cameras[y]};
      View optv={buf_bot,p,cameras[x],cameras[y]};
      memset(buf_top,0x75,sizeof buf_top);memset(buf_bot,0x75,sizeof buf_bot);
      draw_rooms(&ref);draw_room_rips(&ref);draw_voxels(&ref);draw_chunks(&ref);
      draw_room_layers(&optv,lo,hi);
      draw_voxels_window(&optv,lo,hi);draw_chunks_window(&optv,lo,hi);
      gfx_rect(buf_top,0,0,256,lo,C_UIBG);gfx_rect(buf_bot,0,0,256,lo,C_UIBG);
      gfx_rect(buf_top,0,hi,256,192-hi,C_UIBG);gfx_rect(buf_bot,0,hi,256,192-hi,C_UIBG);
      if(memcmp(buf_top,buf_bot,sizeof buf_top)){
        fprintf(stderr,"DS_HUD_CLIP_FAIL p=%d x=%d y=%d wob=%d mode=%d\n",p,cameras[x],cameras[y],wob,mode);
        return 1;
      }
      checks++;
    }
  }
  printf("DS_HUD_CLIP_PASS pixel_identical_scenes=%u\n",checks);
  return checks!=588;
}
static int chunk_damage_probe(void){
  gfx_init();
  for(int m=1;m<MX_NMAT;m++){
    MAXHP[m]=mx_material_hp(m);
#if MX_DS_DAMAGE_THRESH
    HP_33[m]=MAXHP[m]/3;HP_67[m]=MAXHP[m]*2/3;
#endif
  }
  memset(world.chunks,0,sizeof world.chunks);
  MxChunk *ch=&world.chunks[0];
  ch->active=1;ch->count=1;ch->x=RI(25);ch->y=RI(20);ch->rad=RI(2);
  MxCell *a=&ch->cells[0];
  a->m=MX_WOOD;a->wx=ch->x;a->wy=ch->y;
  View view={buf_top,4,0,0};
  a->h=RI(mx_material_hp(MX_WOOD));
  memset(buf_top,0,sizeof buf_top);draw_chunks(&view);
  unsigned pristine=2166136261u;
  for(unsigned i=0;i<sizeof buf_top;i++)pristine=(pristine^buf_top[i])*16777619u;
  a->h=RI(1);
  memset(buf_top,0,sizeof buf_top);draw_chunks(&view);
  unsigned cracked=2166136261u;
  for(unsigned i=0;i<sizeof buf_top;i++)cracked=(cracked^buf_top[i])*16777619u;
  if(pristine==cracked){fputs("FAIL: DS flying rubble lost its cracked variant\n",stderr);return 1;}
  printf("DS_RUBBLE_DAMAGE_PASS intact=%08x damaged=%08x\n",pristine,cracked);
  return 0;
}
/* Render the REAL 256x192 top-screen HUD and final-target world painter.
   Verifies the mission phase visibly changes and the last-target tag is
   attached to the only on-screen landlord (not an offscreen second one).
   No screenshot dependency, no hardware, no new rendering code. */
static unsigned objective_rect_hash(int x0,int y0,int x1,int y1){
  unsigned h=2166136261u;
  for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)
    h=(h^(unsigned)buf_top[y*256+x])*16777619u;
  return h;
}
static int ds_objective_probe(void){
  gfx_init();mx_meta_init(&stats);mx_options_default(&opt);
  load_level(0);
  frame=80;toast_t=-1;toast_nq=0;
  world.state=MX_PLAY;world.men=3;world.man.mode=MAN_AIM;
  world.man.x=RI(20);world.ntargets=2;
  world.targets[0].alive=1;world.targets[1].alive=1;
  memset(buf_top,0,sizeof buf_top);top_hud(buf_top);
  unsigned many=objective_rect_hash(0,44,180,58);
  world.targets[1].alive=0;
  memset(buf_top,0,sizeof buf_top);top_hud(buf_top);
  unsigned last=objective_rect_hash(0,44,180,58);
  world.targets[0].alive=0;
  memset(buf_top,0,sizeof buf_top);top_hud(buf_top);
  unsigned secure=objective_rect_hash(0,44,180,58);
  if(many==last || last==secure || many==secure){
    fprintf(stderr,"DS_OBJECTIVE_FAIL HUD phases unchanged %08x %08x %08x\n",
            many,last,secure);return 1;
  }
  /* Draw the same first landlord with an unreachable offscreen second
     landlord alive, then with that second landlord evicted. The ONLY
     difference on screen should be the final-target locator. */
  world.targets[0].alive=1;world.targets[0].x=RI(40);world.targets[0].y=RI(25);
  world.targets[0].collapse_rolled=0;
  world.targets[1].alive=1;world.targets[1].x=RI(700);world.targets[1].y=RI(25);
  View v={buf_top,3,40*3-128,25*3-96};
  memset(buf_top,0,sizeof buf_top);draw_targets(&v);
  unsigned unmarked=objective_rect_hash(0,0,256,192);
  world.targets[1].alive=0;
  memset(buf_top,0,sizeof buf_top);draw_targets(&v);
  unsigned marked=objective_rect_hash(0,0,256,192);
  if(unmarked==marked){
    fprintf(stderr,"DS_OBJECTIVE_FAIL missing final target marker %08x\n",marked);
    return 1;
  }
  /* The final NPC has moved beyond the right camera edge. Verify that
     the new screen-space cue paints where visible in the 256x192 buffer,
     while no cue appears when the target is still within the view. */
  memset(buf_top,0,sizeof buf_top);draw_objective_edge(&v);
  unsigned nearcue=objective_rect_hash(0,0,256,192);
  world.targets[0].x=RI(400);
  memset(buf_top,0,sizeof buf_top);draw_objective_edge(&v);
  unsigned farcue=objective_rect_hash(0,0,256,192);
  world.targets[1].alive=1;
  memset(buf_top,0,sizeof buf_top);draw_objective_edge(&v);
  unsigned manycue=objective_rect_hash(0,0,256,192);
  if(nearcue!=manycue || farcue==nearcue){
    fprintf(stderr,"DS_OBJECTIVE_FAIL offscreen hint visibility %08x %08x %08x\n",
            nearcue,farcue,manycue);return 1;
  }
  printf("DS_OBJECTIVE_EDGE_PASS visible=%08x offscreen=%08x\n",nearcue,farcue);
  printf("DS_OBJECTIVE_RENDER_PASS multi=%08x last=%08x securing=%08x mark=%08x\n",
         many,last,secure,marked);
  return 0;
}
static int ds_cel_probe(void){
  gfx_init();mx_meta_init(&stats);mx_options_default(&opt);app=ST_PLAY;
  apply_outfit(0);u16 classic[224];memcpy(classic,gfx_pal,sizeof classic);
#if defined(__has_include)
#if __has_include("manspr_cel.h")
  static u8 original[256*192],painted[256*192];
  /* Compare index pixels, not just RGB palette changes. */
  spr_man_frame(original,128,96,4,1,MSF_FLEX_A,0);
#endif
#endif
  opt.art_style=1;apply_outfit(0);
  if(memcmp(classic,gfx_pal,sizeof classic)){puts("FAIL locked DS art changed palette");return 1;}
  for(int i=0;i<MX_STORY_LEVELS;i++)stats.stars[i]=1;
  apply_outfit(0);
  if(classic[C_SKY0]==gfx_pal[C_SKY0]||classic[C_MAN0+1]==gfx_pal[C_MAN0+1]){puts("FAIL DS cel style has no character/scenery change");return 1;}
#if defined(__has_include)
#if __has_include("manspr_cel.h")
  spr_man_frame(painted,128,96,4,1,MSF_FLEX_A,0);
  /* A chosen frame may match; compare all the original 71 poses if so. */
  int different=memcmp(original,painted,sizeof original)!=0;
  for(int f=0;f<MSF_NBASE&&!different;f++){
    memset(original,0,sizeof original);memset(painted,0,sizeof painted);
    gfx_set_man_art(0);spr_man_frame(original,128,96,4,1,f,0);
    gfx_set_man_art(1);spr_man_frame(painted,128,96,4,1,f,0);
    different=memcmp(original,painted,sizeof original)!=0;
  }
  if(!different){puts("FAIL DS alternate pose pixels not used");return 1;}
  memset(original,0,sizeof original);memset(painted,0,sizeof painted);
  gfx_set_man_art(0);spr_man_frame(original,128,96,4,1,MSF_FLEX_A,0);
  gfx_set_man_art(1);
#endif
#endif
  opt.art_style=0;apply_outfit(0);
#if defined(__has_include)
#if __has_include("manspr_cel.h")
  spr_man_frame(painted,128,96,4,1,MSF_FLEX_A,0);
  if(memcmp(original,painted,sizeof original)){puts("FAIL DS Classic geometry restoration");return 1;}
  puts("DS_LIVE_CEL_ATLAS_PASS");
#endif
#endif
  if(memcmp(classic,gfx_pal,sizeof classic)){puts("FAIL DS classic art restoration");return 1;}
  puts("DS_GOLDEN_CELS_PASS locked, skin, sky, restoration");return 0;
}
/* The uint64_t formula is independent of both the old fixed-point helper
   and the carry recurrence. Exercise every sample count accepted by draw_parts. */
static int ring_angle_probe(void){
  unsigned checks=0;
  for(int n=8;n<=64;n++){
    DsRingAngle a=ds_ring_angles(n);
    for(int k=0;k<n;k++){
      const real original=rdiv(RI(k)*6283/n,RI(1000));
      const real reference=(real)((uint64_t)k*4096u*6283u/((unsigned)n*1000u));
      const real now=ds_ring_next(&a);
      if(original!=reference || now!=reference){
        fprintf(stderr,"DS_RING_ANGLE_FAIL n=%d k=%d old=%d reference=%d new=%d\n",
                n,k,(int)original,(int)reference,(int)now);return 1;
      }
      checks++;
    }
  }
  printf("DS_RING_ANGLE_PASS exact_angles=%u\n",checks);
  return 0;
}
#ifdef MX_NATIVE_POLISH_WORK
static void ds_full_standing_grid(const View *v){
  for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
    int i=y*MX_COLS+x,m=world.grid[i];
    if(!m)continue;
    const int pos_x=x*v->ppc-v->cx+((world.ox[i]*v->ppc)>>12);
    const int pos_y=y*v->ppc-v->cy+((world.oy[i]*v->ppc)>>12);
    gfx_tile(v,m,0,(x^y)&1,pos_x,pos_y);
  }
}
static int ds_wobble_edge_probe(void){
  enum {W=256,H=192, GUARD=32, BYTES=W*H+2*GUARD};
  static u8 expected[BYTES],actual[BYTES];
  int visible=0,matches=0;
  gfx_init();memset(&world,0,sizeof world);world.wob_on=1;
  const int x=60,y=30,i=y*MX_COLS+x;
  world.grid[i]=MX_WOOD;world.hp[i]=R(mx_material_hp(MX_WOOD));
  MAXHP[MX_WOOD]=mx_material_hp(MX_WOOD);
#if MX_DS_DAMAGE_THRESH
  HP_33[MX_WOOD]=MAXHP[MX_WOOD]/3;HP_67[MX_WOOD]=2*MAXHP[MX_WOOD]/3;
#endif
  for(int p=2;p<=4;p+=2)for(int sub=1;sub<p;sub++)for(int edge=0;edge<4;edge++){
    const int sx[]={-3*p-sub,W+3*p-sub,30,30};
    const int sy[]={30,30,-3*p-sub,H+3*p-sub};
    View v={actual+GUARD,p,x*p-sx[edge],y*p-sy[edge]};
    world.ox[i]=edge==0?R(3):edge==1?R(-3):0;
    world.oy[i]=edge==2?R(3):edge==3?R(-3):0;
    memset(expected,0x75,sizeof expected);memset(actual,0x75,sizeof actual);
    draw_voxels(&v);
    v.buf=expected+GUARD;ds_full_standing_grid(&v);
    int lit=0;
    for(int b=GUARD;b<BYTES-GUARD;b++)lit+=expected[b]!=0x75;
    if(!lit || memcmp(expected,actual,sizeof expected)){
      fprintf(stderr,"FAIL: DS wobble edge=%d zoom=%d fractional_pixels=%d visible=%d\n",edge,p,sub,lit);
    }else matches++;
    visible+=lit;
  }
  printf("DS_WOBBLE_EDGES matched=%d/16 reference_pixels=%d\n",matches,visible);
  return matches!=16;
}
#endif
int main(int argc, char **argv){
#ifdef MX_NATIVE_POLISH_WORK
  if(getenv("DS_NATIVE_WOBBLE_PROBE"))return ds_wobble_edge_probe();
  if(getenv("MX_NATIVE_REPLAY_PROBE"))return native_replay_probe();
#endif
  if(getenv("DS_RING_ANGLE_PROBE"))return ring_angle_probe();
  if(getenv("DS_CEL_PROBE"))return ds_cel_probe();
  if(getenv("DS_OBJECTIVE_PROBE"))return ds_objective_probe();
  if(getenv("DS_PARTICLE_EDGE_PROBE"))return particle_edge_probe();
  if(getenv("DS_RUBBLE_DAMAGE_PROBE"))return chunk_damage_probe();
  if(getenv("DS_CHUNK_VIS_PROBE"))return chunk_visibility_probe();
  if(getenv("DS_HUD_CLIP_PROBE"))return hud_clip_probe();
  if(getenv("DS_TARGET_CULL_PROBE"))return target_visibility_probe();
  if(getenv("DS_WALK_PHASE_PROBE"))return walk_phase_probe();
  if(getenv("DS_PARTICLE_PROBE"))return particle_pool_probe();
  if(getenv("DS_ROOM_SCAN_PROBE"))return room_scan_probe();
  if(getenv("DS_RIP_CLIP_PROBE"))return rip_clip_probe();
  if(getenv("DS_FACADE_DISTRICT_PROBE"))return facade_district_probe();
  if(argc > 1) OUT = argv[1];
  if(argc > 2) max_frames = atoi(argv[2]);
  if(argc > 3) start_clicks = atoi(argv[3]);
  ds_main();
  return 0;
}
void ds_report(void){}
