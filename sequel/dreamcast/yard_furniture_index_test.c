/* Compare the spatial REST merge with the original ordered full scan,
   including mutations during a hit and hash aliases across distant towns. */
#include "yard_furniture.c"
#include <assert.h>
#include <stdio.h>
static Yard world;
static unsigned seed=0x1847a31u;
static unsigned random_word(void){seed=seed*1664525u+1013904223u;return seed;}
static void bounds_cache(void){
    unsigned checks=0;
    for(int n=0;n<8192;n++){
        YardFurnishing f={.owner=(n*37)%800,.slot=n%40,.state=n%6,
            .r={.01f+(n%17)*.073f,.01f+(n%19)*.059f,.01f+(n%23)*.051f},
            .roll=(n%257-128)*(3.14159265f/128),.tilt=(n%251-125)*.027f};
        for(int change=0;change<6;change++){
            if(change==1)f.r.x+=.019f;
            if(change==2)f.r.y+=.023f;
            if(change==3)f.r.z+=.031f;
            if(change==4)f.roll+=.017f;
            if(change==5)f.tilt-=.021f;
            Vec original=furniture_bounds_uncached(&f),first=yard_furniture_bounds(&f),again=yard_furniture_bounds(&f);
            assert(!memcmp(&original,&first,sizeof original)&&!memcmp(&original,&again,sizeof original));checks++;
        }
    }
    printf("YARD_BOUNDS_CACHE_PASS %u exact poses, dimensions, identity aliases and repeat hits\n",checks);
}
static void prepare(void){
    memset(&world,0,sizeof world);yard_enter_story(&world,Y_NIGHT,(YardPad){.connected=1});
    yp_configure(&world,0,0);yp_configure(&world,1,0);
    int created=0;
    for(int bay=0;bay<world.bridge&&created<600;bay++){
        YardFurnishing f[Y_FURNITURE_SLOTS];int count=yard_furnishings(&world,bay,f);
        for(int slot=0;slot<count&&created<600;slot++,created++){
            yard_furniture_hold(&world,bay,slot);int index=world.furnishings[bay][slot].support-1;
            YardFurnitureMotion *m=world.furnitureMotion+index;
            m->p=(Vec){(created%20-10)*3.7f,6+(created%7)*3.f,(created/20-15)*3.9f};
            if(created%17==0){m->p.x+=2000;m->p.z-=2000;}
            m->roll=(created%5)*.13f;m->tilt=-(created%3)*.17f;
            yard_furniture_throw(&world,bay,slot,(Vec){0});
            if(created%7)settle(&world,index);
        }
    }
    assert(created==600&&world.furnitureRestCount>400);
}
static int reference_next(const RestQuery *q,unsigned *after){
    for(unsigned rank=*after;rank<q->limit;rank++){
        unsigned id=world.furnitureChanged[rank];const YardFurnitureState *s=&world.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
        if(s->state!=Y_REST||s->x<q->minX||s->x>q->maxX||s->y<q->minY||s->y>q->maxY||s->z<q->minZ||s->z>q->maxZ)continue;
        *after=rank+1;return (int)id;
    }
    *after=q->limit;return -1;
}
int main(void){
    bounds_cache();
    unsigned visits=0,queries=0,mutations=0;
    for(int run=0;run<6;run++){
        prepare();
        for(int n=0;n<256;n++){
            Vec p={(int)(random_word()%160)-80.f,(int)(random_word()%30),(int)(random_word()%160)-80.f};
            if(n%17==0){p.x+=2000;p.z-=2000;}
            float size=n%13==0?80.f:n%3==0?5.f:.3f;
            Vec r={size,size*.4f,size};RestQuery q;rest_query(&world,&q,p,r);unsigned after=0;
            for(;;){
                int expected=reference_next(&q,&after),actual=rest_next(&world,&q);assert(actual==expected);
                if(actual<0)break;
                visits++;
                if((visits+n)%11==0){yard_furniture_damage(&world,actual/Y_FURNITURE_SLOTS,actual%Y_FURNITURE_SLOTS,1,(Vec){0});mutations++;}
                if((visits+n)%7==0){
                    for(unsigned rank=after;rank<q.limit;rank++){
                        unsigned id=world.furnitureChanged[rank];YardFurnitureState *s=&world.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
                        if(s->state==Y_LOOSE){settle(&world,s->support-1);mutations++;break;}
                    }
                }
            }
            queries++;
        }
    }
    assert(visits>1000&&mutations>100);
    printf("YARD_FURNITURE_INDEX_PASS queries=%u ordered_contacts=%u live_mutations=%u\n",queries,visits,mutations);
    return 0;
}
