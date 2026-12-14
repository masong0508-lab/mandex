#ifndef GH_STRUCTURE_LOAD_H
#define GH_STRUCTURE_LOAD_H
#include <stdint.h>
#include <string.h>

/* A floor has four real column junctions per authored bay. Vertical links
   carry compression; the two beams and two deck strips transfer loads to
   neighbouring junctions. This is a bounded gameplay frame solver, not a
   civil-engineering model. All arithmetic is integer and damage-driven. */
enum { GS_WIDTH=8, GS_FLOORS=16, GS_CELLS=GS_WIDTH*GS_FLOORS,
       GS_NODES=GS_WIDTH*4, GS_EDGES=GS_WIDTH*6 };
typedef struct {
    uint8_t fixed,mass,steel;
    uint8_t column[4],beam[2],deck[2];
} GhStructureCell;
typedef struct {
    uint8_t connected,damage[8]; /* columns 0..3, beams 4..5, deck 6..7 */
    uint16_t load[4];
} GhStructureResult;
typedef struct {
    uint8_t a,b,cell,part,strength,cell2,strength2;
    uint16_t design,design2;
} GhStructureEdge;
typedef struct { GhStructureEdge edge[GS_EDGES];int count; } GhStructureRow;

static inline unsigned gh_structure_min(unsigned a,unsigned b){return a<b?a:b;}
static inline void gh_structure_edge(GhStructureRow *row,int a,int b,int cell,int part,unsigned strength,unsigned design){
    if(strength)row->edge[row->count++]=(GhStructureEdge){
        (uint8_t)a,(uint8_t)b,(uint8_t)cell,(uint8_t)part,(uint8_t)strength,255,0,(uint16_t)design,0};
}
static inline void gh_structure_join(GhStructureRow *row,int a,int b,int cell,int part,
                                    unsigned strength,unsigned strength2,unsigned design,unsigned design2){
    if(strength&&strength2)row->edge[row->count++]=(GhStructureEdge){
        (uint8_t)a,(uint8_t)b,(uint8_t)cell,(uint8_t)part,(uint8_t)strength,
        (uint8_t)(cell+1),(uint8_t)strength2,(uint16_t)design,(uint16_t)design2};
}
static inline void gh_structure_row(GhStructureRow *row,const GhStructureCell *cell,const uint16_t *design,int width){
    row->count=0;
    for(int i=0;i<width;i++){
        const GhStructureCell *c=cell+i;if(!c->fixed)continue;int n=i*4;
        gh_structure_edge(row,n,n+1,i,4,c->beam[0],design[i]);
        gh_structure_edge(row,n+2,n+3,i,5,c->beam[1],design[i]);
        gh_structure_edge(row,n,n+2,i,6,c->deck[0],design[i]);
        gh_structure_edge(row,n+1,n+3,i,7,c->deck[1],design[i]);
        if(i+1<width&&cell[i+1].fixed)for(int side=0;side<2;side++){
            unsigned left=c->beam[side],right=cell[i+1].beam[side];
            gh_structure_join(row,n+1+side*2,n+4+side*2,i,4+side,left,right,design[i],design[i+1]);
        }
    }
}
static inline void gh_structure_damage(uint8_t *out,unsigned load,unsigned capacity){
    if(load<=capacity)return;
    unsigned delta=capacity?((load-capacity)*128+capacity-1)/capacity:255;
    if(delta>64)delta=64;
    if(delta>*out)*out=(uint8_t)delta;
}
static inline int gh_structure_solve(int width,int floors,const GhStructureCell *cells,GhStructureResult *result){
    if(width<1||width>GS_WIDTH||floors<1||floors>GS_FLOORS)return 0;
    const int count=width*floors,nodes=width*4;
    uint16_t design[GS_CELLS],incoming[GS_CELLS*4];
    uint8_t distance[GS_CELLS*4];
    memset(result,0,(unsigned)count*sizeof *result);memset(incoming,0,(unsigned)count*4*sizeof *incoming);
    memset(distance,255,(unsigned)count*4*sizeof *distance);
    for(int j=floors-1;j>=0;j--)for(int i=0;i<width;i++){
        int k=j*width+i;design[k]=(uint16_t)((cells[k].mass+3)/4+(j+1<floors?design[k+width]:0));
    }
    /* Foundation reachability is independent of load. A disconnected
       island cannot borrow support through empty air or a broken beam. */
    for(int j=0;j<floors;j++){
        int first=j*width;GhStructureRow row;gh_structure_row(&row,cells+first,design+first,width);
        uint8_t *dist=distance+first*4,queue[GS_NODES];int head=0,tail=0;
        for(int n=0;n<nodes;n++){
            int k=first+n/4,q=n%4;
            if(cells[k].fixed&&cells[k].column[q]&&(!j||(result[k-width].connected&(1u<<q)))){
                dist[n]=0;queue[tail++]=(uint8_t)n;
            }
        }
        while(head<tail){
            int n=queue[head++];
            for(int e=0;e<row.count;e++){
                const GhStructureEdge *a=row.edge+e;int other=a->a==n?a->b:a->b==n?a->a:-1;
                if(other>=0&&dist[other]==255){dist[other]=(uint8_t)(dist[n]+1);queue[tail++]=(uint8_t)other;}
            }
        }
        for(int n=0;n<nodes;n++)if(dist[n]!=255)result[first+n/4].connected|=(uint8_t)(1u<<(n%4));
    }
    /* Weight travels downward; unsupported corners distribute their load
       along every shortest surviving beam path. Edge and column overload
       damage is local, so a sound neighbouring wing can remain standing. */
    for(int j=floors-1;j>=0;j--){
        int first=j*width;GhStructureRow row;gh_structure_row(&row,cells+first,design+first,width);
        const uint8_t *dist=distance+first*4;unsigned load[GS_NODES]={0},edgeLoad[GS_EDGES]={0};
        int max=0;
        for(int n=0;n<nodes;n++){
            int k=first+n/4,q=n%4;
            if(!cells[k].fixed)continue;
            if(dist[n]==255){result[k].damage[q]=255;continue;}
            load[n]=incoming[k*4+q]+cells[k].mass/4+(q<cells[k].mass%4);
            if(dist[n]>max)max=dist[n];
        }
        for(int d=max;d>0;d--)for(int n=0;n<nodes;n++)if(dist[n]==d){
            unsigned paths=0;
            for(int e=0;e<row.count;e++){
                const GhStructureEdge *a=row.edge+e;int other=a->a==n?a->b:a->b==n?a->a:-1;
                if(other>=0&&dist[other]+1==d)paths++;
            }
            unsigned remain=load[n];
            for(int e=0;e<row.count;e++){
                const GhStructureEdge *a=row.edge+e;int other=a->a==n?a->b:a->b==n?a->a:-1;
                if(other>=0&&dist[other]+1==d){unsigned share=remain/paths--;remain-=share;load[other]+=share;edgeLoad[e]+=share;}
            }
        }
        for(int e=0;e<row.count;e++){
            const GhStructureEdge *a=row.edge+e;GhStructureResult *r=result+first+a->cell;
            GhStructureResult *second=a->cell2==255?0:result+first+a->cell2;
            if(dist[a->a]==255&&dist[a->b]==255){
                r->damage[a->part]=255;if(second)second->damage[a->part]=255;continue;
            }
            unsigned capacity=(unsigned)a->design*(a->part<6?192:160)*a->strength/(256*255);
            gh_structure_damage(r->damage+a->part,edgeLoad[e],capacity);
            /* A cross-bay load crosses both authored beam ends. Each end
               keeps its own capacity; equal strengths have no left bias. */
            if(second){
                capacity=(unsigned)a->design2*192*a->strength2/(256*255);
                gh_structure_damage(second->damage+a->part,edgeLoad[e],capacity);
            }
        }
        for(int n=0;n<nodes;n++)if(dist[n]==0){
            int k=first+n/4,q=n%4;const GhStructureCell *c=cells+k;
            unsigned capacity=(unsigned)design[k]*(c->steel?480:368)*c->column[q]/(256*255);
            result[k].load[q]=(uint16_t)load[n];
            gh_structure_damage(result[k].damage+q,load[n],capacity);
            if(j)incoming[(k-width)*4+q]=(uint16_t)(incoming[(k-width)*4+q]+load[n]);
        }
    }
    return 1;
}
#endif
