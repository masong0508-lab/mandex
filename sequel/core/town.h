#ifndef GH_TOWN_H
#define GH_TOWN_H
#include <stdint.h>
/* Stable existing area IDs, organized as street addresses. */
enum { GH_TOWN_DISTRICTS=10, GH_TOWN_STREETS=5, GH_TOWN_ROUTES=50,
       GH_TOWN_ADDRESSES=20, GH_TOWN_WIDTH=1104, GH_TOWN_EXIT=32,
       GH_TOWN_WEST=112, GH_TOWN_EAST=1008, GH_TOWN_DOOR=224,
       GH_TOWN_SPACING=160, GH_TOWN_REACH=23 };
enum { GH_TOWN_RESIDENTIAL, GH_TOWN_SHOPS, GH_TOWN_CIVIC, GH_TOWN_FREIGHT, GH_TOWN_ESTATE };
typedef struct {
    uint8_t progress[GH_TOWN_ROUTES];
    int total,district,route,active,origin,cart;
} GhTown;
static inline int gh_town_valid(int r){return r>=0 && r<GH_TOWN_ROUTES;}
static inline int gh_town_count(int r){return gh_town_valid(r)?GH_TOWN_ADDRESSES+(r==49):0;}
static inline int gh_town_first(int r){return r*GH_TOWN_ADDRESSES+1;}
static inline int gh_town_route(int n){return n>=1001?49:n>0?(n-1)/20:0;}
static inline int gh_town_address(int n){return n-gh_town_first(gh_town_route(n))+1;}
static inline int gh_town_door_x(int r){return GH_TOWN_DOOR+(r%GH_TOWN_STREETS)*GH_TOWN_SPACING;}
static inline const char *gh_town_name(int r){
    static const char *const names[GH_TOWN_ROUTES]={
        "Lantern Row","Eel Market","Old Bath Lane","Cart Yard","Stew Manor",
        "Sailor Cottages","Fish Arcade","Bell Foundry","Dock Sheds","Harbor House",
        "Frost Cottages","Ice Shops","Cooling Station","Cold Depot","Snow Manor",
        "Glazier Row","Glass Arcade","Kiln Hall","Bottle Yard","Crystal Estate",
        "Rail Houses","Dining Parade","Signal Office","Train Depot","Rail Hotel",
        "Canal Homes","Pump Market","Filter House","Barge Yard","Water Palace",
        "Ash Terraces","Coal Market","Boiler Hall","Foundry Yard","Furnace Hall",
        "Garden Homes","Seed Shops","Waterworks","Plant Depot","Green Estate",
        "High Apartments","Tower Shops","Lift Exchange","Service Yard","Sky Mansion",
        "Feast Cottages","Cake Arcade","Grand Kitchen","Supply Court","Banquet Estate"
    };
    return names[gh_town_valid(r)?r:0];
}
static inline const char *gh_town_property(int r,int i){
    static const char *const names[5][4]={
        {"Cottage","Row house","Townhouse","Duplex"},
        {"Corner shop","Bakery","Market hall","Shop house"},
        {"Workshop","Service hall","Public depot","Control house"},
        {"Storehouse","Freight shed","Loading hall","Warehouse"},
        {"Estate wing","Grand hall","Tower house","Manor"}
    };
    return names[(gh_town_valid(r)?r:0)%5][i&3];
}
static inline const char *gh_town_mission(int d){
    static const char *const missions[GH_TOWN_DISTRICTS]={
        "Free the market's food supply.",
        "Recover the harbor shipping permits.",
        "Open the cold-storage supply line.",
        "Clear the glassworks' blocked freight.",
        "Reopen the railway dining route.",
        "Restore access to the canal pumps.",
        "Reclaim the furnace supply yards.",
        "Open the seed and garden routes.",
        "Recover the tower district's permits.",
        "Clear the banquet's supply network."
    };
    return missions[d>=0&&d<GH_TOWN_DISTRICTS?d:0];
}
static inline int gh_town_district_total(const GhTown *t,int d){
    int sum=0;if(d<0||d>=10)return 0;
    for(int i=0;i<5;++i)sum+=t->progress[d*5+i];
    return sum;
}
/* Earn a permit on every street to open the next district transport.
   Story completion is an independent way to unlock the same stop. */
static inline int gh_town_unlocked(const GhTown *t,int d,int story_done){
    if(d<0||d>=10)return 0;
    if(d==0||d<=story_done)return 1;
    for(int i=0;i<5;++i)if(!t->progress[(d-1)*5+i])return 0;
    return 1;
}
static inline int gh_town_next(const GhTown *t,int r){
    if(!gh_town_valid(r))return 0;
    int n=t->progress[r];
    if(n>=gh_town_count(r))return 0;
    if(r==49&&n==20&&t->total!=1000)return 0;
    return gh_town_first(r)+n;
}
static inline int gh_town_credit(GhTown *t,int r,int n){
    if(!gh_town_valid(r)||!n||n!=gh_town_next(t,r))return 0;
    ++t->progress[r];++t->total;return 1;
}
static inline void gh_town_import(GhTown *t,int r,int n){
    if(!gh_town_valid(r)||n<0||n>gh_town_count(r)||n<=t->progress[r])return;
    if(r==49&&n==21&&t->total-t->progress[r]+20!=1000)n=20;
    if(n>t->progress[r]){t->total+=n-t->progress[r];t->progress[r]=(uint8_t)n;}
}
#endif
