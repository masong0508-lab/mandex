/* Shared native title navigation. No new save fields or physics. */
#ifndef MX_TRIAL_NAV_H
#define MX_TRIAL_NAV_H
#include "mx_meta.h"
#include <string.h>
/* Contracts have their own selector. Entering/leaving it never changes
   which Trials or Secret City districts are accessible. */
static inline int mx_contract_group(int l){
    int i=l-MX_CONTRACT_START;
    return i<16?0:i<24?1:2+(i-24)/4;
}
static inline int mx_contract_first(int g){
    return MX_CONTRACT_START+(g==0?0:g==1?16:24+4*(g-2));
}
static inline int mx_contract_count(int g){return g==0?16:g==1?8:4;}
static inline int mx_contract_toggle(int l){return mx_is_contract(l)?0:MX_CONTRACT_START;}
/* Small bounded summaries, read only for the selected native card. */
static inline int mx_contract_summary_full(const MxStats *s,int level,int *count,int *stars){
    if(!mx_is_contract(level)){if(count)*count=0;if(stars)*stars=0;return 0;}
    int g=mx_contract_group(level),first=mx_contract_first(g),n=mx_contract_count(g),clear=0,total=0;
    for(int i=0;i<n;++i){
        int v=s->stars[first+i];clear+=v>0;total+=v>3?3:v;
    }
    if(count)*count=n;
    if(stars)*stars=total;
    return clear;
}
static inline int mx_contract_summary(const MxStats *s,int level,int *count){
    return mx_contract_summary_full(s,level,count,0);
}
static inline int mx_menu_regular_end(void){return mx_ch4_available()?MX_CH4_FIRST:MX_NUM_LEVELS;}
static inline int mx_menu_regular_groups(void){return (mx_menu_regular_end()-MX_TRIAL_START+MX_TRIAL_DISTRICT_SIZE-1)/MX_TRIAL_DISTRICT_SIZE;}
static inline int mx_menu_group_count(const MxStats *s){
    return 1+mx_menu_regular_groups()+(mx_ch4_unlocked(s)?5:mx_ch4_available()&&mx_level_visible(s,MX_CH4_GATE)?1:0);
}
static inline int mx_menu_group_index(const MxStats *s,int level){
    if(!mx_level_visible(s,level)||level<MX_TRIAL_START)return 0;
    if(level<mx_menu_regular_end())return 1+(level-MX_TRIAL_START)/MX_TRIAL_DISTRICT_SIZE;
    return 1+mx_menu_regular_groups()+(mx_ch4_unlocked(s)?(level-MX_CH4_FIRST)/MX_TRIAL_DISTRICT_SIZE:0);
}
static inline int mx_menu_group_first(const MxStats *s,int group){
    if(group<=0)return 0;
    if(group<=mx_menu_regular_groups())return MX_TRIAL_START+(group-1)*MX_TRIAL_DISTRICT_SIZE;
    return mx_ch4_unlocked(s)?MX_CH4_FIRST+(group-1-mx_menu_regular_groups())*MX_TRIAL_DISTRICT_SIZE:MX_CH4_GATE;
}
static inline int mx_visible_district_step(const MxStats *s,int level,int dir){
    if(mx_is_contract(level))return mx_contract_first((mx_contract_group(level)+(dir>0?1:MX_CONTRACT_GROUPS-1))%MX_CONTRACT_GROUPS);
    const int n=mx_menu_group_count(s),g=mx_menu_group_index(s,level);
    return mx_menu_group_first(s,(g+(dir>0?1:n-1))%n);
}
static inline int mx_visible_level_step(const MxStats *s,int level,int dir){
    /* The visible catalogue is contiguous except for the one qualifier.
       Jump directly across the secret interval, even on a held D-pad. */
    if(mx_is_contract(level))return MX_CONTRACT_START+(level-MX_CONTRACT_START+(dir>0?1:MX_CONTRACT_COUNT-1))%MX_CONTRACT_COUNT;
    if(level<0||level>=MX_NUM_LEVELS)level=0;
    const int l=(level+(dir>0?1:MX_NUM_LEVELS-1))%MX_NUM_LEVELS;
    if(!mx_ch4_available()||mx_ch4_unlocked(s)||l<MX_CH4_FIRST)return l;
    if(mx_level_visible(s,MX_CH4_GATE)){
        if(dir>0&&l<=MX_CH4_GATE)return MX_CH4_GATE;
        if(dir<=0&&l>=MX_CH4_GATE)return MX_CH4_GATE;
    }
    return dir>0?0:MX_CH4_FIRST-1;
}
static inline int mx_menu_secret_part(const MxStats *s,int level){
    return mx_ch4_unlocked(s)&&level>=MX_CH4_FIRST&&level<MX_NUM_LEVELS?
        1+(level-MX_CH4_FIRST)/MX_TRIAL_DISTRICT_SIZE:0;
}
static inline int mx_menu_part_number(const MxStats *s,int level){
    const int secret=mx_menu_secret_part(s,level);
    return secret?secret:mx_menu_group_index(s,level);
}
static inline int mx_menu_part_count(const MxStats *s,int level){
    return mx_menu_secret_part(s,level)?
        (MX_NUM_LEVELS-MX_CH4_FIRST+MX_TRIAL_DISTRICT_SIZE-1)/MX_TRIAL_DISTRICT_SIZE:
        mx_menu_regular_groups()+(mx_ch4_available()&&!mx_ch4_unlocked(s)&&mx_level_visible(s,MX_CH4_GATE)?1:0);
}
static inline int mx_menu_trial_summary(const MxStats *s,int level,int *stars,int *size){
    const int g=mx_menu_group_index(s,level);
    int clear=0,total=0,n=0;
    if(g){
        const int first=mx_menu_group_first(s,g);
        const int end=first<mx_menu_regular_end()?mx_menu_regular_end():mx_ch4_unlocked(s)?MX_NUM_LEVELS:first+1;
        n=end-first;if(n>MX_TRIAL_DISTRICT_SIZE)n=MX_TRIAL_DISTRICT_SIZE;
        for(int i=first;i<first+n;i++){int v=s->stars[i];if(v>3)v=3;total+=v;clear+=v>0;}
    }
    if(stars)*stars=total;
    if(size)*size=n;
    return clear;
}
/* Search only real visible ranges. Standard memchr may use word-sized
   comparisons, and never reads private sectors or mutates the save. */
static inline int mx_find_uncleared(const MxStats *s,int first,int end){
    if(first>=end)return -1;
    const uint8_t *p=(const uint8_t*)memchr(s->stars+first,0,(size_t)(end-first));
    return p?(int)(p-s->stars):-1;
}
/* Prefer the selected group when replaying a cleared one- or two-star job. */
static inline int mx_contract_next_star(const MxStats *s,int level){
    if(!mx_is_contract(level))return -1;
    int group=mx_contract_group(level);
    for(int offset=0;offset<MX_CONTRACT_GROUPS;++offset){
        int g=(group+offset)%MX_CONTRACT_GROUPS,first=mx_contract_first(g);
        int end=first+mx_contract_count(g);
        for(int i=first;i<end;++i)
            if(s->stars[i]>0&&s->stars[i]<3&&mx_level_unlocked(s,i))return i;
    }
    return -1;
}
/* Pick a started group with the fewest jobs left. Directory order breaks ties. */
static inline int mx_contract_finish_district(const MxStats *s,int level){
    if(!mx_is_contract(level))return -1;
    int group=mx_contract_group(level),best=-1,fewest=MX_CONTRACT_COUNT;
    for(int offset=0;offset<MX_CONTRACT_GROUPS;++offset){
        int g=(group+offset)%MX_CONTRACT_GROUPS,first=mx_contract_first(g),n=mx_contract_count(g);
        int remaining=0,next=-1;
        for(int i=first;i<first+n;++i){
            if(s->stars[i])continue;
            ++remaining;
            if(next<0&&mx_level_unlocked(s,i))next=i;
        }
        if(next>=0&&remaining<n&&remaining<fewest){
            if(remaining==1)return next;
            best=next;
            fewest=remaining;
        }
    }
    return best;
}
/* Among fully cleared groups, prefer the fewest upgrades to a perfect
   district. A partially cleared group belongs to Finish District, not
   this shortcut. Ties follow directory order from the current group. */
static inline int mx_contract_perfect_district(const MxStats *s,int level){
    if(!mx_is_contract(level))return -1;
    int group=mx_contract_group(level),best=-1,fewest=MX_CONTRACT_COUNT;
    for(int offset=0;offset<MX_CONTRACT_GROUPS;++offset){
        int g=(group+offset)%MX_CONTRACT_GROUPS,first=mx_contract_first(g),n=mx_contract_count(g);
        int remaining=0,next=-1,cleared=1;
        for(int i=first;i<first+n;++i){
            int stars=s->stars[i];
            if(!stars){cleared=0;break;}
            if(stars>=3)continue;
            ++remaining;
            if(next<0&&mx_level_unlocked(s,i))next=i;
        }
        if(cleared&&next>=0&&remaining<fewest){
            if(remaining==1)return next;
            best=next;fewest=remaining;
        }
    }
    return best;
}
/* DS's fixed-width title card must represent all 110 groups; the two
   counts are bounded by the largest 16-job group. No sprintf needed. */
static inline void mx_contract_card_progress(char out[20],int group,int groups,int clear,int count){
    memcpy(out,"GROUP 000/000 00/00",20);
    out[6]=(char)('0'+group/100);out[7]=(char)('0'+group/10%10);out[8]=(char)('0'+group%10);
    out[10]=(char)('0'+groups/100);out[11]=(char)('0'+groups/10%10);out[12]=(char)('0'+groups%10);
    out[14]=(char)('0'+clear/10);out[15]=(char)('0'+clear%10);
    out[17]=(char)('0'+count/10);out[18]=(char)('0'+count%10);
}
static inline int mx_trial_next_unfinished(const MxStats *s,int level){
    if(mx_is_contract(level)){
        /* Prefer this group, then cycle through the remaining groups.
           Fully cleared catalogs stop; never select a locked or private ID. */
        int group=mx_contract_group(level);
        for(int offset=0;offset<MX_CONTRACT_GROUPS;++offset){
            int g=(group+offset)%MX_CONTRACT_GROUPS,first=mx_contract_first(g);
            for(int i=first;i<first+mx_contract_count(g);i++)
                if(!s->stars[i]&&mx_level_unlocked(s,i))return i;
        }
        return -1;
    }
    int first=mx_menu_group_first(s,mx_menu_group_index(s,level));
    if(first<MX_TRIAL_START)first=MX_TRIAL_START;
    if(!mx_ch4_available()||mx_ch4_unlocked(s)){
        const int next=mx_find_uncleared(s,first,MX_NUM_LEVELS);
        return next>=0?next:mx_find_uncleared(s,MX_TRIAL_START,first);
    }
    const int gate=mx_level_visible(s,MX_CH4_GATE)&&!s->stars[MX_CH4_GATE];
    if(first==MX_CH4_GATE&&gate)return MX_CH4_GATE;
    const int next=mx_find_uncleared(s,first,MX_CH4_FIRST);
    if(next>=0)return next;
    if(gate)return MX_CH4_GATE;
    return mx_find_uncleared(s,MX_TRIAL_START,first<MX_CH4_FIRST?first:MX_CH4_FIRST);
}
#endif
