#include "../core/structure_load.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned cases,random_cases;

static void intact(GhStructureCell *cells,int width,int floors,unsigned mass,int steel){
    memset(cells,0,(unsigned)(width*floors)*sizeof *cells);
    for(int k=0;k<width*floors;k++){
        cells[k].fixed=1;cells[k].mass=(uint8_t)mass;cells[k].steel=(uint8_t)steel;
        memset(cells[k].column,255,sizeof cells[k].column);
        memset(cells[k].beam,255,sizeof cells[k].beam);
        memset(cells[k].deck,255,sizeof cells[k].deck);
    }
}

static void reach_add(uint8_t *seen,int *queue,int *tail,int node){
    if(!seen[node]){seen[node]=1;assert(*tail<GS_CELLS*4);queue[(*tail)++]=node;}
}

/* Independent whole-building traversal. Horizontal links are bidirectional;
   compression support travels upward from the foundation, never downward
   through a hanging column. This does not use the solver's row or distances. */
static void reference_reach(int width,int floors,const GhStructureCell *cells,uint8_t *seen){
    int queue[GS_CELLS*4],head=0,tail=0;
    memset(seen,0,(unsigned)(width*floors)*4);
    for(int i=0;i<width;i++)if(cells[i].fixed)for(int q=0;q<4;q++)
        if(cells[i].column[q])reach_add(seen,queue,&tail,i*4+q);
    while(head<tail){
        int n=queue[head++],k=n/4,q=n%4,i=k%width,j=k/width,side=q/2;
        const GhStructureCell *c=cells+k;
        if(c->beam[side])reach_add(seen,queue,&tail,k*4+(q^1));
        if(c->deck[q&1])reach_add(seen,queue,&tail,k*4+(q^2));
        int other=(q&1)?i+1:i-1;
        if(other>=0&&other<width){
            int neighbour=j*width+other;
            if(cells[neighbour].fixed&&c->beam[side]&&cells[neighbour].beam[side])
                reach_add(seen,queue,&tail,neighbour*4+(q^1));
        }
        if(j+1<floors&&cells[k+width].fixed&&cells[k+width].column[q])
            reach_add(seen,queue,&tail,(k+width)*4+q);
    }
}

static void validate(int width,int floors,const GhStructureCell *cells,const GhStructureResult *r){
    uint8_t seen[GS_CELLS*4];reference_reach(width,floors,cells,seen);
    unsigned incoming=0,connected_mass=0;
    for(int j=floors-1;j>=0;j--){
        unsigned own=0,down=0;
        for(int i=0;i<width;i++){
            int k=j*width+i;unsigned mask=0;
            for(int q=0;q<4;q++){
                unsigned weight=cells[k].mass/4+(q<cells[k].mass%4);
                if(seen[k*4+q]){mask|=1u<<q;own+=weight;}
                if(r[k].load[q]){
                    assert(cells[k].fixed&&cells[k].column[q]&&seen[k*4+q]);
                    assert(!j||seen[(k-width)*4+q]);
                }
                if(cells[k].fixed&&!seen[k*4+q])assert(r[k].damage[q]==255);
                else assert(r[k].damage[q]<=64);
                down+=r[k].load[q];
            }
            assert(r[k].connected==mask);
            for(int q=0;q<8;q++)assert(r[k].damage[q]<=64||r[k].damage[q]==255);
            for(int q=0;q<2;q++){
                if(!cells[k].beam[q])assert(!r[k].damage[4+q]);
                if(!cells[k].deck[q])assert(!r[k].damage[6+q]);
            }
            if(!cells[k].fixed){
                assert(!r[k].connected);
                for(int q=0;q<8;q++)assert(!r[k].damage[q]);
                for(int q=0;q<4;q++)assert(!r[k].load[q]);
            }
        }
        /* Each supported row transfers all incoming and connected own weight
           through real columns. Disconnected corners do not create load. */
        assert(down==incoming+own);incoming=down;connected_mass+=own;
    }
    assert(incoming==connected_mass);assert(incoming<=GS_CELLS*255u);
}

static void solve(int width,int floors,const GhStructureCell *cells,GhStructureResult *r){
    assert(gh_structure_solve(width,floors,cells,r));validate(width,floors,cells,r);cases++;
}

static void stable_and_empty(void){
    GhStructureCell cells[GS_CELLS];GhStructureResult r[GS_CELLS];
    for(int width=1;width<=GS_WIDTH;width++)for(int floors=1;floors<=GS_FLOORS;floors++)
        for(int steel=0;steel<=1;steel++){
            intact(cells,width,floors,255,steel);solve(width,floors,cells,r);
            for(int k=0;k<width*floors;k++){
                assert(r[k].connected==15);
                for(int q=0;q<8;q++)assert(!r[k].damage[q]);
            }
        }
    intact(cells,GS_WIDTH,GS_FLOORS,255,0);
    for(int k=0;k<GS_CELLS;k++)cells[k].fixed=0;
    solve(GS_WIDTH,GS_FLOORS,cells,r);
    intact(cells,2,2,0,0);solve(2,2,cells,r);
    for(int k=0;k<4;k++)for(int q=0;q<8;q++)assert(!r[k].damage[q]);
}

static void corner_and_capacity(void){
    GhStructureCell c;GhStructureResult r;
    intact(&c,1,1,64,0);c.column[0]=0;solve(1,1,&c,&r);
    assert(r.connected==15&&r.load[0]==0&&r.load[1]==24&&r.load[2]==24&&r.load[3]==16);
    assert(!r.damage[0]&&r.damage[1]==6&&r.damage[2]==6&&!r.damage[3]);
    for(int q=4;q<8;q++)assert(!r.damage[q]);
    c.steel=1;solve(1,1,&c,&r);
    for(int q=0;q<8;q++)assert(!r.damage[q]);

    intact(&c,1,1,64,0);c.column[0]=128;solve(1,1,&c,&r);
    assert(r.load[0]==16&&r.damage[0]==59);
    c.steel=1;solve(1,1,&c,&r);assert(r.damage[0]==9);

    /* A deck strip has deliberately less capacity than a beam. Rotating a
       missing pair changes that transfer member, not the surviving columns. */
    intact(&c,1,1,64,0);c.column[0]=c.column[1]=0;solve(1,1,&c,&r);
    assert(r.load[2]==32&&r.load[3]==32&&r.damage[2]==51&&r.damage[3]==51);
    assert(r.damage[6]==64&&r.damage[7]==64&&!r.damage[4]&&!r.damage[5]);
    intact(&c,1,1,64,0);c.column[0]=c.column[2]=0;solve(1,1,&c,&r);
    assert(r.load[1]==32&&r.load[3]==32&&r.damage[1]==51&&r.damage[3]==51);
    assert(r.damage[4]==43&&r.damage[5]==43&&!r.damage[6]&&!r.damage[7]);
}

static void severed_connections(void){
    GhStructureCell cells[GS_CELLS];GhStructureResult r[GS_CELLS];
    intact(cells,1,1,64,0);cells[0].column[1]=cells[0].column[2]=cells[0].column[3]=0;
    solve(1,1,cells,r);assert(r[0].connected==15&&r[0].load[0]==64);
    cells[0].beam[0]=cells[0].beam[1]=0;solve(1,1,cells,r);
    assert(r[0].connected==5&&r[0].load[0]==32);
    assert(r[0].damage[1]==255&&r[0].damage[3]==255&&r[0].damage[7]==255);
    cells[0].beam[0]=cells[0].beam[1]=255;cells[0].deck[0]=cells[0].deck[1]=0;
    solve(1,1,cells,r);assert(r[0].connected==3&&r[0].load[0]==32);
    assert(r[0].damage[2]==255&&r[0].damage[3]==255&&r[0].damage[5]==255);

    /* A two-bay wing has no ground columns. Severing its boundary on every
       upper floor disconnects only that wing; sound bays keep their load. */
    intact(cells,4,3,64,0);cells[2].fixed=cells[3].fixed=0;
    for(int j=1;j<3;j++)cells[j*4+1].beam[0]=cells[j*4+1].beam[1]=0;
    solve(4,3,cells,r);
    for(int j=0;j<3;j++)for(int i=0;i<4;i++){
        int k=j*4+i;assert(r[k].connected==(i<2?15:0));
        if(i<2)for(int q=0;q<8;q++)assert(!r[k].damage[q]);
    }
    /* Reconnecting the lower boundary restores a real load path to both
       upper storeys, and overload stays local to the supporting neighbour. */
    cells[5].beam[0]=cells[5].beam[1]=255;solve(4,3,cells,r);
    for(int k=4;k<12;k++)assert(r[k].connected==15);
    for(int q=0;q<8;q++)assert(!r[0].damage[q]);
    int damaged=0;for(int q=0;q<8;q++)damaged|=r[1].damage[q];assert(damaged);

    /* Empty lower cells cannot become support because an upper frame exists. */
    intact(cells,2,2,64,0);cells[0].fixed=cells[1].fixed=0;solve(2,2,cells,r);
    for(int k=0;k<4;k++)assert(!r[k].connected);
}

static void symmetry(void){
    static const int rotate[4]={1,3,0,2};
    for(unsigned mass=32;mass<=224;mass+=32)for(int steel=0;steel<=1;steel++){
        GhStructureCell c;GhStructureResult base,r;
        intact(&c,1,1,mass,steel);c.column[0]=0;solve(1,1,&c,&base);
        int missing=0;
        for(int turn=0;turn<4;turn++){
            intact(&c,1,1,mass,steel);c.column[missing]=0;solve(1,1,&c,&r);
            for(int q=0;q<4;q++){
                int transformed=q;for(int t=0;t<turn;t++)transformed=rotate[transformed];
                assert(r.load[transformed]==base.load[q]);
                assert(r.damage[transformed]==base.damage[q]);
            }
            for(int q=4;q<8;q++)assert(!r.damage[q]);
            missing=rotate[missing];
        }
        /* Reflection through either axis gives the same corner capacity. */
        for(int axis=1;axis<=2;axis++){
            intact(&c,1,1,mass,steel);c.column[axis]=0;solve(1,1,&c,&r);
            for(int q=0;q<4;q++)assert(r.load[q^axis]==base.load[q]&&r.damage[q^axis]==base.damage[q]);
        }
    }
}

static void mirrored_wing(void){
    GhStructureCell cells[2],mirror[2];GhStructureResult r[2],reflected[2];
    for(int different=0;different<2;different++){
        intact(cells,2,1,64,0);memset(cells[1].column,0,4);
        if(different){
            cells[0].mass=128;cells[0].beam[0]=cells[0].beam[1]=64;
            cells[1].mass=16;
        }
        for(int i=0;i<2;i++){
            mirror[1-i]=cells[i];
            for(int q=0;q<4;q++)mirror[1-i].column[q^1]=cells[i].column[q];
            for(int q=0;q<2;q++)mirror[1-i].deck[q^1]=cells[i].deck[q];
        }
        solve(2,1,cells,r);solve(2,1,mirror,reflected);
        for(int i=0;i<2;i++){
            for(int q=0;q<4;q++){
                assert(r[i].load[q]==reflected[1-i].load[q^1]);
                assert(r[i].damage[q]==reflected[1-i].damage[q^1]);
            }
            for(int q=0;q<2;q++){
                assert(r[i].damage[4+q]==reflected[1-i].damage[4+q]);
                assert(r[i].damage[6+q]==reflected[1-i].damage[6+(q^1)]);
            }
        }
        /* The same transferred load crosses both beam ends. Their local
           capacities remain distinct; min(design)*min(strength) is not an
           authored member and must not be used as a synthetic weak beam. */
        for(int q=0;q<2;q++){
            assert(r[0].damage[4+q]==(different?43:64));
            assert(r[1].damage[4+q]==64);
        }
    }
}

static uint32_t random_state=0x83d25a17u;
static unsigned random_u32(void){
    random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;
    return random_state;
}
static uint8_t random_strength(void){unsigned v=random_u32();return (v&3)?(uint8_t)(1+(v>>8)%255):0;}

static void randomized(void){
    GhStructureCell cells[GS_CELLS];GhStructureResult r[GS_CELLS],repeat[GS_CELLS];
    for(unsigned iteration=0;iteration<4096;iteration++){
        int width=1+(int)(random_u32()%GS_WIDTH),floors=1+(int)(random_u32()%GS_FLOORS);
        intact(cells,width,floors,0,0);
        for(int k=0;k<width*floors;k++){
            cells[k].fixed=(random_u32()&7)!=0;cells[k].mass=(uint8_t)random_u32();cells[k].steel=(uint8_t)(random_u32()&1);
            for(int q=0;q<4;q++)cells[k].column[q]=random_strength();
            for(int q=0;q<2;q++){cells[k].beam[q]=random_strength();cells[k].deck[q]=random_strength();}
        }
        solve(width,floors,cells,r);
        assert(gh_structure_solve(width,floors,cells,repeat));
        assert(!memcmp(r,repeat,(unsigned)(width*floors)*sizeof *r));random_cases++;
    }
}

static void maximum_and_bounds(void){
    GhStructureCell cells[GS_CELLS];
    struct {uint32_t before[4];GhStructureResult r[GS_CELLS];uint32_t after[4];} guarded;
    memset(&guarded,0xa5,sizeof guarded);intact(cells,GS_WIDTH,GS_FLOORS,255,0);
    /* The worst legal concentration is all 32,640 mass units through one
       foundation node. Loads remain exact instead of wrapping at 16 bits. */
    for(int i=0;i<GS_WIDTH;i++)memset(cells[i].column,0,4);
    cells[0].column[0]=255;solve(GS_WIDTH,GS_FLOORS,cells,guarded.r);
    assert(guarded.r[0].load[0]==32640&&guarded.r[0].damage[0]==64);
    for(int i=0;i<4;i++)assert(guarded.before[i]==0xa5a5a5a5u&&guarded.after[i]==0xa5a5a5a5u);
    uint16_t design[GS_WIDTH];for(int i=0;i<GS_WIDTH;i++)design[i]=1024;
    GhStructureRow row;gh_structure_row(&row,cells,design,GS_WIDTH);
    assert(row.count==6*GS_WIDTH-2&&row.count<=GS_EDGES);
    for(int e=0;e<row.count;e++)assert(row.edge[e].a<GS_NODES&&row.edge[e].b<GS_NODES);

    memset(&guarded,0xa5,sizeof guarded);intact(cells,1,1,64,0);solve(1,1,cells,guarded.r);
    const unsigned char *tail=(const unsigned char *)(guarded.r+1);
    for(unsigned i=0;i<(GS_CELLS-1)*sizeof *guarded.r;i++)assert(tail[i]==0xa5);
    assert(!gh_structure_solve(0,1,NULL,NULL));assert(!gh_structure_solve(GS_WIDTH+1,1,NULL,NULL));
    assert(!gh_structure_solve(1,0,NULL,NULL));assert(!gh_structure_solve(1,GS_FLOORS+1,NULL,NULL));
    assert(!gh_structure_solve(-1,1,NULL,NULL));assert(!gh_structure_solve(1,-1,NULL,NULL));
}

/* One case is width, floors, then fixed/mass/steel, four columns, two beams,
   and two decks per cell in floor-major order. Emit one JSON line per case
   so the browser test can compare its independent implementation directly. */
static int vectors(void){
    int width,floors,read;
    while((read=scanf("%d%d",&width,&floors))==2){
        GhStructureCell cells[GS_CELLS];GhStructureResult r[GS_CELLS];
        if(width<1||width>GS_WIDTH||floors<1||floors>GS_FLOORS){fputs("Invalid vector dimensions\n",stderr);return 2;}
        for(int k=0;k<width*floors;k++){
            unsigned v[11];
            for(int i=0;i<11;i++)if(scanf("%u",v+i)!=1||v[i]>255){fputs("Invalid vector cell\n",stderr);return 2;}
            cells[k]=(GhStructureCell){(uint8_t)v[0],(uint8_t)v[1],(uint8_t)v[2],
                {(uint8_t)v[3],(uint8_t)v[4],(uint8_t)v[5],(uint8_t)v[6]},
                {(uint8_t)v[7],(uint8_t)v[8]},{(uint8_t)v[9],(uint8_t)v[10]}};
        }
        if(!gh_structure_solve(width,floors,cells,r))return 2;
        putchar('[');
        for(int k=0;k<width*floors;k++){
            printf("%s{\"connected\":%u,\"damage\":[",k?",":"",r[k].connected);
            for(int q=0;q<8;q++)printf("%s%u",q?",":"",r[k].damage[q]);
            fputs("],\"load\":[",stdout);
            for(int q=0;q<4;q++)printf("%s%u",q?",":"",r[k].load[q]);
            fputs("]}",stdout);
        }
        puts("]");
    }
    if(read!=EOF){fputs("Incomplete vector dimensions\n",stderr);return 2;}
    return 0;
}

int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--vectors"))return vectors();
    if(argc!=1){fputs("Usage: structure_load_test [--vectors]\n",stderr);return 2;}
    stable_and_empty();corner_and_capacity();severed_connections();symmetry();mirrored_wing();randomized();maximum_and_bounds();
    printf("STRUCTURE_LOAD_PASS cases=%u randomized=%u max_cells=%d max_mass=%d\n",cases,random_cases,GS_CELLS,GS_CELLS*255);
    return 0;
}
