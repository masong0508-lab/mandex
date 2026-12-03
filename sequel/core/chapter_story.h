#ifndef GH_CHAPTER_STORY_H
#define GH_CHAPTER_STORY_H
/* Preserve all original story beats, adding three character-driven
   scenes per chapter. Captions fit the original handheld viewport. */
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
    static const GhChapterBeat extra[10][3]={
      {{"MANDEX","That explains the empty stalls.\nWho built this ridiculous machine?"},
       {"THE STEW","Crown wanted a feast for everyone.\nHe forgot to ask the cooks."},
       {"MANDEX","Then I'll ask them myself.\nSomebody owes this city dinner."}},
      {{"RAFE","You got the ferry through the fog.\nNot bad for a man in a cape."},
       {"DOCK FOREMAN","The routes are marked on the board.\nTake a breath between districts."},
       {"MANDEX","I'll be back when the city's fed.\nKeep a lantern burning for me."}},
      {{"MARA FROST","The chiller fought its own valves.\nSomebody locked its safety override."},
       {"MANDEX","So the fault is higher up the line.\nCan you trace the old wiring?"},
       {"MARA FROST","I'll send the readings to the wharf.\nThe crew can work in peace again."}},
      {{"ELIAS GLASS","That sentinel was meant to shield us.\nIt was burning through our windows."},
       {"MANDEX","Keep the good lenses. Scrap the rest.\nWe'll need proof for Crown."},
       {"ELIAS GLASS","I'll bring the broken gauge with me.\nThere will be no hiding this fault."}},
      {{"TESS RAIL","You stopped the runaway oven train.\nThe crew can finally unload it."},
       {"MANDEX","The whole city is one big kitchen.\nNobody gets to hoard the supplies."},
       {"TESS RAIL","The ferry has room for the workers.\nWe'll meet you at the banquet."}},
      {{"NELL WATERS","The pressure monster is quiet now.\nWe can send water up the hill."},
       {"MANDEX","Let the workers set their own flow.\nCrown's controls can wait."},
       {"NELL WATERS","The next shipment is already moving.\nTell Orin he has water again."}},
      {{"ORIN COAL","You broke the regulator's iron grip.\nThe furnace answers to us now."},
       {"MANDEX","A machine should serve the crew.\nNot the other way around."},
       {"ORIN COAL","The furnace hands will join the feast.\nWe've earned a night off."}},
      {{"IVY GREEN","The thorn engine won't drain us dry.\nLook, the first beds are flowering."},
       {"MANDEX","That's the first good smell all night.\nSave some herbs for the main course."},
       {"IVY GREEN","The gardens are open to everybody.\nI'll send a basket down to Silas."}},
      {{"KIT HIGH","The sentinel clock is on our time.\nCrown can't lock the supply lines."},
       {"MANDEX","Then no one has to work past dawn.\nGet the tower crew to the wharf."},
       {"KIT HIGH","Take the old override key, Mandex.\nBring the kitchens their own future."}},
      {{"CHEF CROWN","I heard the workers, finally.\nThe machine was never the feast."},
       {"RAFE","The whole city's coming to dinner.\nI saved you a place next to me."},
       {"MANDEX","Make room for the night shift too.\nWe didn't do this alone."}}
    };
    if(chapter<1||chapter>10)chapter=1;
    if(beat<0||beat>=gh_chapter_beats(chapter))beat=0;
    if(beat<2)return story[chapter-1][beat];
    if(beat<5)return extra[chapter-1][beat-2];
    return story[chapter-1][beat-3];
}
#endif
