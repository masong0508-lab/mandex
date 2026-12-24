#include "market.h"
#if defined(GH_DS_VRAM) && defined(ARM9)
#include <nds.h>
#endif
#include "scene_text.h"
#if !defined(GH_REFERENCE_RASTER_CLIP) && !defined(GH_REFERENCE_STROKE_SPANS)
#include "stroke_spans.h"
#endif
#if !defined(GH_REFERENCE_RASTER_CLIP) && !defined(GH_REFERENCE_DISK_TABLE)
#include "disk_spans.h"
#endif
#include "profile_leg.h"
#include "support_pose.h"
#include "invitation_profile.h"
#include "cinema.h"
#include "../../art/manspr.h"

#define C(rgb) ((uint16_t)(0x8000u | (((rgb) >> 19) & 31u) | (((rgb) >> 6) & 992u) | (((uint32_t)(rgb) << 7u) & 31744u)))
typedef uint16_t Color;

enum {
    INK=C(0x20162b), DEEP=C(0x2e233b), SHADE=C(0x423047), PLUM=C(0x644156),
    TWILIGHT=C(0x82566c), ROSE=C(0xad6974), PEACH=C(0xe9a57e), CREAM=C(0xffdfa6),
    GOLD=C(0xe5a451), BRASS=C(0xb87747), WOOD=C(0x71424b), RUST=C(0x9d514c),
    WINE=C(0x6d3049), RED=C(0xbd5459), VERMILION=C(0xe77462), PINK=C(0xf8a28a),
    AQUA=C(0x96d1bd), JADE=C(0x629e93), TEAL=C(0x416d70), SHADOW_TEAL=C(0x30494f),
    STONE=C(0x797586), SLATE=C(0x53516b), LILAC=C(0xa99bb1), MILK=C(0xffedc0)
};

enum {
    UI_INK=C(0x182421), UI_SLATE=C(0x2a3934), UI_PAPER=C(0xf0eadc),
    UI_TEXT=C(0xf5f1df), UI_MUTED=C(0xb5c2b6), UI_RULE=C(0xacb4a6),
    UI_PRINT=C(0x414f46), UI_TEAL=C(0x31695a), UI_MINT=C(0xa7d6b7),
    UI_AMBER=C(0xf1b968)
};

#ifdef GH_DS_VRAM
static Color *surface;
#else
static Color surface[GH_WIDTH * GH_HEIGHT] __attribute__((aligned(4)));

uint16_t *gh_pixels(void) { return surface; }
#endif

static void plot(int x, int y, Color c) {
    if ((unsigned)x < GH_WIDTH && (unsigned)y < GH_HEIGHT)
        surface[y * GH_WIDTH + x] = c;
}

#ifndef GH_REFERENCE_RASTER_CLIP
/* Paint the same two RGB555 pixels per aligned 32-bit write. Builtin
   memcpy keeps the Color array's effective type intact; odd starts and
   tails stay scalar. Short spans avoid the packed-loop setup. */
static inline void fill_span(Color *dst,int n,Color c){
    if(n>=8){
        const uint32_t pair=(uint32_t)c|((uint32_t)c<<16);
        if((uintptr_t)dst&2u){*dst++=c;--n;}
        while(n>=8){
            void *aligned=__builtin_assume_aligned(dst,4);
            __builtin_memcpy(aligned,&pair,4);
            __builtin_memcpy((Color *)aligned+2,&pair,4);
            __builtin_memcpy((Color *)aligned+4,&pair,4);
            __builtin_memcpy((Color *)aligned+6,&pair,4);
            dst+=8;n-=8;
        }
        while(n>=2){
            __builtin_memcpy(__builtin_assume_aligned(dst,4),&pair,4);
            dst+=2;n-=2;
        }
    }
    while(n-->0)*dst++=c;
}
#endif
static void rect(int x, int y, int w, int h, Color c) {
    int right = x + w, bottom = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (right > GH_WIDTH) right = GH_WIDTH;
    if (bottom > GH_HEIGHT) bottom = GH_HEIGHT;
    if (x >= right || y >= bottom) return;
    if (x == 0 && right == GH_WIDTH) {
        Color *dst = surface + y * GH_WIDTH;
#ifdef GH_REFERENCE_RASTER_CLIP
        Color *end = surface + bottom * GH_WIDTH;
        while (dst < end) *dst++ = c;
#else
        fill_span(dst,(bottom-y)*GH_WIDTH,c);
#endif
        return;
    }
    const int width = right - x;
    for (int row = y; row < bottom; ++row) {
        Color *dst = surface + row * GH_WIDTH + x;
#ifdef GH_REFERENCE_RASTER_CLIP
        for (int i = 0; i < width; ++i) dst[i] = c;
#else
        fill_span(dst,width,c);
#endif
    }
}

static void line(int x, int y, int tx, int ty, Color c) {
    if ((x < 0 && tx < 0) || (x >= GH_WIDTH && tx >= GH_WIDTH) ||
        (y < 0 && ty < 0) || (y >= GH_HEIGHT && ty >= GH_HEIGHT)) return;
    /* Inclusive axis-aligned strokes are clipped spans, not per-pixel
       Bresenham steps. This keeps all existing artwork bit-identical. */
    if(y==ty){int a=x<tx?x:tx,b=x>tx?x:tx;rect(a,y,b-a+1,1,c);return;}
    if(x==tx){int a=y<ty?y:ty,b=y>ty?y:ty;rect(x,a,1,b-a+1,c);return;}
    int dx = tx > x ? tx-x : x-tx, sx = x < tx ? 1 : -1;
    int dy = ty > y ? y-ty : ty-y, sy = y < ty ? 1 : -1, err = dx + dy;
#ifndef GH_REFERENCE_RASTER_CLIP
    /* Every Bresenham point lies in the endpoint rectangle. Advance a
       linear framebuffer index for fully visible diagonal strokes. */
    if((unsigned)x<GH_WIDTH&&(unsigned)tx<GH_WIDTH&&
       (unsigned)y<GH_HEIGHT&&(unsigned)ty<GH_HEIGHT){
        int pos=y*GH_WIDTH+x, stride=sy*GH_WIDTH;
        for(;;){
            surface[pos]=c;
            if(x==tx&&y==ty)break;
            int twice=2*err;
            if(twice>=dy){err+=dy;x+=sx;pos+=sx;}
            if(twice<=dx){err+=dx;y+=sy;pos+=stride;}
        }
        return;
    }
#endif
    for (;;) {
        plot(x,y,c);
        if (x == tx && y == ty) break;
        int twice = 2 * err;
        if (twice >= dy) { err += dy; x += sx; }
        if (twice <= dx) { err += dx; y += sy; }
    }
}

static void disk(int x, int y, int rad, Color c) {
    if (x+rad<0 || x-rad>=GH_WIDTH || y+rad<0 || y-rad>=GH_HEIGHT) return;
#if !defined(GH_REFERENCE_RASTER_CLIP) && !defined(GH_REFERENCE_DISK_TABLE)
    /* These opaque spans are the union of the original midpoint disk's
       repeated rows, not an approximate Euclidean circle. Clip vertically
       once and bypass per-row rectangle setup when horizontally visible. */
    if((unsigned)rad<=GH_DISK_TABLE_MAX){
        const uint8_t *widths=gh_disk_spans(rad);
        int lo=-rad,hi=rad;
        if(lo< -y)lo=-y;
        if(hi>=GH_HEIGHT-y)hi=GH_HEIGHT-y-1;
        if(x-rad>=0&&x+rad<GH_WIDTH){
            for(int j=lo;j<=hi;j++){
                int hw=widths[j<0?-j:j];
                fill_span(surface+(y+j)*GH_WIDTH+x-hw,2*hw+1,c);
            }
        }else for(int j=lo;j<=hi;j++){
            int hw=widths[j<0?-j:j];
            rect(x-hw,y+j,2*hw+1,1,c);
        }
        return;
    }
#endif
    int i = rad, j = 0, err = 1 - rad;
    while (i >= j) {
        rect(x-i,y+j,2*i+1,1,c);
        if(j)rect(x-i,y-j,2*i+1,1,c);
        int previous_i=i,previous_j=j;
        ++j;
        if (err < 0) err += 2*j+1;
        else { --i; err += 2*(j-i)+1; }
        /* While i is unchanged the last horizontal span contains every
           earlier one. Emit that widest pair once, and skip the equal
           diagonal pair already drawn above. Same midpoint-disk pixels. */
        if((i!=previous_i || i<j) && previous_i!=previous_j){
            rect(x-previous_j,y+previous_i,2*previous_j+1,1,c);
            if(previous_i)rect(x-previous_j,y-previous_i,2*previous_j+1,1,c);
        }
    }
}

/* Column masks, low bit at the top. Shared with the handheld control panel. */
static const unsigned char lettering[][5] = {
    {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {65,65,127,65,65},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
    {7,8,112,8,7},{97,81,73,69,67},
    {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,41,30},
    {0,0,96,96,0},{0,64,48,0,0},{0,0,3,0,0},{0,0,95,0,0},{2,1,81,9,6},
    {8,8,8,8,8},{0,0,54,54,0},{64,48,8,6,1},{0,1,0,1,0},
    {0,8,20,34,0},{0,34,20,8,0},{0,0,0,0,0},{8,8,62,8,8},
    {0,64,54,0,0},{0,28,34,65,0},{0,65,34,28,0}
};
static const unsigned char lowercase[][5] = {
    {32,84,84,84,120},{127,68,68,68,56},{56,68,68,68,40},{56,68,68,68,127},
    {56,84,84,84,24},{8,126,9,1,2},{12,82,82,82,62},{127,8,4,4,120},
    {0,68,125,64,0},{32,64,68,61,0},{127,16,40,68,0},{0,65,127,64,0},
    {124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},{126,18,18,18,12},
    {12,18,18,18,126},{124,8,4,4,8},{72,84,84,84,36},{4,63,68,64,32},
    {60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},{68,40,16,40,68},
    {14,80,80,80,62},{68,100,84,76,68}
};
static int glyph(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c-'A';
    if (c >= '0' && c <= '9') return 26+c-'0';
    switch (c) {
        case '.': return 36; case ',': return 37; case 39: return 38;
        case '!': return 39; case '?': return 40; case '-': return 41;
        case ':': return 42; case '/': return 43; case '"': return 44;
        case '<': return 45; case '>': return 46; case '+': return 48; case ';': return 49;
        case '(': return 50; case ')': return 51;
        default: return 47;
    }
}
void gh_text(uint16_t *dst, int x, int y, const char *text, Color color, int scale) {
    int left = x;
    if (!dst || !text || scale < 1) return;
    for (; *text; ++text) {
        if (*text == '\n') { x = left; y += 8*scale; continue; }
#ifndef GH_REFERENCE_RASTER_CLIP
        /* Keep newline handling and logical advances, but do not visit
           bits or scaled pixels for a glyph outside the framebuffer. */
        if(scale<=16 && (x<=-5*scale||x>=GH_WIDTH||y<=-7*scale||y>=GH_HEIGHT)){
            x+=6*scale;continue;
        }
#endif
        const unsigned char *letter = *text >= 'a' && *text <= 'z' ?
            lowercase[*text-'a'] : lettering[glyph((unsigned char)*text)];
        /* In-bounds glyphs need only visit set bits, not the empty
           rows. Scaled glyphs use contiguous stores without re-clipping
           each constituent pixel. Preserve the generic clipped path. */
        if(scale<=4 && x>=0 && x<=GH_WIDTH-5*scale && y>=0 && y<=GH_HEIGHT-7*scale){
            for(int col=0;col<5;++col){
                for(unsigned bits=letter[col];bits;bits&=bits-1){
                    int row=(int)__builtin_ctz(bits);
                    uint16_t *at=dst+(y+row*scale)*GH_WIDTH+x+col*scale;
                    if(scale==1){*at=color;continue;}
                    for(int oy=0;oy<scale;++oy){
                        uint16_t *line=at+oy*GH_WIDTH;
                        for(int ox=0;ox<scale;++ox)line[ox]=color;
                    }
                }
            }
            x+=6*scale;
            continue;
        }
        for (int i=0; i<5; ++i) for (int j=0; j<7; ++j) {
            if (!(letter[i] & (1<<j))) continue;
            for (int oy=0; oy<scale; ++oy) for (int ox=0; ox<scale; ++ox) {
                int px = x+i*scale+ox, py = y+j*scale+oy;
                if ((unsigned)px < GH_WIDTH && (unsigned)py < GH_HEIGHT)
                    dst[py*GH_WIDTH+px] = color;
            }
        }
        x += 6*scale;
    }
}

static const unsigned char small_letters[][3] = {
    {30,5,30},{31,21,10},{14,17,17},{31,17,14},{31,21,17},{31,5,1},{14,17,29},
    {31,4,31},{17,31,17},{8,16,15},{31,4,27},{31,16,16},{31,2,31},{31,6,31},
    {14,17,14},{31,5,2},{14,25,30},{31,5,26},{18,21,9},{1,31,1},{15,16,15},
    {7,24,7},{31,8,31},{27,4,27},{3,28,3},{25,21,19}
};
static void sign(int x, int y, const char *s, Color c) {
#ifndef GH_REFERENCE_RASTER_CLIP
    if(y<=-5||y>=GH_HEIGHT)return;
    while (*s && x<GH_WIDTH) {
        if(x<=-3){++s;x+=4;continue;}
#else
    while (*s) {
#endif
        if (*s >= 'A' && *s <= 'Z') {
            const unsigned char *g = small_letters[*s-'A'];
            for (int a=0;a<3;++a) for (int b=0;b<5;++b)
                if (g[a] & (1<<b)) plot(x+a,y+b,c);
        }
        ++s; x+=4;
    }
}

static unsigned pattern(unsigned i) {
    i = (i ^ (i >> 15)) * 0x45d9f3bu;
    return i ^ (i >> 16);
}
static int sees(int x, int span) { return x+span >= 0 && x < GH_WIDTH; }
/* Bound repeating scenery before entering the drawing loops. The
   original visibility check still decides each partially visible item.
   Indices and hash seeds remain world-relative, including at edges. */
typedef struct {int first,end;} GhVisibleSpan;
static GhVisibleSpan visible_repeats(int camera,int stride,int base,int extent,int count){
#ifdef GH_REFERENCE_SCENERY_BOUNDS
    (void)camera;(void)stride;(void)base;(void)extent;
    return (GhVisibleSpan){0,count};
#else
    int lo=camera-base-extent,hi=camera+GH_WIDTH-1-base;
    int first=lo>0?(lo+stride-1)/stride:0;
    int end=hi<0?0:hi/stride+1;
    if(first>count)first=count;
    if(end>count)end=count;
    if(end<first)end=first;
    return (GhVisibleSpan){first,end};
#endif
}

static void moon(int x, int y) {
    disk(x,y,15,C(0x7f667f)); disk(x,y,13,C(0xb79aa6)); disk(x,y,11,C(0xffd7ac));
    disk(x+2,y-1,10,C(0xf1bc9d));
    rect(x-7,y+1,3,2,C(0xd99f94)); rect(x+2,y-5,4,2,C(0xe4ac99));
    rect(x-4,y+5,3,1,C(0xe1ac9c)); plot(x+6,y+4,C(0xd89f98));
    rect(x-20,y+8,18,1,C(0x9b788d)); rect(x-25,y+10,18,1,C(0x8e6b83));
}

static void city_backdrop(int camera,int rows) {
    static const Color sky[] = { C(0x27223a), C(0x2e2942), C(0x383047), C(0x47374e),
        C(0x593e56), C(0x714b60), C(0x895b6c), C(0xa06d77), C(0xa77c80) };
    for (int i=0;i<9;++i) rect(0,i*10,GH_WIDTH,i==8?rows-80:10,sky[i]);
    for (int i=0;i<58;++i) {
        unsigned k=pattern((unsigned)i+3);
        int x=(int)(k&511u) - camera/12, y=(int)((k>>9)%64u)+2;
        if (x<0) x+=512;
        plot(x,y,(i%5==0)?LILAC:C(0x8b788b));
        if (i%11==0) { plot(x,y-1,STONE); plot(x-1,y,STONE); plot(x+1,y,STONE); }
    }
    moon(177-camera/11,28);
    GhVisibleSpan far=visible_repeats(camera/5,21,-14,26,21);
    for (int i=far.first;i<far.end;++i) {
        unsigned k=pattern((unsigned)(i+51));
        int x=i*21-14-camera/5, y=63-(int)(k%16u), w=17+(int)((k>>8)%10u);
        if (!sees(x,w)) continue;
        rect(x,y,w,rows-y<68?rows-y:68,C(0x5e4d64)); rect(x+3,y-4,w-6,5,C(0x5e4d64));
        if ((i%3)==0) {
            rect(x+w/2-1,y-15,2,14,C(0x5a4b62));
            for(int j=0;j<8;++j) rect(x+w/2-j,y-10+j,2*j+1,1,C(0x5e4d64));
        }
        for(int a=4;a<w-2;a+=6) for(int b=4;b<22;b+=7)
            if ((k>>(a%9))&1u) rect(x+a,y+b,2,3,C(0x937086));
    }
    GhVisibleSpan near=visible_repeats(camera/3,39,-17,48,17);
    for (int i=near.first;i<near.end;++i) {
        unsigned k=pattern((unsigned)(i+30));
        int x=i*39-14-camera/3, y=76-(int)(k%15u), w=31+(int)((k>>8)%12u);
        if (!sees(x-3,w+6)) continue;
        rect(x,y,w,rows-y<81?rows-y:81,C(0x3f394f));
        int rise=(i%3==1)?13:6;
        for(int j=0;j<rise;++j) {
            int inset=(rise-j);
            rect(x+inset,y-rise+j,w-2*inset,1,C(0x40394e));
        }
        rect(x-2,y,w+4,2,C(0x342e45)); rect(x+5,y-rise-4,5,8,C(0x423b51));
        rect(x+4,y-rise-5,7,2,C(0x484054));
        for (int a=3;a<w-5;a+=9) for(int b=6;b<33;b+=12) {
            rect(x+a,y+b,5,8,C(0x343047));
            if ((k>>(a%14))&1u) {
                rect(x+a+1,y+b+1,1,5,C(0xa57878)); rect(x+a+3,y+b+1,1,5,C(0x795f71));
            }
        }
    }
    /* Thin cloud banks break across the moonlit bands. */
    for(int i=0;i<9;++i) {
        int x=31+i*58-camera/13, y=23+(i*13)%27;
        rect(x,y,8+(i&3)*3,1,C(0x685569)); rect(x-5,y+2,14,1,C(0x655267));
    }
}

#if !defined(GH_REFERENCE_SCENERY_BOUNDS) && !defined(GH_REFERENCE_RASTER_CLIP)
/* Only one camera can own the painted background. The city and bathhouse
   use 160 opaque rows. The close shots own the whole page. Never capture
   soot, moving lights, actors, prompts or the other display bank. */
enum { SET_CITY=1, SET_BATH, SET_BENCH, SET_MARKET };
static struct {
    Color pixels[GH_WIDTH*GH_HEIGHT] __attribute__((aligned(4)));
    int set,key,ready;
} scenery;

static int restore_set(int set,int key,int rows) {
    if(set!=scenery.set || key!=scenery.key) {
        scenery.set=set;
        scenery.key=key;
        scenery.ready=0;
        return 0;
    }
    if(!scenery.ready)return 0;
    unsigned bytes=rows*GH_WIDTH*sizeof(Color);
#if defined(GH_DS_VRAM) && defined(ARM9)
    /* ARM9 caches are off. DMA3 finishes before the first live stroke. */
    dmaCopy(scenery.pixels,surface,bytes);
#else
    __builtin_memcpy(surface,scenery.pixels,bytes);
#endif
    return 1;
}
static void capture_set(int rows) {
    __builtin_memcpy(scenery.pixels,surface,rows*GH_WIDTH*sizeof(Color));
    scenery.ready=1;
}
#endif

static void city_layer(int camera,int frame,int market) {
#if defined(GH_REFERENCE_SCENERY_BOUNDS) || defined(GH_REFERENCE_RASTER_CLIP)
    (void)market;
    city_backdrop(camera,160);
#else
    /* In the market, overlapping 55 px storefronts at 54 px intervals
       cover rows 112..158. Pavement covers 159 onward. Keep the entire
       skyline for other streets and out-of-range cinematic cameras. */
    int cut=market && (unsigned)camera<=GH_MARKET_WIDTH-GH_WIDTH;
    int rows=cut?112:160,set=cut?SET_MARKET:SET_CITY;
    /* The parallax planes only change at these integer boundaries.
       Skip capture when panning through single-use camera positions. */
    int last=scenery.key;
    int same=scenery.set==set && camera/3==last/3 && camera/5==last/5 &&
             camera/11==last/11 && camera/12==last/12 && camera/13==last/13;
    if(!restore_set(set,same?last:camera,rows)){
        city_backdrop(camera,rows);
        if(same)capture_set(rows);
    }
#endif
    /* Soot drifting out of the neighborhood's chimneys. */
    for (int i=0;i<7;++i) {
        int x=94+i*67-camera/3, y=54-(frame/10+i*5)%14;
        rect(x,y,3,1,C(0x807086)); rect(x+3,y-2,3,1,C(0x70657c));
    }
}

static void city(int camera,int frame){city_layer(camera,frame,0);}

/* Low shops behind the stalls anchor the street to the sky. Narrow windows,
   boot scrapers and drainpipes make recognizable silhouettes in the alleys. */
static void back_street(int camera,int frame) {
    GhVisibleSpan span=visible_repeats(camera/2,54,-28,56,17);
    for(int i=span.first;i<span.end;++i) {
        int x=i*54-28-camera/2, y=112-(i%3)*7;
        if(!sees(x,56)) continue;
#ifdef GH_REFERENCE_SCENERY_BOUNDS
        rect(x,y,55,159-y,DEEP);
#else
        /* Paint only the border around the opaque shop interior. */
        rect(x,y+2,2,156-y,DEEP);rect(x+52,y+2,3,156-y,DEEP);
        rect(x,158,55,1,DEEP);
#endif
        rect(x+2,y+2,50,156-y,C(0x494256));
        rect(x-2,y-1,57,3,SLATE); rect(x+2,y+3,51,2,DEEP);
        rect(x+5,y+7,20,21,DEEP); rect(x+7,y+9,16,17,C(0x60505e));
        rect(x+8,y+10,6,12,(i&1)?C(0x87636c):PLUM);
        rect(x+16,y+10,5,9,(i&1)?C(0x916e75):C(0x67556a));
        rect(x+6,y+14,18,1,DEEP); rect(x+3,y+28,25,2,SLATE);
        rect(x+33,y+10,13,159-y-10,SHADE); rect(x+35,y+13,9,146-y,DEEP);
        rect(x+49,y+5,2,152-y,C(0x696072)); rect(x+48,y+12,4,1,SLATE);
        rect(x+48,y+34,4,1,SLATE);
    }
    for(int i=0;i<7;++i) {
        int x=18+i*83-camera/4, y=48+(i%3)*8;
        if(!sees(x-3,18)) continue;
        rect(x,y-3,1,18,C(0x59495f)); rect(x-5,y,12,1,C(0x59495f));
        rect(x-3,y+3,7,1,C(0x59495f));
        if(i%3==1) {
            int flap=(frame/10+i)&1;
            line(x+11,y-19,x+14,y-18+flap,C(0x675267));
            line(x+14,y-18+flap,x+17,y-20,C(0x675267));
        }
    }
}

static void lantern(int x, int y, int jade) {
    Color edge=jade?TEAL:RUST, mid=jade?JADE:GOLD, lit=jade?AQUA:CREAM;
    rect(x-1,y-5,2,5,INK); rect(x-3,y-1,7,2,INK);
    rect(x-3,y+1,7,8,edge); rect(x-4,y+2,9,6,edge);
    rect(x-2,y+1,5,8,mid); rect(x-1,y+2,3,5,lit);
    rect(x-3,y+4,7,1,mid); rect(x-2,y+9,5,2,INK); rect(x,y+11,1,3,BRASS);
}

static void festoon(int cam) {
    for (int n=-1;n<11;++n) {
        int x=n*95+12-cam*4/5;
        if (!sees(x,96)) continue;
        line(x,41,x+18,49,INK); line(x+18,49,x+39,53,INK);
        line(x+39,53,x+57,53,INK); line(x+57,53,x+77,49,INK); line(x+77,49,x+95,41,INK);
        for(int j=0;j<3;++j) {
            int bx=x+16+j*30, by=j==1?54:50;
            rect(bx,by,1,2,INK); rect(bx-1,by+2,3,3,j==1?PEACH:JADE);
            plot(bx,by+3,j==1?CREAM:AQUA);
        }
    }
}

static void pavement(int cam, int bath) {
    Color base=bath?C(0x6b5765):C(0x544652);
    rect(0,159,256,33,base); rect(0,159,256,2,bath?PEACH:TWILIGHT);
    for(int j=0;j<5;++j) {
        int tile=bath?22:27, yy=162+j*6, offset=cam%tile + (j&1)*tile/2;
        for(int x=-offset-tile;x<256;x+=tile) {
            int i=(cam+x+1000)/tile;
            rect(x,yy,tile-2,1,bath?C(0x96737a):C(0x73616a));
            plot(x+tile-2,yy+1,PLUM);
            rect(x+3,yy+4,tile-4,1,bath?C(0x594856):C(0x463b4a));
            if ((i+j)%3==0) rect(x+3,yy+1,5,1,bath?ROSE:C(0x867075));
        }
    }
}

static void smoke(int x, int y, int frame, Color c) {
    for(int i=0;i<3;++i) {
        int p=(frame/5+i*6)%19, drift=(p<9?p:18-p)/3;
        rect(x+i*4+drift,y-p,2,1,c); plot(x+i*4+drift+1,y-p-1,c);
    }
}
static void fish(int x, int y, Color body, Color light) {
    rect(x+2,y,6,1,body); rect(x+1,y+1,9,2,body);
    rect(x+3,y+3,4,1,body); rect(x-1,y,2,4,body);
    rect(x+3,y+1,3,1,light); plot(x+8,y+1,INK);
}
static void basket(int x, int y, int width) {
    rect(x,y+2,width,5,WOOD); rect(x+1,y+1,width-2,2,BRASS);
    rect(x+1,y+4,width-2,1,GOLD); rect(x+3,y+6,width-6,1,INK);
    for(int i=3;i<width-2;i+=4) plot(x+i,y+2,PEACH);
}
static void dumpling(int x,int y) {
    rect(x+2,y,2,1,PEACH); rect(x+1,y+1,4,1,CREAM);
    rect(x,y+2,6,2,CREAM); plot(x+3,y+2,PEACH); rect(x+1,y+4,4,1,BRASS);
}
static void vendor(int x,int y,int kind,int frame) {
    Color skin=kind==0?BRASS:kind==1?AQUA:PEACH;
    Color lit=kind==0?PEACH:kind==1?C(0xc9ddd0):CREAM;
    Color coat=kind==0?TEAL:kind==1?SLATE:WINE;
    /* The eel-wife's bun, a ghost cook's toque, the butcher's sideburns. */
    if(kind==0) { disk(x-3,y-4,3,INK); rect(x-6,y-3,3,1,JADE); }
    if(kind==1) {
        disk(x-2,y-5,3,LILAC); disk(x+2,y-6,4,LILAC); disk(x+5,y-5,2,LILAC);
        rect(x-2,y-4,7,4,C(0xd0c6be)); rect(x-1,y-3,1,2,STONE);
    }
    rect(x-4,y-1,10,9,INK); rect(x-3,y,8,7,skin);
    rect(x,y+1,5,5,lit); rect(x+4,y+3,3,2,skin);
    rect(x-3,y,7,2,kind==1?STONE:INK);
    /* Offset each vendor's brief blink so the whole market never moves in sync. */
    int blink=(frame+37*kind+23)%127<5;
    rect(x+1,y+2+blink,2,1,INK); plot(x+4,y+2+blink,INK);
    rect(x-3,y+4,2,2,skin); rect(x+2,y+6,3,1,kind==2?WOOD:ROSE);
    rect(x-1,y+7,4,3,skin); rect(x-6,y+10,14,7,coat);
    rect(x-4,y+8,10,8,coat); rect(x-2,y+9,2,7,kind==2?CREAM:JADE);
    rect(x+2,y+11,3,5,kind==2?CREAM:JADE);
    rect(x-7,y+13,3,5,coat); rect(x-8,y+16,7,2,skin);
    rect(x+6,y+13,4,3,skin);
    if(kind==2) { rect(x+9,y+9,1,7,BRASS); rect(x+9,y+8,6,4,STONE); rect(x+9,y+7,6,1,LILAC); }
}

static void stall(int x, int kind, int frame, int visited) {
    if (!sees(x-38,76)) return;
    static const Color cloth[3]={TEAL,VERMILION,RED}, stripe[3]={JADE,PEACH,CREAM};
    Color rim=cloth[kind], highlight=stripe[kind];
    int left=x-33, top=kind==0?91:kind==1?98:94;
#ifdef GH_REFERENCE_SCENERY_BOUNDS
    rect(left+3,top+4,61,157-top,INK);
#else
    /* The canopy, posts and panel overwrite the rest of this backing. */
    rect(left+3,top+4,2,154-top,INK);
    rect(left+62,top+4,2,154-top,INK);
    rect(left+3,158,61,3,INK);
#endif
    rect(left+5,top+5,57,153-top,kind==0?SHADOW_TEAL:kind==1?WOOD:WINE);
    for (int i=0;i<6;++i) rect(left+8+i*9,top+14,1,32,kind==0?TEAL:PLUM);
    rect(left+3,top+23,61,2,INK);
    /* A cutout sign above the eel bar, a striated bamboo steamer and a cleaver. */
    if (kind==0) {
        rect(x-13,top-7,2,9,WOOD); rect(x+13,top-7,2,9,WOOD);
        rect(x-14,top-17,25,11,INK); rect(x-17,top-15,32,7,JADE);
        rect(x-12,top-16,24,8,TEAL); rect(x-22,top-17,4,9,TEAL);
        rect(x-19,top-15,5,5,TEAL); rect(x+13,top-13,4,3,TEAL);
        rect(x-10,top-16,18,1,AQUA); plot(x+9,top-14,CREAM);
        sign(x-9,top-14,"EELS",CREAM);
    } else if (kind==1) {
        rect(x-19,top-10,39,9,INK); rect(x-17,top-9,35,7,BRASS);
        rect(x-14,top-11,30,2,GOLD); sign(x-15,top-8,"DUMPLING",INK);
        dumpling(x-4,top-15); smoke(x-4,top-16,frame,LILAC);
    } else {
        rect(x-17,top-12,36,10,INK); rect(x-15,top-11,32,8,C(0xd2b09a));
        rect(x+16,top-9,9,3,WOOD); plot(x+20,top-8,CREAM); sign(x-10,top-9,"BUTCHER",WINE);
    }
    /* Front-facing sloped canvas with alternating woven stripes and scallops. */
    for(int j=0;j<9;++j) {
        int a=left+3-j/2,b=left+63+j/2;
        rect(a,top+j,b-a+1,1,rim);
        for(int i=0;i<4;++i) rect(a+3+i*17,top+j,7+j/4,1,highlight);
    }
    for(int i=0;i<4;++i) {
        int a=left+11+i*17;
        line(a,top+1,a+2,top+7,rim);
        rect(a-7,top+1,5,1,kind==0?AQUA:kind==1?PINK:MILK);
    }
    rect(left-2,top+9,69,2,INK);
    for(int i=0;i<8;++i) {
        int a=left-1+i*8;
        rect(a,top+10,8,3,i%2?rim:highlight);
        rect(a+1,top+13,6,1,i%2?rim:highlight);
    }
    rect(left+2,top+14,3,158-top-14,WOOD);
    rect(left+3,top+14,1,157-top-14,BRASS);
    rect(left+61,top+14,3,158-top-14,INK);
    lantern(left+9,top+18,kind==2);
    /* Little order slips and hand-written price marks hang under the valance. */
    for(int i=0;i<3;++i) {
        int a=left+42+i*5;
        rect(a,top+15,3,5+i%2,kind==0?JADE:PEACH);
        plot(a+1,top+17,kind==0?TEAL:RUST);
    }
    vendor(x+(kind==0?7:kind==1?-3:5),117,kind,frame);
    if(kind==0) {
        rect(left+15,117,14,2,BRASS);
        for(int i=0;i<3;++i) {
            int a=left+16+i*5; rect(a,118,1,4,GOLD);
            rect(a-1,122,3,7-i,JADE); plot(a,122,AQUA); plot(a+1,127-i,AQUA);
        }
        fish(x-21,136,JADE,AQUA); fish(x-8,135,STONE,AQUA);
        rect(x+12,135,8,5,TEAL); rect(x+12,134,8,2,AQUA);
    } else if(kind==1) {
        basket(x-24,133,16); basket(x-23,128,15); dumpling(x-20,125);
        basket(x+11,134,15); dumpling(x+14,131); smoke(x+13,130,frame,PEACH);
    } else {
        for(int i=0;i<3;++i) {
            int a=x-23+i*6; rect(a,top+15,1,6,STONE);
            rect(a-1,top+21,3,8-i,RED); rect(a,top+22,1,4,PINK);
        }
        rect(x+7,137,17,3,PEACH); rect(x+11,135,9,3,VERMILION);
    }
    rect(left,139,66,5,INK); rect(left,139,66,2,PEACH);
    rect(left+2,144,62,12,WOOD);
    for(int i=0;i<7;++i) rect(left+4+i*9,145,1,10,PLUM);
    rect(left+3,154,60,2,INK); rect(left+5,156,4,3,INK); rect(left+57,156,4,3,INK);
    rect(x-15,145,31,8,kind==0?TEAL:kind==1?RUST:WINE);
    sign(x-11,146,kind==0?"FISH":kind==1?"STEAM":"MEATS",kind==0?AQUA:CREAM);
    /* A stamped order tag remembers a conversation without a new HUD panel.
       The check is also a shape change, not just a different hue. */
    rect(x+23,145,6,8,INK);
    rect(x+24,146,4,6,visited?JADE:BRASS);
    if(visited) {
        plot(x+24,149,CREAM); plot(x+25,150,CREAM);
        plot(x+26,149,CREAM); plot(x+27,148,CREAM);
    } else {
        rect(x+25,147,2,1,CREAM); plot(x+25,150,INK);
    }
}

static void arched_window(int x,int y,int w,int h,Color trim,Color glass) {
    if(!sees(x-2,w+4)) return;
    rect(x+4,y,w-8,h,trim); rect(x+2,y+2,w-4,h-2,trim);
    rect(x,y+5,w,h-5,trim);
    rect(x+5,y+2,w-10,h-4,glass); rect(x+3,y+4,w-6,h-6,glass);
    rect(x+2,y+6,w-4,h-8,glass); rect(x+w/2,y+3,1,h-4,trim);
    rect(x+1,y+h/2,w-2,1,trim); rect(x-2,y+h-1,w+4,2,trim);
}

static void bath_door(int x) {
    if (!sees(x-26,52)) return;
    rect(x-23,67,45,92,DEEP); rect(x-24,65,47,4,TEAL);
    rect(x-20,62,39,4,SHADOW_TEAL); rect(x-16,60,31,2,JADE);
    rect(x-20,69,40,3,SLATE);
    arched_window(x-15,75,12,17,TEAL,ROSE); arched_window(x+3,75,12,17,TEAL,PLUM);
    rect(x-23,95,46,2,JADE); rect(x-20,97,40,5,SHADOW_TEAL);
    rect(x-18,101,36,12,INK); rect(x-16,102,32,9,TEAL);
    sign(x-9,104,"BATHS",CREAM);
    rect(x-17,114,34,43,TEAL); rect(x-13,115,26,40,DEEP);
    for(int i=0;i<5;++i) {
        rect(x-10+i*2,151-i*6,22-i*2,3,SLATE);
        rect(x-10+i*2,151-i*6,22-i*2,1,STONE);
    }
    rect(x-17,156,34,3,STONE);
    lantern(x-20,119,1); lantern(x+20,119,1);
}

static void shutter(int x,const GhState *s) {
    if (!sees(x-29,59)) return;
    rect(x-26,89,55,71,DEEP); rect(x-25,91,53,65,WOOD);
    rect(x-27,87,56,6,INK); rect(x-26,87,54,2,BRASS);
    rect(x-24,96,48,12,INK); sign(x-13,99,"KITCHEN",CREAM);
    rect(x-20,110,41,49,INK); rect(x-17,112,35,46,SHADE);
    if(s->shutter_hits<GH_WALL_HITS) {
        for(int i=0;i<9;++i) {
            int y=113+i*5, dent=s->shutter_hits && i>1 && i<7;
            Color ridge=(i&1)?STONE:SLATE;
            rect(x-17,y,35,4,SLATE); rect(x-17,y,35,1,ridge);
            rect(x-17,y+3,35,1,DEEP);
            if(dent) {
                int split=4+(i%3)*2; rect(x-split,y,2*split,5,INK);
                line(x-split,y,x-1,y+3,ridge);
                if(s->shutter_hits==1) line(x,y+3,x+split,y+1,ridge);
                else rect(x-split+1,y+3,split-3,1,BRASS);
            }
        }
        if(!s->shutter_hits) {
            line(x-11,133,x+11,140,INK); line(x-10,134,x+10,141,BRASS);
            rect(x-2,135,5,5,GOLD); plot(x,137,INK);
        }
    } else {
        rect(x-17,112,35,43,INK); rect(x-15,112,31,4,SLATE);
        rect(x-14,120,3,30,WOOD); rect(x+12,121,2,30,WOOD);
        rect(x-9,139,21,2,RUST); rect(x+4,129,6,9,TEAL);
        plot(x+6,130,AQUA); rect(x+3,128,8,1,JADE);
        for(int i=0;i<4;++i) rect(x-14+i*6,156-(i&1),5,2,SLATE);
    }
    rect(x-23,110,3,49,BRASS); rect(x+21,110,3,49,BRASS);
}
static void roof(int x,int w,int y,int kitchen) {
    if (!sees(x,w)) return;
    rect(x+2,y+4,w-4,159-y-4,DEEP);
    rect(x+5,y+8,w-10,159-y-8,kitchen?SHADOW_TEAL:PLUM);
    for(int i=8;i<w-18;i+=28) {
        arched_window(x+i,y+18,16,27,kitchen?TEAL:WOOD,kitchen?DEEP:SHADE);
        rect(x+i+3,y+26,4,1,kitchen?JADE:ROSE);
        rect(x+i+3,y+40,8,1,kitchen?JADE:BRASS);
    }
    rect(x,y,w,4,INK); rect(x,y,w,1,CREAM); rect(x+1,y+1,w-2,2,BRASS);
    rect(x+3,y+5,w-6,5,WINE);
    for(int i=7;i<w-7;i+=11) rect(x+i,y+5,2,5,BRASS);
}
static void ladder(int x) {
    if (!sees(x-5,12)) return;
    rect(x-4,94,2,65,INK); rect(x+4,94,2,65,INK);
    rect(x-3,92,2,66,BRASS); rect(x+5,92,2,66,BRASS);
    for(int y=98;y<158;y+=7) { rect(x-2,y,8,2,PEACH); rect(x-2,y+1,8,1,BRASS); }
    rect(x-4,90,3,3,BRASS); rect(x+4,90,3,3,BRASS);
}

static void sling(int x, int frame, int charge) {
    if (!sees(x-18,45)) return;
    int y=GH_ROOF, pull=charge/4;
    rect(x-9,y-3,18,3,INK); rect(x-7,y-4,14,2,BRASS);
    rect(x-3,y-20,7,17,WOOD); rect(x-2,y-19,2,15,BRASS);
    for(int i=0;i<4;++i) {
        line(x-2+i,y-16,x-11+i,y-36,WOOD);
        line(x+i,y-16,x+8+i,y-32,WOOD);
    }
    line(x-10,y-35,x-2,y-18,PEACH); line(x+10,y-32,x+2,y-17,BRASS);
    rect(x-12,y-37,6,4,BRASS); rect(x+7,y-34,6,3,PEACH);
    line(x-9,y-33,x-5-pull,y-22+pull/2,RED);
    line(x-9,y-32,x-5-pull,y-21+pull/2,PINK);
    line(x-5-pull,y-22+pull/2,x+9,y-31,RED); rect(x-7-pull,y-22+pull/2,5,3,INK);
    rect(x+15,y-15,2,14,WOOD); rect(x+16,y-16,10,5,(frame/16&1)?PEACH:GOLD);
    plot(x+25,y-14,INK);
}
static void pot(int x,int frame,int won) {
    if (!sees(x-21,44)) return;
    int y=GH_ROOF;
    rect(x-14,y-4,6,4,INK); rect(x+9,y-4,6,4,INK);
    for(int i=0;i<5;++i) {
        int h=(frame/6+i*9)%5;
        rect(x-10+i*5,y-5-h,3,4+h,VERMILION); plot(x-9+i*5,y-6-h,GOLD);
    }
    rect(x-17,y-18,34,9,INK); rect(x-15,y-17,30,12,INK); rect(x-11,y-6,22,3,INK);
    rect(x-15,y-17,29,7,TEAL); rect(x-13,y-10,25,3,SHADOW_TEAL);
    rect(x-13,y-16,2,5,JADE); rect(x-10,y-12,3,2,JADE);
    rect(x-21,y-20,5,5,TEAL); rect(x+16,y-20,5,5,TEAL);
    rect(x-17,y-22,34,5,INK); rect(x-14,y-22,28,3,BRASS);
    rect(x-13,y-21,26,2,won?AQUA:PINK); smoke(x-6,y-25,frame,LILAC);
    /* The impossible stew looks back: two eyestalks and an arm over the lip. */
    int bob=(frame/20)&1;
    line(x-5,y-20,x-7,y-31-bob,TEAL); disk(x-7,y-32-bob,3,JADE);
    rect(x-8,y-33-bob,3,2,CREAM); plot(x-7,y-33-bob,INK);
    line(x+3,y-20,x+5,y-27+bob,TEAL); disk(x+5,y-28+bob,2,AQUA); plot(x+6,y-28+bob,INK);
    for(int i=0;i<3;++i) {
        line(x+8,y-22+i,x+13,y-25+i,JADE); line(x+13,y-25+i,x+18,y-19+i,JADE);
        line(x+18,y-19+i,x+20,y-23+i,JADE);
    }
}

static void shipping_crate(int x,int y,int w,int h) {
    rect(x,y,w,h,INK); rect(x+1,y+1,w-2,h-2,WOOD);
    for(int j=3;j<h-2;j+=4) rect(x+2,y+j,w-4,1,PLUM);
    rect(x+1,y+1,w-2,1,BRASS); rect(x+1,y+2,2,h-4,BRASS);
    line(x+2,y+h-3,x+w-4,y+2,BRASS); plot(x+2,y+2,GOLD);
    rect(x+w-3,y+2,1,h-4,RUST);
}
static void supply_cart(int x) {
    if(!sees(x-31,64)) return;
    /* Loading yard below the rooftop gap. A tied canvas roll and stacked eel
       boxes echo the street stalls without suggesting another open counter. */
    rect(x-25,149,51,4,INK); rect(x-25,149,51,1,BRASS);
    line(x+22,148,x+31,143,WOOD); line(x+22,147,x+31,142,BRASS);
    for(int i=-1;i<=1;i+=2) {
        disk(x+i*17,155,4,INK); disk(x+i*17,155,2,SLATE); plot(x+i*17,155,PEACH);
    }
    shipping_crate(x-23,135,22,14); shipping_crate(x-21,124,17,11);
    shipping_crate(x,139,24,10); shipping_crate(x+3,127,18,12);
    rect(x-14,119,34,6,TEAL); rect(x-12,118,29,2,JADE);
    rect(x-15,120,5,4,SHADOW_TEAL); rect(x-14,120,3,1,AQUA);
    rect(x-5,118,2,7,BRASS); rect(x+11,118,2,7,BRASS);
    fish(x+7,132,BRASS,PEACH);
}

static void wharf_door(int x,int open) {
    if(!sees(x-12,25))return;
    rect(x-12,112,25,47,INK);rect(x-10,114,21,42,TEAL);
    rect(x-7,118,15,38,DEEP);rect(x-10,111,21,9,BRASS);
    sign(x-9,113,"PIER",INK);
    if(!open){for(int j=0;j<5;++j)rect(x-6+j*3,121,1,35,SLATE);
        rect(x-3,138,7,5,GOLD);}
    else {line(x-5,132,x+4,132,AQUA);line(x+1,129,x+4,132,AQUA);
        line(x+1,135,x+4,132,AQUA);}
    rect(x-12,156,25,3,STONE);
}
static void market(const GhState *s) {
    int cam=s->camera;
    city_layer(cam,s->frame,1); back_street(cam,s->frame); festoon(cam);
    /* Three discrete street fronts, followed by the walk-through loading dock. */
    stall(GH_STALL_A-cam,0,s->frame,s->visits&1);
    stall(GH_STALL_B-cam,1,s->frame,s->visits&2);
    bath_door(GH_BATH_DOOR-cam);
    stall(GH_STALL_C-cam,2,s->frame,s->visits&4);
    roof(374-cam,120,GH_ROOF,1); shutter(GH_SHUTTER-cam,s);
    ladder(GH_LADDER-cam); sling(GH_SLING-cam,s->frame,s->charge);
    supply_cart(534-cam);
    roof(GH_LANDING-cam,161,GH_ROOF,0);
    int x=GH_LANDING-cam;
    rect(x+2,67,2,28,BRASS); rect(x+4,67,17,9,TEAL);
    rect(x+4,67,18,1,JADE); sign(x+6,69,"LAND",CREAM);
    lantern(x+9,57,1); pot(GH_POT-cam,s->frame,s->won);
    wharf_door(GH_WHARF_DOOR-cam,s->won);
    pavement(cam,0);
    /* Merchant's handcart and boxes frame the start of the street. */
    x=10-cam;
    rect(x-12,138,22,16,WOOD); rect(x-12,137,22,2,BRASS); rect(x-13,146,24,2,INK);
    line(x-10,140,x+7,152,BRASS); disk(x-7,156,3,INK); disk(x+7,156,3,INK);
    rect(x-9,135,9,3,TEAL); fish(x,134,JADE,AQUA);
    if(cam<60){
        int a=26-cam;
        rect(a-20,97,3,44,INK);rect(a-19,98,1,41,BRASS);
        rect(a-23,88,46,17,INK);rect(a-22,89,44,1,GOLD);
        sign(a-19,93,"DISTRICTS",CREAM);
        for(int i=0;i<5;++i)rect(a-20+i*9,101,5,2,TEAL);
        if(gh_wreck_entrance(s)){
            int b=107+(s->frame/12&1);
            line(a-3,b,a+1,b+4,GOLD);line(a+1,b+4,a+5,b,GOLD);
        }
    }
}

static void sconce(int x,int y,int frame) {
    if(!sees(x-5,11)) return;
    rect(x-2,y+2,5,12,WOOD); rect(x-5,y+4,11,2,BRASS);
    rect(x-3,y+2,7,2,GOLD); disk(x,y-1,4,GOLD); disk(x,y-2,2,CREAM);
    plot(x+(frame/10&1),y-5,PEACH); rect(x-1,y+6,3,4,BRASS);
}

static void bath_wall(int cam) {
    static const Color tile[] = {C(0x8c6569),C(0x876268),C(0x946e71),C(0x89666d),
                                 C(0xa37d79),C(0x9d7574),C(0xa27a76),C(0xab827b)};
    rect(0,0,256,160,C(0x785960));
    for(int j=0;j<14;++j) {
        int y=j*12-5, offset=(j&1)*9;
        GhVisibleSpan span=visible_repeats(cam,18,-offset,18,32);
        for(int i=span.first;i<span.end;++i) {
            int x=i*18-offset-cam;
            if(!sees(x,18)) continue;
            unsigned n=pattern((unsigned)(j*39+i));
            int phase=(i*18+72)%76, warm=phase<22 && j>=3 && j<7;
            Color col=warm ? ((n&1u)?C(0xa57b76):C(0x9c7471)) : tile[(j>8?4:0)+(n&3)];
            rect(x+1,y+1,17,11,col);
            rect(x+2,y+1,15,1,j>8?C(0xb68a82):C(0x9b7678));
            if ((n&15u)==0) line(x+10,y+5,x+13,y+8,j>8?ROSE:TWILIGHT);
        }
    }
    /* Ribbed cove ceiling. Narrow fluted piers separate the window bays. */
    for(int i=-1;i<8;++i) {
        int x=i*76-cam+61;
        if(!sees(x-40,83)) continue;
        for(int j=0;j<7;++j) {
            int a=x-36+j*5, drop=j<4?j*3:(6-j)*3;
            rect(a,1+drop,6,2,C(0x9d7673));
            rect(a,drop,6,1,C(0xb28a7f));
        }
        rect(x-2,34,7,45,C(0x9e7775)); rect(x-1,34,2,42,C(0xb0867c));
        rect(x+3,35,1,39,C(0x795d65));
        rect(x-4,34,11,3,BRASS); rect(x-3,36,9,2,C(0xbc8d79));
        rect(x-3,73,9,2,C(0xb18b7e));
        for(int j=0;j<4;++j) {
            int a=x-27+j*10;
            plot(a,21,ROSE); plot(a+1,20,ROSE); plot(a+2,21,ROSE); plot(a+1,22,ROSE);
        }
    }
    /* Celadon and ochre mosaic bands around the old thermal hall. */
    rect(0,27,256,6,TEAL); rect(0,27,256,1,JADE); rect(0,32,256,1,BRASS);
    rect(0,119,256,5,SHADOW_TEAL); rect(0,120,256,2,JADE);
    rect(0,146,256,13,TEAL); rect(0,146,256,2,JADE);
    GhVisibleSpan mosaic=visible_repeats(cam,9,0,4,61);
    for(int i=mosaic.first;i<mosaic.end;++i) {
        int x=i*9-cam;
        plot(x,29,CREAM); plot(x+1,30,CREAM); plot(x+2,29,CREAM);
        rect(x+3,122,2,1,GOLD); rect(x,149,1,8,JADE);
    }
}

/* Tall clerestory windows with stepped masonry arches and leaded fanlights. */
static void bath_window(int x,int y,int w,int h,int warm) {
    if(!sees(x-4,w+8)) return;
    Color edge=warm?RUST:TEAL, light=warm?PEACH:AQUA;
    arched_window(x-2,y-1,w+4,h+3,WOOD,BRASS);
    arched_window(x,y+1,w,h,edge,SHADOW_TEAL);
    int mid=x+w/2;
    rect(x+3,y+9,w-6,h-13,SLATE); rect(x+4,y+10,w-8,h-16,TEAL);
    for(int i=3;i<w-3;i+=7) {
        int t=(i%3)*3;
        rect(x+i,y+15+t,4,h-19-t,SHADOW_TEAL);
        rect(x+i,y+11+t,3,3,JADE);
    }
    /* Amber glass lozenges and a fan at the arch head. */
    for(int i=-1;i<=1;++i) {
        int a=mid+i*8;
        plot(a,y+13,PEACH); rect(a-1,y+14,3,1,warm?GOLD:JADE); plot(a,y+15,PEACH);
    }
    rect(mid-1,y+4,2,h-4,edge); rect(x+2,y+17,w-4,2,edge);
    line(mid,y+17,x+5,y+6,edge); line(mid,y+17,x+w-6,y+6,edge);
    rect(x+3,y+9,2,h-13,light); rect(mid+2,y+6,2,4,JADE);
    rect(x-3,y+h,w+6,2,PEACH); rect(x-1,y+h+2,w+2,2,WOOD);
}

static void gallery(const GhState *s) {
    int cam=s->camera;
    int x=72-cam, end=470-cam;
    rect(x,95,399,7,WOOD); rect(x,95,399,2,CREAM);
    rect(x,97,399,2,BRASS); rect(x,101,399,2,PLUM);
    for(int i=0;i<12;++i) {
        int a=x+i*36;
        if(!sees(a-4,40)) continue;
        rect(a-1,75,3,20,TEAL); rect(a-2,74,5,3,BRASS);
        rect(a-2,102,6,3,BRASS); rect(a,105,3,3,WOOD);
        if (i==11) continue;
        rect(a+2,79,32,2,TEAL);
        for(int j=1;j<5;++j) {
            int b=a+j*7;
            rect(b,81,1,14,TEAL); plot(b-1,84,TEAL); plot(b+1,84,TEAL); rect(b-1,88,3,2,BRASS);
        }
    }
    rect(end-1,75,3,20,TEAL);
    /* A scallop-shell canopy identifies the destination above the steam. */
    x=GH_BALCONY-cam;
    rect(x-28,45,3,50,SHADOW_TEAL); rect(x+27,45,3,50,SHADOW_TEAL);
    for(int j=0;j<13;++j) {
        int inset=2*(12-j);
        rect(x-32+inset,37+j,65-inset*2,1,j%4==0?JADE:TEAL);
    }
    rect(x-32,49,65,3,BRASS); lantern(x+22,60,1);
    rect(x-17,54,35,10,WOOD); sign(x-13,57,"BALCONY",CREAM);
}
static void wall_mirror(int x,int y) {
    if(!sees(x-10,21)) return;
    rect(x-8,y,17,25,BRASS); rect(x-10,y+2,21,21,BRASS);
    rect(x-7,y+2,15,20,TEAL); rect(x-8,y+5,17,15,JADE);
    line(x-7,y+12,x-1,y+6,AQUA); line(x-5,y+15,x+4,y+6,AQUA);
    rect(x-5,y+23,11,2,WOOD);
}
static void towel_rack(int x,int bare) {
    rect(x-12,111,25,6,WOOD); rect(x-12,111,25,1,PEACH);
    for(int j=0;j<3;++j) { rect(x-9+j*9,113,2,5,BRASS); plot(x-8+j*9,113,CREAM); }
    rect(x-11,117,7,16,TEAL); rect(x-10,117,2,14,JADE); rect(x-11,129,7,2,AQUA);
    if(bare) {
        rect(x,116,10,19,CREAM); rect(x+2,117,2,15,PEACH); rect(x,131,10,2,TEAL);
    }
    rect(x-15,145,30,3,BRASS); rect(x-15,148,30,2,WOOD);
    rect(x-13,149,3,10,WOOD); rect(x+10,149,3,10,WOOD);
    rect(x+3,142,9,3,JADE); rect(x+3,142,9,1,AQUA);
}

/* Expose a real recess behind the rubbing masonry, down to the passage sill. */
static void dumbwaiter(int x,const GhState *s) {
    if(!sees(x-33,66)) return;
    int left=x-22, right=x+22;
    rect(x-29,107,59,52,WOOD); rect(x-27,105,55,55,C(0xe0b298));
    rect(x-24,110,49,49,DEEP); rect(left,112,45,47,INK);
    rect(left+2,113,7,44,DEEP); rect(right-6,113,5,44,SHADE);
    rect(x-9,112,1,37,PLUM); rect(x+9,112,1,37,PLUM);
    rect(x-7,114,13,2,WOOD); rect(x-4,121,7,1,WOOD); rect(x-12,144,24,3,SHADE);
    rect(x-17,153,34,3,DEEP);
    int hits=s->brick_hits;
    if (hits < GH_WALL_HITS) {
        const Color bricks[]={C(0xa45353),C(0xb35f54),C(0x964c50),C(0xba6659),C(0xa8544f)};
        for(int row=0;row<8;++row) {
            int yy=112+row*6;
            for(int j=-1;j<5;++j) {
                int a=left+j*14+(row&1)*7, b=a+14;
                int center=a+7-x;
                if(a<left) a=left;
                if(b>right+1) b=right+1;
                if(a>=b) continue;
                if(hits==2 && (row>=2 && row<=6) && center>=-8 && center<=10) continue;
                Color col=bricks[(row*7+j+6)%5];
                rect(a,yy,b-a,6,C(0xefc7a4));
                rect(a+1,yy+1,b-a-1,4,col);
                rect(a+2,yy+1,b-a-3,1,C(0xc77c69));
                rect(a+2,yy+4,b-a-3,1,C(0x934c4b));
                if ((row+j)%3==0 && b-a>6) rect(a+4,yy+2,2,1,C(0xc77c69));
            }
        }
        if (hits) {
            int px=x+2,py=113;
            static const signed char breaks[]={-4,-1,-7,1,-5,-3,4,-1,5,2};
            for(int i=0;i<10;++i) {
                int tx=px+breaks[i], ty=py+4;
                line(px,py,tx,ty,INK); line(px+1,py,tx+1,ty,DEEP); px=tx;py=ty;
            }
            line(x-8,132,x-17,128,INK); line(x-17,128,x-19,124,INK);
            line(x-13,141,x,145,INK); line(x,145,x+4,144,INK);
        }
    }
    /* Limestone jambs, missing corners, nameboard and a cracked keystone. */
    for(int i=0;i<6;++i) {
        int yy=112+i*8;
        rect(x-29,yy,6,7,(i&1)?C(0xd5aa90):C(0xe4bea2));
        rect(x+24,yy,6,7,(i&1)?C(0xe4bea2):C(0xd5aa90));
        rect(x-29,yy,1,6,CREAM); rect(x+24,yy,1,7,WOOD);
    }
    rect(x-32,105,64,6,PEACH); rect(x-30,103,60,3,CREAM);
    rect(x-28,103,56,8,WOOD); sign(x-19,105,"DUMBWAITER",CREAM);
    plot(x-31,108,WOOD); rect(x-29,125,2,2,PLUM); plot(x+28,136,RUST);
    line(x-29,137,x-32,134,WOOD); line(x-32,134,x-34,135,WOOD);
    rect(x-30,157,6,2,BRASS); rect(x+24,157,7,2,BRASS);
    if(hits) for(int i=0;i<hits*3;++i) {
        int a=x-23+((i*19)%43), yy=157-(i%2);
        rect(a,yy,3+i%3,2,RUST); rect(a+1,yy,2,1,PEACH);
    }
}

static void kitchen_wall(int x,int w,int frame) {
    if(!sees(x,w)) return;
    rect(x,104,w,55,DEEP); rect(x+1,106,w-1,51,SHADOW_TEAL);
    for(int j=0;j<6;++j) {
        const int stagger=(j&1)*7;
        int first=0;
#ifndef GH_REFERENCE_SCENERY_BOUNDS
        /* The last pixel of each brick mark is at a+7. Jump directly
           to the first potentially visible mark, preserving its phase. */
        if(x+stagger < -7)first=((-7-x-stagger+15)/16)*16;
#endif
        for(int i=first;i<w;i+=16) {
            int a=x+i+stagger;
#ifndef GH_REFERENCE_SCENERY_BOUNDS
            if(a>=GH_WIDTH)break;
#endif
            if(a<x+w-7) { rect(a,110+j*8,7,1,TEAL); plot(a+7,111+j*8,TEAL); }
        }
    }
    for(int j=0;j<3;++j) {
        int a=x+10+j*70;
        if (a+35>=x+w) break;
#ifndef GH_REFERENCE_SCENERY_BOUNDS
        /* Entire rack, cookware, table and drifting steam fit within
           [a-1,a+42). Keep partial silhouettes at either screen edge. */
        if(!sees(a-1,43))continue;
#endif
        rect(a,112,32,2,BRASS);
        for(int i=0;i<3;++i) {
            int h=4+(i%2)*3; rect(a+3+i*10,114,1,h,BRASS);
            disk(a+3+i*10,116+h,3,TEAL); rect(a+2+i*10,115+h,2,1,JADE);
        }
        rect(a-1,142,43,4,WOOD); rect(a-1,142,43,1,BRASS);
        rect(a,146,3,13,INK); rect(a+36,146,3,13,INK);
        rect(a+13,135,12,7,TEAL); rect(a+12,134,14,2,JADE);
        smoke(a+15,133,frame,STONE);
    }
}
static void steam_vent(int x,int frame) {
    if(!sees(x-24,48)) return;
    rect(x-11,155,23,4,INK); rect(x-11,154,23,2,BRASS);
    for(int i=0;i<6;++i) plot(x-8+i*3,155,CREAM);
    for(int j=0;j<9;++j) {
        int rise=(frame/2+j*11)%83;
        int zig=(rise+j*13)%24; if(zig>12) zig=24-zig;
        int a=x+(j%3)*6-8+zig-6, y=152-rise;
        Color vapor=j%3==0?AQUA:j%3==1?JADE:STONE;
        line(a,y,a+3,y-3,vapor); rect(a+3,y-5,2,3,vapor); line(a+3,y-5,a+1,y-7,vapor);
    }
}
static void bath_shell(int cam) {
    bath_wall(cam);
    for(int i=0;i<7;++i)bath_window(8+i*76-cam,37,43,32,(i&1));
}
static void baths(const GhState *s) {
    int cam=s->camera;
#if defined(GH_REFERENCE_SCENERY_BOUNDS) || defined(GH_REFERENCE_RASTER_CLIP)
    bath_shell(cam);
#else
    /* The opening pan visits many adjacent positions for only two
       frames. A full capture there costs more than repainting the wall. */
    int same=scenery.set==SET_BATH && scenery.key==cam;
    if(s->bench_ticks>GH_BENCH_GREETING || !restore_set(SET_BATH,cam,160)){
        bath_shell(cam);
        if(same && s->bench_ticks<=GH_BENCH_GREETING)capture_set(160);
    }
#endif
    /* The lamps are in the gaps between the windows. */
    for(int i=0;i<7;++i)sconce(65+i*76-cam,51,s->frame);
    /* Wide arched door at the foot of the gallery. */
    int x=GH_BATH_EXIT-cam;
    arched_window(x-16,108,32,51,BRASS,INK);
    rect(x-12,119,24,38,DEEP); rect(x-8,123,16,31,SHADE);
    rect(x-12,156,24,3,STONE); rect(x-7,127,1,26,PLUM); plot(x+5,143,GOLD);
    sign(x-7,114,"EXIT",CREAM); sconce(x-23,123,s->frame);
    towel_rack(GH_TOWEL-cam,s->bath_bare);
    x=107-cam;
    rect(x-3,143,7,1,CREAM); rect(x-2,140,2,3,PEACH); plot(x-2,139,GOLD);
    rect(x+1,137,2,6,CREAM); plot(x+1,136,GOLD); rect(x-4,144,9,2,BRASS);
    rect(x,146,2,11,WOOD); rect(x-2,157,6,1,WOOD);
    x=GH_BATHER-cam;
    wall_mirror(x+5,108); rect(x-31,149,54,10,SHADOW_TEAL);
    rect(x-31,147,54,2,CREAM); rect(x-28,145,46,2,JADE);
    for(int i=0;i<4;++i) rect(x-27+i*11,146,6,1,AQUA);
    kitchen_wall(239-cam,273,s->frame);
    gallery(s); dumbwaiter(GH_BRICKS-cam,s);
    steam_vent(GH_VENT-cam,s->frame); pavement(cam,1);
}

/* Lantern Wharf: a fully walkable harbor district. Clipped primitives
   make the water and cranes animated without another framebuffer. */
static void wharf_gate(int x,int hits,int variant) {
    if(!sees(x-18,37))return;
    Color trim=variant?TEAL:BRASS, metal=variant?SLATE:WOOD;
    rect(x-18,101,37,6,INK);rect(x-17,101,35,2,trim);
    rect(x-16,106,4,53,DEEP);rect(x+13,106,4,53,DEEP);
    rect(x-15,108,1,49,trim);rect(x+14,108,1,49,trim);
    if(hits<GH_WALL_HITS) {
        rect(x-11,110,24,47,SHADE);
        for(int i=0;i<6;++i) {
            int a=x-10+i*4;
            rect(a,111,3,45,metal);rect(a,112,1,43,STONE);
        }
        rect(x-11,129,24,3,INK);rect(x-10,130,22,1,trim);
        if(hits>0){line(x-8,118,x+7,131,INK);line(x+7,131,x-5,145,INK);}
        if(hits>1){rect(x-4,127,9,13,INK);line(x-7,147,x+8,140,GOLD);}
    }else{
        rect(x-11,110,24,4,metal);
        for(int k=0;k<5;++k)rect(x-11+k*5,155-k%2,4,3,k%2?SLATE:metal);
    }
    lantern(x-15,93,variant);
}
static void wharf_tag(int x,int y,int found) {
    if(!sees(x-9,19))return;
    rect(x-8,y-13,17,13,INK);rect(x-6,y-12,13,10,WOOD);
    rect(x-5,y-11,11,7,found?JADE:GOLD);
    if(found){line(x-3,y-8,x-1,y-6,CREAM);line(x-1,y-6,x+4,y-10,CREAM);}
    else{rect(x-3,y-9,7,1,INK);rect(x-3,y-7,5,1,INK);}
    rect(x-9,y-2,19,2,BRASS);
}
static void suspended_deck(int x) {
    int left=x-GH_DECK_HALF_WIDTH,right=x+GH_DECK_HALF_WIDTH;
    if(!sees(left,right-left+1))return;
    line(x,GH_ROOF-35,left+2,GH_ROOF,BRASS);
    line(x,GH_ROOF-35,right-2,GH_ROOF,BRASS);
    rect(x-1,GH_ROOF-48,3,14,SHADOW_TEAL);
    disk(x,GH_ROOF-35,3,INK);disk(x,GH_ROOF-35,1,GOLD);
    rect(left,GH_ROOF,right-left+1,5,WOOD);
    rect(left,GH_ROOF,right-left+1,1,CREAM);
    rect(left,GH_ROOF+4,right-left+1,1,INK);
    for(int bolt=left+2;bolt<right;bolt+=7)plot(bolt,GH_ROOF+2,GOLD);
}
static void fog_bell(const GhState *s,int x) {
    if(!sees(x-18,37))return;
    int y=GH_ROOF-49;
    rect(x+10,y-3,4,GH_ROOF-y+3,WOOD);
    rect(x-3,y-5,18,4,INK);
    line(x+5,y-1,x+11,y+6,BRASS);
    int swing=0;
    if(s->bell_ring_ticks){
        static const int arc[8]={0,2,3,2,0,-2,-3,-2};
        int elapsed=GH_BELL_RING_TICKS-s->bell_ring_ticks;
        swing=arc[(elapsed/2)%8]*s->bell_ring_ticks/GH_BELL_RING_TICKS;
    }
    line(x,y-1,x+swing,y+4,INK);
    x+=swing;
    disk(x,y+7,5,BRASS);rect(x-5,y+7,11,5,GOLD);
    rect(x-3,y+5,2,5,CREAM);
    rect(x-8,y+11,17,3,BRASS);rect(x-7,y+14,15,2,INK);
    if(s->wharf_bell==GH_BELL_FITTED)disk(x+swing,y+16,2,GOLD);
}
static void wharf(const GhState *s) {
    int cam=s->camera,frame=s->frame;
    city(cam,frame);
    rect(0,82,GH_WIDTH,77,C(0x354e62));
    for(int j=0;j<9;++j) {
        int y=88+j*8;
        rect(0,y,GH_WIDTH,2,j%2?C(0x395f68):C(0x426b73));
        for(int x=-((cam/3+frame/5+j*13)%37);x<GH_WIDTH;x+=37)
            rect(x,y+3,8+j%5,1,j%3?JADE:SLATE);
    }
    /* Four distant freighters and gantry cranes. */
    for(int k=0;k<4;++k) {
        int x=35+k*160-cam/3;
        if(!sees(x-35,120))continue;
        rect(x-35,95,112,8,DEEP);rect(x-25,103,92,5,SHADOW_TEAL);
        rect(x-16,83,30,12,SLATE);rect(x-13,85,22,2,STONE);
        rect(x+22,68,3,27,INK);rect(x+21,68,38,3,DEEP);
        line(x+23,68,x+44,54,DEEP);line(x+44,54,x+58,69,DEEP);
        rect(x+56,72,1,14,INK);rect(x+54,85,5,3,WOOD);
        for(int j=0;j<4;++j)rect(x-12+j*6,88,2,3,GOLD);
    }
    int beacon=GH_SIGNAL-cam;
    if(sees(beacon-75,151)){
        rect(beacon-8,44,17,39,DEEP);rect(beacon-10,42,21,4,BRASS);
        rect(beacon-5,31,11,12,SLATE);rect(beacon-3,33,7,7,s->wharf_done?AQUA:GOLD);
        rect(beacon-7,29,15,3,INK);
        if(s->wharf_done){
            int beam=(frame/5)%32;
            line(beacon,36,beacon-35-beam,29,JADE);
            line(beacon,36,beacon+35+beam,43,JADE);
        }
    }
    rect(0,153,GH_WIDTH,6,DEEP);rect(0,153,GH_WIDTH,2,BRASS);
    for(int x=-(cam%23);x<GH_WIDTH;x+=23){rect(x,154,2,5,WOOD);plot(x+4,155,GOLD);}
    wharf_door(GH_WHARF_EXIT-cam,1);
    {int x=GH_TOWN_WHARF-cam;
        rect(x-7,GH_GROUND-26,15,26,TEAL);rect(x-5,GH_GROUND-23,11,23,UI_INK);
        rect(x-10,GH_GROUND-35,21,8,WOOD);gh_text(surface,x-9,GH_GROUND-33,"HUB",GOLD,1);
        plot(x+3,GH_GROUND-12,GOLD);}
    int board=GH_CONTACT_BOARD-cam;
    if(sees(board-16,33)){
        rect(board-15,113,31,39,DEEP);rect(board-14,114,29,2,BRASS);
        rect(board-11,119,23,22,WOOD);
        for(int j=0;j<3;++j)rect(board-9,121+j*6,19,3,s->wharf_done?AQUA:STONE);
        rect(board-9,152,3,7,WOOD);rect(board+7,152,3,7,WOOD);
        sign(board-15,107,"CONTACTS",CREAM);
    }
    wharf_door(GH_STORY_GATE-cam,s->wharf_done);
    sign(GH_STORY_GATE-cam-9,108,"NEXT",GOLD);
    int x=GH_FOREMAN-cam;
    if(sees(x-24,48)){
        rect(x-21,120,43,39,DEEP);rect(x-23,118,47,5,TEAL);
        sign(x-16,120,"OFFICE",CREAM);
        rect(x-16,126,33,15,SHADE);vendor(x,128,2,frame);
        rect(x-19,146,39,4,BRASS);rect(x-17,150,35,9,WOOD);
    }
    for(int k=0;k<6;++k) {
        int a=159+k*111-cam;
        if(sees(a,35)){
            shipping_crate(a,137,23,16);shipping_crate(a+9,125,20,12);
        }
    }
    wharf_gate(GH_GATE_A-cam,s->wharf_gate_a,0);
    wharf_gate(GH_GATE_B-cam,s->wharf_gate_b,1);
    int mast=GH_CLAPPER_RACK-27-cam,boom_end=GH_SLING_DECK+5-cam;
    if(sees(mast-3,boom_end-mast+5)){
        rect(mast-2,GH_ROOF-65,5,GH_GROUND-GH_ROOF+65,SHADOW_TEAL);
        rect(mast-1,GH_ROOF-65,1,GH_GROUND-GH_ROOF+65,STONE);
        line(mast,GH_ROOF-65,boom_end,GH_ROOF-51,SLATE);
        rect(mast-3,GH_ROOF-51,boom_end-mast+5,4,INK);
        rect(mast-3,GH_ROOF-51,boom_end-mast+5,1,BRASS);
        line(mast+2,GH_ROOF-31,mast+17,GH_ROOF-47,SHADOW_TEAL);
    }
    suspended_deck(GH_SLING_DECK-cam);
    x=GH_CLAPPER_RACK-cam;
    suspended_deck(x);
    if(sees(x-14,29)){
        rect(x-12,GH_ROOF-20,3,20,WOOD);
        rect(x-13,GH_ROOF-22,22,4,INK);
        rect(x-1,GH_ROOF-18,3,3,BRASS);
        if(s->wharf_bell==GH_BELL_MISSING){
            rect(x,GH_ROOF-15,2,6,GOLD);
            disk(x+1,GH_ROOF-9,3,GOLD);plot(x,GH_ROOF-10,CREAM);
        }
    }
    x=GH_CATWALK_LEFT-cam;
    int width=GH_CATWALK_RIGHT-GH_CATWALK_LEFT+1;
    if(sees(x,width)){
        rect(x,GH_ROOF,width,4,INK);rect(x,GH_ROOF,width,1,CREAM);
        rect(x+1,GH_ROOF+1,width-2,2,BRASS);
        for(int j=0;j<width;j+=15){
            rect(x+j,GH_ROOF+4,2,GH_GROUND-GH_ROOF-4,SHADOW_TEAL);
            line(x+j,GH_ROOF+4,x+j+12,GH_ROOF+17,TEAL);
        }
    }
    ladder(GH_WHARF_LADDER-cam);
    wharf_tag(GH_TAG_A-cam,GH_ROOF,s->wharf_tags&1);
    fog_bell(s,GH_FOG_BELL-cam);
    wharf_tag(GH_TAG_B-cam,GH_GROUND,s->wharf_tags&2);
    if(s->story_done==GH_CHAPTERS){
        int wx=GH_WATCH_BOARD-cam;
        if(sees(wx-23,47)){
            rect(wx-19,115,39,38,DEEP);rect(wx-20,114,41,3,TEAL);
            sign(wx-19,106,"WATCH",GOLD);
            rect(wx-15,121,31,22,WOOD);
            unsigned cleared=gh_watch_completed_mask(s);
            for(int i=0;i<GH_WATCH_COUNT;++i)
                rect(wx-12+(i%4)*7,123+(i/4)*5,5,4,
                    (s->watch_gold&(1u<<i))?GOLD:(cleared&(1u<<i))?AQUA:STONE);
            rect(wx-13,153,3,6,WOOD);rect(wx+10,153,3,6,WOOD);
        }
    }
    x=GH_SIGNAL-cam;
    if(sees(x-14,30)){
        rect(x-13,145,27,14,WOOD);rect(x-12,145,25,2,BRASS);
        rect(x-2,103,5,43,TEAL);rect(x-7,101,15,10,INK);
        disk(x,105,5,s->wharf_done?AQUA:STONE);
        disk(x,105,2,s->wharf_done?CREAM:SLATE);
        sign(x-12,149,"SIGNAL",CREAM);
    }
    pavement(cam,0);
}

/* The ten district palettes and landmark families share the same renderer.
   Only visible props are emitted. Worksites contain no second image buffer. */
static const Color work_wall[GH_CHAPTERS]={
    C(0x775264),C(0x42626a),C(0x536d8a),C(0x5b7185),C(0x665d5b),
    C(0x37676f),C(0x85534d),C(0x526b53),C(0x5c5475),C(0x925d70)
};
static const Color work_trim[GH_CHAPTERS]={
    PEACH,JADE,AQUA,LILAC,BRASS,AQUA,VERMILION,JADE,LILAC,GOLD
};
static void district_prop(int x,int theme,int index,int frame) {
    if(!sees(x-10,85))return;
    Color base=work_wall[theme],trim=work_trim[theme];
    int y=82+(index%3)*5;
    rect(x,y,67,77-(y-82),DEEP);
    rect(x+2,y+2,63,75-(y-82),base);
    rect(x-2,y-2,71,4,INK);rect(x,y-1,67,1,trim);
    switch(theme){
    case 0: /* canvas market fronts */
        for(int j=0;j<6;++j)rect(x+3+j*10,y+12,8,8,j%2?RED:trim);
        break;
    case 1: /* harbor sheds and crane silhouette */
        rect(x+12,y-15,3,17,SLATE);line(x+13,y-15,x+47,y-24,SLATE);
        rect(x+46,y-23,2,20,BRASS);
        break;
    case 2: /* refrigerated warehouse vents */
        for(int j=0;j<3;++j){
            int cx=x+13+j*19,cy=y+18;
            disk(cx,cy,7,INK);disk(cx,cy,6,STONE);
            int a=(frame/6+j)&3;
            line(cx-4,cy+(a==0?-4:a==1?0:4),cx+4,cy+(a==0?4:a==1?0:-4),AQUA);
        }
        break;
    case 3: /* tall glass bays */
        for(int j=0;j<3;++j)arched_window(x+5+j*19,y+8,15,36,SLATE,AQUA);
        break;
    case 4: /* rail car windows and steel axle */
        rect(x+4,y+8,59,34,SLATE);
        for(int j=0;j<4;++j)rect(x+8+j*13,y+13,9,10,trim);
        disk(x+15,y+44,5,INK);disk(x+51,y+44,5,INK);
        break;
    case 5: /* pipe network and pressure gauges */
        rect(x+10,y+5,7,48,TEAL);rect(x+44,y+5,7,48,TEAL);
        rect(x+10,y+24,41,6,TEAL);
        disk(x+30,y+16,8,INK);disk(x+30,y+16,6,CREAM);
        line(x+30,y+16,x+31+(frame/10)%4,y+12,RED);
        break;
    case 6: /* hot furnaces */
        rect(x+12,y-18,9,20,STONE);rect(x+46,y-12,9,14,STONE);
        for(int j=0;j<3;++j){
            rect(x+5+j*20,y+14,17,31,INK);
            rect(x+8+j*20,y+19,11,20,((frame/9+j)&1)?RUST:VERMILION);
        }
        break;
    case 7: /* rooftop planting beds */
        for(int j=0;j<4;++j){
            int a=x+8+j*15;
            rect(a,y+23,10,13,WOOD);rect(a+4,y+8,2,17,JADE);
            disk(a+3,y+9,5,TEAL);disk(a+7,y+13,5,JADE);
        }
        break;
    case 8: /* highrise facade */
        rect(x+9,y-32,49,34,base);rect(x+11,y-33,45,2,trim);
        for(int j=0;j<3;++j)for(int k=0;k<5;++k)
            rect(x+13+j*15,y-27+k*13,8,8,(index+j+k)%3?SHADE:trim);
        break;
    default: /* banquet hall awnings and chandeliers */
        for(int j=0;j<3;++j){
            arched_window(x+5+j*20,y+5,17,36,BRASS,WINE);
            disk(x+13+j*20,y+15,3,GOLD);
        }
        rect(x+4,y+44,59,3,trim);
        break;
    }
    rect(x+4,y+52,59,3,INK);
    for(int j=0;j<4;++j)rect(x+5+j*15,y+56,2,12,trim);
}
/* Repair sectors are enterable industrial interiors. All effects use the
   shared surface and visible span, rather than another texture or grid. */
static void repair_room(const GhState *s,Color trim) {
    int cam=s->camera,theme=s->site.theme,frame=s->frame;
    rect(0,0,GH_WIDTH,GH_HEIGHT,DEEP);
    rect(0,19,GH_WIDTH,4,SLATE);rect(0,24,GH_WIDTH,1,trim);
    for(int y=29;y<149;y+=15){
        rect(0,y,GH_WIDTH,1,SHADE);
        int shift=(y/15&1)?16:0;
        for(int x=-(cam+shift)%32;x<GH_WIDTH;x+=32)rect(x,y,1,15,SHADE);
    }
    for(int k=cam/72;k<cam/72+5;++k){
        int x=k*72-cam+8;
        if(!sees(x-8,65))continue;
        rect(x,35,56,40,INK);rect(x+2,37,52,36,work_wall[theme]);
        rect(x+4,39,48,2,trim);
        for(int j=0;j<3;++j){
            int cx=x+12+j*16;
            disk(cx,52,6,INK);disk(cx,52,4,STONE);
            line(cx,52,cx+(frame/7+j*2)%7-3,49,trim);
            rect(cx-3,62,7,3,(s->work_tags&(1<<j))?AQUA:RUST);
        }
        rect(x+9,75,5,18,SLATE);rect(x+43,75,5,18,SLATE);
    }
    rect(0,146,GH_WIDTH,13,SHADE);rect(0,148,GH_WIDTH,2,trim);
}
static void control_relay(int x,int y,int active,int number,Color trim) {
    if(!sees(x-11,23))return;
    rect(x-9,y-24,19,24,INK);rect(x-7,y-22,15,20,SLATE);
    rect(x-5,y-19,11,8,active?JADE:RUST);
    rect(x-4,y-18,9,2,active?AQUA:PEACH);
    rect(x-4,y-9,9,5,INK);
    line(x,y-5,x+(active?4:-4),y-12,trim);
    char label[2]={(char)('1'+number),0};
    gh_text(surface,x-2,y-32,label,CREAM,1);
}
static void freight_crate(int x,int y) {
    shipping_crate(x-10,y-15,21,15);
    rect(x-4,y-13,8,11,BRASS);
    rect(x-2,y-11,4,7,CREAM);
}
/* Signal hoops are visible above the ground, with a fixed target height
   shared by rendering, simulation and host tests. */
static void signal_hoop(int x,int height,int done,int frame,Color trim,int ready) {
    if(!sees(x-14,29))return;
    int y=GH_GROUND-height-15;
    rect(x-12,y,3,GH_GROUND-y,SLATE);
    rect(x+10,y,3,GH_GROUND-y,SLATE);
    rect(x-12,GH_GROUND-3,25,3,BRASS);
    disk(x,y,12,INK);disk(x,y,10,done?JADE:ready?trim:STONE);disk(x,y,7,DEEP);
    if(done){line(x-4,y,x-1,y+3,CREAM);line(x-1,y+3,x+5,y-4,CREAM);}
    else if(ready){
        int a=frame/5%4;
        rect(x+(a==1?8:a==3?-10:-1),y+(a==0?-10:a==2?8:-1),3,3,GOLD);
    }
    rect(x-5,GH_GROUND-2,11,1,done?AQUA:ready?GOLD:STONE);
    if(!done&&ready){line(x-3,y+18,x,y+15,CREAM);line(x,y+15,x+3,y+18,CREAM);}
}
static void worksite(const GhState *s) {
    const GhDistrictLayout *p=&s->site;
    int cam=s->camera,theme=p->theme;
    Color trim=work_trim[theme];
    if(gh_repair_site(s))repair_room(s,trim);
    else{
        city(cam,s->frame);
        /* Only iterate the visible span of the repeating midground. */
        int first=cam/88-1;if(first<0)first=0;
        for(int k=first;k<=first+5;++k)
            district_prop(k*88+14-cam,theme,k,s->frame);
        if(gh_freight_site(s)){
            for(int k=cam/90;k<cam/90+4;++k){
                int a=k*90+28-cam;
                if(sees(a-10,45)){shipping_crate(a,138,28,15);shipping_crate(a+5,127,19,11);}
            }
            rect(0,157,GH_WIDTH,2,BRASS);
        }
    }
    rect(0,150,GH_WIDTH,9,DEEP);rect(0,150,GH_WIDTH,2,trim);
    wharf_door(GH_WORK_EXIT_X-cam,1);
    int x=GH_WORK_CONTACT_X-cam;
    if(sees(x-25,51)){
        rect(x-24,113,49,46,DEEP);rect(x-24,112,49,3,trim);
        sign(x-17,117,"OFFICE",CREAM);
        rect(x-20,127,41,18,SHADE);
        vendor(x,128,theme%3,s->frame);
        rect(x-21,145,43,5,BRASS);rect(x-19,150,39,9,WOOD);
        if(s->work_story)sign(x-24,105,gh_story_contact(s->work_story),CREAM);
    }
    if(gh_relay_site(s)){
        int ordered=s->work_watch&&gh_watch_ordered(s->watch_selected);
        for(int i=0;i<3;++i){
            int x=p->tag[i]-cam,height=gh_site_signal_height(s,i);
            int done=s->work_tags&(1<<i),ready=!ordered||gh_watch_signal_open(s->watch_selected,s->work_tags,i);
            signal_hoop(x,height,done,s->frame,trim,ready);
            if(ordered && sees(x-4,9)){
                char number[2]={(char)('1'+i),0};
                gh_text(surface,x-3,GH_GROUND-height-39,number,done?AQUA:ready?GOLD:STONE,1);
            }
        }
    }else{
    for(int i=0;i<2;++i){
        int stage=s->work_hits[i]*3/p->strength[i];
        wharf_gate(p->gate[i]-cam,stage,(theme+i)&1);
    }
    x=p->roof_l-cam;
    int width=p->roof_r-p->roof_l+1;
    if(sees(x,width)){
        rect(x,GH_ROOF,width,4,INK);rect(x,GH_ROOF,width,1,trim);
        rect(x+1,GH_ROOF+1,width-2,2,BRASS);
        for(int j=0;j<width;j+=15){
            rect(x+j,GH_ROOF+4,2,GH_GROUND-GH_ROOF-4,SHADOW_TEAL);
            line(x+j,GH_ROOF+4,x+j+12,GH_ROOF+17,trim);
        }
    }
    ladder(p->ladder-cam);
    if(gh_repair_site(s)){
        control_relay(p->tag[2]-cam,GH_GROUND,s->work_tags&4,0,trim);
        control_relay(p->tag[0]-cam,GH_ROOF,s->work_tags&1,1,trim);
        control_relay(p->tag[1]-cam,GH_GROUND,s->work_tags&2,2,trim);
    }else{
        wharf_tag(p->tag[0]-cam,GH_ROOF,s->work_tags&1);
        if(gh_freight_site(s)){
            if(!(s->work_tags&2))freight_crate(p->tag[1]-cam,GH_GROUND);
            else wharf_tag(p->tag[1]-cam,GH_GROUND,1);
        }else wharf_tag(p->tag[1]-cam,GH_GROUND,s->work_tags&2);
        if(p->required&4)wharf_tag(p->tag[2]-cam,GH_GROUND,s->work_tags&4);
    }
    if(!s->work_story)
        signal_hoop(gh_bonus_x(p)-cam,gh_bonus_height(p),s->work_bonus,s->frame,GOLD,1);
    }
    x=p->terminal-cam;
    if(sees(x-20,41)){
        rect(x-19,119,39,40,DEEP);rect(x-18,120,37,2,trim);
        rect(x-14,127,29,19,INK);rect(x-12,129,25,15,s->work_finished?JADE:SLATE);
        sign(x-10,132,s->work_finished?"DONE":"SEND",CREAM);
        rect(x-16,150,33,4,WOOD);
    }
    pavement(cam,0);
}


static int label_length(const char *s) {
    int n=0;
    while(s[n])++n;
    return n;
}

/* The district and contact data are also used on signs in all capitals. */
static void title_case(const char *src,char dst[32]) {
    int initial=1,i=0;
    for(;src[i] && i<31;++i){
        char c=src[i];
        dst[i]=!initial && c>='A' && c<='Z' ? (char)(c-'A'+'a') : c;
        initial=c==' ';
    }
    dst[i]=0;
}

static void stamp_mark(int x,int y,int earned,Color ink) {
    if(earned){
        line(x,y+3,x+2,y+5,ink);line(x+2,y+5,x+6,y+1,ink);
    }else{
        rect(x+1,y+1,4,1,ink);rect(x+1,y+5,4,1,ink);
        rect(x,y+2,1,3,ink);rect(x+5,y+2,1,3,ink);
    }
}

static void board_stamp(int x,const char *name,int earned,int total) {
    char count[5];
    gh_four_digits(total,count);
    gh_text(surface,x,126,name,UI_PRINT,1);
    stamp_mark(x,137,earned,earned?UI_TEAL:UI_PRINT);
    gh_text(surface,x+11,137,count,UI_INK,1);
}

static void contract_board(const GhState *s) {
    int id=s->job_selected;
    GhDistrictLayout p;
    gh_job_layout(id,&p);
    char name[32],label[32],number[5];
    int done=gh_contact_done(s,id);

    rect(0,0,GH_WIDTH,19,UI_INK);
    rect(0,19,GH_WIDTH,131,UI_PAPER);
    rect(0,150,GH_WIDTH,GH_HEIGHT-150,UI_INK);
    gh_text(surface,8,6,"CONTACT DIRECTORY",UI_TEXT,1);
    gh_four_digits(id+1,number);
    gh_text(surface,183,6,number,UI_AMBER,1);
    gh_text(surface,211,6,"/ 5000",UI_MUTED,1);
    gh_contact_name(id,name);
    title_case(name,label);
    gh_text(surface,8,25,label,UI_INK,2);
    title_case(gh_chapter_name(p.theme+1),label);
    gh_text(surface,8,45,label,UI_TEAL,1);
    const char *status=done?"Cleared":"Open";
    gh_text(surface,248-label_length(status)*6,45,status,UI_PRINT,1);
    rect(8,57,240,1,UI_RULE);
    title_case(gh_job_mode_name(p.mode),label);
    gh_text(surface,8,63,label,UI_INK,1);
    gh_text(surface,8,75,gh_job_hint(p.mode),UI_PRINT,1);

    /* The split-level route uses the same gate, tag and hand-in positions
       as the playable site. Return jobs end at the office on the left. */
    int base=101,span=236;
    int left=10+p.roof_l*span/p.width,right=10+p.roof_r*span/p.width;
    rect(10,base,span,1,UI_RULE);
    rect(left,base-7,right-left+1,1,UI_PRINT);
    int ladder_x=10+p.ladder*span/p.width;
    rect(ladder_x-2,base-7,1,7,UI_RULE);rect(ladder_x+2,base-7,1,7,UI_RULE);
    rect(ladder_x-1,base-3,3,1,UI_RULE);
    for(int i=0;i<2;++i)rect(10+p.gate[i]*span/p.width,base-5,2,6,UI_PRINT);
    for(int i=0;i<3;++i)if(p.required&(1<<i)){
        int x=10+p.tag[i]*span/p.width,y=base-(i==0?10:3);
        rect(x-1,y-1,3,3,UI_TEAL);
    }
    int finish=p.mode==GH_JOB_RETURN?GH_WORK_CONTACT_X:p.terminal;
    int fx=10+finish*span/p.width;
    rect(fx,base-9,1,10,UI_INK);rect(fx+1,base-9,4,3,UI_TEAL);
    if(p.mode==GH_JOB_RETURN)sign(fx-9,base+2,"OFFICE",UI_PRINT);
    else sign(fx-25,base+2,"DISPATCH",UI_PRINT);

    gh_four_digits(s->jobs_completed,number);
    gh_text(surface,8,111,"Cleared",UI_PRINT,1);
    gh_text(surface,57,111,number,UI_INK,1);
    gh_text(surface,86,111,"/ 5000",UI_PRINT,1);
    int seconds=(gh_job_par_ticks(&p)+59)/60;
    char target[]="Pace target 00s";
    target[12]=(char)('0'+seconds/10);target[13]=(char)('0'+seconds%10);
    gh_text(surface,158,111,target,UI_INK,1);
    board_stamp(8,"Mastery",gh_contact_mastered(s,id),s->jobs_mastered);
    board_stamp(69,"Wreck",gh_contact_wrecked(s,id),s->jobs_wrecked);
    board_stamp(130,"Sky cache",gh_contact_sky(s,id),s->jobs_sky);
    board_stamp(200,"Pace",gh_contact_paced(s,id),s->jobs_paced);

    gh_text(surface,8,155,"USE",UI_AMBER,1);
    gh_text(surface,34,155,"Accept job",UI_TEXT,1);
    gh_text(surface,150,155,"PUNCH",UI_AMBER,1);
    gh_text(surface,188,155,"Back",UI_TEXT,1);
    gh_text(surface,8,168,"L/R Browse",UI_TEXT,1);
    gh_text(surface,75,168,"Hold to scan",UI_MUTED,1);
    gh_text(surface,164,168,"Jump District",UI_TEXT,1);
    gh_text(surface,8,181,"Jump+R Unfinished",UI_MUTED,1);
    gh_text(surface,150,181,"Jump+L Rewards",UI_MUTED,1);
}

/* Small cut-paper cels. Mirroring is around the actor's center, with the
   leading hand, eyes and nose all turning to face the direction of travel. */
enum { BODY_INK, HAIR, LOW, MID, SKIN, LIGHT, BLUSH, GLINT, HAIR_LIGHT, LIP };
static const Color man_colors[] = {
    INK,C(0x553141),C(0x975754),C(0xc78269),C(0xe8a682),C(0xffcc9e),
    C(0xe78b7c),C(0xffe2ae),C(0x815353),C(0xa44f5d)
};
static const Color lover_colors[] = {
    INK,C(0x55515e),C(0x75464e),C(0xa36757),C(0xc38b6e),C(0xe1aa84),
    C(0xc87571),C(0xffdf9c),C(0xb3a4a1),C(0x984e5c)
};
static const char *const head_cel[] = {
    "   ######    ",
    "  #hhrrhh#   ",
    " #hhrrhhhh#  ",
    " #hhhhhhhs#  ",
    " #hhdsssss#  ",
    " #hd#######  ",
    " #ds#w##w### ",
    " #dss##msll# ",
    "  #dsssbsss# ",
    "  #dhhhhsbmm#",
    "   #hhrhssd# ",
    "   #mdmddm#  ",
    "   #dsss#    "
};
static const char *const lover_head[] = {
    "   #####     ",
    "  #rrrrh##   ",
    " #rrhhhhhr#  ",
    " #rhhdssll#  ",
    " #hhdssssss# ",
    " #hdsshhssm# ",
    " #dsssw#smw# ",
    " #dwsbssssl# ",
    " #hhssbssdss#",
    "  #hhrrhbbmm#",
    "  #hhhhhswm# ",
    "   #hrrhhd#  ",
    "   #dhhh#    "
};
static int ink_index(char ch) {
    switch(ch) {
        case '#': return BODY_INK; case 'h': return HAIR; case 'd': return LOW;
        case 'm': return MID; case 's': return SKIN; case 'l': return LIGHT;
        case 'b': return BLUSH; case 'w': return GLINT; case 'r': return HAIR_LIGHT;
        default: return LIP;
    }
}
static void cel(int x,int y,int facing,const char *const *rows,int count,const Color *pal) {
#ifndef GH_REFERENCE_RASTER_CLIP
    /* Cels face either direction from their anchor. Clip the row and
       column intervals once, rather than projecting and checking every
       opaque character pixel. Do not read beyond variable-length rows. */
    if(facing==1||facing==-1){
        int first_y=y<0?-y:0, end_y=count;
        if(end_y>GH_HEIGHT-y)end_y=GH_HEIGHT-y;
        if(first_y>=end_y)return;
        int first_x=facing==1?-x:x-(GH_WIDTH-1);
        int end_x=facing==1?GH_WIDTH-x:x+1;
        if(first_x<0)first_x=0;
        if(first_x>=end_x)return;
        for(int j=first_y;j<end_y;++j){
            const char *row=rows[j];int i=0;
            while(i<first_x&&row[i])++i;
            if(i!=first_x)continue;
            Color *scan=surface+(y+j)*GH_WIDTH;
            int sx=x+facing*i;
            for(;i<end_x&&row[i];++i,sx+=facing){
                char ch=row[i];if(ch!=' ')scan[sx]=pal[ink_index(ch)];
            }
        }
        return;
    }
#endif
    for(int j=0;j<count;++j) for(int i=0;rows[j][i];++i) {
        char ch=rows[j][i]; if(ch!=' ') plot(x+facing*i,y+j,pal[ink_index(ch)]);
    }
}
static void part(int x,int y,int facing,int offset,int dy,int w,int h,Color c) {
    rect(x+facing*offset-(facing<0?w-1:0),y+dy,w,h,c);
}
static void limb(int x,int y,int facing,int a,int b,int c,int d,int thickness,Color shade) {
    for(int i=0;i<thickness;++i)
        line(x+facing*(a+i),y+b,x+facing*(c+i),y+d,shade);
}

/* Both thigh and calf are one contiguous outlined silhouette, rather than
   two rectangular stamps. The planted shoe keeps its original ground anchor.
   This routine is used by covered, ordinary standing and walking profiles. */
static void profile_leg(int x,int y,int facing,int side,int knee,int foot,
                        int lift,int bob,const Color *p,int near) {
    int hip=side+(near?1:2), k=knee+2, ankle=foot+2;
    int top=-13+bob, mid=-7, bottom=-3-lift;
    for(int row=top;row<=bottom;row++) {
        GhLegSpan span=gh_leg_span(hip,k,ankle,top,mid,bottom,row);
        part(x,y,facing,span.left,row,span.width,1,INK);
        part(x,y,facing,span.left+1,row,span.width-2,1,near?p[SKIN]:p[MID]);
        if(span.width>=5)
            part(x,y,facing,span.left+span.width-2,row,1,1,near?p[LIGHT]:p[SKIN]);
    }
}

static void standing(const GhState *s,int x,int y,int facing,int partner,int kiss) {
    const Color *p=partner?lover_colors:man_colors;
    int bath=s->area==GH_BATH, active=!partner && (s->vx || s->vy);
    int step=active?((s->frame/5)%4):0;
    int bare=bath && !partner && s->bath_bare;
    /* Ordinary covered travel, including the invitation approach, uses
       actual distance rather than the unrelated ambient animation clock. */
    int profile=!bare && !kiss && s->grounded && s->mode==GH_WALK;
    if(profile && !partner) step=active?s->walk_distance/10:0;
    int shift=step==1?2:step==3?-2:0, bob=(step&1);
    int crouch=!partner && s->mode==GH_CHARGE?3:0;
    if(!partner && s->duel.active && s->duel.judged>0 &&
       gh_duel_expected(&s->duel)==GH_DUEL_DODGE){
        int age=s->duel.tick-gh_duel_target(&s->duel);
        if(age<0)age=-age;
        if(age<12)crouch+=6-age/2;
    }
    int air=!partner && !s->grounded, top=y+bob+crouch;
    if(air && s->mode!=GH_CHARGE) shift=2;
    if (!bath && !partner) {
        int wave=active?2+step:0;
        for(int j=0;j<21;++j) {
            int off=-5-j/4-wave*j/20, w=5+j/6;
            part(x,top,facing,off,-25+j,w,1,INK);
            part(x,top,facing,off+1,-25+j,w-2,1,j%7<3?RED:WINE);
            if(j>4) part(x,top,facing,off+2,-25+j,1,1,PINK);
        }
    }
    /* Foot placement is independent from the breathing/striding torso. */
    for(int i=0;i<2;++i) {
        int side=(i?3:-5), delta=(i?shift:-shift);
        int recoil=!bath&&!partner?gh_phys_pose(&s->physics,i?GH_POSE_LEG_B:GH_POSE_LEG_A)*facing:0;
        int knee=side+delta+(air && i?2:0)+recoil/2, foot=side+delta*2+(air?recoil:0);
        int lift=air && i?3:(!air&&delta>0?1:0);
        if(profile) profile_leg(x,y,facing,side,knee,foot,lift,bob,p,i);
        else {
            limb(x,y,facing,side,-12,knee,-6,5,INK);
            limb(x,y,facing,side+1,-12,knee+1,-6,3,i?p[SKIN]:p[MID]);
            limb(x,y,facing,knee,-6,foot,-2-lift,4,INK);
            limb(x,y,facing,knee+1,-7,foot+1,-2-lift,2,i?p[LIGHT]:p[SKIN]);
        }
        part(x,y,facing,foot,-3-lift,6,3,INK);
        part(x,y,facing,foot+1,-3-lift,4,2,bath?p[SKIN]:WOOD);
        part(x,y,facing,foot+2,-3-lift,3,1,bath?p[LIGHT]:BRASS);
    }
    cel(x-8*facing,top-26,facing,body_cel,16,p);
    /* Pink trunks outdoors, Turkish towels inside. Removing the towel reveals
       the hip, gluteal fold and continuous bare leg of the turned figure. */
    if(bare) {
        part(x,top,facing,-7,-13,13,4,p[MID]); part(x,top,facing,-6,-13,11,3,p[SKIN]);
        part(x,top,facing,-7,-11,6,3,p[SKIN]); part(x,top,facing,-6,-12,3,2,p[LIGHT]);
        part(x,top,facing,-5,-9,4,1,p[MID]); part(x,top,facing,-1,-11,1,3,p[LOW]);
        part(x,top,facing,3,-10,3,1,p[MID]);
    } else if(bath) {
        Color cloth=partner?C(0x7a566c):C(0xd7c6ab);
        Color light=partner?ROSE:MILK, dark=partner?WINE:STONE;
        part(x,top,facing,-7,-13,15,8,INK); part(x,top,facing,-6,-13,13,7,cloth);
        part(x,top,facing,-6,-13,13,1,light); part(x,top,facing,-3,-11,1,4,dark);
        part(x,top,facing,4,-11,4,7,cloth); part(x,top,facing,5,-11,2,3,light);
        part(x,top,facing,-6,-7,12,1,partner?RUST:TEAL);
    } else {
        part(x,top,facing,-7,-13,15,5,WINE); part(x,top,facing,-6,-13,13,1,PINK);
        part(x,top,facing,-5,-12,12,3,RED); part(x,top,facing,-4,-11,6,1,VERMILION);
        part(x,top,facing,-3,-9,7,2,RED); part(x,top,facing,0,-8,3,1,WINE);
    }
    int react=!bath && !partner && !kiss;
    int lean=kiss+(react?gh_phys_pose(&s->physics,GH_POSE_HEAD)*facing:0);
    int hx=x+facing*(-5+lean), hy=top-37+(kiss>0);
    cel(hx,hy,facing,partner?lover_head:head_cel,13,p);
    if(partner) {
        plot(hx+facing,hy+8,GOLD);
        part(x,top,facing,-6,-21,3,1,TEAL); plot(x-5*facing,top-20,TEAL);
    }
    int punch=!partner && s->punch_ticks>3;
    if(punch || kiss) {
        int reach=punch?12+(s->punch_ticks>7?3:0):7+kiss;
        int height=kiss?-25:-21;
        limb(x,top,facing,-6,-23,-3,-18,5,p[LOW]);
        limb(x,top,facing,-5,-23,-3,-19,3,p[SKIN]);
        limb(x,top,facing,-3,-18,reach,height,4,INK);
        limb(x,top,facing,-3,-19,reach,height-1,3,p[SKIN]);
        part(x,top,facing,reach,height-3,5,4,p[MID]);
        part(x,top,facing,reach,height-3,4,2,p[LIGHT]);
    } else {
        int hand=partner?4:(active?shift:0);
        if(react)hand+=gh_phys_pose(&s->physics,GH_POSE_HAND)*facing;
        limb(x,top,facing,-8,-22,-9,-16,5,INK);
        limb(x,top,facing,-7,-23,-8,-17,4,p[MID]);
        limb(x,top,facing,-6,-22,-7,-17,2,p[LIGHT]);
        limb(x,top,facing,-8,-16,-4+hand,-14-(partner?4:0),4,p[MID]);
        part(x,top,facing,-4+hand,-15-(partner?4:0),4,3,p[SKIN]);
    }
}

static void flying(const GhState *s,int x,int y) {
    /* Mandex's original authored flight animation, sampled at street scale. */
    const unsigned char *src=(s->frame/6&1)?MS_FLY_A:MS_DIVE;
    for(int j=0;j<16;++j) for(int i=0;i<33;++i) {
        int idx=src[(j*3/2)*49+i*3/2];
        if(!idx) continue;
        const unsigned char *rgb=MS_PAL[idx-1];
        Color c=(Color)(0x8000u|(rgb[0]>>3)|((rgb[1]>>3)<<5)|((rgb[2]>>3)<<10));
        plot(x+(i-16)*s->facing,y-14+j,c);
    }
    for(int k=0;k<3;++k) {
        int tx=x-(19+k*5)*s->facing;
        line(tx,y-9+k*4,tx-5*s->facing,y-9+k*4,k==1?PEACH:ROSE);
    }
}

/* The bench scene has its own side-on choreography. Positions are sampled
   every tick, with shared joints anchoring each actor to the seat and floor. */
static int ease(int start, int end, int t, int duration) {
    if (t<=0) return start;
    if (t>=duration) return end;
    int u=t*256/duration;
    int blend=u*u*(768-2*u)/65536;
    return start+((end-start)*blend+(end>=start?128:-128))/256;
}
static int swell(int tick,int duration,int size) {
    int phase=tick%duration;
    return phase<duration/2 ? ease(0,size,phase,duration/2)
                            : ease(size,0,phase-duration/2,duration-duration/2);
}
/* Round brush widths retain the thickness of a forearm when it rotates from
   horizontal to vertical. A second, narrower stroke supplies its lit plane. */
static void brush(int x,int y,int diameter,Color shade) {
    int left=x-diameter/2, top=y-diameter/2;
    if(diameter<=2) { rect(left,top,diameter,diameter,shade); return; }
    rect(left+1,top,diameter-2,diameter,shade);
    rect(left,top+1,diameter,diameter-2,shade);
}
static void stroke(int x,int y,int tx,int ty,int size,Color color) {
#ifndef GH_REFERENCE_RASTER_CLIP
    if(size<=0)return;
    const int left=x<tx?x:tx,right=x>tx?x:tx;
    const int top=y<ty?y:ty,bottom=y>ty?y:ty;
    const int half=size/2;
    /* Each brush is the union of two rectangles; the entire swept
       stroke lies within this inflated endpoint bounding box. */
    if(right-half+size<=0 || left-half>=GH_WIDTH ||
       bottom-half+size<=0 || top-half>=GH_HEIGHT)return;
    if(x==tx || y==ty){
        /* The union of equally colored one-pixel-spaced brush stamps
           is exactly one swept rectangle per brush component. */
        int lx=left-half,ly=top-half,dx=right-left,dy=bottom-top;
        if(size<=2)rect(lx,ly,size+dx,size+dy,color);
        else{
            rect(lx+1,ly,size-2+dx,size+dy,color);
            rect(lx,ly+1,size+dx,size-2+dy,color);
        }
        return;
    }
#ifndef GH_REFERENCE_STROKE_SPANS
    /* Wide diagonal strokes overlap heavily. Union the exact rounded
       brush stamps into clipped rows, writing each covered pixel once.
       Retain the cheaper existing path for short and thin strokes. */
    if(size>=8 && (right-left>=4 || bottom-top>=4)){
        int first=top-half,end=bottom-half+size;
        if(first<0)first=0;
        if(end>GH_HEIGHT)end=GH_HEIGHT;
        if(first>=end)return;
        int16_t lo[GH_HEIGHT],hi[GH_HEIGHT];
        gh_stroke_spans(x,y,tx,ty,size,GH_WIDTH,first,end,lo,hi);
        for(int row=first;row<end;row++)
            if(lo[row]<hi[row])fill_span(surface+row*GH_WIDTH+lo[row],hi[row]-lo[row],color);
        return;
    }
#endif
#endif
    int dx=tx>x?tx-x:x-tx,sx=x<tx?1:-1;
    int dy=ty>y?y-ty:ty-y,sy=y<ty?1:-1,err=dx+dy;
    for(;;) {
        brush(x,y,size,color);
        if(x==tx && y==ty) return;
        int twice=2*err;
        if(twice>=dy) { err+=dy; x+=sx; }
        if(twice<=dx) { err+=dx; y+=sy; }
    }
}
static void joint(int x1,int y1,int x2,int y2,int w,Color dark,Color light) {
    int center=w/2;
    stroke(x1+center,y1,x2+center,y2,w,dark);
    stroke(x1+center,y1-1,x2+center,y2-1,w>3?w-2:2,light);
}
static void hand_at(int x,int y,Color hand,Color light) {
    /* Curled index finger, a separate thumb, and the lit plane of the palm. */
    rect(x-2,y-1,5,2,hand); rect(x-1,y-2,3,4,hand);
    rect(x-2,y-2,3,2,light); plot(x+1,y-2,hand);
    plot(x-3,y,light); plot(x-1,y+1,light); plot(x+2,y+1,hand);
}
static void bench_furniture(int x) {
    /* Piped velvet cushion, polished apron, turned feet and a rolled armrest. */
    rect(x-22,147,46,4,WOOD); rect(x-21,149,44,2,BRASS); rect(x-19,151,40,1,WOOD);
    for(int side=-1;side<=1;side+=2) {
        int leg=x+side*18;
        rect(leg-2,151,5,2,WOOD); rect(leg-1,153,3,3,BRASS);
        rect(leg,156,2,2,WOOD); rect(leg-1,158,4,1,INK);
    }
    rect(x-20,143,41,5,WINE); rect(x-22,145,46,3,WINE);
    rect(x-19,143,39,1,RED); rect(x-21,145,43,1,C(0xa75f6c));
    rect(x-20,147,43,1,PLUM);
    for(int i=0;i<7;++i) plot(x-18+i*6,149,GOLD);
    rect(x+18,134,5,15,WOOD); rect(x+19,134,2,12,BRASS);
    rect(x+17,133,7,3,WINE); rect(x+18,132,5,2,RED); plot(x+19,132,PEACH);
}
static const char *const turned_body[] = {
    "    #####       ",
    "  ##dssmdd##    ",
    " #mssllssssm#   ",
    " #slllsmsslsm#  ",
    "#ssslsdmsslls#  ",
    "#sssmdmmdssls#  ",
    "#ssmmdmdmsssm#  ",
    " #dmsmdmmsssm#  ",
    " #dmssmmsslsm#  ",
    " #dmsssmssls#   ",
    " #dmsssmssss#   ",
    " #mdmsdmsssm#   ",
    " #dmmssdsssm#   ",
    "  #dmmsmssm#    "
};
static const char *const hip_cel[] = {
    "   dmmssmmdd    ",
    "  dmssllsssmmd  ",
    " #mssllssssslsd ",
    "#mssllsmsssllls#",
    "#mssssmdsssllss#",
    " #mssmmdssssssm#",
    "  #mmsdddmmssmd ",
    "   ###   dddd   "
};
static void rear_hips(int x,int y,int bare) {
    cel(x-8,y-4,1,hip_cel,8,man_colors);
    if(!bare) {
        rect(x-5,y-3,12,1,MILK); rect(x-6,y-2,14,4,CREAM);
        rect(x-7,y-1,3,4,PEACH); rect(x+4,y-2,3,5,MILK);
        rect(x-5,y+1,9,1,TEAL); rect(x+4,y+2,3,1,JADE);
    }
}
/* As the guest bends, the distance from the shoulders to the cushion is
   foreshortened. The shoulder also passes in front of the hip in profile. */
static void guest_torso(int x,int y,int lean,const Color *p) {
    for(int j=0;j<16;++j) {
        int px=x+8 + lean*(j-6)/24;
        int py=y-18+j + lean*(16-j)/29;
        for(int i=0;body_cel[j][i];++i) {
            char c=body_cel[j][i];
            if(c!=' ') plot(px-i,py+(lean?(i-8)*lean/100:0),p[ink_index(c)]);
        }
    }
}
/* The guest settles into his seat first. During the dance his near thigh and
   far knee stay visible beyond Mandex's changing silhouette. */
static void seated_guest(int x,int sink,int head_dx,int head_dy,int hand_x,int hand_y,int tick) {
    int hip_y=145+sink, shoulder_y=hip_y-14+head_dy/3;
    int knee_x=x-15, lean=head_dy>2?head_dy-2:0;
    const Color *p=lover_colors;
    joint(x+1,hip_y,knee_x,hip_y-1,6,p[LOW],p[MID]);
    joint(knee_x,hip_y-1,knee_x-2,155,5,p[LOW],p[SKIN]);
    joint(x+3,hip_y+1,x-6,hip_y+4,6,p[LOW],p[SKIN]);
    joint(x-6,hip_y+4,x-7,156,4,p[LOW],p[SKIN]);
    rect(knee_x-4,155,7,3,INK); rect(knee_x-4,155,5,2,p[SKIN]);
    rect(x-10,156,8,3,INK); rect(x-10,156,5,2,p[SKIN]);
    plot(knee_x+1,hip_y-2,p[LIGHT]); rect(knee_x+2,hip_y+3,2,2,p[LIGHT]);
    guest_torso(x,hip_y,lean,p);
    rect(x-6,hip_y-5,13,6,WINE); rect(x-5,hip_y-5,12,2,ROSE);
    rect(knee_x,hip_y-3,17,4,C(0x80526c)); rect(knee_x,hip_y-3,17,1,ROSE);
    /* The warm underside of a thigh meets the compressed nap of the seat. */
    rect(x-8,hip_y+2,13,1,C(0x693e53));
    int head_x=x+5+head_dx, head_y=hip_y-26+head_dy;
    cel(head_x,head_y,-1,lover_head,13,p);
    plot(head_x-9,head_y+8,p[BLUSH]); plot(head_x-10,head_y+9,p[LIP]);
    if(head_dy>6 || tick%92<5) {
        rect(head_x-9,head_y+6,3,1,p[HAIR]); plot(head_x-7,head_y+7,p[LOW]);
    } else plot(head_x-7,head_y+6,p[GLINT]);
    int shoulder_x=x+4-lean/8+head_dx/3, elbow_x=(shoulder_x+hand_x)/2+2;
    int elbow_y=(shoulder_y+hand_y)/2+4+swell(tick,30,1);
    joint(shoulder_x,shoulder_y,elbow_x,elbow_y,5,p[LOW],p[SKIN]);
    brush(shoulder_x+2,shoulder_y,4,p[SKIN]); rect(shoulder_x,shoulder_y-2,2,1,p[LIGHT]);
    joint(elbow_x,elbow_y,hand_x,hand_y,4,p[LOW],p[SKIN]);
    plot(elbow_x+2,elbow_y-1,p[LIGHT]); hand_at(hand_x+1,hand_y,p[SKIN],p[LIGHT]);
}
#ifndef GH_CLASSIC_INVITATION
#define GH_CLASSIC_INVITATION 0
#endif
static void nov_approach_turn(int,int,int);
static void approach_turn(int x,int hip,int tilt);
static void dancing_mandex(int x,int hip_y,int flex,int tilt,int hand_lift,int bare,int tick,int turn) {
    const Color *p=man_colors;
    int knee_x=x-5-flex, knee_y=hip_y+5-flex/3;
    int foot_x=x-9-flex/2;
    joint(x+2,hip_y,knee_x+3,knee_y+1,5,p[LOW],p[MID]);
    joint(knee_x+3,knee_y+1,foot_x+7,156,4,p[LOW],p[MID]);
    rect(foot_x+4,156,7,2,p[MID]);
    joint(x-3,hip_y,knee_x-2,knee_y,6,p[LOW],p[SKIN]);
    joint(knee_x-2,knee_y,foot_x,155,4,p[LOW],p[LIGHT]);
    rect(foot_x-3,155,7,3,INK); rect(foot_x-3,155,6,2,p[SKIN]);
    brush(knee_x, knee_y,5,p[SKIN]);
    rect(knee_x-2,knee_y-1,3,1,p[LIGHT]); plot(knee_x+1,knee_y+1,p[MID]);
    int torso_x=x+tilt;
    if(turn) {
        if(GH_CLASSIC_INVITATION)approach_turn(x,hip_y,tilt);
        else nov_approach_turn(x,hip_y,tilt);
    } else {
        cel(torso_x-7,hip_y-17,1,turned_body,14,p);
        int brow=hip_y-27-(flex>4);
        cel(torso_x+3,brow,-1,head_cel,13,p);
        plot(torso_x-5,brow+8,p[BLUSH]); plot(torso_x-8,brow+9,p[LIP]);
        rect(torso_x-5,brow+5,2,1,p[GLINT]);
        rect(torso_x+4,hip_y-14,2,1,p[LIGHT]);
    }
    rear_hips(x,hip_y-2,bare);
    /* His near hand fans from waist to temple as the knees straighten. */
    int ax=torso_x-5, ay=hip_y-13;
    int hand_x=torso_x-8-hand_lift/4, hand_y=hip_y-9-hand_lift;
    int elbow_x=torso_x-11-hand_lift/6, elbow_y=hip_y-6-hand_lift/2;
    joint(ax,ay,elbow_x,elbow_y,5,p[LOW],p[MID]);
    brush(ax+2,ay,4,p[SKIN]); rect(ax+1,ay-2,2,1,p[LIGHT]);
    joint(elbow_x,elbow_y,hand_x,hand_y,4,p[LOW],p[SKIN]); hand_at(hand_x+1,hand_y,p[SKIN],p[LIGHT]);
    if(tick%36<18) plot(torso_x-7,hip_y-21,p[GLINT]);
}
static void mist_pixel(int x,int y,Color color) {
    if((unsigned)x>=GH_WIDTH || (unsigned)y>=GH_HEIGHT) return;
    Color old=surface[y*GH_WIDTH+x];
    /* Channel-safe half blend leaves skin and embroidery showing through. */
    surface[y*GH_WIDTH+x]=(Color)(0x8000u+((old&0x7bdeu)>>1)+((color&0x7bdeu)>>1));
}
/* Stagger the jets so vapor forms at the towel before it reaches face
   height. Widen each curl as it rises and thin its outer rim. */
static void drifting_steam(int x,int tick) {
    static const signed char curl[]={0,1,2,4,5,5,4,2,0,-1,-1,0,2};
    for(int i=0;i<5;++i) {
        int elapsed=tick-i*4;
        if(elapsed<0)continue;
        int age=elapsed%54;
        int turn=(i&1)?1:-1;
        int px=x-16+(i%3)*14+turn*swell(age,54,7);
        int y=148-age, width=1+age/12;
        for(int j=0;j<13 && j<=age;++j) {
            int cx=px+turn*curl[j],cy=y+j;
            int radius=j<3 || j>9?width/2:width;
            for(int k=-radius;k<=radius;++k) {
                if((k==-radius || k==radius || age>44) && ((cx+k+cy)&1))continue;
                mist_pixel(cx+k,cy,i&1?C(0xe6d9cd):C(0xc5d5d4));
            }
        }
    }
}
static void lap_blanket(int x,int tick) {
    int raised=ease(0,8,tick,15);
    for(int i=0;i<31;++i) {
        int ripple=swell(tick+i,26,2), fold=swell(i+tick/6,12,3);
        int pinned=(i<5?(5-i)/2:i>23?(i-23)/2:0);
        int top=147-raised+pinned+ripple+fold/2;
        int hem=top+5+swell(i+tick/3,22,4);
        Color fabric=fold>=2?C(0xd9c8b4):fold==1?C(0xcbbbab):C(0xaa9da3);
        rect(x+i,top,1,hem-top+1,fabric);
        plot(x+i,top,fold>=2?MILK:PEACH); plot(x+i,hem-2,fold>=2?JADE:TEAL);
        plot(x+i,hem,fold>=2?CREAM:LILAC);
        if((i%4)==0) rect(x+i,hem+1,1,1+(i%3==0),CREAM);
    }
}
#include "scene_close.h"

enum { TOWEL_PICKUP_TICKS=20, TOWEL_WIDE_TICKS=54 };

/* A long sway, two quicker answers, then a dip back toward the seat.
   Sampling overlapping phrases lets shoulders anticipate the weight shift
   and lets the free hand catch up after each change of direction. */
static CloseBeat towel_duet(int tick) {
    int quick=ease(0,4,tick-80,40)-ease(0,4,tick-218,52);
    int short_accent=swell(tick+8,42,quick);
    CloseBeat beat;
    beat.travel=swell(tick,96,12)-6+short_accent;
    beat.rise=swell(tick+15,96,4)+short_accent/2;
    beat.shoulders=swell(tick+12,96,8)-4-short_accent;
    beat.hand=swell(tick+73,96,9)+swell(tick+17,42,quick);
    return beat;
}
static void towel_two_shot(const GhState *s) {
    int tick=GH_BENCH_STEAM-s->bench_ticks;
    CloseBeat beat=towel_duet(tick);
    close_backdrop(0,tick);
    /* Keep steam behind the performers and away from the centre of the shot. */
    drifting_steam(68,tick); drifting_steam(199,tick+23);
    front_shot(s,&beat);
    close_towel(front_towel_grip(&beat),tick,0,0);
    seat_figure(PORTRAIT_GUEST,FRONT_GUEST_X,0,0,1,&beat);
    seat_figure(PORTRAIT_MAN,FRONT_MAN_X,0,0,1,&beat);
}

static void bench_scene(const GhState *s) {
    int t=s->bench_ticks, elapsed=GH_BENCH_CORE-t;
    int anchor=GH_BATHER-s->camera, gx=anchor+6, hx=anchor-7;
    int hip=144, flex=6, tilt=-1, lift=4, sink=0;
    int head_dx=0, head_dy=0, hand_x=gx-8,hand_y=136;
    bench_furniture(anchor);
    if(t>GH_BENCH_DANCE) {
        int local=GH_BENCH_CORE-t;
        int settle=ease(0,4,local,32);
        seated_guest(gx,settle-4,0,0,gx-8,135+settle/2,elapsed);
        if(local<31) {
            standing(s,s->x-s->camera,GH_GROUND,s->vx<0?-1:1,0,0);
            return;
        }
        hx=ease(s->x-s->camera,hx,local-31,16);
        hip=ease(147,144,local-31,16); flex=ease(0,6,local-31,16);
        lift=ease(0,6,local-31,16);
    } else if(t>GH_BENCH_STEAM) {
        int local=GH_BENCH_DANCE-t, remaining=t-GH_BENCH_ROCK;
        int wave=remaining>16?swell(local,45,5):swell(16-remaining,12,2);
        if(remaining>16 && remaining<23) wave=ease(0,wave,remaining-16,7);
        hx+=ease(0,3,local,12)+swell(local,45,2);
        hip=146-wave; flex=8-wave; tilt=swell(local+6,45,3)-2;
        lift=4+swell(local+5,45,7); sink=(5-wave)/2;
        head_dy=swell(local+5,45,2); head_dx=swell(local+4,45,3)-2;
        hand_x=gx-8-swell(local,45,2); hand_y=135+swell(local+6,45,3);
        seated_guest(gx,sink,head_dx,head_dy,hand_x,hand_y,elapsed);
    } else if(t>GH_BENCH_KISS) {
        int local=GH_BENCH_STEAM-t;
        CloseBeat beat=towel_duet(local);
        hx+=4+beat.travel/3; hip=146-beat.rise/2; flex=6+beat.rise;
        tilt=beat.shoulders/2; lift=4+beat.hand/2;
        drifting_steam(anchor-20,local);
        seated_guest(gx,1+beat.rise/3,-beat.travel/3,1-beat.rise/3,
                     gx-8-beat.shoulders/2,135+beat.travel/3,elapsed);
        dancing_mandex(hx,hip,flex,tilt,lift,s->bath_bare,elapsed,0);
        lap_blanket(hx-12,local);
        return;
    } else if(t>GH_BENCH_PAT) {
        int local=GH_BENCH_KISS-t;
        hx+=ease(4,-2,local,17); hip=145; flex=4; tilt=-3; lift=9;
        head_dx=ease(2,-2,local,23); head_dy=ease(0,16,local,23);
        hand_x=gx-9; hand_y=139;
        if(local>=28) head_dy-=ease(0,2,local-28,8);
        seated_guest(gx,1,head_dx,head_dy,hand_x,hand_y,elapsed);
    } else if(t>GH_BENCH_STAND) {
        int local=GH_BENCH_PAT-t;
        hx-=2; hip=145; flex=4; tilt=-3; lift=9;
        int hit=swell(local>11?local-11:0,16,3);
        hip-=hit; tilt-=hit/2; lift+=hit;
        head_dy=ease(14,2,local,12);
        if(local<11) { hand_x=ease(gx-8,gx+1,local,10); hand_y=ease(139,126,local,10); }
        else if(local<16) { hand_x=ease(gx+1,hx+6,local-11,4); hand_y=ease(126,hip-2,local-11,4); }
        else { hand_x=ease(hx+6,gx-6,local-16,7); hand_y=ease(hip-2,132,local-16,7); }
        seated_guest(gx,0,0,head_dy,hand_x,hand_y,elapsed);
        dancing_mandex(hx,hip,flex,tilt,lift,s->bath_bare,elapsed,0);
        hand_at(hand_x+1,hand_y,lover_colors[SKIN],lover_colors[LIGHT]);
        if(local>=15 && local<=18) {
            line(hx+8,hip-6,hx+10,hip-9,CREAM); plot(hx+12,hip-4,PEACH);
        }
        return;
    } else {
        int local=GH_BENCH_STAND-t;
        seated_guest(gx,ease(1,-2,local,18),0,0,gx-7,134,elapsed);
        hx=ease(hx-2,s->x-s->camera,local,18);
        hip=ease(145,148,local,17); flex=ease(4,0,local,17); tilt=ease(-3,0,local,17);
        lift=ease(9,0,local,17);
    }
    dancing_mandex(hx,hip,flex,tilt,lift,s->bath_bare,elapsed,t>GH_BENCH_DANCE && elapsed<50);
}


#include "travel_poses.h"

/* Draw actual world-space rigid fragments; rest positions persist until
   the bounded lifetime expires. Culling occurs before any pixel work. */
static void slam_wave(const GhState *s){
    if(!s->slam_ticks)return;
    int x=s->slam_x-s->camera,y=s->slam_y-1;
    int age=GH_SLAM_FX_TICKS-s->slam_ticks;
    int r=4+age*2;
    if(!sees(x-r-3,r*2+7))return;
    Color c=age<5?CREAM:age<10?GOLD:BRASS;
    line(x-r,y,x-r/2,y-2,c);line(x-r/2,y-2,x-2,y-2,c);
    line(x+2,y-2,x+r/2,y-2,c);line(x+r/2,y-2,x+r,y,c);
    if(age<8){
        for(int side=-1;side<=1;side+=2){
            plot(x+side*(r+2),y-3,c);
            plot(x+side*(r/2+1),y-6+age/2,c);
        }
    }
}
static void physics_bodies(const GhState *s){
    static const Color base[]={C(0x926343),C(0x8493a0),C(0xb46148),C(0x58bbcf)};
    static const Color edge[]={C(0xe6b46c),C(0xcbdde4),C(0xe7a177),C(0xd3f6ee)};
    for(int frame=0;frame<3;++frame){
    const GhFrame *f=frame==2?&s->physics.loft:frame?&s->physics.frame_b:&s->physics.frame;
    int support=frame==2?GH_GROUND-41:GH_GROUND;
    int fx=f->x-s->camera;
    if(f->phase && sees(fx-24,49)){
        int mat=f->material&3;
        for(int i=0;i<2;++i){
            int x=fx+(i?18:-18);
            if(f->hp[i]){
                int top=frame==2?support-29:support-37;
                rect(x-3,top,7,support-top,INK);
                rect(x-2,top+1,5,support-top-1,base[mat]);
                rect(x-1,top+1,1,support-top-1,edge[mat]);
                if(f->hp[i]==1){
                    line(x-2,support-23,x+2,support-20,INK);
                    line(x+2,support-20,x-1,support-14,INK);
                }
            }else if(frame!=2 || s->physics.frame.phase==GH_FRAME_STANDING){
                rect(x-3,support-4,7,4,base[mat]);
                plot(x-2,support-5,edge[mat]);
            }
        }
        if(f->phase!=GH_FRAME_RUIN){
            int y=f->y/GH_PHYS_Q;
            for(int j=-2;j<=2;++j)
                line(fx-22,y-f->tilt+j,fx+22,y+f->tilt+j,
                     j==-2?edge[mat]:j==2?INK:base[mat]);
            line(fx-20,y-f->tilt-3,fx+20,y+f->tilt-3,INK);
            if(frame==2 && f->phase==GH_FRAME_STANDING &&
               s->physics.frame.phase==GH_FRAME_STANDING && !s->work_sky){
                rect(fx-5,y-11,11,8,INK);rect(fx-4,y-10,9,6,GOLD);
                rect(fx-1,y-10,3,6,CREAM);plot(fx,y-13,AQUA);
            }
        }else if(frame!=2){
            line(fx-22,GH_GROUND-3,fx-4,GH_GROUND-1,base[mat]);
            line(fx+2,GH_GROUND-2,fx+20,GH_GROUND-3,base[mat]);
        }
    }
    }
    for(int pool=0;pool<2;++pool){
        uint32_t bits=pool?s->physics.shard_mask:((1u<<s->physics.prop_count)-1u);
        for(;bits;bits&=bits-1){
            unsigned i=(unsigned)__builtin_ctz(bits);
            const GhBody *b=pool?&s->physics.shards[i]:&s->physics.props[i];
            if(pool?!b->life:!b->hp)continue;
            int x=b->x/GH_PHYS_Q-s->camera,y=b->y/GH_PHYS_Q,k=b->size;
            if(!sees(x-k,k*2+1)||y+k<0||y-k>=GH_HEIGHT)continue;
            int mat=b->material&3;
            if(!pool){
                /* Material-specific silhouettes, all within the original
                   collision extent. No large texture atlas is required. */
                if(mat==GH_MAT_METAL){
                    rect(x-k+1,y-k,2*k-1,2*k,INK);
                    rect(x-k,y-k+2,2*k+1,2*k-4,INK);
                    rect(x-k+1,y-k+1,2*k-1,2*k-2,base[mat]);
                    rect(x-k+1,y-k+2,2*k-1,1,edge[mat]);
                    rect(x-k+1,y+k-3,2*k-1,1,edge[mat]);
                    rect(x-1,y-k+3,1,2*k-6,edge[mat]);
                }else{
                    rect(x-k,y-k,k*2+1,k*2,INK);
                    rect(x-k+1,y-k+1,k*2-1,k*2-2,base[mat]);
                    if(mat==GH_MAT_WOOD){
                        line(x-k+1,y-k+1,x+k-1,y+k-2,edge[mat]);
                        line(x-k+1,y+k-2,x+k-1,y-k+1,edge[mat]);
                    }else if(mat==GH_MAT_BRICK){
                        line(x-k+1,y-1,x+k-1,y-1,edge[mat]);
                        line(x-1,y-k+1,x-1,y-1,edge[mat]);
                        line(x+2,y,x+2,y+k-2,edge[mat]);
                    }else{
                        rect(x-k+1,y-k+1,2*k-1,1,edge[mat]);
                        line(x-k+2,y+k-3,x+k-3,y-k+2,edge[mat]);
                        plot(x-k+2,y-k+2,CREAM);
                    }
                }
                if(b->hp==1)line(x,y-k,x-2,y+k-1,INK);
            }else{
                int slant=(b->angle&2)?1:-1;
                line(x-k+1,y-slant*(k-1),x+k-1,y+slant*(k-1),base[mat]);
                plot(x,y,edge[mat]);
            }
        }
    }
}
/* Reuse the authored head, cape palette and outlined body shapes. The
   13 physical joints determine every connection during a strong impact. */
static void impact_rig(const GhState *s,int x,int y){
    const Color *p=man_colors;
    int px[GH_R_COUNT],py[GH_R_COUNT];
    for(int i=0;i<GH_R_COUNT;++i){
        px[i]=x+s->ragdoll.j[i].x/GH_PHYS_Q;
        py[i]=y+s->ragdoll.j[i].y/GH_PHYS_Q;
    }
    int hip=GH_R_HIP,chest=GH_R_CHEST,head=GH_R_HEAD;
    stroke(px[chest]-s->facing*5,py[chest]+2,
           px[hip]-s->facing*12,py[hip]+3,8,WINE);
    stroke(px[chest]-s->facing*5,py[chest]+2,
           px[hip]-s->facing*12,py[hip]+3,5,PINK);
    for(int leg=0;leg<2;++leg){
        int k=leg?GH_R_KNEE_B:GH_R_KNEE_A,f=k+1;
        int hx=px[hip]+(leg?4:-4);
        stroke(hx,py[hip],px[k],py[k],7,INK);
        stroke(hx,py[hip],px[k],py[k],5,leg?p[SKIN]:p[MID]);
        stroke(px[k],py[k],px[f],py[f],5,INK);
        stroke(px[k],py[k],px[f],py[f],3,p[SKIN]);
        rect(px[f]-3,py[f]-1,7,3,INK);
        rect(px[f]-2,py[f]-1,5,2,WOOD);
    }
    stroke(px[hip],py[hip],px[chest],py[chest],15,INK);
    stroke(px[hip],py[hip],px[chest],py[chest],12,p[MID]);
    stroke(px[hip]+s->facing*2,py[hip]-2,px[chest]+s->facing*2,py[chest],9,p[SKIN]);
    stroke(px[hip]-4,py[hip],px[hip]+4,py[hip],7,WINE);
    stroke(px[hip]-4,py[hip],px[hip]+4,py[hip],5,RED);
    for(int arm=0;arm<2;++arm){
        int a=arm?GH_R_SHOULDER_B:GH_R_SHOULDER_A,b=a+1,c=a+2;
        stroke(px[chest],py[chest],px[a],py[a],6,INK);
        stroke(px[chest],py[chest],px[a],py[a],4,p[MID]);
        stroke(px[a],py[a],px[b],py[b],6,INK);
        stroke(px[a],py[a],px[b],py[b],4,p[SKIN]);
        stroke(px[b],py[b],px[c],py[c],5,INK);
        stroke(px[b],py[b],px[c],py[c],3,p[LIGHT]);
        hand_at(px[c],py[c],p[SKIN],p[LIGHT]);
    }
    stroke(px[chest],py[chest],px[head],py[head],6,p[MID]);
    cel(px[head]-5*s->facing,py[head]-6,s->facing,head_cel,13,p);
}
static void actors(const GhState *s) {
    if(s->area==GH_BATH && s->bench_ticks>0) {
        bench_scene(s);
        return;
    }
    int x=s->x-s->camera,y=s->y;
    if(s->grounded) {
        rect(x-8,y,17,1,s->area==GH_BATH?PLUM:SHADE);
        rect(x-6,y+1,13,1,s->area==GH_BATH?WOOD:SHADE);
    }
    int kiss=0;
    if(s->area==GH_BATH) {
        int time=s->kiss_ticks;
        if(time>0) kiss=(time>GH_KISS_TICKS-12?(GH_KISS_TICKS-time)/4:time<12?time/4:3);
        int bx=GH_BATHER+6-s->camera;
        standing(s,bx,GH_GROUND,-1,1,kiss);
    }
    if(s->duel.active){standing(s,x,y,s->facing,0,0);return;}
    if(travel_pose(s,x,y)) return;
    if((s->area==GH_MARKET || (s->area==GH_WRECK && s->wreck.flight && !s->slam_active))
       && s->mode==GH_AIR && (s->vx>2 || s->vx<-2))
        flying(s,x,y);
    else if(s->area==GH_WORKSITE && s->ragdoll.ticks>3 && !s->punch_ticks && !gh_carrying_crate(s))
        impact_rig(s,x,y);
    else standing(s,x,y,s->facing,0,kiss);
    if(gh_carrying_crate(s)){
        /* Keep the small box forward of the hands and above the foot anchor. */
        freight_crate(x+s->facing*13,y-15);
    }
    /* The impact is fixed to the wall, not the actor's current position.
       A missed swing or a punch at an open doorway never creates a new hit. */
    if(s->impact_ticks>0) {
        int age=GH_IMPACT_TICKS-s->impact_ticks;
        int ix=s->impact_x-s->camera;
        int yy=s->impact_y;
        if(sees(ix-32,65)) {
            Color debris=s->area==GH_BATH?BRASS:STONE;
            if(age<5) {
                int rad=5-age;
                line(ix-rad,yy,ix+rad,yy,CREAM);
                line(ix,yy-rad,ix,yy+rad,CREAM);
            }
            /* Old synthetic dust remains a fallback for isolated art tests. */
            int count=s->physics.active?0:s->impact_break?12:6;
            for(int k=0;k<count;k++) {
                int dx=(k%5+1)*age/5;
                int drift=(k&1)?s->impact_face:-s->impact_face;
                int px=ix+drift*(3+dx);
                int py=yy-(k%4+2)*age/5+age*age/36;
                if(py>=GH_GROUND)continue;
                int size=s->impact_break && age<12 && k%3==0?2:1;
                rect(px,py,size,size,k%3==0?CREAM:debris);
            }
        }
    }
}
/* Separate conversational framing beats. Reuse authored head cels;
   rounded covered shoulders, a nod, blink and small conversational gesture.
   No added framebuffer or new sprite atlas. */
/* Reuse the original authored body cel at either street or portrait scale.
   Its non-monotonic outline has real shoulders, belly and a tapered waist.
   The guest is slightly narrower, retaining his own original palette.
   A small row-wise shear follows the chest-to-hip line without changing
   the silhouette's proportions or opening seams between rows. */
static void invitation_body(int cx,int top,int facing,int guest,int sx,int sy,int shear,int bottom,int wrap){
    const Color *p=guest?lover_colors:man_colors;
    const char *const *rows=guest?guest_body_cel:body_cel;
    int height=GH_INV_BODY_ROWS*sy;
    GhInvSpan spans[GH_INV_BODY_ROWS];
    for(int j=0;j<GH_INV_BODY_ROWS;++j)spans[j]=gh_inv_row(rows[j]);
    for(int yy=0;yy<height && top+yy<bottom;++yy){
        int j=yy/sy,center=cx+shear*yy/(height-1);
        GhInvSpan src=spans[j],dst=gh_inv_scan_cached(spans,yy,sx,sy);
        int sw=src.right-src.left,dw=dst.right-dst.left;
        /* Coalesce same-colour cells into horizontal runs; keep authored
           interior shading and interpolate only the silhouette edges. */
        for(int i=src.left;i<src.right;){
            char ch=rows[j][i];int k=i+1;
            while(k<src.right && rows[j][k]==ch)++k;
            int a=dst.left+(i-src.left)*dw/sw,b=dst.left+(k-src.left)*dw/sw;
            Color c=p[ink_index(ch)];
            if(wrap && j>=13 && ch!='#'){
                c=j==13?(guest?JADE:MILK):
                    ch=='d'?(guest?SHADOW_TEAL:STONE):(guest?TEAL:C(0xd7c6ab));
            }
            int xx=center+(facing>0?a-7*sx:7*sx-b+1);
            if(ch!=' ' && b>a)rect(xx,top+yy,b-a,1,c);
            i=k;
        }
    }
}
static void invitation_waist(int hx,int hy,int guest,int fold){
    Color cloth=guest?TEAL:C(0xd7c6ab),trim=guest?JADE:MILK;
    for(int row=0;row<7;++row){
        int w=gh_inv_wrap_width(guest,row),left=hx-w/2,y=hy+row-3;
        rect(left,y,w,1,INK);
        if(row>0 && row<6){
            rect(left+1,y,w-2,1,row==1?trim:cloth);
            /* Fabric highlight follows the bend; the garment's outline
               stays opaque and retains the same coverage. */
            if(row>1)plot(left+2+(row>=3?fold:0),y,trim);
        }
    }
}
static void invitation_arm(const GhSupportPose *q,int x,int y,int i,const Color *p,int near){
    int ax=x+q->shoulder_x[i],ay=y+q->shoulder_y[i];
    int bx=x+q->elbow_x[i],by=y+q->elbow_y[i];
    int ex=x+q->hand_x[i],ey=y+q->hand_y[i];
    /* Rear arm is painted behind the torso; front arm shares its true
       shoulder anchor. No extra crossbar over the chest. */
    stroke(ax,ay,bx,by,7,INK);stroke(bx,by,ex,ey,5,INK);
    brush(ax,ay,7,INK);brush(bx,by,6,INK);
    stroke(ax,ay,bx,by,5,near?p[SKIN]:p[MID]);
    stroke(bx,by,ex,ey,3,near?p[SKIN]:p[MID]);
    brush(ax,ay,5,near?p[SKIN]:p[MID]);brush(bx,by,4,near?p[SKIN]:p[MID]);
    /* Carry the shoulder light through the connected elbow. */
    if(near){
        brush(ax,ay,3,p[LIGHT]);
        stroke((ax+bx)/2,(ay+by)/2-1,bx,by-1,2,p[LIGHT]);
    }
    hand_at(ex,ey,p[SKIN],p[LIGHT]);
}
/* Continuous covered silhouette: outline both connected limb segments
   first, then fill across their shared joints. The pelvis, chest and head
   share one weight-transfer pose instead of independent rectangle stamps. */
static void covered_support(const GhState *s,int x,int y,int facing,int guest,int tick,int duration,int gesture,int balance_step){
    const Color *p=guest?lover_colors:man_colors;
    GhSupportPose q=balance_step?gh_support_step_pose(tick,duration,facing,gesture):
        gh_support_pose(tick,duration,facing,gesture);
    int left=x+q.foot_x[0]-4,right=x+q.foot_x[1]+4;
    rect(left,y,right-left+1,1,PLUM);rect(left+2,y+1,right-left-3,1,WOOD);
    for(int i=0;i<2;++i){
        int hx=x+q.hip_x+(i?4:-4),hy=y+q.hip_y;
        int kx=x+q.knee_x[i],ky=y+q.knee_y[i];
        int fx=x+q.foot_x[i],fy=y+q.foot_y[i];
        stroke(hx,hy,kx,ky,7,INK);stroke(kx,ky,fx,fy,5,INK);
        brush(kx,ky,6,INK);
        stroke(hx,hy,kx,ky,5,i?p[SKIN]:p[MID]);
        stroke(kx,ky,fx,fy,3,i?p[SKIN]:p[MID]);
        brush(kx,ky,4,i?p[SKIN]:p[MID]);
        rect(fx-3,fy-1,7,3,INK);rect(fx-2,fy-1,5,2,p[MID]);
        plot(fx,fy-1,p[LIGHT]);
    }
    int cx=x+q.chest_x,cy=y+q.chest_y;
    int hx=x+q.hip_x,hy=y+q.hip_y;
    int nx=x+q.head_x,ny=y+q.head_y;
    int near=facing>0?1:0;
    invitation_arm(&q,x,y,1-near,p,0);
    /* Neck and rear arm are behind the authored torso and pelvis. */
    stroke(cx,cy,nx,ny,7,INK);stroke(cx,cy,nx,ny,5,p[MID]);
    invitation_body(cx,cy-3,facing,guest,1,1,hx-cx,hy+3,0);
    invitation_waist(hx,hy,guest,balance_step?gh_support_wave(tick,duration,2):0);
    invitation_arm(&q,x,y,near,p,1);
    cel(nx-5*facing,ny-6,facing,guest?lover_head:head_cel,13,p);
    if((tick+13)%61<4)plot(nx+2*facing,ny,p[LOW]);
    (void)s;
}
/* The farewell is seen from Mandex's side of the bench. Track the
   guest's palm on the same motion mesh as the portrait, so the contact
   survives his last breath and the small lift of his elbow. */
static void parting_touch(int left,int top,int tick,const PortraitMotion *m){
    PortraitOffset palm=portrait_offset(PORTRAIT_GUEST,18,91,m);
    int reach=ease(0,48,tick,22)-ease(0,31,tick-47,13);
    int curl=ease(0,5,tick-17,11)-ease(0,5,tick-42,10);
    int x=left+18+(palm.x+8)/16-48+reach;
    int y=top+91+(palm.y+8)/16+24-reach/2;
    const Color outline=C(0x482837),shade=C(0x713733),low=C(0x934632);
    const Color skin=C(0xb5603a),warm=C(0xca7546),sun=C(0xe99c5c),nail=C(0xf2b785);
    /* The middle fingers drape over his palm as the hands meet. */
    static const signed char tips[]={-3,2,5,3};
    for(int i=0;i<4;i++){
        int kx=x-14+i,ky=y-4+i*4;
        int tip=x+tips[i],ty=ky-2+i/2+(i==3?curl/2:curl);
        stroke(kx-8,ky+3,kx,ky,6,outline);
        stroke(kx,ky,tip,ty,5,outline);
        stroke(kx-8,ky+2,kx,ky,4,skin);
        stroke(kx,ky,tip,ty,3,i<2?warm:skin);
        line(kx,ky-1,tip-1,ty-1,i?warm:sun);
        line(tip-2,ty-1,tip,ty,i?sun:nail);
    }
    /* One continuous silhouette from the near edge to the knuckles.
       Each pair is the top and bottom of a column relative to the palm. */
    static const signed char hand[][2]={
        {8,27},{7,26},{6,26},{5,25},{4,24},{2,23},{1,22},{0,21},
        {-1,20},{-2,19},{-3,18},{-4,18},{-4,17},{-5,17},{-5,16},
        {-6,16},{-6,15},{-6,15},{-6,14},{-5,14},{-4,13},{-3,12}
    };
    int wrist=x-33;
    for(int i=0;i<wrist+(int)(sizeof hand/sizeof hand[0]);i++){
        int d=wrist-i,mid=18+(d*5)/8,r=10+(d*8)/59;
        int a=d>=0?mid-r:hand[-1-d][0],b=d>=0?mid+r:hand[-1-d][1];
        int h=b-a+1;
        rect(i,y+a,1,h,outline);
        rect(i,y+a+1,1,h-2,shade);
        rect(i,y+a+1,1,h-4,low);
        rect(i,y+a+1,1,h*2/3,skin);
        rect(i,y+a+1,1,h/3,warm);
        if(d>0 || d< -4)rect(i,y+a+1,1,d>6?2:1,sun);
    }
    line(x-26,y+3,x-15,y-4,sun);
    line(x-30,y+12,x-17,y+2,warm);
    line(x-27,y+16,x-21,y+12,low);
    line(x-35,y+14,x-31,y+12,low);
    /* One slow pass of the thumb across the bather's knuckles. */
    int thumb=swell(tick<16?0:tick-16,32,5);
    stroke(x-20,y+13,x-12,y+12,7,shade);
    stroke(x-12,y+12,x-5+thumb,y+7,6,outline);
    stroke(x-21,y+11,x-12,y+11,6,skin);
    stroke(x-12,y+11,x-5+thumb,y+7,4,warm);
    line(x-15,y+9,x-5+thumb,y+5,sun);
    line(x-7+thumb,y+7,x-5+thumb,y+6,nail);
}

static void invitation_portrait(int guest,int tick,int duration,int farewell) {
    close_backdrop(guest?0:1,tick);
    int left=guest?72:32;
    /* Warm light in the open margin, behind the original painted actor. */
    int lamp=guest?26:230;
    rect(lamp-2,35,5,45,WOOD);rect(lamp-11,31,23,5,BRASS);
    disk(lamp,43,10,PLUM);disk(lamp,43,7,GOLD);disk(lamp,43,4,CREAM);
    rect(lamp-9,53,19,2,WOOD);
    PortraitMotion motion=conversation_actor_impl(guest?PORTRAIT_GUEST:PORTRAIT_MAN,
                                                  left,9,tick,duration,farewell,1);
    if(guest && farewell)parting_touch(left,9,tick,&motion);
}

#include "after_hours.h"
#include "november_stage.h"
#include "lantern_duet.h"

static void invitation_interlude(const GhState *s) {
    int t=s->bench_ticks;
    if(t>GH_BENCH_GREETING) {
        GhState shot=*s;
        int local=GH_BENCH_TOTAL-t;
        shot.camera=ease(s->camera>16?s->camera-16:0,s->camera,local,60);
        baths(&shot);
        rect(0,108,GH_WIDTH,60,DEEP);
        rect(0,108,GH_WIDTH,2,BRASS);
        rect(0,113,GH_WIDTH,1,TEAL);
        sign(15,126,"AFTER HOURS",CREAM);
        sign(15,138,"THE LAST LANTERNS",GOLD);
    } else if(t>GH_BENCH_REPLY) {
        invitation_portrait(1,GH_BENCH_GREETING-t,90,0);
    } else if(t>GH_BENCH_WELCOME) {
        invitation_portrait(0,GH_BENCH_REPLY-t,90,0);
    } else if(t>GH_BENCH_CORE && t<=GH_BENCH_CORE+88) {
        lantern_kiss(GH_BENCH_CORE+88-t,88,1);
    } else if(t>GH_BENCH_CORE) {
        /* Two covered conversational beats: the listener stays planted
           while the speaker takes one ordinary lateral balance step. */
        int first=t>GH_BENCH_SETTLE;
        int local=(first?GH_BENCH_WELCOME:GH_BENCH_SETTLE)-t;
        /* Pan as one connected shot. A continuous 240-tick camera arc
           avoids jumping the backdrop between the two conversation beats. */
        GhState shot=*s;
        int whole=GH_BENCH_WELCOME-t;
        int drift=gh_support_wave(whole,240,7);
        shot.camera=s->camera+drift;
        if(shot.camera>GH_BATH_WIDTH-GH_WIDTH)shot.camera=GH_BATH_WIDTH-GH_WIDTH;
        baths(&shot);
        int anchor=GH_BATHER-shot.camera;
        covered_support(s,anchor-19,GH_GROUND,1,0,local,120,first?3:8,!first);
        covered_support(s,anchor+19,GH_GROUND,-1,1,local,120,first?8:3,first);
    } else if(t>GH_BENCH_RETURN) {
        invitation_portrait(1,GH_BENCH_OUTRO-t,60,1);
    } else {
        /* Covered recovery shot: planted feet, connected knees/hips and
           gentle breathing; transition to the exact ordinary pose near end. */
        baths(s);
        if(t>12){
            int local=GH_BENCH_RETURN-t;
            covered_support(s,s->x-s->camera,GH_GROUND,s->facing,0,local,GH_BENCH_RETURN,3,0);
            covered_support(s,GH_BATHER+6-s->camera,GH_GROUND,-1,1,local,GH_BENCH_RETURN,2,0);
        }else{
            GhState shot=*s;
            shot.bench_ticks=0;shot.vx=shot.vy=0;shot.walk_distance=0;
            actors(&shot);
        }
    }
}

typedef struct {
    const char *label;
    int x;
} Destination;

static Destination work_destination(const GhState *s) {
    const GhDistrictLayout *p=&s->site;
    if(gh_relay_site(s)){
        for(int i=0;i<3;++i){
            if(!(s->work_tags&(1<<i))){
                static const char *const numbered[]={"Signal hoop 1","Signal hoop 2","Signal hoop 3"};
                return (Destination){s->work_watch&&gh_watch_ordered(s->watch_selected)?numbered[i]:"Signal hoop",p->tag[i]};
            }
        }
    }else{
        if(gh_repair_site(s)){
            if(!(s->work_tags&4))return (Destination){"Main power",p->tag[2]};
            if(!(s->work_tags&1))return (Destination){"Roof relay",s->y==GH_ROOF?p->tag[0]:p->ladder};
            if(!(s->work_tags&2))return (Destination){"Output switch",p->tag[1]};
        }
        if(s->work_hits[0]<p->strength[0])return (Destination){"First gate",p->gate[0]};
        if((p->required&4) && !(s->work_tags&4))return (Destination){"Inspection point",p->tag[2]};
        if(!(s->work_tags&1) && (p->mode!=GH_JOB_GROUND_FIRST || (s->work_tags&2))){
            if(s->y!=GH_ROOF)return (Destination){"Roof ladder",p->ladder};
            return (Destination){gh_freight_site(s)?"Roof permit":"Rooftop tag",p->tag[0]};
        }
        if(s->work_hits[1]<p->strength[1])return (Destination){"Second gate",p->gate[1]};
        if(!(s->work_tags&2))return (Destination){gh_freight_site(s)?"Supply crate":"Ground tag",p->tag[1]};
    }
    if(p->mode==GH_JOB_RETURN)
        return (Destination){s->work_finished?"Continue at office":"Return to office",GH_WORK_CONTACT_X};
    return (Destination){s->work_finished?"Continue at terminal":"Dispatch terminal",p->terminal};
}

static Destination street_destination(const GhState *s) {
    if(s->area==GH_WHARF){
        if(s->wharf_done){
            if(s->story_done>=GH_CHAPTERS)return gh_watch_completed_mask(s)==GH_WATCH_ALL?
                (Destination){"Contact directory",GH_CONTACT_BOARD}:(Destination){"Night watch",GH_WATCH_BOARD};
            return (Destination){"Campaign ferry",GH_STORY_GATE};
        }
        if(s->wharf_gate_a<GH_WALL_HITS)return (Destination){"Freight gate",GH_GATE_A};
        if(!(s->wharf_tags&1))return s->y==GH_ROOF ?
            (Destination){"Cargo manifest",GH_TAG_A}:(Destination){"Catwalk ladder",GH_WHARF_LADDER};
        if(s->wharf_gate_b<GH_WALL_HITS)return (Destination){"Flood gate",GH_GATE_B};
        if(!(s->wharf_tags&2))return (Destination){"Cargo seal",GH_TAG_B};
        return (Destination){"Signal lantern",GH_SIGNAL};
    }
    if(s->won)return (Destination){"Pier entrance",GH_WHARF_DOOR};
    if(s->shutter_hits<GH_WALL_HITS){
        if(!s->visits)return (Destination){"Explore the stalls",GH_STALL_A};
        return (Destination){"Kitchen shutter",GH_SHUTTER};
    }
    if(s->y>GH_ROOF && s->mode!=GH_AIR)return (Destination){"Kitchen ladder",GH_LADDER};
    if(s->x<GH_LANDING)return (Destination){"Rooftop sling",GH_SLING};
    return (Destination){"Rooftop stew",GH_POT};
}

static void destination_label(const GhState *s,Destination goal) {
    int width=19+label_length(goal.label)*6;
    rect(3,16,width,12,UI_SLATE);
    int x=9,y=21;
    if(s->x+12<goal.x || s->x-12>goal.x){
        int dir=s->x<goal.x?1:-1;
        line(x-dir*2,y-3,x+dir,y,UI_AMBER);line(x+dir,y,x-dir*2,y+3,UI_AMBER);
    }else{
        rect(x-2,y-2,5,5,UI_AMBER);rect(x-1,y-1,3,3,UI_SLATE);
    }
    gh_text(surface,17,18,goal.label,UI_TEXT,1);
}

static void work_rewards(const GhState *s) {
    int ruined=gh_phys_ruins(&s->physics),broken=gh_phys_destroyed(&s->physics);
    char wreck[]="Wreck 0/2 00/0";
    wreck[6]=(char)('0'+ruined);
    wreck[10]=(char)('0'+broken/10);wreck[11]=(char)('0'+broken%10);
    wreck[13]=(char)('0'+gh_wreck_goal(s->work_id));
    rect(3,30,250,11,UI_SLATE);
    stamp_mark(7,32,s->work_bonus,UI_MINT);
    gh_text(surface,16,32,"Hoop",UI_TEXT,1);
    if(s->work_sky || (s->physics.loft.phase==GH_FRAME_STANDING &&
                       s->physics.frame.phase==GH_FRAME_STANDING)){
        stamp_mark(50,32,s->work_sky,UI_MINT);
    }else{
        line(50,33,55,38,UI_AMBER);line(55,33,50,38,UI_AMBER);
    }
    gh_text(surface,59,32,"Sky deck",UI_TEXT,1);
    gh_text(surface,110,32,gh_wreck_ready(s)?"Wreck ready":wreck,UI_MUTED,1);
    if(s->work_par>0){
        int left=s->work_par-s->work_elapsed;
        int seconds=left>0?(left+59)/60:0;
        char pace[]="Pace 00s";
        pace[5]=(char)('0'+seconds/10);pace[6]=(char)('0'+seconds%10);
        gh_text(surface,197,32,s->work_finished?(s->work_pace?"Pace met":"Pace late"):
            left<0?"Pace late":pace,left<0?UI_AMBER:UI_MINT,1);
    }
}

static void watch_trial_hud(const GhState *s){
    char time[]="Time 00:00",par[]="Par 00:00",best[]="Best --:--";
    int i=s->watch_selected;
    gh_watch_clock(s->work_elapsed,time+5);
    gh_watch_clock(s->work_par,par+4);
    int valid=i>=0 && i<GH_WATCH_COUNT;
    if(valid && s->watch_best[i])gh_watch_clock(s->watch_best[i],best+5);
    rect(3,30,250,11,UI_SLATE);
    gh_text(surface,8,32,time,s->work_elapsed>s->work_par?UI_AMBER:UI_TEXT,1);
    gh_text(surface,82,32,par,UI_MUTED,1);
    gh_text(surface,151,32,best,UI_TEXT,1);
    if(valid && (s->watch_gold&(1u<<i)))gh_text(surface,221,32,"GOLD",GOLD,1);
}
static int watch_count(unsigned mask){
    int n=0;for(;mask;mask&=mask-1)++n;return n;
}
static void watch_board_hud(const GhState *s){
    char count[]="Patrols 00/16   Gold 00/16";
    int done=watch_count(gh_watch_completed_mask(s)),gold=watch_count(s->watch_gold);
    count[8]=(char)('0'+done/10);count[9]=(char)('0'+done%10);
    count[21]=(char)('0'+gold/10);count[22]=(char)('0'+gold%10);
    rect(3,30,250,11,UI_SLATE);
    gh_text(surface,8,32,count,UI_TEXT,1);
}
static void interaction(const GhState *s) {
    const char *prompt=gh_prompt();
    const char *msg=s->message_ticks?s->message:0;
    int has_prompt=prompt && *prompt,has_msg=msg && *msg;
    if(!has_prompt && !has_msg)return;
    /* All authored messages fit two 40-character lines. Split the first at
       a word boundary so the prompt can stay visible above the dialogue. */
    enum { COLUMNS=40 };
    char first[COLUMNS+1];
    const char *tail=0;
    if(has_msg && label_length(msg)>COLUMNS){
        int split=COLUMNS;
        while(split && msg[split]!=' ')--split;
        if(!split)split=COLUMNS;
        for(int i=0;i<split;++i)first[i]=msg[i];
        first[split]=0;
        tail=msg+split;
        while(*tail==' ')++tail;
        msg=first;
    }
    int top=GH_HEIGHT-4-(has_prompt+has_msg+!!tail)*11;
    rect(3,top,250,GH_HEIGHT-2-top,UI_INK);
    int y=top+3;
    if(has_prompt){
        /* Ordinary action prefixes ("USE  ", "PUNCH  ") share the actual
           game prompt. Inline dialogue and special controls remain intact. */
        int n=0;
        while(prompt[n]>='A' && prompt[n]<='Z' && n<5)++n;
        if(n && prompt[n]==' ' && prompt[n+1]==' '){
            char key[6];
            for(int i=0;i<n;++i)key[i]=prompt[i];
            key[n]=0;
            gh_text(surface,8,y,key,UI_AMBER,1);
            gh_text(surface,13+n*6,y,prompt+n+2,UI_TEXT,1);
        }else gh_text(surface,8,y,prompt,UI_TEXT,1);
        if(s->mode==GH_CHARGE){
            rect(183,y+2,64,3,UI_SLATE);
            rect(183,y+2,s->charge*64/GH_MAX_CHARGE,3,s->charge==GH_MAX_CHARGE?UI_MINT:UI_AMBER);
        }
        y+=11;
    }
    if(has_msg){
        gh_text(surface,8,y,msg,UI_MUTED,1);
        if(tail)gh_text(surface,8,y+11,tail,UI_MUTED,1);
    }
}

static void hud(const GhState *s) {
    const char *location=s->area==GH_WORKSITE?(s->work_watch?gh_watch_name(s->watch_selected):s->work_story?gh_sector_name(s->work_story,s->work_stage):
        gh_chapter_name(s->site.theme+1)):s->area==GH_WHARF?"Lantern Wharf":
        s->area==GH_MARKET?"Midnight Market":"After Hours Baths";
    char title[32];
    title_case(location,title);
    int title_width=label_length(title)*6;
    rect(3,3,title_width+10,12,UI_INK);
    gh_text(surface,8,5,title,UI_TEXT,1);
    if(s->area==GH_MARKET || s->area==GH_WHARF){
        int market=s->area==GH_MARKET;
        char progress[]="Clues 0/3",cargo[]="Tags 0/2";
        progress[6]=(char)('0'+!!(s->visits&1)+!!(s->visits&2)+!!(s->visits&4));
        cargo[5]=(char)('0'+!!(s->wharf_tags&1)+!!(s->wharf_tags&2));
        const char *status=market?(s->won?"Stew found":progress):(s->wharf_done?"Ferry ready":cargo);
        int w=label_length(status)*6;
        rect(248-w-5,3,w+10,12,UI_INK);
        gh_text(surface,248-w,5,status,UI_MINT,1);
        destination_label(s,street_destination(s));
        if(!market && s->story_done>=GH_CHAPTERS)watch_board_hud(s);
        if(!market && s->wharf_bell!=GH_BELL_MISSING){
            const char *bell=s->wharf_bell==GH_BELL_FITTED?"Bell repaired":"Brass clapper";
            rect(165,16,88,12,UI_SLATE);
            gh_text(surface,170,18,bell,UI_MUTED,1);
        }
    }else if(s->area==GH_WORKSITE){
        char job[]="Job 0000",chapter[]="Ch 00 - 1/4";
        gh_four_digits(s->work_id+1,job+4);
        chapter[3]=(char)('0'+s->work_story/10);chapter[4]=(char)('0'+s->work_story%10);
        chapter[8]=(char)('1'+s->work_stage);
        char watch[]="Watch 00/16";
        int number=gh_watch_index(s->watch_selected)+1;
        watch[6]=(char)('0'+number/10);watch[7]=(char)('0'+number%10);
        const char *context=s->work_watch?watch:s->work_story?chapter:job;
        int w=label_length(context)*6;
        rect(248-w-5,3,w+10,12,UI_INK);
        gh_text(surface,248-w,5,context,UI_MUTED,1);
        destination_label(s,work_destination(s));
        int count=!!(s->work_tags&1)+!!(s->work_tags&2)+!!(s->work_tags&4);
        char progress[]="0/2";
        progress[0]=(char)('0'+count);progress[2]=s->site.required==7?'3':'2';
        const char *unit=gh_relay_site(s)?"Hoops":gh_repair_site(s)?"Relays":"Tags";
        if(s->work_finished || gh_carrying_crate(s)){
            const char *status=s->work_finished?"Complete":"Carrying crate";
            w=label_length(status)*6;
            rect(248-w-5,16,w+10,12,UI_SLATE);
            gh_text(surface,248-w,18,status,UI_MINT,1);
        }else{
            int x=248-24-label_length(unit)*6;
            rect(x-5,16,253-x+5,12,UI_SLATE);
            gh_text(surface,x,18,unit,UI_MINT,1);
            gh_text(surface,230,18,progress,UI_MINT,1);
        }
        if(s->work_watch)watch_trial_hud(s);
        else if(!s->work_story)work_rewards(s);
    }
    interaction(s);
}

/* Dots follow the exact neutral-input foot trajectory, with a shape and
   color distinction at the predicted landing. No persistent particle pool. */
static void sling_guide(const GhState *s) {
    GhSlingTrace trace;
    gh_sling_trace(s->charge,&trace);
    Color color=trace.roof?AQUA:PEACH;
    for(int i=0;i<trace.count-1;++i)
        rect(trace.x[i]-s->camera,trace.y[i]-2,2,2,color);
    if(trace.count) {
        int i=trace.count-1,x=trace.x[i]-s->camera,y=trace.y[i]-2;
        if(trace.roof) {
            line(x-4,y,x,y-4,color); line(x,y-4,x+4,y,color);
            line(x+4,y,x,y+2,color); line(x,y+2,x-4,y,color);
        } else {
            line(x-3,y-3,x+3,y+3,color); line(x+3,y-3,x-3,y+3,color);
        }
    }
}

/* Optional in-world contact cinematic. First shot establishes the real
   district, second previews the actual route, third returns to the office.
   The copied camera never moves the live actor or changes simulation. */
/* The district cast wear distinctive work clothes in medium close-ups.
   All drawing uses the shared RGB555 surface, without an extra buffer. */
typedef struct {Color skin,light,shadow,hair,hairlight,coat,collar;int style;} GhCineLook;
static void cinema_speaker(int role,int tick,int duration,Color trim){
    static const GhCineLook look[GH_CINE_COUNT]={
        {C(0xd89368),C(0xf3ba85),C(0x95534b),C(0x51312b),C(0x925b3c),WINE,RED,3},
        {BRASS,GOLD,RUST,INK,WOOD,TEAL,JADE,0},
        {C(0xb58066),C(0xe0ac83),C(0x80504a),C(0x59525a),STONE,TEAL,BRASS,2},
        {C(0xb98061),C(0xe3ac7d),C(0x795044),C(0x302529),C(0x59423c),C(0x454c55),JADE,3},
        {C(0xe1a887),C(0xf1ca9a),C(0x99625f),C(0x835347),C(0xb27553),C(0x36596e),AQUA,1},
        {C(0xc49578),C(0xe8bb8d),C(0x845f52),C(0x342d38),C(0x655264),C(0x444d66),LILAC,4},
        {C(0xab7458),C(0xdca37a),C(0x714940),C(0x352a31),C(0x664b43),C(0x4e575e),GOLD,2},
        {C(0x99624d),C(0xd2936a),C(0x673f40),C(0x292733),C(0x554252),C(0x335b60),JADE,1},
        {C(0xc58d6b),C(0xe6ae7c),C(0x884a40),C(0x674538),C(0xa66c4a),C(0x5d3837),RUST,3},
        {C(0xe3b08d),C(0xffd5ab),C(0xa96d5b),C(0x4d362c),C(0x936c45),C(0x416052),JADE,5},
        {C(0xb37a68),C(0xe2ab8a),C(0x875350),C(0x4f465e),C(0x82738c),C(0x4c4162),LILAC,4},
        {C(0xd2a082),C(0xf2c49a),C(0x96645a),C(0x68616b),C(0xb5a7a1),C(0xbdb3a1),WINE,6}
    };
    const GhCineLook *p=&look[role];
    GhCinePose q=gh_cine_pose(role,tick,duration);
    int left=q.left,cx=left+GH_CINE_PANEL_W/2,f=q.facing;
    int hy=70+q.bob,neck=hy+18,shoulder=104+q.bob;
    rect(left,38,GH_CINE_PANEL_W,94,UI_INK);
    rect(left+3,40,GH_CINE_PANEL_W-6,90,SHADE);
    disk(cx,81,36,PLUM);disk(cx,81,30,DEEP);
    for(int j=0;j<3;++j)rect(left+4,45+25*j,GH_CINE_PANEL_W-8,1,SLATE);
    if(role==GH_CINE_STEW){
        int y=90+q.bob;
        for(int side=-1;side<=1;side+=2){
            disk(cx+side*29,y+7,8,INK);disk(cx+side*29,y+7,5,BRASS);
        }
        rect(cx-24,y,49,29,INK);disk(cx,y+17,22,INK);
        rect(cx-21,y+2,43,24,WOOD);disk(cx,y+17,19,BRASS);
        rect(cx-27,y-3,55,6,GOLD);rect(cx-23,y-1,47,3,DEEP);
        disk(cx-11,y+9,5,CREAM);disk(cx-11,y+9,2,INK);
        line(cx+6,y+10,cx+14,y+(q.blink?10:7),INK);
        rect(cx-3,y+17,q.mouth?8:5,q.mouth?3:1,INK);
        for(int j=0;j<3;++j){
            int x=cx-12+j*12+gh_support_wave(tick,duration,3);
            line(x,80-j*3,x+3,70-j*3,LILAC);line(x+3,70-j*3,x,63-j*3,CREAM);
        }
    }else{
        /* Rounded overlapping shoulder masses and a connected neck. */
        disk(cx-18,shoulder+8,16,INK);disk(cx+18,shoulder+8,16,INK);
        rect(cx-22,shoulder,45,27-q.bob,INK);
        disk(cx-18,shoulder+8,13,p->coat);disk(cx+18,shoulder+8,13,p->coat);
        rect(cx-20,shoulder+1,41,24-q.bob,p->coat);
        rect(cx-9,neck-4,19,16,INK);rect(cx-7,neck-3,15,14,p->skin);
        rect(cx-7,neck-3,5,12,p->shadow);
        line(cx-17,shoulder,cx-6,122,p->collar);
        line(cx+17,shoulder,cx+5,122,p->collar);
        rect(cx-3,shoulder+7,7,20-q.bob,DEEP);plot(cx,shoulder+14,GOLD);
        int hx=cx+f*q.nod/2;
        if(role==GH_CINE_MANDEX){
            /* Retain Mandex's canonical swept hair and aviators. */
            int x0=hx-f*19;
            for(int y=0;y<13;++y)for(int x=0;head_cel[y][x];++x)
                if(head_cel[y][x]!=' ')rect(x0+f*x*3-(f<0?2:0),hy-20+y*3,3,3,man_colors[ink_index(head_cel[y][x])]);
            if(q.mouth)rect(hx+f*11-2,hy+9,5,2,CREAM);
        }else{
            disk(hx,hy,21,INK);disk(hx,hy,19,p->skin);
            disk(hx+f*4,hy-2,15,p->light);
            rect(hx-13,hy+5,27,11,p->skin);disk(hx+f*3,hy+10,11,p->skin);
            disk(hx-f*17,hy+2,5,p->shadow);disk(hx-f*17,hy+2,3,p->skin);
            disk(hx-f*3,hy-12,15,p->hair);disk(hx-f*12,hy-8,8,p->hair);
            rect(hx-13,hy-20,25,5,p->hair);
            line(hx-10,hy-17,hx+6,hy-19,p->hairlight);
            line(hx-13,hy-13,hx+1,hy-17,p->hairlight);
            if(p->style==1 || p->style==5){
                disk(hx-f*14,hy-15,8,p->hair);disk(hx-f*18,hy-4,6,p->hair);
                line(hx-f*18,hy-6,hx-f*16,hy+8,p->hairlight);
            }else if(p->style==2 || p->style==6){
                rect(hx-21,hy-24,43,8,INK);rect(hx-19,hy-25,39,7,p->collar);
                rect(hx-21,hy-17,43,3,p->coat);
                if(p->style==6){disk(hx-12,hy-23,8,p->coat);disk(hx,hy-23,9,p->coat);disk(hx+12,hy-23,8,p->coat);}
            }
            int ey=hy-1+q.nod/2;
            for(int i=0;i<2;++i){
                int x=hx+f*(i?10:-4);
                rect(x-3,ey-5,7,2,p->hair);rect(x-2,ey,5,q.blink?1:2,INK);
                if(!q.blink)plot(x+f,ey,CREAM);
            }
            if(p->style==4){
                for(int i=0;i<2;++i){int x=hx+f*(i?10:-4);rect(x-4,ey-3,9,1,BRASS);rect(x-4,ey+3,9,1,BRASS);rect(x-4,ey-2,1,5,BRASS);rect(x+4,ey-2,1,5,BRASS);}
                line(hx+f,ey,hx+f*5,ey,BRASS);
            }
            line(hx+f*4,ey+1,hx+f*8,ey+6,p->shadow);plot(hx+f*7,ey+5,p->light);
            if(p->style==3){disk(hx+f*3,hy+12,11,p->hair);rect(hx-8,hy+7,19,4,p->hair);}
            rect(hx+f*4-4,hy+11,9,q.mouth?3:1,INK);
            if(q.mouth)rect(hx+f*4-3,hy+11,7,1,CREAM);
        }
        /* The open-hand gesture is anchored to a clothed arm. */
        int ex=cx+f*26,ey=shoulder+14,handx=cx+f*(29+q.gesture/3),handy=ey-q.gesture;
        stroke(cx+f*18,shoulder+5,ex,ey,10,INK);
        stroke(cx+f*18,shoulder+5,ex,ey,7,p->coat);
        stroke(ex,ey,handx,handy,8,INK);stroke(ex,ey,handx,handy,5,p->coat);
        disk(handx,handy,4,p->skin);plot(handx+f,handy-2,p->light);
    }
    rect(left,38,GH_CINE_PANEL_W,2,trim);rect(left,130,GH_CINE_PANEL_W,2,trim);
    rect(left,38,2,94,trim);rect(left+GH_CINE_PANEL_W-2,38,2,94,trim);
}

static void story_briefing(const GhState *s){
    int elapsed=GH_BRIEF_TOTAL-s->briefing_ticks;
    int beat=elapsed/GH_BRIEF_BEAT,local=elapsed%GH_BRIEF_BEAT;
    const GhDistrictLayout *p=&s->site;
    Color trim=work_trim[p->theme];
    GhState shot=*s;
    int limit=p->width-GH_WIDTH;
    int target=(p->gate[1]+p->terminal)/2-128;
    if(gh_relay_site(s))target=p->tag[1]-128;
    target=gh_phys_clamp(target,0,limit);
    if(beat==0)shot.camera=ease(s->camera,gh_phys_clamp(p->gate[0]-128,0,limit),local,GH_BRIEF_BEAT);
    else if(beat==1)shot.camera=ease(gh_phys_clamp(p->gate[0]-128,0,limit),target,local,GH_BRIEF_BEAT);
    else shot.camera=ease(target,s->camera,local,GH_BRIEF_BEAT);
    worksite(&shot);physics_bodies(&shot);
    if(beat!=1){
        actors(&shot);
        cinema_speaker(gh_cine_role(gh_story_contact(s->work_story)),local,GH_BRIEF_BEAT,trim);
    }
    rect(0,0,256,24,INK);rect(0,23,256,1,trim);
    gh_text(surface,8,4,gh_chapter_name(s->work_story),trim,1);
    gh_text(surface,8,14,gh_sector_name(s->work_story,s->work_stage),CREAM,1);
    rect(0,145,256,47,INK);rect(0,145,256,1,trim);
    gh_text(surface,8,150,gh_story_contact(s->work_story),GOLD,1);
    const char *line=beat==0?gh_brief_context(s->work_story,s->work_stage):
        beat==1?gh_brief_plan(s->work_stage,p->mode):gh_brief_finish(s->work_stage,p->mode);
    gh_text(surface,8,161,line,CREAM,1);
    gh_text(surface,8,175,"MOVE OR USE TO SKIP",LILAC,1);
    rect(8,187,240,2,SHADE);rect(8,187,elapsed*240/GH_BRIEF_TOTAL,2,trim);
    if(beat==1){
        /* A small layout strip highlights real objective coordinates,
           not a second invented map. */
        rect(12,32,232,32,INK);rect(15,59,226,1,STONE);
        if(!gh_relay_site(s)){
            int l=16+p->roof_l*224/p->width,r=16+p->roof_r*224/p->width;
            rect(l,44,r-l+1,2,trim);
            for(int i=0;i<2;++i)
                rect(16+p->gate[i]*224/p->width,47,2,12,s->work_hits[i]>=p->strength[i]?JADE:PEACH);
        }
        for(int i=0;i<3;++i)if(p->required&(1<<i)){
            int tx=16+p->tag[i]*224/p->width;
            int yy=gh_relay_site(s)?45-gh_relay_height(p->theme,i)/4:i==0?42:53;
            rect(tx-2,yy,5,5,s->work_tags&(1<<i)?JADE:GOLD);
        }
        plot(16+p->terminal*224/p->width,54,CREAM);
    }
}
/* Chapter endings share the real environments and the same authored
   art as gameplay. A short camera move and a ten-light route strip
   connect each resolution to the rest of the night. */
static void chapter_cinematic(const GhState *s){
    int chapter=s->chapter_scene;
    int beat=gh_chapter_beat_index(chapter,s->chapter_ticks);
    int elapsed=gh_chapter_duration(chapter)-s->chapter_ticks;
    int local=elapsed%GH_CHAPTER_BEAT;
    GhChapterBeat b=gh_chapter_beat(chapter,beat);
    GhState shot=*s;
    int offset=gh_support_wave(local,GH_CHAPTER_BEAT,12);
    shot.camera=gh_phys_clamp(s->camera+(beat&1?-offset:offset),0,gh_world_width(s)-GH_WIDTH);
    Color trim=work_trim[chapter-1];
    if(s->area==GH_WORKSITE)worksite(&shot);
    else if(s->area==GH_WHARF)wharf(&shot);
    else market(&shot);
    physics_bodies(&shot);actors(&shot);
    cinema_speaker(gh_cine_role(b.speaker),local,GH_CHAPTER_BEAT,trim);
    rect(0,0,GH_WIDTH,34,INK);
    rect(0,33,GH_WIDTH,1,trim);
    char heading[]="CHAPTER 00 / 10";
    heading[8]=(char)('0'+chapter/10);heading[9]=(char)('0'+chapter%10);
    gh_text(surface,8,4,heading,GOLD,1);
    gh_text(surface,8,15,gh_chapter_title(chapter),CREAM,1);
    if(chapter>=3 && (s->crises_clean&(1u<<(chapter-3))))gh_text(surface,188,4,"CLEAN",AQUA,1);
    for(int i=0;i<GH_CHAPTERS;++i){
        int x=8+i*24;
        rect(x,26,20,3,i<chapter?trim:SHADE);
        if(i==chapter-1)plot(x+9,25,CREAM);
    }
    rect(0,133,GH_WIDTH,59,INK);rect(0,133,GH_WIDTH,1,trim);
    gh_text(surface,8,138,b.speaker,GOLD,1);
    gh_text(surface,8,149,b.line,CREAM,1);
    gh_text(surface,8,175,chapter==10&&beat==gh_chapter_beats(chapter)-1?"USE TO RETURN - CONTACTS STAY OPEN":"MOVE OR USE TO CONTINUE",LILAC,1);
    rect(8,187,240,2,SHADE);
    rect(8,187,elapsed*240/gh_chapter_duration(chapter),2,trim);
}
/* Two adult regulars share the world rather than opening a separate menu.
   Their compact, fully dressed sprites use the existing clipped rasterizer. */
static void nightlife_actor(const GhState *s,int world_x,int rafe){
    int x=world_x-s->camera,y=GH_GROUND;
    if(!sees(x-15,31))return;
    int face=s->x<world_x?-1:1;
    int gesture=rafe && s->duel.active &&
        s->duel.tick>=gh_duel_target(&s->duel)-gh_duel_window(&s->duel) &&
        s->duel.tick<=gh_duel_target(&s->duel)+gh_duel_window(&s->duel);
    Color skin=rafe?C(0xb98061):C(0xdba07c),light=rafe?C(0xe3ac7d):CREAM;
    Color jacket=rafe?C(0x454c55):C(0x5e3445),trim=rafe?JADE:BRASS;
    Color hair=rafe?C(0x302529):C(0x51352d);
    rect(x-10,y-2,22,2,DEEP);
    /* Boots, trousers, shoulders, jacket and rolled sleeves. */
    rect(x-7,y-18,6,16,INK);rect(x+1,y-18,6,16,INK);
    rect(x-6,y-17,3,12,SLATE);rect(x+2,y-17,3,12,SLATE);
    rect(x-8,y-4,8,4,INK);rect(x+1,y-4,8,4,INK);
    disk(x-7,y-31,6,INK);disk(x+7,y-31,6,INK);
    rect(x-10,y-35,21,19,INK);rect(x-8,y-34,17,16,jacket);
    disk(x-7,y-31,4,jacket);disk(x+7,y-31,4,jacket);
    rect(x-2,y-35,5,16,DEEP);line(x-7,y-34,x-3,y-26,trim);
    line(x+7,y-34,x+3,y-26,trim);
    rect(x-7,y-18,15,2,INK);rect(x-1,y-18,3,2,BRASS);
    int arm=gesture?5:0;
    int guard=rafe && s->duel.active;
    for(int side=-1;side<=1;side+=2){
        int elbow=x+side*12,hand_x=elbow,hand_y=y-21-arm;
        if(guard){
            hand_x=x+side*8;
            hand_y=y-31-arm;
            if(gesture && side==face && gh_duel_expected(&s->duel)==GH_DUEL_DODGE){
                hand_x=x+face*19;hand_y=y-32;
            }
        }
        joint(x+side*9,y-32,elbow,y-26,6,INK,jacket);
        joint(elbow,y-26,hand_x,hand_y,5,INK,skin);
        disk(hand_x,hand_y,2,light);plot(hand_x,hand_y+1,skin);
        if(!guard)rect(hand_x-2,hand_y-4,4,2,trim);
    }
    rect(x-3,y-40,6,6,skin);disk(x,y-44,8,INK);
    rect(x-6,y-49,12,10,skin);rect(x-4,y-48,8,7,light);
    rect(x-7,y-52,13,5,hair);rect(x-6,y-53,9,2,hair);
    rect(x-face*5,y-50,3,5,hair);plot(x+face*6,y-44,skin);
    int blink=(s->frame+world_x)%131<4;
    rect(x+face-3,y-46+blink,5,1,INK);
    if(rafe)rect(x-4,y-41,8,2,C(0x795044));
    line(x-2,y-42,x+3,y-42,WOOD);
    sign(x-10,y-62,rafe?"RAFE":"SILAS",GOLD);
}
static void duel_panel(const GhState *s){
    const GhDuel *d=&s->duel;
    int period=gh_duel_period(d),target=gh_duel_target(d),window=gh_duel_window(d);
    rect(12,34,232,67,UI_INK);rect(12,34,232,2,GOLD);
    gh_text(surface,19,41,d->tier?"RAFE - ELITE SPARRING":"RAFE - DOCKSIDE SPARRING",UI_TEXT,1);
    char round[]="Round 1/8   Score 0/8";
    round[6]=(char)('1'+d->round);round[18]=(char)('0'+d->score);
    gh_text(surface,19,53,round,UI_MUTED,1);
    char record[]="Best 0  Run 0";
    record[5]=(char)('0'+d->best[d->tier]);record[12]=(char)('0'+d->streak);
    gh_text(surface,151,53,record,UI_MUTED,1);
    rect(20,68,216,8,UI_SLATE);
    int left=(target-window)*214/period,right=(target+window)*214/period;
    rect(21+left,69,right-left+1,6,UI_MINT);
    int cursor=d->tick*214/period;
    rect(20+cursor,65,2,14,CREAM);
    const char *cue=d->judged>0?"NICE TIMING":d->judged<0?"MISSED - NEXT ROUND":
        gh_duel_expected(d)==GH_DUEL_STRIKE?"PUNCH IN THE GREEN":"JUMP IN THE GREEN";
    gh_text(surface,19,84,cue,d->judged<0?UI_AMBER:UI_MINT,1);
}
static void heat_panel(const GhState *s){
    if(!s->heat.score)return;
    char heat[]="Heat 0000  x0   Best 0000",digits[5];
    gh_four_digits(s->heat.score,digits);
    for(int i=0;i<4;++i)heat[5+i]=digits[i];
    heat[12]=(char)('0'+s->heat.combo);
    gh_four_digits(s->best_heat,digits);
    for(int i=0;i<4;++i)heat[21+i]=digits[i];
    rect(3,42,250,11,UI_INK);
    gh_text(surface,8,44,heat,s->heat.combo>1?UI_AMBER:UI_TEXT,1);
    rect(183,46,64,3,UI_SLATE);
    rect(183,46,s->heat.timer*64/GH_HEAT_WINDOW,3,UI_AMBER);
}

/* Separate live arena presentation, using the same framebuffer and
   player art. Bright cues distinguish repair, jump and attack targets. */
static void crisis_scene(const GhState *s){
    const GhCrisis *c=&s->crisis;
    int ch=s->work_story,w=s->site.width,cam=s->camera;
    const GhCrisisScript *script=gh_crisis_script(ch);
    Color trim=work_trim[ch-1],wall=work_wall[ch-1];
    rect(0,0,GH_WIDTH,GH_HEIGHT,DEEP);
    rect(0,46,GH_WIDTH,105,wall);
    for(int k=cam/64;k<=cam/64+5;++k){
        int x=k*64-cam;
        rect(x,46,5,103,INK);rect(x+1,46,2,103,trim);
        line(x+5,49,x+59,83,SHADE);line(x+59,49,x+5,83,SHADE);
        rect(x+11,92,43,48,INK);rect(x+13,94,39,44,SHADOW_TEAL);
        for(int i=0;i<4;++i)rect(x+17+i*8,100,3,31,TEAL);
        rect(x+17,102,31,2,trim);
        disk(x+33,119,10,SLATE);disk(x+33,119,7,INK);
        int needle=(s->frame/4+k*3)%9-4;
        line(x+33,119,x+33+needle,113,PEACH);
        /* District machinery changes silhouette, not just palette. */
        if(ch==3){
            for(int j=0;j<3;++j){rect(x+10+j*14,64,10,16,AQUA);rect(x+12+j*14,66,6,12,TEAL);}
        }else if(ch==4){
            for(int j=0;j<3;++j){int px=x+15+j*16;disk(px,70,7,LILAC);disk(px,70,4,DEEP);plot(px-2,68,CREAM);}
        }else if(ch==5){
            rect(x+7,70,52,12,BRASS);rect(x+9,72,48,8,DEEP);
            for(int j=0;j<4;++j)rect(x+11+j*12,74,7,3,STONE);
        }else if(ch==6){
            rect(x+10,66,43,7,TEAL);rect(x+27,57,8,28,JADE);disk(x+31,70,9,BRASS);disk(x+31,70,6,DEEP);
        }else if(ch==7){
            for(int j=0;j<3;++j){int px=x+12+j*16;rect(px,60,9,25,RUST);rect(px+2,64,5,17,VERMILION);}
        }else if(ch==8){
            for(int j=0;j<4;++j){int px=x+9+j*13;line(px,55,px+8,85,JADE);disk(px+3,67,5,TEAL);disk(px+6,76,4,GOLD);}
        }else if(ch==9){
            disk(x+31,70,15,BRASS);disk(x+31,70,12,DEEP);line(x+31,70,x+31+needle,61,GOLD);line(x+31,70,x+23,75,CREAM);
        }else{
            disk(x+31,70,15,RUST);disk(x+31,70,12,GOLD);disk(x+31,70,8,INK);disk(x+31,70,4+(s->frame/8)%3,VERMILION);
        }
    }
    rect(0,50,GH_WIDTH,4,INK);rect(0,51,GH_WIDTH,1,trim);
    rect(0,151,GH_WIDTH,GH_HEIGHT-151,INK);
    rect(0,151,GH_WIDTH,3,trim);
    for(int k=cam/24;k<=cam/24+12;++k)
        line(k*24-cam,154,k*24+12-cam,158,BRASS);
    int exit=gh_crisis_exit(w)-cam;
    wharf_door(exit,1);sign(exit-8,109,"EXIT",CREAM);
    int action=gh_crisis_action(ch,c);
    for(int i=0;i<GH_CRISIS_NODES;++i){
        int x=gh_crisis_node_x(w,ch,c->phase,i)-cam;
        if(!sees(x-24,49))continue;
        Color status=i<c->node?JADE:i==c->node?GOLD:STONE;
        if(action==GH_CRISIS_VALVE){
            rect(x-10,GH_GROUND-33,21,31,INK);
            rect(x-8,GH_GROUND-31,17,28,SLATE);
            disk(x,GH_GROUND-23,10,status);disk(x,GH_GROUND-23,6,DEEP);
            line(x-6,GH_GROUND-23,x+6,GH_GROUND-23,status);
            line(x,GH_GROUND-29,x,GH_GROUND-17,status);
        }else if(action==GH_CRISIS_FUSE){
            int y=GH_GROUND-gh_crisis_fuse_height(ch,c->phase,i)-14;
            line(x,54,x,y-10,SHADE);disk(x,y,10,status);disk(x,y,6,INK);
            rect(x-2,y-6,5,12,status);plot(x,y-2,CREAM);
        }else{
            Color core=i==c->node&&gh_crisis_open(c)?AQUA:status;
            rect(x-17,GH_GROUND-44,35,42,INK);
            rect(x-15,GH_GROUND-42,31,36,SLATE);
            disk(x,GH_GROUND-24,13,trim);disk(x,GH_GROUND-24,10,INK);
            disk(x,GH_GROUND-24,7,core);
            for(int a=-1;a<=1;a+=2){
                rect(x+a*11-2,GH_GROUND-38,5,28,i<c->node?JADE:BRASS);
                if(i==c->node&&!gh_crisis_open(c))rect(x+a*5-2,GH_GROUND-32,5,16,RED);
            }
        }
        if(i==c->node){
            int y=action==GH_CRISIS_FUSE?GH_GROUND-gh_crisis_fuse_height(ch,c->phase,i)-29:GH_GROUND-52;
            line(x-4,y,x,y+5,CREAM);line(x,y+5,x+4,y,CREAM);
        }
    }
    if(gh_crisis_warning(ch,c)){
        int x=((ch+c->phase)&1?gh_crisis_right(w):gh_crisis_left(w))-cam;
        if(sees(x-24,49))for(int i=0;i<3;++i)rect(x-20+14*i,149,10,2,GOLD);
    }
    int wave=gh_crisis_wave_x(w,ch,c);
    if(wave>=0){
        int x=wave-cam;
        for(int j=0;j<4;++j){
            int y=GH_GROUND-4-j*4;
            rect(x-15+j*3,y,31-j*6,3,j&1?GOLD:VERMILION);
            plot(x+(j&1?5:-5),y-1,CREAM);
        }
    }
    actors(s);
    rect(0,0,GH_WIDTH,44,UI_INK);rect(0,43,GH_WIDTH,1,trim);
    gh_text(surface,7,4,script->name,UI_TEXT,1);
    char phase[]="Phase 1/4  Node 1/3";
    phase[6]=(char)('1'+c->phase);phase[16]=(char)('1'+c->node);
    gh_text(surface,7,16,phase,UI_MINT,1);
    for(int j=0;j<GH_CRISIS_PHASES*GH_CRISIS_NODES;++j)
        rect(7+j*20,29,17,5,j<c->phase*GH_CRISIS_NODES+c->node?UI_MINT:
            j==c->phase*GH_CRISIS_NODES+c->node?UI_AMBER:UI_SLATE);
    int target=gh_crisis_node_x(w,ch,c->phase,c->node);
    /* Compact off-screen target arrow, without obscuring phase progress. */
    int x=224;
    if(s->x+12<target){line(x-3,16,x+3,20,UI_AMBER);line(x+3,20,x-3,24,UI_AMBER);}
    else if(s->x-12>target){line(x+3,16,x-3,20,UI_AMBER);line(x-3,20,x+3,24,UI_AMBER);}
    else disk(x,20,3,UI_MINT);
    rect(0,36,GH_WIDTH,8,UI_SLATE);
    if(action==GH_CRISIS_STRIKE)rect(0,36,GH_WIDTH,2,gh_crisis_open(c)?UI_MINT:RED);
    else if(gh_crisis_warning(ch,c))rect(0,36,GH_WIDTH,2,UI_AMBER);
    interaction(s);
}

#include "wreck_scene.h"

static void campaign_scene(const GhState *s){
    int cursor=s->campaign.cursor,job=gh_campaign_mission_at(cursor);
    int cleared=cursor-gh_campaign_jobs_before(cursor),done=cursor==GH_CAMPAIGN_END;
    wreck_sky(0,done?9:job>=0?job:0,s->frame);
    rect(10,12,236,170,UI_INK);rect(10,12,236,3,UI_AMBER);
    gh_text(surface,22,23,done?"CAMPAIGN COMPLETE":"THE ROAD TO THE GRAND BANQUET",UI_MINT,1);
    const char *title=gh_campaign_mission_title(job);
    gh_text(surface,128-label_length(title)*6,39,title,CREAM,2);
    static const char *const line1[]={
        "The tram blocks the city's first road.",
        "The first 250 properties are clear.",
        "Five hundred addresses delivered.",
        "The dock routes are the next obstacle.",
        "A thousand properties. Two towers left.",
        "The final estate is cleared."};
    static const char *const line2[]={
        "Drop it, then bring down Crown Tower.",
        "Throw Express 08 through its depot.",
        "Use debris to ring both foundry bells.",
        "Topple the rows and the warehouse.",
        "Break both independent support frames.",
        "Drop the span and three marked cars."};
    static const char *const next[]={"NEXT: PROPERTIES 1-250","NEXT: PROPERTIES 251-500",
        "NEXT: PROPERTIES 501-750","NEXT: PROPERTIES 751-1000",
        "NEXT: THE FINAL PROPERTY 1001","NEXT: THE GRAND BANQUET"};
    gh_text(surface,22,65,done?"The last freight reaches the banquet.":job>=0?line1[job]:"The next property is ready.",UI_TEXT,1);
    gh_text(surface,22,78,done?"Crown's runaway feast engine rests.":job>=0?line2[job]:"Continue the road through the city.",UI_TEXT,1);
    gh_text(surface,22,96,done?"ALL 1001 PROPERTIES / ALL SIX JOBS":job>=0?next[job]:"USE TO CONTINUE",UI_AMBER,1);
    char number[5];gh_four_digits(cleared,number);
    gh_text(surface,22,113,number,UI_MINT,1);gh_text(surface,49,113,"/ 1001 PROPERTIES",UI_MUTED,1);
    int jobs=gh_campaign_jobs_before(cursor);
    for(int i=0;i<6;i++){
        rect(22+i*36,128,29,5,i<jobs?UI_MINT:i==job?UI_AMBER:UI_SLATE);
        char label[2]={(char)('1'+i),0};gh_text(surface,33+i*36,136,label,i<jobs?CREAM:UI_MUTED,1);
    }
    const char *saved=s->campaign.save_status==GH_CAMPAIGN_SAVED?"Checkpoint saved":
        s->campaign.save_status==GH_CAMPAIGN_SAVE_FAILED?"Save failed - keep this session open":"Checkpoint kept for this session";
    gh_text(surface,22,150,saved,s->campaign.save_status==GH_CAMPAIGN_SAVE_FAILED?UI_AMBER:UI_MUTED,1);
    gh_text(surface,22,166,done?"USE  Explore the hub":"USE  Begin mission   PUNCH  Hub",UI_TEXT,1);
}

#ifdef GH_DS_VRAM
void gh_draw_page(uint16_t *page) {
    surface=page;
#else
void gh_draw(void) {
#endif
    const GhState *s=gh_state();
    if(s->area==GH_CAMPAIGN){campaign_scene(s);return;}
    if(s->area==GH_WRECK){wreck_scene(s);return;}
    if(s->area==GH_TOWN){town_scene(s);return;}
    if(s->crisis.active){crisis_scene(s);return;}
    if(s->chapter_ticks && s->chapter_scene>=1 && s->chapter_scene<=GH_CHAPTERS){chapter_cinematic(s);return;}
    if(s->board_open){contract_board(s);return;}
    if(s->area==GH_WORKSITE && s->work_story && s->briefing_ticks){story_briefing(s);return;}
    if(!GH_CLASSIC_INVITATION && s->area==GH_BATH && s->bench_ticks>0){ld_scene(s);return;}
    /* Retain the street-scale lean on the way in and on release. */
    if(s->area==GH_BATH && s->kiss_ticks>4 && s->kiss_ticks<=GH_KISS_TICKS-4){
        lantern_kiss(GH_KISS_TICKS-4-s->kiss_ticks,GH_KISS_TICKS-8,0);
    } else if(s->area==GH_BATH && (s->bench_ticks>GH_BENCH_CORE ||
                            (s->bench_ticks>0 && s->bench_ticks<=GH_BENCH_OUTRO))) {
        invitation_interlude(s);
    } else if(s->area==GH_BATH && s->bench_ticks<=GH_BENCH_ROCK && s->bench_ticks>GH_BENCH_STEAM-TOWEL_PICKUP_TICKS) {
        close_dance(s);
    } else if(s->area==GH_BATH && s->bench_ticks<=GH_BENCH_STEAM-TOWEL_PICKUP_TICKS &&
              s->bench_ticks>GH_BENCH_KISS+TOWEL_WIDE_TICKS) {
        towel_two_shot(s);
    } else {
        if(s->area==GH_MARKET) market(s);
        else if(s->area==GH_WHARF) wharf(s);
        else if(s->area==GH_WORKSITE) worksite(s);
        else baths(s);
        if(s->area==GH_MARKET)nightlife_actor(s,GH_SILAS,0);
        else if(s->area==GH_WHARF)nightlife_actor(s,GH_RAFE,1);
        physics_bodies(s);
        if(s->area==GH_WORKSITE)slam_wave(s);
        if(s->area==GH_MARKET && s->mode==GH_CHARGE) sling_guide(s);
        actors(s);
    }
    if(s->area==GH_BATH && (s->bench_ticks || s->kiss_ticks))bath_letterbox(s);
    else hud(s);
    if(s->area==GH_WORKSITE)heat_panel(s);
    if(s->duel.active)duel_panel(s);
}
