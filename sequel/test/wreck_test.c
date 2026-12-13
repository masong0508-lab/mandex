/* Public input replay. No writes through the observer and no calls to
   level setup or collision internals. Link with core/market.c. */
#include "../core/market.h"
#include <stdio.h>
#include <stdlib.h>

static const GhState *s;
static const GhWreck *w;
static int ticks;
static void check(int ok,const char *what,int line){
    if(ok)return;
    fprintf(stderr,"wreck_test.c:%d: %s (tick %d, area %d, run %d, x %d, y %d, "
            "mode %d, done %d/%d, progress %d)\n",line,what,ticks,s->area,
            w->number,s->x,s->y,s->mode,w->done,w->count,w->cleared);
    exit(1);
}
#define CHECK(x) check(!!(x),#x,__LINE__)

static void reset(void){
    gh_init();
    s=gh_state();
    w=&s->wreck;
    CHECK(gh_wreck_entrance(s) && !gh_wreck_progress() && !gh_wreck_number());
}
static void tick(unsigned buttons){
    gh_step(buttons);
    ++ticks;
    CHECK(s->camera>=0 && s->camera+GH_WIDTH<=gh_world_width(s));
    CHECK(s->x>=s->camera && s->x<s->camera+GH_WIDTH && s->y<=GH_GROUND);
    CHECK(!s->story_done && !s->jobs_completed && !s->story_routes_done);
    if(s->area!=GH_WRECK)return;
    CHECK(gh_wreck_number()>=1 && gh_wreck_number()<=GH_WRECK_AREAS);
    CHECK(w->theme>=0 && w->theme<10);
    if(w->selecting)return;
    CHECK(w->count>=2 && w->count<=GH_WRECK_SPANS);
    CHECK(w->load>=0 && w->load<=GH_WRECK_CAP);
    CHECK(w->cart_x>=0 && w->cart_x<=w->gate);
    int done=0,parts=0;
    for(int i=0;i<w->count;++i){
        const GhCollapse *c=&w->span[i];
        done+=!c->fixed;
        parts+=c->broken;
        CHECK(c->broken<=c->count);
    }
    CHECK(w->done==done && w->parts==parts);
    if(done<w->count)CHECK(!w->delivered && s->x<w->gate);
}
static void hold(unsigned key,int count){
    while(count-->0)tick(key);
}
static void tap(unsigned key){
    /* Explicitly enter preserved arcade mode in the marathon suite. */
    if(key==GH_USE&&gh_wreck_entrance(s))key|=GH_JUMP;
    tick(key);
    tick(0);
}
static void browse(void){
    hold(GH_LEFT,16);
    tap(GH_USE);
    CHECK(s->area==GH_WRECK && w->selecting);
}
static void finish_on_foot(void){
    int n=w->number;
    for(int t=0;t<1200;++t){
        int open=w->done==w->count,load=w->load;
        tick(GH_RIGHT|GH_PUNCH);
        CHECK(s->area==GH_WRECK && !w->selecting);
        if(w->number!=n || w->delivered){
            CHECK(open && load>0 && w->load==load);
            if(n==GH_WRECK_AREAS)CHECK(w->delivered && w->number==n);
            else CHECK(w->number==n+1 && w->transfer && s->vx>0);
            return;
        }
    }
    CHECK(0 && "could not reach next arch");
}

/* ARM9 A and ARM7 X can be sampled one or two ticks apart on DS.
   Preserve the explicit shortcut, without making Use generally airborne. */
static void arcade_entry_chord(void){
    for(int gap=0;gap<=2;++gap){
        reset();
        hold(GH_JUMP,gap);
        tick(GH_JUMP|GH_USE);
        CHECK(s->area==GH_WRECK && s->x==GH_WRECK_START && s->grounded);
        hold(GH_JUMP|GH_USE,7);
        hold(0,8);
        CHECK(s->area==GH_WRECK && s->x==GH_WRECK_START && s->grounded);
    }
    reset();
    hold(GH_JUMP,3);
    tick(GH_JUMP|GH_USE);
    CHECK(s->area==GH_MARKET && !s->grounded);
    reset();
    tick(GH_JUMP);
    tick(GH_USE);
    CHECK(s->area==GH_MARKET && !s->grounded);
    reset();
    tick(GH_USE);
    CHECK(s->area==GH_TOWN);
}
static void selector_and_progress(void){
    reset();
    browse();
    CHECK(w->number==1);
    tap(GH_LEFT);CHECK(w->number==1001);
    tap(GH_RIGHT);CHECK(w->number==1);
    tap(GH_JUMP);CHECK(w->number==101 && w->theme==1);
    hold(GH_RIGHT,90);
    CHECK(w->number>120 && w->selecting);
    tap(GH_PUNCH);
    CHECK(gh_wreck_entrance(s));
    /* Free play is open from the start. Finishing a later stretch cannot
       advance the contiguous campaign over an unfinished area. */
    browse();
    tap(GH_RIGHT);
    tap(GH_USE);
    CHECK(w->number==2 && !w->selecting);
    finish_on_foot();
    CHECK(!gh_wreck_progress());
    hold(GH_LEFT,10);
    tap(GH_USE);
    CHECK(gh_wreck_entrance(s) && !gh_wreck_number());
    tap(GH_USE);
    CHECK(w->number==1);
    /* Climbing over intact buildings still leaves the exit shut. */
    for(int i=0;i<400;++i)tick(GH_RIGHT|(s->grounded?GH_JUMP:0));
    CHECK(w->number==1 && !w->done && !w->parts && !gh_wreck_progress());
    CHECK(s->x>w->span[w->count-1].center+75 && s->x<w->gate);

    reset();
    gh_wreck_restore(-1);gh_wreck_restore(1002);
    CHECK(!gh_wreck_progress());
    gh_wreck_restore(498);gh_wreck_restore(7);
    CHECK(gh_wreck_progress()==498);
    tap(GH_USE);
    CHECK(w->number==499);
    gh_wreck_restore(999);
    CHECK(gh_wreck_progress()==498);
    finish_on_foot();
    CHECK(gh_wreck_progress()==499);
    hold(GH_LEFT,10);
    tap(GH_USE);
    CHECK(gh_wreck_entrance(s) && gh_wreck_progress()==499);
    tap(GH_USE);
    CHECK(w->number==500 && !w->parts);
}

/* A full, unsteered first shot should hit the intended structure in
   every layout. Lower charges and manual steering can still miss. */
static void opening_shots(void){
    for(int n=1;n<=GH_WRECK_AREAS;++n){
        reset();
        gh_wreck_restore(n-1);
        tap(GH_USE);
        hold(GH_USE,GH_MAX_CHARGE+2);
        hold(0,100);
        CHECK(s->grounded && w->span[0].broken>0);
    }
}

static void gate_catch(void){
    reset();tap(GH_USE);
    for(int i=0;i<550 && s->x<w->gate-50;++i)tick(GH_RIGHT|GH_PUNCH);
    CHECK(w->done==w->count);
    int load=w->load;
    hold(GH_USE,60);
    CHECK(w->number==2 && gh_wreck_progress()==1 && s->mode==GH_CHARGE);
    CHECK(w->load==load && s->charge==GH_MAX_CHARGE && s->x==w->pad[0]);
    tick(0);
    CHECK(w->flight && s->vy<0);
}
static void launch_and_rush(void){
    int launch_mask=0,dive_hit=0;
    for(int n=1;n<=30;++n){
        reset();
        browse();
        for(int i=1;i<n;++i)tap(GH_RIGHT);
        tap(GH_USE);
        CHECK(w->number==n && gh_wreck_pad(s)==0);
        int rig=w->kind[0];
        hold(GH_USE,GH_MAX_CHARGE+4);
        CHECK(s->mode==GH_CHARGE && s->charge==GH_MAX_CHARGE);
        CHECK(!w->parts && !w->flight);
        tick(0);
        CHECK(s->mode!=GH_CHARGE && (w->flight || w->parts));
        int dived=0;
        for(int t=0;t<100 && !s->grounded;++t){
            unsigned input=0;
            if(rig==GH_FLING && !dived){
                input=GH_RIGHT;
                if(s->x>=w->span[0].center-30 && !w->parts){
                    input|=GH_PUNCH;dived=1;
                }
            }
            tick(input);
        }
        CHECK(s->grounded && !w->flight && w->number==n);
        if(w->parts){
            launch_mask|=1<<rig;
            CHECK(w->load>0 && w->chain>0);
            if(dived)dive_hit=1;
        }
    }
    CHECK(launch_mask==15 && dive_hit);

    reset();
    tap(GH_USE);
    for(int t=0;t<300 && s->x<w->pad[1]-30;++t)tick(GH_RIGHT|GH_PUNCH);
    CHECK(w->done==1 && gh_wreck_pad(s)<0 && w->load>=GH_WRECK_FUEL);
    int load=w->load,parts=w->parts;
    tick(GH_RIGHT|GH_USE);
    CHECK(w->boost && w->load==load-GH_WRECK_FUEL);
    hold(GH_RIGHT,32);
    CHECK(!w->boost && w->parts>parts);
}

/* Fingerprint only physical geometry and launch hardware. Exclude all
   area IDs, names, theme labels, seeds, counters and decorative colours. */
static uint64_t mix(uint64_t h,uint32_t v){
    return (h^v)*UINT64_C(1099511628211);
}
static uint64_t layout(void){
    uint64_t h=mix(UINT64_C(14695981039346656037),w->gate);
    CHECK(w->gate+GH_WIDTH-GH_WRECK_ARCH==w->width);
    for(int i=0;i<w->count;++i){
        const GhCollapse *c=&w->span[i];
        CHECK(c->count>=12 && c->count<=GH_BLOCKS);
        CHECK(c->style<6 && w->kind[i]>=0 && w->kind[i]<=GH_FABLED);
        CHECK(w->pad[i]<c->center-75 && c->center+75<w->gate);
        if(i)CHECK(w->pad[i]>w->span[i-1].center+75);
        h=mix(mix(mix(h,w->pad[i]),w->kind[i]),c->style);
        for(int j=0;j<c->count;++j){
            const GhBlock *b=&c->block[j];
            CHECK(b->phase==GH_FIXED && b->hp);
            CHECK(b->x-b->w/2>w->pad[i] && b->x+b->w/2<w->gate);
            CHECK(b->y-b->h/2>=36 && b->y+b->h/2<=GH_GROUND);
            h=mix(mix(mix(mix(h,b->x),b->y),b->w),b->h);
            h=mix(mix(h,b->kind),b->supports);
        }
    }
    return h;
}
static void winch(void){
    reset();
    tap(GH_USE);
    hold(GH_RIGHT,8); /* Clear the launch pad, still outside punch range. */
    int x=s->x;
    tick(GH_PUNCH|GH_USE);
    CHECK(w->tension==1 && s->x==x && !w->boost);
    tick(0);
    CHECK(!w->tension && !w->parts);
    tick(GH_PUNCH|GH_USE);
    hold(GH_USE,GH_WINCH_PULL-1);
    const GhBlock *b=&w->span[w->hook_span].block[w->hook_block];
    int pulled=w->parts;
    CHECK(pulled>0 && b->phase==GH_HELD && !w->boost);
    hold(GH_USE|GH_LEFT,40);
    CHECK(b->x<x && b->phase==GH_HELD && s->x==x && w->parts==pulled);
    tick(GH_RIGHT);
    CHECK(b->phase==GH_TUMBLE && b->vx>0 && !w->tension && w->parts==pulled);
    hold(0,50);
    CHECK(w->parts>pulled && !gh_wreck_progress());
    finish_on_foot();
    CHECK(w->number==2 && !w->tension && w->cleared==1);
}
static void salvage_rubble(void){
    reset();tap(GH_USE);hold(GH_RIGHT,8);
    tick(GH_PUNCH|GH_USE);hold(GH_USE,40);hold(0,110);
    CHECK(w->done==1 && w->parts>0 && !w->span[0].active);
    int parts=w->parts,load=w->load;
    tick(GH_USE|GH_PUNCH);
    const GhBlock *b=&w->span[w->hook_span].block[w->hook_block];
    CHECK(w->tension && b->phase==GH_RUBBLE);
    tick(0);
    CHECK(!w->tension && b->phase==GH_RUBBLE);
    tick(GH_USE|GH_PUNCH);hold(GH_USE,40);
    CHECK(b->phase==GH_HELD && !b->supports && !w->boost);
    tick(GH_USE|GH_JUMP);tick(0);
    CHECK(b->phase==GH_TUMBLE && b->vy<0);
    hold(0,90);
    CHECK(b->phase==GH_RUBBLE && !w->span[0].active);
    CHECK(w->parts==parts && w->load==load && w->done==1 && !w->cleared);
}
static void throw_guide(void){
    for(int high=0;high<=1;++high){
        reset();tap(GH_USE);hold(GH_RIGHT,8);
        tick(GH_USE|GH_PUNCH);
        hold(GH_USE,40);
        const GhCollapse *c=&w->span[w->hook_span];
        const GhBlock *b=&c->block[w->hook_block];
        CHECK(b->phase==GH_HELD && !w->lob);
        hold(GH_JUMP|GH_USE,7);
        CHECK(w->lob && s->grounded);
        tick(GH_USE);
        if(!high)tick(GH_USE|GH_JUMP);
        tick(GH_USE);
        CHECK(w->lob==high);
        GhBlock preview=*b;
        gh_wreck_throw(&preview,s->x,s->y,1,high);
        int hit=0,low_y=s->y,parts=w->parts;
        for(int i=0;i<40 && !hit;++i){
            hit=gh_wreck_throw_step(c,&preview,GH_GROUND);
            tick(0);
            if(!hit){
                CHECK(b->x==preview.x && b->y==preview.y && w->parts==parts);
                if(b->y<low_y)low_y=b->y;
            }
        }
        CHECK(hit && !w->lob && !w->tension && s->grounded);
        CHECK((low_y<GH_GROUND-35)==high);
        if(hit>0)CHECK(w->parts>parts || b->vx<=0 || b->vy<0);
        else CHECK(b->phase==GH_RUBBLE || b->vy<0);
        CHECK(!gh_wreck_progress());
    }
}
int main(void){
    winch();
    salvage_rubble();
    throw_guide();
    CHECK(GH_WRECK_AREAS==1001);
    arcade_entry_chord();
    selector_and_progress();
    launch_and_rush();
    opening_shots();
    gate_catch();
    reset();
    tap(GH_USE);
    static uint64_t seen[GH_WRECK_AREAS];
    int rare=0,buildings=0,blocks=0,styles=0;
    for(int n=1;n<=GH_WRECK_AREAS;++n){
        CHECK(w->number==n && !w->delivered && !w->parts && !w->done);
        CHECK(w->cleared==n-1 && w->theme==(n==1001?9:(n-1)/100));
        uint64_t hash=layout();
        for(int j=0;j<n-1;++j)CHECK(seen[j]!=hash);
        seen[n-1]=hash;
        int slings=0;
        for(int i=0;i<w->count;++i){
            slings+=w->kind[i]==GH_FABLED;
            blocks+=w->span[i].count;
            styles|=1<<w->span[i].style;
        }
        CHECK(slings<=1);
        rare+=slings;
        buildings+=w->count;
        finish_on_foot();
        CHECK(gh_wreck_progress()==n);
    }
    CHECK(rare==34 && styles==63 && w->delivered);
    tap(GH_USE);
    CHECK(gh_wreck_entrance(s) && gh_wreck_progress()==1001);
    printf("GH_WRECK_PASS layouts=%d buildings=%d blocks=%d slings=%d ticks=%d\n",
           GH_WRECK_AREAS,buildings,blocks,rare,ticks);
    return 0;
}
