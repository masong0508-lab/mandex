/* Play the console jobs with only controller input. Check the actual TA
   submissions, including faces crossing the near plane during a walk. */
#include "yard.h"
#include <kos.h>
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../core/scene_text.h"
#include "../core/sling_hands.h"

/* Exercise the geometry that is culled under the normal outfit too.
   The same surface list has to fit the browser's fixed vertex buffer. */
static int panels,has_belt,has_shades,hand_mesh;
static inline void sling_quad(SlingPoint a,SlingPoint b,SlingPoint c,SlingPoint d,unsigned rgb){
    SlingPoint corners[]={a,b,c,d};
    for(int i=0;i<4;i++){
        SlingPoint q=corners[i];
        if(hand_mesh)assert(fabsf(q.x)<190 && fabsf(q.y)<150 && fabsf(q.z)<24);
        else assert(fabsf(q.x)<32 && fabsf(q.y)<32 && fabsf(q.z)<32);
    }
    /* In flight the front of the waistband turns away from the camera. */
    has_belt|=rgb==0xffafa4 || rgb==0xed4b78 || rgb==0xff87a0 || rgb==0xff7696;
    has_shades|=rgb==0x231e32;
    panels++;
}
static void wardrobe_test(void){
    hand_mesh=1;
    for(int j=0;j<3;j++)for(int i=0;i<=10;i++){
        SlingPose pose={0};
        panels=0;
        sling_hands(&pose,i*.1f,0xd23842,0,j==0?.55f:j==1?1.333f:2.3f);
        assert(panels>=140 && panels<=384);
    }
    hand_mesh=0;
    for(int row=0;row<6;row++)for(int i=0;i<9;i++){
        SlingPoint p=sling_fit(row,i,1,0),q=sling_fit(row,i,-1,0),t=sling_fit(row,i,1,1);
        assert(p.x==-q.x && p.y==q.y && p.z==q.z);
        if(!i || i==8)assert(!p.x && !t.x);
        if(!row)assert(p.x==t.x && p.y==t.y && p.z==t.z);
        else assert(t.x>=p.x && fabsf(t.z)>fabsf(p.z));
    }
    for(unsigned set=0;set<=SLING_CLASSIC;set++)for(int i=0;i<=20;i++){
        float u=i/20.f;
        SlingPose p={.lean=u,.inflate=1-u};
        p.belly.x=p.towel.x=3*u-1.5f;
        p.hip.x=-p.belly.x;
        panels=has_belt=has_shades=0;
        sling_dress(&p,1-u,i%2,0xd23842,0,set);
        assert(panels>80 && panels<=384);
        assert(has_belt==!!(set&SLING_TRUNKS));
        assert(has_shades==!!(set&SLING_SHADES));
    }
}

static Yard y;
static int frames,uploads,vertices,strip,peak,headers,dustPass,translucent;
static unsigned cues;
static uint16_t vram[256*256],relief[256*256];
static int textureAllocations;
static int bumpUploads,bumped,bumpFrame,bumpPeak,isBump;
static int inspect;
static unsigned coeff[128],profiles;
static unsigned watchedColor,watchedVertices;
static uint64_t frameHash;
static int morton(int x,int y){
    int t=0;
    for(int i=0;i<8;i++)t|=((y>>i&1)|((x>>i&1)<<1))<<(2*i);
    return t;
}

void gh_text(uint16_t *dst,int x,int y0,const char *label,uint16_t c,int scale){
    (void)dst;(void)c;
    assert(x>=0 && y0>=0 && y0+scale*7<=192);
    for(;*label;label++,x+=6*scale)assert(x+5*scale<=256);
}
pvr_ptr_t pvr_mem_malloc(size_t bytes){
    assert(bytes==sizeof vram && textureAllocations<2);
    return textureAllocations++?relief:vram;
}
void pvr_txr_load(const void *src,pvr_ptr_t dst,uint32 bytes){
    if(dst==relief){
        assert(!bumpUploads++ && bytes==sizeof relief);
        int raised=0,flat=0;
        for(unsigned i=0;i<256*256;i++){
            int s=((const uint16_t*)src)[i]>>8;
            if(s==255)flat++;
            if(s<210)raised++;
        }
        assert(raised>500 && flat>500);
        /* y=4 sits on the upper cornice step (twiddled index 16). */
        const uint16_t *height=src;
        assert((height[16]>>8)<255);
        /* Opposing slopes of a recessed brick joint must differ by half
           a turn. Smooth glass and concrete faces must stay flat. */
        unsigned l=height[morton(64+14,32+4)],r=height[morton(64+18,32+4)];
        assert((l>>8)<240 && (r>>8)==(l>>8));
        assert(((l-r)&255)>=127 && ((l-r)&255)<=129);
        assert((height[morton(64+10,16)]>>8)==255);
        assert((height[morton(64+7,64+5)]>>8)==255);
        /* Wood board joins, tile grout and concrete panels all contain
           actual normal slopes, with the middle of a tile left smooth. */
        assert((height[morton(128+10,1)]>>8)<255);
        assert((height[morton(128+1,32+8)]>>8)<255);
        assert((height[morton(128+8,32+8)]>>8)==255);
        assert((height[morton(128+1,64+12)]>>8)<255);
        return;
    }
    assert(!uploads++ && dst==vram && src && bytes==sizeof vram);
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *ctx,int list,int format,int w,int h,
                      pvr_ptr_t texture,int filter){
    if(texture==relief){
        assert(list==PVR_LIST_TR_POLY && filter==PVR_FILTER_BILINEAR);
        assert(format==PVR_TXRFMT_BUMP && w==256 && h==256);
        ctx->txr.ptr=texture;return;
    }
    assert(list==PVR_LIST_OP_POLY && filter==PVR_FILTER_NONE);
    assert(format==(PVR_TXRFMT_ARGB1555|PVR_TXRFMT_NONTWIDDLED));
    assert(w==256 && h==256 && texture==vram);
    ctx->txr.ptr=texture;
}
void pvr_poly_cxt_col(pvr_poly_cxt_t *ctx,int list){
    assert(list==PVR_LIST_TR_POLY);
    ctx->txr.ptr=NULL;
}
void pvr_poly_compile(pvr_poly_hdr_t *h,pvr_poly_cxt_t *ctx){
    h->ptr=ctx->txr.ptr;
    if(h->ptr==relief){
        assert(ctx->gen.specular && ctx->blend.src==PVR_BLEND_ZERO && ctx->blend.dst==PVR_BLEND_SRCALPHA);
        assert(ctx->depth.write==PVR_DEPTHWRITE_DISABLE && ctx->depth.comparison==PVR_DEPTHCMP_GEQUAL);
    }
}
void pvr_wait_ready(void){}
void pvr_scene_begin(void){vertices=headers=bumpFrame=0;frameHash=UINT64_C(1469598103934665603);}
void pvr_list_begin(int type){
    translucent=type==PVR_LIST_TR_POLY;
    assert(translucent || type==PVR_LIST_OP_POLY);
    headers=0;
}
int pvr_prim(void *data,int size){
    if(!headers || (translucent && isBump && size==(int)sizeof(pvr_poly_hdr_t) && bumpFrame)){
        assert(size==(int)sizeof(pvr_poly_hdr_t));
        void *src=((pvr_poly_hdr_t *)data)->ptr;
        isBump=src==relief;
        assert(translucent?(src==NULL || isBump):src==vram);
        headers=1;
        return 0;
    }
    headers++;
    assert(size>0 && size%32==0 && size<=512*32 && (uintptr_t)data%32==0);
    const unsigned char *raw=data;
    for(int i=0;i<size;i++){frameHash^=raw[i];frameHash*=UINT64_C(1099511628211);}
    pvr_vertex_t *v=data;
    for(int i=0;i<size/32;i++,v++){
        assert(isfinite(v->x) && isfinite(v->y) && v->z>0 && v->z<=8);
        assert(v->u>=0 && v->u<=1 && v->v>=0 && v->v<=1);
        if(watchedColor&&!translucent&&(v->argb&0xffffff)==watchedColor)watchedVertices++;
        if(isBump){
            assert(v->oargb && !y.board && !(y.settings&Y_NO_BUMP));
            if(inspect){
                unsigned k1=v->oargb>>24,k2=(v->oargb>>16)&255,k3=(v->oargb>>8)&255;
                /* K2 and K3 are projections of the same light budget. */
                assert(abs((int)(k2*k2+k3*k3)-(int)((255-k1)*(255-k1)))<=225);
                assert(bumpFrame<128);
                coeff[bumpFrame]=v->oargb;
                int u=(int)(256*v->u),t=(int)(256*v->v);
                int id=u>=128?(t<32?7:t<64?8:9):u<64?(t<64?0:3):t<32?1:t<64?2:t<80?4:t<96?5:6;
                profiles|=1u<<id;
                if(strip)assert(coeff[bumpFrame-1]==v->oargb);
            }
            assert(++bumpFrame<=32*4);bumped++;
            if(bumpFrame>bumpPeak)bumpPeak=bumpFrame;
        }else if(translucent){assert((v->argb>>24)<255);dustPass++;}
        ++strip;++vertices;
        if(v->flags==PVR_CMD_VERTEX_EOL){
            assert(strip>=3 && strip<=5);strip=0;
        }else assert(v->flags==PVR_CMD_VERTEX);
    }
    return 0;
}
void pvr_list_finish(void){assert(!strip && headers>=2);}
void pvr_scene_finish(void){
    assert(vertices>200 && vertices<12000);
    if(vertices>peak)peak=vertices;
    ++frames;
}
static void run(int n,unsigned keys,int x,int vertical){
    while(n--){
        yard_update(&y,(YardPad){1,x,vertical,keys},1);
        cues|=y.events;
        assert(y.count<=Y_BODIES);
        assert(fabsf(y.pose.belly.x)<=1.5f && fabsf(y.pose.hip.x)<=1.5f);
        assert(fabsf(y.pose.sway.x)<=1.5f && fabsf(y.pose.towel.x)<=1.5f);
        if(y.active)yard_draw(&y);
    }
}
static void hold(int n,unsigned keys){run(n,keys,0,0);}
static void begin(int express){
    yard_enter(&y,(YardPad){.connected=1,.keys=Y_A});
    hold(3,Y_A);
    assert(y.board && !y.time);
    hold(1,express?Y_DOWN:0);hold(1,Y_A);hold(1,Y_A);
    assert(y.active && !y.board && y.express==express && y.eye.y==1.86f);
    assert(y.target==y.tram && !y.score);
}
static void bridge(int side){
    begin(0);
    run(6,0,127*side,127);run(9,0,0,127);
    assert(y.target==y.bridge+(side>0));
    hold(45,Y_X);
    Piece *deck=&y.body[y.bridge+2];
    assert(y.held>=0 && y.body[y.held].kind==Y_PIER);
    assert(deck->state==Y_FIXED && deck->roll*side<0 && !y.trainDown);
    assert(fabsf(deck->p.y-side*5*sinf(deck->roll)-5.65f)<.001f);
    assert(fabsf(deck->p.x-side*5*cosf(deck->roll)+side*5)<.001f);
    hold(100,Y_X);
    assert(deck->state!=Y_FIXED && y.trainDown);
    assert(y.body[y.bridge+(side<0)].state==Y_FIXED);
}
static void foundry(int reverse){
    yard_enter(&y,(YardPad){.connected=1});
    hold(1,Y_DOWN);hold(1,0);hold(1,Y_DOWN);hold(1,Y_A);hold(1,0);
    assert(y.job==Y_FOUNDRY && y.target==y.weight && !y.rung);
    cues=0;
    hold(45,Y_X);assert(y.held==y.weight);
    if(reverse){
        hold(100,0); /* A straight throw passes between the bells. */
        assert(!y.rung && !y.done);
        hold(55,Y_X);assert(y.held==y.weight);
    }
    run(reverse?3:4,Y_X,reverse?127:-127,0);
    run(4,Y_X,0,127);hold(24,Y_X);hold(65,0);
    assert(!y.done && y.rung==(reverse?2:1));
    assert(y.building[reverse?5:2].standing==0);
    Piece *bell=y.body+y.bell+reverse;
    float dy=10.8f-bell->p.y,dz=bell->offset-bell->p.z;
    assert(fabsf(dz)>.1f && fabsf(dy*dy+dz*dz-36)<.001f);
    hold(50,Y_X);assert(y.held==y.weight);
    run(7,Y_X,reverse?-127:127,0);hold(28,Y_X);hold(100,0);
    assert(y.done && y.rung==3 && !y.building[2].standing && !y.building[5].standing);
    assert((cues&(1<<Y_LOW)) && (cues&(1<<Y_HIGH)) && (cues&(1<<Y_WIN)));
    hold(1,Y_START);hold(1,Y_X);hold(1,0);
    assert(!y.rung && !y.score && !y.done && y.job==Y_FOUNDRY);
    run(4,0,-127,127);assert(y.target==y.bell);
    hold(12,Y_X);hold(20,Y_B);
    assert(y.held<0 && !y.rung && y.body[y.bell].state==Y_FIXED);
}
static void relay(void){
    begin(0);
    Piece *incoming=&y.body[y.count-2],*rest=&y.body[y.count-1];
    incoming->state=Y_LOOSE;incoming->age=.25f;incoming->thrown=1;
    incoming->p=(Vec){0,1,-7};incoming->v=(Vec){0,-14,30};
    rest->state=Y_REST;rest->p=(Vec){0,.5f,-5.9f};
    hold(1,0);
    assert(rest->state==Y_LOOSE && rest->v.z>15 && rest->v.y>2 && rest->thrown);
    assert(incoming->v.z<20 && !y.score && (y.events&(1<<Y_IMPACT)));
}
static void body_job(int job){
    yard_enter(&y,(YardPad){.connected=1});
    for(int i=0;i<job;i++){hold(1,Y_DOWN);hold(1,0);}
    hold(1,Y_A);hold(2,0);
    assert(y.job==job && !y.tools && !y.used && !y.flying);
}
static void body_jobs(void){
    yard_enter(&y,(YardPad){.connected=1});
    hold(1,Y_PULSE);
    assert(!y.tools && !y.unlocked);
    body_job(Y_NIGHT);
    hold(45,Y_X);assert(y.charge==1 && !y.used && y.held<0);
    hold(5,0);assert(y.flying && y.eye.z>-13);
    hold(155,0);assert(y.trainDown && !y.done);
    run(16,0,0,127);hold(45,Y_X);hold(240,0);
    assert(y.towerDown && y.done && y.unlocked && !y.tools);
    assert(y.fragments.count>0 && y.fragments.count<=YF_CAP);
    int settled=0;
    for(int i=0;i<y.fragments.count;i++){
        YFragment *f=&y.fragments.body[i];
        assert(isfinite(f->p.x)&&isfinite(f->p.y)&&isfinite(f->p.z));
        settled+=f->state==2;
    }
    assert(settled>0);
    body_job(Y_FOUNDRY);
    run(4,0,-127,0);hold(45,Y_X);hold(130,0);
    assert(y.rung==1);
    run(9,0,127,0);run(4,0,0,127);hold(45,Y_X);hold(160,0);
    assert(y.rung==3 && y.done);
    body_job(Y_DAWN);
    hold(45,Y_X);hold(150,0);
    assert(y.delivered && y.done);
    hold(1,Y_START);hold(1,Y_PULSE);hold(1,0);
    assert(y.tools && y.unlocked);
}
static void body_motion(void){
    body_job(Y_NIGHT);
    assert(!y.pose.show && !y.pose.belly.x && !y.pose.hip.x);
    hold(1,Y_A);
    assert(y.pose.belly.x<y.pose.hip.x && y.pose.hip.x<0);
    hold(1,Y_START);
    float b=y.pose.belly.x,h=y.pose.hip.x;
    hold(12,0);assert(y.board && y.pose.belly.x==b && y.pose.hip.x==h);
    hold(1,Y_A);hold(56,0);
    assert(y.eye.y==1.86f && y.pose.show>0 && fabsf(y.pose.belly.x)>.02f);
    hold(180,0);
    assert(y.pose.show<=0 && fabsf(y.pose.hip.x)<.001f && fabsf(y.pose.belly.x)<.001f);
    hold(45,Y_X);hold(1,0);
    assert(y.pose.lean>0 && y.pose.belly.x<-.2f && y.pose.towel.x<0);
    /* A falling pose with no pre-existing motion has no spring load. */
    SlingPose p={.vy=2,.airborne=1};
    sling_step(&p,1.f/60,0,1.9f,0,0,1,6,1,0,1,0,0);
    assert(fabsf(p.hip.v)<.0001f && fabsf(p.belly.v)<.0001f);
}
static void docks(void){
    for(int dir=-1;dir<=1;dir+=2){
        body_job(Y_DOCKS);
        int start=y.bridge+(dir>0?5:0);
        run(6,0,dir*127,0);hold(45,Y_X);hold(26,0);
        assert(y.body[start].spin>0 && y.body[start+1].state==Y_FIXED);
        hold(240,0);
        assert(y.lanes==(dir<0?1:2) && !y.towerDown && !y.done);
        for(int k=0;k<5;k++)assert(y.body[start+k].hits==1);
        run(15,0,-dir*127,0);hold(45,Y_X);hold(445,0);
        assert(y.lanes==3 && y.done && y.towerDown);
    }
    /* Splat can catch both lanes with one splash. */
    body_job(Y_DOCKS);
    assert(y.cleared==(1<<Y_DOCKS) && !y.lanes && !y.done);
    for(int i=0;i<3;i++){hold(1,Y_PULSE);hold(1,0);}
    assert(y.power==Y_SPLAT);
    run(6,0,-127,0);hold(45,Y_X);hold(520,0);
    assert(y.done && y.lanes==3 && y.towerDown && y.used==(1<<Y_SPLAT));
    /* A fast piece of cargo can trip the first catch, too. */
    body_job(Y_DOCKS);
    Piece *box=y.body+y.count-1;
    box->p=(Vec){-3.5f,3,-3.1f};box->v=(Vec){0,0,22};box->state=Y_LOOSE;box->age=.2f;
    hold(1,0);assert(y.body[y.bridge].spin>0 && box->v.z<0);
    hold(360,0);assert(y.lanes==1 && !y.done);
}
static void powers(void){
    for(int i=1;i<Y_POWERS;i++){
        body_job(Y_NIGHT);
        for(int j=0;j<i;j++){hold(1,Y_PULSE);hold(1,0);}
        assert(y.power==i);
        hold(45,Y_X);hold(1,0);
        assert(y.flying && y.flight==i && y.used==(1<<i) && !y.power);
        if(i==Y_TURBO)assert(y.velocity.z>42);
        if(i==Y_TOWEL)assert(y.velocity.y>17.55f);
        if(i==Y_BEANS || i==Y_BURP){
            hold(1,Y_X);assert(y.airAction && !y.diving);
            if(i==Y_BEANS)assert(y.velocity.z>48);
            hold(1,0);
        }
        hold(4,0);hold(1,Y_X);assert(y.diving && y.velocity.y<0);
        hold(40,0);assert(!y.flying && y.eye.y==1.86f);
        for(int j=0;j<Y_POWERS;j++){
            hold(1,Y_PULSE);hold(1,0);assert(y.power!=i);
        }
    }
    body_job(Y_NIGHT);
    hold(1,Y_PULSE);hold(1,0);hold(1,Y_PULSE);hold(1,0);
    assert(y.power==Y_TOWEL);
    hold(26,Y_X);hold(1,Y_X|Y_B);hold(2,0);
    assert(!y.charge && !y.charging && !y.flying && !y.used && y.power==Y_TOWEL && y.pose.show<=0);
    hold(45,Y_X);hold(12,Y_RIGHT);
    assert(y.eye.x>.5f && y.velocity.x>5 && y.flying);
    body_job(Y_NIGHT);
    hold(1,Y_B);assert(y.fist>0 && !y.score); /* tram is out of arm's reach */
    hold(1,0);hold(20,Y_X);hold(1,Y_START);hold(1,Y_A);hold(1,0);
    assert(!y.flying && !y.used && !y.charge);
    body_job(Y_NIGHT);
    hold(26,Y_LEFT);hold(21,Y_UP);run(29,0,0,127);
    hold(1,Y_B);
    assert(y.fist>0 && y.score>=100 && y.body[y.carsEnd].state==Y_LOOSE);
}
static void impacts(void){
    body_job(Y_NIGHT);
    Piece *a=&y.body[y.count-2],*b=&y.body[y.count-1];
    a->state=b->state=Y_LOOSE;a->age=b->age=.25f;a->thrown=1;
    a->p=(Vec){-.15f,3,-9.48f};b->p=(Vec){.15f,3,-8.52f};
    a->v=(Vec){2,0,12};b->v=(Vec){2,0,-6};
    hold(1,0); /* Across a depth band, equal mass and equal tangent speed. */
    assert(fabsf(a->v.z+b->v.z-6)<.001f && fabsf(b->v.z-a->v.z-3.96f)<.001f);
    assert(a->v.x==2 && b->v.x==2 && b->thrown && !y.score);
    assert(a->spin*b->spin<0 && (y.events&(1<<Y_IMPACT)));
    float vz=a->v.z;
    hold(1,0);assert(a->v.z==vz);
    body_job(Y_NIGHT);
    a->state=Y_LOOSE;a->p=(Vec){0,.5f,-9};a->v=(Vec){6,0,0};
    hold(1,0);assert(a->state==Y_LOOSE && a->v.x>5 && a->v.x<6);
    hold(40,0);assert(a->state==Y_REST && a->p.x>1 && a->v.x==0 && a->v.y==0);
    b->state=Y_LOOSE;b->p=(Vec){0,5,39.99f};b->v=(Vec){4,0,8};
    hold(1,0);assert(b->v.z<0 && b->v.x==4 && b->p.z==40);
}
static void board_options(void){
    y=(Yard){0};
    yard_enter(&y,(YardPad){.connected=1});
    hold(1,Y_RIGHT);hold(1,0);assert(y.board==2);
    hold(4,Y_A);hold(1,0);assert(y.settings==Y_HIDE_MODEL && !y.time);
    hold(1,Y_DOWN);hold(1,Y_A);assert(y.settings==(Y_HIDE_MODEL|Y_NO_CAMERA));
    hold(1,Y_DOWN);hold(1,0);hold(1,Y_DOWN);hold(1,Y_A);
    assert(y.option==3 && (y.settings&Y_NO_BUMP));
    hold(1,Y_B);hold(1,Y_A);
    int initial=bumped;
    hold(8,0);assert(!y.board && bumped==initial && y.time>0);
    float paused=y.time;
    hold(1,Y_START);hold(1,Y_RIGHT);hold(1,Y_A);
    assert(!(y.settings&Y_NO_BUMP));
    hold(1,Y_RIGHT);hold(1,0);assert(y.board==3 && y.time==paused);
    hold(1,Y_B);hold(1,0);assert(y.board==1 && y.active);
    hold(1,Y_DOWN);hold(1,Y_A);hold(1,0);assert(y.job==Y_DAWN);
    assert(y.settings==(Y_HIDE_MODEL|Y_NO_CAMERA));
    hold(45,Y_X);hold(180,0);assert(y.done);
    hold(1,Y_Y);hold(1,Y_FOCUS);hold(1,0);
    assert(!y.board && y.job==Y_FOUNDRY && !y.done);
    assert(y.settings&Y_HIDE_MODEL);
    hold(1,Y_START);hold(1,Y_B);hold(1,0);
    yard_enter(&y,(YardPad){.connected=1});
    assert(y.settings&Y_HIDE_MODEL);
}
static void street_damage(void){
    y=(Yard){0};
    body_job(Y_ARCADE);
    hold(45,Y_X);hold(70,0);
    assert(y.cutaway>0 && y.building[0].direction);
    assert(y.dustCount && y.chip>0 && dustPass>0);
    run(1,0,127,0);assert(!y.cutaway);
    hold(420,0);
    int rubble=0,lamps=0;
    for(int i=0;i<y.building[0].end;i++)if(y.body[i].state==Y_REST){
        Piece *b=y.body+i;
        float floor=0;
        if(b->support){
            assert(b->support<=y.count);
            Piece *o=y.body+b->support-1;
            assert(o->state==Y_FIXED && o->kind==Y_ROOM);
            assert(fabsf(b->p.x-o->p.x)<=b->r.x+o->r.x);
            assert(fabsf(b->p.z-o->p.z)<=b->r.z+o->r.z);
            floor=o->p.y+o->r.y;
        }
        assert(b->p.y>=floor+b->r.y && b->p.y<floor+3);
        if(fabsf(b->tilt)>.01f)rubble++;
    }
    for(int i=0;i<Y_LAMPS;i++)if(y.lamp[i]>1.4f)lamps++;
    assert(rubble>5 && lamps>0);
    hold(1,Y_START);hold(1,Y_X);hold(1,0);
    assert(!y.dustCount && !y.cutaway);
    for(int i=0;i<Y_LAMPS;i++)assert(!y.lamp[i]);
}
static void crossing_jobs(void){
    y=(Yard){0};
    yard_enter(&y,(YardPad){.connected=1});
    hold(1,Y_UP);assert(y.cursor==Y_RUSH);
    hold(1,Y_DOWN);assert(y.cursor==0);
    for(int dir=-1;dir<=1;dir+=2){
        body_job(Y_ARCADE);
        if(dir>0)run(8,0,127,0);
        hold(45,Y_X);hold(235,0);
        assert(!y.done && y.progress==(dir<0?1:2));
        run(26,0,-dir*127,0);
        hold(45,Y_X);hold(280,0);
        assert(y.done && y.progress==3);
    }
    body_job(Y_RUSH);
    Piece *taxi=&y.body[y.carsEnd+1];
    assert(taxi->kind==Y_VAN && taxi->v.z>1);
    float taxiZ=taxi->p.z;
    assert(y.cleared==(1<<Y_ARCADE));
    hold(45,Y_X);hold(175,0);
    assert(y.progress && !y.done);
    assert(taxi->p.z>taxiZ+4);
    hold(410,0);assert(y.progress==7 && y.done);
    hold(1,Y_START);hold(1,Y_X);hold(10,0);
    assert(!y.progress && !y.done && y.cleared==((1<<Y_RUSH)|(1<<Y_ARCADE)));
    /* The same wagon can strike the road twice. */
    Piece *car=y.body+y.tram;
    for(int k=0;k<2;k++){
        car->state=Y_LOOSE;car->p=(Vec){0,1.51f,6};car->v=(Vec){0,-2,0};
        hold(1,0);assert(y.progress==2 && !y.done);
    }
}
static void fragment_response(void){
    YFragment a={.p={0,2,0},.r={.5f,.5f,.5f},.v={6,0,0},.invMass=1,.bounce=.2f,.state=1};
    YFragment b={.p={.9f,2,0},.r={.5f,.5f,.5f},.invMass=.5f,.bounce=.2f,.state=1};
    yf_pair(&a,&b);assert(fabsf(a.v.x+2*b.v.x-6)<.0001f && a.v.x<b.v.x);
    static YFragmentPool pool;
    yf_spawn(&pool,(Vec){0,4,0},(Vec){.6f,.13f,.6f},(Vec){3,0,1},YM_CONCRETE,0xaaaaaa,(Vec){.2f,.1f,.3f});
    assert(pool.count==1);
    for(int i=0;i<1200;i++)yf_step(&pool,(Vec){0,0,0},1.f/60);
    assert(pool.body[0].state==2 && pool.body[0].p.y>=yf_half_y(pool.body));
    for(int i=0;i<YF_CAP*2;i++)yf_spawn(&pool,(Vec){i%12,2,0},(Vec){.2f,.2f,.2f},(Vec){0},YM_BRICK,0xaabbcc,(Vec){0});
    assert(pool.count==YF_CAP);
    for(int i=0;i<360;i++)yf_step(&pool,(Vec){0,0,0},1.f/60);
    for(int i=0;i<pool.count;i++)assert(isfinite(pool.body[i].p.y)&&pool.body[i].p.y>=yf_half_y(pool.body+i)-.002f);
    puts("YARD_FRAGMENT_PASS momentum, settling, bounded pool, dense debris");
}
static void material_response(void){
    y=(Yard){0};
    body_job(Y_NIGHT);
    Facade *g=y.building;
    Piece *row=y.body+g->first,*crate=y.body+y.count-1;
    assert(crate->kind==Y_CRATE && row->material==YM_STEEL);
    assert(row[3].material==YM_CONCRETE && row[g->width+3].material==YM_STONE);
    float previous=0;
    for(int i=0;i<=3;i+=3){
        /* The middle bay now has a real open doorway. Hit its column
           to compare material strength instead of firing through air. */
        crate->p=(Vec){row[i].p.x+1.27f,1.5f,27.5f-crate->r.z-.1f};
        crate->v=(Vec){4,0,20};crate->state=Y_LOOSE;crate->age=1;
        hold(1,0);
        assert(crate->v.x==4 && crate->v.z<0);
        assert(row[i].state==Y_FIXED && row[i].strain>previous);
        previous=row[i].strain;
    }
    /* Resting masonry must wake when the supporting roof goes. */
    Piece *fragment=row+g->end-g->first-4;
    Piece *support=fragment-g->width;
    fragment->state=Y_REST;
    fragment->r=(Vec){1.425f,.4f,1.425f};
    fragment->p.y=support->p.y+support->r.y+fragment->r.y;
    fragment->support=(int)(support-y.body)+1;
    support->state=Y_HELD;
    hold(1,0);
    assert(fragment->state==Y_LOOSE && !fragment->support && fragment->v.y<0);
    /* Sever a full storey. Both disconnected upper sections enter free
       fall together, while the sound lower frame stays in place. */
    int base=5*g->width;
    for(int i=0;i<g->width;i++)row[base+i].state=Y_HELD;
    g->dirty=1;hold(12,0);
    assert(g->standing==5 && g->direction);
    assert(fabsf(row[base+2*g->width].p.y-row[base+g->width].p.y-3)<.0001f);
    assert(fabsf(row[base+g->width].p.y-(1.5f+3*6-.4f))<.0001f);
    assert(row[base-1].state==Y_FIXED);
    y=(Yard){0};
}
static void country_return_trip(void){
    y=(Yard){0};
    body_job(Y_NIGHT);
    const int home=y.count;
    YardLot lots[Y_REMOTE_BUILDINGS];
    int n=yard_lots(3,0,lots);
    assert(n==12 && lots[0].floors==2 && lots[6].floors==1 && lots[8].floors==5);
    /* The side railway now has real supports at z=4. Cross beneath its
       open side at z=0, along the same public road used by the player. */
    y.eye.x=9; y.eye.z=0; y.yaw=0;
    hold(1860,Y_RIGHT);
    if(fabsf(y.eye.x-288)>=.2f)fprintf(stderr,"country crossing stopped x=%.3f y=%.3f z=%.3f interior=%d full=%d\n",y.eye.x,y.eye.y,y.eye.z,y.interior,y.persistenceFull);
    assert(fabsf(y.eye.x-288)<.2f);
    assert(y.count>home && y.count<=Y_BODIES);
    Piece *bay=y.body+home;
    int group=bay->group;
    assert(group>=7 && bay->kind==Y_ROOM);
    Facade *remote=y.building+group;
    for(int i=remote->first;i<remote->first+remote->width;i++){
        y.body[i].state=Y_LOOSE;
        y.body[i].v=(Vec){0};
    }
    remote->dirty=1;
    hold(300,0);
    assert(remote->standing==0 && !remote->direction);
    assert(!y.towerDown && !y.trainDown && !y.done);
    hold(1860,Y_LEFT);
    assert(y.count==home);
    hold(1860,Y_RIGHT);
    assert(y.count>home && y.building[group].standing==0);
    assert(y.body[home].state!=Y_FIXED);
    y=(Yard){0};
}
static void lighting_test(void){
    y=(Yard){0};body_job(Y_NIGHT);
    inspect=1;
    unsigned lit[128];int count,changed=0;
    y.eye=(Vec){0,1.86f,-14};y.yaw=0;y.pitch=0;
    yard_draw(&y);count=bumpFrame;
    /* Close walls now expose painted timber cladding. Keep the same
       live normal/light gate on that actual surface profile. */
    assert(count>=8 && (profiles&(1u<<7)));
    for(int i=0;i<count;i++)lit[i]=coeff[i];
    for(int j=0;j<Y_LAMPS;j++)y.lamp[j]=1.5f;
    yard_draw(&y);
    assert(count==bumpFrame);
    int different=0;
    for(int i=0;i<count;i++){
        changed|=lit[i]!=coeff[i];
        different|=(coeff[0]&255)!=(coeff[i]&255);
        lit[i]=coeff[i];
    }
    assert(changed && different);
    y.flash=.14f;yard_draw(&y);
    assert(count==bumpFrame);
    changed=0;
    for(int i=0;i<count;i++)changed|=lit[i]!=coeff[i];
    assert(changed);
    y.settings|=Y_NO_BUMP;yard_draw(&y);assert(!bumpFrame);
    printf("GH_BUMP_LIGHT_PASS material gradients, face orientation, lights, flash and toggle\n");
    inspect=0;
    y=(Yard){0};
}
static int furnished_view(int bay){
    const Facade *g=y.building+y.body[bay].group;
    y.tools=1;y.interior=bay;y.floor=(bay-g->first)/g->width;
    y.settings=Y_HIDE_HINTS;
    YardFurnishing parts[Y_FURNITURE_SLOTS];int count=yard_furnishings(&y,bay,parts);
    assert(count>=7);yard_draw(&y);uint64_t intact=frameHash;
    yard_draw(&y);assert(frameHash==intact);
    int visible=0;
    for(int i=0;i<count;i++){
        YardFurnitureState saved=y.furnishings[bay][i];
        y.furnishings[bay][i].state=Y_SPENT;yard_draw(&y);
        visible+=frameHash!=intact;y.furnishings[bay][i]=saved;
    }
    assert(visible>=5);
    yard_draw(&y);assert(frameHash==intact);
    y.settings|=Y_NO_BUMP;yard_draw(&y);assert(frameHash!=intact && !bumpFrame);
    return visible;
}
static void furnished_render_test(void){
    y=(Yard){0};body_job(Y_NIGHT);
    const Facade *g=y.building+2;
    int bay=g->first;const Piece *b=y.body+bay;
    y.eye=b->p;y.eye.y=1.75f;y.eye.x-=g->side*2.35f;y.eye.z-=.65f;
    y.yaw=g->side*1.5f;y.pitch=-.35f;
    int visible=furnished_view(bay);
    /* These outer-block rooms see over 300 other bays. The occupied
       room still has to display the furniture that blocks the player. */
    y.eye=(Vec){-33,4.86f,9};y.yaw=1.57079633f;y.pitch=-.18f;
    visible+=furnished_view(319);
    y.eye=(Vec){33,1.86f,12};y.yaw=4.71238898f;y.pitch=-.18f;
    visible+=furnished_view(385);
    printf("GH_PVR_FURNISHINGS_PASS visible=%d finite parts, three rooms, repeatable frames, interior relief\n",visible);
    y=(Yard){0};
}
static void carried_fragment_render_test(void){
    y=(Yard){0};body_job(Y_NIGHT);
    y.eye=(Vec){0,1.86f,0};y.yaw=y.pitch=0;
    y.settings=Y_HIDE_HINTS|Y_NO_BUMP;
    y.fragments=(YFragmentPool){.count=YF_CAP};
    for(int i=0;i<YF_CAP;i++)y.fragments.body[i]=(YFragment){
        .p={0,1.86f,4+i*.003f},.r={.24f,.24f,.1f},.state=2,
        .serial=(uint32_t)i+1,.material=YM_WOOD,.color=0x806040};
    YFragment *part=y.fragments.body;
    part->p.z=2;part->color=0xf13a91;watchedColor=part->color;
    for(int hook=0;hook<2;hook++){
        y.heldFragment=hook?-1:0;y.hookFragment=hook?0:-1;
        y.heldFragmentSerial=y.hookFragmentSerial=part->serial;part->state=hook?1:3;
        watchedVertices=0;yard_draw(&y);assert(watchedVertices>=4);
    }
    watchedColor=0;y=(Yard){0};
    puts("GH_PVR_FRAGMENT_PRIORITY_PASS held and hooked old slots draw under a full debris pool");
}
int main(void){
    lighting_test();
    furnished_render_test();
    carried_fragment_render_test();
    fragment_response();
    country_return_trip();
    material_response();
    body_job(Y_NIGHT);
    hold(53,Y_UP);hold(33,Y_RIGHT);hold(180,0);
    assert(fabsf(y.eye.x-5)<.1f);
    hold(30,Y_LEFT);assert(y.eye.x<1);
    hold(90,0);assert(y.body[y.taxi].p.z>-6.2f);
    body_job(Y_ARCADE);
    run(128,0,127,0);
    assert(fabsf(y.yaw+.196f)<.02f);
    board_options();street_damage();crossing_jobs();y=(Yard){0};
    wardrobe_test();impacts();powers();body_motion();docks();
    y=(Yard){0};body_jobs();
    begin(0);hold(59,Y_X);
    assert(y.held==y.tram);
    hold(114,0);assert(y.trainDown && !y.done);
    run(16,Y_UP,0,127);hold(70,Y_UP);
    hold(80,Y_B);hold(175,0);
    assert(y.done && y.towerDown && y.score>1000);
    hold(1,Y_START);hold(1,Y_DOWN);hold(1,Y_A);
    assert(y.express && y.carsEnd-y.tram==7 && !y.done && !y.score);
    hold(38,0);hold(65,Y_X);assert(y.held==y.tram);
    hold(170,0);assert(!y.done && !y.delivered && y.trainDown);
    hold(60,Y_X);assert(y.held==y.tram);
    run(14,Y_X,0,127);hold(20,Y_X);hold(200,0);
    assert(y.done && y.delivered && y.towerDown);
    hold(1,Y_Y);hold(1,Y_X);hold(12,Y_X);
    assert(!y.done && y.express && y.held<0 && y.hook<0);
    hold(1,0);hold(38,Y_X);assert(y.held==y.tram);
    float t=y.time;
    yard_update(&y,(YardPad){0},4);
    assert(y.board && y.held==y.tram && t==y.time);
    hold(1,Y_A);
    assert(y.held<0 && !y.board && !y.body[y.tram].v.z);
    hold(1,Y_START);hold(1,Y_B);assert(!y.active);
    bridge(1);bridge(-1);
    foundry(0);foundry(1);relay();
    begin(0);
    run(120,0,11,-12);assert(y.yaw==0 && y.pitch==.319f);
    run(6,0,17,-18);assert(y.yaw>0 && y.pitch>.319f);
    yard_update(&y,(YardPad){.connected=1,.keys=Y_A},0);
    hold(1,0);assert(y.eye.y>1.86f);
    run(440,Y_UP|Y_RIGHT|Y_PULSE,127,-33);
    run(500,Y_LEFT|Y_PULSE|Y_FOCUS,-115,76);
    assert(uploads==1 && bumpUploads==1 && bumped>500);
    printf("GH_PVR_BUMP_PASS peak=%d vertices, %d total\n",bumpPeak,bumped);
    printf("GH_DC_3D_PASS frames=%d max_vertices=%d bridge=2 jobs=6 kits=2 powers=8 recall=2 relay=1\n",frames,peak);
    return 0;
}
