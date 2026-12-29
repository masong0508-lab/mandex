#ifndef GH_CHAPTER_STORY_H
#define GH_CHAPTER_STORY_H
/* Use a two-second beat for each exchange. The final reply brings back
   the wink from the market and lands on the second caption line. */
enum { GH_CHAPTER_BEAT=120 };
typedef struct {const char *speaker,*line;} GhChapterBeat;
static inline int gh_chapter_beats(int chapter){return chapter==10?8:6;}
static inline int gh_chapter_duration(int chapter){return gh_chapter_beats(chapter)*GH_CHAPTER_BEAT;}
static inline int gh_chapter_beat_index(int chapter,int remaining){
    int i=(gh_chapter_duration(chapter)-remaining)/GH_CHAPTER_BEAT;
    return i<0?0:i>=gh_chapter_beats(chapter)?gh_chapter_beats(chapter)-1:i;
}
static inline const char *gh_chapter_title(int chapter){
    static const char *const title[]={
      "THE WINKING STEW","A LANTERN IN THE FOG","THE MELTING ICE",
      "THE CRACKED LENS","THE LOST MIDNIGHT TRAIN","THE FLOODED KITCHEN",
      "HEART OF THE FURNACE","SEEDS ABOVE THE SMOKE","THE CLOCK ABOVE THE CITY",
      "THE LAST COURSE"
    };
    return title[chapter>=1&&chapter<=10?chapter-1:0];
}
static inline GhChapterBeat gh_chapter_beat(int chapter,int beat){
    static const GhChapterBeat story[10][5]={
      {{"MANDEX","Did my dinner just wink?"},
       {"THE STEW","Twice. The feast engine's jammed."},
       {"MANDEX","I'll follow the ferry light."}},
      {{"DOCK FOREMAN","Our ice is still offshore."},
       {"MANDEX","The ferry can see us now."},
       {"DOCK FOREMAN","I'll bring back dessert."}},
      {{"MARA FROST","The ice will hold till dawn."},
       {"MARA FROST","But the gauge says boiling."},
       {"MANDEX","Elias owes me an explanation."}},
      {{"ELIAS GLASS","Look through this lens."},
       {"ELIAS GLASS","The dial reads backwards."},
       {"MANDEX","Who's driving the oven train?"}},
      {{"TESS RAIL","The dining cars are here."},
       {"TESS RAIL","All three lights are green."},
       {"MANDEX","I'll find Nell. Save me a seat."}},
      {{"NELL WATERS","Listen. Hear that drip?"},
       {"NELL WATERS","The whole kitchen did that."},
       {"MANDEX","Orin's been waiting for that."}},
      {{"ORIN COAL","Steam. Beautiful, ordinary steam."},
       {"ORIN COAL","Crown's valve let heat in dry."},
       {"MANDEX","I'll tell Ivy to set six places."}},
      {{"IVY GREEN","Water! Look at that basil."},
       {"IVY GREEN","Smell it on your sleeve?"},
       {"MANDEX","Last stop. The clock tower."}},
      {{"KIT HIGH","The lift's running again."},
       {"KIT HIGH","See those lights? Every kitchen."},
       {"MANDEX","Time to give it back."}},
      {{"CHEF CROWN","Every crate made it."},
       {"CHEF CROWN","I counted crates. I forgot people."},
       {"MANDEX","Open the doors. Bring more chairs!"},
       {"THE STEW","One last thing. Try the stew."},
       {"MANDEX","You winked again.\nTHE END - THE CITY IS SERVED."}}
    };
    static const GhChapterBeat extra[10][3]={
      {{"MANDEX","Is that why the stalls are empty?"},
       {"THE STEW","Crown locked out all the cooks."},
       {"MANDEX","Over my dead appetite."}},
      {{"RAFE","Nice signal, cape boy."},
       {"DOCK FOREMAN","Mara's waiting at the icehouse."},
       {"MANDEX","Keep a light on for me."}},
      {{"MARA FROST","The chiller fought its own valves."},
       {"MANDEX","Where does that wire go?"},
       {"MARA FROST","Straight to the glassworks."}},
      {{"ELIAS GLASS","I nearly burned the place down."},
       {"MANDEX","Keep that gauge. We'll need proof."},
       {"ELIAS GLASS","I'll show Crown myself."}},
      {{"TESS RAIL","You saved my whole crew."},
       {"MANDEX","Then why are we stopping?"},
       {"TESS RAIL","Next station's underwater."}},
      {{"NELL WATERS","Now the pumps are ours again."},
       {"MANDEX","How's the pressure uphill?"},
       {"NELL WATERS","Enough to cool the furnace."}},
      {{"ORIN COAL","We tore it out by the roots."},
       {"MANDEX","And the garden pipes?"},
       {"ORIN COAL","Running. We're taking tonight off."}},
      {{"IVY GREEN","We beat the thorn engine."},
       {"MANDEX","Can I keep this sprig?"},
       {"IVY GREEN","Take two. One for Silas."}},
      {{"KIT HIGH","That clock can't lock us out now."},
       {"MANDEX","What about Crown?"},
       {"KIT HIGH","Here. His override key."}},
      {{"CHEF CROWN","You can keep that key."},
       {"RAFE","I saved you a seat, cape boy."},
       {"MANDEX","Is there room for the night shift?"}}
    };
    if(chapter<1||chapter>10)chapter=1;
    if(beat<0||beat>=gh_chapter_beats(chapter))beat=0;
    if(beat<2)return story[chapter-1][beat];
    if(beat<5)return extra[chapter-1][beat-2];
    return story[chapter-1][beat-3];
}
#endif
