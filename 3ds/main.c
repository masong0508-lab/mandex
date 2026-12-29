/*
 * MANDEX - Nintendo 3DS front-end (devkitARM + libctru, no citro2d/citro3d).
 *
 * Everything is drawn in software straight into the two framebuffers (BGR8, column-major).
 *   TOP    400x240 : the whole level at 3 px per voxel (360x180), HUD above and below it.
 *   BOTTOM 320x240 : the sling, 4 px per voxel.  Touch = drag the man back, lift to fling.  Tap while flying = belly flop.
 * Game logic is the shared core (../core) in float mode (do not define MX_FIXED here).
 *
 *   touch  : aim / fling / belly flop         A or B : belly flop in flight, next level / retry on the end panel
 *   D-pad  : moves the man in the sling, A flings          L/R or left/right : level select on the title
 *   SELECT : restart   START : quit
 */
#include <3ds.h>
#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <math.h>
#include "mx.h"
#include "mx_swing.h"
#include "mx_walk_latch.h"
#include "mx_tile_rows.h"
#include "mx_tool_feedback.h"
#include "mx_objective.h"
#include "mx_result_controls.h"
#include "mx_fps_meter.h"
#include "mx_frame_clock.h"
#include "intro.h"
#include "sfx.h"
#include "mx_snd.h"
extern u16 gfx_pal[256]; void gfx_init(void);      /* ds/source/gfx.c (built with -DMX_FIXED as its own unit; only the palette is used here) */
#include "mx_meta.h"
#include "mx_replay_bind.h"
#include "mx_trial_nav.h"
#include "mx_contract_card.h"
#include "mx_options_menu.h"
static MxOptions console_opt;
static MxOptMenu opt_menu;
static int opt_open, was_aim;
#include "mx_save_journal.h"
#include <sys/stat.h>
#include "mx_cel_atlas.h"                                /* the same pixel-art man as the DS and Dreamcast ports (generated from the web game) */
#include "manidle.h"                                /* his idle gags, victory dance */
#include "mx_result_frames.h"

static MxResultControls results;
static MxWorld world;
enum { ST_TITLE, ST_PLAY, ST_PAUSE, ST_INTRO };
static float g_dim = 1.0f;                      /* 1 = normal; <1 draws the dark back layer that gives blocks thickness in 3D */
#ifdef MX_TEST_NO_CUTSCENES
static int intro_seen = 1, wolf_seen = 1, end_seen = 6, intro_level;   /* host scripts that press A on the title and expect level 1 at once */
#else
static int intro_seen, wolf_seen, end_seen, intro_level;
#endif       /* the cutscenes (shared with the DS: ds/source/intro.c) play once per power-on */
static u8 ic_top[256 * 192], ic_bot[256 * 192];       /* the cutscene is drawn into two 256x192 palette buffers, then scaled up to the 3DS screens */
/* Sound: every effect is synthesised once at start (core/mx_snd.c, the DS's own effect table) into linear memory and played on the DSP's
   8 channels round-robin.  Without the DSP firmware (dspfirm.cdc) ndspInit fails and the game is simply silent. */
static short *snd_buf[SFX_COUNT]; static int snd_len[SFX_COUNT], snd_ok, snd_cool[SFX_COUNT], snd_next;
static ndspWaveBuf snd_wb[8], mus_wb; static int snd_err;
static short *mus_buf; static int mus_n, mus_playing, mus_pref = 1;                /* the theme: a pre-rendered 12.8 s loop (core/mx_snd.c) */        /* snd_err: the ndspInit result (0 = ok), shown on the title so a silent run explains itself */
static void sound_init(void){
  if((snd_err = (int)ndspInit()) != 0) return;
  ndspSetOutputMode(NDSP_OUTPUT_STEREO);
  /* Render once, directly to the DSP-visible allocation. This reclaims the
     permanently reserved ~47 KiB max-effect PCM scratch array and removes
     the copy at startup; effects retain exactly the same samples. */
  for(int i = 0; i < SFX_COUNT; i++){
    int n = mx_snd_sample_count(i);
    if(n <= 0){ snd_err = -3; break; }
    snd_buf[i] = (short *)linearAlloc((size_t)n * sizeof(short));
    if(!snd_buf[i]){ snd_err = -2; break; }
    if(mx_snd_render(i, snd_buf[i], n) != n){ snd_err = -3; break; }
    snd_len[i] = n; DSP_FlushDataCache(snd_buf[i], (uint32_t)(n * sizeof(short)));
  }
  if(snd_err){
    /* No partially loaded PCM allocations if linear memory runs out.
       The game remains playable without sound, as before. */
    for(int i = 0; i < SFX_COUNT; i++){
      if(snd_buf[i]){ linearFree(snd_buf[i]); snd_buf[i] = NULL; }
      snd_len[i] = 0;
    }
    ndspExit();
    return;
  }
  for(int c = 0; c < 8; c++){
    float mix[12] = { 0 }; mix[0] = mix[1] = 0.45f;
    ndspChnReset(c); ndspChnSetInterp(c, NDSP_INTERP_LINEAR); ndspChnSetRate(c, (float)MX_SND_RATE); ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16); ndspChnSetMix(c, mix);
  }
  snd_ok = 1;
  /* Render the theme directly into its DSP-visible buffer.  This removes
     the former full-size malloc() scratch copy and one memory-bandwidth pass. */
  { mus_buf = (short *)linearAlloc(MX_MUS_SAMPLES * 2);
    if(mus_buf){ int n = mx_music_render(mus_buf, MX_MUS_SAMPLES);
      if(n){ DSP_FlushDataCache(mus_buf, n * 2); mus_n = n; float mix[12] = { 0 }; mix[0] = mix[1] = 0.32f;
        ndspChnReset(7); ndspChnSetInterp(7, NDSP_INTERP_LINEAR); ndspChnSetRate(7, (float)MX_SND_RATE); ndspChnSetFormat(7, NDSP_FORMAT_MONO_PCM16); ndspChnSetMix(7, mix); } } }
}
static void music_update(int want){                       /* the theme loops on DSP channel 7 while a level is being played */
  if(!snd_ok || !mus_n || want == mus_playing) return;
  mus_playing = want;
  ndspChnWaveBufClear(7);
  if(want){ memset(&mus_wb, 0, sizeof mus_wb); mus_wb.data_vaddr = mus_buf; mus_wb.nsamples = mus_n; mus_wb.looping = true; ndspChnWaveBufAdd(7, &mus_wb); }
}
static void sound_tick(void){ for(int i = 0; i < SFX_COUNT; i++) if(snd_cool[i] > 0) snd_cool[i]--; }
void sfx_play(int id, int pan){
  if(console_opt.sfx_off || !snd_ok || id < 0 || id >= SFX_COUNT || snd_cool[id] > 0) return;
  snd_cool[id] = mx_snd_cooldown(id);
  int c = snd_next++ % 7;
  float mix[12] = { 0 }; mix[0] = 0.45f * (127 - pan) / 64.0f; mix[1] = 0.45f * pan / 64.0f; if(mix[0] > 0.6f) mix[0] = 0.6f; if(mix[1] > 0.6f) mix[1] = 0.6f;
  ndspChnWaveBufClear(c); ndspChnSetMix(c, mix);
  memset(&snd_wb[c], 0, sizeof snd_wb[c]); snd_wb[c].data_vaddr = snd_buf[id]; snd_wb[c].nsamples = snd_len[id];
  ndspChnWaveBufAdd(c, &snd_wb[c]);
}
static int app = ST_TITLE, sel = 0, frame, dragging, pad_used;
static int cells0, hud_wrecked, hud_sample = -1;
static int valve_equipped; /* explicitly selected on the touchscreen, hidden on level start */
static float pad_dx, pad_dy;
static int new_best;                                     /* this win beat the level's old best score */
static uint32_t prev_best;                              /* best[level] just before the win was recorded */
static MxStats stats;                                   /* session achievements / outfits (no save on the 3DS yet) */
static int man_fur;                                    /* the Wolfman outfit: flying frames get the wolf head */
static unsigned char man_pal[MS_NPAL][3];              /* the man's palette, re-tinted for the worn outfit (boxers, towel, skin or the Wolfman's fur) */
/* 3 tiny cached tonal variants, not new sprite sheets or framebuffers.
   The silhouette stays connected while its front/side/rear lighting changes. */
#ifndef MX_N3DS_SPRITE_VOLUME
#define MX_N3DS_SPRITE_VOLUME 1
#endif
static u32 man_tone[3][MS_NPAL];   /* regular, warm-facing edge, cool trailing edge */
static int man_tone_ready; /* standalone sprite host tools may draw before game init */
static int cel_active;
/* This cache is initialized before the later software rasterizer's RGB macro
   is declared. Keep the packer local and byte-order-identical. */
static inline u32 man_rgb(int r,int g,int b){
  return ((u32)r<<16)|((u32)g<<8)|(u32)b;
}
static void man_tone_prepare(void){
  for(int i=0;i<MS_NPAL;i++){
    int r=man_pal[i][0],g=man_pal[i][1],b=man_pal[i][2];
    man_tone[0][i]=man_rgb(r,g,b);
    if(i==0){man_tone[1][i]=man_tone[2][i]=man_tone[0][i];continue;} /* retain the dark ink outline */
    man_tone[1][i]=man_rgb(r+(255-r)/9,g+(255-g)/11,b+(255-b)/13);
    man_tone[2][i]=man_rgb(r*4/5,g*4/5,b*17/20);
  }
  man_tone_ready=1;
}
static void apply_outfit(int o){
  static const int idx[6] = { 5, 6, 7, 13, 14, 15 };
  uint8_t sh[6][3], sk[4][3]; mx_outfit_shades(o, sh); man_fur = mx_outfit_skin(o, sk);
  memcpy(man_pal, MS_PAL, sizeof man_pal);
  for(int k = 0; k < 6; k++) for(int c = 0; c < 3; c++) man_pal[idx[k]][c] = sh[k][c];
  for(int k = 0; k < 4; k++) for(int c = 0; c < 3; c++) man_pal[1 + k][c] = sk[k][c];
  cel_active=mx_art_active(&stats,&console_opt);
  if(cel_active)for(int k=0;k<MS_NPAL;k++)mx_art_color(man_pal[k]);
  man_tone_prepare(); /* update the exact worn outfit's highlights once, not every frame */
}
static int outfit_sel, toast_id = -1, toast_q[6], toast_nq, toast_t;
static int nofight;                       /* title option, restored from save */

/* 3DS SD-card progress: two alternating CRC-checked files.  No writes
   during gameplay frames; only on wins/losses or when title options change.
   A torn write cannot destroy the previous valid slot.  Host graphics
   harnesses define MX_N3DS_NO_SAVE; real libctru builds use the SD card. */
#ifndef MX_N3DS_NO_SAVE
#define MX_N3DS_NO_SAVE 0
#endif
#if defined(__3DS__) && !MX_N3DS_NO_SAVE
static const char *const n3_save_paths[2] = {
  "sdmc:/3ds/mandex/progress-a.sav", "sdmc:/3ds/mandex/progress-b.sav"
};
static uint32_t n3_save_generation;
static int n3_save_slot = -1, n3_save_status;
static uint8_t n3_saved_payload[MX_SAVE_MAX];
static int n3_saved_len;
static void n3_save_load(void){
  uint8_t buf[MX_JOURNAL_MAX + 1];
  for(int i = 0; i < 2; i++){
    FILE *fp = fopen(n3_save_paths[i], "rb");
    if(!fp) continue;
    size_t n = fread(buf, 1, sizeof buf, fp);
    fclose(fp);
    if(n > MX_JOURNAL_MAX) continue;               /* includes extra bytes */
    MxStats trial; mx_meta_init(&trial);
    int o = 0; MxOptions opt; uint32_t generation = 0;
    if(!mx_journal_unpack(&trial, &o, &opt, &generation, buf, (int)n)) continue;
    if(n3_save_slot >= 0 && !mx_journal_newer(generation, n3_save_generation)) continue;
    n3_save_slot = i; n3_save_generation = generation;
    stats = trial; outfit_sel = o; console_opt=opt; nofight=opt.nofight; mus_pref=!opt.music_off;
    n3_save_status = 1;
  }
  if(n3_save_slot >= 0){
    MxOptions opt=console_opt; opt.nofight=(uint8_t)nofight; opt.music_off=!mus_pref;
    n3_saved_len = mx_meta_pack_opt(&stats, outfit_sel, &opt,
                                   n3_saved_payload, sizeof n3_saved_payload);
  }
}
static void n3_save_sync(void){
  if(replay.playing)return;
  uint8_t payload[MX_SAVE_MAX], record[MX_JOURNAL_MAX];
  MxOptions opt=console_opt; opt.nofight=(uint8_t)nofight; opt.music_off=!mus_pref;
  int n = mx_meta_pack_opt(&stats, outfit_sel, &opt, payload, sizeof payload);
  if(!n || (n == n3_saved_len && !memcmp(payload, n3_saved_payload, n))) return;
  int slot = n3_save_slot == 0 ? 1 : 0;
  (void)mkdir("sdmc:/3ds/mandex", 0777);
  int rn = mx_journal_pack(&stats, outfit_sel, &opt, n3_save_generation + 1,
                           record, sizeof record);
  FILE *fp = rn ? fopen(n3_save_paths[slot], "wb") : NULL;
  if(!fp){ n3_save_status = -1; return; }
  size_t written = fwrite(record, 1, (size_t)rn, fp);
  int flushed = fflush(fp);
  int closed = fclose(fp);
  if(written != (size_t)rn || flushed || closed){ n3_save_status = -1; return; }
  n3_save_slot = slot; n3_save_generation++;
  memcpy(n3_saved_payload, payload, (size_t)n);
  n3_saved_len = n;
  n3_save_status = 2;
}
#else
static void n3_save_load(void){}
static void n3_save_sync(void){}
#endif
static void toast_push(int id){ if(toast_nq < 6) toast_q[toast_nq++] = id; }
static unsigned outfit_seen = 1;                                   /* outfits already owned (bit per outfit): a new one pops a "NEW OUTFIT" toast, ids 100+ */
static void outfit_scan(int quiet){ for(int i = 0; i < MX_NUM_OUTFITS; i++){ if(mx_outfit_unlocked(&stats, i) && !((outfit_seen >> i) & 1)){ outfit_seen |= 1u << i; if(!quiet) toast_push(100 + i); } } }

/* ---------------------------------------------------------------- pixels */
typedef struct { u8 *fb; int w, h; } Scr;
/* palette buffer (256x192) -> screen, scaled 1.25x with nearest pixels (320x240), centred in x; the framebuffer is column-major, bottom row first, 3 bytes per pixel (BGR) */
#ifndef MX_N3DS_FAST_PALETTE
#define MX_N3DS_FAST_PALETTE 1
#endif
static void blit_pal(Scr *s, const u8 *src){
  int x0 = (s->w - 320) / 2;
#if MX_N3DS_FAST_PALETTE
  /* Preserve palette animation, but convert 256 colors once per call
     instead of converting 76,800 pixels per screen. */
  u8 rgb[256][3], src_y[240];
  for(int i = 0; i < 256; i++){
    u16 c = gfx_pal[i];
    rgb[i][0] = (u8)(((c >> 10) & 31) * 255 / 31);
    rgb[i][1] = (u8)(((c >> 5) & 31) * 255 / 31);
    rgb[i][2] = (u8)((c & 31) * 255 / 31);
  }
  for(int Y = 0; Y < 240; Y++) src_y[Y] = (u8)((239 - Y) * 4 / 5);
  for(int X = 0; X < 320; X++){
    const u8 *col = src + (X * 4 / 5);
    u8 *p = s->fb + ((x0 + X) * s->h) * 3;
    for(int Y = 0; Y < 240; Y++, p += 3){
      const u8 *q = rgb[col[src_y[Y] * 256]];
      p[0] = q[0]; p[1] = q[1]; p[2] = q[2];
    }
  }
#else
  for(int X = 0; X < 320; X++){
    const u8 *col = src + (X * 4 / 5);
    u8 *p = s->fb + ((x0 + X) * s->h) * 3;
    for(int Y = 0; Y < 240; Y++, p += 3){ u16 c = gfx_pal[col[(239 - Y) * 4 / 5 * 256]]; p[0] = (u8)(((c >> 10) & 31) * 255 / 31); p[1] = (u8)(((c >> 5) & 31) * 255 / 31); p[2] = (u8)((c & 31) * 255 / 31); }
  }
#endif
}                       /* w x h in screen terms (400x240 or 320x240) */
static Scr top, bot;
static inline void px(Scr *s, int x, int y, u32 rgb){
  if((unsigned)x >= (unsigned)s->w || (unsigned)y >= (unsigned)s->h) return;
  u8 *p = s->fb + ((x * s->h) + (s->h - 1 - y)) * 3;
  p[0] = rgb & 255; p[1] = (rgb >> 8) & 255; p[2] = (rgb >> 16) & 255;   /* the 3DS framebuffer is BGR8: byte 0 = blue, so a colour is 0xRRGGBB and callers use RGB() */
}
#define RGB(r, g, b) ((u32)(r) << 16 | (u32)(g) << 8 | (u32)(b))   /* low byte = blue = framebuffer byte 0 (was r in the low byte, which showed red and blue swapped) */
#include "bgr_rect.h"
static void rect(Scr *s, int x, int y, int w, int h, u32 c){
  int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > s->w ? s->w : x + w, y1 = y + h > s->h ? s->h : y + h;
  if(x1 <= x0 || y1 <= y0) return;
  mx_n3ds_rect_fill(s->fb,s->h,x0,y0,x1,y1,c);
}
#ifndef MX_N3DS_INT_CIRCLE
#define MX_N3DS_INT_CIRCLE 1
#endif
static void disc(Scr *s, int cx, int cy, int r, u32 c){
  /* BGR8 framebuffer is column-major. Draw each clipped vertical span.
     Each successive circle column differs by <=r in integer half-height.
     An incremental lattice walk replaces 2*r+1 sqrtf calls PER disc with
     <=2*r simple integer updates and preserves every sampled pixel. */
  if(r < 0) return;
  u8 b0 = c & 255, b1 = (c >> 8) & 255, b2 = (c >> 16) & 255;
#if MX_N3DS_INT_CIRCLE
  int h = 0, rr = r * r;
  for(int x = -r; x <= r; x++){
    int X = cx + x;
    if(x <= 0){
      while((h + 1) * (h + 1) + x * x <= rr) h++;
    } else {
      while(h * h + x * x > rr) h--;
    }
    if(X < 0 || X >= s->w) continue;
    int y0 = cy - h, y1 = cy + h; if(y0 < 0) y0 = 0; if(y1 > s->h - 1) y1 = s->h - 1; if(y0 > y1) continue;
    u8 *p = s->fb + (X * s->h + (s->h - 1 - y0)) * 3;
    for(int j = y0; j <= y1; j++, p -= 3){ p[0] = b0; p[1] = b1; p[2] = b2; }
  }
#else
  for(int x = -r, rr = r * r; x <= r; x++){
    int X = cx + x; if(X < 0 || X >= s->w) continue;
    int h = (int)sqrtf((float)(rr - x * x)); while(h * h > rr - x * x) h--; while((h + 1) * (h + 1) <= rr - x * x) h++;
    int y0 = cy - h, y1 = cy + h; if(y0 < 0) y0 = 0; if(y1 > s->h - 1) y1 = s->h - 1; if(y0 > y1) continue;
    u8 *p = s->fb + (X * s->h + (s->h - 1 - y0)) * 3;
    for(int j = y0; j <= y1; j++, p -= 3){ p[0] = b0; p[1] = b1; p[2] = b2; }
  }
#endif
}
/* A small native BGR8 oval. Midpoint-style integer scan conversion avoids
   sqrtf and per-pixel division on the older 3DS CPU; clipped vertical
   spans follow the framebuffer's column-major memory layout. */
static void oval(Scr *s,int cx,int cy,int rx,int ry,u32 c){
  if(rx<1||ry<1||cx+rx<0||cx-rx>=s->w||cy+ry<0||cy-ry>=s->h)return;
  const int a=rx*rx,b=ry*ry,limit=a*b;
  const u8 blue=(u8)c,green=(u8)(c>>8),red=(u8)(c>>16);
  int h=0;
  for(int dx=-rx;dx<=rx;dx++){
    const int xx=dx*dx*b;
    if(dx<=0){
      while(h<ry&&xx+(h+1)*(h+1)*a<=limit)h++;
    }else{
      while(h>0&&xx+h*h*a>limit)h--;
    }
    const int X=cx+dx;
    if((unsigned)X>=(unsigned)s->w)continue;
    int lo=cy-h,hi=cy+h;
    if(lo<0)lo=0;
    if(hi>=s->h)hi=s->h-1;
    if(lo>hi)continue;
    u8 *d=s->fb+(X*s->h+(s->h-1-lo))*3;
    for(int y=lo;y<=hi;y++,d-=3){d[0]=blue;d[1]=green;d[2]=red;}
  }
}
static void line(Scr *s, int x0, int y0, int x1, int y1, u32 c){
  int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for(;;){ px(s, x0, y0, c); if(x0 == x1 && y0 == y1) break; int e2 = 2 * e; if(e2 >= dy){ e += dy; x0 += sx; } if(e2 <= dx){ e += dx; y0 += sy; } }
}

/* 3x5 font: A-Z, 0-9 and a few signs (15 bits, MSB = top-left) */
static const u16 FONT[] = {0x2BED,0x6BAE,0x3923,0x6B6E,0x79A7,0x79A4,0x396B,0x5BED,0x7497,0x126A,0x5BAD,0x4927,0x5FED,0x6B6D,0x2B6A,0x6BA4,0x2B73,0x6BAD,0x388E,0x7492,0x5B6F,0x5B6A,0x5BFD,0x5AAD,0x5A92,0x72A7,0x7B6F,0x2C97,0x62A7,0x628E,0x5BC9,0x798E,0x39EF,0x7292,0x7BEF,0x7BCE,0x12A4,0x01C0,0x2482,0x0410,0x0002,0x1511,0x4454,0x52A5};
static void glyph(Scr *s, int x, int y, int ch, int k, u32 c){
  static const char EXTRA[] = "/-!:.<>%";
  int idx = -1;
  if(ch >= 'A' && ch <= 'Z') idx = ch - 'A';
  else if(ch >= '0' && ch <= '9') idx = 26 + ch - '0';
  else for(int i = 0; EXTRA[i]; i++) if(EXTRA[i] == ch) idx = 36 + i;
  if(idx < 0) return;
  u16 g = FONT[idx];
  for(int r = 0; r < 5; r++) for(int q = 0; q < 3; q++) if(g & (1 << (14 - (r * 3 + q)))) rect(s, x + q * k, y + r * k, k, k, c);
}
static void text(Scr *s, int x, int y, const char *t, int k, u32 c){
  for(; *t; t++, x += 4 * k){ int ch = *t; if(ch >= 'a' && ch <= 'z') ch -= 32; glyph(s, x, y, ch, k, c); }
}
static int tw(const char *t, int k){ return (int)strlen(t) * 4 * k - k; }
static void textc(Scr *s, int cx, int y, const char *t, int k, u32 c){ text(s, cx - tw(t, k) / 2, y, t, k, c); }
static void itoa_(int v, char *o){ sprintf(o, "%d", v); }

/* ---------------------------------------------------------------- tiny effects */
typedef struct { float x, y, vx, vy; int life; u32 c; int kind; } Part;     /* kind 0 = dust/debris, 1 = heart, 2 = sparkle (the last two float: no gravity) */
#define NP 160
static Part parts[NP];
#ifndef MX_N3DS_PARTICLE_BOUNDS
#define MX_N3DS_PARTICLE_BOUNDS 1
#endif
/* Highest occupied particle slot; no per-particle bytes or secondary pool. */
static int part_high_water;
#ifndef MX_N3DS_PARTICLE_HINT
#define MX_N3DS_PARTICLE_HINT 1
#endif
/* Lowest available particle slot. A burst of 24+ sparks no longer rescans
   all previously occupied entries for each new particle. The cursor moves
   backward on expiration, so allocation order remains pixel-identical. */
#if MX_N3DS_PARTICLE_HINT
static int part_free_hint;
#endif
static void spawn_k(float x, float y, float vx, float vy, int life, u32 c, int kind){
#if MX_N3DS_PARTICLE_HINT
  for(int i = part_free_hint; i < NP; i++) if(parts[i].life <= 0){
    parts[i] = (Part){x, y, vx, vy, life, c, kind}; part_free_hint = i + 1;
    if(part_high_water < i + 1) part_high_water = i + 1;
    return;
  }
#else
  for(int i = 0; i < NP; i++) if(parts[i].life <= 0){ parts[i] = (Part){x, y, vx, vy, life, c, kind};
    if(part_high_water < i + 1) part_high_water = i + 1;
    return; }
#endif
}
static void spawn(float x, float y, float vx, float vy, int life, u32 c){ spawn_k(x, y, vx, vy, life, c, 0); }
static void popup(float x, float y, const char *s, u32 c);
static void reset_wreckage_meter(void){
  cells0 = mx_cells_left(&world);
  hud_sample = -1;
}
static void on_events(void){
  for(int i = 0; i < world.nev; i++){
    const MxEvent *e = &world.ev[i];
    float x = RTOF(e->x), y = RTOF(e->y);
    { int sn[2], nn = mx_event_sfx(e, sn); for(int k = 0; k < nn; k++) sfx_play(sn[k], 64); }
    switch(e->type){
    case EV_CELL: { const uint8_t *c = mx_material_rgb(e->m);
      spawn(x, y, RTOF(e->a) * .3f + (rand() % 9 - 4) * .2f, RTOF(e->b) * .3f - (rand() % 7) * .2f, 30 + rand() % 20, RGB(c[0], c[1], c[2])); } break;
    case EV_TNT_FUSE: popup(x,y-3,"TNT FUSE!",RGB(255,153,61)); break;
    case EV_TNT_SAFE: popup(x,y-3,"TNT SAFE",RGB(125,255,150)); break;
    case EV_BOOM: for(int k = 0; k < 24; k++) spawn(x, y, (rand() % 21 - 10) * .35f, (rand() % 21 - 10) * .35f, 30, RGB(255, 200 - rand() % 100, 40)); break;
    case EV_CRACK: for(int k = 0; k < 2; k++) spawn(x, y, (rand() % 9 - 4) * .1f, -(.2f + (rand() % 5) * .1f), 17, RGB(185, 170, 148)); break;
    case EV_THUD: if(e->a > R(0.6)) for(int k = 0; k < 4; k++)
      spawn(x, y, (rand() % 11 - 5) * .22f, -(rand() % 8) * .12f, 20, RGB(178, 165, 139)); break;
    case EV_CRUMBLE: {
      const int tier=mx_crumble_tier(e->a), n=8+2*tier;
      for(int k=0;k<n;k++)
        spawn(x+(rand()%9-4),y,(rand()%11-5)*.14f,-(rand()%8)*.14f,22,RGB(178,165,139));
      /* Two starbursts at the centre read as a falling facade, without a
         second particle array or added framebuffer/stereo allocations. */
      if(tier>=2)
        for(int k=0;k<2*tier;k++)
          spawn_k(x+(k-tier)*2,y-3,(float)(k-tier)*.17f,-.4f,18,RGB(255,210,63),2);
      popup(x,y-4,tier>=2?"BUILDING DOWN!":"CRUMBLE!",RGB(255,210,63));
      break; }
    case EV_SPLAT: for(int k = 0; k < 12; k++) spawn(x, y, (rand() % 15 - 7) * .3f, -(rand() % 9) * .3f, 30, RGB(110, 255, 90)); break;
    case EV_TUBE: { static const u32 TC[3] = { RGB(255, 154, 60), RGB(79, 208, 255), RGB(140, 255, 90) };        /* posted through a pneumatic tube */
      for(int k = 0; k < 16; k++){ float an = k * .39f; spawn(x, y, cosf(an) * 3, sinf(an) * 3, 26, TC[e->m % 3]); spawn(RTOF(e->a), RTOF(e->b), cosf(an) * 3, sinf(an) * 3, 26, TC[e->m % 3]); }
      popup(x, y - 5, "FWOOMP!", TC[e->m % 3]); } break;
    case EV_TARGET: for(int k = 0; k < 14; k++) spawn(x, y, (rand() % 15 - 7) * .3f, -(rand() % 11) * .3f, 36, RGB(255, 220, 60));
      if(e->b > 0) popup(x, y - 9, "BANK SHOT! +1500", RGB(255, 126, 176));
      else if(e->m > 1) popup(x, y - 9, mx_combo_taunt(e->m), RGB(255, 126, 176)); break;
    case EV_WALK: for(int k = 0; k < 10; k++) spawn(x, y, (rand() % 15 - 7) * .3f, -(rand() % 9) * .3f, 30, RGB(110, 255, 90)); popup(x, y - 6, "ON FOOT!", RGB(125, 255, 90)); break;
    case EV_PUNCH: if(e->a > 0){ for(int k = 0; k < 6; k++) spawn(x, y, (rand() % 15 - 7) * .3f, -(rand() % 9) * .3f, 20, k & 1 ? RGB(255, 210, 63) : RGB(255, 255, 255)); if(e->b<=0)popup(x, y - 3, e->m ? "SHOULDER!" : "POW!", RGB(255, 210, 63)); } break;
    case EV_SLAM: for(int k = 0; k < 10; k++) spawn(x + (rand() % 9 - 4), y, (rand() % 21 - 10) * .35f, -(rand() % 5) * .2f, 24, RGB(220, 220, 230)); if(e->b<=0)popup(x, y - 5, "BELLY SLAM!", RGB(255, 138, 58)); break;
    case EV_PAD: for(int k = 0; k < 8; k++) spawn_k(x, y, (rand() % 11 - 5) * .2f, -(rand() % 9) * .3f, 24, RGB(255, 126, 176), 2); popup(x, y - 5, e->m ? "BOOST!" : "BOING!", RGB(255, 126, 176)); break;
    case EV_HURT: for(int k = 0; k < 8; k++) spawn(x, y - 1, (rand() % 21 - 10) * .3f, -(rand() % 11) * .3f, 24, k & 1 ? RGB(255, 210, 63) : RGB(255, 255, 255)); popup(x, y - 6, "OUCH!", RGB(255, 107, 107)); if(!e->m){ dragging = 0; pad_used = 0; } break;
    case EV_OOF: for(int k = 0; k < 6; k++) spawn(x, y - 1, (rand() % 21 - 10) * .3f, -(rand() % 11) * .3f, 24, k & 1 ? RGB(255, 210, 63) : RGB(255, 255, 255)); popup(x, y - 6, e->m ? "CRACK!" : "OOF!", RGB(255, 210, 63)); break;
    case EV_HEAL: popup(x, y - 6, "+HP", RGB(255, 255, 255)); break;
    case EV_SURVIVOR:
      for(int k=0;k<6;k++)spawn(x,y,(rand()%11-5)*.2f,-(rand()%6)*.25f,22,RGB(245,211,124));
      popup(x,y-9,"SOMEHOW ALIVE!",RGB(255,210,63)); break;
    case EV_DISTRICT: reset_wreckage_meter(); dragging = 0; pad_used = 0;was_aim=0;valve_equipped=0;world.valve_ok=0; memset(parts, 0, sizeof parts); part_high_water = 0;
#if MX_N3DS_PARTICLE_HINT
      part_free_hint = 0;
#endif   /* Landlord HQ: next district, fresh men */
      popup(60, 20, "NEXT DISTRICT!", RGB(255, 210, 63)); break;
    case EV_BONK: for(int k = 0; k < 8; k++) spawn(x, y - 1, (rand() % 21 - 10) * .3f, -(rand() % 11) * .3f, 24, k & 1 ? RGB(255, 210, 63) : RGB(255, 255, 255)); popup(x, y - 6, e->m == 2 ? (e->a>0?"PARRY +150 / +1S":"PARRY! +150") : "BONK!", RGB(255, 210, 63)); break;
    default: break;
    }
  }
}
/* floating words ("MWAH!", "BUUURP!"): world position in cells */
typedef struct { float x, y; int life; const char *s; u32 c; } Pop;
static Pop pops[4];
static void popup(float x, float y, const char *s, u32 c){
  for(int i = 0; i < 4; i++) if(pops[i].life <= 0){ pops[i] = (Pop){x, y, 70, s, c}; return; }
}
static void tick_parts(void){
  for(int i = 0; i < (MX_N3DS_PARTICLE_BOUNDS ? part_high_water : NP); i++) if(parts[i].life > 0){
    Part *p = &parts[i]; if(!p->kind) p->vy += .06f;
    p->x += p->vx * .1f; p->y += p->vy * .1f; p->life--;
#if MX_N3DS_PARTICLE_HINT
    if(p->life <= 0 && i < part_free_hint) part_free_hint = i;
#endif
  }
  while(part_high_water && parts[part_high_water-1].life <= 0)
    part_high_water--;
  for(int i = 0; i < 4; i++) if(pops[i].life > 0){ pops[i].y -= .05f; pops[i].life--; }
}

/* ---------------------------------------------------------------- the man: indexed sprite frames (art/manspr.h, 4 art pixels per cell), scaled to ppc px per cell */
static inline int fdiv4(int a){ return a >= 0 ? a / 4 : -((-a + 3) / 4); }
/* Use neighboring actual opaque sprite pixels as a tiny normal proxy, with a
   stable light from upper left. Hair/face silhouettes and boxer colors are
   preserved; dark ink stays ink. The caller already checked c != 0. */
static inline u32 man_surface_color(const MsFrame *f,int sx,int sy,int face,int c){
  if(!MX_N3DS_SPRITE_VOLUME || c==1)return man_tone[0][c-1];
  int row=sy*f->w;
  int right=sx+(face>0?1:-1),left=sx-(face>0?1:-1);
  if((unsigned)right >= (unsigned)f->w || !f->px[row+right])
    return man_tone[2][c-1];
  if((unsigned)left >= (unsigned)f->w || !f->px[row+left] ||
     sy==0 || !f->px[row-f->w+sx])
    return man_tone[1][c-1];
  return man_tone[0][c-1];
}
static void blit_frame(Scr *s, int fr, int cx, int cy, int ppc, int face){
  /* A host/cutscene may draw before main(). Initialize once per sprite,
     rather than repeating the check for every color texel. */
  if(!man_tone_ready) apply_outfit(0);
  if(man_fur && fr < MSF_NBASE) fr += MSF_NBASE;                             /* the Wolfman's frames follow the human ones */
  const MsFrame *f = mx_man_frame(fr,cel_active);
  for(int sy = 0; sy < f->h; sy++){
    int dy = sy - f->ay, y0 = cy + fdiv4(dy * ppc), y1 = cy + fdiv4((dy + 1) * ppc);
    if(y1 <= y0) y1 = y0 + 1;
    if(y1 < 0 || y0 >= s->h) continue;
    for(int sx = 0; sx < f->w; sx++){
      int c = f->px[sy * f->w + sx];
      if(!c) continue;
      int dx = face >= 0 ? sx - f->ax : f->ax - sx - 1, x0 = cx + fdiv4(dx * ppc), x1 = cx + fdiv4((dx + 1) * ppc);
      if(x1 <= x0) x1 = x0 + 1;
      rect(s, x0, y0, x1 - x0, y1 - y0, man_surface_color(f,sx,sy,face,c));
    }
  }
}
/* the same sprite turned by angle a (radians, in the sprite's own facing; mirrored with it): flight pitches toward the path, the belly flop tumbles, a stuck man rocks.
   Inverse-mapped, so a turned sprite has no pin-holes; the outline pixels are kept as they are. */
/* Coverage-sampled inverse rotation: four sub-pixel color taps, with their
   opaque fraction composited over the ALREADY DRAWN world in BGR8.
   Previously we discarded a pixel when its CENTER was transparent or <2
   corners were opaque: that amputated hair strands, fingers and outlines.
   This keeps all narrow features, gives real feathered edges and uses FOUR
   sprite samples rather than five. No offscreen buffer, heap or extra pass. */
#ifndef MX_N3DS_ROT_COVERAGE
#define MX_N3DS_ROT_COVERAGE 1
#endif
#ifndef MX_N3DS_ROT_SOURCE_GUARD
#define MX_N3DS_ROT_SOURCE_GUARD 1
#endif
#ifndef MX_N3DS_ROT_TIGHT_BOUNDS
#define MX_N3DS_ROT_TIGHT_BOUNDS 1
#endif
/* Non-negative float truncation is exactly floorf(). Reject negatives
   before conversion and eliminate eight libm floors per four-texel tap. */
#ifndef MX_N3DS_ROT_FAST_SAMPLE
#define MX_N3DS_ROT_FAST_SAMPLE 1
#endif
/* Four covered samples need no background reads (source is fully opaque).
   Preserve the original +2 rounding for byte-identical BGR8 colors. */
#ifndef MX_N3DS_ROT_OPAQUE_SHORTCUT
#define MX_N3DS_ROT_OPAQUE_SHORTCUT 1
#endif
#ifdef MX_N3DS_ROT_WORK_COUNT
static unsigned man_rot_candidate_pixels,man_rot_sampled_pixels;
static unsigned man_rot_floor_calls,man_rot_opaque_pixels;
#endif
static void blit_frame_rot(Scr *s, int fr, int cx, int cy, int ppc, int face, float a){
  if(!man_tone_ready) apply_outfit(0);
  if(man_fur && fr < MSF_NBASE) fr += MSF_NBASE;
  const MsFrame *f=mx_man_frame(fr,cel_active);
  float ca=cosf(a),sa=sinf(a),q=4.0f/ppc;
  float R=(float)ppc*0.25f*(f->w>f->h?f->w:f->h)*1.5f;
  int x0=cx-(int)R-1,x1=cx+(int)R+1,y0=cy-(int)R-1,y1=cy+(int)R+1;
  if(x0<0)x0=0;if(y0<0)y0=0;if(x1>s->w)x1=s->w;if(y1>s->h)y1=s->h;
#if MX_N3DS_ROT_COVERAGE
  float o=q*0.25f;
  float xs[4]={-o,o,-o,o},ys[4]={-o,-o,o,o};
  for(int k=0;k<4;k++)if(face<0)xs[k]=-xs[k];
  /* Hoist the four rotated sample offsets, and increment source coordinates
     across a row to avoid repeated source transforms per subpixel. */
  float du[4],dv[4];
  for(int k=0;k<4;k++){du[k]=xs[k]*ca+ys[k]*sa;dv[k]=-xs[k]*sa+ys[k]*ca;}
  float mirror=face<0?-1.0f:1.0f;
  /* Largest inverse-rotated four-tap offset is q*(sqrt(2)/4), plus
     0.5f for nearest-texel rounding. This slightly padded guard can NEVER
     reject a visible sample, but avoids four floorf + texel lookups for
     blank margins of the rotation candidate square. */
  const float guard=.501f+.354f*q;
  const int ref_x0=x0; /* preserve the old incremental sample origin */
#if MX_N3DS_ROT_TIGHT_BOUNDS
  /* The old search square is sized by max(width,height), which wastes
     thousands of iterations for narrow poses. Intersect it with an AABB
     enclosing the inverse-rotated source rectangle, INCLUDING all four
     subpixel taps and nearest-texel rounding. The +2px margin compensates
     for float accumulation/rounding; existing search bounds are kept as a
     hard outer limit, so no previously rendered pixels can be added. */
  float ux=fmaxf((float)f->ax,(float)f->w-f->ax)+guard;
  float uy=fmaxf((float)f->ay,(float)f->h-f->ay)+guard;
  int rx=(int)ceilf((fabsf(ca)*ux+fabsf(sa)*uy)/q)+2;
  int ry=(int)ceilf((fabsf(sa)*ux+fabsf(ca)*uy)/q)+2;
  if(x0<cx-rx)x0=cx-rx;
  if(x1>cx+rx+1)x1=cx+rx+1;
  if(y0<cy-ry)y0=cy-ry;
  if(y1>cy+ry+1)y1=cy+ry+1;
#endif
  for(int y=y0;y<y1;y++){
    float dy=(y-cy)*q,dx=(ref_x0-cx)*q*mirror;
    float su=dx*ca+dy*sa+f->ax,sv=-dx*sa+dy*ca+f->ay;
    /* Starting at the reference x0 avoids altering floating-point
       accumulation for pixels that are still drawn. The skipped columns
       require only two additions each, not expensive coverage samples. */
    for(int x=ref_x0;x<x0;x++){su+=q*mirror*ca;sv-=q*mirror*sa;}
    for(int x=x0;x<x1;x++,su+=q*mirror*ca,sv-=q*mirror*sa){
#ifdef MX_N3DS_ROT_WORK_COUNT
      man_rot_candidate_pixels++;
#endif
#if MX_N3DS_ROT_SOURCE_GUARD
      if(su< -guard || sv< -guard || su>=f->w+guard || sv>=f->h+guard)continue;
#endif
#ifdef MX_N3DS_ROT_WORK_COUNT
      man_rot_sampled_pixels++;
#endif
      unsigned r=0,g=0,b=0,n=0;
      for(int k=0;k<4;k++){
        int sx,sy;
#if MX_N3DS_ROT_FAST_SAMPLE
        float tx=su+du[k]+.5f,ty=sv+dv[k]+.5f;
        /* For tx,ty >= 0, truncation is floor exactly. The original
           floorf() yields a negative out-of-frame index for negatives;
           reject those BEFORE casting, including tiny negative values. */
        if(!(tx>=0.f && tx<f->w && ty>=0.f && ty<f->h))continue;
        sx=(int)tx;sy=(int)ty;
#else
#ifdef MX_N3DS_ROT_WORK_COUNT
        man_rot_floor_calls+=2; /* eight former floors per candidate pixel */
#endif
        sx=(int)floorf(su+du[k]+.5f);
        sy=(int)floorf(sv+dv[k]+.5f);
        if((unsigned)sx >= (unsigned)f->w || (unsigned)sy >= (unsigned)f->h)continue;
#endif
        int index=f->px[sy*f->w+sx];if(!index)continue;
        u32 rgb=man_surface_color(f,sx,sy,face,index);
        r+=(rgb>>16)&255u;g+=(rgb>>8)&255u;b+=rgb&255u;n++;
      }
      if(!n)continue;
#ifdef MX_N3DS_ROT_WORK_COUNT
      if(n==4)man_rot_opaque_pixels++;
#endif
      u8 *dst=s->fb+(x*s->h+(s->h-1-y))*3;
#if MX_N3DS_ROT_OPAQUE_SHORTCUT
      if(n==4){
        /* Interior of the silhouette: the original compositing weights
           the background by ZERO; avoid reading it on slow BGR8 VRAM. */
        dst[0]=(u8)((b+2)>>2);
        dst[1]=(u8)((g+2)>>2);
        dst[2]=(u8)((r+2)>>2);
      }else
#endif
      {
        dst[0]=(u8)((b+(4-n)*dst[0]+2)>>2);
        dst[1]=(u8)((g+(4-n)*dst[1]+2)>>2);
        dst[2]=(u8)((r+(4-n)*dst[2]+2)>>2);
      }
    }
  }
#else
  /* Reference silhouette: nearest-neighbour center sampling, no alpha. */
  for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
    float dx=(x-cx)*q,dy=(y-cy)*q;if(face<0)dx=-dx;
    int sx=(int)floorf(dx*ca+dy*sa+f->ax+.5f);
    int sy=(int)floorf(-dx*sa+dy*ca+f->ay+.5f);
    if((unsigned)sx >= (unsigned)f->w || (unsigned)sy >= (unsigned)f->h)continue;
    int index=f->px[sy*f->w+sx];if(!index)continue;
    rect(s,x,y,1,1,man_surface_color(f,sx,sy,face,index));
  }
#endif
}
static MiState mi;                                             /* idle gag state, see art/manidle.h */
static void idle_fx(int fx, float wx, float wy){
  switch(fx){ case FX_SLAP: sfx_play(SFX_SLAP, 64); break; case FX_GRUNT: sfx_play(SFX_GRUNT, 64); break; case FX_BURP: sfx_play(SFX_BURP, 64); break; case FX_FART: sfx_play(SFX_FART, 64); break;
    case FX_FLICK: sfx_play(SFX_FLICK, 64); break; case FX_TAUNT: sfx_play(SFX_TAUNT, 64); break; case FX_EEK: sfx_play(SFX_EEK, 64); break; case FX_SNAP: sfx_play(SFX_SLAP, 64); sfx_play(SFX_BOING, 64); break;
    case FX_SNORE: sfx_play(SFX_SNORE, 64); break; case FX_KISS: case FX_POP: sfx_play(SFX_POP, 64); break; case FX_SPARKLE: sfx_play(SFX_STRETCH, 64); break; case FX_DISCO: sfx_play(SFX_BOING, 64); break;
    case FX_YAWN: sfx_play(SFX_YAWN, 64); break; case FX_WHEW: sfx_play(SFX_WHEW, 64); break; case FX_BOING: sfx_play(SFX_BOING, 64); break; case FX_WHOOSH: sfx_play(SFX_WHOOSH, 64); break; default: break; }               /* particles and words for a gag step  */
  float mxp = wx + 1.3f, myp = wy - 3.6f;
  switch(fx){
  case FX_SLAP: spawn(wx - 2, wy - 4, -.6f, -1.f, 30, RGB(150, 200, 255)); spawn(wx + 2, wy - 4, .6f, -1.f, 30, RGB(150, 200, 255)); break;
  case FX_GRUNT: spawn(wx + 2, wy - 4, .4f, -1.2f, 30, RGB(150, 200, 255)); break;
  case FX_BURP: for(int k = 0; k < 6; k++) spawn(mxp, myp, .8f + (rand() % 10) * .1f, (rand() % 7 - 3) * .1f, 50 + rand() % 20, RGB(125, 255, 90)); popup(mxp, myp - 3, "BUUURP!", RGB(125, 255, 90)); break;
  case FX_FART: for(int k = 0; k < 9; k++) spawn(wx + (rand() % 5 - 2), wy + 1.5f, (rand() % 13 - 6) * .1f, -(rand() % 5) * .1f, 60 + rand() % 30, RGB(125, 255, 90)); popup(wx, wy - 5, "PFFFFT!", RGB(125, 255, 90)); break;
  case FX_FLICK: spawn(mxp, myp, 1.8f, -.9f, 50, RGB(125, 255, 90)); break;
  case FX_TAUNT: popup(wx, wy - 7, "NYAH NYAH!", RGB(255, 126, 176)); break;
  case FX_EEK: spawn(wx - 2, wy - 5, -.6f, -1.f, 30, RGB(150, 200, 255)); spawn(wx + 2, wy - 5, .6f, -1.f, 30, RGB(150, 200, 255)); popup(wx, wy - 7, "EEK!", RGB(255, 90, 90)); break;
  case FX_SNAP: popup(wx, wy - 5, "SNAP!", RGB(255, 210, 63)); break;
  case FX_SNORE: spawn(wx + 3, wy - 5, .2f, -.4f, 60, RGB(235, 240, 255)); break;
  case FX_KISS: for(int k = 0; k < 3; k++) spawn_k(wx + 3 + k, wy - 5, .3f + (rand() % 4) * .1f, -(.3f + (rand() % 3) * .1f), 70 + rand() % 20, RGB(255, 126, 176), 1);
                popup(wx + 2, wy - 7, "MWAH!", RGB(255, 126, 176)); break;
  case FX_SPARKLE: for(int k = 0; k < 5; k++) spawn_k(wx + (rand() % 9 - 4), wy - (rand() % 9), 0, -.1f, 14 + rand() % 8, (k & 1) ? RGB(255, 245, 190) : RGB(255, 210, 63), 2); break;
  case FX_DISCO: spawn_k(wx + ((rand() & 1) ? 1 : -1) * (3 + rand() % 3), wy - (5 + rand() % 3), 0, -.1f, 16, RGB(255, 255, 255), 2); break;
  case FX_POP: if(!(rand() % 3)) popup(wx, wy - 5, "POP!", RGB(255, 210, 63)); break;
  default: break;
  }
}

/* ---------------------------------------------------------------- drawing the world into a view */
typedef struct { Scr *s; int ppc, ox, oy; float cx, cy; } View;   /* screen px = ox + (cell - cx) * ppc */
static inline int VX(const View *v, float c){ return v->ox + (int)floorf((c - v->cx) * v->ppc); }
static inline int VY(const View *v, float c){ return v->oy + (int)floorf((c - v->cy) * v->ppc); }

static float g_pan, g_sl; static int g_sgn;   /* eye sign and slider, so layers inside the sky can have their own disparity */
#define LD(D) ((int)lroundf(g_sgn * (D) * g_sl * 0.5f))
static float g_pan_unused;                              /* camera drift in px: follows the man, each layer scrolls by its own fraction */
static void star(Scr *s, int cx, int cy, int r, u32 c);
static unsigned hsh_(int a, int b){ unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
/* world px (web: 8 per cell) -> screen */
#define WXS(v, wx) ((v)->ox + (int)floorf(((wx) / 8.0f - (v)->cx) * (v)->ppc))
/* Precompute 4096 world pixels of hills at 4-px granularity, once.
   6 KB BSS instead of dozens of floating-point sinf calls per eye, per frame. */
static short ridge_height[3][1024];
static int ridge_ready;
static void ridge_prepare(void){
  if(ridge_ready) return;
  for(int j=0;j<1024;j++){
    float wx=(float)j*4.0f;
    ridge_height[0][j]=(short)(120+sinf(wx*.007f+1)*55+sinf(wx*.021f)*18);
    ridge_height[1][j]=(short)(70+sinf(wx*.011f+3)*38+sinf(wx*.04f)*8);
    ridge_height[2][j]=(short)(30+sinf(wx*.013f)*18);
  }
  ridge_ready=1;
}
enum { N3_CONTRACT_ACTION_Y = 178, N3_CONTRACT_ACTION_H = 24 };
static const u32 tube_colors[MX_MAX_TUBES] = { RGB(255, 154, 60), RGB(79, 208, 255), RGB(140, 255, 90) };
static void contract_rect(void *screen,int x,int y,int w,int h,int mat){
  u32 col;
  if(mat==MX_CARD_TARGET)col=RGB(255,104,140);
  else if(mat==MX_CARD_PAD)col=RGB(113,242,142);
  else if(mat>=MX_CARD_TUBE)col=tube_colors[mat-MX_CARD_TUBE];
  else {const uint8_t *rgb=mx_material_rgb(mat);col=RGB(rgb[0],rgb[1],rgb[2]);}
  rect(screen,12+x*2,8+y*2,w*2,h*2,col);
}
static void contract_card(int level){
  char line[72];rect(&bot,0,0,320,204,RGB(16,24,40));
  mx_contract_plan(&world,contract_rect,&bot);
  const char *brief=mx_contract_brief(level);if(!*brief)brief=mx_level_tactic(level);
  for(int y=134;*brief;y+=9){brief=mx_brief_line(brief,line,58);text(&bot,10,y,line,1,RGB(232,238,255));}
  int power=mx_contract_power(level);
  if(power){snprintf(line,sizeof line,"2x %s",mx_power_name(power));text(&bot,246,28,line,1,RGB(126,255,168));}
  snprintf(line,sizeof line,"%d STARS",stats.stars[level]);text(&bot,246,42,line,1,RGB(255,210,63));
  text(&bot,246,56,mx_level_unlocked(&stats,level)?"OPEN":"LOCKED",1,RGB(255,210,63));
  int count=0,stars=0,clear=mx_contract_summary_full(&stats,level,&count,&stars);
  snprintf(line,sizeof line,"GROUP %d/%d",mx_contract_group(level)+1,MX_CONTRACT_GROUPS);
  text(&bot,246,69,line,1,RGB(232,238,255));
  snprintf(line,sizeof line,"CLEAR %d/%d",clear,count);
  text(&bot,246,81,line,1,RGB(126,255,168));
  snprintf(line,sizeof line,"STAR %d/%d",stars,count*3);
  text(&bot,246,93,line,1,RGB(255,210,63));
  text(&bot,246,107,"B+DOWN: FINISH",1,RGB(255,210,63));
  text(&bot,246,115,"DISTRICT",1,RGB(255,210,63));
  text(&bot,246,123,"B+UP: PERFECT",1,RGB(255,210,63));
  rect(&bot,12,N3_CONTRACT_ACTION_Y,142,N3_CONTRACT_ACTION_H,RGB(32,48,69));
  rect(&bot,166,N3_CONTRACT_ACTION_Y,142,N3_CONTRACT_ACTION_H,RGB(32,48,69));
  textc(&bot,83,N3_CONTRACT_ACTION_Y+10,"A / TAP: START",1,RGB(255,255,255));
  textc(&bot,237,N3_CONTRACT_ACTION_Y+5,"B / TAP: NEXT OPEN JOB",1,RGB(255,255,255));
  textc(&bot,237,N3_CONTRACT_ACTION_Y+15,"B+LEFT: STAR REPLAY",1,RGB(255,210,63));
}
static void ridge(const View *v, int gy, int dx, int kind, u32 top, u32 bot){
  Scr *s=v->s; float k=v->ppc/8.0f;
  ridge_prepare();
  for(int x=0;x<s->w;x+=2){
    float wx=((x-dx-v->ox)/k)+v->cx*8;
    int h=ridge_height[kind][((int)floorf(wx*.25f)) & 1023];
    int y0=gy-(int)(h*k); if(y0<0)y0=0;
    int mid=y0+(gy-y0)*2/5;
    rect(s,x,y0,2,mid-y0,top);rect(s,x,mid,2,gy-mid,bot);
  }
}
/* Snow-cap heights belong to fixed world coordinates, not to the camera.
   Memoize the 41 trigonometric samples once instead of calculating them for
   every rendered frame (and separately for both stereoscopic eyes). */
static float snowcap_h[41];static int snowcap_ready;
static void snowcap_prepare(void){
  if(snowcap_ready)return;
  for(int i=0;i<41;i++){
    int wx=i*24;
    snowcap_h[i]=120+sinf(wx*.007f+1)*55+sinf(wx*.021f)*18;
  }
  snowcap_ready=1;
}
#ifndef MX_N3DS_SKY_COLUMN
#define MX_N3DS_SKY_COLUMN 1
#endif
static inline u32 sky_band_color(int y,int gy,int night,int altitude){
  float t = (float)y / (gy > 1 ? gy : 1), r, g, b;           /* #3d8fe8 -> #8ccaf7 -> #ffeccb: the web's warm horizon */
  if(cel_active){r=night?35+125*t:87+159*t;g=night?28+79*t:84+130*t;b=night?57+53*t:119+42*t;}
  else if(night){r=11+30*t;g=16+28*t;b=41+42*t;}
  else if(t<.55f){float u=t/.55f;r=61+(140-61)*u;g=143+(202-143)*u;b=232+(247-232)*u;}
  else{float u=(t-.55f)/.45f;r=140+(255-140)*u;g=202+(236-202)*u;b=247+(203-247)*u;}
  if(altitude){r=35+100*t;g=58+100*t;b=99+95*t;if(altitude>=1600){r+=18;g+=20;b+=18;}}
  return RGB((int)r,(int)g,(int)b);
}
#if MX_N3DS_SKY_COLUMN
static inline void sky_bgr(u8 *pixel,u32 color){
  pixel[0]=(u8)color;pixel[1]=(u8)(color>>8);pixel[2]=(u8)(color>>16);
}
#endif
static void draw_sky_base(Scr *s,int gy,int night,int altitude){
  const u32 soil=RGB(100,68,40);
  int limit=gy<s->h?gy:s->h;
#if MX_N3DS_SKY_COLUMN
  /* The base is identical in every column of the bottom-up BGR8 buffer. */
  if(s->h>0&&s->h<=240){
    u8 pixels[240*3] __attribute__((aligned(4)));
    for(int y=0;y<limit;y+=2){
      u32 color=sky_band_color(y,gy,night,altitude);
      u8 *pixel=pixels+(s->h-1-y)*3;
      sky_bgr(pixel,color);
      if(y+1<s->h)sky_bgr(pixel-3,color);
    }
    /* At an odd horizon soil overwrites the last row of the gradient band. */
    for(int y=gy<0?0:gy;y<s->h;y++)sky_bgr(pixels+(s->h-1-y)*3,soil);
    const size_t bytes=(size_t)s->h*3;
    u8 *dest=s->fb;
    for(int x=0;x<s->w;x++,dest+=bytes)memcpy(dest,pixels,bytes);
    return;
  }
#endif
  for(int y=0;y<limit;y+=2)rect(s,0,y,s->w,2,sky_band_color(y,gy,night,altitude));
  if(gy<s->h)rect(s,0,gy,s->w,s->h-gy,soil);
}
static void sky_clouds(Scr *s,int night){
  for(int c = 0; c < 5; c++){ int cx = LD(-2 * (c & 1)) + ((c * 97 + (int)(frame * (.12f + .05f * (c & 1))) - (int)(g_pan * .06f)) % 480) - 40;   /* drifting clouds */
    int cy=30+(c*23)%60;
    u32 shade=night?RGB(56,65,93):RGB(214,226,244);
    u32 mist=night?RGB(87,99,125):RGB(250,252,255);
    u32 rim=night?RGB(77,89,113):RGB(244,248,255);
    disc(s,cx,cy+3,13,shade);disc(s,cx+12,cy+6,9,shade);
    disc(s,cx,cy,14,mist);disc(s,cx+14,cy+3,11,rim);disc(s,cx-13,cy+4,10,rim);
  }
}
static void sky_pebbles(Scr *s,int gy){
  for(int x = -((int)g_pan % 23); x < s->w; x += 23) for(int c = 0; c < 4; c++){ int yy = gy + 6 + c * 13 + ((x * 5 + c * 3) & 7), xx = x + c * 9 + ((c * 11) & 7); rect(s, xx, yy, 3, 2, RGB(78, 52, 30)); px(s, xx + 1, yy - 1, RGB(138, 132, 120)); }   /* pebbles */
}
static void sky_sun(Scr *s,int night,int sx){
    if(night){disc(s,sx,44,46,RGB(64,77,117));disc(s,sx,44,36,RGB(132,151,183));disc(s,sx,44,28,RGB(214,220,228));disc(s,sx,44,22,RGB(240,240,233));}
    else{disc(s,sx,44,46,RGB(190,226,250));disc(s,sx,44,36,RGB(222,238,244));disc(s,sx,44,28,RGB(252,246,214));disc(s,sx,44,22,RGB(255,245,190));}
}
static void paint_sky(const View *v,int live){
  Scr *s=v->s;int gy=VY(v,MX_ROWS);float k=v->ppc/8.0f;
  int night=world.level>=MX_CH3_START;
  snowcap_prepare();
  draw_sky_base(s,gy,night,mx_mountain_altitude(&world));
  sky_sun(s,night,330+LD(10)-(int)(g_pan*.02f));
  if(live)sky_clouds(s,night);
  ridge(v,gy,LD(-8),0,night?RGB(64,74,103):RGB(156,180,220),night?RGB(72,83,115):RGB(176,201,232));        /* far mountains, hazed */
  for(int i=0;i<41;i++){int wx=i*24;float height=snowcap_h[i];
    if(height>150){int x=WXS(v,wx)+LD(-8),y=gy-(int)(height*k);
      rect(s,x-2,y+(int)(10*k)-1,5,2,night?RGB(149,163,195):RGB(230,238,250));
      rect(s,x-1,y+(int)(2*k),3,2,night?RGB(187,198,219):RGB(244,248,255));
    }
  }
  ridge(v,gy,LD(-4),1,night?RGB(53,67,91):RGB(150,178,214),night?RGB(62,75,104):RGB(170,198,230));
  for(int wx = 0; wx < 960; wx += 26){ int h = 22 + (int)(hsh_(wx, 7) % 46); int x = WXS(v, wx) + LD(-4), y = gy - (int)((48 + h * .6f) * k); rect(s,x,y,(int)(18*k)+1,gy-y,night?RGB(46,57,81):RGB(162,190,222));
    for(int wy = y + 3; wy < gy - 6; wy += 4) if(hsh_(wx,wy)&1)rect(s,x+2,wy,2,2,night?RGB(244,203,125):RGB(190,214,236)); }   /* distant city, with lit windows */
  ridge(v,gy,0,2,night?RGB(50,97,91):RGB(142,208,112),night?RGB(30,68,69):RGB(90,168,84));                                                       /* rolling green hills */
  for(int wx = 14; wx < 960; wx += 58 + (int)(hsh_(wx, 3) % 40)){ if(wx > 520 && wx < 880) continue;           /* round trees */
    float hh = 22 + sinf(wx * .013f) * 18, sc = .8f + (hsh_(wx, 1) % 5) * .12f; int x = WXS(v, wx), y = gy - (int)(hh * k); u32 lc=(hsh_(wx,2)&1)?(night?RGB(34,77,64):RGB(63,158,74)):(night?RGB(38,88,70):RGB(76,174,80));
    rect(s, x - (int)(3 * k), y - (int)(8 * sc * k), (int)(6 * k) + 1, (int)(12 * sc * k), RGB(107, 74, 43));
    disc(s, x, y - (int)(20 * sc * k), (int)(16 * sc * k), lc); disc(s, x - (int)(10 * sc * k), y - (int)(12 * sc * k), (int)(11 * sc * k), lc); disc(s, x + (int)(10 * sc * k), y - (int)(12 * sc * k), (int)(11 * sc * k), lc);
    disc(s,x-(int)(4*sc*k),y-(int)(24*sc*k),(int)(7*sc*k),night?RGB(53,113,85):RGB(96,196,98)); }
  for(int y = gy, c = 0; y < s->h; y += 10, c++){ int d = c > 12 ? 12 : c; rect(s, 0, y, s->w, 10, RGB(123 - d * 4, 84 - d * 3, 52 - d * 2)); }   /* soil #7b5434 -> #4d311d */
  if(live)sky_pebbles(s,gy);
  rect(s, 0, gy - 2, s->w, 4, RGB(79, 156, 59)); rect(s, 0, gy - 3, s->w, 1, RGB(105, 187, 79)); rect(s, 0, gy + 2, s->w, 2, RGB(44, 110, 48));
  for(int wx = 0; wx < 960; wx += 5){ if(wx % 3 == 0) continue; int x = WXS(v, wx), h = 3 + (int)(hsh_(wx, 6) % 5); if(x >= 0 && x < s->w) rect(s, x, gy - h + 2, 2, h, (hsh_(wx, 5) & 1) ? RGB(63, 138, 49) : RGB(95, 177, 74)); }   /* grass blades */
  for(int c = 0; c < 30; c++){ int wx = (int)(hsh_(c, 31) % 960); if(wx > 40 && wx < 200) continue; static const u32 fl[3] = {RGB(255, 107, 138), RGB(255, 210, 63), RGB(255, 255, 255)}; rect(s, WXS(v, wx), gy - 2, 2, 2, fl[c % 3]); }   /* flowers */
  for(int wx = 300; wx < 560; wx += 18){ int x = WXS(v, wx), w = (int)(8 * k), top = gy - (int)(20 * k); rect(s, x, top, w + 1, (int)(22 * k), RGB(138, 122, 90)); rect(s, x + 1, top + 1, w - 1, (int)(22 * k) - 2, RGB(232, 220, 196)); }   /* the picket fence */
  rect(s, WXS(v, 300), gy - (int)(14 * k), (int)(260 * k), (int)(4 * k) + 1, RGB(232, 220, 196)); rect(s, WXS(v, 300), gy - (int)(6 * k), (int)(260 * k), (int)(4 * k) + 1, RGB(232, 220, 196));
}

/* Each eye and the touch screen have independent depth and projection.
   Cache the landscape only where the cloud and pebble bands are disjoint
   from everything drawn after them. The tallest ridge is 193 world pixels,
   clouds end by row 92, and pebbles start five rows below the horizon. */
typedef struct {
  int width,ppc,ox,gy,night,altitude,cel,far_dx,near_dx;
  float cx;
} N3SkyKey;
typedef struct {
  N3SkyKey key;
  int valid,sun;
  u8 pixels[400*240*3];
} N3Sky;
static void draw_sky(const View *v){
  Scr *s=v->s;
  int gy=VY(v,MX_ROWS);
  if((s!=&top&&s!=&bot)||s->h!=240||(s->w!=400&&s->w!=320)||
     (v->ppc!=3&&v->ppc!=4)||gy<194){
    paint_sky(v,1);
    return;
  }
  static N3Sky views[3];
  N3Sky *sky=&views[s==&bot?2:(g_sgn>0)];
  N3SkyKey key={s->w,v->ppc,v->ox,gy,world.level>=MX_CH3_START,
                mx_mountain_altitude(&world),cel_active,
                LD(-8),LD(-4),v->cx};
  int sun=330+LD(10)-(int)(g_pan*.02f);
  Scr cached={sky->pixels,s->w,240};
  if(!sky->valid||memcmp(&sky->key,&key,sizeof key)){
    /* A walking camera can change every frame. Keep the last stable
       view instead of paying a copy for a single use. */
    if(s==&bot && v->cx!=-24.0f){
      paint_sky(v,1);
      return;
    }
    View tmp=*v;
    tmp.s=&cached;
    paint_sky(&tmp,0);
    sky->key=key;
    sky->valid=1;
  }else if(sky->sun!=sun){
    /* Only the sun or moon moves within the cached landscape.
       Restore its previous 93 x 91 bounding box from one gradient column.
       BGR8 is stored upside down, with three consecutive bytes per pixel. */
    u8 column[240*3];
    Scr strip={column,1,240};
    draw_sky_base(&strip,gy,key.night,key.altitude);
    for(int x=sky->sun-46;x<=sky->sun+46;x++)if((unsigned)x<(unsigned)s->w)
      memcpy(cached.fb+(x*240+149)*3,column+149*3,91*3);
    sky_sun(&cached,key.night,sun);
  }
  sky->sun=sun;
  memcpy(s->fb,sky->pixels,(size_t)s->w*240*3);
  sky_clouds(s,key.night);
  sky_pebbles(s,gy);
}
static void draw_fore(const View *v){               /* grass blades and a fence post in front of everything: the nearest layer */
  Scr *s = v->s; int gy = VY(v, MX_ROWS);
  for(int x = -((int)g_pan % 18) - 18; x < s->w + 18; x += 18){ int h = 6 + ((x * 7 + 3) & 7), sw = (int)(sinf(frame * .05f + x) * 1.5f);
    rect(s, x + sw, gy - h + 6, 2, h, RGB(48, 140, 52)); rect(s, x + 4 + sw, gy - h / 2 + 6, 2, h / 2, RGB(70, 170, 70)); }
}
/* Tight three-band contact shadow, not a solid rectangular sticker. */
static void draw_shadow(const View *v,int cx,int cy_ground,int w){
  if(w<2)w=2;
  rect(v->s,cx-w/2,cy_ground,w,1,RGB(37,55,43));
  rect(v->s,cx-w*2/5,cy_ground+1,w*4/5,1,RGB(24,38,35));
  rect(v->s,cx-w/3,cy_ground+2,w*2/3,1,RGB(47,64,48));
}

/* The 8x8 paintCell patterns are box-filtered once per zoom and art style.
   Each packed texel uses one alpha byte and three BGR bytes per tone. */
enum { N3_TILE_TONES = 4 };
static const int tile_brightness[N3_TILE_TONES] = {256, 204, 115, 92};
typedef struct { u8 b, g, r; } TileBgr;
typedef struct { TileBgr bgr[N3_TILE_TONES * 9]; u8 alpha[9]; } Tile3;
typedef struct { TileBgr bgr[N3_TILE_TONES * 16]; u8 alpha[16]; } Tile4;
static Tile3 tiles3[MX_NMAT][4][3];
static Tile4 tiles4[MX_NMAT][4][3];
static unsigned tile_ready;
/* Transparent texels and solid black (the empty value in the wall layer)
   must go through the live painter. Check both normal and cracked tones. */
static u8 tile_live[2][MX_NMAT];
#ifdef MX_NATIVE_POLISH_WORK
static unsigned n3_tile_scaled_texels, n3_tile_cached_texels[N3_TILE_TONES];
static void (*n3_tile_draw_override)(Scr *, int, int, int, int, int, int, int);
#endif
static void tile_build(int p){
  int slot = p == 4 ? 1 : 0;
  if(tile_ready & (1u << slot)) return;
  memset(tile_live[slot],0,sizeof tile_live[slot]);
  static const int VO[4] = {0, -9, 7, -4};
  for(int m = 1; m < MX_NMAT; m++) for(int v = 0; v < 4; v++) for(int d = 0; d < 3; d++){
    TileBgr *bgr = slot ? tiles4[m][v][d].bgr : tiles3[m][v][d].bgr;
    u8 *alpha = slot ? tiles4[m][v][d].alpha : tiles3[m][v][d].alpha;
    float T[64][4]; memset(T, 0, sizeof T);
    const uint8_t *bc = mx_material_rgb(m); int o = VO[v];
#define CL(x) ((x) < 0 ? 0 : (x) > 255 ? 255 : (x))
#define SH(a) {(float)CL(bc[0] + o + (a)), (float)CL(bc[1] + o + (a)), (float)CL(bc[2] + o + (a)), 1.0f}
    float base[4] = SH(0), dark[4] = SH(-38), lite[4] = SH(32);
#define HEX(h) {(float)((h) >> 16), (float)(((h) >> 8) & 255), (float)((h) & 255), 1.0f}
#define FILL(c, X, Y, W, H, A) { float cc_[4] = {(c)[0], (c)[1], (c)[2], (A)}; for(int yy = (Y); yy < (Y) + (H); yy++) for(int xx = (X); xx < (X) + (W); xx++) if(xx >= 0 && xx < 8 && yy >= 0 && yy < 8){ float *q = T[yy * 8 + xx], a = cc_[3]; for(int k = 0; k < 3; k++) q[k] = q[k] * q[3] * (1 - a) + cc_[k] * a, q[k] = q[3] * (1 - a) + a > 0 ? q[k] / (q[3] * (1 - a) + a) : 0; q[3] = q[3] * (1 - a) + a; } }
    float white[4] = {255, 255, 255, 1}, black[4] = {17, 17, 17, 1}, mort[4] = HEX(0xbcab9b), red[4] = HEX(0x7a1010), pink[4] = HEX(0xff9a9a), gry[4] = HEX(0x555555), pale[4] = HEX(0xd7e1ec), tint[4] = {60, 120, 150, 1}, crk[4] = {20, 10, 5, 1}, blk[4] = {0, 0, 0, 1};
    float mid[4] = SH(-12);
    if(m == 1){ FILL(base, 0, 0, 8, 8, 1); FILL(dark, 2, 0, 1, 8, 1); FILL(dark, 5, 0, 1, 8, 1); FILL(lite, 0, 0, 8, 1, 1); FILL(dark, 0, 7, 8, 1, 1); if(v == 2) FILL(dark, 3, 3, 2, 2, 1); }
    else if(m == 2){ FILL(mort, 0, 0, 8, 8, 1); FILL(base, 0, 0, 7, 3, 1); FILL(base, 0, 4, 3, 3, 1); FILL(base, 4, 4, 4, 3, 1); FILL(lite, 0, 0, 7, 1, 1); FILL(lite, 0, 4, 3, 1, 1); FILL(lite, 4, 4, 4, 1, 1); FILL(dark, 0, 2, 7, 1, 1); FILL(dark, 0, 6, 3, 1, 1); FILL(dark, 4, 6, 4, 1, 1); }
    else if(m == 3){ FILL(base, 0, 0, 8, 8, 1); FILL(lite, 0, 0, 8, 1, 1); FILL(lite, 0, 0, 1, 8, 1); FILL(dark, 0, 7, 8, 1, 1); FILL(dark, 7, 0, 1, 8, 1); FILL(dark, 2 + v, 3, 1, 1, 1); FILL(lite, 5 - v % 2, 5, 1, 1, 1); FILL(dark, 4, 2 + v % 2, 1, 1, 1); }
    else if(m == 4){ FILL(base, 0, 0, 8, 8, .5f); FILL(white, 1, 1, 1, 4, .85f); FILL(white, 2, 1, 1, 1, .7f); FILL(white, 5, 5, 1, 2, .5f); FILL(tint, 0, 7, 8, 1, .5f); FILL(tint, 7, 0, 1, 8, .5f); }
    else if(m == 5){ FILL(base, 0, 0, 8, 8, 1); FILL(white, 0, 3, 8, 2, 1); FILL(black, 1, 3, 1, 2, 1); FILL(black, 3, 3, 1, 2, 1); FILL(black, 5, 3, 1, 2, 1); FILL(red, 0, 7, 8, 1, 1); FILL(pink, 0, 0, 8, 1, 1); FILL(gry, 3, 0, 2, 1, 1); }
    else if(m == 7){ FILL(dark, 0, 0, 8, 8, 1); FILL(base, 1, 1, 6, 6, 1); FILL(lite, 1, 1, 6, 1, 1); FILL(lite, 1, 1, 1, 3, 1); FILL(white, 2, 2, 2, 1, .85f); FILL(white, 2, 3, 1, 1, .85f); FILL(dark, 5, 6, 2, 1, 1); FILL(dark, 0, 0, 1, 1, 1); FILL(dark, 7, 0, 1, 1, 1); FILL(dark, 0, 7, 1, 1, 1); FILL(dark, 7, 7, 1, 1, 1); }
    else if(m == 8){ FILL(base, 0, 0, 8, 8, 1); for(int k = 0; k < 11; k++){ int pxx = (k * 5 + v * 3) % 8, pyy = (k * 3 + v * 7 + (k >> 2)) % 8; if(k & 1) FILL(lite, pxx, pyy, 1, 1, 1) else FILL(dark, pxx, pyy, 1, 1, 1) } FILL(lite, 0, 0, 8, 1, 1); FILL(dark, 0, 7, 8, 1, 1); }
    else { FILL(base, 0, 0, 8, 8, 1); FILL(lite, 0, 0, 8, 1, 1); FILL(dark, 0, 7, 8, 1, 1); FILL(dark, 7, 0, 1, 8, 1); FILL(pale, 1, 1, 1, 1, 1); FILL(pale, 6, 1, 1, 1, 1); FILL(dark, 1, 6, 1, 1, 1); FILL(dark, 6, 6, 1, 1, 1); FILL(mid, 3, 3, 2, 2, 1); }
    if(d >= 1){ float *cr = m == 4 ? white : crk; float a = m == 4 ? .9f : .75f; FILL(cr, 2, 1, 1, 3, a); FILL(cr, 3, 4, 2, 1, a); FILL(cr, 5, 5, 1, 3, a); }
    if(d >= 2){ float *cr = m == 4 ? white : crk; float a = m == 4 ? .9f : .85f; if(m != 4) FILL(blk, 0, 0, 8, 8, .22f); FILL(cr, 0, 2, 3, 1, a); FILL(cr, 4, 0, 1, 3, a); FILL(cr, 1, 5, 4, 1, a); FILL(cr, 6, 3, 1, 4, a); }
    if(m != 4) for(int y = 0; y < 8; y++) for(int x = 0; x < 8; x++){            /* the web's diagonal light: warm top-left, cool shadow bottom-right */
      float g = (x * .35f + y) / (8 * 1.35f), *q = T[y * 8 + x]; float a, c0, c1, c2;
      if(g < .5f){ a = .22f * (1 - g / .5f); c0 = 255; c1 = 248; c2 = 225; } else { a = .26f * ((g - .5f) / .5f); c0 = 20; c1 = 15; c2 = 60; }
      q[0] += (c0 - q[0]) * a; q[1] += (c1 - q[1]) * a; q[2] += (c2 - q[2]) * a; }
    for(int j = 0; j < p; j++) for(int i = 0; i < p; i++){                        /* box filter 8x8 -> p x p */
      float x0 = i * 8.0f / p, x1 = (i + 1) * 8.0f / p, y0 = j * 8.0f / p, y1 = (j + 1) * 8.0f / p, sr = 0, sg = 0, sb = 0, sa = 0, sw = 0;
      for(int yy = (int)y0; yy < (int)ceilf(y1) && yy < 8; yy++) for(int xx = (int)x0; xx < (int)ceilf(x1) && xx < 8; xx++){
        float wx = (xx + 1 < x1 ? xx + 1 : x1) - (xx > x0 ? xx : x0), wy = (yy + 1 < y1 ? yy + 1 : y1) - (yy > y0 ? yy : y0), w = wx * wy, *q = T[yy * 8 + xx];
        sr += q[0] * q[3] * w; sg += q[1] * q[3] * w; sb += q[2] * q[3] * w; sa += q[3] * w; sw += w; }
      float al = sa / sw, r = sa > 0 ? sr / sa : 0, g2 = sa > 0 ? sg / sa : 0, b2 = sa > 0 ? sb / sa : 0;
      uint8_t ink[3]={(uint8_t)r,(uint8_t)g2,(uint8_t)b2};
      if(cel_active)mx_art_color(ink);
      const int pos = j * p + i;
      alpha[pos] = (u8)(al * 255 + .5f);
      if(alpha[pos]<250 || (ink[0]|ink[1]|ink[2])<2)tile_live[slot][m]=1;
      for(int tone = 0; tone < N3_TILE_TONES; tone++){
        const int dm = tile_brightness[tone];
        bgr[tone * p * p + pos] = (TileBgr){ink[2] * dm >> 8, ink[1] * dm >> 8, ink[0] * dm >> 8};
      }
    }
  }
  tile_ready |= 1u << slot;
}
/* Clip the known tile footprint once, then walk the column-major BGR
   bytes directly. Both stereo eyes avoid repeated pixel edge tests and
   address multiplication. The old path remains for byte-exact host A/B. */
#ifndef MX_N3DS_TILE_CLIP_RANGES
#define MX_N3DS_TILE_CLIP_RANGES 1
#endif
/* one voxel: dm = brightness in 1/256ths (damage tint, dim), per-pixel alpha for glass */
static void draw_tile(Scr *s, int sx, int sy, int p, int m, int v, int d, int dm){
#ifdef MX_NATIVE_POLISH_WORK
  if(n3_tile_draw_override){n3_tile_draw_override(s,sx,sy,p,m,v,d,dm);return;}
#endif
#if MX_N3DS_TILE_CLIP_RANGES
  if(sx >= s->w || sy >= s->h || sx <= -p || sy <= -p) return;
  const int i0 = sx < 0 ? -sx : 0, j0 = sy < 0 ? -sy : 0;
  const int i1 = sx + p > s->w ? s->w - sx : p;
  const int j1 = sy + p > s->h ? s->h - sy : p;
#endif
  int tone;
  switch(dm){
    case 256: tone = 0; break;
    case 204: tone = 1; break;
    case 115: tone = 2; break;
    case 92: tone = 3; break;
    default: tone = -1; break;
  }
  const TileBgr *bgr = p == 4 ? tiles4[m][v][d].bgr : tiles3[m][v][d].bgr;
  const u8 *alpha = p == 4 ? tiles4[m][v][d].alpha : tiles3[m][v][d].alpha;
  if(tone > 0)bgr += tone * p * p;
#if MX_N3DS_TILE_CLIP_RANGES
  for(int i = i0; i < i1; i++){
    u8 *q = s->fb + (((sx + i) * s->h) + (s->h - sy - j1)) * 3;
    for(int j = j1 - 1; j >= j0; j--, q += 3){
#else
  for(int i = 0; i < p; i++){
    int X = sx + i; if((unsigned)X >= (unsigned)s->w) continue;
    for(int j = 0; j < p; j++){
      int Y = sy + j; if((unsigned)Y >= (unsigned)s->h) continue;
      u8 *q = s->fb + ((X * s->h) + (s->h - 1 - Y)) * 3;
#endif
      const int pos = j * p + i, a = alpha[pos];
      if(!a) continue;
      const TileBgr c = bgr[pos];
      int b = c.b, g = c.g, r = c.r;
      if(tone < 0){
#ifdef MX_NATIVE_POLISH_WORK
        n3_tile_scaled_texels++;
#endif
        b = b * dm >> 8; g = g * dm >> 8; r = r * dm >> 8;
        if(a >= 250){
          if(b > 255)b = 255;
          if(g > 255)g = 255;
          if(r > 255)r = 255;
        }
      }
#ifdef MX_NATIVE_POLISH_WORK
      else n3_tile_cached_texels[tone]++;
#endif
      if(a >= 250){ q[0] = (u8)b; q[1] = (u8)g; q[2] = (u8)r; }
      else { q[0] = (u8)((q[0] * (255 - a) + b * a) / 255); q[1] = (u8)((q[1] * (255 - a) + g * a) / 255); q[2] = (u8)((q[2] * (255 - a) + r * a) / 255); }
    }
  }
}
/* Compute the two brightness multipliers once per draw, not for every
   standing voxel and every bit of flying rubble. Keeps the same float
   evaluation order, all color channels and both 3DS stereo eyes. */
#ifndef MX_N3DS_TILE_DIM_CACHE
#define MX_N3DS_TILE_DIM_CACHE 1
#endif
/* Most rubble voxels are off the visible camera after a tower topples.
   Drawing an entirely offscreen tile does no useful work. Keep the exact
   per-pixel clipping path for every tile intersecting a display edge. */
#ifndef MX_N3DS_RUBBLE_CULL
#define MX_N3DS_RUBBLE_CULL 1
#endif
/* Skip the full rigid chunk when its radius lies wholly outside the stereo
   viewport. The 4-cell guard keeps edge fragments, rounding and wobble
   silhouettes; visible cells retain the unmodified precise rasterizer. */
#ifndef MX_N3DS_CHUNK_VIS_CULL
#define MX_N3DS_CHUNK_VIS_CULL 1
#endif
/* Match the stationary blocks' damage texture after a chunk breaks loose.
   This only selects an existing texture variant; no extra atlas/RAM. */
#ifndef MX_N3DS_RUBBLE_DAMAGE
#define MX_N3DS_RUBBLE_DAMAGE 1
#endif
enum { CELLS_ALL, CELLS_STATIC, CELLS_LIVE };
static void draw_cell_layer(const View *v,int layer,int left,int end){
#if MX_N3DS_TILE_DIM_CACHE
  const int dim_normal=(int)(256 * g_dim);
  const int dim_cracked=(int)(256 * g_dim * .8f);
#endif
  int p = v->ppc;
  tile_build(p);
  static float minv[MX_NMAT]; static int mready;
  if(!mready){ for(int m = 1; m < MX_NMAT; m++) minv[m] = 1.0f / (float)mx_material_hp(m); mready = 1; }
  const int sw = v->s->w, sh = v->s->h;
  const int wob = world.wob_on;
  const int margin = wob ? MX_WOB_MAX_OFFSET_CELLS : 2;
  /* Inverse projection can round a visible cell onto the exclusive high
     bound. Leave one more column and row there while wobble is active. */
  const int high_margin = margin + (wob != 0);
  int x0=(int)floorf(v->cx-v->ox/(float)p)-margin;
  int x1=(int)ceilf(v->cx+(sw-v->ox)/(float)p)+high_margin;
  int y0=(int)floorf(v->cy-v->oy/(float)p)-margin;
  int y1=(int)ceilf(v->cy+(sh-v->oy)/(float)p)+high_margin;
  if(x0<0)x0=0; if(x1>MX_COLS)x1=MX_COLS;
  if(y0<0)y0=0; if(y1>MX_ROWS)y1=MX_ROWS;
  static MxTileRows rows;
  mx_tile_rows_sync(&rows,world.grid);
  for(int y=y0;y<y1;y++) for(int k=0;k<rows.count[y];k++){
    int x=rows.columns[y][k];
    if(x<x0)continue;
    if(x>=x1)break;
    int i=y*MX_COLS+x,m=world.grid[i];
    if(layer!=CELLS_ALL){
      int live=tile_live[p==4][m] || (x>=left&&x<end);
      if(live!=(layer==CELLS_LIVE))continue;
    }
    float fx = x, fy = y;
    if(wob){ fx += RTOF(world.ox[i]); fy += RTOF(world.oy[i]); }
    int sx = VX(v, fx), sy = VY(v, fy);
    if(sx + p < 0 || sx >= sw || sy + p < 0 || sy >= sh) continue;
    float r = RTOF(world.hp[i]) * minv[m];
    int dd = r > .66f ? 0 : r > .33f ? 1 : 2;
#if MX_N3DS_TILE_DIM_CACHE
    int dm = world.brk[i] ? dim_cracked : dim_normal;
#else
    int dm = (int)(256 * g_dim * (world.brk[i] ? .8f : 1.0f));
#endif
    draw_tile(v->s, sx, sy, p, m, ((x * 374761393u + y * 668265263u) >> 13) & 3, dd, dm);
  }
  if(layer==CELLS_STATIC)return;
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    const MxChunk *ch = &world.chunks[c];
    if(!ch->active) continue;
#if MX_N3DS_CHUNK_VIS_CULL
    const int ccx=VX(v,RTOF(ch->x)),ccy=VY(v,RTOF(ch->y));
    const int reach=(int)(RTOF(ch->rad)*p)+4*p+6;
    if(ccx+reach<0 || ccx-reach>=sw || ccy+reach<0 || ccy-reach>=sh)
      continue; /* no visible fragment in this rigid body */
#endif
    if(g_dim>=1.0f){
      MxSwing streaks[2];
      const int count=mx_swing_trails(ch,streaks);
      for(int i=0;i<count;i+=mx_opt_fx_stride(&console_opt)){
        const MxSwing *t=&streaks[i];
        const int x=VX(v,RTOF(t->x)),y=VY(v,RTOF(t->y));
        if(x<0||x>=sw||y<0||y>=sh)continue;
        line(v->s,VX(v,RTOF(t->tx)),VY(v,RTOF(t->ty)),x,y,RGB(255,239,200));
      }
    }
    for(int k = 0; k < ch->count; k++){
      const MxCell *a = &ch->cells[k];
      if(a->dead) continue;
      const int sx=VX(v,RTOF(a->wx))-p/2, sy=VY(v,RTOF(a->wy))-p/2;
#if MX_N3DS_RUBBLE_CULL
      if(sx+p<=0 || sx>=sw || sy+p<=0 || sy>=sh+3)continue;
#endif
      const int fuse=mx_fuse_visual(a);
#if MX_N3DS_RUBBLE_CULL
      if(sy>=sh&&!fuse)continue;
#endif
#if MX_N3DS_RUBBLE_DAMAGE
      const float health=RTOF(a->h)*minv[a->m];
      const int damage=health>.66f?0:health>.33f?1:2;
#else
      const int damage=0;
#endif
      draw_tile(v->s, sx, sy, p, a->m, (k * 7 + 3) & 3, damage,
#if MX_N3DS_TILE_DIM_CACHE
        dim_normal
#else
        (int)(256 * g_dim)
#endif
      );
      if(fuse){
        rect(v->s,sx,sy-2,p,1,fuse==2?RGB(255,72,42):RGB(255,190,52));
        px(v->s,sx+p/2,sy-3,RGB(255,247,210));
      }
    }
  }
}
static void draw_cells(const View *v){ draw_cell_layer(v,CELLS_ALL,0,0); }
static void draw_rooms(const View *v){                  /* the wallpaper behind the voxels; only where nothing has knocked it out */
  static const unsigned char PAP[4][3] = { { 238, 214, 170 }, { 200, 225, 205 }, { 225, 190, 205 }, { 190, 205, 235 } };
  int p = v->ppc;
  int x0=(int)floorf(v->cx-v->ox/(float)p)-2;
  int x1=(int)ceilf(v->cx+(v->s->w-v->ox)/(float)p)+2;
  int y0=(int)floorf(v->cy-v->oy/(float)p)-2;
  int y1=(int)ceilf(v->cy+(v->s->h-v->oy)/(float)p)+2;
  if(x0<0)x0=0; if(x1>MX_COLS)x1=MX_COLS;
  if(y0<0)y0=0; if(y1>MX_ROWS)y1=MX_ROWS;
  for(int y=y0;y<y1;y++){
    int sy=VY(v,(float)y);
    int x=x0;
    while(x<x1){
      int i = y * MX_COLS + x, n = world.paper[i];
      if(!n || world.grid[i]){
#ifndef MX_REFERENCE_ROOM_WORDS
        if(!(i&3)&&x+3<x1&&mx_room_hidden4(world.paper+i,world.grid+i)){x+=4;continue;}
#endif
        ++x;continue;
      }
      int x2 = x; while(x2 < x1 && world.paper[y * MX_COLS + x2] == n && !world.grid[y * MX_COLS + x2]) x2++;
      int sx = VX(v, (float)x), w = VX(v, (float)x2) - sx; const unsigned char *c = PAP[(n - 1) & 3]; float g = g_dim;
      rect(v->s, sx, sy, w, p, RGB((int)(c[0] * g), (int)(c[1] * g), (int)(c[2] * g)));
      if(p >= 3) for(int k = 0; k < w; k += 10) rect(v->s, sx + k, sy, 1, p, RGB((int)(c[0] * g * .93f), (int)(c[1] * g * .93f), (int)(c[2] * g * .93f)));   /* wallpaper stripes */
      if(y + 1 >= MX_ROWS || !world.paper[(y + 1) * MX_COLS + x]) rect(v->s, sx, sy + p - 1, w, 1, RGB((int)(c[0] * g * .7f), (int)(c[1] * g * .7f), (int)(c[2] * g * .7f)));
      if(world.paper_torn && p>=3){
        /* A damaged edge costs at most two short lines per room run. */
        u32 rip=RGB((int)(c[0]*g*.62f),(int)(c[1]*g*.62f),(int)(c[2]*g*.62f));
        if(x>0&&!world.paper[i-1])rect(v->s,sx,sy,1,p,rip);
        if(x2<MX_COLS&&!world.paper[y*MX_COLS+x2])rect(v->s,sx+w-1,sy,1,p,rip);
      }
      x = x2;
    }
  }
}
/* Window frames, interior props and roof bevels make the shared core's rooms
   read as furnished buildings rather than plain voxel silhouettes. Geometry
   remains destructible: room-paper checks reveal damage and walls occlude props. */
static void draw_facades(const View *v){
  static const u32 GLASS[4] = {
    RGB(120,180,223), RGB(255,207,133), RGB(130,207,193), RGB(162,175,222)
  };
  int p=v->ppc;
  for(int r=0;r<world.nrooms;r++){
    const MxRoom *rm=&world.rooms[r];
    if(rm->w<6 || rm->h<5) continue;
    if(VX(v,(float)(rm->x+rm->w))<-4 || VX(v,(float)rm->x)>v->s->w+4 ||
       VY(v,(float)(rm->y+rm->h))<-4 || VY(v,(float)rm->y)>v->s->h+4) continue;
    int n=rm->w>=18 ? 3 : rm->w>=11 ? 2 : 1;
    for(int k=0;k<n;k++){
      int wx=rm->x + rm->w*(2*k+1)/(2*n), wy=rm->y+rm->h/2;
      int idx=wy*MX_COLS+wx;
      if(world.grid[idx] || !world.paper[idx]) continue;
      int ww=(rm->w>=10 ? 4 : 3)*p, hh=(rm->h>=7 ? 4 : 3)*p;
      int x=VX(v,(float)wx)-ww/2, y=VY(v,(float)wy)-hh/2;
      if(x+ww<-3 || x>v->s->w+3 || y+hh<-3 || y>v->s->h+3) continue;
      int lit=((r+k+world.level)%5)==0, night=world.level>=MX_CH3_START;
      u32 glass=lit ? RGB(255,209,116) : night ? RGB(100,140,193) : GLASS[(r+k)&3];
      rect(v->s,x-2,y-2,ww+4,hh+4,RGB(25,27,42));
      rect(v->s,x-1,y-1,ww+2,hh+2,RGB(230,222,200));
      rect(v->s,x,y,ww,hh,glass);
      rect(v->s,x+1,y+1,ww/3,hh/3,RGB(227,242,250));  /* glass glare */
      rect(v->s,x+ww/2,y,2,hh,RGB(246,236,207));
      rect(v->s,x,y+hh/2,ww,2,RGB(246,236,207));
      rect(v->s,x-p/2,y+hh+1,ww+p,2,RGB(123,92,77));
      rect(v->s,x,y+2,1,hh-3,RGB(172,54,83)); rect(v->s,x+ww-1,y+2,1,hh-3,RGB(172,54,83));
      if(lit) rect(v->s,x+ww/2+2,y+hh/2+2,ww/3,2,RGB(255,237,182));
    }
    if(rm->w>=9 && rm->h>=6){
      int cx=rm->x+2, cy=rm->y+rm->h-2, idx=cy*MX_COLS+cx;
      if(cy<MX_ROWS && !world.grid[idx] && world.paper[idx]){
        int x=VX(v,(float)cx), y=VY(v,(float)cy);
        rect(v->s,x,y,3*p,p,RGB(102,53,81)); rect(v->s,x,y-1,3*p,1,RGB(231,151,132));
        rect(v->s,x,y+p,2,p,RGB(57,42,51)); rect(v->s,x+3*p-2,y+p,2,p,RGB(57,42,51));
        rect(v->s,x+p,y-2*p,p,p,RGB(255,225,138)); rect(v->s,x+p+p/2,y-p,1,p,RGB(75,54,64));
      }
    }
  }
}
/* A BGR8 screen is stored in vertical columns. Cache contiguous opaque runs
   in framebuffer order. Transparent glass, moving tiles and fallen chunks
   must still blend against the current sky and wallpaper every frame. */
enum { N3_WALL_RUNS=2048, N3_ROOM_BYTES=offsetof(MxWorld,paper)+sizeof world.paper-offsetof(MxWorld,rooms) };
typedef struct {
  int level,district,style,ox,oy,ppc,width;
  float cx,cy;
  uint32_t revision;
} WallKey;
typedef struct {
  WallKey key;
  int age,left,end,count;
  u8 grid[sizeof world.grid],rooms[N3_ROOM_BYTES];
  u8 pixels[400*240*3];
  struct {unsigned offset,size;} runs[N3_WALL_RUNS];
} WallLayer;
static WallLayer walls[2];

static int wall_runs(WallLayer *layer,unsigned size){
  const u8 *p=layer->pixels;
  int n=0;
  for(unsigned i=0;i<size;){
    if(!(p[i]|p[i+1]|p[i+2])){
      /* Skip eight blank pixels at a time across the open sky. */
      if(!(i&3) && i+24<=size){
        uint32_t group[6];
        memcpy(group,p+i,sizeof group);
        if(!(group[0]|group[1]|group[2]|group[3]|group[4]|group[5])){i+=24;continue;}
      }
      i+=3;continue;
    }
    unsigned begin=i;
    do{i+=3;}while(i<size && (p[i]|p[i+1]|p[i+2]));
    if(n==N3_WALL_RUNS)return 0;
    layer->runs[n].offset=begin;
    layer->runs[n++].size=i-begin;
  }
  layer->count=n;
  return 1;
}
static int draw_walls(const View *v){
  Scr *s=v->s;
  if((s!=&top&&s!=&bot)||s->h!=240||(s->w!=400&&s->w!=320)||
     (s==&bot&&v->cx!=-24.0f)||world.nrooms<2||g_dim!=1.0f)return 0;
  int l=MX_COLS,r=0;
  /* A moving block can cross into an adjacent column. Keep the full
     displacement on both sides in the original row-major draw order. */
  if(world.wob_on){
    if(!world.wob_indexed)return 0;
    for(int y=0;y<MX_ROWS;y++){
      if(world.wob_left[y]<l)l=world.wob_left[y];
      if(world.wob_end[y]>r)r=world.wob_end[y];
    }
    if(l<r){l-=MX_WOB_MAX_OFFSET_CELLS;r+=MX_WOB_MAX_OFFSET_CELLS;}
  }
  WallLayer *layer=&walls[s==&bot];
  WallKey key={world.level,world.district,cel_active,v->ox,v->oy,v->ppc,s->w,
               v->cx,v->cy,world.damage_revision};
  const u8 *rooms=(const u8 *)&world+offsetof(MxWorld,rooms);
  /* Defer rebuilding until the camera and damage have settled. Stagger
     the two screens so a cold start doesn't rasterize both caches at once. */
  const int ready=s==&top?2:3;
  if(!layer->age || memcmp(&key,&layer->key,sizeof key)){
    layer->key=key;
    layer->age=1;
    return 0;
  }
  if(layer->age<ready)layer->age++;
  if(layer->age<ready)return 0;
  if(layer->age==ready ||
     (l<r&&(l<layer->left||r>layer->end))||
     memcmp(layer->grid,world.grid,sizeof layer->grid)||
     memcmp(layer->rooms,rooms,N3_ROOM_BYTES)){
    /* The extra four columns give the moving strip room to grow. */
    layer->left=l-4;layer->end=r+4;
    Scr target={layer->pixels,s->w,s->h};
    View view=*v;view.s=&target;
    unsigned bytes=s->w*s->h*3;
    memset(target.fb,0,bytes);
    draw_rooms(&view);
    draw_facades(&view);
    draw_cell_layer(&view,CELLS_STATIC,layer->left,layer->end);
    if(!wall_runs(layer,bytes))layer->count=-1;
    memcpy(layer->grid,world.grid,sizeof layer->grid);
    memcpy(layer->rooms,rooms,N3_ROOM_BYTES);
    layer->age=ready+1;
  }
  if(layer->count<0)return 0; /* Too many disjoint spans for this view. */
  for(int i=0;i<layer->count;i++){
    unsigned at=layer->runs[i].offset;
    memcpy(s->fb+at,layer->pixels+at,layer->runs[i].size);
  }
  draw_cell_layer(v,CELLS_LIVE,layer->left,layer->end);
  return 1;
}
static void draw_roof_trim(const View *v){
  int p=v->ppc;
  for(int r=0;r<world.nrooms;r++){
    const MxRoom *rm=&world.rooms[r];
    int roof=rm->y-3; if(roof<1 || rm->w<5) continue;
    int upper=0;
    for(int j=0;j<world.nrooms;j++) if(j!=r){
      const MxRoom *o=&world.rooms[j];
      if(o->y<rm->y && o->x<rm->x+rm->w && rm->x<o->x+o->w){upper=1;break;}
    }
    if(upper) continue;
    for(int x=rm->x-1;x<=rm->x+rm->w;x++){
      if(x<0 || x>=MX_COLS)continue;
      int i=roof*MX_COLS+x;
      if(!world.grid[i] || world.grid[i-MX_COLS])continue;
      int sx=VX(v,(float)x),sy=VY(v,(float)roof);
      if(sx<-p || sx>=v->s->w || sy<-p || sy>=v->s->h)continue;
      rect(v->s,sx,sy,p,1,RGB(255,226,158));
      rect(v->s,sx+p-1,sy+1,1,p-1,RGB(66,46,65));
    }
  }
}
static void draw_street_dressing(const View *v){
  int p=v->ppc,x=VX(v,34.0f),y=VY(v,(float)MX_ROWS);
  if(x<-30 || x>v->s->w+30 || y<0 || y>v->s->h+30)return;
  rect(v->s,x-2,y-15*p,4,15*p,RGB(55,60,77));
  rect(v->s,x-4,y-15*p-3,9,3,RGB(30,33,49));
  disc(v->s,x,y-15*p+1,5,RGB(255,222,156));
  rect(v->s,x-3,y-15*p-1,7,2,RGB(255,240,191));
  rect(v->s,x+5,y-8*p,26,16,RGB(50,32,43));
  rect(v->s,x+6,y-8*p+1,24,14,RGB(252,239,210));
  text(v->s,x+8,y-8*p+4,"RENT?",1,RGB(150,45,62));
}
static void draw_landlords(const View *v){
  const int last_target=world.state==MX_PLAY && mx_targets_alive(&world)==1;
  for(int i = 0; i < world.ntargets; i++){
    const MxTarget *t = &world.targets[i];
    if(!t->alive) continue;
    real ox, oy; mx_target_offset(&world, t, &ox, &oy);
    int p = v->ppc, fc = t->face < 0 ? -1 : 1, stun = t->stun > 0, wind = t->wind > 0, swing = t->swing > 0;
    int x = VX(v, RTOF(t->x + ox)), y = VY(v, RTOF(t->y + oy));
    /* Covers the extended club, health bar and hats in both stereo eyes. */
    if(x < -p*12 || x >= v->s->w+p*12 || y < -p*10 || y >= v->s->h+p*7)continue;
    /* Each suited landlord has planted legs, a contact shadow and a short
       alternating stride while patrolling. No sprite buffers or textures. */
    const int walking=t->mv && !stun;
    const int gait=(int)(RTOF(t->wk)*14.0f);
    const int stride=walking?((gait>>2)&1 ? 1 : -1)*((p+1)/2):0;
    const int lift=walking ? ((gait>>3)&1):0;
    const int base=y+p*3/2;
    rect(v->s,x-p,base+1,p*2+2,2,RGB(40,64,30));
    rect(v->s,x-p/2-1+stride,base-p/2-lift,p/2+2,p,RGB(36,39,54));
    rect(v->s,x+p/2-1-stride,base-p/2-(walking?1-lift:0),p/2+2,p,RGB(29,31,45));
    rect(v->s,x-p/2-2+stride,base+p/2-lift,p/2+3,2,RGB(18,20,29));
    rect(v->s,x+p/2-2-stride,base+p/2-(walking?1-lift:0),p/2+3,2,RGB(18,20,29));
    /* Two separate jacket sleeves, with the near elbow/hand connected
       to the windup or strike. All geometry stays behind the suit. */
    int reach=wind?-p*3:swing?-p/3:p;
    int elbowx=x+fc*(p*3/2+1),elbowy=y+p/3;
    int handx=x+fc*(wind?p*2:swing?p*4:p*2),handy=y+reach;
    line(v->s,x-fc*p,y,x-fc*p*2,y+p,RGB(29,34,47));
    line(v->s,x-fc*p*2,y+p,x-fc*p*2,y+p*2,RGB(76,88,107));
    line(v->s,x+fc*p,y,elbowx,elbowy,RGB(25,30,43));
    line(v->s,elbowx,elbowy,handx,handy,RGB(75,84,106));
    rect(v->s,handx-1,handy-1,3,3,RGB(245,197,155));
    rect(v->s, x - p - 1, y - p / 2 - 1, p * 2 + 2, p * 2 + 2, RGB(14, 14, 22));   /* suit outline */
    rect(v->s, x - p, y - p / 2, p * 2, p * 2, t->kind == LK_BAT ? RGB(47, 93, 58) : t->kind == LK_THROWER ? RGB(58, 74, 122) : t->kind == LK_BOSS ? RGB(28, 28, 36) : t->kind == LK_SPRINTER ? RGB(122, 90, 28) : t->kind == LK_HEALER ? RGB(244, 244, 244) : t->kind == LK_SHIELD ? RGB(51, 65, 63) : RGB(60, 70, 90));   /* suit */
    if(p>=3){
      /* Tailored coat edges and pocket; no texture atlas allocations. */
      rect(v->s,x-p,y-p/2+1,1,p+1,RGB(104,117,140));
      rect(v->s,x+p-2,y+p/2,2,p/2,RGB(34,38,53));
      rect(v->s,x-p+2,y+p/2,p/2,1,RGB(115,91,87));
    }
    rect(v->s, x - p / 3, y - p / 2, p * 2 / 3 + 1, p, RGB(255, 255, 255)); rect(v->s, x - 1 + 0, y - p / 2, 1, p + 1, RGB(209, 43, 43));   /* shirt + tie */
    rect(v->s, x - p / 3 - 1, y - p / 2, 1, p, RGB(34, 40, 56)); rect(v->s, x + p / 3 + 1, y - p / 2, 1, p, RGB(34, 40, 56));                 /* lapels */
    rect(v->s, x - p, y + p * 3 / 2 - 1, p * 2, 1, RGB(20, 22, 32)); rect(v->s, x - p, y - p / 2, 1, p * 2, RGB(86, 96, 120));                  /* trouser hem, lit sleeve edge */
    disc(v->s, x, y - p, p + 1, RGB(14, 14, 22)); disc(v->s, x, y - p, p, stun ? RGB(232, 176, 144) : RGB(240, 200, 160)); disc(v->s, x - p / 3, y - p - p / 3, p / 2, RGB(250, 222, 190)); px(v->s, x + fc * p / 2, y - p / 2, RGB(214, 140, 120));   /* head: outline, highlight, cheek */
    if(stun){ for(int k = -1; k <= 1; k += 2){ int ex = x + k * p / 2, ey = y - p; line(v->s, ex - 1, ey - 1, ex + 1, ey + 1, RGB(20, 20, 20)); line(v->s, ex + 1, ey - 1, ex - 1, ey + 1, RGB(20, 20, 20)); }
      for(int k = 0; k < 3; k++){ int a = (frame * 3 + k * 85) & 255; px(v->s, x + (a < 128 ? a - 64 : 192 - a) * p / 12, y - p * 3 - 3 - (k & 1), RGB(255, 235, 90)); } }
    else { int ey = y - p - p / 4, ex = p / 2 + 1;                                                                                           /* round glasses: dark rims, white glint, bridge */
      for(int k = -1; k <= 1; k += 2){ rect(v->s, x + k * ex - 1, ey - 1, 3, 3, RGB(30, 30, 40)); px(v->s, x + k * ex, ey, RGB(210, 235, 255)); }
      rect(v->s, x - ex + 1, ey, ex * 2 - 2, 1, RGB(30, 30, 40));
      rect(v->s, x - p / 2, y - p / 2 - 1, p + 1, 1, RGB(60, 40, 30)); }                                                                     /* moustache */
    rect(v->s, x - p - 1, y - p * 2, p * 2 + 2, 2, RGB(16, 14, 14)); rect(v->s, x - p - 1, y - p * 2, p * 2 + 2, 1, RGB(58, 46, 34));          /* fedora brim, lit edge */
    rect(v->s, x - p / 2 - 1, y - p * 3, p + 2, p + 1, RGB(34, 30, 28)); rect(v->s, x - p / 2 - 1, y - p * 3, 1, p + 1, RGB(66, 56, 46));      /* crown */
    rect(v->s, x - 1, y - p * 3, 2, 1, RGB(14, 12, 12));                                                                                    /* pinch */
    rect(v->s, x - p / 2 - 1, y - p * 2 - 3, p + 2, 2, t->kind == LK_BAT ? RGB(42, 138, 42) : t->kind == LK_THROWER ? RGB(58, 106, 209) : (t->kind == LK_BOSS || t->kind == LK_SPRINTER) ? RGB(255, 210, 63) : t->kind == LK_HEALER ? RGB(47, 191, 74) : t->kind >= LK_BAT ? RGB(138, 143, 153) : RGB(150, 40, 40));   /* hat band */
    if(t->kind < LK_BAT || t->kind == LK_WALKER){ int bx = x + fc * (p + p / 2 + 1), by = y + p; rect(v->s, bx - p / 2 - 1, by - 1, p + 3, p + 2, RGB(30, 18, 6)); rect(v->s, bx - p / 2, by, p + 1, p, RGB(122, 74, 34)); rect(v->s, bx, by - 2, 1, 2, RGB(30, 18, 6)); px(v->s, bx, by + 1, RGB(255, 210, 63)); }   /* briefcase */
    if(t->kind == LK_HEALER){ rect(v->s, x - 1, y - p / 2, 2, p + 1, RGB(47, 191, 74)); rect(v->s, x - p / 2, y, p, 2, RGB(47, 191, 74)); }   /* green cross */
    if(t->armor){ int sx = x + fc * p * 2; rect(v->s, sx - 2, y - p, 5, p * 2 + 2, RGB(20, 20, 20)); rect(v->s, sx - 1, y - p + 1, 3, p * 2, RGB(154, 164, 178)); }   /* riot shield */
    if(t->hpmax > 1){ int bw = t->hpmax * 5; rect(v->s, x - bw / 2 - 1, y - p * 4 - 3, bw + 2, 5, RGB(0, 0, 0)); for(int k = 0; k < t->hpmax; k++) rect(v->s, x - bw / 2 + k * 5, y - p * 4 - 2, 4, 3, k < t->hp ? RGB(232, 64, 64) : RGB(85, 85, 34)); }   /* health bar */
    if(t->kind == LK_BAT){                                                  /* the club: up, or swung out flat */
      int hx = x + fc * p, hy = y, ex = swing ? x + fc * p * 4 : x + fc * p * 3, ey = swing ? y + p / 2 : y - p * 3;
      line(v->s, hx, hy, ex, ey, RGB(90, 52, 20)); line(v->s, hx, hy + 1, ex, ey + 1, RGB(185, 122, 60)); line(v->s, hx + 1, hy, ex + 1, ey, RGB(185, 122, 60));
    } else if(t->kind == LK_THROWER || t->kind == LK_BOSS){                 /* briefcase: raised over the head to throw */
      int bx = wind ? x + fc * p : swing ? x + fc * p * 3 : x + fc * p * 2, by = wind ? y - p * 4 : swing ? y : y + p / 2;
      rect(v->s, bx - p, by - p / 2, p * 2, p + 1, RGB(58, 34, 12)); rect(v->s, bx - p + 1, by - p / 2 + 1, p * 2 - 2, p - 1, RGB(122, 74, 34)); px(v->s, bx, by, RGB(255, 210, 63));
      if(wind) textc(v->s, x, y - p * 6, "!", 2, RGB(255, 210, 63));
    } else if(t->kind == LK_WALKER || t->kind == LK_SHIELD || t->kind == LK_SPRINTER){   /* papers in his hand */
      int bx = swing ? x + fc * p * 3 : x + fc * p * 2; rect(v->s, bx - p / 2, y, p, p + 1, RGB(255, 255, 255)); rect(v->s, bx - p / 2, y + 1, p, 1, RGB(42, 138, 42));
    }
    /* Walkers and sprinters get the same readable pre-hit tell as throwers. */
    if(wind && t->kind != LK_THROWER && t->kind != LK_BOSS)
      textc(v->s,x,y-p*6,"!",2,RGB(255,210,63));
    /* Gold locator persists after the rare collapse-survivor toast.
       Drawn only for this single exceptional enemy, in both stereo eyes. */
    if(t->collapse_rolled==2)
      textc(v->s,x,y-p*7,"!",2,RGB(255,210,63));
    if(last_target && t->collapse_rolled!=2)
      textc(v->s,x,y-p*7,"LAST",1,RGB(255,126,176));
  }
}
/* briefcases in the air (Batter Up), and the pink bounce pads of walk levels: chevrons float up from each */
static void draw_cases(const View *v){
  for(int i = 0; i < MX_MAX_CASES; i++){
    const MxCase *c = &world.cases[i]; if(!c->active) continue;
    int x = VX(v, RTOF(c->x)), y = VY(v, RTOF(c->y)), p = v->ppc, turn = (int)(RTOF(c->rot) * 2) & 3, w = p * 2, h = p * 3 / 2 + 1; if(turn & 1){ int q = w; w = h; h = q; }
    rect(v->s, x - w / 2 - 1, y - h / 2 - 1, w + 2, h + 2, RGB(30, 18, 6)); rect(v->s, x - w / 2, y - h / 2, w, h, RGB(122, 74, 34)); rect(v->s, x - 1, y - h / 2, 2, h, RGB(255, 210, 63));
  }
}
static void draw_pads(const View *v){
  int p=v->ppc;
  for(int i=0;i<world.npads;i++){
    const MxPad *pd=&world.pads[i];int first,span=mx_pad_live_run(&world,pd,&first);
    if(!span)continue;
    int cx=VX(v,first+span*.5f),cy=VY(v,(float)pd->y);
    int half=span*p/2;if(half>p*5/4)half=p*5/4;
    for(int k=0;k<3;k++){
      int q=mx_pad_phase(world.time,k),yy=cy-2*p-q*6*p/60;
      u32 col=q<10||q>=50?RGB(220,100,145):q<20||q>=40?RGB(255,158,200):RGB(255,255,255);
      line(v->s,cx-half,yy+p/2,cx,yy-p/2,col);
      line(v->s,cx,yy-p/2,cx+half,yy+p/2,col);
    }
  }
}
static void draw_man(const View *v){
  const MxMan *m = &world.man;
  if(m->mode == MAN_NONE || m->mode == MAN_WAIT) return;
  int p = v->ppc, x = VX(v, RTOF(m->x)), y = VY(v, RTOF(m->y)), face = 1, fr;
  if(m->mode == MAN_WALK){                                                   /* on his own feet: the turning frames step him along, three quarters of the sling size */
    if(m->hurtCd > 0 && (frame & 2)) return;
    int q = (p * 3 + 2) / 4, phase = mx_walk_anim_phase(m);
    int wf = MSF_SPIN_6 + (m->turn_ticks ? mx_walk_turn_offset(m) :
                              phase == 0 ? -1 : phase == 2 ? 1 : 0);
    int fc = mx_walk_render_face(m) < 0 ? -1 : 1;
    const MsFrame *f = mx_man_frame(wf + (man_fur ? MSF_NBASE : 0),cel_active);
    int ground_y = VY(v, RTOF(m->y) + 2.375f);
    int fy = ground_y - (int)lroundf(RTOF(mx_walk_foot_lift(m)) * p);
    /* Keep a planted contact cue beneath the walking body while gait and
       punch lunge move the rendered sprite. Project separately in each eye. */
    if(m->gr){
      int half = p * 3 / 2;
      if(half < 1) half = 1;
      rect(v->s, x - half, ground_y + 1, half * 2 + 1, 2,
           RGB(44, 44, 56));
    }
    int lunge = (int)lroundf(RTOF(mx_walk_punch_lunge(m)) * p);
    blit_frame(v->s, wf, x + fc*lunge, fy - fdiv4((f->h - f->ay) * q), q, fc);
    int punch_stage=mx_walk_punch_fx_stage(m);
    if(punch_stage)for(int k=-punch_stage;k<=punch_stage;k++){
      real dx,dy;mx_walk_punch_fx_point(m,k,&dx,&dy);
      px(v->s,VX(v,RTOF(m->x+dx)),VY(v,RTOF(m->y+dy)),
         punch_stage==3?RGB(255,255,255):punch_stage==2?RGB(214,218,227):RGB(151,163,181));
    }
    return;
  }
  if(m->mode == MAN_FLY){ face = m->face < 0 ? -1 : 1; fr = m->dive ? MSF_DIVE : (((frame >> 2) & 1) ? MSF_FLY_A : MSF_FLY_B); }
  else if(m->mode == MAN_STUCK){ disc(v->s, x, y, p * 2, RGB(110, 255, 90)); fr = ((frame >> 3) & 1) ? MSF_STUCK_A : MSF_STUCK_B; }
  else if(dragging) fr = MSF_DRAG;
  else fr = mi_frame(&mi, frame);                                            /* idle gags */
  if(m->mode == MAN_FLY || (m->mode == MAN_AIM && dragging)){                  /* a soft shadow on the ground, smaller and fainter the higher he is */
    float hg = (MX_ROWS - RTOF(m->y)) / 40.0f; if(hg < 0) hg = 0; if(hg > 1) hg = 1;
    int rw = (int)(p * 6 * (1.0f - 0.55f * hg)), sy2 = VY(v, (float)MX_ROWS) + 1;
    for(int k = -2; k <= 2; k++){ int hw = rw * (3 - (k < 0 ? -k : k)) / 3; rect(v->s, x - hw, sy2 + k, hw * 2, 1, RGB(20 + (int)(30 * hg), 40 + (int)(40 * hg), 40 + (int)(30 * hg))); }
  }
  { float a = 0;
    if(m->mode == MAN_FLY) a = (m->dive ? RTOF(m->spin) : RTOF(m->ang)) * face; else if(m->mode == MAN_STUCK) a = RTOF(mx_man_wobble(m)) * 0.17f;
    int roll=mx_rear_roll_offset(m);
    if(roll)blit_frame_rot(v->s,MSF_SPIN_6+roll,x,y,p,face,a+1.57079632679f*face);
    else if(a > 0.03f || a < -0.03f) blit_frame_rot(v->s, fr, x, y, p, face, a); else blit_frame(v->s, fr, x, y, p, face); }
  if(m->inf > 0 && (m->mode == MAN_AIM || m->mode == MAN_FLY)){
    /* Small, lower-torso-only pressure volume (never a face-sized circle).
       Reuse the exact selected outfit/Wolfman skin in the existing 3-tone
       sprite palette, with contour/crease detail at native resolution. */
    const float f=RTOF(m->inf);
    const int rx=(int)(p*(2.7f+2.0f*f)+0.5f);
    const int ry=(int)(p*(2.5f+1.9f*f)+0.5f);
    const int bx=x+face*(int)(p*(1.3f*f+.32f*f*f)+0.5f);
    const int by=y+2*p+(int)(p*(.7f*f+.45f*RTOF(m->by))+0.5f);
    if(!man_tone_ready)apply_outfit(0);
    oval(v->s,bx,by,rx+1,ry+1,man_tone[2][1]);
    oval(v->s,bx,by,rx,ry,man_tone[0][2]);
    oval(v->s,bx-face,by-1,rx>2?rx-2:rx,ry>2?ry-2:ry,man_tone[0][1]);
    oval(v->s,bx-face*rx/3,by-ry/3,rx/4+1,ry/5+1,man_tone[0][3]);
    if(p>=3){
      /* A little boxer seam, navel, and lateral tension strokes make the
         inflation legible without increasing its silhouette size. */
      const int hem=by+ry*2/3;
      line(v->s,bx-rx/2,hem-2,bx,hem+1,man_tone[0][6]);
      line(v->s,bx,hem+1,bx+rx/2,hem-2,man_tone[0][6]);
      rect(v->s,bx+face*rx/3,by+ry/7,2,2,man_tone[0][2]);
      px(v->s,bx+face*rx/3-face,by+ry/7-1,man_tone[0][3]);
      if(f>.35f){
        line(v->s,bx+face*rx*2/3,by-ry/3,
             bx+face*rx*3/4,by-ry/7,man_tone[0][2]);
        line(v->s,bx+face*rx*3/4,by+ry/6,
             bx+face*rx*2/3,by+ry/3,man_tone[0][2]);
      }
      if(man_fur){
        px(v->s,bx-rx/3,by+ry/4,man_tone[0][3]);
        px(v->s,bx+rx/4,by-ry/5,man_tone[0][3]);
      }
    }
  }
}
/* chapter 2 pneumatic tubes: a balloon-held brass mouth to fly into, and the nozzle stub on the wall it posts you into */
static void draw_tubes(const View *v){
  Scr *s = v->s; int p = v->ppc;
  for(int i = 0; i < world.ntubes; i++){
    const MxTube *t = &world.tubes[i]; u32 c = tube_colors[i];
    int ax = VX(v, RTOF(t->ax)), ay = VY(v, RTOF(t->ay)), bx = VX(v, RTOF(t->bx)), by = VY(v, RTOF(t->by));
    int balx = ax + (int)(sinf(frame * .02f + i * 2) * 2), baly = ay - p * 31 / 4 + (int)(sinf(frame * .03f + i) * 2);
    line(s, balx - p, baly + p * 3, ax - p * 3 / 2, ay - p * 3, RGB(58, 42, 26)); line(s, balx + p, baly + p * 3, ax + p * 3 / 2, ay - p * 3, RGB(58, 42, 26));
    disc(s, balx, baly, p * 7 / 2 + 1, RGB(0, 0, 0)); disc(s, balx, baly, p * 7 / 2, c); disc(s, balx - p, baly - p * 3 / 2, p * 3 / 4 + 1, RGB(255, 255, 255));
    disc(s, ax, ay, p * 15 / 4, RGB(200, 154, 58)); disc(s, ax, ay, p * 13 / 4, c); disc(s, ax, ay, p * 11 / 4, RGB(42, 33, 24)); disc(s, ax, ay, p, c); disc(s, ax, ay, p / 2 + 1, RGB(42, 33, 24));
    rect(s, bx - p * 19 / 4, by - p * 3 / 2, p * 4, p * 3, RGB(200, 150, 58)); rect(s, bx - p * 9 / 2, by - p * 5 / 4, p * 7 / 2, p * 5 / 8 + 1, RGB(255, 224, 138));
    rect(s, bx - p * 3 / 4, by - p * 13 / 8, p * 3 / 2, p * 13 / 4, c);
    int stage=mx_tube_pulse_stage(t);
    if(stage){
      int r=p*4+(12-stage)*p/8,dist=p+(12-stage)*p/2;
      u32 glow=stage>=6?RGB(255,255,255):RGB(255,210,63);
      rect(s,ax-r,ay-1,2,2,glow);rect(s,ax+r-1,ay-1,2,2,glow);
      rect(s,ax-1,ay-r,2,2,glow);rect(s,ax-1,ay+r-1,2,2,glow);
      line(s,bx+dist,by-p,bx+dist,by+p,glow);
    }
  }
}
static void draw_sling(const View *v){
  int sx = VX(v, RTOF(MX_ANCHOR_X)), sy = VY(v, RTOF(MX_ANCHOR_Y)), p = v->ppc;
  rect(v->s, sx - p / 2, sy + p, p, VY(v, MX_ROWS) - sy - p, RGB(122, 82, 48));
  { int gy2 = VY(v, MX_ROWS), cx = sx - p * 9, cw = p * 4, ch = p * 5;                                   /* the can of beans on its plank */
    rect(v->s, cx - p * 2, gy2 - p, p * 8, p, RGB(138, 98, 58)); rect(v->s, cx - p * 2, gy2 - p, p * 8, 1, RGB(178, 138, 90));
    rect(v->s, cx, gy2 - p - ch, cw, ch, RGB(176, 32, 32)); rect(v->s, cx, gy2 - p - ch, 1, ch, RGB(226, 84, 70)); rect(v->s, cx + cw - 1, gy2 - p - ch, 1, ch, RGB(110, 18, 18));
    rect(v->s, cx, gy2 - p - ch + p, cw, ch - p * 2, RGB(240, 236, 224)); rect(v->s, cx + 1, gy2 - p - ch + p + ch / 4, cw - 2, 1, RGB(176, 32, 32));
    rect(v->s, cx, gy2 - p - ch, cw, 1, RGB(200, 200, 208)); rect(v->s, cx, gy2 - p - 1, cw, 1, RGB(200, 200, 208));
    for(int k = 0; k < 2; k++) disc(v->s, cx + cw / 2 + k * 3, gy2 - p - ch - 3 - ((frame >> 3) + k * 3) % 8, 2, RGB(170, 214, 90)); }
  if(world.man.mode == MAN_AIM){
    int mx_ = VX(v, RTOF(world.man.x)), my = VY(v, RTOF(world.man.y));
    line(v->s, sx - p, sy, mx_, my, RGB(42, 22, 10)); line(v->s, sx + p, sy, mx_, my, RGB(42, 22, 10));
  }
}
/* The left eye, right eye and touch screen share a ballistic trajectory.
   Reuse its world-space points without changing any projection or physics. */
#ifndef MX_N3DS_AIM_CACHE
#define MX_N3DS_AIM_CACHE 1
#endif
#if MX_N3DS_AIM_CACHE
static real n3_aim_x[39], n3_aim_y[39];
static int n3_aim_frame = -1, n3_aim_count;
#endif
static void draw_aim(const View *v){
  if(console_opt.no_guide || mx_tool_feedback(&world).phase != MX_SHOT_PULL) return;
#if MX_N3DS_AIM_CACHE
  if(n3_aim_frame != frame){
    n3_aim_frame = frame; n3_aim_count = 0;
    MxSlingShot shot = mx_sling_shot(&world);
    for(int k = 1; k < 40; k++){
      real ox, oy; mx_shot_point(&shot, R(0.075) * k, &ox, &oy);
      float fx = RTOF(ox), fy = RTOF(oy);
      int gx = (int)fx, gy = (int)fy;
      if(gx < 0 || gx >= MX_COLS || gy >= MX_ROWS) break;
      if(gy >= 0 && world.grid[gy * MX_COLS + gx]) break;
      n3_aim_x[n3_aim_count] = ox; n3_aim_y[n3_aim_count] = oy; n3_aim_count++;
    }
  }
#else
  MxSlingShot shot = mx_sling_shot(&world);
#endif
  for(int k = 1; k < 40; k++){
    real ox, oy;
#if MX_N3DS_AIM_CACHE
    if(k > n3_aim_count) break;
    ox = n3_aim_x[k - 1]; oy = n3_aim_y[k - 1];
#else
    mx_shot_point(&shot, R(0.075) * k, &ox, &oy);
    float fx = RTOF(ox), fy = RTOF(oy);
    int gx = (int)fx, gy = (int)fy;
    if(gx < 0 || gx >= MX_COLS || gy >= MX_ROWS) break;
    if(gy >= 0 && world.grid[gy * MX_COLS + gx]) break;
#endif
    rect(v->s, VX(v, RTOF(ox)) - 1, VY(v, RTOF(oy)) - 1, 3, 3, RGB(255, 255, 255));
  }
}
#ifndef MX_N3DS_PARTICLE_VIEW_CULL
#define MX_N3DS_PARTICLE_VIEW_CULL 1
#endif
#ifdef MX_N3DS_PARTICLE_BENCH
static unsigned n3_particles_rasterized; /* host diagnostic; zero runtime cost */
#endif
static void draw_parts(const View *v){
  /* The selected FX stride is fixed throughout this draw. Visit only
     the slots the old modulo filter would accept, in the same order. */
  const int stride=mx_opt_fx_stride(&console_opt),k=v->ppc>=4?2:1;
  const int limit=MX_N3DS_PARTICLE_BOUNDS?part_high_water:NP;
  for(int i=0;i<limit;i+=stride)if(parts[i].life>0){
    const Part *q = &parts[i]; int x = VX(v, q->x), y = VY(v, q->y);
#if MX_N3DS_PARTICLE_VIEW_CULL
    /* Hearts are <=10 px wide and glints have <=9 px arms.
       Conservatively skip only effects fully outside this stereo viewport. */
    if(x < -12 || x >= v->s->w+12 || y < -12 || y >= v->s->h+12) continue;
#endif
#ifdef MX_N3DS_PARTICLE_BENCH
    n3_particles_rasterized++;
#endif
    if(q->kind == 1){                                                        /* heart: two bumps and a point */
      rect(v->s, x - 2 * k, y - k, 2 * k, 2 * k, q->c); rect(v->s, x + 1, y - k, 2 * k, 2 * k, q->c);
      rect(v->s, x - 2 * k, y, 5 * k - (k - 1), k, q->c); rect(v->s, x - k, y + k, 3 * k, k, q->c); rect(v->s, x, y + 2 * k, k, k, q->c);
    } else if(q->kind == 2){                                                 /* sparkle: a four-point star that pulses */
      int r = (q->life > 8 ? 8 : q->life) * k / 2 + 1;
      rect(v->s, x - r, y, 2 * r + 1, 1, q->c); rect(v->s, x, y - r, 1, 2 * r + 1, q->c); rect(v->s, x - 1, y - 1, 3, 3, q->c);
    } else rect(v->s, x, y, 2, 2, q->c);
  }
  for(int i = 0; i < 4; i++) if(pops[i].life > 0){
    int k = v->ppc >= 4 ? 2 : 1; textc(v->s, VX(v, pops[i].x), VY(v, pops[i].y), pops[i].s, k, pops[i].c);
  }
}
static void draw_valve(const View *v){
  if(!world.valve_ok)return;
  if(dragging && world.valve_ok && world.man.mode == MAN_AIM && !world.man.seated){           /* ghost seat while a pull is in hand: a ring of dots */
    static const signed char RX[12] = { 100, 87, 50, 0, -50, -87, -100, -87, -50, 0, 50, 87 }, RY[12] = { 0, 50, 87, 100, 87, 50, 0, -50, -87, -100, -87, -50 };
    int gx = VX(v, RTOF(MX_VALVE_X)), gyy = VY(v, RTOF(MX_VALVE_Y)), rr = v->ppc * 5 / 2 + ((frame >> 3) & 1), on = (frame >> 2) & 1;
    for(int k = on; k < 12; k += 2) rect(v->s, gx + RX[k] * rr / 100 - 1, gyy + RY[k] * rr / 100 - 1, 2, 2, RGB(235, 245, 255));
  }
  int p = v->ppc, x = VX(v, RTOF(MX_VALVE_X)), y = VY(v, RTOF(MX_VALVE_Y)), gy = VY(v, (float)MX_ROWS);
  const MxMan *m = &world.man; int f = m->mode == MAN_AIM ? (int)(RTOF(m->inf) * 100) : 0;
  rect(v->s, x - p * 2, gy - 2, p * 4, 3, RGB(110, 115, 130));
  rect(v->s, x - p / 2 - 1, y + p, p + 2, gy - y - p, RGB(74, 85, 104));
  rect(v->s, x - p, y, p * 2, p * 2, world.valve_ok ? RGB(255, 160, 40) : RGB(130, 130, 140));                         /* nozzle */
  if(m->mode == MAN_AIM && f > 0){ rect(v->s, x - p * 5, y - p * 9, p * 10, p, RGB(20, 24, 40)); rect(v->s, x - p * 5 + 1, y - p * 9 + 1, f * (p * 10 - 2) / 100, p - 2, f < 50 ? RGB(125, 255, 90) : f < 80 ? RGB(255, 210, 63) : RGB(255, 70, 70)); }
}
static void draw_summit_flag(const View *v){
  if(world.level!=MX_MOUNTAIN_LEVEL||world.district!=MX_MOUNTAIN_STAGES-1)return;
  int x=VX(v,105),y=VY(v,9);rect(v->s,x,y-20,2,20,RGB(235,242,255));rect(v->s,x+2,y-20,15,8,world.summit_reached?RGB(125,255,90):RGB(255,210,63));
}
#ifdef MX_NATIVE_POLISH_WORK
static unsigned n3_bottom_world_draws;
#endif
static void draw_world(const View *v){
#ifdef MX_NATIVE_POLISH_WORK
  if(v->s==&bot)n3_bottom_world_draws++;
#endif
  draw_sky(v); draw_street_dressing(v);
  if(!draw_walls(v)){draw_rooms(v);draw_facades(v);draw_cells(v);}
  draw_roof_trim(v); draw_summit_flag(v); draw_landlords(v); draw_tubes(v); draw_pads(v); draw_cases(v); draw_sling(v); draw_valve(v); draw_aim(v);
  /* Bottom touch-screen camera: ground the sprite on the ledge he is
     standing on, including elevated debris, not only street level. */
  if(world.man.mode==MAN_WALK && world.man.gr)
    draw_shadow(v,VX(v,RTOF(world.man.x)),VY(v,RTOF(world.man.y)+2.375f)+1,v->ppc*5);
  draw_man(v); draw_parts(v);
}

/* Stereoscopic top screen.  The slider sets how strong the depth is; each layer gets a horizontal disparity D (px at full slider):
   D > 0 sits behind the screen (hills, sky), 0 is the screen plane (the blocks' front faces), D < 0 floats in front (landlords, man, sling, debris).
   The blocks also get a dark back layer a few px behind them, so every wall has visible thickness. */
static void draw_world_3d(const View *vt, int sgn, float sl){
  View a = *vt; g_sgn = sgn; g_sl = sl;
  #define DX(D) ((int)lroundf(sgn * (D) * sl * 0.5f))
  int stereo = sl > 0.03f;
  const MxMan *m = &world.man; float mxc = RTOF(m->x);
  float tp = (m->mode == MAN_FLY || m->mode == MAN_STUCK) ? (mxc - 20.0f) * 6.0f : 0.0f;   /* camera drift follows the flying man */
  if(sgn < 0) g_pan += (tp - g_pan) * .08f; /* one camera update per frame, not twice with stereoscopy */
  int fly = (m->mode == MAN_FLY) ? 1 : 0, dv = m->dive ? 3 : 0;
  a.ox = vt->ox + DX(14); draw_sky(&a); draw_street_dressing(&a);                                                   /* far plane (hills/clouds inside carry their own parallax) */
  a.ox=vt->ox;
  /* The stereo back faces can show through glass, so keep their original
     layer order. The touch screen and flat top can reuse opaque spans. */
  if(stereo || !draw_walls(&a)){
    a.ox = vt->ox + DX(8); draw_rooms(&a); draw_facades(&a);                               /* dressed interiors sit behind destructible front walls */
    if(stereo){ a.ox = vt->ox + DX(4); g_dim = .45f; draw_cells(&a); g_dim = 1.0f; }       /* back faces */
    a.ox = vt->ox; draw_cells(&a);
  }
  draw_roof_trim(&a); draw_summit_flag(&a);
  a.ox = vt->ox + DX(-3); draw_landlords(&a); draw_tubes(&a); draw_pads(&a); draw_cases(&a);
  a.ox = vt->ox + DX(-4); draw_sling(&a); draw_valve(&a);
  a.ox = vt->ox + DX(-5); draw_aim(&a);
  if(m->mode != MAN_NONE && m->mode != MAN_WAIT){                                         /* ground shadow stays on the ground plane, man lifts off it */
    a.ox=vt->ox;
    float foot=(m->mode==MAN_WALK && m->gr)?RTOF(m->y)+2.375f:(float)MX_ROWS;
    float height=fabsf(foot-RTOF(m->y));
    int width=(m->mode==MAN_WALK && m->gr)?vt->ppc*5:
      26-(int)(height*.3f>14.f?14.f:height*.3f);
    draw_shadow(&a,VX(&a,mxc),VY(&a,foot)-1,width);
  }
  a.ox = vt->ox + DX(-7 - fly * 2 - dv); draw_man(&a);                                    /* he comes out of the screen when flying, further when diving */
  a.ox = vt->ox + DX(-10); draw_parts(&a);
  a.ox = vt->ox + DX(-16); draw_fore(&a);                                                 /* grass in the face */
  #undef DX
}

/* ---------------------------------------------------------------- HUD / panels */
static int alive(void){ return mx_targets_alive(&world); }
static void draw_hud(const View *camera){
  /* One 7,200-cell scan per eight frames, shared by both stereo eyes. */
  if(hud_sample != (frame >> 3)){
    int left=mx_cells_left(&world), base=cells0>0 ? cells0 : 1;
    hud_wrecked=100-left*100/base;
    if(hud_wrecked<0)hud_wrecked=0;
    if(hud_wrecked>100)hud_wrecked=100;
    hud_sample=frame >> 3;
  }
  rect(&top, 0, 0, 400, 24, RGB(15, 18, 30)); rect(&top, 0, 0, 400, 12, RGB(24, 28, 46)); rect(&top, 0, 23, 400, 1, RGB(255, 210, 63));
  char b[48];
  text(&top, 6, 8, "LV", 2, RGB(255, 210, 63)); itoa_(world.level + 1, b); text(&top, 30, 8, b, 2, RGB(255, 210, 63));
  int namex=world.level>=99?70:56;
  text(&top,namex,8,mx_stage_name(&world),world.man.mode==MAN_WALK||mx_level_stage_count(world.level)>1?1:2,RGB(255,255,255));
  if(mx_level_stage_count(world.level)>1){if(world.level==MX_MOUNTAIN_LEVEL)snprintf(b,sizeof b,"%d/%d  %s %d FT",world.district+1,MX_MOUNTAIN_STAGES,mx_metro_tower_height(&world)?"ROOF":"ALT",mx_metro_tower_height(&world)?mx_metro_tower_height(&world):mx_mountain_altitude(&world));else snprintf(b,sizeof b,"STAGE %d/%d",world.district+1,mx_level_stage_count(world.level));text(&top,144,18,b,1,RGB(255,210,63));}
  if(world.man.mode == MAN_WALK && world.state == MX_PLAY){                               /* walk levels: the clock */
    int k = (int)(RTOF(world.man.wt) * 100.0f / MX_WALK_T); if(k < 0) k = 0; if(k > 100) k = 100;
    rect(&top, 250, 6, 142, 12, RGB(255, 255, 255)); rect(&top, 251, 7, 140, 10, RGB(40, 40, 50)); rect(&top, 251, 7, k * 140 / 100, 10, k > 30 ? RGB(125, 255, 90) : RGB(255, 74, 74));
    snprintf(b,sizeof b,"%ds",mx_walk_seconds_left(&world.man));
    text(&top,206,8,b,1,k>30?RGB(255,255,255):RGB(255,100,100));
  }
  rect(&top, 5, 29, 123, 13, RGB(18, 24, 42));
  rect(&top, 5, 29, 123, 1, RGB(255, 210, 63));
  text(&top, 8, 32, "WRECKED", 1, RGB(236, 228, 207));
  rect(&top, 54, 33, 69, 5, RGB(55, 58, 78));
  rect(&top, 54, 33, hud_wrecked*69/100, 5, hud_wrecked>70 ? RGB(255, 88, 91) : hud_wrecked>35 ? RGB(255, 210, 63) : RGB(125, 255, 90));
  /* Separate the demolition score meter from the eviction victory goal.
     Render the same short objective stages as DS/Dreamcast, including the
     next-district wait and the direction of the final remaining landlord. */
  if(world.state==MX_PLAY){
    MxObjective objective=mx_objective_snapshot(&world);
    const char *label=mx_objective_label(objective.phase);
    if(objective.phase==MX_OBJ_EVICT)
      snprintf(b,sizeof b,"%s %d/%d",label,objective.remaining,objective.total);
    else if(objective.phase==MX_OBJ_LAST && objective.direction)
      snprintf(b,sizeof b,"%s %c",label,objective.direction<0?'<':'>');
    else snprintf(b,sizeof b,"%s",label);
    rect(&top,202,29,192,16,RGB(18,24,42));
    rect(&top,202,29,192,1,RGB(255,210,63));
    text(&top,208,33,b,1,objective.phase==MX_OBJ_LAST?RGB(255,126,176):
         objective.phase==MX_OBJ_SECURE||objective.phase==MX_OBJ_DISTRICT?
         RGB(125,255,90):RGB(255,210,63));
  }
  rect(&top, 0, 216, 400, 24, RGB(15, 18, 30)); rect(&top, 0, 228, 400, 12, RGB(10, 12, 22)); rect(&top, 0, 216, 400, 1, RGB(255, 138, 138));
  text(&top, 6, 224, "MEN", 2, RGB(190, 190, 190)); itoa_(world.men, b); text(&top, 40, 224, b, 2, RGB(255, 255, 255));
  text(&top, 80, 224, "LANDLORDS", 2, RGB(255, 138, 138)); sprintf(b, "%d/%d", alive(), world.ntargets); text(&top, 168, 224, b, 2, RGB(255, 255, 255));
  sprintf(b, "%06d", world.score); text(&top, 394 - tw(b, 2), 224, b, 2, RGB(255, 255, 255));
  if(world.combo > 1 && world.combo_left > 0){
    rect(&top, 6, 27, 188, 14, RGB(27, 16, 43)); text(&top, 12, 30, mx_combo_taunt(world.combo), 1, RGB(255, 126, 176));
    rect(&top, 6, 41, (int)(188 * RTOF(world.combo_left) / 2.5f), 2, RGB(255, 210, 63)); }
  /* Read the shared engine's cached moving-charge count (no second
     physics scan, no extra framebuffer, no sprite atlas). */
  if(world.state==MX_PLAY && world.tnt_live){
    int urgent=world.tnt_soonest<=8;
    rect(&top,246,49,148,19,RGB(50,29,27));
    rect(&top,246,49,3,19,urgent && (frame&4)?RGB(255,65,55):RGB(255,188,70));
    snprintf(b,sizeof b,"TNT FUSE x%d%s",world.tnt_live,urgent?" !":"");
    text(&top,256,55,b,1,urgent?RGB(255,129,94):RGB(255,211,137));
  }
  /* Project the active navigation goal through its actual depth plane.
     Last landlord uses the actor plane; the summit flag uses the wall plane.
     Keep the existing HUD-safe playfield insets. */
  if(world.state==MX_PLAY){
    MxObjective obj=mx_objective_snapshot(&world);
    real x,y;
    if(mx_objective_locator(&world,&obj,&x,&y)){
      View actor=*camera;
      if(obj.phase==MX_OBJ_LAST){
        real ox,oy;mx_target_offset(&world,&world.targets[obj.target_index],&ox,&oy);x+=ox;y+=oy;
        actor.ox-=(int)lroundf(g_sgn*3.0f*g_sl*0.5f);
      }
      MxObjectiveEdge edge=mx_objective_edge_inset(
        VX(&actor,RTOF(x)),VY(&actor,RTOF(y)),400,240,54,30,30,10,10);
      if(edge.dir){
        const char *word=mx_objective_hint(obj.phase,edge.dir,0);
        const u32 color=obj.phase==MX_OBJ_SUMMIT?RGB(255,210,63):RGB(255,126,176);
        int cx=edge.x<30?30:edge.x>370?370:edge.x;
        rect(&top,cx-29,edge.y-9,58,18,RGB(18,24,42));
        rect(&top,cx-29,edge.y-9,58,2,color);
        textc(&top,cx,edge.y-4,word,1,color);
      }
    }
  }
  /* The new Wolfman tactical card appears only during the original 2.4s
     level banner. A cheap screen-space rectangle, no extra atlas/heap. */
  if(app==ST_PLAY && world.banner>0 && world.state==MX_PLAY &&
     world.man.mode==MAN_AIM && !dragging){
    rect(&top,45,60,310,27,RGB(19,23,38));
    rect(&top,45,60,310,2,RGB(255,210,63));
    textc(&top,200,68,mx_stage_tactic(&world),1,RGB(255,210,63));
  }
  if(toast_t > 0 && toast_id >= 0){                                          /* achievement popup: drops in, gold frame, star badge, time bar */
    int t = toast_t, off = t < 10 ? (10 - t) * 5 : t > 140 ? (t - 140) * 5 : 0, y = 24 - off, x = 84, w = 232, h = 36;
    int oc = toast_id >= 100; u32 fc = oc ? RGB(125, 255, 90) : RGB(255, 210, 63);
    rect(&top, x - 2, y - 2, w + 4, h + 4, fc); rect(&top, x, y, w, h, RGB(22, 26, 48)); rect(&top, x, y, w, h / 2, RGB(32, 38, 68));
    disc(&top, x + 20, y + 18, 13, RGB(255, 236, 140)); disc(&top, x + 20, y + 18, 10, fc);
    star(&top, x + 20, y + 18, 7, RGB(60, 40, 10));
    const char *nm = oc ? mx_outfit(toast_id - 100)->name : mx_ach_name(toast_id); int k = tw(nm, 2) <= w - 52 ? 2 : 1;
    text(&top, x + 42, y + 6, oc ? "NEW OUTFIT" : "ACHIEVEMENT", 1, fc); text(&top, x + 42, y + 17 + (k == 1 ? 3 : 0), nm, k, RGB(255, 255, 255));
    rect(&top, x, y + h - 3, (w * (150 - t)) / 150, 3, fc);
    int gx = x - 20 + (t < 40 ? t * (w + 40) / 40 : 9999); if(gx < x + w) rect(&top, gx > x ? gx : x, y, 6, h - 3, RGB(70, 78, 112));   /* the glint */
  }
}
/* 4-point sparkle star built from rows: half-width (r-|dy|)^2 / r gives the concave points */
static void star(Scr *s, int cx, int cy, int r, u32 c){
  for(int dy = -r; dy <= r; dy++){ int a = r - abs(dy), hw = a * a / r; rect(s, cx - hw, cy + dy, hw * 2 + 1, 1, c); }
  disc(s, cx, cy, r / 2, c);
}
static void draw_end(void){
  if(world.state == MX_PLAY) return;
  int win=world.state==MX_WIN,missed_peak=mx_objective_missed_summit(&world);
  rect(&top, 90, 64, 220, 114, RGB(15, 18, 30));
  const char *result=win?(world.level==MX_MOUNTAIN_LEVEL?"SUMMIT CONQUERED!":"LEVEL CLEAR!"):
    missed_peak?"SUMMIT NOT REACHED":"OUT OF MEN";
  textc(&top,200,74,result,3,win?RGB(125,255,90):RGB(255,90,90));
  char b[32]; sprintf(b, "SCORE %d", world.score); textc(&top, 200, 98, b, 2, RGB(255, 255, 255));
  if(win){
    int n = mx_stars_for(&world);
    for(int i = 0; i < 3; i++) star(&top, 200 + (i - 1) * 30, 128, 10, i < n ? RGB(255, 210, 63) : RGB(60, 64, 78));
    if(world.level==MX_CH4_GATE&&mx_ch4_unlocked(&stats))textc(&top,200,146,"SECRET CITY UNLOCKED",1,RGB(125,255,90));
    else if(new_best && (frame & 16)) textc(&top, 200, 146, "NEW BEST!", 2, RGB(255, 126, 176));
  }
  if(missed_peak)textc(&top,200,146,"REACH FLAG ON FOOT",1,RGB(255,210,63));
  const char *prompt = "A = TRY AGAIN";
  if(win){
    prompt = "A = NEXT LEVEL";
    if(world.level == MX_NUM_LEVELS - 1) prompt = "ALL LANDLORDS EVICTED";
    else if(mx_is_contract(world.level) && mx_campaign_next(&stats, world.level) < 0) prompt = "A = CONTRACTS";
  }
  if(replay.playing)prompt=replay.ended?"X = WATCH AGAIN":"X = REPLAY SPEED";
  textc(&top, 200, 162, prompt, 2, RGB(255, 210, 63));
#if defined(__3DS__) && !MX_N3DS_NO_SAVE
  if(n3_save_status<0){
    rect(&top,90,178,220,20,RGB(15,18,30));
    textc(&top,200,184,"SD SAVE FAILED - CHECK CARD",2,RGB(255,90,90));
  }
#endif
  if(win){                                                                   /* two dancers, one on each side of the panel (the 32-beat loop in art/manidle.h) */
    int bob = (int)(fabsf(sinf(frame * .116f)) * 8);
    blit_frame(&top, mi_dance_frame(frame), 52, 150 - bob, 3, 1);
    blit_frame(&top, mi_dance_frame(frame + 14), 348, 150 - (int)(fabsf(sinf(frame * .116f + 1.3f)) * 8), 3, -1);
  } else blit_frame(&top, MSF_SAD, 52, 150, 3, 1);
}

/* ---------------------------------------------------------------- flow */
/* walk levels: touch buttons on the bottom screen while he is on foot (one finger at a time; the pad and face buttons do the same) */
static const struct { int x, w; const char *s; } WB[6] = { { 4, 44, "<" }, { 52, 44, ">" }, { 104, 52, "JUMP" }, { 160, 56, "PUNCH" }, { 220, 52, "SLAM" }, { 276, 40, "QUIT" } };
static int walk_btn_at(int tx, int ty){ if(ty < 196 || ty >= 236) return -1; for(int i = 0; i < 6; i++) if(tx >= WB[i].x && tx < WB[i].x + WB[i].w) return i; return -1; }
/* 3DS touchscreen pause actions. Separate 96 px wide targets fit inside
   the native 320x240 lower display; no extra texture or framebuffer. */
static const struct { int x,w; const char *name; } PAUSE3_BTNS[3] = {
  {8,96,"RESUME"}, {112,96,"RESTART"}, {216,96,"MENU"}
};
static int pause3_touch_at(int x,int y){
  if(y<188 || y>=238) return -1;
  for(int i=0;i<3;i++)
    if(x>=PAUSE3_BTNS[i].x && x<PAUSE3_BTNS[i].x+PAUSE3_BTNS[i].w)
      return i;
  return -1;
}
enum { RESULT_X=160, RESULT_Y=112, RESULT_SCALE=4 };
static int result_frame_id(void){return mx_result_frame_id(mx_result_controls_pose(&results));}
static const MsFrame *result_frame(void){
  return mx_man_frame(result_frame_id()+(man_fur?MSF_NBASE:0),cel_active);
}
static MxRbPoint result_point(int x,int y){
  return (MxRbPoint){(x-RESULT_X)*(256/RESULT_SCALE),(y-RESULT_Y)*(256/RESULT_SCALE)};
}
/* Both the active painter and picker resolve this exact atlas texel. */
static int result_texel(const MsFrame *f,MxRbPoint source,int *sx,int *sy){
  int u=source.x+256*f->ax,v=source.y+256*f->ay;
  if((unsigned)u>=(unsigned)f->w*256 || (unsigned)v>=(unsigned)f->h*256)return 0;
  *sx=u>>8;*sy=v>>8;
  return f->px[*sy*f->w+*sx];
}
static MxRbRegion result_pick(int x,int y){
  if(!results.pose.contacts || (unsigned)x>=320 || (unsigned)y>=240)return MX_RB_NONE;
  MxRbPoint src=mx_result_body_source(&results.body,result_point(x,y));
  int sx,sy;
  return result_texel(result_frame(),src,&sx,&sy)?mx_result_body_region(&results.body,src):MX_RB_NONE;
}
static void draw_result_bottom(void){
  const MsFrame *f=result_frame();
  rect(&bot,0,0,320,240,RGB(20,27,46));
  if(!replay.playing && mx_replay_available(&replay))
    textc(&bot,160,12,mx_replay_offer(&replay),1,RGB(255,210,63));
  oval(&bot,RESULT_X,209,43,3,RGB(9,13,23));
  if(!mx_result_body_active(&results.body))
    blit_frame(&bot,result_frame_id(),RESULT_X,RESULT_Y,4*RESULT_SCALE,1);
  else{
    int x0=RESULT_X-f->ax*RESULT_SCALE,y0=RESULT_Y-f->ay*RESULT_SCALE;
    for(int x=x0;x<x0+f->w*RESULT_SCALE;x++){
      if((unsigned)x>=(unsigned)bot.w)continue;
      for(int y=y0;y<y0+f->h*RESULT_SCALE;y++){
        if((unsigned)y>=(unsigned)bot.h)continue;
        MxRbPoint src=mx_result_body_source(&results.body,result_point(x,y));
        int sx,sy,c=result_texel(f,src,&sx,&sy);
        if(c)px(&bot,x,y,man_surface_color(f,sx,sy,1,c));
      }
    }
  }
  if(results.pose.contacts){
    text(&bot,6,74,"L/R",1,RGB(255,210,63));
    text(&bot,6,86,"HOLD SIDES",1,RGB(255,255,255));
    text(&bot,258,74,"PAD",1,RGB(255,210,63));
    text(&bot,258,86,"PULL",1,RGB(255,255,255));
    text(&bot,258,132,"TOUCH AND DRAG",1,RGB(180,195,212));
    if(results.pose.contacts==MX_RC_FRONT)text(&bot,6,132,"SELECT BELLY",1,RGB(180,195,212));
  }
  for(int i=MX_RC_CONTINUE;i<=MX_RC_MENU;i++){
    MxResultRect r=mx_result_button(i,320);
    rect(&bot,r.x,r.y,r.w,r.h,RGB(200,210,234));
    rect(&bot,r.x+1,r.y+1,r.w-2,r.h-2,RGB(29,39,67));
    textc(&bot,r.x+r.w/2,r.y+8,mx_result_button_label(i,world.state==MX_WIN),1,RGB(255,255,255));
  }
}

static int result_hold_buttons(u32 keys){
  return ((keys&KEY_L)?MX_RC_L:0)|((keys&KEY_R)?MX_RC_R:0)|((keys&KEY_SELECT)?MX_RC_A:0);
}
static int result_input(u32 down,u32 held,u32 up,const touchPosition *t){
  int action=(down&KEY_TOUCH)?mx_result_button_at(t->px,t->py,320):MX_RC_NO_ACTION;
  if(down&KEY_B || action==MX_RC_MENU)return MX_RC_MENU;
  if(down&(KEY_START|KEY_A) || action==MX_RC_CONTINUE)return MX_RC_CONTINUE;
  if(up&KEY_TOUCH)mx_result_body_release(&results.body,MX_RC_STYLUS);
  int dx=!!(held&(KEY_DRIGHT|KEY_CPAD_RIGHT))-!!(held&(KEY_DLEFT|KEY_CPAD_LEFT));
  int dy=!!(held&(KEY_DDOWN|KEY_CPAD_DOWN))-!!(held&(KEY_DUP|KEY_CPAD_UP));
  mx_result_pad(&results,result_hold_buttons(down),result_hold_buttons(held),dx*576,dy*576);
  if(held&KEY_TOUCH){
    MxRbPoint dest=result_point(t->px,t->py);
    if(down&KEY_TOUCH)
      mx_result_body_begin(&results.body,result_pick(t->px,t->py),MX_RC_STYLUS,dest);
    mx_result_body_drag(&results.body,MX_RC_STYLUS,dest);
  }
  return MX_RC_NO_ACTION;
}

static void load_level(int l){
  walls[0].age=walls[1].age=0;
  mx_result_controls_reset(&results);
  mx_load(&world, l); mx_set_collapse(&world,console_opt.collapse); mx_set_fight(&world, !nofight); was_aim=0; mx_meta_level_start(&stats, &world); valve_equipped=0; world.valve_ok=0;
  memset(parts, 0, sizeof parts); part_high_water=0; memset(pops, 0, sizeof pops); mi_reset(&mi);
#if MX_N3DS_PARTICLE_HINT
  part_free_hint = 0;
#endif
  reset_wreckage_meter();
  dragging = 0; pad_used = 0; pad_dx = pad_dy = 0; new_best = 0;
  mx_replay_record(&replay,&world);
}
static void replay_begin(void){
  if(!mx_replay_available(&replay))return;
  n3_save_sync();
  replay.playing=1;load_level(replay.initial.level);
  mx_replay_start(&replay,&world);app=ST_PLAY;
}
static void replay_exit(void){
  sel=replay.initial.level;load_level(sel);app=ST_TITLE;mx_replay_leave(&replay);
}
static void opt_change(int dir){
  opt_menu.art_available=mx_art_unlocked(&stats);
  int old_art=console_opt.art_style;
  int action=mx_opt_activate(&console_opt,&opt_menu,dir,app==ST_TITLE);
  if(action==MX_O_ERASE){mx_meta_init(&stats);console_opt.art_style=0;outfit_sel=0;outfit_seen=1;toast_nq=0;toast_t=0;toast_id=-1;sel=0;apply_outfit(0);outfit_scan(1);load_level(0);}
  if(old_art!=console_opt.art_style){apply_outfit(outfit_sel);tile_ready=0;}
  nofight=console_opt.nofight;mus_pref=!console_opt.music_off;
  mx_set_fight(&world,!nofight);mx_set_collapse(&world,console_opt.collapse);
  if(action==MX_O_SAVE_NOW||action==MX_O_ERASE)n3_save_sync();
  sfx_play(SFX_CLICK,64);
}
static void options_input(u32 down,int x,int y){
  if((down&KEY_B)||((down&KEY_TOUCH)&&x<70&&y>=210)){opt_open=0;opt_menu.confirm=0;n3_save_sync();return;}
  if((down&KEY_TOUCH)&&y>=18&&y<38){mx_opt_page(&opt_menu,x/80);return;}
  if((down&KEY_TOUCH)&&y>=42&&y<42+mx_opt_rows(&opt_menu)*39){mx_opt_pick(&opt_menu,(y-42)/39);opt_change(0);return;}
  if(down&KEY_L)mx_opt_page(&opt_menu,opt_menu.page-1);
  else if(down&KEY_R)mx_opt_page(&opt_menu,opt_menu.page+1);
  else if(down&KEY_UP)mx_opt_move(&opt_menu,-1);
  else if(down&KEY_DOWN)mx_opt_move(&opt_menu,1);
  else if(down&KEY_A)opt_change(0);
  else if(down&KEY_LEFT)opt_change(-1);
  else if(down&KEY_RIGHT)opt_change(1);
}
static void draw_options(void){
  opt_menu.art_available=mx_art_unlocked(&stats);
  rect(&bot,0,0,320,240,RGB(15,18,30));textc(&bot,160,4,"MANDEX OPTIONS",1,RGB(255,210,63));
  for(int i=0;i<4;i++){rect(&bot,i*80+2,18,76,20,i==opt_menu.page?RGB(65,85,130):RGB(28,34,54));textc(&bot,i*80+40,24,mx_opt_tabs[i],1,RGB(255,230,160));}
  for(int i=0;i<mx_opt_rows(&opt_menu);i++){int id=mx_opt_id(&opt_menu,i),y=42+i*39;u32 c=i==opt_menu.row?RGB(255,210,63):RGB(165,184,213);rect(&bot,4,y,312,36,RGB(29,37,60));rect(&bot,4,y,312,1,c);text(&bot,9,y+5,mx_opt_names[id],1,c);textc(&bot,265,y+5,mx_opt_value(&console_opt,&opt_menu,id,app==ST_TITLE),1,RGB(255,255,255));text(&bot,9,y+20,id==MX_O_ART&&opt_menu.art_available?"CEL PAINT / ORIGINAL LOOK":mx_opt_desc[id],1,RGB(182,197,218));}
  if(opt_menu.page==MX_OPT_PERF)textc(&bot,160,200,console_opt.profile==3?"FLAT TOP SCREEN / ECO FX":"SLIDER STEREO / PROFILE FX",1,RGB(125,255,90));
#if defined(__3DS__) && !MX_N3DS_NO_SAVE
  if(opt_menu.page==MX_OPT_DATA)textc(&bot,160,170,n3_save_status<0?"SD WRITE FAILED":n3_save_status?"SD SAVE OK":"NO SAVE CONFIRMED",1,RGB(125,255,90));
#endif
  text(&bot,5,214,"B BACK",1,RGB(255,210,63));textc(&bot,182,214,"L/R PAGE  UP/DOWN ROW",1,RGB(255,255,255));textc(&bot,160,228,"A CHANGE / CONFIRM   LEFT/RIGHT CYCLE",1,RGB(170,195,225));
}
static int was_state;
/* Real wall-clock frame completion, sampled after VBlank. */
static MxFpsMeter n3_fps;
static unsigned long long n3_prev_ms;
/* CPU drawing duration for top stereo eyes + touch screen, excluding VBlank. */
static unsigned n3_draw_ms_last,n3_draw_ms_peak,n3_draw_ms_window,n3_draw_frames;
static void n3_frame_complete(int simulated){
  unsigned long long now=osGetTime();
  if(n3_prev_ms && now>=n3_prev_ms)
    mx_fps_meter_add(&n3_fps,(unsigned)(now-n3_prev_ms),1000u,1u,(unsigned)simulated);
  n3_prev_ms=now;
}
int main(void){
  osSetSpeedupEnable(true);                  /* New 3DS: 804 MHz + L2 cache (a no-op on an old 3DS; emulators that model it get the speed-up too) */
  gfxInitDefault();
  gfxSetDoubleBuffering(GFX_TOP, true); gfxSetDoubleBuffering(GFX_BOTTOM, true);
  srand(1234);
  sound_init();
  mx_meta_init(&stats); mx_options_default(&console_opt);
  n3_save_load();
  apply_outfit(outfit_sel);
  gfx_init();                                         /* the shared DS drawing library builds its palette in RAM (used by the cutscenes) */
  load_level(0);
  View vt = {&top, 3, 20, 28, 0, 0};                 /* whole level: 360x180 centred on the top screen */
  View vb = {&bot, 4, 0, 0, -24, 0};                 /* the sling at 4 px per voxel; touch maps straight back to cells */
  #if defined(__arm__)
  MxFrameClock simulation_clock={0};
  #endif
  MxWalkLatch walk_latch={0};
  while(aptMainLoop()){
    unsigned requested_steps=1,sim_steps_done=0;
#if defined(__arm__)
    if(app==ST_PLAY&&world.state==MX_PLAY)requested_steps=mx_clock_steps(&simulation_clock,osGetTime());
    else mx_clock_reset(&simulation_clock);
#endif
    sound_tick();
    music_update(mus_pref && app == ST_PLAY && world.state == MX_PLAY);
    hidScanInput();
    u32 down = hidKeysDown(), held = hidKeysHeld(), up = hidKeysUp();
    touchPosition t; hidTouchRead(&t);
    const int result_input_frame=app==ST_PLAY && world.state!=MX_PLAY;
    frame++;

    if(app == ST_INTRO){                      /* the cutscene: its own tiny loop, then on to the level that started it */
      if(intro_tick((int)down, t.px * 4 / 5, t.py * 4 / 5)){
        if(intro_mode() == 3 && intro_level == MX_CH3_START && !wolf_seen){ wolf_seen = 1; intro_start_wolf(); }       /* the chapter 2 closer hands over to the wolfman cutscene */
        else { app = ST_PLAY; load_level(intro_level); } }
      else {
        intro_draw(ic_top, ic_bot);
        top.fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL); top.w = 400; top.h = 240; memset(top.fb, 0, 400 * 240 * 3); blit_pal(&top, ic_top);
        bot.fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL); bot.w = 320; bot.h = 240; blit_pal(&bot, ic_bot);
      }
      gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
      n3_frame_complete(0);
      continue;
    }
    if(replay.playing){
      int touch_action=(down&KEY_TOUCH)&&t.py>=208;
      if((down&KEY_B)||(touch_action&&t.px>=160))replay_exit();
      else if((down&KEY_X)||touch_action){if(replay.ended)replay_begin();else mx_replay_speed(&replay);}
      down=held=up=0;
    }
    if(opt_open){options_input(down,t.px,t.py);}
    else if((app==ST_TITLE||app==ST_PAUSE)&&((down&KEY_X)||((down&KEY_TOUCH)&&app==ST_TITLE&&t.py>=204))){opt_open=1;mx_opt_open(&opt_menu);}
    else if(app == ST_TITLE){
      const int contract=mx_is_contract(sel);
      int shortcuts=(down&KEY_B)?held:down;
      shortcuts=(held&KEY_B)?shortcuts&(KEY_LEFT|KEY_DOWN|KEY_UP):0;
      const int card_action=t.py>=N3_CONTRACT_ACTION_Y&&t.py<N3_CONTRACT_ACTION_Y+N3_CONTRACT_ACTION_H;
      const int tap_resume=(down&KEY_TOUCH)&&(contract?
        card_action&&t.px>=166&&t.px<308:t.px>=32&&t.px<288&&t.py>=42&&t.py<78);
      if(contract&&(down&KEY_TOUCH)&&!(card_action&&t.px>=12&&t.px<154)&&!tap_resume)
        down&=~KEY_TOUCH;
      if(down&KEY_SELECT){sel=mx_contract_toggle(sel);load_level(sel);down&=~(KEY_TOUCH|KEY_A|KEY_START);}
      else if(contract&&shortcuts){
        int next=(shortcuts&KEY_LEFT)?mx_contract_next_star(&stats,sel):
            (shortcuts&KEY_UP)?mx_contract_perfect_district(&stats,sel):mx_contract_finish_district(&stats,sel);
        if(next>=0&&next!=sel){sel=next;load_level(sel);}
        down&=~(KEY_TOUCH|KEY_A|KEY_START);
      }else if((down&KEY_B)||tap_resume){
        int next=mx_trial_next_unfinished(&stats,sel);
        if(next>=0&&next!=sel){sel=next;load_level(sel);}
        down&=~(KEY_TOUCH|KEY_A|KEY_START);
      }else if(down & (KEY_UP|KEY_DOWN)){sel=mx_visible_district_step(&stats,sel,(down&KEY_DOWN)?1:-1);load_level(sel);}
      else if(down & KEY_RIGHT){ sel = mx_visible_level_step(&stats,sel,1); load_level(sel); }
      else if(down & KEY_LEFT){ sel = mx_visible_level_step(&stats,sel,-1); load_level(sel); }
      if(down & (KEY_L | KEY_R)){ int dir = (down & KEY_R) ? 1 : MX_NUM_OUTFITS - 1; for(int k = 1; k <= MX_NUM_OUTFITS; k++){ int n = (outfit_sel + dir * k) % MX_NUM_OUTFITS; if(mx_outfit_unlocked(&stats, n)){ outfit_sel = n; break; } } apply_outfit(outfit_sel); n3_save_sync(); }
      if(down & KEY_Y){ nofight = !nofight; console_opt.nofight=nofight; mx_set_fight(&world, !nofight); n3_save_sync(); }
      if((down & (KEY_A | KEY_START | KEY_TOUCH))&&mx_level_unlocked(&stats,sel)){
        if(sel == 0 && !intro_seen){ intro_seen = 1; intro_level = 0; app = ST_INTRO; intro_start(); }
        else if(sel == MX_CH3_START && !wolf_seen){ wolf_seen = 1; intro_level = sel; app = ST_INTRO; intro_start_wolf(); }
        else { app = ST_PLAY; load_level(sel); } }
    } else if(app == ST_PAUSE){
      int choice=(down & KEY_TOUCH)?pause3_touch_at(t.px,t.py):-1;
      /* A single action wins if simultaneous keys are pressed. */
      if((down & KEY_START) || choice==0) app=ST_PLAY;
      else if((down & KEY_SELECT) || choice==1){ load_level(world.level);app=ST_PLAY; }
      else if((down & KEY_B) || choice==2){ app=ST_TITLE;sel=world.level;load_level(sel); }
      else if(down & KEY_Y){mus_pref=!mus_pref;console_opt.music_off=!mus_pref;} /* dedicated pause music shortcut */
    } else {
      MxMan *m = &world.man;
      if(!replay.playing){
      {int aim=m->mode==MAN_AIM&&world.state==MX_PLAY;if(aim&&!was_aim){int pw=mx_tool_power(console_opt.tool);if(pw&&world.pw_sel!=pw)mx_select_power(&world,pw);}was_aim=aim;}
      if((down & KEY_START) && world.state == MX_PLAY){
        /* Treat START as a pause-only action, not as an aim/attack input.
           In particular do not leave a dangling touch drag that launches
           the man after a finger is lifted on the pause screen. */
        if(dragging && m->mode==MAN_AIM && !m->seated)mx_set_pull(&world,0,0);
        dragging=0;pad_used=0;pad_dx=pad_dy=0;
        app=ST_PAUSE;
        down=held=up=0;
      }
      if((down & KEY_SELECT) && world.state == MX_PLAY){
        /* SELECT has ALWAYS been labeled RESTART; it previously ALSO
           flipped the music preference, accidentally muting every retry. */
        load_level(world.level);
        down=held=up=0;
      }
      /* Y controls music in aiming/flight, but remains PUNCH on foot.
         In pause use Y as well; on the title it controls landlord AI. */
      if((down & KEY_Y) && world.state==MX_PLAY &&
         m->mode!=MAN_WALK){mus_pref=!mus_pref;console_opt.music_off=!mus_pref;}
      if((down&KEY_X) && world.state==MX_PLAY && m->mode==MAN_AIM){
        int nx=world.pw_sel;
        for(int k=0;k<PW_COUNT;k++){nx=(nx+1)%PW_COUNT;if(nx==PW_NONE||world.pw_left[nx]>0)break;}
        if(nx==PW_NONE&&world.pw_sel)mx_select_power(&world,world.pw_sel);
        else if(nx){
          if(valve_equipped){valve_equipped=0;if(m->seated)mx_set_pull(&world,0,0);}
          world.valve_ok=0;mx_select_power(&world,nx);
        }
      }
      if(world.state!=MX_PLAY){
        int action=MX_RC_NO_ACTION;
        int replay_choice=((down&KEY_X)&&!(held&KEY_TOUCH))||((down&KEY_TOUCH)&&t.py<30);
        if(replay_choice && !(held&(KEY_L|KEY_R|KEY_SELECT|KEY_A|KEY_START|KEY_B)) &&
           !results.body.moving && mx_replay_available(&replay))replay_begin();
        else action=result_input(down,held,up,&t);
        if(action!=MX_RC_NO_ACTION)mx_result_controls_reset(&results);
        if(action==MX_RC_MENU){app=ST_TITLE;sel=world.level;load_level(sel);}
        else if(action==MX_RC_CONTINUE){
          int next = world.state == MX_WIN ? mx_campaign_next(&stats,world.level) : world.level;
          int ce = (world.state == MX_WIN && next == MX_CH2_START) ? 1 : (world.state == MX_WIN && next == MX_CH3_START) ? 2 : 0;   /* the closing cutscene of the chapter just finished */
          if(ce && !(end_seen & (1 << ce))){ end_seen |= 1 << ce; sel = next; intro_level = next; app = ST_INTRO; intro_start_end(ce); }
          else if(next < 0){ app = ST_TITLE; sel = mx_is_contract(world.level)?world.level:0; load_level(sel); } else { sel = next; load_level(next); }
        }
      } else if(m->mode == MAN_AIM){
        /* The dedicated bottom toolbar is separate from the aiming view. */
        int tool_hit=(down&KEY_TOUCH)&&t.py>=216 ? (t.px*PW_COUNT/320) : -1;
        if(tool_hit>=0){
          if(tool_hit==0){
            if(mx_valve_unlocked(&stats)){
              valve_equipped=!valve_equipped;
              if(valve_equipped&&world.pw_sel)mx_select_power(&world,world.pw_sel);
              if(!valve_equipped&&m->seated)mx_set_pull(&world,0,0);
            }
          }else{
            int pw=tool_hit; /* The first card is the valve, then cards follow PW_* IDs. */
            if(world.pw_left[pw]>0){
              if(valve_equipped){valve_equipped=0;if(m->seated)mx_set_pull(&world,0,0);}
              mx_select_power(&world,pw);
            }
          }
        }
        world.valve_ok=valve_equipped&&mx_valve_unlocked(&stats);
        if((down&KEY_R)&&world.valve_ok&&mx_valve_seat(&world))pad_used=0;
        if((down&KEY_TOUCH)&&tool_hit<0){
          /* A random tap on the overview must not teleport the character
             into an aim drag. Pick up only near the actual rendered body,
             just as the DS does. Directly tapping an equipped valve is
             still allowed to seat him; a seated man can be dragged off. */
          int mxp=(int)((RTOF(m->x)-vb.cx)*4.0f);
          int myp=(int)((RTOF(m->y)-vb.cy)*4.0f);
          int dx=(int)t.px-mxp,dy=(int)t.py-myp;
          int vx=(int)((RTOF(MX_VALVE_X)-vb.cx)*4.0f);
          int vy=(int)((RTOF(MX_VALVE_Y)-vb.cy)*4.0f);
          int vdx=(int)t.px-vx,vdy=(int)t.py-vy;
          if(world.valve_ok && !m->seated &&
             vdx*vdx+vdy*vdy<20*20 && mx_valve_seat(&world)){
            dragging=0;pad_used=0;
          }else dragging=(dx*dx+dy*dy<34*34);
        }
        if((held & KEY_TOUCH) && dragging){
          float cx = (float)t.px / 4.0f + vb.cx, cy = (float)t.py / 4.0f + vb.cy;
          mx_drag(&world, R(1) * (cx - RTOF(MX_ANCHOR_X)), R(1) * (cy - RTOF(MX_ANCHOR_Y)));   /* stretches on toward the valve; drops onto it up close */
        }
        if((up & KEY_TOUCH) && dragging){ dragging = 0; mx_release(&world); }
        if(!dragging && !pad_used && m->seated){}                      /* seated on the valve: leave him there until he is dragged off */
        if(!dragging && (held & (KEY_DLEFT | KEY_DRIGHT | KEY_DUP | KEY_DDOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT | KEY_CPAD_UP | KEY_CPAD_DOWN))){   /* same pad aiming as the DS */
          if(!pad_used){ pad_dx = -6.0f; pad_dy = 3.0f; pad_used = 1; }
          if(held & (KEY_DLEFT | KEY_CPAD_LEFT)) pad_dx -= .3f;
          if(held & (KEY_DRIGHT | KEY_CPAD_RIGHT)) pad_dx += .3f;
          if(held & (KEY_DUP | KEY_CPAD_UP)) pad_dy -= .3f;
          if(held & (KEY_DDOWN | KEY_CPAD_DOWN)) pad_dy += .3f;
          if(pad_dx < -12) pad_dx = -12; if(pad_dx > 2) pad_dx = 2; if(pad_dy < -8) pad_dy = -8; if(pad_dy > 12) pad_dy = 12;
          mx_set_pull(&world, R(1) * pad_dx, R(1) * pad_dy);
        }
        if((down & KEY_A) && pad_used){ pad_used = 0; mx_release(&world); }
      } else if(m->mode == MAN_WALK){                                  /* walk levels: steer him on foot */
        dragging = 0; pad_used = 0;
        int ax = 0, jump = 0, punch = 0, stomp = 0;
        if(held & (KEY_DLEFT | KEY_CPAD_LEFT)) ax--;
        if(held & (KEY_DRIGHT | KEY_CPAD_RIGHT)) ax++;
        if(held & (KEY_A | KEY_DUP | KEY_CPAD_UP)) jump = 1;
        if(held & (KEY_B | KEY_Y)) punch = 1;
        if(held & (KEY_X | KEY_DDOWN | KEY_CPAD_DOWN)) stomp = 1;
        if(held & KEY_TOUCH){ int bn = walk_btn_at(t.px, t.py); if(bn == 0) ax--; else if(bn == 1) ax++; else if(bn == 2) jump = 1; else if(bn == 3) punch = 1; else if(bn == 4) stomp = 1; }
        mx_walk_input(&world, ax, jump, punch, stomp);
        if((down & KEY_L) || ((down & KEY_TOUCH) && walk_btn_at(t.px, t.py) == 5)) mx_walk_quit(&world);
      } else if(m->mode == MAN_FLY){
        if(down & (KEY_A | KEY_B | KEY_TOUCH)) mx_dive(&world);
      }
      }
      if(app == ST_PLAY){        /* idle gags: only while he waits in the sling and nobody is touching anything */
        if(world.man.mode == MAN_AIM && !dragging && !pad_used && world.banner <= 0 && world.state == MX_PLAY && !(down | held)){
          mi_update_style(&mi,cel_active); if(mi.fx) idle_fx(mi.fx, RTOF(world.man.x), RTOF(world.man.y));
        } else mi_reset(&mi);
      }
      if(app==ST_PLAY){
      requested_steps=mx_replay_budget(&replay,requested_steps);
      if(!replay.playing && world.state==MX_PLAY && world.man.mode==MAN_WALK){
        mx_walk_poll(&walk_latch,world.man.in_ax,(world.man.in_jump?MX_WALK_JUMP:0u)|
            (world.man.in_punch?MX_WALK_PUNCH:0u)|(world.man.in_stomp?MX_WALK_STOMP:0u));
      }else walk_latch=(MxWalkLatch){0};
        for(unsigned tick=0;tick<requested_steps && !(replay.playing&&replay.ended);++tick){
          if(tick&&world.state!=MX_PLAY)break;
          if(!replay.playing && world.man.mode==MAN_WALK && world.state==MX_PLAY){
          MxWalkCommand c=mx_walk_tick(&walk_latch);
          mx_walk_input(&world,c.axis,c.buttons&MX_WALK_JUMP,c.buttons&MX_WALK_PUNCH,c.buttons&MX_WALK_STOMP);
        }else walk_latch=(MxWalkLatch){0};
        mx_update(&world,R(1.0/60.0));++sim_steps_done;
          on_events();mx_meta_events(&stats,&world);
        }
      }
      for(int a; (a = mx_meta_next_unlock(&stats)) >= 0; ){ toast_push(a); } outfit_scan(0);
      if(toast_t > 0){ if(++toast_t > 150){ toast_t = 0; toast_id = -1; } }
      if(toast_t == 0 && toast_nq){ toast_id = toast_q[0]; for(int i = 1; i < toast_nq; i++) toast_q[i-1] = toast_q[i]; toast_nq--; toast_t = 1; }
      tick_parts();
      if(world.state != MX_PLAY && was_state == MX_PLAY && !replay.playing){
        if(world.state == MX_WIN){ prev_best = stats.best[world.level]; mx_meta_win(&stats, &world); new_best = world.score > 0 && (uint32_t)world.score > prev_best; for(int a; (a = mx_meta_next_unlock(&stats)) >= 0; ){ toast_push(a); } outfit_scan(0); }
        n3_save_sync();
      }
      was_state = world.state;
    }

    if(app==ST_PLAY && world.state!=MX_PLAY){
      if(results.clip==MX_RC_INACTIVE)mx_result_controls_begin(&results,world.state==MX_WIN,world.level,world.score);
      else mx_result_controls_tick(&results);
    }

    /* ---- draw ---- */
    unsigned long long n3_draw_begin=osGetTime();
    bot.fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL); bot.w = 320; bot.h = 240;
    float sl = (console_opt.profile==3||opt_open)?0:osGet3DSliderState();                   /* the 3D slider: 0 = flat, 1 = full depth */
    gfxSet3D(sl > 0.03f);
    for(int eye = 0; eye < (sl > 0.03f ? 2 : 1); eye++){
    top.fb = gfxGetFramebuffer(GFX_TOP, eye ? GFX_RIGHT : GFX_LEFT, NULL, NULL); top.w = 400; top.h = 240;
    View shaken=vt;if(app==ST_PLAY&&!opt_open&&console_opt.shake!=2){int sh=(int)(RTOF(world.shake)*0.12f);if(sh>4)sh=4;if(console_opt.shake==1)sh/=2;shaken.ox+=(frame&1)?sh:-sh;shaken.oy+=(frame&2)?sh:-sh;}
    draw_world_3d(&shaken, eye ? 1 : -1, sl);
    if(app == ST_TITLE){
      /* Poster framing: actual sprite art from the game, not substitute circles. */
      rect(&top, 10, 32, 380, 2, RGB(255, 210, 63));
      rect(&top, 10, 35, 380, 1, RGB(89, 30, 50));
      blit_frame(&top, MSF_FLY_A, 49 + (int)(sinf(frame*.04f)*3), 151, 6, 1);
      rect(&top, 70, 40, 260, 90, RGB(15, 18, 30));
      rect(&top, 70, 40, 260, 3, RGB(255, 210, 63));
      rect(&top, 70, 128, 260, 2, RGB(124, 49, 70));
      textc(&top, 200, 52, "MANDEX", 6, RGB(255, 210, 63));
      textc(&top, 200, 100, "THE LANDLORD SMASHER", 2, RGB(255, 255, 255));
      char b[48];
      snprintf(b,sizeof b,mx_is_contract(sel)?"< CONTRACT %d  %s >":"< LEVEL %d  %s >",
               mx_is_contract(sel)?sel-MX_CONTRACT_START+1:sel+1,mx_level_name(sel));
      textc(&top, 200, 150, b, 2, RGB(255, 255, 255));
      rect(&top, 140, 161, 120, 9, RGB(15, 18, 30));
      if(stats.best[sel]){ sprintf(b, "BEST %06u", (unsigned)stats.best[sel]); textc(&top, 200, 163, b, 1, RGB(255, 210, 63)); } else textc(&top, 200, 163, "NOT PLAYED YET", 1, RGB(150, 150, 165));
      textc(&top, 200, 176, "A / START = PLAY", 2, RGB(125, 255, 90));
      if(mx_is_contract(sel))textc(&top,200,228,"CONTRACTS  UP/DOWN: GROUP   SELECT: CAMPAIGN",1,RGB(255,210,63));
      else if(sel==MX_CH4_GATE&&!mx_ch4_unlocked(&stats))textc(&top,200,228,"QUALIFYING MISSION",1,RGB(255,210,63));
      else if(sel>=MX_TRIAL_START){int stars=0,count=0,clear=mx_menu_trial_summary(&stats,sel,&stars,&count);snprintf(b,sizeof b,"%s %d/%d  %d/%d CLEARED",sel>=MX_CH4_FIRST&&mx_ch4_unlocked(&stats)?"CHAPTER 4":"DISTRICT",mx_menu_part_number(&stats,sel),mx_menu_part_count(&stats,sel),clear,count);textc(&top,200,228,b,1,RGB(255,210,63));}
      else textc(&top, 200, 228, "UP/DOWN: TRIALS   SELECT: CONTRACTS", 1, RGB(255, 210, 63));
      if(!snd_ok){ char sb[48]; sprintf(sb, "NO SOUND (ndsp %08X) - NEEDS dspfirm.cdc", (unsigned)snd_err); textc(&top, 200, 212, sb, 1, RGB(255, 90, 90)); }
#if defined(__3DS__) && !MX_N3DS_NO_SAVE
      else if(n3_save_status < 0) textc(&top, 200, 212, "SD SAVE FAILED - CHECK CARD", 1, RGB(255, 90, 90));
      else if(n3_save_status > 0) textc(&top, 200, 212, "PROGRESS SAVED TO SD", 1, RGB(125, 255, 90));
#endif
      { char fb[48]; sprintf(fb, "X OPTIONS  /  Y FIGHT: %s", nofight ? "OFF" : "ON"); textc(&top, 200, 190, fb, 1, nofight ? RGB(150, 150, 165) : RGB(125, 255, 90)); }
      { char ob[64]; sprintf(ob, "L/R: OUTFIT - %s   ACH %d/%d", mx_outfit(outfit_sel)->name, mx_ach_count(&stats), MX_NUM_ACH); textc(&top, 200, 200, ob, 1, RGB(255, 126, 176)); }
    } else {
      draw_hud(&vt); draw_end();
      if(app == ST_PAUSE){
        rect(&top,110,80,180,76,RGB(15,18,30));
        textc(&top,200,88,"PAUSED",3,RGB(255,210,63));
        textc(&top,200,116,"START RESUME",1,RGB(255,255,255));
        textc(&top,200,126,"SELECT RESTART  B MENU",1,RGB(255,255,255));
        textc(&top,200,138,"X OPTIONS  /  Y MUSIC",1,RGB(255,210,63));
      }
    }
    /* An unobtrusive diagnostic in *both* eyes only while L+R is held. */
    if(console_opt.monitor || (!opt_open && !result_input_frame && world.state==MX_PLAY &&
                               (held&(KEY_L|KEY_R))==(KEY_L|KEY_R))){
      char stats_line[48];
      snprintf(stats_line,sizeof stats_line,"FPS %d.%d SIM %d.%d",
        (int)n3_fps.render_x10/10,(int)n3_fps.render_x10%10,
        (int)n3_fps.sim_x10/10,(int)n3_fps.sim_x10%10);
      rect(&top,2,2,168,26,RGB(15,18,30));
      text(&top,5,4,stats_line,1,RGB(255,220,120));
      snprintf(stats_line,sizeof stats_line,"DRAW %uMS  PEAK %uMS",n3_draw_ms_last,n3_draw_ms_peak);
      text(&top,5,16,stats_line,1,RGB(255,220,120));
    }
    }
    vb.cx = world.man.mode == MAN_WALK ? fminf(fmaxf(RTOF(world.man.x) - 40.0f, 0.0f), 40.0f) : -24.0f;        /* on foot the touch screen follows him, above the buttons */
    vb.cy = world.man.mode == MAN_WALK ? fminf(fmaxf(RTOF(world.man.y) - 26.0f, 0.0f), 11.0f) : 0.0f;
    /* Options fills the screen. The Contracts card and title footer
       together cover it, so neither menu needs a lower world pass. */
    const int contract_card_open = app == ST_TITLE && mx_is_contract(sel);
    if(app==ST_PLAY && world.state!=MX_PLAY)draw_result_bottom();
    else if(!opt_open && !contract_card_open)draw_world(&vb);
    if(app == ST_PLAY && world.man.mode == MAN_WALK && world.state == MX_PLAY){
      const int lift=mx_walk_lift_ready(&world);
      for(int i = 0; i < 6; i++){
        int on = (held & KEY_TOUCH) && walk_btn_at(t.px, t.py) == i;
        const char *label = lift&&i==4 ? "LIFT" : WB[i].s;
        rect(&bot, WB[i].x, 196, WB[i].w, 40, RGB(255, 255, 255));
        rect(&bot, WB[i].x + 1, 197, WB[i].w - 2, 38, on ? RGB(60, 80, 140) : RGB(26, 32, 56));
        textc(&bot, WB[i].x + WB[i].w / 2, 212, label, 1, RGB(255, 255, 255));
      }
      textc(&bot, 160, 8, lift ? "PAD MOVE  A JUMP  B PUNCH  X LIFT  L QUIT" : "PAD MOVE  A JUMP  B PUNCH  X SLAM  L QUIT", 1, RGB(255, 255, 255));
    }
    if(app == ST_PAUSE && !opt_open){
      /* Draw the actual touchscreen controls on top of the frozen world;
         all hit rectangles match the painted 96x50 px buttons exactly. */
      rect(&bot,0,159,320,81,RGB(15,18,30));
      textc(&bot,160,166,"PAUSED - TAP AN ACTION",2,RGB(255,210,63));
      for(int i=0;i<3;i++){
        int x=PAUSE3_BTNS[i].x,w=PAUSE3_BTNS[i].w;
        rect(&bot,x,188,w,50,RGB(200,210,234));
        rect(&bot,x+2,190,w-4,46,RGB(29,39,67));
        textc(&bot,x+w/2,207,PAUSE3_BTNS[i].name,2,RGB(255,255,255));
      }
    }
    if(app == ST_PLAY && world.state==MX_PLAY){
      if(world.man.mode == MAN_AIM && world.state == MX_PLAY){
        MxToolFeedback cue=mx_tool_feedback(&world);
        textc(&bot, 200, 12, mx_tool_status_label(cue.phase), 2,
              cue.phase==MX_SHOT_DAZED?RGB(255,92,92):
              cue.phase==MX_SHOT_PULL?RGB(125,255,90):RGB(255,255,255));
      }
      if(world.man.mode==MAN_AIM && world.state==MX_PLAY){
        /* Launch power was only visible on DS. This compact gauge uses
           the same simulation displacement, once on the 3DS bottom panel,
           without adding a texture or a new render pass to either eye. */
        int power=mx_sling_power_pct(&world);
        rect(&bot,4,180,153,16,RGB(18,24,42));
        text(&bot,7,184,"POWER",1,RGB(255,255,255));
        rect(&bot,44,184,108,9,RGB(60,65,82));
        rect(&bot,45,185,power*106/100,7,
             power>84?RGB(255,92,92):
             power>49?RGB(255,210,63):RGB(125,255,90));
        for(int k=0;k<PW_COUNT;k++){
          int x=(k*320+PW_COUNT-1)/PW_COUNT;
          int w=((k+1)*320+PW_COUNT-1)/PW_COUNT-x;
          int available=k==0?mx_valve_unlocked(&stats):world.pw_left[k]>0;
          int selected=k==0?world.valve_ok:world.pw_sel==k;
          rect(&bot,x+1,216,w-2,24,selected?RGB(255,210,63):RGB(22,29,51));
          rect(&bot,x+1,216,w-2,1,available?RGB(210,220,242):RGB(76,79,96));
          textc(&bot,x+w/2,224,k==0?"AIR":mx_power_name(k),1,selected?RGB(15,18,30):available?RGB(255,255,255):RGB(100,103,118));
          if(k>0){
            char qty[8];
            snprintf(qty,sizeof qty,"%d",mx_tool_stock(&world,k));
            text(&bot,x+w-9,218,qty,1,selected?RGB(15,18,30):
                 available?RGB(255,210,63):RGB(110,113,130));
          }
        }
        if(world.pw_sel>PW_NONE && mx_tool_stock(&world,world.pw_sel)>0)
          textc(&bot,230,183,mx_tool_effect(world.pw_sel),1,RGB(255,210,63));
        textc(&bot,160,204,"TAP TOOL  /  X CYCLE  /  R USE AIR",1,RGB(255,210,63));
      }
      const char *action=mx_flight_action(&world);
      if(*action && (frame & 32)){
        char prompt[24]="TAP = ";
        textc(&bot,160,12,strncat(prompt,action,sizeof prompt-sizeof "TAP = "),2,RGB(255,255,255));
      }
    } else if(app == ST_TITLE && !opt_open){
      if(contract_card_open)contract_card(sel);else {
      textc(&bot,160,12,"TOUCH TO START",2,RGB(255,255,255));
      rect(&bot,32,42,256,36,RGB(20,27,46));rect(&bot,32,42,256,2,RGB(255,210,63));
      textc(&bot,160,55,"B / TAP: NEXT UNCLEARED TRIAL",1,RGB(255,255,255));
      }
      rect(&bot,0,204,320,36,RGB(20,27,46));textc(&bot,160,218,"X / TAP: OPTIONS",2,RGB(255,210,63));}
    if(replay.playing){
      rect(&bot,0,0,320,32,RGB(20,27,46));
      textc(&bot,160,3,mx_replay_label(&replay),1,RGB(255,210,63));
      textc(&bot,160,18,replay.ended?"X AGAIN   B EXIT":"X SPEED   B EXIT",1,RGB(255,255,255));
      rect(&bot,0,208,320,32,RGB(20,27,46));
      rect(&bot,3,210,154,28,RGB(29,39,67));rect(&bot,163,210,154,28,RGB(29,39,67));
      textc(&bot,80,219,replay.ended?"X AGAIN":"X SPEED",1,RGB(255,255,255));
      textc(&bot,240,219,"B EXIT",1,RGB(255,255,255));
    }
    if(opt_open)draw_options();
    { unsigned long long end=osGetTime();
      n3_draw_ms_last=end>=n3_draw_begin?(unsigned)(end-n3_draw_begin):0;
      if(n3_draw_ms_last>n3_draw_ms_window)n3_draw_ms_window=n3_draw_ms_last;
      if(++n3_draw_frames>=60){
        n3_draw_ms_peak=n3_draw_ms_window;
        n3_draw_ms_window=n3_draw_frames=0;
      }
    }
    gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
    if(app!=ST_PLAY)walk_latch=(MxWalkLatch){0};
    n3_frame_complete((int)sim_steps_done);
  }
  n3_save_sync();
  if(snd_ok) ndspExit();
  gfxExit();
  return 0;
}
