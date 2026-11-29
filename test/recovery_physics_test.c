/* Exercise the frame scheduler, including the order of contact, fuse, blast,
   cleanup and support. The slots and input grid are the only injected state. */
#include <stdio.h>
#include <string.h>
#include "../core/mx.c"

static MxWorld world;
static int failures;
#define CHECK(test, message) do { if(!(test)){fprintf(stderr, "FAIL %s\n", message); failures++;} } while(0)

static void scene(void){
  memset(&world, 0, sizeof world);
  init_tables();
  init_mats();
  world.state = MX_PLAY;
  world.man.mode = MAN_AIM;
  world.men = 1;
  world.collapse = 1;
  world.substeps = 2;
  world.bh_hi = MX_ROWS + 3;
  world.dz_lo = MX_ROWS * MX_COLS;
  world.dz_hi = -1;
}

static MxChunk *body(int slot, real x, real y, int mat){
  MxChunk *ch = &world.chunks[slot];
  ch->active = 1;
  ch->count = 1;
  ch->rad = ch->cs = RI(1);
  ch->x = ch->px = x;
  ch->y = ch->py = y;
  ch->cells[0] = (MxCell){.wx=x, .wy=y, .m=mat, .h=RI(MATS[mat].hp), .edge=1};
  recompute(ch);
  return ch;
}

static void frame(void){ mx_update(&world, R(1.0/60)); }

static const MxEvent *event(int type){
  for(int i=0; i<world.nev; i++) if(world.ev[i].type == type) return &world.ev[i];
  return NULL;
}

static void contact(int fuse, real vx){
  scene();
  MxChunk *ch = body(0, R(20.3), R(20.5), MX_TNT);
  MxChunk *wall = body(1, R(20.8), R(20.5), MX_STEEL);
  wall->rest = 1;
  ch->vx = vx;
  ch->cells[0].fuse = fuse;
  ch->tnt_fused = fuse != 0;
  frame();
  if(fuse == 1){
    const MxEvent *boom = event(EV_BOOM);
    CHECK(rfloor(ch->x) == 19, "contact must move charge across the tile boundary");
    CHECK(boom && boom->x == R(19.5) && boom->y == R(20.5), "blast uses corrected tile on expiry");
  } else {
    printf("final contact offset %.6f cells\n", (double)RTOF(ch->cells[0].wx - ch->x));
    CHECK(ch->cells[0].wx == ch->x && ch->cells[0].wy == ch->y, "contacted cell follows its final body centre");
    if(!fuse){
      const MxEvent *start = event(EV_TNT_FUSE);
      CHECK(start && start->x == ch->x && start->y == ch->y, "new fuse starts at corrected position");
      CHECK(world.tnt_soonest == TNT_FUSE_TICKS-1, "hard collision spends one fuse tick per frame");
    } else CHECK(world.tnt_soonest == fuse-1 && wall->rest, "soft contact preserves sleep and fuse cadence");
  }
}

static void sleeper_poses(void){
  scene();
  MxChunk *ch = body(0, RI(50), RI(20), MX_WOOD);
  ch->rest = 1;
  ch->cs = 0;
  ch->sn = RI(1);
  ch->ang = R(1.5708);
  ch->count = 3;
  ch->cells[1] = ch->cells[2] = ch->cells[0];
  ch->cells[0].dead = 1;
  ch->cells[1].lx = RI(2); ch->cells[1].ly = RI(1);
  ch->cells[1].wx = R(48.75); ch->cells[1].wy = R(22.5);
  ch->cells[2].lx = -RI(1); ch->cells[2].ly = -RI(2);
  ch->cells[2].wx = R(51.75); ch->cells[2].wy = R(19.5);
  MxChunk *empty = body(1, RI(10), RI(10), MX_STEEL);
  empty->count = 0;
  body(2, RI(80), RI(10), MX_STEEL)->cells[0].dead = 1;
  for(int tick=0; tick<2; tick++){
    frame();
    CHECK(ch->rest && ch->count == 2, "sleep survives pose refresh and dead-leading-cell compaction");
    CHECK(ch->cells[0].wx == RI(49) && ch->cells[0].wy == RI(22), "first live sleeper cell has stable rotated pose");
    CHECK(ch->cells[1].wx == RI(52) && ch->cells[1].wy == RI(19), "remaining sleeper cells translate without drift");
  }
  CHECK(!world.chunks[2].active, "all-dead body can be retired");
}

static int standing(void){
  int n = 0;
  for(int i=0; i<MX_COLS*MX_ROWS; i++) n += world.grid[i] == MX_WOOD;
  return n;
}

static void support_retry(void){
  scene();
  for(int c=0; c<MX_MAX_CHUNKS; c++) body(c, RI(5+2*c), RI(12), MX_STEEL);
  for(int y=26; y<46; y++) for(int x=50; x<80; x++){
    int i = IDX(x,y);
    world.grid[i] = MX_WOOD;
    world.hp[i] = RI(MATS[MX_WOOD].hp);
  }
  world.need_support = 1;
  frame();
  CHECK(standing() == 600 && world.retry_cd == 20, "full slots retain oversized island with fallback armed");
  CHECK(!world.vis[IDX(50,26)], "unallocatable island is left unvisited by the component traversal");
  world.chunks[0].cells[0].dead = 1;
  int ticks = 0;
  while(standing() == 600 && ticks < 22){frame(); ticks++;}
  printf("freed slot to detachment %d ticks (support interval %d)\n", ticks, MX_SUPPORT_INTERVAL);
  CHECK(ticks == (MX_SUPPORT_INTERVAL ? MX_SUPPORT_INTERVAL : 1), "first available support budget detaches the waiting island");
  CHECK(standing() == 88 && world.chunks[0].count == 512, "first freed slot receives exactly 512 cells");
  /* The bounded DFS can leave several disconnected pieces. Every slot
     released for one of them must make progress on the same budget. */
  int detached = world.chunks[0].count;
  for(int c=1; standing() && c<MX_MAX_CHUNKS; c++){
    int before = standing();
    world.chunks[c].cells[0].dead = 1;
    for(int i=0; i<=MX_SUPPORT_INTERVAL && standing()==before; i++) frame();
    CHECK(standing() < before, "each freed slot promptly takes another waiting piece");
    if(standing() == before) break;
    detached += world.chunks[c].count;
  }
  CHECK(!standing() && detached == 600, "all 600 cells are conserved across slot retries");
  CHECK(!world.retry_cd && !world.need_support, "successful support pass clears stale retry requests");
}

static void restored_support(void){
  scene();
  for(int c=0; c<MX_MAX_CHUNKS; c++) body(c, RI(5+2*c), RI(12), MX_STEEL);
  int island = IDX(90,MX_ROWS-2), ground = IDX(90,MX_ROWS-1);
  world.grid[island] = MX_WOOD;
  world.hp[island] = RI(MATS[MX_WOOD].hp);
  world.need_support = 1;
  frame();
  CHECK(world.retry_cd > 0, "saturated pool delays the unsupported voxel");
  /* Rebuilding its support before any slot frees makes the timeout obsolete. */
  world.grid[ground] = MX_WOOD;
  world.hp[ground] = RI(MATS[MX_WOOD].hp);
  world.need_support = 1;
  for(int i=0; i<(MX_SUPPORT_INTERVAL ? MX_SUPPORT_INTERVAL : 1); i++) frame();
  CHECK(!world.retry_cd && !world.need_support && standing()==2,
        "grounded island cancels the outstanding retry without moving either voxel");
}

int main(void){
  contact(2,0);
  contact(1,0);
  contact(0,RI(57));
  sleeper_poses();
  support_retry();
  restored_support();
  if(failures) return 1;
  puts("RECOVERY_PHYSICS_PASS");
  return 0;
}
