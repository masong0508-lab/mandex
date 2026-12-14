/* Compare the spatial REST merge with the original ordered full scan,
   including mutations during a hit and hash aliases across distant towns. */
#include "yard_furniture.c"
#include <assert.h>
#include <stdio.h>
static Yard world;
static unsigned seed=0x1847a31u;
static unsigned random_word(void){seed=seed*1664525u+1013904223u;return seed;}
static const YFurnitureRecipe *reference_recipe(const Yard *y,int bay){
    const Facade *g=y->building+y->body[bay].group;
    int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
    if(row>11)row=11;
    for(unsigned i=0;i<sizeof furnitureLayouts/sizeof *furnitureLayouts;i++){
        const YFurnitureLayout *l=furnitureLayouts+i;
        if(l->plan==g->plan&&l->width==g->width&&l->depth==(int)g->depth)
            return furnitureRecipes+l->recipe[(row*7+col)*2+(bay+g->width>=g->end)];
    }
    return NULL;
}
static void recipe_cache(void){
    static Yard second;unsigned checks=0;
    memset(&world,0,sizeof world);memset(&second,0,sizeof second);world.count=second.count=Y_BODIES;
    for(unsigned i=0;i<sizeof furnitureLayouts/sizeof *furnitureLayouts;i++)for(int row=0;row<20;row++)for(int top=0;top<2;top++){
        const YFurnitureLayout *l=furnitureLayouts+i;
        for(int reset=0;reset<4;reset++){
            Yard *y=reset&1?&second:&world;int first=reset&2?7:3;
            *y->building=(Facade){.first=first,.end=first+l->width*(row+1+!top),.width=l->width,.plan=l->plan,.depth=l->depth};
            for(int col=0;col<l->width;col++){
                int bay=first+row*l->width+col;
                assert(recipe(y,bay)==reference_recipe(y,bay));assert(recipe(y,bay)==reference_recipe(y,bay));checks++;
            }
        }
    }
    printf("YARD_FURNITURE_RECIPE_PASS %u cached lookups across worlds, plans, widths, depth, row clamps and roof changes\n",checks);
}
static void radius_data(void){
    assert(sizeof(YFurniturePart)==28);
    for(unsigned i=0;i<sizeof furnitureParts/sizeof *furnitureParts;i++){
        const YFurniturePart *p=furnitureParts+i;
        double radius=sqrt((double)p->r[0]*p->r[0]+(double)p->r[1]*p->r[1]+(double)p->r[2]*p->r[2])/8;
        assert(p->radius==(unsigned)ceil(radius)+1&&p->radius<=Y_FURNITURE_RADIUS*64);
        for(int angle=0;angle<32;angle++){
            YardFurnishing f={.r={p->r[0]/512.f,p->r[1]/512.f,p->r[2]/512.f},
                .roll=angle*.197f,.tilt=angle*.379f};
            Vec r=furniture_bounds_uncached(&f);
            assert(r.x*64<p->radius&&r.y*64<p->radius&&r.z*64<p->radius);
        }
    }
    puts("YARD_FURNITURE_RADIUS_PASS every authored box under 32 compound rotations, no record growth");
}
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
        YardFurnishing f;assert(yard_furniture_at(&world,id/Y_FURNITURE_SLOTS,id%Y_FURNITURE_SLOTS,&f));
        unsigned radius=(unsigned)ceil(sqrt((double)f.r.x*f.r.x+(double)f.r.y*f.r.y+(double)f.r.z*f.r.z)*64)+1;
        int trim=(int)(Y_FURNITURE_RADIUS*64)-radius;
        if(s->x<q->minX+trim||s->x>q->maxX-trim||s->y<q->minY+trim||s->y>q->maxY-trim||s->z<q->minZ+trim||s->z>q->maxZ-trim)continue;
        *after=rank+1;return (int)id;
    }
    *after=q->limit;return -1;
}
static void reference_impact(Yard *y,Vec p,Vec r,Vec *velocity,float weight){
    if(velocity->x*velocity->x+velocity->y*velocity->y+velocity->z*velocity->z<9)return;
    Vec v=*velocity;unsigned count=y->furnitureChangedCount;int checked=0;
    for(unsigned rank=0;rank<count&&checked<24;rank++){
        unsigned id=y->furnitureChanged[rank];int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        if(y->furnishings[bay][slot].state!=Y_REST)continue;
        YardFurnishing f;assert(yard_furniture_at(y,bay,slot,&f));
        checked+=impact_part(y,bay,slot,&f,p,r,&v,weight);
    }
    *velocity=v;
}
static void impact_equivalence(void){
    static Yard original,optimized;
    prepare();world.eye=(Vec){70,1.86f,-70};
    for(unsigned rank=0;rank<world.furnitureChangedCount;rank++){
        unsigned id=world.furnitureChanged[rank];int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        YardFurnitureState *s=&world.furnishings[bay][slot];if(s->state!=Y_REST)continue;
        YardFurnishing f;assert(yard_furniture_at(&world,bay,slot,&f));
        Vec p={70+(int)(rank%13)*.12f-.72f,yard_furniture_bounds(&f).y,-70+(int)(rank%11)*.13f-.65f};
        store_pose(s,p,f.roll,f.tilt);s->support=0;s->damage=(uint8_t)(rank*37);
        YardFurnishing full,small;assert(yard_furniture_at(&world,bay,slot,&full));
        rest_collider(&world,bay,slot,part(&world,bay,slot),&small);
        assert(!memcmp(&full.p,&small.p,sizeof(Vec))&&!memcmp(&full.r,&small.r,sizeof(Vec)));
        assert(full.roll==small.roll&&full.tilt==small.tilt&&full.material==small.material&&full.state==small.state);
    }
    yard_furniture_reindex(&world);
    for(int n=0;n<192;n++){
        original=optimized=world;
        Vec p={70+(int)(random_word()%400)*.01f-2,(int)(random_word()%220)*.01f,-70+(int)(random_word()%400)*.01f-2};
        Vec r={.01f+(random_word()%80)*.01f,.01f+(random_word()%80)*.01f,.01f+(random_word()%80)*.01f};
        Vec a={(int)(random_word()%50)-25.f,(int)(random_word()%50)-25.f,(int)(random_word()%50)-25.f},b=a;
        switch(n%16){
            case 0:a=(Vec){2.99f,-2.99f,2.99f};break;
            case 1:a=(Vec){3,0,0};break;
            case 2:a=(Vec){-3,0,0};break;
            case 3:a=(Vec){nextafterf(3,0),0,0};break;
            case 4:a=(Vec){nextafterf(3,4),0,0};break;
            case 5:a=(Vec){0,-3,0};break;
            case 6:a=(Vec){0,0,3};break;
            case 7:a=(Vec){0,0,0};break;
        }
        b=a;
        float weight=.1f+(random_word()%200)*.1f;
        reference_impact(&original,p,r,&a,weight);
        yard_furniture_impact(&optimized,p,r,&b,weight,-1,-1);
        assert(!memcmp(&a,&b,sizeof a)&&!memcmp(&original,&optimized,sizeof original));
    }
    puts("YARD_FURNITURE_CONTACT_PASS 192 dense-pile impacts match original ordered scan and complete world state");
}
int main(void){
    recipe_cache();radius_data();bounds_cache();impact_equivalence();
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
