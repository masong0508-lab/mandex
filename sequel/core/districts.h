#ifndef GH_DISTRICTS_H
#define GH_DISTRICTS_H
/* One compact layout is materialized at a time. All 5000 contact IDs are
   stable; campaign routes have their own progress and never consume jobs. */
#include <stdint.h>
enum {
    GH_CHAPTERS=10, GH_JOBS_PER_DISTRICT=500,
    GH_JOB_COUNT=GH_CHAPTERS*GH_JOBS_PER_DISTRICT,
    GH_JOB_BYTES=(GH_JOB_COUNT+7)/8, GH_SITE_MAX_WIDTH=1072,
    GH_WORK_EXIT_X=34, GH_WORK_CONTACT_X=96,
    GH_STORY_SECTORS=4, GH_STORY_ROUTE_COUNT=2+(GH_CHAPTERS-2)*GH_STORY_SECTORS
};
enum { GH_SECTOR_STREET, GH_SECTOR_REPAIR, GH_SECTOR_FREIGHT, GH_SECTOR_RELAY };
enum {
    GH_JOB_SALVAGE, GH_JOB_ROOF_FIRST, GH_JOB_GROUND_FIRST,
    GH_JOB_INSPECT, GH_JOB_RETURN
};
typedef struct {
    int theme, mode, width;
    int gate[2], strength[2];
    int ladder, roof_l, roof_r, tag[3], terminal, required;
} GhDistrictLayout;
static inline int gh_job_wrap(int id) {
    int n=id%GH_JOB_COUNT;
    return n<0?n+GH_JOB_COUNT:n;
}
static inline const char *gh_chapter_name(int chapter) {
    static const char *const names[GH_CHAPTERS]={
        "MIDNIGHT MARKET","LANTERN WHARF","COLD STORAGE","GLASSWORKS",
        "RAIL KITCHEN","FLOODWORKS","FURNACE DISTRICT","ROOF GARDENS",
        "TOWER QUARTER","GRAND BANQUET"
    };
    return names[chapter>=1 && chapter<=GH_CHAPTERS?chapter-1:0];
}
static inline const char *gh_job_mode_name(int mode) {
    static const char *const names[]={
        "CARGO SALVAGE","ROOFTOP PRIORITY","GROUND PRIORITY",
        "THREE POINT INSPECTION","RETURN DELIVERY"
    };
    return names[mode>=0 && mode<5?mode:0];
}
static inline const char *gh_job_hint(int mode) {
    static const char *const hints[]={
        "Clear both gates; recover both tags.",
        "Recover the rooftop tag first.",
        "Get the ground tag before the roof.",
        "Find all three tags; clear both gates.",
        "Recover two tags; return to the office."
    };
    return hints[mode>=0 && mode<5?mode:0];
}
static inline void gh_job_layout(int id,GhDistrictLayout *p) {
    id=gh_job_wrap(id);
    int n=id%GH_JOBS_PER_DISTRICT;
    int a=n%10,b=n/10%10,c=n/100;
    p->theme=id/GH_JOBS_PER_DISTRICT;
    p->mode=c;
    p->width=928+16*a;
    p->gate[0]=192+8*b;
    p->gate[1]=600+8*c;
    p->strength[0]=2+(p->theme+b+c)%3;
    p->strength[1]=2+(p->theme+a+2*c)%3;
    p->ladder=350+6*c;
    p->roof_l=p->ladder-24;
    p->roof_r=p->ladder+134+4*(a%3);
    p->tag[0]=p->ladder+54+4*(b%4);
    p->tag[1]=p->width-170-6*c;
    p->tag[2]=p->gate[0]+52;
    p->terminal=p->width-38;
    p->required=c==GH_JOB_INSPECT?7:3;
}
/* Optional pace targets in simulation ticks, including extra traversal
   time for the ground-first and return-delivery objectives. */
static inline int gh_job_par_ticks(const GhDistrictLayout *p){
    int ticks=(p->width-58)/2+64+420+8*(p->strength[0]+p->strength[1]);
    if(p->mode==GH_JOB_GROUND_FIRST)ticks+=520;
    else if(p->mode==GH_JOB_RETURN)ticks+=460;
    else if(p->mode==GH_JOB_INSPECT)ticks+=80;
    return ticks;
}
/* Eight authored campaign route choices; 1 and 2 keep their existing
   bespoke Market and Wharf maps. The worksite uses these stable layouts,
   with story-specific dialogue and independently tracked completion. */
static inline int gh_chapter_layout_id(int chapter) {
    static const int ids[8]={1026,1646,2238,2817,3455,3567,4182,4889};
    return chapter>=3 && chapter<=GH_CHAPTERS?ids[chapter-3]:0;
}
/* The existing route is always sector one. Two additional authored
   site recipes per chapter use the shared compact geometry, with a
   different interactive objective and interior art in each sector. */
static inline int gh_story_sector_id(int chapter,int sector) {
    static const int added[8][3]={
        {1168,1452,1093},{1563,1931,1782},{2164,2425,2317},{2688,2944,2701},
        {3162,3431,3278},{3685,3916,3792},{4107,4473,4391},{4672,4946,4758}
    };
    if(chapter<3||chapter>GH_CHAPTERS||sector<=0||sector>=GH_STORY_SECTORS)
        return gh_chapter_layout_id(chapter);
    return added[chapter-3][sector-1];
}
static inline void gh_story_sector_layout(int chapter,int sector,GhDistrictLayout *p) {
    gh_job_layout(gh_story_sector_id(chapter,sector),p);
    if(sector==GH_SECTOR_REPAIR) {
        p->mode=GH_JOB_INSPECT;p->required=7;
        /* A ground switch opens the first gate; a catwalk switch opens the
           second. Put the first outside punch reach to keep Use unambiguous. */
        p->tag[2]=p->gate[0]-42;
    }else if(sector==GH_SECTOR_FREIGHT){
        p->mode=GH_JOB_RETURN;p->required=3;
    }else if(sector==GH_SECTOR_RELAY){
        p->mode=GH_JOB_INSPECT;p->required=7;
        p->strength[0]=p->strength[1]=0;
        p->roof_l=p->roof_r=p->ladder=-100;
        p->tag[0]=210+p->theme*4;
        p->tag[1]=p->width/2+8*(p->theme%3);
        p->tag[2]=p->width-188;
    }
}
/* Separate post-banquet patrols; no contact or campaign IDs are consumed. */
enum { GH_WATCH_COUNT=8 };
static inline const char *gh_watch_name(int index){
    static const char *const names[GH_WATCH_COUNT]={
        "ICE PATROL","LENS PATROL","MIDNIGHT EXPRESS","CANAL WATCH",
        "BOILER WATCH","GARDEN EXPRESS","TOWER PATROL","LAST LANTERNS"
    };
    return names[index>=0 && index<GH_WATCH_COUNT?index:0];
}
static inline void gh_watch_layout(int index,GhDistrictLayout *p){
    static const int ids[GH_WATCH_COUNT]={1198,1753,2249,2806,3448,3727,4359,4968};
    if(index<0 || index>=GH_WATCH_COUNT)index=0;
    gh_job_layout(ids[index],p);
    p->mode=GH_JOB_INSPECT;p->required=7;
    p->strength[0]=p->strength[1]=0;
    p->roof_l=p->roof_r=p->ladder=-100;
    p->tag[0]=164+8*index;
    p->tag[1]=p->width/2+((index&1)?34:-26);
    p->tag[2]=p->width-136-4*(index%3);
}
static inline int gh_watch_next(unsigned completed,int previous){
    for(int n=1;n<=GH_WATCH_COUNT;++n){
        int i=(previous+n+GH_WATCH_COUNT)%GH_WATCH_COUNT;
        if(!(completed&(1u<<i)))return i;
    }
    return (previous+1+GH_WATCH_COUNT)%GH_WATCH_COUNT;
}
/* The marker's target is the actor foot anchor: the sprite's hands pass
   through the illustrated hoop. Heights stay below a normal jump apex. */
static inline int gh_relay_height(int theme,int index) {
    return 18+4*((theme+index)%4);
}
static inline int gh_bonus_x(const GhDistrictLayout *p) {
    return p->width-104-4*(p->theme%4);
}
static inline int gh_bonus_height(const GhDistrictLayout *p) {
    return 18+4*((p->theme+p->mode)%4);
}
static inline const char *gh_sector_name(int chapter,int sector) {
    static const char *const names[8][4]={
        {"COLD STORAGE YARD","REFRIGERATION PLANT","ICE FREIGHT DEPOT","FROST SIGNAL RUN"},
        {"GLASSWORKS APPROACH","KILN CONTROL ROOM","PACKING ANNEX","GLASS SKYWALK"},
        {"RAIL KITCHEN YARD","SWITCHING HALL","DINING CAR DEPOT","SIGNAL CROSSING"},
        {"FLOODWORKS CHANNEL","PUMP CONTROL ROOM","FILTER WAREHOUSE","SPILLWAY RELAY"},
        {"FURNACE APPROACH","BOILER CONTROL ROOM","COAL FREIGHT SHED","FOUNDRY BEACONS"},
        {"ROOF GARDENS WALK","IRRIGATION HOUSE","SEED STOREHOUSE","LANTERN GARDENS"},
        {"TOWER QUARTER ROAD","LIFT MACHINE ROOM","SERVICE DEPOT","SKYLINE DISPATCH"},
        {"BANQUET FORECOURT","GRAND KITCHEN","FINAL SUPPLY HALL","GRAND LIGHT PARADE"}
    };
    return names[chapter>=3&&chapter<=10?chapter-3:0][sector>=0&&sector<GH_STORY_SECTORS?sector:0];
}
static inline const char *gh_sector_intro(int chapter,int sector) {
    static const char *const lines[8][2]={
        {"Restart the three cooling stations.","Bring the ice crate back to Mara."},
        {"Restore the kiln safety circuit.","Return the packed glass to Elias."},
        {"Reset the rail signals in order.","Carry the dining supplies to Tess."},
        {"Open the pumps in circuit order.","Deliver the filter crate to Nell."},
        {"Restore the boiler controls.","Carry the coal shipment to Orin."},
        {"Restart the irrigation circuit.","Bring the seed crate back to Ivy."},
        {"Restore the service lift controls.","Return the tower supplies to Kit."},
        {"Power up the grand kitchen.","Bring the final crate to Chef Crown."}
    };
    if(sector==GH_SECTOR_RELAY)return "Jump through three signal hoops.";
    return lines[chapter>=3&&chapter<=10?chapter-3:0][sector==GH_SECTOR_FREIGHT];
}
static inline const char *gh_story_contact(int chapter) {
    static const char *const names[8]={
        "MARA FROST","ELIAS GLASS","TESS RAIL","NELL WATERS",
        "ORIN COAL","IVY GREEN","KIT HIGH","CHEF CROWN"
    };
    return names[chapter>=3 && chapter<=GH_CHAPTERS?chapter-3:0];
}
static inline const char *gh_story_intro(int chapter) {
    static const char *const lines[8]={
        "The ferry brings you to cold storage.",
        "Glassworks needs its safety permits.",
        "Recover the rail kitchen dispatch.",
        "Floodworks needs a full inspection.",
        "Return the furnace delivery papers.",
        "Find supplies for the roof gardens.",
        "Secure the tower quarter manifest.",
        "The banquet awaits its final permits."
    };
    return lines[chapter>=3 && chapter<=GH_CHAPTERS?chapter-3:0];
}
static inline const char *gh_story_finish(int chapter) {
    static const char *const lines[8]={
        "Cold storage is open. On to glassworks.",
        "Safety permits cleared. Find the train.",
        "Dispatch secured. Head for floodworks.",
        "Inspection done. The furnace is next.",
        "Papers delivered. Up to the gardens.",
        "Supplies found. Visit the tower.",
        "Tower cleared. The banquet awaits.",
        "Grand banquet complete! Night saved."
    };
    return lines[chapter>=3 && chapter<=GH_CHAPTERS?chapter-3:0];
}
static inline void gh_contact_name(int id,char out[32]) {
    static const char *const first[50]={
        "ADA","ALBA","ALDEN","AMIR","ANA","ARLO","ASHA","BEA","BESS","BLAIR",
        "BRAM","CARA","CATO","CLIO","CORIN","DARA","DEAN","DREW","EDEN","ELI",
        "ELLA","EMIL","ENZO","FAY","FINN","GAIL","GEM","HANA","HUGO","INA",
        "IRIS","IVAN","JULES","KAI","KIRA","KIT","LEO","LINA","LOU","MARA",
        "MILO","NELL","NICO","NOOR","ORIN","PIP","REMI","RHEA","TESS","ZARA"
    };
    static const char *const prefix[10]={
        "ASH","BELL","BRICK","COLD","DUSK","FERN","GLEN","HARBOR","IRON","LARK"
    };
    static const char *const suffix[10]={
        "BANK","BROOK","COVE","FIELD","FORD","GATE","HILL","LANE","PORT","WOOD"
    };
    id=gh_job_wrap(id);
    int last=id/50;
    const char *p=first[id%50];
    int n=0;
    while(*p)out[n++]=*p++;
    out[n++]=' ';
    p=prefix[last/10];while(*p)out[n++]=*p++;
    p=suffix[last%10];while(*p)out[n++]=*p++;
    out[n]=0;
}
static inline void gh_four_digits(int value,char out[5]) {
    for(int i=3;i>=0;--i){out[i]=(char)('0'+value%10);value/=10;}
    out[4]=0;
}
#endif
