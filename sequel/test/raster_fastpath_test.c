/* Compare the exact production raster functions against the pre-pass
   algorithms, including clipped, reversed and overlapping primitives. */
#include "../core/scene.c"
#include "../dreamcast/menu.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static GhState pose;
const GhState *gh_state(void){return &pose;}
const char *gh_prompt(void){return "";}
static Color reference[GH_WIDTH*GH_HEIGHT];
static unsigned seed=0x761a54bdu;
static unsigned rng(void){seed=seed*1664525u+1013904223u;return seed;}
static int range(int lo,int hi){return lo+(int)(rng()%(unsigned)(hi-lo+1));}
static void ref_plot(int x,int y,Color c){
    if((unsigned)x<GH_WIDTH && (unsigned)y<GH_HEIGHT)reference[y*GH_WIDTH+x]=c;
}
static void ref_line(int x,int y,int tx,int ty,Color c){
    int dx=tx>x?tx-x:x-tx,sx=x<tx?1:-1;
    int dy=ty>y?y-ty:ty-y,sy=y<ty?1:-1,err=dx+dy;
    for(;;){
        ref_plot(x,y,c);
        if(x==tx&&y==ty)break;
        int twice=2*err;
        if(twice>=dy){err+=dy;x+=sx;}
        if(twice<=dx){err+=dx;y+=sy;}
    }
}
static void ref_span(int x,int y,int width,Color c){
    for(int k=0;k<width;++k)ref_plot(x+k,y,c);
}
static void ref_disk(int x,int y,int rad,Color c){
    int i=rad,j=0,err=1-rad;
    while(i>=j){
        ref_span(x-i,y+j,2*i+1,c);ref_span(x-i,y-j,2*i+1,c);
        ref_span(x-j,y+i,2*j+1,c);ref_span(x-j,y-i,2*j+1,c);
        ++j;
        if(err<0)err+=2*j+1;else{--i;err+=2*(j-i)+1;}
    }
}
static void ref_text(int x,int y,const char *text,Color color,int scale){
    int left=x;
    for(;*text;++text){
        if(*text=='\n'){x=left;y+=8*scale;continue;}
        const unsigned char *letter=*text>='a'&&*text<='z'?
            lowercase[*text-'a']:lettering[glyph((unsigned char)*text)];
        for(int i=0;i<5;++i)for(int j=0;j<7;++j){
            if(!(letter[i]&(1<<j)))continue;
            for(int oy=0;oy<scale;++oy)for(int ox=0;ox<scale;++ox)
                ref_plot(x+i*scale+ox,y+j*scale+oy,color);
        }
        x+=6*scale;
    }
}
static void ref_sign(int x,int y,const char *s,Color c){
    for(;*s;++s,x+=4)if(*s>='A'&&*s<='Z'){
        const unsigned char *g=small_letters[*s-'A'];
        for(int a=0;a<3;++a)for(int b=0;b<5;++b)
            if(g[a]&(1<<b))ref_plot(x+a,y+b,c);
    }
}
int main(void){
    unsigned lines=0,disks=0;
    /* Exercise clipped, narrow, odd-aligned and full-width packed fills
       independently of lines, disks and the shared scenery painter. */
    unsigned rectangles=0;
    for(int k=0;k<2400;++k){
        int x=range(-GH_WIDTH,GH_WIDTH+24),y=range(-GH_HEIGHT,GH_HEIGHT+24);
        int w=range(-2,GH_WIDTH*2),h=range(-2,GH_HEIGHT+24);
        if(k%4==0){x=range(0,GH_WIDTH-1);w=range(0,24);h=range(0,16);}
        if(k%7==0){x=0;w=GH_WIDTH;}
        Color c=(Color)(rng()>>16);
        rect(x,y,w,h,c);
        for(int j=0;j<h;++j)ref_span(x,y+j,w,c);
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Rectangle mismatch %d\n",k);return EXIT_FAILURE;
        }
        ++rectangles;
    }
    printf("GH_RECT_FILL_PASS rectangles=%u complete framebuffer equality\n",rectangles);
    /* Cover every table radius and the large-radius fallback with exact
       legacy pixels, edge contact, and overlapping opaque primitives. */
    unsigned disk_cases=0;
    for(int rad=0;rad<=70;rad++)for(int k=0;k<256;k++){
        int x=range(-72,GH_WIDTH+71),y=range(-72,GH_HEIGHT+71);
        if(k%7==0)x=k%2?0:GH_WIDTH-1;
        if(k%11==0)y=k%2?0:GH_HEIGHT-1;
        Color c=(Color)rng();
        memset(surface,0x75,sizeof surface);memset(reference,0x75,sizeof reference);
        disk(x,y,rad,c);ref_disk(x,y,rad,c);
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Disk span mismatch radius=%d fixture=%d\n",rad,k);return EXIT_FAILURE;
        }
        ++disk_cases;
    }
    printf("GH_DISK_TABLE_PASS cases=%u\n",disk_cases);
    for(int k=0;k<6000;++k){
        int x=range(-100,GH_WIDTH+100),y=range(-100,GH_HEIGHT+100);
        Color c=(Color)(0x8000u|(rng()&32767u));
        if(k%3==0){
            int rad=range(0,70);disk(x,y,rad,c);ref_disk(x,y,rad,c);++disks;
        }else{
            int tx=range(-100,GH_WIDTH+100),ty=range(-100,GH_HEIGHT+100);
            if(k%4==0)tx=x;else if(k%4==1)ty=y;
            line(x,y,tx,ty,c);ref_line(x,y,tx,ty,c);++lines;
        }
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Raster mismatch at primitive %d\n",k);return EXIT_FAILURE;
        }
    }
    /* Additional in-bounds diagonal, reversed and edge-grazing lines. */
    for(int k=0;k<6000;++k){
        int x=range(0,GH_WIDTH-1),y=range(0,GH_HEIGHT-1);
        int tx=range(0,GH_WIDTH-1),ty=range(0,GH_HEIGHT-1);
        Color c=(Color)(0x8000u|(rng()&32767u));
        line(x,y,tx,ty,c);ref_line(x,y,tx,ty,c);++lines;
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Visible line mismatch %d\n",k);return EXIT_FAILURE;
        }
    }
    static const char alphabet[]="ABCXYZabcxyz0123456789 :!?-.,/()[]\n";
    unsigned texts=0;
    for(int k=0;k<1200;++k){
        char label[24];
        for(int i=0;i<23;++i)label[i]=alphabet[rng()%(sizeof alphabet-1)];
        label[23]=0;
        int x=range(-48,GH_WIDTH+16),y=range(-32,GH_HEIGHT+16),scale=range(1,5);
        Color c=(Color)(0x8000u|(rng()&32767u));
        gh_text(surface,x,y,label,c,scale);ref_text(x,y,label,c,scale);
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Text raster mismatch %d scale %d\n",k,scale);return EXIT_FAILURE;
        }
        ++texts;
    }
    /* Include multi-line strings which begin entirely offscreen and
       eventually enter the viewport, plus the fallback large scales. */
    for(int k=0;k<1600;++k){
        const char *label="OUTSIDE ABC 123\nMarket Lane\nNight Watch!";
        int x=range(-200,GH_WIDTH+40),y=range(-240,GH_HEIGHT+40),scale=range(1,20);
        Color c=(Color)(0x8000u|(rng()&32767u));
        gh_text(surface,x,y,label,c,scale);ref_text(x,y,label,c,scale);++texts;
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Culled text mismatch %d scale %d\n",k,scale);return EXIT_FAILURE;
        }
    }
    unsigned signs=0;
    for(int k=0;k<2400;++k){
        char label[24];for(int i=0;i<23;++i)label[i]=alphabet[rng()%(sizeof alphabet-1)];label[23]=0;
        int x=range(-120,GH_WIDTH+40),y=range(-12,GH_HEIGHT+12);
        Color c=(Color)(0x8000u|(rng()&32767u));
        sign(x,y,label,c);ref_sign(x,y,label,c);++signs;
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Sign mismatch %d\n",k);return EXIT_FAILURE;
        }
    }
    /* Reference the original signed-anchor cel painter directly. All
       authored rows vary in length and contain transparent spaces. */
    unsigned cels=0;
    for(int k=0;k<4000;++k){
        const char *const *rows=k%3==0?head_cel:k%3==1?lover_head:body_cel;
        int count=k%3==2?16:13;
        int x=range(-40,GH_WIDTH+40),y=range(-30,GH_HEIGHT+30);
        int facing=k&1?1:-1;
        const Color *pal=k&2?man_colors:lover_colors;
        cel(x,y,facing,rows,count,pal);
        for(int j=0;j<count;++j)for(int i=0;rows[j][i];++i)
            if(rows[j][i]!=' ')ref_plot(x+facing*i,y+j,pal[ink_index(rows[j][i])]);
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Cel raster mismatch %d at %d,%d facing %d\n",k,x,y,facing);
            return EXIT_FAILURE;
        }
        ++cels;
    }
    /* Thick strokes use a rounded-corner square brush rather than a
       thin line. Compare every swept pixel to the original repeated
       brush stamps, including reversed endpoints and offscreen limbs. */
    for(int k=0;k<3200;++k){
        int x=range(-35,GH_WIDTH+35),y=range(-35,GH_HEIGHT+35);
        int tx=range(-35,GH_WIDTH+35),ty=range(-35,GH_HEIGHT+35);
        int size=range(1,20);
        if(k%3==0)tx=x;else if(k%3==1)ty=y;
        Color c=(Color)rng();
        stroke(x,y,tx,ty,size,c);
        int dx=tx>x?tx-x:x-tx,sx=x<tx?1:-1;
        int dy=ty>y?y-ty:ty-y,sy=y<ty?1:-1,err=dx+dy;
        for(;;){
            int left=x-size/2,top=y-size/2;
            for(int j=0;j<size;++j)for(int i=0;i<size;++i)
                if(size<=2||((i>0&&i<size-1)||(j>0&&j<size-1)))
                    ref_plot(left+i,top+j,c);
            if(x==tx&&y==ty)break;
            int twice=2*err;
            if(twice>=dy){err+=dy;x+=sx;}
            if(twice<=dx){err+=dx;y+=sy;}
        }
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Thick stroke mismatch %d\n",k);return EXIT_FAILURE;
        }
    }
    puts("GH_THICK_STROKE_PASS 3200 reference brush sweeps");
    /* Exercise every wide-stroke dispatch size, including negative and
       reversed axes, short diagonals and all clipping boundaries. */
    unsigned wide=0;
    for(int size=3;size<=24;size++)for(int k=0;k<512;k++){
        int x=range(-60,GH_WIDTH+60),y=range(-60,GH_HEIGHT+60);
        int tx=x+range(-100,100),ty=y+range(-100,100);
        if(k%7==0)x=tx;
        if(k%11==0)y=ty;
        Color c=(Color)rng();
        memset(surface,0x75,sizeof surface);memset(reference,0x75,sizeof reference);
        stroke(x,y,tx,ty,size,c);
        int dx=tx>x?tx-x:x-tx,sx=x<tx?1:-1;
        int dy=ty>y?y-ty:ty-y,sy=y<ty?1:-1,err=dx+dy;
        for(;;){
            int left=x-size/2,top=y-size/2;
            for(int j=0;j<size;j++)for(int i=0;i<size;i++)
                if((i>0&&i<size-1)||(j>0&&j<size-1))ref_plot(left+i,top+j,c);
            if(x==tx&&y==ty)break;
            int twice=2*err;
            if(twice>=dy){err+=dy;x+=sx;}
            if(twice<=dx){err+=dx;y+=sy;}
        }
        if(memcmp(surface,reference,sizeof reference)){
            fprintf(stderr,"Wide stroke mismatch size=%d fixture=%d\n",size,k);return EXIT_FAILURE;
        }
        wide++;
    }
    printf("GH_WIDE_STROKE_PASS cases=%u\n",wide);
    /* Actual Dreamcast menu pixels use the shared RGB555 text renderer.
       The panel may only modify its rectangle and the small shadow. */
    memset(surface,0x39,sizeof surface);
    GhDcMenu menu={0};menu.open=1;
    gh_dc_draw_menu(surface,&menu);
    memcpy(reference,surface,sizeof reference);
    menu.confirm=1;gh_dc_draw_menu(surface,&menu);
    if(!memcmp(surface,reference,sizeof reference))return EXIT_FAILURE;
    for(int y=0;y<GH_HEIGHT;++y)for(int x=0;x<GH_WIDTH;++x){
        int panel=x>=16&&x<240&&y>=19&&y<169;
        int shadow=x>=18&&x<242&&y>=22&&y<172;
        if(!panel&&!shadow&&(surface[y*GH_WIDTH+x]!=0x3939u||
                            reference[y*GH_WIDTH+x]!=0x3939u)){
            fprintf(stderr,"Dreamcast menu spills outside panel at %d,%d\n",x,y);
            return EXIT_FAILURE;
        }
    }
    puts("GH_DC_MENU_RASTER_PASS pause and confirmation, exact outside pixels");

    printf("GH_CEL_CLIP_PASS cels=%u\n",cels);
    printf("GH_RASTER_PARITY_PASS lines=%u disks=%u text_runs=%u signs=%u complete RGB555 framebuffer equality\n",lines,disks,texts,signs);
    return EXIT_SUCCESS;
}
