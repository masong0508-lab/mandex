/* After Hours inserts, in native 256 x 192 coordinates. The camera clock
   follows the encounter countdown, so skipping cannot leave a shot running.
   The two painted heads share a contact point but approach independently. */
static void lantern_light(int x,int y,int tick){
    int glow=swell(tick,41,2);
    disk(x,y,27+glow,C(0x543046));
    disk(x,y,21+glow,C(0x713342));
    rect(x-1,0,2,y,BRASS);
    rect(x-10,y-14,21,29,WINE);
    rect(x-13,y-10,27,21,RED);
    rect(x-9,y-13,19,27,VERMILION);
    rect(x-5,y-12,11,25,GOLD);
    rect(x-3,y-8-glow,7,17+glow,CREAM);
    for(int row=-9;row<=9;row+=6)rect(x-12,y+row,25,1,RUST);
    rect(x-8,y-16,17,3,WOOD);rect(x-8,y+14,17,3,WOOD);
    rect(x-6,y+14,13,1,GOLD);rect(x-1,y+17,3,9,RED);
}

#ifndef GH_REFERENCE_RASTER_CLIP
/* Visible rows from hair to shoulder for the two painted heads. A row may
   contain disjoint fingers or hair strands. Keep each run separate.
   count is one plus the number of runs, zero until indexed. If a future
   portrait exceeds the fixed capacity, use the normal pixel loop. */
enum { KISS_ROWS=96, KISS_RUNS=8 };
typedef struct { unsigned char count,lo[KISS_RUNS],hi[KISS_RUNS]; } KissRow;
static KissRow kiss_rows[2][KISS_ROWS];
static void kiss_index(KissRow *row,const char *src){
    int count=0;
    for(int x=0;x<GH_PORTRAIT_W;){
        if(src[x]<='@'){++x;continue;}
        if(count==KISS_RUNS){row->count=KISS_RUNS+2;return;}
        row->lo[count]=x;
        do{++x;}while(x<GH_PORTRAIT_W && src[x]>'@');
        row->hi[count++]=x;
    }
    row->count=count+1;
}
static void kiss_pair(Color *p,uint32_t pair){
    __builtin_memcpy(__builtin_assume_aligned(p,4),&pair,4);
    __builtin_memcpy(__builtin_assume_aligned(p+GH_WIDTH,4),&pair,4);
}
#endif

static void kiss_portrait(int guest,int lip_x,int lip_y,int tilt,int lids,int press,int tick){
    int model=guest?PORTRAIT_GUEST:PORTRAIT_MAN;
    const Color *palette=portrait_palette[model];
#ifndef GH_REFERENCE_RASTER_CLIP
    enum { TONES=sizeof portrait_palette[0]/sizeof(Color) };
    uint32_t pairs[TONES];
    for(int i=0;i<TONES;i++)pairs[i]=palette[i]*0x10001u;
#endif
    int anchor=guest?80:82,chin=guest?46:44;
    int dir=guest?-1:1;
    /* Keep the painted shoulder line anchored while the jaw tips in.
       Expand each visible texel once, with no intermediate image. */
    for(int y=0;y<GH_PORTRAIT_H;++y){
        int py=lip_y+2*(y-chin);
        if(py<0)continue;
        if(py+1>=GH_HEIGHT)break;
        int dx=dir*tilt*(chin-y)/64;
        if(y>=58)dx=dir*tilt*(chin-58)/64;
        int start=lip_x-2*anchor+dx;
        int lo=start<0?(1-start)/2:0,hi=(GH_WIDTH-start)/2;
        if(hi>GH_PORTRAIT_W)hi=GH_PORTRAIT_W;
        const char *src=portrait_art[model][y];
        Color *line0=surface+py*GH_WIDTH;
#ifndef GH_REFERENCE_RASTER_CLIP
        if(y<KISS_ROWS && !(guest && lids && y>=30 && y<=34)){
            KissRow *row=&kiss_rows[model][y];
            if(!row->count)kiss_index(row,src);
            if(row->count<=KISS_RUNS+1){
                for(int n=0;n<row->count-1;n++){
                    int x=row->lo[n]<lo?lo:row->lo[n],end=row->hi[n]<hi?row->hi[n]:hi;
                    if(x>=end)continue;
                    Color *out=line0+(start+2*x);
                    if(!((uintptr_t)out&2u)){
                        for(;x<end;x++,out+=2)kiss_pair(out,pairs[src[x]-'@']);
                    }else{
                        /* Split the first and last texels of an odd span. */
                        uint32_t prev=pairs[src[x++]-'@'];
                        out[0]=out[GH_WIDTH]=(Color)prev;
                        ++out;
                        for(;x<end;x++,out+=2){
                            uint32_t next=pairs[src[x]-'@'];
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
                            kiss_pair(out,(next>>16)|(prev<<16));
#else
                            kiss_pair(out,(prev>>16)|(next<<16));
#endif
                            prev=next;
                        }
                        out[0]=out[GH_WIDTH]=(Color)prev;
                    }
                }
                continue;
            }
        }
#endif
        for(int x=lo;x<hi;++x){
            int ink=src[x]-'@';
            if(ink<=0)continue;
            Color c=palette[ink];
            if(guest && lids && y>=30 && y<=34){
                int blink=portrait_sample(model,x,y,lids)-'@';
                if(blink>0)c=palette[blink];
            }
            int pos=start+2*x;
            line0[pos]=line0[pos+1]=c;
            line0[GH_WIDTH+pos]=line0[GH_WIDTH+pos+1]=c;
        }
    }
    /* The glint rolls over the dark lens, then disappears as he leans. */
    if(!guest){
        int d=tick%64;
        if(d<16){
            int x=lip_x-30+d+tilt/5,y=lip_y-17-d/4;
            line(x-2,y+2,x+1,y-1,d<9?TEAL:JADE);
            plot(x,y,AQUA);
        }
    }
    if(press){
        int x=lip_x,y=lip_y;
        line(x-6*dir,y-1,x+dir,y-2,C(0x662e2e));
        line(x-5*dir,y,x+2*dir,y,C(0x9e4b3e));
        line(x-4*dir,y+1,x+dir,y+1,RUST);
        line(x-6*dir,y+2,x,y+2,WINE);
        plot(x-dir,y+1,C(0xdd8566));
    }
}

/* The near forearm crosses the edge of the frame. The wrist follows the
   shoulder first, then the thumb curls under the jaw on the held beat. */
static void caress(int lip_x,int lip_y,int touch,int tick){
    const Color shade=C(0x582d31),dark=C(0x814031),skin=C(0xb36541);
    const Color warm=C(0xca7a4c),light=C(0xe2985d);
    int x=lip_x+6+(32-touch)/2,y=lip_y+63-touch;
    int flex=swell(tick,29,3)*touch/32;
    int wrist=x+14,wy=y+9;
    stroke(wrist,wy+2,wrist+55,wy+37,23,shade);
    stroke(wrist,wy,wrist+55,wy+35,21,dark);
    stroke(wrist,wy-2,wrist+55,wy+33,17,skin);
    stroke(wrist+1,wy-6,wrist+49,wy+24,9,warm);
    stroke(wrist+7,wy-8,wrist+32,wy+8,3,light);
    /* Fingers fan across the collarbone before the palm closes. */
    for(int i=3;i>=0;--i){
        int kx=x-13+i,ky=y-8+5*i;
        int fx=kx-11+i,fy=ky-4+i+flex;
        stroke(x+4,ky+4,kx,ky,7,shade);stroke(kx,ky,fx,fy,7,shade);
        stroke(x+4,ky+3,kx,ky-1,5,skin);stroke(kx,ky-1,fx,fy-1,5,warm);
        line(kx-1,ky-3,fx,fy-3,light);
        line(fx,fy-2,fx+2,fy-1,C(0xdd895e));
    }
    stroke(x-7,y,x+12,y+5,18,skin);
    stroke(x-7,y-3,x+9,y,12,warm);
    stroke(x-10,y-6,x+3,y-4,4,light);
    stroke(x+6,y-2,x+2,y-13,9,dark);
    stroke(x+2,y-13,x-5-flex,y-17,8,shade);
    stroke(x+5,y-2,x+1,y-14,7,warm);
    stroke(x+1,y-14,x-5-flex,y-18,6,skin);
    stroke(x-1,y-16,x-5-flex,y-19,3,light);
    line(x-11,y+4,x-4,y+6,dark);line(x-4,y+6,x,y+6,dark);
    line(x-8,y-2,x-4,y-1,skin);
}

static void lantern_kiss(int tick,int duration,int encore){
    /* First he waits for the other man to meet him. During the longer
       invitation the two part briefly, then Mandex initiates a second kiss. */
    int t=duration-tick;
    int ease_out=ease(0,19,16-t,16);
    int pause=encore?swell(tick>32 && tick<56?tick-32:0,24,7):0;
    int left=ease(23,0,tick-4,19)+ease_out+pause;
    int right=ease(18,0,tick,19)+ease_out+pause;
    int lean=swell(tick+7,53,4);
    int x=126+lean,y=105+swell(tick,40,3);
    int close=left+right<=7;
    int light=tick/5;
    rect(0,0,GH_WIDTH,24,DEEP);
    for(int i=0;i<6;i++){
        rect(0,24+i*24,GH_WIDTH,23,i<2?C(0x462a43):C(0x5f3549));
        rect(0,47+i*24,GH_WIDTH,1,DEEP);
    }
    rect(0,168,GH_WIDTH,24,DEEP);
    rect(0,86,256,9,SHADOW_TEAL);rect(0,86,256,1,BRASS);rect(0,89,256,2,TEAL);
    lantern_light(24-lean,50,tick);lantern_light(229-lean,46,tick+17);
    for(int i=0;i<11;i++){
        int cx=(i*73+light)%256,cy=82-(i*41+light)%66;
        disk(cx,cy,1+i%2,i%3?RUST:GOLD);
    }
    int lids=ease(0,2,tick-9,7)-ease(0,2,13-t,6);
    if(pause>=5)lids=7-pause;
    kiss_portrait(1,x+1+right,y-ease(5,0,tick,17),5+lean,lids,close,tick);
    kiss_portrait(0,x-1-left,y+ease(4,0,tick,20),5+lean,0,close,tick);
    int touch=ease(0,32,tick,25)-ease(0,23,16-t,16);
    caress(x-1-left,y,touch,tick);
    drifting_steam(26,tick+15);drifting_steam(230,tick+41);
}

/* A single line leaves the duet's feet and the touch controls visible.
   The same message string goes to the browser's accessible caption. */
static void bath_letterbox(const GhState *s){
    const char *prompt=gh_prompt();
    rect(0,0,256,13,INK);
    sign(6,4,"AFTER HOURS",GOLD);
    if(prompt)gh_text(surface,250-6*label_length(prompt),3,prompt,LILAC,1);
    rect(0,174,256,18,INK);rect(0,174,256,1,WINE);
    if(s->message_ticks && s->message){
        int width=label_length(s->message)*6;
        gh_text(surface,128-width/2,180,s->message,CREAM,1);
    }
}
