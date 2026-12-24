/*
 * Host harness for the 3DS front-end: runs the REAL 3ds/main.c loop against test/stubs/3ds.h with scripted pad input, plays level 1 to a win, and dumps the
 * framebuffers as PPM.  Checks the end-panel stars (3, 2 and 1 men left), NEW BEST! and the best score on the title.
 *
 *   gcc -std=gnu99 -O1 -Istubs -I../core -I../art n3ds_render.c ../core/mx.c ../core/mx_meta.c ../core/cloth.c -lm -o n3ds_render
 *   ./n3ds_render [outprefix] [slider 0..1]        (the slider 0 and 1 runs both draw; 1 draws both eyes)
 * It stands in for no GPU and no real libctru: it says nothing about timing, and the 3DS build has still never run on hardware or an emulator.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "3ds.h"
#ifdef MX_RESULT_TEST
#undef MX_N3DS_NO_SAVE
#define MX_N3DS_NO_SAVE 0
#endif

static u8 fb_top[2][400 * 240 * 3], fb_bot[320 * 240 * 3];
static float g_slider; static int g_keys, g_prev, g_dn, g_up;
static touchPosition g_touch;
#ifdef MX_NATIVE_POLISH_WORK
static int n3_native_menu_probe(void);
#endif
void osSetSpeedupEnable(bool b){ (void)b; } void gfxInitDefault(void){} void gfxSetDoubleBuffering(gfxScreen_t s, bool b){ (void)s; (void)b; } void gfxSet3D(bool b){ (void)b; }
void gfxFlushBuffers(void){} void gfxSwapBuffers(void){} void gspWaitForVBlank(void){} void gfxExit(void){}
u8 *gfxGetFramebuffer(gfxScreen_t s, gfx3dSide_t e, u16 *w, u16 *h){ (void)w; (void)h; return s == GFX_BOTTOM ? fb_bot : fb_top[e == GFX_RIGHT]; }
float osGet3DSliderState(void){ return g_slider; }
void hidScanInput(void){ g_dn = g_keys & ~g_prev; g_up = g_prev & ~g_keys; g_prev = g_keys; }
u32 hidKeysDown(void){ return g_dn; } u32 hidKeysHeld(void){ return g_keys; } u32 hidKeysUp(void){ return g_up; }
void hidTouchRead(touchPosition *t){ *t = g_touch; }

#define MX_TEST_NO_CUTSCENES 1
int stub_snd_plays;
#define main n3ds_main
#include "../3ds/main.c"
#undef main
#ifdef MX_NATIVE_POLISH_WORK
#define REPLAY_PORT "3DS"
#define REPLAY_OPTIONS console_opt
#define REPLAY_SAVE n3_save_sync
#include "native_replay_probe.h"
#endif

static const char *OUT = "/tmp/n3r";
static int fails;
#define CHECK(c, msg) do{ if(c) printf("ok: %s\n", msg); else { printf("FAIL: %s\n", msg); fails++; } }while(0)
static void dump(const u8 *fb, int w, int h, const char *fn){
  FILE *f = fopen(fn, "wb"); if(!f) return; fprintf(f, "P6\n%d %d\n255\n", w, h);
  for(int y = 0; y < h; y++) for(int x = 0; x < w; x++){ const u8 *p = fb + (x * h + (h - 1 - y)) * 3; unsigned char rgb[3] = { p[2], p[1], p[0] }; fwrite(rgb, 1, 3, f); }
  fclose(f);
}
static void shots(const char *name){
  char p[256];
  snprintf(p, sizeof p, "%s_%s_top.ppm", OUT, name); dump(fb_top[0], 400, 240, p);
  if(g_slider > .03f){ snprintf(p, sizeof p, "%s_%s_topR.ppm", OUT, name); dump(fb_top[1], 400, 240, p); }
  snprintf(p, sizeof p, "%s_%s_bot.ppm", OUT, name); dump(fb_bot, 320, 240, p);
}
static u32 topix(int eye, int x, int y){ const u8 *p = fb_top[eye] + (x * 240 + (239 - y)) * 3; return (u32)p[2] << 16 | (u32)p[1] << 8 | p[0]; }   /* 0xBBGGRR as RGB() writes it */
static int gold(u32 c){ return c == RGB(255, 210, 63); }
/* how many of the three star slots hold gold (a 3x3 patch around each star centre, so one stray pixel cannot fool it) */
static int stars_lit(int eye){ int n = 0; for(int i = 0; i < 3; i++){ int g = 0; for(int dy = -1; dy <= 1; dy++) for(int dx = -1; dx <= 1; dx++) g += gold(topix(eye, 200 + (i - 1) * 30 + dx, 128 + dy)); n += g == 9; } return n; }

/* the scripted player lives in aptMainLoop(): the real loop calls it once per frame, after drawing, so the framebuffers hold the frame just drawn */
#ifdef MX_RESULT_TEST
#define PROBE_PORT "3DS"
#define PROBE_W 320
#define PROBE_H 240
#define PROBE_X 160
#define PROBE_Y 112
#define PROBE_SCALE 4
#define PROBE_HINT_Y 74
#define PROBE_BELLY_Y 132
#define PROBE_HINT_GOLD RGB(255,210,63)
#define PROBE_HINT_INK RGB(180,195,212)
#define PROBE_BAR_Y 212
#define PROBE_BORDER RGB(200,210,234)
#define PROBE_PULL KEY_CPAD_LEFT
#define probe_pick result_pick
#define PROBE_WORLD_DRAWS n3_bottom_world_draws
static int probe_frame_id(void){return result_frame_id();}
static unsigned probe_pixel(int x,int y){
  u8 *p=fb_bot+3*(x*240+239-y);
  return RGB(p[2],p[1],p[0]);
}
static int probe_art_pixels(int frame){
  static u8 expected[320*240*3];
  Scr reference={expected,320,240};
  rect(&reference,0,0,320,240,RGB(20,27,46));
  blit_frame(&reference,frame,PROBE_X,PROBE_Y,16,1);
  for(int x=PROBE_X-12*PROBE_SCALE;x<PROBE_X+12*PROBE_SCALE;x++){
    int offset=3*(x*240+239-(PROBE_Y+12*PROBE_SCALE));
    if(memcmp(expected+offset,fb_bot+offset,3*27*PROBE_SCALE))return 0;
  }
  return 1;
}
static void probe_style(int cel,int outfit){console_opt.art_style=cel;outfit_sel=outfit;apply_outfit(outfit);}
static void probe_setup(void){n3_save_status=-1;n3_bottom_world_draws=0;}
static int probe_warning(void){
  int count=0;
  for(int y=184;y<192;y++)for(int x=95;x<305;x++)count+=topix(0,x,y)==RGB(255,90,90);
  return count>25;
}
static int probe_shortcuts_clear(void){
  return topix(0,2,2)!=RGB(15,18,30) && topix(1,2,2)!=RGB(15,18,30);
}
static void probe_capture(const char *pose){
  const char *dir=getenv("MX_RESULT_SHOTS");if(!dir)return;
  char path[512];snprintf(path,sizeof path,"%s/n3-%d-%d-%s.ppm",dir,cel_active,outfit_sel,pose);
  dump(fb_bot,320,240,path);
  if(!strcmp(pose,"front")){
    snprintf(path,sizeof path,"%s/n3-%d-%d-status.ppm",dir,cel_active,outfit_sel);dump(fb_top[0],400,240,path);
  }
}
#include "native_result_body_handheld_probe.h"
#endif
bool aptMainLoop(void){
#ifdef MX_RESULT_TEST
  if(getenv("N3DS_RESULT_PROBE")){result_probe_step();return true;}
#endif
#ifdef MX_NATIVE_POLISH_WORK
  if(getenv("N3DS_NATIVE_MENU_PROBE"))return n3_native_menu_probe();
#endif
  static int ph, t, hold, shot; static const int HOLD[] = { 17, 19, 15, 21, 13, 23, 18, 20 };
  int eyes = g_slider > .03f ? 2 : 1;
  t++; g_keys = 0;
  switch(ph){
  case 0:                                                        /* fresh title: nothing played yet */
    if(t == 4){ CHECK(stats.best[0] == 0, "fresh title: level 1 has no best score"); shots("title0"); }
    if(t == 6) g_keys = KEY_A;
    if(t == 7){ ph = 1; t = 0; }
    break;
  case 1:                                                        /* wait for the sling, or for the end */
    if(world.state != MX_PLAY){ ph = 3; t = 0; break; }
    if(world.man.mode == MAN_AIM && t > 10 && t < 13 && (shot == 0 || shot == 2)){ shots(shot ? "aim2" : "aim0"); }
    if(world.man.mode == MAN_AIM && t > 10){ hold = HOLD[shot % 8]; ph = 2; t = 0; }
    if(shot > 24){ CHECK(0, "level 1 reached an end panel within 24 shots"); return false; }
    break;
  case 2:                                                        /* pull back with the pad, then let go */
    if(t <= hold) g_keys = KEY_DLEFT; else if(t == hold + 1) g_keys = KEY_A; else { shot++; ph = 1; t = 0; }
    break;
  case 3:                                                        /* end panel: wait for the blink to be on, then look at it */
    if(t < 20 || !(frame & 16)) break;
    CHECK(world.state == MX_WIN, "level 1 was won");
    CHECK(new_best == 1, "first win is a NEW BEST");
    { int pink = 0; for(int y = 146; y < 156; y++) for(int x = 150; x < 250; x++) pink += topix(0, x, y) == RGB(255, 126, 176); CHECK(pink > 20, "NEW BEST! text is on the panel (left eye)"); }
    printf("  men left %d -> %d stars\n", world.men, mx_stars_for(&world));
    CHECK(stars_lit(0) == mx_stars_for(&world), "lit stars on the panel equal mx_stars_for (left eye)");
    if(eyes == 2) CHECK(stars_lit(1) == mx_stars_for(&world), "lit stars on the panel equal mx_stars_for (right eye)");
    CHECK(stats.best[0] > 0 && stats.stars[0] == mx_stars_for(&world), "stats hold the best score and stars");
    shots("win");
    world.men = 2; ph = 4; t = 0; break;                         /* redraw the same panel with other men counts: only the star helper and draw_end read it */
  case 4: CHECK(stars_lit(0) == 3 && (eyes == 1 || stars_lit(1) == 3), "2 men left: 3 stars lit"); shots("win_m2"); world.men = 1; ph = 5; t = 0; break;
  case 5: CHECK(stars_lit(0) == 2 && (eyes == 1 || stars_lit(1) == 2), "1 man left: 2 stars lit"); shots("win_m1"); world.men = 0; ph = 6; t = 0; break;
  case 6: CHECK(stars_lit(0) == 1 && (eyes == 1 || stars_lit(1) == 1), "0 men left: 1 star lit"); shots("win_m0"); ph = 7; t = 0; break;
  case 7: g_keys = KEY_B; ph = 8; t = 0; break;                  /* back to the title */
  case 8:
    if(t < 4) break;
    { int gold_px = 0; for(int y = 163; y < 169; y++) for(int x = 140; x < 260; x++) gold_px += gold(topix(0, x, y)); CHECK(app == ST_TITLE && gold_px > 20, "title shows the best score line after a win"); }
    shots("title1");
    printf("%s\n", fails ? "FAILED" : "all 3DS checks passed"); return false;
  }
  return true;
}

/* Frame/palette checksum used by CI to prove both optimized 3DS paths
   produce the exact same pixels as the compile-time reference variants. */
static unsigned n3_hash(const u8 *p, size_t n){
  unsigned h=2166136261u;
  for(size_t i=0;i<n;i++){h^=p[i];h*=16777619u;}
  return h;
}
/* The previous rasterizer checks tinting and blending against the cached base.
   Exercise every tile/material/damage/alpha combination at all clip edges,
   with guard bytes around a small column-major framebuffer. */
static void n3_tile_reference(Scr *s,int sx,int sy,int p,int m,int v,int d,int dm){
  const TileBgr *tc=p==4?tiles4[m][v][d].bgr:tiles3[m][v][d].bgr;
  const u8 *ta=p==4?tiles4[m][v][d].alpha:tiles3[m][v][d].alpha;
  for(int i=0;i<p;i++){
    int X=sx+i;if((unsigned)X>=(unsigned)s->w)continue;
    for(int j=0;j<p;j++){
      int Y=sy+j;if((unsigned)Y>=(unsigned)s->h)continue;
      int a=ta[j*p+i];if(!a)continue;
      TileBgr c=tc[j*p+i];
      int r=c.r*dm>>8,g=c.g*dm>>8,b=c.b*dm>>8;
      u8 *q=s->fb+((X*s->h)+(s->h-1-Y))*3;
      if(a>=250){q[0]=(u8)(b>255?255:b);q[1]=(u8)(g>255?255:g);q[2]=(u8)(r>255?255:r);}
      else{q[0]=(u8)((q[0]*(255-a)+b*a)/255);q[1]=(u8)((q[1]*(255-a)+g*a)/255);q[2]=(u8)((q[2]*(255-a)+r*a)/255);}
    }
  }
}
typedef void (*N3TileDraw)(Scr *,int,int,int,int,int,int,int);
static double n3_tile_bench(N3TileDraw draw,Scr *s){
  const clock_t started=clock();
  for(int k=0;k<500000;k++){
    int p=3+(k&1),m=1+((k>>1)&7);
    /* Mostly complete on-screen tiles, with edge-crossing rubble. */
    int x=(k*37)%408-4,y=(k*19)%248-4;
    draw(s,x,y,p,m,(k>>4)&3,k%3,(k&16)?256:179);
  }
  return (double)(clock()-started)*1000.0/CLOCKS_PER_SEC;
}
static int n3_tile_clip_probe(void){
  enum{W=32,H=24,GUARD=32,BYTES=W*H*3+GUARD*2};
  unsigned char expected[BYTES],actual[BYTES];
  Scr ref={expected+GUARD,W,H},opt={actual+GUARD,W,H};
  u8 golden_wood[2][4*4*3];
  static const int brightness[]={0,1,92,115,127,179,204,256,300};
  unsigned cases=0;unsigned digest=2166136261u;
  mx_meta_init(&stats);mx_options_default(&console_opt);
  for(int k=0;k<MX_STORY_LEVELS;k++)stats.stars[k]=1;
  apply_outfit(0);tile_ready=0;
  mx_opt_open(&opt_menu);mx_opt_page(&opt_menu,MX_OPT_AUDIO);mx_opt_pick(&opt_menu,2);
  for(int style=0;style<2;style++){
    if(style)opt_change(0);
    for(int p=3;p<=4;p++){
      tile_build(p);
      u8 wood[4*4*3];
      Scr sample={wood,p,p};
      memset(wood,37,sizeof wood);
      draw_tile(&sample,0,0,p,MX_WOOD,0,0,256);
      if(!style){
        for(int i=0;i<3*p*p;i+=3){
          uint8_t rgb[]={wood[i+2],wood[i+1],wood[i]};
          mx_art_color(rgb);
          golden_wood[p-3][i]=rgb[2];golden_wood[p-3][i+1]=rgb[1];golden_wood[p-3][i+2]=rgb[0];
        }
      }else if(!cel_active || memcmp(wood,golden_wood[p-3],3*p*p)){
        fprintf(stderr,"FAIL: 3DS Options art switch did not rebuild the %dx%d tile colors\n",p,p);
        return 1;
      }
      const int xs[]={-p-1,-p,1-p,-1,0,1,13,W-p-1,W-p,W-p+1,W-1,W,W+1};
      const int ys[]={-p-1,-p,1-p,-1,0,1,9,H-p-1,H-p,H-p+1,H-1,H,H+1};
      for(int m=1;m<MX_NMAT;m++)for(int v=0;v<4;v++)for(int d=0;d<3;d++)
      for(unsigned b=0;b<sizeof brightness/sizeof *brightness;b++)
      for(unsigned x=0;x<sizeof xs/sizeof *xs;x++)for(unsigned y=0;y<sizeof ys/sizeof *ys;y++){
        memset(expected,37,sizeof expected);memset(actual,37,sizeof actual);
        n3_tile_reference(&ref,xs[x],ys[y],p,m,v,d,brightness[b]);
        draw_tile(&opt,xs[x],ys[y],p,m,v,d,brightness[b]);
        if(memcmp(expected,actual,sizeof expected)){
          fprintf(stderr,"FAIL: 3DS tile clip style=%d p=%d material=%d variant=%d damage=%d dim=%d x=%d y=%d\n",
                  style,p,m,v,d,brightness[b],xs[x],ys[y]);return 1;
        }
        digest=(digest^n3_hash(actual,sizeof actual))*16777619u;cases++;
      }
    }
  }
  /* Recorded from the original tile rasterizer before the cache was repacked.
     This checks the shared base texels independently of either actor atlas. */
  if(cases!=584064u || digest!=0x448eec6du){
    fprintf(stderr,"FAIL: 3DS tile baseline expected 584064 cases/448eec6d, got %u/%08x\n",cases,digest);
    return 1;
  }
  printf("N3_TILE_CLIP_PASS cases=%u materials=8 variants=4 damage=3 brightness=9 sizes=2 styles=2 guards=1 hash=%08x\n",cases,digest);
  if(getenv("N3DS_TILE_CLIP_BENCH")){
    Scr r={fb_top[0],400,240},o={fb_top[1],400,240};
    for(int round=0;round<6;round++){
      double old_ms,new_ms;
      memset(fb_top,37,sizeof fb_top);
      if(round&1){new_ms=n3_tile_bench(draw_tile,&o);old_ms=n3_tile_bench(n3_tile_reference,&r);}
      else{old_ms=n3_tile_bench(n3_tile_reference,&r);new_ms=n3_tile_bench(draw_tile,&o);}
      if(memcmp(fb_top[0],fb_top[1],sizeof fb_top[0])){
        fputs("FAIL: 3DS repeated tile render differs from reference\n",stderr);return 1;
      }
      printf("N3_TILE_HOST_BENCH round=%d reference_ms=%.3f clipped_ms=%.3f tiles=500000 pixel_identical=1\n",round,old_ms,new_ms);
    }
  }
  return 0;
}
#ifdef MX_NATIVE_POLISH_WORK
static void n3_reset_tile_work(void){
  memset(n3_tile_cached_texels,0,sizeof n3_tile_cached_texels);
  n3_tile_scaled_texels=0;
}
static unsigned n3_cached_texel_total(void){
  unsigned total=0;
  for(int tone=0;tone<N3_TILE_TONES;tone++)total+=n3_tile_cached_texels[tone];
  return total;
}
static int n3_tile_work_probe(void){
  Scr s={fb_top[0],400,240};
  static const int tones[]={256,204,115,92,0,1,127,179,300};
  tile_build(4);
  n3_reset_tile_work();
  for(unsigned k=0;k<sizeof tones/sizeof *tones;k++)
    draw_tile(&s,10,10,4,MX_WOOD,0,0,tones[k]);
  const size_t bytes=sizeof tiles3+sizeof tiles4;
  printf("N3_TILE_WORK payload=%zu cached_texels=%u scaled_texels=%u channel_scales=%u\n",
         bytes,n3_cached_texel_total(),n3_tile_scaled_texels,3*n3_tile_scaled_texels);
  if(bytes>35100 || n3_cached_texel_total()!=64 || n3_tile_scaled_texels!=80){
    fputs("FAIL: 3DS production tones require a packed cache without per-texel scaling\n",stderr);return 1;
  }
  return 0;
}
static int n3_native_menu_probe(void){
  static int step;
  static u8 pixels[sizeof fb_bot];
  g_keys=0;
  switch(step++){
  case 0:
    g_keys=KEY_SELECT;
    break;
  case 1:
    memcpy(pixels,fb_bot,sizeof pixels);
    CHECK(app==ST_TITLE && mx_is_contract(sel),"3DS SELECT opens the Contracts card");
    memset(fb_bot,0x9a,sizeof fb_bot);contract_card(sel);
    rect(&bot,0,204,320,36,RGB(20,27,46));
    textc(&bot,160,218,"X / TAP: OPTIONS",2,RGB(255,210,63));
    CHECK(!memcmp(pixels,fb_bot,sizeof pixels),"3DS Contracts card and footer match every lower pixel");
    printf("N3_MENU_WORK contracts_world_draws=%u hash=%08x\n",n3_bottom_world_draws,n3_hash(pixels,sizeof pixels));
    CHECK(n3_bottom_world_draws==0,"3DS Contracts does not draw a covered lower world");
    n3_bottom_world_draws=0;g_keys=KEY_X;
    break;
  case 2:
    memcpy(pixels,fb_bot,sizeof pixels);
    CHECK(opt_open,"3DS X opens Options over Contracts");
    memset(fb_bot,0x37,sizeof fb_bot);draw_options();
    CHECK(!memcmp(pixels,fb_bot,sizeof pixels),"3DS Options matches every lower pixel");
    printf("N3_MENU_WORK options_world_draws=%u hash=%08x\n",n3_bottom_world_draws,n3_hash(pixels,sizeof pixels));
    CHECK(n3_bottom_world_draws==0,"3DS Options does not draw a covered lower world");
    g_keys=KEY_B;n3_bottom_world_draws=0;
    break;
  case 3:
    CHECK(!opt_open && mx_is_contract(sel),"3DS B returns to the Contracts card");
    CHECK(n3_bottom_world_draws==0,"3DS restored Contracts still skips the covered lower world");
    return 0;
  }
  return 1;
}
static void n3_full_standing_grid(const View *v){
  tile_build(v->ppc);
  for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
    int i=y*MX_COLS+x,m=world.grid[i];
    if(!m)continue;
    float fx=x+world.ox[i],fy=y+world.oy[i];
    n3_tile_reference(v->s,VX(v,fx),VY(v,fy),v->ppc,m,
                      ((x*374761393u+y*668265263u)>>13)&3,0,256);
  }
}
enum { EDGE_W=400, EDGE_H=240 };
static int n3_compare_wobble_edge(View v,int *visible){
  enum {GUARD=32, BYTES=EDGE_W*EDGE_H*3+2*GUARD};
  static u8 expected[BYTES],actual[BYTES];
  Scr scr={actual+GUARD,EDGE_W,EDGE_H},ref={expected+GUARD,EDGE_W,EDGE_H};
  memset(expected,0x75,sizeof expected);memset(actual,0x75,sizeof actual);
  v.s=&scr;draw_cells(&v);
  v.s=&ref;n3_full_standing_grid(&v);
  *visible=0;
  for(int b=GUARD;b<BYTES-GUARD;b+=3)
    *visible+=expected[b]!=0x75||expected[b+1]!=0x75||expected[b+2]!=0x75;
  return !memcmp(expected,actual,sizeof expected);
}
static int n3_wobble_edge_probe(void){
  int visible=0,matches=0;
  memset(&world,0,sizeof world);
  g_dim=1.0f;world.wob_on=1;
  const int x=60,y=30,i=y*MX_COLS+x;
  world.grid[i]=MX_WOOD;world.hp[i]=R(mx_material_hp(MX_WOOD));
  const float fractions[]={0.25f,0.5f,0.75f};
  for(int p=3;p<=4;p++)for(int k=0;k<3;k++)for(int edge=0;edge<4;edge++){
    const int sx[]={-3*p-1,EDGE_W+3*p-1,30,30};
    const int sy[]={30,30,-3*p-1,EDGE_H+3*p-1};
    View v={NULL,p,0,0,x+fractions[k],y+fractions[k]};
    v.ox=sx[edge]-VX(&v,x);v.oy=sy[edge]-VY(&v,y);
    world.ox[i]=edge==0?R(3):edge==1?R(-3):0;
    world.oy[i]=edge==2?R(3):edge==3?R(-3):0;
    int lit;
    if(!n3_compare_wobble_edge(v,&lit) || !lit){
      fprintf(stderr,"FAIL: 3DS wobble edge=%d zoom=%d fraction=%.2f visible=%d\n",edge,p,fractions[k],lit);
    }else matches++;
    visible+=lit;
  }
  /* At these floats the inverse camera bound can round exactly to the
     undisplaced cell while its forward projection still reaches the last pixel. */
  world.grid[i]=MX_EMPTY;
  const int edge_y=52,edge_i=edge_y*MX_COLS+x;
  world.grid[edge_i]=MX_WOOD;world.hp[edge_i]=R(mx_material_hp(MX_WOOD));
  const float centers[]={60.66666793823242f,52.66666793823242f};
  for(int axis=0;axis<2;axis++){
    const float center=centers[axis];
    const float cameras[]={nextafterf(center,-INFINITY),center,nextafterf(center,INFINITY)};
    world.ox[edge_i]=axis?0:R(-3);
    world.oy[edge_i]=axis?R(-3):0;
    for(int k=0;k<3;k++){
      View v=axis?(View){NULL,3,30,251,x,cameras[k]}:(View){NULL,3,411,30,cameras[k],edge_y};
      const int want=k==0?0:3;
      int lit;
      if(!n3_compare_wobble_edge(v,&lit) || lit!=want){
        fprintf(stderr,"FAIL: 3DS wobble high edge=%s camera=%.9g visible=%d expected=%d\n",
                axis?"bottom":"right",cameras[k],lit,want);
      }else matches++;
      visible+=lit;
    }
  }
  printf("N3_WOBBLE_EDGES matched=%d/30 reference_pixels=%d\n",matches,visible);
  return matches!=30;
}
enum { SCENE_GUARD=32, SCENE_TOP=400*240*3, SCENE_BOT=320*240*3 };
typedef struct {
  u8 eyes[2][SCENE_TOP+2*SCENE_GUARD];
  u8 lower[SCENE_BOT+2*SCENE_GUARD];
} N3TileScene;
static void n3_capture_tile_scene(N3TileScene *scene){
  memset(scene,0x75,sizeof *scene);
  for(int eye=0;eye<2;eye++){
    top=(Scr){scene->eyes[eye]+SCENE_GUARD,400,240};
    View v={&top,3,30,34,5.25f,3.5f};
    draw_world_3d(&v,eye?1:-1,1.0f);
  }
  bot=(Scr){scene->lower+SCENE_GUARD,320,240};
  View v={&bot,4,0,0,11.75f,4.5f};draw_world(&v);
}
static int n3_tile_scene_probe(void){
  static N3TileScene actual,expected;
  gfx_init();mx_meta_init(&stats);mx_options_default(&console_opt);load_level(0);
  for(int i=0;i<MX_STORY_LEVELS;i++)stats.stars[i]=1;
  apply_outfit(0);tile_ready=0;
  mx_opt_open(&opt_menu);mx_opt_page(&opt_menu,MX_OPT_AUDIO);mx_opt_pick(&opt_menu,2);
  /* Inject every material, including intact and cracked glass, across all three views. */
  for(int y=18;y<26;y++)for(int x=31;x<49;x++){
    const int i=y*MX_COLS+x,m=1+(x+y)%8;
    world.grid[i]=m;world.hp[i]=R(mx_material_hp(m)/((x%3)+1));world.brk[i]=(uint8_t)(y&1);
  }
  for(int style=0;style<3;style++){
    if(style)opt_change(0);
    if(cel_active!=(style&1)){fputs("FAIL: 3DS scene art switch\n",stderr);return 1;}
    n3_reset_tile_work();
    n3_capture_tile_scene(&actual);
    n3_tile_draw_override=n3_tile_reference;
    n3_capture_tile_scene(&expected);
    n3_tile_draw_override=NULL;
    if(memcmp(&actual,&expected,sizeof actual)){
      fputs("FAIL: 3DS stereo or lower scene differs from the old tile rasterizer\n",stderr);return 1;
    }
    for(int i=0;i<SCENE_GUARD;i++)
      if(actual.eyes[0][i]!=0x75 || actual.eyes[1][i]!=0x75 || actual.lower[i]!=0x75 ||
         actual.eyes[0][SCENE_TOP+SCENE_GUARD+i]!=0x75 || actual.eyes[1][SCENE_TOP+SCENE_GUARD+i]!=0x75 ||
         actual.lower[SCENE_BOT+SCENE_GUARD+i]!=0x75){
        fputs("FAIL: 3DS scene guard bytes\n",stderr);return 1;
      }
    printf("N3_TILE_SCENE style=%d left=%08x right=%08x bottom=%08x\n",style,
           n3_hash(actual.eyes[0]+SCENE_GUARD,SCENE_TOP),n3_hash(actual.eyes[1]+SCENE_GUARD,SCENE_TOP),
           n3_hash(actual.lower+SCENE_GUARD,SCENE_BOT));
    printf("N3_TILE_SCENE_WORK cached_texels=%u scaled_texels=%u tones=%u/%u/%u/%u\n",
           n3_cached_texel_total(),n3_tile_scaled_texels,n3_tile_cached_texels[0],
           n3_tile_cached_texels[1],n3_tile_cached_texels[2],n3_tile_cached_texels[3]);
    for(int tone=0;tone<N3_TILE_TONES;tone++){
      if(!n3_tile_cached_texels[tone] || n3_tile_scaled_texels){
        fputs("FAIL: 3DS production scene must use all four cached tones\n",stderr);return 1;
      }
    }
  }
  return 0;
}
#endif
static int n3_fastpath_probe(void){
  static u8 indices[256*192];
  gfx_init();
  for(int i=0;i<256*192;i++)indices[i]=(u8)((i*29u+(i>>4)*7u)&255);
  top.fb=fb_top[0];top.w=400;top.h=240;
  bot.fb=fb_bot;bot.w=320;bot.h=240;
  blit_pal(&top,indices);blit_pal(&bot,indices);
  printf("N3_FAST_PALETTE top=%08x bottom=%08x\n",
         n3_hash(fb_top[0],sizeof fb_top[0]),n3_hash(fb_bot,sizeof fb_bot));
  /* Explicitly exercise an animated palette change, not only init colors. */
  gfx_pal[29]^=0x1f;
  blit_pal(&top,indices);
  printf("N3_FAST_PALETTE_ANIM=%08x\n",n3_hash(fb_top[0],sizeof fb_top[0]));
  /* Disc/ring primitive: radius 0 through 45, coordinates inside and
     deliberately beyond all four edges. Reference/optimized code must
     generate the identical BGR8 column-major framebuffer. */
  memset(fb_top,0,sizeof fb_top);
  top.fb=fb_top[0]; top.w=400; top.h=240;
  for(int r=0;r<=45;r++){
    disc(&top, (r*37)%450-25, (r*41)%292-26, r,
         RGB((r*11)&255,(r*17)&255,(r*23)&255));
    disc(&top, 396-r*3, 237-r, r/2,
         RGB((r*29)&255,(r*7)&255,(r*13)&255));
  }
  printf("N3_FAST_CIRCLES=%08x\n",n3_hash(fb_top[0],sizeof fb_top[0]));
  /* Spawn bursts interleaved with expiry must allocate exactly the same
     lowest free indices with and without the cursor optimization. */
  memset(parts,0,sizeof parts);
  for(int wave=0;wave<7;wave++){
    for(int k=0;k<83;k++)
      spawn_k((float)(k+wave), (float)(k%33), 0.2f,-0.3f,
              2+(k%5), RGB(k&255,wave&255,77), k%3);
    for(int j=0;j<NP;j++)
      if(parts[j].life>0 && ((j+wave)%7)==0)parts[j].life=1;
    tick_parts();
  }
  { unsigned h=2166136261u;
    for(int j=0;j<NP;j++){
      h^=(unsigned)((parts[j].life+2)*23u+j*7u+parts[j].kind);
      h*=16777619u;
      h^=(unsigned)(parts[j].x*10);
      h*=16777619u;
    }
    printf("N3_PARTICLE_POOL=%08x\n",h);
  }
  load_level(0);
  mx_set_pull(&world,R(-9),R(5));
  dragging=1;
  unsigned stylus[3];
  View vt={&top,3,20,28,0,0},vb={&bot,4,0,0,-24,0};
  View right=vt;
  right.ox+=3;
  for(int f=0;f<6;f++){
    frame=200+f;
    if(f==1){dragging=0;pad_used=1;}
    if(f==2)mx_set_pull(&world,R(-7),R(6));
    if(f==3)console_opt.no_guide=1;
    if(f==4){
      console_opt.no_guide=0;dragging=1;pad_used=0;world.valve_ok=1;
      CHECK(mx_valve_seat(&world),"seat the player on the valve");
    }
    if(f==5)mx_set_pull(&world,0,0);
    memset(fb_top,0,sizeof fb_top);
    memset(fb_bot,0,sizeof fb_bot);
    unsigned blank_top=n3_hash(fb_top[0],sizeof fb_top[0]);
    unsigned blank_bottom=n3_hash(fb_bot,sizeof fb_bot);
    draw_aim(&vt);
    /* Right-eye and lower-screen projections reuse world points. */
    top.fb=fb_top[1];draw_aim(&right);top.fb=fb_top[0];
    draw_aim(&vb);
    unsigned hashes[]={n3_hash(fb_top[0],sizeof fb_top[0]),
                       n3_hash(fb_top[1],sizeof fb_top[1]),n3_hash(fb_bot,sizeof fb_bot)};
    printf("N3_FAST_AIM frame=%d left=%08x right=%08x bottom=%08x\n",
           f,hashes[0],hashes[1],hashes[2]);
    if(f==0){
      memcpy(stylus,hashes,sizeof stylus);
      CHECK(hashes[0]!=blank_top && hashes[1]!=blank_top && hashes[2]!=blank_bottom,
            "stylus aim draws on both eyes and the touch screen");
    }else if(f==1){
      CHECK(!memcmp(hashes,stylus,sizeof stylus),"pad and stylus show the same trajectory");
    }else if(f==2){
      CHECK(hashes[0]!=stylus[0] && hashes[0]!=blank_top,"changing the pad pull moves the guide");
    }else{
      CHECK(hashes[0]==blank_top && hashes[1]==blank_top && hashes[2]==blank_bottom,
            "guide stays hidden when disabled, seated or at rest");
    }
  }
  memset(world.grid,0,sizeof world.grid);
  draw_hud(&vt);
  CHECK(hud_wrecked==100,"a demolished level fills the wreckage meter");
  load_level(0);
  draw_hud(&vt);
  CHECK(hud_wrecked==0,"restarting within the HUD sample interval resets the wreckage meter");
  /* Exercise the ACTUAL standing-cell and moving-rubble drawing with
     artificial chunks that straddle all four screen edges. Both render
     variants must hash to precisely identical stereo+bottom bytes. */
  {
    memset(world.chunks,0,sizeof world.chunks);
    MxChunk *ch=&world.chunks[0];
    ch->active=1;ch->count=24;
    ch->x=R(77);ch->y=R(40);ch->rad=R(95); /* bound the synthetic cells */
    for(int k=0;k<24;k++){
      MxCell *a=&ch->cells[k];a->dead=0;a->m=(k&1)?MX_STONE:MX_WOOD;
      a->wx=R((k*13)%157);a->wy=R((k*11)%79);
      if(k%5==0){a->m=MX_TNT;a->fuse=(uint8_t)(k&1?8:24);}
    }
    /* Completely remote rubble plus a chunk crossing the screen edge. */
    MxChunk *far=&world.chunks[1];
    far->active=1;far->count=3;far->x=R(400);far->y=R(300);far->rad=R(5);
    for(int k=0;k<3;k++){
      far->cells[k].m=MX_STONE;far->cells[k].wx=R(398+k);far->cells[k].wy=R(300+k);
    }
    MxChunk *edge=&world.chunks[2];
    edge->active=1;edge->count=3;edge->x=R(15);edge->y=R(18);edge->rad=R(18);
    for(int k=0;k<3;k++){
      edge->cells[k].m=MX_WOOD;edge->cells[k].wx=R(3+k*12);edge->cells[k].wy=R(18);
    }
    View vc={&top,4,120,50,45,18};
    View vr={&top,4,122,50,45,18};
    View vb={&bot,4,70,35,45,18};
    for(int sample=0;sample<3;sample++){
      g_dim=sample==0?1.0f:sample==1?0.7f:0.93f;
      ch->cells[sample].wx=R(45);ch->cells[sample].wy=R(18);
      memset(fb_top,0,sizeof fb_top);memset(fb_bot,0,sizeof fb_bot);
      top.fb=fb_top[0];draw_cells(&vc);
      top.fb=fb_top[1];draw_cells(&vr);
      top.fb=fb_top[0];draw_cells(&vb);
      printf("N3_FAST_RUBBLE sample=%d left=%08x right=%08x bottom=%08x\n",
             sample,n3_hash(fb_top[0],sizeof fb_top[0]),
             n3_hash(fb_top[1],sizeof fb_top[1]),
             n3_hash(fb_bot,sizeof fb_bot));
    }
  }
  return fails ? 1 : 0;
}
/* Verify a detached 3DS wall fragment retains its existing damage
   texture rather than snapping back to a pristine masonry sprite. */
static int n3_rubble_damage_probe(void){
  gfx_init();g_dim=1.0f;
  top.fb=fb_top[0];top.w=400;top.h=240;
  memset(world.grid,0,sizeof world.grid);
  memset(world.chunks,0,sizeof world.chunks);
  MxChunk *ch=&world.chunks[0];
  ch->active=1;ch->count=1;ch->x=R(40);ch->y=R(25);ch->rad=R(2);
  MxCell *a=&ch->cells[0];
  a->m=MX_WOOD;a->wx=ch->x;a->wy=ch->y;
  View view={&top,4,20,5,0,0};
  memset(fb_top[0],0,sizeof fb_top[0]);
  a->h=R(mx_material_hp(MX_WOOD));
  draw_cells(&view);
  unsigned intact=n3_hash(fb_top[0],sizeof fb_top[0]);
  memset(fb_top[0],0,sizeof fb_top[0]);
  a->h=R(1);
  draw_cells(&view);
  unsigned cracked=n3_hash(fb_top[0],sizeof fb_top[0]);
  if(intact==cracked){fputs("FAIL: 3DS damaged rubble reuses pristine texture\n",stderr);return 1;}
  printf("N3_RUBBLE_DAMAGE_PASS intact=%08x damaged=%08x\n",intact,cracked);
  return 0;
}
#ifdef MX_N3DS_PARTICLE_BENCH
static int n3_particle_bounds_probe(void){
  gfx_init();top.fb=fb_top[0];top.w=400;top.h=240;
  memset(parts,0,sizeof parts);memset(pops,0,sizeof pops);part_high_water=0;
#if MX_N3DS_PARTICLE_HINT
  part_free_hint=0;
#endif
  for(int k=0;k<8;k++)spawn_k(20.f+k,15.f,.1f,0.f,14,RGB(206,165,120),0);
  if(part_high_water!=8){fputs("FAIL: 3DS highwater allocation\n",stderr);return 1;}
  for(int k=5;k<8;k++)parts[k].life=1;
  tick_parts();
  if(part_high_water!=5){fputs("FAIL: 3DS highwater tail expiry\n",stderr);return 1;}
  spawn_k(27.f,16.f,.1f,0.f,14,RGB(206,165,120),0);
  if(part_high_water!=6){fputs("FAIL: 3DS highwater reuse\n",stderr);return 1;}
  View v={&top,3,50,22,30,10};
  memset(fb_top[0],0,sizeof fb_top[0]);
  draw_parts(&v);
  printf("N3_PARTICLE_BOUNDS_HASH %08x\n",n3_hash(fb_top[0],sizeof fb_top[0]));
  printf("N3_PARTICLE_BOUNDS_SCANNED %d\n",MX_N3DS_PARTICLE_BOUNDS?part_high_water:NP);
  return 0;
}
/* Exercise the real sprite painter on both stereoscopic top-eye projections
 * and on the bottom screen, including deliberately offscreen effects. */
static int n3_particle_view_probe(void){
  gfx_init();top.fb=fb_top[0];top.w=400;top.h=240;
  bot.fb=fb_bot;bot.w=320;bot.h=240;
  memset(parts,0,sizeof parts);
  part_high_water=NP; /* generated positions are written without spawn_k() */
  for(int i=0;i<NP;i++){
    Part *p=&parts[i];
    p->x=(float)((i*37)%210)-42.0f;
    p->y=(float)((i*47)%130)-29.0f;
    p->life=15+(i%8);p->kind=i%3;p->c=RGB(150+(i&31),100+(i&63),135+(i&47));
  }
  View vt={&top,3,120,60,45,18},vr={&top,3,124,60,45,18},vb={&bot,4,70,35,45,18};
  memset(fb_top,0,sizeof fb_top);memset(fb_bot,0,sizeof fb_bot);
  n3_particles_rasterized=0;
  draw_parts(&vt);top.fb=fb_top[1];draw_parts(&vr);draw_parts(&vb);
  printf("N3_PARTICLE_VIEW_HASH %08x %08x %08x\n",
         n3_hash(fb_top[0],sizeof fb_top[0]),n3_hash(fb_top[1],sizeof fb_top[1]),
         n3_hash(fb_bot,sizeof fb_bot));
  printf("N3_PARTICLE_VIEW_RASTERIZED %u\n",n3_particles_rasterized);
  return 0;
}
#endif
/* Art-quality check on the REAL renderer, not pre-rendered mockups.
   Verify all 142 human/Wolfman frames retain their silhouette as the
   torso turns, and that a 4-tap rotation actually blends fine outlines
   against the scene (rather than chopping hair/fingers from the cutout). */
static int n3_sprite_volume_probe(void){
  const u32 bg=RGB(7,34,61);
  top.fb=fb_top[0];top.w=400;top.h=240;
  apply_outfit(0);
  /* Exercise the production walking renderer, not only standalone sprites.
     With vx=0 the grounded and airborne frames are identical except for the
     deliberately anchored foot shadow. Test each stereo eye projection. */
  MxMan prior=world.man;
  world.man.mode=MAN_WALK;world.man.walked=1;world.man.face=1;
  world.man.x=R(60);world.man.y=R(40);world.man.vx=0;
  world.man.gait=0;world.man.pT=0;world.man.hurtCd=0;
  for(int eye=0;eye<2;eye++){
    View walkview={&top,4,20+eye*2,5,0,0};
    world.man.gr=1;
    rect(&top,0,0,400,240,bg);draw_man(&walkview);
    unsigned contact=n3_hash(top.fb,(size_t)top.w*top.h*3);
    world.man.gr=0;
    rect(&top,0,0,400,240,bg);draw_man(&walkview);
    unsigned airborne=n3_hash(top.fb,(size_t)top.w*top.h*3);
    if(contact==airborne){
      fprintf(stderr,"FAIL: 3DS walking contact shadow invisible in eye %d\n",eye);
      return 1;
    }
    world.man.gr=1;world.man.pT=R(0.1);
    rect(&top,0,0,400,240,bg);draw_man(&walkview);
    unsigned punch=n3_hash(top.fb,(size_t)top.w*top.h*3);
    if(punch==contact){
      fprintf(stderr,"FAIL: 3DS punch animation invisible in eye %d\n",eye);
      return 1;
    }
    printf("N3_WALK_IMPACT eye=%d ground=%08x air=%08x punch=%08x\n",
           eye,contact,airborne,punch);
    world.man.pT=0;
  }
  world.man=prior;
  u32 original=man_tone[0][5],shadow=man_tone[2][5];
  if(original==shadow){puts("FAIL: 3DS contour palette lacks shaded side");return 1;}
  apply_outfit(3);
  if(original==man_tone[0][5]){
    puts("FAIL: 3DS contour colors do not follow the selected outfit");return 1;
  }
  apply_outfit(0);
  unsigned long long occupancy=1469598103934665603ull;
  unsigned filled=0,soft=0,lit=0;
  unsigned long long rotated_hash=1469598103934665603ull;
  for(int fr=0;fr<MSF_COUNT;fr++)for(int face=-1;face<=1;face+=2){
    rect(&top,0,0,400,240,bg);
    blit_frame(&top,fr,200,120,4,face);
    for(int y=30;y<211;y++)for(int x=120;x<281;x++){
      u8 *p=top.fb+(x*top.h+(top.h-1-y))*3;
      u32 pixel=RGB(p[2],p[1],p[0]);
      unsigned active=pixel!=bg;filled+=active;
      occupancy^=active;occupancy*=1099511628211ull;
      if(active){
        int matchesBase=0;
        for(int i=0;i<MS_NPAL;i++)if(pixel==man_tone[0][i]){matchesBase=1;break;}
        if(!matchesBase)lit++;
      }
    }
  }
  if(!filled){puts("FAIL: 3DS original and Wolfman poses lost their bodies");return 1;}
#if MX_N3DS_SPRITE_VOLUME
  if(!lit){puts("FAIL: 3DS volume normals never shade sprite contours");return 1;}
#else
  if(lit){puts("FAIL: 3DS reference sprite used extra contour colors");return 1;}
#endif
  for(int face=-1;face<=1;face+=2)
  for(int k=0;k<8;k++){
    rect(&top,0,0,400,240,bg);
    blit_frame_rot(&top,MSF_SPIN_6,200,120,3,face,(k+1)*.27f);
    for(int y=44;y<197;y++)for(int x=144;x<257;x++){
      u8 *p=top.fb+(x*top.h+(top.h-1-y))*3;
      u32 pixel=RGB(p[2],p[1],p[0]);
      rotated_hash^=pixel;rotated_hash*=1099511628211ull;
      if(pixel==bg)continue;
      int full=0;
      for(int s=0;s<3;s++)for(int i=0;i<MS_NPAL;i++)
        if(pixel==man_tone[s][i])full=1;
      if(!full)soft++;
    }
  }
#if MX_N3DS_ROT_COVERAGE
  if(!soft){puts("FAIL: 3DS rotated outline lacks blended subpixel edges");return 1;}
#endif
  printf("N3_SPRITE_OCCUPANCY %016llx pixels=%u\n",occupancy,filled);
  printf("N3_SPRITE_CONTOURS shaded=%u blended_rotated=%u\n",lit,soft);
  printf("N3_SPRITE_ROT_HASH %016llx\n",rotated_hash);
#ifdef MX_N3DS_ROT_WORK_COUNT
  printf("N3_ROT_WORK candidate=%u sampled=%u\n",man_rot_candidate_pixels,man_rot_sampled_pixels);
#endif
  return 0;
}
/* The same real four-tap renderer with its tight bounds disabled/enabled.
   Screens cover both 3DS software framebuffers, left/right facing, human
   and Wolfman, thin/wide silhouettes, rotations and screen-edge clipping.
   The EXACT same background and sprite colors must survive the shortcut. */
#ifdef MX_N3DS_ROT_WORK_COUNT
static int n3_rot_tight_bounds_probe(void){
  static const int poses[]={MSF_IDLE_A,MSF_FLY_A,MSF_DIVE,
                            MSF_SPIN_0,MSF_SPIN_6,MSF_SPIN_12,MSF_HOWL};
  static const float angles[]={-.83f,0.f,.27f,.69f,1.5707963f,
                                2.21f,3.1415927f,5.35f};
  unsigned long long digest=1469598103934665603ull;
  unsigned cases=0;
  man_rot_candidate_pixels=man_rot_sampled_pixels=0;
  man_rot_floor_calls=man_rot_opaque_pixels=0;
  for(int viewport=0;viewport<2;viewport++){
    Scr *screen=viewport?&bot:&top;
    screen->fb=viewport?fb_bot:fb_top[0];
    screen->w=viewport?320:400;screen->h=240;
    for(int fur=0;fur<2;fur++){
      apply_outfit(fur?12:0);
      for(unsigned fi=0;fi<sizeof poses/sizeof poses[0];fi++)
      for(int facing=-1;facing<=1;facing+=2)
      for(unsigned ai=0;ai<sizeof angles/sizeof angles[0];ai++)
      for(int pos=0;pos<3;pos++){
        int cx=pos==0?screen->w/2:pos==1?7:screen->w-8;
        int cy=pos==0?screen->h/2:pos==1?12:screen->h-12;
        memset(screen->fb,41,(size_t)screen->w*screen->h*3);
        blit_frame_rot(screen,poses[fi],cx,cy,viewport?4:3,facing,angles[ai]);
        unsigned h=n3_hash(screen->fb,(size_t)screen->w*screen->h*3);
        digest^=h;digest*=1099511628211ull;
        cases++;
      }
    }
  }
  if(!man_rot_sampled_pixels || man_rot_candidate_pixels<man_rot_sampled_pixels){
    fputs("FAIL: 3DS rotated sprite coverage work counters invalid\n",stderr);
    return 1;
  }
  printf("N3_ROT_TIGHT_HASH %016llx cases=%u\n",digest,cases);
  printf("N3_ROT_TIGHT_WORK candidate=%u sampled=%u\n",
         man_rot_candidate_pixels,man_rot_sampled_pixels);
  printf("N3_ROT_SAMPLER_WORK floors=%u opaque=%u\n",
         man_rot_floor_calls,man_rot_opaque_pixels);
  return 0;
}
#endif
/* Exercise the actual 3DS inflation rendering, not a constructed
   screenshot. The portrait/head pixels must stay unchanged, pressure
   work must stay inside a bounded torso, and the Wolfman must use fur. */
static int n3_pressure_probe(void){
  static u8 before[400*240*3],guard[400*240*3+64];
  top.fb=fb_top[0];top.w=400;top.h=240;
  apply_outfit(0);
  int olddrag=dragging;MxMan oldman=world.man;
  dragging=1;memset(&world.man,0,sizeof world.man);
  world.man.mode=MAN_AIM;world.man.x=R(25);world.man.y=R(25);
  world.man.face=1;world.man.inf=0;frame=0;
  View v={&top,4,60,20,0,0};
  const int cx=VX(&v,25),cy=VY(&v,25);
  const u32 bg=RGB(9,29,47);
  rect(&top,0,0,400,240,bg);draw_man(&v);
  memcpy(before,top.fb,sizeof before);
  world.man.inf=R(1);
  rect(&top,0,0,400,240,bg);draw_man(&v);
  int diff=0,outside=0,shadow=0,skin=0,highlight=0;
  for(int x=0;x<400;x++)for(int y=0;y<240;y++){
    int n=(x*240+239-y)*3;
    const u8 *p=top.fb+n,*q=before+n;
    if(p[0]==q[0]&&p[1]==q[1]&&p[2]==q[2])continue;
    diff++;
    if(x<cx-28||x>cx+28||y<cy-12||y>cy+34)outside++;
    u32 c=(u32)p[2]<<16|(u32)p[1]<<8|p[0];
    shadow+=(c==man_tone[0][2]);
    skin+=(c==man_tone[0][1]);
    highlight+=(c==man_tone[0][3]);
  }
  if(diff<90||outside||!shadow||!skin||!highlight){
    fprintf(stderr,"FAIL: 3DS pressure detail diff=%d outside=%d shadow=%d skin=%d light=%d\n",
            diff,outside,shadow,skin,highlight);
    return 1;
  }
  apply_outfit(12); /* Grey Wolfman fur has a different live palette. */
  rect(&top,0,0,400,240,bg);draw_man(&v);
  int fur=0;
  for(int x=cx-24;x<=cx+24;x++)for(int y=cy-12;y<=cy+34;y++){
    u32 c=topix(0,x,y);
    fur+=(c==man_tone[0][1]);
  }
  if(!man_fur||!fur){
    fputs("FAIL: 3DS Wolfman pressure uses old human skin\n",stderr);
    return 1;
  }
  /* Clip the same production oval at all four corners into guard bytes. */
  memset(guard,0xA5,sizeof guard);
  top.fb=guard+32;
  for(int k=0;k<4;k++)
    oval(&top,(k&1)?399:0,(k&2)?239:0,24,19,RGB(235,186,139));
  for(int k=0;k<32;k++)if(guard[k]!=0xA5||
      guard[32+400*240*3+k]!=0xA5){
    fputs("FAIL: 3DS inflation oval scribbled past the framebuffer\n",stderr);
    return 1;
  }
  top.fb=fb_top[0];dragging=olddrag;world.man=oldman;apply_outfit(0);
  printf("N3_PRESSURE_PASS changed=%d bounded_head=1 skin_layers=1 wolf_fur=%d clipping=1\n",
         diff,fur);
  return 0;
}
static int n3_cel_probe(void){
  mx_meta_init(&stats);mx_options_default(&console_opt);apply_outfit(0);
  unsigned char classic[MS_NPAL][3];memcpy(classic,man_pal,sizeof classic);
  console_opt.art_style=1;apply_outfit(0);
  if(cel_active||memcmp(classic,man_pal,sizeof classic)){puts("FAIL locked 3DS art changed palette");return 1;}
  for(int i=0;i<MX_STORY_LEVELS;i++)stats.stars[i]=1;
  apply_outfit(0);tile_ready=0;tile_build(4);
  if(!cel_active||!memcmp(classic,man_pal,sizeof classic)){puts("FAIL 3DS cel palette unchanged");return 1;}
#if MX_CEL_INDEXED_AVAILABLE
  for(int i=0;i<MSF_COUNT;i++)
    if(mx_man_frame(i,cel_active)!=&MC_FRAMES[i]){puts("FAIL 3DS live alternate geometry");return 1;}
#endif
  TileBgr painted=tiles4[MX_WOOD][0][0].bgr[0];
  console_opt.art_style=0;apply_outfit(0);tile_ready=0;tile_build(4);
  if(cel_active||memcmp(classic,man_pal,sizeof classic)||!memcmp(&painted,tiles4[MX_WOOD][0][0].bgr,sizeof painted)){puts("FAIL 3DS cel tile or classic palette restoration");return 1;}
#if MX_CEL_INDEXED_AVAILABLE
  if(mx_man_frame(MSF_IDLE_A,cel_active)!=&MS_FRAMES[MSF_IDLE_A]){puts("FAIL 3DS classic geometry");return 1;}
  puts("N3_LIVE_CEL_ATLAS_PASS");
#endif
  puts("N3_GOLDEN_CELS_PASS locked, character, tiles, restoration");return 0;
}
/* Compare the opaque run cache and the original full layer over a
   changing backdrop. Glass must still show the pixels behind it. */
static int n3_wall_probe(void){
  static u8 expected[400*240*3];
  const int levels[]={0,39,59,119,639,1109,1586};
  unsigned checked=0,hits=0;
  mx_meta_init(&stats);mx_options_default(&console_opt);
  for(unsigned level=0;level<sizeof levels/sizeof *levels;level++){
    load_level(levels[level]);
    for(int t=0;t<220;t++){
      if(t==6){world.banner=0;mx_set_pull(&world,R(-9),R(5));mx_release(&world);}
      if(t==128){cel_active=!cel_active;tile_ready=0;}
      if(t==165)mx_set_wobble(&world,0);
      if(t==175)mx_set_wobble(&world,1);
      mx_update(&world,R(1.0/60.0));
      for(int screen=0;screen<2;screen++){
        Scr *s=screen?&bot:&top;
        *s=(Scr){screen?fb_bot:fb_top[0],screen?320:400,240};
        View v={s,screen?4:3,screen?0:20,screen?0:28,screen?-24.0f:0,0};
        Scr ref={expected,s->w,240};
        View copy=v;copy.s=&ref;
        size_t bytes=(size_t)s->w*240*3;
        memset(s->fb,3+t,bytes);memset(expected,3+t,bytes);
        draw_rooms(&copy);draw_facades(&copy);draw_cells(&copy);
        if(draw_walls(&v)){
          if(!memcmp(s->fb,expected,bytes)){hits++;}
          else {
            for(unsigned i=0;i<bytes;i++)if(s->fb[i]!=expected[i]){
              fprintf(stderr,"WALL_MISMATCH level=%d t=%d screen=%d x=%d y=%d actual=%d expected=%d\n",
                      levels[level],t,screen,i/720,239-(i/3)%240,s->fb[i],expected[i]);
              break;
            }
            return 1;
          }
        }
        checked++;
      }
    }
  }
  printf("N3_WALL_PASS cached=%u total=%u\n",hits,checked);
  return hits<400;
}

static int n3_sky_probe(void){
  static u8 expected[400*240*3];
  static const int levels[]={0,39,59,1109};
  static const int horizons[]={193,194,208,240};
  static const float pan[]={0,0,26,55,990,-240,12,12,0};
  int checked=0;
  for(int scene=0;scene<48;scene++){
    world.level=levels[scene%4];
    world.district=scene%MX_MOUNTAIN_STAGES;
    cel_active=(scene/4)&1;
    g_sl=(scene%3)*0.5f;
    for(int tick=0;tick<9;tick++){
      frame=scene*47+tick*17;
      g_pan=pan[tick];
      for(int eye=0;eye<3;eye++){
        g_sgn=eye==0?-1:1;
        Scr *s=eye==2?&bot:&top;
        *s=(Scr){eye==2?fb_bot:fb_top[eye],eye==2?320:400,240};
        int p=eye==2?4:3;
        int gy=horizons[(scene/3)%4];
        View v={s,p,scene%17-8,gy-60*p,eye!=2?0.0f:scene%5?-24.0f:2.5f,0};
        Scr ref={expected,s->w,240};
        View copy=v;copy.s=&ref;
        paint_sky(&copy,1);
        draw_sky(&v);
        if(memcmp(expected,s->fb,(size_t)s->w*240*3)){
          fprintf(stderr,"SKY_MISMATCH scene=%d tick=%d eye=%d\n",scene,tick,eye);
          return 1;
        }
        checked++;
      }
    }
  }
  printf("N3_SKY_PASS images=%d\n",checked);
  return 0;
}

/* Isolate the rectangle optimization in otherwise identical builds.
   Capture real stereo and lower-screen scenes, intact and damaged. */
static int n3_rect_scene_probe(void){
  static const int levels[]={0,9,39,59};
  static const float cameras[][2]={{0,0},{20.25f,4.5f},{63.75f,16.5f}};
  unsigned scenes=0;
  gfx_init();mx_meta_init(&stats);mx_options_default(&console_opt);apply_outfit(0);
  for(unsigned l=0;l<sizeof levels/sizeof *levels;l++)for(int damage=0;damage<2;damage++){
    load_level(levels[l]);g_dim=1.0f;g_pan=0;frame=240;
    if(damage){
      world.paper_torn=1;
      for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
        int i=y*MX_COLS+x;
        if(world.paper[i]&&(x*3+y*7)%11==0)world.paper[i]=0;
        if(world.grid[i]&&(x*7+y*13)%9==0)world.grid[i]=0;
      }
    }
    for(unsigned cam=0;cam<sizeof cameras/sizeof *cameras;cam++){
      memset(fb_top,0x75,sizeof fb_top);memset(fb_bot,0x75,sizeof fb_bot);
      for(int eye=0;eye<2;eye++){
        top=(Scr){fb_top[eye],400,240};
        View v={&top,3,20,28,cameras[cam][0],cameras[cam][1]};
        draw_world_3d(&v,eye?1:-1,1.0f);draw_hud(&v);
      }
      bot=(Scr){fb_bot,320,240};
      View b={&bot,4,0,0,cameras[cam][0],cameras[cam][1]};
      draw_world(&b);
      printf("N3_RECT_SCENE level=%d damage=%d camera=%u left=%08x right=%08x bottom=%08x\n",
             levels[l]+1,damage,cam,n3_hash(fb_top[0],sizeof fb_top[0]),
             n3_hash(fb_top[1],sizeof fb_top[1]),n3_hash(fb_bot,sizeof fb_bot));
      scenes++;
    }
  }
  printf("N3_RECT_SCENES_PASS scenes=%u images=%u\n",scenes,scenes*3);
  return 0;
}
int main(int argc, char **argv){
#ifdef MX_NATIVE_POLISH_WORK
  if(getenv("MX_NATIVE_REPLAY_PROBE"))return native_replay_probe();
#endif
  if(getenv("N3DS_WALL_PROBE"))return n3_wall_probe();
  if(getenv("N3DS_RECT_SCENE_PROBE")){
    if(n3_sky_probe()||n3_rect_scene_probe())return 1;
    return n3_wall_probe();
  }
#ifdef MX_NATIVE_POLISH_WORK
  if(getenv("N3DS_NATIVE_TILE_WORK_PROBE"))return n3_tile_work_probe();
  if(getenv("N3DS_NATIVE_TILE_SCENE_PROBE"))return n3_tile_scene_probe();
  if(getenv("N3DS_NATIVE_WOBBLE_PROBE"))return n3_wobble_edge_probe();
#endif
  if(getenv("N3DS_CEL_PROBE"))return n3_cel_probe();
  if(getenv("N3DS_PRESSURE_PROBE"))return n3_pressure_probe();
  if(getenv("N3DS_TILE_CLIP_PROBE"))return n3_tile_clip_probe();
#ifdef MX_N3DS_ROT_WORK_COUNT
  if(getenv("N3DS_ROT_TIGHT_PROBE"))return n3_rot_tight_bounds_probe();
#endif
  if(getenv("N3DS_SPRITE_VOLUME_PROBE"))return n3_sprite_volume_probe();
#ifdef MX_N3DS_PARTICLE_BENCH
  if(getenv("N3DS_PARTICLE_BOUNDS_PROBE"))return n3_particle_bounds_probe();
  if(getenv("N3DS_PARTICLE_VIEW_PROBE"))return n3_particle_view_probe();
#endif
  if(getenv("N3DS_RUBBLE_DAMAGE_PROBE"))return n3_rubble_damage_probe();
  if(getenv("N3DS_FASTPATH_PROBE"))return n3_fastpath_probe();
  if(argc > 1) OUT = argv[1];
  g_slider = argc > 2 ? (float)atof(argv[2]) : 0.f;
  n3ds_main();
  return fails ? 1 : 0;
}
