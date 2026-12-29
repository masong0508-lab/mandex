/*
 * MANDEX - Sega Dreamcast front-end (KallistiOS + PVR).
 *
 * 640x480, 5 px per voxel.  Everything is drawn as textured PVR quads from art baked out of the HTML prototype (tools/gen_dc_art.py -> art/dcart.h):
 * the sky and the hills, a tile for every building block (material x variant x damage), smooth high-resolution man and landlord sprites, a real font
 * for the HUD and the menus, and the title picture.  The game logic is the shared core in ../core in its float build - the SH-4 has an FPU.
 *
 * Controls (port A controller)
 *   analog stick : pull the man back in the sling (push the direction you
 *                  want to pull him: left/down fires up and to the right)
 *   A or B       : release the sling / belly flop in mid-air
 *   hold R       : steady the sling, fine tune with the D-pad
 *   X            : cycle the power-up
 *   START        : start from the title; pause / resume; next level after a win, retry after a loss
 *   Y            : restart the level (the DS and 3DS use SELECT)
 *   paused       : D-pad LEFT returns to title; START resumes
 *   end panel    : START advances/retries; B returns to title
 *   title        : D-pad left/right = level, triggers = outfit
 *
 * Not done yet: sound via AICA, and the real-3D voxel upgrade described in MANDEX_DESIGN.md.
 * Texture memory: +1 MB for a dedicated 1024x512 Wolfman atlas so none
 * of his 71 face/body poses reuse human art. The title image (1 MB)
 * is still freed during gameplay; the total stays below the 8 MB PVR VRAM.
 */
#include <kos.h>
#include <stdio.h>
#include <string.h>
#include "manspr.h"
#include "manidle.h"
#include "mx_result_frames.h"
#define MX_DCART
#include "dcart.h"
#include "mx_dc_cel_atlas.h"
#include <math.h>
#include <stdlib.h>
#include "mx.h"
#include "mx_swing.h"
#include "mx_walk_latch.h"
#include "mx_tile_rows.h"
#include "mx_tool_feedback.h"
#include "mx_objective.h"
#include "mx_result_controls.h"
#include "mx_fps_meter.h"
#include "mx_frame_clock.h"
#include "dc_controls.h"
#include "mx_meta.h"
#include "mx_replay_bind.h"
#include "mx_trial_nav.h"
#include "mx_contract_card.h"
#include "mx_options_menu.h"
static MxOptions console_opt;
static MxOptMenu opt_menu;
static int opt_open, was_aim;
#include "cloth.h"

KOS_INIT_FLAGS(INIT_DEFAULT);

#define PXC 5.0f
#define OX  20.0f
#define OY  150.0f
#define DT  (1.0f / 60.0f)

static MxResultControls results;
static MxWorld world;
static DcAim dc_aim;
static int aim_feel=DC_LINEAR; /* Session preference, independent of VMU saves. */
static int dc_valve_equipped; /* selected explicitly; hidden during ordinary shots */

/* layers: bigger z is nearer */
#define Z_BG     1.00f
#define Z_CLOUD  1.10f
#define Z_BGB    1.20f
#define Z_ROOM   1.30f
#define Z_SLING  1.40f
#define Z_VOX    2.00f
#define Z_CHUNK  2.10f
#define Z_TARGET 2.20f
#define Z_MAN    3.00f
#define Z_FX     4.00f
#define Z_HUD    5.00f
#define Z_END    6.00f
static int hint_t;                            /* ticks left of the 'pull back' hint */
static int parry_toast_t,parry_toast_bonus;
static int bank_toast_t;                      /* rubber rebound trick shot HUD message */
static int survivor_toast_t;                  /* rare catastrophic collapse escape */
static int collapse_toast_t;                   /* capped severe aftershock tell */
static int tnt_toast_t,tnt_toast_fuse;           /* simple TNT guidance, no new image assets */
static float MAXHP[MX_NMAT];                 /* filled from the core's material table in main() */

static uint32 argb(int r, int g, int b, int a){ return ((uint32)a << 24) | ((uint32)r << 16) | ((uint32)g << 8) | (uint32)b; }
#define WHITE argb(255, 255, 255, 255)

/* ---- the cutscenes (ds/source/intro.c, shared with the DS and 3DS): drawn into two 256x192 palette buffers, expanded to RGB565 and shown as two textured quads ---- */
#include "intro.h"
#include "sfx.h"
#include "mx_snd.h"
extern unsigned short gfx_pal[256]; void ds_gfx_init(void);       /* ds/source/gfx.c (built with -DMX_FIXED -Dgfx_init=ds_gfx_init as its own unit: only its palette is used here) */
/* Sound: each effect is synthesised once at start (core/mx_snd.c, the DS's own effect table), wrapped in a WAV header in memory and handed to KOS's
   sound-effect player, which copies it into the AICA's RAM.  If the sound system will not start the game is simply silent. */
static sfxhnd_t snd_h[SFX_COUNT], mus_h; static int snd_ok, snd_cool[SFX_COUNT], mus_ch = -1, mus_pref = 1; static uint64 mus_t0;
static void le32(unsigned char *p, unsigned v){ p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void sound_init(void){
  if(snd_stream_init() < 0) return;
  /* Dreamcast SH-4 is little-endian: synthesize PCM directly into the WAV data
     area (44 bytes from a 4-byte aligned base).  No duplicate PCM BSS. */
  static unsigned char wav[44 + MX_SND_MAX * 2] __attribute__((aligned(4)));
  for(int i = 0; i < SFX_COUNT; i++){
    int n = mx_snd_render(i, (short *)(void *)(wav + 44), MX_SND_MAX);
    memcpy(wav, "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\0\0\0\0\0\0\0\0\2\0\x10\0data\0\0\0\0", 44);
    le32(wav + 4, 36 + n * 2); le32(wav + 24, MX_SND_RATE); le32(wav + 28, MX_SND_RATE * 2); le32(wav + 40, n * 2);
    snd_h[i] = snd_sfx_load_buf((char *)wav);
    if(snd_h[i] == SFXHND_INVALID){ snd_ok = 0; return; }
  }
  snd_ok = 1;
  /* KOS copies the decoded WAV into AICA RAM in snd_sfx_load_buf().
     The 12.8-second PCM staging buffer is only needed during boot, never
     during gameplay: avoid ~551 KiB of permanently reserved SH-4 BSS. */
  { size_t bytes = 44u + (size_t)MX_MUS_SAMPLES * sizeof(short);
    unsigned char *mwav = (unsigned char *)malloc(bytes);
    if(mwav){
      int n = mx_music_render((short *)(void *)(mwav + 44), MX_MUS_SAMPLES);
      if(n){
        memcpy(mwav, "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\0\0\0\0\0\0\0\0\2\0\x10\0data\0\0\0\0", 44);
        le32(mwav + 4, 36 + n * 2); le32(mwav + 24, MX_SND_RATE);
        le32(mwav + 28, MX_SND_RATE * 2); le32(mwav + 40, n * 2);
        mus_h = snd_sfx_load_buf((char *)mwav);
      }
      free(mwav);
    }
    /* Memory pressure only disables the optional music, not effects/gameplay. */
  }
}
static void music_update(int want){                       /* plays the loop while a level runs; restarted every 12.8 s (the AICA effect player does not loop) */
  uint64 now = timer_ms_gettime64();
  if(!snd_ok || mus_h == SFXHND_INVALID || mus_h == 0){ return; }
  if(want && mus_ch >= 0 && now - mus_t0 >= 12800 - 20){ mus_ch = -1; }
  if(want && mus_ch < 0){ mus_ch = snd_sfx_play(mus_h, 120, 128); mus_t0 = now; }
  else if(!want && mus_ch >= 0){ snd_sfx_stop(mus_ch); mus_ch = -1; }
}
static void sound_tick(void){ for(int i = 0; i < SFX_COUNT; i++) if(snd_cool[i] > 0) snd_cool[i]--; }
void sfx_play(int id, int pan){
  if(console_opt.sfx_off || !snd_ok || id < 0 || id >= SFX_COUNT || snd_cool[id] > 0) return;
  snd_cool[id] = mx_snd_cooldown(id);
  snd_sfx_play(snd_h[id], 200, pan * 2);                  /* volume 0..255, pan 0..255 (128 = centre) */
}
static unsigned char ic_top[256 * 192], ic_bot[256 * 192];
static unsigned short ic_rgb[256 * 256];
static pvr_ptr_t tx_ic_top, tx_ic_bot;
static pvr_poly_hdr_t hdr_ic_top, hdr_ic_bot;
static int in_intro, intro_seen, wolf_seen, intro_level, end_seen;
#ifndef MX_DC_FAST_PALETTE
#define MX_DC_FAST_PALETTE 1
#endif
static void ic_upload(pvr_ptr_t tx, const unsigned char *src){                 /* palette index -> RGB565, 256 texels wide, 192 of 256 rows used */
#if MX_DC_FAST_PALETTE
  /* Palette conversion stays exact, including animation, but move the
     RGB15 unpacking out of the 49,152-texel inner loop on the SH-4. */
  unsigned short lut[256];
  for(int i = 0; i < 256; i++){
    unsigned c = gfx_pal[i], r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
    lut[i] = (unsigned short)((r << 11) | (g << 6 << 0) | b);
  }
  for(int i = 0; i < 256 * 192; i++) ic_rgb[i] = lut[src[i]];
#else
  for(int y = 0; y < 192; y++) for(int x = 0; x < 256; x++){ unsigned c = gfx_pal[src[y * 256 + x]]; unsigned r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31; ic_rgb[y * 256 + x] = (unsigned short)((r << 11) | (g << 6 << 0) | b); }
#endif
  pvr_txr_load(ic_rgb, tx, 256 * 256 * 2);
}

/* ---- textures ---- */
static pvr_ptr_t tx_bga, tx_bgb, tx_atl, tx_man, tx_wman, tx_ttl;
static pvr_poly_hdr_t hdr_col, hdr_bga, hdr_bgb, hdr_atl, hdr_man, hdr_wman, hdr_ttl;
static const pvr_poly_hdr_t *cur_hdr;
static void use(const pvr_poly_hdr_t *h){ if(cur_hdr != h){ pvr_prim((void *)h, sizeof *h); cur_hdr = h; } }

static pvr_ptr_t load_tex(const unsigned short *rle, int rle_len, int w, int h){
  unsigned short *tmp = (unsigned short *)malloc((size_t)w * h * 2);
  /* Especially relevant when restoring the 1 MB title after a long game:
     a failed SH-4 system-RAM scratch allocation must show fallback text,
     not dereference NULL and hang the whole console. */
  if(!tmp) return 0;
  size_t n = 0, tot = (size_t)w * h;
  for(int i = 0; i + 1 < rle_len && n < tot; i += 2){ unsigned cnt = rle[i]; unsigned short v = rle[i + 1]; while(cnt-- && n < tot) tmp[n++] = v; }
  pvr_ptr_t p = pvr_mem_malloc((size_t)w * h * 2);
  if(p) pvr_txr_load(tmp, p, (uint32)((size_t)w * h * 2));
  free(tmp);
  return p;
}
static void make_hdr(pvr_poly_hdr_t *h, int fmt, int w, int hh, pvr_ptr_t p){
  pvr_poly_cxt_t c;
  pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, fmt | PVR_TXRFMT_NONTWIDDLED, w, hh, p, PVR_FILTER_BILINEAR);
  c.gen.culling = PVR_CULLING_NONE;
  c.txr.uv_clamp = PVR_UVCLAMP_UV;
  pvr_poly_compile(h, &c);
}

/* ---- primitives ---- */
#include "dc_quad_submit.h"
static void vtx(float x, float y, float z, float u, float v, uint32 c, int eol){
  pvr_vertex_t p __attribute__((aligned(32)))=dc_make_vertex(x,y,z,u,v,c,eol);
  pvr_prim(&p, sizeof p);
}
static void quad(float x, float y, float w, float h, float z, uint32 c){
  use(&hdr_col);
  dc_submit_rect(x,y,w,h,z,0,0,0,0,c,c);
}
static void gquad(float x, float y, float w, float h, float z, uint32 ct, uint32 cb){      /* vertical gradient */
  use(&hdr_col);
  dc_submit_rect(x,y,w,h,z,0,0,0,0,ct,cb);
}
/* a textured quad: texel rectangle (sx, sy, sw, sh) of a tw x th texture, drawn at x, y, w, h */
static void tquad(const pvr_poly_hdr_t *hd, int tw, int th, float x, float y, float w, float h, float sx, float sy, float sw, float sh, float z, uint32 c){
  use(hd);
  float u0 = sx / tw, v0 = sy / th, u1 = (sx + sw) / tw, v1 = (sy + sh) / th;
  dc_submit_rect(x,y,w,h,z,u0,v0,u1,v1,c,c);
}
static void atl(float x, float y, float w, float h, const short *r, float z, uint32 c){ tquad(&hdr_atl, 512, 512, x, y, w, h, r[0], r[1], r[2], r[3], z, c); }
/* a quad with four arbitrary corners (a b c d = a triangle strip), for the towel */
static void quad4(const float *x, const float *y, float z, uint32 c){
  use(&hdr_col);
  DC_QUAD_PACKET(q);
  for(int k=0;k<4;k++)q[k]=dc_make_vertex(x[k],y[k],z,0,0,c,k==3);
  dc_submit_quad(q);
}
static void seg(float x0, float y0, float x1, float y1, float w, float z, uint32 c){      /* a line w px wide */
  float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
  if(l < 0.01f) return;
  float nx = -dy / l * w * 0.5f, ny = dx / l * w * 0.5f;
  float X4[4] = { x0 + nx, x1 + nx, x0 - nx, x1 - nx }, Y4[4] = { y0 + ny, y1 + ny, y0 - ny, y1 - ny };
  quad4(X4, Y4, z, c);
}
static void puff(float cx, float cy, float r, float z, uint32 c){ atl(cx - r, cy - r, r * 2, r * 2, DCA_PUFF, z, c); }     /* soft round blob */
/* Aspect-correct existing puff sprite, no new atlas or geometry pool. */
static void soft_oval(float cx,float cy,float rx,float ry,float z,uint32 c){
  atl(cx-rx,cy-ry,rx*2,ry*2,DCA_PUFF,z,c);
}

static float man_zoom = 1.0f;                           /* the end panels draw the man bigger */
static float shx, shy;                                  /* screen shake */
static float X(float cell){ return OX + cell * PXC + shx; }
static float Y(float cell){ return OY + cell * PXC + shy; }
static float XB(float cell){ return OX + cell * PXC; }
static float YB(float cell){ return OY + cell * PXC; }

/* ---- the font (art/dcart.h: ASCII 32..95, upper case; y is the baseline; align 0 left, 1 centre, 2 right) ---- */
static int glyph(int c){ if(c >= 'a' && c <= 'z') c -= 32; if(c < DCA_FONT_FIRST || c >= DCA_FONT_FIRST + DCA_FONT_N) c = '?'; return c - DCA_FONT_FIRST; }
static float text_w(const char *s, float size){ float w = 0; for(; *s; s++) w += DCA_FONT[glyph((unsigned char)*s)][2]; return w * size / DCA_FONT_SIZE; }
static void text(const char *s, float x, float y, float size, uint32 col, int align, float z){
  float sc = size / DCA_FONT_SIZE;
  /* Left-aligned labels need no separate width pass. Fitted UI labels
     already measure once before arriving here. */
  if(align) { float w=text_w(s,size); x-=align==1?w*.5f:w; }
  for(; *s; s++){
    const short *g = DCA_FONT[glyph((unsigned char)*s)];
    if(*s != ' ') tquad(&hdr_atl, 512, 512, x + (g[2] * 0.5f - 22) * sc, y - 36 * sc, 44 * sc, 48 * sc, g[0], g[1], 44, 48, z, col);
    x += g[2] * sc;
  }
}

/* Dreamcast UI primitives share the existing font and colored PVR
   quads. Fitting reserves a glyph-overhang margin and no new texture. */
static float dc_ui_size(const char *label,float size,float width){
  const float actual=text_w(label,size);
  return actual>width&&actual>0?size*width/actual:size;
}
static void dc_ui_text(const char *label,float x,float y,float size,float width,uint32 color,int align,float z){
  text(label,x,y,dc_ui_size(label,size,width),color,align,z);
}
static void dc_ui_panel(float x,float y,float w,float h,float z,uint32 accent){
  quad(x+3,y+4,w,h,z,argb(5,8,17,196));
  quad(x,y,w,h,z+.02f,argb(18,27,43,250));
  quad(x,y,w,2,z+.03f,accent);
  quad(x,y+h-1,w,1,z+.03f,argb(64,86,107,255));
}
static void dc_ui_key(const char *key,const char *label,float x,float y,float w,uint32 accent,float z){
  const float kw=fmaxf(26.0f,text_w(key,13)+14);
  quad(x,y-16,kw,22,z,argb(44,62,83,255));
  quad(x,y-16,kw,2,z+.01f,accent);
  dc_ui_text(key,x+kw*.5f,y,13,kw-8,accent,1,z+.1f);
  dc_ui_text(label,x+kw+8,y,15,w-kw-14,WHITE,0,z+.1f);
}

/* ---- tiny particle pool driven by core events and the idle gags ---- */
enum { PK_BIT, PK_STINK, PK_FLY, PK_ZZZ, PK_SWEAT, PK_HEART, PK_GLINT };
typedef struct { float x, y, vx, vy, life, max; uint32 c; int kind; } Part;
static Part parts[256];
/* The highest slot ever occupied since the last expiry sweep. One integer,
   no extra particle storage; an empty pool skips both update and drawing. */
#ifndef MX_DC_PARTICLE_BOUNDS
#define MX_DC_PARTICLE_BOUNDS 1
#endif
static int part_high_water;
#ifndef MX_DC_PARTICLE_HINT
#define MX_DC_PARTICLE_HINT 1
#endif
#if MX_DC_PARTICLE_HINT
/* The first vacant slot. Updated on expiry so rendered particle order is
   unchanged, but an explosion no longer rescans the 256-slot pool for
   each flying spark or collapse chip. */
static int part_free_hint;
#endif
static void reset_particles(void){
  memset(parts,0,sizeof parts);
  part_high_water=0;
#if MX_DC_PARTICLE_HINT
  part_free_hint=0;
#endif
}
static float frand(void){ return (float)rand() / (float)RAND_MAX; }
static void spawn_k(int kind, float x, float y, float vx, float vy, float life, uint32 c){      /* x,y in cells, vx,vy in px/s */
#if MX_DC_PARTICLE_HINT
  for(int i = part_free_hint; i < 256; i++) if(parts[i].life <= 0){
    parts[i].x = XB(x); parts[i].y = YB(y); parts[i].vx = vx; parts[i].vy = vy; parts[i].life = parts[i].max = life; parts[i].c = c; parts[i].kind = kind;
    part_free_hint = i + 1;
    if(part_high_water < i + 1) part_high_water = i + 1;
    return;
  }
#else
  for(int i = 0; i < 256; i++) if(parts[i].life <= 0){
    parts[i].x = XB(x); parts[i].y = YB(y); parts[i].vx = vx; parts[i].vy = vy; parts[i].life = parts[i].max = life; parts[i].c = c; parts[i].kind = kind;
    if(part_high_water < i + 1) part_high_water = i + 1;
    return;
  }
#endif
}
static void spawn(float x, float y, uint32 c, float spd){
  spawn_k(PK_BIT, x, y, (frand() - 0.5f) * spd, -frand() * spd, 0.7f + frand() * 0.8f, c);
}

/* ---- achievements / outfits (persisted to VMU when available) ---- */
static MxStats stats;
static int outfit_sel, toast_id = -1, toast_q[6], toast_nq; static float toast_t;
static void toast_push(int id){ if(toast_nq < 6) toast_q[toast_nq++] = id; }
static unsigned outfit_seen = 1;                                   /* outfits already owned (bit per outfit): a new one pops a "NEW OUTFIT" toast, ids 100+ */
static void outfit_scan(int quiet){ for(int i = 0; i < MX_NUM_OUTFITS; i++){ if(mx_outfit_unlocked(&stats, i) && !((outfit_seen >> i) & 1)){ outfit_seen |= 1u << i; if(!quiet) toast_push(100 + i); } } }
static void toast_tick(void){
  if(toast_id >= 0){ toast_t += DT; if(toast_t > 2.8f) toast_id = -1; }
  if(toast_id < 0 && toast_nq){ toast_id = toast_q[0]; for(int i = 1; i < toast_nq; i++) toast_q[i - 1] = toast_q[i]; toast_nq--; toast_t = 0; }
}
/* the man's colours: boxers (red family) and towel (pink family) are re-tinted in the decoded atlas by hue, keeping each texel's brightness */
static int man_fur;                                                          /* the Wolfman outfit: flying frames get the wolf head */
/* Four tiny pressure-art colors follow recolor_man, not the original
   flesh tone when Wolfman fur or another skin variant is selected. */
static uint32 belly_tone[4];
static int cel_active,dc_atlas_cel;
static void recolor_man(int o){
  if(!tx_man) return;
  int cel=mx_art_active(&stats,&console_opt);
  uint8_t sh[6][3], sk[4][3]; mx_outfit_shades(o, sh); int fur = mx_outfit_skin(o, sk);
  size_t tot = (size_t)DCT_MAN_W * DCT_MAN_H;
  unsigned short *tmp = (unsigned short *)malloc(tot * 2);
  if(!tmp) return;
  /* One temporary atlas replaces the old permanent 1024x512 source atlas
     PLUS a second temporary copy. Every change starts from the original
     RLE bytes, so repeated outfit switching cannot accumulate tint errors. */
  int next_atlas=cel&&MX_CEL_DC_AVAILABLE;
  int human_len,wolf_len;
  const unsigned short *human=mx_dc_rle(0,next_atlas,&human_len);
  const unsigned short *wolf=mx_dc_rle(1,next_atlas,&wolf_len);
  int switch_wolf=tx_wman&&next_atlas!=dc_atlas_cel;
  /* Validate both sources before either texture or its frame table changes. */
  if(!mx_dc_rle_valid(human,human_len,tot)||
     (switch_wolf&&!mx_dc_rle_valid(wolf,wolf_len,tot))){free(tmp);return;}
  mx_dc_rle_decode(human,human_len,tmp);
  for(size_t i = 0; i < tot; i++){
    unsigned short v = tmp[i]; unsigned a = (v >> 12) & 15, r = ((v >> 8) & 15) * 17, g = ((v >> 4) & 15) * 17, b = (v & 15) * 17;
    int mx_ = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx_ - mn;
    if(fur && a && r >= 190 && g * 100 >= 62 * (int)r && g * 100 <= 88 * (int)r && b * 100 >= 45 * (int)r && b * 100 <= 74 * (int)r && (int)(g - b) * 100 >= 11 * (int)r){   /* skin: his pink becomes grey fur, same brightness steps */
      int nr = sk[0][0] * (int)r / 244, ng = sk[0][1] * (int)r / 244, nb = sk[0][2] * (int)r / 244;
      nr = nr > 255 ? 255 : nr; ng = ng > 255 ? 255 : ng; nb = nb > 255 ? 255 : nb;
      v = (unsigned short)((a << 12) | ((nr >> 4) << 8) | ((ng >> 4) << 4) | (nb >> 4));
    } else if(a && d * 100 > 40 * mx_ && r == (unsigned)mx_ && r > 120 && b > g){      /* saturated, red-dominant and leaning to blue (not skin or hair) */
      int pink = b * 100 > 45 * (int)r;                                         /* the towel is the pinker one */
      const uint8_t *tc = pink ? sh[3] : sh[0];
      int lum = (int)r * 100 / (pink ? 255 : 224);
      int nr = tc[0] * lum / 100, ng = tc[1] * lum / 100, nb = tc[2] * lum / 100;
      nr = nr > 255 ? 255 : nr; ng = ng > 255 ? 255 : ng; nb = nb > 255 ? 255 : nb;
      v = (unsigned short)((a << 12) | ((nr >> 4) << 8) | ((ng >> 4) << 4) | (nb >> 4));
    }
    if(cel&&!next_atlas&&a){ /* true Cel art already has its painted colors */
      uint8_t ink[3]={(uint8_t)(((v>>8)&15)*17),(uint8_t)(((v>>4)&15)*17),(uint8_t)((v&15)*17)};
      mx_art_color(ink);
      v=(unsigned short)((a<<12)|((ink[0]>>4)<<8)|((ink[1]>>4)<<4)|(ink[2]>>4));
    }
    tmp[i] = v;
  }
  pvr_wait_ready();
  pvr_txr_load(tmp, tx_man, (uint32)(tot * 2));
  if(switch_wolf){
    mx_dc_rle_decode(wolf,wolf_len,tmp);
    pvr_txr_load(tmp,tx_wman,(uint32)(tot*2));
  }
  free(tmp);
  dc_atlas_cel=next_atlas;
  man_fur = fur;cel_active=cel;
  if(cel)for(int k=0;k<4;k++)mx_art_color(sk[k]);
  for(int k=0;k<4;k++)
    belly_tone[k]=argb(sk[k][0],sk[k][1],sk[k][2],255);
}
static void handle_events(void){
  for(int i = 0; i < world.nev; i++){
    const MxEvent *e = &world.ev[i];
    { int sn[2], nn = mx_event_sfx(e, sn); for(int k = 0; k < nn; k++) sfx_play(sn[k], 64); }
    switch(e->type){
    case EV_CELL: { const uint8_t *m = mx_material_rgb(e->m);
      spawn(e->x, e->y, argb(m[0], m[1], m[2], 255), 260); spawn(e->x, e->y, argb(m[0] / 2, m[1] / 2, m[2] / 2, 255), 220); break; }
    case EV_TNT_FUSE: tnt_toast_t=100;tnt_toast_fuse=1;
      for(int k=0;k<3;k++)spawn(e->x,e->y,argb(255,170,60,255),220);break;
    case EV_TNT_SAFE: tnt_toast_t=72;tnt_toast_fuse=0;break;
    case EV_BOOM:   for(int k = 0; k < 30; k++) spawn(e->x, e->y, k & 1 ? argb(255, 160, 40, 255) : argb(255, 220, 90, 255), 600); break;
    case EV_SPLAT:  for(int k = 0; k < 20; k++) spawn(e->x, e->y, argb(125, 255, 90, 255), 380); break;
    case EV_CRACK:  for(int k = 0; k < 3; k++) spawn(e->x, e->y, e->m == MX_GLASS ? argb(235, 250, 255, 255) : argb(200, 190, 170, 255), 120);
                    break;
    case EV_THUD: if(e->a > R(0.6)) for(int k = 0; k < 4; k++)
      spawn(e->x, e->y, argb(175, 165, 145, 235), 190); break;
    case EV_CRUMBLE: {
      int tier=mx_crumble_tier(e->a);
      /* The old collapse emitted every chip at exactly one point, so even
         a large building read as a small smoky dot. Spread the SAME bounded
         8-14 particles over two visible facade layers. This is deterministic
         placement only; the normal lifetime and motion remain unchanged. */
      float reach=tier>=2?5.5f:2.5f;
      for(int k=0;k<8+2*tier;k++){
        float dx=((k%7)-3)*(reach/3.0f);
        float dy=((k/7)-1)*(tier>=2?2.0f:1.0f);
        spawn(e->x+dx,e->y+dy,
              k&1?argb(191,181,162,240):argb(140,134,127,240),280);
      }
      if(tier>=2) collapse_toast_t=75+12*tier;
      break; }
    case EV_BOUNCE: for(int k = 0; k < 10; k++) spawn(e->x, e->y, k & 1 ? argb(255, 126, 176, 255) : argb(255, 255, 255, 255), 420); break;
    case EV_TARGET: for(int k = 0; k < 14; k++) spawn(e->x, e->y, argb(255, 255, 255, 255), 360);
      if(e->b > 0) bank_toast_t = 105; break;
    case EV_AIR:     spawn_k(PK_SWEAT, MX_VALVE_X + (frand() - 0.5f) * 2, MX_VALVE_Y + 3, (frand() - 0.5f) * 40, -40 - frand() * 40, 0.5f, argb(220, 235, 255, 255)); break;
    case EV_AIRPOP:  for(int k = 0; k < 30; k++) spawn(e->x, e->y, k & 1 ? argb(255, 60, 60, 255) : k & 2 ? argb(255, 240, 220, 255) : argb(125, 255, 90, 255), 700); break;
    case EV_FART:    for(int k = 0; k < 10; k++) spawn_k(PK_STINK, e->x, e->y, (frand() - 0.5f) * 140, (frand() - 0.5f) * 90, 1.2f, argb(180, 225, 60, 255)); break;
    case EV_SPLOOSH: for(int k = 0; k < 40; k++) spawn(e->x, e->y, argb(125, 255, 90, 255), 760); break;
    case EV_TUBE: { const uint32 TC[3] = { argb(255, 154, 60, 255), argb(79, 208, 255, 255), argb(140, 255, 90, 255) };   /* posted through a pneumatic tube */
      for(int k = 0; k < 14; k++){ spawn(e->x, e->y, TC[e->m % 3], 300); spawn(e->a, e->b, TC[e->m % 3], 420); } break; }
    case EV_WALK:  for(int k = 0; k < 8; k++) spawn(e->x, e->y + 2.3f, argb(255, 255, 255, 255), 200); break;
    case EV_PUNCH: for(int k = 0; k < (e->a > 0 ? 12 : 3); k++) spawn(e->x, e->y, k & 1 ? argb(255, 255, 255, 255) : argb(255, 210, 63, 255), e->m ? 420 : 300); break;
    case EV_SLAM:  for(int k = 0; k < 14; k++) spawn(e->x, e->y + 2.3f, k & 1 ? argb(255, 255, 255, 255) : argb(200, 190, 170, 255), 380); break;
    case EV_PAD:   for(int k = 0; k < (e->m ? 16 : 8); k++) spawn(e->x, e->y, k & 1 ? argb(255, 126, 176, 255) : argb(255, 255, 255, 255), 460); break;
    case EV_HURT:  for(int k = 0; k < 12; k++) spawn(e->x, e->y, k & 1 ? argb(255, 74, 74, 255) : argb(255, 255, 255, 255), 420); break;
    case EV_OOF:   for(int k = 0; k < 10; k++) spawn(e->x, e->y, k & 1 ? argb(255, 210, 63, 255) : argb(255, 255, 255, 255), 520); break;
    case EV_SURVIVOR: survivor_toast_t=120;
      for(int k=0;k<6;k++)spawn(e->x,e->y,k&1?argb(255,210,63,255):argb(190,180,160,255),230);
      break;
    case EV_DISTRICT: parry_toast_t=0;was_aim=0;dc_valve_equipped=0;world.valve_ok=0;reset_particles();
      break;
    case EV_HEAL:  for(int k = 0; k < 8; k++) spawn(e->x, e->y, argb(255, 255, 255, 255), 520); break;
    case EV_BONK:  for(int k = 0; k < 16; k++) spawn(e->x, e->y, k & 1 ? argb(255, 210, 63, 255) : argb(255, 255, 255, 255), e->m == 2 ? 580 : 520); if(e->m==2){parry_toast_t=72;parry_toast_bonus=e->a>0;} break;
    case EV_THROW: case EV_SWING: for(int k = 0; k < 4; k++) spawn(e->x, e->y, argb(255, 255, 255, 255), 160); break;
    default: break;   /* AICA sounds are routed through mx_event_sfx above. */
    }
  }
}



/* belly / rear jiggle, in sprite pixels of the old 4-px-per-cell art (the core keeps them in cells), plus squash factors */
typedef struct { float bx, by, rx, ry, sx, sy; } Jig;
static Jig man_jig(void){
  const MxMan *m = &world.man; Jig j = { m->bx * 4, m->by * 4, m->rx * 4, m->ry * 4, 1, 1 };
  if(m->sq > 0.04f){
    float q = m->sq * 0.12f;                                             /* up to 12 % squash along the impact direction */
    if(fabsf(m->sqx) > fabsf(m->sqy)){ j.sx = 1 - q; j.sy = 1 + q * 0.5f; } else { j.sy = 1 - q; j.sx = 1 + q * 0.5f; }
  }
  return j;
}
static float blob(float dx, float dy, float rad){ float d2 = dx * dx + dy * dy, r2 = rad * rad; if(rad < 2) r2 = 4; return d2 < r2 ? 1.0f - d2 / r2 : 0.0f; }

/* one frame of the man (art/dcart.h, MAN texture): a smooth sprite 1.6x the size it is drawn at.  Without a Jig it is one quad; with one it is a small
   mesh whose vertices are pushed by the belly / rear springs (the same weights as the pixel version had) and squashed about the anchor. */
#define MG_X 8
#define MG_Y 10
static float man_rot;                                                       /* radians the next draw_frame turns the sprite by (flight pitch, tumble, a stuck man's rock) */
static void draw_frame(int fr, float cx, float cy, int face, float z, const Jig *jg){
  if(man_fur && fr >= 0 && fr < MSF_NBASE) fr += MSF_NBASE;                  /* the Wolfman's frames follow the human ones */
  /* Two independent 1 MB PVR atlases avoid substituting human face/hair
     textures for the 32 Wolfman poses which did not fit in the old shared
     sheet. A failed Wolfman allocation degrades safely to human imagery. */
  if(fr >= MSF_NBASE && !tx_wman) fr -= MSF_NBASE;
  const short *f = mx_dc_frame(fr,dc_atlas_cel);
  float sc = DCM_SCALE * man_zoom, s = PXC / 4.0f;
  int live = jg && (jg->bx != 0 || jg->by != 0 || jg->rx != 0 || jg->ry != 0 || jg->sx != 1 || jg->sy != 1);
  float sx = live ? jg->sx : 1, sy = live ? jg->sy : 1;
  int gx = live ? MG_X : 1, gy = live ? MG_Y : 1;
  float px[MG_Y + 1][MG_X + 1], py[MG_Y + 1][MG_X + 1];
  for(int j = 0; j <= gy; j++) for(int i = 0; i <= gx; i++){
    float u = f[2] * (float)i / gx, v = f[3] * (float)j / gy;                  /* sprite pixel (0..w, 0..h) */
    float dx = 0, dy = 0;
    if(live){
      float wb = blob(u - f[6], v - f[7], (float)f[8]), wr = blob(u - f[9], v - f[10], (float)f[11]);
      dx = (jg->bx * wb + jg->rx * wr) * s; dy = (jg->by * wb + jg->ry * wr) * s;
    }
    float ex = (u - f[4]) * sc * sx, ey = (v - f[5]) * sc * sy;
    if(man_rot != 0){ float c = cosf(man_rot), sn = sinf(man_rot), rx = ex * c - ey * sn; ey = ex * sn + ey * c; ex = rx; }
    px[j][i] = cx + (face > 0 ? ex : -ex) + dx;
    py[j][i] = cy + ey + dy;
  }
  /* One cohesive warm top-left lighting gradient across the *whole* sprite,
     including the jiggle mesh. Reusing vertex colour adds no texture reads,
     extra geometry, or additional heap/VRAM; no per-cell checkerboard. */
  uint32 light[MG_Y + 1][MG_X + 1];
  for(int j=0;j<=gy;j++)for(int i=0;i<=gx;i++){
    int fall=3*i/gx+10*j/gy,bright=255-fall;
    light[j][i]=argb(bright,bright-1,bright-3,255);
  }
  use(fr >= MSF_NBASE ? &hdr_wman : &hdr_man);
  for(int j = 0; j < gy; j++) for(int i = 0; i < gx; i++){
    float u0 = (f[0] + f[2] * (float)i / gx) / DCT_MAN_W, u1 = (f[0] + f[2] * (float)(i + 1) / gx) / DCT_MAN_W;
    float v0 = (f[1] + f[3] * (float)j / gy) / DCT_MAN_H, v1 = (f[1] + f[3] * (float)(j + 1) / gy) / DCT_MAN_H;
    DC_QUAD_PACKET(q);
    q[0]=dc_make_vertex(px[j][i],py[j][i],z,u0,v0,light[j][i],0);
    q[1]=dc_make_vertex(px[j][i+1],py[j][i+1],z,u1,v0,light[j][i+1],0);
    q[2]=dc_make_vertex(px[j+1][i],py[j+1][i],z,u0,v1,light[j+1][i],0);
    q[3]=dc_make_vertex(px[j+1][i+1],py[j+1][i+1],z,u1,v1,light[j+1][i+1],1);
    dc_submit_quad(q);
  }
}

/* Geometry stays in the active HD frame. Coordinates at the outer edge
   stop at the centers of its first/last texels, including bilinear taps.
   The mesh is subdivided only inside a spring's anatomical support. */
typedef struct { const short *f; float px_per_q8,screen_scale,x0,x1,y0,y1; } ResultMesh;
enum { DC_RESULT_X=126, DC_RESULT_Y=234 };
static void result_vertex(const ResultMesh *mesh,float x,float y,int warp,int end){
  const short *f=mesh->f;
  float u=f[4]+x*mesh->px_per_q8,v=f[5]+y*mesh->px_per_q8;
  float dx=0,dy=0;
  if(warp){
    MxRbPoint p={(int)x,(int)y},d=mx_result_body_destination(&results.body,p);
    dx=d.x-p.x;dy=d.y-p.y;
  }
  int light=255-(int)(3*u/f[2]+10*v/f[3]);
  vtx(DC_RESULT_X+(x+dx)*mesh->screen_scale,DC_RESULT_Y+(y+dy)*mesh->screen_scale,
      Z_END+1,(f[0]+u)/DCT_MAN_W,(f[1]+v)/DCT_MAN_H,argb(light,light-1,light-3,255),end);
}
static void result_quad(const ResultMesh *mesh,float l,float r,float t,float b,int warp){
  result_vertex(mesh,l,t,warp,0);result_vertex(mesh,r,t,warp,0);
  result_vertex(mesh,l,b,warp,0);result_vertex(mesh,r,b,warp,1);
}
static void result_patch(const ResultMesh *mesh,int region,int l,int cx,int r,int t,int cy,int b){
  if(!(results.body.warped&(1u<<region))){
    result_quad(mesh,l*256,r*256,t*256,b*256,0);return;
  }
  int xs[]={l*256,(l+cx)*128,cx*256,(cx+r)*128,r*256};
  int ys[]={t*256,(t+cy)*128,cy*256,(cy+b)*128,b*256};
  for(int j=0;j<4;j++)for(int i=0;i<4;i++)
    result_quad(mesh,xs[i],xs[i+1],ys[j],ys[j+1],1);
}
/* Keep the established neutral shell and its light interpolation on every
   inactive side. Only split the selected half around its compact field. */
static void result_rear_side(const ResultMesh *mesh,int side){
  int region=side<0?MX_RB_CHEEK_L:MX_RB_CHEEK_R;
  int active=results.body.warped&(1u<<region);
  int inner=MX_RB_CHEEK_INNER,outer=active?MX_RB_CHEEK_OUTER:13*256;
  int l=side<0?-outer:inner,r=side<0?-inner:outer;
  const int shell_top=4*256,shell_bottom=16*256;
  result_quad(mesh,side<0?mesh->x0:r,side<0?l:mesh->x1,shell_top,shell_bottom,0);
  if(!active){
    result_quad(mesh,l,r,shell_top,shell_bottom,0);
    return;
  }
  result_quad(mesh,l,r,shell_top,MX_RB_CHEEK_TOP,0);
  result_quad(mesh,l,r,MX_RB_CHEEK_BOTTOM,shell_bottom,0);
  static const int xs[]={MX_RB_CHEEK_INNER,3*256,5*256,7*256,8*256,10*256,12*256,14*256,MX_RB_CHEEK_OUTER};
  static const int ys[]={MX_RB_CHEEK_TOP,8*256,10*256,12*256,MX_RB_CHEEK_BOTTOM};
  for(int j=0;j<4;j++)for(int i=0;i<8;i++){
    int left=side<0?-xs[8-i]:xs[i],right=side<0?-xs[7-i]:xs[i+1];
    result_quad(mesh,left,right,ys[j],ys[j+1],1);
  }
}
static void draw_result_actor(void){
  int fr=mx_result_frame_id(mx_result_controls_pose(&results));
  if(man_fur && tx_wman)fr+=MSF_NBASE;
  const short *f=mx_dc_frame(fr,dc_atlas_cel);
  float k=f[12]/(360.0f*256);
  ResultMesh m={f,k,k*DCM_SCALE*3.3f,(0.5f-f[4])/k,(f[2]-0.5f-f[4])/k,
                                     (0.5f-f[5])/k,(f[3]-0.5f-f[5])/k};
  int rear=results.body.rear;
  int top=(rear?4:-10)*256,bottom=(rear?16:-1)*256;
  soft_oval(DC_RESULT_X,338,57,8,Z_END+0.5f,argb(5,7,14,215));
  use(fr>=MSF_NBASE?&hdr_wman:&hdr_man);
  if(!results.pose.contacts){
    result_quad(&m,m.x0,m.x1,m.y0,m.y1,0);
    return;
  }
  result_quad(&m,m.x0,m.x1,m.y0,top,0);
  if(rear){
    result_quad(&m,-MX_RB_CHEEK_INNER,MX_RB_CHEEK_INNER,top,bottom,0);
    result_rear_side(&m,-1);
    result_rear_side(&m,1);
  }else{
    result_quad(&m,m.x0,-16*256,top,bottom,0);
    result_quad(&m,-7*256,7*256,top,bottom,0);
    result_quad(&m,16*256,m.x1,top,bottom,0);
    result_patch(&m,MX_RB_PIT_L,-16,-10,-7,-10,-6,-1);
    result_patch(&m,MX_RB_PIT_R,7,10,16,-10,-6,-1);
    result_quad(&m,m.x0,m.x1,bottom,0,0);
    result_quad(&m,m.x0,-7*256,0,10*256,0);
    result_patch(&m,MX_RB_BELLY,-7,0,7,0,4,10);
    result_quad(&m,7*256,m.x1,0,10*256,0);
    bottom=10*256;
  }
  result_quad(&m,m.x0,m.x1,bottom,m.y1,0);
}

/* the towel of the man whose centre is at cx,cy (core/cloth.c): pass 0 = the part behind him, 1 = the part in front.  The sprites are drawn at
   0.36 px per design unit at 4 px per cell, so a design unit is 0.36 * PXC / 4 screen pixels. */
static void draw_cloth(const Cloth *cl, float cx, float cy, int face, float z, int pass){
  ClothQuad q[CL_NQ];
  int n = cloth_quads(cl, q);
  float s = 0.36f * PXC / 4.0f * man_zoom;
  uint32 ol = argb(MS_PAL[MS_CL_OUT - 1][0], MS_PAL[MS_CL_OUT - 1][1], MS_PAL[MS_CL_OUT - 1][2], 255);
  for(int k = 0; k < n; k++){
    const ClothQuad *o = &q[k];
    if((o->z >= 0) != (pass != 0)) continue;
    float qx[4], qy[4];
    for(int m = 0; m < 4; m++){ qx[m] = cx + face * o->x[m] * s; qy[m] = cy + o->y[m] * s; }
    int v = MS_CL_COL[o->face][o->stripe][o->shade] - 1;
    quad4(qx, qy, z, argb(MS_PAL[v][0], MS_PAL[v][1], MS_PAL[v][2], 255));
    float w = s * 1.1f + 0.6f, zo = z + 0.05f;
    if(o->edge & 1) seg(qx[0], qy[0], qx[2], qy[2], w, zo, ol);
    if(o->edge & 2) seg(qx[1], qy[1], qx[3], qy[3], w, zo, ol);
    if(o->edge & 4) seg(qx[0], qy[0], qx[1], qy[1], w, zo, ol);
    if(o->edge & 8) seg(qx[2], qy[2], qx[3], qy[3], w, zo, ol);
  }
}

/* ---- idle gags (art/manidle.h): sound is not implemented on the Dreamcast port yet, so the gags are visual only ---- */
static MiState mi;
static int fcount;
static ClothActor tow_play, tow_win[2];          /* towels: the man in the sling, the two victory dancers */
/* a man frame with his towel: the cloth behind him, the sprite, the cloth in front */
static void man_with_towel(ClothActor *ta, int fr, float x, float y, int face, float z, const Jig *jg){
  /* All calls take an unshifted base-frame index. Never read MS_HAND[-1]
     or beyond its base sheet when a nonstandard character mode is active. */
  if(fr < 0 || fr >= MSF_NBASE) return;
  cloth_actor_frame(ta, fcount, mx_dc_hand(fr,dc_atlas_cel), face);
  if(ta->live) draw_cloth(&ta->c, x, y, face, z - 0.5f, 0);
  draw_frame(fr, x, y, face, z, jg);
  if(ta->live) draw_cloth(&ta->c, x, y, face, z + 0.5f, 1);
}
static void idle_fx(int fx, float wx, float wy, int face){
  switch(fx){ case FX_SLAP: sfx_play(SFX_SLAP, 64); break; case FX_GRUNT: sfx_play(SFX_GRUNT, 64); break; case FX_BURP: sfx_play(SFX_BURP, 64); break; case FX_FART: sfx_play(SFX_FART, 64); break;
    case FX_FLICK: sfx_play(SFX_FLICK, 64); break; case FX_TAUNT: sfx_play(SFX_TAUNT, 64); break; case FX_EEK: sfx_play(SFX_EEK, 64); break; case FX_SNAP: sfx_play(SFX_SLAP, 64); sfx_play(SFX_BOING, 64); break;
    case FX_SNORE: sfx_play(SFX_SNORE, 64); break; case FX_KISS: case FX_POP: sfx_play(SFX_POP, 64); break; case FX_SPARKLE: sfx_play(SFX_STRETCH, 64); break; case FX_DISCO: case FX_BOING: sfx_play(SFX_BOING, 64); break;
    case FX_YAWN: sfx_play(SFX_YAWN, 64); break; case FX_WHEW: sfx_play(SFX_WHEW, 64); break; case FX_WHOOSH: sfx_play(SFX_WHOOSH, 64); break; default: break; }
  float mxp = wx + face * 1.3f, myp = wy - 3.6f;
  switch(fx){
  case FX_SLAP:  spawn_k(PK_SWEAT, wx - 2, wy - 4, -40, -80, 0.5f, argb(190, 230, 255, 255)); spawn_k(PK_SWEAT, wx + 2, wy - 4, 40, -80, 0.5f, argb(190, 230, 255, 255)); break;
  case FX_GRUNT: spawn_k(PK_SWEAT, wx + 2, wy - 4, 30, -90, 0.5f, argb(190, 230, 255, 255)); break;
  case FX_BURP:  for(int k = 0; k < 6; k++) spawn_k(PK_STINK, mxp, myp, face * (50 + frand() * 70), (frand() - 0.5f) * 40, 1.1f + frand() * 0.5f, argb(140, 225, 80, 255)); break;
  case FX_FART:
    for(int k = 0; k < 9; k++) spawn_k(PK_STINK, wx + (frand() - 0.5f) * 3, wy + 1.5f, (frand() - 0.5f) * 110, -frand() * 50, 1.4f + frand() * 0.7f, argb(130, 215, 70, 255));
    for(int k = 0; k < 3; k++) spawn_k(PK_FLY, wx + (frand() - 0.5f) * 3, wy - frand() * 3, 0, 0, 2.5f, argb(20, 20, 20, 255));
    break;
  case FX_FLICK: spawn_k(PK_BIT, mxp, myp, face * (140 + frand() * 60), -(60 + frand() * 50), 1.2f, argb(125, 255, 90, 255)); break;
  case FX_WHOOSH: for(int k = 0; k < 6; k++) spawn_k(PK_BIT, wx + (frand() - 0.5f) * 8, wy - frand() * 5, (frand() - 0.5f) * 160, (frand() - 0.5f) * 80, 0.5f, argb(255, 160, 205, 255)); break;
  case FX_TAUNT: for(int k = 0; k < 4; k++) spawn_k(PK_BIT, wx + (frand() - 0.5f) * 5, wy + 2, (frand() - 0.5f) * 90, -frand() * 120, 0.6f, argb(255, 255, 255, 255)); break;
  case FX_EEK:   for(int k = 0; k < 4; k++) spawn_k(PK_SWEAT, wx + (k & 1 ? 2 : -2), wy - 5, (k & 1 ? 1 : -1) * (30 + 15 * k), -90, 0.6f, argb(190, 230, 255, 255)); break;
  case FX_SNAP:  for(int k = 0; k < 4; k++) spawn_k(PK_BIT, wx + (frand() - 0.5f) * 5, wy - 3, (frand() - 0.5f) * 120, -frand() * 90, 0.5f, argb(255, 255, 210, 60)); break;
  case FX_WHEW:  spawn_k(PK_SWEAT, wx + 3, wy - 6, 30, -60, 0.8f, argb(200, 190, 232, 255)); break;
  case FX_SNORE: spawn_k(PK_ZZZ, wx + face * 3, wy - 5, 20 * face, -45, 1.4f, argb(255, 255, 255, 255)); break;
  case FX_KISS:  for(int k = 0; k < 3; k++) spawn_k(PK_HEART, wx + face * (3 + k * 0.6f), wy - 5 - k * 0.5f, face * (40 + frand() * 40), -(40 + frand() * 30), 1.5f + frand() * 0.4f, argb(255, 95, 147, 255)); break;
  case FX_SPARKLE: for(int k = 0; k < 5; k++) spawn_k(PK_GLINT, wx + (frand() - 0.5f) * 9, wy - frand() * 9, 0, -8, 0.5f + frand() * 0.4f, argb(255, 247, 194, 255)); break;
  case FX_DISCO: spawn_k(PK_GLINT, wx + (frand() < 0.5f ? 1 : -1) * (3 + frand() * 3), wy - 5 - frand() * 3, 0, -8, 0.5f, argb(255, 255, 120, 255)); break;
  case FX_POP:   for(int k = 0; k < 2; k++) spawn_k(PK_BIT, wx + (k ? 2.5f : -2.5f), wy - 3, (k ? 1 : -1) * (40 + frand() * 40), -50 - frand() * 40, 0.4f, argb(255, 255, 255, 255)); break;
  default: break;
  }
}

/* one 60 Hz tick of everything cosmetic: idle gags, trails, particles */
static void fx_step(int calm, int strain){
  fcount++;
  if(collapse_toast_t>0)collapse_toast_t--;
  if(tnt_toast_t>0)tnt_toast_t--;
  if(calm){ mi_update_style(&mi,cel_active); if(mi.fx) idle_fx(mi.fx, world.man.x, world.man.y, 1); } else mi_reset(&mi);     /* gags run only while he waits, hands off */
  if(world.state == MX_PLAY && world.man.mode == MAN_FLY && fcount % 10 == 0)                                  /* stink trail */
    spawn_k(PK_STINK, world.man.x - (world.man.vx > 0 ? 2 : -2), world.man.y + 1, (frand() - 0.5f) * 30, (frand() - 0.5f) * 20, 0.7f + frand() * 0.4f, argb(135, 220, 75, 255));
  if(strain && fcount % 7 == 0)                                                                                 /* straining in the sling */
    spawn_k(PK_SWEAT, world.man.x + (frand() - 0.5f) * 3, world.man.y - 4, (frand() - 0.5f) * 60, -frand() * 70, 0.5f, argb(190, 230, 255, 255));
  for(int i = 0; i < (MX_DC_PARTICLE_BOUNDS ? part_high_water : 256); i++) if(parts[i].life > 0){
    Part *p = &parts[i]; p->life -= DT; p->x += p->vx * DT; p->y += p->vy * DT;
    switch(p->kind){
    case PK_STINK: p->vx *= 0.97f; p->vy = p->vy * 0.97f - 18.0f * DT; break;      /* drifts up, never falls */
    case PK_FLY:   p->vx *= 0.9f;  p->vy *= 0.9f; break;
    case PK_ZZZ:   p->vx *= 0.98f; break;
    case PK_SWEAT: p->vy += 700.0f * DT; if(p->y > 452) p->life = 0; break;
    default:       p->vy += 900.0f * DT; if(p->y > 452){ p->y = 452; p->vy *= -0.3f; p->vx *= 0.6f; }
    }
#if MX_DC_PARTICLE_HINT
    if(p->life <= 0 && i < part_free_hint) part_free_hint = i;
#endif
  }
  while(part_high_water && parts[part_high_water - 1].life <= 0)
    part_high_water--; /* never skip a live slot */
}

/* The title: the whole landscape with the man dropping butt-first on a landlord (a 852x480 picture, art/dcart.h, from the HTML title, logo included).
   The picture is wider than the screen, so the screen pans across it: hold on the logo, glide right to the man, hold, glide back. */
static int on_title = 1, title_t, paused, title_lv;
static int pause_row;
static MxFpsMeter dc_fps;
static unsigned long long dc_prev_ms;
/* Last draw-list CPU time and the prior 60-frame high-water, in milliseconds. */
static unsigned dc_draw_ms_last,dc_draw_ms_peak,dc_draw_ms_window,dc_draw_window_frames;
/* The PVR cutscene is a separate timeline. Never tick world physics,
   landlord attacks, or achievement/save state behind the intro/end film.
   Title and pause likewise freeze the world; only live gameplay advances. */
static int dc_world_tick_allowed(void){
  return !on_title && !paused && !in_intro;
}
static void dc_frame_complete(int simulated){
  unsigned long long now=timer_ms_gettime64();
  if(dc_prev_ms&&now>=dc_prev_ms)
    mx_fps_meter_add(&dc_fps,(unsigned)(now-dc_prev_ms),1000u,1u,(unsigned)simulated);
  dc_prev_ms=now;
}
static int nofight;                                       /* 1 = landlords don't fight back (title: Y; pause: X) */
#include "vmu_save.h"
#define dc_save_sync() do { if(!replay.playing)dc_save_sync(); } while(0)
static int title_pan(int t, int range){                 /* 0..range for tick t: hold (90), glide right (160), hold (150), glide back (160), smoothstep */
  t %= 560;
  int k = t < 90 ? 0 : t < 250 ? t - 90 : t < 400 ? 160 : t < 560 ? 160 - (t - 400) : 0;
  int u = (k * 256) / 160;
  return (range * ((u * u * (3 * 256 - 2 * u)) >> 16)) >> 8;
}
static uint32 tube_color(int index){
  return index==0?argb(255,154,60,255):index==1?argb(79,208,255,255):argb(140,255,90,255);
}
static void contract_rect(void *screen,int x,int y,int w,int h,int mat){
  (void)screen;uint32 col;
  if(mat==MX_CARD_TARGET)col=argb(255,104,140,255);
  else if(mat==MX_CARD_PAD)col=argb(113,242,142,255);
  else if(mat>=MX_CARD_TUBE)col=tube_color(mat-MX_CARD_TUBE);
  else {const uint8_t *rgb=mx_material_rgb(mat);col=argb(rgb[0],rgb[1],rgb[2],255);}
  quad(32+x*3.1f,100+y*3.1f,w*3.1f,h*3.1f,Z_HUD+0.1f,col);
}
static void draw_contract_card(void){
  int level=title_lv;char line[84];
  const uint32 gold=argb(255,210,100,255),mint=argb(131,227,178,255),muted=argb(167,188,208,255);
  gquad(0,0,640,480,Z_BG,argb(18,31,46,255),argb(9,14,26,255));
  snprintf(line,sizeof line,"CONTRACT DIRECTORY   /   GROUP %d OF %d",mx_contract_group(level)+1,MX_CONTRACT_GROUPS);
  text(line,28,27,15,mint,0,Z_HUD);
  dc_ui_text(mx_level_name(level),28,62,31,440,WHITE,0,Z_HUD);
  const int unlocked=mx_level_unlocked(&stats,level);
  text(unlocked?"OPEN":"LOCKED",610,56,19,unlocked?mint:argb(255,144,142,255),2,Z_HUD);
  dc_ui_panel(22,78,392,222,Z_HUD-.2f,gold);
  text("SITE BLUEPRINT",32,94,12,muted,0,Z_HUD);
  mx_contract_plan(&world,contract_rect,NULL);
  dc_ui_panel(426,78,192,222,Z_HUD-.2f,mint);
  text("CONTRACT RECORD",438,100,14,mint,0,Z_HUD);
  snprintf(line,sizeof line,"BEST %u",(unsigned)stats.best[level]);
  dc_ui_text(line,438,131,23,166,WHITE,0,Z_HUD);
  for(int k=0;k<3;k++)atl(441+k*48,140,35,35,&DCA_STARS[k<stats.stars[level]?0:4],Z_HUD+.1f,WHITE);
  int count=0,stars=0,clear=mx_contract_summary_full(&stats,level,&count,&stars);
  snprintf(line,sizeof line,"CLEARED %d / %d",clear,count);
  text(line,438,196,16,muted,0,Z_HUD);
  quad(438,205,168,7,Z_HUD,argb(48,66,83,255));
  if(count)quad(438,205,168.0f*clear/count,7,Z_HUD+.05f,mint);
  snprintf(line,sizeof line,"STARS %d / %d",stars,count*3);
  text(line,438,236,16,muted,0,Z_HUD);
  int power=mx_contract_power(level);
  text("STARTING POWER",438,261,12,muted,0,Z_HUD);
  snprintf(line,sizeof line,"%s%s",power?"2x ":"",power?mx_power_name(power):"NONE");
  dc_ui_text(line,438,283,17,168,gold,0,Z_HUD);
  dc_ui_panel(22,310,596,77,Z_HUD-.2f,gold);
  text("FIELD BRIEF",33,327,12,gold,0,Z_HUD);
  const char *brief=mx_contract_brief(level);if(!*brief)brief=mx_level_tactic(level);
  for(int y=345;*brief&&y<=377;y+=16){
    brief=mx_brief_line(brief,line,70);
    dc_ui_text(line,33,y,15,569,WHITE,0,Z_HUD);
  }
  dc_ui_key("A",unlocked?"START JOB":"LOCKED",26,409,190,gold,Z_HUD);
  dc_ui_key("LEFT/RIGHT","JOB",224,409,190,mint,Z_HUD);
  dc_ui_key("UP/DOWN","GROUP",422,409,190,mint,Z_HUD);
  dc_ui_key("B","NEXT OPEN JOB",26,435,190,gold,Z_HUD);
  dc_ui_key("B+LEFT","STAR REPLAY",224,435,190,mint,Z_HUD);
  dc_ui_key("B+RIGHT","CAMPAIGN",422,435,190,mint,Z_HUD);
  dc_ui_key("B+UP","PERFECT DISTRICT",26,461,280,mint,Z_HUD);
  dc_ui_key("B+DOWN","FINISH DISTRICT",318,461,290,mint,Z_HUD);
}
static void draw_title(void){
  if(mx_is_contract(title_lv)){draw_contract_card();return;}
  int pan=title_pan(title_t,852-640);
  const uint32 gold=argb(255,210,100,255),mint=argb(131,227,178,255),muted=argb(174,192,212,255);
  if(tx_ttl)tquad(&hdr_ttl,DCT_TTL_W,DCT_TTL_H,(float)-pan,0,852,480,0,0,852,480,Z_BG,WHITE);
  else{
    quad(0,0,640,480,Z_BG,argb(19,24,42,255));
    text("MANDEX",320,150,72,gold,1,Z_HUD);
    text("THE LANDLORD SMASHER",320,225,29,WHITE,1,Z_HUD);
  }
  /* Leave the painted title art unobstructed above the mission dock. */
  dc_ui_panel(18,318,604,147,Z_HUD-.2f,gold);
  char tb[96];
  snprintf(tb,sizeof tb,"LEVEL %d / %d",title_lv+1,MX_NUM_LEVELS);
  text(tb,30,337,14,mint,0,Z_HUD);
  const int unlocked=mx_level_unlocked(&stats,title_lv);
  text(unlocked?"READY TO PLAY":"LOCKED",610,337,14,unlocked?mint:argb(255,143,143,255),2,Z_HUD);
  dc_ui_text(mx_level_name(title_lv),30,365,29,404,WHITE,0,Z_HUD);
  snprintf(tb,sizeof tb,"OUTFIT: %s",mx_outfit(outfit_sel)->name);
  dc_ui_text(tb,610,364,14,176,muted,2,Z_HUD);
  if(title_lv==MX_CH4_GATE&&!mx_ch4_unlocked(&stats))snprintf(tb,sizeof tb,"QUALIFYING MISSION");
  else if(title_lv>=MX_TRIAL_START){
    int stars=0,count=0,clear=mx_menu_trial_summary(&stats,title_lv,&stars,&count);
    snprintf(tb,sizeof tb,"%s %d/%d   CLEARED %d/%d   STARS %d/%d",
      title_lv>=MX_CH4_FIRST&&mx_ch4_unlocked(&stats)?"CHAPTER 4":"DISTRICT",
      mx_menu_part_number(&stats,title_lv),mx_menu_part_count(&stats,title_lv),clear,count,stars,count*3);
  }else snprintf(tb,sizeof tb,"CAMPAIGN   /   FIGHT %s",nofight?"OFF":"ON");
  dc_ui_text(tb,30,386,15,580,muted,0,Z_HUD);
  dc_ui_key("START / A",unlocked?"PLAY":"LOCKED",30,412,197,gold,Z_HUD);
  dc_ui_key("LEFT/RIGHT","LEVEL",236,412,188,mint,Z_HUD);
  dc_ui_key("UP/DOWN","DISTRICT",430,412,182,mint,Z_HUD);
  dc_ui_key("X","OPTIONS",30,438,120,mint,Z_HUD);
  dc_ui_key("B","NEXT TRIAL",157,438,142,mint,Z_HUD);
  dc_ui_key("B+RIGHT","CONTRACTS",305,438,170,mint,Z_HUD);
  dc_ui_key("Y",nofight?"FIGHT OFF":"FIGHT ON",481,438,128,mint,Z_HUD);
  dc_ui_text("HOLD D-PAD TO BROWSE  /  L/R TRIGGERS CHANGE OUTFIT",320,459,12,580,muted,1,Z_HUD);
}

/* ---- the world ---- */
static int variant(int x, int y){ return (x * 5 + y * 3 + (x >> 2)) & 3; }
static uint32 cel_tile_tint(int m){
  if(!cel_active)return WHITE;
  static const uint8_t tint[MX_NMAT][3]={{255,255,255},{255,228,214},{255,220,218},{232,230,255},{223,240,255},{255,230,218},{225,235,255},{255,220,235},{255,234,206}};
  return argb(tint[m][0],tint[m][1],tint[m][2],255);
}
static void tile(float px, float py, int m, int v, int d, float z){
  int t = ((m - 1) * 4 + v) * 3 + d;
  float tx = DCA_TILE_X + (t & 15) * DCA_TILE_S + 1, ty = DCA_TILE_Y + (t >> 4) * DCA_TILE_S + 1;
  tquad(&hdr_atl, 512, 512, px, py, PXC + 0.35f, PXC + 0.35f, tx, ty, 16, 16, z, cel_tile_tint(m));
}
static void tile_rot(float cx, float cy, float ca, float sa, int m, int v, int d, float z){      /* a block of a flying chunk, turned */
  int t = ((m - 1) * 4 + v) * 3 + d;
  float tx = DCA_TILE_X + (t & 15) * DCA_TILE_S + 1, ty = DCA_TILE_Y + (t >> 4) * DCA_TILE_S + 1;
  float u0 = tx / 512, v0 = ty / 512, u1 = (tx + 16) / 512, v1 = (ty + 16) / 512, h = PXC * 0.5f + 0.2f;
  float ex[4] = { -h, h, -h, h }, ey[4] = { -h, -h, h, h }, uu[4] = { u0, u1, u0, u1 }, vv[4] = { v0, v0, v1, v1 };
  use(&hdr_atl);
  uint32 tint=cel_tile_tint(m);
  DC_QUAD_PACKET(q);
  for(int k=0;k<4;k++)q[k]=dc_make_vertex(cx+ex[k]*ca-ey[k]*sa,cy+ex[k]*sa+ey[k]*ca,z,uu[k],vv[k],tint,k==3);
  dc_submit_quad(q);
}
/* A rotated voxel has half-side (PXC/2 + .2) = 2.7 pixels.
   Even at 45 degrees its axis extent stays below 3.82 px. Reject cells
   whose entire conservative 4px envelope misses the 640x480 screen.
   Saves PVR vertices and texture state without any asset/framebuffer cost. */
#ifndef MX_DC_RUBBLE_CULL
#define MX_DC_RUBBLE_CULL 1
#endif
static void tile_rot_visible(float cx,float cy,float ca,float sa,int m,int v,int d,float z){
#if MX_DC_RUBBLE_CULL
  if(cx<=-4.0f || cx>=644.0f || cy<=-4.0f || cy>=484.0f)return;
#endif
  tile_rot(cx,cy,ca,sa,m,v,d,z);
}
/* Almost every standing wall tile is undamaged. On Dreamcast, skipping
   a float division on those tiles saves work in every PVR frame, while all
   chipped/cracked blocks still use the EXACT original classification. */
#ifndef MX_DC_FAST_PRISTINE_DAMAGE
#define MX_DC_FAST_PRISTINE_DAMAGE 1
#endif
static int dmg(float hp,int m){
#if MX_DC_FAST_PRISTINE_DAMAGE
  if(MAXHP[m]>0.0f && hp>=MAXHP[m])return 0;
#endif
  float r=hp/MAXHP[m];
  return r>0.66f?0:r>0.33f?1:2;
}

/* chapter 2 kinds: the same sprite, tinted (bat green, thrower blue), mirrored to face his way, plus the club / briefcase / papers / dazed stars */
static void draw_landlord(float x, float y, float z, const MxTarget *t){
  const short *r = DCA_LANDLORD;
  int k = t ? t->kind : LK_NONE, fc = t && t->face < 0 ? -1 : 1, stun = t && t->stun > 0, wind = t && t->wind > 0, swing = t && t->swing > 0;
  uint32 c = k == LK_BAT ? argb(200, 255, 200, 255) : k == LK_THROWER ? argb(205, 220, 255, 255) : k == LK_BOSS ? argb(120, 120, 140, 255) : k == LK_SPRINTER ? argb(255, 225, 160, 255) : k == LK_HEALER ? argb(235, 255, 235, 255) : k == LK_SHIELD ? argb(170, 190, 190, 255) : WHITE;   /* tints: bat green, thrower blue, boss dark, sprinter tan, healer white-green, shield grey */
  float w = r[2] * 0.5f, h = r[3] * 0.5f, lx = x - r[4] * 0.5f;
  /* The atlas remains one textured quad. Separate shoe layers are tied to
     real distance traveled, which avoids speed-dependent walk jitter. */
  float step=(t&&t->mv)?(((int)(t->wk*14.0f)>>2)&1?2.5f:-2.5f):0.0f;
  if(t&&t->mv){
    quad(x-10,y+12,20,2,z-.02f,argb(28,42,36,95));
    quad(x-9+step,y+8,8,4,z+.02f,argb(28,29,38,255));
    quad(x+1-step,y+8,8,4,z+.02f,argb(26,27,35,255));
    quad(x-8+step,y+8,4,1,z+.025f,argb(126,132,146,255));
    quad(x+2-step,y+8,4,1,z+.025f,argb(126,132,146,255));
  }
  if(k == LK_NONE) tquad(&hdr_atl, 512, 512, lx, y - r[5] * 0.5f, w, h, r[0], r[1], r[2], r[3], z, c);
  else if(fc > 0) tquad(&hdr_atl, 512, 512, lx, y - r[5] * 0.5f, w, h, r[0], r[1], r[2], r[3], z, c);
  else tquad(&hdr_atl, 512, 512, x + r[4] * 0.5f - w, y - r[5] * 0.5f, w, h, r[0] + r[2], r[1], -r[2], r[3], z, c);
  if(!t || k == LK_NONE) return;
  float zz = z + 0.05f, top = y - r[5] * 0.5f;
  if(stun){
    for(int i = 0; i < 3; i++){ float a = world.time * 6 + i * 2.1f; puff(x + cosf(a) * 7, top - 3 + sinf(a) * 2, 2.2f, zz, argb(255, 235, 90, 255)); }
  }
  if(k == LK_BAT){                                                      /* the club: up, or swung out flat */
    float hx = x + fc * 5, hy = y + 2, ex = x + fc * (swing ? 26 : 16), ey = swing ? y + 4 : y - 18;
    seg(hx, hy, ex, ey, 3.2f, zz, argb(90, 52, 20, 255)); seg(hx, hy, ex, ey, 1.6f, zz + 0.01f, argb(185, 122, 60, 255));
    quad(x - 4, top + 2, 8, 2.5f, zz, argb(42, 138, 42, 255));
  } else if(k == LK_THROWER || k == LK_BOSS){                           /* briefcase, raised over the head to throw */
    float bx = wind ? x + fc * 5 : swing ? x + fc * 16 : x + fc * 11, by = wind ? y - 24 : swing ? y : y + 3;
    quad(bx - 7, by - 4.5f, 14, 9, zz, argb(58, 34, 12, 255)); quad(bx - 6, by - 3.5f, 12, 7, zz + 0.01f, argb(122, 74, 34, 255)); quad(bx - 1, by - 1, 2, 2, zz + 0.02f, argb(255, 210, 63, 255));
    quad(x - 4, top + 2, 8, 2.5f, zz, k == LK_BOSS ? argb(255, 210, 63, 255) : argb(58, 106, 209, 255));
  } else if(k == LK_WALKER || k == LK_SHIELD || k == LK_SPRINTER){      /* papers in his hand */
    float bx = swing ? x + fc * 16 : x + fc * 11; quad(bx - 3, y, 6, 7, zz, WHITE); quad(bx - 3, y + 1, 6, 1.2f, zz + 0.01f, argb(42, 138, 42, 255));
    quad(x - 4, top + 2, 8, 2.5f, zz, k == LK_SPRINTER ? argb(255, 210, 63, 255) : argb(138, 143, 153, 255));
  } else if(k == LK_HEALER){                                            /* green cross and cap band */
    quad(x - 1, y - 4, 2, 9, zz, argb(47, 191, 74, 255)); quad(x - 4.5f, y - 0.5f, 9, 2, zz, argb(47, 191, 74, 255)); quad(x - 4, top + 2, 8, 2.5f, zz, argb(47, 191, 74, 255));
  }
  /* Every enemy class shares a short-lived, gameplay-accurate windup
     tell. It is only drawn while the AI really is about to attack. */
  if(wind){
    quad(x-8,top-13,16,2,zz,argb(255,210,63,255));
    text("!",x,top-15,14,argb(255,210,63,255),1,Z_HUD);
  }
  if(t->armor){ float sx = x + fc * 14; quad(sx - 3, y - 12, 6, 24, zz, argb(20, 20, 20, 255)); quad(sx - 2, y - 11, 4, 22, zz + 0.01f, argb(154, 164, 178, 255)); quad(sx - 0.8f, y - 4, 1.6f, 6, zz + 0.02f, argb(255, 210, 63, 255)); }   /* riot shield */
  if(t->hpmax > 1){ float bw = t->hpmax * 7.0f, bx0 = x - bw * 0.5f; quad(bx0 - 1, top - 9, bw + 2, 6, zz, argb(0, 0, 0, 255)); for(int i = 0; i < t->hpmax; i++) quad(bx0 + i * 7, top - 8, 6, 4, zz + 0.01f, i < t->hp ? argb(232, 64, 64, 255) : argb(85, 85, 34, 255)); }   /* health bar */
}

static void draw_rooms(int reference){
  static const unsigned char PAP[4][3] = { { 238, 214, 170 }, { 200, 225, 205 }, { 225, 190, 205 }, { 190, 205, 235 } };
  for(int y=0;y<MX_ROWS;++y){
    const int row=y*MX_COLS;
    const uint8_t *paper=world.paper+row,*grid=world.grid+row;
    int x=0;
    while(x<MX_COLS){
      const int i=row+x,n=paper[x];
      if(!n||grid[x]){
        if(!reference&&!(x&3)&&x+3<MX_COLS){
          /* Neither an empty wallpaper word nor a fully occupied
             masonry word can expose a room. Keep the exact old run
             origin so architectural seams and torn edges never shift. */
          if(mx_room_hidden4(paper+x,grid+x)){x+=4;continue;}
        }
        ++x;continue;
      }
      int x2=x;while(x2<MX_COLS&&paper[x2]==n&&!grid[x2])++x2;
      float qx = X(x), qy = Y(y), w = (x2 - x) * PXC, h = PXC;
      const unsigned char *p = PAP[(n - 1) & 3];
      gquad(qx, qy, w, h, Z_ROOM, argb(p[0], p[1], p[2], 255), argb(p[0] * 9 / 10, p[1] * 9 / 10, p[2] * 9 / 10, 255));
      /* Fine pinstripes made the rooms look like placeholder graph paper.
         One narrow architectural panel seam per 20px reduces fill/draws
         versus the original 10px stripes and reads as actual wall cladding. */
      for(float k = 0; k < w; k += 20) quad(qx + k, qy, 2, h, Z_ROOM + 0.01f, argb(36, 29, 26, 24));
      if(y + 1 >= MX_ROWS || !world.paper[(y + 1) * MX_COLS + x]) quad(qx, qy + h - 3, w, 3, Z_ROOM + 0.02f, argb(0, 0, 0, 46));
      if(world.paper_torn){
        /* One narrow exposed plaster lip per edge, not per pixel. */
        if(x>0&&!world.paper[i-1])quad(qx,qy,1.5f,h,Z_ROOM+0.025f,argb(72,45,40,175));
        if(x2<MX_COLS&&!world.paper[y*MX_COLS+x2])quad(qx+w-1.5f,qy,1.5f,h,Z_ROOM+0.025f,argb(72,45,40,175));
      }
      x = x2;
    }
  }
}

/* Actual room geometry, rather than a texture of generic windows: glass and
   furniture share the room's surviving wallpaper cell. Frustum culling and
   at most three windows per room bound the translucent polygon budget. */
static void draw_facades(void){
  for(int r=0;r<world.nrooms;r++){
    const MxRoom *rm=&world.rooms[r];
    if(rm->w<6||rm->h<5)continue;
    float roomx=X(rm->x),roomy=Y(rm->y);
    if(roomx>644||roomx+rm->w*PXC<-4||roomy>484||roomy+rm->h*PXC<-4)continue;
    int n=rm->w>=18?3:rm->w>=11?2:1;
    for(int k=0;k<n;k++){
      int wx=rm->x+rm->w*(2*k+1)/(2*n),wy=rm->y+rm->h/2;
      int i=wy*MX_COLS+wx;
      if(world.grid[i]||!world.paper[i])continue;
      float ww=(rm->w>=10?4:3)*PXC,hh=(rm->h>=7?4:3)*PXC;
      float sx=X(wx)-ww*.5f,sy=Y(wy)-hh*.5f;
      if(sx>643||sx+ww<0||sy>483||sy+hh<0)continue;
      int lit=(r+k+world.level)%5==0;
      uint32 glass=lit?argb(247,200,123,255):(r&1)?argb(114,165,188,255):argb(102,139,178,255);
      quad(sx-2,sy-2,ww+4,hh+4,Z_ROOM+.04f,argb(29,30,45,255));
      quad(sx-1,sy-1,ww+2,hh+2,Z_ROOM+.05f,argb(223,216,198,255));
      gquad(sx,sy,ww,hh,Z_ROOM+.06f,lit?argb(255,224,163,255):argb(174,203,226,255),glass);
      quad(sx+2,sy+2,ww*.3f,hh*.24f,Z_ROOM+.07f,argb(229,240,251,100));
      quad(sx+ww*.5f-1,sy,2,hh,Z_ROOM+.08f,argb(234,225,205,255));
      quad(sx,sy+hh*.5f-1,ww,2,Z_ROOM+.08f,argb(234,225,205,255));
      quad(sx-PXC*.5f,sy+hh+1,ww+PXC,2,Z_ROOM+.09f,argb(101,78,71,255));
    }
    if(rm->w>=9&&rm->h>=6){
      int cx=rm->x+2,cy=rm->y+rm->h-2,i=cy*MX_COLS+cx;
      if(cy>=MX_ROWS||world.grid[i]||!world.paper[i])continue;
      float sx=X(cx),sy=Y(cy);
      quad(sx,sy,3*PXC,PXC,Z_ROOM+.04f,argb(102,53,81,255));
      quad(sx,sy,3*PXC,1,Z_ROOM+.05f,argb(231,151,132,255));
      quad(sx,PXC+sy,2,PXC,Z_ROOM+.05f,argb(57,42,51,255));
      quad(sx+3*PXC-2,PXC+sy,2,PXC,Z_ROOM+.05f,argb(57,42,51,255));
      quad(sx+PXC,sy-2*PXC,PXC,PXC,Z_ROOM+.06f,argb(255,225,138,255));
    }
  }
}
static float cam_pan;                        /* camera drift (px): follows the man in flight; only the clouds and the near grass react */
typedef struct { float x, y, s, v; } Cloud;
static void draw_clouds(void){
  static const Cloud C[4] = { { 100, 90, 1.0f, 6 }, { 430, 60, 0.8f, 4 }, { 660, 130, 1.1f, 8 }, { -120, 170, 0.9f, 5 } };
  const short *r = DCA_CLOUD;
  for(int i = 0; i < 4; i++){
    float x = fmodf(C[i].x + world.time * C[i].v + 400.0f - cam_pan * 0.25f * C[i].s + 1000.0f, 1000.0f) - 250.0f;     /* clouds also slide against the camera drift */
    atl(x, C[i].y, r[2] * C[i].s, r[3] * C[i].s, r, Z_CLOUD + i * 0.001f, argb(255, 255, 255, 235));
  }
}

/* A rigid chunk may carry hundreds of tiles entirely beyond the display.
   Conservative radial culling happens before sin/cos and the PVR submits.
   Partially visible bodies still draw every original visible fragment. */
#ifndef MX_DC_CHUNK_VIS_CULL
#define MX_DC_CHUNK_VIS_CULL 1
#endif
static void draw_rubble_chunks(void){
  for(int c=0;c<MX_MAX_CHUNKS;c++){
    const MxChunk *ch=&world.chunks[c];
    if(!ch->active)continue;
#if MX_DC_CHUNK_VIS_CULL
    const float cx=X(ch->x),cy=Y(ch->y),reach=ch->rad*PXC+10.0f;
    if(cx+reach<0 || cx-reach>640 || cy+reach<0 || cy-reach>480)
      continue;
#endif
    /* Physics already resolved this rotation for every contact point. */
    float ca=ch->cs,sa=ch->sn;
    if(!ca&&!sa){ca=cosf(ch->ang);sa=sinf(ch->ang);}
    MxSwing streaks[2];
    const int count=mx_swing_trails(ch,streaks);
    for(int i=0;i<count;i+=mx_opt_fx_stride(&console_opt)){
      const MxSwing *t=&streaks[i];
      const float x=X(t->x),y=Y(t->y);
      if(x<0||x>=640||y<0||y>=480)continue;
      seg(X(t->tx),Y(t->ty),x,y,1.25f,Z_CHUNK-.02f,argb(255,239,200,186));
    }
    for(int k=0;k<ch->count;k++){
      const MxCell *a=&ch->cells[k];
      if(a->dead)continue;
      const float x=X(a->wx),y=Y(a->wy);
#if MX_DC_RUBBLE_CULL
      /* An armed voxel's spark extends above the rotated tile. */
      if(x<=-4.0f||x>=644.0f||y<=-4.0f||y>=487.0f)continue;
#endif
      const int fuse=mx_fuse_visual(a);
#if MX_DC_RUBBLE_CULL
      if(y>=484.0f&&!fuse)continue;
#endif
      tile_rot_visible(x,y,ca,sa,a->m,
                       variant((int)(a->lx*7),(int)(a->ly*3)),dmg(a->h,a->m),Z_CHUNK);
      if(fuse){
        quad(x-2.0f,y-5.0f,4.0f,1.0f,Z_CHUNK+.01f,fuse==2?argb(255,72,42,255):argb(255,190,52,255));
        quad(x-.5f,y-6.0f,1.0f,1.0f,Z_CHUNK+.02f,WHITE);
      }
    }
  }
}
#ifndef MX_DC_PARTICLE_VIEW_CULL
#define MX_DC_PARTICLE_VIEW_CULL 1
#endif
#ifdef MX_DC_PARTICLE_BENCH
static unsigned dc_particles_rasterized; /* host-only work counter */
#endif
static void draw_particles(void){
  const int stride=mx_opt_fx_stride(&console_opt);
  const int limit=MX_DC_PARTICLE_BOUNDS?part_high_water:256;
  /* Do not even visit slots that the selected FX profile suppresses. */
  for(int i=0;i<limit;i+=stride)if(parts[i].life>0){
    const Part *p = &parts[i];
#if MX_DC_PARTICLE_VIEW_CULL
    /* Each effect is contained within 32px of its anchor. The 64px pad
       safely covers text, heart arcs and oscillating sprite trails. */
    if(p->x < -64.0f || p->x >= 704.0f ||
       p->y < -64.0f || p->y >= 544.0f)continue;
#endif
#ifdef MX_DC_PARTICLE_BENCH
    dc_particles_rasterized++;
#endif
    float age = 1.0f - p->life / p->max;
    uint32 c = p->c & 0x00ffffff;
    switch(p->kind){
    case PK_STINK: { float r = 7 + age * 20; int a = (int)(150 * (1.0f - age * age)); puff(p->x, p->y, r, Z_FX, c | ((uint32)(a > 20 ? a : 20) << 24)); break; }   /* green cloud: swells, then thins out */
    case PK_FLY: { float t = world.time * 18.0f + i; quad(p->x + sinf(t * 1.3f) * 9, p->y + cosf(t) * 7, 3, 3, Z_FX, p->c); break; }
    case PK_ZZZ: { text("Z", p->x, p->y, 16 + age * 8, argb(255, 255, 255, (int)(255 * (1.0f - age))), 1, Z_FX); break; }
    case PK_SWEAT: puff(p->x, p->y, 3.0f, Z_FX, p->c); break;
    case PK_HEART: { float r = 7 + 2 * sinf(world.time * 9 + i), hx = p->x + sinf(world.time * 4 + i) * 5;      /* two blobs and a point: a heart */
      puff(hx - r * 0.55f, p->y - r * 0.3f, r * 0.7f, Z_FX, p->c); puff(hx + r * 0.55f, p->y - r * 0.3f, r * 0.7f, Z_FX, p->c);
      { float xs[4] = { hx - r * 1.1f, hx, hx, hx + r * 1.1f }, ys[4] = { p->y, p->y - 0.1f, p->y + r * 1.3f, p->y }; quad4(xs, ys, Z_FX, p->c); } break; }
    case PK_GLINT: { float r = 10 * sinf(age * 3.14159f); if(r > 0){ quad(p->x - r, p->y - 1, r * 2, 2, Z_FX, p->c); quad(p->x - 1, p->y - r, 2, r * 2, Z_FX, p->c); } break; }
    default: { float a = 1.0f - age; puff(p->x, p->y, 3.4f + a * 1.6f, Z_FX, c | ((uint32)((int)(255 * (a > 0.3f ? 1.0f : a / 0.3f))) << 24)); }
    }
  }
}
static void dc_draw_voxels(int reference){
  static MxTileRows rows;
  if(!reference)mx_tile_rows_sync(&rows,world.grid);
  const int wob=world.wob_on;
  for(int y=0;y<MX_ROWS;++y)for(int k=0;k<(reference?MX_COLS:rows.count[y]);++k){
    const int x=reference?k:rows.columns[y][k];
    const int i=y*MX_COLS+x,mt=world.grid[i];
    if(!mt)continue;
    float px=X(x),py=Y(y);
    if(wob){px+=world.ox[i]*PXC;py+=world.oy[i]*PXC;}
    int d=dmg(world.hp[i],mt);
    if(!d&&world.brk[i])d=1;
    tile(px,py,mt,variant(x,y),d,Z_VOX);
  }
}
static void draw_all(void){
  shx = shy = 0;
  if(world.shake > 0.05f){float scale=console_opt.shake==2?0:console_opt.shake==1?.3f:.6f;shx=(frand()-.5f)*world.shake*scale;shy=(frand()-.5f)*world.shake*scale;}
  /* backdrop: sky, drifting clouds, hills / city / ground + the sling post */
  tquad(&hdr_bga, DCT_BGA_W, DCT_BGA_H, 0, 0, 640, 480, 0, 0, 512, 256, Z_BG, world.level>=MX_MOUNTAIN_START&&world.level<MX_NUM_LEVELS?argb(160,200,255,255):cel_active?argb(255,200,188,255):WHITE);
  draw_clouds();
  tquad(&hdr_bgb, DCT_BGB_W, DCT_BGB_H, 0, 0, 1024, 512, 0, 0, 1024, 512, Z_BGB, world.level>=MX_MOUNTAIN_START&&world.level<MX_NUM_LEVELS?argb(180,210,245,255):cel_active?argb(255,224,206,255):WHITE);
  draw_rooms(0);
  draw_facades();
  const MxMan *m = &world.man;
  /* sling band behind the man */
  if(m->mode == MAN_AIM){
    seg(XB(MX_ANCHOR_X) + 8.0f, YB(MX_ANCHOR_Y) + 15.0f, X(m->x) + 2.5f, Y(m->y) + 3.8f, 2.8f, Z_SLING, argb(42, 22, 10, 255));
  }
  /* Keep exact visible masonry and crack order while skipping empty spans. */
  dc_draw_voxels(0);
  /* Cull whole offscreen rubble chunks before their per-cell draw. */
  draw_rubble_chunks();
  if(world.level==MX_MOUNTAIN_LEVEL&&world.district==MX_MOUNTAIN_STAGES-1){float x=X(105),y=Y(9);quad(x,y-23,2,23,Z_TARGET,WHITE);quad(x+2,y-23,22,10,Z_TARGET,world.summit_reached?argb(125,255,90,255):argb(255,210,63,255));}
  /* landlords */
  const int last_target=world.state==MX_PLAY && mx_targets_alive(&world)==1;
  for(int i = 0; i < world.ntargets; i++){
    const MxTarget *t = &world.targets[i];
    if(!t->alive) continue;
    float wx, wy; mx_target_offset(&world, t, &wx, &wy);
    float tx=X(t->x+wx),ty=Y(t->y+wy)+(t->mv?0.0f:sinf(world.time*5+t->t)*0.5f);
    draw_landlord(tx,ty,Z_TARGET,t);
    if(t->collapse_rolled==2) /* survivor remains an objective after smoke fades */
      text("!",tx,ty-44,18,argb(255,210,63,255),1,Z_TARGET+0.75f);
    if(last_target && t->collapse_rolled!=2)
      text("LAST",tx,ty-54,14,argb(255,126,176,255),1,Z_TARGET+0.8f);
  }
  /* briefcases in the air (Batter Up) and the pink bounce pads of the walk levels */
  for(int i = 0; i < MX_MAX_CASES; i++){
    const MxCase *c = &world.cases[i]; if(!c->active) continue;
    float cx = X(c->x), cy = Y(c->y), a = c->rot * 2, ca = cosf(a), sa = sinf(a), hw = 8, hh = 6;
    float ex[4] = { -hw, hw, -hw, hw }, ey[4] = { -hh, -hh, hh, hh }, qx[4], qy[4], ix[4], iy[4];
    for(int k = 0; k < 4; k++){ qx[k] = cx + ex[k] * ca - ey[k] * sa; qy[k] = cy + ex[k] * sa + ey[k] * ca; float fx = ex[k] * 0.8f, fy = ey[k] * 0.75f; ix[k] = cx + fx * ca - fy * sa; iy[k] = cy + fx * sa + fy * ca; }
    quad4(qx, qy, Z_TARGET + 0.2f, argb(30, 18, 6, 255)); quad4(ix, iy, Z_TARGET + 0.25f, argb(122, 74, 34, 255)); puff(cx, cy, 1.8f, Z_TARGET + 0.3f, argb(255, 210, 63, 255));
  }
  for(int i = 0; i < world.npads; i++){
    const MxPad *pd=&world.pads[i];int first,span=mx_pad_live_run(&world,pd,&first);
    if(!span)continue;
    float cx=X(first+span*.5f),cy=Y((float)pd->y),half=span*PXC*.5f;
    if(half>10)half=10;
    for(int k=0;k<3;k++){
      int q=mx_pad_phase(world.time,k);float yy=cy-PXC*(2+q*.1f);
      uint32 col=q<10||q>=50?argb(220,100,145,255):q<20||q>=40?argb(255,158,200,255):WHITE;
      seg(cx-half,yy+4,cx,yy-4,2.4f,Z_FX-.2f,col);
      seg(cx,yy-4,cx+half,yy+4,2.4f,Z_FX-.2f,col);
    }
  }
  /* chapter 2 pneumatic tubes: balloon, brass mouth, nozzle stub */
  for(int i = 0; i < world.ntubes; i++){
    const MxTube *t = &world.tubes[i]; uint32 c = tube_color(i);
    float ax = X(t->ax), ay = Y(t->ay), bx = X(t->bx), by = Y(t->by);
    float sw = sinf(world.time * 1.3f + i * 2) * 2, balx = ax + sw, baly = ay - 39 + sinf(world.time * 1.9f + i) * 2;
    seg(balx - 6, baly + 16, ax - 8, ay - 15, 1.4f, Z_TARGET + 0.1f, argb(58, 42, 26, 255)); seg(balx + 6, baly + 16, ax + 8, ay - 15, 1.4f, Z_TARGET + 0.1f, argb(58, 42, 26, 255));
    puff(balx, baly, 19.5f, Z_TARGET + 0.2f, argb(0, 0, 0, 255)); puff(balx, baly, 17.5f, Z_TARGET + 0.25f, c);
    puff(balx - 6, baly - 7, 5.5f, Z_TARGET + 0.3f, argb(255, 255, 255, 110));
    text("IN", balx, baly + 3, 10, WHITE, 1, Z_TARGET + 0.4f);
    puff(ax, ay, 19, Z_TARGET + 0.2f, argb(200, 154, 58, 255)); puff(ax, ay, 16.5f, Z_TARGET + 0.25f, c); puff(ax, ay, 14.5f, Z_TARGET + 0.3f, argb(42, 33, 24, 255));
    { float a = world.time * 5; for(int k = 0; k < 24; k++){ float aa = k * 0.3f + a, r = k * 0.5f; puff(ax + cosf(aa) * r, ay + sinf(aa) * r, 1.4f, Z_TARGET + 0.35f, c); } }
    quad(bx - 24, by - 8, 20, 16, Z_TARGET + 0.2f, argb(200, 150, 58, 255)); quad(bx - 22, by - 6, 17, 3, Z_TARGET + 0.25f, argb(255, 224, 138, 255)); quad(bx - 4, by - 9, 7, 18, Z_TARGET + 0.3f, c);
    int stage=mx_tube_pulse_stage(t);
    if(stage){
      float r=20+(12-stage)*.8f,dist=5+(12-stage)*2.5f;
      uint32 glow=argb(255,240,175,65+stage*15);
      quad(ax-r,ay-1,3,3,Z_TARGET+.4f,glow);quad(ax+r-1,ay-1,3,3,Z_TARGET+.4f,glow);
      quad(ax-1,ay-r,3,3,Z_TARGET+.4f,glow);quad(ax-1,ay+r-1,3,3,Z_TARGET+.4f,glow);
      seg(bx+dist,by-7,bx+dist,by+7,2,Z_TARGET+.4f,glow);
    }
  }
  /* the air valve has no presence until selected with DOWN. */
  if(world.valve_ok){ float vx = X(MX_VALVE_X), vy = Y(MX_VALVE_Y), gy = Y((float)MX_ROWS); int f = m->mode == MAN_AIM ? (int)(m->inf * 100) : 0;
    quad(vx - 14, gy - 4, 28, 5, Z_MAN - 0.6f, argb(110, 115, 130, 255));
    quad(vx - 4, vy + 6, 8, gy - vy - 6, Z_MAN - 0.5f, argb(74, 85, 104, 255));
    quad(vx - 4, vy + 6, 3, gy - vy - 6, Z_MAN - 0.45f, argb(150, 160, 175, 255));
    quad(vx - 7, vy + 2, 14, 8, Z_MAN - 0.4f, world.valve_ok ? argb(255, 160, 40, 255) : argb(130, 130, 140, 255));                                            /* nozzle */
    puff(vx + 20, vy + 40, 10, Z_MAN - 0.4f, argb(20, 20, 20, 255)); puff(vx + 20, vy + 40, 8.5f, Z_MAN - 0.38f, WHITE);
    { float a = 3.14159f * (0.85f + 1.3f * f / 100.0f); seg(vx + 20, vy + 40, vx + 20 + cosf(a) * 7, vy + 40 + sinf(a) * 7, 1.6f, Z_MAN - 0.3f, f > 75 ? argb(220, 30, 30, 255) : argb(20, 20, 20, 255)); }
    if(m->mode == MAN_AIM && f > 0){ quad(vx - 12, vy - 52, 50, 8, Z_HUD, argb(20, 24, 40, 255)); quad(vx - 11, vy - 51, 48.0f * f / 100.0f, 6, Z_HUD + 0.1f, f < 50 ? argb(125, 255, 90, 255) : f < 80 ? argb(255, 210, 63, 255) : argb(255, 70, 70, 255));
      if(f > 70 && ((int)(world.time * 8) & 1)) text("DANGER", vx, vy - 58, 12, argb(255, 70, 70, 255), 1, Z_HUD); }
    else if(m->mode == MAN_AIM && ((int)(world.time * 2) & 1)) text(world.valve_ok ? "D-PAD DOWN: AIR" : "AIR: LOCKED", vx + 30, vy - 20, 10, WHITE, 1, Z_HUD); }
  /* the aiming dots */
  if(!console_opt.no_guide && mx_tool_feedback(&world).phase == MX_SHOT_PULL){
    MxSlingShot shot = mx_sling_shot(&world);
    for(int k = 1; k <= 16; k++){
      float ox, oy; mx_shot_point(&shot, (float)k / 9.0f, &ox, &oy);
      int gx = (int)ox, gy = (int)oy;
      if(gx < 0 || gx >= MX_COLS || gy >= MX_ROWS) break;
      if(gy >= 0 && world.grid[gy * MX_COLS + gx]) break;
      puff(X(ox), Y(oy), 4.2f - k * 0.12f, Z_FX, argb(255, 255, 255, 235 - k * 11));
    }
  }
  /* the man: smooth sprites from art/dcart.h */
  if(m->mode != MAN_NONE && m->mode != MAN_WAIT){
    float x = X(m->x), y = Y(m->y);
    int ph = (int)(world.time * 60.0f), face = 1, fr = (ph >> 4) & 1 ? MSF_IDLE_A : MSF_IDLE_B;
    Jig jg = man_jig();
    if(m->mode == MAN_AIM){
      float dx = m->x - MX_ANCHOR_X, dy = m->y - MX_ANCHOR_Y;
      if(dx * dx + dy * dy > 4.0f) fr = MSF_DRAG;                         /* pulled back: yelling */
      else fr = mi_frame(&mi, ph);                                        /* waiting: idle gags */
    }
    else if(m->mode == MAN_WALK){ fr = -1; }
    else if(m->mode == MAN_STUCK){ puff(x, y + 6, 30, Z_MAN - 0.2f, argb(111, 227, 74, 200)); fr = ((ph >> 3) & 1) ? MSF_STUCK_A : MSF_STUCK_B; }
    else if(m->mode == MAN_FLY){ face = m->face < 0 ? -1 : 1; fr = m->dive ? MSF_DIVE : ((ph >> 2) & 1 ? MSF_FLY_A : MSF_FLY_B); }
    if(m->mode == MAN_AIM || m->mode == MAN_FLY){                         /* his shadow on the ground: smaller and fainter the higher he is */
      float hgt = (MX_ROWS - m->y) / 40.0f; if(hgt < 0) hgt = 0; if(hgt > 1) hgt = 1;
      float rw = 30.0f * (1.0f - 0.55f * hgt); quad(XB(m->x) - rw, YB(MX_ROWS) + 1, rw * 2, 4, Z_SLING + 0.05f, argb(0, 0, 0, (int)(90 - 60 * hgt)));
    }
    if(m->mode == MAN_WALK){                                              /* on his own feet: the turning frame steps him along, three quarters of the sling size */
      if(!(m->hurtCd > 0 && (fcount & 2))){
        int phase = mx_walk_anim_phase(m);
        int wf = MSF_SPIN_6 + (m->turn_ticks ? mx_walk_turn_offset(m) :
                                   phase == 0 ? -1 : phase == 2 ? 1 : 0);
        int fc = mx_walk_render_face(m) < 0 ? -1 : 1;
        const short *f = mx_dc_frame(wf + (man_fur && tx_wman ? MSF_NBASE : 0),dc_atlas_cel); float zm = man_zoom; man_zoom = zm * 0.75f;
        float ground_y = Y(m->y + 2.375f);
        float foot = ground_y - RTOF(mx_walk_foot_lift(m))*PXC;
        /* Keep the translucent floor contact beneath the character while
           its animated sprite lifts or lunges; no added texture storage. */
        if(m->gr) quad(x - 13.0f, ground_y + 1.0f, 26.0f, 3.0f,
                       Z_MAN - 0.15f, argb(0, 0, 0, 85));
        float lunge = RTOF(mx_walk_punch_lunge(m)) * PXC;
        draw_frame(wf, x + fc*lunge, foot - (f[3] - f[5]) * DCM_SCALE * man_zoom, fc, Z_MAN, NULL);
        man_zoom = zm;
        int punch_stage=mx_walk_punch_fx_stage(m);
        if(punch_stage)for(int k=-punch_stage;k<=punch_stage;k++){
          real dx,dy;mx_walk_punch_fx_point(m,k,&dx,&dy);
          puff(X(m->x+dx),Y(m->y+dy),punch_stage==3?1.8f:1.3f,
               Z_MAN+0.3f,argb(255,255,255,punch_stage==3?255:punch_stage==2?185:112));
        }
      }
    } else {
      /* The walking figure was already painted above. Previously this
         unconditionally fell through with fr=-1, accessing MS_HAND[-1]
         and DCM_FR[-1], drawing stray art or crashing on Dreamcast. */
      if(m->mode == MAN_FLY) man_rot = (m->dive ? m->spin : m->ang) * face;
      else if(m->mode == MAN_STUCK) man_rot = mx_man_wobble(m) * 0.17f;
      int roll=mx_rear_roll_offset(m);
      if(roll){man_rot+=1.57079632679f*face;draw_frame(MSF_SPIN_6+roll,x,y,face,Z_MAN,&jg);}
      else man_with_towel(&tow_play, fr, x, y, face, Z_MAN, &jg);
      man_rot = 0;
    }
    if(m->inf > 0 && (m->mode == MAN_AIM || m->mode == MAN_FLY)){
      /* Body-local oval with a much tighter max diameter than the old
         78px circular overpaint. Keep the pose's limbs/face in view and
         follow its real skin tone, including Wolfman grey fur. */
      const float f=m->inf;
      const float rx=14+f*13,ry=11+f*12;
      const float bx=x+face*f*(7+f)+m->bx*1.3f,by=y+10+f*3+m->by*2;
      soft_oval(bx,by,rx+2,ry+2,Z_MAN+.30f,belly_tone[1]);
      soft_oval(bx,by,rx,ry,Z_MAN+.40f,belly_tone[0]);
      soft_oval(bx-rx*.34f,by-ry*.43f,rx*.24f,ry*.22f,
                Z_MAN+.50f,argb(255,235,215,man_fur?100:165));
      /* Waistline hugs the base of the oval; compact navel and high-
         pressure creases provide depth without another huge sprite. */
      seg(bx-rx*.50f,by+ry*.66f,bx,by+ry*.76f,1.7f,
          Z_MAN+.53f,argb(150,38,51,205));
      seg(bx,by+ry*.76f,bx+rx*.50f,by+ry*.66f,1.7f,
          Z_MAN+.53f,argb(150,38,51,205));
      puff(bx+face*rx*.34f,by+ry*.12f,2.2f,Z_MAN+.55f,belly_tone[1]);
      if(f>.4f){
        seg(bx+face*rx*.73f,by-ry*.3f,
            bx+face*rx*.77f,by-ry*.07f,1.2f,Z_MAN+.57f,belly_tone[1]);
      }
      if(f>.75f)
        puff(bx-rx*.40f,by-ry*.48f,1.8f,Z_MAN+.6f,belly_tone[2]);
    }
  }
  if(m->mode == MAN_AIM)
    seg(XB(MX_ANCHOR_X) - 6.0f, YB(MX_ANCHOR_Y) + 13.8f, X(m->x) - 1.0f, Y(m->y) + 3.8f, 2.8f, Z_MAN + 1.0f, argb(42, 22, 10, 255));
  draw_particles();
  if(world.flash > 0){ int a = (int)(world.flash * 400); if(a > 255) a = 255; quad(0, 0, 640, 480, Z_HUD - 0.5f, argb(255, 240, 200, a)); }

  /* HUD */
  gquad(0, 0, 640, 40, Z_HUD, argb(15, 18, 30, 200), argb(15, 18, 30, 150));
  char buf[64], nm[40]; int n = 0;
  for(const char *q = mx_stage_name(&world); *q && n < 38; q++) nm[n++] = (*q >= 'a' && *q <= 'z') ? *q - 32 : *q;
  nm[n] = 0;
  if(world.level==MX_MOUNTAIN_LEVEL)snprintf(buf,sizeof buf,"LV 1110 %d/%d  %s %d FT",world.district+1,MX_MOUNTAIN_STAGES,mx_metro_tower_height(&world)?"ROOF":"ALT",mx_metro_tower_height(&world)?mx_metro_tower_height(&world):mx_mountain_altitude(&world));
  else if(mx_level_stage_count(world.level)>1)snprintf(buf,sizeof buf,"LV %d %s %d/%d",world.level+1,nm,world.district+1,mx_level_stage_count(world.level));
  else snprintf(buf, sizeof buf, "LV %d  %s", world.level + 1, nm);
  dc_ui_text(buf,12,26,16,274,argb(255,210,100,255),0,Z_HUD+.1f);
  MxObjective objective=mx_objective_snapshot(&world);
  int alive=objective.remaining;
  snprintf(buf, sizeof buf, "LANDLORDS %d/%d", alive, objective.total);
  dc_ui_text(buf,450,26,15,109,alive?argb(255,138,138,255):argb(125,255,90,255),0,Z_HUD+.1f);
  /* The wreck percentage affects score, but only eviction wins the level.
     One small HUD strip shows objective progress without obscuring the
     camera, allocating new textures or scanning the voxel grid again. */
  if(world.state==MX_PLAY){
    const char *name=mx_objective_label(objective.phase);
    if(objective.phase==MX_OBJ_EVICT)
      snprintf(buf,sizeof buf,"GOAL: %s %d/%d",name,alive,objective.total);
    else if(objective.phase==MX_OBJ_LAST && objective.direction)
      snprintf(buf,sizeof buf,"GOAL: %s %c",name,objective.direction<0?'<':'>');
    else snprintf(buf,sizeof buf,"GOAL: %s",name);
    quad(12,43,305,23,Z_HUD,argb(15,18,30,206));
    dc_ui_text(buf,21,60,15,286,objective.phase==MX_OBJ_LAST?argb(255,126,176,255):
      objective.phase==MX_OBJ_SECURE||objective.phase==MX_OBJ_DISTRICT?
        argb(125,255,90,255):argb(255,210,63,255),0,Z_HUD+0.1f);
  }
  { static float shown; shown += (world.score - shown) * 0.12f; if(fabsf(world.score - shown) < 0.6f) shown = (float)world.score;
    snprintf(buf, sizeof buf, "%06d", (int)(shown + 0.5f)); dc_ui_text(buf,631,27,15,59,WHITE,2,Z_HUD+.1f); }
  /* Final-target/summit edge hint: project the actual world location,
     then clip to the unobscured action view. */
  real goal_x,goal_y;
  if(mx_objective_locator(&world,&objective,&goal_x,&goal_y)){
    if(objective.phase==MX_OBJ_LAST){
      real ox,oy;mx_target_offset(&world,&world.targets[objective.target_index],&ox,&oy);goal_x+=ox;goal_y+=oy;
    }
    MxObjectiveEdge edge=mx_objective_edge_inset(
      (int)X(goal_x),(int)Y(goal_y),640,480,74,34,44,14,13);
    if(edge.dir){
      const char *hint=mx_objective_hint(objective.phase,edge.dir,0);
      const uint32_t color=objective.phase==MX_OBJ_SUMMIT?argb(255,210,63,255):argb(255,126,176,255);
      int cx=edge.x<44?44:edge.x>596?596:edge.x;
      quad((float)cx-43,(float)edge.y-13,86,25,Z_HUD+0.06f,
           argb(15,18,30,222));
      quad((float)cx-43,(float)edge.y-13,86,2,Z_HUD+0.07f,color);
      text(hint,(float)cx,(float)edge.y+5,15,color,1,Z_HUD+0.11f);
    }
  }
  quad(288,7,1,26,Z_HUD+.05f,argb(77,95,112,255));
  quad(441,7,1,26,Z_HUD+.05f,argb(77,95,112,255));
  quad(565,7,1,26,Z_HUD+.05f,argb(77,95,112,255));
  text("MEN",298,25,12,argb(174,192,212,255),0,Z_HUD+.1f);
  const int men_icons=world.men>6?1:world.men;
  for(int i=0;i<men_icons;i++)atl(332+i*16,11,15,16,DCA_ICON,Z_HUD+.1f,WHITE);
  if(world.men>men_icons){snprintf(buf,sizeof buf,"x%d",world.men);dc_ui_text(buf,352,26,15,80,argb(255,210,100,255),0,Z_HUD+.1f);}
  if(world.combo > 1 && world.combo_left > 0){
    text(mx_combo_taunt(world.combo), 18, 69, 18, argb(255, 126, 176, 255), 0, Z_HUD + 0.1f);
    quad(18, 74, 174.0f * world.combo_left / 2.5f, 3, Z_HUD + 0.1f, argb(255, 210, 63, 255)); }
  /* The short first-ignition popup is not the only warning: count any
     still-burning mobile TNT continuously, without another chunk scan. */
  if(world.state==MX_PLAY && world.tnt_live){
    int urgent=world.tnt_soonest<=8;
    quad(244,75,152,22,Z_HUD,argb(49,28,24,230));
    quad(244,75,3,22,Z_HUD+0.05f,argb(urgent?255:255,urgent?66:174,65,255));
    snprintf(buf,sizeof buf,"TNT FUSE x%d%s",world.tnt_live,urgent?" !":"");
    text(buf,252,91,15,argb(255,urgent?137:213,urgent?115:145,255),0,Z_HUD+0.1f);
  }
  if(bank_toast_t > 0 && world.state == MX_PLAY)
    text("BANK SHOT! +1500", 18, world.combo > 1 ? 99 : 69, 20, argb(255, 126, 176, 255), 0, Z_HUD + 0.1f);
  if(tnt_toast_t>0 && world.state==MX_PLAY)
    text(tnt_toast_fuse?"TNT FUSE! TAKE COVER":"TNT SURVIVED THIS FALL",
         320,134,19,argb(tnt_toast_fuse?255:145,tnt_toast_fuse?169:236,
                        tnt_toast_fuse?70:185,230),1,Z_HUD+0.2f);
  if(collapse_toast_t>0 && world.state==MX_PLAY)
    text("BUILDING DOWN!",320,104,24,argb(255,210,63,
         collapse_toast_t<24?collapse_toast_t*10:240),1,Z_HUD+0.2f);
  if(survivor_toast_t > 0 && world.state == MX_PLAY)
    text("SOMEHOW ALIVE!", 18, world.combo > 1 || bank_toast_t > 0 ? 124 : 69, 20, argb(255, 210, 63, 255), 0, Z_HUD + 0.1f);
  if(hint_t > 0 && world.state == MX_PLAY && m->mode == MAN_AIM && !m->seated && m->stun<=0)
    text(dc_aim.steady?"D-PAD TO ADJUST   A / B TO LAUNCH":"PULL WITH THE STICK   A / B TO LAUNCH",
         320,330,18,argb(255,255,255,160+(int)(95*sinf(world.time*5))),1,Z_HUD);
  if(m->mode == MAN_WALK && world.state == MX_PLAY){                       /* walk levels: the clock and the controls */
    int k = (int)(m->wt * 100.0f / MX_WALK_T); if(k < 0) k = 0; if(k > 100) k = 100;
    /* Keep the timer in a separate right column: the objective card
       occupies x=12..317 and must not be covered by its meter. */
    const uint32 time_color=k>30?argb(131,227,178,255):argb(255,100,100,255);
    quad(408,43,220,23,Z_HUD,argb(15,18,30,226));
    char clock[24];snprintf(clock,sizeof clock,"TIME %ds",mx_walk_seconds_left(m));
    dc_ui_text(clock,416,59,14,94,time_color,0,Z_HUD+.1f);
    quad(522,51,96,7,Z_HUD+.05f,argb(61,76,96,255));
    if(k>0)quad(522,51,96.0f*k/100.0f,7,Z_HUD+.1f,time_color);
    if(parry_toast_t>0)text(parry_toast_bonus?"PARRY +150 / +1S":"PARRY +150",320,438,15,argb(255,210,63,255),1,Z_HUD+.1f);
    quad(16,448,608,26,Z_HUD,argb(15,23,37,235));
    const uint32 hint=argb(131,227,178,255);
    dc_ui_key("A","JUMP",27,467,135,hint,Z_HUD+.02f);
    dc_ui_key("B","PUNCH",174,467,135,hint,Z_HUD+.02f);
    dc_ui_key("X",mx_walk_lift_ready(&world)?"LIFT":"SLAM",321,467,135,hint,Z_HUD+.02f);
    dc_ui_key("L","GIVE UP",468,467,145,hint,Z_HUD+.02f);
  }
  const char *action=mx_flight_action(&world);
  if(*action){
    quad(165,447,310,28,Z_HUD,argb(15,23,37,235));
    dc_ui_key("A",action,179,466,282,argb(255,210,100,255),Z_HUD+.02f);
  }
  if(world.state == MX_PLAY && m->mode == MAN_AIM){
    MxToolFeedback cue=mx_tool_feedback(&world);
    const uint32 gold=argb(255,210,100,255),mint=argb(131,227,178,255);
    quad(16,410,332,64,Z_HUD,argb(15,23,37,232));
    quad(360,410,264,64,Z_HUD,argb(15,23,37,232));
    if(cue.selected)snprintf(buf,sizeof buf,"%s x%d",mx_power_name(cue.selected),cue.remaining);
    else snprintf(buf,sizeof buf,"NO POWER SELECTED");
    dc_ui_key("X",buf,26,431,312,gold,Z_HUD+.02f);
    const char *status=cue.phase==MX_SHOT_PULL?"PRESS A OR B TO LAUNCH":
                       cue.phase==MX_SHOT_IDLE?(dc_aim.steady?"PULL FARTHER WITH THE PAD":"PULL BACK WITH THE STICK"):
                       cue.phase==MX_SHOT_VALVE?"FILLING   MOVE STICK TO LEAVE":mx_tool_status_label(cue.phase);
    dc_ui_text(status,27,449,14,308,
         cue.phase==MX_SHOT_DAZED?argb(255,92,92,255):mint,0,Z_HUD+.1f);
    if(cue.selected&&cue.remaining>0)
      dc_ui_text(mx_tool_effect(cue.selected),27,466,13,308,gold,0,Z_HUD+.1f);
    else dc_ui_text("X CYCLES AVAILABLE POWERS",27,466,13,308,WHITE,0,Z_HUD+.1f);
    int power=mx_sling_power_pct(&world);
    snprintf(buf,sizeof buf,"SLING POWER %d%%",power);
    dc_ui_text(buf,372,429,14,132,WHITE,0,Z_HUD+.1f);
    if(cue.phase==MX_SHOT_IDLE || cue.phase==MX_SHOT_PULL)
      dc_ui_text(dc_aim.steady?"AIM LOCKED":"HOLD R TO LOCK",612,429,13,103,
                 dc_aim.steady?mint:gold,2,Z_HUD+.1f);
    quad(372,435,240,9,Z_HUD+.05f,argb(48,66,83,255));
    if(power>0)
      quad(372,435,240.0f*power/100.0f,9,Z_HUD+.1f,
           power>84?argb(255,92,92,255):power>49?gold:mint);
    snprintf(buf,sizeof buf,"DOWN: AIR %s   UP: SEAT",world.valve_ok?"ON":"OFF");
    if(dc_aim.steady)dc_ui_text("PAD ADJUST   RELEASE R TO UNLOCK",372,465,13,239,mint,0,Z_HUD+.1f);
    else if(m->inf<=0)dc_ui_text(buf,372,465,13,239,world.valve_ok?gold:WHITE,0,Z_HUD+.1f);
  }
  toast_tick();
  if(toast_id >= 0){                                                          /* achievement popup: drops in, gold frame, star badge, time bar */
    float y = toast_t < 0.25f ? -70 + toast_t * 4 * 110 : toast_t > 2.55f ? (2.8f - toast_t) * 4 * 110 - 70 : 40, x = 170, w = 300, h = 56, k = 1.0f - toast_t / 2.8f;
    int oc = toast_id >= 100; uint32 fc = oc ? argb(125, 255, 90, 255) : argb(255, 210, 63, 255);
    quad(x - 3, y - 3, w + 6, h + 6, Z_HUD + 1, fc); quad(x, y, w, h, Z_HUD + 1.02f, argb(22, 26, 48, 245)); quad(x, y, w, h / 2, Z_HUD + 1.03f, argb(40, 46, 80, 120));
    puff(x + 30, y + 28, 19, Z_HUD + 1.05f, argb(255, 236, 140, 255)); puff(x + 30, y + 28, 15, Z_HUD + 1.06f, fc);
    text(oc ? "+" : "*", x + 30, y + 38, 26, argb(60, 40, 10, 255), 1, Z_HUD + 1.1f);
    text(oc ? "NEW OUTFIT" : "ACHIEVEMENT", x + 62, y + 20, 12, fc, 0, Z_HUD + 1.1f); text(oc ? mx_outfit(toast_id - 100)->name : mx_ach_name(toast_id), x + 62, y + 43, 18, WHITE, 0, Z_HUD + 1.1f);
    quad(x, y + h - 4, w * k, 4, Z_HUD + 1.05f, fc); }
  if(world.banner > 0 && world.state == MX_PLAY){
    int a = (int)(255 * (world.banner > 1 ? 1.0f : world.banner));
    if(mx_level_stage_count(world.level)>1){ char dn[32]; snprintf(dn, sizeof dn, "DISTRICT %d OF %d", world.district + 1, mx_level_stage_count(world.level)); text(dn, 320, 150, 22, argb(255, 126, 176, a), 1, Z_HUD); }
    text(nm, 320, 180, 40, argb(255, 255, 255, a), 1, Z_HUD);
    text(mx_stage_tactic(&world), 320, 214, 20, argb(255, 210, 63, a), 1, Z_HUD);
  }

  { float tp = (m->mode == MAN_FLY || m->mode == MAN_STUCK) ? (m->x - MX_ANCHOR_X) * 3.0f : 0; cam_pan += (tp - cam_pan) * 0.06f;
    for(int i = -1; i < 46; i++){                                            /* near grass in front of everything, sliding the most */
      float gx = i * 15.0f - fmodf(cam_pan * 0.5f, 15.0f), h = 10 + ((i * 7 + 3) & 7) * 2, sw = sinf(world.time * 3.0f + i) * 2.0f;
      float xs[4] = { gx, gx + sw + 2, gx + sw + 4, gx + 6 }, ys[4] = { 480, 480 - h, 480 - h, 480 };
      quad4(xs, ys, Z_FX + 0.5f, (i & 1) ? argb(47, 122, 42, 255) : argb(68, 152, 58, 255));
    } }
  if(world.state != MX_PLAY){
    quad(0, 0, 640, 480, Z_END, argb(8, 10, 20, 184));
    int win=world.state==MX_WIN,missed_peak=mx_objective_missed_summit(&world);
    dc_ui_panel(14,94,225,353,Z_END+.1f,argb(131,227,178,255));
    dc_ui_panel(251,58,375,389,Z_END+.1f,win?argb(131,227,178,255):argb(255,144,142,255));
    draw_result_actor();
    if(results.pose.contacts){
      text(results.body.rear?"BACK":"FRONT",126,116,18,argb(255,210,63,255),1,Z_END+2);
      text("TRIGGERS: HOLD SIDES",126,389,16,WHITE,1,Z_END+2);
      text("STICK / PAD: PULL",126,412,16,WHITE,1,Z_END+2);
      if(results.pose.contacts==MX_RC_FRONT)text("HOLD A: BELLY",126,435,16,WHITE,1,Z_END+2);
    }
    /* Keep the end dance and loss reaction separate from the contact pose. */
    man_zoom=1.25f;
    if(win){
      man_with_towel(&tow_win[0],mi_dance_frame(fcount),320,122-fabsf(sinf(fcount*.116f))*8,1,Z_END+1,0);
      man_with_towel(&tow_win[1],mi_dance_frame(fcount+14),550,122-fabsf(sinf(fcount*.116f+1.3f))*8,-1,Z_END+1,0);
    }else{
      draw_frame(MSF_SAD,438,122,1,Z_END+1,0);
      for(int sd=-1;sd<=1;sd+=2)for(int k=0;k<2;k++){
        float t=fmodf(fcount/66.0f+k*.5f+(sd>0?.17f:0),1.0f);
        puff(438+sd*15,93+t*39,3,Z_END+2,argb(127,212,255,(int)(230*(1-t))));
      }
    }
    man_zoom=1.0f;
    const char *result=win?(world.level==MX_MOUNTAIN_LEVEL?"SUMMIT CONQUERED!":"EVICTION COMPLETE!"):
      missed_peak?"SUMMIT NOT REACHED":"THE LANDLORDS LIVE...";
    float size=fminf(32,32*380/text_w(result,32));
    text(result,438,199,size,win?argb(125,255,90,255):argb(255,106,106,255),1,Z_END+2);
    if(win){int st=mx_stars_for(&world);
      for(int i=0;i<3;i++)atl(354+i*58,214,50,50,&DCA_STARS[i<st?0:4],Z_END+2,WHITE);}
    snprintf(buf,sizeof buf,"SCORE  %d",world.score);
    text(buf,438,307,32,WHITE,1,Z_END+2);
    if(win&&world.level==MX_CH4_GATE&&mx_ch4_unlocked(&stats))text("CHAPTER 4 - SECRET CITY OPEN!",438,334,17,argb(125,255,90,255),1,Z_END+2);
    else if(missed_peak)text("REACH FLAG ON FOOT",438,334,17,argb(255,210,63,255),1,Z_END+2);
#if defined(__sh__) && !defined(MX_DC_NO_VMU)
    if(dc_save_status<0)text("VMU WRITE FAILED",438,358,17,argb(255,106,106,255),1,Z_END+2);
#endif
    const char *prompt="START: TRY AGAIN";
    if(win)prompt=world.level==MX_NUM_LEVELS-1?"THE END - THANKS FOR PLAYING!":
      mx_is_contract(world.level)&&mx_campaign_next(&stats,world.level)<0?"START: CONTRACTS":"START: NEXT LEVEL";
    if(replay.playing)prompt=replay.ended?"X: WATCH AGAIN":"X: REPLAY SPEED";
    dc_ui_text(prompt,438,391,21,346,argb(255,210,100,255),1,Z_END+2);
    dc_ui_key("B","RETURN TO LEVEL SELECT",272,430,330,argb(131,227,178,255),Z_END+2);
    if(!replay.playing && mx_replay_available(&replay))
      text(mx_replay_offer(&replay),438,462,17,argb(255,210,63,255),1,Z_END+2);
  }
}

static void load_level(int n){
  dc_aim=(DcAim){0};
  mx_result_controls_reset(&results);
  parry_toast_t=parry_toast_bonus=0; bank_toast_t = survivor_toast_t = collapse_toast_t = tnt_toast_t = 0; mx_load(&world, n); mx_set_collapse(&world,console_opt.collapse); mx_set_fight(&world, !nofight); was_aim=0; mx_meta_level_start(&stats, &world); dc_valve_equipped=0; world.valve_ok=0; reset_particles(); hint_t = 420;
  mx_replay_record(&replay,&world);
}
static void replay_begin(void){
  if(!mx_replay_available(&replay))return;
  dc_save_sync();
  replay.playing=1;load_level(replay.initial.level);
  mx_replay_start(&replay,&world);on_title=paused=in_intro=0;
}

static void draw_intro(void){
  intro_draw(ic_top, ic_bot); ic_upload(tx_ic_top, ic_top); ic_upload(tx_ic_bot, ic_bot);
  quad(0, 0, 640, 480, Z_BG, argb(255, 0, 0, 0));
  tquad(&hdr_ic_top, 256, 256, 128, 2, 384, 288, 0, 0, 256, 192, Z_HUD, WHITE);                   /* the picture, 1.5x */
  tquad(&hdr_ic_bot, 256, 256, 128, 292, 384, 171, 0, 18, 256, 114, Z_HUD, WHITE);                /* the typed narration under it (rows 18..132 of the text screen) */
}
static void gfx_init(void){
  pvr_init_defaults();
  { pvr_poly_cxt_t cxt;
    pvr_poly_cxt_col(&cxt, PVR_LIST_TR_POLY);          /* translucent list so alpha works everywhere */
    cxt.gen.culling = PVR_CULLING_NONE;
    pvr_poly_compile(&hdr_col, &cxt); }
  tx_bga = load_tex(DCT_BGA_RLE, DCT_BGA_RLE_LEN, DCT_BGA_W, DCT_BGA_H);
  tx_bgb = load_tex(DCT_BGB_RLE, DCT_BGB_RLE_LEN, DCT_BGB_W, DCT_BGB_H);
  tx_atl = load_tex(DCT_ATL_RLE, DCT_ATL_RLE_LEN, DCT_ATL_W, DCT_ATL_H);
  tx_man = load_tex(DCT_MAN_RLE, DCT_MAN_RLE_LEN, DCT_MAN_W, DCT_MAN_H);
  /* Wolfman is an independent texture; its fur is pre-rendered offline.
     Cost: 1 MB of PVR RAM, zero extra CPU-side atlas copies and zero
     additional per-frame framebuffer or pixel conversion. */
  tx_wman = load_tex(DCT_WMAN_RLE, DCT_WMAN_RLE_LEN, DCT_WMAN_W, DCT_WMAN_H);
  tx_ttl = load_tex(DCT_TTL_RLE, DCT_TTL_RLE_LEN, DCT_TTL_W, DCT_TTL_H);
  make_hdr(&hdr_bga, PVR_TXRFMT_RGB565, DCT_BGA_W, DCT_BGA_H, tx_bga);
  make_hdr(&hdr_bgb, PVR_TXRFMT_ARGB1555, DCT_BGB_W, DCT_BGB_H, tx_bgb);
  make_hdr(&hdr_atl, PVR_TXRFMT_ARGB4444, DCT_ATL_W, DCT_ATL_H, tx_atl);
  if(tx_man) make_hdr(&hdr_man, PVR_TXRFMT_ARGB4444, DCT_MAN_W, DCT_MAN_H, tx_man);
  if(tx_wman) make_hdr(&hdr_wman, PVR_TXRFMT_ARGB4444, DCT_WMAN_W, DCT_WMAN_H, tx_wman);
  if(tx_ttl) make_hdr(&hdr_ttl, PVR_TXRFMT_RGB565, DCT_TTL_W, DCT_TTL_H, tx_ttl);
  ds_gfx_init();
  tx_ic_top = pvr_mem_malloc(256 * 256 * 2); tx_ic_bot = pvr_mem_malloc(256 * 256 * 2);
  if(tx_ic_top) make_hdr(&hdr_ic_top, PVR_TXRFMT_RGB565, 256, 256, tx_ic_top);
  if(tx_ic_bot) make_hdr(&hdr_ic_bot, PVR_TXRFMT_RGB565, 256, 256, tx_ic_bot);
}

/* The 1 MB title is released before gameplay to keep the PVR atlas budget
   intact. Re-upload it ONLY when returning to the menu (not every frame),
   and recompile the header to point to the new VRAM allocation. */
static void dc_return_to_title(int selected_level){
  mx_result_controls_reset(&results);
  if(selected_level < 0 || selected_level >= MX_TOTAL_LEVELS) selected_level=0;
  on_title=1;paused=0;in_intro=0;title_lv=selected_level;title_t=0;
  /* Restore the authored schematic even when returning to the same job. */
  if(mx_is_contract(selected_level))load_level(selected_level);
  if(!tx_ttl){
    tx_ttl=load_tex(DCT_TTL_RLE,DCT_TTL_RLE_LEN,DCT_TTL_W,DCT_TTL_H);
    if(tx_ttl)make_hdr(&hdr_ttl,PVR_TXRFMT_RGB565,DCT_TTL_W,DCT_TTL_H,tx_ttl);
  }
}
static void replay_exit(void){
  dc_return_to_title(replay.initial.level);mx_replay_leave(&replay);
}
static void dc_advance_after_end(void){
  mx_result_controls_reset(&results);
  const int next=world.state==MX_WIN?mx_campaign_next(&stats,world.level):world.level;
  /* Final chapter must return to a real title, never load level #61. */
  if(next < 0){ dc_return_to_title(mx_is_contract(world.level)?world.level:0);return; }
  const int ce=(world.state==MX_WIN && next==MX_CH2_START)?1:
               (world.state==MX_WIN && next==MX_CH3_START)?2:0;
  if(ce && !(end_seen & (1<<ce)) && tx_ic_top && tx_ic_bot){
    end_seen|=1<<ce;intro_level=next;in_intro=1;intro_start_end(ce);
  }else load_level(next);
}
static void dc_end_input(uint32 pressed){
  /* Same back-to-title behavior as the other console ports. The B action
     takes precedence over START when both are pressed together. */
  if(pressed & CONT_B)dc_return_to_title(world.level);
  else if(pressed & CONT_START)dc_advance_after_end();
}

static void opt_change(int dir){
  opt_menu.art_available=mx_art_unlocked(&stats);
  int old_art=console_opt.art_style;
  int action=mx_opt_activate(&console_opt,&opt_menu,dir,on_title);
  if(action==MX_O_ERASE){mx_meta_init(&stats);console_opt.art_style=0;outfit_sel=0;outfit_seen=1;toast_nq=0;toast_id=-1;toast_t=0;title_lv=0;recolor_man(0);outfit_scan(1);load_level(0);}
  if(old_art!=console_opt.art_style)recolor_man(outfit_sel);
  nofight=console_opt.nofight;mus_pref=!console_opt.music_off;
  mx_set_fight(&world,!nofight);mx_set_collapse(&world,console_opt.collapse);
  if(action==MX_O_SAVE_NOW||action==MX_O_ERASE)dc_save_sync();
  sfx_play(SFX_CLICK,64);
}
/* Hold-to-browse is deliberately limited to the menu's safe directions.
   Never synthesize a shortcut, confirmation or gameplay action. Context
   changes and chords cancel the repeat timer until a fresh hold begins. */
typedef struct { uint32 direction; unsigned ticks,context; } DcMenuRepeat;
static uint32 dc_menu_repeat(DcMenuRepeat *r,unsigned context,uint32 held){
  const uint32 vertical=CONT_DPAD_UP|CONT_DPAD_DOWN;
  const uint32 allowed=context==1?vertical|CONT_DPAD_LEFT|CONT_DPAD_RIGHT:
                         context==2||context==3?vertical:0;
  uint32 d=held&allowed;
  if(!d||held!=d||(d&(d-1u))){
    *r=(DcMenuRepeat){0};return 0;
  }
  if(r->context!=context||r->direction!=d){
    r->context=context;r->direction=d;r->ticks=0;return 0;
  }
  if(++r->ticks<24)return 0;
  if(r->ticks<84)return (r->ticks-24)%6==0?d:0;
  /* Saturate into a two-poll cycle rather than overflowing on long holds. */
  if(r->ticks>=86)r->ticks=84;
  return !(r->ticks&1u)?d:0;
}
/* Require a centred stick after entering a menu or using a button.
   Lock to one axis until release. Horizontal pause/options actions
   include leaving the level and changing settings, so keep them digital. */
typedef struct { unsigned context; uint32 direction; int armed; } DcMenuStick;
static uint32 dc_menu_input(DcMenuRepeat *repeat,DcMenuStick *stick,
                            unsigned context,const cont_state_t *pad,int triggers){
  int x=pad->joyx,y=pad->joyy;
  uint32 tap=0;
  if(!context || stick->context!=context || pad->buttons || triggers)
    *stick=(DcMenuStick){.context=context};
  if(context && !pad->buttons && !triggers){
    if(abs(x)<=36 && abs(y)<=36){
      stick->direction=0;
      stick->armed=1;
    }else if(stick->armed && (abs(x)>72 || abs(y)>72)){
      if(abs(y)>abs(x))tap=y<0?CONT_DPAD_UP:CONT_DPAD_DOWN;
      else if(context==1 && abs(x)>abs(y))tap=x<0?CONT_DPAD_LEFT:CONT_DPAD_RIGHT;
      stick->direction=tap;
      stick->armed=0;
    }else if(stick->direction){
      int held=stick->direction==CONT_DPAD_UP?-y:stick->direction==CONT_DPAD_DOWN?y:
               stick->direction==CONT_DPAD_LEFT?-x:x;
      if(held<=36)stick->direction=0;
    }
  }
  return tap|dc_menu_repeat(repeat,context,pad->buttons|stick->direction);
}
static void options_input(uint32 pressed){
  if(pressed&CONT_B){opt_open=0;opt_menu.confirm=0;dc_save_sync();}
  else if(pressed&CONT_X)mx_opt_page(&opt_menu,opt_menu.page+1);
  else if(pressed&CONT_Y)mx_opt_page(&opt_menu,opt_menu.page-1);
  else if(pressed&CONT_DPAD_UP)mx_opt_move(&opt_menu,-1);
  else if(pressed&CONT_DPAD_DOWN)mx_opt_move(&opt_menu,1);
  else if(pressed&CONT_A)opt_change(0);
  else if(pressed&CONT_DPAD_LEFT)opt_change(-1);
  else if(pressed&CONT_DPAD_RIGHT)opt_change(1);
}
static void draw_options(void){
  opt_menu.art_available=mx_art_unlocked(&stats);
  const uint32 gold=argb(255,210,100,255),mint=argb(131,227,178,255),muted=argb(174,192,212,255);
  static const char *const tabs[]={"GAMEPLAY","PERFORMANCE","AUDIO / ART","SAVE DATA"};
  static const char *const descriptions[]={"Rules, equipment and guidance","Frame delivery and visual effects","Music, sound and visual style","Save and manage your progress"};
  gquad(0,0,640,480,Z_BG,argb(20,34,52,255),argb(8,14,26,255));
  text("MANDEX",24,25,14,mint,0,Z_HUD);
  text("SETTINGS",24,56,31,WHITE,0,Z_HUD);
  dc_ui_text(descriptions[opt_menu.page],614,56,16,370,muted,2,Z_HUD);
  for(int i=0;i<4;i++){
    const int active=i==opt_menu.page,x=24+i*149;
    quad(x,72,144,34,Z_HUD,active?argb(52,75,90,255):argb(27,42,58,255));
    quad(x,active?102:72,144,active?4:1,Z_HUD+.02f,active?mint:argb(58,79,97,255));
    dc_ui_text(tabs[i],x+72,94,16,132,active?WHITE:muted,1,Z_HUD+.1f);
  }
  for(int i=0;i<mx_opt_rows(&opt_menu);i++){
    const int id=mx_opt_id(&opt_menu,i),y=119+i*62,active=i==opt_menu.row;
    const uint32 accent=active?gold:argb(70,91,110,255);
    quad(24,y,592,56,Z_HUD,active?argb(39,55,74,255):argb(22,35,51,255));
    quad(24,y,active?4:2,56,Z_HUD+.02f,accent);
    dc_ui_text(mx_opt_names[id],38,y+22,20,366,active?WHITE:muted,0,Z_HUD+.1f);
    const char *value=mx_opt_value(&console_opt,&opt_menu,id,on_title);
    quad(431,y+7,173,28,Z_HUD+.02f,active?argb(18,30,43,255):argb(16,25,38,255));
    dc_ui_text(value,517,y+27,18,157,active?gold:mint,1,Z_HUD+.1f);
    dc_ui_text(id==MX_O_ART&&opt_menu.art_available?"CEL PAINT / ORIGINAL LOOK":mx_opt_desc[id],38,y+44,14,558,muted,0,Z_HUD+.1f);
  }
  if(opt_menu.page==MX_OPT_PERF)text("FULL SIMULATION  /  PROFILES CHANGE PRESENTATION ONLY",320,386,15,mint,1,Z_HUD+.1f);
  if(opt_menu.page==MX_OPT_DATA){
    const char *status=opt_menu.confirm?"PRESS A AGAIN TO CONFIRM":"SETTINGS RESET KEEPS YOUR PROGRESS";
#if defined(__sh__) && !defined(MX_DC_NO_VMU)
    if(!opt_menu.confirm)status=dc_save_status<0?"VMU WRITE FAILED":dc_save_status?"VMU SAVE OK":"NO SAVE CONFIRMED";
#endif
    dc_ui_text(status,320,352,16,570,opt_menu.confirm?gold:mint,1,Z_HUD+.1f);
  }
  dc_ui_panel(22,404,596,60,Z_HUD-.2f,mint);
  dc_ui_key("B","BACK",32,425,125,gold,Z_HUD);
  dc_ui_key("X/Y","CATEGORY",164,425,204,mint,Z_HUD);
  dc_ui_key("UP/DOWN","SELECT",375,425,230,mint,Z_HUD);
  dc_ui_key("A","CHANGE / CONFIRM",32,451,270,gold,Z_HUD);
  dc_ui_key("LEFT/RIGHT","CYCLE VALUE",310,451,294,mint,Z_HUD);
}
enum { DC_PAUSE_RESUME,DC_PAUSE_RETRY,DC_PAUSE_SETTINGS,DC_PAUSE_MUSIC,DC_PAUSE_AIM,DC_PAUSE_TITLE,DC_PAUSE_COUNT };
static void dc_pause_action(int row){
  switch(row){
  case DC_PAUSE_RESUME:paused=0;break;
  case DC_PAUSE_RETRY:load_level(world.level);paused=0;break;
  case DC_PAUSE_SETTINGS:opt_open=1;mx_opt_open(&opt_menu);break;
  case DC_PAUSE_MUSIC:
    mus_pref=!mus_pref;console_opt.music_off=!mus_pref;dc_save_sync();break;
  case DC_PAUSE_AIM:aim_feel=(aim_feel+1)%DC_FEEL_COUNT;break;
  case DC_PAUSE_TITLE:dc_return_to_title(world.level);break;
  }
}
static void dc_pause_input(uint32 pressed){
  if(pressed&CONT_START)dc_pause_action(DC_PAUSE_RESUME);
  else if(pressed&CONT_Y)dc_pause_action(DC_PAUSE_RETRY);
  else if(pressed&CONT_X)dc_pause_action(DC_PAUSE_SETTINGS);
  else if(pressed&CONT_DPAD_LEFT)dc_pause_action(DC_PAUSE_TITLE);
  else if(pressed&CONT_B)dc_pause_action(DC_PAUSE_MUSIC);
  else if(pressed&CONT_DPAD_UP)pause_row=(pause_row+DC_PAUSE_COUNT-1)%DC_PAUSE_COUNT;
  else if(pressed&CONT_DPAD_DOWN)pause_row=(pause_row+1)%DC_PAUSE_COUNT;
  else if(pressed&CONT_A)dc_pause_action(pause_row);
}
static void draw_pause_menu(void){
  const uint32 gold=argb(255,210,100,255),mint=argb(131,227,178,255),muted=argb(174,192,212,255);
  const float z=Z_HUD+6;
  quad(0,0,640,480,z,argb(6,12,23,170));
  dc_ui_panel(100,90,440,300,z+.1f,gold);
  text("GAME PAUSED",320,130,32,WHITE,1,z+.4f);
  dc_ui_text(mx_stage_name(&world),320,156,18,402,muted,1,z+.4f);
  const char *const keys[]={"START","Y","X","B","A","LEFT"};
  static const char *const feel_labels[DC_FEEL_COUNT]={
    "AIM RESPONSE   LINEAR","AIM RESPONSE   FINE","AIM RESPONSE   QUICK"};
  const char *const labels[]={"RESUME","RESTART LEVEL","SETTINGS",mus_pref?"MUSIC ON / TOGGLE":"MUSIC OFF / TOGGLE",
                             feel_labels[aim_feel],"RETURN TO LEVEL SELECT"};
  for(int i=0;i<DC_PAUSE_COUNT;++i){
    const int y=184+31*i,active=i==pause_row;
    quad(116,y-18,408,28,z+.3f,active?argb(54,73,86,255):argb(29,43,59,255));
    if(active)quad(116,y-18,3,28,z+.35f,gold);
    dc_ui_key(keys[i],labels[i],126,y,386,active?gold:mint,z+.4f);
  }
  dc_ui_text(pause_row==DC_PAUSE_AIM?"A CYCLES RESPONSE FOR THIS SESSION":"UP/DOWN SELECT    A CONFIRM",
             320,375,14,402,muted,1,z+.4f);
}

int main(int argc, char **argv){
  (void)argc; (void)argv;
  gfx_init();
  sound_init();
  mx_meta_init(&stats); mx_options_default(&console_opt);
  dc_save_load();                         /* before level-start rebases counters */
  recolor_man(outfit_sel);

  for(int k = 0; k < MX_NMAT; k++) MAXHP[k] = k ? (float)mx_material_hp(k) : 1.0f;
  load_level(0);
  uint32 prev = 0; int prev_trig = 0;
  int walk_x=0,walk_y=0,reconnect=0;
  #if defined(__sh__)
  MxFrameClock simulation_clock={0};
  #endif
  MxWalkLatch walk_latch={0};
  uint32 blocked_gameplay=0;
  DcMenuRepeat menu_repeat={0};
  DcMenuStick menu_stick={0};
  while(1){
    unsigned requested_steps=1,sim_steps_done=0;
#if defined(__sh__)
    if(dc_world_tick_allowed()&&world.state==MX_PLAY)requested_steps=mx_clock_steps(&simulation_clock,timer_ms_gettime64());
    else mx_clock_reset(&simulation_clock);
#endif
    sound_tick();
    music_update(mus_pref && !on_title && !in_intro && !paused && world.state == MX_PLAY);
    maple_device_t *dev = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    cont_state_t *st = dev ? (cont_state_t *)maple_dev_status(dev) : NULL;
    const int result_input_frame=!on_title && !in_intro && world.state!=MX_PLAY;
    if(st){
      if(reconnect)prev=blocked_gameplay=st->buttons;
      uint32 pressed = st->buttons & ~prev; prev = st->buttons;
      blocked_gameplay&=st->buttons;
      const uint32 game_buttons=st->buttons&~blocked_gameplay;
      int triggers=(dc_trigger(st->ltrig,prev_trig&MX_RC_L)?MX_RC_L:0)|
                   (dc_trigger(st->rtrig,prev_trig&MX_RC_R)?MX_RC_R:0);
      int trig_down=reconnect?0:triggers&~prev_trig;
      reconnect=0;
      prev_trig=triggers;
      const unsigned menu_context=in_intro?0:opt_open?2:on_title?1:
                                  paused&&world.state==MX_PLAY?3:0;
      pressed|=dc_menu_input(&menu_repeat,&menu_stick,menu_context,st,triggers);
      if(replay.playing){
        if(pressed&CONT_B)replay_exit();
        else if(pressed&CONT_X){if(replay.ended)replay_begin();else mx_replay_speed(&replay);}
      }else if(in_intro){                                       /* a cutscene: A / B / START moves on (START skips), then the level that started it */
        int dn = ((pressed & CONT_A) ? 1 : 0) | ((pressed & CONT_B) ? 2 : 0) | ((pressed & CONT_START) ? 8 : 0);
        if(intro_tick(dn, 0, 0)){
          if(intro_mode() == 3 && intro_level == MX_CH3_START && !wolf_seen){ wolf_seen = 1; intro_start_wolf(); }       /* the chapter 2 closer hands over to the wolfman cutscene */
          else { in_intro = 0; load_level(intro_level); } }
      } else if(opt_open){options_input(pressed);}
      else if((on_title||paused)&&(pressed&CONT_X)){opt_open=1;mx_opt_open(&opt_menu);}
      else if(on_title){
        uint32 shortcuts=(pressed&CONT_B)?st->buttons:pressed;
        shortcuts=(st->buttons&CONT_B)?shortcuts&(CONT_DPAD_LEFT|CONT_DPAD_DOWN|CONT_DPAD_UP):0;
        if((pressed&(CONT_B|CONT_DPAD_RIGHT))&&(st->buttons&(CONT_B|CONT_DPAD_RIGHT))==(CONT_B|CONT_DPAD_RIGHT)){
          title_lv=mx_contract_toggle(title_lv);pressed&=~(CONT_A|CONT_START);
        }else if(mx_is_contract(title_lv)&&shortcuts){
          int next=(shortcuts&CONT_DPAD_LEFT)?mx_contract_next_star(&stats,title_lv):
              (shortcuts&CONT_DPAD_UP)?mx_contract_perfect_district(&stats,title_lv):mx_contract_finish_district(&stats,title_lv);
          if(next>=0)title_lv=next;
          pressed&=~(CONT_A|CONT_START);
        }else if(pressed&CONT_B){
          int next=mx_trial_next_unfinished(&stats,title_lv);
          if(next>=0)title_lv=next;
          pressed&=~(CONT_A|CONT_START);
        }else if(pressed & (CONT_DPAD_UP | CONT_DPAD_DOWN))title_lv=mx_visible_district_step(&stats,title_lv,(pressed&CONT_DPAD_DOWN)?1:-1);
        else if(pressed & (CONT_DPAD_RIGHT | CONT_DPAD_LEFT)) title_lv = mx_visible_level_step(&stats,title_lv,(pressed&CONT_DPAD_RIGHT)?1:-1);
        { int tr=trig_down&MX_RC_R;
        if(trig_down && triggers!=(MX_RC_L|MX_RC_R)){
          for(int k = 1; k <= MX_NUM_OUTFITS; k++){ int n = (outfit_sel + (tr ? k : MX_NUM_OUTFITS - k)) % MX_NUM_OUTFITS; if(mx_outfit_unlocked(&stats, n)){ outfit_sel = n; break; } }
          recolor_man(outfit_sel);
          dc_save_sync();
        } }
        if(pressed & CONT_Y){ nofight = !nofight; console_opt.nofight=nofight; dc_save_sync(); }
        if(mx_is_contract(title_lv)&&world.level!=title_lv)load_level(title_lv);
        if((pressed & (CONT_START | CONT_A))&&mx_level_unlocked(&stats,title_lv)){ on_title = 0; if(tx_ttl){ pvr_mem_free(tx_ttl); tx_ttl = 0; }
          if(title_lv == 0 && !intro_seen && tx_ic_top && tx_ic_bot){ intro_seen = 1; intro_level = 0; in_intro = 1; intro_start(); }
          else if(title_lv == MX_CH3_START && !wolf_seen && tx_ic_top && tx_ic_bot){ wolf_seen = 1; intro_level = title_lv; in_intro = 1; intro_start_wolf(); }
          else load_level(title_lv); }
      } else if(world.state != MX_PLAY){
        if((pressed&CONT_X) && !(st->buttons&(CONT_A|CONT_B|CONT_START)) && !triggers &&
           !results.body.moving && mx_replay_available(&replay))replay_begin();
        else if(pressed&(CONT_B|CONT_START))dc_end_input(pressed);
        else{
          int dx=abs(st->joyx)>20?st->joyx*576/127:0;
          int dy=abs(st->joyy)>20?st->joyy*576/127:0;
          if(st->buttons&(CONT_DPAD_LEFT|CONT_DPAD_RIGHT))
            dx=(!!(st->buttons&CONT_DPAD_RIGHT)-!!(st->buttons&CONT_DPAD_LEFT))*576;
          if(st->buttons&(CONT_DPAD_UP|CONT_DPAD_DOWN))
            dy=(!!(st->buttons&CONT_DPAD_DOWN)-!!(st->buttons&CONT_DPAD_UP))*576;
          mx_result_pad(&results,trig_down|((pressed&CONT_A)?MX_RC_A:0),
                        triggers|((st->buttons&CONT_A)?MX_RC_A:0),dx,dy);
        }
      } else if(paused){
        /* One action per press; direct shortcuts and a conventional
           highlighted selection use the same handler. */
        dc_pause_input(pressed);
        if(!paused)blocked_gameplay|=st->buttons&(CONT_A|CONT_B|CONT_X|CONT_DPAD_UP|CONT_DPAD_DOWN);
      } else {
        /* START and Y are exclusive navigation actions. Previously START
           could pause while a simultaneous A/B press still fired the sling,
           and a Y restart could launch the fresh level immediately. */
        if(pressed & CONT_START){paused=1;pause_row=DC_PAUSE_RESUME;}
        else if(pressed & CONT_Y) load_level(world.level);
        if(!paused && !(pressed & CONT_Y)){
        {int aim=world.man.mode==MAN_AIM&&world.state==MX_PLAY;if(aim&&!was_aim){int pw=mx_tool_power(console_opt.tool);if(pw&&world.pw_sel!=pw)mx_select_power(&world,pw);}was_aim=aim;}
        if(world.man.mode == MAN_AIM){
          world.valve_ok = dc_valve_equipped && mx_valve_unlocked(&stats);
          const int fire=pressed&(CONT_A|CONT_B);
          const int steady=triggers==MX_RC_R && !world.man.seated && world.man.stun<=0;
          /* A simultaneous R release and A/B press uses the displayed aim. */
          if(!(fire && dc_aim.steady && !steady))
            dc_aim_poll(&dc_aim,st->joyx,st->joyy,aim_feel,trig_down&MX_RC_R,steady,
                        !!(game_buttons&CONT_DPAD_RIGHT)-!!(game_buttons&CONT_DPAD_LEFT),
                        !!(game_buttons&CONT_DPAD_DOWN)-!!(game_buttons&CONT_DPAD_UP),
                        requested_steps);
          if(pressed & CONT_X){
            int nx=world.pw_sel;
            for(int k=0;k<PW_COUNT;k++){nx=(nx+1)%PW_COUNT;if(nx==PW_NONE||world.pw_left[nx]>0)break;}
            if(nx==PW_NONE&&world.pw_sel)mx_select_power(&world,world.pw_sel);
            else if(nx){
              dc_valve_equipped=0;world.valve_ok=0;
              if(world.man.seated)mx_set_pull(&world,0,0);
              mx_select_power(&world,nx);
            }
          }
          if(!world.man.seated || dc_aim.x || dc_aim.y)
            mx_set_pull(&world,dc_aim.x*MX_PULL_MAX,dc_aim.y*MX_PULL_MAX);
          /* DOWN equips/unequips AIR; UP seats only after equipping. */
          if(!dc_aim.steady && (pressed&CONT_DPAD_DOWN)&&mx_valve_unlocked(&stats)){
            dc_valve_equipped=!dc_valve_equipped;
            world.valve_ok=dc_valve_equipped;
            if(dc_valve_equipped&&world.pw_sel)mx_select_power(&world,world.pw_sel);
            if(!dc_valve_equipped&&world.man.seated)mx_set_pull(&world,0,0);
          }
          if(!dc_aim.steady && (pressed&CONT_DPAD_UP)&&world.valve_ok)mx_valve_seat(&world);
          if(fire){ mx_release(&world); hint_t = 0; }
        } else if(world.man.mode == MAN_WALK){                                  /* walk levels: steer him on foot */
          int ax=dc_horizontal(st->joyx,game_buttons&CONT_DPAD_LEFT,
                              game_buttons&CONT_DPAD_RIGHT,&walk_x);
          walk_y=(game_buttons&(CONT_DPAD_UP|CONT_DPAD_DOWN))?0:dc_axis(st->joyy,walk_y,90,70);
          mx_walk_input(&world,ax,(game_buttons&(CONT_A|CONT_DPAD_UP)) || walk_y<0,
                        game_buttons&CONT_B,(game_buttons&(CONT_X|CONT_DPAD_DOWN)) || walk_y>0);
          if((trig_down&MX_RC_L) && !(triggers&MX_RC_R))mx_walk_quit(&world);
        } else if(pressed & (CONT_A | CONT_B)) mx_dive(&world);
        }
      }
    }else{
      /* Controller removal/replug must not retain the last pressed edge. */
      if((prev || prev_trig) && !on_title && !in_intro && world.state!=MX_PLAY){
        results.pair_direction=0;
        mx_result_body_release(&results.body,MX_RC_LEFT);
        mx_result_body_release(&results.body,MX_RC_RIGHT);
        mx_result_body_release(&results.body,MX_RC_BELLY);
      }
      if(!on_title && !in_intro && world.state==MX_PLAY){
        reconnect=1;
        if(!paused && world.man.mode==MAN_AIM && !world.man.seated)mx_set_pull(&world,0,0);
      }
      prev=0;prev_trig=0;blocked_gameplay=0;
      menu_repeat=(DcMenuRepeat){0};
      menu_stick=(DcMenuStick){0};
    }
    if(!st || !dc_world_tick_allowed() || world.state!=MX_PLAY || world.man.mode!=MAN_AIM)
      dc_aim=(DcAim){0};
    if(!st || !dc_world_tick_allowed() || world.state!=MX_PLAY || world.man.mode!=MAN_WALK){
      walk_latch=(MxWalkLatch){0};
      walk_x=walk_y=0;
      if(world.man.mode==MAN_WALK)mx_walk_input(&world,0,0,0,0);
    }
    if(on_title){ title_t++; }
    else if(dc_world_tick_allowed()){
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
        mx_update(&world,DT);++sim_steps_done;
        handle_events();mx_meta_events(&stats,&world);
      }
      for(int a; (a = mx_meta_next_unlock(&stats)) >= 0; ){ toast_push(a); } outfit_scan(0);
      { static int was = MX_PLAY; if(world.state != MX_PLAY && was == MX_PLAY && !replay.playing){
          if(world.state == MX_WIN){ mx_meta_win(&stats, &world); for(int a; (a = mx_meta_next_unlock(&stats)) >= 0; ){ toast_push(a); } outfit_scan(0); }
          dc_save_sync();
        } was = world.state; }
      if(hint_t > 0) hint_t--;
      if(bank_toast_t > 0) bank_toast_t--;
      if(parry_toast_t > 0) parry_toast_t--;
      if(survivor_toast_t > 0) survivor_toast_t--;
      {
        float pull_sq=dc_aim.x*dc_aim.x+dc_aim.y*dc_aim.y;
        int calm = st && world.state == MX_PLAY && world.man.mode == MAN_AIM && world.banner <= 0 && !st->buttons && !dc_aim.steady && pull_sq==0;
        int strain = st && !result_input_frame && world.state==MX_PLAY && world.man.mode == MAN_AIM && pull_sq>0.5f;
        fx_step(calm, strain);
      }
    }
    if(!on_title && !in_intro && world.state!=MX_PLAY){
      if(results.clip==MX_RC_INACTIVE)mx_result_controls_begin(&results,world.state==MX_WIN,world.level,world.score);
      else mx_result_controls_tick(&results);
    }
    pvr_wait_ready();
    unsigned long long dc_draw_begin=timer_ms_gettime64();
    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_TR_POLY);
    cur_hdr = 0;
    if(in_intro){ draw_intro();
    } else if(opt_open)draw_options(); else if(on_title) draw_title(); else { draw_all(); if(paused)draw_pause_menu(); }
    if(replay.playing){
      quad(0,0,640,50,Z_END+3,argb(255,20,27,46));
      text(mx_replay_label(&replay),320,13,20,argb(255,210,63,255),1,Z_END+4);
      text(replay.ended?"X AGAIN   B EXIT":"X SPEED   B EXIT",320,36,16,WHITE,1,Z_END+4);
    }
    if(console_opt.monitor || (!opt_open && !result_input_frame && (on_title || world.state==MX_PLAY) &&
                               st && st->ltrig>128 && st->rtrig>128)){
      char stats_line[76];
      snprintf(stats_line,sizeof stats_line,"FPS %d.%d SIM %d.%d DRAW %uMS PEAK %u",
               (int)dc_fps.render_x10/10,(int)dc_fps.render_x10%10,
               (int)dc_fps.sim_x10/10,(int)dc_fps.sim_x10%10,
               dc_draw_ms_last,dc_draw_ms_peak);
      quad(8,8,366,24,Z_HUD+4,argb(12,16,31,225));
      text(stats_line,190,12,13,argb(255,218,116,255),1,Z_HUD+5);
    }
    pvr_list_finish();
    pvr_scene_finish();
    { unsigned long long end=timer_ms_gettime64();
      dc_draw_ms_last=end>=dc_draw_begin?(unsigned)(end-dc_draw_begin):0;
      if(dc_draw_ms_last>dc_draw_ms_window)dc_draw_ms_window=dc_draw_ms_last;
      if(++dc_draw_window_frames>=60){
        dc_draw_ms_peak=dc_draw_ms_window;
        dc_draw_ms_window=dc_draw_window_frames=0;
      }
    }
    if(!dc_world_tick_allowed())walk_latch=(MxWalkLatch){0};
    dc_frame_complete((int)sim_steps_done);
  }
  return 0;
}
