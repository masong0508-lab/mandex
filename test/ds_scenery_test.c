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
/* A lower display can miss both an edit and the following frame.
   It must still redraw, even when the upper camera already caught up. */
static void compare_views(int i){
  u8 old=world.grid[i];
  for(int phase=0;phase<2;phase++){
    world.grid[i]=phase?old:MX_WOOD;
    for(int t=0;t<4;t++){
      sync_scenery();
      paired_views=1;
      compare(200,18,t==0?0:t>=2?1:-1);
      int pct=100-mx_cells_left(&world)*100/(cells0?cells0:1);
      assert(demolished_pct()==gfx_clamp(pct,0,100));
      if(t==3)compare_overview();
      paired_views=0;
    }
  }
}
static void settle(int cx,int cy){
  for(int i=0;i<4;i++)compare(cx,cy,-1);
  compare(cx,cy,1);
}
/* Switch the shared lower backing store from the overview to the close
   aiming view, including a moving sling and a return to the overview. */
static void compare_aim(void){
  View actual={buf_bot,4,0,56},reference={buf_top,4,0,56};
  for(int tick=0;tick<5;tick++){
    memset(buf_top,0xa6,sizeof buf_top);
    memset(buf_bot,0x53,sizeof buf_bot);
    int hit=draw_scenery(&actual,1,12,149);
    paint_scenery(&reference,1,12,149);
    draw_voxels_window(&reference,12,149);
    assert(!memcmp(buf_top+12*256,buf_bot+12*256,137*256));
    if(tick==4)assert(hit);
    ++checks;hits+=hit;
  }
}

static void compare_panels(void){
  View actual={buf_bot,4,0,56},reference={buf_top,4,0,56};
  static MxWorld saved;
  saved=world;
  int old_score=disp_score,old_fur=gfx_man_fur,old_cel=cel_pal_active;
  for(int k=0;k<64;++k){
    world.pw_sel=k%PW_COUNT;world.valve_ok=k&1;
    world.pw_left[PW_TOWEL]=k%4;
    world.men=1+k%14;world.man.mode=k%7==0?MAN_WALK:MAN_FLY;
    world.targets[k%world.ntargets].alive^=1;
    disp_score=k*97;gfx_man_fur=(k/2)&1;
    cel_pal_active=(k/4)&1;gfx_set_man_art(cel_pal_active);
    if(k%4==0)world.grid[k*40]=0;
    int expected=gfx_clamp(100-mx_cells_left(&world)*100/(cells0?cells0:1),0,100);
    for(int j=0;j<3;++j){
      /* Change just the gauge on a hit, then just the character art. */
      if(j==2){gfx_man_fur^=1;cel_pal_active^=1;gfx_set_man_art(cel_pal_active);}
      int pct=(k+41*j)%101;
      assert(demolished_pct()==expected);
      memset(buf_bot,0x53,sizeof buf_bot);memset(buf_top,0x53,sizeof buf_top);
      paint_header(buf_top);top_hud(buf_bot);
      assert(!memcmp(buf_top,buf_bot,12*256));
      memset(buf_bot,0x53,sizeof buf_bot);
      paint_overview_panel(&reference);draw_overview_panel(&actual);
      assert(!memcmp(buf_top+164*256,buf_bot+164*256,28*256));
      paint_tool_tray(&reference);
      gfx_rect(buf_top,7,181,pct*80/100,6,pct<50?C_GOO:pct<85?C_GOLD:C_RED);
      draw_tool_tray(&actual,pct);
      assert(!memcmp(buf_top+149*256,buf_bot+149*256,43*256));
    }
  }
  world=saved;disp_score=old_score;gfx_man_fur=old_fur;
  cel_pal_active=old_cel;gfx_set_man_art(old_cel);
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
      assert(upper_tiles.live.count>0 && upper_tiles.live.count<=DS_SWAY_CAP);
      assert(lower_tiles.live.count>0 && lower_tiles.live.count<=DS_SWAY_CAP);
      world.ox[i]=-RI(3);world.oy[i]=RI(1);compare(200,18,1);compare_overview();
      mx_set_wobble(&world,0);mx_set_wobble(&world,1);settle(200,18);
      assert(upper_tiles.left==upper_tiles.end);
      /* A new hit at the very same column must undo the settled image. */
      world.wob_on=1;world.wob_left[y]=x;world.wob_end[y]=x+1;
      world.oy[i]=-RI(2);compare(200,18,0);settle(200,18);
      mx_set_wobble(&world,0);mx_set_wobble(&world,1);settle(200,18);
      break;
    }
    int damaged=0;
    for(int i=0;i<MX_ROWS*MX_COLS;i++){
      int x=i%MX_COLS,y=i/MX_COLS;
      if(x<51||x>110||y<6||y>49||!world.paper[i]||world.grid[i])continue;
      compare_views(i);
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
    settle(0,56);compare_aim();
    mx_set_pull(&world,R(-7),R(4));
    compare(0,56,0);settle(0,56);
    compare_aim();compare_overview();compare_panels();
    if(district<2){
      for(int k=0;k<world.ntargets;k++)world.targets[k].alive=0;
      world.winT=RI(2);
      mx_update(&world,DT);on_events();
    }
  }
  /* A dense, unindexed strip overflows both lists. Even changes to
     late entries must appear on the next cache hit, including clipping. */
  memset(world.grid,MX_BRICK,sizeof world.grid);
  world.wob_on=1;world.wob_indexed=0;
  settle(201,19);compare_overview();
  assert(upper_tiles.live.count>DS_SWAY_CAP && lower_tiles.live.count>DS_SWAY_CAP);
  world.ox[46*MX_COLS+113]=-RI(2);
  world.oy[46*MX_COLS+113]=RI(1);
  compare(201,19,1);compare_overview();
  title_t=0;title_top(&title);
  assert(!memcmp(first,buf_top,sizeof first));
  compare(0,56,0);settle(0,56);
  printf("DS_SCENERY_PASS comparisons=%u hits=%u districts=3\n",checks,hits);
}
