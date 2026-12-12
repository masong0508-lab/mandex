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
  assert(!memcmp(buf_top,buf_bot,sizeof buf_top));
  if(expect_hit>=0)assert(hit==expect_hit);
  checks++;
  hits+=hit;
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
    settle(200,18);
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
