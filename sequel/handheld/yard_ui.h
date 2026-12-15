#ifndef GH_HANDHELD_YARD_UI_H
#define GH_HANDHELD_YARD_UI_H
#include "../core/scene_text.h"
#include "../core/campaign.h"
#include "yard_controls.h"
#include "native_profile.h"
#include <string.h>
#include <stdio.h>
static inline uint16_t ghh_rgb(unsigned c){
    return (uint16_t)(0x8000u|((c>>19)&31)|((c>>6)&992)|((c<<7)&31744));
}
static inline void ghh_rect(uint16_t *dst,int x,int y,int w,int h,unsigned rgb){
    if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
    if(x+w>256)w=256-x;
    if(y+h>192)h=192-y;
    uint16_t c=ghh_rgb(rgb);
    for(int j=0;j<h;j++)for(int i=0;i<w;i++)dst[(y+j)*256+x+i]=c;
}
static inline void ghh_text(uint16_t *dst,int x,int y,const char *s,unsigned color,int scale){
    gh_text(dst,x,y,s,ghh_rgb(color),scale);
}
static const char *const ghh_jobs[Y_JOBS]={"MIDNIGHT SALVAGE","DAWN EXPRESS","FOUNDRY CHIMES",
    "DOMINO DOCKS","GLASS ARCADE","RUSH HOUR"};
static const char *const ghh_objectives[Y_JOBS]={"DROP TRAM THEN CROWN TOWER","THROW EXPRESS THROUGH BAY 08",
    "RING BOTH FOUNDRY BELLS","TOPPLE BOTH SLAB LANES","BREAK BOTH ARCADE TOWERS","DROP SPAN AND THREE GOLD CARS"};
enum {HH_RESUME,HH_CITY,HH_GUIDE,HH_RESTART,HH_MENU_ROWS};
enum {HH_MENU_TOP=52,HH_MENU_STEP=24,HH_HUB_TOP=54,HH_HUB_STEP=18};
static inline const char *ghh_save_label(void){
    int status=gh_campaign_save_status();
    return status==GH_CAMPAIGN_SAVED?"SAVED":status==GH_CAMPAIGN_SAVE_FAILED?"SAVE FAILED":"SESSION ONLY";
}
static inline void ghh_draw_menu(uint16_t *dst,int row,int guide,int muted){
    ghh_rect(dst,12,16,232,162,0x17243a);ghh_rect(dst,12,16,232,3,0xffc875);
    ghh_text(dst,24,26,guide?"FIELD GUIDE":"GAME PAUSED",0xfff3db,2);
    if(guide){
        static const char *const help[]={"CAMPAIGN: D-PAD / CIRCLE PAD", "A JUMP   B PUNCH   X USE",
            "3D: D-PAD / CIRCLE PAD MOVE", "TOUCH DRAG TO LOOK AND AIM",
            "DS: SELECT + D-PAD LOOK", "3DS: D-PAD LOOK",
            "X HOLD, RELEASE TO LAUNCH", "HUB Y TALK / DISPATCH"};
        for(int i=0;i<8;i++)ghh_text(dst,22,52+12*i,help[i],i&1?0xc4d6df:0x88e3d5,1);
        ghh_text(dst,22,159,"A / B BACK",0xffc875,1);return;
    }
    char progress[40];snprintf(progress,sizeof progress,"%d/1001  %d/6  %s",
        gh_campaign_cleared(),gh_campaign_missions(),ghh_save_label());
    ghh_text(dst,22,42,progress,0x9de5d7,1);
    const char *const rows[]={"RESUME SCENE","CITY HUB","FIELD GUIDE","RESTART SCENE"};
    for(int i=0;i<HH_MENU_ROWS;i++){
        ghh_rect(dst,22,HH_MENU_TOP+i*HH_MENU_STEP,212,17,i==row?0x3b5770:0x22344a);
        ghh_text(dst,30,HH_MENU_TOP+5+i*HH_MENU_STEP,rows[i],i==row?0xffd284:0xe1e6dd,1);
    }
    ghh_text(dst,22,157,"UP/DOWN SELECT  A PLAY  B BACK",0x9debd7,1);
    ghh_text(dst,22,168,muted?"L SOUND OFF   START RESUME":"L SOUND ON    START RESUME",0xb9c5d4,1);
}
static inline void ghh_draw_board(uint16_t *dst,const Yard *y){
    ghh_rect(dst,0,0,256,192,0x15243b);ghh_rect(dst,0,0,256,3,0xffc875);
    ghh_text(dst,11,10,y->hub?"CITY DISPATCH":y->story==2?"CAMPAIGN MISSION":"WRECK RUN 3D",0xfff1d3,2);
    if(y->hub&&y->board==4){
        char progress[42];snprintf(progress,sizeof progress,"%d/1001  %d/6  %s",y->hubLevels,y->hubMissions,
            y->hubSave==GH_CAMPAIGN_SAVED?"SAVED":y->hubSave==GH_CAMPAIGN_SAVE_FAILED?"SAVE FAILED":
            y->hubSave==GH_PROFILE_SAVING?"SAVING":"SESSION ONLY");
        ghh_text(dst,11,36,progress,0x9de5d7,1);
        int count=yard_hub_rows(y);
        const char *const rows[]={y->hubLevels||y->hubMissions?"CONTINUE CAMPAIGN":"START CAMPAIGN",
            "ORIGINAL STORY","PRACTICE JOBS","DISTRICT STREETS",count==6?"RETRY SAVE":"KEEP EXPLORING","KEEP EXPLORING"};
        for(int i=0;i<count;i++){
            ghh_rect(dst,10,HH_HUB_TOP+i*HH_HUB_STEP,236,16,i==y->cursor?0x3b5670:0x23344b);
            ghh_text(dst,20,HH_HUB_TOP+5+i*HH_HUB_STEP,rows[i],i==y->cursor?0xffce7b:0xeceddc,1);
        }
        ghh_text(dst,11,168,"A SELECT  B EXPLORE",0xb7e9db,1);
        yard_hub_next(y,progress);ghh_text(dst,11,181,progress,0xb9cad9,1);return;
    }
    static const char *const tabs[]={"< JOBS >","< OPTIONS >","< CONTROLS >"};
    ghh_text(dst,11,29,tabs[(y->board-1)%3],0x86ead3,1);
    if(y->board==2){
        static const char *const names[]={"CORNER MODEL","IMPACT CAMERA","CONTROL HINTS","BUMP LIGHTING",
            "PEDESTRIANS","GUARDS","CROWD DETAIL","RAGDOLL PHYSICS","POPULATION","RAGDOLL CAPACITY"};
        static const char *const density[]={"OFF","LOW","NORMAL","HIGH"};
        static const char *const quality[]={"OFF","LOW","FULL"};
        static const char *const counts[]={"1X","4X","16X","64X","128X"};
        int first=y->option<5?0:5;
        for(int j=0;j<5;j++){
            int i=first+j;const char *value;char capacity[8];
            if(i<4)value=y->settings&(1u<<i)?"OFF":"ON";
            else{
                int v=yp_value(y,i-4);
                static const int units[]={1,2,4,6};
                snprintf(capacity,sizeof capacity,"%d",(Y_PEOPLE_ACTIVE/6)*units[v%4]);
                value=i<6?density[v%4]:i<8?quality[v%3]:i==8?counts[v%5]:capacity;
            }
            ghh_rect(dst,10,45+j*21,236,19,i==y->option?0x354e66:0x22354a);
            ghh_text(dst,18,51+j*21,names[i],0xf0e8d6,1);
            ghh_text(dst,203,51+j*21,value,0xffc875,1);
        }
        ghh_text(dst,10,159,y->hub?"UP/DOWN MORE  A CHANGE  B CITY":"UP/DOWN MORE  A CHANGE  B JOBS",0x8ee7d4,1);
        ghh_text(dst,10,174,gh_native_profile_label(y->profileSave),0xb4c7d5,1);return;
    }
    if(y->board==3){
        static const char *const lines[]={"DS D-PAD: MOVE / STRAFE","3DS CIRCLE PAD: MOVE / STRAFE",
            "TOUCH DRAG: LOOK AND AIM","DS SELECT + D-PAD: LOOK","3DS D-PAD: LOOK",
            "A JUMP  B PUNCH  X HOLD/RELEASE","X IN AIR: POWER / DIVE",
            "L SLOW  R POWER / WINCH KIT","HUB Y TALK / DISPATCH","START OPTIONS / B BACK"};
        for(int i=0;i<10;i++)ghh_text(dst,11,47+i*13,lines[i],i&1?0xc8d6dc:0x8ce4d4,1);
        return;
    }
    for(int i=0;i<Y_JOBS;i++){
        int yy=45+i*17;ghh_rect(dst,9,yy,238,15,i==y->cursor?0x3b5670:0x23344b);
        char number[4];snprintf(number,sizeof number,"%02d",i+1);
        ghh_text(dst,15,yy+4,y->cleared&(1<<i)?"OK":number,0x82e7d2,1);
        ghh_text(dst,36,yy+4,ghh_jobs[i],i==y->cursor?0xffce7b:y->story?0x8193a5:0xeceddc,1);
    }
    ghh_text(dst,10,150,ghh_objectives[y->cursor],0xf9cb91,1);
    ghh_text(dst,10,162,y->story==2?"A RESUME  X REBUILD  B CITY HUB":y->story?"A RESUME  X REBUILD  B LEAVE":"A PLAY  X REBUILD  B CITY HUB",0xb7e9db,1);
    ghh_text(dst,10,175,y->story?(yard_can_continue(y)?"L CONTINUE  R CHANGE KIT":"CLEAR THIS JOB TO CONTINUE"):y->unlocked?(y->tools?"R BODY KIT    L NEXT JOB":"R WINCH KIT   L NEXT JOB"):
        "CLEAR A JOB TO UNLOCK THE WINCH",0xb9cad9,1);
}
static inline void ghh_draw_yard_panel(uint16_t *dst,const Yard *y,int ctr){
    if(y->board){ghh_draw_board(dst,y);return;}
    ghh_rect(dst,0,0,256,192,0x14222e);
    ghh_text(dst,15,10,y->hub?"CITY HUB":y->story==2?"CAMPAIGN MISSION":"WRECK RUN 3D",0xffcf81,2);
    ghh_text(dst,15,30,ctr?"CIRCLE PAD MOVE  D-PAD LOOK":"D-PAD MOVE  SELECT + PAD LOOK",0xc4e1dc,1);
    ghh_rect(dst,15,42,226,80,0x38546a);ghh_rect(dst,17,44,222,76,0x213749);
    ghh_text(dst,64,69,"DRAG TO LOOK AND AIM",0x9de5d7,1);
    ghh_text(dst,53,85,"KEEP MOVING WITH THE PAD",0xc2d1d8,1);
    static const int xx[]={16,93,169};
    static const char *const labels[]={"A JUMP","B PUNCH","X SLING"};
    for(int i=0;i<3;i++){
        ghh_rect(dst,xx[i],129,71,39,0x36546b);
        ghh_text(dst,xx[i]+7,144,i==2&&y->tools?"X WINCH":labels[i],0xffd893,1);
    }
    ghh_text(dst,15,177,y->hub?"Y / TAP HERE: TALK OR DISPATCH":"Y JOBS  L SLOW  R POWER / KIT",0xb3e8da,1);
}
#endif
