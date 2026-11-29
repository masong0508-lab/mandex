#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "mx_result_body.h"

#define CHECK(expr) do { \
  if (!(expr)) { fprintf(stderr, "result body line %d: %s\n", __LINE__, #expr); exit(1); } \
} while (0)

#define PIX(x, y) ((MxRbPoint){ (x) * 256, (y) * 256 })

static int equal(MxRbPoint a, MxRbPoint b) {
  return a.x == b.x && a.y == b.y;
}

static void settle(MxResultBody *body) {
  for (int i = 0; i < 90; i++) mx_result_body_tick(body);
}

static void independent_contacts(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  CHECK(!mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, PIX(-5, 10)));
  CHECK(!mx_result_body_begin(&body, MX_RB_BELLY, 0, PIX(0, 1)));
  CHECK(!mx_result_body_begin(&body, MX_RB_BELLY, 256, PIX(0, 1)));

  mx_result_body_turn(&body);
  CHECK(body.rear);
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, PIX(-5, 10)));
  CHECK(!mx_result_body_begin(&body, MX_RB_CHEEK_L, 2, PIX(-5, 10)));
  CHECK(!mx_result_body_begin(&body, MX_RB_CHEEK_R, 1, PIX(5, 10)));
  CHECK(!mx_result_body_begin(&body, MX_RB_PIT_L, 2, PIX(-10, -6)));
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 2, PIX(5, 10)));
  CHECK(!mx_result_body_drag(&body, 3, PIX(20, 20)));
  CHECK(!mx_result_body_release(&body, 3));

  /* The pointers trade sides, but the original regions follow independently. */
  CHECK(mx_result_body_drag(&body, 1, PIX(10, 10)));
  CHECK(mx_result_body_drag(&body, 2, PIX(-10, 10)));
  settle(&body);
  const MxRbPoint left = PIX(-5, 10), right = PIX(5, 10);
  const MxRbPoint held_left = mx_result_body_source(&body, left);
  const MxRbPoint held_right = mx_result_body_source(&body, right);
  CHECK(held_left.x < left.x && held_right.x > right.x);

  CHECK(mx_result_body_release(&body, 1));
  CHECK(!mx_result_body_drag(&body, 1, left));
  mx_result_body_tick(&body);
  CHECK(!equal(mx_result_body_source(&body, left), left));
  settle(&body);
  CHECK(equal(mx_result_body_source(&body, left), left));
  CHECK(equal(mx_result_body_source(&body, right), held_right));
  CHECK(mx_result_body_active(&body));
  CHECK(mx_result_body_release(&body, 2));
  settle(&body);
  CHECK(equal(mx_result_body_source(&body, right), right));
  CHECK(!mx_result_body_active(&body));

  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, left));
  mx_result_body_tick(&body);
  CHECK(mx_result_body_active(&body));
  mx_result_body_turn(&body);
  CHECK(!body.rear && !mx_result_body_active(&body));
  CHECK(!mx_result_body_release(&body, 1));
}

static void poke_and_pickup(void) {
  MxResultBody body;
  const MxRbPoint belly = PIX(0, 4);
  mx_result_body_reset(&body);
  CHECK(mx_result_body_begin(&body, MX_RB_BELLY, 1, PIX(2, 3)));
  CHECK(mx_result_body_release(&body, 1)); /* Tap between presentation ticks. */
  mx_result_body_tick(&body);
  const MxRbPoint pressed = mx_result_body_source(&body, belly);
  CHECK(pressed.y < belly.y);
  CHECK(mx_result_body_begin(&body, MX_RB_BELLY, 2, PIX(3, 2)));
  CHECK(equal(mx_result_body_source(&body, belly), pressed));
  CHECK(mx_result_body_drag(&body, 2, PIX(3, 2)));
  settle(&body);
  CHECK(equal(mx_result_body_source(&body, belly), pressed));
  mx_result_body_reset(&body);
  CHECK(!mx_result_body_active(&body));
}

static void accepted_front_contacts_move(void) {
  MxResultBody neutral, pulls[2][3];
  mx_result_body_reset(&neutral);
  const MxRbPoint anchors[] = {PIX(0, 1), PIX(-10, -6), PIX(10, -6)};
  for (int region = MX_RB_BELLY; region <= MX_RB_PIT_R; region++) {
    MxRbPoint grab = anchors[region];
    CHECK(mx_result_body_region(&neutral, grab) == (MxRbRegion)region);
    for (int diagonal = 0; diagonal <= 1; diagonal++) {
      MxResultBody *drag = &pulls[diagonal][region];
      mx_result_body_reset(drag);
      CHECK(mx_result_body_begin(drag, region, 1, grab));
      CHECK(mx_result_body_drag(drag, 1, (MxRbPoint){grab.x+20*256,grab.y+diagonal*20*256}));
      settle(drag);
    }
  }

  /* These points are near the contact ovals but on pinned chest or arm art. */
  CHECK(mx_result_body_region(&neutral, PIX(-3, -3)) == MX_RB_NONE);
  CHECK(mx_result_body_region(&neutral, PIX(0, 0)) == MX_RB_NONE);
  CHECK(mx_result_body_region(&neutral, PIX(-7, -8)) == MX_RB_NONE);
  CHECK(mx_result_body_region(&neutral, PIX(7, -8)) == MX_RB_NONE);

  for (int y = -11*256; y <= 10*256; y += 16) {
    for (int x = -16*256; x <= 16*256; x += 16) {
      MxRbPoint p = {x, y};
      MxRbRegion r = mx_result_body_region(&neutral, p);
      if (r == MX_RB_NONE) continue;
      CHECK(mx_result_body_source(&pulls[0][r], p).x < p.x);
      CHECK(!equal(mx_result_body_source(&pulls[1][r], p), p));
    }
  }
}

static void fixed_anchors_and_bounded_fields(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  CHECK(mx_result_body_begin(&body, MX_RB_BELLY, 1, PIX(0, 1)));
  CHECK(mx_result_body_begin(&body, MX_RB_PIT_L, 2, PIX(-10, -6)));
  CHECK(mx_result_body_begin(&body, MX_RB_PIT_R, 3, PIX(10, -6)));
  CHECK(mx_result_body_drag(&body, 1, ((MxRbPoint){ INT_MAX, INT_MIN })));
  CHECK(mx_result_body_drag(&body, 2, PIX(-2000, 3000)));
  CHECK(mx_result_body_drag(&body, 3, PIX(1000, -1000)));
  settle(&body);
  const MxRbPoint anchors[] = {
    PIX(0, 0), PIX(0, -17), PIX(-7, -11), PIX(7, -11),
    PIX(-13, -18), PIX(13, -18), PIX(-7, 22), PIX(7, 22)
  };
  for (unsigned i = 0; i < sizeof anchors / sizeof *anchors; i++)
    CHECK(equal(mx_result_body_source(&body, anchors[i]), anchors[i]));
  CHECK(!equal(mx_result_body_source(&body, PIX(0, 4)), PIX(0, 4)));
  CHECK(!equal(mx_result_body_source(&body, PIX(-10, -6)), PIX(-10, -6)));
  CHECK(!equal(mx_result_body_source(&body, PIX(10, -6)), PIX(10, -6)));

  /* For opposing horizontal, vertical and diagonal drags, the two cheeks
     cannot cross the pinned center band or reverse local sample order. */
  mx_result_body_turn(&body);
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, PIX(-5, 10)));
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 2, PIX(5, 10)));
  const MxRbPoint drags[] = {
    PIX(-2000, 0), PIX(2000, 0), PIX(0, -2000), PIX(0, 2000),
    PIX(-2000, -2000), PIX(2000, -2000), PIX(-2000, 2000), PIX(2000, 2000)
  };
  for (unsigned i = 0; i < sizeof drags / sizeof *drags; i++) {
    MxRbPoint d = drags[i];
    CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){-5*256+d.x,10*256+d.y}));
    CHECK(mx_result_body_drag(&body, 2, (MxRbPoint){5*256-d.x,10*256-d.y}));
    settle(&body);
    for (int y = -20*256; y <= 22*256; y += 64) {
      for (int x = -16*256; x <= 16*256; x += 64) {
        MxRbPoint p = { x, y };
        MxRbPoint s = mx_result_body_source(&body, p);
        CHECK(abs(s.x-x) + abs(s.y-y) <= 3*256);
        if (x >= -256 && x <= 256) CHECK(equal(s, p));
        if (x < -256) CHECK(s.x < -256);
        if (x > 256) CHECK(s.x > 256);
        if (y <= 2*256 || y >= 16*256) CHECK(equal(s, p));
        CHECK(s.x < mx_result_body_source(&body, (MxRbPoint){x+64,y}).x);
        CHECK(s.y < mx_result_body_source(&body, (MxRbPoint){x,y+64}).y);
        MxRbPoint d = mx_result_body_destination(&body, s);
        CHECK(abs(d.x-x) + abs(d.y-y) <= 8);
      }
    }
  }
}

int main(void) {
  independent_contacts();
  poke_and_pickup();
  accepted_front_contacts_move();
  fixed_anchors_and_bounded_fields();
  puts("result body ownership, poke, contact support, exact settling and fixed-point sampling passed");
  return 0;
}
