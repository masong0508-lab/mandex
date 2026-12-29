/*
 * MANDEX DS - software 2D renderer toolkit.  See gfx.h.
 *
 * Integer-only (the ARM9 has no FPU).  The expensive parts - material tiles and the
 * parallax backdrop - are generated once at start-up, so the per-frame work is just
 * table-driven blits and a handful of small ellipses for the sprites.
 */
#include <string.h>
#include "gfx.h"
#include "ds_copy_pixels.h"
#include "mx_ds_tile_fast.h"
#include "mx_ds_rot_bounds.h"
#include "manspr.h"
#include "mx_cel_atlas.h"
#ifndef MX_DS_ELLIPSE_TABLE
#define MX_DS_ELLIPSE_TABLE 1
#endif
#if MX_DS_ELLIPSE_TABLE
#include "mx_ellipse_spans.h"
#endif
static int gfx_man_cel;
void gfx_set_man_art(int cel){gfx_man_cel=cel!=0;}

u16 gfx_pal[256];

/* ------------------------------------------------------------------ helpers */
static unsigned isq(unsigned n){
  unsigned r = 0, b = 1u << 30;
  while(b > n) b >>= 2;
  while(b){ if(n >= r + b){ n -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
  return r;
}
static void setc(int i, int r, int g, int b){ gfx_pal[i] = (u16)RGB15(gfx_clamp(r, 0, 255) >> 3, gfx_clamp(g, 0, 255) >> 3, gfx_clamp(b, 0, 255) >> 3); }
/* 25 spare colors sit between the original Man palette and inventory
   swatches. Calculate them once when changing outfit, not per sprite. */
void gfx_man_rim_palette(void){
  for(int k=0;k<C_MAN_RIM_COUNT;k++){
    u16 color=gfx_pal[C_MAN0+k];
    int r=color&31,g=(color>>5)&31,b=(color>>10)&31;
    gfx_pal[C_MAN_RIM0+k]=(u16)RGB15(r*4/5,g*4/5,b*17/20);
  }
}


/* ---------------------------------------------------------------- primitives */
void gfx_px(u8 *b, int x, int y, u8 c){ if((unsigned)x < 256u && (unsigned)y < 192u) b[y * 256 + x] = c; }

void gfx_rect(u8 *b, int x, int y, int w, int h, u8 c){
  int x1 = x + w, y1 = y + h;
  if(x < 0) x = 0;
  if(y < 0) y = 0;
  if(x1 > 256) x1 = 256;
  if(y1 > 192) y1 = 192;
  if(x1 <= x || y1 <= y) return;
#ifndef MX_DS_FAST_RECT
#define MX_DS_FAST_RECT 1
#endif
#ifndef MX_DS_RECT_WIDTH_HOIST
#define MX_DS_RECT_WIDTH_HOIST 1
/* Select a 1-4px stroke once, outside the per-scanline drawing loop.
   This changes no clipping, pixels, palette or memory usage. */
#endif
#if MX_DS_FAST_RECT
  /* Most small façade accents and outline strokes are only 1-4px wide. */
  const int width=x1-x;
  if(width<=4){
    u8 *row=b+(size_t)y*256+x;
#if MX_DS_RECT_WIDTH_HOIST
    switch(width){
      case 1:
        for(int j=y;j<y1;j++,row+=256)row[0]=c;
        break;
      case 2:
        for(int j=y;j<y1;j++,row+=256){row[0]=c;row[1]=c;}
        break;
      case 3:
        for(int j=y;j<y1;j++,row+=256){row[0]=c;row[1]=c;row[2]=c;}
        break;
      case 4:
        for(int j=y;j<y1;j++,row+=256){row[0]=c;row[1]=c;row[2]=c;row[3]=c;}
        break;
    }
#else
    for(int j=y;j<y1;j++,row+=256){
      row[0]=c;
      if(width>1)row[1]=c;
      if(width>2)row[2]=c;
      if(width>3)row[3]=c;
    }
#endif
    return;
  }
#endif
  /* The entire framebuffer and every full-width skyline/letterbox rectangle
     can be filled in one contiguous memset, not one memset per scanline. */
  if(x == 0 && x1 == 256){
    memset(b + (size_t)y * 256, c, (size_t)(y1 - y) * 256);
    return;
  }
  for(int j = y; j < y1; j++) memset(&b[j * 256 + x], c, (size_t)(x1 - x));
}

static void hspan(u8 *b, int x0, int x1, int y, u8 c){
  if((unsigned)y >= 192u) return;
  if(x0 < 0) x0 = 0;
  if(x1 > 255) x1 = 255;
  if(x1 >= x0) memset(&b[y * 256 + x0], c, (size_t)(x1 - x0 + 1));
}

#ifndef MX_DS_ELLIPSE_SYMMETRY
#define MX_DS_ELLIPSE_SYMMETRY 1
#endif
void gfx_ell(u8 *b, int cx, int cy, int rx, int ry, u8 c){
  if(rx <= 0 || ry <= 0){ if(rx > 0 || ry > 0) gfx_px(b, cx, cy, c); return; }
  /* Drawing huge moons or actors half out of frame should never pay for the
     hidden scanlines or their integer square roots. */
  if(cx + rx < 0 || cx - rx >= 256 || cy + ry < 0 || cy - ry >= 192) return;
  int D = ry * ry + ry;
  int den = 8 * ry;
#if MX_DS_ELLIPSE_TABLE
  const uint8_t *spans=mx_ds_ellipse_span(rx,ry);
#endif
#if MX_DS_ELLIPSE_SYMMETRY
  /* e(-j)==e(+j): calculate the identical integer square root only once
     and paint both scanlines. Preserve the old inclusive span and exact
     checker-free silhouette; the center row is written once. With a
     partially offscreen ellipse, discard j values invisible in BOTH halves
     before calling isq(). No buffers, floats or additional allocations. */
  int j0 = 0, j1 = ry;
  if(cy < 0){ j0 = -cy; if(j1 > 191 - cy) j1 = 191 - cy; }
  else if(cy >= 192){ j0 = cy - 191; if(j1 > cy) j1 = cy; }
  else{
    int limit = cy > 191 - cy ? cy : 191 - cy;
    if(j1 > limit) j1 = limit;
  }
  for(int j = j0; j <= j1; j++){
    int e;
#if MX_DS_ELLIPSE_TABLE
    if(spans)e=spans[j];
    else
#endif
    {e=(int)(((unsigned)rx * isq((unsigned)(D - j * j) * 64u)) / (unsigned)den);if(e>rx)e=rx;}
    if((unsigned)(cy - j) < 192u) hspan(b, cx - e, cx + e, cy - j, c);
    if(j && (unsigned)(cy + j) < 192u) hspan(b, cx - e, cx + e, cy + j, c);
  }
#else
  int j0 = -ry, j1 = ry;
  if(j0 < -cy) j0 = -cy;
  if(j1 > 191 - cy) j1 = 191 - cy;
  for(int j = j0; j <= j1; j++){
    int e;
#if MX_DS_ELLIPSE_TABLE
    if(spans)e=spans[j<0?-j:j];
    else
#endif
    {e=(int)(((unsigned)rx * isq((unsigned)(D - j * j) * 64u)) / (unsigned)den);if(e>rx)e=rx;}
    hspan(b, cx - e, cx + e, cy + j, c);
  }
#endif
}

#ifndef MX_DS_OFFSCREEN_LINES
#define MX_DS_OFFSCREEN_LINES 1
#endif
#ifndef MX_DS_AXIS_LINES
#define MX_DS_AXIS_LINES 1
#endif
#if MX_DS_AXIS_LINES
/* The original raster visits at most 600 points, including its start.
   Preserve that cap AND its direction even for a long offscreen line. */
static inline int axis_last(int a,int b){
  if(b>a&&b-a>599)return a+599;
  if(b<a&&a-b>599)return a-599;
  return b;
}
static void axis_stroke(u8 *b,int x0,int y0,int x1,int y1,int th,u8 c){
  x1=axis_last(x0,x1);y1=axis_last(y0,y1);
  const int x=x0<x1?x0:x1,y=y0<y1?y0:y1;
  const int dx=x0>x1?x0-x1:x1-x0,dy=y0>y1?y0-y1:y1-y0;
  /* Overlapping constant-color square stamps form one exact rectangle.
     No extra pixels, no change to the stroke's asymmetric even widths. */
  gfx_rect(b,x-th/2,y-th/2,dx+th,dy+th,c);
}
#endif
void gfx_line(u8 *b, int x0, int y0, int x1, int y1, u8 c){
#if MX_DS_OFFSCREEN_LINES
  /* Bresenham stays within the endpoints' bounding rectangle. Reject
     strokes entirely off one edge before running up to 600 pixel checks.
     Visible lines still use exactly the original raster path. */
  if((x0<0 && x1<0) || (x0>=256 && x1>=256) ||
     (y0<0 && y1<0) || (y0>=192 && y1>=192)) return;
#endif
#if MX_DS_AXIS_LINES
  if(x0==x1||y0==y1){axis_stroke(b,x0,y0,x1,y1,1,c);return;}
#endif
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
  int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
  if ((unsigned)x0 < 256u && (unsigned)x1 < 256u &&
      (unsigned)y0 < 192u && (unsigned)y1 < 192u) {
    /* Every Bresenham point is inside the endpoint rectangle. */
    for (int n = 0; n < 600; ++n) {
      b[y0 * 256 + x0] = c;
      if (x0 == x1 && y0 == y1) return;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
    return;
  }
  for(int n = 0; n < 600; n++){
    gfx_px(b, x0, y0, c);
    if(x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if(e2 >= dy){ err += dy; x0 += sx; }
    if(e2 <= dx){ err += dx; y0 += sy; }
  }
}

/* A triangle has already clipped its y-range to visible scanlines. Its
   spans can use the narrower span writer instead of calling the general
   rectangle clipper for every row. Shares the exact same inclusive pixels
   with the old rectangle path; keep a compile-time reference for A/B. */
#ifndef MX_DS_TRI_SPAN
#define MX_DS_TRI_SPAN 1
#endif
void gfx_tri(u8 *b, int x0, int y0, int x1, int y1, int x2, int y2, u8 c){
  int t;
  if(y1 < y0){ t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
  if(y2 < y0){ t = y0; y0 = y2; y2 = t; t = x0; x0 = x2; x2 = t; }
  if(y2 < y1){ t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
  if(y2 == y0){                                             /* flat: one row */
    int a = x0 < x1 ? x0 : x1, e = x0 > x1 ? x0 : x1;
    if(x2 < a) a = x2;
    if(x2 > e) e = x2;
    #if MX_DS_TRI_SPAN
    hspan(b, a, e, y0, c);
#else
    gfx_rect(b, a, y0, e - a + 1, 1, c);
#endif
    return;
  }
  /* Skip triangle scanlines outside the framebuffer, preserving the exact
     original vertex interpolation at every visible y. */
  int ya = y0 < 0 ? 0 : y0, yb = y2 > 191 ? 191 : y2;
  for(int y = ya; y <= yb; y++){
    int xa = x0 + (x2 - x0) * (y - y0) / (y2 - y0), xb;
    if(y < y1) xb = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
    else xb = y2 == y1 ? x1 : x1 + (x2 - x1) * (y - y1) / (y2 - y1);
    if(xa > xb){ t = xa; xa = xb; xb = t; }
    #if MX_DS_TRI_SPAN
    hspan(b, xa, xb, y, c);
#else
    gfx_rect(b, xa, y, xb - xa + 1, 1, c);
#endif
  }
}

void gfx_tline(u8 *b, int x0, int y0, int x1, int y1, int th, u8 c){
  if(th <= 1){ gfx_line(b, x0, y0, x1, y1, c); return; }
#if MX_DS_OFFSCREEN_LINES
  /* A thick point uses gfx_rect(x-th/2, y-th/2, th, th), which
     extends a little farther right/bottom for odd widths. Include the
     actual stroke width before rejecting its endpoint bounds. */
  int left=th/2, right=th-1-left;
  if((x0<-right && x1<-right) ||
     (x0>=256+left && x1>=256+left) ||
     (y0<-right && y1<-right) ||
     (y0>=192+left && y1>=192+left)) return;
#endif
#if MX_DS_AXIS_LINES
  if(x0==x1||y0==y1){axis_stroke(b,x0,y0,x1,y1,th,c);return;}
#endif
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
  int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy, h = th / 2;
  for(int n = 0; n < 600; n++){
    gfx_rect(b, x0 - h, y0 - h, th, th, c);
    if(x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if(e2 >= dy){ err += dy; x0 += sx; }
    if(e2 <= dx){ err += dx; y0 += sy; }
  }
}

void gfx_dither(u8 *b, int x, int y, int w, int h, u8 c){
  /* Preserve checkerboard phase relative to the original, possibly negative
     origin. Clip first and use direct row writes: removes ~25,000 pixel
     bounds checks from an ordinary full-screen dither on the DS. */
  int y0 = y < 0 ? 0 : y, y1 = y + h, x1 = x + w;
  if(y1 > 192) y1 = 192;
  if(x1 > 256) x1 = 256;
  if(y0 >= y1 || x1 <= 0) return;
  for(int j = y0; j < y1; j++){
    int i = x + ((j ^ x) & 1);
    if(i < 0) i += 2 * ((1 - i) / 2);
    u8 *row = b + j * 256;
    for(; i < x1; i += 2) row[i] = c;
  }
}

/* --------------------------------------------------------------------- font */
#define G(a, b, c, d, e) ((u16)(((a) << 12) | ((b) << 9) | ((c) << 6) | ((d) << 3) | (e)))
/* One canonical glyph list generates both the original bitmap and the
   immutable outlined row masks. Keep the letter/digit/punctuation order. */
#define MX_DS_FONT_GLYPHS(G) \
  G(2,5,7,5,5), G(6,5,6,5,6), G(3,4,4,4,3), G(6,5,5,5,6), G(7,4,6,4,7), G(7,4,6,4,4), G(3,4,5,5,3), \
  G(5,5,7,5,5), G(7,2,2,2,7), G(1,1,1,5,2), G(5,5,6,5,5), G(4,4,4,4,7), G(5,7,7,5,5), G(6,5,5,5,5), \
  G(2,5,5,5,2), G(6,5,6,4,4), G(2,5,5,6,3), G(6,5,6,5,5), G(3,4,2,1,6), G(7,2,2,2,2), G(5,5,5,5,7), \
  G(5,5,5,5,2), G(5,5,7,7,5), G(5,5,2,5,5), G(5,5,2,2,2), G(7,1,2,4,7), G(7,5,5,5,7), G(2,6,2,2,7), \
  G(6,1,2,4,7), G(6,1,2,1,6), G(5,5,7,1,1), G(7,4,6,1,6), G(3,4,7,5,7), G(7,1,2,2,2), G(7,5,7,5,7), \
  G(7,5,7,1,6), G(0,0,0,0,2), G(2,2,2,0,2), G(0,0,7,0,0), G(0,2,0,2,0), G(0,2,7,2,0), G(6,1,2,0,2), \
  G(1,1,2,4,4), G(3,6,2,3,6), G(2,2,0,0,0), G(0,0,0,2,4), G(5,1,2,4,5), G(1,2,4,2,1), G(4,2,1,2,4)
static const u16 FONT[] = { MX_DS_FONT_GLYPHS(G) };
#ifndef MX_DS_FAST_TEXT_OUTLINE
#define MX_DS_FAST_TEXT_OUTLINE 1
#endif
#if MX_DS_FAST_TEXT_OUTLINE
/* Low five bits = covered pixels; high five bits = original fill.
   P/C/N are previous/current/next 3-bit glyph rows. The five original
   outline stamps (left/right/up/down/down-right) produce this union. */
#define MX_OROW(P,C,N) ((u16)(((C)<<6)|((C)<<2)|(C)|((P)<<1)|(P)|((N)<<1)|((C)<<1)))
#define MX_OG(A,B,C,D,E) {MX_OROW(0,0,A),MX_OROW(0,A,B),MX_OROW(A,B,C),MX_OROW(B,C,D),MX_OROW(C,D,E),MX_OROW(D,E,0),MX_OROW(E,0,0)}
static const u16 FONT_OUTLINE[][7]={MX_DS_FONT_GLYPHS(MX_OG)};
#undef MX_OG
#undef MX_OROW
/* The caller guarantees a fully visible 5x7 footprint. Paint the final
   palette index once per covered pixel, retaining transparent background. */
static inline void glyph1_outline(u8 *b,int x,int y,int gi,u8 col,u8 outline){
  u8 *base=b+(y-1)*256+x-1;
  const u16 *rows=FONT_OUTLINE[gi];
  for(int r=0;r<7;r++){
    u8 *d=base+r*256;
    const unsigned p=rows[r];
#define MX_WRITE_GLYPH_PIXEL(X,B) if(p&(B))d[X]=(p&((B)<<5))?col:outline
    MX_WRITE_GLYPH_PIXEL(0,16u);MX_WRITE_GLYPH_PIXEL(1,8u);
    MX_WRITE_GLYPH_PIXEL(2,4u);MX_WRITE_GLYPH_PIXEL(3,2u);
    MX_WRITE_GLYPH_PIXEL(4,1u);
#undef MX_WRITE_GLYPH_PIXEL
  }
}
#endif
#undef MX_DS_FONT_GLYPHS
static int glyph_index(int c){
  if(c >= 'a' && c <= 'z') c -= 32;
  if(c >= 'A' && c <= 'Z') return c - 'A';
  if(c >= '0' && c <= '9') return 26 + c - '0';
  switch(c){
  case '.': return 36; case '!': return 37; case '-': return 38; case ':': return 39; case '+': return 40;
  case '?': return 41; case '/': return 42; case '$': return 43; case '\'': return 44; case ',': return 45;
  case '%': return 46; case '<': return 47; case '>': return 48;
  }
  return -1;
}
int gfx_text_w(const char *s, int sc){ int n = 0; while(*s++) n++; return n ? n * 4 * sc - sc : 0; }
/* Text is the busiest thing on the screens (HUD, popups, buttons, every label drawn with an outline), so it writes pixels itself instead of one gfx_rect
   per font pixel.  At scale 1 a glyph is at most 15 single-pixel writes; at larger scales neighbouring font pixels of a row are merged into one rect. */
static inline void tput(u8 *b, int x, int y, u8 c){ if((unsigned)x < 256u && (unsigned)y < 192u) b[y * 256 + x] = c; }
static void glyph1(u8 *b, int x, int y, u16 g, u8 col){
  if(x >= 0 && y >= 0 && x + 3 <= 256 && y + 5 <= 192){
    u8 *d = &b[y * 256 + x];
    for(int r = 0; r < 5; r++, d += 256){ unsigned bits = (g >> (12 - r * 3)) & 7; if(bits & 4) d[0] = col; if(bits & 2) d[1] = col; if(bits & 1) d[2] = col; }
  } else {
    for(int r = 0; r < 5; r++) for(int k = 0; k < 3; k++) if(g & (1 << (14 - r * 3 - k))) tput(b, x + k, y + r, col);
  }
}
static void glyphN(u8 *b, int x, int y, u16 g, u8 col, int sc){
  for(int r = 0; r < 5; r++){
    unsigned bits = (g >> (12 - r * 3)) & 7;
    for(int k = 0; k < 3; k++){
      if(!(bits & (4 >> k))) continue;
      int run = 1; while(k + run < 3 && (bits & (4 >> (k + run)))) run++;
      gfx_rect(b, x + k * sc, y + r * sc, run * sc, sc, col); k += run - 1;
    }
  }
}
#ifndef MX_DS_TEXT_VIEW_CULL
#define MX_DS_TEXT_VIEW_CULL 1
#endif
void gfx_text(u8 *b, int x, int y, const char *s, u8 col, int sc){
#if MX_DS_TEXT_VIEW_CULL
  const int clip=sc>0&&sc<=8;
  if(clip&&(y<=-5*sc||y>=192))return;
  if(clip)while(*s&&x<=-3*sc){s++;x+=4*sc;}
  for(;*s&&(!clip||x<256);s++,x+=4*sc){
#else
  for(; *s; s++, x += 4 * sc){
#endif
    int gi = glyph_index(*s);
    if(gi < 0) continue;
    if(sc == 1) glyph1(b, x, y, FONT[gi], col); else glyphN(b, x, y, FONT[gi], col, sc);
  }
}
/* the outline: the glyph shifted by (-1,0) (+1,0) (0,-1) (0,+1) (+1,+1) in the outline colour, then the glyph itself.  Done glyph by glyph (the 1 px outline
   never reaches the next glyph's fill, there is a gap of `sc` pixels), which gives exactly the pixels the five-pass version produced. */
void gfx_text_o(u8 *b, int x, int y, const char *s, u8 col, u8 outline, int sc){
#if MX_DS_TEXT_VIEW_CULL
  /* Retain the one-pixel outline on every edge, including the right
     and bottom shadow. Never reorder glyphs that overlap each other. */
  const int clip=sc>0&&sc<=8;
  if(clip&&(y<=-5*sc-1||y>=193))return;
  if(clip)while(*s&&x<=-3*sc-1){s++;x+=4*sc;}
  for(;*s&&(!clip||x<257);s++,x+=4*sc){
#else
  for(; *s; s++, x += 4 * sc){
#endif
    int gi = glyph_index(*s);
    if(gi < 0) continue;
    u16 g = FONT[gi];
    if(sc == 1){
#if MX_DS_FAST_TEXT_OUTLINE
      if(x>=1&&x<=252&&y>=1&&y<=186){
        glyph1_outline(b,x,y,gi,col,outline);
        continue;
      }
#endif
      glyph1(b, x - 1, y, g, outline); glyph1(b, x + 1, y, g, outline); glyph1(b, x, y - 1, g, outline); glyph1(b, x, y + 1, g, outline); glyph1(b, x + 1, y + 1, g, outline);
      glyph1(b, x, y, g, col);
    } else {
      glyphN(b, x - 1, y, g, outline, sc); glyphN(b, x + 1, y, g, outline, sc); glyphN(b, x, y - 1, g, outline, sc); glyphN(b, x, y + 1, g, outline, sc); glyphN(b, x + 1, y + 1, g, outline, sc);
      glyphN(b, x, y, g, col, sc);
    }
  }
}
/* Plain text confined to a caller's HUD column; preserve full names
   when they fit and use a small ellipsis rather than overwrite another field. */
void gfx_text_fit(u8 *b,int x,int y,const char *s,u8 col,int sc,int max_width){
  if(sc<=0||sc>8||max_width<3*sc)return;
  unsigned cap=((unsigned)max_width+(unsigned)sc)/(4u*(unsigned)sc);
  if(cap>64)cap=64;
  unsigned n=0;
  while(n<cap&&s[n])n++;
  if(!s[n]){gfx_text(b,x,y,s,col,sc);return;}
  char label[65];
  unsigned keep=n>3?n-3:0;
  memcpy(label,s,keep);
  for(;keep<n;keep++)label[keep]='.';
  label[n]=0;
  gfx_text(b,x,y,label,col,sc);
}
void gfx_text_c(u8 *b, int cx, int y, const char *s, u8 col, u8 outline, int sc){
  gfx_text_o(b, cx - gfx_text_w(s, sc) / 2, y, s, col, outline, sc);
}
const char *gfx_int(int v){
  static char buf[4][16];
  static int rot;
  char *o = buf[rot = (rot + 1) & 3], tmp[12];
  int n = 0, neg = v < 0, i = 0;
  unsigned u = neg ? (unsigned)(-v) : (unsigned)v;
  do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while(u && n < 11);
  if(neg) o[i++] = '-';
  while(n) o[i++] = tmp[--n];
  o[i] = 0;
  return o;
}

/* -------------------------------------------------------------- palette/tiles */
static u8 tiles[3][MX_NMAT][3][2][16] __attribute__((aligned(4)));      /* [ppc-2][material][damage][variant] */
static u8 walltiles[3][4][16] __attribute__((aligned(4)));
#define BGW 512
#define BGH 208
static u8 bgs[4][BGW * BGH];                /* four byte-shifted copies -> aligned memcpy for any scroll offset */

static void make_palette(void){
  memset(gfx_pal, 0, sizeof gfx_pal);
  for(int i = 0; i < 16; i++) setc(C_SKY0 + i, 60 + i * 9, 128 + i * 6, 228 + i * 1);   /* deep blue -> pale horizon */
  setc(C_CLOUD, 255, 255, 255);  setc(C_CLOUD2, 205, 222, 245);
  setc(C_SUN, 255, 240, 140);    setc(C_SUNHALO, 235, 240, 235);
  setc(C_HILL1, 108, 150, 192);  setc(C_HILL2, 80, 150, 90);  setc(C_HILL3, 150, 200, 215);
  setc(C_GRASS, 90, 190, 60);    setc(C_GRASS2, 55, 140, 45);
  setc(C_SNOW, 244, 249, 255);   setc(C_CITY, 143, 176, 212);  setc(C_CITY2, 205, 228, 246); setc(C_TREE, 63, 158, 74);   setc(C_TREE2, 88, 182, 88);
  setc(C_TREE3, 40, 120, 56);    setc(C_TRUNK, 107, 74, 43);    setc(C_FENCE, 232, 220, 196); setc(C_FENCE2, 150, 130, 98);
  setc(C_FL1, 255, 107, 138);    setc(C_FL2, 255, 210, 63);     setc(C_GRASS3, 130, 210, 100); setc(C_SUN2, 255, 252, 214);
  setc(C_DIRT, 122, 82, 50);     setc(C_DIRT2, 96, 62, 38);
  setc(C_SKIN, 244, 183, 142);   setc(C_SKIN2, 205, 135, 100);  setc(C_SKIN3, 255, 215, 180);
  setc(C_RED, 224, 36, 58);      setc(C_RED2, 160, 20, 40);     setc(C_WHITE, 255, 255, 255);
  setc(C_GOO, 125, 255, 90);     setc(C_GOO2, 70, 190, 50);
  setc(C_HAIR, 74, 45, 26);      setc(C_HAIR2, 40, 24, 14);
  setc(C_SUIT, 74, 85, 104);     setc(C_SUIT2, 48, 56, 72);     setc(C_BLACK, 14, 14, 20);
  setc(C_GOLD, 255, 214, 60);    setc(C_GOLD2, 190, 140, 40);   setc(C_PINK, 255, 126, 176);
  setc(C_FIRE, 255, 170, 40);    setc(C_FIRE2, 255, 90, 20);
  setc(C_SMOKE, 150, 150, 160);  setc(C_SMOKE2, 90, 90, 100);
  setc(C_UIBG, 20, 24, 40);      setc(C_UIHI, 70, 80, 120);     setc(C_UILINE, 130, 150, 200);
  setc(C_STAR, 255, 224, 70);    setc(C_STAR2, 200, 130, 20);
  setc(C_WALL0, 238, 214, 170);  setc(C_WALL1, 200, 225, 205);  setc(C_WALL2, 225, 190, 205);  setc(C_WALL3, 190, 205, 235);
  setc(C_WALLD0, 218, 190, 140); setc(C_WALLD1, 175, 205, 180); setc(C_WALLD2, 205, 165, 185); setc(C_WALLD3, 165, 180, 215);
  setc(C_SHADOW, 40, 60, 40);    setc(C_GRAY, 160, 160, 170);   setc(C_DARK, 30, 30, 40);
  for(int m = 1; m < MX_NMAT; m++){
    const uint8_t *c = mx_material_rgb(m);
    int r = c[0], g = c[1], b = c[2], p = MATPAL(m);
    setc(p + SH_HI,   r * 5 / 4 + 20, g * 5 / 4 + 20, b * 5 / 4 + 20);
    setc(p + SH_BASE, r, g, b);
    setc(p + SH_LO,   r * 7 / 10, g * 7 / 10, b * 7 / 10);
    setc(p + SH_CRACK, r * 3 / 10, g * 3 / 10, b * 3 / 10);
    setc(p + SH_DARK, r * 8 / 10, g * 8 / 10, b * 8 / 10);
  }
  /* Story inks occupy 123..158 between scenery and both character atlases.
     Keep this order in sync with the FILM_ inks in intro.c. */
  static const u8 story[][3]={
    {25,19,41},{37,32,62},{57,39,69}, /* INK NIGHT PLUM */
    {83,64,102},{129,90,118},{190,119,138}, /* IRIS HEATHER MAUVE */
    {113,38,66},{188,55,82},{236,82,114}, /* WINE CHERRY ROSE */
    {255,145,165},{255,188,149},{255,136,94}, /* PETAL PEACH CANTALOUPE */
    {255,182,87},{255,220,132},{255,242,206}, /* AMBER YELLOW PAPER */
    {107,57,69},{154,80,80},{193,110,96}, /* BROWN SEPIA BRICK */
    {225,152,120},{255,190,145},{255,222,192}, /* TAN SKIN LIGHT */
    {255,237,208},{52,50,77},{65,71,106}, /* PALE DUSK BLUE */
    {85,101,138},{150,154,193},{197,219,228}, /* AZURE MIST ICE */
    {25,48,63},{33,80,100},{44,120,123}, /* PINE TEAL JADE */
    {68,151,137},{135,203,179},{182,235,206}, /* LEAF MINT FOAM */
    {103,67,99},{169,119,163},{236,57,60}, /* SMOKE LILAC RED */
  };
  for(unsigned i=0;i<sizeof story/sizeof story[0];i++)setc(C_SUN2+1+i,story[i][0],story[i][1],story[i][2]);
  for(int k = 0; k < MS_NPAL; k++) setc(C_MAN0 + k, MS_PAL[k][0], MS_PAL[k][1], MS_PAL[k][2]);   /* the man's own colours */
  gfx_man_rim_palette();
  setc(MATPAL(MX_GLASS) + SH_CRACK, 235, 250, 255);         /* glass cracks show white */
  setc(MATPAL(MX_TNT) + SH_HI, 250, 235, 180);              /* TNT's cream label stripe */
}

static void make_tiles(void){
  for(int n = 2; n <= 4; n++)
  for(int m = 1; m < MX_NMAT; m++) for(int d = 0; d < 3; d++) for(int var = 0; var < 2; var++){
    u8 *t = tiles[n - 2][m][d][var];
    int p = MATPAL(m);
    for(int y = 0; y < n; y++) for(int x = 0; x < n; x++){
      int c = SH_BASE;
      if(y == 0) c = SH_HI; else if(y == n - 1) c = SH_LO;
      if(n >= 3 && x == n - 1 && y > 0) c = SH_LO;
      switch(m){
      case MX_WOOD:  if(n >= 3 && y > 0 && y < n - 1 && ((x + y * 2 + var) & 3) == 0) c = SH_LO; break;
      case MX_BRICK: if(n >= 3 && y < n - 1 && x == (var ? 1 : n - 2)) c = SH_LO;
                     if(y == n - 1) c = SH_LO;
                     break;
      case MX_STONE: if(((x * 7 + y * 13 + var * 5) % 5) == 0) c = SH_LO;
                     if(x == 0 && y == 1 && n >= 3) c = SH_HI;
                     break;
      case MX_GLASS: c = SH_BASE; if(x == y || (n >= 4 && x == y + 1 && y == 0)) c = SH_HI;
                     if(n >= 3 && (x == n - 1 || y == n - 1)) c = SH_LO;
                     break;
      case MX_TNT:   if(y == n / 2 && n >= 3) c = SH_HI; break;
      case MX_STEEL: if(n >= 3 && x == n - 2 && y == 1) c = SH_HI; if(n >= 3 && x == 1 && y == n - 2) c = SH_HI; break;
      case MX_RUBBER: c = SH_BASE;                                   /* glossy, rounded: bright blob, dark rim */
                      if(n >= 3 && x == 1 && y == 1) c = SH_HI;
                      if(n == 2 && x == 0 && y == 0) c = SH_HI;
                      if(n >= 3 && (x == n - 1 || y == n - 1)) c = SH_LO;
                      break;
      case MX_SAND:  c = SH_BASE;                                    /* speckled grains, no bevel */
                      if(((x * 5 + y * 11 + var * 3) % 4) == 0) c = SH_HI;
                      else if(((x * 3 + y * 7 + var * 5) % 5) == 0) c = SH_LO;
                      break;
      }
      if(d == 1 && ((x + y * 3 + var) % 7) == 2) c = SH_CRACK;
      if(d == 2){
        if(c != SH_CRACK) c = (c == SH_HI ? SH_BASE : SH_DARK);
        if(((x + y * 2 + var) % 3) == 1) c = SH_CRACK;
      }
      t[y * n + x] = (u8)(p + c);
    }
  }
  for(int n = 2; n <= 4; n++) for(int w = 0; w < 4; w++)
    for(int y = 0; y < n; y++) for(int x = 0; x < n; x++)
      walltiles[n - 2][w][y * n + x] = (x == n - 1 && y == n - 1 && n >= 3) || (n == 2 && x == 0 && y == 0) ? (u8)(C_WALLD0 + w) : (u8)(C_WALL0 + w);
}

static int tri(int x, int p){ x %= p; if(x < 0) x += p; return x < p / 2 ? x : p - x; }

static void make_bg(void){
  u8 *bg = bgs[0];
  for(int y = 0; y < BGH; y++){
    int yy = y > 191 ? 191 : y, band = yy / 12, r = yy % 12;
    for(int x = 0; x < BGW; x++){
      int c = C_SKY0 + band;
      if(r >= 9 && band < 15 && ((x + y) & 1) == (r & 1)) c++;          /* dithered band blend */
      bg[y * BGW + x] = (u8)c;
    }
  }
  /* sun with a dithered halo */
  for(int y = 0; y < 100; y++) for(int x = 300; x < 460; x++){
    int dx = x - 380, dy = y - 42, d2 = dx * dx + dy * dy;
    if(d2 < 15 * 15) bg[y * BGW + x] = C_SUN;
    else if(d2 < 26 * 26 && ((x + y) & 1)) bg[y * BGW + x] = C_SUNHALO;
  }
  /* clouds */
  static const short CL[][3] = { {50, 34, 1}, {170, 62, 0}, {290, 24, 1}, {430, 70, 0}, {500, 30, 1}, {110, 96, 0} };
  for(unsigned i = 0; i < sizeof CL / sizeof CL[0]; i++){
    int x = CL[i][0], y = CL[i][1], s = CL[i][2] ? 14 : 10;
    for(int j = -s / 2; j <= s / 2; j++) for(int k = -s * 2; k <= s * 2; k++){
      int a = k * k * 4 / (s * s * 16) + j * j * 4 / (s * s);
      int a2 = (k - s) * (k - s) * 4 / (s * s * 12) + (j + 2) * (j + 2) * 4 / (s * s);
      int a3 = (k + s) * (k + s) * 4 / (s * s * 12) + (j + 2) * (j + 2) * 4 / (s * s);
      if(a <= 1 || a2 <= 1 || a3 <= 1){
        int px = x + k, py = y + j;
        if(px >= 0 && px < BGW && py >= 0 && py < BGH) bg[py * BGW + px] = (u8)(j > s / 4 ? C_CLOUD2 : C_CLOUD);
      }
    }
  }
  /* far mountains with snow caps */
  for(int x = 0; x < BGW; x++){
    int h1 = 126 - (tri(x, 150) * 3 / 5 + tri(x + 40, 53) / 3);
    for(int y = h1; y < BGH; y++) bg[y * BGW + x] = (u8)(y == h1 ? C_HILL3 : C_HILL1);
    if(h1 < 92){ int cap = 3 + tri(x, 12) / 2 + (92 - h1) / 3; for(int y = h1; y < h1 + cap; y++) bg[y * BGW + x] = C_SNOW; }   /* snow: a jagged cap on the high peaks */
  }
  /* aerial haze: the foot of the mountains fades toward the sky (ordered dither, denser lower down) */
  for(int x = 0; x < BGW; x++) for(int y = 96; y < 134 && y < BGH; y++){
    static const u8 bay[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    if((bg[y * BGW + x] == C_HILL1 || bg[y * BGW + x] == C_HILL3) && (y - 96) * 16 / 38 > bay[(y & 3) * 4 + (x & 3)]) bg[y * BGW + x] = C_CITY2;
  }
  /* a distant city between the mountains and the hills */
  for(int x = 0; x < BGW; x += 13){
    int hh = 14 + ((x * 29 + (x >> 3) * 7) % 30), top = 132 - hh;
    for(int y = top; y < BGH; y++) for(int i = 0; i < 10 && x + i < BGW; i++) bg[y * BGW + x + i] = C_CITY;
    for(int y = top + 3; y < 128; y += 4) for(int i = 2; i < 9; i += 3) if((x + y + i) % 5) bg[y * BGW + x + i] = C_CITY2;
  }
  /* rolling hills with trees */
  for(int x = 0; x < BGW; x++){
    int h2 = 148 - (tri(x + 90, 110) / 2 + tri(x, 37) / 3);
    for(int y = h2; y < BGH; y++) bg[y * BGW + x] = (u8)(y == h2 ? C_GRASS3 : ((y + x / 3) % 9 == 0 ? C_GRASS2 : C_GRASS));
  }
  for(int x = 18; x < BGW - 10; x += 41 + ((x * 13) % 23)){
    int h2 = 148 - (tri(x + 90, 110) / 2 + tri(x, 37) / 3), r = 5 + (x % 3);
    for(int y = h2 - 4; y < h2 + 1; y++) bg[y * BGW + x] = C_TRUNK, bg[y * BGW + x + 1] = C_TRUNK;
    for(int j = -r; j <= r; j++) for(int i = -r - 2; i <= r + 2; i++){
      int cx = x, cy = h2 - 5 - r;
      int d = (i * i) * 3 / 4 + j * j;
      if(d <= r * r){ int px = cx + i, py = cy + j; if(px >= 0 && px < BGW && py >= 0) bg[py * BGW + px] = (u8)(j > r / 3 ? C_TREE3 : (i + j < 0 ? C_TREE2 : C_TREE)); }
    }
  }
  /* shifted copies: bgs[c][i] = bg[i + c] */
  for(int c = 1; c < 4; c++) memcpy(bgs[c], bg + c, BGW * BGH - c);
}

#ifndef MX_DS_LANDLORD_CACHE
#define MX_DS_LANDLORD_CACHE 1
#endif
#if MX_DS_LANDLORD_CACHE
static void make_landlords(u8 *scratch);
#endif

void gfx_init(void){
  make_palette();
  make_tiles();
#if MX_DS_LANDLORD_CACHE
  make_landlords(bgs[0]); /* reuse the backdrop before make_bg fills it */
#endif
  make_bg();
}

/* ---------------------------------------------------------------------- scene */
static void gfx_bg_rows(const View *v, int parallax, int start, int rows){
  int xoff = 0, roff = 0;
  if(parallax){
    xoff = gfx_clamp(v->cx >> 1, 0, BGW - 256 - 4);
    roff = gfx_clamp(v->cy >> 2, 0, BGH - 192);
  }
  const u8 *src = bgs[xoff & 3] + (xoff & ~3);
  for(int y = start; y < rows; y++) ds_copy_pixels(&v->buf[y * 256], src + (y + roff) * BGW, 256);
}

void gfx_bg(const View *v, int parallax){
  gfx_bg_rows(v,parallax,0,192);
}

#ifndef MX_DS_BG_SKY_ROWS
#define MX_DS_BG_SKY_ROWS 1
#endif
#ifndef MX_DS_BACKDROP_CLIP
#define MX_DS_BACKDROP_CLIP 1
#endif
void gfx_sky_window(const View *v,int parallax,int lo,int hi){
#if !MX_DS_BACKDROP_CLIP
  lo=0;hi=192;
#endif
#if MX_DS_BG_SKY_ROWS
  /* gfx_ground fills every row from the horizon down before any props. */
  gfx_bg_rows(v,parallax,lo,gfx_clamp(MX_ROWS*v->ppc-v->cy,0,hi));
#else
  gfx_bg_rows(v,parallax,lo,hi);
#endif
}

#ifndef MX_DS_GROUND_CLIP
#define MX_DS_GROUND_CLIP 1
#endif
void gfx_ground_window(const View *v,int lo,int hi){
#if !MX_DS_BACKDROP_CLIP
  lo=0;hi=192;
#endif
  int gy = MX_ROWS * v->ppc - v->cy;
  if(gy >= 192) return;
  gfx_rect(v->buf, 0, gy, 256, 2, C_GRASS);
  gfx_rect(v->buf, 0, gy + 2, 256, 2, C_GRASS2);
  static u8 rowtpl[2][16][256]; static int rowtpl_ok;                 /* the dirt rows only depend on (y - gy) & 4 and (y * 37) & 15: built once, then one memcpy per row */
  /* Only skip row copies. The fence and flowers may extend above the
     visible ground into the playfield, even when all dirt is covered. */
  int start=gy+4<lo?lo:gy+4;
  if(start<hi && !rowtpl_ok){
    for(int b = 0; b < 2; b++) for(int o = 0; o < 16; o++){ memset(rowtpl[b][o], b ? C_DIRT2 : C_DIRT, 256); for(int x = o; x < 256; x += 23) rowtpl[b][o][x] = C_DIRT2; }   /* pebbles */
    rowtpl_ok = 1;
  }
  for(int y=start;y<hi;y++) ds_copy_pixels(&v->buf[y * 256], rowtpl[((y - gy) & 4) ? 1 : 0][(y * 37) & 15], 256);
  /* Grass and flowers are strictly above the horizon. If it is at
     or above the first visible row, all 256 hash probes are invisible. */
#if MX_DS_GROUND_CLIP
  if(gy>0)
#endif
  for(int x = 0; x < 256; x++){
    int wx = x + v->cx, hsh = (wx * 2654435761u) >> 28;
    if(hsh < 5) gfx_px(v->buf, x, gy - 1 - (hsh & 1), hsh & 1 ? C_GRASS : C_GRASS2);
    if(hsh == 15 && (wx % 7) == 3) gfx_px(v->buf, x, gy - 2, (wx / 7) & 1 ? C_FL1 : C_FL2);
  }
  /* the fence (cells 37..70) */
  int ppc = v->ppc, fx0 = 37 * ppc - v->cx, fx1 = 70 * ppc - v->cx;
  if(fx1 > 0 && fx0 < 256 && gy > 6){
    int ph = ppc * 5 / 2, step = ppc * 9 / 4 + 1;
    gfx_rect(v->buf, fx0, gy - ppc * 7 / 4, fx1 - fx0, ppc / 2 + 1, C_FENCE);
    gfx_rect(v->buf, fx0, gy - ppc * 3 / 4, fx1 - fx0, ppc / 2 + 1, C_FENCE);
    int first=fx0;
#if MX_DS_GROUND_CLIP
    /* Skip only posts whose fill AND one-pixel shadow are wholly left
       of the screen. Preserve the world's original post spacing. */
    if(first+ppc<0)first+=((-ppc-first+step-1)/step)*step;
    for(int px=first;px<fx1&&px<256;px+=step){
#else
    for(int px=first;px<fx1;px+=step){
#endif
      gfx_rect(v->buf, px, gy - ph, ppc, ph, C_FENCE);
      gfx_rect(v->buf, px + ppc, gy - ph, 1, ph, C_FENCE2);
    }
  }
}

/* Common DS tile rows have two or four bytes. Bypass the variable-width
   per-pixel loop for the un-clipped majority of tiles; leave edge clipping
   unchanged. Can disable with -DMX_DS_FAST_TILES=0 for A/B testing. */
#ifndef MX_DS_FAST_TILES
#define MX_DS_FAST_TILES 1
#endif
static inline void opaque_row(u8 *d,const u8 *t,int n){
#if MX_DS_FAST_TILES
  if(n==4){d[0]=t[0];d[1]=t[1];d[2]=t[2];d[3]=t[3];return;}
  if(n==2){d[0]=t[0];d[1]=t[1];return;}
#endif
  for(int i=0;i<n;i++)d[i]=t[i];
}
#ifndef MX_DS_TILE_DIRECT
#define MX_DS_TILE_DIRECT 1
/* Direct copies of native 4x4 and overview 2x2 material tiles. The edge
   clipping path is untouched; A/B against the prior row helper with =0. */
#endif
#ifndef MX_DS_CLIPPED_TILE_ROWS
#define MX_DS_CLIPPED_TILE_ROWS 1
#endif
/* Called only for partly visible opaque tiles. Clip the source rectangle
   before copying; no out-of-frame pointers or individual pixel checks. */
static inline void clipped_tile(const View *v,const u8 *t,int n,int px,int py){
#if MX_DS_CLIPPED_TILE_ROWS
  const int l=px<0?-px:0,r=px+n>256?256-px:n;
  const int a=py<0?-py:0,z=py+n>192?192-py:n;
  if(l>=r||a>=z)return;
  for(int j=a;j<z;j++){
    u8 *d=v->buf+(py+j)*256+(px+l);
    opaque_row(d,t+j*n+l,r-l);
  }
#else
  for(int j=0;j<n;j++)for(int i=0;i<n;i++)gfx_px(v->buf,px+i,py+j,t[j*n+i]);
#endif
}
const u8 *gfx_tile_ink(int ppc,int mat,int dmg,int var){
  return tiles[ppc-2][mat][dmg][var&1];
}
static inline void stamp_tile(const View *v,const u8 *t,int n,int px,int py){
  if((unsigned)px<=(unsigned)(256-n) && (unsigned)py<=(unsigned)(192-n)){
    u8 *d=&v->buf[py*256+px];
#if MX_DS_TILE_DIRECT && MX_DS_FAST_TILES
    if(n==4){mx_ds_copy4(d,t);return;}
    if(n==2){mx_ds_copy2(d,t);return;}
#endif
    for(int j=0;j<n;j++,d+=256,t+=n)opaque_row(d,t,n);
  }else if(px+n>0 && py+n>0 && px<256 && py<192){
    clipped_tile(v,t,n,px,py);
  }
}
void gfx_tile(const View *v, int mat, int dmg, int var, int px, int py){
  stamp_tile(v,gfx_tile_ink(v->ppc,mat,dmg,var),v->ppc,px,py);
}
void gfx_sway_tiles(const View *v,const MxWorld *w,const GfxSwayTile *list,int count){
  const int n=v->ppc;
  for(int j=0;j<count;j++){
    const GfxSwayTile *t=list+j;
    int i=t->cell;
    stamp_tile(v,t->ink,n,t->x+((w->ox[i]*n)>>12),t->y+((w->oy[i]*n)>>12));
  }
}

void gfx_wall(const View *v, int pal, int px, int py){
  int n = v->ppc;
  if(px + n <= 0 || py + n <= 0 || px >= 256 || py >= 192) return;
  const u8 *t = walltiles[n - 2][pal & 3];
  if(px >= 0 && py >= 0 && px + n <= 256 && py + n <= 192){        /* the usual case: wholly on screen, copy rows without a bounds test per pixel */
    u8 *d = &v->buf[py * 256 + px];
#ifndef MX_DS_FAST_WALL
#define MX_DS_FAST_WALL 1
#endif
#if MX_DS_FAST_WALL
    if(n==4){mx_ds_copy4(d,t);return;}
    if(n==2){mx_ds_copy2(d,t);return;}
#endif
    for(int j=0;j<n;j++,d+=256,t+=n)opaque_row(d,t,n);
    return;
  }
  clipped_tile(v,t,n,px,py);
}

/* -------------------------------------------------------------------- sprites */
#define S(n) (((n) * ppc) / 8)            /* eighths of a cell -> pixels */
#define SM(n) (S(n) < 1 ? 1 : S(n))

/* The man: pixel-art frames generated from the HTML prototype's own drawing (tools/gen_manspr.py -> art/manspr.h).
   Frames are authored at 4 px per cell; other zooms scale them with nearest-neighbour stepping.
   Jiggle: the belly and rear blobs of the frame are pushed around by the core's spring state (inverse-mapped with a
   quadratic falloff), and a hard hit squashes the whole figure along the impact. */
#ifndef MX_DS_MAN_VOLUME
#define MX_DS_MAN_VOLUME 1
#endif
/* Leave all silhouettes and hard outline ink unchanged; the interior edge
   beside the far-side outline receives a cool shadow, including when rotated
   and on Wolfman profiles. No second sprite pass or sprite-sized scratch. */
static inline u8 man_ink(const MsFrame *fr,int sx,int sy,int face,u8 c){
#if MX_DS_MAN_VOLUME
  if(c>1 && c<=C_MAN_RIM_COUNT){
    int nx=sx+(face>0?1:-1);
    if((unsigned)nx>=(unsigned)fr->w || fr->px[sy*fr->w+nx]<=1)
      return (u8)(C_MAN_RIM0+c-1);
  }
#else
  (void)fr;(void)sx;(void)sy;(void)face;
#endif
  return (u8)(C_MAN0+c-1);
}
#define JM 9                                    /* margin (px) the jiggle may spill outside the frame */
#ifndef MX_DS_SPRITE_SCAN_CLIP
#define MX_DS_SPRITE_SCAN_CLIP 1
#endif
static void blit_frame(u8 *b, const MsFrame *fr, int x, int y, int ppc, int f, int rows, const ManJig *jg){
  int w = fr->w, h = rows > 0 && rows < fr->h ? rows : fr->h;
  int dw = w * ppc / 4, dh = h * ppc / 4;
  if(dw < 1 || dh < 1) return;
  int ax = (f > 0 ? fr->ax : w - 1 - fr->ax) * ppc / 4, ay = (rows > 0 ? 0 : fr->ay) * ppc / 4;   /* a cropped frame is anchored at its top */
  int x0 = x - ax, y0 = y - ay;
  int live = jg && (jg->bx | jg->by | jg->rx | jg->ry | jg->sx | jg->sy) && rows <= 0;
  int m = live ? JM : 0;
  if(x0 - m >= 256 || y0 - m >= 192 || x0 + dw + m <= 0 || y0 + dh + m <= 0) return;
  if(!live){
#ifndef MX_DS_FAST_MAN
#define MX_DS_FAST_MAN 1
#endif
#if MX_DS_FAST_MAN
    /* The source transform is constant across each row. Clip once, not per
       pixel, and avoid per-pixel division in the common native 4px scale. */
    int lo=x0<0?-x0:0,hi=x0+dw>256?256-x0:dw;
    int ylo=y0<0?-y0:0,yhi=y0+dh>192?192-y0:dh;
    if(lo<hi&&ylo<yhi){
#if MX_DS_SPRITE_SCAN_CLIP
      /* Sample exactly floor(i*4/ppc) for each visible pixel, using a
         quotient/remainder step rather than a division inside the row. */
      const int first=lo*4/ppc,phase=lo*4%ppc,step=4/ppc,tail=4%ppc;
#endif
      for(int j=ylo;j<yhi;j++){
#if MX_DS_SPRITE_SCAN_CLIP
        const int sy=ppc==4?j:j*4/ppc;
        const u8 *row=fr->px+sy*w;
#else
        const u8 *row=fr->px+(j*4/ppc)*w;
#endif
        u8 *d=b+(y0+j)*256;
        if(ppc==4){
          if(f>0){
            for(int i=lo;i<hi;i++){u8 c=row[i];if(c)d[x0+i]=man_ink(fr,i,j,f,c);}
          }else{
            for(int i=lo;i<hi;i++){int sx=w-1-i;u8 c=row[sx];if(c)d[x0+i]=man_ink(fr,sx,j,f,c);}
          }
        }else{
#if MX_DS_SPRITE_SCAN_CLIP
          int sx=first,rem=phase;
          for(int i=lo;i<hi;i++){
            const int src=f>0?sx:w-1-sx;
            const u8 c=row[src];
            if(c)d[x0+i]=man_ink(fr,src,sy,f,c);
            sx+=step;rem+=tail;
            if(rem>=ppc){rem-=ppc;sx++;}
          }
#else
          for(int i=lo;i<hi;i++){
            int sx=i*4/ppc;
            u8 c=row[f>0?sx:w-1-sx];
            if(c)d[x0+i]=man_ink(fr,f>0?sx:w-1-sx,j*4/ppc,f,c);
          }
#endif
        }
      }
    }
#else
    for(int j = 0; j < dh; j++){
      int py = y0 + j;
      if((unsigned)py >= 192u) continue;
      const u8 *row = fr->px + (j * 4 / ppc) * w;
      u8 *d = &b[py * 256];
      for(int i = 0; i < dw; i++){
        int px = x0 + i;
        if((unsigned)px >= 256u) continue;
        int sx = i * 4 / ppc;
        u8 c = row[f > 0 ? sx : w - 1 - sx];
        if(c) d[px] = man_ink(fr,f>0?sx:w-1-sx,j*4/ppc,f,c);
      }
    }
#endif
    return;
  }
  /* jiggling path: per-column / per-row source maps (with squash about the anchor), then a displacement field */
  static short cm[2 * JM + 160], rm[2 * JM + 160];
  int nw = dw + 2 * m, nh = dh + 2 * m;
  if(nw > (int)(sizeof cm / sizeof *cm) || nh > (int)(sizeof rm / sizeof *rm)) return;
  int ss = jg->sx ? 256 + jg->sx : 256, st = jg->sy ? 256 + jg->sy : 256;
  for(int i = 0; i < nw; i++){
    int u = ss==256?i-m:(i - m - ax) * 256 / ss + ax;                          /* dest column -> unsquashed dest column */
    cm[i] = (short)((u < 0 || u >= dw) ? -1 : (f > 0 ? u * 4 / ppc : w - 1 - u * 4 / ppc));
  }
  for(int j = 0; j < nh; j++){
    int u = st==256?j-m:(j - m - ay) * 256 / st + ay;
    rm[j] = (short)((u < 0 || u >= dh) ? -1 : u * 4 / ppc);
  }
  int bcx = (f > 0 ? fr->bcx : w - 1 - fr->bcx) * ppc / 4, bcy = fr->bcy * ppc / 4, br = fr->brad * ppc / 4; if(br < 2) br = 2;
  int rcx = (f > 0 ? fr->rcx : w - 1 - fr->rcx) * ppc / 4, rcy = fr->rcy * ppc / 4, rr = fr->rrad * ppc / 4; if(rr < 2) rr = 2;
  int binv = 65536 / (br * br), rinv = 65536 / (rr * rr), b2 = br * br, r2 = rr * rr;
#if MX_DS_SPRITE_SCAN_CLIP
  /* Only destination pixels are clipped. Keep the COMPLETE source maps:
     displacement can pull a visible destination from outside this clip. */
  const int bx0=x0-m,by0=y0-m;
  const int left=bx0<0?-bx0:0,right=bx0+nw>256?256-bx0:nw;
  const int top=by0<0?-by0:0,bottom=by0+nh>192?192-by0:nh;
  for(int j=top;j<bottom;j++){
    const int py=by0+j,dyb=j-m-bcy,dyr=j-m-rcy;
    const int dyb2=dyb*dyb,dyr2=dyr*dyr;
    const int bend_b=(jg->bx||jg->by)&&dyb2<b2;
    const int bend_r=(jg->rx||jg->ry)&&dyr2<r2;
    u8 *d=&b[py*256];
    /* Outside both local displacement disks, the row is just the
       precomputed squash map. Retain transparency and palette handling. */
    if(!bend_b&&!bend_r){
      const int sy=rm[j];
      if(sy<0)continue;
      const u8 *row=fr->px+sy*w;
      for(int i=left;i<right;i++){
        const int sx=cm[i];
        if(sx<0)continue;
        const u8 c=row[sx];
        if(c)d[bx0+i]=man_ink(fr,sx,sy,f,c);
      }
      continue;
    }
    for(int i=left;i<right;i++){
      const int px=bx0+i,dxb=i-m-bcx,dxr=i-m-rcx;
      int ox=0,oy=0;
      if(bend_b){
        int d2=dxb*dxb+dyb2;
        if(d2<b2){int wgt=256-((d2*binv)>>8);ox+=(jg->bx*wgt)>>8;oy+=(jg->by*wgt)>>8;}
      }
      if(bend_r){
        int d2=dxr*dxr+dyr2;
        if(d2<r2){int wgt=256-((d2*rinv)>>8);ox+=(jg->rx*wgt)>>8;oy+=(jg->ry*wgt)>>8;}
      }
#else
  for(int j = 0; j < nh; j++){
    int py = y0 - m + j;
    if((unsigned)py >= 192u) continue;
    int dyb = j - m - bcy, dyr = j - m - rcy;
    u8 *d = &b[py * 256];
    for(int i = 0; i < nw; i++){
      int px = x0 - m + i;
      if((unsigned)px >= 256u) continue;
      int dxb = i - m - bcx, dxr = i - m - rcx, ox = 0, oy = 0;
      int d2 = dxb * dxb + dyb * dyb;
      if(d2 < b2){ int wgt = 256 - ((d2 * binv) >> 8); ox += (jg->bx * wgt) >> 8; oy += (jg->by * wgt) >> 8; }
      d2 = dxr * dxr + dyr * dyr;
      if(d2 < r2){ int wgt = 256 - ((d2 * rinv) >> 8); ox += (jg->rx * wgt) >> 8; oy += (jg->ry * wgt) >> 8; }
#endif
      int si = i - ox, sj = j - oy;
      if(si < 0 || sj < 0 || si >= nw || sj >= nh) continue;
      int sx = cm[si], sy = rm[sj];
      if(sx < 0 || sy < 0) continue;
      u8 c = fr->px[sy * w + sx];
      if(c) d[px] = man_ink(fr,sx,sy,f,c);
    }
  }
}

/* The same frame turned about its anchor by an angle (sn, cs = sin / cos in 1/4096), nearest-neighbour inverse mapping.  This is what the browser's
   ctx.rotate(m.ang) does to the flying man.  The jiggle is applied in screen space (blob centres are rotated with the figure, offsets are not), as
   are the hit squash and the order: displace, un-squash, un-rotate, sample. */
static void blit_frame_rot(u8 *b, const MsFrame *fr, int x, int y, int ppc, int f, const ManJig *jg, int sn, int cs){
  int w = fr->w, h = fr->h;
  int ax = (f > 0 ? fr->ax : w - 1 - fr->ax) * ppc / 4, ay = fr->ay * ppc / 4;      /* anchor, in dest px from the frame's top left */
  int dw = w * ppc / 4, dh = h * ppc / 4;
  if(dw < 1 || dh < 1) return;
  int r = 0;                                                                         /* farthest corner from the anchor = radius of the turned box */
  { int cx[2] = { ax, dw - ax }, cy[2] = { ay, dh - ay };
    for(int i = 0; i < 2; i++) for(int j = 0; j < 2; j++){ int d2 = cx[i] * cx[i] + cy[j] * cy[j]; if(d2 > r) r = d2; } }
  int rad = 1; while(rad * rad < r) rad++;
  rad += JM;
  if(x + rad < 0 || x - rad >= 256 || y + rad < 0 || y - rad >= 192) return;
  int ss = jg && jg->sx ? 256 + jg->sx : 256, st = jg && jg->sy ? 256 + jg->sy : 256;
  int jl = jg && (jg->bx | jg->by | jg->rx | jg->ry);
  int br = fr->brad * ppc / 4, rr = fr->rrad * ppc / 4; if(br < 2) br = 2; if(rr < 2) rr = 2;
  /* blob centres in screen space relative to the anchor (rotated with the figure) */
  int bdx = ((f > 0 ? fr->bcx : w - 1 - fr->bcx) * ppc / 4) - ax, bdy = fr->bcy * ppc / 4 - ay;
  int rdx = ((f > 0 ? fr->rcx : w - 1 - fr->rcx) * ppc / 4) - ax, rdy = fr->rcy * ppc / 4 - ay;
  int bcx = (bdx * cs - bdy * sn) >> 12, bcy = (bdx * sn + bdy * cs) >> 12;
  int rcx = (rdx * cs - rdy * sn) >> 12, rcy = (rdx * sn + rdy * cs) >> 12;
  int binv = 65536 / (br * br), rinv = 65536 / (rr * rr), b2 = br * br, r2 = rr * rr;
  int inv = 16384 / ppc;                                                             /* dest px -> source px: * 4 / ppc as a multiply (scaled 4096) */
  /* Clip the rotation's candidate square just ONCE instead of testing
     the exact same screen bounds for tens of thousands of pixels. */
#ifndef MX_DS_CLIP_ROT
#define MX_DS_CLIP_ROT 1
#endif
#if MX_DS_CLIP_ROT
  int row0=-rad,row1=rad,col0=-rad,col1=rad;
  if(row0 < -y) row0=-y;
  if(row1 > 191-y) row1=191-y;
  if(col0 < -x) col0=-x;
  if(col1 > 255-x) col1=255-x;
#else
  int row0=-rad,row1=rad,col0=-rad,col1=rad;
#endif
#ifndef MX_DS_ROT_TIGHT_BOUNDS
#define MX_DS_ROT_TIGHT_BOUNDS 1
#endif
#if MX_DS_ROT_TIGHT_BOUNDS
  /* Bound the accepted inverse sample coordinates, allowing for the
     entire local displacement field and signed squash rounding. */
  int padx=jl?mx_rot_abs(jg->bx)+mx_rot_abs(jg->rx):0;
  int pady=jl?mx_rot_abs(jg->by)+mx_rot_abs(jg->ry):0;
  mx_ds_rot_bounds(w,h,ax,ay,inv,sn,cs,ss,st,padx,pady,
                   &col0,&col1,&row0,&row1);
#endif
#ifndef MX_DS_ROT_INCREMENTAL
#define MX_DS_ROT_INCREMENTAL 1
#endif
  for(int j=row0;j<=row1;j++){
    int py=y+j;
#if !MX_DS_CLIP_ROT
    if((unsigned)py>=192u)continue;
#endif
    u8 *d=&b[py*256];
#if MX_DS_ROT_INCREMENTAL
    /* With no live jiggle/squash, inverse rotation is affine.
       Advance numerators by (cs,-sn) per pixel, then perform the same
       signed >>12 and source rounding as the original computation.
       This is exact even for negative angles and offscreen clipping;
       deformed poses retain the reference renderer unchanged. */
    if(!jl && ss==256 && st==256){
      int numer_u=col0*cs+j*sn, numer_v=j*cs-col0*sn;
      for(int i=col0;i<=col1;i++,numer_u+=cs,numer_v-=sn){
#if !MX_DS_CLIP_ROT
        /* Honor the legacy unclipped reference mode, too. */
        if((unsigned)(x+i)>=256u)continue;
#endif
        int u=(numer_u>>12)+ax, v=(numer_v>>12)+ay;
        if(u<0 || v<0)continue;
        int sx=(u*inv)>>12,sy=(v*inv)>>12;
        if(sx>=w||sy>=h)continue;
        u8 c=fr->px[sy*w+(f>0?sx:w-1-sx)];
        if(c)d[x+i]=man_ink(fr,f>0?sx:w-1-sx,sy,f,c);
      }
      continue;
    }
#endif
#if MX_DS_ROT_INCREMENTAL
    /* Deformation is local to two disks. For every row outside either
       disk (or with zero displacement for that disk), skip its per-pixel
       distance and weight work. The row's unmodified squash is constant. */
    const int eyb=j-bcy,eyr=j-rcy;
    const int dyb2=eyb*eyb,dyr2=eyr*eyr;
    const int bend_b=jl&&(jg->bx||jg->by)&&dyb2<b2;
    const int bend_r=jl&&(jg->rx||jg->ry)&&dyr2<r2;
    const int row_dy=st==256?j:j*256/st;
#endif
    for(int i=col0;i<=col1;i++){
      int px=x+i;
#if !MX_DS_CLIP_ROT
      if((unsigned)px>=256u)continue;
#endif
      int dx=i,dy=j;
#if MX_DS_ROT_INCREMENTAL
      if(bend_b){
        int ex=i-bcx,d2=ex*ex+dyb2;
        if(d2<b2){int wg=256-((d2*binv)>>8);dx-=(jg->bx*wg)>>8;dy-=(jg->by*wg)>>8;}
      }
      if(bend_r){
        int ex=i-rcx,d2=ex*ex+dyr2;
        if(d2<r2){int wg=256-((d2*rinv)>>8);dx-=(jg->rx*wg)>>8;dy-=(jg->ry*wg)>>8;}
      }
      if(ss!=256)dx=dx*256/ss;
      if(st!=256)dy=dy==j?row_dy:dy*256/st;
#else
      if(jl){
        int ex = dx - bcx, ey = dy - bcy, d2 = ex * ex + ey * ey;
        if(d2 < b2){ int wg = 256 - ((d2 * binv) >> 8); dx -= (jg->bx * wg) >> 8; dy -= (jg->by * wg) >> 8; }
        ex = i - rcx; ey = j - rcy; d2 = ex * ex + ey * ey;
        if(d2 < r2){ int wg = 256 - ((d2 * rinv) >> 8); dx -= (jg->rx * wg) >> 8; dy -= (jg->ry * wg) >> 8; }
      }
      if(ss != 256) dx = dx * 256 / ss;
      if(st != 256) dy = dy * 256 / st;
#endif
      int u = ((dx * cs + dy * sn) >> 12) + ax, v = ((dy * cs - dx * sn) >> 12) + ay;   /* un-rotate */
      if(u < 0 || v < 0) continue;
      int sx = (u * inv) >> 12, sy = (v * inv) >> 12;
      if(sx >= w || sy >= h) continue;
      u8 c = fr->px[sy * w + (f > 0 ? sx : w - 1 - sx)];
      if(c) d[px] = man_ink(fr,f>0?sx:w-1-sx,sy,f,c);
    }
  }
}

/* design units (20.12) -> pixels at this zoom: the sprites are drawn at 0.36 px per unit at 4 px per cell, so 0.09 px per unit per ppc */
extern int gfx_man_fur;
#define MFR(fr) mx_man_frame((gfx_man_fur && (fr) < MSF_NBASE) ? (fr) + MSF_NBASE : (fr),gfx_man_cel)   /* the Wolfman's head frames follow the human ones */

static int cpx(real v, int ppc){ return (int)((((int64_t)v * (ppc * 369)) + (1LL << 23)) >> 24); }

const short *spr_man_hand(int frame){ return mx_man_hand(frame,gfx_man_cel); }

void gfx_cloth(u8 *b, const Cloth *c, int x, int y, int ppc, int f, int pass){
  ClothQuad q[CL_NQ];
  int n = cloth_quads(c, q);
  const u8 ol = (u8)(C_MAN0 + MS_CL_OUT - 1);
  for(int k = 0; k < n; k++){
    const ClothQuad *o = &q[k];
    if((o->z >= 0) != (pass != 0)) continue;
    int sx[4], sy[4];
    for(int m = 0; m < 4; m++){ int dx = cpx(o->x[m], ppc); sx[m] = x + (f >= 0 ? dx : -dx); sy[m] = y + cpx(o->y[m], ppc); }
    u8 col = (u8)(C_MAN0 + MS_CL_COL[o->face][o->stripe][o->shade] - 1);
    gfx_tri(b, sx[0], sy[0], sx[1], sy[1], sx[2], sy[2], col);
    gfx_tri(b, sx[1], sy[1], sx[3], sy[3], sx[2], sy[2], col);
    if(o->edge & 1) gfx_line(b, sx[0], sy[0], sx[2], sy[2], ol);
    if(o->edge & 2) gfx_line(b, sx[1], sy[1], sx[3], sy[3], ol);
    if(o->edge & 4) gfx_line(b, sx[0], sy[0], sx[1], sy[1], ol);
    if(o->edge & 8) gfx_line(b, sx[2], sy[2], sx[3], sy[3], ol);
  }
}

void spr_man_frame_rot(u8 *b,int x,int y,int ppc,int f,int frame,const ManJig *jg,int sn,int cs){
  if(frame<0||frame>=MSF_NBASE)return;
  blit_frame_rot(b,MFR(frame),x,y,ppc,f,jg,sn,cs);
}
void spr_man_frame(u8 *b, int x, int y, int ppc, int f, int frame, const ManJig *jg){
  blit_frame(b, MFR(frame), x, y, ppc, f, 0, jg);
}

static const MsFrame *result_frame(const MxResultIndexedPose *pose) {
  if ((unsigned)pose->frame >= MSF_NBASE || pose->ppc <= 0) return 0;
  return mx_man_frame(pose->frame + (pose->fur ? MSF_NBASE : 0), pose->cel);
}

static MxRbPoint result_point(const MsFrame *fr, const MxResultIndexedPose *pose, int x, int y) {
  int ppc = pose->ppc;
  int x0 = pose->x - fr->ax * ppc / 4, y0 = pose->y - fr->ay * ppc / 4;
  return (MxRbPoint){ (x - x0) * 1024 / ppc - fr->ax * 256,
                     (y - y0) * 1024 / ppc - fr->ay * 256 };
}

MxRbPoint spr_man_result_point(const MxResultIndexedPose *pose, int x, int y) {
  const MsFrame *fr = result_frame(pose);
  if (!fr) return (MxRbPoint){0, 0};
  return result_point(fr, pose, x, y);
}

static inline u8 result_texel(const MsFrame *fr, MxRbPoint source, int *sx, int *sy) {
  int x = source.x + fr->ax * 256, y = source.y + fr->ay * 256;
  if ((unsigned)x >= (unsigned)fr->w * 256 || (unsigned)y >= (unsigned)fr->h * 256)
    return 0;
  *sx = x >> 8;
  *sy = y >> 8;
  return fr->px[*sy * fr->w + *sx];
}

MxRbRegion spr_man_result_pick(const MxResultBody *body, const MxResultIndexedPose *pose, int x, int y) {
  const MsFrame *fr = result_frame(pose);
  if (!fr || pose->frame != (body->rear ? MSF_BACK_C : MSF_FLEX_A) ||
      (unsigned)x >= 256 || (unsigned)y >= 192) return MX_RB_NONE;
  const int ppc = pose->ppc;
  const int u = x - pose->x + fr->ax * ppc / 4, v = y - pose->y + fr->ay * ppc / 4;
  if ((unsigned)u >= (unsigned)(fr->w * ppc / 4) ||
      (unsigned)v >= (unsigned)(fr->h * ppc / 4)) return MX_RB_NONE;
  MxRbPoint source = mx_result_body_source(body, result_point(fr, pose, x, y));
  int sx, sy;
  if (!result_texel(fr, source, &sx, &sy)) return MX_RB_NONE;
  return mx_result_body_region(body, source);
}

void spr_man_result_draw(u8 *b, const MxResultBody *body, const MxResultIndexedPose *pose) {
  const MsFrame *fr = result_frame(pose);
  if (!fr) return;
  const int contact_frame = pose->frame == MSF_FLEX_A || pose->frame == MSF_BACK_C;
  if (contact_frame && body->rear != (pose->frame == MSF_BACK_C)) return;
  const int ppc = pose->ppc;
  if (!contact_frame || !mx_result_body_active(body)) {
    blit_frame(b, fr, pose->x, pose->y, ppc, 1, 0, 0);
    return;
  }

  /* The entire compact field lies inside the source rectangle and is the
     identity at its perimeter. Clip only destination pixels. */
  const int x0 = pose->x - fr->ax * ppc / 4, y0 = pose->y - fr->ay * ppc / 4;
  const int left = gfx_clamp(x0, 0, 256), right = gfx_clamp(x0 + fr->w * ppc / 4, 0, 256);
  const int top = gfx_clamp(y0, 0, 192), bottom = gfx_clamp(y0 + fr->h * ppc / 4, 0, 192);
  if (left >= right || top >= bottom) return;
  const int first_x = (left - x0) * 1024 / ppc - fr->ax * 256;
  const int first_phase = (left - x0) * 1024 % ppc;
  const int step = 1024 / ppc, tail = 1024 % ppc;
  for (int y = top; y < bottom; y++) {
    int xq = first_x, phase = first_phase;
    const int yq = (y - y0) * 1024 / ppc - fr->ay * 256;
    u8 *dst = b + y * 256;
    for (int x = left; x < right; x++) {
      MxRbPoint source = mx_result_body_source(body, (MxRbPoint){xq, yq});
      int sx, sy;
      u8 c = result_texel(fr, source, &sx, &sy);
      if (c) dst[x] = man_ink(fr, sx, sy, 1, c);
      xq += step;
      phase += tail;
      if (phase >= ppc) { phase -= ppc; xq++; }
    }
  }
}

void spr_man(u8 *b, int x, int y, int ppc, int f, int pose, int ph){ spr_man_j(b, x, y, ppc, f, pose, ph, 0); }

void spr_man_j(u8 *b, int x, int y, int ppc, int f, int pose, int ph, const ManJig *jg){
  spr_man_jr(b, x, y, ppc, f, pose, ph, jg, 0, 4096);
}

int gfx_man_fur;                                                  /* 1 while the Wolfman outfit is worn: the flying frames get the wolf head */
void spr_man_jr(u8 *b, int x, int y, int ppc, int f, int pose, int ph, const ManJig *jg, int sn, int cs){
  int sw = (ph >> 2) & 1, slow = (ph >> 4) & 1, fr;
  switch(pose){
  case POSE_FLY:   fr = sw ? MSF_FLY_A : MSF_FLY_B; break;
  case POSE_DIVE:  fr = MSF_DIVE; break;
  case POSE_STUCK: fr = ((ph >> 3) & 1) ? MSF_STUCK_A : MSF_STUCK_B; break;
  case POSE_DRAG:  fr = MSF_DRAG; break;
  case POSE_FLEX:  fr = slow ? MSF_FLEX_A : MSF_FLEX_B; break;
  case POSE_SAD:   fr = MSF_SAD; break;
  default:         fr = slow ? MSF_IDLE_A : MSF_IDLE_B; break;
  }
  if(pose == POSE_STUCK){                                        /* sticky goo coat + drips under him */
    gfx_ell(b, x, y + S(6), S(26), S(20), C_GOO2);
    gfx_ell(b, x, y + S(4), S(23), S(17), C_GOO);
    for(int k = 0; k < 5; k++){
      int len = 5 + ((k * 7 + (ph >> 2)) % 8);
      gfx_rect(b, x + S(-18 + k * 9), y + S(16), SM(3), S(len), C_GOO);
      gfx_px(b, x + S(-18 + k * 9) + (SM(3) > 1 ? 1 : 0), y + S(16 + len), C_GOO2);
    }
  }
  if(sn > 40 || sn < -40 || cs < 0) blit_frame_rot(b, MFR(fr), x, y, ppc, f, jg, sn, cs);   /* turned more than ~0.6 degrees */
  else blit_frame(b, MFR(fr), x, y, ppc, f, 0, jg);
}


/* Detailed body-local pressure volume for the DS. This replaces the old
   flat 112px-wide swelling circle at ppc=4. The original frame's face,
   limbs, coat and cloth remain visible. The contour peaks at 56px wide
   (plus its one-pixel rim), with pixel-wise growth, not 4px jumps.
   Man/Wolfman tones come from the existing live sprite palette: no
   image allocation, frame buffer or floating-point per frame. */
void spr_man_inflation(u8 *b,int x,int y,int ppc,int face,int pressure,int tick){
  if(ppc<1 || pressure<=0)return;
  if(pressure>100)pressure=100;
  const int rx=3*ppc+(4*ppc*pressure+50)/100;
  const int ry=3*ppc+(3*ppc*pressure+50)/100;
  const int cx=x+face*((3*ppc*pressure+100)/200);
  const int cy=y+2*ppc+(ppc*pressure+50)/100;
  if(cx+rx+2<0 || cx-rx-2>=256 || cy+ry+2<0 || cy-ry-2>=192)return;
  const u8 shade=C_MAN0+2,skin=C_MAN0+1,light=C_MAN0+3,rim=C_MAN_RIM0+1;
  /* Small outlined silhouette, warm side shadow and a clear highlight. */
  gfx_ell(b,cx,cy,rx+1,ry+1,rim);
  gfx_ell(b,cx,cy,rx,ry,shade);
  gfx_ell(b,cx-face,cy-1,rx-2,ry-2,skin);
  gfx_ell(b,cx-face*rx/3,cy-ry/3,rx/4,ry/5,light);
  if(ppc>=3){
    /* Boxers follow the rounded underside instead of being erased. */
    int hem=cy+ry*2/3;
    gfx_line(b,cx-rx/2,hem-2,cx,hem+1,C_RED2);
    gfx_line(b,cx,hem+1,cx+rx/2,hem-2,C_RED2);
    gfx_line(b,cx-face*(rx*2/3),cy-ry/3,
               cx-face*(rx*3/4),cy+ry/5,C_MAN0+4);
    if(pressure>=35){
      gfx_line(b,cx+face*rx*2/3,cy-ry/3,cx+face*rx*3/4,cy-ry/6,shade);
      gfx_line(b,cx+face*rx*3/4,cy+ry/6,cx+face*rx*2/3,cy+ry/3,shade);
    }
    int nx=cx+face*rx/3,ny=cy+ry/7;
    gfx_rect(b,nx,ny,ppc>=4?2:1,2,shade);
    gfx_px(b,nx-face,ny-1,light);
    if(gfx_man_fur){ /* texture marks in the recoloured wolf fur */
      gfx_px(b,cx-rx/3,cy+ry/4,light);
      gfx_px(b,cx+rx/4,cy-ry/5,light);
      gfx_px(b,cx+rx/2,cy+ry/3,shade);
    }
    /* One-pixel high-pressure glint; no added enlargement or jitter. */
    if(pressure>=75 && (tick&8))
      gfx_rect(b,cx-face*rx/2,cy-ry/2,1,ppc>=4?3:2,light);
  }else{
    gfx_px(b,cx+face*rx/3,cy,shade);
  }
}

void spr_man_bust(u8 *b, int x, int y, int ppc){         /* head + shoulders only, for the HUD strip */
  blit_frame(b, mx_man_frame(MSF_IDLE_B,gfx_man_cel), x, y, ppc, 1, 20, 0);
}

/* Original painter, with legs keyed to accumulated distance when moving:
   no extra overlay rectangles and no dynamic sprite heap allocations. */
static void paint_landlord(u8 *b, int x, int y, int ppc, int ph, int scared, int moving){
  int bob = !moving && ((ph >> 4) & 1) && ppc >= 4 ? 1 : 0;
  int step = moving ? (((ph>>2)&1) ? SM(2) : -SM(2)) : 0;
  int lift = moving ? ((ph>>3)&1) : 0;
  y += bob;
  gfx_rect(b, x - S(8) + step, y + S(10) - lift, SM(6), SM(7), C_SUIT2);
  gfx_rect(b, x + S(2) - step, y + S(10) - (moving ? 1-lift : 0), SM(6), SM(7), C_SUIT2);
  gfx_rect(b, x - S(10) + step, y + S(16) - lift, SM(9), SM(2), C_BLACK);
  gfx_rect(b, x + S(1) - step, y + S(16) - (moving ? 1-lift : 0), SM(9), SM(2), C_BLACK);
  gfx_ell(b, x, y + S(3), S(14), S(12), C_SUIT2);                           /* plump suit */
  gfx_ell(b, x - S(1), y + S(2), S(12), S(11), C_SUIT);
  gfx_rect(b, x - S(3), y - S(8), SM(6), S(11), C_WHITE);                   /* shirt */
  gfx_rect(b, x - S(1), y - S(6), SM(2), S(11), C_RED);                     /* tie */
  gfx_tline(b, x - S(13), y - S(3), x - S(14), y + S(9), SM(3), C_SUIT);    /* arms */
  gfx_tline(b, x + S(13), y - S(3), x + S(15), y + S(9), SM(3), C_SUIT);
  gfx_rect(b, x + S(12), y + S(9), SM(10), SM(7), C_GOLD2);                 /* briefcase of rent money */
  gfx_rect(b, x + S(12), y + S(9), SM(10), 1, C_GOLD);
  int hy = y - S(16);
  gfx_ell(b, x, hy, S(9), S(9), C_SKIN);
  gfx_ell(b, x - S(5), hy + S(2), SM(2), SM(2), C_SKIN3);                   /* rosy cheeks */
  gfx_ell(b, x + S(5), hy + S(2), SM(2), SM(2), C_SKIN3);
  if(scared){
    gfx_px(b, x - S(3), hy - S(1), C_WHITE); gfx_px(b, x + S(3), hy - S(1), C_WHITE);
    gfx_px(b, x - S(3) + 1, hy - S(1), C_BLACK); gfx_px(b, x + S(3) - 1, hy - S(1), C_BLACK);
    gfx_ell(b, x, hy + S(5), SM(2), SM(2), C_BLACK);
  } else {
    gfx_px(b, x - S(3), hy - S(1), C_BLACK); gfx_px(b, x + S(3), hy - S(1), C_BLACK);
    gfx_rect(b, x - S(2), hy + S(5), S(4), 1, C_BLACK);
  }
  if(ppc >= 3) gfx_ell(b, x + S(3), hy - S(1), SM(3), SM(3), C_GOLD);        /* monocle */
  if(ppc >= 3) gfx_px(b, x + S(3), hy - S(1), scared ? C_WHITE : C_SKIN);
  gfx_rect(b, x - S(6), hy + S(2), S(12), SM(2), C_GRAY);                    /* villain 'stache */
  gfx_px(b, x - S(7), hy + S(1), C_GRAY); gfx_px(b, x + S(6), hy + S(1), C_GRAY);
  gfx_rect(b, x - S(13), hy - S(10), S(26), SM(3), C_BLACK);                 /* top hat */
  gfx_rect(b, x - S(8), hy - S(24), S(16), S(14), C_BLACK);
  gfx_rect(b, x - S(8), hy - S(13), S(16), SM(3), C_GOLD);
  gfx_rect(b, x - S(7), hy - S(23), SM(2), S(8), C_SUIT2);                   /* hat sheen */
}

#if MX_DS_LANDLORD_CACHE
/* At each gameplay zoom there are two expressions and five leg poses.
   Idle bob translates the whole sprite. Equipment and effects stay live.
   Store only opaque runs as [length, x, y, pixels...], terminated by 0. */
static u8 lord_small[10][144], lord_large[10][416];

static void make_landlords(u8 *scratch){
  for(int p=2;p<=4;p+=2)for(int k=0;k<10;k++){
    u8 *out=p==2?lord_small[k]:lord_large[k];
    size_t cap=p==2?sizeof lord_small[k]:sizeof lord_large[k], used=0;
    const int pose=k/2;
    for(int y=0;y<8*p;y++)memset(scratch+y*256,0,5*p);
    paint_landlord(scratch,2*p,5*p,p,pose?(pose-1)*4:0,k&1,pose!=0);
    for(int y=0;y<8*p;y++){
      const u8 *row=scratch+y*256;
      for(int x=0;x<5*p;){
        if(!row[x]){x++;continue;}
        int start=x++;
        while(x<5*p && row[x])x++;
        int n=x-start;
        if(used+3+n>=cap){out[0]=0;goto next_pose;}
        out[used++]=(u8)n;
        out[used++]=(u8)start;
        out[used++]=(u8)y;
        memcpy(out+used,row+start,n);
        used+=n;
      }
    }
    out[used]=0;
    next_pose: ;
  }
}

static int blit_landlord(u8 *b,int x,int y,int ppc,int ph,int scared,int moving){
  if(ppc!=2 && ppc!=4)return 0;
  const int pose=moving?1+((ph>>2)&3):0;
  const int k=pose*2+!!scared;
  const u8 *run=ppc==2?lord_small[k]:lord_large[k];
  x-=2*ppc;
  y+=(!moving && ppc==4 && (ph&16))-5*ppc;
  if(!run[0] || x<0 || x+5*ppc>256 || y<0 || y+8*ppc>192)return 0;
  u8 *base=b+y*256+x;
  while(*run){
    const int n=run[0];
    memcpy(base+run[2]*256+run[1],run+3,n);
    run+=3+n;
  }
  return 1;
}
#endif

static void spr_landlord_impl(u8 *b,int x,int y,int ppc,int ph,int scared,int moving){
#if MX_DS_LANDLORD_CACHE
  if(blit_landlord(b,x,y,ppc,ph,scared,moving))return;
#endif
  paint_landlord(b,x,y,ppc,ph,scared,moving);
}

void spr_landlord(u8 *b, int x, int y, int ppc, int ph, int scared){
  spr_landlord_impl(b,x,y,ppc,ph,scared,0);
}

/* chapter 2 landlords: the plain landlord plus what makes his kind.  face = -1/1, st bits: 1 dazed, 2 winding up, 4 swinging, 8 strolling, 16 running.
   bat (kind 3): green hat band and a club;  thrower (2): blue band, the briefcase goes up over his head to throw;  walker (1): strolls with a clipboard. */
void spr_landlord_k(u8 *b, int x, int y, int ppc, int ph, int scared, int kind, int face, int st){
  /* Walking feet replace the idle feet in the original sprite pass. */
  spr_landlord_impl(b,x,y,ppc,ph,scared,(st&24)!=0);
  int by = y + (!(st&24) && ((ph>>4)&1) && ppc>=4 ? 1 : 0), hy = by - S(16);
  if(kind >= 2) gfx_rect(b, x - S(8), hy - S(15), S(16), SM(5), kind == 3 ? C_GRASS : (kind == 5 || kind == 6) ? C_GOLD : kind == 4 ? C_UIHI : kind == 7 ? C_GRASS : C_UILINE);   /* hat band: bat green, thrower blue, sprinter/boss gold, shield grey, healer green */
  if(kind == 7){ gfx_rect(b, x - S(4), by - S(6), S(8), SM(8), C_WHITE); gfx_rect(b, x - 1, by - S(5), 2, SM(6), C_GRASS); gfx_rect(b, x - S(2), by - S(3), SM(4), 2, C_GRASS); }   /* healer: white coat, green cross */
  if(kind == 6) gfx_rect(b, x - 1, by - S(8), 2, SM(10), C_GOLD);                                           /* boss: gold tie */
  if(st & 32){ int sx = x + face * S(11); gfx_rect(b, sx - SM(2), by - S(8), SM(5), SM(22), C_BLACK); gfx_rect(b, sx - SM(1), by - S(7), SM(3), SM(20), C_UIHI); gfx_rect(b, sx - 1, by - S(2), 2, SM(5), C_GOLD); }   /* riot shield */
  if(kind == 3){                                                              /* the club: held up, or swung flat out in front of him */
    int hx = x + face * S(12), hyy = by + S(2), ex = (st & 4) ? x + face * S(30) : x + face * S(21), ey = (st & 4) ? by + S(4) : by - S(20);
    gfx_tline(b, hx, hyy, ex, ey, SM(3), C_DIRT2);
    gfx_tline(b, hx, hyy, ex, ey, SM(2), C_DIRT);
    gfx_ell(b, hx, hyy, SM(2), SM(2), C_SKIN);
  } else if(kind == 2 || kind == 6){                                          /* briefcase thrower (and the boss) */
    if(st & 2){ gfx_rect(b, x + face * S(8) - SM(5), by - S(32), SM(10), SM(7), C_GOLD2); gfx_rect(b, x + face * S(8) - SM(5), by - S(32), SM(10), 1, C_GOLD); gfx_rect(b, x + face * S(8) - SM(2), by - S(34), SM(4), 1, C_DARK); gfx_text_c(b, x, hy - S(30), "!", C_GOLD, C_BLACK, 1); }
    else if(st & 4){ gfx_rect(b, x + face * S(22), by + S(1), SM(10), SM(7), C_GOLD2); }
  } else if(kind == 1 || kind == 4 || kind == 5){                             /* walker, shield, sprinter: papers in his hand */
    int px = x + face * S(14); if(st & 4) px = x + face * S(24);
    gfx_rect(b, px - SM(3), by + S(4), SM(6), SM(8), C_WHITE); gfx_rect(b, px - SM(3), by + S(6), SM(6), 1, C_GRASS);
  }
  if((st & 2) && kind != 2 && kind != 6){
    /* A brief warning belongs to the actual attack windup, not walking. */
    gfx_rect(b,x-S(5),hy-S(31),S(10),SM(2),C_GOLD);
    gfx_rect(b,x-S(5),hy-S(31),S(4),SM(2),C_RED);
    gfx_text_c(b,x,hy-S(43),"!",C_GOLD,C_BLACK,1);
  }
  if(st & 1){                                                                 /* dazed: X eyes and stars going round */
    gfx_rect(b, x - S(5), hy - S(3), S(10), SM(3), C_SKIN);
    for(int k = -1; k <= 1; k += 2){ int ex = x + k * S(3), ey = hy - S(1); gfx_line(b, ex - 1, ey - 1, ex + 1, ey + 1, C_BLACK); gfx_line(b, ex + 1, ey - 1, ex - 1, ey + 1, C_BLACK); }
    for(int k = 0; k < 3; k++){ int a = (ph * 3 + k * 85) & 255, sx = x + (a < 128 ? a - 64 : 192 - a) * ppc / 20, sy = hy - S(30) + (k & 1); gfx_px(b, sx, sy, C_STAR); gfx_px(b, sx + 1, sy, C_STAR2); }
  }
}
/* a health bar over a landlord who has more than one hit point */
void spr_hpbar(u8 *b, int x, int y, int ppc, int hp, int hpmax){
  int w = hpmax * SM(7);
  gfx_rect(b, x - w / 2 - 1, y - S(38) - 1, w + 2, SM(4) + 2, C_BLACK);
  for(int k = 0; k < hpmax; k++) gfx_rect(b, x - w / 2 + k * SM(7), y - S(38), SM(7) - 1, SM(4), k < hp ? C_RED : C_DARK);
}
/* a thrown briefcase, tumbling (turns in quarter steps) */
void spr_case(u8 *b, int x, int y, int ppc, int turn){
  int w = SM(14), h = SM(10); if(turn & 1){ int t = w; w = h; h = t; }
  gfx_rect(b, x - w / 2 - 1, y - h / 2 - 1, w + 2, h + 2, C_BLACK);
  gfx_rect(b, x - w / 2, y - h / 2, w, h, C_GOLD2);
  if(w > h) gfx_rect(b, x - 1, y - h / 2, 2, h, C_GOLD); else gfx_rect(b, x - w / 2, y - 1, w, 2, C_GOLD);
}
/* the man standing on his own feet (walk levels): (x,fy) = the middle of his feet; he is drawn at about 3/4 of the sling size */
void spr_man_walk(u8 *b, int x, int fy, int ppc, int face, int frame, const ManJig *jg){
  const MsFrame *f = MFR(frame);
  blit_frame(b, f, x, fy - (f->h - f->ay) * ppc / 4, ppc, face, 0, jg);
}

void spr_hat(u8 *b, int x, int y, int sc, int mode){
  u8 bl = mode == 2 ? C_UIHI : mode == 1 ? C_WHITE : C_BLACK, go = mode == 2 ? C_UILINE : C_GOLD;
  gfx_rect(b, x - 2 * sc, y + 2 * sc, 5 * sc, sc, bl);
  gfx_rect(b, x - sc, y - sc, 3 * sc, 3 * sc, bl);
  gfx_rect(b, x - sc, y + sc, 3 * sc, sc > 1 ? sc / 2 : 1, go);
}

void spr_star(u8 *b, int x, int y, int sc, u8 fill, u8 edge){
  static const u8 ST[7] = { 0x08, 0x1C, 0x7F, 0x3E, 0x1C, 0x36, 0x22 };
  for(int pass = 0; pass < 2; pass++)
    for(int r = 0; r < 7; r++) for(int k = 0; k < 7; k++) if(ST[r] & (0x40 >> k)){
      if(pass == 0){ gfx_rect(b, x + (k - 3) * sc - 1, y + (r - 3) * sc - 1, sc + 2, sc + 2, edge); }
      else gfx_rect(b, x + (k - 3) * sc, y + (r - 3) * sc, sc, sc, fill);
    }
}
