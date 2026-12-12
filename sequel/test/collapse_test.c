#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../core/collapse.h"

enum { STREET=159, CENTER=384 };

static void check_supports(const GhCollapse *c){
    int broken=0;
    for(int i=0;i<c->count;++i){
        const GhBlock *b=&c->block[i];
        assert(b->kind<=GH_CAP && b->material<=GH_MAT_GLASS);
        assert(b->hp<=b->max_hp && b->max_hp>=1 && b->max_hp<=3);
        assert((b->phase==GH_FIXED)==!!(c->fixed&(1u<<i)));
        assert(!!b->hp==(b->phase==GH_FIXED));
        assert((b->kind==GH_PIER)==!!(c->piers&(1u<<i)));
        if(b->phase!=GH_FIXED){++broken;continue;}
        assert(b->supports<(1u<<i));
        if(b->kind!=GH_PIER)assert(c->fixed&b->supports);
        assert(b->y-b->h/2>=36 && b->y+b->h/2<=STREET);
        assert(gh_phys_abs(b->x-c->center)+b->w/2<=77);
    }
    assert(broken==c->broken);
    assert(gh_collapse_clear(c)==(c->broken==c->count));
}

static void settle(GhCollapse *c,GhPhysics *p){
    for(int j=0;j<150 && c->active;++j)gh_collapse_step(c,p,STREET);
    assert(!c->active);
    for(int i=0;i<c->count;++i){
        const GhBlock *b=&c->block[i];
        if(b->phase==GH_FIXED)continue;
        assert(b->phase==GH_RUBBLE);
        if(b->supports){
            assert(b->supports&c->fixed);
            const GhBlock *roof=&c->block[__builtin_ctz(b->supports)];
            assert(b->y+b->h/2==roof->y-roof->h/2);
        }else assert(b->y+b->h/2==STREET);
    }
    check_supports(c);
}

/* A run with no remaining special moves must be finishable on foot.
   Walk into each obstruction, then punch from the actual collision plane. */
static int on_foot(GhCollapse c,int face){
    GhPhysics p={0};
    int x=CENTER-face*100,goal=CENTER+face*100,hits=0;
    while(!gh_collapse_clear(&c)){
        x=gh_collapse_wall(&c,x,STREET,goal);
        assert(x!=goal);
        int target=gh_collapse_target(&c,x);
        assert((target-x)*face>0 && (target-x)*face<=19);
        assert(gh_collapse_strike(&c,&p,x+14*face,STREET-12,12,1,face)>0);
        assert(++hits<=15);
        for(int j=0;j<12;++j)gh_collapse_step(&c,&p,STREET);
        check_supports(&c);
    }
    assert(gh_collapse_wall(&c,x,STREET,goal)==goal);
    assert(gh_collapse_top(&c,CENTER,0,STREET)==999);
    assert(p.shard_mask && p.active);
    settle(&c,&p);
    return hits;
}
/* One tapped gantry cap lands across two other roofs. The fragments
   should settle there, then fall the rest of the way with the gantry. */
static void roof_heap(void){
    GhCollapse c;
    GhPhysics p={0};
    gh_collapse_init(&c,350,STREET,2,1740397,5);
    assert(gh_collapse_strike(&c,&p,379,77,7,1,1)>0);
    settle(&c,&p);
    assert(c.block[18].phase==GH_RUBBLE && c.block[18].supports);
    assert(gh_collapse_strike(&c,&p,350,145,69,3,1)>0);
    assert(gh_collapse_clear(&c));
    settle(&c,&p);
    assert(!c.block[18].supports);
}
/* Compare exact production integration against the scalar reference
   every tick, including same-tick secondary impacts and roof heaps. */
static void step_parity(void){
    unsigned cases=0,ticks=0;
    for(int style=0;style<8;++style)for(unsigned seed=0;seed<128;++seed){
        GhCollapse a,b;
        GhPhysics p={0},q={0};
        gh_collapse_init(&a,CENTER,STREET,style,seed*40503u,(int)(seed%10));
        memcpy(&b,&a,sizeof b);
        memcpy(&q,&p,sizeof q);
        for(int t=0;t<180;++t){
            if(t%18==0){
                int x=CENTER+(int)((seed*13u+t*7u)%145u)-72;
                int y=STREET-10-(int)((seed*19u+t*11u)%94u);
                int radius=10+(t%23),power=1+(int)((seed+t)%3);
                int face=(seed+t)&1u?1:-1;
                assert(gh_collapse_strike(&a,&p,x,y,radius,power,face)==
                       gh_collapse_strike_impl(&b,&q,x,y,radius,power,face,1));
            }
            gh_collapse_step_impl(&a,&p,STREET,0);
            gh_collapse_step_impl(&b,&q,STREET,1);
            assert(a.fixed==b.fixed && a.piers==b.piers &&
                   a.broken==b.broken && a.active==b.active);
            for(int i=0;i<a.count;++i){
                const GhBlock *x=&a.block[i],*y=&b.block[i];
                assert(x->supports==y->supports && x->x==y->x && x->y==y->y &&
                       x->vx==y->vx && x->vy==y->vy && x->rx==y->rx && x->ry==y->ry &&
                       x->w==y->w && x->h==y->h && x->kind==y->kind &&
                       x->material==y->material && x->hp==y->hp &&
                       x->max_hp==y->max_hp && x->phase==y->phase && x->tilt==y->tilt);
            }
            assert(p.shard_mask==q.shard_mask && p.cursor==q.cursor && p.active==q.active);
            for(int i=0;i<GH_SHARDS;++i){
                const GhBody *x=&p.shards[i],*y=&q.shards[i];
                assert(x->x==y->x && x->y==y->y && x->vx==y->vx && x->vy==y->vy &&
                       x->life==y->life && x->material==y->material &&
                       x->size==y->size && x->hp==y->hp && x->angle==y->angle);
            }
            ++ticks;
        }
        ++cases;
    }
    printf("GH_COLLAPSE_SPARSE_PASS structures=%u ticks=%u\n",cases,ticks);
}
/* Chip damage still creates hit effects and leaves the structure intact.
   Compare the skipped load pass against the original reference. */
static void chip_damage_parity(void){
    unsigned cases=0;
    for(int style=0;style<8;++style)for(unsigned seed=0;seed<128;++seed){
        GhCollapse a,b; GhPhysics p={0},q={0};
        gh_collapse_init(&a,CENTER,STREET,style,seed*40503u,9);
        for(int i=0;i<a.count;++i)if(a.block[i].hp>1){
            GhCollapse trial=a;
            b=a;
            memset(&p,0,sizeof p);memset(&q,0,sizeof q);
            int x=a.block[i].x,y=a.block[i].y;
            int hits=gh_collapse_strike_impl(&trial,&p,x,y,0,1,1,0);
            if(!hits||trial.fixed!=a.fixed)continue;
            assert(hits==gh_collapse_strike_impl(&b,&q,x,y,0,1,1,1));
            assert(trial.fixed==b.fixed&&trial.broken==b.broken&&trial.active==b.active);
            for(int j=0;j<trial.count;++j){
                assert(trial.block[j].hp==b.block[j].hp);
                assert(trial.block[j].phase==b.block[j].phase);
                assert(trial.block[j].supports==b.block[j].supports);
            }
            assert(p.shard_mask==q.shard_mask&&p.cursor==q.cursor&&p.active==q.active);
            check_supports(&trial);
            ++cases;
        }
    }
    assert(cases>0);
    printf("GH_CHIP_DAMAGE_PASS cases=%u\n",cases);
}
static void quiet_contact_parity(void){
    unsigned cases=0;
    for(int style=0;style<8;++style)for(unsigned seed=0;seed<32;++seed){
        GhCollapse original,a,b;
        GhPhysics p={0},q={0};
        gh_collapse_init(&original,CENTER,STREET,style,seed*40503u,9);
        gh_collapse_release(&original,0,0,-16);
        for(int vy=-128;vy<=0;vy+=4){
            memcpy(&a,&original,sizeof a);memcpy(&b,&original,sizeof b);
            memset(&p,0,sizeof p);memset(&q,0,sizeof q);
            a.block[0].vy=b.block[0].vy=(int8_t)vy;
            int x=a.block[0].x,y=a.block[0].y+1;
            gh_collapse_contact_impl(&a,&p,&a.block[0],x,y,0);
            gh_collapse_contact_impl(&b,&q,&b.block[0],x,y,1);
            assert(!memcmp(&a,&b,sizeof a)&&!memcmp(&p,&q,sizeof p));
            ++cases;
        }
    }
    printf("GH_QUIET_CONTACT_PASS cases=%u\n",cases);
}
int main(void){
    quiet_contact_parity();
    chip_damage_parity();
    step_parity();
    int cases=0,cascades=0,most=0;
    roof_heap();
    for(int style=0;style<8;++style)for(unsigned n=0;n<1001;++n){
        GhCollapse c;
        GhPhysics p={0};
        gh_collapse_init(&c,CENTER,STREET,style,n*40503u,((int)n)%10);
        assert(c.count>=12 && c.count<=GH_BLOCKS && !c.active && !c.broken);
        assert(!gh_collapse_clear(&c));
        check_supports(&c);
        assert(!gh_collapse_strike(&c,&p,CENTER-120,STREET,24,1,1));
        assert(!p.active && !c.active && !c.broken);
        for(int face=-1;face<=1;face+=2){
            int hits=on_foot(c,face);
            if(hits>most)most=hits;
        }
        int x=CENTER-58+(int)(n%5)*29;
        int y=gh_collapse_top(&c,x,0,STREET);
        assert(y>=36 && y<STREET);
        assert(gh_collapse_top(&c,x,y,y)==y);
        assert(gh_collapse_top(&c,x,y+1,y-1)==999);
        assert(gh_collapse_strike(&c,&p,x,y,18+(int)(n%36),3,1)>0);
        int detached=c.broken;
        assert(detached && c.active && p.shard_mask);
        settle(&c,&p);
        if(c.broken>detached)++cascades;
        ++cases;
    }
    assert(cascades>cases/2);
    printf("GH_COLLAPSE_PASS structures=%d secondary_impacts=%d max_punches=%d\n",
           cases,cascades,most);
    return 0;
}
