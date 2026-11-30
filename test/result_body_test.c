#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "mx_result_controls.h"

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

  mx_result_body_set_rear(&body, 1);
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
  mx_result_body_set_rear(&body, 0);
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

static void same_facing_keeps_contact(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  CHECK(mx_result_body_begin(&body, MX_RB_BELLY, 1, PIX(0, 4)));
  mx_result_body_tick(&body);
  MxRbPoint pressed = mx_result_body_source(&body, PIX(0, 4));
  mx_result_body_set_rear(&body, 0);
  CHECK(equal(mx_result_body_source(&body, PIX(0, 4)), pressed));
  CHECK(mx_result_body_drag(&body, 1, PIX(2, 4)));

  mx_result_body_set_rear(&body, -1);
  CHECK(body.rear == 1 && !body.moving && !mx_result_body_active(&body));
  CHECK(!mx_result_body_release(&body, 1));
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, PIX(-9, 10)));
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 2, PIX(9, 10)));
  mx_result_body_tick(&body);
  pressed = mx_result_body_source(&body, PIX(9, 10));
  mx_result_body_set_rear(&body, 5);
  CHECK(equal(mx_result_body_source(&body, PIX(9, 10)), pressed));
  CHECK(mx_result_body_drag(&body, 1, PIX(-12, 10)));
  CHECK(mx_result_body_release(&body, 2));
  mx_result_body_set_rear(&body, 0);
  CHECK(!body.rear && !body.moving && !mx_result_body_active(&body));
  CHECK(!mx_result_body_release(&body, 1));
}

static void rear_diagonal_retains_width(void) {
  for (int side = -1; side <= 1; side += 2) {
    MxResultBody horizontal, diagonal;
    mx_result_body_reset(&horizontal);
    mx_result_body_set_rear(&horizontal, 1);
    diagonal = horizontal;
    MxRbRegion cheek = side < 0 ? MX_RB_CHEEK_L : MX_RB_CHEEK_R;
    MxRbPoint grab = PIX(side*7, 10), crest = PIX(side*9, 10);
    CHECK(mx_result_body_begin(&horizontal, cheek, 1, grab));
    CHECK(mx_result_body_begin(&diagonal, cheek, 1, grab));
    CHECK(mx_result_body_drag(&horizontal, 1, PIX(side*30, 10)));
    CHECK(mx_result_body_drag(&diagonal, 1, PIX(side*30, 30)));
    for (int f = 0; f < 30; f++) {
      mx_result_body_tick(&horizontal);
      mx_result_body_tick(&diagonal);
      CHECK(mx_result_body_source(&horizontal, crest).x ==
            mx_result_body_source(&diagonal, crest).x);
    }
    MxRbPoint wide = mx_result_body_source(&horizontal, crest);
    MxRbPoint sloped = mx_result_body_source(&diagonal, crest);
    CHECK(side*(crest.x-wide.x) >= 2*256);
    CHECK(sloped.y < wide.y);

    CHECK(mx_result_body_drag(&horizontal, 1, PIX(side*-30, 10)));
    settle(&horizontal);
    MxRbPoint compressed = mx_result_body_destination(&horizontal, crest);
    CHECK(side*(crest.x-compressed.x) >= 2*256);
  }
}

static void rear_width_shapes_height(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  mx_result_body_set_rear(&body, 1);
  MxRbPoint upper = PIX(8, 9), lower = PIX(8, 11);
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 1, PIX(7, 10)));
  CHECK(mx_result_body_drag(&body, 1, PIX(30, 10)));
  settle(&body);
  CHECK(mx_result_body_source(&body, upper).y < upper.y);
  CHECK(mx_result_body_source(&body, lower).y > lower.y);
  CHECK(mx_result_body_drag(&body, 1, PIX(-30, 10)));
  settle(&body);
  CHECK(mx_result_body_source(&body, upper).y > upper.y);
  CHECK(mx_result_body_source(&body, lower).y < lower.y);
}

static void rear_tap_and_regrab(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  mx_result_body_set_rear(&body, 1);
  const MxRbPoint crest = PIX(9, 10), opposite = PIX(-9, 10);
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 1, crest));
  CHECK(mx_result_body_release(&body, 1));
  mx_result_body_tick(&body);
  CHECK(mx_result_body_active(&body));
  CHECK(mx_result_body_destination(&body, crest).x < crest.x - 128);
  CHECK(equal(mx_result_body_destination(&body, opposite), opposite));
  settle(&body);
  CHECK(!mx_result_body_active(&body));

  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 1, crest));
  CHECK(mx_result_body_drag(&body, 1, PIX(30, 20)));
  MxRbPoint previous = crest;
  for (int f = 0; f < 4; f++) {
    mx_result_body_tick(&body);
    MxRbPoint next = mx_result_body_destination(&body, crest);
    CHECK(next.x > previous.x);
    previous = next;
  }
  CHECK(previous.x > crest.x + 256);
  settle(&body);
  CHECK(mx_result_body_release(&body, 1));
  for (int f = 0; f < 5; f++) mx_result_body_tick(&body);
  MxRbPoint recoil = mx_result_body_destination(&body, crest);
  CHECK(recoil.x < crest.x - 128);

  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 2, recoil));
  CHECK(mx_result_body_drag(&body, 2, recoil));
  for (int f = 0; f < 4; f++) {
    mx_result_body_tick(&body);
    CHECK(equal(mx_result_body_destination(&body, crest), recoil));
  }
  CHECK(mx_result_body_release(&body, 2));
  settle(&body);
  CHECK(equal(mx_result_body_source(&body, crest), crest));
  CHECK(equal(mx_result_body_destination(&body, crest), crest));
  CHECK(!mx_result_body_active(&body) && !body.moving);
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

static void fixed_front_anchors(void) {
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
    PIX(-13, -18), PIX(13, -18), PIX(-7, 22), PIX(7, 22),
    {INT_MIN, INT_MIN}, {INT_MAX, INT_MAX}, {INT_MIN, -6*256},
    {INT_MAX, -6*256}, {INT_MIN, 4*256}, {INT_MAX, 4*256}
  };
  for (unsigned i = 0; i < sizeof anchors / sizeof *anchors; i++) {
    CHECK(equal(mx_result_body_source(&body, anchors[i]), anchors[i]));
    CHECK(equal(mx_result_body_destination(&body, anchors[i]), anchors[i]));
    CHECK(mx_result_body_region(&body, anchors[i]) == MX_RB_NONE);
  }
  CHECK(!equal(mx_result_body_source(&body, PIX(0, 4)), PIX(0, 4)));
  CHECK(!equal(mx_result_body_source(&body, PIX(-10, -6)), PIX(-10, -6)));
  CHECK(!equal(mx_result_body_source(&body, PIX(10, -6)), PIX(10, -6)));
}

static int triangle_area(MxRbPoint a, MxRbPoint b, MxRbPoint c) {
  return (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
}

static void check_mesh(const MxResultBody *body, int side) {
  const int x[] = {1, 3, 5, 7, 8, 10, 12, 14, 16};
  const int y[] = {7, 8, 10, 12, 14};
  for (int row = 0; row < 4; row++) {
    for (int col = 0; col < 8; col++) {
      int left = side > 0 ? x[col] : -x[8-col];
      int right = side > 0 ? x[col+1] : -x[7-col];
      MxRbPoint tl = mx_result_body_destination(body, PIX(left, y[row]));
      MxRbPoint tr = mx_result_body_destination(body, PIX(right, y[row]));
      MxRbPoint bl = mx_result_body_destination(body, PIX(left, y[row+1]));
      MxRbPoint br = mx_result_body_destination(body, PIX(right, y[row+1]));
      CHECK(triangle_area(tl, tr, bl) > 0 && triangle_area(tr, br, bl) > 0);
      CHECK(triangle_area(tl, tr, br) > 0 && triangle_area(tl, br, bl) > 0);
    }
  }
}

static void rear_grid_fixtures(const MxResultBody *body) {
  const int step = 64;
  for (int side = -1; side <= 1; side += 2) {
    check_mesh(body, side);
    for (int y = 7*256-step; y <= 14*256+step; y += step) {
      for (int q = 256-step; q <= 16*256+step; q += step) {
        MxRbPoint p = {side*q, y};
        MxRbPoint s = mx_result_body_source(body, p);
        MxRbPoint d = mx_result_body_destination(body, p);
        if (q <= 256 || q >= 16*256 || y <= 7*256 || y >= 14*256) {
          CHECK(equal(s, p));
          CHECK(equal(d, p));
        } else {
          CHECK(side*s.x >= 256 && side*s.x <= 16*256);
          CHECK(side*d.x >= 256 && side*d.x <= 16*256);
          CHECK(s.y >= 7*256 && s.y <= 14*256);
          CHECK(d.y >= 7*256 && d.y <= 14*256);
        }
        /* Allow Q8 plateaus and require strict order across each grid interval. */
        CHECK(s.x <= mx_result_body_source(body, (MxRbPoint){p.x+1,p.y}).x);
        CHECK(s.y <= mx_result_body_source(body, (MxRbPoint){p.x,p.y+1}).y);
        CHECK(s.x < mx_result_body_source(body, (MxRbPoint){p.x+step,p.y}).x);
        CHECK(s.y < mx_result_body_source(body, (MxRbPoint){p.x,p.y+step}).y);
        MxRbPoint recovered_d = mx_result_body_destination(body, s);
        MxRbPoint recovered_s = mx_result_body_source(body, d);
        CHECK(abs(recovered_d.x-p.x) + abs(recovered_d.y-p.y) <= 8);
        CHECK(abs(recovered_s.x-p.x) + abs(recovered_s.y-p.y) <= 8);
      }
    }
  }
}

static void fixed_rear_geometry(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  mx_result_body_set_rear(&body, 1);
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_L, 1, PIX(-5, 10)));
  CHECK(mx_result_body_begin(&body, MX_RB_CHEEK_R, 2, PIX(5, 10)));
  const int dx[] = {-8192, -256, 0, 256, 8192};
  const int dy[] = {INT_MIN, 10*256, INT_MAX};
  for (unsigned h = 0; h < sizeof dx / sizeof *dx; h++) {
    for (unsigned v = 0; v < sizeof dy / sizeof *dy; v++) {
      CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){-5*256-dx[h],dy[v]}));
      CHECK(mx_result_body_drag(&body, 2, (MxRbPoint){5*256+dx[h],dy[v]}));
      settle(&body);
      rear_grid_fixtures(&body);
    }
  }
  CHECK(mx_result_body_drag(&body, 1, (MxRbPoint){INT_MIN, INT_MAX}));
  CHECK(mx_result_body_drag(&body, 2, (MxRbPoint){INT_MAX, INT_MIN}));
  settle(&body);
  const MxRbPoint outside[] = {
    {INT_MIN, INT_MIN}, {INT_MAX, INT_MAX}, {INT_MIN, 10*256},
    {INT_MAX, 10*256}, {9*256, INT_MIN}, {-9*256, INT_MAX}
  };
  for (unsigned i = 0; i < sizeof outside / sizeof *outside; i++) {
    CHECK(equal(mx_result_body_source(&body, outside[i]), outside[i]));
    CHECK(equal(mx_result_body_destination(&body, outside[i]), outside[i]));
    CHECK(mx_result_body_region(&body, outside[i]) == MX_RB_NONE);
  }
}

static void independent_coefficient_geometry(void) {
  MxResultBody body;
  mx_result_body_reset(&body);
  mx_result_body_set_rear(&body, 1);
  body.warped = (1u << MX_RB_CHEEK_L) | (1u << MX_RB_CHEEK_R);

  /* Recoil can vary height independently of the current width and lift. */
  const int width_drives[] = {-576, -256, 0, 256, 576};
  const int lift_drives[] = {-576, 0, 576};
  const int shapes[] = {-64, 0, 64};
  for (unsigned w = 0; w < sizeof width_drives / sizeof *width_drives; w++) {
    for (unsigned t = 0; t < sizeof lift_drives / sizeof *lift_drives; t++) {
      for (unsigned k = 0; k < sizeof shapes / sizeof *shapes; k++) {
        body.region[MX_RB_CHEEK_L] = (MxRbSpring){
          .x = -width_drives[w], .y = lift_drives[t], .shape = shapes[k]
        };
        body.region[MX_RB_CHEEK_R] = (MxRbSpring){
          .x = width_drives[w], .y = lift_drives[t], .shape = shapes[k]
        };
        rear_grid_fixtures(&body);
      }
    }
  }
}

static void automatic_presentation(void) {
  MxResultControls c;
  const int ends[] = {159,165,181,240,144};
  for(int clip=0;clip<5;clip++){
    /* Level 5 selects 0/1/2/3 with settled scores 7/8/9/10. */
    mx_result_controls_begin(&c,clip<4,5,7+clip);
    for(int t=0;t<=250;t++){
      MxResultPose pose=mx_result_controls_pose(&c);
      int rear=clip==3 && t>=57 && t<165;
      CHECK(c.body.rear==rear);
      CHECK(pose.contacts==(rear?24:t>=ends[clip]?7:0));
      if(clip==3){
        if(t==0 || t==221)CHECK(pose.frame==MX_RP_SPIN_IN && pose.step==0);
        if(t==56)CHECK(pose.frame==MX_RP_SPIN_IN && pose.step==12);
        if(t==165)CHECK(pose.frame==MX_RP_SPIN_OUT && pose.step==11);
        if(t==222)CHECK(pose.frame==MX_RP_DANCE_A);
        if(t==231)CHECK(pose.frame==MX_RP_DANCE_B);
      }
      mx_result_controls_tick(&c);
    }
  }
  mx_result_controls_begin(&c,1,1,2);
  for(int i=0;i<164;i++)mx_result_controls_tick(&c);
  mx_result_pad(&c,MX_RC_R,MX_RC_R,0,0);
  for(int i=0;i<120;i++)mx_result_controls_tick(&c);
  CHECK(c.tick==164 && c.body.region[MX_RB_CHEEK_R].owner==MX_RC_RIGHT);
  mx_result_pad(&c,0,0,0,0);
  for(int i=0;i<90 && c.body.moving;i++){
    mx_result_controls_tick(&c);
    CHECK(c.tick==164 && c.body.rear);
  }
  mx_result_controls_tick(&c);
  CHECK(!c.body.moving && c.tick==165 && !c.body.rear && !mx_result_controls_pose(&c).contacts);
}

int main(void) {
  automatic_presentation();
  independent_contacts();
  poke_and_pickup();
  same_facing_keeps_contact();
  rear_diagonal_retains_width();
  rear_width_shapes_height();
  rear_tap_and_regrab();
  accepted_front_contacts_move();
  fixed_front_anchors();
  fixed_rear_geometry();
  independent_coefficient_geometry();
  puts("result body ownership, poke, contact support, exact settling and fixed-point sampling passed");
  return 0;
}
