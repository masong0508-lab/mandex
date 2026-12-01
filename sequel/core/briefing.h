#ifndef GH_BRIEFING_H
#define GH_BRIEFING_H
#include "districts.h"
/* All eight districts have a unique introduction for each of their four
   existing routes. Dialogue is deliberately bounded to the handheld's
   40-character, 5x7 caption area. No new progression gate. */
enum { GH_BRIEF_BEAT=72, GH_BRIEF_TOTAL=3*GH_BRIEF_BEAT };
static inline const char *gh_brief_context(int chapter,int sector){
    static const char *const lines[8][4]={
        {"The night ferry left its ice behind.","The cold rooms are warming up.","Mara needs ice before dawn.","The harbor signal has gone dark."},
        {"The glassworkers lost their permits.","The kiln has stalled mid-shift.","The packing crew cannot get out.","The skywalk lamps have failed."},
        {"The midnight train missed its stop.","The switchboard is out of order.","The dining car needs its supplies.","Three track signals need attention."},
        {"The canal has flooded the kitchens.","The pumps have lost their power.","Nell is short of clean filters.","The spillway beacons are dark."},
        {"The furnace crew lost its papers.","The boiler has tripped its relays.","Orin needs a fresh coal shipment.","The foundry lost its warning lamps."},
        {"The garden beds are drying out.","The watering circuit is silent.","Ivy is waiting for seed crates.","The garden lanterns need a runner."},
        {"The tower offices are cut off.","The service lift has lost power.","Kit needs supplies for the tower.","The skyline dispatch has stalled."},
        {"The banquet cannot open its doors.","The grand kitchen is still cold.","Chef Crown needs the last supplies.","The final lantern parade awaits."}
    };
    if(chapter<3||chapter>GH_CHAPTERS||sector<0||sector>=GH_STORY_SECTORS)return "";
    return lines[chapter-3][sector];
}
static inline const char *gh_brief_plan(int sector,int mode){
    if(sector==GH_SECTOR_REPAIR)return "Power, roof relay, then output.";
    if(sector==GH_SECTOR_FREIGHT)return "Get the permit; carry the crate back.";
    if(sector==GH_SECTOR_RELAY)return "Jump through all three signal hoops.";
    return gh_job_hint(mode);
}
static inline const char *gh_brief_finish(int sector,int mode){
    if(sector==GH_SECTOR_FREIGHT||mode==GH_JOB_RETURN)return "Return to the contact to finish.";
    if(sector==GH_SECTOR_REPAIR)return "Check the output at the terminal.";
    if(sector==GH_SECTOR_RELAY)return "Send the dispatch at the terminal.";
    return "Clear the route and use the terminal.";
}
static inline unsigned gh_brief_bit(int chapter,int sector){
    if(chapter<3||chapter>GH_CHAPTERS||sector<0||sector>=GH_STORY_SECTORS)return 0;
    return 1u<<((chapter-3)*GH_STORY_SECTORS+sector);
}
#endif
