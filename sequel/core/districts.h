#ifndef GH_DISTRICTS_H
#define GH_DISTRICTS_H
/* One compact layout is materialized at a time. All 5000 contact IDs are
   stable; campaign routes have their own progress and never consume jobs. */
#include <stdint.h>
enum {
    GH_CHAPTERS=10, GH_JOBS_PER_DISTRICT=500,
    GH_JOB_COUNT=GH_CHAPTERS*GH_JOBS_PER_DISTRICT,
    GH_JOB_BYTES=(GH_JOB_COUNT+7)/8, GH_SITE_MAX_WIDTH=1072,
    GH_WORK_EXIT_X=34, GH_WORK_CONTACT_X=96
};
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
/* Eight authored campaign route choices; 1 and 2 keep their existing
   bespoke Market and Wharf maps. The worksite uses these stable layouts,
   with story-specific dialogue and independently tracked completion. */
static inline int gh_chapter_layout_id(int chapter) {
    static const int ids[8]={1026,1646,2238,2817,3455,3567,4182,4889};
    return chapter>=3 && chapter<=GH_CHAPTERS?ids[chapter-3]:0;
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
