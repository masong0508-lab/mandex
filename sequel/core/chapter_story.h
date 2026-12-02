#ifndef GH_CHAPTER_STORY_H
#define GH_CHAPTER_STORY_H
/* The night kitchen story is resolved through the existing playable
   chapters. Each beat has two short lines for the handheld caption.
   The final chapter includes two additional epilogue shots. */
enum { GH_CHAPTER_BEAT=120 };
typedef struct {const char *speaker,*line;} GhChapterBeat;
static inline int gh_chapter_beats(int chapter){return chapter==10?5:3;}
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
      {{"MANDEX","Dinner should not blink at me.\nUnless it wants to tell me something."},
       {"THE STEW","The great feast engine is stuck.\nThe kitchens are starving each other."},
       {"MANDEX","Then dinner can wait.\nI'll follow the ferry lantern."}},
      {{"DOCK FOREMAN","The manifest proves the ice is missing.\nThe signal can bring our ferry home."},
       {"MANDEX","Every kitchen needs the same supplies.\nLet's get the cold rooms running."},
       {"DOCK FOREMAN","Tell Mara what you found at the market.\nThe ferry is ready for you."}},
      {{"MARA FROST","The ice is safe and the relay is lit.\nWe can keep tonight's food fresh."},
       {"MARA FROST","The engine's heat gauge never moved.\nAsk Elias about its glass lenses."},
       {"MANDEX","Cold storage is back in business.\nNow for the glassworks."}},
      {{"ELIAS GLASS","The kiln is safe. The lenses are clear.\nThe old gauge was reading backwards."},
       {"ELIAS GLASS","Someone sent every train to the depot.\nTess can reroute the dining cars."},
       {"MANDEX","A faulty lens and a lost train.\nThis is one very expensive dinner."}},
      {{"TESS RAIL","The dining supplies are on the rails.\nAll three crossing lights are working."},
       {"TESS RAIL","But the next station is underwater.\nNell needs help at the floodworks."},
       {"MANDEX","We can't serve soup from the street.\nLet's drain that channel."}},
      {{"NELL WATERS","Clean water is flowing again.\nThe filter warehouse is back online."},
       {"NELL WATERS","The furnace drew too much pressure.\nOrin is waiting for your dispatch."},
       {"MANDEX","Water first. Heat next.\nEven a stew needs the right balance."}},
      {{"ORIN COAL","The boiler is stable; coal is delivered.\nWe found the engine's jammed regulator."},
       {"ORIN COAL","It demanded heat without any water.\nThe gardens need fresh seeds now."},
       {"MANDEX","The machine can cook without burning.\nTime to bring the gardens back."}},
      {{"IVY GREEN","Water and seeds. The gardens can grow.\nFresh herbs will finish the feast."},
       {"IVY GREEN","The tower clock controls the engine.\nKit has the final dispatch codes."},
       {"MANDEX","From roots to rooftops.\nOne more climb before the banquet."}},
      {{"KIT HIGH","The lift is repaired. The codes are in.\nThe skyline beacons are answering."},
       {"KIT HIGH","Crown's feast engine can finally stop.\nBring the last supplies to his kitchen."},
       {"MANDEX","Ten thousand things for one good meal.\nLet's see this night through."}},
      {{"CHEF CROWN","The last supply crate has arrived.\nEvery district has sent its signal."},
       {"CHEF CROWN","My engine forgot who it cooked for.\nThe city showed it the way back."},
       {"MANDEX","No one eats alone tonight.\nOpen every door. Set every table."},
       {"THE STEW","I knew you'd follow the lanterns.\nNow the kitchens can laugh again."},
       {"MANDEX","From the market to the grand banquet.\nTHE END - THE CITY IS SERVED."}}
    };
    if(chapter<1||chapter>10)chapter=1;
    if(beat<0||beat>=gh_chapter_beats(chapter))beat=0;
    return story[chapter-1][beat];
}
#endif
