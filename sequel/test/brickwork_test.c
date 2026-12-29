#include "../core/market.h"
#include "../core/cinema.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Hold the actor, camera and animation at the same instant. Differences
   inside the jamb then come from damage to the masonry itself. */
static GhState pose;
static uint16_t samples[GH_WALL_HITS+1][GH_WIDTH*GH_HEIGHT];

const GhState *gh_state(void){ return &pose; }
static const char *prompt="";
const char *gh_prompt(void){ return prompt; }

static int brightness(uint16_t color){
  return 3*(color&31) + 6*((color>>5)&31) + ((color>>10)&31);
}

static int write_preview(const char *path){
  FILE *fp=fopen(path,"wb");
  if(!fp)return 0;
  fprintf(fp,"P6\n%d %d\n255\n",GH_WIDTH*2,GH_HEIGHT*2);
  for(int row=0;row<GH_HEIGHT*2;row++){
    for(int col=0;col<GH_WIDTH*2;col++){
      int shot=(row/GH_HEIGHT)*2 + col/GH_WIDTH;
      uint16_t color=samples[shot][(row%GH_HEIGHT)*GH_WIDTH + col%GH_WIDTH];
      unsigned char rgb[3];
      for(int c=0;c<3;c++)rgb[c]=(unsigned char)(((color>>(c*5))&31)*255/31);
      if(fwrite(rgb,1,3,fp)!=3){fclose(fp);return 0;}
    }
  }
  return fclose(fp)==0;
}

int main(int argc,char **argv){
  pose.area=GH_BATH;
  pose.x=GH_BRICKS-52;
  pose.y=GH_GROUND;
  pose.camera=pose.x-GH_WIDTH/2;
  pose.facing=1;
  pose.grounded=1;
  pose.frame=48;
  for(int hit=0;hit<=GH_WALL_HITS;hit++){
    pose.brick_hits=hit;
    gh_draw();
    memcpy(samples[hit],gh_pixels(),sizeof samples[hit]);
  }
  if(argc==2 && !write_preview(argv[1]))return EXIT_FAILURE;
  int changed[GH_WALL_HITS]={0}, min_light=310, max_light=0, horizontal_edges=0;
  for(int y=115;y<=156;y++){
    for(int x=GH_BRICKS-18;x<=GH_BRICKS+18;x++){
      int i=y*GH_WIDTH + x-pose.camera, light=brightness(samples[0][i]);
      if(light<min_light)min_light=light;
      if(light>max_light)max_light=light;
      if(abs(light-brightness(samples[0][i-GH_WIDTH]))>45)horizontal_edges++;
      for(int hit=0;hit<GH_WALL_HITS;hit++)
        changed[hit] += samples[hit][i]!=samples[hit+1][i];
    }
  }
  printf("Brick face contrast %d/310, %d course edges; damage changes %d / %d / %d pixels\n",
         max_light-min_light,horizontal_edges,changed[0],changed[1],changed[2]);
  /* A hairline impact or a HUD-only update cannot stand in for visible
     damage on the 256-pixel handheld display. */
  if(max_light-min_light<80 || horizontal_edges<100 ||
     changed[0]<20 || changed[1]<20 || changed[2]<150)return EXIT_FAILURE;
  /* Market sign and vendor animation use real RGB555 output. The
     actor is clear of these samples and the camera stays still. */
  memset(&pose,0,sizeof pose);
  pose.area=GH_MARKET;pose.x=32;pose.y=GH_GROUND;pose.facing=1;pose.grounded=1;
  pose.frame=0;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.visits=1;
  gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  int tag_changes=0;
  for(int y=145;y<=152;y++)for(int x=GH_STALL_A+23;x<=GH_STALL_A+28;x++)
    tag_changes+=samples[0][y*GH_WIDTH+x]!=samples[1][y*GH_WIDTH+x];
  if(tag_changes<4)return EXIT_FAILURE;
  pose.visits=0;pose.frame=104;
  gh_draw();memcpy(samples[2],gh_pixels(),sizeof samples[2]);
  int eye_changes=0;
  for(int y=119;y<=120;y++)for(int x=GH_STALL_A+8;x<=GH_STALL_A+11;x++)
    eye_changes+=samples[0][y*GH_WIDTH+x]!=samples[2][y*GH_WIDTH+x];
  if(eye_changes<2)return EXIT_FAILURE;
  printf("Market art: order tag %d changed pixels, blink %d changed pixels\n",tag_changes,eye_changes);
  /* The HUD's digit is tied to actual visited-stall bits. */
  pose.frame=0;pose.visits=0;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.visits=7;
  gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  int hud_changes=0;
  for(int y=5;y<12;y++)for(int x=230;x<235;x++)
    hud_changes+=samples[0][y*GH_WIDTH+x]!=samples[1][y*GH_WIDTH+x];
  if(hud_changes<3)return EXIT_FAILURE;
  printf("Clue counter changes %d pixels\n",hud_changes);
  /* A real hit is a world-space effect: change only its latched timer,
     without moving the actor or altering the broken masonry. */
  memset(&pose,0,sizeof pose);
  pose.area=GH_MARKET;pose.x=GH_SHUTTER-20;pose.y=GH_GROUND;
  pose.camera=pose.x-110;pose.facing=1;pose.grounded=1;
  pose.shutter_hits=3;pose.impact_x=GH_SHUTTER;pose.impact_y=GH_GROUND-22;
  pose.impact_face=1;pose.impact_break=1;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.impact_ticks=GH_IMPACT_TICKS;
  gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  pose.impact_ticks=GH_IMPACT_TICKS-9;
  gh_draw();memcpy(samples[2],gh_pixels(),sizeof samples[2]);
  int first=0,motion=0;
  for(int y=110;y<158;y++)for(int x=GH_SHUTTER-25;x<=GH_SHUTTER+25;x++) {
    int i=y*GH_WIDTH+x-pose.camera;
    first+=samples[0][i]!=samples[1][i];
    motion+=samples[1][i]!=samples[2][i];
  }
  if(first<8 || motion<8)return EXIT_FAILURE;
  printf("Barrier impact: %d changed pixels, %d animation changes\n",first,motion);
  memset(&pose,0,sizeof pose);
  pose.area=GH_WHARF;pose.x=GH_SIGNAL-25;pose.camera=GH_WHARF_WIDTH-GH_WIDTH;
  pose.y=GH_GROUND;pose.grounded=1;pose.facing=1;
  pose.wharf_tags=3;pose.wharf_gate_a=pose.wharf_gate_b=3;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.wharf_done=1;
  gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  int signal=0;
  for(int y=98;y<114;++y)for(int x=GH_SIGNAL-9;x<GH_SIGNAL+10;++x) {
    int i=y*GH_WIDTH+x-pose.camera;
    signal+=samples[0][i]!=samples[1][i];
  }
  if(signal<15)return EXIT_FAILURE;
  printf("Wharf signal: %d changed pixels\n",signal);
  /* The clapper leaves the rack, appears inside the bell, then swings. */
  pose.camera=280;pose.x=408;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.wharf_bell=GH_BELL_CARRIED;
  gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  pose.wharf_bell=GH_BELL_FITTED;
  gh_draw();memcpy(samples[2],gh_pixels(),sizeof samples[2]);
  pose.bell_ring_ticks=GH_BELL_RING_TICKS-4;
  gh_draw();
  int rack=0,fitted=0,swing=0;
  for(int y=45;y<GH_ROOF;++y)for(int dx=-14;dx<=14;++dx){
    int i=y*GH_WIDTH+GH_CLAPPER_RACK-pose.camera+dx;
    rack+=samples[0][i]!=samples[1][i];
    i=y*GH_WIDTH+GH_FOG_BELL-pose.camera+dx;
    fitted+=samples[1][i]!=samples[2][i];
    swing+=samples[2][i]!=gh_pixels()[i];
  }
  printf("Wharf rack, bell repair and swing: %d / %d / %d changed pixels\n",rack,fitted,swing);
  if(rack<8 || fitted<6 || swing<12)return EXIT_FAILURE;
  memset(&pose,0,sizeof pose);
  pose.area=GH_WHARF;pose.board_open=1;pose.job_selected=0;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.job_selected=4999;
  gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  int board=0;
  for(int i=0;i<GH_WIDTH*GH_HEIGHT;++i)board+=samples[0][i]!=samples[1][i];
  if(board<100)return EXIT_FAILURE;
  pose.board_open=0;pose.area=GH_WORKSITE;pose.x=58;pose.y=GH_GROUND;pose.grounded=1;pose.facing=1;
  gh_job_layout(0,&pose.site);gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  gh_job_layout(4999,&pose.site);gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  int themed=0;
  for(int i=0;i<GH_WIDTH*GH_HEIGHT;++i)themed+=samples[0][i]!=samples[1][i];
  if(themed<500)return EXIT_FAILURE;
  printf("District board: %d pixels; themed site: %d pixels\n",board,themed);
  /* The first gate is offscreen. Its release must still advance the visible
     objective, even when the number of recovered tags has not changed. */
  pose.work_story=3;pose.work_stage=GH_SECTOR_STREET;
  gh_story_sector_layout(3,GH_SECTOR_STREET,&pose.site);
  pose.x=pose.site.terminal;pose.camera=pose.site.width-GH_WIDTH;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.work_hits[0]=pose.site.strength[0];gh_draw();
  if(!memcmp(samples[0],gh_pixels(),GH_WIDTH*38*sizeof(uint16_t))){
    puts("Offscreen gate completion did not advance worksite directions");return EXIT_FAILURE;
  }
  /* The native screen has room for about 40 letters per line. Check that
     text at the end of a freight instruction survives beside a Use prompt. */
  prompt="USE  Lift supply crate";pose.message_ticks=120;
  pose.message="Secure the roof permit before lifting cargo.";
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.message="Secure the roof permit before lifting cargx.";gh_draw();
  if(!memcmp(samples[0]+GH_WIDTH*160,gh_pixels()+GH_WIDTH*160,GH_WIDTH*32*sizeof(uint16_t))){
    puts("Long interaction caption lost its ending");return EXIT_FAILURE;
  }
  puts("Worksite directions advance with the route; long captions retain their final word.");
  prompt="";
  memset(&pose,0,sizeof pose);
  pose.area=GH_WORKSITE;pose.work_story=3;pose.work_stage=GH_SECTOR_RELAY;
  gh_story_sector_layout(3,GH_SECTOR_RELAY,&pose.site);
  pose.x=pose.site.tag[0]-40;pose.camera=pose.x-110;
  pose.y=GH_GROUND;pose.grounded=1;pose.facing=1;
  gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
  pose.work_tags=1;
  gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
  int lit=0,x=pose.site.tag[0]-pose.camera,y=GH_GROUND-gh_relay_height(pose.site.theme,0)-15;
  for(int dy=-12;dy<=12;++dy)for(int dx=-12;dx<=12;++dx)
    lit+=samples[0][(y+dy)*GH_WIDTH+x+dx]!=samples[1][(y+dy)*GH_WIDTH+x+dx];
  if(lit<30)return EXIT_FAILURE;
  printf("Signal hoop activation: %d pixels\n",lit);
  /* The cinematic must render the actual district route, with distinct
     establishing, map and return shots, without mutating the live state. */
  for(int chapter=3;chapter<=GH_CHAPTERS;++chapter)for(int stage=0;stage<GH_STORY_SECTORS;++stage){
    memset(&pose,0,sizeof pose);
    pose.area=GH_WORKSITE;pose.work_story=chapter;pose.work_stage=stage;
    gh_story_sector_layout(chapter,stage,&pose.site);
    pose.x=GH_WORK_CONTACT_X;pose.y=GH_GROUND;pose.facing=1;pose.grounded=1;
    pose.briefing_ticks=GH_BRIEF_TOTAL-36;
    GhState before=pose;
    gh_draw();memcpy(samples[0],gh_pixels(),sizeof samples[0]);
    if(memcmp(&before,&pose,sizeof pose))return EXIT_FAILURE;
    pose.briefing_ticks=GH_BRIEF_TOTAL-GH_BRIEF_BEAT-36;
    before=pose;
    gh_draw();memcpy(samples[1],gh_pixels(),sizeof samples[1]);
    if(memcmp(&before,&pose,sizeof pose))return EXIT_FAILURE;
    pose.briefing_ticks=36;
    before=pose;
    gh_draw();memcpy(samples[2],gh_pixels(),sizeof samples[2]);
    if(memcmp(&before,&pose,sizeof pose))return EXIT_FAILURE;
    int map=0,ret=0;
    for(int i=0;i<GH_WIDTH*GH_HEIGHT;++i){
      map+=samples[0][i]!=samples[1][i];
      ret+=samples[1][i]!=samples[2][i];
    }
    if(map<300||ret<300)return EXIT_FAILURE;
  }
  puts("All 32 story briefings have distinct route shots and preserve live state.");
  int chapter_shots=0;
  unsigned roles=0;
  for(int chapter=1;chapter<=GH_CHAPTERS;++chapter){
    memset(&pose,0,sizeof pose);
    pose.area=chapter==1?GH_MARKET:chapter==2?GH_WHARF:GH_WORKSITE;
    pose.work_story=chapter>2?chapter:0;pose.work_stage=GH_SECTOR_RELAY;
    if(chapter>2)gh_story_sector_layout(chapter,GH_SECTOR_RELAY,&pose.site);
    pose.x=chapter==1?GH_POT:chapter==2?GH_SIGNAL:pose.site.terminal;
    pose.camera=gh_phys_clamp(pose.x-110,0,gh_world_width(&pose)-GH_WIDTH);
    pose.y=chapter==1?GH_ROOF:GH_GROUND;pose.grounded=1;pose.facing=1;
    pose.won=1;pose.wharf_done=chapter>=2;pose.work_finished=chapter>2;
    pose.chapter_scene=chapter;
    for(int beat=0;beat<gh_chapter_beats(chapter);++beat){
      pose.chapter_ticks=gh_chapter_duration(chapter)-beat*GH_CHAPTER_BEAT-30;
      GhState before=pose;
      gh_draw();
      if(memcmp(&before,&pose,sizeof pose))return EXIT_FAILURE;
      memcpy(samples[beat&1],gh_pixels(),sizeof samples[0]);
      if(beat&&!memcmp(samples[0],samples[1],sizeof samples[0]))return EXIT_FAILURE;
      int role=gh_cine_role(gh_chapter_beat(chapter,beat).speaker);
      roles|=1u<<role;
      GhCinePose frame=gh_cine_pose(role,30,GH_CHAPTER_BEAT);
      /* Freeze the world and compare two points of the same speaking shot. */
      memcpy(samples[2],gh_pixels(),sizeof samples[2]);
      pose.chapter_ticks=gh_chapter_duration(chapter)-beat*GH_CHAPTER_BEAT-60;
      before=pose;gh_draw();
      if(memcmp(&before,&pose,sizeof pose))return EXIT_FAILURE;
      int motion=0;
      for(int y=44;y<129;++y)for(int x=frame.left+3;x<frame.left+GH_CINE_PANEL_W-3;++x)
          motion+=samples[2][y*GH_WIDTH+x]!=gh_pixels()[y*GH_WIDTH+x];
      if(motion<12)return EXIT_FAILURE;
      /* Both sides stay in the same real space. A listener can react
         to an accent, but must not mouth the active actor's words. */
      int audience=0;
      int other=role==GH_CINE_MANDEX?145:7;
      for(int y=52;y<115;++y)for(int x=other+15;x<other+90;++x)
          audience+=samples[2][y*GH_WIDTH+x]!=gh_pixels()[y*GH_WIDTH+x];
      if(audience<16)return EXIT_FAILURE;
      const char *line=gh_chapter_beat(chapter,beat).line;
      unsigned voiced=0,blinks=0,peak=0;
      for(int t=0;t<GH_CHAPTER_BEAT;t++){
          GhCinePose active=gh_cine_act(role,t,GH_CHAPTER_BEAT,beat,1,line);
          GhCinePose quiet=gh_cine_act(role,t,GH_CHAPTER_BEAT,beat,0,line);
          if(quiet.mouth || quiet.gesture || active.mouth<0 || active.mouth>3)return EXIT_FAILURE;
          voiced+=active.mouth>0;blinks+=active.blink==2;peak+=active.gesture>=18;
      }
      if(!voiced||!blinks||!peak)return EXIT_FAILURE;
      ++chapter_shots;
    }
  }
  if(roles!=((1u<<GH_CINE_COUNT)-1u))return EXIT_FAILURE;
  for(int role=0;role<GH_CINE_COUNT;++role){
      GhCinePose a=gh_cine_pose(role,0,120),z=gh_cine_pose(role,120,120);
      if(a.left<0||a.left+GH_CINE_PANEL_W>GH_WIDTH||a.gesture||z.gesture||a.bob!=z.bob)return EXIT_FAILURE;
  }
  printf("CINEMA_CAST_PASS %d speaking roles; %d animated read-only shots\n",GH_CINE_COUNT,chapter_shots);
  printf("CHAPTER_STORY_PASS %d distinct narrative beats\n",chapter_shots);
  return EXIT_SUCCESS;
}
