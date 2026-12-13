#include "../core/market.h"
#include "../core/profile_leg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const GhState *actor;

static void require(int passed, const char *condition, int line)
{
    if (!passed) {
        fprintf(stderr, "market_test.c:%d: %s (area %d, x %d, y %d, mode %d, tick %d)\n",
                line, condition, actor->area, actor->x, actor->y, actor->mode, actor->frame);
        exit(1);
    }
}

#define CHECK(condition) require(!!(condition), #condition, __LINE__)

static void hold(unsigned buttons, int ticks)
{
    while (ticks-- > 0) {
        int world_width;
        gh_step(buttons);
        world_width = gh_world_width(actor);
        CHECK(actor->camera >= 0 && actor->camera + GH_WIDTH <= world_width);
        CHECK(actor->x >= actor->camera && actor->x < actor->camera + GH_WIDTH);
        CHECK(actor->y <= GH_GROUND);
    }
}

static void tap(unsigned button)
{
    hold(0, 1);
    hold(button, 1);
    hold(0, 1);
}

static void walk_to(int x)
{
    int timeout = 1400;
    while (abs(actor->x - x) > 1 && timeout-- > 0)
        hold(actor->x < x ? GH_RIGHT : GH_LEFT, 1);
    CHECK(abs(actor->x - x) <= 1);
    hold(0, 1);
}

static void hit_barrier(int x, const int *hits)
{
    int n;
    walk_to(x - 20);
    hold(GH_RIGHT, 40);
    CHECK(actor->x < x && *hits == 0);
    for (n = 1; n <= GH_WALL_HITS; ++n) {
        hold(GH_PUNCH, 1);
        CHECK(*hits == n && actor->punch_ticks > 0);
        hold(GH_PUNCH, 25);
        CHECK(*hits == n);
        hold(0, 1);
        if (n < GH_WALL_HITS) {
            hold(GH_RIGHT, 12);
            CHECK(actor->x < x);
        }
    }
}

static void climb_from_street(void)
{
    walk_to(GH_LADDER);
    hold(GH_USE, 4);
    CHECK(actor->mode == GH_CLIMB);
    CHECK(actor->y < GH_GROUND && actor->y > GH_ROOF);
    hold(GH_USE, 60);
    CHECK(actor->grounded && actor->mode == GH_WALK && actor->y == GH_ROOF);
    hold(0, 1);
}

static void enter_bath(void)
{
    walk_to(GH_BATH_DOOR);
    hold(GH_USE, 90);
    CHECK(actor->area == GH_BATH && abs(actor->x - GH_BATH_EXIT) <= 2);
    CHECK(actor->grounded);
    hold(0, 1);
}

static void profile_geometry(void)
{
    unsigned count=0;
    for(int side=-5;side<=3;side+=8)
    for(int delta=-2;delta<=2;delta++)
    for(int bob=0;bob<=1;bob++)
    for(int lift=0;lift<=1;lift++){
        int hip=side+(side>0?1:2), knee=side+delta+2, ankle=side+2*delta+2;
        int top=-13+bob, mid=-7, bot=-3-lift;
        GhLegSpan prev=gh_leg_span(hip,knee,ankle,top,mid,bot,top);
        CHECK(prev.width==7 && prev.left+prev.width/2==hip);
        for(int row=top+1;row<=bot;row++){
            GhLegSpan s=gh_leg_span(hip,knee,ankle,top,mid,bot,row);
            CHECK(s.width>=4 && s.width<=prev.width);
            CHECK(s.left<prev.left+prev.width && prev.left<s.left+s.width);
            if(row==mid) CHECK(s.left+s.width/2==knee && s.width==5);
            if(row==bot) CHECK(s.left+s.width/2==ankle && s.width==4);
            prev=s; count++;
        }
    }
    CHECK(count==360);
}

static void market_stride(void)
{
    CHECK(actor->walk_distance == 0);
    hold(0, 97);
    CHECK(actor->walk_distance == 0);
    hold(GH_RIGHT, 4);
    CHECK(actor->walk_distance == 8);
    hold(GH_RIGHT, 16);
    CHECK(actor->walk_distance == 0);
    hold(GH_LEFT, 5);
    CHECK(actor->walk_distance == 10);
    hold(0, 1);
    CHECK(actor->walk_distance == 0);
    hold(GH_RIGHT, 3);
    CHECK(actor->walk_distance == 6);
    hold(GH_RIGHT | GH_JUMP, 1);
    CHECK(!actor->grounded && actor->walk_distance == 0);
    hold(0, 70);
    CHECK(actor->grounded && actor->walk_distance == 0);
    walk_to(GH_SHUTTER - 20);
    hold(GH_RIGHT, 40);
    CHECK(actor->x < GH_SHUTTER && actor->vx == 0 && actor->walk_distance == 0);
    tap(GH_RESTART);
    CHECK(actor->walk_distance == 0 && actor->x == 32);
    enter_bath();
    hold(GH_RIGHT,4);
    CHECK(actor->walk_distance==8);
    hold(0,1);
    CHECK(actor->walk_distance==0);
}

static void forgiving_jumps(void)
{
    /* One early press near landing buffers a new jump, not an air jump. */
    hold(GH_JUMP,1);
    CHECK(!actor->grounded);
    hold(0,3);
    hold(GH_JUMP,1);
    CHECK(actor->vy>-6 && !actor->grounded);
    hold(GH_JUMP,60);
    CHECK(actor->grounded && actor->jump_buffer==0);
    hold(0,1);
    hold(GH_JUMP,1);
    int timeout=60;
    while((actor->vy<=0 || actor->y<GH_GROUND-12) && timeout-->0) hold(0,1);
    CHECK(timeout>0 && !actor->grounded && actor->vy>0);
    hold(GH_JUMP,1);
    CHECK(actor->jump_buffer>0 || actor->grounded);
    hold(0,5);
    CHECK(!actor->grounded && actor->vy<0);
    hold(0,70);
    CHECK(actor->grounded && !actor->jump_buffer && !actor->ledge_grace);

    hit_barrier(GH_SHUTTER,&actor->shutter_hits);
    climb_from_street();
    walk_to(491);
    hold(GH_RIGHT,2);
    CHECK(!actor->grounded && actor->ledge_grace>0);
    hold(GH_RIGHT|GH_JUMP,1);
    CHECK(actor->vy<0 && !actor->ledge_grace && !actor->jump_buffer);
    hold(GH_RIGHT|GH_JUMP,2);
    CHECK(actor->vy>-6);
    hold(0,90);
    CHECK(actor->grounded);
    tap(GH_RESTART);
    CHECK(!actor->jump_buffer && !actor->ledge_grace);
}

static void stalls(void)
{
    const char *first;
    const char *second;
    CHECK(actor->area == GH_MARKET && actor->grounded && actor->y == GH_GROUND);
    CHECK(actor->visits == 0 && !actor->won);
    walk_to(GH_STALL_C);
    tap(GH_USE);
    first = actor->message;
    CHECK(actor->visits == 4 && first && *first && actor->message_ticks > 0);
    walk_to(GH_STALL_A);
    tap(GH_USE);
    second = actor->message;
    CHECK(actor->visits == 5 && second && strcmp(first, second) != 0);
    walk_to(GH_STALL_B);
    tap(GH_USE);
    CHECK(actor->visits == 7 && actor->message && strcmp(second, actor->message) != 0);
    walk_to(GH_STALL_C);
    tap(GH_USE);
    CHECK(actor->visits == 7);
    hold(GH_LEFT, 400);
    CHECK(actor->x < GH_STALL_A && actor->camera == 0);
}

static void edge_inputs(void)
{
    walk_to(GH_STALL_A);
    hold(GH_USE, 1);
    hold(GH_USE | GH_RIGHT, 45);
    CHECK(actor->visits == 1);
    hold(0, 1);
    tap(GH_USE);
    CHECK(actor->visits == 3);
    hold(GH_JUMP | GH_RIGHT, 4);
    CHECK(actor->mode == GH_AIR && actor->vx > 0 && actor->vy < 0);
    hold(GH_JUMP | GH_LEFT, 3);
    CHECK(actor->mode == GH_AIR && actor->vx < 0);
    hold(GH_JUMP, 60);
    CHECK(actor->grounded);
    hold(GH_JUMP, 6);
    CHECK(actor->grounded);
}

static void shutter_and_roof(void)
{
    tap(GH_PUNCH);
    CHECK(actor->shutter_hits == 0);
    walk_to(GH_SHUTTER - 20);
    hold(GH_RIGHT | GH_JUMP, 100);
    CHECK(actor->x < GH_SHUTTER && actor->y == GH_GROUND);
    hold(GH_LEFT, 1);
    tap(GH_PUNCH);
    CHECK(actor->shutter_hits == 0);
    hit_barrier(GH_SHUTTER, &actor->shutter_hits);
    walk_to(GH_POT);
    tap(GH_USE);
    CHECK(!actor->won);
    climb_from_street();
    tap(GH_USE);
    hold(0, 40);
    CHECK(actor->y == GH_GROUND && actor->grounded);
    climb_from_street();
    walk_to(GH_SLING);
    CHECK(actor->camera <= GH_SLING && actor->camera + GH_WIDTH > GH_LANDING);
    walk_to(GH_SLING + 17);
    hold(GH_JUMP | GH_RIGHT, 70);
    CHECK(actor->x > GH_LANDING && actor->y == GH_GROUND);
    CHECK(!actor->won);
}

static void sling_preview(void)
{
    /* Compare every displayed pull to a real unsteered release using
       ordinary inputs, rather than testing a second copied formula. */
    for(int charge=1;charge<=GH_MAX_CHARGE;++charge) {
        gh_init();
        hit_barrier(GH_SHUTTER,&actor->shutter_hits);
        climb_from_street();
        walk_to(GH_SLING);
        hold(GH_USE,charge);
        CHECK(actor->mode==GH_CHARGE && actor->charge==charge);
        GhSlingTrace trace;
        gh_sling_trace(charge,&trace);
        CHECK(trace.count>0 && trace.count<=GH_TRACE_MAX);
        int ticks=0;
        do {hold(0,1);++ticks;} while(!actor->grounded && ticks<64);
        CHECK(actor->grounded && ticks==trace.ticks);
        CHECK(actor->x==trace.x[trace.count-1] && actor->y==trace.y[trace.count-1]);
        CHECK(trace.roof==(actor->y==GH_ROOF));
        if(charge==1)CHECK(!trace.roof);
        if(charge==GH_MAX_CHARGE)CHECK(trace.roof && actor->x>=GH_LANDING);
    }
}

static void barrier_feedback(void)
{
    tap(GH_PUNCH);
    CHECK(!actor->impact_ticks);
    walk_to(GH_SHUTTER-20);
    hold(GH_LEFT,1);
    tap(GH_PUNCH);
    CHECK(!actor->impact_ticks && !actor->shutter_hits);
    hold(GH_RIGHT,12);
    hold(0,1);
    for(int n=1;n<=GH_WALL_HITS;++n) {
        hold(GH_PUNCH,1);
        CHECK(actor->shutter_hits==n && actor->impact_ticks==GH_IMPACT_TICKS);
        CHECK(actor->impact_face==1 && actor->impact_y==GH_GROUND-22);
        CHECK(actor->impact_break==(n==GH_WALL_HITS));
        hold(0,GH_IMPACT_TICKS);
        CHECK(!actor->impact_ticks);
    }
    tap(GH_PUNCH);
    CHECK(!actor->impact_ticks && actor->shutter_hits==GH_WALL_HITS);
    enter_bath();
    hit_barrier(GH_BRICKS,&actor->brick_hits);
    CHECK(!actor->impact_ticks);
    tap(GH_RESTART);
    CHECK(!actor->impact_ticks && !actor->impact_break);
}

static void physical_wreckage(void)
{
    GhPhysics p={0};
    CHECK(sizeof p<=560);
    gh_phys_prop(&p,100,GH_GROUND,GH_MAT_WOOD);
    gh_phys_prop(&p,116,GH_GROUND,GH_MAT_METAL);
    CHECK(!gh_phys_punch_prop(&p,80,GH_GROUND,-1));
    CHECK(gh_phys_punch_prop(&p,80,GH_GROUND,1));
    CHECK(p.props[0].hp==1 && p.props[0].vx>0);
    int moved=0,transfer=0;
    for(int i=0;i<20;++i){
        gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
        moved|=p.props[0].x!=100*GH_PHYS_Q;
        transfer|=p.props[1].hp<2 || p.props[1].vx!=0;
    }
    CHECK(moved && transfer);
    for(int i=0;i<300;++i)gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
    CHECK(!p.active);
    for(int i=0;i<GH_SHARDS;++i)CHECK(!p.shards[i].life);
    for(int i=0;i<GH_POSE_JOINTS;++i)CHECK(!p.pose[i] && !p.pose_v[i]);
    gh_phys_clear(&p);
    for(int i=0;i<50;++i)gh_phys_burst(&p,100,120,1,GH_MAT_BRICK,1);
    for(int i=0;i<GH_SHARDS;++i)CHECK(p.shards[i].life);
    for(int i=0;i<260;++i){
        gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
        for(int j=0;j<GH_SHARDS;++j)if(p.shards[j].life){
            CHECK(p.shards[j].x>=0 && p.shards[j].x<GH_MARKET_WIDTH*GH_PHYS_Q);
            CHECK(p.shards[j].y<=GH_GROUND*GH_PHYS_Q);
        }
    }
    CHECK(!p.active && !p.shard_mask);
    /* Roof contacts and material-dependent restitution. */
    GhBody wood={.x=100*GH_PHYS_Q,.y=88*GH_PHYS_Q,.vy=48,.size=2,.material=GH_MAT_WOOD};
    GhBody metal=wood;metal.material=GH_MAT_METAL;
    for(int i=0;i<2;++i){
        gh_phys_integrate(&wood,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,80,120,-1);
        gh_phys_integrate(&metal,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,80,120,-1);
    }
    CHECK(wood.y== (GH_ROOF-2)*GH_PHYS_Q && metal.y==wood.y);
    CHECK(metal.vy<wood.vy && wood.vy<0);
    gh_phys_clear(&p);
    gh_phys_prop(&p,100,GH_GROUND,GH_MAT_GLASS);
    CHECK(!gh_phys_stomp_prop(&p,100,GH_GROUND,1,7) && p.props[0].hp==2);
    p.props[0].y=(GH_GROUND-30)*GH_PHYS_Q;
    CHECK(!gh_phys_stomp_prop(&p,100,GH_GROUND,1,9) && p.props[0].hp==2);
    p.props[0].y=(GH_GROUND-5)*GH_PHYS_Q;
    CHECK(gh_phys_stomp_prop(&p,100,GH_GROUND,1,9) && !p.props[0].hp && p.active);
    walk_to(GH_SHUTTER-20);
    hold(GH_RIGHT,3);tap(GH_PUNCH);
    CHECK(actor->physics.active && actor->shutter_hits==1);
    hold(0,GH_IMPACT_TICKS+10);
    CHECK(!actor->impact_ticks && actor->physics.active);
    tap(GH_RESTART);
    CHECK(!actor->physics.active && !actor->physics.prop_count);
}
static void active_ragdoll(void)
{
    CHECK(sizeof(GhRagdoll)<=112);
    for(int i=1;i<GH_R_COUNT;++i){
        int parent=gh_r_parent[i];
        CHECK(gh_r_rest_pixels[i]==gh_r_norm(gh_r_target[i][0]-gh_r_target[parent][0],
            gh_r_target[i][1]-gh_r_target[parent][1]));
    }
    for(int ix=-32;ix<=32;ix+=8)for(int iy=-24;iy<=24;iy+=8){
        GhRagdoll r={0};
        gh_r_hit(&r,ix,iy);
        CHECK(r.ticks==GH_R_TICKS && r.cooldown>0);
        GhRagdoll baseline=r;
        for(int k=0;k<GH_R_TICKS;++k){
            gh_r_tick(&r,k%3-1,k%5-2,k<12?20:0);
            gh_r_tick_impl(&baseline,k%3-1,k%5-2,k<12?20:0,1);
            CHECK(!memcmp(&r,&baseline,sizeof r));
            CHECK(r.j[GH_R_HIP].x==0 && r.j[GH_R_HIP].y==-12*GH_PHYS_Q);
            for(int i=1;i<GH_R_COUNT;++i){
                CHECK(gh_phys_abs(r.j[i].x)<=24*GH_PHYS_Q);
                CHECK(r.j[i].y>=-49*GH_PHYS_Q);
                CHECK(r.j[i].y<=(k<12?20:0)*GH_PHYS_Q-2*GH_PHYS_Q);
                int parent=gh_r_parent[i];
                int len=gh_r_norm(r.j[i].x-r.j[parent].x,r.j[i].y-r.j[parent].y);
                int rest=gh_r_norm(gh_r_target[i][0]-gh_r_target[parent][0],
                    gh_r_target[i][1]-gh_r_target[parent][1])*GH_PHYS_Q;
                CHECK(gh_phys_abs(len-rest)<=8*GH_PHYS_Q);
            }
        }
        CHECK(!r.ticks && !r.cooldown);
        for(int i=0;i<GH_R_COUNT;++i)
            CHECK(r.j[i].x==gh_r_target[i][0]*GH_PHYS_Q &&
                  r.j[i].y==gh_r_target[i][1]*GH_PHYS_Q);
    }
    /* Repeated shocks during active recovery and changing floor height. */
    unsigned checked=0;
    for(int seed=0;seed<64;++seed){
        GhRagdoll a={0},b={0};
        for(int k=0;k<144;++k){
            if(k%17==0){
                int x=(seed*13+k*7)%65-32,y=(seed*5+k*3)%49-24;
                gh_r_hit(&a,x,y);gh_r_hit(&b,x,y);
            }
            int dx=k%13-6,dy=(seed+k)%25-12,floor=(seed*3+k)%81;
            gh_r_tick(&a,dx,dy,floor);gh_r_tick_impl(&b,dx,dy,floor,1);
            CHECK(!memcmp(&a,&b,sizeof a));++checked;
        }
    }
    printf("RAGDOLL_FASTPATH_PASS %u repeated-impact ticks with identical state\n",checked);
    GhRagdoll r={0};GhPhysics p={0};
    gh_phys_prop(&p,100,GH_GROUND,GH_MAT_WOOD);
    CHECK(!gh_r_cargo_contact(&r,&p,109,GH_GROUND));
    p.props[0].vx=-48;
    CHECK(!gh_r_cargo_contact(&r,&p,109,GH_GROUND));
    p.props[0].vx=48;
    CHECK(!gh_r_cargo_contact(&r,&p,109,GH_ROOF));
    CHECK(gh_r_cargo_contact(&r,&p,109,GH_GROUND));
    CHECK(p.props[0].vx<0 && r.ticks==GH_R_TICKS);
    CHECK(!gh_r_cargo_contact(&r,&p,109,GH_GROUND));
    gh_r_reset(&r);
    gh_phys_frame(&p,200,GH_GROUND,GH_MAT_METAL);
    p.frame.phase=GH_FRAME_FALLING;p.frame.vy=48;
    p.frame.y=(GH_GROUND-28)*GH_PHYS_Q;
    CHECK(!gh_r_beam_contact(&r,&p.frame,240,GH_GROUND));
    CHECK(gh_r_beam_contact(&r,&p.frame,200,GH_GROUND));
    gh_r_reset(&r);CHECK(!r.ticks && !r.cooldown);
}
static void shard_fast_path(void)
{
    uint32_t seed=0x713b52u;
    for(int k=0;k<4096;++k){
        seed=seed*1664525u+1013904223u;
        uint32_t mask=seed&((1u<<GH_SHARDS)-1u);
        if(k==0)mask=0;
        if(k==1)mask=(1u<<GH_SHARDS)-1u;
        for(unsigned cursor=0;cursor<GH_SHARDS;++cursor){
            unsigned old=cursor;
            for(unsigned j=0;j<GH_SHARDS;++j){
                unsigned q=(cursor+j)%GH_SHARDS;
                if(!(mask&(1u<<q))){old=q;break;}
            }
            CHECK(gh_phys_slot(mask,cursor)==old);
        }
    }
    GhPhysics p={0};
    for(int k=0;k<400;++k){
        if(k%7==0)gh_phys_burst(&p,100,120,1,k%4,1);
        gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
        uint32_t mask=0;
        for(unsigned i=0;i<GH_SHARDS;++i)if(p.shards[i].life)mask|=1u<<i;
        CHECK(mask==p.shard_mask);
    }
}
static void support_collapse(void)
{
    GhPhysics p={0};
    /* Exhaust all bounded initial joint states, both signs. */
    for(int x=-64;x<=64;++x)for(int v=-64;v<=64;++v){
        gh_phys_clear(&p);p.pose[0]=(int16_t)x;p.pose_v[0]=(int16_t)v;p.active=1;
        for(int k=0;k<100 && p.active;++k)
            gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(!p.active && !p.pose[0] && !p.pose_v[0]);
    }
    gh_phys_clear(&p);gh_phys_prop(&p,200,GH_GROUND,GH_MAT_WOOD);
    p.props[0].y=100*GH_PHYS_Q;p.active=1;
    gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
    CHECK(p.active && p.props[0].vy>0);
    for(int side=0;side<2;++side){
        gh_phys_clear(&p);gh_phys_frame(&p,300,GH_GROUND,GH_MAT_WOOD);
        gh_phys_prop(&p,300,GH_GROUND,GH_MAT_METAL);
        int sx=300+(side?18:-18),face=side?-1:1,px=sx-face*20;
        CHECK(!gh_phys_punch_frame(&p,px,GH_ROOF,GH_GROUND,face));
        CHECK(!gh_phys_punch_frame(&p,px,GH_GROUND,GH_GROUND,-face));
        CHECK(gh_phys_punch_frame(&p,px,GH_GROUND,GH_GROUND,face));
        CHECK(p.frame.phase==GH_FRAME_STANDING && p.frame.hp[side]==1);
        for(int k=0;k<30;++k)gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(p.frame.phase==GH_FRAME_STANDING);
        CHECK(gh_phys_punch_frame(&p,px,GH_GROUND,GH_GROUND,face));
        CHECK(p.frame.phase==GH_FRAME_TIPPING && !p.frame.hp[side]);
        for(int k=0;k<100;++k)gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(p.frame.phase==GH_FRAME_RUIN && !p.frame.hp[0] && !p.frame.hp[1]);
        CHECK(!p.props[0].hp);
        CHECK(!gh_phys_punch_frame(&p,px,GH_GROUND,GH_GROUND,face));
        for(int k=0;k<260;++k)gh_phys_tick(&p,GH_MARKET_WIDTH,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(!p.active);
    }
}
static void sling_and_pot(void)
{
    int charge;
    int crossed_gap = 0;
    int ticks;
    hit_barrier(GH_SHUTTER, &actor->shutter_hits);
    climb_from_street();
    walk_to(GH_SLING);
    hold(GH_USE, 1);
    CHECK(actor->mode == GH_CHARGE && actor->charge > 0);
    hold(0, 1);
    CHECK(actor->mode == GH_AIR && actor->vy < 0 && actor->vx > 0);
    hold(0, 85);
    CHECK(actor->grounded && actor->y == GH_GROUND);
    CHECK(actor->x > GH_SLING && actor->x < GH_LANDING && !actor->won);
    climb_from_street();
    walk_to(GH_SLING);
    hold(GH_USE, 100);
    charge = actor->charge;
    CHECK(actor->mode == GH_CHARGE && charge > 1);
    hold(GH_USE | GH_RIGHT, 60);
    CHECK(actor->charge == charge && actor->x == GH_SLING);
    hold(0, 1);
    for (ticks = 0; ticks < 100 && !actor->grounded; ++ticks) {
        if (actor->x > GH_SLING + 20 && actor->x < GH_LANDING && actor->y < GH_ROOF)
            crossed_gap = 1;
        hold(0, 1);
    }
    CHECK(crossed_gap && actor->grounded && actor->y == GH_ROOF);
    CHECK(actor->x >= GH_LANDING && !actor->won);
    walk_to(GH_POT);
    CHECK(!actor->won);
    tap(GH_USE);
    CHECK(actor->won && !actor->bath_complete && actor->visits == 0);
    walk_to(GH_LANDING - 8);
    hold(0, 50);
    CHECK(actor->y == GH_GROUND && actor->won);
    enter_bath();
    CHECK(actor->shutter_hits == 3 && actor->won && !actor->bath_complete);
}

static void bathhouse(void)
{
    walk_to(GH_STALL_B);
    tap(GH_USE);
    enter_bath();
    hold(GH_USE, 90);
    CHECK(actor->area == GH_MARKET && abs(actor->x - GH_BATH_DOOR) < 3);
    hold(0, 1);
    enter_bath();
    walk_to(GH_BRICKS - 20);
    hold(GH_RIGHT | GH_JUMP, 75);
    CHECK(actor->x < GH_BRICKS && !actor->bath_complete);
    tap(GH_USE);
    CHECK(actor->brick_hits == 0);
    hit_barrier(GH_BRICKS, &actor->brick_hits);
    CHECK(actor->area == GH_BATH && actor->x < GH_BRICKS);
    walk_to(GH_BRICKS + 40);
    CHECK(actor->y == GH_GROUND && actor->brick_hits == 3 && !actor->bath_complete);
    walk_to(GH_VENT);
    hold(GH_USE, 4);
    CHECK(actor->mode == GH_STEAM && actor->y < GH_GROUND && !actor->bath_complete);
    hold(GH_USE, 100);
    CHECK(actor->bath_complete && actor->grounded && actor->y == GH_ROOF);
    CHECK(abs(actor->x - GH_BALCONY) <= 2);
    walk_to(GH_BRICKS);
    CHECK(actor->y == GH_ROOF);
    walk_to(GH_BATH_EXIT);
    hold(0, 45);
    CHECK(actor->y == GH_GROUND);
    tap(GH_USE);
    CHECK(actor->area == GH_MARKET && actor->visits == 2 && actor->shutter_hits == 0);
    enter_bath();
    CHECK(actor->brick_hits == 3 && actor->bath_complete);
    walk_to(GH_VENT);
    CHECK(actor->grounded && actor->y == GH_GROUND);
    hold(GH_RESTART, 1);
    CHECK(actor->area == GH_MARKET && actor->grounded && actor->y == GH_GROUND);
    CHECK(!actor->visits && !actor->brick_hits && !actor->bath_complete && !actor->won);
    hold(GH_RESTART | GH_RIGHT, 15);
    CHECK(actor->x > 45);
}

static void bath_encounters(void)
{
    int kiss;
    enter_bath();
    CHECK(!actor->bath_bare && actor->kiss_ticks == 0);
    walk_to(GH_TOWEL);
    hold(GH_USE, 100);
    CHECK(actor->bath_bare);
    hold(GH_RIGHT | GH_USE, 29);
    CHECK(abs(actor->x - GH_BATHER) <= 2 && !actor->kiss_ticks);
    hold(0, 1);
    CHECK(strstr(gh_prompt(), "kiss") != NULL);
    hold(GH_USE, 1);
    kiss = actor->kiss_ticks;
    CHECK(kiss >= 50 && kiss <= 90 && actor->facing == 1);
    hold(GH_USE, 10);
    CHECK(actor->kiss_ticks == kiss - 10);
    hold(GH_USE | GH_RIGHT, 1);
    CHECK(actor->kiss_ticks == 0 && actor->vx > 0);
    walk_to(GH_BATHER);
    hold(GH_USE, 120);
    CHECK(!actor->kiss_ticks && !actor->bath_complete);
    walk_to(GH_BATH_EXIT);
    tap(GH_USE);
    enter_bath();
    CHECK(actor->bath_bare && !actor->kiss_ticks);
    walk_to(GH_TOWEL);
    tap(GH_USE);
    CHECK(!actor->bath_bare);
    tap(GH_USE);
    CHECK(actor->bath_bare);
    tap(GH_RESTART);
    CHECK(!actor->bath_bare && !actor->kiss_ticks && actor->area == GH_MARKET);
}

static void leave_bath(void)
{
    walk_to(GH_BATH_EXIT);
    tap(GH_USE);
    CHECK(actor->area == GH_MARKET && abs(actor->x - GH_BATH_DOOR) <= 1);
}

static void taste_broth(void)
{
    hit_barrier(GH_SHUTTER, &actor->shutter_hits);
    climb_from_street();
    walk_to(GH_SLING);
    hold(GH_USE, 40);
    hold(0, 60);
    walk_to(GH_POT);
    tap(GH_USE);
    CHECK(actor->won);
}

static void wharf_route(void)
{
    hit_barrier(GH_SHUTTER,&actor->shutter_hits);
    walk_to(GH_WHARF_DOOR);tap(GH_USE);
    CHECK(actor->area==GH_MARKET && !actor->won);
    climb_from_street();walk_to(GH_SLING);hold(GH_USE,40);hold(0,60);
    walk_to(GH_POT);tap(GH_USE);CHECK(actor->won);
    walk_to(GH_WHARF_DOOR);hold(0,50);tap(GH_USE);
    CHECK(actor->area==GH_WHARF && actor->x==GH_WHARF_EXIT);
    walk_to(GH_FOREMAN);tap(GH_USE);CHECK(strstr(actor->message,"cargo tags"));
    hit_barrier(GH_GATE_A,&actor->wharf_gate_a);
    walk_to(GH_WHARF_LADDER);tap(GH_USE);hold(0,40);
    CHECK(actor->y==GH_ROOF && actor->grounded);
    walk_to(GH_TAG_A);tap(GH_USE);tap(GH_USE);CHECK(actor->wharf_tags==1);
    walk_to(GH_WHARF_LADDER);tap(GH_USE);hold(0,40);CHECK(actor->y==GH_GROUND);
    hit_barrier(GH_GATE_B,&actor->wharf_gate_b);
    walk_to(GH_SIGNAL);tap(GH_USE);CHECK(!actor->wharf_done);
    walk_to(GH_TAG_B);tap(GH_USE);CHECK(actor->wharf_tags==3);
    walk_to(GH_SIGNAL);tap(GH_USE);CHECK(actor->wharf_done);
    CHECK(actor->won && actor->shutter_hits==3 && !actor->bath_complete);
    walk_to(GH_WHARF_EXIT);tap(GH_USE);
    CHECK(actor->area==GH_MARKET && actor->won && actor->wharf_done);
    tap(GH_USE);CHECK(actor->area==GH_WHARF);
    CHECK(actor->wharf_gate_a==3 && actor->wharf_gate_b==3 && actor->wharf_tags==3);
    walk_to(GH_SIGNAL);tap(GH_USE);CHECK(actor->wharf_done);
    tap(GH_RESTART);
    CHECK(actor->area==GH_MARKET && !actor->wharf_done && !actor->wharf_tags &&
          !actor->wharf_gate_a && !actor->wharf_gate_b);
}

static void cross_bell_gap(unsigned direction)
{
    hold(direction | GH_JUMP, 25);
    hold(0, 15);
    CHECK(actor->grounded && actor->y == GH_ROOF);
}

static void wharf_fog_bell(void)
{
    taste_broth();
    walk_to(GH_WHARF_DOOR); hold(0,50); tap(GH_USE);
    hit_barrier(GH_GATE_A,&actor->wharf_gate_a);
    walk_to(308); tap(GH_USE); /* Directly below the spare clapper. */
    walk_to(GH_WHARF_LADDER); tap(GH_USE); hold(0,40);
    walk_to(508); tap(GH_USE);
    CHECK(strstr(actor->message,"west") && strstr(gh_prompt(),"Inspect"));

    /* A missed jump returns the player to the pier and the ladder. */
    walk_to(390); hold(0,40);
    CHECK(actor->grounded && actor->y == GH_GROUND);
    walk_to(GH_WHARF_LADDER); tap(GH_USE); hold(0,40);
    walk_to(408);
    cross_bell_gap(GH_LEFT); cross_bell_gap(GH_LEFT);
    tap(GH_USE);
    CHECK(strstr(gh_prompt(),"Empty"));
    cross_bell_gap(GH_RIGHT); cross_bell_gap(GH_RIGHT);

    /* Carry the part through the hub exit and fit it on the next visit. */
    walk_to(GH_WHARF_LADDER); tap(GH_USE); hold(0,40);
    walk_to(GH_WHARF_EXIT); tap(GH_USE); tap(GH_USE);
    walk_to(508); tap(GH_USE);
    walk_to(GH_WHARF_LADDER); tap(GH_USE); hold(0,40);
    walk_to(508);
    CHECK(strstr(gh_prompt(),"Fit"));
    tap(GH_USE); CHECK(strstr(gh_prompt(),"Ring") && actor->bell_ring_ticks > 0);
    hold(0,GH_BELL_RING_TICKS); CHECK(!actor->bell_ring_ticks);
    tap(GH_USE); CHECK(actor->bell_ring_ticks > 0);
    CHECK(!actor->wharf_done && !actor->wharf_tags && !actor->wharf_gate_b);
    CHECK(actor->story_routes_done == 1 && !actor->jobs_completed);
    tap(GH_RESTART);
    CHECK(actor->wharf_bell == GH_BELL_MISSING && !actor->bell_ring_ticks);
}

static int name_order(const void *a,const void *b)
{
    return strcmp((const char *)a,(const char *)b);
}

static void district_catalog(void)
{
    static char names[GH_JOB_COUNT][32];
    static unsigned char seen[GH_JOB_COUNT];
    memset(seen,0,sizeof seen);
    for(int id=0;id<GH_JOB_COUNT;++id){
        GhDistrictLayout p;gh_job_layout(id,&p);gh_contact_name(id,names[id]);
        CHECK(p.width>=928 && p.width<=GH_SITE_MAX_WIDTH);
        CHECK(p.gate[0]>GH_WORK_CONTACT_X+50 && p.gate[0]+26<p.tag[2]);
        CHECK(p.tag[2]+30<p.ladder && p.roof_l<p.ladder && p.tag[0]>p.ladder+15);
        CHECK(p.tag[0]+15<p.roof_r && p.roof_r+40<p.gate[1]);
        CHECK(p.gate[1]+40<p.tag[1] && p.tag[1]+40<p.terminal && p.terminal<p.width-9);
        CHECK(p.strength[0]>=2 && p.strength[0]<=4 && p.strength[1]>=2 && p.strength[1]<=4);
        CHECK(p.required==(p.mode==GH_JOB_INSPECT?7:3));
        int key=p.theme*500+(p.gate[1]-600)/8*100+(p.gate[0]-192)/8*10+(p.width-928)/16;
        CHECK(key>=0 && key<GH_JOB_COUNT && !seen[key]);seen[key]=1;
        CHECK(strlen(names[id])>4 && strlen(names[id])<32);
    }
    qsort(names,GH_JOB_COUNT,sizeof names[0],name_order);
    for(int id=1;id<GH_JOB_COUNT;++id)CHECK(strcmp(names[id-1],names[id])!=0);
    CHECK(gh_job_wrap(-1)==4999 && gh_job_wrap(5000)==0);
    for(int ch=3;ch<=GH_CHAPTERS;++ch){
        GhDistrictLayout p;gh_job_layout(gh_chapter_layout_id(ch),&p);
        CHECK(p.theme==ch-1);
    }
    printf("DISTRICT_CATALOG_PASS 5000 distinct routes and named contacts\n");
}

static void reach_worksites(void)
{
    taste_broth();walk_to(GH_WHARF_DOOR);hold(0,50);tap(GH_USE);
    CHECK(actor->area==GH_WHARF && actor->story_done==1);
    hit_barrier(GH_GATE_A,&actor->wharf_gate_a);
    walk_to(GH_WHARF_LADDER);tap(GH_USE);hold(0,40);
    walk_to(GH_TAG_A);tap(GH_USE);
    walk_to(GH_WHARF_LADDER);tap(GH_USE);hold(0,40);
    hit_barrier(GH_GATE_B,&actor->wharf_gate_b);
    walk_to(GH_TAG_B);tap(GH_USE);
    walk_to(GH_SIGNAL);tap(GH_USE);
    CHECK(actor->wharf_done && actor->story_done==2);
}

static void break_work_gate(int n)
{
    int x=actor->site.gate[n],limit=actor->site.strength[n];
    walk_to(x-20);hold(GH_RIGHT,20);hold(0,1);
    CHECK(actor->x<x && actor->work_hits[n]==0);
    for(int hits=1;hits<=limit;++hits){
        hold(GH_PUNCH,1);
        CHECK(actor->work_hits[n]==hits && actor->impact_x==x);
        CHECK(actor->impact_break==(hits==limit));
        hold(0,1);
    }
}

static void take_roof_tag(void)
{
    walk_to(actor->site.ladder);tap(GH_USE);hold(0,40);
    CHECK(actor->y==GH_ROOF && actor->grounded);
    walk_to(actor->site.tag[0]);tap(GH_USE);
    walk_to(actor->site.ladder);tap(GH_USE);hold(0,40);
    CHECK(actor->y==GH_GROUND && actor->grounded);
}

static void finish_worksite(void)
{
    CHECK(actor->area==GH_WORKSITE && !actor->work_finished);
    break_work_gate(0);
    CHECK(actor->ragdoll.ticks>0);
    if(actor->site.required&4){walk_to(actor->site.tag[2]);tap(GH_USE);}
    if(actor->site.mode!=GH_JOB_GROUND_FIRST){
        take_roof_tag();CHECK(actor->work_tags&1);
    }else{
        take_roof_tag();CHECK(!(actor->work_tags&1));
    }
    break_work_gate(1);
    walk_to(actor->site.tag[1]);tap(GH_USE);CHECK(actor->work_tags&2);
    if(actor->site.mode==GH_JOB_GROUND_FIRST)take_roof_tag();
    CHECK(gh_work_ready(actor));
    int finish=actor->site.mode==GH_JOB_RETURN?GH_WORK_CONTACT_X:actor->site.terminal;
    walk_to(finish);tap(GH_USE);CHECK(actor->work_finished);
}

static void repair_sector(void)
{
    CHECK(gh_repair_site(actor) && !gh_work_ready(actor));
    int wall=actor->site.gate[0];
    walk_to(wall-20);hold(GH_RIGHT,20);hold(0,1);tap(GH_PUNCH);
    CHECK(!actor->work_hits[0] && !actor->impact_ticks);
    walk_to(actor->site.tag[2]);tap(GH_USE);
    CHECK(actor->work_tags==4 && actor->work_hits[0]==actor->site.strength[0]);
    tap(GH_USE);CHECK(actor->work_tags==4);
    walk_to(actor->site.ladder);tap(GH_USE);hold(0,40);
    walk_to(actor->site.tag[0]);tap(GH_USE);
    CHECK(actor->work_tags==5 && actor->work_hits[1]==actor->site.strength[1]);
    walk_to(actor->site.ladder);tap(GH_USE);hold(0,40);
    walk_to(actor->site.tag[1]);tap(GH_USE);
    CHECK(gh_work_ready(actor) && actor->work_tags==7);
    walk_to(actor->site.terminal);tap(GH_USE);
    CHECK(actor->work_finished);
}
static void freight_sector(void)
{
    CHECK(gh_freight_site(actor));
    break_work_gate(0);take_roof_tag();break_work_gate(1);
    walk_to(actor->site.tag[1]);tap(GH_USE);
    CHECK(gh_carrying_crate(actor) && gh_work_ready(actor));
    int x=actor->x;hold(GH_LEFT,4);
    CHECK(actor->x==x-4);
    hold(0,1);
    walk_to(GH_WORK_CONTACT_X);tap(GH_USE);
    CHECK(actor->work_finished && !gh_carrying_crate(actor));
}
static void jump_signal(int x,int height)
{
    walk_to(x-20);
    hold(GH_RIGHT|GH_JUMP,10);
    CHECK(actor->y<=GH_GROUND-height && actor->mode==GH_AIR);
    hold(0,65);
    CHECK(actor->grounded);
}
static void crisis_catalog(void){
    for(int chapter=3;chapter<=GH_CHAPTERS;++chapter){
        GhDistrictLayout site;gh_story_sector_layout(chapter,GH_SECTOR_RELAY,&site);
        const GhCrisisScript *script=gh_crisis_script(chapter);
        CHECK(GH_CRISIS_CLOCK%script->period==0);
        GhCrisis c={.active=1};
        for(int phase=0;phase<GH_CRISIS_PHASES;++phase){
            CHECK(c.phase==phase && gh_crisis_action(chapter,&c)>=GH_CRISIS_VALVE && gh_crisis_action(chapter,&c)<=GH_CRISIS_STRIKE);
            int visited=0;
            for(int node=0;node<GH_CRISIS_NODES;++node){
                int x=gh_crisis_node_x(site.width,chapter,phase,node);
                CHECK(x>gh_crisis_exit(site.width)+38 && x<gh_crisis_right(site.width)-25);
                CHECK(gh_crisis_fuse_height(chapter,phase,node)<=32);
                int slot=(x-gh_crisis_left(site.width)-68)/143;
                CHECK(slot>=0 && slot<3 && !(visited&(1<<slot)));visited|=1<<slot;
                CHECK(gh_crisis_advance(&c)==(phase==3 && node==2));
            }
            CHECK(visited==7);
        }
        CHECK(!c.active);
        c=(GhCrisis){.active=1};
        for(int tick=0;tick<GH_CRISIS_CLOCK;++tick){
            c.tick=tick;int x=gh_crisis_wave_x(site.width,chapter,&c);
            CHECK(x==-1 || (x>=gh_crisis_left(site.width) && x<=gh_crisis_right(site.width)));
            CHECK(!(x>=0 && gh_crisis_warning(chapter,&c)));
        }
    }
    puts("CRISIS_CATALOG_PASS eight finales, 96 bounded physical objectives");
}
static void crisis_playthrough(void){
    int chapter=actor->work_story,progress=actor->story_routes_done;
    CHECK(actor->crisis.active && actor->crisis_pending==chapter);
    CHECK(!actor->work_finished && actor->story_done==chapter-1);
    /* The relay checkpoint survives a voluntary exit and re-entry. */
    if(chapter==3){
        walk_to(gh_crisis_exit(actor->site.width));tap(GH_USE);
        CHECK(actor->area==GH_WHARF && actor->crisis_pending==chapter && !actor->crisis.active);
        tap(GH_USE);CHECK(actor->crisis.active && actor->work_tags==7);
    }
    for(int phase=0;phase<GH_CRISIS_PHASES;++phase){
        for(int node=0;node<GH_CRISIS_NODES;++node){
            CHECK(actor->crisis.phase==phase && actor->crisis.node==node);
            int x=gh_crisis_node_x(actor->site.width,chapter,phase,node);
            int action=gh_crisis_action(chapter,&actor->crisis);
            int attempts=0;
            while(actor->crisis.active && actor->crisis.phase==phase &&
                  actor->crisis.node==node && attempts++<20){
                if(action==GH_CRISIS_STRIKE){
                    walk_to(x-18);hold(GH_RIGHT,1);hold(0,1);
                    int timeout=GH_CRISIS_CLOCK;
                    while((actor->crisis.stun || !gh_crisis_open(&actor->crisis)) && timeout-- > 0)
                        hold(0,1);
                    CHECK(timeout>0);tap(GH_PUNCH);
                }else{
                    walk_to(x);
                    int timeout=GH_CRISIS_CLOCK;
                    while((!actor->grounded || actor->crisis.stun) && timeout-- > 0)hold(0,1);
                    CHECK(timeout>0);
                    if(action==GH_CRISIS_VALVE)tap(GH_USE);
                    else{tap(GH_JUMP);hold(0,64);}
                }
            }
            CHECK(attempts<=20);
            if(phase==GH_CRISIS_PHASES-1 && node==GH_CRISIS_NODES-1){
                CHECK(!actor->crisis.active && actor->work_finished);
                CHECK(actor->crises_done&(1u<<(chapter-3)));
                CHECK(!actor->crisis_pending && actor->story_routes_done==progress+1);
            }else{
                CHECK(actor->crisis.active && actor->story_routes_done==progress && !actor->work_finished);
            }
        }
    }
}
static void dispatch_sector(void)
{
    CHECK(gh_relay_site(actor) && !actor->work_tags);
    /* Walking past a marker is never equivalent to jumping through it. */
    walk_to(actor->site.terminal);tap(GH_USE);
    CHECK(!actor->work_finished && !actor->work_tags);
    if(actor->work_watch && gh_watch_ordered(actor->watch_selected)){
        jump_signal(actor->site.tag[1],gh_site_signal_height(actor,1));
        CHECK(!actor->work_tags);
        jump_signal(actor->site.tag[2],gh_site_signal_height(actor,2));
        CHECK(!actor->work_tags);
    }
    for(int i=0;i<3;++i){
        jump_signal(actor->site.tag[i],gh_site_signal_height(actor,i));
        CHECK(actor->work_tags==((1<<(i+1))-1));
    }
    walk_to(actor->site.terminal);tap(GH_USE);
    if(!actor->work_watch)crisis_playthrough();
    CHECK(actor->work_finished);
}
static void patrol_direct(void){
    CHECK(actor->work_watch && !actor->work_tags && !actor->work_finished);
    for(int i=0;i<3;++i){
        jump_signal(actor->site.tag[i],gh_site_signal_height(actor,i));
        CHECK(actor->work_tags==((1<<(i+1))-1));
    }
    walk_to(actor->site.terminal);tap(GH_USE);
    CHECK(actor->work_finished);
}
static void read_story_briefing(int chapter,int stage)
{
    walk_to(GH_WORK_CONTACT_X);
    int x=actor->x,progress=actor->story_routes_done;
    CHECK(strlen(gh_brief_context(chapter,stage))<=40);
    tap(GH_USE);
    CHECK(actor->briefing_ticks>0 && actor->x==x);
    if(chapter==3 && stage==0){
        int n=actor->briefing_ticks;
        hold(0,n);
        CHECK(!actor->briefing_ticks && actor->x==x);
        CHECK(actor->briefings_seen&gh_brief_bit(chapter,stage));
        tap(GH_USE);
        hold(GH_PUNCH,1);
        CHECK(!actor->briefing_ticks && !actor->punch_ticks && actor->x==x);
        hold(0,1);
    }else{
        hold(GH_RIGHT,1);
        CHECK(!actor->briefing_ticks && actor->x==x+2);
        hold(0,1);
    }
    CHECK(actor->story_routes_done==progress && !actor->work_finished);
}
static void watch_chapter(int chapter)
{
    CHECK(actor->chapter_scene==chapter && actor->chapter_ticks>0);
    int x=actor->x,y=actor->y,progress=actor->story_routes_done;
    int ticks=actor->chapter_ticks;
    hold(0,ticks);
    CHECK(!actor->chapter_ticks && !actor->chapter_scene);
    CHECK(actor->chapters_watched&(1u<<(chapter-1)));
    CHECK(actor->x==x && actor->y==y && actor->story_routes_done==progress);
}
static void wreck_between_sectors(void)
{
    reach_worksites();
    walk_to(GH_STORY_GATE);
    CHECK(strstr(gh_prompt(),"wreck route"));
    tap(GH_PUNCH);
    CHECK(actor->area==GH_WRECK && actor->wreck.link && actor->wreck.theme==1);
    hold(GH_LEFT,22);tap(GH_USE);
    CHECK(actor->area==GH_WHARF && actor->story_done==2);
    for(int stage=0;stage<3;++stage){
        tap(GH_PUNCH);
        CHECK(actor->area==GH_WRECK && actor->wreck.link);
        for(int ticks=0;ticks<12000 && actor->area==GH_WRECK;++ticks){
            const GhWreck *w=&actor->wreck;int target=w->gate;
            if(w->done==w->count&&w->permit_taken<w->permit_required)
                for(int j=0;j<w->permit_required;++j)if(w->guard_phase[j]!=2){target=w->guard_x[j];break;}
            hold((actor->x>target?GH_LEFT:GH_RIGHT)|GH_PUNCH,1);
        }
        hold(0,2);
        CHECK(actor->area==GH_WORKSITE && actor->work_story==3);
        CHECK(actor->work_stage==stage && actor->story_routes_done==stage+2);
        CHECK(!gh_wreck_progress() && !actor->jobs_completed);
        if(stage==0)finish_worksite();
        if(stage==1)repair_sector();
    }
}
static void story_campaign(void)
{
    reach_worksites();
    walk_to(GH_STORY_GATE);tap(GH_USE);
    int count=2;
    for(int chapter=3;chapter<=GH_CHAPTERS;++chapter){
        for(int stage=0;stage<GH_STORY_SECTORS;++stage){
            CHECK(actor->work_story==chapter && actor->story_done==chapter-1);
            CHECK(actor->work_stage==stage && actor->story_stage==stage);
            read_story_briefing(chapter,stage);
            if(stage==GH_SECTOR_REPAIR)repair_sector();
            else if(stage==GH_SECTOR_FREIGHT)freight_sector();
            else if(stage==GH_SECTOR_RELAY)dispatch_sector();
            else finish_worksite();
            CHECK(actor->story_routes_done==++count && !actor->jobs_completed);
            CHECK(actor->story_done==(stage==GH_STORY_SECTORS-1?chapter:chapter-1));
            if(stage==GH_STORY_SECTORS-1)watch_chapter(chapter);
            /* Checkpoint survives returning to the hub between sectors. */
            if(chapter==3 && stage==0){
                walk_to(GH_WORK_EXIT_X);tap(GH_USE);
                CHECK(actor->area==GH_WHARF && actor->story_stage==1);
                tap(GH_USE);
            }else tap(GH_USE);
        }
    }
    CHECK(actor->area==GH_WHARF && actor->story_done==10 && actor->won && actor->wharf_done);
    CHECK(count==GH_STORY_ROUTE_COUNT && actor->story_routes_done==34);
    CHECK(actor->crises_done==255 && !actor->crisis_pending);
    CHECK((actor->chapters_watched&0x3fcu)==0x3fcu);
    tap(GH_USE);watch_chapter(10);
    CHECK(actor->area==GH_WHARF && actor->story_done==10 && actor->jobs_completed==0);
    /* Unlock, play and replay every new district patrol. The campaign
       progress and original contact catalogue remain independent. */
    walk_to(GH_WATCH_BOARD);
    tap(GH_USE);
    CHECK(actor->work_watch && actor->watch_selected==0);
    jump_signal(actor->site.tag[0],gh_site_signal_height(actor,0));
    CHECK(actor->work_tags==1);
    walk_to(GH_WORK_EXIT_X);tap(GH_USE);
    CHECK(actor->area==GH_WHARF && !gh_watch_completed_mask(actor) && !actor->watch_best[0]);
    for(int i=0;i<GH_WATCH_COUNT;++i){
        tap(GH_USE);
        CHECK(actor->area==GH_WORKSITE && actor->work_watch && actor->watch_selected==i);
        CHECK(actor->site.required==7 && actor->story_routes_done==34);
        CHECK(actor->work_par==gh_watch_trial_par(&actor->site) && actor->work_elapsed<3);
        if(i==0){
            jump_signal(actor->site.tag[0],gh_site_signal_height(actor,0));
            CHECK(actor->work_tags==1);
            walk_to(GH_WORK_CONTACT_X);tap(GH_JUMP|GH_USE);
            CHECK(actor->work_watch && actor->watch_selected==0 && actor->grounded);
            CHECK(!actor->work_tags && !actor->work_finished && actor->work_elapsed<3);
            CHECK(!gh_watch_completed_mask(actor) && !actor->watch_best[0]);
            hold(0,actor->work_par+120);
        }
        dispatch_sector();
        CHECK(actor->watch_best[i]==actor->work_elapsed);
        if(i==0)CHECK(!(actor->watch_gold&1u) && actor->watch_best[0]>actor->work_par);
        CHECK(gh_watch_completed_mask(actor)==((1u<<(i+1))-1u));
        CHECK(actor->work_story==gh_watch_chapter(i));
        CHECK(actor->story_done==10 && actor->jobs_completed==0);
        tap(GH_USE);CHECK(actor->area==GH_WHARF && !actor->work_watch);
    }
    int old_best=actor->watch_best[0];
    tap(GH_JUMP|GH_USE);CHECK(actor->work_watch && actor->watch_selected==0 && actor->grounded);
    patrol_direct();
    CHECK(gh_watch_completed_mask(actor)==GH_WATCH_ALL && actor->story_routes_done==34);
    CHECK(actor->work_pace && (actor->watch_gold&1u) && actor->watch_best[0]<old_best);
    int elapsed=actor->work_elapsed;hold(0,75);CHECK(actor->work_elapsed==elapsed);
    int gold_best=actor->watch_best[0];unsigned gold_mask=actor->watch_gold;
    tap(GH_JUMP|GH_USE);
    CHECK(actor->work_watch && actor->watch_selected==0 && actor->grounded);
    CHECK(!actor->work_finished && !actor->work_tags && actor->work_elapsed<3);
    CHECK(actor->watch_best[0]==gold_best && actor->watch_gold==gold_mask);
    CHECK(gh_watch_completed_mask(actor)==GH_WATCH_ALL);
    hold(0,actor->work_par+120);patrol_direct();
    CHECK(actor->watch_best[0]==gold_best && actor->watch_gold==gold_mask && !actor->work_pace);
    tap(GH_USE);CHECK(actor->area==GH_WHARF);
    tap(GH_USE);CHECK(actor->work_watch && actor->watch_selected==1);
    old_best=actor->watch_best[1];unsigned old_gold=actor->watch_gold;
    walk_to(GH_WORK_EXIT_X);tap(GH_USE);
    CHECK(actor->area==GH_WHARF && actor->watch_best[1]==old_best && actor->watch_gold==old_gold);
    CHECK(gh_watch_completed_mask(actor)==GH_WATCH_ALL);
    tap(GH_RESTART);CHECK(!actor->crises_done && !actor->crises_clean && !actor->crisis_pending && !actor->crisis.active);
    CHECK(!gh_watch_completed_mask(actor) && !actor->watch_gold && !actor->work_watch && actor->watch_selected==-1);
    for(int i=0;i<GH_WATCH_COUNT;++i){
        CHECK(!actor->watch_best[i]);
    }
    CHECK(!actor->story_done && !actor->jobs_completed && !actor->briefings_seen && !actor->briefing_ticks);
}

/* Exhaust every completion-mask/selection pair, including full replay.
   Verify that each ordered circuit has to reverse direction at least once. */
static void patrol_catalog(void){
    for(int i=0;i<GH_WATCH_COUNT;++i){
        GhDistrictLayout p;gh_watch_layout(i,&p);
        CHECK(p.theme+1==gh_watch_chapter(i)&&p.required==7);
        CHECK(!p.strength[0]&&!p.strength[1]);
        int par=gh_watch_trial_par(&p);
        CHECK(par>=60*12 && par<60*40 && par%60==0);
        if(gh_watch_ordered(i))CHECK(!(p.tag[0]<p.tag[1]&&p.tag[1]<p.tag[2]));
        for(int j=0;j<3;++j){
            CHECK(p.tag[j]>150&&p.tag[j]<p.terminal-40);
            CHECK(gh_watch_height(i,j)>=24&&gh_watch_height(i,j)<=36);
            for(int k=j+1;k<3;++k)CHECK(abs(p.tag[j]-p.tag[k])>100);
            for(int mask=0;mask<8;++mask)
                CHECK(gh_watch_signal_open(i,mask,j)==(i<8||(mask&((1<<j)-1))==((1<<j)-1)));
        }
        for(int j=0;j<i;++j)CHECK(strcmp(gh_watch_name(i),gh_watch_name(j)));
    }
    for(unsigned mask=0;mask<=GH_WATCH_ALL;++mask){
        for(int prev=-1;prev<GH_WATCH_COUNT;++prev){
            int expected=(prev+1+GH_WATCH_COUNT)%GH_WATCH_COUNT;
            if(mask!=GH_WATCH_ALL)while(mask&(1u<<expected))expected=(expected+1)%GH_WATCH_COUNT;
            CHECK(gh_watch_next(mask,prev)==expected);
            int resume=prev>=0 && !(mask&(1u<<prev))?prev:expected;
            CHECK(gh_watch_resume(mask,prev)==resume);
            int medal=-1;
            if(mask){
                medal=(prev+1+GH_WATCH_COUNT)%GH_WATCH_COUNT;
                while(!(mask&(1u<<medal)))medal=(medal+1)%GH_WATCH_COUNT;
            }
            CHECK(gh_watch_medal_next(mask,0,prev)==medal);
            CHECK(gh_watch_medal_next(GH_WATCH_ALL,GH_WATCH_ALL^mask,prev)==medal);
        }
    }
}

static void patrol_clock(void){
    uint16_t best=0;char clock[6];
    CHECK(!gh_watch_record(&best,0) && !gh_watch_record(&best,GH_WATCH_TIME_MAX));
    CHECK(gh_watch_record(&best,900) && best==900);
    CHECK(!gh_watch_record(&best,1000) && !gh_watch_record(&best,900));
    CHECK(gh_watch_record(&best,899) && best==899);
    CHECK(gh_watch_time_tick(65534)==65535 && gh_watch_time_tick(65535)==65535);
    gh_watch_clock(3660,clock);CHECK(!strcmp(clock,"01:01"));
    gh_watch_clock(65535,clock);CHECK(!strcmp(clock,"18:12"));
}

static int seek_reference(const GhState *s,int selected,int rewards){
    selected=gh_job_wrap(selected);
    int district=selected/GH_JOBS_PER_DISTRICT,offset=selected%GH_JOBS_PER_DISTRICT;
    for(int group=0;group<GH_CHAPTERS;++group){
        int base=((district+group)%GH_CHAPTERS)*GH_JOBS_PER_DISTRICT;
        for(int n=0;n<GH_JOBS_PER_DISTRICT;++n){
            int id=base+(group?n:(offset+n+1)%GH_JOBS_PER_DISTRICT);
            int done=gh_contact_done(s,id);
            if(!rewards?!done:done&&!(gh_contact_mastered(s,id)&&gh_contact_wrecked(s,id)&&
                gh_contact_sky(s,id)&&gh_contact_paced(s,id)))return id;
        }
    }
    return -1;
}
static void contact_seek_test(void)
{
    uint8_t done[GH_JOB_BYTES],master[GH_JOB_BYTES],wreck[GH_JOB_BYTES],sky[GH_JOB_BYTES],pace[GH_JOB_BYTES];
    GhState fixture={0};
    fixture.job_bits=done;fixture.master_bits=master;fixture.wreck_bits=wreck;fixture.sky_bits=sky;fixture.pace_bits=pace;
    memset(done,0,sizeof done);memset(master,0,sizeof master);
    memset(wreck,0,sizeof wreck);memset(sky,0,sizeof sky);memset(pace,0,sizeof pace);
    CHECK(gh_contact_seek(&fixture,499,0)==0);
    CHECK(gh_contact_seek(&fixture,4999,0)==4500);
    CHECK(gh_contact_seek(&fixture,0,1)==-1);
    memset(done,255,sizeof done);memset(master,255,sizeof master);
    memset(wreck,255,sizeof wreck);memset(sky,255,sizeof sky);memset(pace,255,sizeof pace);
    CHECK(gh_contact_seek(&fixture,4999,0)==-1);
    CHECK(gh_contact_seek(&fixture,0,1)==-1);
    for(int id=0;id<GH_JOB_COUNT;id+=37){
        unsigned mask=1u<<(id&7);int byte=id>>3;
        done[byte]&=(uint8_t)~mask;
        for(int group=0;group<GH_CHAPTERS;++group)
            CHECK(gh_contact_seek(&fixture,group*GH_JOBS_PER_DISTRICT,0)==id);
        done[byte]|=(uint8_t)mask;
        sky[byte]&=(uint8_t)~mask;
        for(int group=0;group<GH_CHAPTERS;++group)
            CHECK(gh_contact_seek(&fixture,group*GH_JOBS_PER_DISTRICT,1)==id);
        sky[byte]|=(uint8_t)mask;
        pace[byte]&=(uint8_t)~mask;
        for(int group=0;group<GH_CHAPTERS;++group)
            CHECK(gh_contact_seek(&fixture,group*GH_JOBS_PER_DISTRICT,1)==id);
        pace[byte]|=(uint8_t)mask;
    }
    /* Deterministic mixed progress and every selection, including
       district boundaries that share a byte. Null bitsets are legal. */
    uint32_t seed=0x4a92b6u;
    for(int k=0;k<GH_JOB_BYTES;++k){
        seed=seed*1664525u+1013904223u;done[k]=(uint8_t)(seed>>24);
        seed=seed*1664525u+1013904223u;master[k]=(uint8_t)(seed>>24);
        seed=seed*1664525u+1013904223u;wreck[k]=(uint8_t)(seed>>24);
        seed=seed*1664525u+1013904223u;sky[k]=(uint8_t)(seed>>24);
        seed=seed*1664525u+1013904223u;pace[k]=(uint8_t)(seed>>24);
    }
    for(int i=0;i<GH_JOB_COUNT;++i)for(int rewards=0;rewards<=1;++rewards)
        CHECK(gh_contact_seek(&fixture,i,rewards)==seek_reference(&fixture,i,rewards));
    fixture.job_bits=0;
    CHECK(gh_contact_seek(&fixture,499,0)==0 && gh_contact_seek(&fixture,499,1)==-1);
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);
    CHECK(actor->board_open && actor->job_selected==0);
    tap(GH_JUMP|GH_RIGHT);CHECK(actor->board_open && actor->job_selected==1);
    tap(GH_JUMP|GH_LEFT);CHECK(actor->board_open && actor->job_selected==1);
    tap(GH_LEFT);CHECK(actor->job_selected==0);
    tap(GH_USE);finish_worksite();tap(GH_USE);tap(GH_USE);
    CHECK(actor->board_open && actor->jobs_completed==1);
    tap(GH_JUMP|GH_RIGHT);CHECK(actor->job_selected==1);
    tap(GH_JUMP|GH_LEFT);CHECK(actor->job_selected==0 && actor->board_open);
}
static void contact_pace(void)
{
    for(int id=0;id<GH_JOB_COUNT;++id){
        GhDistrictLayout layout;gh_job_layout(id,&layout);
        int par=gh_job_par_ticks(&layout);
        CHECK(par>=60*12 && par<60*35);
    }
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);tap(GH_USE);
    for(int attempt=0;attempt<3;++attempt){
        CHECK(actor->work_par>0 && actor->work_elapsed<3);
        if(attempt!=1){
            hold(0,actor->work_par+200);
            CHECK(actor->work_elapsed==actor->work_par+1);
        }
        finish_worksite();
        CHECK(actor->work_pace==(attempt==1));
        CHECK(actor->jobs_paced==(attempt>0));
        CHECK(gh_contact_paced(actor,0)==(attempt>0));
        int elapsed=actor->work_elapsed;hold(0,75);
        CHECK(actor->work_elapsed==elapsed && actor->jobs_completed==1);
        tap(GH_USE);tap(GH_USE);tap(GH_USE);
    }
    tap(GH_RESTART);
    CHECK(!actor->jobs_paced && !gh_contact_paced(actor,0));
}
static void cargo_idle_parity(void)
{
    for(int seed=0;seed<48;++seed){
        GhPhysics a={0};
        gh_phys_frame_init(&a.frame_b,180,GH_GROUND,seed%4);
        gh_phys_frame(&a,420,GH_GROUND,(seed+1)%4);
        gh_phys_loft(&a,(seed+2)%4);
        for(int i=0;i<GH_PROPS;++i)
            gh_phys_prop(&a,90+i*34,GH_GROUND,(seed+i)%4);
        gh_phys_burst(&a,150,115,1,GH_MAT_BRICK,1);
        if(seed>=32)for(int i=0;i<GH_SHARDS;++i)if(a.shard_mask&(1u<<i)){
            a.shards[i].vx=a.shards[i].vy=0;
            a.shards[i].y=(int16_t)((GH_GROUND-a.shards[i].size)*GH_PHYS_Q);
            a.shards[i].life=(uint16_t)(1+i*5);
        }
        GhPhysics b=a;
        for(int tick=0;tick<240;++tick){
            if(tick%47==0 && seed%2){
                int x=90+(tick/47)*34;
                gh_phys_punch_prop(&a,x-12,GH_GROUND,1);
                gh_phys_punch_prop(&b,x-12,GH_GROUND,1);
            }
            if(tick==80){
                gh_phys_punch_frame(&a,150,GH_GROUND,GH_GROUND,1);gh_phys_punch_frame(&b,150,GH_GROUND,GH_GROUND,1);
                gh_phys_punch_frame(&a,150,GH_GROUND,GH_GROUND,1);gh_phys_punch_frame(&b,150,GH_GROUND,GH_GROUND,1);
            }
            gh_phys_tick_impl(&a,928,GH_GROUND,GH_ROOF,1,0,-1,0);
            gh_phys_tick_impl(&b,928,GH_GROUND,GH_ROOF,1,0,-1,1);
            CHECK(!memcmp(&a,&b,sizeof a));
        }
    }
}
static void shard_flight_parity(void)
{
    for(int seed=0;seed<256;seed++){
        GhPhysics a={0};
        if(seed%4==0){gh_phys_frame(&a,180,GH_GROUND,1);gh_phys_loft(&a,2);}
        for(int i=0;i<GH_SHARDS;i++){
            a.shards[i]=(GhBody){.x=(int16_t)((i*19+seed)%400*GH_PHYS_Q),
                .y=(int16_t)((GH_ROOF-16+(seed+i)%90)*GH_PHYS_Q),
                .vx=(int16_t)((i*33+seed)%151-75),.vy=(int16_t)((i*7+seed)%201-100),
                .life=128,.size=(uint8_t)(1+i%5),.material=(uint8_t)(i%4)};
            a.shard_mask|=1u<<i;
        }
        a.active=1;
        GhPhysics b=a;
        for(int t=0;t<128;t++){
            int l=seed&1?40:1,r=seed&1?190:0,wall=seed&2?230:-1;
            gh_phys_tick_impl(&a,400,GH_GROUND,GH_ROOF,l,r,wall,0);
            gh_phys_tick_impl(&b,400,GH_GROUND,GH_ROOF,l,r,wall,1);
            CHECK(!memcmp(&a,&b,sizeof a));
        }
    }
}
static void dense_cargo_parity(void)
{
    unsigned checks=0,broken=0;
    for(int seed=0;seed<64;++seed){
        GhPhysics a={0};
        for(int i=0;i<GH_PROPS;++i){
            gh_phys_prop(&a,230+i*7,GH_GROUND,(seed+i)%4);
            a.props[i].vx=(int16_t)((seed*11+i*23)%129-64);
            a.props[i].vy=(int16_t)(-(seed+i)%16);
            a.props[i].hp=(uint8_t)(1+(seed+i)%2);
        }
        a.active=1;
        GhPhysics b=a;
        for(int tick=0;tick<160;++tick){
            gh_phys_tick_impl(&a,928,GH_GROUND,GH_ROOF,1,0,-1,0);
            gh_phys_tick_impl(&b,928,GH_GROUND,GH_ROOF,1,0,-1,1);
            CHECK(!memcmp(&a,&b,sizeof a));++checks;
        }
        broken+=gh_phys_destroyed(&a);
    }
    CHECK(broken>0);
    printf("GH_DENSE_CARGO_PASS %u byte-identical ticks, %u broken props\n",checks,broken);
}
static void stacked_cargo(void)
{
    GhPhysics p={0};
    CHECK(sizeof p<=576);
    for(int material=0;material<4;++material){
        gh_phys_clear(&p);
        gh_phys_prop(&p,200,GH_GROUND,material);
        CHECK(gh_phys_stack(&p,0,(material+1)%4));
        CHECK(gh_phys_stack(&p,1,(material+2)%4));
        CHECK(!gh_phys_stack(&p,-1,0) && !gh_phys_stack(&p,3,0));
        CHECK(gh_phys_stack_supported(&p,1) && gh_phys_stack_supported(&p,2));
        int y1=p.props[1].y,y2=p.props[2].y;
        gh_phys_burst(&p,90,120,1,material,0);
        for(int k=0;k<240;++k)gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(!p.active && p.props[1].y==y1 && p.props[2].y==y2);
        CHECK(gh_phys_punch_prop(&p,180,GH_GROUND,1));
        for(int k=0;k<12;++k)gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(!p.stacked[1] && !p.stacked[2]);
        CHECK(p.props[1].y>y1 && p.props[2].y>y2);
        for(int k=0;k<320;++k)gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(!p.active);
        for(int i=0;i<3;++i)if(p.props[i].hp)
            CHECK(p.props[i].y==(GH_GROUND-p.props[i].size)*GH_PHYS_Q);
    }
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);tap(GH_USE);
    CHECK(actor->physics.prop_count==10 && actor->physics.stacked[8]==6 &&
          actor->physics.stacked[9]==9);
    break_work_gate(0);take_roof_tag();break_work_gate(1);
    int x=actor->physics.props[5].x/GH_PHYS_Q;
    walk_to(x-20);hold(GH_RIGHT,1);hold(0,1);
    tap(GH_PUNCH);hold(0,40);
    CHECK(!actor->physics.stacked[8] && !actor->physics.stacked[9]);
    CHECK(actor->work_hits[0]==actor->site.strength[0] &&
          actor->work_hits[1]==actor->site.strength[1]);
    walk_to(actor->site.tag[1]);tap(GH_USE);
    walk_to(actor->site.terminal);tap(GH_USE);
    CHECK(actor->work_finished && actor->jobs_completed==1);
    tap(GH_RESTART);CHECK(!actor->physics.prop_count && !actor->physics.stacked[8]);
}
static void cargo_launch(void)
{
    /* Sweep both directions, every material, above/below the support and
       at the exact approach plane. Repeated overlap cannot damage it. */
    for(int face=-1;face<=1;face+=2)for(int material=0;material<4;++material){
        GhPhysics p={0};
        gh_phys_frame(&p,300,GH_GROUND,GH_MAT_BRICK);
        int side=face>0?0:1;
        int sx=300+(side?18:-18),x=sx-face*10;
        gh_phys_prop(&p,x,GH_GROUND,material);
        CHECK(!gh_phys_launch_prop(&p,x-face*20,GH_GROUND,-face));
        CHECK(gh_phys_launch_prop(&p,x-face*20,GH_GROUND,face));
        CHECK(p.props[0].hp==2 && p.props[0].vx*face>=60);
        gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(p.frame.hp[side]==1 && p.frame.hp[1-side]==2);
        CHECK(p.props[0].vx*face<0);
        CHECK(p.props[0].hp==(material==GH_MAT_GLASS?1:2));
        for(int k=0;k<30;++k)gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(p.frame.phase==GH_FRAME_STANDING && p.frame.hp[side]==1);
        /* A second independent projectile tips the same support. */
        gh_phys_prop(&p,x,GH_GROUND,GH_MAT_WOOD);
        GhBody *b=&p.props[p.prop_count-1];
        b->vx=(int16_t)(face*80);b->vy=-24;p.active=1;
        gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(p.frame.phase==GH_FRAME_TIPPING && !p.frame.hp[side]);
        for(int k=0;k<140;++k)gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(p.frame.phase==GH_FRAME_RUIN);
        gh_phys_clear(&p);gh_phys_frame(&p,300,GH_GROUND,GH_MAT_BRICK);
        gh_phys_prop(&p,x,GH_GROUND-55,material);
        CHECK(gh_phys_launch_prop(&p,x-face*20,GH_GROUND-55,face));
        gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
        CHECK(p.frame.hp[side]==2 && p.frame.hp[1-side]==2);
    }
    /* Real input, separate from the ordinary attack and mission tags. */
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);tap(GH_USE);
    break_work_gate(0);
    walk_to(actor->physics.frame_b.x-28);
    hold(GH_RIGHT,1);hold(0,1);
    CHECK(gh_can_launch_cargo(actor));
    int tags=actor->work_tags,gates=actor->work_hits[0];
    hold(GH_USE|GH_PUNCH,1);
    CHECK(actor->punch_ticks && actor->physics.props[0].hp==2);
    CHECK(actor->physics.props[0].vx>48);
    CHECK(actor->work_tags==tags && actor->work_hits[0]==gates && !actor->work_hits[1]);
    hold(0,40);
    tap(GH_RESTART);
    CHECK(!actor->physics.active && !actor->physics.prop_count);
}
static void aerial_slam(void)
{
    GhPhysics p={0};
    gh_phys_prop(&p,100,GH_GROUND,GH_MAT_WOOD);
    gh_phys_prop(&p,124,GH_GROUND,GH_MAT_METAL);
    gh_phys_prop(&p,125,GH_GROUND,GH_MAT_GLASS);
    gh_phys_prop(&p,100,GH_ROOF,GH_MAT_BRICK);
    CHECK(gh_phys_slam(&p,100,GH_GROUND,GH_GROUND,1)==2);
    CHECK(!p.props[0].hp && !p.props[1].hp && p.props[2].hp && p.props[3].hp);
    CHECK(gh_phys_slam(&p,100,GH_GROUND,GH_GROUND,1)==0);
    gh_phys_clear(&p);
    gh_phys_frame(&p,420,GH_GROUND,GH_MAT_WOOD);gh_phys_loft(&p,GH_MAT_METAL);
    int deck=gh_phys_deck_y(&p.loft);
    gh_phys_prop(&p,420,deck,GH_MAT_GLASS);
    CHECK(gh_phys_slam(&p,420,deck,GH_GROUND,1)==2);
    CHECK(!p.props[0].hp && p.loft.hp[1]==1 && p.frame.phase==GH_FRAME_STANDING);
    CHECK(gh_phys_slam(&p,420,deck,GH_GROUND,1)==1);
    CHECK(p.loft.phase==GH_FRAME_TIPPING);
    for(int k=0;k<150;++k)gh_phys_tick(&p,928,GH_GROUND,GH_ROOF,1,0,-1);
    CHECK(p.loft.phase==GH_FRAME_RUIN && p.frame.phase==GH_FRAME_RUIN);
    /* Real controller path: jumping alone is unchanged; the held Jump
       + fresh Punch chord accelerates a descent and smashes nearby cargo. */
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);tap(GH_USE);
    break_work_gate(0);
    walk_to(actor->physics.frame_b.x);
    int gates=actor->work_hits[0],tags=actor->work_tags;
    hold(GH_JUMP,8);
    CHECK(gh_can_slam(actor) && !actor->slam_active && !actor->grounded);
    hold(GH_JUMP|GH_PUNCH,1);
    CHECK(actor->slam_active && actor->vy>=GH_SLAM_SPEED);
    hold(0,20);
    CHECK(actor->grounded && !actor->slam_active);
    CHECK(!actor->physics.props[0].hp && !actor->physics.props[1].hp);
    CHECK(actor->work_hits[0]==gates && !actor->work_hits[1] && actor->work_tags==tags);
    tap(GH_RESTART);
    CHECK(!actor->slam_ticks && !actor->slam_active);
}
static void contact_contracts(void)
{
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);
    CHECK(actor->board_open && actor->job_selected==0);
    int x=actor->x;
    tap(GH_LEFT);CHECK(actor->job_selected==4999 && actor->x==x);
    tap(GH_RIGHT);CHECK(actor->job_selected==0);
    tap(GH_JUMP);CHECK(actor->job_selected==500);
    tap(GH_PUNCH);CHECK(!actor->board_open);
    tap(GH_USE);CHECK(actor->board_open && actor->job_selected==500);
    /* All ten themes and five objective modes, reached with actual input. */
    for(int n=0;n<10;++n){
        int target=n*500+(n%5)*100+n;
        while(actor->job_selected/500!=target/500)tap(GH_JUMP);
        while(actor->job_selected!=target)tap(actor->job_selected<target?GH_RIGHT:GH_LEFT);
        tap(GH_USE);CHECK(actor->area==GH_WORKSITE && !actor->work_story && actor->work_id==target);
        finish_worksite();
        CHECK(actor->jobs_completed==n+1 && gh_contact_done(actor,target));
        CHECK(actor->story_done==2);
        tap(GH_USE);CHECK(actor->area==GH_WHARF);
        tap(GH_USE);CHECK(actor->board_open);
    }
    int last=actor->job_selected;
    tap(GH_USE);finish_worksite();
    CHECK(actor->jobs_completed==10 && gh_contact_done(actor,last));
    tap(GH_USE);tap(GH_RESTART);
    CHECK(actor->jobs_completed==0 && !gh_contact_done(actor,last) && !actor->story_done);
}
static void contact_mastery(void)
{
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);tap(GH_USE);
    for(int replay=0;replay<3;++replay){
        break_work_gate(0);take_roof_tag();break_work_gate(1);
        walk_to(actor->site.tag[1]);tap(GH_USE);
        walk_to(gh_bonus_x(&actor->site));
        CHECK(!actor->work_bonus);
        if(replay){
            jump_signal(gh_bonus_x(&actor->site),gh_bonus_height(&actor->site));
            CHECK(actor->work_bonus);
        }
        walk_to(actor->site.terminal);tap(GH_USE);
        CHECK(actor->work_finished && actor->jobs_completed==1);
        CHECK(actor->jobs_mastered==!!replay && gh_contact_mastered(actor,0)==!!replay);
        tap(GH_USE);tap(GH_USE);tap(GH_USE);
    }
    tap(GH_RESTART);CHECK(!actor->jobs_mastered && !gh_contact_mastered(actor,0));
}

static void collapse_with_input(int center)
{
    walk_to(center-38);
    hold(GH_RIGHT,1);hold(0,1);
    tap(GH_PUNCH);tap(GH_PUNCH);
    hold(0,100);
}
static void contact_wrecking(void)
{
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);tap(GH_USE);
    for(int replay=0;replay<3;++replay){
        CHECK(!actor->heat.score && !actor->heat.combo);
        CHECK(actor->physics.prop_count==10);
        CHECK(actor->physics.frame.phase==GH_FRAME_STANDING &&
              actor->physics.frame_b.phase==GH_FRAME_STANDING);
        break_work_gate(0);
        if(replay){
            collapse_with_input(actor->physics.frame_b.x);
            CHECK(actor->physics.frame_b.phase==GH_FRAME_RUIN);
            CHECK(actor->heat.score>=250 && actor->best_heat>=actor->heat.score);
        }
        take_roof_tag();break_work_gate(1);
        if(replay){
            collapse_with_input(actor->physics.frame.x);
            CHECK(gh_wreck_ready(actor));
            CHECK(actor->heat.score>=500 && actor->best_heat>=actor->heat.score);
        }
        walk_to(actor->site.tag[1]);tap(GH_USE);
        walk_to(actor->site.terminal);tap(GH_USE);
        CHECK(actor->work_finished && actor->jobs_completed==1);
        CHECK(!actor->heat.timer && !actor->heat.combo);
        CHECK(actor->jobs_wrecked==!!replay && gh_contact_wrecked(actor,0)==!!replay);
        CHECK(!actor->jobs_mastered);
        tap(GH_USE);tap(GH_USE);tap(GH_USE);
    }
    CHECK(actor->best_heat>=500);
    tap(GH_RESTART);CHECK(!actor->jobs_wrecked && !gh_contact_wrecked(actor,0) && !actor->best_heat);
}
static const GhFrame *deck_reference(const GhPhysics *p,int xq,int oldq,int newq){
    if(!p->loft.phase||p->frame.phase!=GH_FRAME_STANDING)return 0;
    const GhFrame *best=0;
    for(int i=0;i<2;++i){
        const GhFrame *f=i?&p->loft:&p->frame;
        int y=gh_phys_deck_y(f)*GH_PHYS_Q;
        if(f->phase==GH_FRAME_STANDING && gh_phys_abs(xq-f->x*GH_PHYS_Q)<=22*GH_PHYS_Q &&
           oldq<=y && newq>=y && (!best || y<gh_phys_deck_y(best)*GH_PHYS_Q))best=f;
    }
    return best;
}
static void deck_lookup_parity(void){
    unsigned checked=0;
    GhPhysics p={0};
    gh_phys_frame(&p,420,GH_GROUND,GH_MAT_WOOD);
    gh_phys_loft(&p,GH_MAT_METAL);
    for(int base=GH_FRAME_NONE;base<=GH_FRAME_RUIN;++base)
    for(int loft=GH_FRAME_NONE;loft<=GH_FRAME_RUIN;++loft)
    for(int shift=-44;shift<=44;shift+=22)
    for(int tie=0;tie<=1;++tie){
        p.frame.phase=(uint8_t)base;p.loft.phase=(uint8_t)loft;
        p.loft.x=(int16_t)(p.frame.x+shift);
        p.loft.y=(int16_t)(tie?p.frame.y:p.frame.y-33*GH_PHYS_Q);
        for(int x=420-70;x<=420+70;x+=2)
        for(int q=0;q<4;++q){
            int oldq=(82+q*11)*GH_PHYS_Q+(x&3);
            int newq=oldq+64*GH_PHYS_Q;
            CHECK(gh_phys_deck(&p,x*GH_PHYS_Q,oldq,newq)==deck_reference(&p,x*GH_PHYS_Q,oldq,newq));
            ++checked;
        }
    }
    printf("DECK_LOOKUP_PARITY_PASS %u contacts and phase combinations\n",checked);
}
static void loft_traversal(void)
{
    reach_worksites();walk_to(GH_CONTACT_BOARD);tap(GH_USE);tap(GH_USE);
    for(int replay=0;replay<3;++replay){
        break_work_gate(0);take_roof_tag();break_work_gate(1);
        int x=actor->physics.frame.x;
        int lower=gh_phys_deck_y(&actor->physics.frame);
        int upper=gh_phys_deck_y(&actor->physics.loft);
        CHECK(GH_GROUND-lower<=42 && lower-upper<=42);
        walk_to(x);tap(GH_USE);CHECK(!actor->work_sky);
        tap(GH_JUMP);hold(0,70);
        CHECK(actor->grounded && actor->y==lower);
        if(replay!=1){
            tap(GH_JUMP);hold(0,70);
            CHECK(actor->grounded && actor->y==upper);
            tap(GH_USE);CHECK(actor->work_sky);
            hold(GH_RIGHT,30);hold(0,80);
            CHECK(actor->grounded && actor->y==GH_GROUND);
        }else{
            /* Break the upper uprights from the first floor. The falling
               upper beam overloads the lower floor, removing its support. */
            hold(GH_RIGHT,1);hold(0,1);tap(GH_PUNCH);tap(GH_PUNCH);
            hold(0,120);
            CHECK(actor->physics.loft.phase==GH_FRAME_RUIN &&
                  actor->physics.frame.phase==GH_FRAME_RUIN);
            CHECK(actor->grounded && actor->y==GH_GROUND && !actor->work_sky);
        }
        walk_to(actor->site.tag[1]);tap(GH_USE);
        walk_to(actor->site.terminal);tap(GH_USE);
        CHECK(actor->work_finished && actor->jobs_completed==1);
        CHECK(actor->jobs_sky==1 && gh_contact_sky(actor,0));
        tap(GH_USE);tap(GH_USE);tap(GH_USE);
    }
    tap(GH_RESTART);CHECK(!actor->jobs_sky && !gh_contact_sky(actor,0));
}
static int find_bench_invitation(void)
{
    int visit;
    for (visit = 0; visit < 8; visit++) {
        enter_bath();
        walk_to(GH_BATHER);
        if (strstr(gh_prompt(), "join")) break;
        CHECK(strstr(gh_prompt(), "kiss"));
        leave_bath();
    }
    CHECK(visit < 8);
    return visit;
}

static void rare_bench(void)
{
    /* Countdown at each visible beat: first dance, rocking dance, steam,
       farewell kiss, pat, and standing up. */
    static const int stages[] = {
        GH_BENCH_GREETING, GH_BENCH_REPLY, GH_BENCH_WELCOME, GH_BENCH_SETTLE, GH_BENCH_CORE,
        GH_BENCH_DANCE, GH_BENCH_ROCK, GH_BENCH_ROCK-76, GH_BENCH_STEAM, GH_BENCH_STEAM-132, GH_BENCH_STEAM-264,
        GH_BENCH_KISS, GH_BENCH_PAT, GH_BENCH_STAND,
        GH_BENCH_OUTRO, GH_BENCH_RETURN
    };
    int visit, invitations = 0;
    const char *caption;
    size_t stage;
    for (visit = 0; visit < 8; visit++) {
        enter_bath();
        walk_to(GH_BATHER);
        CHECK(strstr(gh_prompt(), "kiss") && !actor->bench_seen);
        leave_bath();
    }
    taste_broth();
    for (visit = 0; visit < 16; visit++) {
        int offered;
        enter_bath();
        walk_to(GH_BATHER);
        offered = strstr(gh_prompt(), "join") != NULL;
        if (offered) ++invitations;
        else CHECK(strstr(gh_prompt(), "kiss"));
        hold(0, 360);
        walk_to(GH_BATHER + 23);
        hold(GH_USE, 1);
        hold(GH_USE | GH_LEFT, 10);
        CHECK((strstr(gh_prompt(), "join") != NULL) == offered);
        CHECK(!actor->bench_ticks && !actor->bench_seen);
        leave_bath();
        if (visit == 7) CHECK(invitations == 1);
    }
    CHECK(invitations == 2);
    find_bench_invitation();
    hold(GH_USE, 1);
    CHECK(actor->bench_ticks == GH_BENCH_TOTAL && actor->bench_seen && !actor->kiss_ticks);
    CHECK(GH_BENCH_TOTAL==1356 && GH_BENCH_STEAM-GH_BENCH_KISS==360);
    int invitation_x=actor->x;
    caption = actor->message;
    for (stage = 0; stage < sizeof stages / sizeof stages[0]; ++stage) {
        hold(GH_USE, actor->bench_ticks - stages[stage] - 1);
        CHECK(actor->bench_ticks == stages[stage] + 1);
        CHECK(strcmp(actor->message, caption) == 0);
        hold(GH_USE, 1);
        CHECK(actor->message_ticks > 0 && strcmp(actor->message, caption) != 0);
        CHECK(strlen(actor->message)<=40); /* Single line at DS resolution. */
        if(stages[stage]==GH_BENCH_ROCK-76)CHECK(!strcmp(actor->message,"\"Closer,\" he murmurs."));
        if(stages[stage]>=GH_BENCH_CORE) CHECK(actor->x==invitation_x && actor->vx==0);
        else CHECK(actor->x < GH_BATHER && abs(actor->x - GH_BATHER) <= 12);
        caption = actor->message;
    }
    hold(GH_USE, actor->bench_ticks + 30);
    CHECK(!actor->bench_ticks && !actor->kiss_ticks && actor->bench_seen);
    hold(GH_RIGHT, 16);
    CHECK(actor->x > GH_BATHER && actor->won);
    walk_to(GH_BATHER);
    tap(GH_USE);
    CHECK(actor->kiss_ticks > 0 && !actor->bench_ticks);
    leave_bath();
    for (visit = 0; visit < 8; visit++) {
        enter_bath();
        walk_to(GH_BATHER);
        CHECK(strstr(gh_prompt(), "kiss") && actor->bench_seen);
        leave_bath();
    }
    tap(GH_RESTART);
    CHECK(!actor->won && !actor->bench_seen && !actor->bench_ticks);
}

static void skip_bench(void)
{
    int i;
    for (i = 0; i < 6; ++i) {
        taste_broth();
        find_bench_invitation();
        hold(GH_RIGHT, 1);
        hold(GH_RIGHT | GH_USE, 1);
        CHECK(actor->bench_ticks == GH_BENCH_TOTAL);
        hold(GH_RIGHT, 10);
        CHECK(actor->bench_ticks == GH_BENCH_TOTAL - 10);
        hold(0, 1);
        if (i == 0) {
            int start_x = actor->x;
            hold(GH_RIGHT, 1);
            CHECK(actor->x > start_x);
        } else {
            int checkpoint=i==4?GH_BENCH_GREETING-5:i==5?GH_BENCH_OUTRO-5:240+GH_BENCH_OUTRO;
            hold(0, actor->bench_ticks - checkpoint);
            CHECK(actor->bench_ticks == checkpoint);
            tap(i==2?GH_PUNCH:i==3?GH_JUMP:GH_USE);
            CHECK(!actor->kiss_ticks && !actor->punch_ticks && actor->grounded);
            CHECK(actor->walk_distance==0);
        }
        CHECK(!actor->bench_ticks && actor->bench_seen && actor->won && actor->shutter_hits == 3);
        leave_bath();
        tap(GH_RESTART);
        CHECK(!actor->bench_seen && !actor->won);
    }
}

/* Public gameplay path: no direct mutation of the actor or progression. */
static void nightlife(void){
    walk_to(GH_SILAS);tap(GH_USE);
    CHECK(actor->silas_visits==1 && strstr(actor->message,"Silas"));
    taste_broth();
    walk_to(GH_WHARF_DOOR);hold(0,50);tap(GH_USE);
    CHECK(actor->area==GH_WHARF);
    walk_to(GH_RAFE-8);tap(GH_USE);
    CHECK(actor->duel.active && actor->duel.tier==0);
    int x=actor->x,y=actor->y;
    for(int round=0;round<GH_DUEL_ROUNDS;++round){
        CHECK(actor->duel.round==round);
        while(actor->duel.tick<gh_duel_target(&actor->duel)-1)hold(0,1);
        unsigned action=gh_duel_expected(&actor->duel)==GH_DUEL_STRIKE?GH_PUNCH:GH_JUMP;
        hold(action,1);
        CHECK(actor->duel.score==round+1 && actor->duel.judged==1);
        CHECK(actor->x==x && actor->y==y);
        while(actor->duel.active && actor->duel.round==round)hold(0,1);
    }
    CHECK(!actor->duel.active && actor->duel.best[0]==8 && actor->duel.peak==8);
    walk_to(GH_RAFE-8);tap(GH_JUMP|GH_USE);
    CHECK(actor->duel.active && actor->duel.tier==1);
    tap(GH_USE);CHECK(!actor->duel.active && actor->duel.best[0]==8);
    walk_to(GH_RAFE-8);tap(GH_USE);
    CHECK(actor->duel.active && actor->duel.tier==0);
    hold(GH_PUNCH,2*gh_duel_period(&actor->duel));
    CHECK(actor->duel.score==0 && actor->duel.round>=2);
    tap(GH_USE);CHECK(!actor->duel.active);
    walk_to(GH_WHARF_EXIT);tap(GH_USE);walk_to(GH_SILAS);tap(GH_USE);
    CHECK(actor->duel.best[0]==8 && strstr(actor->message,"Coffee"));
    tap(GH_RESTART);CHECK(!actor->duel.best[0] && !actor->silas_visits && !actor->best_heat);
}
static void heat_scoring(void){
    GhHeat h={0};GhDuel d={0};
    gh_heat_step(&h,1,0);CHECK(h.score==100 && h.combo==1);
    gh_heat_step(&h,2,1);CHECK(h.score==1050 && h.combo==3);
    for(int i=0;i<GH_HEAT_WINDOW;++i)gh_heat_step(&h,2,1);
    CHECK(h.score==1050 && h.combo==0);
    gh_heat_step(&h,1,0);gh_heat_step(&h,2,1);CHECK(h.score==1050);
    gh_heat_step(&h,3,1);CHECK(h.score==1150 && h.combo==1);
    gh_heat_step(&h,10,3);CHECK(h.combo==5 && h.score<10000);
    int score=h.score;gh_heat_step(&h,100,100);CHECK(h.score==score);
    gh_duel_start(&d,1);CHECK(d.tier==0);
    for(int round=0;round<GH_DUEL_ROUNDS;++round){
        int period=gh_duel_period(&d);
        for(int tick=1;tick<=period;++tick)
            gh_duel_step(&d,tick==gh_duel_target(&d)?(unsigned)gh_duel_expected(&d):0);
    }
    CHECK(d.best[0]==8 && !d.active);
    gh_duel_start(&d,1);CHECK(d.tier==1);
    for(int round=0;round<GH_DUEL_ROUNDS;++round){
        int period=gh_duel_period(&d);
        for(int tick=1;tick<=period;++tick)
            gh_duel_step(&d,tick==gh_duel_target(&d)?(unsigned)gh_duel_expected(&d):0);
    }
    CHECK(d.best[1]==8 && !d.active);
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        { "profile", profile_geometry }, { "stride", market_stride },
        { "jump_buffer", forgiving_jumps }, { "stalls", stalls }, { "shutter", shutter_and_roof },
        { "sling", sling_and_pot }, { "sling_preview", sling_preview },
        { "barrier_feedback", barrier_feedback }, { "physics", physical_wreckage }, { "shard_mask", shard_fast_path }, { "shard_flight", shard_flight_parity }, { "ragdoll", active_ragdoll }, { "collapse", support_collapse }, { "bathhouse", bathhouse },
        { "controls", edge_inputs }, { "encounters", bath_encounters },
        { "wharf", wharf_route }, { "fog_bell", wharf_fog_bell }, { "catalog", district_catalog },
        { "campaign", story_campaign }, { "wreck_links", wreck_between_sectors }, { "patrol_catalog", patrol_catalog }, { "patrol_clock", patrol_clock }, { "contacts", contact_contracts }, { "seek", contact_seek_test }, { "pace", contact_pace }, { "cargo_idle", cargo_idle_parity }, { "dense_cargo", dense_cargo_parity }, { "slam", aerial_slam }, { "stacks", stacked_cargo }, { "launch", cargo_launch }, { "mastery", contact_mastery }, { "wreck", contact_wrecking }, { "loft", loft_traversal }, { "deck_lookup", deck_lookup_parity },
        { "bench", rare_bench }, { "skip", skip_bench },
        { "nightlife", nightlife }, { "heat", heat_scoring }, { "crisis_catalog", crisis_catalog }
    };
    size_t i;
    int ran = 0;
    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        if (argc > 1 && strcmp(argv[1], cases[i].name) != 0) continue;
        gh_init();
        actor = gh_state();
        if (!actor) return EXIT_FAILURE;
        cases[i].run();
        ++ran;
        printf("passed %s\n", cases[i].name);
    }
    return ran ? EXIT_SUCCESS : EXIT_FAILURE;
}
