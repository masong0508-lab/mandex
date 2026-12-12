/* Rare collapsing-room escape: structural condition, HP weighting, one
 * chance only, no ghost invincibility, and all death causes. Fixed and float.
 * This compiles the real game core; no mocks for the escape rules. */
#include <stdio.h>
#include <string.h>
#include "../core/mx.c"
static MxWorld w;
#define CHECK(v,msg) do{if(!(v)){fprintf(stderr,"collapse-survivor: %s (line %d)\n",msg,__LINE__);return 1;}}while(0)
static void init(int hp){
  memset(&w,0,sizeof w);
  w.state=MX_PLAY;w.nrooms=1;
  MxRoom *r=&w.rooms[0];
  r->x=20;r->y=20;r->w=10;r->h=8;
  w.room_frame_orig[0]=36;
  w.room_frame_init[0]=0; /* wallpaper was already stripped by collapse */
  w.ntargets=1;
  MxTarget *t=&w.targets[0];
  t->x=R(24.5);t->y=RI(24);t->alive=1;
  t->hp=hp;t->hpmax=hp;t->room_id=0;
  /* Actual footing at y=25, inside the room, not counted in the frame. */
  for(int x=19;x<=31;x++)w.grid[IDX(x,25)]=MX_STONE;
}
static unsigned successful_seed(int chance){
  const real threshold=rdiv(RI(chance),RI(4096));
  for(unsigned i=0;i<200000;i++){
    w.rng=i;
    if(rrand(&w)<threshold)return i;
  }
  return 0xffffffffu;
}
int main(void){
  /* Independent uncapped perimeter count across clipped rooms, damage
     levels and the inclusive 40% threshold. The survivor roll must
     still get the exact count whenever the structure actually fails. */
  unsigned seed=0x912ccfa1u;
  for(int k=0;k<512;++k){
    seed=seed*1664525u+1013904223u;
    MxRoom r={.x=(uint8_t)(seed%130),.y=(uint8_t)((seed>>8)%65),
              .w=(uint8_t)(1+(seed>>16)%40),.h=(uint8_t)(1+(seed>>24)%30)};
    for(int i=0;i<MX_ROWS*MX_COLS;++i){
      seed=seed*1664525u+1013904223u;
      w.grid[i]=(seed>>24)<(unsigned)(64+(k%4)*60)?MX_STONE:0;
    }
    int full=0;
    for(int x=r.x;x<r.x+r.w;++x){
      if(INB(x,r.y-1)&&w.grid[IDX(x,r.y-1)])++full;
      if(INB(x,r.y+r.h)&&w.grid[IDX(x,r.y+r.h)])++full;
    }
    for(int y=r.y;y<r.y+r.h;++y){
      if(INB(r.x-1,y)&&w.grid[IDX(r.x-1,y)])++full;
      if(INB(r.x+r.w,y)&&w.grid[IDX(r.x+r.w,y)])++full;
    }
    int limit=(2*(r.w+r.h))*2/5+1;
    CHECK(paper_frame_support(&w,&r)==full,"uncapped support count changed");
    CHECK(paper_frame_support_limit(&w,&r,limit)==(full<limit?full:limit),
          "limited support count changed collapse decision");
  }
  puts("ROOM_SUPPORT_CAP_PASS 512 clipped and damaged rooms");
  for(int k=0;k<256;++k){
    memset(w.grid,0,sizeof w.grid);
    memset(w.paper,17,sizeof w.paper);
    w.nrooms=5;
    static uint8_t expected[MX_ROWS*MX_COLS];
    memset(expected,17,sizeof expected);
    for(int i=0;i<w.nrooms;++i){
      seed=seed*1664525u+1013904223u;
      MxRoom r={.x=(uint8_t)(seed%140),.y=(uint8_t)((seed>>8)%76),
                .w=(uint8_t)(1+(seed>>16)%45),.h=(uint8_t)(1+(seed>>24)%30)};
      w.rooms[i]=r;w.room_frame_init[i]=20;
      for(int y=r.y;y<r.y+r.h;++y)for(int x=r.x;x<r.x+r.w;++x)
        if(INB(x,y))expected[IDX(x,y)]=0;
    }
    w.paper_dirty=1;
    paper_room_update(&w);
    CHECK(!memcmp(w.paper,expected,sizeof expected),"clipped wallpaper footprint changed");
    CHECK(!w.paper_dirty,"room clear dirty flag");
    for(int i=0;i<w.nrooms;++i)
      CHECK(!w.room_frame_init[i],"room clear bookkeeping");
  }
  puts("ROOM_CLEAR_SPAN_PASS 256 clipped and overlapping room worlds");
  /* Four-cell rendering predicate must never skip exposed wallpaper,
     including unaligned pointers, nonzero high bytes and mixed words. */
  unsigned skipped=0;
  for(int k=0;k<32768;++k){
    uint8_t paper[9],grid[9];
    for(int j=0;j<9;++j){
      seed=seed*1664525u+1013904223u;
      paper[j]=(seed>>24)<(unsigned)(k%4*72)?(uint8_t)(seed>>8):0;
      seed=seed*1664525u+1013904223u;
      grid[j]=(seed>>24)<(unsigned)(k%5*60)?(uint8_t)(seed>>16):0;
    }
    int offset=k&3,hidden=mx_room_hidden4(paper+offset,grid+offset);
    if(hidden){
      ++skipped;
      for(int j=offset;j<offset+4;++j)
        CHECK(!paper[j]||grid[j],"hidden word skipped visible wallpaper");
    }
  }
  CHECK(skipped>0,"word skip path not exercised");
  printf("ROOM_HIDDEN_WORD_PASS cases=32768 skips=%u\n",skipped);
  /* Test the real AI search against its original per-probe reference
     with fractional positions, map boundaries, and exact left/right ties. */
  unsigned found=0;
  for(int k=0;k<128;++k){
    for(int j=0;j<MX_COLS*MX_ROWS;++j){
      seed=seed*1664525u+1013904223u;
      w.grid[j]=(seed>>24)<(unsigned)(20+(k%4)*60)?MX_STONE:0;
    }
    for(int j=0;j<64;++j){
      seed=seed*1664525u+1013904223u;
      MxTarget t={0};
      t.x=RI((int)(seed%150)-15)+R(0.125)*(int)((seed>>16)&7u);
      seed=seed*1664525u+1013904223u;
      t.y=RI((int)(seed%76)-8)+R(0.125)*(int)((seed>>16)&7u);
      real a=RI(-100),b=a;
      int ra=lord_cover_impl(&w,&t,&a,1),rb=lord_cover_impl(&w,&t,&b,0);
      CHECK(ra==rb&&a==b,"nearest roofed refuge selection changed");
      found+=(unsigned)rb;
    }
  }
  CHECK(found>0,"no cover fixture found");
  printf("LORD_COVER_ROW_PASS cases=8192 found=%u\n",found);
  init(3);
  MxTarget *t=&w.targets[0];
  /* Full room frame: all the roof, floor, and two posts still stand. */
  for(int x=20;x<30;x++){w.grid[IDX(x,19)]=MX_STONE;w.grid[IDX(x,28)]=MX_STONE;}
  for(int y=20;y<28;y++){w.grid[IDX(19,y)]=MX_STONE;w.grid[IDX(30,y)]=MX_STONE;}
  CHECK(paper_frame_support(&w,&w.rooms[0])==36,"room frame fixture wrong");
  CHECK(!collapse_survive(&w,t)&&!t->collapse_rolled,"intact room got miracle escape");
  /* More than 40% frame remains: a normal knockdown, not a collapse. */
  for(int x=20;x<30;x++)w.grid[IDX(x,19)]=0;
  for(int y=20;y<28;y++)w.grid[IDX(19,y)]=0;
  CHECK(paper_frame_support(&w,&w.rooms[0])==18,"partial frame fixture wrong");
  CHECK(!collapse_survive(&w,t)&&!t->collapse_rolled,"unbroken room qualified");
  memset(w.grid,0,sizeof w.grid);
  CHECK(paper_frame_support(&w,&w.rooms[0])==0,"full collapse fixture wrong");
  /* A collapse with no room to stand or duck is not survivable. */
  for(int y=21;y<=26;y++)for(int x=21;x<=27;x++)w.grid[IDX(x,y)]=MX_STONE;
  CHECK(!collapse_survive(&w,t)&&!t->collapse_rolled,"buried with no air pocket");
  memset(w.grid,0,sizeof w.grid);
  CHECK(!collapse_survive(&w,t)&&!t->collapse_rolled,
        "cannot escape from a free-floating pocket without solid footing");
  for(int x=19;x<=31;x++)w.grid[IDX(x,25)]=MX_STONE;
  t->room_id=255;
  CHECK(!collapse_survive(&w,t),"outdoor target got room survivor event");
  t->room_id=0;
  /* Very rare even at 3HP, deterministic RNG seed for one known lucky try. */
  unsigned lucky=successful_seed(45+(3-1)*65);
  CHECK(lucky!=0xffffffffu,"failed to find one rare qualifying roll");
  w.rng=lucky;
  CHECK(collapse_survive(&w,t),"full collapse with lucky roll must survive");
  CHECK(t->hp==2&&t->alive&&t->collapse_rolled==2,"must lose HP and remain alive");
  CHECK(t->inv>0&&t->stun>0&&t->vy==0,"no survivor grace / injury");
  CHECK(w.nev==1&&w.ev[0].type==EV_SURVIVOR&&w.ev[0].m==2,"no survivor FX event");
  w.nev=MX_MAX_EVENTS;w.ev[MX_MAX_EVENTS-1].type=EV_CELL;
  ev(&w,EV_SURVIVOR,t->x,t->y,t->hp,0,0);
  CHECK(w.nev==MX_MAX_EVENTS&&w.ev[MX_MAX_EVENTS-1].type==EV_SURVIVOR,
        "rare survivor announcement lost under debris event saturation");
  CHECK(!collapse_survive(&w,t),"one landlord survived multiple times");
  CHECK(t->wind==0&&t->dodge>0&&t->dd<0,"survivor must cancel attack and flee away from room center");
  t->stun=0;real oldx=t->x;
  lord_ai(&w,t,R(0.016));
  CHECK(t->x<oldx&&t->mv==2,"wounded landlord did not retreat after recovering");
  kill_hard(&w,t); CHECK(!t->alive,"escaped landlord permanently invulnerable");
  init(1); t=&w.targets[0];
  lucky=successful_seed(45);
  CHECK(lucky!=0xffffffffu,"missing one HP rare seed");
  w.rng=lucky;
  CHECK(collapse_survive(&w,t)&&t->hp==1,"one-HP miracle removed final playable target");
  init(1);t=&w.targets[0];
  /* A deliberately unlucky roll must be final, not rerolled next frame. */
  unsigned unlucky=0;
  for(;unlucky<200000;unlucky++){w.rng=unlucky;if(rrand(&w)>R(0.5))break;}
  CHECK(unlucky<200000,"could not choose unlucky seed");
  w.rng=unlucky;
  CHECK(!collapse_survive(&w,t)&&t->collapse_rolled==1,"unlucky attempt must mark one-time use");
  CHECK(!collapse_survive(&w,t),"unsuccessful collapse escape rerolled");
  /* A destroyed rubble cell must not hit an enemy from beyond the grave.
     A live cell in exactly the same place, moving at the same speed, must. */
  init(1); t=&w.targets[0];t->room_id=255;
  MxChunk *ch=&w.chunks[0];
  ch->active=1;ch->count=1;ch->rad=RI(2);
  ch->x=t->x;ch->y=t->y;ch->vx=RI(30);
  ch->cells[0].wx=t->x;ch->cells[0].wy=t->y;ch->cells[0].dead=1;
  upd_targets(&w,R(0.016));
  CHECK(t->alive,"a dead rubble cell killed a landlord (invisible collision)");
  ch->cells[0].dead=0;
  upd_targets(&w,R(0.016));
  CHECK(!t->alive,"live fast-moving rubble did not register a real collision");
  /* Stationary slabs are skipped, but spinning slabs and sleepers with
     a fresh impulse must still cause a genuine impact. */
  init(1);t=&w.targets[0];t->room_id=255;
  ch=&w.chunks[0];ch->active=1;ch->count=MX_CHUNK_CELLS;ch->rad=RI(3);
  ch->x=t->x-RI(2);ch->y=t->y;
  for(int i=0;i<ch->count;i++){ch->cells[i].wx=t->x;ch->cells[i].wy=t->y;}
  upd_targets(&w,R(0.016));
  CHECK(t->alive&&!t->inv&&!t->stun,"motionless debris inflicted an impact");
  ch->w=RI(12);
  upd_targets(&w,R(0.016));
  CHECK(!t->alive,"pure rotation failed to impart a real impact");
  init(1);t=&w.targets[0];t->room_id=255;
  ch=&w.chunks[0];ch->active=1;ch->rest=1;ch->count=1;ch->rad=RI(3);
  ch->x=t->x;ch->y=t->y;ch->vx=RI(30);
  ch->cells[0].wx=t->x;ch->cells[0].wy=t->y;
  upd_targets(&w,R(0.016));
  CHECK(!t->alive,"resting flag hid a fresh debris impulse");
  /* Large high-velocity chunks must not hit a landlord through fixed-point
     squared-distance wrapping. Keep chunk centroid nearby to deliberately
     exercise the per-cell guard; a single far-flung cell is still harmless. */
  init(1);t=&w.targets[0];t->room_id=255;
  ch=&w.chunks[0];ch->active=1;ch->count=1;ch->rad=RI(2048);
  ch->x=t->x;ch->y=t->y;ch->vx=RI(30);
  ch->cells[0].wx=t->x+RI(2000);
  ch->cells[0].wy=t->y;ch->cells[0].dead=0;
  upd_targets(&w,R(0.016));
  CHECK(t->alive,"long-flung rubble caused a ghost collision due to fixed-point distance overflow");
  /* Real two-chunk pile-up: the first impact triggers a lucky miracle,
     the second MUST NOT evaporate the brief recovery grace. One HP is
     deliberate: kill_target_ex ignores normal damage grace at 1 HP. */
  init(1);t=&w.targets[0];
  lucky=successful_seed(45);
  CHECK(lucky!=0xffffffffu,"no deterministic rescue seed for overlapping chunks");
  w.rng=lucky;
  for(int c=0;c<2;c++){
    ch=&w.chunks[c];ch->active=1;ch->count=1;ch->rad=RI(2);
    ch->x=t->x;ch->y=t->y;ch->vx=RI(30);
    ch->cells[0].wx=t->x;ch->cells[0].wy=t->y;
    ch->cells[0].m=MX_STONE;ch->cells[0].dead=0;
  }
  upd_targets(&w,R(0.016));
  CHECK(t->alive&&t->collapse_rolled==2&&t->hp==1,
        "survivor died to a second rubble chunk in the very same tick");
  int survivor_events=0;
  for(int k=0;k<w.nev;k++)survivor_events+=(w.ev[k].type==EV_SURVIVOR);
  CHECK(survivor_events==1,"two simultaneous chunks caused duplicate miracles");
  upd_targets(&w,R(0.016));
  CHECK(t->alive,"survivor was killed during its short impact grace");
  t->inv=0;t->stun=0; /* grace is temporary; subsequent rubble is lethal */
  upd_targets(&w,R(0.016));
  CHECK(!t->alive,"survivor never became killable after grace expiration");
  puts("collapse survivors: room escape, grounded injury, no repeats, real/dead/far/two-chunk impacts PASSED");
  return 0;
}
