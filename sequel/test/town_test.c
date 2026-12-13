/* Public input tests for the connected district network. No writes
   through the game-state observer. The old marathon has its own suite. */
#include "../core/market.h"
#include <assert.h>
#include <stdio.h>
static const GhState *s;
static void tap(unsigned b){gh_step(b);gh_step(0);}
static void walk(int x){
    for(int n=0;n<600&&gh_phys_abs(s->x-x)>3;++n)gh_step(s->x<x?GH_RIGHT:GH_LEFT);
    gh_step(0);assert(gh_phys_abs(s->x-x)<=3);
}
static int bonus_rigs,original_rigs,bonus_launches;
static int bonus_batches[5];
static int first_batch_ticks,first_batch_min=9999999,first_batch_max,first_batch_count;
static void check_rigs(void){
    const GhWreck *w=&s->wreck;
    int actual=0,slot=gh_wreck_property_sling(w->number,w->count);
    for(int i=0;i<w->count;++i){
        if(w->kind[i]!=GH_FABLED)continue;
        ++actual;
        assert(i==slot||(!i&&gh_wreck_rare(w->number)));
        assert(w->span[i].center-w->pad[i]>=142);
    }
    assert(actual==(slot>=0||gh_wreck_rare(w->number)));
    if(slot>=0){++bonus_rigs;++bonus_batches[(w->number-1)/250];}
    else if(actual)++original_rigs;
    /* Play the extra launcher in the first 250 addresses using public
       input only; no skip, teleport, direct damage or award hooks. */
    if(slot>=0 && w->number<=250){
        for(int tick=0;tick<1400&&gh_wreck_pad(s)!=slot;++tick){
            assert(s->area==GH_WRECK);
            gh_step((s->x>w->pad[slot]?GH_LEFT:GH_RIGHT)|GH_PUNCH);
        }
        assert(gh_wreck_pad(s)==slot);
        gh_step(0);
        int before=w->span[slot].broken;
        assert(!before);
        for(int tick=0;tick<GH_MAX_CHARGE+2;++tick)gh_step(GH_USE);
        assert(s->mode==GH_CHARGE&&w->loaded==slot&&s->charge==GH_MAX_CHARGE);
        gh_step(0);
        for(int tick=0;tick<120&&!s->grounded;++tick)gh_step(0);
        if(s->area!=GH_WRECK||!s->grounded||w->span[slot].broken<=before)
            fprintf(stderr,"Extra sling %d slot %d: x=%d y=%d landed=%d broken=%d before=%d\n",w->number,slot,s->x,s->y,s->grounded,w->span[slot].broken,before);
        assert(s->area==GH_WRECK&&s->grounded&&w->span[slot].broken>before);
        ++bonus_launches;
    }
}
static void clear_property(void){
    assert(s->area==GH_WRECK&&s->town.active);
    int n=s->wreck.number,total=s->town.total,sections=s->wreck.sections,last=0;
    int elapsed=s->wreck.prior_ticks+s->wreck.active_ticks;
    assert(sections==gh_property_sections(s->town.route));
    for(int i=0;i<12000&&s->area==GH_WRECK;++i){
        const GhWreck *w=&s->wreck;int target=w->gate;
        assert(w->number==n&&w->sections==sections&&s->town.total==total);
        assert(w->section>=last&&w->section<=last+1);
        if(w->section){
            assert(w->count==4);
            for(int j=0;j<w->count;j++)assert(w->span[j].open_frame);
        }
        last=w->section;
        elapsed=w->prior_ticks+w->active_ticks+1;
        if(w->done==w->count&&w->permit_taken<w->permit_required)
            for(int j=0;j<w->permit_required;++j)if(w->guard_phase[j]!=2){target=w->guard_x[j];break;}
        gh_step((s->x>target?GH_LEFT:GH_RIGHT)|GH_PUNCH);
    }
    gh_step(0);
    if(s->area!=GH_TOWN)fprintf(stderr,"Property %d stuck at x=%d y=%d, structures %d/%d, permits %d/%d\n",s->wreck.number,s->x,s->y,s->wreck.done,s->wreck.count,s->wreck.permit_taken,s->wreck.permit_required);
    assert(s->area==GH_TOWN&&last==sections-1);
    if(n<=250){
        first_batch_ticks+=elapsed;++first_batch_count;
        if(elapsed<first_batch_min)first_batch_min=elapsed;
        if(elapsed>first_batch_max)first_batch_max=elapsed;
    }
}
int main(void){
    GhTown catalog={0};
    for(int n=1;n<=1001;++n){
        int r=gh_town_route(n);assert(gh_town_valid(r));assert(gh_town_next(&catalog,r)==n);
        assert(gh_town_address(n)==catalog.progress[r]+1);
        assert(gh_town_credit(&catalog,r,n));assert(!gh_town_credit(&catalog,r,n));
    }
    assert(catalog.total==1001);
    for(int r=0;r<50;r++)for(int a=0;a<gh_town_count(r);a++){
        const GhPropertyPlan *p=gh_town_plan(r,a);assert(p->name[0]&&p->permit>=1&&p->permit<=2);
        for(int i=0;i<4;i++)assert(gh_town_style(r,gh_town_first(r)+a,i)<=7);
    }
    gh_init();s=gh_state();tap(GH_USE);assert(s->area==GH_TOWN);
    walk(GH_TOWN_EAST);tap(GH_USE);assert(s->town.district==0);
    int properties=0;
    static const int order[]={2,0,4,1,3};
    for(int d=0;d<10;++d){
        assert(s->town.district==d);
        for(int j=0;j<5;++j){
            int i=order[j],route=d*5+i;
            walk(gh_town_door_x(route));tap(GH_USE);
            assert(s->area==GH_WRECK&&s->town.route==route&&s->wreck.number==gh_town_first(route));
            if(!i&&!gh_wreck_rare(s->wreck.number))assert(s->wreck.span[0].style>=6);
            check_rigs();
            clear_property();++properties;
            assert(gh_town_progress(route)==1&&gh_town_total()==properties);
            assert(s->x==gh_town_door_x(route)&&!gh_wreck_progress());
        }
        if(d<9){walk(GH_TOWN_EAST);tap(GH_USE);}
    }
    walk(GH_TOWN_WEST);tap(GH_USE);assert(s->town.district==8);
    walk(gh_town_door_x(40));tap(GH_JUMP|GH_USE);assert(s->wreck.number==801);
    clear_property();assert(gh_town_total()==50&&gh_town_progress(40)==1);
    walk(GH_TOWN_EXIT);tap(GH_USE);assert(s->area==GH_MARKET);
    /* Exercise every remaining property through its actual street door,
       continuing from the first 50 nonsequential jobs. */
    tap(GH_USE);assert(s->area==GH_TOWN);
    while(s->town.district>0){walk(GH_TOWN_WEST);tap(GH_USE);}
    for(int d=0;d<10;++d){
        for(int i=0;i<5;++i){
            int r=d*5+i;walk(gh_town_door_x(r));
            for(int a=1;a<gh_town_count(r);++a){
                tap(GH_USE);
                assert(s->area==GH_WRECK&&s->wreck.number==gh_town_first(r)+a);
                check_rigs();
                clear_property();++properties;
                assert(gh_town_progress(r)==a+1);
            }
        }
        if(d<9){walk(GH_TOWN_EAST);tap(GH_USE);}
    }
    assert(properties==1001&&gh_town_total()==1001&&!gh_wreck_progress());
    assert(bonus_rigs==193&&original_rigs==34&&bonus_launches==48);
    assert(bonus_batches[0]==48&&bonus_batches[1]==48&&bonus_batches[2]==49&&bonus_batches[3]==48&&bonus_batches[4]==0);
    printf("GH_PROPERTY_SLINGS_PASS original=%d additional=%d total=%d launches=%d\n",original_rigs,bonus_rigs,original_rigs+bonus_rigs,bonus_launches);
    assert(first_batch_count==250);
    printf("GH_PROPERTY_BATCH first=%d frames=%d min=%d max=%d\n",first_batch_count,first_batch_ticks,first_batch_min,first_batch_max);
    gh_init();
    for(int i=0;i<50;++i)gh_town_restore(i,20);
    assert(gh_town_total()==1000);
    gh_town_restore(49,21);assert(gh_town_total()==1001);
    gh_init();gh_town_restore(49,21);assert(gh_town_total()==20);
    printf("GH_TOWN_PASS addresses=1001 streets=50 playable_properties=%d duplicate_credit=0\n",properties);
    return 0;
}
