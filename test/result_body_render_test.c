#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "mx_cel_atlas.h"

#define CHECK(expr) do { \
  if (!(expr)) { fprintf(stderr, "result body render line %d: %s\n", __LINE__, #expr); exit(1); } \
} while (0)

enum { W = 256, H = 192, GUARD = 32, CLEAR = 0x73 };
static unsigned char idle[W * H + 2*GUARD], one[sizeof idle], both[sizeof idle], legacy[sizeof idle];

static void guards(const unsigned char *buf) {
  for (int k = 0; k < GUARD; k++)
    CHECK(buf[k] == CLEAR && buf[W * H + GUARD + k] == CLEAR);
}

static void paint(unsigned char *buf, MxResultBody *body, const MxResultIndexedPose *pose) {
  memset(buf, CLEAR, sizeof idle);
  spr_man_result_draw(buf + GUARD, body, pose);
  guards(buf);
}

static void expect_region(MxResultBody *body, const MxResultIndexedPose *pose,
                          int x, int y, MxRbRegion region) {
  CHECK(spr_man_result_pick(body, pose, pose->x + x*pose->ppc/4, pose->y + y*pose->ppc/4) == region);
}

static void neutral_matches_legacy(MxResultBody *body, const MxResultIndexedPose *pose) {
  extern int gfx_man_fur;
  gfx_man_fur = pose->fur;
  gfx_set_man_art(pose->cel);
  memset(legacy, CLEAR, sizeof legacy);
  spr_man_frame(legacy + GUARD, pose->x, pose->y, pose->ppc, 1, pose->frame, 0);
  guards(legacy);
  paint(idle, body, pose);
  CHECK(!memcmp(idle, legacy, sizeof idle));
}

static void picked_front_pixels_move(int art, int fur) {
  MxResultBody neutral, pulls[2][3];
  mx_result_body_reset(&neutral);
  const MxResultIndexedPose pose = {MSF_FLEX_A, art, fur, 127, 95, 12};
  const MxRbPoint anchors[] = {{0, 256}, {-10*256, -6*256}, {10*256, -6*256}};
  paint(idle, &neutral, &pose);
  for (int i = MX_RB_BELLY; i <= MX_RB_PIT_R; i++) {
    MxRbPoint grab = anchors[i];
    for (int diagonal = 0; diagonal <= 1; diagonal++) {
      MxResultBody *drag = &pulls[diagonal][i];
      mx_result_body_reset(drag);
      CHECK(mx_result_body_begin(drag, i, 1, grab));
      CHECK(mx_result_body_drag(drag, 1, (MxRbPoint){grab.x+20*256,grab.y+diagonal*20*256}));
      for (int f = 0; f < 60; f++) mx_result_body_tick(drag);
    }
  }

  expect_region(&neutral, &pose, -3, -3, MX_RB_NONE);
  expect_region(&neutral, &pose, -7, -8, MX_RB_NONE);
  expect_region(&neutral, &pose, 7, -8, MX_RB_NONE);
  if (art == 0) {
    CHECK(idle[GUARD+(pose.y-9)*W+pose.x-9] != CLEAR);
    CHECK(idle[GUARD+96*W+110] != CLEAR);
    CHECK(idle[GUARD+(pose.y-24)*W+pose.x-21] != CLEAR);
    CHECK(idle[GUARD+(pose.y-24)*W+pose.x+21] != CLEAR);
  }
  int hits[3] = {0};
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      MxRbRegion r = spr_man_result_pick(&neutral, &pose, x, y);
      if (r == MX_RB_NONE) continue;
      CHECK(idle[GUARD+y*W+x] != CLEAR);
      MxRbPoint p = spr_man_result_point(&pose, x, y);
      CHECK(mx_result_body_source(&pulls[0][r], p).x < p.x);
      MxRbPoint diagonal = mx_result_body_source(&pulls[1][r], p);
      if (diagonal.x == p.x && diagonal.y == p.y) {
        fprintf(stderr, "picked pixel (%d,%d) stays fixed under a diagonal pull\n", x, y);
        exit(1);
      }
      hits[r]++;
    }
  }
  CHECK(hits[MX_RB_BELLY] && hits[MX_RB_PIT_L] && hits[MX_RB_PIT_R]);
}

static void pick_actual_pixels(int art, int fur) {
  MxResultBody body;
  mx_result_body_reset(&body);
  MxResultIndexedPose pose = { MSF_FLEX_A, art, fur, 127, 95, 12 };
  neutral_matches_legacy(&body, &pose);
  expect_region(&body, &pose, 0, 1, MX_RB_BELLY);
  expect_region(&body, &pose, -10, -6, MX_RB_PIT_L);
  expect_region(&body, &pose, 10, -6, MX_RB_PIT_R);
  expect_region(&body, &pose, 0, -16, MX_RB_NONE);
  expect_region(&body, &pose, 12, -18, MX_RB_NONE);
  expect_region(&body, &pose, 7, 21, MX_RB_NONE);
  CHECK(spr_man_result_pick(&body, &pose, -1, 95) == MX_RB_NONE);

  /* These near neighbors lie in the armpit target, one on the last
     outline texel of the arm and one across its transparent edge. */
  if (!art || !MX_CEL_INDEXED_AVAILABLE) {
    expect_region(&body, &pose, -13, -5, MX_RB_PIT_L);
    expect_region(&body, &pose, -13, -4, MX_RB_NONE);
  }

  const MxRbPoint start = spr_man_result_point(&pose, pose.x, pose.y + 6);
  CHECK(start.x == 0 && start.y == 2*256);
  CHECK(mx_result_body_begin(&body, MX_RB_BELLY, 1, start));
  CHECK(mx_result_body_drag(&body, 1, spr_man_result_point(&pose, pose.x + 15, pose.y + 6)));
  for (int i = 0; i < 60; i++) mx_result_body_tick(&body);
  paint(one, &body, &pose);
  CHECK(memcmp(idle, one, sizeof idle));
  CHECK(!memcmp(idle + GUARD, one + GUARD, pose.y * W));
  CHECK(!memcmp(idle + GUARD + (pose.y + 10*3)*W,
                one + GUARD + (pose.y + 10*3)*W, (H - pose.y - 10*3)*W));

  mx_result_body_reset(&body);
  for (int side = -1; side <= 1; side += 2) {
    MxRbRegion pit = side < 0 ? MX_RB_PIT_L : MX_RB_PIT_R;
    MxRbPoint grab = {side*10*256,-6*256};
    CHECK(mx_result_body_begin(&body, pit, 1, grab));
    CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){grab.x+side*12*256,grab.y+20*256}));
    for (int i = 0; i < 60; i++) mx_result_body_tick(&body);
    paint(one, &body, &pose);
    unsigned changed = 0;
    for (int y = 0; y < H; y++) {
      for (int x = 0; x < W; x++) {
        int at = GUARD + y*W + x;
        if (idle[at] == one[at]) continue;
        CHECK(y > pose.y-30 && y < pose.y-3);
        CHECK(side*(x-pose.x) > 21 && side*(x-pose.x) < 48);
        changed++;
      }
    }
    CHECK(changed > 20);
    mx_result_body_reset(&body);
  }

  mx_result_body_set_rear(&body, 1);
  pose.frame = MSF_BACK_C;
  neutral_matches_legacy(&body, &pose);
  expect_region(&body, &pose, -5, 10, MX_RB_CHEEK_L);
  expect_region(&body, &pose, 5, 10, MX_RB_CHEEK_R);
  expect_region(&body, &pose, 0, 10, MX_RB_NONE);
  expect_region(&body, &pose, 0, 1, MX_RB_NONE);
  expect_region(&body, &pose, -10, -6, MX_RB_NONE);

  pose.ppc = 11; /* Fractional scaling uses the active atlas's rounded origin. */
  neutral_matches_legacy(&body, &pose);
  expect_region(&body, &pose, -5, 10, MX_RB_CHEEK_L);
  expect_region(&body, &pose, 5, 10, MX_RB_CHEEK_R);

  pose.frame = MSF_BACK_L;
  expect_region(&body, &pose, -5, 10, MX_RB_NONE);
}

static int contour(const unsigned char *pixels, const MxResultIndexedPose *pose,
                   int side, int texel_y) {
  int row = GUARD + (pose->y+texel_y*pose->ppc/4)*W;
  int edge = 0;
  for (int x = pose->x; x >= 0 && x < W; x += side)
    if (pixels[row+x] != CLEAR) edge = side*(x-pose->x);
  return edge;
}

static void classic_cheek_contours(void) {
  MxResultIndexedPose pose = {MSF_BACK_C, 0, 0, 128, 88, 12};
  for (int side = -1; side <= 1; side += 2) {
    MxResultBody body;
    mx_result_body_reset(&body);
    mx_result_body_set_rear(&body, 1);
    neutral_matches_legacy(&body, &pose);
    CHECK(mx_result_body_begin(&body, side < 0 ? MX_RB_CHEEK_L : MX_RB_CHEEK_R,
                               1, (MxRbPoint){side*9*256, 10*256}));
    CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){side*30*256, 10*256}));
    for (int f = 0; f < 60; f++) mx_result_body_tick(&body);
    paint(one, &body, &pose);
    int growth = contour(one, &pose, side, 10) - contour(idle, &pose, side, 10);
    CHECK(growth >= 5);
    CHECK(contour(one, &pose, side, 8) - contour(idle, &pose, side, 8) < growth);
    CHECK(contour(one, &pose, side, 12) - contour(idle, &pose, side, 12) < growth);
    CHECK(contour(one, &pose, -side, 10) == contour(idle, &pose, -side, 10));

    CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){-side*30*256, 10*256}));
    for (int f = 0; f < 60; f++) mx_result_body_tick(&body);
    paint(both, &body, &pose);
    CHECK(contour(idle, &pose, side, 10) - contour(both, &pose, side, 10) >= 5);
    for (int y = 9; y <= 11; y++) {
      int row = GUARD + (pose.y+y*3)*W;
      int wide_right = contour(one, &pose, 1, y);
      int narrow_right = contour(both, &pose, 1, y);
      for (int x = -contour(one, &pose, -1, y); x <= wide_right; x++)
        CHECK(one[row+pose.x+x] != CLEAR);
      for (int x = -contour(both, &pose, -1, y); x <= narrow_right; x++)
        CHECK(both[row+pose.x+x] != CLEAR);
    }
  }
}

static void classic_outer_crest_pick(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  mx_result_body_set_rear(&body, 1);
  const MxResultIndexedPose pose = {MSF_BACK_C, 0, 0, 128, 88, 12};
  neutral_matches_legacy(&body, &pose);
  for (int side = -1; side <= 1; side += 2) {
    MxRbRegion cheek = side < 0 ? MX_RB_CHEEK_L : MX_RB_CHEEK_R;
    int row = GUARD + (pose.y+30)*W;
    CHECK(idle[row+pose.x+side*27] != CLEAR);
    expect_region(&body, &pose, side*9, 10, cheek);
    expect_region(&body, &pose, side*9, 7, MX_RB_NONE);
    expect_region(&body, &pose, side*9, 13, MX_RB_NONE);
    int pulled = pose.x+side*33;
    CHECK(idle[row+pulled] == CLEAR);
    CHECK(mx_result_body_region(&body, spr_man_result_point(&pose, pulled, pose.y+30)) == cheek);
    CHECK(spr_man_result_pick(&body, &pose, pulled, pose.y+30) == MX_RB_NONE);
    CHECK(mx_result_body_begin(&body, cheek, 1, (MxRbPoint){side*9*256,10*256}));
    CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){side*30*256,10*256}));
    for (int f = 0; f < 60; f++) mx_result_body_tick(&body);
    paint(one, &body, &pose);
    CHECK(one[row+pulled] != CLEAR);
    CHECK(spr_man_result_pick(&body, &pose, pulled, pose.y+30) == cheek);
    CHECK(mx_result_body_release(&body, 1));
    for (int f = 0; f < 60; f++) mx_result_body_tick(&body);
  }
}

static void opposing_pixels(int art, int fur) {
  MxResultBody body;
  mx_result_body_reset(&body);
  mx_result_body_set_rear(&body, 1);
  MxResultIndexedPose pose = { MSF_BACK_C, art, fur, 128, 88, 12 };
  paint(idle, &body, &pose);
  const MxRbPoint l = {-5*256, 10*256}, r = {5*256, 10*256};
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, l));
  CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){l.x-30*256, l.y-13*256}));
  for (int i = 0; i < 60; i++) mx_result_body_tick(&body);
  paint(one, &body, &pose);
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 2, r));
  CHECK(mx_result_body_drag(&body, 2, (MxRbPoint){r.x+30*256, r.y+13*256}));
  for (int i = 0; i < 60; i++) mx_result_body_tick(&body);
  paint(both, &body, &pose);

  unsigned changed_left = 0, changed_right = 0, detail = 0;
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      int i = y*W+x+GUARD;
      if (x < pose.x-3) {
        CHECK(one[i] == both[i]);
        if (idle[i] != both[i]) changed_left++;
      } else if (x > pose.x+3) {
        CHECK(idle[i] == one[i]);
        if (idle[i] != both[i]) changed_right++;
      } else {
        CHECK(idle[i] == both[i]);
      }
      if (y <= pose.y+7*3 || y >= pose.y+14*3 || abs(x-pose.x) >= 16*3)
        CHECK(idle[i] == both[i]);
      if (x >= pose.x-18 && x <= pose.x+18 && y >= pose.y+7*3 && y < pose.y+12*3) {
        CHECK(idle[i] != CLEAR && both[i] != CLEAR);  /* Clothed cheek interior stays connected. */
        if (idle[i] != both[i]) detail++;
      }
      if (both[i] == CLEAR) CHECK(spr_man_result_pick(&body, &pose, x, y) == MX_RB_NONE);
    }
  }
  CHECK(changed_left > 20 && changed_right > 20 && detail > 20);
  expect_region(&body, &pose, 0, 10, MX_RB_NONE);

  CHECK(mx_result_body_release(&body, 1));
  for (int f = 0; f < 40; f++) {
    mx_result_body_tick(&body);
    paint(one, &body, &pose);
    for (int y = 0; y < H; y++) {
      int row = GUARD + y*W;
      CHECK(!memcmp(one + row + pose.x, both + row + pose.x, W-pose.x));
    }
  }
  CHECK(mx_result_body_release(&body, 2));
  for (int i = 0; i < 90; i++) mx_result_body_tick(&body);
  paint(both, &body, &pose);
  CHECK(!memcmp(idle, both, sizeof idle));

  /* The animated renderer must clip all four sides, with odd scaling. */
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, l));
  CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){l.x-10*256,l.y+10*256}));
  mx_result_body_tick(&body);
  pose.ppc = 11;
  pose.x = 1;
  pose.y = 0;
  paint(one, &body, &pose);
  pose.x = 255;
  pose.y = 191;
  paint(one, &body, &pose);
  CHECK(mx_result_body_release(&body, 1));
  for (int i = 0; i < 90; i++) mx_result_body_tick(&body);
  pose.x = 128;
  pose.y = 88;
  neutral_matches_legacy(&body, &pose);
}

int main(void) {
  classic_cheek_contours();
  classic_outer_crest_pick();
  for (int art = 0; art <= MX_CEL_INDEXED_AVAILABLE; art++) {
    for (int fur = 0; fur <= 1; fur++) {
      picked_front_pixels_move(art, fur);
      pick_actual_pixels(art, fur);
      opposing_pixels(art, fur);
    }
  }
  printf("indexed result body rendering passed (Classic%s, human and Wolfman)\n",
         MX_CEL_INDEXED_AVAILABLE ? " and Golden Cels" : "");
  return 0;
}
