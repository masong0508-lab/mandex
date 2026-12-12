#ifndef GH_STROKE_SPANS_H
#define GH_STROKE_SPANS_H
#include <stdint.h>
/* Each stamp is a square minus its four corners. For any destination
   row, consecutive contributing Bresenham centers are adjacent, and
   their horizontal intervals touch or overlap. Emit their exact union.
   Coordinates stored in scratch are clipped before narrowing to int16. */
static inline void gh_stroke_add_row(int16_t *lo,int16_t *hi,int row,int l,int r,int width){
    if(l<0)l=0;
    if(r>width)r=width;
    if(l>=r)return;
    if(l<lo[row])lo[row]=(int16_t)l;
    if(r>hi[row])hi[row]=(int16_t)r;
}
static inline void gh_stroke_group(int16_t *lo,int16_t *hi,int y,int x0,int x1,int size,int width,int first,int end){
    int left=x0-size/2,right=x1-size/2+size,top=y-size/2,bottom=top+size;
    int a=top>first?top:first,b=bottom<end?bottom:end;
    for(int row=a;row<b;row++){
        int inset=(row==top||row==bottom-1);
        gh_stroke_add_row(lo,hi,row,left+inset,right-inset,width);
    }
}
static inline void gh_stroke_spans(int x,int y,int tx,int ty,int size,int width,int first,int end,int16_t *lo,int16_t *hi){
    for(int row=first;row<end;row++){lo[row]=(int16_t)width;hi[row]=0;}
    int dx=tx>x?tx-x:x-tx,sx=x<tx?1:-1;
    int dy=ty>y?y-ty:ty-y,sy=y<ty?1:-1,err=dx+dy,start=x;
    for(;;){
        int last=x;
        if(x==tx&&y==ty){
            gh_stroke_group(lo,hi,y,start<last?start:last,start>last?start:last,size,width,first,end);
            return;
        }
        int twice=2*err;
        if(twice>=dy){err+=dy;x+=sx;}
        if(twice<=dx){
            gh_stroke_group(lo,hi,y,start<last?start:last,start>last?start:last,size,width,first,end);
            err+=dx;y+=sy;start=x;
        }
    }
}
#endif
