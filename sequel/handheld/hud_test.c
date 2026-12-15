#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Use the real DS overlay and shared hand models. Geometry/MMIO entry
   points are discarded by the linker; this test only paints RGB555 pages. */
#define ARM9 1
#include "yard_render.c"

static Yard yard;
static struct {
    uint32_t before;
    uint16_t pixels[256*192];
    uint32_t after;
} pages[2],reference;
static unsigned comparisons,reused;
static uint16_t board_image[256*192],expected_line[256*192];

static void expect_line(const uint16_t *pixels,int x,int y,const char *text,unsigned background,unsigned color){
    ghh_rect(expected_line,0,y,256,7,background);ghh_text(expected_line,x,y,text,color,1);
    assert(!memcmp(pixels+y*256,expected_line+y*256,256*7*sizeof *pixels));
}

static void compare_pages(void){
    memset(reference.pixels,0,sizeof reference.pixels);
    hud_direct(reference.pixels,&yard);
    for(int turn=0;turn<4;turn++){
        unsigned p=(comparisons+turn)&1;
        hud_cached(pages[p].pixels,&yard);
        if(memcmp(pages[p].pixels,reference.pixels,sizeof reference.pixels)){
            fprintf(stderr,"HUD mismatch: case %u page %u job %d score %d target %d/%d interior %d flying %d tools %d\n",
                comparisons,p,yard.job,yard.score,yard.target,yard.targetPart,yard.interior,yard.flying,yard.tools);
            assert(0);
        }
        assert(pages[p].before==0x13579bdfu&&pages[p].after==0x2468ace0u);
        /* An unchanged page must be reused. Temporarily marking an empty
           pixel distinguishes reuse from an identical clear-and-redraw. */
        for(unsigned i=0;i<256*192;i++)if(!reference.pixels[i]){
            pages[p].pixels[i]=0x1234;
            hud_cached(pages[p].pixels,&yard);
            assert(pages[p].pixels[i]==0x1234);
            pages[p].pixels[i]=0;reused++;break;
        }
        comparisons++;
    }
}
static void labels(void){
    const char *fixtures[128]={0},*rooms[64]={0};unsigned nf=0,nr=0;
    for(int bay=0;bay<yard.count;bay++)if(yard.body[bay].kind==Y_ROOM){
        const char *room=yard_room_name(&yard,bay);unsigned n=0;
        while(n<nr&&rooms[n]!=room)n++;
        if(n==nr){assert(nr<64);rooms[nr++]=room;yard.interior=bay;yard.floor=bay%8;compare_pages();}
        for(int slot=0;slot<Y_FURNITURE_SLOTS;slot++){
            YardFurnishing f;if(!yard_furniture_at(&yard,bay,slot,&f))continue;
            const char *name=yard_furniture_name(f.fixture);n=0;
            while(n<nf&&fixtures[n]!=name)n++;
            if(n==nf){
                assert(nf<128);fixtures[nf++]=name;yard.target=bay;yard.targetPart=slot;compare_pages();
                /* A state change at the same identity must remove the
                   label if procedural lookup no longer returns the part. */
                int state=yard.furnishings[bay][slot].state;
                yard.furnishings[bay][slot].state=Y_SPENT;compare_pages();
                yard.furnishings[bay][slot].state=state;compare_pages();
            }
        }
    }
    assert(nf>8&&nr>2);
    yard.target=-1;yard.targetPart=-1;yard.interior=-1;compare_pages();
    yard.target=yard.count;yard.targetPart=0;yard.interior=yard.count;compare_pages();
    yard.target=-1;yard.targetPart=-1;yard.interior=-1;
}
static void fields(void){
    static const int values[]={0,1,9,10,99,100,1000000,-3};
    for(unsigned i=0;i<sizeof values/sizeof *values;i++){
        yard.score=values[i];compare_pages();
        yard.chain=values[i];compare_pages();
    }
    yard.done=1;compare_pages();yard.done=0;compare_pages();
    yard.persistenceFull=1;compare_pages();yard.persistenceFull=0;compare_pages();
    yard.guardWarning=.001f;compare_pages();yard.guardWarning=5;compare_pages();
    yard.guardWarning=0;compare_pages();yard.guardWarning=-1;compare_pages();
    for(int settings=0;settings<16;settings++){yard.settings=(unsigned)settings;compare_pages();}
    yard.settings=0;
    for(int power=-2;power<11;power++){
        yard.power=power;yard.stamina=power*10.f+.1f;compare_pages();
        yard.stamina+=.1f;compare_pages();yard.stamina+=1;compare_pages();
    }
    for(int state=0;state<32;state++){
        yard.tools=state&1;yard.held=state&2?0:-1;yard.hook=state&4?0:-1;
        yard.charging=(state>>3)&1;yard.flying=(state>>4)&1;compare_pages();
    }
    yard.tools=yard.charging=0;yard.held=yard.hook=-1;
    for(int pose=0;pose<40;pose++){
        yard.flying=(pose/10)&1;yard.diving=(pose/5)&1;
        yard.charge=(pose%11)*.1f;yard.pose.inflate=(pose%7)*.13f;compare_pages();
        yard.pose.sway.x+=.2f;yard.pose.lean+=.1f;yard.fist=.2f;compare_pages();
    }
    yard.flying=yard.diving=0;yard.charge=0;yard.pose.inflate=0;
}
static void overwritten_pages(void){
    for(int board=1;board<=3;board++){
        yard.board=board;yard.option=board==2?8:0;
        for(int p=0;p<2;p++)ghh_draw_board(pages[p].pixels,&yard);
        yard_handheld_display_reset();yard.board=0;compare_pages();
    }
    for(int p=0;p<2;p++)for(unsigned i=0;i<256*192;i++)pages[p].pixels[i]=(uint16_t)(i*23+17);
    yard_handheld_display_reset();compare_pages();
}
static void fragment_labels(void){
    int bay=0;while(bay<yard.count&&yard.body[bay].kind!=Y_ROOM)bay++;
    assert(bay<yard.count);
    yard.tools=1;yard.target=bay;yard.targetPart=-1;yard.targetMember=7;yard.targetLayer=0;
    compare_pages();
    /* A pitched secondary panel and a flat primary roof share a label,
       but only the former offers a local part pull. */
    Facade *g=yard.building+yard.body[bay].group;int plan=g->plan;
    yard.target=g->end-g->width;yard.targetMember=15;
    g->plan=YP_SHOP;compare_pages();g->plan=YP_OFFICES;compare_pages();
    g->plan=plan;yard.target=bay;yard.targetMember=7;compare_pages();
    /* Attached and detached cladding have the same name but different
       controls. The cached overlay must invalidate that transition. */
    yard.fragments.count=1;
    YFragment *f=yard.fragments.body;
    *f=(YFragment){.state=2,.serial=71,.member=7,.part=0};
    yard.target=-1;yard.targetMember=yard.targetLayer=-1;
    yard.targetFragment=0;yard.targetFragmentSerial=71;compare_pages();
    f->part=2;compare_pages();f->part=4;compare_pages();
    yard.tools=0;yard.targetDistance=3.99f;compare_pages();
    yard.targetDistance=4.01f;compare_pages();yard.targetDistance=3.99f;compare_pages();
    yard.vy=1;compare_pages();yard.vy=0;compare_pages();
    yard.flying=1;compare_pages();yard.flying=0;compare_pages();
    yard.hookFragment=0;yard.hookFragmentSerial=71;compare_pages();
    yard.hookFragment=-1;yard.heldFragment=0;yard.heldFragmentSerial=71;compare_pages();
    /* Reusing an index must not leave an old highlight or throw prompt. */
    f->serial=72;compare_pages();
    yard.targetFragmentSerial=yard.heldFragmentSerial=72;compare_pages();
    f->state=0;compare_pages();f->state=3;compare_pages();
    yard.targetFragment=yard.heldFragment=2;compare_pages();
    yard.targetFragment=yard.heldFragment=yard.hookFragment=-1;
    yard.targetFragmentSerial=yard.heldFragmentSerial=yard.hookFragmentSerial=0;
    yard.fragments.count=0;yard.tools=0;compare_pages();
}
static void hub_fields(void){
    yard_enter_hub(&yard,(YardPad){.connected=1});yard_handheld_display_reset();compare_pages();
    yard.eye.z=-13;compare_pages();yard.eye.y=3;compare_pages();yard.eye.y=1.86f;compare_pages();
    yard.hubLevels=250;yard.hubMissions=1;yard.hubSave=GH_CAMPAIGN_SAVED;compare_pages();
    for(int context=0;context<3;context++)for(int resident=0;resident<8;resident++){
        yard.talk=resident;yard.talkKind=context;yard.talkTicks=300;compare_pages();
        yard.talkTicks=299;compare_pages();yard.talkTicks=0;compare_pages();
    }
    yard.board=4;yard.cursor=3;
    for(int p=0;p<2;p++)ghh_draw_board(pages[p].pixels,&yard);
    yard_handheld_display_reset();yard.board=0;compare_pages();
    yard.hub=0;compare_pages();
}
static void campaign_prompts(void){
    yard_enter_story(&yard,Y_NIGHT,(YardPad){.connected=1});yard.story=2;
    yard_handheld_display_reset();compare_pages();
    expect_line(pages[0].pixels,5,14,"DROP TRAM THEN CROWN TOWER",0x172639,0xd7e5df);
    yard.board=1;ghh_draw_board(board_image,&yard);
    expect_line(board_image,10,162,"A RESUME  X REBUILD  B CITY HUB",0x15243b,0xb7e9db);
    expect_line(board_image,10,175,"CLEAR THIS JOB TO CONTINUE",0x15243b,0xb9cad9);
    yard.board=0;yard.done=1;compare_pages();
    expect_line(pages[0].pixels,5,14,"JOB CLEARED - Y / START JOBS",0x172639,0xd7e5df);
    /* Acceptance changes the displayed line with all physical fields
       held fixed, then a rebuilt physical scene keeps Continue visible. */
    yard.campaignEarned=1;compare_pages();
    expect_line(pages[0].pixels,5,14,"CHECKPOINT EARNED - START CONTINUE",0x172639,0xd7e5df);
    yard.done=0;compare_pages();
    expect_line(pages[0].pixels,5,14,"CHECKPOINT EARNED - START CONTINUE",0x172639,0xd7e5df);
    yard.board=1;ghh_draw_board(board_image,&yard);
    expect_line(board_image,10,162,"A RESUME  X REBUILD  B CITY HUB",0x15243b,0xb7e9db);
    expect_line(board_image,10,175,"L CONTINUE  R CHANGE KIT",0x15243b,0xb9cad9);
    yard.board=0;yard.campaignEarned=0;compare_pages();
    expect_line(pages[0].pixels,5,14,"DROP TRAM THEN CROWN TOWER",0x172639,0xd7e5df);
    yard.done=yard.campaignEarned=1;compare_pages();
    yard.story=1;compare_pages();
    expect_line(pages[0].pixels,5,14,"JOB CLEARED - Y MENU / START CONTINUE",0x172639,0xd7e5df);
    yard.story=0;yard.campaignEarned=0;compare_pages();
    expect_line(pages[0].pixels,5,14,"JOB CLEARED - Y / START JOBS",0x172639,0xd7e5df);
    puts("HH_CAMPAIGN_UI_PASS literal City Hub/Continue/Jobs labels; accepted rebuild; story and eligibility invalidate both cached pages");
}
int main(void){
    render.low=1;
    for(int p=0;p<2;p++){pages[p].before=0x13579bdfu;pages[p].after=0x2468ace0u;}
    for(int job=0;job<Y_JOBS;job++){
        memset(&yard,0,sizeof yard);yard_enter_story(&yard,job,(YardPad){.connected=1});
        yard_handheld_display_reset();compare_pages();labels();fields();fragment_labels();overwritten_pages();
    }
    hub_fields();campaign_prompts();assert(reused==comparisons);
    printf("HH_HUD_PASS %u exact alternating-page comparisons and reuse checks; labels, fragment serials, controls, fields, poses, options, hub/dialogue, board/reset\n",comparisons);
    return 0;
}
