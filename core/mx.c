#include "mx.h"
#include "mx_wob_candidate.h"
#include "mx_contact_geometry.h"
#include "mx_support_flood.h"
#ifndef MX_REFERENCE_RADIAL_CACHE
#include "mx_radial_cache.h"
#endif
#ifndef MX_REFERENCE_WOB_FALLOFF
#include "mx_wob_falloff.h"
#endif
#include <string.h>
#include <math.h>
#ifdef MX_HOST_PHYS_PROFILE
/* Host-only cumulative inner-physics timings. Not linked into ANY ROM.
   No allocations, and every section maintains its own sample denominator to
   handle freeze/early return frames without skewing the result. */
#include <time.h>
#include <stdio.h>
#include <stdint.h>
static uint64_t mx_ptick_prev,mx_ph_sum[7],mx_ph_max[7];
static unsigned mx_ph_count[7];
static uint64_t mx_wob_prev,mx_wob_sum[3],mx_wob_max[3];
static unsigned mx_wob_count[3];
static uint64_t mx_ph_now(void){
  struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
  return (uint64_t)t.tv_sec*1000000000ull+(uint64_t)t.tv_nsec;
}
static void mx_ph_mark(int stage){
  uint64_t now=mx_ph_now();
  if(stage==0){mx_ptick_prev=now;return;}
  if(stage<1||stage>7)return;
  uint64_t d=now-mx_ptick_prev;
  mx_ptick_prev=now;
  mx_ph_sum[stage-1]+=d;
  if(d>mx_ph_max[stage-1])mx_ph_max[stage-1]=d;
  mx_ph_count[stage-1]++;
}
static void mx_wob_mark(int stage){
  uint64_t now=mx_ph_now();
  if(stage==0){mx_wob_prev=now;return;}
  if(stage<1||stage>3)return;
  uint64_t d=now-mx_wob_prev;mx_wob_prev=now;
  mx_wob_sum[stage-1]+=d;
  if(d>mx_wob_max[stage-1])mx_wob_max[stage-1]=d;
  mx_wob_count[stage-1]++;
}
void mx_profile_dump(void){
  static const char*const wobnames[3]={"scan_active","spring_substeps","joint_breaks"};
  for(int i=0;i<3;i++)if(mx_wob_count[i])
    printf("CORE_WOB_PHASE name=%s samples=%u mean_us=%.3f peak_us=%.3f\n",
           wobnames[i],mx_wob_count[i],
           (double)mx_wob_sum[i]/mx_wob_count[i]/1000.,
           (double)mx_wob_max[i]/1000.);
  static const char*const names[7]={
    "man_explosion","support_scan","chunk_solver","wobble_lattice",
    "sand_support","target_ai","pose_outcomes"};
  for(int i=0;i<7;i++)if(mx_ph_count[i])
    printf("CORE_PHASE name=%s samples=%u mean_us=%.3f peak_us=%.3f\n",
           names[i],mx_ph_count[i],
           (double)mx_ph_sum[i]/mx_ph_count[i]/1000.,
           (double)mx_ph_max[i]/1000.);
}
#define MX_PH_MARK(i) mx_ph_mark(i)
#define MX_WOB_MARK(i) mx_wob_mark(i)
#else
#define MX_PH_MARK(i) ((void)0)
#define MX_WOB_MARK(i) ((void)0)
#endif

#define IDX(x, y) ((y) * MX_COLS + (x))
#define INB(x, y) ((x) >= 0 && (x) < MX_COLS && (y) >= 0 && (y) < MX_ROWS)

/* ---- tuning (cell units; 1 cell = 8 px in the HTML prototype) ---- */
#define GRAV      R(112.5)
#define TOWEL_TIME R(1.8)
#define TOWEL_GRAV rmul(GRAV, R(0.3))
#define KCOST     R(17.19)      /* energy cost per hp */
#define RC        R(0.5)        /* chunk cell radius */
#define MAN_R0    R(1.75)
#define MAN_R     (m->rad)       /* grows when he is inflated; every user has `MxMan *m` in scope */
#ifndef SUBSTEPS
#define SUBSTEPS  4      /* physics steps per frame; the DS build may lower this */
#endif

/* Per-block-kind physics.
     hp    strength (energy the man must spend to plow through it)
     d     density (mass per voxel)
     lim   how far it can overhang unsupported before the structure gives way
     K     joint stiffness; K/d sets how fast waves run through it (K/d <= ~9000 with 3 sub-steps per frame for stability)
     damp  wobble damping per second: low rings on, high dies quickly
     ymax  break strain: how far (in cells) two neighbours may shear apart before the joint snaps
     rest  bounciness when a loose chunk of it hits something
     fric  friction
     brit  brittleness: how much a chunk impact hurts a voxel of this kind (glass shatters, steel shrugs)  */
typedef struct { int hp; real d; int lim, K; real damp, ymax, rest, fric, brit; } MatProp;
static const MatProp MATS[MX_NMAT] = {
  {0,   R(0),   0,  0,        R(0),    R(0),    R(0),    R(0),   R(0)},
  {20,  R(0.6), 6,  3600,     R(2.0),  R(0.90), R(0.16), R(0.7), R(0.8)},   /* wood   */
  {40,  R(1.0), 9,  8000,     R(3.0),  R(0.30), R(0.12), R(0.8), R(1.3)},   /* brick  */
  {85,  R(1.6), 14, 12800,    R(3.5),  R(0.26), R(0.08), R(0.8), R(0.6)},   /* stone  */
  {5,   R(0.5), 2,  4400,     R(3.0),  R(0.12), R(0.30), R(0.3), R(3.0)},   /* glass  */
  {8,   R(0.8), 2,  3200,     R(2.0),  R(0.40), R(0.10), R(0.6), R(1.0)},   /* tnt    */
  {150, R(2.0), 16, 18000,    R(1.0), R(1.30), R(0.25), R(0.5), R(0.3)},   /* steel  */
  {60,  R(0.7), 8,  450,      R(1.6), R(9.0),  R(0.85), R(1.0), R(0)},     /* rubber */
  {12,  R(1.4), 8,  80,       R(7.0),  R(99),   R(0),    R(0.9), R(2.0)}    /* sand   */
};
static const uint8_t MAT_RGB[MX_NMAT][3] = {
  {0,0,0},{185,133,67},{192,80,58},{143,146,156},{174,232,247},{214,42,42},{123,138,156},{255,110,170},{226,196,120}};
int mx_material_hp(int m){ return MATS[m].hp; }
static void wob_reset_spans(MxWorld *w){
  memset(w->wob_left,MX_COLS,sizeof w->wob_left);
  memset(w->wob_end,0,sizeof w->wob_end);
  w->wob_indexed=1;
}
static inline void wob_include(MxWorld *w,int x,int y){
  if(x<w->wob_left[y])w->wob_left[y]=(uint8_t)x;
  if(x>=w->wob_end[y])w->wob_end[y]=(uint8_t)(x+1);
}
void mx_set_wobble(MxWorld *w, int on){
  w->wob_enabled = on != 0;
  if(!on){                                   /* park everything at rest: snapped joints stay snapped */
    memset(w->ox, 0, sizeof w->ox); memset(w->oy, 0, sizeof w->oy);
    memset(w->ovx, 0, sizeof w->ovx); memset(w->ovy, 0, sizeof w->ovy);
    w->wob_on = 0; w->wob_quiet = 0; wob_reset_spans(w);
  }
}
void mx_target_offset(const MxWorld *w, const MxTarget *t, real *ox, real *oy){
  *ox = *oy = 0;
  if(!w->wob_on) return;
  int gx = rfloor(t->x), gy = rfloor(t->y) + 1;
  for(int k = 0; k < 3; k++, gy++){                   /* the first solid voxel under his feet */
    if(!INB(gx, gy)) return;
    int i = IDX(gx, gy);
    if(w->grid[i]){ *ox = w->ox[i]; *oy = w->oy[i]; return; }
  }
}
const uint8_t *mx_material_rgb(int m){ return MAT_RGB[m]; }

/* ================================================================ math */
#ifdef MX_FIXED
static int32_t sintab[1024];
static int tables_ready;
static void init_tables(void){
  if(tables_ready) return;
  for(int i = 0; i < 1024; i++) sintab[i] = (int32_t)lroundf(sinf(6.2831853f * i / 1024.0f) * 4096.0f);
  tables_ready = 1;
}
#ifdef MX_LIBNDS_MATH
real rsqrt(real a){ return a > 0 ? sqrtf32(a) : 0; }
#else
real rsqrt(real a){
  if(a <= 0) return 0;
  uint64_t v = (uint64_t)a << 12, r = 0, bit = (uint64_t)1 << 62;
  while(bit > v) bit >>= 2;
  while(bit){ if(v >= r + bit){ v -= r + bit; r = (r >> 1) + bit; } else r >>= 1; bit >>= 2; }
  return (real)r;
}
#endif
static int angidx(real a){ return (int)(((int64_t)a * R(162.9747)) >> 24) & 1023; }
real rsin(real a){ return sintab[angidx(a)]; }
real rcos(real a){ return sintab[(angidx(a) + 256) & 1023]; }
void mx_sincos(real a,real *sn,real *cs){
#ifdef MX_REFERENCE_SINCOS
  *sn=rsin(a);*cs=rcos(a);
#else
  int i=angidx(a);
  *sn=sintab[i];*cs=sintab[(i+256)&1023];
#endif
}
#else
static void init_tables(void){}
int rfloor(real a){ return (int)floorf(a); }
real rsqrt(real a){ return a > 0 ? sqrtf(a) : 0; }
real rsin(real a){ return sinf(a); }
real rcos(real a){ return cosf(a); }
void mx_sincos(real a,real *sn,real *cs){*sn=rsin(a);*cs=rcos(a);}
#endif

/* atan2 from one polynomial, built only from rmul / rdiv so float, fixed and the libnds hardware path agree.
   atan(z) ~ z (0.9724 - 0.1919 z^2) on |z| <= 1 (error < 0.005 rad), octant folding for the rest. */
real ratan2(real y, real x){
  real ax = rabs(x), ay = rabs(y);
  if(ax == 0 && ay == 0) return 0;
  int swap = ay > ax;
  real z = swap ? rdiv(ax, ay) : rdiv(ay, ax);
  real a = rmul(z, R(0.9724) - rmul(R(0.1919), rmul(z, z)));
  if(swap) a = R(1.5708) - a;
  if(x < 0) a = R(3.14159) - a;
  return y < 0 ? -a : a;
}

/* ============================================================== events */
/* Event-driven landlord reactions: work is paid ONLY when a structural hazard happens.
   No per-frame target x event scan, allocation, or save-format change.  Set
   MX_LORD_SHOCK_REACT=0 to compare old deterministic behavior in CI. */
#ifndef MX_LORD_SHOCK_REACT
#define MX_LORD_SHOCK_REACT 1
#endif
/* A huge collapse may fill the fixed event queue with individual debris
   effects BEFORE its objective, district transition or outcome is emitted.
   Preserve gameplay-significant notifications; keep visual-only debris
   best-effort. This is shared by DS (fixed point), Dreamcast and host/web
   (float). No extra queue, heap, or normal-frame sorting. */
static int ev_is_critical(int type){
  return type==EV_SURVIVOR || type==EV_DISTRICT ||
         type==EV_WIN || type==EV_LOSE || type==EV_TARGET ||
         type==EV_LAUNCH || type==EV_HURT || type==EV_AIRPOP;
}
static void ev(MxWorld *w, int type, real x, real y, int m, real a, real b){
  /* Physics/AI consequences must not depend on room in the cosmetic FX
     queue. An overloaded demolition frame can discard an explosion sound
     or particle effect, but nearby landlords still react to that hazard. */
#if MX_LORD_SHOCK_REACT
  /* A nearby explosion, snapping girder, or severe rubble impact spooks
     the landlords.  Walkers, sprinters, shields and healers attempt to
     retreat; stationary kinds flinch without changing their attack timers.
     A simple rectangular proximity check avoids square roots or full-grid
     collision searches on the ARM9. */
  if(w->state == MX_PLAY && (type == EV_BOOM || type == EV_CRACK ||
                             (type == EV_THUD && a >= R(0.5)))){
    real reach = type == EV_BOOM ? RI(14) : type == EV_THUD ? RI(8) : RI(5);
    for(int i = 0; i < w->ntargets; i++){
      MxTarget *t = &w->targets[i];
      if(!t->alive) continue;
      real dx = t->x - x, dy = t->y - y;
      if(rabs(dx) > reach || rabs(dy) > R(7)) continue;
      if(t->pan < R(0.65)) t->pan = R(0.65);
      if(t->dodge <= 0 && (t->kind == LK_WALKER || t->kind == LK_SPRINTER ||
                           t->kind == LK_SHIELD || t->kind == LK_HEALER)){
        t->dd = (int8_t)(dx >= 0 ? 1 : -1);
        t->dodge = type == EV_BOOM ? R(0.8) : R(0.45);
      }
    }
  }
#endif
  if(w->nev >= MX_MAX_EVENTS){
    if(!ev_is_critical(type)) return;
    /* Evict the latest cosmetic event, not an earlier objective or
       already-queued survivor. Shift the surviving tail forward in time
       so front-ends still consume events in their original causal order.
       At most 96 small records are inspected, only on queue saturation. */
    int victim=-1;
    for(int k=MX_MAX_EVENTS-1;k>=0;k--){
      if(!ev_is_critical(w->ev[k].type)){victim=k;break;}
    }
    if(victim<0) return; /* A pathological all-critical queue is still bounded. */
    for(int k=victim;k<MX_MAX_EVENTS-1;k++) w->ev[k]=w->ev[k+1];
    w->nev=MX_MAX_EVENTS-1;
  }
  MxEvent *e = &w->ev[w->nev++];
  e->type = (uint8_t)type; e->m = (uint8_t)m; e->x = x; e->y = y; e->a = a; e->b = b;

}

/* ===================================================== destruction core */
static int solid_cell(const MxWorld *w, int x, int y){
  if(y >= MX_ROWS) return 1;
  return INB(x, y) && w->grid[IDX(x, y)];
}
static int solid_at(const MxWorld *w, real px, real py){ return solid_cell(w, rfloor(px), rfloor(py)); }

/* forget every snapped joint touching voxel i (it died, or a new voxel is about to occupy it) */
static void clear_links(MxWorld *w, int i){
  w->damage_revision++;
#ifdef MX_REFERENCE_DESTRUCTION_WRITES
  static const int DX4[4] = {1, -1, 0, 0}, DY4[4] = {0, 0, 1, -1};
  int x = i % MX_COLS, y = i / MX_COLS;
  w->brk[i] = 0;
  for(int d = 0; d < 4; d++){
    int nx = x + DX4[d], ny = y + DY4[d];
    if(INB(nx, ny)) w->brk[IDX(nx, ny)] &= (uint8_t)~(1 << (d ^ 1));
  }
#else
  /* Callers pass a valid linear cell index. Clear the reciprocal joint
     bits directly, without constructing four pairs of coordinates. */
  int x=i%MX_COLS;
  w->brk[i]=0;
  if(x<MX_COLS-1) w->brk[i+1]&=(uint8_t)~2u;
  if(x>0) w->brk[i-1]&=(uint8_t)~1u;
  if(i<(MX_ROWS-1)*MX_COLS) w->brk[i+MX_COLS]&=(uint8_t)~8u;
  if(i>=MX_COLS) w->brk[i-MX_COLS]&=(uint8_t)~4u;
#endif
}
static void dz_touch(MxWorld *w, int i){ if(i < w->dz_lo) w->dz_lo = i; if(i > w->dz_hi) w->dz_hi = i; }
/* a block died at x,y: its four neighbours are "damaged" and will crumble when the run ends (see aftershock) */
static void mark_dmg(MxWorld *w, int x, int y){
  static const int DX4[4] = {1, -1, 0, 0}, DY4[4] = {0, 0, 1, -1};
  for(int d = 0; d < 4; d++){
    int nx = x + DX4[d], ny = y + DY4[d];
    if(INB(nx, ny)){ int j = IDX(nx, ny); w->dmg[j] = 1; dz_touch(w, j); }
  }
}
static void wob_zero(MxWorld *w, int i){ w->ox[i] = w->oy[i] = w->ovx[i] = w->ovy[i] = 0; }

static void paper_hit(MxWorld *w, int x, int y){
  w->paper_torn=1;
#ifndef MX_REFERENCE_DESTRUCTION_WRITES
  /* Interior demolition: all nine bytes are in bounds. Keep the old
     clipped loop at borders and for impacts just outside the map. */
  if(x>0&&x<MX_COLS-1&&y>0&&y<MX_ROWS-1){
    uint8_t *p=&w->paper[IDX(x-1,y-1)];
    p[0]=p[1]=p[2]=0;
    p[MX_COLS]=p[MX_COLS+1]=p[MX_COLS+2]=0;
    p[2*MX_COLS]=p[2*MX_COLS+1]=p[2*MX_COLS+2]=0;
    return;
  }
#endif
  for(int j=y-1;j<=y+1;j++)for(int i=x-1;i<=x+1;i++)
    if(i>=0&&i<MX_COLS&&j>=0&&j<MX_ROWS)w->paper[IDX(i,j)]=0;
}
/* Background wallpaper does not have physical collision bodies. Track the
   real roof, floor and side posts surrounding each room. Only recheck after
   masonry is lost, so normal gameplay adds no per-frame grid scans. */
/* A capped count is exact until it reaches the caller's limit. This
   lets intact rooms bypass the remaining perimeter reads, while the
   survival roll still receives the full count for damaged rooms. */
static int paper_frame_support_limit(const MxWorld *w,const MxRoom *r,int limit){
  int n=0,x0=r->x,x1=x0+r->w,y0=r->y,y1=y0+r->h;
  for(int x=x0;x<x1;x++){
    if(INB(x,y0-1)&&w->grid[IDX(x,y0-1)]&&++n>=limit)return n;
    if(INB(x,y1)&&w->grid[IDX(x,y1)]&&++n>=limit)return n;
  }
  for(int y=y0;y<y1;y++){
    if(INB(x0-1,y)&&w->grid[IDX(x0-1,y)]&&++n>=limit)return n;
    if(INB(x1,y)&&w->grid[IDX(x1,y)]&&++n>=limit)return n;
  }
  return n;
}
static int paper_frame_support(const MxWorld *w,const MxRoom *r){
  return paper_frame_support_limit(w,r,2*(MX_COLS+MX_ROWS)+1);
}
static void paper_room_update(MxWorld *w){
  w->paper_dirty=0;
  for(int n=0;n<w->nrooms;n++){
    const MxRoom *r=&w->rooms[n];
    int initial=w->room_frame_init[n];
    if(initial<6||paper_frame_support_limit(w,r,initial*2/5+1)*5>initial*2)continue;
    /* 60% of frame destroyed/detached: clear contiguous visible spans.
       MxRoom coordinates are unsigned; clip the exclusive right/bottom
       once instead of testing bounds and calculating an index per cell. */
    const int left=r->x,top=r->y;
    int right=left+r->w,bottom=top+r->h;
    if(right>MX_COLS)right=MX_COLS;
    if(bottom>MX_ROWS)bottom=MX_ROWS;
    if(left<right)for(int y=top;y<bottom;y++)
      memset(w->paper+IDX(left,y),0,(size_t)(right-left));
    w->room_frame_init[n]=0;
  }
}
static void wake_at(MxWorld *w, real px, real py, real r);
static real kill(MxWorld *w, int x, int y, real bvx, real bvy){
  int i = IDX(x, y), m = w->grid[i];
  if(!m) return 0;
  real h = w->hp[i];
  w->grid[i] = 0; w->hp[i] = 0; w->anch[i] = 0; w->need_support = 1; w->score += 10; paper_hit(w, x, y); w->paper_dirty=1;
  wob_zero(w, i); clear_links(w, i); w->sand_on = 1; mark_dmg(w, x, y);
  if(w->collapse){ w->act_x = RI(x); w->act_y = RI(y); wake_at(w, RI(x) + R(0.5), RI(y) + R(0.5), RI(3)); }
  ev(w, EV_CELL, RI(x) + R(0.5), RI(y) + R(0.5), m, rmul(bvx, R(0.25)), rmul(bvy, R(0.25)));
  if(m == MX_TNT && w->nexpl < 64){ w->expl[w->nexpl][0] = (int16_t)x; w->expl[w->nexpl][1] = (int16_t)y; w->nexpl++; }
  return h;
}
/* A detached voxel retains its physical location. Grid-based TNT already
   enqueues a blast in kill(); falling TNT must use its CURRENT world position.
   A dead mobile voxel is retired once and may never be detonated again. */
static void queue_moving_tnt(MxWorld *w, real x, real y){
  if(w->nexpl >= 64) return;
  int cx=rfloor(x),cy=rfloor(y);
  if(cx < -7 || cx >= MX_COLS+7 || cy < -7 || cy >= MX_ROWS+7)return;
  w->expl[w->nexpl][0]=(int16_t)cx;
  w->expl[w->nexpl][1]=(int16_t)cy;
  w->nexpl++;
}
static void destroy_moving_tnt(MxWorld *w, MxChunk *ch, MxCell *a){
  if(a->dead)return;
  a->dead=1;a->fuse=0;ch->tnt_dirty=1;
  ev(w,EV_CELL,a->wx,a->wy,MX_TNT,0,0);
  queue_moving_tnt(w,a->wx,a->wy);
}
static real damage_cell(MxWorld *w, int x, int y, real d){
  if(!INB(x, y)) return 0;
  int i = IDX(x, y);
  if(!w->grid[i]){
    /* A powerful blow also tears exposed BACKGROUND wallpaper. */
    if(w->paper[i]&&d>=RI(4))paper_hit(w,x,y);
    return 0;
  }
  if(w->hp[i] <= d) return kill(w, x, y, 0, 0);
  w->damage_revision++; w->hp[i] -= d;
  return d;
}
static real blast(MxWorld *w, int cx, int cy, int r, real power){
  real spent = 0, rr = RI(r);
#ifndef MX_REFERENCE_RADIAL_CACHE
  const real *falloff=mx_damage_falloff7(r);
#endif
  for(int j = -r; j <= r; j++) for(int i = -r; i <= r; i++){
    int d2 = i * i + j * j;
    if(d2 > r * r) continue;
#ifndef MX_REFERENCE_RADIAL_CACHE
    real f=falloff?falloff[d2]:RI(1)-rdiv(rsqrt(RI(d2)),rr);
    real p=rmul(power,f);
#else
    real d = rsqrt(RI(d2));
    real p = rmul(power, RI(1) - rdiv(d, rr));
#endif
    if(d2 == 0) p += rmul(power, R(0.25));
    spent += damage_cell(w, cx + i, cy + j, p);
  }
  return spent;
}

static void wake_chunk(MxChunk *ch){ ch->rest = 0; ch->sleep = 0; ch->restT = 0; if(ch->age < R(0.2)) ch->age = R(0.2); }
static void wake_at(MxWorld *w, real px, real py, real r){
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    MxChunk *ch = &w->chunks[c];
    if(!ch->active || !ch->rest) continue;
    real dx = ch->x - px, dy = ch->y - py, reach = ch->rad + r;
    if(rmul(dx, dx) + rmul(dy, dy) < rmul(reach, reach)) wake_chunk(ch);
  }
}
static int live(const MxWorld *w){ return w->collapse && w->state == MX_PLAY; }
static void apply_impulse(MxChunk *ch, real px, real py, real jx, real jy){
  if(ch->rest) wake_chunk(ch);
  ch->vx += rdiv(jx, ch->m); ch->vy += rdiv(jy, ch->m);
  ch->w  += rdiv(rmul(px - ch->x, jy) - rmul(py - ch->y, jx), ch->I);
  ch->sleep = 0;
}

/* A bounded arcade combo: reset between volleys, cap bonus at +4000 per landlord.
   Keeping the timer in game state (not per-target) makes rubble/TNT chains count. */
static void combo_tick(MxWorld *w, real dt){
  if(w->bank_left > 0){ w->bank_left -= dt; if(w->bank_left < 0) w->bank_left = 0; }
  if(w->combo_left > 0){
    w->combo_left -= dt;
    if(w->combo_left <= 0){ w->combo_left = 0; w->combo = 0; }
  }
}
const char *mx_combo_taunt(int count){
  static const char *const words[] = { "EVICTED!", "DOUBLE TROUBLE!", "THREESOME OF DOOM!", "FOURCLOSED!", "RENTAL ORGY!" };
  return words[count <= 1 ? 0 : count >= 5 ? 4 : count - 1];
}

/* soft hit: a landlord with more than one hit point loses one (0.7 s of immunity, stunned, shield gone); hard (blast, crush, big fall) always kills */
#define kill_target(w, t) kill_target_ex(w, t, 0)
#define kill_hard(w, t) kill_target_ex(w, t, 1)
static void kill_target_ex(MxWorld *w, MxTarget *t, int hard){
  /* Multi-hit targets retain recovery on their final HP. Ordinary one-HP
   * landlords keep their existing vulnerability during environmental stuns. */
  if(!t->alive || (!hard && t->inv > 0 && (t->hp > 1 || t->hpmax > 1))) return;
  if(!hard && t->hp > 1){
    t->hp--; t->inv = R(0.7); t->stun = R(0.6); t->armor = 0;
    if(w->shake < RI(6)) w->shake = RI(6);
    ev(w, EV_OOF, t->x, t->y, 0, RI(t->hp), 0);
    return;
  }
  t->alive = 0;
  w->combo = w->combo_left > 0 ? (w->combo < 5 ? w->combo + 1 : 5) : 1;
  if(w->combo > w->combo_peak) w->combo_peak = w->combo;
  w->combo_left = R(2.5);
  int bonus = (w->combo - 1) * 1000;
  /* BANK SHOT: one +1500 per rubber rebound, only when the flying man
     personally reaches a landlord within two wall-clock seconds. Rubble,
     TNT, offscreen evictions and walking kills cannot claim this bonus. */
  int bank = w->bank_left > 0 && w->bank_contact && w->man.mode == MAN_FLY;
  if(bank){ bonus += 1500; w->bank_left = 0; }
  w->score += 5000 + bonus; w->slow = R(0.25);
  if(w->man.mode == MAN_WALK){ w->man.wt += RI(3); if(w->man.wt > RI(MX_WALK_T + 15)) w->man.wt = RI(MX_WALK_T + 15); }   /* on foot, every landlord is worth +3 s */
  ev(w, EV_TARGET, t->x, t->y, w->combo, RI(bonus), bank ? RI(1) : 0);
}

static void shockwave(MxWorld *w, real px, real py, real rad, real power){
  real reach = rmul(rad, R(1.9));
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    MxChunk *ch = &w->chunks[c];
    if(!ch->active) continue;
    real dx = ch->x - px, dy = ch->y - py, d = rsqrt(rmul(dx, dx) + rmul(dy, dy));
    if(d <= 0) d = R(0.1);
    if(d > reach) continue;
    real f = rmul(RI(1) - rdiv(d, reach), power);
    apply_impulse(ch, ch->x - rmul(dx, R(0.3)), ch->y - rmul(dy, R(0.3)),
                  rmul(rdiv(dx, d), f), rmul(rdiv(dy, d), f) - rmul(f, R(0.35)));
  }
  for(int i = 0; i < w->ntargets; i++){
    MxTarget *t = &w->targets[i];
    if(!t->alive) continue;
    real dx = t->x - px, dy = t->y - py;
    if(rmul(dx, dx) + rmul(dy, dy) < rmul(rmul(rad, R(1.05)), rmul(rad, R(1.05)))) kill_hard(w, t);
  }
}


/* ============================================== wobble lattice
   Every standing voxel is a little mass on springs to its four neighbours (stiffness from the weaker of the
   two kinds).  Hits and blasts inject velocity, which travels through the structure as a wave: stiff heavy
   stone barely moves, wood sways and creaks, steel rings for ages, rubber boings.  Gravity adds an
   inverted-pendulum push (taller = leans further).  When two neighbours shear apart farther than their
   break strain the joint SNAPS; support_pass() then treats the snapped joint as a gap, so a building can
   shear in two along a crack and the upper part topples carrying the velocity it had. */
#define WOB_STEPS 3
#define LEANK     R(0.06)       /* outward accel per cell of sideways offset per cell of height */
#define HOMEK     R(6)          /* weak pull back to the rest position: sheared-off slabs ease home, nothing stays skewed */
#define WOB_VMAX  R(45)
#define WOB_OMAX  R(MX_WOB_MAX_OFFSET_CELLS)
#ifndef MX_WOB_JOINT_EARLY_REJECT
#define MX_WOB_JOINT_EARLY_REJECT 1
#endif
static real invd[MX_NMAT],wob_flex[MX_NMAT];
#if MX_WOB_JOINT_EARLY_REJECT
/* Smallest possible fracture strain across all nonempty materials,
   including the most damaged joints. Derived with the SAME real math. */
static real wob_min_joint;
#endif
static int mats_ready;
static void init_mats(void){
  if(mats_ready) return;
#if MX_WOB_JOINT_EARLY_REJECT
  wob_min_joint = rmul(MATS[1].ymax,R(0.70));
#endif
  for(int m = 1; m < MX_NMAT; m++){
    invd[m] = rdiv(RI(1), MATS[m].d);
    /* Use wood as the reference beam. Rubber and granular material
       dissipate the shove locally instead of transmitting bending. */
    wob_flex[m]=MATS[m].K<MATS[MX_WOOD].K?0:RI(MATS[MX_WOOD].K)/MATS[m].K;
#if MX_WOB_JOINT_EARLY_REJECT
    real weak = rmul(MATS[m].ymax,R(0.70));
    if(weak < wob_min_joint) wob_min_joint=weak;
#endif
  }
  mats_ready = 1;
}

static void wob_add(MxWorld *w, int i, real vx, real vy){
  if(!w->wob_enabled) return;
  wob_include(w,i%MX_COLS,i/MX_COLS);
  real s = invd[w->grid[i]];
  w->ovx[i] = rclamp(w->ovx[i] + rmul(vx, s), -WOB_VMAX, WOB_VMAX);
  w->ovy[i] = rclamp(w->ovy[i] + rmul(vy, s), -WOB_VMAX, WOB_VMAX);
}
/* a shove (vx,vy cells/s at the centre, fading to nothing at radius r) */
/* Clip the scan before visiting cells, not the force or distance.
   Current callers use integer cell coordinates and small radii (2..14). */
static inline void wob_impact_bounds(int cx,int cy,int r,int *left,int *right,int *top,int *bottom){
  *left=*top=-r;*right=*bottom=r;
#ifndef MX_REFERENCE_IMPACT_BOUNDS
  if(cx+*left<0)*left=-cx;
  if(cx+*right>=MX_COLS)*right=MX_COLS-1-cx;
  if(cy+*top<0)*top=-cy;
  if(cy+*bottom>=MX_ROWS-1)*bottom=MX_ROWS-2-cy;
#else
  (void)cx;(void)cy;
#endif
}
static void wob_kick(MxWorld *w, int cx, int cy, int r, real vx, real vy){
  if(!w->wob_enabled) return;
#ifndef MX_REFERENCE_WOB_FALLOFF
  const real *falloff=mx_wob_falloff(r);
#endif
  int left,right,top,bottom;
  wob_impact_bounds(cx,cy,r,&left,&right,&top,&bottom);
  const int rr=r*r;
  for(int j=top;j<=bottom;j++){
    const int row=IDX(cx,cy+j),j2=j*j;
    for(int i=left;i<=right;i++){
      int d2=i*i+j2;
#ifdef MX_REFERENCE_IMPACT_BOUNDS
      const int x=cx+i,y=cy+j;
      if(!INB(x,y)||y>=MX_ROWS-1)continue;
#endif
      if(d2>rr)continue;
      int k=row+i;
    if(!w->grid[k]) continue;
#ifndef MX_REFERENCE_WOB_FALLOFF
    real f = falloff?falloff[d2]:RI(1)-rdiv(rsqrt(RI(d2)),RI(r+1));
#else
    real f = RI(1) - rdiv(rsqrt(RI(d2)), RI(r + 1));
#endif
    wob_add(w, k, rmul(vx, f), rmul(vy, f));
    }
  }
  w->wob_on = 1; w->wob_quiet = 0;
}
/* A strong side blow also bends the connected uprights above it. The
   local collision still supplies the sharp impulse. Carry a softer,
   horizontal pulse up at most five ribs, tapering in and out to avoid a
   shear discontinuity. Gaps, broken joints and loose sand end each rib.
   No traversal, storage or random numbers on quiet frames. */
static void wob_strike(MxWorld *w,int cx,int cy,int radius,real vx,real vy){
  wob_kick(w,cx,cy,radius,vx,vy);
  if(!w->wob_enabled || rabs(vx)<RI(4) || cy<5 || cy>=MX_ROWS-1)return;
  const real push=rclamp(rmul(vx,R(.375)),-RI(5),RI(5));
  const int width=radius<3?1:2;
  for(int x=cx-width;x<=cx+width;x++){
    if((unsigned)x>=MX_COLS)continue;
    int y=cy,i=IDX(x,y);
    /* A ploughing shot may already have punched through its centre.
       Start at the nearest surviving voxel inside the local kick. */
    while(y>0&&!w->grid[i]&&cy-y<radius-1){--y;i-=MX_COLS;}
    const real flex=wob_flex[w->grid[i]];
    if(!flex||y<8)continue;
    /* Only a rib long enough for the full eight-cell ramp gets a
       second impulse. A low stop already feels the local hit above. */
    int height=0;
    for(;height<y&&height<23;height++){
      if((w->brk[i]&8)||(w->brk[i-MX_COLS]&4)||!wob_flex[w->grid[i-MX_COLS]])break;
      i-=MX_COLS;
    }
    if(height<8)continue;
    /* The extra cantilever motion is for slender uprights. At the
       first full-amplitude row, five connected columns already span
       the whole strike. On solid walls the local spring lattice alone
       distributes the hit, so adjacent columns don't get it twice. */
    const int peak=i+(height-8)*MX_COLS;
    int span=1;
    for(int k=0;k<x&&span<5;k++){
      const int a=peak-k;
      if(!wob_flex[w->grid[a-1]]||(w->brk[a]&2)||(w->brk[a-1]&1))break;
      span++;
    }
    for(int k=0;x+k+1<MX_COLS&&span<5;k++){
      const int a=peak+k;
      if(!wob_flex[w->grid[a+1]]||(w->brk[a]&1)||(w->brk[a+1]&2))break;
      span++;
    }
    if(span>=5)continue;
    const real gain=rmul(rmul(push,x==cx?R(.125):R(.09375)),flex);
    for(int j=height;j>0;j--,i+=MX_COLS)
      wob_add(w,i,gain*(j<8?j:j>16?24-j:8),0);
  }
}
/* an outward pulse (explosions) */
static void wob_blast(MxWorld *w, int cx, int cy, int r, real speed){
  if(!w->wob_enabled) return;
  int left,right,top,bottom;
  wob_impact_bounds(cx,cy,r,&left,&right,&top,&bottom);
  const int rr=r*r;
  for(int j=top;j<=bottom;j++){
    const int row=IDX(cx,cy+j),j2=j*j;
    for(int i=left;i<=right;i++){
      int d2=i*i+j2;
#ifdef MX_REFERENCE_IMPACT_BOUNDS
      const int x=cx+i,y=cy+j;
      if(!INB(x,y)||y>=MX_ROWS-1)continue;
#endif
      if(d2>rr)continue;
      int k=row+i;
    if(!w->grid[k]) continue;
    real f,dx,dy;
#ifndef MX_REFERENCE_RADIAL_CACHE
    if(r==14){
      MxRadialSample radial=mx_wob_radial14(i,j);
      f=radial.falloff;dx=radial.x;dy=radial.y;
    }else
#endif
    {
      real d=rsqrt(RI(d2));
      f=RI(1)-rdiv(d,RI(r+1));
      dx=d2?rdiv(RI(i),d):0;dy=d2?rdiv(RI(j),d):-RI(1);
    }
    real v = rmul(speed, f);
    wob_add(w, k, rmul(dx, v), rmul(dy, v));
    }
  }
  w->wob_on = 1; w->wob_quiet = 0;
}

/* The lattice only ever touches standing voxels, so each frame we first list them (one cheap byte scan) and
   the sub-steps then walk that list instead of the whole 120x60 grid. */
#ifndef MX_WOB_STEPS
#define MX_WOB_STEPS WOB_STEPS
#endif
#ifndef MX_WOB_CACHE_DAMP
#define MX_WOB_CACHE_DAMP 0 /* A/B marginal or regressed on float; keep optional */
#endif
#ifdef MX_STATS
int mx_stat_wob;
#endif
static uint16_t wob_act[MX_ROWS * MX_COLS];
static uint8_t wob_nb[MX_ROWS * MX_COLS];               /* per listed voxel: which of its 4 joints (bit d = +x, -x, +y, -y) are alive this frame */
static uint8_t wob_cx[MX_ROWS * MX_COLS], wob_cy[MX_ROWS * MX_COLS];     /* per listed voxel: column and row (so the steps never divide) */
static real wob_lean[MX_ROWS];                           /* the row's lean spring, which only depends on the height */
#ifndef MX_WOB_PRECOMPUTE_LEAN
#define MX_WOB_PRECOMPUTE_LEAN 1
#endif
#if MX_WOB_PRECOMPUTE_LEAN
static int wob_lean_ready;
static void wob_lean_prepare(void){
  if(wob_lean_ready)return;
  for(int y=0;y<MX_ROWS-1;y++)
    wob_lean[y]=rmul(LEANK,RI(MX_ROWS-1-y))-HOMEK;
  wob_lean_ready=1;
}
#endif
static int wob_nact;
/* Duplicating the force loop hurts instruction locality on ARM9.
   Keep the smaller loop on that CPU. */
#ifndef __NDS__
static int wob_small;
#endif
/* Every joint stiffness is an integer. In Q12, clamped extension is
   already scaled, so K*extension is exact without a 64-bit multiply
   and shift. Even four maximum pulls fit in signed 32 bits
   (4 * 18000 * 2 * 4096 = 589824000). Keep float builds in real. */
static real KK[MX_NMAT][MX_NMAT];                       /* joint stiffness of every pair of kinds (the weaker one) */
/* A voxel that is barely moving, with only such neighbours, has next to no force on it, so the sub-steps skip it (it keeps its tiny offset until the lattice
   goes to sleep and is zeroed).  Anything kicked, blasted or next to a moving voxel is listed. */
#ifndef MX_WOB_COLD_V
#define MX_WOB_COLD_V R(0.05)      /* |vx| + |vy|, cells/s */
#endif
#ifndef MX_WOB_COLD_O
#define MX_WOB_COLD_O R(0.004)     /* |ox| + |oy|, cells */
#endif
#ifndef MX_WOB_HOT_PROPAGATE
#define MX_WOB_HOT_PROPAGATE 0 /* complete world parity passed; perf mixed, keep stable scan */
#endif
#if !MX_WOB_HOT_PROPAGATE
static uint8_t wob_hot[MX_ROWS * MX_COLS];
#endif
static uint16_t occ_i[MX_ROWS * MX_COLS];
#ifndef MX_WOB_DEFER_LINKS
#define MX_WOB_DEFER_LINKS 1
#endif
#ifndef MX_WOB_NEAR_HOT_PREFILTER
#define MX_WOB_NEAR_HOT_PREFILTER 1
#endif
/* The stable row scan can construct links only in rows near motion.
   The eager and hot-propagation A/B paths keep their original scratch. */
#if MX_WOB_HOT_PROPAGATE || defined(MX_REFERENCE_WOB_ROW_SCAN) || !MX_WOB_DEFER_LINKS
static uint8_t occ_nb[MX_ROWS * MX_COLS];
#endif
#ifndef MX_WOB_SPANS
#define MX_WOB_SPANS 1
#endif
static void wob_list(MxWorld *w){
  int no = 0;
#ifndef __NDS__
  /* Below half a cell per endpoint, a 45 cells/s speed limit leaves
     another half cell per endpoint for the first two 180 Hz steps.
     Use a margin for rounding. Indexed spans include all displaced
     cells. The anchor row is outside the scan, so check it separately
     only when there is a connection to the floor. */
  int small=1;
#endif
#if !MX_WOB_HOT_PROPAGATE && !defined(MX_REFERENCE_WOB_ROW_SCAN)
  /* Occupied indices are appended in row order. A 118-byte stack table
     lets the active-list pass recover coordinates without per-cell division. */
  uint16_t row_end[MX_ROWS-1];
  /* The floor row is never in the active list; its wob_hot bytes are
     static zero. One sentinel byte keeps the last neighbor check safe. */
  uint8_t row_hot[MX_ROWS]={0};
#if MX_WOB_SPANS
  /* The shared scratch can still contain another world's hot cells. */
  if(w->wob_indexed)memset(wob_hot,0,sizeof wob_hot);
#endif
#endif
  const real cv = MX_WOB_COLD_V * (1 << w->wob_shift), co = MX_WOB_COLD_O * (1 << w->wob_shift);
#if MX_WOB_PRECOMPUTE_LEAN
  wob_lean_prepare();
#endif
#if MX_WOB_HOT_PROPAGATE
  memset(occ_nb,0,sizeof occ_nb);
#endif
  for(int y=0;y<MX_ROWS-1;y++){
#if !MX_WOB_PRECOMPUTE_LEAN
    wob_lean[y]=rmul(LEANK,RI(MX_ROWS-1-y))-HOMEK;
#endif
#if !MX_WOB_HOT_PROPAGATE && !defined(MX_REFERENCE_WOB_ROW_SCAN)
    unsigned any_hot=0;
#endif
    const uint8_t *row=&w->grid[y*MX_COLS];
    int left=0,end=MX_COLS;
#if MX_WOB_SPANS && !MX_WOB_HOT_PROPAGATE && !defined(MX_REFERENCE_WOB_ROW_SCAN)
    if(w->wob_indexed){
      /* A cell can wake only from its own state or a direct neighbor.
         Include one horizontal neighbor and both adjacent row spans,
         rounding out to complete grid words. The floor span is empty. */
      left=w->wob_left[y];end=w->wob_end[y];
      if(left>0&&left<MX_COLS)left--;
      if(end>0&&end<MX_COLS)end++;
      if(y>0){
        if(w->wob_left[y-1]<left)left=w->wob_left[y-1];
        if(w->wob_end[y-1]>end)end=w->wob_end[y-1];
      }
      if(w->wob_left[y+1]<left)left=w->wob_left[y+1];
      if(w->wob_end[y+1]>end)end=w->wob_end[y+1];
      left&=~3;
    }
#endif
    for(int x0=left;x0<end;x0+=4){
      uint32_t q;memcpy(&q,__builtin_assume_aligned(row+x0,4),4);
      if(!q)continue;
      for(int x=x0;x<x0+4;x++){
        if(!row[x])continue;
        int i=y*MX_COLS+x;
#ifndef __NDS__
        small &= (rabs(w->ox[i])<=R(.48)) & (rabs(w->oy[i])<=R(.48));
#endif
#if MX_WOB_HOT_PROPAGATE
        /* Mark ACTIVE neighbors from hot voxels. The candidate neighbor's
           own unbroken joint bit is checked, exactly as the original code.
           This defers 4 expensive material/link tests on EVERY cold voxel
           until the much smaller active-candidate list is known. */
        int hot=(rabs(w->ovx[i])+rabs(w->ovy[i])>cv)||
                (rabs(w->ox[i])+rabs(w->oy[i])>co);
        if(hot){
          occ_nb[i]=1;
          if(x+1<MX_COLS&&w->grid[i+1]&&!(w->brk[i+1]&2))occ_nb[i+1]=1;
          if(x>0&&w->grid[i-1]&&!(w->brk[i-1]&1))occ_nb[i-1]=1;
          if(y+1<MX_ROWS-1&&w->grid[i+MX_COLS]&&!(w->brk[i+MX_COLS]&8))occ_nb[i+MX_COLS]=1;
          if(y>0&&w->grid[i-MX_COLS]&&!(w->brk[i-MX_COLS]&4))occ_nb[i-MX_COLS]=1;
        }
        occ_i[no++]=(uint16_t)i;
#else
#if defined(MX_REFERENCE_WOB_ROW_SCAN) || !MX_WOB_DEFER_LINKS
        uint8_t bk=w->brk[i],nb=0;
        if(x+1<MX_COLS&&!(bk&1)&&w->grid[i+1])nb|=1;
        if(x>0&&!(bk&2)&&w->grid[i-1])nb|=2;
        if(!(bk&4)&&w->grid[i+MX_COLS])nb|=4;
        if(y>0&&!(bk&8)&&w->grid[i-MX_COLS])nb|=8;
        occ_nb[no]=nb;
#endif
        wob_hot[i]=(rabs(w->ovx[i])+rabs(w->ovy[i])>cv)||
                   (rabs(w->ox[i])+rabs(w->oy[i])>co);
#if !defined(MX_REFERENCE_WOB_ROW_SCAN)
        any_hot|=wob_hot[i];
#endif
        occ_i[no++]=(uint16_t)i;
#endif
      }
    }
#if !MX_WOB_HOT_PROPAGATE && !defined(MX_REFERENCE_WOB_ROW_SCAN)
    row_end[y]=(uint16_t)no;
    row_hot[y]=(uint8_t)any_hot;
#endif
  }
  int n=0;
#if !MX_WOB_HOT_PROPAGATE && !defined(MX_REFERENCE_WOB_ROW_SCAN)
  for(int y=0,k=0;y<MX_ROWS-1;y++){
    const int base=y*MX_COLS,end=row_end[y];
    /* Every active candidate must be hot itself or touch a hot voxel
       through one of its four links. Skip a whole occupied row when
       neither it nor either adjacent row contains such a voxel. */
    /* The floor is excluded from the hot classification. Keep the
       last simulated row eligible even if a restored/test world has
       hot floor neighbors. */
    if(y<MX_ROWS-2 && !(row_hot[y]||row_hot[y+1]||(y>0&&row_hot[y-1]))){
      k=end;continue;
    }
    for(;k<end;k++){
      int i=occ_i[k];
#if MX_WOB_DEFER_LINKS
      const int x=i-base;
#if MX_WOB_NEAR_HOT_PREFILTER
      /* A row near motion can still contain long cold stretches. A
         conservative five-byte test avoids constructing four joint
         links for those cells; the exact active test below is retained. */
      if(!mx_wob_candidate(wob_hot,i,x,y,MX_COLS))continue;
#endif
      uint8_t bk=w->brk[i],nb=0;
      if(x+1<MX_COLS&&!(bk&1)&&w->grid[i+1])nb|=1;
      if(x>0&&!(bk&2)&&w->grid[i-1])nb|=2;
      if(!(bk&4)&&w->grid[i+MX_COLS])nb|=4;
      if(y>0&&!(bk&8)&&w->grid[i-MX_COLS])nb|=8;
#else
      const int nb=occ_nb[k];
#endif
      if(!(wob_hot[i]||((nb&1)&&wob_hot[i+1])||
         ((nb&2)&&wob_hot[i-1])||((nb&4)&&wob_hot[i+MX_COLS])||
         ((nb&8)&&wob_hot[i-MX_COLS])))continue;
      wob_act[n]=(uint16_t)i;wob_nb[n]=(uint8_t)nb;
      wob_cx[n]=(uint8_t)(i-base);wob_cy[n]=(uint8_t)y;n++;
    }
  }
#else
  for(int k=0;k<no;k++){
    int i=occ_i[k],nb;
#if MX_WOB_HOT_PROPAGATE
    if(!occ_nb[i])continue;
    int x=i%MX_COLS,y=i/MX_COLS;
    uint8_t bk=w->brk[i];nb=0;
    if(x+1<MX_COLS&&!(bk&1)&&w->grid[i+1])nb|=1;
    if(x>0&&!(bk&2)&&w->grid[i-1])nb|=2;
    if(!(bk&4)&&w->grid[i+MX_COLS])nb|=4;
    if(y>0&&!(bk&8)&&w->grid[i-MX_COLS])nb|=8;
#else
    nb=occ_nb[k];
    if(!(wob_hot[i]||((nb&1)&&wob_hot[i+1])||
       ((nb&2)&&wob_hot[i-1])||((nb&4)&&wob_hot[i+MX_COLS])||
       ((nb&8)&&wob_hot[i-MX_COLS])))continue;
#endif
    wob_act[n]=(uint16_t)i;wob_nb[n]=(uint8_t)nb;
    wob_cx[n]=(uint8_t)(i%MX_COLS);wob_cy[n]=(uint8_t)(i/MX_COLS);n++;
  }
#endif
  if(w->wob_budget){                                   /* closed loop on the cell count: tighten at once when over, relax slowly when well under */
    if(n > 2 * w->wob_budget && w->wob_shift < 5) w->wob_shift += 2; else if(n > w->wob_budget && w->wob_shift < 6) w->wob_shift++; else if(n < w->wob_budget / 2 && w->wob_shift > 0 && (w->sand_t & 7) == 0) w->wob_shift--;
    if(w->wob_shift > 6) w->wob_shift = 6;
    if(n > 2 * w->wob_budget) n = 2 * w->wob_budget;     /* one frame's hard ceiling */
  } else w->wob_shift = 0;
#ifndef __NDS__
  if(small && n && wob_cy[n-1]==MX_ROWS-2){
    for(int i=MX_COLS*(MX_ROWS-1);i<MX_COLS*MX_ROWS;i++)
      if(w->grid[i] && (w->ox[i] || w->oy[i])){small=0;break;}
  }
  wob_small=small;
#endif
  wob_nact = n;
}
static inline real wob_extension(real delta,int small){
  return small?delta:rclamp(delta,-RI(2),RI(2));
}
static inline __attribute__((always_inline)) void wob_forces(MxWorld *w,real dt,const real *fd,int small){
  /* pass 1: forces -> velocities (reads only positions, so the order does not matter) */
  for(int n = 0; n < wob_nact; n++){
    int i = wob_act[n], m = w->grid[i], nb = wob_nb[n];
    real lean = wob_lean[wob_cy[n]];
    real ax = 0, ay = 0, oxi = w->ox[i], oyi = w->oy[i];
    const real *Km = KK[m];
#ifndef MX_WOB_UNROLL_NB
#define MX_WOB_UNROLL_NB 1
#endif
#if MX_WOB_UNROLL_NB
    /* Preserve the exact +x,-x,+y,-y force summation order, while avoiding
       four loop trips / bit shifts / jump-table loads per active voxel.
       No change to forces, substep counts or joint breaking thresholds. */
#define MX_WOB_PULL(J) do{int j=(J);real K=Km[w->grid[j]]; \
      ax+=K*wob_extension(w->ox[j]-oxi,small); \
      ay+=K*wob_extension(w->oy[j]-oyi,small);}while(0)
    if(nb&1)MX_WOB_PULL(i+1);
    if(nb&2)MX_WOB_PULL(i-1);
    if(nb&4)MX_WOB_PULL(i+MX_COLS);
    if(nb&8)MX_WOB_PULL(i-MX_COLS);
#undef MX_WOB_PULL
#else
    static const int JD[4] = { 1, -1, MX_COLS, -MX_COLS };
    for(int d = 0; d < 4; d++){
      if(!(nb & (1 << d))) continue;
      int j = i + JD[d]; real K = Km[w->grid[j]];
      ax += K*wob_extension(w->ox[j]-oxi,small); ay += K*wob_extension(w->oy[j]-oyi,small);
    }
#endif
    real a = invd[m];
    real vx = w->ovx[i] + rmul(rmul(ax, a) + rmul(lean, oxi), dt);
    real vy = w->ovy[i] + rmul(rmul(ay, a) - rmul(HOMEK, oyi), dt);
    w->ovx[i] = rclamp(rmul(vx, fd[m]), -WOB_VMAX, WOB_VMAX);
    w->ovy[i] = rclamp(rmul(vy, fd[m]), -WOB_VMAX, WOB_VMAX);
  }
}
static MX_HOT void wobble_step(MxWorld *w, real dt
#if MX_WOB_CACHE_DAMP
, const real *fd
#endif
){
#ifndef MX_REFERENCE_WOB_ROW_SCAN
  /* No active spring means no velocity or position writes. Quiet-frame
     bookkeeping still runs in wobble_check after the substeps. */
  if(!wob_nact)return;
#endif
#if !MX_WOB_CACHE_DAMP
  real fd[MX_NMAT];
  for(int m=0;m<MX_NMAT;m++){fd[m]=RI(1)-rmul(MATS[m].damp,dt);if(fd[m]<0)fd[m]=0;}
#endif
  if(KK[1][1] == 0) for(int a = 1; a < MX_NMAT; a++) for(int b = 1; b < MX_NMAT; b++) KK[a][b] = MATS[a].K < MATS[b].K ? MATS[a].K : MATS[b].K;
#ifndef __NDS__
  if(MX_WOB_STEPS<=3 && wob_small && dt>=0 && dt<=R(.0056))
    wob_forces(w,dt,fd,1);
  else
#endif
    wob_forces(w,dt,fd,0);
  /* pass 2: velocities -> positions */
  for(int n = 0; n < wob_nact; n++){
    int i = wob_act[n];
    w->ox[i] = rclamp(w->ox[i] + rmul(w->ovx[i], dt), -WOB_OMAX, WOB_OMAX);
    w->oy[i] = rclamp(w->oy[i] + rmul(w->ovy[i], dt), -WOB_OMAX, WOB_OMAX);
  }
}
/* Weak joints now respond to accumulated HP damage, not merely the
   final fatal voxel hit. Fully healthy structures keep their old tuning. */
static real joint_break_limit(const MxWorld *w,int i,int j,int m,int mj){
  real lim=MATS[m].ymax<MATS[mj].ymax?MATS[m].ymax:MATS[mj].ymax;
  if(w->hp[i]*4<=RI(MATS[m].hp)||w->hp[j]*4<=RI(MATS[mj].hp))
    return rmul(lim,R(0.70));
  if(w->hp[i]*2<=RI(MATS[m].hp)||w->hp[j]*2<=RI(MATS[mj].hp))
    return rmul(lim,R(0.85));
  return lim;
}
static inline int joint_should_break(const MxWorld *w,int i,int j,int m,int mj,real strain){
#if MX_WOB_JOINT_EARLY_REJECT
  /* The overwhelmingly small strains cannot break even damaged glass.
     Avoid material/HP threshold work in this case. All other decisions
     still use the original exact comparisons, including equality. */
  if(strain<=wob_min_joint) return 0;
#endif
  return strain>joint_break_limit(w,i,j,m,mj);
}
/* once per frame: snap joints that stretched past their break strain, and detect when everything has stopped */
#ifndef MX_WOB_JOINT_MASK
#define MX_WOB_JOINT_MASK 1
#endif
static void wobble_check(MxWorld *w){
  real maxv = 0, maxo = 0;
  for(int n = 0; n < wob_nact; n++){
    int i = wob_act[n], m = w->grid[i];
    /* Neighbors can start moving during integration. Retain even cold
       cells until sleep, since the adaptive threshold can fall again. */
    wob_include(w,wob_cx[n],wob_cy[n]);
    real sv = rabs(w->ovx[i]) + rabs(w->ovy[i]), so = rabs(w->ox[i]) + rabs(w->oy[i]);
    if(sv > maxv) maxv = sv;
    if(so > maxo) maxo = so;
#if MX_WOB_JOINT_MASK
    /* wob_list already checked grid presence, boundaries and broken bits
       for every active voxel. No grid cells or links change during the
       intervening wobble substeps; only offsets/velocities do. Reuse the
       exact +X, then +Y pair order and avoid re-testing cold or broken
       joints. No new arrays or changed spring mathematics. */
    unsigned nb = wob_nb[n];
#define MX_CHECK_FORWARD(D, J) do { \
      const int j = (J), mj = w->grid[j]; \
      real s = rabs(w->ox[j] - w->ox[i]) + rabs(w->oy[j] - w->oy[i]); \
      if(joint_should_break(w,i,j,m,mj,s)){ \
        w->brk[i] |= (uint8_t)(1 << (D)); w->brk[j] |= (uint8_t)(1 << ((D) ^ 1)); \
        w->damage_revision++; dz_touch(w, i); dz_touch(w, j); \
        w->need_support = 1; \
        if(w->crack_ev < 4){ \
          w->crack_ev++; \
          ev(w, EV_CRACK, RI(wob_cx[n]) + R(0.5) + ((D) == 0 ? R(0.5) : 0), \
             RI(wob_cy[n]) + R(0.5) + ((D) == 2 ? R(0.5) : 0), m, s, 0); \
        } \
      } \
    } while(0)
    if(nb & 1u) MX_CHECK_FORWARD(0, i + 1);
    if(nb & 4u) MX_CHECK_FORWARD(2, i + MX_COLS);
#undef MX_CHECK_FORWARD
#else
    int x = wob_cx[n];
    for(int d = 0; d < 3; d += 2){                       /* each joint once: +x and +y */
      int j = d == 0 ? (x + 1 < MX_COLS ? i + 1 : -1) : i + MX_COLS;
      if(j < 0 || ((w->brk[i] >> d) & 1)) continue;
      int mj = w->grid[j];
      if(!mj) continue;
      real s = rabs(w->ox[j] - w->ox[i]) + rabs(w->oy[j] - w->oy[i]);
      if(joint_should_break(w,i,j,m,mj,s)){
        w->brk[i] |= (uint8_t)(1 << d); w->brk[j] |= (uint8_t)(1 << (d ^ 1));
        w->damage_revision++; dz_touch(w, i); dz_touch(w, j);
        w->need_support = 1;
        if(w->crack_ev < 4){ int y = i / MX_COLS; w->crack_ev++; ev(w, EV_CRACK, RI(x) + R(0.5) + (d == 0 ? R(0.5) : 0), RI(y) + R(0.5) + (d == 2 ? R(0.5) : 0), m, s, 0); }
      }
    }
#endif
  }
  if(maxv < R(0.6) && maxo < R(0.03)){
    if(++w->wob_quiet > 20){
      memset(w->ox, 0, sizeof w->ox); memset(w->oy, 0, sizeof w->oy);
      memset(w->ovx, 0, sizeof w->ovx); memset(w->ovy, 0, sizeof w->ovy);
      w->wob_on = 0; w->wob_quiet = 0; wob_reset_spans(w);
    }
  } else w->wob_quiet = 0;
}

/* ---- sand: no cohesion, so it falls straight down and slides off slopes steeper than 45 degrees ---- */
static void include_sand(MxWorld *w, int x, int y){
  if(x < w->sand_left[y]) w->sand_left[y] = (uint8_t)x;
  if(x >= w->sand_end[y]) w->sand_end[y] = (uint8_t)(x + 1);
}
static void sand_step_impl(MxWorld *w,int reference){
  const uint32_t pattern=(uint32_t)MX_SAND*0x01010101u;
  int moved = 0, par = w->sand_t & 1;
  /* Discover the authored sand on the first step. Destruction can only
     narrow these spans; falling and welded sand explicitly extend them. */
  if(!w->sand_indexed){
    memset(w->sand_left, 0, sizeof w->sand_left);
    memset(w->sand_end, MX_COLS, sizeof w->sand_end);
    w->sand_indexed=1;
  }
  for(int y = MX_ROWS - 2; y >= 0; y--){
    if(!w->sand_end[y]) continue;
    const int row=y*MX_COLS;
    const int end=w->sand_end[y];
    int first=MX_COLS, last=0;
    for(int x = w->sand_left[y]; x < end; x++){
      int i=row+x;
      if(w->grid[i] != MX_SAND){
        /* Only skip complete aligned groups within this row. Any sand
           byte forces the old scalar path, in the same movement order. */
        if(!reference && !(i&3) && x+3<end){
          uint32_t word;
          memcpy(&word,&w->grid[i],4);
          uint32_t diff=word^pattern;
          if(!((diff-0x01010101u)&~diff&0x80808080u)){x+=3;continue;}
        }
        continue;
      }
      int dst = -1;
      if(!w->grid[i + MX_COLS]) dst = i + MX_COLS;
      else for(int k = 0; k < 2 && dst < 0; k++){
        int dx=(k^par)?1:-1,nx=x+dx;
        if(nx>=0&&nx<MX_COLS&&!w->grid[i+dx]&&!w->grid[i+MX_COLS+dx])dst=i+MX_COLS+dx;
      }
      if(dst < 0){
        if(!last) first=x;
        last=x+1;
        continue;
      }
      w->grid[dst] = MX_SAND; w->hp[dst] = w->hp[i]; w->anch[dst] = 0;
      w->grid[i] = 0; w->hp[i] = 0; w->anch[i] = 0;
      wob_zero(w, i); wob_zero(w, dst); clear_links(w, i); clear_links(w, dst);
      /* The destination row has already taken its turn this step. */
      include_sand(w, dst - row - MX_COLS, y + 1);
      moved = 1;
    }
    w->sand_left[y]=(uint8_t)first;
    w->sand_end[y]=(uint8_t)last;
  }
  w->sand_on = moved;
  if(moved) w->need_support = 1;
}
static void sand_step(MxWorld *w){ sand_step_impl(w,0); }

/* TNT knocked loose by collapsing walls remains live. Motion alone never
   lights it. Medium collisions have a deterministic 1-in-4 chance; soft
   rubber/sand cushions attenuate the hit. A violent hit always lights it.
   A fuse is a byte already present in each cell's C alignment padding. */
#define TNT_FUSE_TICKS 24
static void arm_moving_tnt(MxWorld *w,MxChunk *ch,MxCell *a,int ticks){
  if(a->dead || a->m!=MX_TNT)return;
  if(!a->fuse){
    if(!ch->tnt_fused)ev(w,EV_TNT_FUSE,a->wx,a->wy,0,0,0);
    a->fuse=(uint8_t)ticks;
    ch->tnt_fused=1;
  }else if(a->fuse>ticks)a->fuse=(uint8_t)ticks;
}
/* Exact TNT voxel hitboxes, NOT approximate body-centre hitboxes. A blast
   next to one end of a long fallen wall can light TNT there even when the
   chunk's centre is far away. Distant TNT in the same large chunk stays safe. */
static void blast_moving_tnt(MxWorld *w,real x,real y){
  const real reach=R(7.5),reach2=rmul(reach,reach);
  for(int c=0;c<MX_MAX_CHUNKS;c++){
    MxChunk *ch=&w->chunks[c];
    if(!ch->active||!ch->has_tnt)continue;
    if(rabs(ch->x-x)>ch->rad+reach||rabs(ch->y-y)>ch->rad+reach)continue;
    for(int k=0;k<ch->count;k++){
      MxCell *a=&ch->cells[k];
      if(a->dead||a->m!=MX_TNT)continue;
      real dx=a->wx-x,dy=a->wy-y;
      if(rabs(dx)>=reach||rabs(dy)>=reach)continue;
      if(rmul(dx,dx)+rmul(dy,dy)<reach2)arm_moving_tnt(w,ch,a,8);
    }
  }
}
/* Once per GAME frame, never once per physics substep. Inactive chunks and
   TNT-free chunks are skipped, so normal stages incur no cell scan. */
#ifdef MX_TNT_SCAN_PROFILE
static unsigned tnt_scan_cells;
#endif
static void update_moving_tnt(MxWorld *w){
  /* Keep the HUD honest at almost zero cost: reuse the same per-charge
     loop that already decrements every fuse once per frame. */
  w->tnt_live=0;w->tnt_soonest=0;
  for(int c=0;c<MX_MAX_CHUNKS;c++){
    MxChunk *ch=&w->chunks[c];
    if(!ch->active||!ch->has_tnt)continue;
    if(ch->tnt_hit>=0 && ch->tnt_hit<ch->count && ch->tnt_impact>=RI(28)){
      /* A burning charge does not protect a DIFFERENT TNT voxel in the same
         rubble body. Assess the impacted cell, not the chunk-wide fuse bit.
         An already armed voxel cannot misleadingly report a safe landing. */
      MxCell *a=&ch->cells[ch->tnt_hit];
      if(!a->dead&&a->m==MX_TNT&&!a->fuse){
        /* Frame/stage/slot hash, not renderer random: stable replays and
           identical DS hardware-vs-software fixed-point decisions. */
        int tick=rfloor(rmul(w->time,RI(8)));
        int light=ch->tnt_impact>=RI(55) || ((w->level*13+c*7+tick)&3)==0;
        if(light)arm_moving_tnt(w,ch,a,TNT_FUSE_TICKS);
        else if(!ch->tnt_warned){ev(w,EV_TNT_SAFE,a->wx,a->wy,0,0,0);ch->tnt_warned=1;}
      }
    }
    /* Most detached charges are safely unarmed. Their fuse state cannot
       change without arm_moving_tnt or a marked charge death, so avoid a
       whole rubble-body walk until one of those events happens. Keep the
       impact assessment above: a new hit must still ignite this frame. */
#ifndef MX_REFERENCE_IDLE_TNT_SCAN
    if(!ch->tnt_fused&&!ch->tnt_dirty){
      ch->tnt_impact=0;ch->tnt_hit=-1;continue;
    }
#endif
    int still_fused=0,any_tnt=0;
    for(int k=0;k<ch->count;k++){
#ifdef MX_TNT_SCAN_PROFILE
      ++tnt_scan_cells;
#endif
      MxCell *a=&ch->cells[k];
      if(a->dead||a->m!=MX_TNT)continue;
      if(a->fuse){
        a->fuse--;
        if(!a->fuse)destroy_moving_tnt(w,ch,a);
        else {
          still_fused=1;
          w->tnt_live++;
          if(!w->tnt_soonest||a->fuse<w->tnt_soonest)
            w->tnt_soonest=a->fuse;
        }
      }
      if(!a->dead)any_tnt=1;
    }
    /* Retire a rubble chunk's TNT flag when its last charge dies:
       no further per-frame cell scans for exhausted bodies. */
    ch->has_tnt=(uint8_t)any_tnt;
    ch->tnt_fused=(uint8_t)still_fused;
    ch->tnt_dirty=0;
    ch->tnt_impact=0;ch->tnt_hit=-1;
  }
}
static void process_expl(MxWorld *w){
  int n = 0;
  while(w->nexpl > 0 && n++ < 80){
    int x = w->expl[0][0], y = w->expl[0][1];
    for(int k = 1; k < w->nexpl; k++){ w->expl[k-1][0] = w->expl[k][0]; w->expl[k-1][1] = w->expl[k][1]; }
    w->nexpl--;
    real px = RI(x) + R(0.5), py = RI(y) + R(0.5);
    blast(w, x, y, 7, R(95));
    blast_moving_tnt(w,px,py);
    shockwave(w, px, py, RI(7), R(650));
    wob_blast(w, x, y, 14, R(26));
    w->shake = R(9); w->slow = R(0.35); w->freeze = 3; w->flash = R(0.35);
    ev(w, EV_BOOM, px, py, 0, 0, 0);
  }
}

/* ---- structural integrity: overhang-limited support, unsupported -> rigid chunk ---- */
static inline void recompute_frame(MxChunk *ch,int shift,real lx,real ly){
  real M=0,max_r2=0;
#ifdef MX_FIXED
  int64_t I=0; /* long, heavy floors can exceed 20.12 before the clamp */
#else
  real I=0;
#endif
  ch->has_tnt=ch->tnt_fused=ch->tnt_dirty=0;
  for(int i = 0; i < ch->count; i++){
    MxCell *a = &ch->cells[i];
    if(a->m==MX_TNT&&!a->dead){ch->has_tnt=1;if(a->fuse)ch->tnt_fused=1;}
    real d = MATS[a->m].d;
    M += d;
    if(shift){a->lx-=lx;a->ly-=ly;}
    const real r2=rmul(a->lx,a->lx)+rmul(a->ly,a->ly);
    if(shift&&r2>max_r2)max_r2=r2;
    I+=rmul(d,r2+R(.17));
  }
  if(shift)ch->rad=rsqrt(max_r2)+RI(1);
  if(M < R(0.2)) M = R(0.2);
  if(I < R(1)) I = R(1);
#ifdef MX_FIXED
  if(I > R(400000)) I = R(400000);   /* keep 20.12 headroom for heavy chunks */
#endif
  ch->m=M;ch->I=(real)I;
}
static void recompute(MxChunk *ch){recompute_frame(ch,0,0,0);}

/* Breaking off a wall changes the pivot. Basing future impulses on the
   old centre made the surviving tower balance on vanished masonry.
   Transform the same displacement into world coordinates for velocity
   and sleep history. Cached live contacts stay exactly where they were. */
static void rebalance_chunk(MxChunk *ch){
  real mass=0,mx=0,my=0;
  for(int i=0;i<ch->count;i++){
    MxCell *a=&ch->cells[i];
    const real d=MATS[a->m].d;
    a->edge=1; /* an interior surface may now be exposed */
    mass+=d;mx+=rmul(d,a->lx);my+=rmul(d,a->ly);
  }
  const real lx=ch->count==1?ch->cells[0].lx:rdiv(mx,mass);
  const real ly=ch->count==1?ch->cells[0].ly:rdiv(my,mass);
  const real dx=rmul(ch->cs,lx)-rmul(ch->sn,ly);
  const real dy=rmul(ch->sn,lx)+rmul(ch->cs,ly);
  ch->x+=dx;ch->y+=dy;
  ch->vx-=rmul(ch->w,dy);ch->vy+=rmul(ch->w,dx);
  ch->px+=dx;ch->py+=dy;
  if(ch->wt>0){ch->rx+=dx;ch->ry+=dy;}
  recompute_frame(ch,1,lx,ly);
}

static void settle(MxWorld *w, MxChunk *ch, int keep_upright);
static MxChunk *chunk_slot(MxWorld *w){
  for(int c = 0; c < MX_MAX_CHUNKS; c++) if(!w->chunks[c].active) return &w->chunks[c];
  if(!w->collapse) return 0;
  /* every body is in use: weld the smallest sleeper (the one farthest from the action if two tie) back into the walls and reuse its slot */
  MxChunk *v = 0; real vd = 0;
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    MxChunk *ch = &w->chunks[c];
    if(!ch->rest) continue;
    real dx = ch->x - w->act_x, dy = ch->y - w->act_y, d = rmul(dx, dx) + rmul(dy, dy);
    if(!v || ch->count < v->count || (ch->count == v->count && d > vd)){ v = ch; vd = d; }
  }
  if(!v) return 0;
  settle(w, v, 0);
  return v;
}

/* Four-bit border mask in the existing right, left, down, up order.
 * Linear neighbor offsets avoid reconstructing row*width per edge. */
/* The linear index already identifies the two horizontal boundaries.
   Avoid row division for every flood-queue entry and every oversized
   component cell that will not fit in the current 512-cell slab. */
static inline unsigned support_border(int i,int x){
#ifdef MX_REFERENCE_SUPPORT_BOUNDS
  int y=i/MX_COLS;
  return (x==MX_COLS-1?1u:0u)|(x==0?2u:0u)|(y==MX_ROWS-1?4u:0u)|(y==0?8u:0u);
#else
  return (x==MX_COLS-1?1u:0u)|(x==0?2u:0u)|(i>=(MX_ROWS-1)*MX_COLS?4u:0u)|(i<MX_COLS?8u:0u);
#endif
}
/* Byte-order-independent, conservative candidate test. A word can
   contain an unsupported cell only if some height byte is 255 and the
   occupancy word is nonzero. The byte scan still verifies the same lane,
   material, and visited bits before allocating a falling component. */
static inline int support_word_candidate(uint32_t occupied,uint32_t heights){
  uint32_t h=~heights;
  return occupied && ((h-0x01010101u)&~h&0x80808080u);
}
static MX_HOT void support_pass(MxWorld *w){
  w->need_support = 0;
  w->retry_cd = 0;
  memset(w->hb, 255, sizeof w->hb);
  static const int OFF[4] = {1,-1,MX_COLS,-MX_COLS};
#if defined(MX_REFERENCE_SUPPORT_FLOOD) || defined(MX_REFERENCE_SUPPORT_BOUNDS)
  unsigned head = 0, tail = 0;
  const unsigned QM = 8191;
  for(int x = 0; x < MX_COLS; x++){
    int i = IDX(x, MX_ROWS - 1);
    if(w->grid[i]){ w->hb[i] = 0; w->queue[tail++ & QM] = (uint16_t)i; }
  }
  while(head != tail){
    int i = w->queue[head++ & QM], x = i % MX_COLS, h = w->hb[i];
    const unsigned blocked=support_border(i,x)|w->brk[i];
    for(int d = 0; d < 4; d++){
      if(blocked&(1u<<d))continue;
      int j=i+OFF[d],m=w->grid[j];
      if(!m)continue;
      int nh=d==3?0:h+1;
      if(nh < w->hb[j] && nh <= MATS[m].lim + (w->anch[j] ? 8 : 0) && tail - head < QM){
        w->hb[j] = (uint8_t)nh; w->queue[tail++ & QM] = (uint16_t)j;
      }
    }
  }
#else
  /* Preserve the FIFO and exact relaxation order. A compact material
     limit table replaces the large material-structure stride. */
  uint8_t limits[MX_NMAT];
  for(int m=0;m<MX_NMAT;m++)limits[m]=(uint8_t)MATS[m].lim;
  mx_support_flood(w->hb,w->grid,w->anch,w->brk,w->queue,limits,MX_COLS,MX_ROWS);
#endif
  memset(w->vis, 0, sizeof w->vis);
  for(int i = 0; i < MX_ROWS * MX_COLS; i++){
#ifndef MX_REFERENCE_SUPPORT_SCAN
    if(!(i&3) && i+3<MX_ROWS*MX_COLS){
      uint32_t occupied,heights;
      memcpy(&occupied,&w->grid[i],4);
      if(!occupied){i+=3;continue;}
      memcpy(&heights,&w->hb[i],4);
      if(!support_word_candidate(occupied,heights)){i+=3;continue;}
    }
#endif
    if(!w->grid[i] || w->grid[i] == MX_SAND || w->hb[i] != 255 || w->vis[i]) continue;
    MxChunk *ch = chunk_slot(w);
    /* All remaining islands need a slot too. Wait for cleanup or the
       normal timeout instead of flooding components we cannot detach. */
    if(!ch){ w->need_support = 0; w->retry_cd = 20; return; }
    int sp = 0, n = 0, oversized = 0;
    w->stack[sp++] = (uint16_t)i; w->vis[i] = 1;
    while(sp){
      int a = w->stack[--sp], x = a % MX_COLS;
      /* Detach the first contiguous 512 voxels; let the rest fall on
         later support passes instead of leaving a giant wall hanging. */
      if(n < MX_CHUNK_CELLS){
        MxCell *c = &ch->cells[n++];
        c->lx = RI(x); c->ly = RI(a/MX_COLS); c->m = w->grid[a]; c->h = w->hp[a]; c->dead = 0;
      } else oversized = 1;
      const unsigned blocked=support_border(a,x)|w->brk[a];
      for(int d = 0; d < 4; d++){
        if(blocked&(1u<<d))continue;
        int j=a+OFF[d];
        if(w->grid[j] && w->grid[j]!=MX_SAND && w->hb[j]==255 && !w->vis[j]){w->vis[j]=1;w->stack[sp++]=(uint16_t)j;}
      }
    }
    if(oversized) w->need_support = 1;  /* unsupported remainder falls next pass */
    /* The existing visited byte already marks the whole disconnected
       region as 1. Temporarily mark the selected <=512 cells as 2 so the
       cut can be recognized without a new bitmap or all-edge slowdown. */
    if(oversized) for(int k = 0; k < n; k++){
      MxCell *c = &ch->cells[k];
      w->vis[IDX(rfloor(c->lx),rfloor(c->ly))] = 2;
    }
    /* mark boundary voxels while the component is still in the grid */
    for(int k = 0; k < n; k++){
      MxCell *c = &ch->cells[k];
      int gx=rfloor(c->lx),gy=rfloor(c->ly),gi=IDX(gx,gy);
      int e=support_border(gi,gx)!=0;
      for(int d=0;d<4&&!e;d++){
        int j=gi+OFF[d];
        if(!w->grid[j]||w->hb[j]!=255||(oversized&&w->vis[j]!=2))e=1;
      }
#ifdef MX_NO_EDGE
      e = 1;
#endif
      c->edge = (uint8_t)e;
    }
    /* detach: centre of mass, local coords */
    real M = 0, cx = 0, cy = 0, mvx = 0, mvy = 0;
    for(int k = 0; k < n; k++){
      MxCell *c = &ch->cells[k];
      int gi = IDX(rfloor(c->lx), rfloor(c->ly));
      c->fuse=0; /* detaching TNT is safe; it does not ignite on movement */
      c->lx += w->ox[gi]; c->ly += w->oy[gi];            /* leave from where the wobble has it right now ... */
      c->wx = w->ovx[gi]; c->wy = w->ovy[gi];            /* ... remembering its velocity (temporarily in wx/wy) */
      real d = MATS[c->m].d, px = c->lx + R(0.5), py = c->ly + R(0.5);
      M += d; cx += rmul(d, px); cy += rmul(d, py); mvx += rmul(d, c->wx); mvy += rmul(d, c->wy);
      w->grid[gi] = 0; w->hp[gi] = 0; w->anch[gi] = 0; paper_hit(w, gi % MX_COLS, gi / MX_COLS); w->paper_dirty=1;
      wob_zero(w, gi); clear_links(w, gi);
    }
    cx = rdiv(cx, M); cy = rdiv(cy, M);
    real rad2=0,cvx=rdiv(mvx,M),cvy=rdiv(mvy,M);
#ifdef MX_FIXED
    int64_t tq=0,ti=0;
#else
    real tq=0,ti=0;
#endif
    for(int k = 0; k < n; k++){
      MxCell *c = &ch->cells[k];
      real d = MATS[c->m].d, rx = c->lx + R(0.5) - cx, ry = c->ly + R(0.5) - cy;
      const real r2=rmul(rx,rx)+rmul(ry,ry);
      tq+=rmul(d,rmul(rx,c->wy-cvy)-rmul(ry,c->wx-cvx));ti+=rmul(d,r2);
      c->lx = rx; c->ly = ry; c->wx = c->lx + cx; c->wy = c->ly + cy;
      if(r2 > rad2) rad2 = r2;
    }
    ch->rest = 0; ch->restT = 0;
    ch->active = 1; ch->count = n; ch->x = cx; ch->y = cy; ch->ang = 0;
    ch->vx = rclamp(cvx, -WOB_VMAX, WOB_VMAX); ch->vy = rclamp(cvy, -WOB_VMAX, WOB_VMAX);
#ifdef MX_FIXED
    /* Keep the ratio on long steel spans whose inertia exceeds 20.12. */
    while(ti>INT32_MAX||tq>INT32_MAX||tq<INT32_MIN){ti/=2;tq/=2;}
#endif
    ch->w = ti > R(1) ? rclamp(rdiv((real)tq,(real)ti), -RI(6), RI(6)) : 0;
    ch->sleep = ch->age = ch->hitCd = ch->wt = 0; ch->rad = rsqrt(rad2) + R(1); ch->cs = RI(1); ch->sn = 0;
    ch->px = cx; ch->py = cy; ch->pa = 0;
    ch->tnt_hit=-1;
    recompute(ch);
  }
}

/* ---- rigid-body chunks ---- */
static void impact_damage(MxWorld *w, MxChunk *ch, MxCell *a, int ci, int cj, real vn){
  real dmg = rmul(vn, R(0.56)) - (a->m == MX_GLASS ? R(4) : R(11.2));
  if(INB(ci, cj) && w->grid[IDX(ci, cj)]) damage_cell(w, ci, cj, rmul(dmg, R(0.9)));
  real fracture=rmul(rmul(dmg,R(0.6)),MATS[a->m].brit);
  /* Rubber and sand can absorb a falling charge's blow; extremely violent
     hits still break it. All non-TNT material damage is unchanged. */
  if(a->m==MX_TNT && INB(ci,cj) &&
     (w->grid[IDX(ci,cj)]==MX_RUBBER||w->grid[IDX(ci,cj)]==MX_SAND))
    fracture=rmul(fracture,R(0.22));
  a->h-=fracture;
  if(a->h<=0){
    if(a->m==MX_TNT)destroy_moving_tnt(w,ch,a);
    else {a->dead=1;ev(w,EV_CELL,a->wx,a->wy,a->m,0,0);}
  }
  real s = rdiv(rmul(vn, ch->m), RI(375));
  ev(w, EV_THUD, a->wx, a->wy, 0, s > RI(1) ? RI(1) : s, 0);
  real sh = rdiv(rmul(vn, ch->m), RI(625));
  if(sh > R(6)) sh = R(6);
  if(sh > w->shake) w->shake = sh;
}

/* Contact-only arithmetic: the fixed-point divider need not execute
   for a zero numerator (including axis-aligned wall impulses).
   Keep float signed-zero behavior and preserve every nonzero division. */
#ifdef MX_CONTACT_COST_PROFILE
static unsigned contact_divisions;
#endif
static inline real contact_div(real n,real d){
#if defined(MX_FIXED) && !defined(MX_REFERENCE_CONTACT_COST)
  if(!n)return 0;
#endif
#ifdef MX_CONTACT_COST_PROFILE
  contact_divisions++;
#endif
  return rdiv(n,d);
}
#ifndef MX_PAIR_CACHE_MULTI
#define MX_PAIR_CACHE_MULTI 1
#endif
#if defined(MX_FIXED) && MX_PAIR_CACHE_MULTI && !defined(MX_REFERENCE_CONTACT_COST) && !defined(MX_REFERENCE_PAIR_RATIO)
#define MX_PAIR_RATIO_DIV contact_div
#include "mx_pair_ratio.h"
#undef MX_PAIR_RATIO_DIV
#define MX_USE_TAGGED_RATIO_CACHE 1
#else
#define MX_USE_TAGGED_RATIO_CACHE 0
#endif
/* Mass is constant during step_chunks: damage marks dead voxels, and
   clean_chunks recomputes mass only after the solver. Cache the EXACT
   rounded reciprocal used in denominators, never replace division of
   impulse numerators by multiplication (that changes fixed rounding). */
static inline real contact_inv_mass(const MxChunk *ch,real *value,uint8_t *ready){
#ifdef MX_REFERENCE_CONTACT_COST
  (void)value;(void)ready;
  return contact_div(RI(1),ch->m);
#else
  if(!*ready){*value=contact_div(RI(1),ch->m);*ready=1;}
  return *value;
#endif
}
static MX_HOT void resolve_static(MxWorld *w, MxChunk *ch, MxCell *a, real nx, real ny, real pen, int ci, int cj,real *inv_mass,uint8_t *mass_ready){
  real rx = a->wx - ch->x, ry = a->wy - ch->y;
  real vpx = ch->vx - rmul(ch->w, ry), vpy = ch->vy + rmul(ch->w, rx);
  real vn = rmul(vpx, nx) + rmul(vpy, ny);
  if(vn < 0){
    real rn = rmul(rx, ny) - rmul(ry, nx);
    real den = contact_inv_mass(ch,inv_mass,mass_ready) + contact_div(rmul(rn, rn), ch->I);
    if(a->m==MX_TNT){
      real force=-vn;
      if(INB(ci,cj) &&
         (w->grid[IDX(ci,cj)]==MX_RUBBER||w->grid[IDX(ci,cj)]==MX_SAND))
        force=rmul(force,R(0.3));
      if(force>ch->tnt_impact){ch->tnt_impact=force;ch->tnt_hit=(int16_t)(a-ch->cells);}
    }
    const MatProp *mp = &MATS[a->m];
    real e = (-vn > (a->m == MX_RUBBER ? R(3) : R(16.25))) ? mp->rest : 0;
    real j = contact_div(rmul(-vn, RI(1) + e), den);
    ch->vx += contact_div(rmul(j, nx), ch->m); ch->vy += contact_div(rmul(j, ny), ch->m); ch->w += contact_div(rmul(rn, j), ch->I);
    real tx = -ny, ty = nx;
    real vt = rmul(ch->vx - rmul(ch->w, ry), tx) + rmul(ch->vy + rmul(ch->w, rx), ty);
    real rt = rmul(rx, ty) - rmul(ry, tx);
    real jt = contact_div(-vt, contact_inv_mass(ch,inv_mass,mass_ready) + contact_div(rmul(rt, rt), ch->I));
    real mx_ = rmul(mp->fric, j);
    jt = rclamp(jt, -mx_, mx_);
    ch->vx += contact_div(rmul(jt, tx), ch->m); ch->vy += contact_div(rmul(jt, ty), ch->m); ch->w += contact_div(rmul(rt, jt), ch->I);
    if(-vn > (a->m == MX_GLASS ? R(9) : R(21.25))) impact_damage(w, ch, a, ci, cj, -vn);
    if(-vn > R(7)){                                          /* the thing that got hit wobbles */
      real kf = rclamp(contact_div(ch->m, RI(200)), R(0.03), R(0.4));
      wob_strike(w, ci, cj, 2, rmul(nx, rmul(vn, kf)), rmul(ny, rmul(vn, kf)));
    }
  }
  ch->cx += rmul(nx, pen); ch->cy += rmul(ny, pen); ch->cn++;
}

/* Fixed point only: upright chunks are common immediately after a
   structure detaches, and the exact identity needs no multiplication.
   Float keeps its original operation order (including signed zeros). */
static inline void chunk_cell_world(real x,real y,real cs,real sn,real lx,real ly,real *wx,real *wy){
#if defined(MX_FIXED) && !defined(MX_REFERENCE_RUBBLE_MATH)
  if(cs==RI(1)&&sn==0){*wx=x+lx;*wy=y+ly;return;}
#endif
  *wx=x+rmul(cs,lx)-rmul(sn,ly);
  *wy=y+rmul(sn,lx)+rmul(cs,ly);
}
/* Exactly zero or unit-denominator fixed-point divisions do not need
   to issue an ARM9 hardware divider operation. Preserve general cases. */
static inline real rubble_normal_component(real n,real d){
#if defined(MX_FIXED) && !defined(MX_REFERENCE_RUBBLE_MATH)
  if(!n)return 0;
  if(d==RI(1))return n;
#endif
  return rdiv(n,d);
}
/* Common small contact groups use the identical truncated 20.12
   quotient: (R(.9)*4096)/(contacts*4096) == R(.9)/contacts. */
static inline real rubble_correction_scale(int contacts){
#if defined(MX_FIXED) && !defined(MX_REFERENCE_RUBBLE_MATH)
  static const uint16_t scale[16]={R(0.9)/1,R(0.9)/2,R(0.9)/3,R(0.9)/4,
    R(0.9)/5,R(0.9)/6,R(0.9)/7,R(0.9)/8,
    R(0.9)/9,R(0.9)/10,R(0.9)/11,R(0.9)/12,
    R(0.9)/13,R(0.9)/14,R(0.9)/15,R(0.9)/16};
  if(contacts>0&&contacts<=16)return scale[contacts-1];
#endif
  return rdiv(R(0.9),RI(contacts));
}

/* Clip standing-grid candidates once per row. Below the map, the
   original solid_cell treats the ground as infinite in both directions;
   above it, all candidates are empty. Preserve ascending contact order
   and read each surviving grid cell live, since impacts can destroy it. */
static inline int rubble_static_span(int j,int *lo,int *hi){
  if(j<0)return 0;
  if(j<MX_ROWS){
    if(*lo<0)*lo=0;
    if(*hi>=MX_COLS)*hi=MX_COLS-1;
  }
  return *lo<=*hi;
}

static MX_HOT void step_chunks(MxWorld *w, real dt){
  int bodies=0;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
  /* Snapshot active slots in their original order. Contacts may wake a
     sleeper or mark a cell dead, but do not create/remove chunks inside
     this substep. Avoid three repeated walks of sparse 16/48-slot pools. */
  uint8_t active_slots[MX_MAX_CHUNKS];
  int has_sleepers=0;
  for(int c=0;c<MX_MAX_CHUNKS;++c)
    if(w->chunks[c].active){active_slots[bodies++]=(uint8_t)c;has_sleepers|=!!w->chunks[c].rest;}
  const int end=bodies;
#define MX_STEP_CHUNK(SLOT) ((int)active_slots[(SLOT)])
#else
  for(int c=0;c<MX_MAX_CHUNKS;++c)
    if(w->chunks[c].active && ++bodies==2)break;
  const int end=MX_MAX_CHUNKS;
#define MX_STEP_CHUNK(SLOT) (SLOT)
#endif
  if(!bodies)return;
  /* Per-substep, bounded scratch: 80 bytes at the 16-body DS limit.
     Reinitialized every call so compaction/settling cannot stale it. */
  real inv_mass[MX_MAX_CHUNKS];
  uint8_t mass_ready[MX_MAX_CHUNKS]={0};
#ifdef MX_REFERENCE_CHUNK_HASH
  const int pair_contacts=1;
#else
  const int pair_contacts=bodies>1;
#endif
  if(w->bh_hi >= w->bh_lo) memset(&w->bhead[w->bh_lo * (MX_COLS + 4)], 0xff, (size_t)(w->bh_hi - w->bh_lo + 1) * (MX_COLS + 4) * sizeof w->bhead[0]);
  int blo = MX_ROWS + 4, bhi = -1;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
  int bleft=MX_COLS+4,bright=-1;
#endif
  for(int slot=0;slot<end;++slot){
    const int c=MX_STEP_CHUNK(slot);
    MxChunk *ch = &w->chunks[c];
    if(!ch->active) continue;
    if(!ch->rest){
      ch->vy += rmul(GRAV, dt);
      ch->vx = rmul(ch->vx, R(0.9995)); ch->w = rmul(ch->w, R(0.998));
      ch->x += rmul(ch->vx, dt); ch->y += rmul(ch->vy, dt); ch->ang += rmul(ch->w, dt);
#if defined(MX_FIXED) && !defined(MX_REFERENCE_BUCKET_BOUNDS)
      /* Fixed-point sine and cosine use the same 1024-entry table.
         Derive both from one exact angle index, rather than twice. */
      const int ai=angidx(ch->ang);
      ch->cs=sintab[(ai+256)&1023];ch->sn=sintab[ai];
#else
      mx_sincos(ch->ang,&ch->sn,&ch->cs);
#endif
    }
    ch->cx = ch->cy = 0; ch->cn = 0;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
    /* An isolated sleeper needs neither transforms nor a contact hash.
       Keep its age and the zero correction accumulator below. */
    if(ch->rest && !pair_contacts)continue;
#endif
    for(int i = 0; i < ch->count; i++){
      MxCell *a = &ch->cells[i];
      if(a->dead) continue;
      if(!ch->rest){
        chunk_cell_world(ch->x,ch->y,ch->cs,ch->sn,a->lx,a->ly,&a->wx,&a->wy);
      }
      if(!a->edge||!pair_contacts)continue;
      int gx = rfloor(a->wx) + 2, gy = rfloor(a->wy) + 2;
      if(gx < 0) gx = 0;
      if(gx > MX_COLS + 3) gx = MX_COLS + 3;
      if(gy < 0) gy = 0;
      if(gy > MX_ROWS + 3) gy = MX_ROWS + 3;
      int b = gy * (MX_COLS + 4) + gx, id = c * MX_CHUNK_CELLS + i;
      if(gy < blo) blo = gy;
      if(gy > bhi) bhi = gy;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
      if(gx<bleft)bleft=gx;
      if(gx>bright)bright=gx;
#endif
      w->bnext[id] = w->bhead[b]; w->bhead[b] = (int16_t)id;
    }
  }
  w->bh_lo = blo; w->bh_hi = bhi;
  for(int slot=0;slot<end;++slot){
    const int c=MX_STEP_CHUNK(slot);
    MxChunk *ch = &w->chunks[c];
    if(!ch->active || ch->rest) continue;      /* sleepers do no work of their own: moving bodies test against them through the buckets */
#ifndef MX_REFERENCE_BUCKET_BOUNDS
    const int owner_first=c*MX_CHUNK_CELLS,owner_end=owner_first+MX_CHUNK_CELLS;
#endif
#if !defined(MX_REFERENCE_CONTACT_COST) && !defined(MX_REFERENCE_PAIR_RATIO)
    /* A body's mass is constant until clean_chunks, outside this substep.
       Adjacent cells frequently contact the same partner: reuse the exact
       rounded fractions, never replace the original multiply/divide order. */
#if MX_USE_TAGGED_RATIO_CACHE
    MxPairRatioCache ratio_cache={0};
#else
    int ratio_partner=-1;
    real ratio_a=0,ratio_b=0;
#endif
#endif
    for(int i = 0; i < ch->count; i++){
      MxCell *a = &ch->cells[i];
      if(a->dead || !a->edge) continue;
      w->stat_cells++;
      int gx = rfloor(a->wx), gy = rfloor(a->wy);
      /* Cleanup follows all substeps. Keep the fatal contact's response,
       * but stop this cell's scan as soon as that response shatters it. */
      #ifdef MX_REFERENCE_STATIC_CONTACTS
      const int left=gx-1,right=gx+1,top=gy-1,bottom=gy+1;
#else
      const real fx=a->wx-RI(gx),fy=a->wy-RI(gy);
      const int left=gx-(fx<RC),right=gx+(RI(1)-fx<RC);
      const int top=gy-(fy<RC),bottom=gy+(RI(1)-fy<RC);
#endif
#if defined(MX_FIXED) && !defined(MX_REFERENCE_CONTACT_GEOMETRY)
      /* Static impulses update velocity/health, not the cell's position.
         Derive exact nearest-point offsets from its 20.12 fractions. */
      const real cf_x=a->wx-RI(gx),cf_y=a->wy-RI(gy);
#endif
      for(int j=top;j<=bottom&&!a->dead;j++){
        int k0=left,k1=right;
#ifndef MX_REFERENCE_STATIC_ROW_SCAN
        if(!rubble_static_span(j,&k0,&k1))continue;
        const uint8_t *row=j<MX_ROWS?&w->grid[j*MX_COLS]:0;
#endif
#if defined(MX_FIXED) && !defined(MX_REFERENCE_CONTACT_GEOMETRY)
        const real row_dy=mx_contact_axis_delta(cf_y,j-gy);
        const real row_dy2=rmul(row_dy,row_dy);
#endif
        for(int k=k0;k<=k1&&!a->dead;k++){
#ifdef MX_REFERENCE_STATIC_ROW_SCAN
        if(!solid_cell(w,k,j))continue;
#else
        if(row&&!row[k])continue;
#endif
#if defined(MX_FIXED) && !defined(MX_REFERENCE_CONTACT_GEOMETRY)
        real dx=mx_contact_axis_delta(cf_x,k-gx),dy=row_dy;
        real d2=rmul(dx,dx)+row_dy2;
#else
        real qx = rclamp(a->wx, RI(k), RI(k + 1)), qy = rclamp(a->wy, RI(j), RI(j + 1));
        real dx = a->wx - qx, dy = a->wy - qy, d2 = rmul(dx, dx) + rmul(dy, dy);
#endif
        if(d2 >= rmul(RC, RC)) continue;
        real nx, ny, pen;
        if(d2 > R(0.0005)){
          real d = rsqrt(d2); nx = rubble_normal_component(dx,d); ny = rubble_normal_component(dy,d); pen = RC - d;
        } else {
          real l = a->wx - RI(k), r = RI(k + 1) - a->wx, t = a->wy - RI(j), b = RI(j + 1) - a->wy, mn = l;
          if(r < mn) mn = r;
          if(t < mn) mn = t;
          if(b < mn) mn = b;
          if(mn == t){ nx = 0; ny = -RI(1); pen = t + RC; }
          else if(mn == l){ nx = -RI(1); ny = 0; pen = l + RC; }
          else if(mn == r){ nx = RI(1); ny = 0; pen = r + RC; }
          else { nx = 0; ny = RI(1); pen = b + RC; }
        }
        if(pen > RI(4)) pen = RI(4);
        resolve_static(w,ch,a,nx,ny,pen,k,j,&inv_mass[c],&mass_ready[c]);
        }
      }
      if(a->dead||!pair_contacts)continue;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
      /* Moving pairs are accepted only from the lower slot. With no
         sleepers at entry, the highest occupied slot has no valid
         outgoing pair: sleepers can wake here, but cannot be created
         until clean_chunks after all substeps. Static contacts are
         already resolved above; retain the body's hash entries. */
      if(!has_sleepers && slot==end-1)continue;
#endif
      /* chunk vs chunk: circle-circle through the spatial buckets */
      int bx0 = gx + 1, by0 = gy + 1;
      int bx1=bx0+2,by1=by0+2;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
      /* The current hash occupies only this rectangle. Clip each
         search to it, retaining original row/column/contact order. */
      if(bx0<bleft)bx0=bleft;
      if(bx1>bright)bx1=bright;
      if(by0<w->bh_lo)by0=w->bh_lo;
      if(by1>w->bh_hi)by1=w->bh_hi;
#endif
      for(int by = by0; by <= by1 && !a->dead; by++) for(int bx = bx0; bx <= bx1 && !a->dead; bx++){
#ifdef MX_REFERENCE_BUCKET_BOUNDS
        if(bx < 0 || bx > MX_COLS + 3 || by < 0 || by > MX_ROWS + 3) continue;
#endif
        for(int id = w->bhead[by * (MX_COLS + 4) + bx]; id >= 0 && !a->dead; id = w->bnext[id]){
#ifndef MX_REFERENCE_BUCKET_BOUNDS
          /* Own cells occupy a contiguous ID interval; skip them
             before decoding the candidate owner and cell index. */
          if(id>=owner_first && id<owner_end)continue;
#endif
          int oc = id / MX_CHUNK_CELLS;
#ifdef MX_REFERENCE_BUCKET_BOUNDS
          if(oc == c) continue;
#endif
          MxChunk *och = &w->chunks[oc];
          if(oc < c && !och->rest) continue;     /* moving pairs are tested once (from the lower index); a sleeper is tested from whichever moving body reaches it */
          MxCell *o = &och->cells[id % MX_CHUNK_CELLS];
          if(o->dead) continue;
          real dx = a->wx - o->wx, dy = a->wy - o->wy;
          if(rabs(dx)>=RI(1)||rabs(dy)>=RI(1))continue;
          real d2=rmul(dx,dx)+rmul(dy,dy);
          if(d2 >= RI(1) || d2 < R(0.0005)) continue;
          real d = rsqrt(d2), nx = rubble_normal_component(dx,d), ny = rubble_normal_component(dy,d), pen = RI(1) - d;
          real rax = a->wx - ch->x, ray = a->wy - ch->y, rbx = o->wx - och->x, rby = o->wy - och->y;
          real vax = ch->vx - rmul(ch->w, ray), vay = ch->vy + rmul(ch->w, rax);
          real vbx = och->vx - rmul(och->w, rby), vby = och->vy + rmul(och->w, rbx);
          real vn = rmul(vax - vbx, nx) + rmul(vay - vby, ny);
          if(vn < 0){
            real rna = rmul(rax, ny) - rmul(ray, nx), rnb = rmul(rbx, ny) - rmul(rby, nx);
            real den, jj;
            if(och->rest){                       /* a sleeper is immovable for a gentle touch (hard ones woke it already) */
              den = contact_inv_mass(ch,&inv_mass[c],&mass_ready[c]) + contact_div(rmul(rna, rna), ch->I);
              jj = contact_div(rmul(-vn, R(1.1)), den);
              ch->vx += contact_div(rmul(jj, nx), ch->m); ch->vy += contact_div(rmul(jj, ny), ch->m); ch->w += contact_div(rmul(rna, jj), ch->I);
            } else {
              den = contact_inv_mass(ch,&inv_mass[c],&mass_ready[c]) + contact_inv_mass(och,&inv_mass[oc],&mass_ready[oc]) + contact_div(rmul(rna, rna), ch->I) + contact_div(rmul(rnb, rnb), och->I);
              jj = contact_div(rmul(-vn, R(1.1)), den);
              ch->vx += contact_div(rmul(jj, nx), ch->m); ch->vy += contact_div(rmul(jj, ny), ch->m); ch->w += contact_div(rmul(rna, jj), ch->I);
              och->vx -= contact_div(rmul(jj, nx), och->m); och->vy -= contact_div(rmul(jj, ny), och->m); och->w -= contact_div(rmul(rnb, jj), och->I);
            }
            if(-vn>R(20)){
              if(a->m==MX_TNT){
                real force=(o->m==MX_RUBBER||o->m==MX_SAND)?rmul(-vn,R(0.3)):-vn;
                if(force>ch->tnt_impact){ch->tnt_impact=force;ch->tnt_hit=(int16_t)i;}
              }
              if(o->m==MX_TNT){
                real force=(a->m==MX_RUBBER||a->m==MX_SAND)?rmul(-vn,R(0.3)):-vn;
                if(force>och->tnt_impact){och->tnt_impact=force;och->tnt_hit=(int16_t)(id%MX_CHUNK_CELLS);}
              }
            }
            if(-vn > R(25)){
              real dm=rmul(-vn-R(22.5),R(0.04));
              a->h-=rmul(dm,(a->m==MX_TNT && (o->m==MX_RUBBER||o->m==MX_SAND))?R(0.22):RI(1));
              o->h-=rmul(dm,(o->m==MX_TNT && (a->m==MX_RUBBER||a->m==MX_SAND))?R(0.22):RI(1));
              if(a->h<=0){if(a->m==MX_TNT)destroy_moving_tnt(w,ch,a);else a->dead=1;}
              if(o->h<=0){if(o->m==MX_TNT)destroy_moving_tnt(w,och,o);else o->dead=1;}
            }
          }
#ifdef MX_REFERENCE_CONTACT_COST
          real tm = ch->m + och->m;
          real fa = rmul(R(0.5), rmul(pen, contact_div(och->m, tm))), fb = rmul(R(0.5), rmul(pen, contact_div(ch->m, tm)));
#endif
          if(och->rest){ real full = rmul(R(0.5), pen); ch->cx += rmul(nx, full); ch->cy += rmul(ny, full); ch->cn++; }
          else {
#ifndef MX_REFERENCE_CONTACT_COST
            /* A sleeping body uses the full correction, so neither mass
               ratio is needed. Preserve the moving-pair evaluation order. */
#ifdef MX_REFERENCE_PAIR_RATIO
            real tm=ch->m+och->m;
            real fa=rmul(R(0.5),rmul(pen,contact_div(och->m,tm))),fb=rmul(R(0.5),rmul(pen,contact_div(ch->m,tm)));
#else
#if MX_USE_TAGGED_RATIO_CACHE
            const MxPairRatio *ratio=mx_pair_ratio_cached(&ratio_cache,(unsigned)oc,ch->m,och->m);
            real fa=rmul(R(0.5),rmul(pen,ratio->a)),fb=rmul(R(0.5),rmul(pen,ratio->b));
#else
            if(ratio_partner!=oc){
              real tm=ch->m+och->m;
              ratio_a=contact_div(och->m,tm);ratio_b=contact_div(ch->m,tm);
              ratio_partner=oc;
            }
            real fa=rmul(R(0.5),rmul(pen,ratio_a)),fb=rmul(R(0.5),rmul(pen,ratio_b));
#endif
#endif
#endif
            ch->cx += rmul(nx, fa); ch->cy += rmul(ny, fa); ch->cn++;
            och->cx -= rmul(nx, fb); och->cy -= rmul(ny, fb); och->cn++;
          }
          /* Hard contact wakes the sleeper next step; soft pile taps don't. */
          if(och->rest && vn < -R(5)) wake_chunk(och);
        }
      }
    }
  }
  for(int slot=0;slot<end;++slot){
    const int c=MX_STEP_CHUNK(slot);
    MxChunk *ch = &w->chunks[c];
    if(!ch->active) continue;
    if(ch->cn > 0){
      real s = rubble_correction_scale(ch->cn);
      ch->x += rmul(ch->cx, s); ch->y += rmul(ch->cy, s);
    }
    ch->age += dt;
  }
#undef MX_STEP_CHUNK
}

/* The last contact pass can translate the centre after computing world
   coordinates. All live cells share that shift, including sleeping bodies. */
static void sync_chunk_poses(MxWorld *w){
  for(int c=0; c<MX_MAX_CHUNKS; c++){
    MxChunk *ch = &w->chunks[c];
    if(!ch->active) continue;
    int k=0;
    while(k<ch->count && ch->cells[k].dead) k++;
    if(k==ch->count) continue;
    const MxCell *first = &ch->cells[k];
    real wx,wy;
    chunk_cell_world(ch->x,ch->y,ch->cs,ch->sn,first->lx,first->ly,&wx,&wy);
    real dx=wx-first->wx,dy=wy-first->wy;
    if(!dx && !dy) continue;
    for(; k<ch->count; k++){
      MxCell *a = &ch->cells[k];
      if(!a->dead){ a->wx += dx; a->wy += dy; }
    }
  }
}

static const int8_t OFFS[9][2] = {{0,0},{0,-1},{-1,0},{1,0},{0,-2},{-1,-1},{1,-1},{-2,0},{2,0}};
static void settle(MxWorld *w, MxChunk *ch, int keep_upright){
  real ang = keep_upright ? 0 : ch->ang, half = R(1.5708);
  int k90 = rfloor(rdiv(ang, half) + R(0.5));
  real q = rmul(RI(k90), half);
  if(rabs(ang - q) < R(0.4)) ang = q;
  real cs,sn;mx_sincos(ang,&sn,&cs);
  for(int i = 0; i < ch->count; i++){
    MxCell *a = &ch->cells[i];
    if(a->dead) continue;
    if(a->m==MX_TNT && a->fuse){destroy_moving_tnt(w,ch,a);continue;}
    real wx,wy;
    chunk_cell_world(ch->x,ch->y,cs,sn,a->lx,a->ly,&wx,&wy);
    int gx = rfloor(wx), gy = rfloor(wy), ok = 0;
    for(int o = 0; o < 9 && !ok; o++){
      int X = gx + OFFS[o][0], Y = gy + OFFS[o][1];
      if(INB(X, Y) && !w->grid[IDX(X, Y)]){
        int j = IDX(X, Y); w->grid[j] = a->m; w->hp[j] = a->h; w->anch[j] = 1; w->vis[j] = 1; ok = 1;
        wob_zero(w, j); clear_links(w, j);
        if(a->m == MX_SAND){ include_sand(w, X, Y); w->sand_on = 1; }
      }
    }
  }
  ch->active = 0; ch->rest = 0;
  w->need_support = 1;
}

static void clean_chunks(MxWorld *w, real dt){
#ifndef MX_REFERENCE_BUCKET_BOUNDS
  /* A negative wake search proves there are no sleepers at that point.
     New sleepers below invalidate this one-tick hint; a true hint may be
     conservative after a wake or deletion. Never reorder any contact. */
  int sleepers_possible = 1;
#endif
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    MxChunk *ch = &w->chunks[c];
    if(!ch->active) continue;
    int lost = 0, n = 0;
#ifdef MX_REFERENCE_BUCKET_BOUNDS
    for(int i = 0; i < ch->count; i++){
      if(ch->cells[i].dead){ lost = 1; w->score += 5; continue; }
      if(n != i) ch->cells[n] = ch->cells[i];
      n++;
    }
#else
    /* Intact rubble is common. The leading live cells already occupy
       their final slots: only compact after finding the first dead cell. */
    while(n<ch->count && !ch->cells[n].dead)++n;
    if(n<ch->count){
      lost=1;w->score+=5;
      for(int i=n+1;i<ch->count;++i){
        if(ch->cells[i].dead){w->score+=5;continue;}
        ch->cells[n++]=ch->cells[i];
      }
    }
#endif
    if(lost){
      ch->count = n; if(!n){ ch->active = 0; continue; }
      rebalance_chunk(ch);
    }
    if(ch->hitCd > 0) ch->hitCd -= dt;
    if(ch->tnt_fused){ch->sleep=0;continue;} /* fuse must finish before welding */
    if(ch->x < RI(-30) || ch->x > RI(150) || ch->y > RI(90)){ ch->active = 0; continue; }
    /* A long slab can be swinging through an arc while its centre
       barely moves. Measure travel out to twelve cells from the pivot. */
    const real arm=rclamp(ch->rad-RI(1),R(2.25),RI(12));
    if(ch->rest){                                       /* collapsible buildings: a sleeper stays solid until something wakes it */
      real spr = rabs(ch->vx) + rabs(ch->vy) + rmul(rabs(ch->w), arm);
      ch->restT += dt;
      if(!live(w) || spr > R(3.75) || ch->restT > R(2.4) + rmul(RI(c % 7), R(0.3))) wake_chunk(ch);
      else { ch->vx = ch->vy = ch->w = 0; ch->px = ch->x; ch->py = ch->y; ch->pa = ch->ang; continue; }
    }
    if(live(w) && rabs(ch->vx) + rabs(ch->vy) > RI(5)
#ifndef MX_REFERENCE_BUCKET_BOUNDS
       && sleepers_possible
#endif
      ){ /* a fast body wakes sleepers it is about to hit */
#ifndef MX_REFERENCE_BUCKET_BOUNDS
      sleepers_possible=0;
#endif
      for(int o = 0; o < MX_MAX_CHUNKS; o++){
        MxChunk *oc = &w->chunks[o];
        if(!oc->active || !oc->rest) continue;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
        sleepers_possible=1;
#endif
        real dx = oc->x - ch->x, dy = oc->y - ch->y, reach = oc->rad + ch->rad + RI(2);
#ifndef MX_REFERENCE_BUCKET_BOUNDS
        /* Reject disjoint axes before squaring. Strict contact radius
           and original wake iteration order remain unchanged. */
        if(rabs(dx)>=reach || rabs(dy)>=reach)continue;
#endif
        if(rmul(dx, dx) + rmul(dy, dy) < rmul(reach, reach)) wake_chunk(oc);
      }
    }
    /* asleep = barely moved this frame (judge displacement, not velocity: resting contacts
       keep a small residual velocity, especially in fixed point) */
    real moved = rabs(ch->x - ch->px) + rabs(ch->y - ch->py) + rmul(rabs(ch->ang - ch->pa), arm);
    ch->px = ch->x; ch->py = ch->y; ch->pa = ch->ang;
#ifdef MX_REFERENCE_BUCKET_BOUNDS
    real sp = rdiv(moved, dt);
#endif
    /* resting contacts can leave a slow creep that never quite stops (seen: a 29-voxel slab sliding
       ~1 cell/s along the ground for 40 s), so the sleep threshold relaxes with age */
    real thr = RI(1) + rmul(ch->age, R(0.25));
    if(thr > RI(5)) thr = RI(5);
#ifdef MX_REFERENCE_BUCKET_BOUNDS
    if(sp < thr && ch->age > R(0.15)){
#else
    if(ch->age > R(0.15) && rdiv(moved, dt) < thr){
#endif
      ch->sleep += dt;
      if(ch->sleep > R(0.5)){
        if(live(w)){
          ch->rest = 1; ch->restT = 0; ch->wt = 0; ch->vx = ch->vy = ch->w = 0;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
          sleepers_possible=1;
#endif
        }else settle(w, ch, 0);
        continue;
      }
    } else ch->sleep = 0;
    /* second test over a whole second: a resting stack can jitter by +-0.1 cell every frame (never
       "slow" frame to frame, e.g. in fixed point with few substeps) yet go nowhere */
    if(ch->wt <= 0){ ch->rx = ch->x; ch->ry = ch->y; ch->ra = ch->ang; }
    ch->wt += dt;
    if(ch->wt >= RI(1)){
      real mv = rabs(ch->x - ch->rx) + rabs(ch->y - ch->ry) + rmul(rabs(ch->ang - ch->ra), arm);
      ch->wt = 0;
      if(mv < R(0.75) && ch->age > RI(1)){
        if(live(w)){
          ch->rest = 1; ch->restT = 0; ch->vx = ch->vy = ch->w = 0;
#ifndef MX_REFERENCE_BUCKET_BOUNDS
          sleepers_possible=1;
#endif
        }else settle(w, ch, 0);
        continue;
      }
    }
  }
}

/* ============================================================ aftershock
   When the man's run is over the walls he damaged crumble, as in the browser (aftershock()): every block next to a destroyed one (dmg[])
   and every block with a snapped joint opens a zone (Manhattan distance <= 3 inside a 5x5 window); zone blocks lose their anchor; of those,
   the ones below 70% health (sand excluded) are ranked weakest first and the weakest 80 get all four joints snapped, on both sides of each
   joint.  The support pass then drops whatever is left hanging.  Integer maths on the health ratio, no sort, no malloc: a 70-bucket counting
   pass finds the cut-off health, a second pass takes everything below it (ties come out in scan order, so they may differ from the browser). */
#define CR_REACH 3
#define CR_MAX   80
static int hp_bucket(real h, int mh){                /* -1 if the block is above 70% health, else its health in percent (0..69) */
#ifdef MX_FIXED
  if(h * 10 >= (mh * 7) << 12) return -1;
  int p = (int)((h * 100) / (mh << 12));
#else
  if(h * 10.0f >= mh * 7.0f) return -1;
  int p = (int)(h * 100.0f / mh);
#endif
  return p < 0 ? 0 : p > 69 ? 69 : p;
}
static int aftershock(MxWorld *w, real *cxo, real *cyo){
  static const int DX4[4] = {1, -1, 0, 0}, DY4[4] = {0, 0, 1, -1};
  const int N = MX_ROWS * MX_COLS;
  if(w->dz_hi < w->dz_lo) return 0;
  int lo = w->dz_lo, hi = w->dz_hi, any = 0;
  w->dz_lo = N; w->dz_hi = -1;
  memset(w->vis, 0, sizeof w->vis);                  /* the zone map (vis is scratch: support_pass clears it before it uses it) */
  for(int i = lo; i <= hi; i++){
    if(!w->dmg[i] && !w->brk[i]) continue;
    int x = i % MX_COLS, y = i / MX_COLS;
    for(int j = -2; j <= 2; j++){
      int yy = y + j; if(yy < 0 || yy >= MX_ROWS) continue;
      int reach = CR_REACH - (j < 0 ? -j : j); if(reach > 2) reach = 2;
      int left = x - reach, right = x + reach;
      if(left < 0) left = 0;
      if(right >= MX_COLS) right = MX_COLS - 1;
      for(int p = IDX(left, yy), end = IDX(right, yy); p <= end; p++) w->vis[p] = 1;
      any = 1;
    }
  }
  memset(w->dmg + lo, 0, (size_t)(hi - lo + 1));
  if(!any) return 0;
  int zlo = lo - 2 * MX_COLS - 2, zhi = hi + 2 * MX_COLS + 2;
  if(zlo < 0) zlo = 0;
  if(zhi > N - 1) zhi = N - 1;
  int cnt[70]; memset(cnt, 0, sizeof cnt);
  for(int i = zlo; i <= zhi; i++){
    if(!w->vis[i]) continue;
    int m = w->grid[i];
    if(!m || m == MX_SAND){ w->vis[i] = 0; continue; }
    w->anch[i] = 0;                                  /* the weld to the ground is gone */
    int b = hp_bucket(w->hp[i], MATS[m].hp);
    /* The zone scratch now holds bucket+1, or zero for non-candidates.
       Support traversal clears vis before reuse. No second division or pool. */
    w->vis[i] = (uint8_t)(b + 1);
    if(b >= 0) cnt[b]++;
  }
  int cut = -1, acc = 0;                             /* everything below bucket `cut` is taken; bucket `cut` supplies the rest */
  for(int b = 0; b < 70; b++){ if(acc + cnt[b] >= CR_MAX){ cut = b; break; } acc += cnt[b]; }
  int room = cut >= 0 ? CR_MAX - acc : 0, n = 0, sx = 0, sy = 0;
  for(int i = zlo; i <= zhi; i++){
    int b = (int)w->vis[i] - 1;
    if(b < 0) continue;
    if(cut >= 0 && (b > cut || (b == cut && room-- <= 0))) continue;
    int x = i % MX_COLS, y = i / MX_COLS;
    for(int d = 0; d < 4; d++){
      int nx = x + DX4[d], ny = y + DY4[d];
      w->damage_revision++; w->brk[i] |= (uint8_t)(1 << d);
      if(INB(nx, ny)) w->brk[IDX(nx, ny)] |= (uint8_t)(1 << (d ^ 1));
    }
    sx += x; sy += y; n++;
  }
  w->need_support = 1;
  if(n){ *cxo = rdiv(RI(sx), RI(n)) + R(0.5); *cyo = rdiv(RI(sy), RI(n)) + R(0.5); }
  return n;
}
/* every real end of a run (he stuck and popped, or flew off the map) comes through here.  Bursting on the air valve is not a run: nothing was hit. */
static void end_run(MxWorld *w){
  w->man.mode = MAN_WAIT; w->waitT = 0;
  real cx = 0, cy = 0;
  int n = aftershock(w, &cx, &cy);
  if(n){
    real sh=RI(3+mx_crumble_tier(RI(n)));
    if(w->shake<sh)w->shake=sh;
    ev(w, EV_CRUMBLE, cx, cy, 0, RI(n), 0);
  }
}

/* bodies that are really moving: every active one, except that with collapsible buildings sleepers and bodies idling in a re-check do not count */
static int busy_any(const MxWorld *w){
  for(int c = 0; c < MX_MAX_CHUNKS; c++){ const MxChunk *ch = &w->chunks[c]; if(ch->active && !ch->rest && (!w->collapse || ch->sleep <= 0)) return 1; }
  return 0;
}
void mx_set_collapse(MxWorld *w, int on){
  w->collapse = on != 0;
  if(!on) for(int c = 0; c < MX_MAX_CHUNKS; c++) if(w->chunks[c].active && w->chunks[c].rest) wake_chunk(&w->chunks[c]);
}

/* ============================================================ the man */
static real damage_cell(MxWorld *w, int x, int y, real d);
static void enter_walk(MxWorld *w);
static int bat_block(MxWorld *w, MxTarget *t);
static void stick(MxWorld *w){
  MxMan *m = &w->man;
  if(m->pwr == PW_SPLAT && !m->splatted){            /* splat power-up: a huge goo blast where he lands */
    m->splatted = 1;
    int cx = rfloor(m->x), cy = rfloor(m->y);
    for(int j = -7; j <= 7; j++) for(int i = -7; i <= 7; i++) if(i * i + j * j <= 49) damage_cell(w, cx + i, cy + j, RI(9));
    for(int i = 0; i < w->ntargets; i++){
      MxTarget *t = &w->targets[i];
      real dx = t->x - m->x, dy = t->y - m->y;
      if(t->alive && rmul(dx, dx) + rmul(dy, dy) < RI(112)) kill_target(w, t);   /* 10.6 cells */
    }
    ev(w, EV_SPLOOSH, m->x, m->y, 0, 0, 0);
    if(w->shake < R(10)) w->shake = R(10);
  }
  /* QUAKE: compact, high-impact structural shockwave (smaller but harder
     than SPLAT). Trigger only at a real landing; one use per level. */
  if(m->pwr == PW_QUAKE && !m->splatted){
    m->splatted = 1;
    int cx=rfloor(m->x),cy=rfloor(m->y);
    const int radius=m->dive?6:5;
    const real damage=RI(m->dive?16:13);
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++)
      if(i*i+j*j<=radius*radius)damage_cell(w,cx+i,cy+j,damage);
    for(int i=0;i<w->ntargets;i++){
      MxTarget *t=&w->targets[i];
      real dx=t->x-m->x,dy=t->y-m->y;
      if(t->alive && rmul(dx,dx)+rmul(dy,dy)<RI(m->dive?81:64))kill_target(w,t);
    }
    ev(w,EV_CRUNCH,m->x,m->y,0,m->dive?RI(1):R(0.75),0);
    if(w->shake<RI(m->dive?10:8))w->shake=RI(m->dive?10:8);
  }
  if(w->walk && !m->walked){ enter_walk(w); return; }          /* walk levels: he lands on his feet and you steer him */
  m->mode = MAN_STUCK; m->vx = m->vy = 0; m->t = 0; m->gooT = 0;
  if(w->shake < R(4)) w->shake = R(4);
  ev(w, EV_SPLAT, m->x, m->y, 0, 0, 0);
}

/* Rubber does not get plowed: the man rebounds off it (restitution 0.92), and the rubber jiggles. */
static void bounce_rubber(MxWorld *w){
  MxMan *m = &w->man;
  int x0 = rfloor(m->x - MAN_R), x1 = rfloor(m->x + MAN_R), y0 = rfloor(m->y - MAN_R), y1 = rfloor(m->y + MAN_R);
  real rr = rmul(MAN_R, MAN_R);
  for(int y = y0; y <= y1; y++) for(int x = x0; x <= x1; x++){
    if(!INB(x, y) || w->grid[IDX(x, y)] != MX_RUBBER) continue;
    real qx = rclamp(m->x, RI(x), RI(x + 1)), qy = rclamp(m->y, RI(y), RI(y + 1));
    real dx = m->x - qx, dy = m->y - qy, d2 = rmul(dx, dx) + rmul(dy, dy);
    if(d2 >= rr) continue;
    real d = rsqrt(d2), nx, ny;
    if(d > R(0.01)){ nx = rdiv(dx, d); ny = rdiv(dy, d); }
    else {
      real sp = rsqrt(rmul(m->vx, m->vx) + rmul(m->vy, m->vy));
      if(sp <= 0) continue;
      nx = -rdiv(m->vx, sp); ny = -rdiv(m->vy, sp); d = 0;
    }
    m->x += rmul(nx, MAN_R - d); m->y += rmul(ny, MAN_R - d);
    real vn = rmul(m->vx, nx) + rmul(m->vy, ny);
    if(vn < 0){
      real k = rmul(RI(1) + R(0.92), vn);
      m->vx -= rmul(k, nx); m->vy -= rmul(k, ny);
      wob_strike(w, x, y, 5, rmul(nx, rmul(vn, R(0.55))), rmul(ny, rmul(vn, R(0.55))));
      if(m->hitCd <= 0){ m->hitCd = R(0.1); m->rear_t=MX_REAR_ROLL_T; w->bank_left = RI(2); ev(w, EV_BOUNCE, m->x, m->y, 0, -vn, 0); }
      if(w->shake < R(2)) w->shake = R(2);
    }
  }
}

static MX_HOT void man_plow(MxWorld *w){
  bounce_rubber(w);
  MxMan *m = &w->man;
  const real cost_per_hp = m->pwr == PW_BREAKER ? rmul(KCOST, R(0.65)) : KCOST;
  real mass = rmul(m->dive ? R(2.6) : RI(1), RI(1) + rmul(m->inf, R(1.5)));
  real s2 = rmul(m->vx, m->vx) + rmul(m->vy, m->vy);
  real E = rmul(R(0.5), rmul(mass, s2)), E0 = E;
  int touched = 0;
  int x0 = rfloor(m->x - MAN_R), x1 = rfloor(m->x + MAN_R), y0 = rfloor(m->y - MAN_R), y1 = rfloor(m->y + MAN_R);
  struct { real d2; int x, y; } list[64];
  int n = 0;
  real rr = rmul(MAN_R, MAN_R);
  for(int y = y0; y <= y1; y++) for(int x = x0; x <= x1; x++){
    if(!INB(x, y) || !w->grid[IDX(x, y)] || w->grid[IDX(x, y)] == MX_RUBBER) continue;
    real qx = rclamp(m->x, RI(x), RI(x + 1)), qy = rclamp(m->y, RI(y), RI(y + 1));
    real dx = m->x - qx, dy = m->y - qy, d2 = rmul(dx, dx) + rmul(dy, dy);
    if(d2 >= rr || n >= 64) continue;
    int p = n++;
    while(p > 0 && list[p-1].d2 > d2){ list[p] = list[p-1]; p--; }
    list[p].d2 = d2; list[p].x = x; list[p].y = y;
  }
  if(n) touched = 1;
  static const int DX[4] = {1,-1,0,0}, DY[4] = {0,0,1,-1};
  for(int k = 0; k < n; k++){
    int i = IDX(list[k].x, list[k].y);
    if(!w->grid[i]) continue;
    real cost = rmul(w->hp[i], cost_per_hp);
    if(E >= cost){
      E -= cost;
      real h = kill(w, list[k].x, list[k].y, m->vx, m->vy);
      for(int d = 0; d < 4; d++) damage_cell(w, list[k].x + DX[d], list[k].y + DY[d], rmul(h, R(0.18)));
    } else {
      w->damage_revision++; w->hp[i] -= rdiv(E, cost_per_hp); E = 0; break;
    }
  }
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    MxChunk *ch = &w->chunks[c];
    if(!ch->active) continue;
    real dx = ch->x - m->x, dy = ch->y - m->y, reach = ch->rad + MAN_R + R(0.5);
    /* Fast axis rejection before squared fixed-point distances. */
    if(rabs(dx)>reach || rabs(dy)>reach)continue;
    if(rmul(dx, dx) + rmul(dy, dy) > rmul(reach, reach)) continue;
    int hit = 0, cnt = 0; real ax = 0, ay = 0, lim = rmul(MAN_R + RC, MAN_R + RC);
    for(int i = 0; i < ch->count; i++){
      MxCell *a = &ch->cells[i];
      if(a->dead) continue;
      real ddx = a->wx - m->x, ddy = a->wy - m->y;
#ifdef MX_FIXED
      if(rabs(ddx)>=RI(256)||rabs(ddy)>=RI(256))continue; /* never square wrapped far rubble */
#endif
      if(rabs(ddx)>=MAN_R+RC||rabs(ddy)>=MAN_R+RC)continue;
      if(rmul(ddx, ddx) + rmul(ddy, ddy) >= lim) continue;
      touched = 1; hit = 1; ax += a->wx; ay += a->wy; cnt++;
      real cost = rmul(a->h, cost_per_hp);
      if(E >= cost){ E -= cost;
        if(a->m==MX_TNT)destroy_moving_tnt(w,ch,a);
        else {a->dead=1;ev(w,EV_CELL,a->wx,a->wy,a->m,rmul(m->vx,R(0.25)),rmul(m->vy,R(0.25)));}
      }
      else { a->h -= rdiv(E, cost_per_hp); E = 0; }
    }
    if(hit && ch->hitCd <= 0){
      ch->hitCd = R(0.12);
      apply_impulse(ch, rdiv(ax, RI(cnt)), rdiv(ay, RI(cnt)), rmul(m->vx, rmul(mass, R(0.9))), rmul(m->vy, rmul(mass, R(0.9))));
    }
  }
  for(int i = 0; i < w->ntargets; i++){
    MxTarget *t = &w->targets[i];
    if(!t->alive) continue;
    real dx = t->x - m->x, dy = t->y - m->y, r = MAN_R + R(0.875) + R(0.25);
    if(rabs(dx)>=r || rabs(dy)>=r)continue;
    if(rmul(dx, dx) + rmul(dy, dy) < rmul(r, r) && !bat_block(w, t)){
      w->bank_contact = 1;
      kill_target(w, t);
      w->bank_contact = 0;
    }
  }
  if(touched){
    real spent = E0 - E;
    if(spent > RI(20)){                          /* what the man gave up is shoved into the structure */
      real f = rdiv(spent, RI(2400)); if(f > R(0.55)) f = R(0.55);
      /* Ploughing can hit the same support several times per tick.
         Keep the local hit but launch one bending wave per impact. */
      const int x=rfloor(m->x),y=rfloor(m->y);
      const real vx=rmul(m->vx,f),vy=rmul(m->vy,f);
      if(m->hitCd>0)wob_kick(w,x,y,5,vx,vy);
      else wob_strike(w,x,y,5,vx,vy);
    }
    if(spent > RI(31) && m->hitCd <= 0){
      m->hitCd = R(0.06);
      real s = rdiv(spent, RI(2500)); if(s > RI(1)) s = RI(1);
      ev(w, EV_CRUNCH, m->x, m->y, 0, s, 0);
      real sh = rdiv(spent, RI(437)); if(sh > RI(9)) sh = RI(9);
      if(sh > w->shake) w->shake = sh;
    }
    if(spent > RI(1719) && w->freeze < 1) w->freeze = 2;
    real s2n = rdiv(rmul(R(2), E), mass), snew = rsqrt(s2n), sold = rsqrt(s2);
    if(sold > 0){ real k = rdiv(snew, sold); m->vx = rmul(m->vx, k); m->vy = rmul(m->vy, k); }
    if(snew < RI(15)) stick(w);
  }
}

static void man_step(MxWorld *w, real dt){
  MxMan *m = &w->man;
  real g = GRAV;
  if(m->pwr == PW_TOWEL && m->gt < TOWEL_TIME && !m->dive) g = TOWEL_GRAV;      /* towel wings: glide */
  if(m->tubeT > 0) g = rmul(g, R(0.1));                                           /* just out of a tube: nearly weightless for 0.55 s */
  m->vy += rmul(g, dt); m->x += rmul(m->vx, dt); m->y += rmul(m->vy, dt); m->gt += dt;
  if(m->hitCd > 0) m->hitCd -= dt;
  if(w->ntubes){
    if(m->tubeT > 0) m->tubeT -= dt;
    if(m->tubeCd > 0) m->tubeCd -= dt;
    else for(int i = 0; i < w->ntubes; i++){
      MxTube *tb = &w->tubes[i];
      real dx = m->x - tb->ax, dy = m->y - tb->ay;
      if(rmul(dx, dx) + rmul(dy, dy) > rmul(MX_TUBE_R, MX_TUBE_R)) continue;
      ev(w, EV_TUBE, tb->ax, tb->ay, i, tb->bx, tb->by);
      m->x = tb->bx; m->y = tb->by; m->vx = tb->vx; m->vy = tb->vy; m->ang = 0;
      m->tubeT = R(0.55); m->tubeCd = R(0.35); tb->pulse=R(0.45);
      if(w->shake < R(3)) w->shake = R(3);
      break;
    }
  }
  /* A flying character punctures intact scenery behind the front blocks
     without changing projectile collisions or creating new particles. */
  {int x=rfloor(m->x),y=rfloor(m->y);
    if(INB(x,y)&&w->paper[IDX(x,y)])paper_hit(w,x,y);}
  if(m->y + MAN_R >= RI(MX_ROWS)){
    m->y = RI(MX_ROWS) - MAN_R;
    real sp2 = rmul(m->vx, m->vx) + rmul(m->vy, m->vy);
    int skip = sp2 > RI(2756) && m->vy > RI(15) && m->bounces < 2;   /* a hard landing skips once or twice before he sticks (52 cells/s) */
    ev(w, EV_LAND, m->x, RI(MX_ROWS), skip, rsqrt(sp2), 0);
    if(sp2 > RI(1056) && w->shake < R(4)) w->shake = R(4);          /* over 32.5 cells/s (the browser's 260 px/s at 8 px a cell) shakes the screen, skip or stick */
    if(skip){
      m->bounces++; m->rear_t=MX_REAR_ROLL_T; m->vy = -rmul(m->vy, R(0.34)); m->vx = rmul(m->vx, R(0.72));
      ev(w, EV_THUD, m->x, m->y, 0, R(0.5), 0);
      return;
    }
    stick(w);
    return;
  }
  man_plow(w);
}

static void next_man(MxWorld *w){
  w->bank_left = 0;
  memset(&w->man, 0, sizeof w->man);
  if(w->men > 0){ w->man.mode = MAN_AIM; w->man.x = MX_ANCHOR_X; w->man.y = MX_ANCHOR_Y; }
  else w->man.mode = MAN_NONE;
  w->man.rad = MAN_R0;
  for(int i = 0; i < w->ntargets; i++) if(w->targets[i].kind == LK_THROWER && w->targets[i].cd < R(2.6)) w->targets[i].cd = R(2.6);   /* a fresh man in the sling gets a grace period */
}

void mx_set_pull(MxWorld *w, real dx, real dy){
  MxMan *m = &w->man;
  if(m->mode != MAN_AIM || m->stun > 0) return;
  real d = rsqrt(rmul(dx, dx) + rmul(dy, dy));
  if(d > MX_PULL_MAX){ real k = rdiv(MX_PULL_MAX, d); dx = rmul(dx, k); dy = rmul(dy, k); }
  m->x = MX_ANCHOR_X + dx; m->y = MX_ANCHOR_Y + dy;
  m->vlv = 0; m->seated = 0;                            /* any pull-back leaves the valve; the valve never grabs a pull */
}
void mx_drag(MxWorld *w, real dx, real dy){
  MxMan *m = &w->man;
  if(m->mode != MAN_AIM || m->stun > 0) return;
  real fx = MX_ANCHOR_X + dx - MX_VALVE_X, fy = MX_ANCHOR_Y + dy - MX_VALVE_Y, dv2 = rmul(fx, fx) + rmul(fy, fy);
  if(w->valve_ok && w->state == MX_PLAY){
    if(m->seated && dv2 < rmul(MX_VALVE_KEEP, MX_VALVE_KEEP)) return;               /* finger still on the seat: stay */
    if(!m->seated && dv2 < rmul(MX_VALVE_GRAB, MX_VALVE_GRAB)){ mx_valve_seat(w); return; }
  }
  mx_set_pull(w, dx, dy);
  if(w->valve_ok && dv2 < rmul(MX_VALVE_PULLIN, MX_VALVE_PULLIN)){               /* nearing the valve: the sling stretches on back toward it */
    real dv = rsqrt(dv2), k = rdiv(MX_VALVE_PULLIN - dv, MX_VALVE_PULLIN - MX_VALVE_GRAB);
    k = rmul(k, R(0.9));
    m->x += rmul(MX_VALVE_X - m->x, k); m->y += rmul(MX_VALVE_Y - m->y, k);
  }
}
int mx_valve_seat(MxWorld *w){
  MxMan *m = &w->man;
  if(!w->valve_ok || m->mode != MAN_AIM || w->state != MX_PLAY || m->stun > 0) return 0;
  m->x = MX_VALVE_X; m->y = MX_VALVE_Y; m->vlv = 1; m->seated = 1;
  return 1;
}
MxSlingShot mx_sling_shot(const MxWorld *w){
  const MxMan *m = &w->man;
  MxSlingShot shot = {m->x, m->y, 0, 0, PW_NONE};
  real dx = MX_ANCHOR_X - m->x, dy = MX_ANCHOR_Y - m->y;
  real d2 = rmul(dx, dx) + rmul(dy, dy);
  if(d2 > rmul(MX_PULL_MAX, MX_PULL_MAX)){
    real d = rsqrt(d2);
    if(d > MX_PULL_MAX){
      real k = rdiv(MX_PULL_MAX, d);
      dx = rmul(dx, k); dy = rmul(dy, k);
      shot.x = MX_ANCHOR_X - dx; shot.y = MX_ANCHOR_Y - dy;
    }
  }
  int power = w->pw_sel;
  if(power > PW_NONE && power < PW_COUNT && w->pw_left[power] > 0)shot.power = power;
  real speed = RI(1) - rmul(m->inf, R(0.5));
  shot.vx = rmul(rmul(dx, R(9.2)), speed);
  shot.vy = rmul(rmul(dy, R(9.2)), speed);
  if(shot.power == PW_TURBO){
    shot.vx = rmul(shot.vx, R(1.35)); shot.vy = rmul(shot.vy, R(1.35));
  }
  return shot;
}
void mx_release(MxWorld *w){
  MxMan *m = &w->man;
  if(m->mode != MAN_AIM || w->state != MX_PLAY || m->stun > 0) return;
  if(m->vlv){ m->seated = 1; return; }                  /* let go ON the valve: he stays and keeps filling; drag him off to fire */
  real dx = MX_ANCHOR_X - m->x, dy = MX_ANCHOR_Y - m->y;
  if(rmul(dx, dx) + rmul(dy, dy) < R(3)){ m->x = MX_ANCHOR_X; m->y = MX_ANCHOR_Y; return; }
  MxSlingShot shot = mx_sling_shot(w);
  m->x = shot.x; m->y = shot.y;
  m->vx = shot.vx; m->vy = shot.vy;
  m->rad = rmul(MAN_R0, RI(1) + rmul(m->inf, R(0.9)));
  if(m->inf > R(0.6)) w->st_inflated++;
  if(shot.power != PW_NONE){
    m->pwr = (uint8_t)shot.power;
    w->pw_left[shot.power]--;
    /* Only the original three powers have persistent counters. */
    if(shot.power <= PW_SPLAT) w->st_pw[shot.power]++;
  }
  w->pw_sel = PW_NONE;
  m->mode = MAN_FLY; m->gt = 0; w->men--;
  m->face = m->vx < 0 ? -1 : 1;
  m->spin = m->dive_age = 0; m->ang = rmul(ratan2(m->vy, rabs(m->vx)), R(0.6));
  ev(w, EV_LAUNCH, m->x, m->y, 0, 0, 0);
}
void mx_select_power(MxWorld *w, int pw){
  if(w->man.mode != MAN_AIM || pw < PW_BEANS || pw >= PW_COUNT || w->pw_left[pw] <= 0) return;
  w->pw_sel = (w->pw_sel == pw) ? 0 : pw;
}
void mx_dive(MxWorld *w){
  MxMan *m = &w->man;
  if(m->mode == MAN_FLY && m->pwr == PW_BEANS && !m->beaned){     /* beans: a fart jet along his flight */
    m->beaned = 1;
    real sp = rsqrt(rmul(m->vx, m->vx) + rmul(m->vy, m->vy));
    /* A stalled or steeply falling shot can recover instead of firing
       its one charge straight into the floor. Keep ordinary jets unchanged. */
    if(sp<R(2)||m->vy>rabs(m->vx)){
      m->vx+=RI((m->vx<0||(m->vx==0&&m->face<0))?-40:40);
      m->vy-=RI(45);
    }else if(m->vy<0 && rabs(m->vx)<RI(2)){
      /* Split the same 65-unit jet into a 3:4 diagonal. A near-vertical
         shot can clear a ledge without fighting tiny lateral drift. */
      m->vx+=m->face<0?-RI(39):RI(39);
      m->vy-=RI(62);
    }else{ m->vx += rmul(rdiv(m->vx, sp), RI(65)); m->vy += rmul(rdiv(m->vy, sp), RI(65)) - RI(10); }
    ev(w, EV_FART, m->x, m->y, 0, 0, 0);
    if(w->shake < R(5)) w->shake = R(5);
    return;
  }
  if(m->mode != MAN_FLY || m->dive) return;
  m->dive = 1; m->spin = m->ang; m->dive_age = 0; m->rear_t=MX_REAR_ROLL_T; m->vx = rmul(m->vx, R(0.4));
  if(m->vy < 0) m->vy = 0;
  m->vy += R(97.5);
  if(w->shake < R(3)) w->shake = R(3);
  ev(w, EV_DIVE, m->x, m->y, 0, 0, 0);
}

/* ========================================================== landlords */
/* ---------------------------------------------------------------- chapter 2: landlords fight back, and walking
   Same rules as the web game (px / 8 = cells).  Landlord kinds only act while w->nofight is 0 and the level is being played. */
#define WHW R(0.875)            /* walking man: half width 7 px */
#define WHH R(2.375)            /* half height 19 px */
static real rrand(MxWorld *w){                       /* 0 <= r < 1, deterministic per level load */
  w->rng = w->rng * 1664525u + 1013904223u;
  uint32_t v = (w->rng >> 16) & 4095;
#ifdef MX_FIXED
  return (real)v;
#else
  return (real)v * (1.0f / 4096.0f);
#endif
}
static int sgn(real a){ return a > 0 ? 1 : a < 0 ? -1 : 0; }
void mx_set_fight(MxWorld *w, int on){ w->nofight = !on; }

/* a landlord's blow lands on the man: on foot he loses 3 s and is knocked back, in the sling he is dazed for 1.4 s and loses 2000 points */
static int hurt_man(MxWorld *w, int dir){
  MxMan *m = &w->man;
  if(m->hurtCd > 0) return 0;
  if(m->mode == MAN_WALK){
    m->hurtCd = R(0.8); m->wt -= RI(3); if(m->wt < 0) m->wt = 0;
    m->vx = RI(dir * 35); m->vy = R(-26.25); m->gr = 0;
  } else if(m->mode == MAN_AIM){
    m->hurtCd = R(0.8); m->seated = m->vlv = 0; m->x = MX_ANCHOR_X; m->y = MX_ANCHOR_Y; m->stun = R(1.4);
    w->score -= 2000; if(w->score < 0) w->score = 0;
  } else return 0;
  ev(w, EV_HURT, m->x, m->y, m->mode == MAN_WALK, 0, 0);
  if(w->shake < RI(8)) w->shake = RI(8);
  return 1;
}

/* a lob from the landlord's hands to (tx,ty) that clears the walls; 0 if none of four flight times works */
static int throw_sol(MxWorld *w, const MxTarget *t, real tx, real ty, real *ovx, real *ovy){
  static const real TT[7] = {R(0.6), R(0.75), R(0.85), R(1.05), R(1.3), R(1.6), R(1.9)};
  int dx = tx > t->x ? 1 : tx < t->x ? -1 : t->face;
  real sx = t->x + (dx > 0 ? R(1.125) : -R(1.125)), sy = t->y - R(1.125), hg = rmul(R(0.5), GRAV);
  for(int k = 0; k < 7; k++){
    real T = TT[k], vx = rdiv(tx - sx, T), vy = rdiv(ty - sy - rmul(hg, rmul(T, T)), T);
    if(rmul(vx, vx) + rmul(vy, vy) > RI(15006)) continue;                      /* faster than 122.5 cells/s: he cannot throw that hard */
    int ok = 1;
    for(real u = R(0.07); u < T - R(0.04); u += R(0.03))
      if(solid_at(w, sx + rmul(vx, u), sy + rmul(vy, u) + rmul(hg, rmul(u, u)))){ ok = 0; break; }
    if(ok){ *ovx = vx; *ovy = vy; return 1; }
  }
  return 0;
}

#define IS_WALK(k)   ((k) == LK_WALKER || (k) == LK_SHIELD || (k) == LK_SPRINTER)
#define IS_MOBILE(k) (IS_WALK(k) || (k) == LK_HEALER)
#define IS_THROW(k)  ((k) == LK_THROWER || (k) == LK_BOSS)

/* one step along the ground: climbs a one-cell stair, refuses a drop bigger than one cell, returns 1 if he moved (same numbers as the web game, px / 8) */
static int lord_step(MxWorld *w, MxTarget *t, int dir, real sp, real dt){
  real ax = t->x + (dir > 0 ? R(1.125) : -R(1.125));
  if(!solid_at(w, t->x, t->y + R(1.0))) return 0;
  int hit = solid_at(w, ax, t->y) || solid_at(w, ax, t->y - R(0.625));
  if(hit && !solid_at(w, ax, t->y - RI(1)) && !solid_at(w, ax, t->y - R(1.75)) && !solid_at(w, t->x, t->y - RI(2))){
    t->y -= RI(1); t->x += dir > 0 ? R(0.375) : -R(0.375); return 1;                   /* stairs */
  }
  if(hit) return 0;
  if(!solid_at(w, ax, t->y + R(1.25)) && !solid_at(w, ax, t->y + R(2.25))) return 0;   /* a drop bigger than one step: stay put */
  t->x += rmul(dir > 0 ? sp : -sp, dt); t->wk += rmul(dt, sp);
  return 1;
}
/* is something heavy falling or flying at him?  returns the direction to run (-1/1) or 0 */
static int lord_danger(MxWorld *w, const MxTarget *t){
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    const MxChunk *ch = &w->chunks[c];
    if(!ch->active) continue;
    real dx = t->x - ch->x, dy = t->y - ch->y;
    /* Landlords examine moving rubble every update. Reject remote chunks
       before the two 64-bit fixed-point speed multiplications; no changes
       to the tested danger range, movement or hazard thresholds. Toggle
       exists for exact A/B simulation-state and CPU comparisons. */
#ifndef MX_LORD_DANGER_SPATIAL_FIRST
#define MX_LORD_DANGER_SPATIAL_FIRST 1
#endif
#if MX_LORD_DANGER_SPATIAL_FIRST
    if(rabs(dx) > ch->rad + R(5.75) || dy < -ch->rad - R(2.25)) continue;
    if(dy > ch->rad + RI(15) && ch->vy <= 0) continue;
    if(ch->vy < -R(2.5) && dy > 0) continue;
    if(rmul(ch->vx, ch->vx) + rmul(ch->vy, ch->vy) < R(31.6)) continue;            /* slower than 5.6 cells/s */
#else
    if(rmul(ch->vx, ch->vx) + rmul(ch->vy, ch->vy) < R(31.6)) continue;
    if(rabs(dx) > ch->rad + R(5.75) || dy < -ch->rad - R(2.25)) continue;
    if(dy > ch->rad + RI(15) && ch->vy <= 0) continue;
    if(ch->vy < -R(2.5) && dy > 0) continue;
#endif
    { real lim = ch->rad + R(8.75); if(rmul(dx, dx) + rmul(dy, dy) < rmul(lim, lim)) return sgn(dx) ? sgn(dx) : (t->face ? t->face : 1); }
  }
  return 0;
}
/* the nearest spot (within 14 cells) with a roof over it, bare floor and ground: 1 and the x, else 0 */
static int lord_cover_impl(MxWorld *w,const MxTarget *t,real *ox,int reference){
  /* All 28 candidates share the same three vertical samples. Hoist
     the flooring and keep the original candidate order and real x
     destination. The below-map solid floor still belongs to solid_cell. */
  const int roof=rfloor(t->y-R(4.25)),head=rfloor(t->y-R(0.75)),feet=rfloor(t->y+R(1.25));
  for(int d=1;d<=14;++d)for(int sg=-1;sg<=1;sg+=2){
    const real x=t->x+RI(sg*d);
    int found;
    if(reference)
      found=solid_at(w,x,t->y-R(4.25))&&!solid_at(w,x,t->y-R(0.75))&&solid_at(w,x,t->y+R(1.25));
    else{
      const int gx=rfloor(x);
      found=solid_cell(w,gx,roof)&&!solid_cell(w,gx,head)&&solid_cell(w,gx,feet);
    }
    if(found){*ox=x;return 1;}
  }
  return 0;
}
static int lord_cover(MxWorld *w,const MxTarget *t,real *ox){
  return lord_cover_impl(w,t,ox,0);
}

static void lord_ai(MxWorld *w, MxTarget *t, real dt){
  MxMan *m = &w->man;
  int here = m->mode == MAN_AIM || m->mode == MAN_FLY || m->mode == MAN_WALK || m->mode == MAN_STUCK;
  real mx_ = here ? m->x : MX_ANCHOR_X, my_ = here ? m->y : MX_ANCHOR_Y;
  real ddx = mx_ - t->x, ddy = my_ - t->y;
  /* Nothing in landlord AI needs the actual range beyond 35 cells.
     Avoid the software fixed-point sqrt entirely for distant enemies;
     retain the ORIGINAL sqrt for all near interactions so edge cases,
     throws, chase triggers, and enemy behavior are bit-identical. */
#ifndef MX_LORD_AI_DIST_CULL
#define MX_LORD_AI_DIST_CULL 1
#endif
  real tm;
#if MX_LORD_AI_DIST_CULL
  real d2=rmul(ddx,ddx)+rmul(ddy,ddy);
  tm=d2<RI(36*36)?rsqrt(d2):RI(999);
#else
  tm=rsqrt(rmul(ddx,ddx)+rmul(ddy,ddy));
#endif
  int fight = !w->nofight && w->state == MX_PLAY && t->kind;
  /* Interrupt the queued attack even when this tick exhausts the stun.
   * Recovery requires a fresh windup; existing swing feedback may finish. */
  if(t->stun > 0){ t->stun -= dt; t->wind = 0; t->b2 = 0; }
  if(t->swing > 0) t->swing -= dt;
  if(t->pan > 0) t->pan -= dt;
  if(m->mode == MAN_FLY && tm < R(26.25)) t->pan = R(0.7);          /* everybody flinches when a man comes screaming close (cosmetic) */
  int moving = 0;
  if(t->stun > 0){ t->mv = 0; return; }
  /* Collapse survivors are disoriented, then flee for a short spell even
     if their normal kind would stand still. Uses the existing walk solver,
     never passes through walls, and adds no new per-frame scans. */
  if(t->collapse_rolled==2){
    if(t->stun>0){t->mv=0;return;}
    if(t->dodge>0){
      t->dodge-=dt;
      if(lord_step(w,t,t->dd,R(9.375),dt)){
        t->face=t->dd;t->mv=2;return;
      }
    }
  }
  /* chapter 3: the mobile kinds look after themselves, fight switch or not: dodge debris, run for cover from a flying man, heal */
  if(IS_MOBILE(t->kind) && t->stun <= 0 && t->wind <= 0){
    if(t->dodge > 0) t->dodge -= dt;
    int dg = lord_danger(w, t);
    if(dg){ t->dodge = R(0.5); t->dd = (int8_t)dg; t->pan = R(0.5); }
    if(t->dodge > 0){ if(lord_step(w, t, t->dd, R(13.75), dt)){ moving = 2; t->face = t->dd; } }
    else if(m->mode == MAN_FLY && tm < R(32.5)){
      t->ck -= dt;
      if(t->ck <= 0){ real cx; t->ck = R(0.4); t->cover = lord_cover(w, t, &cx) ? cx : -RI(1); }
      { real tx = t->cover >= 0 ? t->cover : t->x + (sgn(t->x - m->x) ? RI(sgn(t->x - m->x)) : RI(1)) * R(7.5);
        int d = sgn(tx - t->x);
        if(d && rabs(tx - t->x) > R(0.375) && lord_step(w, t, d, R(11.875), dt)){ moving = 2; t->face = (int8_t)d; } }
    } else t->cover = -RI(1);
    if(moving){ t->mv = (uint8_t)moving; return; }
  }
  if(t->kind == LK_HEALER){
    t->heal -= dt;
    if(t->heal <= 0){
      t->heal = R(3.5);
      for(int i = 0; i < w->ntargets; i++){
        MxTarget *o = &w->targets[i];
        if(!o->alive || o == t || o->hp >= o->hpmax) continue;
        real hx = o->x - t->x, hy = o->y - t->y;
        if(rmul(hx, hx) + rmul(hy, hy) < R(189)){ o->hp++; t->swing = R(0.4); ev(w, EV_HEAL, o->x, o->y, 0, 0, 0); break; }   /* within 13.75 cells */
      }
    }
    t->mv = 0; if(sgn(mx_ - t->x)) t->face = (int8_t)sgn(mx_ - t->x);
    return;
  }
  /* Close walking encounters make the timed briefcase counter playable
     outside the sling. Range gates keep distant floor-to-floor sniping out
     of the level while preserving the original aim-mode throw behavior. */
  const int can_throw=IS_THROW(t->kind) &&
      ((m->mode==MAN_AIM && !(m->stun>0)) ||
       (m->mode==MAN_WALK && rabs(ddx)<RI(32) && rabs(ddy)<RI(12)));
  if(fight){
    if(IS_THROW(t->kind)){ if(can_throw) t->cd -= dt; } else t->cd -= dt;
    if(t->wind > 0){
      t->wind -= dt;
      if(t->wind <= 0){
        if(IS_THROW(t->kind)){
          real vx, vy; int sl = 0;
          if(can_throw && throw_sol(w, t, m->x, m->y, &vx, &vy)){
            sl = 1;
            for(int k = 0; k < MX_MAX_CASES; k++) if(!w->cases[k].active){
              MxCase *c = &w->cases[k];
              c->active = 1; c->x = t->x + (t->face > 0 ? R(1.125) : -R(1.125)); c->y = t->y - R(1.125); c->vx = vx; c->vy = vy; c->rot = 0; c->l = RI(4);
              ev(w, EV_THROW, c->x, c->y, 0, 0, 0);
              break;
            }
            t->swing = R(0.3);
          }
          if(t->kind == LK_BOSS && sl && !t->b2){ t->b2 = 1; t->wind = R(0.4); }   /* the boss throws two in a row */
          else { t->b2 = 0; t->cd = (t->kind == LK_BOSS ? RI(3) : R(4.2)) + rmul(rrand(w), R(1.6)); }
        } else if(IS_WALK(t->kind)){
          t->swing = R(0.3);
          ev(w, EV_SWING, t->x, t->y, 0, 0, 0);
          if(m->mode == MAN_WALK && rabs(ddx) < R(5.75) && rabs(ddy) < R(5.75)) hurt_man(w, sgn(m->x - t->x) ? sgn(m->x - t->x) : 1);
        }
      }
    } else if(IS_THROW(t->kind) && can_throw && t->cd <= 0){
      real vx, vy;
      if(throw_sol(w, t, m->x, m->y, &vx, &vy)){ t->wind = R(0.6); if(sgn(m->x - t->x)) t->face = (int8_t)sgn(m->x - t->x); }
      else t->cd = R(0.7);
    }
    if(IS_WALK(t->kind) && t->wind <= 0 && t->stun <= 0){
      int dir = 0; real sp = t->kind == LK_SPRINTER ? R(7.5) : t->kind == LK_SHIELD ? R(2.5) : R(3.25);
      int flying = m->mode == MAN_FLY && tm < RI(35);
      int foot = m->mode == MAN_WALK && rabs(ddx) < RI(42) + R(0.5) && rabs(ddy) < R(6.25);
      if(!foot) t->eng = 0;
      if(foot){
        if(!t->eng){ t->eng = 1; if(t->cd > R(0.6)) t->cd = R(0.6); }
        dir = sgn(ddx); sp = t->kind == LK_SPRINTER ? R(17.5) : t->kind == LK_SHIELD ? R(6.875) : RI(9);
        if(rabs(ddx) < R(4.75)){ dir = 0; if(t->cd <= 0){ t->wind = R(0.36); t->cd = R(1.2); } }       /* stops just out of bump range and winds up */
      } else if(flying){ dir = sgn(t->x - m->x); if(!dir) dir = 1; sp = t->kind == LK_SHIELD ? R(7.5) : R(11.25); }
      else {
        if(!t->pdir) t->pdir = t->face;
        dir = t->pdir;
        if(rabs(t->x - t->hx) > t->range && sgn(t->x - t->hx) == dir){ t->pdir = (int8_t)(-dir); dir = -dir; }
      }
      if(dir){
        if(lord_step(w, t, dir, sp, dt)) moving = sp > R(6.25) ? 2 : 1;
        else if(!flying && !foot){ t->pdir = (int8_t)(-dir); dir = -dir; }
        t->face = (int8_t)dir;
      }
    } else if(t->kind == LK_BAT && t->stun <= 0 && m->mode == MAN_FLY && tm < R(18.75) && t->swing <= 0){
      t->swing = R(0.35); ev(w, EV_SWING, t->x, t->y, 1, 0, 0);
    }
  }
  if(!moving && !(t->swing > 0) && t->wind <= 0 && sgn(mx_ - t->x)) t->face = (int8_t)sgn(mx_ - t->x);
  t->mv = (uint8_t)moving;
}

/* a bat landlord swats a man arriving slower than MX_BAT_BREAK: he rebounds, the bat is dazed for 1.1 s.  Returns 1 if the swat happened (no eviction). */
static int bat_block(MxWorld *w, MxTarget *t){
  MxMan *m = &w->man;
  int sh = t->armor > 0 && sgn(m->x - t->x) == t->face;     /* a riot shield works like a bat: from the front only */
  if((t->kind != LK_BAT && !sh) || w->nofight || w->state != MX_PLAY || t->stun > 0) return 0;
  real sp = rsqrt(rmul(m->vx, m->vx) + rmul(m->vy, m->vy));
  if(sp >= MX_BAT_BREAK){ if(sh){ t->armor = 0; ev(w, EV_OOF, t->x, t->y, 1, RI(t->hp), 0); } return 0; }
  real nx = m->x - t->x, ny = m->y - t->y - RI(1), d = rsqrt(rmul(nx, nx) + rmul(ny, ny));
  if(d <= 0) d = RI(1);
  nx = rdiv(nx, d); ny = rdiv(ny, d);
  real out = rmul(sp, R(0.8)); if(out < R(47.5)) out = R(47.5);
  m->vx = rmul(nx, out) + (m->vx < 0 ? 0 : -RI(30)); m->vy = rmul(ny, out) - RI(15);
  m->x = t->x + rmul(nx, MAN_R + R(1.5)); m->y = t->y + rmul(ny, MAN_R + R(1.5));
  t->stun = R(1.1); t->swing = R(0.35); if(sgn(m->x - t->x)) t->face = (int8_t)sgn(m->x - t->x);
  if(w->shake < RI(7)) w->shake = RI(7);
  ev(w, EV_BONK, t->x, t->y, sh, 0, 0);
  return 1;
}

/* Reward actual deflections, with six one-second extensions per walking
   life. Never revive an expired clock or exceed the existing 60s cap. */
static void parry_case(MxWorld *w, MxCase *c){
  if(!c->active)return;
  c->active=0; w->score+=150;
  MxMan *m=&w->man; int bonus=0;
  if(w->state==MX_PLAY&&m->mode==MAN_WALK&&m->wt>0&&
     m->wt<=RI(MX_WALK_T+14)&&m->parry_time_used<MX_PARRY_TIME_MAX){
    m->wt+=RI(1);m->parry_time_used++;bonus=1;
  }
  ev(w, EV_BONK, c->x, c->y, 2, RI(bonus), 0);
}

static void upd_cases(MxWorld *w, real dt){
  MxMan *m = &w->man;
  for(int k = 0; k < MX_MAX_CASES; k++){
    MxCase *c = &w->cases[k];
    if(!c->active) continue;
    c->vy += rmul(GRAV, dt); c->x += rmul(c->vx, dt); c->y += rmul(c->vy, dt); c->rot += rmul(c->vx > 0 ? RI(9) : -RI(9), dt); c->l -= dt;
    int dead = c->l <= 0 || c->y > RI(MX_ROWS) - R(0.5) || c->x < -R(2.5) || c->x > RI(MX_COLS) + R(2.5);
    if(!dead && solid_at(w, c->x, c->y)) dead = 1;
    /* A case arriving during the 0.2 s visible fist lunge can also be
       countered, not just on the exact button-down frame. */
    if(!dead && m->mode==MAN_WALK && m->pT>0){
      real hx=m->x+(m->face>0?MX_WALK_PUNCH_X:-MX_WALK_PUNCH_X), hy=m->y+MX_WALK_PUNCH_Y;
      if(rabs(c->x-hx)<(m->charge_punch?R(2.25):MX_WALK_PUNCH_HW)+R(0.75) && rabs(c->y-hy)<MX_WALK_PUNCH_HH+R(0.75)){
        parry_case(w,c);continue;
      }
    }
    if(!dead && (m->mode == MAN_AIM || m->mode == MAN_WALK)){
      real dx = m->x - c->x, dy = m->y - c->y, lim = m->mode == MAN_WALK ? R(2.75) : m->rad + R(0.75);
      if(rmul(dx, dx) + rmul(dy, dy) < rmul(lim, lim) && hurt_man(w, c->vx < 0 ? -1 : 1)) dead = 1;
    }
    if(dead){ c->active = 0; ev(w, EV_THUD, c->x, c->y, 1, R(0.4), 0); }
  }
}

/* ---- walk mode ---- */
static int wblocked(const MxWorld *w, real x, real y){
  const real xs[3] = { x - WHW, x, x + WHW }, ys[5] = { y - WHH, y - R(1.1875), y, y + R(1.1875), y + WHH - R(0.0125) };
  /* Grid samples depend only on the floored coordinates; rubble below
     still uses the original real-valued samples. Hoist floors/bounds
     out of the Cartesian product, and avoid revisiting a shared column.
     Below-map ground is solid even when the X sample is out of bounds. */
  int rows[5], nr=0;
  for(int j=0;j<5;j++){
    const int gy=rfloor(ys[j]);
    if(gy>=MX_ROWS)return 1;
    if(gy>=0)rows[nr++]=gy*MX_COLS;
  }
  int prev=-1;
  for(int i=0;i<3;i++){
    const int gx=rfloor(xs[i]);
    if(gx<0||gx>=MX_COLS||gx==prev)continue;
    prev=gx;
    for(int j=0;j<nr;j++)if(w->grid[rows[j]+gx])return 1;
  }
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    const MxChunk *ch = &w->chunks[c];
    if(!ch->active || rabs(ch->x - x) > ch->rad + RI(2) || rabs(ch->y - y) > ch->rad + RI(3)) continue;
    for(int k = 0; k < ch->count; k++){
      const MxCell *a = &ch->cells[k];
      if(a->dead || rabs(a->wx - x) > WHW + RC || rabs(a->wy - y) > WHH + RC) continue;
      /* Cartesian sample grid: X and Y hits are independent. Test each
         axis once rather than rechecking X for all five Y samples. */
      if(rabs(a->wx-xs[0])>=RC && rabs(a->wx-xs[1])>=RC && rabs(a->wx-xs[2])>=RC)continue;
      for(int j=0;j<5;j++)if(rabs(a->wy-ys[j])<RC)return 1;
    }
  }
  return 0;
}
#define PX(n) rmul(RI(n), R(0.125))
/* Never move a walker to a point that intersects the new rubble pose or
   outside the stage. Recovery only runs after local escape failed. */
static int walk_clear(const MxWorld *w,real x,real y){
  return x>=WHW+R(.25)&&x<=RI(MX_COLS)-WHW-R(.25)&&y>=WHH&&y<=RI(MX_ROWS)-WHH&&!wblocked(w,x,y);
}
static int walk_place(MxWorld *w,real x,real y){
  MxMan *m=&w->man;
  if(!walk_clear(w,x,y))return 0;
  m->x=x;m->y=y;m->vx=m->vy=0;m->gr=0;m->stomp=0;
  m->ledge_grace=m->jump_hold=m->jump_buffer=m->walk_jam=0;
  m->walk_safe=1;m->walk_safe_x=x;m->walk_safe_y=y;
  return 1;
}
static int walk_rescue(MxWorld *w){
  MxMan *m=&w->man;
  if(m->walk_safe&&walk_place(w,m->walk_safe_x,m->walk_safe_y))return 1;
  /* Sling-side entry lane is a fallback, not a free teleport on input.
     A clear point can be found in nine bounded probes. */
  for(int y=0;y<3;y++)for(int x=0;x<3;x++)
    if(walk_place(w,RI(8+8*x),RI(MX_ROWS)-WHH-R(.25)-RI(y*6)))return 1;
  return 0;
}
enum { WALK_STOMP_RELEASED, WALK_STOMP_HELD, WALK_STOMP_CONSUMED };
static int metro_lift_stage(const MxWorld *w){
  return w->level==MX_MOUNTAIN_LEVEL&&w->district>=0&&w->district<MX_METRO_STAGES;
}
static int walk_at_tube(const MxMan *m,const MxTube *tube){
  real dx=m->x-tube->ax,dy=m->y-tube->ay;
  return rabs(dx)<=MX_TUBE_R&&rabs(dy)<=MX_TUBE_R&&rmul(dx,dx)+rmul(dy,dy)<=rmul(MX_TUBE_R,MX_TUBE_R);
}
int mx_walk_lift_ready(const MxWorld *w){
  const MxMan *m=&w->man;
  if(!metro_lift_stage(w)||w->state!=MX_PLAY||m->mode!=MAN_WALK||!m->gr||
     m->wt<=0||m->walk_jam>0||m->tubeCd>0)return 0;
  for(int i=0;i<w->ntubes;i++)if(walk_at_tube(m,&w->tubes[i]))return 1;
  return 0;
}
/* On-foot tube transfer shares the physical mouths with flight, but
   preserves the walking life and tests the larger body at the exit.
   Blocked exits do not spend time or teleport into a solid wall. */
static int walk_tube_step(MxWorld *w,real dt){
  MxMan *m=&w->man;
  if(m->mode!=MAN_WALK||!w->ntubes||m->walk_jam>0)return 0;
  if(m->tubeCd>0){m->tubeCd=rclamp(m->tubeCd-dt,0,RI(1));return 0;}
  int blocked_exit=0;
  for(int i=0;i<w->ntubes;i++){
    MxTube *tb=&w->tubes[i];
    if(!walk_at_tube(m,tb))continue;
    const real sx=m->walk_safe_x,sy=m->walk_safe_y;const int safe=m->walk_safe;
    int ok=0;for(int k=0;k<=4;k++)if(walk_place(w,tb->bx,tb->by-RI(k))){ok=1;break;}
    if(!ok){blocked_exit=1;continue;}
    m->walk_safe=safe;m->walk_safe_x=sx;m->walk_safe_y=sy;
    m->vx=rclamp(tb->vx,R(-22),R(22));m->vy=R(-18.75);m->face=m->vx<0?-1:1;
    m->tubeT=0;m->tubeCd=R(.85);tb->pulse=R(.45);
    if(w->shake<R(3))w->shake=R(3);
    ev(w,EV_TUBE,tb->ax,tb->ay,i,tb->bx,tb->by);return 1;
  }
  /* Throttle retries only when every reachable exit was blocked. */
  if(blocked_exit)m->tubeCd=R(.20);
  return 0;
}
/* Recovery is exceptional, but a thick tower may require all 800
   probes. Compute each direction only on its first ring; retain the
   original angle order, fixed-point rounding and first-clear placement. */
static int walk_radial_escape(MxWorld *w){
  MxMan *m=&w->man;
  real cx[16],cy[16];
  for(int r=4;r<=200;r+=4){
    const real radius=PX(r);
    for(int a=0;a<16;a++){
      if(r==4){
        const real an=-R(1.5708)+(a&1?1:-1)*((a+1)/2)*R(0.4);
        mx_sincos(an,&cy[a],&cx[a]);
      }
      if(walk_place(w,m->x+rmul(cx[a],radius),m->y+rmul(cy[a],radius)))return 1;
    }
  }
  return 0;
}
static void enter_walk(MxWorld *w){
  MxMan *m = &w->man;
  mx_flight_face_update(m);
  if(m->face != -1) m->face = 1;
  m->mode = MAN_WALK; m->walked = 1; m->turn_ticks=0; m->vx = m->vy = 0; m->gr = 0; m->wt = RI(MX_WALK_T); m->parry_time_used=0; m->charge_punch=0; m->pT = m->pCd = m->gait = 0; m->stomp = 0; m->ledge_grace=m->jump_hold=m->jump_buffer=0;m->jump_latched=m->walk_safe=0;m->walk_jam=0;
  m->in_ax = 0; m->in_jump = m->in_punch = m->in_stomp = 0;
  m->stomp_latch = WALK_STOMP_RELEASED;
  m->x=rclamp(m->x,WHW+R(.25),RI(MX_COLS)-WHW-R(.25));m->y=rclamp(m->y,WHH,RI(MX_ROWS)-WHH);
  int ok = !wblocked(w, m->x, m->y);
  for(int u = 1; u <= 110 && !ok; u++) if(m->y-PX(u)>=WHH&&!wblocked(w,m->x,m->y-PX(u))){m->y-=PX(u);ok=1;}
  if(!ok)ok=walk_radial_escape(w);
  if(!ok)ok=walk_rescue(w);
  if(ok){m->walk_safe=1;m->walk_safe_x=m->x;m->walk_safe_y=m->y;}
  ev(w, EV_WALK, m->x, m->y, 0, 0, 0);
  if(w->shake < RI(4)) w->shake = RI(4);
}
static void walk_end(MxWorld *w){ ev(w, EV_POP, w->man.x, w->man.y, 0, 0, 0); end_run(w); }
void mx_walk_quit(MxWorld *w){ if(w->man.mode == MAN_WALK && w->state == MX_PLAY) walk_end(w); }
void mx_walk_input(MxWorld *w, int ax, int jump, int punch, int stomp){
  MxMan *m = &w->man;
  m->in_ax = (int8_t)(ax > 0 ? 1 : ax < 0 ? -1 : 0); m->in_jump = (uint8_t)(jump != 0); m->in_punch = (uint8_t)(punch != 0); m->in_stomp = (uint8_t)(stomp != 0);
}
/* hit everything in a box (cells, loose rubble, landlords); returns the damage dealt.  Bounce pads shrug off fists. */
static real walk_hit(MxWorld *w, real cx, real cy, real hw, real hh, real dmg, int *parried){
  real dealt = 0;
  int x0 = rfloor(cx - hw), x1 = rfloor(cx + hw), y0 = rfloor(cy - hh), y1 = rfloor(cy + hh);
  /* Out-of-bounds tiles cannot take damage, including background paper.
     Clip just the stationary-grid pass; rubble and target hitboxes keep
     their original world-space bounds. */
  if(x0<0)x0=0;
  if(x1>=MX_COLS)x1=MX_COLS-1;
  if(y0<0)y0=0;
  if(y1>=MX_ROWS)y1=MX_ROWS-1;
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
    if(w->grid[IDX(x,y)]==MX_RUBBER)continue;
    dealt+=damage_cell(w,x,y,dmg);
  }
  for(int c = 0; c < MX_MAX_CHUNKS; c++){
    MxChunk *ch = &w->chunks[c];
    if(!ch->active || rabs(ch->x - cx) > ch->rad + hw + hh || rabs(ch->y - cy) > ch->rad + hw + hh) continue;
    int hit = 0;
    for(int k = 0; k < ch->count; k++){
      MxCell *a = &ch->cells[k];
      if(a->dead || rabs(a->wx - cx) >= hw + RC || rabs(a->wy - cy) >= hh + RC) continue;
      /* Exact circle-to-punch-rectangle hitbox; diagonal near-misses
         at the rounded corners do not break TNT or unrelated scenery. */
      real dx=rabs(a->wx-cx)-hw,dy=rabs(a->wy-cy)-hh;
      if(dx<0)dx=0;
      if(dy<0)dy=0;
      if(rmul(dx,dx)+rmul(dy,dy)>=rmul(RC,RC))continue;
      hit = 1; dealt += a->h < dmg ? a->h : dmg; a->h -= dmg;
      if(a->h <= 0){if(a->m==MX_TNT)destroy_moving_tnt(w,ch,a);else {a->dead=1;ev(w,EV_CELL,a->wx,a->wy,a->m,0,0);} }
    }
    if(hit) wake_chunk(ch);
  }
  /* A well-timed punch (or descending belly slam) can knock a thrown
     briefcase away. Keep this within the existing hitbox and four-slot
     projectile budget; no extra collision pass or projectile allocations.
     Inactive cases cannot cause damage, effects, or repeat score. */
  for(int k=0;k<MX_MAX_CASES;k++){
    MxCase *c=&w->cases[k];
    if(!c->active || rabs(c->x-cx)>=hw+R(0.75) ||
       rabs(c->y-cy)>=hh+R(0.75)) continue;
    parry_case(w,c); dealt+=RI(8);
    if(parried)*parried=1;
  }
  for(int i = 0; i < w->ntargets; i++){
    MxTarget *t = &w->targets[i];
    if(t->alive && rabs(t->x - cx) < hw + R(0.875) && rabs(t->y - cy) < hh + R(0.875)) kill_target(w, t);
  }
  return dealt;
}
static void walk_punch(MxWorld *w){
  MxMan *m = &w->man;
  real cx = m->x + (m->face > 0 ? MX_WALK_PUNCH_X : -MX_WALK_PUNCH_X), cy = m->y + MX_WALK_PUNCH_Y;
  int run = (m->face > 0 ? m->vx : -m->vx) > R(12.5);
  int parried=0;
  real d = walk_hit(w, cx, cy, run ? MX_WALK_RUN_PUNCH_HW : MX_WALK_PUNCH_HW, MX_WALK_PUNCH_HH, RI(run ? 24 : 16), &parried);
  m->charge_punch = (uint8_t)run; m->pT = R(0.2); m->pCd = R(0.3);
  ev(w, EV_PUNCH, cx, cy, run, d, RI(parried));
  if(d > 0){ if(w->shake < RI(3)) w->shake = RI(3); wob_kick(w, rfloor(cx), rfloor(cy), 4, m->face > 0 ? R(0.9) : -R(0.9), 0); }
}
static void walk_slam(MxWorld *w){
  MxMan *m = &w->man;
  real cx = m->x, cy = m->y + WHH + R(0.5) + R(0.5), d = 0;
  int parried=0;
  d += walk_hit(w, cx, cy, R(1.75), R(1.25), RI(34), &parried);
  d += walk_hit(w, cx, cy, R(3.25), R(1.25), RI(18), &parried);
  m->stomp = 0;
  if(w->shake < RI(9)) w->shake = RI(9);
  ev(w, EV_SLAM, cx, cy, 0, d, RI(parried));
  wob_kick(w, rfloor(cx), rfloor(cy), 6, 0, R(0.9));
}
static int walk_step(MxWorld *w, real dt){
  MxMan *m = &w->man;
  /* Capture the grounded lift press before movement changes mouth readiness. */
  const int lift_press = m->in_stomp && m->stomp_latch == WALK_STOMP_RELEASED && mx_walk_lift_ready(w);
  if(!m->in_stomp)m->stomp_latch=WALK_STOMP_RELEASED;
  else if(m->stomp_latch==WALK_STOMP_RELEASED)
    m->stomp_latch=WALK_STOMP_HELD;
  m->wt -= dt;
  if(m->wt <= 0){ walk_end(w); return 0; }
  if(wblocked(w, m->x, m->y)){                         /* rubble fell on him: pop him out */
    int f = 0;
    for(int u = 2; u <= 80 && !f; u += 2) for(int k = 0; k < 3 && !f; k++){
      int sg = k == 0 ? 0 : k == 1 ? -1 : 1;
      real qx=m->x+sg*PX(u),qy=m->y-PX(u);
      if(walk_clear(w,qx,qy)){m->x=qx;m->y=qy;f=1;}
    }
    if(!f){
      m->walk_jam+=dt;
      if(m->walk_jam>=R(.25)&&walk_rescue(w)){ev(w,EV_WALK,m->x,m->y,1,0,0);}
      else return 0; /* no input or punch through solid rubble while wedged */
    }
  }
  m->walk_jam=0;
  /* Don't count a forced pop-out from rubble as a walking stride. */
  const real stride_start_x=m->x;
  int ax = m->in_ax;
  if(ax && ax != m->face){ /* gameplay turns immediately; silhouette completes a short back-view turn */
    m->face=(int8_t)ax;
    /* Countersteering reverses the current arc from its visible pose.
       Restarting all 12 ticks would mirror the old profile instantly. */
    m->turn_ticks=m->turn_ticks ? 12-m->turn_ticks : 12;
  } else if(ax) m->face=(int8_t)ax;
  if(m->turn_ticks) m->turn_ticks--;
  { real tv = ax > 0 ? R(16.875) : ax < 0 ? -R(16.875) : 0, k = rmul(dt, m->gr ? RI(14) : RI(5)); if(k > RI(1)) k = RI(1); m->vx += rmul(tv - m->vx, k); }
  if(m->pCd > 0) m->pCd -= dt;
  if(m->pT > 0) m->pT -= dt;
  if(m->in_punch && m->pCd <= 0) walk_punch(w);
  /* Walkers get 0.1s to jump after leaving a ledge. A jump consumes the
     window immediately so it can never turn into a double jump. */
  if(m->in_jump&&!m->jump_latched)m->jump_buffer=R(.12);
  m->jump_latched=m->in_jump;
  if(m->gr) m->ledge_grace=R(0.1);
  if(m->jump_buffer>0 && (m->gr || m->ledge_grace > 0) && !m->stomp){
    /* An accepted jump owns the competing press through release. */
    if(lift_press)m->stomp_latch=WALK_STOMP_CONSUMED;
    m->vy=R(-43.125); m->gr=0; m->ledge_grace=0; m->jump_hold=R(0.16);m->jump_buffer=0;
  }
  else if(m->jump_buffer>0)m->jump_buffer=rclamp(m->jump_buffer-dt,0,R(.12));
  /* A tap makes a controllable short hop; holding jump keeps the original
     full-height trajectory. Only the player's jump sets this flag, so rubber
     pads, pneumatic tubes and other launches are never cut. */
  if(m->jump_hold > 0){
    if(!m->in_jump){
      if(m->vy < R(-22.5)) m->vy=R(-22.5);
      m->jump_hold=0;
    } else if(m->vy>=0) m->jump_hold=0;
    else {m->jump_hold-=dt; if(m->jump_hold<0) m->jump_hold=0;}
  }
  /* A held stomp must not reverse a fresh pad launch on the next tick.
     The existing cooldown protects ascent only; a ceiling or expiry gives
     the player stomp control again immediately. */
  if(m->in_stomp && m->stomp_latch!=WALK_STOMP_CONSUMED &&
     !m->gr && !m->stomp && !(m->padCd > 0 && m->vy < 0)){
    m->stomp=1; m->jump_hold=0; m->ledge_grace=0;m->jump_buffer=0;
    if(m->vy < RI(90)) m->vy=RI(90);
  }
  /* walk_slam() clears the impact pose before pad detection. Retain this
     frame's stomp intent locally so the pad can still apply its boost. */
  const int stomp_landing=m->stomp;
  { real dx = rmul(m->vx, dt); int nx = rfloor(rdiv(rabs(dx), R(0.25))) + 1; if(nx > 12) nx = 12;
    real sx = rdiv(dx, RI(nx));
    for(int i = 0; i < nx; i++){
      if(!wblocked(w, m->x + sx, m->y)) m->x += sx;
      else {
        int ok = 0;
        if(!m->gr && m->vy > R(-47.5)) for(int u = 1; u <= 10; u++) if(!wblocked(w, m->x + sx, m->y - PX(u))){ m->x += sx; m->y -= PX(u); if(m->vy > RI(-15)) m->vy = RI(-15); ok = 1; break; }   /* airborne next to a ledge: hop up onto it */
        if(!ok && m->gr) for(int u = 1; u <= 9; u++) if(!wblocked(w, m->x + sx, m->y - PX(u))){ m->x += sx; m->y -= PX(u); ok = 1; break; }                 /* a stair is one cell: he steps up it */
        if(!ok){ m->vx = 0; break; }
      }
    }
  }
  m->x = rclamp(m->x, WHW + R(0.25), RI(MX_COLS) - WHW - R(0.25));
  m->vy += rmul(rmul(GRAV, R(0.9)), dt);
  { real dy = rmul(m->vy, dt); int ny = rfloor(rdiv(rabs(dy), R(0.25))) + 1; if(ny > 12) ny = 12;
    real sy = rdiv(dy, RI(ny));
    for(int i = 0; i < ny; i++){
      if(!wblocked(w, m->x, m->y + sy)){ m->y += sy; continue; }
      if(sy > 0){
        if(m->stomp){ walk_slam(w); if(!wblocked(w, m->x, m->y + sy)){ m->y += sy; m->vy = rmul(m->vy, R(0.8)); continue; } }
        if(m->vy > R(47.5)) ev(w, EV_THUD, m->x, m->y + WHH, 0, R(0.5), 0);
        m->vy = 0;
      } else {
        if(rabs(dy) > R(0.25)) ev(w, EV_THUD, m->x, m->y - WHH, 0, R(0.3), 0);
        m->vy = 0;
      }
      break;
    }
  }
  m->gr = (uint8_t)wblocked(w, m->x, m->y + R(0.1875));
  if(m->gr){m->ledge_grace=R(0.1);m->jump_hold=0;}
  else if(m->ledge_grace>0){
    m->ledge_grace-=dt;
    if(m->ledge_grace<0)m->ledge_grace=0;
  }
  /* Drive feet from REAL horizontal travel after wall collisions and
     stepping, not from time or requested input. While airborne, blocked,
     or paused, the grounded gait does not move. Cosmetics never feed
     back into collision, animation state, or gameplay damage. */
  if(m->gr){
    m->gait += rabs(m->x-stride_start_x);
    if(m->gait >= RI(4)) m->gait -= RI(4);
  }
  if(m->gr){m->stomp=0;m->walk_safe=1;m->walk_safe_x=m->x;m->walk_safe_y=m->y;}
  if(m->padCd > 0) m->padCd -= dt;
  if(m->gr && !(m->padCd > 0)){
    int by = rfloor(m->y + WHH + R(0.25));
    for(int k = 0; k < 3; k++){
      int bx = rfloor(m->x + (k == 0 ? -R(0.5) : k == 1 ? 0 : R(0.5)));
      if(INB(bx, by) && w->grid[IDX(bx, by)] == MX_RUBBER){
        m->vy = stomp_landing ? R(-67.5) : R(-58.75); m->gr = 0; m->stomp = 0; m->padCd = R(0.3);
        m->ledge_grace=m->jump_hold=m->jump_buffer=0;
        ev(w, EV_PAD, m->x, m->y + WHH, stomp_landing, 0, 0);
        break;
      }
    }
  }
  for(int i = 0; i < w->ntargets; i++){                   /* bump into a landlord and he is done for */
    MxTarget *t = &w->targets[i];
    real dx = t->x - m->x, dy = t->y - m->y, lim = WHH + R(0.875) - R(0.5);
    if(t->alive && rmul(dx, dx) + rmul(dy, dy) < rmul(lim, lim)) kill_target(w, t);
  }
  return lift_press && m->stomp_latch == WALK_STOMP_HELD;
}

/* A last-second escape from a genuinely collapsed room is uncommon, not
   blanket immunity for every falling enemy. Check ONLY at a lethal impact;
   normal simulation never scans rooms. A nearby clear pocket must exist.
   Fully intact HP and a few intact posts slightly improve the odds:
   base ~1.1% for a one-HP landlord in complete ruin, at most ~7%.
   Once rolled, even a failed escape cannot be rerolled during the collapse. */
#ifndef MX_COLLAPSE_SURVIVORS
#define MX_COLLAPSE_SURVIVORS 1
#endif
static int collapse_survive(MxWorld *w, MxTarget *t){
#if MX_COLLAPSE_SURVIVORS
  if(t->collapse_rolled || t->room_id >= w->nrooms) return 0;
  const int rid=t->room_id, initial=w->room_frame_orig[rid];
  if(initial<6) return 0;
  int left=paper_frame_support_limit(w,&w->rooms[rid],initial*2/5+1);
  if(left*5>initial*2) return 0; /* 60%+ of its frame has gone */
  static const int DX[]={0,-1,1,0,0,-2,2,-1,1};
  static const int DY[]={0,0,0,-1,-2,0,0,-1,-1};
  real safe_x=t->x,safe_y=t->y;
  int pocket=0;
  for(int k=0;k<9;k++){
    real x=t->x+RI(DX[k]),y=t->y+RI(DY[k]);
    if(x < RI(1)||x >= RI(MX_COLS-1)||y < RI(2)||y >= RI(MX_ROWS))continue;
    if(solid_at(w,x,y)||solid_at(w,x,y-R(0.875))||
       solid_at(w,x-R(0.25),y)||solid_at(w,x+R(0.25),y)||
       !solid_at(w,x,y+RI(1)))continue; /* no floating rescue into a fatal fall */
    safe_x=x;safe_y=y;pocket=1;break;
  }
  if(!pocket)return 0;
  t->collapse_rolled=1;
  int chance=45+(t->hp>1?(t->hp-1)*65:0)+left*250/initial;
  if(rrand(w)>=rdiv(RI(chance),RI(4096)))return 0;
  t->collapse_rolled=2;
  t->hp=t->hp>1?t->hp-1:1;
  t->armor=0;t->inv=R(1.5);t->stun=R(1.8);t->vy=0;
  t->wind=t->swing=0; /* wounded landlords cannot launch an instant counterattack */
  t->x=safe_x;t->y=safe_y;
  t->dodge=R(1.5);t->dd=(int8_t)(t->x >= RI(w->rooms[rid].x)+R(w->rooms[rid].w*0.5) ? 1 : -1);
  t->pan=RI(2); /* after the stun, try to escape away from the ruined room */
  ev(w,EV_SURVIVOR,t->x,t->y,t->hp,0,0);
  return 1;
#else
  (void)w;(void)t;return 0;
#endif
}

/* All three ground samples use the same row. Retain solid_cell's
   unconditional below-map floor and skip duplicate column probes. */
static int target_grounded(const MxWorld *w,real x,real feet){
#ifdef MX_REFERENCE_TARGET_GROUND
  return solid_at(w,x,feet)||solid_at(w,x-R(0.5),feet)||solid_at(w,x+R(0.5),feet);
#else
  const int gy=rfloor(feet);
  if(gy>=MX_ROWS)return 1;
  if(gy<0)return 0;
  const uint8_t *row=w->grid+gy*MX_COLS;
  const int mid=rfloor(x);
  if((unsigned)mid<MX_COLS&&row[mid])return 1;
  const int left=rfloor(x-R(0.5));
  if(left!=mid&&(unsigned)left<MX_COLS&&row[left])return 1;
  const int right=rfloor(x+R(0.5));
  return right!=mid&&(unsigned)right<MX_COLS&&row[right]!=0;
#endif
}
static void upd_targets(MxWorld *w, real dt){
  for(int i = 0; i < w->ntargets; i++){
    MxTarget *t = &w->targets[i];
    if(!t->alive) continue;
    t->t += dt; if(t->inv > 0) t->inv -= dt;
    lord_ai(w, t, dt);
    real r = R(0.875);
    int gr=target_grounded(w,t->x,t->y+r+R(0.125));
    if(gr){
      if(t->vy > R(53.75)){ if(!collapse_survive(w,t))kill_hard(w,t); continue; }                           /* a very hard landing kills */
      if(t->vy > R(37.5) && t->inv <= 0){ t->stun = R(0.8); t->inv = R(0.8); ev(w, EV_OOF, t->x, t->y, 0, RI(t->hp), 0); }   /* a hard one only stuns */
      t->vy = 0; }
    else { t->vy += rmul(GRAV, dt); t->y += rmul(t->vy, dt); }
    /* A successful escape has a short window to get clear before another
       pile-up can re-bury the same location. Once immunity expires, ordinary
       crushing and impact rules resume in full. */
    if(t->collapse_rolled==2 && t->inv>0)continue;
    if(solid_at(w, t->x, t->y)){      /* buried by settling rubble: dig out if there is air within 3 cells above (a light collapse), else crushed */
      real up = 0;
      for(real d = R(0.25); d <= RI(3); d += R(0.25)) if(!solid_at(w, t->x, t->y - d) && !solid_at(w, t->x, t->y - d - r)){ up = d; break; }
      if(up){ t->y -= up; t->vy = 0; t->stun = RI(1); t->inv = RI(1); }
      else { if(!collapse_survive(w,t))kill_hard(w,t); continue; }
    }
    /* A chunk can contain 512 rubble cells per landlord. The cell touch
       radius is invariant across all chunks, so compute its squared value
       once per target. Reject axis-separated cells before fixed-point
       multiplies. This conservative rectangle cannot reject a circular hit. */
#ifndef MX_LORD_RUBBLE_AABB
#define MX_LORD_RUBBLE_AABB 1
#endif
    const real touch_lim=r+RC, touch_lim2=rmul(touch_lim,touch_lim);
    for(int c = 0; c < MX_MAX_CHUNKS && t->alive; c++){
      MxChunk *ch = &w->chunks[c];
      if(!ch->active) continue;
      /* Every voxel has zero impact speed if all three rigid-body velocity
         components are zero. Still check rotating debris and any sleeper
         that just received an impulse, regardless of its rest flag. */
#ifndef MX_REFERENCE_STATIONARY_IMPACTS
      if(!ch->vx&&!ch->vy&&!ch->w)continue;
#endif
      real dx = ch->x - t->x, dy = ch->y - t->y, reach = ch->rad + r + R(0.5);
      if(rabs(dx)>reach || rabs(dy)>reach)continue;
      if(rmul(dx, dx) + rmul(dy, dy) > rmul(reach, reach)) continue;
      for(int k = 0; k < ch->count; k++){
        MxCell *a = &ch->cells[k];
        if(a->dead)continue; /* shattered rubble has no collision body or invisible attacks */
        real ddx = a->wx - t->x, ddy = a->wy - t->y;
#ifdef MX_FIXED
        /* Both variants must reject enormous outlying rubble before
           squaring fixed-point distances. With +/-256 cells on both axes,
           dx*dx + dy*dy is safely below signed 20.12's 32-bit limit.
           Without this guard, long-flung cells can wrap into a negative
           contact distance and strike landlords from miles away. */
        if(ddx<=-RI(256) || ddx>=RI(256) ||
           ddy<=-RI(256) || ddy>=RI(256))continue;
#endif
#if MX_LORD_RUBBLE_AABB
        if(rabs(ddx)>=touch_lim || rabs(ddy)>=touch_lim)continue;
#endif
        if(rmul(ddx, ddx) + rmul(ddy, ddy) >= touch_lim2) continue;
        real vx = ch->vx - rmul(ch->w, a->wy - ch->y), vy = ch->vy + rmul(ch->w, a->wx - ch->x);
        real sp2 = rmul(vx, vx) + rmul(vy, vy);
        if(sp2 > R(351.6)){ if(!collapse_survive(w,t))kill_target(w,t); break; }                              /* fast rubble (> 18.75 cells/s) kills; a slower graze only stuns */
        if(sp2 > R(76.6) && t->inv <= 0){ t->inv = R(0.8); t->stun = R(0.9); ev(w, EV_OOF, t->x, t->y, 0, RI(t->hp), 0); }
      }
      /* An escape during THIS chunk must end the impact scan immediately.
         Otherwise another overlapping chunk can evict a 1-HP miracle
         survivor in the same simulation tick, before the new grace takes
         effect. Browser already exits its chunk loop on a rescue. */
      if(t->collapse_rolled==2 && t->inv>0) break;
    }
  }
}

/* ============================================================= levels */
static void set_cell(MxWorld *w, int x, int y, int m){
  if(!INB(x, y)) return;
  int i = IDX(x, y);
  w->grid[i] = (uint8_t)m; w->hp[i] = RI(MATS[m].hp); w->anch[i] = 0;
}
static void rect_fill(MxWorld *w, int x, int y, int ww, int hh, int m){
  for(int j = 0; j < hh; j++) for(int i = 0; i < ww; i++) set_cell(w, x + i, y + j, m);
}
/* fh = floor height, wt = wall thickness, ft = thickness of the upper floor slabs (they grow DOWN so floor tops stay put);
   same layout rules as the web game's house() so every port builds the same building */
static void house_ex(MxWorld *w, int x, int g, int ww, int floors, int fh, int wt, int ft, int wall, int floor, int roof, int gable, int crenel){
  const int top = g + 1 - (floors * fh + 1);
  for(int f = 0; f <= floors; f++) rect_fill(w, x, g - f * fh, ww, f ? ft : 1, floor);
  for(int f = 0; f < floors; f++){
    int yb = g - f * fh, y0 = yb - fh + ft;
    if(w->nrooms < MX_MAX_ROOMS){
      MxRoom *rm = &w->rooms[w->nrooms++];
      rm->x = (uint8_t)(x + wt); rm->y = (uint8_t)y0; rm->w = (uint8_t)(ww - 2 * wt); rm->h = (uint8_t)(fh - ft); rm->pal = (uint8_t)(w->nhouses & 3);
    }
    for(int y = y0; y < yb; y++){
      for(int k = 0; k < wt; k++){ set_cell(w, x + k, y, wall); set_cell(w, x + ww - 1 - k, y, wall); }
      if(ww > 13) set_cell(w, x + (ww >> 1), y, wall == MX_STEEL ? MX_STEEL : MX_WOOD);
    }
    for(int y = yb - 5; y < yb - 3; y++) if(y >= y0){ set_cell(w, x, y, MX_GLASS); set_cell(w, x + ww - 1, y, MX_GLASS); }
  }
  if(gable){ for(int k = 0; k < 7 && ww + 2 - 2 * k > 1; k++) rect_fill(w, x - 1 + k, top - 1 - k, ww + 2 - 2 * k, 1, roof); }
  else rect_fill(w, x - 1, top - 2, ww + 2, 2, roof);
  if(crenel) for(int k = 0; k < ww + 2; k += 2) set_cell(w, x - 1 + k, top - 3, roof);
  w->nhouses++;
}
static void house_at(MxWorld *w, int x, int g, int ww, int floors, int wall, int floor, int roof, int gable, int crenel){
  house_ex(w, x, g, ww, floors, 9, 1, 1, wall, floor, roof, gable, crenel);
}
static void house(MxWorld *w, int x, int ww, int floors, int wall, int floor, int roof, int gable, int crenel){
  house_at(w, x, MX_ROWS - 1, ww, floors, wall, floor, roof, gable, crenel);
}
/* a truncated sand pyramid (45 degree slopes are what sand can hold) */
static void mound(MxWorld *w, int x, int width, int height){
  for(int r = 0; r < height && width - 2 * r > 0; r++) rect_fill(w, x + r, MX_ROWS - 1 - r, width - 2 * r, 1, MX_SAND);
}
/* pneumatic tube: mouth (ax,ay) and nozzle (bx,by) in cells; the nozzle shoots straight along +x at 95 cells/s (the web game's 760 px/s) */
static void tube(MxWorld *w, real ax, real ay, real bx, real by){
  if(w->ntubes >= MX_MAX_TUBES) return;
  MxTube *t = &w->tubes[w->ntubes++];
  t->ax = ax; t->ay = ay; t->bx = bx; t->by = by; t->vx = R(95); t->vy = 0;
}
/* the hourglass of Hourglass Heights: bore half-width d rows from the neck, a 9-row neck, glass to just under the waist, steel below, sand above the neck */
static int hg_hw(int d){ int v = 3 + (d * 7) / 10; return v > 14 ? 14 : v; }
static void hourglass(MxWorld *w, int c, int rn, int top, int bot, int sand_top){
  for(int r = top; r <= bot; r++){
    int d = r > rn ? r - rn : rn - r; d = d > 4 ? d - 4 : 0;
    int hw = hg_hw(d), glass = r <= rn + 2, wm = glass ? MX_GLASS : MX_STEEL, th = glass ? 2 : 3;
    for(int k = 0; k < th; k++){ set_cell(w, c - hw - 1 - k, r, wm); set_cell(w, c + hw + k, r, wm); }
    if(r >= sand_top && r < rn - 4) for(int x = c - hw; x < c + hw; x++) set_cell(w, x, r, MX_SAND);
  }
}
static void tnt(MxWorld *w, int x, int y){ rect_fill(w, x, y - 2, 2, 2, MX_TNT); }
static void tgtr(MxWorld *w, int cx, int row, int kind, int range){
  if(w->ntargets >= MX_MAX_TARGETS) return;
  MxTarget *t = &w->targets[w->ntargets++];
  t->x = RI(cx) + R(0.5); t->y = RI(row) - R(0.875); t->vy = 0; t->t = 0; t->alive = 1;
  t->hp = t->hpmax = kind == LK_SHIELD ? 2 : kind == LK_BOSS ? 3 : 1; t->armor = kind == LK_SHIELD; t->cover = -RI(1); t->heal = RI(3);
  t->kind = (uint8_t)kind; t->hx = t->x; t->range = RI(range); t->face = rrand(w) < R(0.5) ? -1 : 1; t->cd = RI(2) + rrand(w) * 2;
}
static void tgtk(MxWorld *w, int cx, int row, int kind){ tgtr(w, cx, row, kind, 7); }
static void tgt(MxWorld *w, int cx, int row){ tgtk(w, cx, row, LK_NONE); }
static void room(MxWorld *w, int x, int y, int ww, int hh, int pal){
  if(w->nrooms >= MX_MAX_ROOMS) return;
  MxRoom *rm = &w->rooms[w->nrooms++];
  rm->x = (uint8_t)x; rm->y = (uint8_t)y; rm->w = (uint8_t)ww; rm->h = (uint8_t)hh; rm->pal = (uint8_t)(pal & 3);
}
static void pad(MxWorld *w, int x, int y, int ww){
  if(w->npads >= MX_MAX_PADS) return;
  MxPad *p = &w->pads[w->npads++]; p->x = (uint8_t)x; p->y = (uint8_t)y; p->w = (uint8_t)ww;
}

#include "trial_levels.h"
#include "contract_levels.h"
const char *mx_contract_brief(int level){return mx_is_contract(level)?MX_CONTRACTS[level-MX_CONTRACT_START].brief:"";}
int mx_contract_power(int level){return mx_is_contract(level)?MX_CONTRACTS[level-MX_CONTRACT_START].power:0;}
/* Only the selected contract touches the world. Tube coordinates are unsigned
   little-endian quarter-cells; all other arguments are whole cells. */
static real contract_quarter(const uint8_t *p){return RI(p[0]+256*p[1])/4;}
static void build_contract(MxWorld *w,int id){
  static const uint8_t kinds[]={LK_NONE,LK_WALKER,LK_THROWER,LK_BAT,LK_SHIELD,LK_SPRINTER,LK_BOSS,LK_HEALER};
  const MxContract *c=&MX_CONTRACTS[id];
  const uint8_t *p=MX_CONTRACT_OPS+c->start,*end=MX_CONTRACT_OPS+c->end;
  while(p<end){
    switch(*p++){
      case 1: house_ex(w,p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8],p[9],p[10],p[11]);p+=12;break;
      case 2: rect_fill(w,p[0],p[1],p[2],p[3],p[4]);p+=5;break;
      case 3: tnt(w,p[0],p[1]);p+=2;break;
      case 4: tgtr(w,p[0],p[1],kinds[p[2]],p[3]);p+=4;break;
      case 5: pad(w,p[0],p[1],p[2]);p+=3;break;
      case 6: tube(w,contract_quarter(p),contract_quarter(p+2),contract_quarter(p+4),contract_quarter(p+6));p+=8;break;
      case 7: mound(w,p[0],p[1],p[2]);p+=3;break;
      default:return;
    }
  }
  w->walk=c->walk;
}
static const char *NAMES[MX_TRIAL_START] = {
  "Suburban Eviction", "Duplex Dilemma", "Tower Block Tussle", "Castle Foreclosure", "Corporate Takeover",
  "Bouncy Castle", "Sandcastle Shakedown",
  "Glass House Party", "Steel Mill Standoff", "Twin Peaks", "Domino Drive", "Rubber Ducky Resort", "TNT Pyramid",
  "Skyscraper Special", "Bridge Troll", "Fort Knoxed", "Jenga Joe", "Moat Madness", "Glass Cannon", "Mandex Manor",
  "Special Delivery", "Hourglass Heights", "Walk-Up Wreckage", "Over the Top", "Needle Threader", "Collection Day", "Batter Up",
  "Leaning Loft", "Powder Keg Plaza", "Rubber Room", "Stairway to Eviction", "Sand Trap", "The Vault", "Triple Decker",
  "Glass Menagerie", "Penthouse Panic", "Mail Room Mayhem", "Rent Strike", "Sand Standoff", "Landlord HQ",
  /* chapter 3: the Wolfman */
  "Full Moon Rising", "Howling Heights", "Flea Market", "Fang Street", "Bad Moon Brick", "Wolf Pack Lofts", "Moonlit Mortgage", "Claw Foreclosure", "Growl Gardens", "Night Shift",
  "Tail Spin", "Lunar Lease", "Pelt Place", "The Long Howl", "Scratch Post Towers", "Fur Ball Plaza", "Silver Bullet Row", "Midnight Eviction", "Pack Leader Penthouse", "Alpha Landlord"};
static const int MEN[MX_TRIAL_START] = {5, 5, 6, 6, 7, 6, 7,  5, 7, 6, 6, 7, 6, 8, 8, 8, 7, 7, 6, 10,  6, 6, 4, 6, 6, 6, 6,  6, 6, 8, 8, 6, 7, 8, 6, 8,  6, 4, 7,  10,  5, 5, 5, 5, 5,  6, 6, 6, 6, 6,  7, 7, 7, 7, 7,  9, 9, 9, 9, 9};
const char *mx_level_name(int l){
  if(mx_is_contract(l))return MX_CONTRACTS[l-MX_CONTRACT_START].name;
  if(l<0 || l>=MX_NUM_LEVELS)return "Unknown Level";
  return l<MX_TRIAL_START?NAMES[l]:MX_TRIALS[l-MX_TRIAL_START].name;
}
static int level_men(int l){if(mx_is_contract(l))return MX_CONTRACTS[l-MX_CONTRACT_START].men;return l<MX_TRIAL_START?MEN[l]:MX_TRIALS[mx_trial_source_index(l)].men;}
/* Compact ROM-only guidance; each hint fits a 256-pixel DS banner. */
const char *mx_level_tactic(int l){
  static const char *const early[MX_CH3_START]={
    "HIT THE SHED FIRST - EVICT EVERY LANDLORD",
    "BREAK THE TALL TOWER'S WEAK FLOORS",
    "STONE FLOORS ARE TOUGH - USE TNT",
    "CRACK THE CASTLE'S STONE SUPPORTS",
    "STEEL WALLS ARE TOUGH - AIM AT BRICK",
    "RUBBER BOUNCES YOU - HIT THE ROOF",
    "DIG THE SAND TO DROP BOTH HOUSES",
    "GLASS SHATTERS - AIM FOR THE BASE",
    "TOPPLE THE STEEL STACK FROM ITS CAP",
    "BREAK THE BRIDGE TO SPLIT THE TOWERS",
    "START SMALL - DOMINO THE WOOD TOWERS",
    "BANK OFF RUBBER; SAND SHIFTS BELOW",
    "TNT IS BURIED IN THE PYRAMID'S BASE",
    "SKYSCRAPER: TARGET WOOD OR TNT",
    "BRIDGE DECK: CUT THE SUPPORT PIERS",
    "FORT KNOXED: FIND A WEAK ENTRY",
    "JENGA JOE: REMOVE A SUPPORT PILLAR",
    "KNOCK THE KEEP INTO THE SAND MOAT",
    "GLASS CANNON: SHATTER THE BASE",
    "MANDEX MANOR: TWO BRIDGES TO DROP",
    "USE AIR TUBES TO ENTER THE VAULT",
    "HIT THE WOODEN PLUG - RELEASE SAND",
    "LAND AND WALK - JUMP ON PINK PADS",
    "LOB HIGH OVER THE STEEL CURTAIN",
    "THREAD THE GAPS IN THE STEEL WALL",
    "PATROLLING LANDLORDS: LEAD YOUR SHOT",
    "BAT GUARDS SWAT SLOW SHOTS - HIT HARD",
    "BREAK THE BEANPOLE'S LOWER FLOORS",
    "TNT TOWERS CAN START CHAIN REACTIONS",
    "BANK A SHOT OFF RUBBER FOR A BONUS",
    "HIT THE STEPS FROM BELOW AND ABOVE",
    "SAND SUPPORTS THE VILLA - DIG IT OUT",
    "STEEL VAULT: BREAK THE WOODEN LID",
    "BRIDGE FLOORS DROP WHEN PIERS BREAK",
    "GLASS TOWERS SHATTER WITH CHAIN HITS",
    "BREAK THE COLUMN UNDER THE PENTHOUSE",
    "USE TUBES OR THREAD THE MAIL SLOTS",
    "PARRY CASES FOR +150 AND +1S",
    "BREAK THE SAND TANK ABOVE THE FIGHT",
    "THREE DISTRICTS - CLEAR EVERY LANDLORD"
  };
  static const char *const annex[4]={
    "GLASS BOOTH: HIT THE LOWER TNT", "RUBBER SHELF: CUSHION FALLING TNT",
    "SAND HOPPER: DROP THE SAND", "TAX BUNKER: BREAK THE ROOF"
  };
  static const char *const alley[4]={
    "NIGHT ALLEY: SHATTER THE SIGNAL", "NIGHT ALLEY: BANK OFF THE RUBBER",
    "NIGHT ALLEY: DUMP THE SANDBAGS", "NIGHT ALLEY: CRACK THE GLASS ROOF"
  };
  if(mx_is_contract(l))return MX_CONTRACTS[l-MX_CONTRACT_START].tip;
  if(l<0 || l>=MX_NUM_LEVELS)return "EVICT EVERY LANDLORD";
  if(l>=MX_TRIAL_START)return MX_TRIALS[l-MX_TRIAL_START].tip;
  if(l<MX_CH3_START)return early[l];
  int i=l-MX_CH3_START;
  if(i==0)return "WOLFMAN: LANDLORDS HAVE HEALTH BARS";
  if(i==5)return "SHIELD GUARDS: HIT FROM BEHIND";
  if(i==10)return "HEALERS: STOP THEM FIRST";
  if(i==15)return "BOSSES: WATCH FOR DOUBLE THROWS";
  return i>=8?alley[i%4]:annex[i%4];
}


/* ---- chapter 3 (the Wolfman): 20 levels built from two or three houses each, exactly as the web game's generator does (same formulas, same order) ---- */
static void build_ch3(MxWorld *w, int i){
  static const int MAT[5][2] = {{MX_WOOD, MX_WOOD}, {MX_BRICK, MX_WOOD}, {MX_STONE, MX_WOOD}, {MX_STEEL, MX_BRICK}, {MX_GLASS, MX_STONE}};
  static const uint8_t KINDS[4][5] = {
    {LK_WALKER, LK_THROWER, LK_BAT, 0, 0}, {LK_WALKER, LK_SHIELD, LK_SPRINTER, LK_THROWER, 0},
    {LK_SHIELD, LK_SPRINTER, LK_HEALER, LK_BAT, LK_THROWER}, {LK_BOSS, LK_SHIELD, LK_HEALER, LK_SPRINTER, LK_THROWER}};
  static const int NK[4] = {3, 4, 5, 5};
  int tier = i / 5 > 3 ? 3 : i / 5;
  struct { int x, w, floors, fh; } H[3] = {
    {48 + (i % 3) * 4, 8 + (i % 4) * 2, 2 + (i % 4), 8 + (i % 3)},
    {80 + (i % 2) * 4, 10 + (i % 5) * 2, 2 + ((i + 1) % 4), 9 + (i % 2)},
    {108, 8, 2 + (i % 3), 8}};
  const int *M[3] = {MAT[i % 5], MAT[(i * 2 + 1) % 5], MAT[(i * 3 + 2) % 5]};
  int nh = i >= 8 ? 3 : 2;
  for(int k = 0; k < nh; k++){
    int wall = M[k][0], floor = M[k][1];
    house_ex(w, H[k].x, MX_ROWS - 1, H[k].w, H[k].floors, H[k].fh, wall == MX_STEEL ? 2 : 1, 1, wall, floor, floor == MX_WOOD ? MX_WOOD : MX_STONE, 0, 0);
    for(int f = 0; f < H[k].floors; f++){
      int row = MX_ROWS - 1 - f * H[k].fh;
      int cx = f == 0 ? H[k].x + H[k].w - 3 : H[k].w > 13 ? H[k].x + 3 + ((f & 1) ? H[k].w - 7 : 0) : H[k].x + (H[k].w >> 1) + ((f * 3 + k) % 3 - 1);
      int kind = ((f + k + i) % 3 == 0 && i < 5) ? LK_NONE : KINDS[tier][(f * 2 + k + i) % NK[tier]];
      int rg = (H[k].w >> 1) - 3; rg = rg > 6 ? 6 : rg; if(rg < 2) rg = 2;
      if((f == H[k].floors - 1 && k == 0) || f == 0 || (f + k + i) % 2 == 0) tgtr(w, cx, row, kind, rg);
    }
    tnt(w, H[k].x + 2, MX_ROWS - 1);
  }
  if(w->ntargets < 4) tgtr(w, H[0].x + 3, MX_ROWS - 1 - H[0].fh, LK_WALKER, 2);
  /* Wolfman street encounters: the formerly empty gap between the first
     two buildings now houses a small destructible tactical landmark.
     Layouts cycle through glass, ricochet, sand-drop and fortified designs.
     The 8-cell footprint always fits the smallest 12-cell gap. No new
     pools, simulation ticks, assets, or changes to saved level indices. */
  {
    int gap = H[1].x - (H[0].x + H[0].w);
    int ax = H[0].x + H[0].w + (gap - 8) / 2;
    switch(i % 4){
    case 0: /* glass tollhouse: pop the ground-floor keg to evict a thrower */
      house_ex(w, ax, MX_ROWS - 1, 8, 2, 8, 1, 1, MX_GLASS, MX_WOOD, MX_WOOD, 0, 0);
      tnt(w, ax + 2, 59);
      tgtr(w, ax + 4, 51, LK_THROWER, 2);
      break;
    case 1: /* rubber customs kiosk: rebound from its sides, break its roof */
      house_ex(w, ax, MX_ROWS - 1, 8, 2, 8, 1, 1, MX_RUBBER, MX_WOOD, MX_WOOD, 0, 0);
      /* Two purpose-made crash cushions for loose moving TNT; the shared
         physics already dampens TNT collisions against rubber. */
      rect_fill(w, ax + 2, 51, 4, 1, MX_RUBBER);
      rect_fill(w, ax + 2, MX_ROWS - 1, 4, 1, MX_RUBBER);
      tnt(w, ax + 2, 51);
      tgtr(w, ax + 4, 59, tier ? LK_SPRINTER : LK_WALKER, 2);
      break;
    case 2: /* sand hopper: TNT pin in the upper floor releases the payload */
      house_ex(w, ax, MX_ROWS - 1, 8, 2, 8, 1, 1, MX_GLASS, MX_WOOD, MX_WOOD, 0, 0);
      /* Sand-filled lower sill can stop a charge without igniting it. */
      rect_fill(w, ax + 2, MX_ROWS - 1, 4, 1, MX_SAND);
      rect_fill(w, ax + 1, 44, 6, 7, MX_SAND);
      tnt(w, ax + 3, 51);
      tgtr(w, ax + 4, 59, LK_WALKER, 2);
      break;
    default: /* stone-capped tax bunker: an armored landlord upstairs */
      house_ex(w, ax, MX_ROWS - 1, 8, 2, 8, 1, 1, MX_BRICK, MX_WOOD, MX_STONE, 0, 0);
      tnt(w, ax + 2, 59);
      tgtr(w, ax + 4, 51, tier ? LK_SHIELD : LK_BAT, 2);
      break;
    }
  }
  /* The last 12 Wolfman stages gain a second four-cell booth in the
     gap between houses two and three (minimum gap six cells).
     No additional enemies, runtime arrays, or frame passes. */
  if(nh==3){
    int gap=H[2].x-(H[1].x+H[1].w);
    if(gap>=6){
      int bx=H[1].x+H[1].w+(gap-4)/2;
      switch(i%4){
      case 0: /* glass signal booth with an interior TNT keg */
        house_ex(w,bx,MX_ROWS-1,4,1,7,1,1,MX_GLASS,MX_WOOD,MX_GLASS,0,0);
        rect_fill(w,bx+1,48,2,2,MX_GLASS);
        tnt(w,bx+1,59);
        break;
      case 1: /* rubber spring gate with a safe TNT crash mat */
        house_ex(w,bx,MX_ROWS-1,4,1,7,1,1,MX_RUBBER,MX_WOOD,MX_WOOD,0,0);
        rect_fill(w,bx+1,59,2,1,MX_RUBBER);
        rect_fill(w,bx+1,49,2,1,MX_RUBBER);
        tnt(w,bx+1,59);
        break;
      case 2: /* sandbag spill station: real soft falling material */
        house_ex(w,bx,MX_ROWS-1,4,1,7,1,1,MX_GLASS,MX_WOOD,MX_WOOD,0,0);
        rect_fill(w,bx+1,56,2,3,MX_SAND);
        rect_fill(w,bx+1,48,2,2,MX_SAND);
        tnt(w,bx+1,56);
        break;
      default: /* steel gate, glass weak roof */
        house_ex(w,bx,MX_ROWS-1,4,1,7,1,1,MX_STEEL,MX_WOOD,MX_GLASS,0,0);
        rect_fill(w,bx+1,48,2,2,MX_STEEL);
        tnt(w,bx+1,59);
        break;
      }
    }
  }
}

/* Decode only the chosen trial into the existing world, no allocation or
 * raw maps resident in the console's working memory. */
static void build_trial(MxWorld *w,int index){
  const MxTrialLevel *t=&MX_TRIALS[index];
  const uint8_t *p=MX_TRIAL_DATA+t->rect_off;
  for(int i=0;i<t->rect_n;i++,p+=5)rect_fill(w,p[0],p[1],p[2],p[3],p[4]);
  p=MX_TRIAL_DATA+t->room_off;
  for(int i=0;i<t->room_n;i++,p+=5)room(w,p[0],p[1],p[2],p[3],p[4]);
  p=MX_TRIAL_DATA+t->target_off;
  for(int i=0;i<t->target_n;i++,p+=4){
    /* MXTRIAL1 uses 6=healer and 7=boss, opposite to the native LK_* enum.
       Translate before construction so starting HP and AI agree with web. */
    int kind=p[2]==6?LK_HEALER:p[2]==7?LK_BOSS:p[2];
    tgtr(w,p[0],p[1],kind,p[3]);
  }
  p=MX_TRIAL_DATA+t->pad_off;
  for(int i=0;i<t->pad_n;i++,p+=3)pad(w,p[0],p[1],p[2]);
  p=MX_TRIAL_DATA+t->tube_off;
  for(int i=0;i<t->tube_n;i++,p+=4)tube(w,RI(p[0]),RI(p[1]),RI(p[2]),RI(p[3]));
  w->walk=t->walk;
}
static void build(MxWorld *w, int l){
  if(mx_is_contract(l)){build_contract(w,l-MX_CONTRACT_START);return;}
  if(l>=MX_TRIAL_START){build_trial(w,mx_trial_source_index(mx_stage_source(l,w->district)));return;}
  if(l >= MX_CH3_START){ build_ch3(w, l - MX_CH3_START); return; }
  const int W_ = MX_WOOD, B = MX_BRICK, S = MX_STONE, ST = MX_STEEL, RU = MX_RUBBER;
  switch(l){
  /* levels 0-19: the same layouts as the web game (house_ex args: x, ground row, width, floors, floor height, wall thickness, slab thickness, wall, floor, roof, gable, crenel) */
#define HX(x, g, ww, fl, fh, wt, ft, wl, fo, ro, ga, cr) house_ex(w, x, g, ww, fl, fh, wt, ft, wl, fo, ro, ga, cr)
#define GR (MX_ROWS - 1)
  case 0:       /* wide low house + a little wooden shed */
    HX(74, GR, 18, 2, 8, 1, 1, B, W_, W_, 1, 0); HX(60, GR, 8, 1, 8, 1, 1, W_, W_, W_, 0, 0);
    tgt(w, 64, 59); tgt(w, 80, 59); tgt(w, 89, 51); tnt(w, 85, 59); break;
  case 1:       /* a tall skinny wooden tower beside a long low brick block */
    HX(55, GR, 8, 3, 11, 1, 1, W_, W_, W_, 1, 0); HX(70, GR, 26, 2, 7, 2, 1, B, W_, B, 0, 0);
    tgt(w, 59, 59); tgt(w, 59, 48); tgt(w, 59, 37); tgt(w, 76, 59); tgt(w, 90, 52); tnt(w, 84, 59); tnt(w, 57, 48); break;
  case 2:       /* seven squat floors with double-thick stone slabs */
    HX(60, GR, 10, 2, 9, 1, 1, W_, W_, W_, 1, 0); HX(80, GR, 14, 7, 7, 1, 2, B, S, S, 0, 0);
    tgt(w, 64, 59); tgt(w, 65, 50); tgt(w, 85, 59); tgt(w, 90, 45); tgt(w, 84, 31); tgt(w, 90, 17); tnt(w, 88, 31); tnt(w, 90, 52); break;
  case 3:       /* 2-cell stone walls and slabs: a long keep between tall slim towers */
    HX(52, GR, 8, 5, 9, 2, 2, S, S, S, 1, 0); HX(64, GR, 26, 3, 8, 2, 2, S, S, S, 0, 1); HX(92, GR, 8, 4, 9, 2, 2, S, S, S, 1, 0);
    tgt(w, 55, 41); tgt(w, 68, 59); tgt(w, 74, 51); tgt(w, 84, 59); tgt(w, 95, 32); tgt(w, 55, 23); tnt(w, 80, 59); tnt(w, 70, 43); break;
  case 4:       /* steel office on chunky stone slabs, plus a brick annex */
    HX(50, GR, 12, 3, 9, 1, 1, B, W_, B, 1, 0); HX(64, GR, 6, 4, 8, 1, 1, B, B, B, 0, 0); HX(76, GR, 20, 5, 8, 1, 2, ST, S, ST, 0, 0);
    tgt(w, 55, 59); tgt(w, 58, 50); tgt(w, 67, 43); tgt(w, 80, 59); tgt(w, 90, 51); tgt(w, 84, 43); tgt(w, 92, 35); tgt(w, 82, 27);
    tnt(w, 88, 59); tnt(w, 80, 35); tnt(w, 92, 27); break;
  case 5:       /* rubber walls: the man rebounds, so come in through the wooden roofs or use TNT */
    HX(52, GR, 16, 3, 8, 2, 1, RU, W_, W_, 1, 0); HX(76, GR, 12, 5, 7, 1, 2, RU, B, W_, 0, 0);
    tgt(w, 58, 59); tgt(w, 63, 51); tgt(w, 58, 43); tgt(w, 80, 59); tgt(w, 84, 52); tgt(w, 80, 45); tgt(w, 84, 31);
    tnt(w, 62, 59); tnt(w, 84, 38); break;
  case 6:       /* a deep sand mound under a squat stone house, a shallow one under a tall brick tower: dig out the foundations */
    mound(w, 44, 34, 10); HX(54, 49, 12, 2, 8, 2, 1, S, W_, S, 1, 0);
    mound(w, 84, 32, 8);  HX(92, 51, 14, 3, 7, 1, 1, B, W_, W_, 1, 0);
    tgt(w, 62, 49); tgt(w, 58, 41); tgt(w, 96, 51); tgt(w, 100, 44); tgt(w, 96, 37); tgt(w, 80, 59); tnt(w, 60, 49); tnt(w, 100, 51); break;
  case 7:       /* glass tower of low floors, and a wide glass hall on thick stone slabs */
    HX(58, GR, 10, 6, 6, 1, 1, MX_GLASS, W_, W_, 0, 0); HX(80, GR, 18, 2, 12, 1, 3, MX_GLASS, S, S, 0, 0);
    tgt(w, 62, 59); tgt(w, 64, 53); tgt(w, 62, 41); tgt(w, 63, 29); tgt(w, 86, 59); tgt(w, 92, 47); tgt(w, 84, 47);
    tnt(w, 66, 59); tnt(w, 90, 59); break;
  case 8:       /* thick steel mill, a tall steel smokestack with a wooden cap, a long low brick shed */
    HX(60, GR, 16, 3, 9, 2, 2, ST, B, W_, 0, 0); rect_fill(w, 82, 26, 4, 34, ST); rect_fill(w, 80, 24, 8, 2, W_);
    HX(90, GR, 14, 1, 8, 1, 1, B, W_, W_, 0, 0);
    tgt(w, 65, 59); tgt(w, 70, 50); tgt(w, 65, 41); tgt(w, 68, 30); tgt(w, 84, 24); tgt(w, 95, 59); tgt(w, 97, 49);
    tnt(w, 66, 50); tnt(w, 72, 41); tnt(w, 98, 59); break;
  case 9:       /* a slim brick spire and a broad stone block, joined by a double-thick wooden bridge */
    HX(54, GR, 8, 6, 8, 2, 1, B, W_, B, 0, 0); HX(88, GR, 12, 4, 10, 1, 1, S, W_, S, 0, 0); rect_fill(w, 62, 27, 26, 2, W_);
    tgt(w, 58, 59); tgt(w, 58, 43); tgt(w, 58, 19); tgt(w, 75, 27); tgt(w, 93, 49); tgt(w, 94, 29); tnt(w, 76, 27); tnt(w, 58, 35); break;
  case 10: {    /* five wooden towers growing in width and height: topple the little one */
    static const int D[5][3] = {{48, 4, 2}, {55, 5, 3}, {63, 6, 4}, {72, 7, 5}, {82, 8, 6}};
    for(int k = 0; k < 5; k++) HX(D[k][0], GR, D[k][1], D[k][2], 8, 1, 1, W_, W_, W_, 0, 0);
    tgt(w, 49, 59); tgt(w, 57, 43); tgt(w, 66, 35); tgt(w, 75, 27); tgt(w, 85, 59); tgt(w, 85, 35); break; }
  case 11:      /* two big dunes under bouncy walls: nothing here wants to stay still */
    mound(w, 46, 38, 11); HX(56, 48, 16, 3, 7, 2, 1, RU, W_, W_, 1, 0);
    mound(w, 88, 26, 9);  HX(97, 50, 10, 3, 8, 2, 1, B, W_, W_, 0, 0);
    tgt(w, 60, 48); tgt(w, 66, 41); tgt(w, 60, 34); tgt(w, 101, 50); tgt(w, 101, 34); tgt(w, 103, 42);
    tnt(w, 66, 48); tnt(w, 103, 50); break;
  case 12:      /* a four-tier ziggurat with powder kegs buried in the two lower tiers */
    rect_fill(w, 50, 54, 44, 6, B); rect_fill(w, 56, 49, 32, 5, S); rect_fill(w, 62, 45, 20, 4, B); rect_fill(w, 68, 42, 8, 3, W_);
    rect_fill(w, 64, 56, 16, 3, MX_TNT); rect_fill(w, 68, 51, 8, 3, MX_TNT); tnt(w, 60, 49);
    tgt(w, 53, 54); tgt(w, 91, 54); tgt(w, 58, 49); tgt(w, 85, 49); tgt(w, 64, 45); tgt(w, 71, 42); break;
  case 13:      /* seven floors of 2-thick stone walls and steel slabs, next to a tall-roomed brick house */
    HX(72, GR, 16, 7, 7, 2, 2, S, ST, ST, 0, 0); HX(52, GR, 10, 3, 10, 1, 1, B, W_, W_, 1, 0);
    tgt(w, 76, 59); tgt(w, 84, 52); tgt(w, 76, 45); tgt(w, 84, 38); tgt(w, 76, 31); tgt(w, 84, 24); tgt(w, 56, 59); tgt(w, 58, 39);
    tnt(w, 80, 52); tnt(w, 80, 31); tnt(w, 58, 49); break;
  case 14:      /* fat stone piers, a 3-thick wooden deck; landlords on the deck and more in the brick hut under it */
    rect_fill(w, 56, 34, 8, 26, S); rect_fill(w, 98, 34, 8, 26, S); rect_fill(w, 56, 32, 50, 3, W_);
    HX(72, GR, 18, 2, 9, 2, 1, B, W_, W_, 0, 0);
    tgt(w, 66, 32); tgt(w, 80, 32); tgt(w, 94, 32); tgt(w, 77, 59); tgt(w, 85, 50); tnt(w, 88, 32); tnt(w, 62, 32); tnt(w, 80, 50); break;
  case 15:      /* a keep with 3-thick steel walls between a tall slim tower and a short fat one */
    HX(62, GR, 26, 2, 10, 3, 2, ST, S, ST, 0, 1); HX(50, GR, 10, 5, 8, 2, 2, S, S, S, 0, 1); HX(90, GR, 10, 4, 9, 2, 2, S, S, S, 0, 1);
    tgt(w, 68, 59); tgt(w, 78, 59); tgt(w, 72, 49); tgt(w, 80, 49); tgt(w, 55, 43); tgt(w, 55, 27); tgt(w, 95, 32);
    tnt(w, 72, 59); tnt(w, 76, 49); tnt(w, 94, 41); break;
  case 16:      /* long thin wooden slabs and short fat brick slabs on columns of different widths: pull the right one */
    for(int r = 0; r < 9; r++){
      int y = MX_ROWS - 1 - r * 5, th = (r & 1) ? 2 : 1;
      if(th == 1) rect_fill(w, 62, y, 30, 1, W_); else rect_fill(w, 66, y - 1, 22, 2, B);
      if(r < 8){
        int cw = (r & 1) ? 2 : 3, xa = (r & 1) ? 68 : 64, xb = (r & 1) ? 85 : 88, cm = (r & 1) ? W_ : B;
        rect_fill(w, xa, y - 4, cw, 4 - (th - 1), cm); rect_fill(w, xb, y - 4, cw, 4 - (th - 1), cm);
        if(r % 3 == 1) rect_fill(w, 76, y - 4, 2, 3, S);
      }
    }
    tgt(w, 70, 59); tgt(w, 80, 49); tgt(w, 72, 39); tgt(w, 84, 29); tgt(w, 76, 19); tnt(w, 78, 59); tnt(w, 70, 39); break;
  case 17:      /* a wide sand moat bank: knock the stone keep and the tall brick hall into the sand */
    mound(w, 44, 64, 10); HX(58, 49, 14, 3, 8, 2, 2, S, W_, S, 0, 1); HX(78, 49, 16, 2, 10, 1, 1, B, W_, W_, 1, 0);
    tgt(w, 62, 49); tgt(w, 67, 41); tgt(w, 62, 33); tgt(w, 82, 49); tgt(w, 88, 39); tgt(w, 75, 50); tnt(w, 66, 49); tnt(w, 86, 49); break;
  case 18:      /* a 40-wide glass skyscraper on a stone plinth, 2-thick wooden slabs */
    rect_fill(w, 56, 50, 48, 10, S); HX(60, 49, 40, 4, 8, 1, 2, MX_GLASS, W_, ST, 0, 0);
    tgt(w, 66, 49); tgt(w, 74, 49); tgt(w, 94, 49); tgt(w, 70, 41); tgt(w, 90, 33); tgt(w, 88, 25); tnt(w, 84, 49); tnt(w, 84, 41); break;
  case 19:      /* the finale: slim brick spire, wide stone hall, tall glass tower, two bridges */
    HX(46, GR, 8, 5, 8, 2, 1, B, W_, W_, 1, 0); HX(60, GR, 28, 4, 9, 2, 2, S, ST, S, 0, 1); HX(92, GR, 12, 6, 7, 1, 2, MX_GLASS, S, ST, 0, 0);
    rect_fill(w, 54, 41, 6, 1, W_); rect_fill(w, 88, 32, 4, 2, W_);
    tgt(w, 49, 59); tgt(w, 50, 43); tgt(w, 65, 59); tgt(w, 78, 59); tgt(w, 68, 50); tgt(w, 82, 41); tgt(w, 72, 32); tgt(w, 96, 52); tgt(w, 99, 38); tgt(w, 95, 24);
    tnt(w, 72, 50); tnt(w, 98, 59); tnt(w, 64, 41); break;
  /* chapter 2: the new mechanics that fit the consoles (pneumatic tubes, a sand flood, two pure-slingshot puzzles) */
  case 20:      /* a 3-storey steel vault nothing can plow into; three balloon-held pneumatic tubes post you inside */
    HX(62, GR, 34, 3, 12, 3, 3, ST, ST, ST, 0, 0);
    for(int f = 0; f < 3; f++){ int yb = 59 - f * 12; for(int y = yb - 9; y < yb; y++) set_cell(w, 79, y, 0); }   /* house_ex adds a centre partition when w > 13: the tube shot needs a clear room */
    { static const int FL[3] = {59, 47, 35}; for(int k = 0; k < 3; k++){ tgt(w, 71, FL[k]); tgt(w, 79, FL[k]); tgt(w, 87, FL[k]); tnt(w, 91, FL[k]); } }
    tube(w, R(37.5), R(42.5), R(68.25), R(57)); tube(w, R(51.25), R(29.5), R(68.25), R(45)); tube(w, R(41.25), R(19), R(68.25), R(33)); break;
  case 21:      /* a glass hourglass of sand over a steel bulb with three landlords in it: pop the wooden plug in the neck and the flood does the rest */
    hourglass(w, 80, 36, 14, 58, 14); rect_fill(w, 63, 59, 34, 1, ST); rect_fill(w, 63, 11, 34, 3, ST);
    rect_fill(w, 77, 32, 6, 7, W_); tnt(w, 79, 35); tnt(w, 79, 38);
    tgt(w, 72, 59); tgt(w, 80, 59); tgt(w, 88, 59);
    HX(44, GR, 12, 2, 8, 1, 1, B, W_, W_, 0, 0); tgt(w, 48, 59); tgt(w, 48, 51);
    HX(106, GR, 9, 4, 8, 1, 1, W_, W_, W_, 1, 0); tgt(w, 110, 59); tgt(w, 110, 35); break;
  case 22: {    /* walk-up wreckage: a 4-storey block you clear ON FOOT (the man lands on his feet), zig-zag: in at the front door, a pink pad at the far end of each floor boings you up its shaft */
    static const int PT[3] = {71, 83, 95}, PADS[3][2] = {{100, 0}, {60, 1}, {100, 2}};
    static const uint8_t DR[4][3] = {{0,1,0},{1,0,1},{0,1,1},{1,0,1}};      /* which partition doorways have a wooden door in them, per floor */
    static const int TG[11][2] = {{77,59},{89,59},{89,49},{77,49},{67,49},{67,39},{80,39},{90,39},{90,29},{77,29},{65,29}};
    const int g = 59, fh = 10, ft = 2, X = 58, Wd = 48, F = 4;
    w->walk = 1;
    rect_fill(w, X, g, Wd, 1, S);
    for(int f = 1; f <= F; f++) rect_fill(w, X - (f == F), g - f * fh, Wd + (f == F ? 2 : 0), ft, f == F ? B : W_);
    for(int k = 0; k < Wd + 2; k += 2) set_cell(w, X - 1 + k, g - F * fh - 1, B);
    for(int f = 0; f < F; f++){
      int yb = g - f * fh, y0 = yb - fh + ft, wm = f ? W_ : B;
      rect_fill(w, X, y0, 2, fh - ft, wm); rect_fill(w, X + Wd - 2, y0, 2, fh - ft, wm); room(w, X + 2, y0, Wd - 4, fh - ft, f);
      for(int pi = 0; pi < 3; pi++){ rect_fill(w, PT[pi], y0, 1, fh - ft, B); rect_fill(w, PT[pi], yb - 7, 1, 7, DR[f][pi] ? W_ : 0); }
      if(f == 0) rect_fill(w, X, y0, 2, 8, 0); else rect_fill(w, X, yb - 6, 2, 3, MX_GLASS);
      rect_fill(w, X + Wd - 2, yb - 6, 2, 3, MX_GLASS);
    }
    for(int k = 0; k < 3; k++){
      int c = PADS[k][0], f = PADS[k][1], yb = g - f * fh, ys = g - (f + 1) * fh;
      rect_fill(w, c, ys, 4, ft, 0); room(w, c, ys, 4, ft, f + 1);             /* the shaft through the slab above, and the pad under it */
      rect_fill(w, c, yb - 1, 4, 1, RU); pad(w, c, yb - 1, 4);
    }
    for(int k = 0; k < 11; k++) tgt(w, TG[k][0], TG[k][1]);
    tnt(w, 82, 59); tnt(w, 84, 49); tnt(w, 86, 39); tnt(w, 70, 29); break; }
  case 23:      /* a 27-tall steel wall with a stepped foot, and a wooden hut + tower behind it: only a high arc drops in */
    rect_fill(w, 50, 33, 5, 27, ST); rect_fill(w, 46, 48, 4, 12, ST); rect_fill(w, 43, 54, 3, 6, ST);
    HX(60, GR, 12, 2, 8, 1, 1, W_, W_, W_, 0, 0); HX(84, GR, 9, 4, 8, 1, 1, W_, W_, W_, 0, 0);
    tgt(w, 64, 59); tgt(w, 68, 59); tgt(w, 65, 51); tgt(w, 88, 59); tgt(w, 88, 43); tgt(w, 88, 35); tnt(w, 70, 59); tnt(w, 90, 43); break;
  case 24:      /* a full-height steel curtain with a 7-high slot per floor, and a wooden house behind with two landlords on each floor */
    rect_fill(w, 62, 8, 5, 52, ST); rect_fill(w, 58, 50, 4, 10, ST);
    HX(67, GR, 26, 3, 12, 1, 1, W_, W_, W_, 0, 0);
    for(int f = 0; f < 3; f++){ int yb = 59 - f * 12; rect_fill(w, 62, yb - 9, 5, 7, 0); tgt(w, 73, yb); tgt(w, 86, yb); tnt(w, 90, yb); } break;
  case 25:      /* collection day: a three-tier wooden scaffold, open at the sides, a walker pacing each half-deck */
    rect_fill(w, 62, 59, 37, 1, W_); rect_fill(w, 62, 47, 37, 2, W_); rect_fill(w, 62, 35, 37, 2, W_);
    for(int k = 0; k < 2; k++){ int y = k ? 37 : 49; rect_fill(w, 62, y, 1, k ? 12 : 10, W_); rect_fill(w, 80, y, 2, 12, W_); rect_fill(w, 98, y, 1, 12, W_); }
    rect_fill(w, 62, 24, 37, 2, W_); rect_fill(w, 62, 26, 1, 9, W_); rect_fill(w, 98, 26, 1, 9, W_);
    tgtk(w, 70, 59, LK_WALKER); tgtk(w, 90, 59, LK_WALKER); tgtk(w, 70, 47, LK_WALKER); tgtk(w, 90, 47, LK_WALKER); tgtk(w, 72, 35, LK_WALKER); tgt(w, 90, 35); tnt(w, 81, 59); break;
  case 26:      /* batter up: two bat landlords guard a wooden fort, two throwers inside lob briefcases at the sling through cut windows */
    HX(66, GR, 26, 3, 12, 1, 1, W_, W_, W_, 0, 0);
    rect_fill(w, 66, 38, 1, 7, 0); rect_fill(w, 66, 26, 1, 7, 0);
    tgtk(w, 61, 59, LK_BAT); tgtk(w, 64, 59, LK_BAT); tgt(w, 78, 59); tgtk(w, 72, 47, LK_THROWER); tgtk(w, 72, 35, LK_THROWER); tgt(w, 86, 35); tnt(w, 88, 47); tnt(w, 86, 59); break;
  case 27:      /* a six-floor wooden beanpole next to a brick cottage */
    house(w, 66, 8, 6, W_, W_, W_, 0, 0); house(w, 82, 12, 2, B, W_, W_, 1, 0);
    tgt(w, 70, 59); tgt(w, 70, 41); tgt(w, 70, 23); tgt(w, 70, 14); tgt(w, 86, 59); tgt(w, 90, 50); tnt(w, 72, 50); tnt(w, 88, 59); break;
  case 28:      /* three cottages with two towers of TNT between them */
    for(int k = 0; k < 3; k++) house(w, 50 + k * 18, 10, 2, B, W_, W_, 1, 0);
    rect_fill(w, 62, 52, 4, 8, MX_TNT); rect_fill(w, 80, 52, 4, 8, MX_TNT);
    tgt(w, 54, 59); tgt(w, 56, 50); tgt(w, 72, 59); tgt(w, 74, 50); tgt(w, 90, 59); tgt(w, 92, 50); tgt(w, 102, 60); break;
  case 29:      /* a big bouncy hall: come in through the wooden roof */
    house(w, 60, 30, 3, RU, W_, W_, 0, 0);
    tgt(w, 66, 59); tgt(w, 84, 59); tgt(w, 70, 50); tgt(w, 82, 50); tgt(w, 68, 41); tgt(w, 80, 41); tnt(w, 78, 59); tnt(w, 64, 50); tnt(w, 86, 41); break;
  case 30:      /* a landlord on every step */
    for(int k = 0; k < 6; k++){ rect_fill(w, 52 + k * 8, 60 - (k + 1) * 5, 8, (k + 1) * 5, (k & 1) ? B : W_); tgt(w, 56 + k * 8, 60 - (k + 1) * 5); if(k > 1) rect_fill(w, 55 + k * 8, 56, 2, 4, MX_TNT); }
    tnt(w, 102, 60); tnt(w, 48, 60); break;
  case 31:      /* a glass villa on top of a dune */
    mound(w, 50, 50, 14); house_at(w, 67, 45, 16, 3, MX_GLASS, W_, W_, 1, 0);
    tgt(w, 71, 45); tgt(w, 79, 45); tgt(w, 72, 36); tgt(w, 78, 27); tgt(w, 46, 60); tgt(w, 104, 60); tnt(w, 75, 45); break;
  case 32:      /* steel walls, wooden lid, fireworks inside */
    house(w, 64, 22, 2, ST, W_, W_, 0, 0); house(w, 92, 8, 1, W_, W_, W_, 1, 0);
    tgt(w, 68, 59); tgt(w, 82, 59); tgt(w, 72, 50); tgt(w, 80, 50); tgt(w, 96, 59); tnt(w, 70, 59); tnt(w, 80, 59); tnt(w, 77, 50); break;
  case 33:      /* three wooden decks between two stone pillars */
    rect_fill(w, 58, 24, 5, 36, S); rect_fill(w, 97, 24, 5, 36, S);
    rect_fill(w, 58, 46, 44, 2, W_); rect_fill(w, 58, 34, 44, 2, W_); rect_fill(w, 58, 22, 44, 2, W_);
    tgt(w, 70, 46); tgt(w, 88, 46); tgt(w, 74, 34); tgt(w, 84, 34); tgt(w, 80, 22); tgt(w, 66, 22); tgt(w, 80, 60);
    tnt(w, 79, 46); tnt(w, 92, 34); tnt(w, 70, 22); break;
  case 34:      /* four glass towers */
    for(int k = 0; k < 4; k++) house(w, 50 + k * 13, 9, 3 + (k & 1), MX_GLASS, MX_GLASS, MX_GLASS, 0, 0);
    tgt(w, 54, 59); tgt(w, 54, 41); tgt(w, 67, 50); tgt(w, 67, 32); tgt(w, 80, 59); tgt(w, 80, 41); tgt(w, 93, 50); tgt(w, 93, 32);
    tnt(w, 56, 50); tnt(w, 82, 50); break;
  case 35:      /* a brick penthouse on a steel tray on one stone column */
    rect_fill(w, 72, 30, 8, 30, S); rect_fill(w, 62, 28, 28, 2, ST);
    house_at(w, 64, 27, 24, 2, B, W_, W_, 1, 0); house(w, 96, 10, 1, W_, W_, W_, 0, 0);
    tgt(w, 69, 27); tgt(w, 84, 27); tgt(w, 72, 18); tgt(w, 82, 18); tgt(w, 100, 59); tgt(w, 54, 60); tnt(w, 78, 27); tnt(w, 79, 18); break;
  case 36:      /* mail room mayhem: a 2-storey steel vault with a 7-high slot cut in the front of every floor and a briefcase thrower behind it, two tubes post you inside */
    HX(62, GR, 34, 2, 12, 3, 3, ST, ST, ST, 0, 0);
    for(int f = 0; f < 2; f++){ int yb = 59 - f * 12; for(int y = yb - 9; y < yb; y++) set_cell(w, 79, y, 0); rect_fill(w, 62, yb - 9, 3, 7, 0);
      tgtk(w, 71, yb, LK_THROWER); tgt(w, 79, yb); tgt(w, 87, yb); tnt(w, 91, yb); }
    tube(w, R(37.5), R(42.5), R(68.25), R(57)); tube(w, R(51.25), R(29.5), R(68.25), R(45)); break;
  case 37: {    /* rent strike: a 3-storey walk-up like Walk-Up Wreckage, but some of the tenants are walkers who fight back */
    static const int PT[3] = {71, 83, 95}, PADS[2][2] = {{100, 0}, {60, 1}};
    static const uint8_t DR[3][3] = {{1,0,1},{0,1,0},{1,0,1}};
    /* kind: 0 ordinary, 1 close-fighting walker, 2 briefcase thrower.
       One top-floor thrower teaches a timed parry; the 3 walkers remain. */
    static const int TG[8][3] = {{89,59,1},{77,59,0},{67,49,0},{77,49,1},{89,49,0},{90,39,2},{80,39,1},{67,39,0}};
    const int g = 59, fh = 10, ft = 2, X = 58, Wd = 48, F = 3;
    w->walk = 1;
    rect_fill(w, X, g, Wd, 1, S);
    for(int f = 1; f <= F; f++) rect_fill(w, X - (f == F), g - f * fh, Wd + (f == F ? 2 : 0), ft, f == F ? B : W_);
    for(int k = 0; k < Wd + 2; k += 2) set_cell(w, X - 1 + k, g - F * fh - 1, B);
    for(int f = 0; f < F; f++){
      int yb = g - f * fh, y0 = yb - fh + ft, wm = f ? W_ : B;
      rect_fill(w, X, y0, 2, fh - ft, wm); rect_fill(w, X + Wd - 2, y0, 2, fh - ft, wm); room(w, X + 2, y0, Wd - 4, fh - ft, f);
      for(int pi = 0; pi < 3; pi++){ rect_fill(w, PT[pi], y0, 1, fh - ft, B); rect_fill(w, PT[pi], yb - 7, 1, 7, DR[f][pi] ? W_ : 0); }
      if(f == 0) rect_fill(w, X, y0, 2, 8, 0); else rect_fill(w, X, yb - 6, 2, 3, MX_GLASS);
      rect_fill(w, X + Wd - 2, yb - 6, 2, 3, MX_GLASS);
    }
    for(int k = 0; k < 2; k++){
      int c = PADS[k][0], f = PADS[k][1], yb = g - f * fh, ys = g - (f + 1) * fh;
      rect_fill(w, c, ys, 4, ft, 0); room(w, c, ys, 4, ft, f + 1);
      rect_fill(w, c, yb - 1, 4, 1, RU); pad(w, c, yb - 1, 4);
    }
    for(int k = 0; k < 8; k++) tgtk(w,TG[k][0],TG[k][1],TG[k][2]==2 ? LK_THROWER :
                                  TG[k][2] ? LK_WALKER : LK_NONE);
    tnt(w, 82, 59); tnt(w, 86, 49); tnt(w, 72, 39); break; }
  case 38:      /* sand standoff: a 2-storey brick house with a glass tank of sand on its wooden roof, two bat landlords at the gate */
    HX(64, GR, 26, 2, 10, 1, 1, B, W_, W_, 0, 0);
    rect_fill(w, 63, 25, 2, 12, MX_GLASS); rect_fill(w, 89, 25, 2, 12, MX_GLASS); rect_fill(w, 65, 25, 24, 12, MX_SAND);
    tgtk(w, 58, 59, LK_BAT); tgtk(w, 61, 59, LK_BAT); tgt(w, 69, 59); tgt(w, 84, 59); tgt(w, 69, 49); tgt(w, 84, 49); tnt(w, 76, 49); break;
  case 39:      /* the real finale: head office, three districts one after another (the browser lays them end to end in a 360-cell world with three slings;
                   a console grid is 120 wide, so each district gets the grid in turn.  Coordinates are the browser's minus 0 / 110 / 236) */
    if(w->district == 0){
      house(w, 46, 10, 4, B, W_, W_, 1, 0); house(w, 60, 18, 5, S, ST, ST, 0, 1); house(w, 82, 12, 6, MX_GLASS, S, ST, 0, 0); house(w, 98, 10, 3, RU, W_, W_, 1, 0);
      tgt(w, 50, 59); tgt(w, 52, 32); tgt(w, 66, 59); tgt(w, 72, 50); tgt(w, 66, 41); tgt(w, 72, 32); tgt(w, 68, 23); tgt(w, 86, 59); tgt(w, 90, 41);
      tgt(w, 86, 23); tgt(w, 88, 14); tgt(w, 102, 59);
      tnt(w, 70, 59); tnt(w, 74, 41); tnt(w, 88, 50); tnt(w, 90, 32); tnt(w, 100, 50); tnt(w, 48, 50);
    } else if(w->district == 1){            /* the bank quarter: a steel vault with a wooden lid, a glass tower of throwers, a dune-top villa, a keg yard */
      HX(42, GR, 20, 3, 9, 2, 2, ST, ST, W_, 0, 0);
      tgtk(w, 48, 59, LK_BAT); tgt(w, 56, 59); tgt(w, 48, 50); tgt(w, 56, 41); tnt(w, 55, 50);
      HX(68, GR, 12, 7, 8, 1, 1, MX_GLASS, S, ST, 0, 0);
      tgt(w, 73, 59); tgtk(w, 73, 43, LK_THROWER); tgt(w, 73, 27); tgt(w, 73, 11);
      mound(w, 86, 30, 10); house_ex(w, 90, 49, 14, 3, 9, 1, 1, W_, W_, W_, 1, 0);
      tgt(w, 95, 49); tgtk(w, 99, 40, LK_WALKER); tgt(w, 95, 31);
      for(int k = 0; k < 3; k++) rect_fill(w, 104 + k * 4, 52 + k * 2, 3, 8 - k * 2, MX_TNT);
      tgt(w, 83, 59);
    } else {                                 /* head office proper: a stone castle with bat guards, a steel-roofed tower, a bouncy annexe */
      HX(36, GR, 40, 5, 9, 3, 2, S, ST, ST, 0, 1);
      tgtk(w, 30, 59, LK_BAT); tgtk(w, 33, 59, LK_BAT); tgt(w, 44, 59); tgtk(w, 60, 59, LK_WALKER); tgt(w, 70, 59); tgtk(w, 48, 50, LK_THROWER); tgt(w, 64, 50);
      tgt(w, 54, 41); tgtk(w, 62, 32, LK_THROWER); tgt(w, 48, 23); tnt(w, 52, 50); tnt(w, 60, 41); tnt(w, 54, 32);
      HX(82, GR, 14, 6, 8, 1, 1, B, ST, ST, 0, 0);
      tgt(w, 88, 59); tgtk(w, 88, 43, LK_THROWER); tgt(w, 88, 27); tgt(w, 88, 19); tnt(w, 91, 43);
      HX(102, GR, 12, 3, 9, 1, 1, RU, W_, W_, 1, 0);
      tgt(w, 107, 59); tgt(w, 107, 50); tgt(w, 107, 41);
    }
    break;
  default:      /* houses perched on sand: dig out the foundations and everything slumps */
    mound(w, 46, 30, 9); house_at(w, 56, 50, 10, 2, S, W_, S, 1, 0);
    mound(w, 86, 28, 9); house_at(w, 95, 50, 10, 2, B, W_, W_, 1, 0);
    tgt(w, 60, 50); tgt(w, 62, 41); tgt(w, 99, 50); tgt(w, 101, 41); tgt(w, 76, 59);
    tnt(w, 58, 59); tnt(w, 98, 59); break;
  }
}

/* a landlord's body is about five cells wide and six tall: any whose box touches a wall, pillar or floor slab is moved sideways to the nearest clear spot
   (the web game does exactly the same, in unclipTargets()), so nobody stands half inside the masonry and the hit box matches what is drawn */
static int body_clear(const MxWorld *w, int cx, int row){
  for(int y = row - 5; y <= row - 1; y++) for(int x = cx - 2; x <= cx + 2; x++) if(solid_cell(w, x, y)) return 0;
  return row >= MX_ROWS - 1 || solid_cell(w, cx, row + 1);
}
static void unclip_targets(MxWorld *w){
  for(int i = 0; i < w->ntargets; i++){
    MxTarget *t = &w->targets[i];
    int row = rfloor(t->y + R(0.875)), cx = rfloor(t->x);
    if(body_clear(w, cx, row)) continue;
    for(int d = 1; d <= 3; d++){
      int pick = 0;
      if(body_clear(w, cx - d, row)) pick = -d; else if(body_clear(w, cx + d, row)) pick = d;
      if(pick){ t->x += RI(pick); t->hx = t->x; break; }
    }
  }
}
static void load_level(MxWorld *w, int level, int district){
  init_tables(); init_mats();
  int keep_sub = w->substeps, keep_wob = w->wob_enabled ? 1 : 0, first = !w->substeps;   /* front-end quality choices survive a reload */
  int keep_valve = w->valve_ok, keep_collapse = w->collapse, keep_nofight = w->nofight, keep_budget = w->wob_budget;
  memset(w, 0, sizeof *w);
  wob_reset_spans(w);
  w->nofight = keep_nofight; w->wob_budget = keep_budget; w->rng = 0x2545F491u;
  w->dz_lo = MX_ROWS * MX_COLS; w->dz_hi = -1;
  w->bh_lo = 0; w->bh_hi = MX_ROWS + 3;               /* bhead starts zeroed, not -1: the first step clears all of it */
  w->valve_ok = keep_valve; w->collapse = keep_collapse;
  if(level < 0 || level >= MX_TOTAL_LEVELS) level = 0;
  w->substeps = first ? SUBSTEPS : keep_sub;
  w->wob_enabled = first ? 1 : keep_wob;
  w->level = level; w->district = district; w->state = MX_PLAY; w->men = level_men(mx_stage_source(level,district)); w->banner = R(2.4);
  build(w, level);
  for(int r = 0; r < w->nrooms; r++){ const MxRoom *rm = &w->rooms[r]; for(int y = rm->y; y < rm->y + rm->h; y++) for(int x = rm->x; x < rm->x + rm->w; x++) w->paper[IDX(x, y)] = (uint8_t)(rm->pal + 1); }
  unclip_targets(w);
  /* Bind each landlord to its ORIGINAL room. Walking/falling must not
     overwrite this identity; it determines which fallen roof protected him. */
  for(int i=0;i<w->ntargets;i++){
    MxTarget *t=&w->targets[i];t->room_id=255;t->collapse_rolled=0;
    int gx=rfloor(t->x),gy=rfloor(t->y);
    for(int j=0;j<w->nrooms;j++){
      const MxRoom *rm=&w->rooms[j];
      if(gx>=rm->x && gx<rm->x+rm->w && gy>=rm->y-1 && gy<=rm->y+rm->h){
        t->room_id=(uint8_t)j;break;
      }
    }
  }
  w->pw_left[PW_BEANS] = w->pw_left[PW_TOWEL] = w->pw_left[PW_SPLAT] = w->pw_left[PW_TURBO] = w->pw_left[PW_QUAKE] = w->pw_left[PW_BREAKER] = 1;
  if(mx_contract_power(level))w->pw_left[mx_contract_power(level)]=2;
  w->sand_on = 1;
  /* anything that wouldn't hold at spawn is welded in place, so levels never collapse on load */
  support_pass(w);
  for(int c = 0; c < MX_MAX_CHUNKS; c++) if(w->chunks[c].active){ settle(w, &w->chunks[c], 1); }
  w->need_support = 0;
  for(int r=0;r<w->nrooms;r++)
    w->room_frame_orig[r]=w->room_frame_init[r]=(uint16_t)paper_frame_support(w,&w->rooms[r]);
  w->paper_dirty=0;
  next_man(w);
}

void mx_load(MxWorld *w, int level){ load_level(w, level, 0); }
/* Landlord HQ: the district is cleared; build the next one in the same grid, keeping the score, the men left (plus a bonus) and the session counters. */
static void hq_next_district(MxWorld *w){
  const int level=w->level;
  int men=w->men+mx_stage_bonus(level), score=w->score+3000, d=w->district+1;
  int inf = w->st_inflated, pops = w->st_pops, pw[4] = { w->st_pw[0], w->st_pw[1], w->st_pw[2], w->st_pw[3] };
  int combo = w->combo, peak = w->combo_peak; real combo_left = w->combo_left;
  uint32_t rng = w->rng;
  load_level(w,level,d);
  w->men = men; w->score = score; w->combo = combo; w->combo_peak = peak; w->combo_left = combo_left; w->st_inflated = inf; w->st_pops = pops; for(int i = 0; i < 4; i++) w->st_pw[i] = pw[i]; w->rng = rng; w->banner = R(2.4);
  ev(w, EV_DISTRICT, 0, 0, d, RI(mx_stage_bonus(level)), 0);
}

const char *mx_stage_name(const MxWorld *w){
  int l=mx_stage_source(w->level,w->district);
  /* The active sector can differ from the selectable relay mission ID.
     Metro maps use private IDs; ordinary sectors use public names. */
  if(l>=MX_METRO_START&&l<MX_METRO_START+MX_METRO_STAGES)return MX_TRIALS[mx_trial_source_index(l)].name;
  return mx_level_name(l);
}
int mx_metro_tower_height(const MxWorld *w){return w->level==MX_MOUNTAIN_LEVEL&&w->district>=0&&w->district<MX_METRO_STAGES?MX_METRO_TOWER_FEET[w->district][2]:0;}
const char *mx_stage_tactic(const MxWorld *w){int l=mx_stage_source(w->level,w->district);return l>=MX_METRO_START&&l<MX_METRO_START+MX_METRO_STAGES?MX_TRIALS[mx_trial_source_index(l)].tip:mx_level_tactic(l);}
void mx_set_wobble_budget(MxWorld *w, int cells){ w->wob_budget = cells < 0 ? 0 : cells; if(!cells) w->wob_shift = 0; }
void mx_set_substeps(MxWorld *w, int n){ w->substeps = n < 2 ? 2 : n > 4 ? 4 : n; }
void mx_shot_point(const MxSlingShot *shot, real t, real *ox, real *oy){
  real gravity = shot->power == PW_TOWEL ? TOWEL_GRAV : GRAV;
  real fall = rmul(rmul(gravity, R(0.5)), rmul(t, t));
  if(shot->power == PW_TOWEL && t > TOWEL_TIME){
    real tail = t - TOWEL_TIME;
    fall += rmul(rmul(GRAV - gravity, R(0.5)), rmul(tail, tail));
  }
  *ox = shot->x + rmul(shot->vx, t);
  *oy = shot->y + rmul(shot->vy, t) + fall;
}
void mx_preview_point(const MxWorld *w, real t, real *ox, real *oy){
  MxSlingShot shot = mx_sling_shot(w);
  mx_shot_point(&shot, t, ox, oy);
}
int mx_targets_alive(const MxWorld *w){ int n = 0; for(int i = 0; i < w->ntargets; i++) n += w->targets[i].alive; return n; }
int mx_cells_left(const MxWorld *w){
  int n=0,i=0;
#ifndef MX_REFERENCE_CELL_COUNT
  /* Count four occupied byte lanes without carry between lanes.
     Works for every byte value on either endianness. memcpy keeps
     the word load alignment-safe. */
  /* Up to 240 occupied cells fit in each byte. Reduce once per
     eight grid rows instead of multiplying once per grid word. */
  for(;i+4<=MX_ROWS*MX_COLS;){
    int stop=i+4*240;
    if(stop>MX_ROWS*MX_COLS)stop=MX_ROWS*MX_COLS & ~3;
    uint32_t lanes=0;
    for(;i<stop;i+=4){
      uint32_t q;
      memcpy(&q,w->grid+i,4);
      uint32_t nonzero=((q&0x7f7f7f7fu)+0x7f7f7f7fu)|q;
      lanes+=(nonzero>>7)&0x01010101u;
    }
    lanes=(lanes&0x00ff00ffu)+((lanes>>8)&0x00ff00ffu);
    n+=(int)((lanes&0xffffu)+(lanes>>16));
  }
#endif
  for(;i<MX_ROWS*MX_COLS;i++)n+=w->grid[i]!=0;
  return n;
}


/* ============================================== man jiggle
   Belly and rear hang off him on springs.  What moves them is his acceleration with gravity taken out (free fall
   does not make a belly sag): a launch stretches it back, a wall slams it forward, a landing squashes it.  Pure
   decoration - nothing in the physics reads these numbers. */
#define JIG_GAIN   R(0.45)
#define JIG_RGAIN  R(0.35)
#define JIG_MAX    R(1.5)
static void man_jiggle(MxWorld *w, real dt){
  MxMan *m = &w->man;
  if(dt <= 0) return;
  if(m->mode == MAN_NONE || m->mode == MAN_WAIT){
    m->bx = m->by = m->bvx = m->bvy = m->rx = m->ry = m->rvx = m->rvy = m->sq = 0;
    m->j_px = m->x; m->j_py = m->y; m->j_vx = m->j_vy = 0;
    return;
  }
  real vx = rdiv(m->x - m->j_px, dt), vy = rdiv(m->y - m->j_py, dt);
  real dvx = vx - m->j_vx, dvy = vy - m->j_vy - (m->mode == MAN_FLY ? rmul(GRAV, dt) : 0);   /* minus gravity: free fall is weightless */
  m->j_px = m->x; m->j_py = m->y; m->j_vx = vx; m->j_vy = vy;
  real mag = rabs(dvx) + rabs(dvy);
  if(mag < RI(150)){                                                       /* bigger than that is a teleport (respawn) */
    m->bvx -= rmul(dvx, JIG_GAIN);  m->bvy -= rmul(dvy, JIG_GAIN);
    m->rvx -= rmul(dvx, JIG_RGAIN); m->rvy -= rmul(dvy, JIG_RGAIN);
    if(mag > RI(20)){ m->sq = RI(1); m->sqx = dvx; m->sqy = dvy; }        /* hard hit: squash along the impact */
  }
  /* Pressure braces the upper abdomen. Lower tissue settles later,
     and the hips counter the torso before rebounding independently. */
  real fill = rclamp(m->inf,0,RI(1));
  real load = rmul(fill,fill);
  real lower = m->mode==MAN_FLY ? 0 : rmul(load,R(0.31));
  m->bvy += rmul(rmul(RI(400),lower)+rmul(rmul(RI(95),fill),lower-m->by),dt);
  m->bvx -= rmul(rmul(rmul(RI(95),fill),m->bx),dt);
  m->rvx -= rmul(rmul(RI(42),m->bx),dt);
  m->rvy += rmul(rmul(RI(36),m->by-lower)-rmul(RI(23),load),dt);
  m->bvx += rmul(rmul(-RI(400), m->bx) - rmul(RI(7), m->bvx), dt); m->bvy += rmul(rmul(-RI(400), m->by) - rmul(RI(7), m->bvy), dt);
  m->rvx += rmul(rmul(-RI(250), m->rx) - rmul(RI(6), m->rvx), dt); m->rvy += rmul(rmul(-RI(250), m->ry) - rmul(RI(6), m->rvy), dt);
  m->bx = rclamp(m->bx + rmul(m->bvx, dt), -JIG_MAX, JIG_MAX); m->by = rclamp(m->by + rmul(m->bvy, dt), -JIG_MAX, JIG_MAX);
  m->rx = rclamp(m->rx + rmul(m->rvx, dt), -JIG_MAX, JIG_MAX); m->ry = rclamp(m->ry + rmul(m->rvy, dt), -JIG_MAX, JIG_MAX);
  m->sq = rmul(m->sq, R(0.88));
}

real mx_man_wobble(const MxMan *m){
  if(m->mode != MAN_STUCK) return 0;
  real x = rmul(m->t, R(3.2));                                   /* exp(-x) ~ 1 / (1 + x + x^2/2 + x^3/6) */
  real x2 = rmul(x, x), den = RI(1) + x + rmul(x2, R(0.5)) + rdiv(rmul(x2, x), RI(6));
  return rmul(rsin(rmul(m->t, RI(26))), rdiv(RI(1), den));
}

/* flight pose: pitch toward the path (eased like the browser's 15 % a frame), belly-flop spin */
static void man_pose(MxMan *m, real dt){
  if(m->mode != MAN_FLY){ m->ang = m->spin = m->dive_age = m->rear_t = 0; return; }
  if(dt>0&&m->rear_t>0)m->rear_t=rclamp(m->rear_t-dt,0,MX_REAR_ROLL_T);
  if(m->dive){
    /* Integrate the 0.12s angular acceleration across the simulation tick.
       The ramp saturates; subsequent frames use the original tumble rate. */
    const real ramp=R(0.12), age=rclamp(m->dive_age,0,ramp);
    if(dt<=0)return;
    const real part=rclamp(dt,0,ramp-age);
    if(part>0){
      const real mean=rdiv(age+rmul(part,R(0.5)),ramp);
      m->spin+=rmul(rmul(RI(14),part),mean);
    }
    m->dive_age=age+part;
    m->spin+=rmul(RI(14),dt-part);
    return;
  }
  real tgt = rmul(ratan2(m->vy, rabs(m->vx)), R(0.6));
  m->ang += rmul(tgt - m->ang, rclamp(rmul(dt, RI(9)), 0, RI(1)));
}

/* ============================================================== update */
void mx_update(MxWorld *w, real dt){
  MX_PH_MARK(0);
  w->nev = 0; w->crack_ev = 0; w->time += dt;
  /* The brief transfer glow is visual wall-clock feedback, like the browser. */
  for(int i=0;i<w->ntubes;i++)if(w->tubes[i].pulse>0)w->tubes[i].pulse=rclamp(w->tubes[i].pulse-dt,0,R(0.45));
  for(int c=0;c<MX_MAX_CHUNKS;c++)if(w->chunks[c].active&&w->chunks[c].has_tnt){w->chunks[c].tnt_impact=0;w->chunks[c].tnt_hit=-1;}
  if(w->support_cd > 0) w->support_cd--;
  if(w->freeze > 0){ w->freeze--; return; }
  combo_tick(w, dt);            /* wall-clock dt, so bullet-time cannot artificially prolong a chain */
  if(w->slow > 0){ w->slow -= dt; dt = rmul(dt, R(0.4)); }
  if(w->banner > 0) w->banner -= dt;
  if(w->flash > 0) w->flash -= dt;
  w->shake = rmul(w->shake, R(0.9));
  MxMan *m = &w->man;
  if(m->hurtCd > 0) m->hurtCd -= dt;
  if(m->stun > 0) m->stun -= dt;

  if(m->mode == MAN_AIM && (m->vlv || m->seated)){        /* on the air valve: fill up, and burst if he stays too long */
    if(m->seated){ m->x = MX_VALVE_X; m->y = MX_VALVE_Y; }
    m->inf += rdiv(dt, R(3.6)); m->airT += dt;
    if(m->airT > R(0.07)){ m->airT = 0; ev(w, EV_AIR, m->x, m->y, 0, m->inf, 0); }
    if(m->inf >= RI(1)){
      m->inf = RI(1); w->st_pops++; w->men--;
      ev(w, EV_AIRPOP, m->x, m->y, 0, 0, 0);
      if(w->shake < R(16)) w->shake = R(16);
      m->mode = MAN_WAIT; w->waitT = 0; m->vlv = m->seated = 0;
    }
  }

  if(m->mode == MAN_FLY){
    mx_flight_face_update(m);
    for(int i = 0; i < 8 && m->mode == MAN_FLY; i++){
#ifdef MX_FIXED
      real sub = (dt >> 3) + (i < (dt & 7));          /* 8 slices that add up to exactly dt (dt/8 alone loses ~6%) */
#else
      real sub = dt * 0.125f;
#endif
      man_step(w, sub);
    }
    if(m->mode == MAN_FLY)mx_flight_face_update(m);
    if(m->mode == MAN_FLY){
      if(m->x > RI(MX_COLS + 12) || m->x < RI(-12) || m->gt > RI(9)) end_run(w);
    }
  } else if(m->mode == MAN_STUCK){
    m->t += dt; m->gooT += dt;
    int by = rfloor(m->y + MAN_R + R(0.25)), gx = rfloor(m->x);
    if(m->t < R(1.8) && m->y + MAN_R < RI(MX_ROWS) - R(0.25) && !(INB(gx, by) && w->grid[IDX(gx, by)]))
      m->y += rmul(R(2), dt);                                   /* sticky slide */
    if(m->gooT > R(0.35)){                                       /* goo eats nearby voxels */
      m->gooT = 0;
      int cx = rfloor(m->x), cy = rfloor(m->y);
      for(int j = -2; j <= 2; j++) for(int i = -2; i <= 2; i++) damage_cell(w, cx + i, cy + j, RI(5));
    }
    for(int i = 0; i < w->ntargets; i++){
      MxTarget *t = &w->targets[i];
      if(!t->alive)continue;
      real dx = t->x - m->x, dy = t->y - m->y, r = MAN_R + R(0.875) + R(0.75);
      if(rmul(dx, dx) + rmul(dy, dy) < rmul(r, r)) kill_target(w, t);
    }
    if(m->t > R(2.6)){ ev(w, EV_POP, m->x, m->y, 0, 0, 0); end_run(w); }
  } else if(m->mode == MAN_WALK){
    const int lift_press=walk_step(w,dt);
    /* Tick cooldown in the ordinary transfer path even without a press. */
    if(!metro_lift_stage(w)||m->tubeCd>0||(lift_press&&m->gr)){
      if(walk_tube_step(w,dt)&&lift_press)m->stomp_latch=WALK_STOMP_CONSUMED;
    }
  } else if(m->mode == MAN_WAIT){
    w->waitT += dt;
    /* No settling scan before the earliest release or after its deadline. */
    if(w->waitT > R(0.7) && (w->waitT > R(3.5) || !busy_any(w))) next_man(w);
  }

  if(w->retry_cd > 0 && --w->retry_cd == 0) w->need_support = 1;
  process_expl(w);
  MX_PH_MARK(1);
  if(w->need_support && w->support_cd <= 0){ support_pass(w); w->support_cd = MX_SUPPORT_INTERVAL; }
  MX_PH_MARK(2);
  int ns = w->substeps < 2 ? 2 : w->substeps > 4 ? 4 : w->substeps;
#if defined(MX_FIXED) && !defined(MX_REFERENCE_SUBSTEP_SPLIT)
  /* Compute quotient and remainder once per tick, not once per body step.
     Distribute the same residual ticks to the same earliest slices. */
  const real chunk_dt=dt/ns,chunk_rem=dt%ns;
#endif
  for(int i = 0; i < ns; i++){
#ifdef MX_FIXED
#ifdef MX_REFERENCE_SUBSTEP_SPLIT
    real sdt = dt / ns + (i < dt % ns);
#else
    real sdt = chunk_dt + (i < chunk_rem);
#endif
#else
    real sdt = dt / (float)ns;
#endif
    step_chunks(w, sdt);
  }
  sync_chunk_poses(w);
  update_moving_tnt(w);
  process_expl(w); /* collisions can light TNT AFTER the initial explosion pass */
  clean_chunks(w, dt);
  if(w->retry_cd > 0){
    for(int c=0; c<MX_MAX_CHUNKS; c++) if(!w->chunks[c].active){
      w->retry_cd = 0;
      w->need_support = 1; /* reuse the next budgeted support pass */
      break;
    }
  }
  MX_PH_MARK(3);
  if(w->wob_on){
    MX_WOB_MARK(0);
    wob_list(w);
    MX_WOB_MARK(1);
#ifdef MX_STATS
    mx_stat_wob = wob_nact;
#endif
#if MX_WOB_CACHE_DAMP
    /* Every substep uses the same dt / MX_WOB_STEPS. Calculating material
       damping once per full tick avoids repeating these fixed-point
       multiplications and clamps 2-4 times without changing the result. */
    real subdt=dt/MX_WOB_STEPS,fd[MX_NMAT];
    for(int m=0;m<MX_NMAT;m++){fd[m]=RI(1)-rmul(MATS[m].damp,subdt);if(fd[m]<0)fd[m]=0;}
    for(int i=0;i<MX_WOB_STEPS;i++)wobble_step(w,subdt,fd);
#else
    for(int i=0;i<MX_WOB_STEPS;i++)wobble_step(w,dt/MX_WOB_STEPS);
#endif
    MX_WOB_MARK(2);
    wobble_check(w);
    MX_WOB_MARK(3);
  }
  MX_PH_MARK(4);
  w->sand_t++;
  if(w->sand_on && (w->sand_t % 3) == 0) sand_step(w);
  if(w->need_support && w->support_cd <= 0){ support_pass(w); w->support_cd = MX_SUPPORT_INTERVAL; }
  MX_PH_MARK(5);
  if(w->paper_dirty)paper_room_update(w);
  upd_targets(w, dt);
  upd_cases(w, dt);
  MX_PH_MARK(6);
  man_jiggle(w, dt);
  man_pose(m, dt);

  if(w->state == MX_PLAY){
    mx_summit_visit(w);
    if(mx_targets_alive(w) == 0 && !mx_summit_needed(w)){
      w->winT += dt;
      if(w->winT > R(1.6) && w->district + 1 < mx_level_stage_count(w->level)){ hq_next_district(w); return; }
      if(w->winT > R(1.6)){ w->state = MX_WIN; w->score += w->men * 3000; ev(w, EV_WIN, 0, 0, 0, 0, 0); }
    } else if(w->men == 0 && m->mode == MAN_NONE){
      if(!busy_any(w)){
        w->loseT += dt;
        if(w->loseT > R(1.8)){ w->state = MX_LOSE; ev(w, EV_LOSE, 0, 0, 0, 0, 0); }
      } else {
        /* safety net: never let a stubborn chunk block the end of the level.  After 8 s put it back into the grid;
           if it keeps coming loose again (settled mid-air, support check detaches it next frame: seen on Level 6
           with the rubber blocks) throw it away after 10 s so the level can always end. */
        w->waitT += dt;
        if(w->waitT > RI(8)) for(int c = 0; c < MX_MAX_CHUNKS; c++) if(w->chunks[c].active){
          if(w->waitT > RI(10)) w->chunks[c].active = 0; else settle(w, &w->chunks[c], 0);
        }
      }
    }
  }
  MX_PH_MARK(7);
}
