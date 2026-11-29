/* Deliberate Metro lifts, exercised through the native simulation tick. */
#include <stdio.h>
#include "../core/mx.c"

#define DT R(1.0/60.0)
static MxWorld w;
static int checks, failures;

#define CHECK(cond, message) do { \
  ++checks; \
  if (!(cond)) { \
    fprintf(stderr, "Metro lift (sector %d): %s\n", w.district + 1, message); \
    ++failures; \
  } \
} while (0)

static void start_walk(int sector, int x) {
  load_level(&w, MX_MOUNTAIN_LEVEL, sector);
  mx_set_fight(&w, 0);
  w.man.x = RI(x);
  w.man.y = R(57.5);
  enter_walk(&w);
  w.man.gr = 1;
}

static int tick(int direction, int jump, int slam) {
  mx_walk_input(&w, direction, jump, 0, slam);
  w.nev = 0;
  mx_update(&w, DT);
  for (int i = 0; i < w.nev; ++i)
    if (w.ev[i].type == EV_TUBE) return w.ev[i].m;
  return -1;
}

static void lift_readiness(void) {
  static MxWorld snapshot;
  start_walk(0, 16);
  CHECK(!mx_walk_lift_ready(&w), "LIFT prompt stays hidden away from the mouth");
  start_walk(0, 29);
  memcpy(&snapshot, &w, sizeof w);
  CHECK(mx_walk_lift_ready(&w) && mx_walk_lift_ready(&w) && !memcmp(&snapshot, &w, sizeof w),
        "readiness is true at a grounded mouth and leaves the world untouched");
  w.man.gr = 0;
  CHECK(!mx_walk_lift_ready(&w), "an airborne walker does not see LIFT");
  w.man.gr = 1;
  w.man.walk_jam = DT;
  CHECK(!mx_walk_lift_ready(&w), "a walker jammed in rubble does not see LIFT");
  w.man.walk_jam = 0;
  w.man.tubeCd = DT;
  CHECK(!mx_walk_lift_ready(&w), "cooldown hides LIFT");
  w.man.tubeCd = 0;
  w.man.wt = 0;
  CHECK(!mx_walk_lift_ready(&w), "an expired walking life does not see LIFT");
  start_walk(17, 29);
  CHECK(!mx_walk_lift_ready(&w), "mountain street tubes do not show manual LIFT controls");
}

static void doorway(int sector) {
  start_walk(sector, 16);
  const int jump_start = sector == 6 ? 30 : 60;
  int transfer = -1, entered = 0;
  for (int frame = 0; frame < 110; ++frame) {
    if (tick(1, frame >= jump_start && frame < jump_start + 24, 0) >= 0) {
      transfer = frame + 1;
      break;
    }
    if (w.man.x >= RI(35) && w.man.y > RI(54)) {
      entered = 1;
      break;
    }
  }
  if (transfer >= 0) fprintf(stderr, "  Right/Jump triggered a lift on tick %d\n", transfer);
  CHECK(transfer < 0 && entered, "Right and Jump reach the authored ground-floor door without boarding");
  start_walk(sector, 29);
  w.man.x = R(29.625); /* beyond the street pad in Canyon of Towers */
  CHECK(tick(0, 0, 1) == 0 && w.man.x == RI(47) && w.man.y == RI(sector % 2 ? 30 : 38),
        "a deliberate press still reaches the authored roof in this sector");
}

static void deliberate_boarding(void) {
  start_walk(0, 29);
  CHECK(tick(0, 0, 0) == -1 && w.man.x == RI(29), "waiting at the mouth does not board");
  start_walk(0, 29);
  int men_before = w.men;
  real time_before = w.man.wt;
  CHECK(tick(0, 0, 1) == 0 && w.man.mode == MAN_WALK &&
        w.man.x == RI(47) && w.man.y == RI(38), "fresh grounded Slam rides the authored lift");
  CHECK(w.men == men_before && w.man.wt == time_before - DT &&
        w.man.walk_safe && w.man.walk_safe_x == RI(29) && w.tubes[0].pulse > 0,
        "ride preserves stock and safe return, charges normal time and pulses the selected lift");
  CHECK(tick(0, 0, 1) == -1 && w.man.y < RI(38) && w.man.vy < 0 && !w.man.stomp,
        "holding the boarding press does not stomp the lift ascent");
  w.man.x = RI(16);
  w.man.y = RI(35);
  w.man.vx = w.man.vy = 0;
  w.man.gr = w.man.stomp = 0;
  tick(0, 0, 0);
  tick(0, 0, 1);
  CHECK(w.man.stomp && w.man.vy >= RI(90),
        "release and a fresh airborne Slam restore the original stomp");

  start_walk(0, 29);
  CHECK(tick(1, 1, 1) == -1 && w.man.x < RI(31) && !w.man.gr &&
        w.man.vy < 0 && !w.man.stomp,
        "simultaneous Jump takes precedence over boarding");
  int jump_preserved = 1;
  for (int frame = 0; frame < 4; ++frame)
    if (tick(0, 1, 1) >= 0 || w.man.vy >= 0 || w.man.stomp) jump_preserved = 0;
  CHECK(jump_preserved, "holding Jump and Slam keeps the jump rising");
  CHECK(tick(0, 0, 1) == -1 && w.man.vy < 0 && !w.man.stomp,
        "releasing only Jump does not rearm the competing Slam press");
  tick(0, 0, 0);
  CHECK(tick(0, 0, 1) == -1 && w.man.stomp && w.man.vy >= RI(90),
        "a released and repressed Slam still attacks during the jump");

  start_walk(0, 29);
  CHECK(tick(0, 0, 1) == 0, "first fresh press boards before cooldown test");
  /* Reposition to the next authored street mouth without replacing the life. */
  w.man.x = RI(53);
  w.man.y = R(57.5);
  w.man.vx = w.man.vy = 0;
  w.man.gr = 1;
  int repeated_ride = 0;
  for (int frame = 0; frame < 62; ++frame)
    if (tick(0, 0, 1) >= 0) repeated_ride = 1;
  CHECK(!repeated_ride && w.man.tubeCd == 0 && w.man.x == RI(53),
        "held boarding press cannot chain after cooldown");
  tick(0, 0, 0);
  CHECK(tick(0, 0, 1) == 1 && w.man.x == RI(68), "releasing and pressing again can board the next lift");
  start_walk(0, 29);
  CHECK(tick(0, 0, 1) == 0, "a fresh life clears the consumed press");
  w.man.x = RI(53);
  w.man.y = R(57.5);
  w.man.vx = w.man.vy = 0;
  w.man.gr = 1;
  repeated_ride = 0;
  for (int frame = 0; frame < 62; ++frame)
    if (tick(0, 0, 0) >= 0) repeated_ride = 1;
  CHECK(!repeated_ride && w.man.tubeCd == 0 && w.man.x == RI(53),
        "cooldown completes even when the boarding input is released");

  start_walk(0, 29);
  w.man.wt = DT;
  CHECK(tick(0, 0, 1) == -1 && w.man.mode != MAN_WALK, "an expired walker cannot board");
}

static void landing_inputs(void) {
  start_walk(0, 29);
  CHECK(tick(0, 1, 0) == -1 && !w.man.gr && w.man.vy < 0, "Jump alone leaves the lift mouth");
  for (int frame = 0; frame < 90 && !w.man.gr; ++frame) tick(0, 1, 0);
  CHECK(mx_walk_lift_ready(&w), "holding Jump through landing restores the LIFT prompt");
  CHECK(tick(0, 1, 1) == 0 && w.man.x == RI(47) && w.man.y == RI(38),
        "a new Slam after landing boards while the spent Jump stays held");
  CHECK(tick(0, 1, 1) == -1 && w.man.vy < 0 && !w.man.stomp, "the later ride keeps its ascent");

  start_walk(0, 29);
  for (int frame = 0; frame < 12; ++frame) tick(0, 1, 0);
  /* Release the first jump and tap Jump again just before touching down. */
  for (int frame = 0; frame < 90 && (w.man.vy <= 0 || w.man.y < R(54.5)); ++frame) tick(0, 0, 0);
  tick(0, 1, 0);
  for (int frame = 0; frame < 8 && !w.man.gr; ++frame) tick(0, 0, 0);
  CHECK(mx_walk_lift_ready(&w) && !w.man.in_jump && w.man.jump_buffer > 0,
        "a released Jump tap remains buffered at the lift on landing");
  CHECK(tick(0, 0, 1) == -1 && w.man.x == RI(29) && w.man.vy < 0 && !w.man.stomp,
        "the accepted buffered jump wins a fresh Slam at the lift");
  CHECK(tick(0, 0, 1) == -1 && w.man.vy < 0 && !w.man.stomp,
        "holding Slam preserves the buffered jump ascent");
}

static void blocked_exit(void) {
  start_walk(0, 29);
  /* Saturate all five placement probes for the first exit. */
  for (int y = 30; y <= 40; ++y)
    for (int x = 45; x <= 49; ++x) set_cell(&w, x, y, MX_STEEL);
  CHECK(tick(0, 0, 1) == -1 && w.man.x == RI(29) &&
        w.man.tubeCd > 0 && !w.tubes[0].pulse,
        "a blocked exit preserves the walker and applies the short retry delay");
  w.man.x = RI(16);
  w.man.y = RI(35);
  w.man.vx = w.man.vy = 0;
  w.man.gr = 0;
  CHECK(tick(0, 0, 1) == -1 && w.man.stomp && w.man.vy >= RI(90),
        "a blocked ride leaves the held press available for an ordinary airborne Slam");
  start_walk(0, 29);
  for (int y = 30; y <= 40; ++y)
    for (int x = 45; x <= 49; ++x) set_cell(&w, x, y, MX_STEEL);
  w.tubes[1].ax = w.tubes[0].ax;
  CHECK(tick(0, 0, 1) == 1 && w.man.x == RI(68) &&
        !w.tubes[0].pulse && w.tubes[1].pulse > 0,
        "a blocked first tube cannot hide a clear overlapping lift");
}

static void automatic_routes(void) {
  const int sectors[] = {7, 17};
  const int destinations[] = {8, 6};
  for (int i = 0; i < 2; ++i) {
    start_walk(sectors[i], 16);
    int transferred = -1;
    for (int frame = 0; frame < 60 && transferred < 0; ++frame)
      transferred = tick(1, 0, 0);
    CHECK(transferred == 0 && w.man.x == RI(105) && w.man.y == RI(destinations[i]),
          "mountain street tube continues to board a walker automatically");
    if (i == 1) CHECK(w.summit_reached, "automatic Summit tube still records the on-foot visit");
  }
  start_walk(0, 16);
  w.man.mode = MAN_FLY;
  w.man.x = RI(29);
  w.man.y = RI(54);
  CHECK(tick(0, 0, 0) == 0 && w.man.mode == MAN_FLY &&
        w.man.x >= RI(47) && w.man.x < RI(50), "flying into a Metro tube still transfers automatically");
}

int main(void) {
  lift_readiness();
  for (int sector = 0; sector < 7; ++sector) doorway(sector);
  deliberate_boarding();
  landing_inputs();
  blocked_exit();
  automatic_routes();
  if (failures) {
    fprintf(stderr, "METRO_LIFT_INPUT_FAIL %d/%d\n", failures, checks);
    return 1;
  }
  printf("METRO_LIFT_INPUT_PASS checks=%d sectors=7 mountain=2\n", checks);
  return 0;
}
