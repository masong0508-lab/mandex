#ifndef GH_CRISIS_H
#define GH_CRISIS_H
/* Eight hand-authored four-phase finales. Positions are world pixels;
   no new allocations, timers or collision state for ordinary routes. */
enum { GH_CRISIS_PHASES=4, GH_CRISIS_NODES=3, GH_CRISIS_SPAN=448 };
enum { GH_CRISIS_VALVE, GH_CRISIS_FUSE, GH_CRISIS_STRIKE };
enum { GH_CRISIS_CLOCK=1440, GH_CRISIS_STUN=24 };
typedef struct {int active,phase,node,tick,stun,faults;} GhCrisis;
typedef struct {
    const char *name,*intro;
    unsigned char actions[GH_CRISIS_PHASES];
    const char *phase[GH_CRISIS_PHASES];
    int period;
} GhCrisisScript;
static inline const GhCrisisScript *gh_crisis_script(int chapter){
    static const GhCrisisScript scripts[8]={
        {"RUNAWAY CHILLER","Mara: Ice is safe, but the chiller won't stop.",
         {GH_CRISIS_VALVE,GH_CRISIS_FUSE,GH_CRISIS_STRIKE,GH_CRISIS_VALVE},
         {"Drain the frozen coolant.","Reach the overhead thaw fuses.",
          "Break the jammed ice pistons.","Balance the return valves."},180},
        {"PRISM SENTINEL","Elias: Those lenses are focusing the heat!",
         {GH_CRISIS_STRIKE,GH_CRISIS_VALVE,GH_CRISIS_FUSE,GH_CRISIS_STRIKE},
         {"Break the exposed prism clamps.","Turn the cooling controls.",
          "Jump for the three light fuses.","Shatter the faulty lens mounts."},160},
        {"MIDNIGHT EXPRESS","Tess: The oven train won't brake!",
         {GH_CRISIS_FUSE,GH_CRISIS_STRIKE,GH_CRISIS_VALVE,GH_CRISIS_FUSE},
         {"Catch the emergency brake signals.","Release the stuck wheel locks.",
          "Set the pressure brakes.","Jump for the final track signals."},180},
        {"PRESSURE LEVIATHAN","Nell: The main pump is about to burst!",
         {GH_CRISIS_VALVE,GH_CRISIS_STRIKE,GH_CRISIS_VALVE,GH_CRISIS_FUSE},
         {"Release the bypass pressure.","Break the rusted pump couplers.",
          "Open the flood relief valves.","Catch the dry-line fuses."},160},
        {"MOLTEN REGULATOR","Orin: That old regulator's gone berserk!",
         {GH_CRISIS_STRIKE,GH_CRISIS_FUSE,GH_CRISIS_STRIKE,GH_CRISIS_VALVE},
         {"Break the red-hot retaining pins.","Jump for the boiler cutoffs.",
          "Strike the exposed governor teeth.","Quench the overheating channels."},144},
        {"THORN ENGINE","Ivy: The irrigation engine is choking!",
         {GH_CRISIS_FUSE,GH_CRISIS_VALVE,GH_CRISIS_FUSE,GH_CRISIS_STRIKE},
         {"Reach the upper irrigation fuses.","Open the root-water controls.",
          "Catch the flowering relay seeds.","Break the tangled drive clamps."},144},
        {"CLOCKWORK SENTINEL","Kit: The clock is driving itself too fast!",
         {GH_CRISIS_FUSE,GH_CRISIS_STRIKE,GH_CRISIS_FUSE,GH_CRISIS_VALVE},
         {"Catch the suspended timing keys.","Punch the exposed gear catches.",
          "Synchronize the upper relays.","Set the clock's final regulators."},120},
        {"THE FEAST ENGINE","Crown: Shut it down before the last course!",
         {GH_CRISIS_VALVE,GH_CRISIS_FUSE,GH_CRISIS_STRIKE,GH_CRISIS_STRIKE},
         {"Restore the three safety circuits.","Leap for the upper power fuses.",
          "Smash the jammed governor locks.","Break the final three core clamps."},120}
    };
    return &scripts[chapter>=3 && chapter<=10?chapter-3:0];
}
static inline int gh_crisis_left(int width){return width-GH_CRISIS_SPAN;}
static inline int gh_crisis_right(int width){return width-12;}
static inline int gh_crisis_exit(int width){return gh_crisis_left(width)+16;}
static inline int gh_crisis_node_x(int width,int chapter,int phase,int node){
    static const unsigned char order[4][3]={{0,1,2},{2,0,1},{1,2,0},{0,2,1}};
    int slot=order[(phase+chapter-3)&3][node];
    return gh_crisis_left(width)+68+slot*143+4*((chapter+phase)%3);
}
static inline int gh_crisis_fuse_height(int chapter,int phase,int node){
    return 20+4*((chapter+phase+node)%4);
}
static inline int gh_crisis_open(const GhCrisis *c){
    int t=c->tick%72;return t>=18 && t<58;
}
static inline int gh_crisis_action(int chapter,const GhCrisis *c){
    return gh_crisis_script(chapter)->actions[c->phase];
}
static inline int gh_crisis_wave_x(int width,int chapter,const GhCrisis *c){
    int t=c->tick%gh_crisis_script(chapter)->period;
    if(t<36 || t>=108)return -1;
    int a=gh_crisis_left(width),b=gh_crisis_right(width);
    int d=(b-a)*(t-36)/71;
    return (chapter+c->phase)&1?b-d:a+d;
}
static inline int gh_crisis_warning(int chapter,const GhCrisis *c){
    int t=c->tick%gh_crisis_script(chapter)->period;return t>=12 && t<36;
}
/* Phase advance is only called after a real gameplay interaction. */
static inline int gh_crisis_advance(GhCrisis *c){
    if(++c->node<GH_CRISIS_NODES)return 0;
    c->node=0;c->tick=0;
    if(++c->phase<GH_CRISIS_PHASES)return 0;
    c->active=0;return 1;
}
#endif
