/* Presentation-only springs in the indexed atlas's unmirrored, anchor-local
   coordinates. A coordinate or displacement of 256 is one 4-px/cell texel. */
#ifndef MX_RESULT_BODY_H
#define MX_RESULT_BODY_H

#include <stdint.h>

typedef struct { int x, y; } MxRbPoint;
typedef enum {
  MX_RB_NONE = -1,
  MX_RB_BELLY, MX_RB_PIT_L, MX_RB_PIT_R, MX_RB_CHEEK_L, MX_RB_CHEEK_R,
  MX_RB_COUNT
} MxRbRegion;

typedef struct {
  int16_t x, y, vx, vy, tx, ty, grab_x, grab_y;
  uint8_t owner;
} MxRbSpring;

typedef struct {
  MxRbSpring region[MX_RB_COUNT];
  uint8_t rear, moving, warped;
} MxResultBody;

static inline void mx_result_body_reset(MxResultBody *body) {
  *body = (MxResultBody){0};
}

static inline void mx_result_body_turn(MxResultBody *body) {
  int rear = !body->rear;
  mx_result_body_reset(body);
  body->rear = rear;
}

static inline int mx_rb_abs(int n) { return n < 0 ? -n : n; }

static inline int mx_rb_pointer(int n) {
  /* Keep the grab offset in an int16_t even after accepting a far drag. */
  return n > 30000 ? 30000 : n < -30000 ? -30000 : n;
}

static inline int mx_rb_owner_region(const MxResultBody *body, int owner) {
  if (owner < 1 || owner > UINT8_MAX) return MX_RB_NONE;
  for (int i = 0; i < MX_RB_COUNT; i++)
    if (body->region[i].owner == owner) return i;
  return MX_RB_NONE;
}

/* Points are in destination space. Capture the pointer-to-surface offset
   once, so regrabbing a moving part preserves its current position. */
static inline int mx_result_body_begin(MxResultBody *body, MxRbRegion region,
                                       int owner, MxRbPoint point) {
  int first = body->rear ? MX_RB_CHEEK_L : MX_RB_BELLY;
  int last = body->rear ? MX_RB_CHEEK_R : MX_RB_PIT_R;
  if ((int)region < first || (int)region > last || owner < 1 || owner > UINT8_MAX)
    return 0;
  MxRbSpring *s = &body->region[region];
  if (s->owner || mx_rb_owner_region(body, owner) != MX_RB_NONE) return 0;
  s->owner = owner;
  s->grab_x = mx_rb_pointer(point.x) - s->x;
  s->grab_y = mx_rb_pointer(point.y) - s->y;
  s->tx = s->x;
  s->ty = s->y;
  /* A short contact still makes a local poke, even if it ends before tick. */
  s->vy = 256;
  body->moving |= 1u << region;
  return 1;
}

static inline int mx_rb_displacement_cap(int region) {
  /* The inverse field's largest gradient is below 1.54/radius, with
     radius >= 3 for pits and >= 4 elsewhere. Limit the L1 displacement. */
  return region == MX_RB_PIT_L || region == MX_RB_PIT_R ? 448 : 576;
}

static inline int mx_rb_limit(int region, int *x, int *y) {
  int limit = mx_rb_displacement_cap(region);
  int size = mx_rb_abs(*x) + mx_rb_abs(*y);
  if (size <= limit) return 0;
  *x = (*x * limit) / size;
  *y = (*y * limit) / size;
  return 1;
}

static inline int mx_result_body_drag(MxResultBody *body, int owner, MxRbPoint point) {
  int region = mx_rb_owner_region(body, owner);
  if (region == MX_RB_NONE) return 0;
  MxRbSpring *s = &body->region[region];
  int x = mx_rb_pointer(point.x) - s->grab_x;
  int y = mx_rb_pointer(point.y) - s->grab_y;
  mx_rb_limit(region, &x, &y);
  if (x != s->tx || y != s->ty) {
    s->tx = x;
    s->ty = y;
    body->moving |= 1u << region;
  }
  return 1;
}

static inline int mx_result_body_release(MxResultBody *body, int owner) {
  int region = mx_rb_owner_region(body, owner);
  if (region == MX_RB_NONE) return 0;
  MxRbSpring *s = &body->region[region];
  s->owner = 0;
  s->grab_x = s->grab_y = 0;
  s->tx = s->ty = 0;
  if (s->x || s->y) body->moving |= 1u << region;
  return 1;
}

static inline int mx_rb_step_axis(int pos, int target, int16_t *vel) {
  int delta = target - pos;
  if (mx_rb_abs(delta) < 4 && mx_rb_abs(*vel) < 4) {
    *vel = 0;
    return target;
  }
  *vel = (*vel * 3 + delta) / 4;
  return pos + *vel;
}

/* Run once per presentation frame; the idle and stationary held states never
   enter the integration loop. Rendering and picking only read this state. */
static inline void mx_result_body_tick(MxResultBody *body) {
  int moving = body->moving;
  if (!moving) return;
  for (int i = 0; i < MX_RB_COUNT; i++) {
    unsigned bit = 1u << i;
    if (!(moving & bit)) continue;
    MxRbSpring *s = &body->region[i];
    int x = mx_rb_step_axis(s->x, s->tx, &s->vx);
    int y = mx_rb_step_axis(s->y, s->ty, &s->vy);
    if (mx_rb_limit(i, &x, &y)) s->vx = s->vy = 0;
    s->x = x;
    s->y = y;
    if (x == s->tx && y == s->ty && !s->vx && !s->vy) body->moving &= ~bit;
    if (x || y) body->warped |= bit;
    else body->warped &= ~bit;
  }
}

static inline int mx_result_body_active(const MxResultBody *body) {
  return body->warped != 0;
}

/* The compact supports are disjoint. Rear supports stop one texel short of
   the center, belly starts below the root, arms stop before the face/hands,
   and both poses pin the feet. The supports fit within both sprite atlases. */
static inline MxRbRegion mx_rb_field(const MxResultBody *body, MxRbPoint p) {
  if (body->rear) {
    if (p.y <= 4*256 || p.y >= 16*256 || p.x <= -13*256 || p.x >= 13*256)
      return MX_RB_NONE;
    if (p.x < -256) return MX_RB_CHEEK_L;
    if (p.x > 256) return MX_RB_CHEEK_R;
  } else {
    if (p.y > 0 && p.y < 10*256 && p.x > -7*256 && p.x < 7*256)
      return MX_RB_BELLY;
    if (p.y > -10*256 && p.y < -1*256) {
      if (p.x > -16*256 && p.x < -7*256) return MX_RB_PIT_L;
      if (p.x > 7*256 && p.x < 16*256) return MX_RB_PIT_R;
    }
  }
  return MX_RB_NONE;
}

/* Q12 (1 - t^2)^2. Both the weight and its derivative vanish at the edge;
   the gradient bound and displacement cap make I - displacement injective. */
static inline int mx_rb_segment(int t) {
  if (t >= 4096) return 0;
  int fall = 4096 - (t * t >> 12);
  return fall * fall >> 12;
}

static inline int mx_rb_weight(MxRbRegion region, MxRbPoint p) {
  int x = mx_rb_abs(p.x), wx, wy;
  /* Normalize to Q12 with constant divisors; the DS has no hardware divide
     instruction. Only the frame setup and row stepping divide by zoom. */
  if (region == MX_RB_BELLY) {
    int dy = (p.y - 4*256) * 16;
    wx = mx_rb_segment(x * 16 / 7);
    wy = mx_rb_segment(dy < 0 ? -dy / 4 : dy / 6);
  } else if (region == MX_RB_PIT_L || region == MX_RB_PIT_R) {
    int dx = (x - 10*256) * 16, dy = (p.y + 6*256) * 16;
    wx = mx_rb_segment(dx < 0 ? -dx / 3 : dx / 6);
    wy = mx_rb_segment(dy < 0 ? -dy / 4 : dy / 5);
  } else {
    int dx = (x - 5*256) * 16;
    wx = mx_rb_segment(dx < 0 ? -dx / 4 : dx / 8);
    wy = mx_rb_segment(mx_rb_abs(p.y - 10*256) * 16 / 6);
  }
  return wx * wy >> 12;
}

/* Hit ellipses in the source pose. Renderers also check source opacity. */
static inline int mx_rb_ellipse(int x, int y, int rx, int ry) {
  x = mx_rb_abs(x);
  y = mx_rb_abs(y);
  if (x >= rx * 256 || y >= ry * 256) return 0;
  int n = x * ry, m = y * rx, r = rx * ry * 256;
  return n*n + m*m < r*r;
}

static inline MxRbRegion mx_result_body_region(const MxResultBody *body, MxRbPoint source) {
  MxRbRegion region = mx_rb_field(body, source);
  if (region == MX_RB_NONE) return MX_RB_NONE;
  int x = mx_rb_abs(source.x), y = source.y, hit;
  if (region == MX_RB_BELLY)
    hit = mx_rb_ellipse(x, y - 256, 6, 5);
  else if (region == MX_RB_PIT_L || region == MX_RB_PIT_R)
    hit = mx_rb_ellipse(x - 10*256, y + 6*256, 4, 4);
  else
    hit = mx_rb_ellipse(x - 5*256, y - 10*256, 4, 4);
  /* A saturated pull has an axis with at least half the L1 cap, even
     after truncating the two components. Require one Q8 unit on that
     axis so an accepted point moves for every saturated direction. */
  int min_full_axis = mx_rb_displacement_cap(region) / 2;
  if (hit && mx_rb_weight(region, source) * min_full_axis >= 4096)
    return region;
  return MX_RB_NONE;
}

/* Shared inverse for nearest-neighbor drawing and opacity-aware picking. */
static inline MxRbPoint mx_result_body_source(const MxResultBody *body, MxRbPoint destination) {
  if (!body->warped) return destination;
  MxRbRegion region = mx_rb_field(body, destination);
  if (region == MX_RB_NONE || !(body->warped & (1u << region))) return destination;
  const MxRbSpring *s = &body->region[region];
  int weight = mx_rb_weight(region, destination);
  destination.x -= s->x * weight / 4096;
  destination.y -= s->y * weight / 4096;
  return destination;
}

/* For an existing textured mesh, keep its UVs inside the original atlas
   rectangle and invert the SAME field along the displacement vector. The
   weight minus phase is strictly decreasing in the continuous field.
   Twelve iterations resolve the entire Q12 range. */
static inline MxRbPoint mx_result_body_destination(const MxResultBody *body, MxRbPoint source) {
  if (!body->warped) return source;
  MxRbRegion region = mx_rb_field(body, source);
  if (region == MX_RB_NONE || !(body->warped & (1u << region))) return source;
  const MxRbSpring *s = &body->region[region];
  int lo = 0, hi = 4096;
  while (hi - lo > 1) {
    int phase = (lo + hi) / 2;
    MxRbPoint p = { source.x + s->x * phase / 4096, source.y + s->y * phase / 4096 };
    if (phase < mx_rb_weight(region, p)) lo = phase;
    else hi = phase;
  }
  source.x += s->x * hi / 4096;
  source.y += s->y * hi / 4096;
  return source;
}
#endif
