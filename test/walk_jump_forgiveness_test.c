/* Actual cross-port walking solver: short-hop release, edge forgiveness,
   no extra midair jumps, and unchanged stomp/rubber launch behavior. */
#include <stdio.h>
#include <string.h>
#include "../core/mx.c"
static MxWorld w;
static int failures, checks;
#define DT R(1.0/60.0)
#define CHECK(c,msg) do{ checks++; if(!(c)){fprintf(stderr,"FAIL jump: %s\n",msg);failures++;} }while(0)
static void scene(int mat){
  init_tables();
  memset(&w,0,sizeof w);w.state=MX_PLAY;
  if(mat)for(int x=12;x<=35;x++){
    w.grid[IDX(x,40)]=(uint8_t)mat;
    w.hp[IDX(x,40)]=RI(150);
  }
  MxMan *m=&w.man;
  m->mode=MAN_WALK;m->walked=1;m->face=1;m->wt=RI(MX_WALK_T);
  m->x=RI(20);m->y=RI(40)-WHH-R(.03);
  m->gr=mat!=0;m->padCd=0;
}
static void tick(int ax,int jump,int stomp){
  mx_walk_input(&w,ax,jump,0,stomp);
  w.nev=0;walk_step(&w,DT);
}
static real apex(int held_ticks){
  scene(MX_STEEL);real miny=w.man.y;
  for(int i=0;i<50;i++){
    tick(0,i<held_ticks,0);
    if(w.man.y<miny)miny=w.man.y;
  }
  return miny;
}
/* Reference predicates deliberately keep the pre-optimization loops. */
static int reference_grid(real x,real y){
  const real xs[3]={x-WHW,x,x+WHW};
  const real ys[5]={y-WHH,y-R(1.1875),y,y+R(1.1875),y+WHH-R(.0125)};
  for(int i=0;i<3;i++)for(int j=0;j<5;j++)if(solid_at(&w,xs[i],ys[j]))return 1;
  return 0;
}
static int reference_radial(void){
  MxMan *m=&w.man;
  for(int r=4;r<=200;r+=4)for(int a=0;a<16;a++){
    real an=-R(1.5708)+(a&1?1:-1)*((a+1)/2)*R(0.4);
    real qx=m->x+rmul(rcos(an),PX(r)),qy=m->y+rmul(rsin(an),PX(r));
    if(walk_place(&w,qx,qy))return 1;
  }
  return 0;
}
static void walker_fastpath_regression(void){
  const int xs[]={-2,0,1,37,MX_COLS-1,MX_COLS,MX_COLS+2};
  const int ys[]={-3,0,2,29,MX_ROWS-2,MX_ROWS,MX_ROWS+3};
  for(int pattern=0;pattern<3;pattern++){
    scene(0);
    for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
      if(pattern==1&&(x*13+y*7)%11==0)w.grid[IDX(x,y)]=MX_STEEL;
      if(pattern==2&&(x+y)%3!=0)w.grid[IDX(x,y)]=MX_SAND;
    }
    for(unsigned a=0;a<sizeof xs/sizeof xs[0];a++)
      for(unsigned b=0;b<sizeof ys/sizeof ys[0];b++)
        for(int dx=-8;dx<=8;dx++)for(int dy=-8;dy<=8;dy++){
          real x=RI(xs[a])+rmul(RI(dx),R(.125)),y=RI(ys[b])+rmul(RI(dy),R(.125));
          CHECK(wblocked(&w,x,y)==reference_grid(x,y),"grid floor, shared columns and world-edge parity");
        }
  }
  for(int scenario=0;scenario<4;scenario++){
    scene(0);
    w.man.x=RI(scenario==2?2:60);w.man.y=RI(scenario==2?3:30);
    if(scenario==1)for(int y=20;y<=40;y++)for(int x=50;x<=70;x++)w.grid[IDX(x,y)]=MX_STEEL;
    if(scenario==2)for(int y=0;y<=12;y++)for(int x=0;x<=8;x++)w.grid[IDX(x,y)]=MX_STEEL;
    if(scenario==3)memset(w.grid,MX_STEEL,sizeof w.grid);
    MxMan start=w.man;
    int expected=reference_radial();
    MxMan end=w.man;w.man=start;
    int actual=walk_radial_escape(&w);
    CHECK(actual==expected,"cached directions preserve radial success/failure");
    CHECK(w.man.x==end.x&&w.man.y==end.y&&w.man.walk_safe==end.walk_safe&&
          w.man.walk_safe_x==end.walk_safe_x&&w.man.walk_safe_y==end.walk_safe_y,
          "cached directions preserve exact first-clear recovery point");
    CHECK(actual==(scenario!=3),"clear recovery fixture or deliberately sealed world");
  }
  /* Partly off-map punches still affect the same real cells; rubber
     remains immune. Completely off-map attacks do not mutate the grid. */
  scene(0);
  for(int x=0;x<3;x++){w.grid[IDX(x,MX_ROWS-1)]=MX_STEEL;w.hp[IDX(x,MX_ROWS-1)]=RI(150);}
  w.grid[IDX(1,MX_ROWS-1)]=MX_RUBBER;
  real d=walk_hit(&w,R(0),RI(MX_ROWS-1),RI(2),RI(2),RI(1),0);
  CHECK(d==RI(2)&&w.hp[IDX(0,MX_ROWS-1)]==RI(149)&&
        w.hp[IDX(1,MX_ROWS-1)]==RI(150)&&w.hp[IDX(2,MX_ROWS-1)]==RI(149),
        "edge-clipped punch retains inclusive hitbox and rubber immunity");
  CHECK(walk_hit(&w,RI(-20),RI(-20),RI(2),RI(2),RI(1),0)==0,
        "wholly off-map strike has no stationary damage");
}
int main(void){
  walker_fastpath_regression();
  scene(MX_STEEL);
  real y0=w.man.y;
  tick(0,1,0);
  CHECK(w.man.vy<0&&!w.man.gr,"ground jump begins immediately");
  CHECK(w.man.jump_hold>0&&w.man.ledge_grace==0,"jump initializes only its hold window");
  tick(0,0,0);
  CHECK(w.man.vy>=R(-22.5)&&w.man.vy<0,"releasing jump cuts upward velocity");
  CHECK(w.man.jump_hold==0,"early release is a single bounded cut");
  CHECK(w.man.y<y0,"tap jump leaves the floor");
  real short_apex=apex(1),high_apex=apex(20);
  CHECK(high_apex<short_apex-R(3),"holding jump reaches a meaningfully higher apex");

  scene(MX_STEEL);
  tick(0,1,0);
  real v0=w.man.vy;
  for(int i=0;i<5;i++)tick(0,1,0);
  CHECK(w.man.vy>v0&&w.man.vy<0,
       "held jump uses the original gravity and never restarts in midair");
  CHECK(w.man.ledge_grace==0,"ordinary jump cannot preserve a second grace jump");

  scene(0);
  w.man.ledge_grace=R(.06);w.man.vy=RI(8);
  tick(0,1,0);
  CHECK(w.man.vy<0&&w.man.jump_hold>0&&w.man.ledge_grace==0,
        "airborne walker can jump during ledge grace");
  real first=w.man.vy;
  tick(0,1,0);
  CHECK(w.man.vy>first,"held coyote jump cannot restart again next frame");

  scene(0);w.man.ledge_grace=R(.02);w.man.vy=RI(4);
  tick(0,0,0);tick(0,0,0);tick(0,1,0);
  CHECK(w.man.ledge_grace==0&&w.man.vy>0,
        "expired grace must not enable an airborne double jump");

  scene(MX_STEEL);
  /* Walk over a real grid ledge, then press jump after ground contact ends. */
  for(int x=20;x<=35;x++)w.grid[IDX(x,40)]=MX_EMPTY;
  w.man.x=R(18.5);
  int fell=0;
  for(int i=0;i<30;i++){
    tick(1,0,0);
    if(!w.man.gr){fell=1;break;}
  }
  CHECK(fell&&w.man.ledge_grace>0,"walking off a real ledge creates short grace");
  tick(0,1,0);
  CHECK(w.man.vy<0&&w.man.ledge_grace==0,
        "jump after the actual ledge edge is permitted");

  scene(MX_STEEL);
  tick(0,1,0);w.man.y=RI(20);tick(0,0,1);
  CHECK(w.man.stomp&&w.man.vy>=RI(90)&&w.man.jump_hold==0,
        "stomp overrides the short-hop cut immediately");

  scene(MX_RUBBER);
  w.man.gr=0;w.man.vy=RI(8);
  tick(0,0,0);
  CHECK(w.man.vy==R(-58.75)&&w.man.jump_hold==0&&w.man.ledge_grace==0,
        "ordinary pad rebound is unmodified and does not arm jump cutting");
  tick(0,0,0);
  CHECK(w.man.vy<R(-22.5),"releasing jump cannot shorten a bounce pad launch");

  /* Brief tap just before touching down must be consumed once at
     the next grounded tick. No held auto-repeat and no airborne reset. */
  scene(MX_STEEL);w.man.gr=0;w.man.y-=R(.20);w.man.vy=RI(12);
  tick(0,1,0);CHECK(w.man.jump_buffer>0,"pre-landing jump is buffered");
  tick(0,0,0);CHECK(w.man.vy<0&&w.man.jump_buffer==0,"released buffered jump launches once");
  scene(MX_STEEL);tick(0,1,0);
  for(int n=0;n<120;n++)tick(0,1,0);
  CHECK(w.man.gr&&w.man.vy==0,"holding jump after landing never auto-repeats");
  /* Recovery from a thick rubble box must not leave the player stuck.
     The old safe point is on a separate clear platform. */
  scene(MX_STEEL);w.man.walk_safe=1;w.man.walk_safe_x=RI(15);w.man.walk_safe_y=RI(40)-WHH-R(.03);
  w.man.x=RI(80);w.man.y=RI(30);
  for(int y=15;y<45;y++)for(int x=65;x<96;x++)w.grid[IDX(x,y)]=MX_STEEL;
  for(int n=0;n<20;n++)tick(0,0,0);
  CHECK(w.man.x<RI(30)&&!wblocked(&w,w.man.x,w.man.y),"wedged walker returns to validated safe point");
  scene(0);w.ntubes=1;w.tubes[0]=(MxTube){.ax=w.man.x,.ay=w.man.y,.bx=RI(70),.by=RI(20),.vx=RI(60)};
  real timer=w.man.wt;walk_tube_step(&w,DT);
  CHECK(w.man.mode==MAN_WALK&&w.man.x==RI(70)&&w.man.y==RI(20)&&w.man.vx==RI(22)&&w.man.vy==R(-18.75)&&w.man.wt==timer,"tube crosses safely on foot with no lost life or time");
  CHECK(w.man.tubeCd>R(.8)&&w.tubes[0].pulse>0,"tube cooldown and visual pulse");
  scene(0);w.ntubes=1;w.tubes[0]=(MxTube){.ax=w.man.x,.ay=w.man.y,.bx=RI(70),.by=RI(20),.vx=RI(60)};
  for(int y=10;y<=30;y++)for(int x=65;x<=75;x++)w.grid[IDX(x,y)]=MX_STEEL;
  real ox=w.man.x,oy=w.man.y;walk_tube_step(&w,DT);
  CHECK(w.man.x==ox&&w.man.y==oy&&w.man.tubeCd>0,"solid tube exit refuses transport");
  /* A blocked landing must not hide another reachable, clear lift. */
  scene(0);w.ntubes=2;
  w.man.walk_safe=1;w.man.walk_safe_x=RI(15);w.man.walk_safe_y=RI(30);
  w.tubes[0]=(MxTube){.ax=w.man.x,.ay=w.man.y,.bx=RI(53),.by=RI(20),.vx=RI(60)};
  w.tubes[1]=(MxTube){.ax=w.man.x+RI(1),.ay=w.man.y,.bx=RI(90),.by=RI(20),.vx=RI(60)};
  for(int y=8;y<=32;y++)for(int x=49;x<=57;x++)w.grid[IDX(x,y)]=MX_STEEL;
  timer=w.man.wt;walk_tube_step(&w,DT);
  CHECK(w.man.x==RI(90)&&w.man.y==RI(20)&&w.man.mode==MAN_WALK&&w.man.tubeCd==R(.85),"blocked first exit must not hide a second clear lift");
  CHECK(w.man.wt==timer&&w.man.walk_safe&&w.man.walk_safe_x==RI(15)&&w.man.walk_safe_y==RI(30),"transfer preserves time and last grounded recovery point");
  CHECK(w.tubes[0].pulse==0&&w.tubes[1].pulse>0&&w.nev==1&&w.ev[0].type==EV_TUBE&&w.ev[0].m==1,"only the successful lift emits an event and pulses");
  scene(0);w.ntubes=2;
  w.tubes[0]=(MxTube){.ax=w.man.x,.ay=w.man.y,.bx=RI(53),.by=RI(20),.vx=RI(60)};
  w.tubes[1]=(MxTube){.ax=w.man.x+RI(1),.ay=w.man.y,.bx=RI(54),.by=RI(20),.vx=RI(60)};
  for(int y=8;y<=32;y++)for(int x=49;x<=57;x++)w.grid[IDX(x,y)]=MX_STEEL;
  ox=w.man.x;oy=w.man.y;walk_tube_step(&w,DT);
  CHECK(w.man.x==ox&&w.man.y==oy&&w.man.tubeCd==R(.20)&&w.nev==0,"all blocked exits preserve position and use short retry cooldown");
  scene(0);w.ntubes=2;
  w.tubes[0]=(MxTube){.ax=w.man.x,.ay=w.man.y,.bx=RI(75),.by=RI(20),.vx=RI(60)};
  w.tubes[1]=(MxTube){.ax=w.man.x+RI(1),.ay=w.man.y,.bx=RI(90),.by=RI(20),.vx=RI(60)};
  walk_tube_step(&w,DT);
  CHECK(w.man.x==RI(75)&&w.man.tubeCd==R(.85),"first clear authored lift retains priority");
  walk_tube_step(&w,DT);
  CHECK(w.man.x==RI(75)&&w.man.tubeCd<R(.85),"cooldown prevents immediate second transfer");
  /* Exhaust the sample boundaries against the old Cartesian predicate.
     Live, dead and sleeping cells share the same voxel geometry. */
  scene(0);
  MxChunk *ch=&w.chunks[0];
  ch->active=1;ch->rest=1;ch->count=1;ch->rad=RI(20);ch->x=RI(40);ch->y=RI(30);
  MxCell *a=&ch->cells[0];
  const real xs[3]={ch->x-WHW,ch->x,ch->x+WHW};
  const real ys[5]={ch->y-WHH,ch->y-R(1.1875),ch->y,ch->y+R(1.1875),ch->y+WHH-R(.0125)};
  for(int ix=-16;ix<=16;ix++)for(int iy=-28;iy<=28;iy++){
    a->wx=ch->x+rmul(RI(ix),R(.125));
    a->wy=ch->y+rmul(RI(iy),R(.125));
    int expect=0;
    for(int x=0;x<3;x++)for(int y=0;y<5;y++)
      if(rabs(a->wx-xs[x])<RC&&rabs(a->wy-ys[y])<RC)expect=1;
    CHECK(wblocked(&w,ch->x,ch->y)==expect,"separable voxel samples preserve original collision");
  }
  a->wx=ch->x;a->wy=ch->y;a->dead=1;
  CHECK(!wblocked(&w,ch->x,ch->y),"destroyed debris does not block walking");
  /* At the ceiling the old local pop-out could put the body above the map.
     A jammed walker also must not trigger a tube until safely recovered. */
  scene(0);w.man.x=RI(2);w.man.y=WHH;
  w.man.walk_safe=1;w.man.walk_safe_x=RI(25);w.man.walk_safe_y=RI(20);
  for(int y=0;y<10;y++)for(int x=0;x<15;x++)w.grid[IDX(x,y)]=MX_STEEL;
  w.ntubes=1;w.tubes[0]=(MxTube){.ax=w.man.x,.ay=w.man.y,.bx=RI(70),.by=RI(20),.vx=RI(60)};
  tick(0,0,0);
  CHECK(w.man.y==WHH&&w.man.x==RI(2)&&w.man.walk_jam>0,"ceiling jam refuses off-map escape");
  walk_tube_step(&w,DT);
  CHECK(w.man.x==RI(2)&&w.man.tubeCd==0,"jammed walker cannot activate tube");
  for(int n=0;n<20;n++)tick(0,0,0);
  CHECK(w.man.x==RI(25)&&w.man.y>=WHH&&!wblocked(&w,w.man.x,w.man.y),"ceiling jam restores valid safe point");
  if(failures){fprintf(stderr,"WALK_JUMP_FORGIVENESS_FAIL %d/%d\n",failures,checks);return 1;}
  printf("WALK_JUMP_FORGIVENESS_PASS cases=%d short_hop=1 held_height=1 coyote=1 no_double=1 edge=1 stomp=1 pad=1\n",checks);
  return 0;
}
