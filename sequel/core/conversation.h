/* Draw the continuous painted silhouette on a 16-pixel deformation grid.
   Sampling backwards keeps the artwork solid at the elbow and collar when
   adjacent parts move by different amounts. All camera units are DS pixels. */
#include "conversation_art.h"

enum { PORTRAIT_MAN, PORTRAIT_GUEST, PORTRAIT_BACK };
typedef struct { int x,y; } PortraitOffset;
typedef struct { int rock,breath,nod,hand,voice,lids; } PortraitMotion;

static int portrait_falloff(int value,int center,int radius) {
    int distance=gh_phys_abs(value-center);
    return distance<radius?(radius-distance)*16/radius:0;
}

/* Offsets in sixteenths of a pixel. The hips carry the weight. The palm
   turns first, the elbow follows, and the collar and chin answer the gesture. */
typedef struct { uint8_t upper,rib,head,palm,elbow,mouth; } PortraitWeights;
static PortraitWeights portrait_weights(int model,int x,int y){
    int guest=model==PORTRAIT_GUEST;
    PortraitWeights w={16-ease(0,16,y-40,109),portrait_falloff(y,83,65),
        portrait_falloff(y,30,46),0,0,0};
    if(model!=PORTRAIT_BACK){
        w.palm=portrait_falloff(x,guest?19:52,guest?43:28)*
               portrait_falloff(y,guest?84:50,guest?36:37)/16;
        w.elbow=portrait_falloff(x,guest?43:23,34)*portrait_falloff(y,105,47)/16;
        w.mouth=portrait_falloff(x,guest?87:78,25)*portrait_falloff(y,49,17)/16;
    }
    return w;
}
static inline PortraitOffset portrait_pose(int model,PortraitWeights w,const PortraitMotion *m){
    int toward=model==PORTRAIT_GUEST?-1:1;
    int chin=m->nod*w.head/2;
    return (PortraitOffset){toward*(m->rock*w.upper+chin)+toward*m->hand*w.palm/2,
        -m->breath*w.rib+chin-m->hand*w.palm-m->hand*w.elbow/3+m->voice*w.mouth};
}
static PortraitOffset portrait_offset(int model,int x,int y,const PortraitMotion *m){
    return portrait_pose(model,portrait_weights(model,x,y),m);
}

#ifndef GH_REFERENCE_RASTER_CLIP
/* Opaque runs shared by the portrait, shoulder and kiss cameras. A row may
   contain disjoint fingers or hair strands. Keep each run separate.
   count is one plus the number of runs, zero until indexed. If a future
   portrait exceeds the fixed capacity, use the normal pixel loop. */
enum { PORTRAIT_RUNS=8 };
typedef struct { unsigned char count,lo[PORTRAIT_RUNS],hi[PORTRAIT_RUNS]; } PortraitRow;
static PortraitRow portrait_rows[3][GH_PORTRAIT_H];
static void portrait_index(PortraitRow *row,const char *src){
    int count=0;
    for(int x=0;x<GH_PORTRAIT_W;){
        if(src[x]<='@'){++x;continue;}
        if(count==PORTRAIT_RUNS){row->count=PORTRAIT_RUNS+2;return;}
        row->lo[count]=x;
        do{++x;}while(x<GH_PORTRAIT_W && src[x]>'@');
        row->hi[count++]=x;
    }
    row->count=count+1;
}
/* Only called after clipping both ends of a flat, translated span. */
static void portrait_span(int model,int y,int x,Color *out,int count){
    const Color *pal=portrait_palette[model];
    const char *src=portrait_art[model][y];
    PortraitRow *row=&portrait_rows[model][y];
    if(!row->count)portrait_index(row,src);
    if(row->count>PORTRAIT_RUNS+1){
        for(int i=0;i<count;i++)
            if(src[x+i]>'@')out[i]=pal[src[x+i]-'@'];
        return;
    }
    for(int n=0;n<row->count-1;n++){
        int lo=row->lo[n]>x?row->lo[n]:x;
        int hi=row->hi[n]<x+count?row->hi[n]:x+count;
        /* The interval is entirely opaque. Keep four independent
           palette loads in flight on the handheld CPUs. */
        int i=lo;
        for(;i+3<hi;i+=4){
            Color a=pal[src[i]-'@'],b=pal[src[i+1]-'@'];
            Color c=pal[src[i+2]-'@'],d=pal[src[i+3]-'@'];
            out[i-x]=a;out[i-x+1]=b;out[i-x+2]=c;out[i-x+3]=d;
        }
        for(;i<hi;i++)out[i-x]=pal[src[i]-'@'];
    }
}

/* The back has no arm, mouth or blink deformation. Its inverse map is
   constant across each scanline. Interpolate just the two vertical
   endpoints, preserving the grid's integer rounding and tile mask. */
static void portrait_back(int left,int top,const PortraitMotion *m,int conversational){
    enum { COLS=GH_PORTRAIT_W/16, ROWS=GH_PORTRAIT_H/16 };
    const uint16_t *tiles=portrait_tiles[PORTRAIT_BACK];
    PortraitOffset a=portrait_offset(PORTRAIT_BACK,0,0,m);
    for(int j=0;j<ROWS;++j){
        PortraitOffset b=portrait_offset(PORTRAIT_BACK,0,16*(j+1),m);
        unsigned mask=conversational?gh_cine_portrait_mask(tiles,j,ROWS,COLS):tiles[j];
        for(int i=0;i<COLS;){
            if(!(mask&(1u<<i))){++i;continue;}
            int start=i*16;
            do{++i;}while(i<COLS && (mask&(1u<<i)));
            int lo=start<-left?-left:start,hi=i*16>GH_WIDTH-left?GH_WIDTH-left:i*16;
            if(lo>=hi)continue;
            for(int k=0;k<16;++k){
                int y=16*j+k,py=top+y;
                int sy=y-(((16-k)*a.y+k*b.y+128)>>8);
                if((unsigned)py>=GH_HEIGHT || (unsigned)sy>=GH_PORTRAIT_H)continue;
                int shift=((16-k)*a.x+k*b.x+128)>>8;
                int first=lo<shift?shift:lo,last=hi>GH_PORTRAIT_W+shift?GH_PORTRAIT_W+shift:hi;
                if(first<last)portrait_span(PORTRAIT_BACK,sy,first-shift,
                    surface+py*GH_WIDTH+(left+first),last-first);
            }
        }
        a=b;
    }
}
#endif

/* Keep the lash line when the bather blinks. The temple of Mandex's
   sunglasses stays opaque as his hand and chin shift underneath it. */
static inline __attribute__((always_inline)) char portrait_sample(int model,int x,int y,int lids) {
    if((unsigned)x>=GH_PORTRAIT_W || (unsigned)y>=GH_PORTRAIT_H)return 0;
    if(model==PORTRAIT_GUEST && lids>0) {
        if(x>=93 && x<=100 && y>=32 && y<32+lids)y-=2;
        if(x>=81 && x<=85 && y>=30 && y<30+lids)y-=2;
    }
    return portrait_art[model][y][x];
}

static PortraitMotion conversation_actor_impl(int model,int left,int top,int tick,int duration,int farewell,int conversational) {
    int phase=tick+(model==PORTRAIT_GUEST?9:3);
    int envelope=swell(tick,duration,model==PORTRAIT_GUEST?(farewell?8:10):5);
    int blink=(phase+17)%77;
    PortraitMotion m={
        swell(phase,89,5)-2, swell(phase+17,73,3),
        swell(phase+3,49,4)-2, envelope-2+swell(phase,49,2),
        swell(phase,17,2)+swell(phase+6,27,1),
        blink<6?(blink<3?blink:5-blink):0
    };
    /* Gentle acknowledgment nod in the opening and farewell. */
    if(conversational)m.nod+=swell(tick,duration,2);
    else if(model==PORTRAIT_GUEST){
        /* In the shoulder shot the palm leads, then his chin dips and
           the eyes close briefly as the other shoulder moves in. */
        m.nod+=swell(tick,duration,3);
        int close=ease(0,2,tick-11,4)-ease(0,2,tick-20,5);
        if(close>m.lids)m.lids=close;
    }
#ifndef GH_REFERENCE_RASTER_CLIP
    if(model==PORTRAIT_BACK){
        portrait_back(left,top,&m,conversational);
        return m;
    }
#endif
    enum { COLUMNS=GH_PORTRAIT_W/16, ROWS=GH_PORTRAIT_H/16 };
    PortraitOffset grid[ROWS+1][COLUMNS+1];
#ifdef GH_REFERENCE_RASTER_CLIP
    for(int j=0;j<=ROWS;++j)for(int i=0;i<=COLUMNS;++i)
        grid[j][i]=portrait_offset(model,i*16,j*16,&m);
#else
    /* These influences depend on the painting, never on the pose.
       Cache only two 132-node meshes. The reverse view exits above. */
    static PortraitWeights weights[2][ROWS+1][COLUMNS+1];
    static unsigned ready;
    if(!(ready&(1u<<model))){
        for(int j=0;j<=ROWS;++j)for(int i=0;i<=COLUMNS;++i)
            weights[model][j][i]=portrait_weights(model,i*16,j*16);
        ready|=1u<<model;
    }
    for(int j=0;j<=ROWS;++j)for(int i=0;i<=COLUMNS;++i)
        grid[j][i]=portrait_pose(model,weights[model][j][i],&m);

    /* Group flat portions of the motion mesh once per 16-row band.
       An equal offset at both ends of each grid edge guarantees equal
       interpolation all the way across, including fractional motion. */
    int end[COLUMNS];
#endif
    for(int y=0;y<GH_PORTRAIT_H;++y) {
        int screen_y=top+y;
        if((unsigned)screen_y>=GH_HEIGHT)continue;
        Color *row=surface+screen_y*GH_WIDTH;
        int j=y/16,frac=y%16;
        PortraitOffset edge[COLUMNS+1];
        for(int i=0;i<=COLUMNS;++i) {
            PortraitOffset a=grid[j][i],b=grid[j+1][i];
            edge[i].x=(16-frac)*a.x+frac*b.x;
            edge[i].y=(16-frac)*a.y+frac*b.y;
        }
        unsigned mask=conversational?
            gh_cine_portrait_mask(portrait_tiles[model],j,ROWS,COLUMNS):
            portrait_tiles[model][j];
#ifndef GH_REFERENCE_RASTER_CLIP
        if(!frac || !screen_y){
            int run=COLUMNS;
            for(int i=COLUMNS-1;i>=0;--i){
                PortraitOffset a=grid[j][i],b=grid[j][i+1];
                PortraitOffset c=grid[j+1][i],d=grid[j+1][i+1];
                if(!(mask&(1u<<i)) || a.x!=b.x || a.y!=b.y || c.x!=d.x || c.y!=d.y)
                    run=i;
                end[i]=run;
            }
        }
#endif
        for(int i=0;i<COLUMNS;++i) {
            int start=i*16,screen_x=left+start;
            if(!(mask & (1u<<i)) || screen_x+16<=0 || screen_x>=GH_WIDTH)continue;
            /* Most of a seated torso only translates by an integer pixel. If
               both ends round alike the entire source span is contiguous. */
            int shift_x=(edge[i].x+128)>>8,shift_y=(edge[i].y+128)>>8;
            int src_x=start-shift_x,src_y=y-shift_y;
#ifndef GH_REFERENCE_RASTER_CLIP
            if(end[i]>i && (unsigned)src_y<GH_PORTRAIT_H &&
               !(model==PORTRAIT_GUEST && m.lids && src_y>=30 && src_y<=34)){
                /* Neighbouring edges can have different fractional
                   offsets yet still sample the same translated row.
                   Linear interpolation cannot leave that rounding bin. */
                int last=end[i];
                while(last<COLUMNS && (mask&(1u<<last)) &&
                      ((edge[last+1].x+128)>>8)==shift_x &&
                      ((edge[last+1].y+128)>>8)==shift_y)
                    last=end[last]>last?end[last]:last+1;
                int lo=src_x<0?-src_x:0,hi=(last-i)*16;
                if(screen_x+lo<0)lo=-screen_x;
                if(src_x+hi>GH_PORTRAIT_W)hi=GH_PORTRAIT_W-src_x;
                if(screen_x+hi>GH_WIDTH)hi=GH_WIDTH-screen_x;
                if(hi>lo)portrait_span(model,src_y,src_x+lo,row+(screen_x+lo),hi-lo);
                i=last-1;
                continue;
            }
#endif
            if(shift_x==((edge[i+1].x+128)>>8) && shift_y==((edge[i+1].y+128)>>8) &&
               src_x>=0 && src_x+16<=GH_PORTRAIT_W && (unsigned)src_y<GH_PORTRAIT_H &&
               screen_x>=0 && screen_x+16<=GH_WIDTH &&
               !(model==PORTRAIT_GUEST && m.lids && src_y>=30 && src_y<=34)) {
                const char *src=portrait_art[model][src_y]+src_x;
                const Color *pal=portrait_palette[model];
                for(int k=0;k<16;++k)if(src[k]>'@')row[screen_x+k]=pal[src[k]-'@'];
                continue;
            }
            int dx=edge[i].x*16,dy=edge[i].y*16;
            int step_x=edge[i+1].x-edge[i].x,step_y=edge[i+1].y-edge[i].y;
            for(int k=0;k<16;++k,dx+=step_x,dy+=step_y) {
                if((unsigned)(screen_x+k)>=GH_WIDTH)continue;
                int sx=start+k-((dx+2048)>>12),sy=y-((dy+2048)>>12);
                unsigned char ink=(unsigned char)portrait_sample(model,sx,sy,m.lids);
                if(ink>'@')row[screen_x+k]=portrait_palette[model][ink-'@'];
            }
        }
    }
    return m;
}

/* The reverse camera holds both portraits on screen at once. */
static void conversation_actor(int model,int left,int top,int tick,int duration,int farewell) {
    conversation_actor_impl(model,left,top,tick,duration,farewell,0);
}
