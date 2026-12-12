/* Compare each reuse and refresh with a fresh paint, including restoration
   of the title image after the same RAM has held gameplay scenery. */
#include <assert.h>
#include <stdio.h>
#define main ds_frontend_harness
#include "../ds/source/main.c"
#undef main

static unsigned checks,hits;
static void compare(int cx,int cy,int expect_hit){
  View actual={buf_top,4,cx,cy},reference={buf_bot,4,cx,cy};
  memset(buf_top,0xa6,sizeof buf_top);
  memset(buf_bot,0x53,sizeof buf_bot);
  int hit=draw_scenery(&actual,1,0,192);
  paint_scenery(&reference,1,0,192);
  draw_voxels(&reference);
  assert(!memcmp(buf_top,buf_bot,sizeof buf_top));
  if(expect_hit>=0)assert(hit==expect_hit);
  checks++;
  hits+=hit;
}
static void compare_overview(void){
  View actual={buf_bot,2,-8,-22},reference={buf_top,2,-8,-22};
  for(int tick=0;tick<5;tick++){
    memset(buf_top,0xa6,sizeof buf_top);
    memset(buf_bot,0x53,sizeof buf_bot);
    int hit=draw_scenery(&actual,0,0,164);
    paint_scenery(&reference,0,0,164);
    draw_voxels_window(&reference,0,164);
    assert(!memcmp(buf_top,buf_bot,164*256));
    if(tick==4)assert(hit);
    checks++;hits+=hit;
  }
}
static void settle(int cx,int cy){
  for(int i=0;i<4;i++)compare(cx,cy,-1);
  compare(cx,cy,1);
}
int main(void){
  gfx_init();mx_meta_init(&stats);mx_options_default(&opt);
  load_level(39);
  View title={buf_top,4,0,0};
  title_t=0;title_top(&title);
  static u8 first[sizeof buf_top];
  memcpy(first,buf_top,sizeof first);
  for(int district=0;district<3;district++){
    assert(world.district==district);
    compare(200,18,0);
    settle(200,18);compare_overview();
    for(int i=0;i<MX_ROWS*MX_COLS;i++)if(world.grid[i]&&i%MX_COLS>=55&&i%MX_COLS<109&&i/MX_COLS>6&&i/MX_COLS<48){
      int x=i%MX_COLS,y=i/MX_COLS;
      real hp=world.hp[i];
      world.hp[i]=1;world.damage_revision++;compare(200,18,0);settle(200,18);
      world.hp[i]=hp;world.brk[i]=1;world.damage_revision++;compare(200,18,0);settle(200,18);
      world.brk[i]=0;world.damage_revision++;world.wob_on=1;
      world.wob_left[y]=x;world.wob_end[y]=x+1;
      world.ox[i]=RI(3);compare(200,18,0);settle(200,18);
      compare_overview();
      world.ox[i]=-RI(3);world.oy[i]=RI(1);compare(200,18,1);compare_overview();
      mx_set_wobble(&world,0);mx_set_wobble(&world,1);settle(200,18);
      break;
    }
    int damaged=0;
    for(int i=0;i<MX_ROWS*MX_COLS;i++){
      int x=i%MX_COLS,y=i/MX_COLS;
      if(x<51||x>110||y<6||y>49||!world.paper[i]||world.grid[i])continue;
      world.grid[i]=MX_WOOD;
      compare(200,18,0);settle(200,18);
      world.grid[i]=0;
      compare(200,18,0);settle(200,18);
      world.paper[i]=0;
      compare(200,18,0);settle(200,18);
      world.paper_torn=1;
      compare(200,18,0);settle(200,18);
      damaged=1;
      break;
    }
    assert(damaged);
    settle(0,56);
    mx_set_pull(&world,R(-7),R(4));
    compare(0,56,0);settle(0,56);
    if(district<2){
      for(int k=0;k<world.ntargets;k++)world.targets[k].alive=0;
      world.winT=RI(2);
      mx_update(&world,DT);on_events();
    }
  }
  title_t=0;title_top(&title);
  assert(!memcmp(first,buf_top,sizeof first));
  compare(0,56,0);settle(0,56);
  printf("DS_SCENERY_PASS comparisons=%u hits=%u districts=3\n",checks,hits);
}
