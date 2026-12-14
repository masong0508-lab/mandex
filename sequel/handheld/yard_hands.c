#include "yard_hands.h"
#include "yard_ui.h"
#include <math.h>
#include <string.h>
static int clampi(int x,int a,int b){return x<a?a:x>b?b:x;}
/* The exact shared sculpted hands and airborne body are projected into a
   small foreground viewport. All platform editions use the same poses. */
#include "../core/sling_hands.h"
static float model_x,model_y,model_scale;
static uint16_t *model_destination;
static int model_left,model_top,model_width,model_height,model_overflow;
static void destination(uint16_t *pixels,int x,int y,int width,int height){
    model_destination=pixels;model_left=x;model_top=y;
    model_width=width;model_height=height;model_overflow=0;
}
static void screen_triangle(SlingPoint a,SlingPoint b,SlingPoint c,unsigned color){
    int ax=(int)(model_x+a.x*model_scale),ay=(int)(model_y-a.y*model_scale);
    int bx=(int)(model_x+b.x*model_scale),by=(int)(model_y-b.y*model_scale);
    int cx=(int)(model_x+c.x*model_scale),cy=(int)(model_y-c.y*model_scale);
    int miny=clampi(ay<by?(ay<cy?ay:cy):(by<cy?by:cy),0,191);
    int maxy=clampi(ay>by?(ay>cy?ay:cy):(by>cy?by:cy),0,191);
    uint16_t ink=ghh_rgb(color);
    for(int y=miny;y<=maxy;y++){
        int xs[3],n=0,xx[]={ax,bx,cx},yy[]={ay,by,cy};
        for(int e=0;e<3;e++){
            int j=(e+1)%3;
            if((yy[e]<=y&&yy[j]>y)||(yy[j]<=y&&yy[e]>y))xs[n++]=xx[e]+(xx[j]-xx[e])*(y-yy[e])/(yy[j]-yy[e]);
        }
        if(n<2)continue;
        int lo=xs[0]<xs[1]?xs[0]:xs[1],hi=xs[0]>xs[1]?xs[0]:xs[1];
        lo=clampi(lo,0,255);hi=clampi(hi,0,255);
        /* Cache targets retain the original screen-space clipping and
           integer edge divisions. An outlying pose falls back to the
           full framebuffer instead of cropping its geometry. */
        if(y<model_top||y>=model_top+model_height||lo<model_left||hi>=model_left+model_width){
            model_overflow=1;continue;
        }
        uint16_t *row=model_destination+(y-model_top)*model_width;
        for(int x=lo;x<=hi;x++)row[x-model_left]=ink;
    }
}
static inline void sling_quad(SlingPoint a,SlingPoint b,SlingPoint c,SlingPoint d,unsigned rgb){
    screen_triangle(a,b,c,rgb);screen_triangle(c,b,d,rgb);
}

#if defined(GH_HANDHELD_DS) || defined(GH_HANDHELD_HANDS_TEST)
/* Reduced mode deliberately uses fixed fists in the shared model. The
   small airborne model retains charge and inflation, but suppresses the
   spring offsets and lean. Cache those exact final pixels; no pose is
   quantized or substituted. Zero is transparent because every rendered
   RGB555 pixel has its opacity bit set by ghh_rgb(). */
enum { CACHE_ROWS=96,FIST_WIDTH=128,FIST_HEIGHT=64,BODY_WIDTH=64,BODY_HEIGHT=96 };
typedef struct {
    uint16_t *pixels;
    int x,y,width,height,ready;
    uint8_t first[CACHE_ROWS],end[CACHE_ROWS];
} HandLayer;
static uint16_t fist_pixels[FIST_WIDTH*FIST_HEIGHT];
static uint16_t body_pixels[BODY_WIDTH*BODY_HEIGHT];
static HandLayer fists={.pixels=fist_pixels,.x=64,.y=112,.width=FIST_WIDTH,.height=FIST_HEIGHT};
static HandLayer body={.pixels=body_pixels,.x=192,.y=96,.width=BODY_WIDTH,.height=BODY_HEIGHT};
static uint32_t body_charge,body_inflate;
static int body_diving;

static void layer_begin(HandLayer *layer){
    memset(layer->pixels,0,(size_t)layer->width*layer->height*sizeof *layer->pixels);
    destination(layer->pixels,layer->x,layer->y,layer->width,layer->height);
}
static void layer_finish(HandLayer *layer){
    layer->ready=model_overflow?-1:1;
    if(layer->ready<0)return;
    for(int y=0;y<layer->height;y++){
        const uint16_t *row=layer->pixels+y*layer->width;
        int first=0,end=layer->width;
        while(first<end&&!row[first])first++;
        while(end>first&&!row[end-1])end--;
        layer->first[y]=(uint8_t)first;layer->end[y]=(uint8_t)end;
    }
}
static void layer_draw(uint16_t *dst,const HandLayer *layer){
    for(int y=0;y<layer->height;y++){
        const uint16_t *source=layer->pixels+y*layer->width;
        uint16_t *row=dst+(layer->y+y)*256+layer->x;
        for(int x=layer->first[y];x<layer->end[y];x++)
            if(source[x])row[x]=source[x];
    }
}
static uint32_t float_bits(float value){
    uint32_t bits;memcpy(&bits,&value,sizeof bits);return bits;
}
static void reduced_hands(uint16_t *dst,const Yard *y){
    model_x=128;model_y=111;model_scale=.67f;
    if(!fists.ready){
        layer_begin(&fists);
        sling_hands(&y->pose,0,0x3b8c8b,1,4.f/3);
        layer_finish(&fists);
    }
    if(fists.ready>0)layer_draw(dst,&fists);
    else{
        destination(dst,0,0,256,192);
        sling_hands(&y->pose,0,0x3b8c8b,1,4.f/3);
    }
    if(y->flying&&!(y->settings&Y_HIDE_MODEL)){
        model_x=227;model_y=137;model_scale=.62f;
        uint32_t charge=float_bits(y->charge),inflate=float_bits(y->pose.inflate);
        if(!body.ready||charge!=body_charge||inflate!=body_inflate||y->diving!=body_diving){
            layer_begin(&body);
            sling_model(&y->pose,y->charge,y->diving,0x3b8c8b,1);
            layer_finish(&body);
            body_charge=charge;body_inflate=inflate;body_diving=y->diving;
        }
        if(body.ready>0)layer_draw(dst,&body);
        else{
            destination(dst,0,0,256,192);
            sling_model(&y->pose,y->charge,y->diving,0x3b8c8b,1);
        }
    }
}
#endif
unsigned yard_handheld_hands_scratch(void){
#if defined(GH_HANDHELD_DS) || defined(GH_HANDHELD_HANDS_TEST)
    return (unsigned)(sizeof fist_pixels+sizeof body_pixels+sizeof fists+sizeof body+
        sizeof body_charge+sizeof body_inflate+sizeof body_diving);
#else
    return 0;
#endif
}
/* Kept separate so the host regression can render the same shared model
   directly and compare cache hits, invalidation and transparent pixels. */
static void direct_hands(uint16_t *dst,const Yard *y,int low){
    if(y->tools){
        ghh_rect(dst,180,145,12,47,0x477f89);ghh_rect(dst,175,141,22,7,0xd1dad1);
        for(int i=0;i<3;i++)ghh_rect(dst,175+i*9,123,4,21,0xd2e7dc);
    }else{
        destination(dst,0,0,256,192);
        model_x=128;model_y=111;model_scale=.67f;
        float reach=y->fist>0?sinf((.28f-y->fist)*11.2f)*.7f:y->charge*.35f;
        sling_hands(&y->pose,reach,0x3b8c8b,low,4.f/3);
        if(y->flying&&!(y->settings&Y_HIDE_MODEL)){
            model_x=227;model_y=137;model_scale=.62f;
            sling_model(&y->pose,y->charge,y->diving,0x3b8c8b,low);
        }
    }
}
void yard_handheld_hands(uint16_t *dst,const Yard *y,int low){
#if defined(GH_HANDHELD_DS) || defined(GH_HANDHELD_HANDS_TEST)
    if(low&&!y->tools){reduced_hands(dst,y);return;}
#endif
    direct_hands(dst,y,low);
}
