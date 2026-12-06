#ifndef GH_WATCH_H
#define GH_WATCH_H
/* Independent postgame routes; include after GhDistrictLayout and gh_job_layout. */
enum { GH_WATCH_ORIGINAL=8, GH_WATCH_COUNT=16, GH_WATCH_ALL=65535 };
static inline int gh_watch_index(int index){
    return index>=0 && index<GH_WATCH_COUNT?index:0;
}
static inline int gh_watch_chapter(int index){return 3+gh_watch_index(index)%8;}
static inline int gh_watch_ordered(int index){return index>=GH_WATCH_ORIGINAL && index<GH_WATCH_COUNT;}
static inline int gh_watch_job_id(int index){
    static const int ids[GH_WATCH_COUNT]={1198,1753,2249,2806,3448,3727,4359,4968,
        1087,1872,2195,2876,3308,3884,4239,4785};
    return ids[gh_watch_index(index)];
}
static inline const char *gh_watch_name(int index){
    static const char *const names[GH_WATCH_COUNT]={
        "ICE PATROL","LENS PATROL","MIDNIGHT EXPRESS","CANAL WATCH",
        "BOILER WATCH","GARDEN EXPRESS","TOWER PATROL","LAST LANTERNS",
        "FROST RETURN","PRISM CIRCUIT","RAIL REVERSAL","TIDAL DISPATCH",
        "EMBER LOOP","IVY SWITCHBACK","SKYLINE RETURN","DAWN CIRCUIT"
    };
    return names[gh_watch_index(index)];
}
static inline void gh_watch_layout(int index,GhDistrictLayout *p){
    index=gh_watch_index(index);
    gh_job_layout(gh_watch_job_id(index),p);
    p->mode=GH_JOB_INSPECT;p->required=7;
    p->strength[0]=p->strength[1]=0;
    p->roof_l=p->roof_r=p->ladder=-100;
    if(!gh_watch_ordered(index)){
        p->tag[0]=164+8*index;
        p->tag[1]=p->width/2+((index&1)?34:-26);
        p->tag[2]=p->width-136-4*(index%3);
    }else{
        int n=index-GH_WATCH_ORIGINAL;
        int left=184+12*n,mid=p->width/2+8*(n%3),right=p->width-152-8*(n%4);
        static const uint8_t order[4][3]={{2,0,1},{1,2,0},{1,0,2},{2,1,0}};
        int pos[3]={left,mid,right};
        for(int i=0;i<3;++i)p->tag[i]=pos[order[n%4][i]];
    }
}
static inline int gh_watch_next(unsigned completed,int previous){
    if(previous<-1 || previous>=GH_WATCH_COUNT)previous=-1;
    for(int n=1;n<=GH_WATCH_COUNT;++n){
        int i=(previous+n+GH_WATCH_COUNT)%GH_WATCH_COUNT;
        if(!(completed&(1u<<i)))return i;
    }
    return (previous+1+GH_WATCH_COUNT)%GH_WATCH_COUNT;
}
/* Ordinary Use resumes an abandoned unfinished route. A completed
   selection still advances in the established circuit/replay order. */
static inline int gh_watch_resume(unsigned completed,int previous){
    if(previous>=0 && previous<GH_WATCH_COUNT &&
       !(completed&(1u<<previous)))return previous;
    return gh_watch_next(completed,previous);
}
static inline int gh_watch_signal_open(int index,int tags,int i){
    if(i<0 || i>=3)return 0;
    int prior=(1<<i)-1;
    return !gh_watch_ordered(index) || (tags&prior)==prior;
}
static inline int gh_watch_height(int index,int i){
    return gh_watch_ordered(index)?28+4*((index+2*i)%3):24+4*((index+i)%4);
}
#endif
