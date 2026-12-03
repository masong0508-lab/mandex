#include "../core/market.h"
#include "../core/support_pose.h"
#include "../core/invitation_profile.h"
#include "../core/cinema.h"
#include <stdio.h>

/* Identify painted foreground pixels independently of the room, captions
   and lamp animation. Only the native RGB555 palettes are used here. */
typedef uint16_t Color;
#define C(rgb) ((Color)(0x8000u|(((rgb)>>19)&31u)|(((rgb)>>6)&992u)|(((uint32_t)(rgb)<<7)&31744u)))
#include "../core/conversation_art.h"
#include "../core/bench_twist.h"
#include "../core/seated_cast.h"
static const Color pickup_cream=C(0xffdfa6);
#undef C

static GhState pose;
const GhState *gh_state(void){return &pose;}
const char *gh_prompt(void){return "";}

/* Freeze the camera and ambient clock. Only motions in the bench
   choreography can change pixels around the two characters. */
static unsigned bench_pixels(int remaining){
  pose.bench_ticks=remaining;
  gh_draw();
  const uint16_t *fb=gh_pixels();
  unsigned hash=2166136261u;
  for(int y=GH_GROUND-57;y<=GH_GROUND;y++){
    for(int x=GH_BATHER-32;x<GH_BATHER+32;x++){
      hash^=fb[y*GH_WIDTH+x-pose.camera];
      hash*=16777619u;
    }
  }
  return hash;
}

static int check_motion(const char *stage,int start,int end){
  unsigned hashes[GH_BENCH_DANCE-GH_BENCH_STEAM];
  unsigned previous=0;
  int unique=0, longest=0, hold=0, settled_changes=0;
  for(int t=start;t>end;t--){
    unsigned h=bench_pixels(t);
    int known=0;
    for(int j=0;j<unique;j++)if(hashes[j]==h)known=1;
    if(!known)hashes[unique++]=h;
    hold=(h==previous)?hold+1:1;
    if(hold>longest)longest=hold;
    if(t<end+12 && h!=previous)settled_changes++;
    previous=h;
  }
  printf("%s: %d distinct couple poses, longest hold %d ticks, %d end-beat changes\n",
         stage,unique,longest,settled_changes);
  return (unique<14 || longest>12 || settled_changes<2);
}

static int support_geometry(void){
  for(int facing=-1;facing<=1;facing+=2)for(int gesture=0;gesture<=8;gesture+=2){
    GhSupportPose first=gh_support_pose(0,120,facing,gesture),prev=first;
    for(int tick=1;tick<=120;++tick){
      GhSupportPose p=gh_support_pose(tick,120,facing,gesture);
      if(p.hip_y<-12||p.hip_y>-10||p.chest_y!=p.hip_y-11||p.head_y!=p.chest_y-9)return 1;
      for(int i=0;i<2;++i){
        if(p.foot_x[i]!=first.foot_x[i]||p.foot_y[i]!=-2||
           p.knee_y[i]<=p.hip_y||p.knee_y[i]>=p.foot_y[i]||
           p.shoulder_y[i]!=p.chest_y+1)return 1;
        if(gh_phys_abs(p.knee_x[i]-prev.knee_x[i])>2 ||
           gh_phys_abs(p.hand_y[i]-prev.hand_y[i])>2)return 1;
      }
      prev=p;
    }
    if(prev.hip_x!=first.hip_x||prev.hip_y!=first.hip_y)return 1;
  }
  return 0;
}
/* The ordinary covered balance step keeps one foot planted and
   returns both feet to the exact starting position. */
static int balance_step_geometry(void){
    int cases=0;
    for(int facing=-1;facing<=1;facing+=2)for(int gesture=0;gesture<=8;gesture+=2){
        int outer=facing>0?0:1,planted=1-outer;
        GhSupportPose start=gh_support_step_pose(0,120,facing,gesture),prev=start;
        int peak=0,lift=0;
        for(int tick=1;tick<=120;++tick){
            GhSupportPose p=gh_support_step_pose(tick,120,facing,gesture);
            int span=p.foot_x[1]-p.foot_x[0];
            if(span<12||span>17||p.foot_x[planted]!=start.foot_x[planted]||
               p.foot_y[planted]!=-2||p.foot_y[outer]<-4||p.foot_y[outer]>-2)return 1;
            if(gh_phys_abs(p.foot_x[outer]-prev.foot_x[outer])>1||
               gh_phys_abs(p.foot_y[outer]-prev.foot_y[outer])>1)return 1;
            if(tick>=36&&tick<=84&&(span!=17||p.foot_y[outer]!=-2))return 1;
            for(int i=0;i<2;++i)
                if(p.knee_y[i]<=p.hip_y||p.knee_y[i]>=p.foot_y[i]||
                   p.shoulder_y[i]!=p.chest_y+1)return 1;
            if(span>peak)peak=span;
            if(p.foot_y[outer]<-2)lift=1;
            prev=p;++cases;
        }
        if(peak!=17||!lift||prev.hip_x!=start.hip_x||prev.hip_y!=start.hip_y||
           prev.foot_x[outer]!=start.foot_x[outer]||prev.foot_y[outer]!=-2)return 1;
    }
    printf("Covered balance step: %d checked poses\n",cases);
    return 0;
}
/* Both authored models must retain a curved chest/abdomen and a
   narrower waist at all supported raster scales, without row gaps. */
static int body_profile_geometry(void){
    int cases=0;
    for(int guest=0;guest<2;++guest){
        const char *const *rows=guest?guest_body_cel:body_cel;
        GhInvSpan spans[GH_INV_BODY_ROWS];
        for(int i=0;i<GH_INV_BODY_ROWS;++i)spans[i]=gh_inv_row(rows[i]);
        for(int sx=1;sx<=4;++sx)for(int sy=1;sy<=4;++sy){
            GhInvSpan top=gh_inv_scan(rows,0,sx,sy);
            GhInvSpan mid=gh_inv_scan(rows,5*sy,sx,sy);
            GhInvSpan belly=gh_inv_scan(rows,9*sy,sx,sy);
            GhInvSpan waist=gh_inv_scan(rows,15*sy,sx,sy);
            int tw=top.right-top.left,mw=mid.right-mid.left;
            int bw=belly.right-belly.left,ww=waist.right-waist.left;
            if(mw<=tw || bw<=ww || mw<=ww || bw<8*sx)return 1;
            GhInvSpan prev=top;
            for(int y=0;y<GH_INV_BODY_ROWS*sy;++y){
                GhInvSpan r=gh_inv_scan(rows,y,sx,sy);
                GhInvSpan fast=gh_inv_scan_cached(spans,y,sx,sy);
                if(fast.left!=r.left||fast.right!=r.right)return 1;
                if(r.left<0 || r.right>16*sx || r.left>=r.right ||
                   r.left>=prev.right || prev.left>=r.right)return 1;
                if(sy==1){
                    GhInvSpan exact=gh_inv_row(rows[y]);
                    if(r.left!=exact.left*sx||r.right!=exact.right*sx)return 1;
                }else if(gh_phys_abs(r.left-prev.left)>sx ||
                         gh_phys_abs(r.right-prev.right)>sx)return 1;
                prev=r;++cases;
            }
        }
        for(int row=1;row<7;++row){
            if(gh_phys_abs(gh_inv_wrap_width(guest,row)-gh_inv_wrap_width(guest,row-1))>3)return 1;
        }
        if(gh_inv_wrap_width(guest,3)<=gh_inv_wrap_width(guest,0) ||
           gh_inv_wrap_width(guest,3)<=gh_inv_wrap_width(guest,6))return 1;
    }
    if(gh_inv_row(body_cel[5]).right-gh_inv_row(body_cel[5]).left<=
       gh_inv_row(guest_body_cel[5]).right-gh_inv_row(guest_body_cel[5]).left)return 1;
    printf("Invitation body profiles: %d connected raster rows across both models\n",cases);
    return 0;
}
/* Measure each fabric separately across the reverse shot. */
static unsigned char wrap_color[32768];
static int cloth_width(int remaining,int pickup) {
    pose.bench_ticks=remaining;
    gh_draw();

    const uint16_t *pixels=gh_pixels();
    int left=GH_WIDTH,right=0;
    for(int y=111;y<=140;++y)for(int x=107;x<176;++x) {
        Color c=pixels[y*GH_WIDTH+x];
        if(pickup ? c!=pickup_cream : !wrap_color[c&32767])continue;
        if(x<left)left=x;
        if(x>right)right=x;
    }
    return right>=left?right-left+1:0;
}
/* Locate the painted fingers independently of their stage position, then
   follow the forearm's actual pixels back from the wrist toward the elbow. */
static int near_arm_reach(const Color *fb) {
    for(int y=114;y<129;++y)for(int x=91;x<132;++x) {
        int matches=1;
        for(int v=3;v<9 && matches;++v)for(int u=0;u<13;++u) {
            int ink=(unsigned char)bench_palm[v][u]-'@';
            if(ink>0 && fb[(y+v)*GH_WIDTH+x+u]!=portrait_palette[1][ink]) {
                matches=0;break;
            }
        }
        if(!matches)continue;
        /* The hand now reaches diagonally down from a visible bent elbow.
           Walk connected arm pixels, so background visible between a loose
           hand and the actor cannot pass the test. */
        enum { LEFT=85, TOP=96, W=51, H=42 };
        unsigned char seen[W*H]={0};
        int queue[W*H],take=0,put=0;
        for(int ey=101;ey<=107;++ey)for(int ex=92;ex<=98;++ex) {
            for(int k=0;k<17;++k)if(fb[ey*GH_WIDTH+ex]==bench_forearm_ramp[k]) {
                int i=(ey-TOP)*W+ex-LEFT;
                seen[i]=1;queue[put++]=i;break;
            }
        }
        while(take<put) {
            int at=queue[take++],ex=at%W,ey=at/W;
            if(gh_phys_abs(ex+LEFT-x)<=3 && gh_phys_abs(ey+TOP-(y+7))<=3)
                return x;
            for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i) {
                int nx=ex+i,ny=ey+j;
                if((unsigned)nx>=W || (unsigned)ny>=H || seen[ny*W+nx])continue;
                seen[ny*W+nx]=1;
                Color c=fb[(TOP+ny)*GH_WIDTH+LEFT+nx];
                for(int k=0;k<17;++k)if(c==bench_forearm_ramp[k]) {
                    queue[put++]=ny*W+nx;break;
                }
            }
        }
        return -1;
    }
    return -1;
}
/* Both the supporting palm and the opposite foot touch the bench.
   Their distinct painted marks should stay fixed as the torso sways. */
static int bench_contacts(const Color *fb) {
    for(int side=0;side<2;++side) {
        int hits=0,marks=0;
        for(int y=78;y<=79;++y)for(int x=side?96:1;x<(side?115:20);++x) {
            int index=(unsigned char)twist_cel[y][x]-'@';
            if(index<=0)continue;
            Color c=twist_palette[index];
            if((c&31)<=((c>>5)&31)+7)continue;
            ++marks;
            if(fb[(59+y)*GH_WIDTH+87+x]==c)++hits;
        }
        if(marks<14 || hits!=marks)return 0;
    }
    return 1;
}
static int seated_twist(void) {
    for(int bare=0;bare<=1;++bare) {
        int first=0,previous=0;
        pose.bath_bare=bare;
        for(int tick=0;tick<=26;++tick) {
            pose.bench_ticks=GH_BENCH_ROCK-120-tick;
            gh_draw();
            const Color *fb=gh_pixels();
            int reach=near_arm_reach(fb);
            if(!bench_contacts(fb) || reach<91 || (tick && gh_phys_abs(reach-previous)>2)) {
                printf("Lost seated support or continuous forearm at tick %d, reach %d, costume %d\n",
                       tick,reach,bare);
                return 1;
            }
            if(!tick)first=reach;
            previous=reach;
        }
        printf("Connected palm moves from x=%d to x=%d, costume %d\n",first,previous,bare);
        if(first-previous<(bare?3:7))return 1;
    }
    return 0;
}
/* During the medium two-shot count each actor's distinct painted skin
   tones above the towel. Hash only those pixels, so moving steam or cloth
   alone cannot pass the motion check. Coordinates are in the DS framebuffer. */
/* Check both feet of each actor against the suit-independent seated art.
   The soles and ankles are stationary for the entire front-facing duet. */
static int feet_on_floor(const Color *fb) {
    const int left[]={68,130};
    for(int actor=0;actor<2;++actor)for(int foot=0;foot<2;++foot) {
        int count=0;
        for(int y=98;y<106;++y)for(int x=foot*38;x<(foot+1)*38;++x) {
            int ink=(unsigned char)seated_cast[actor][y][x]-'@';
            if(ink<=0)continue;
            if(fb[(57+y)*GH_WIDTH+left[actor]+x]!=portrait_palette[actor][ink])return 0;
            ++count;
        }
        if(count<22)return 0;
    }
    return 1;
}

static int towel_duet_visible(void) {
    static unsigned char owners[32768];
    for(int actor=0;actor<2;++actor)for(int tone=1;tone<=60;++tone) {
        unsigned c=portrait_palette[actor][tone]&32767;
        if((c&31)>12 && (c&31)>((c>>5)&31)+3 && ((c>>5)&31)>=(c>>10))
            owners[c]|=(unsigned char)(1<<actor);
    }
    unsigned previous[2]={0,0};
    int changed[2]={0,0},minimum[2]={GH_WIDTH*GH_HEIGHT,GH_WIDTH*GH_HEIGHT};
    for(int tick=24;tick<=300;tick+=3) {
        unsigned hash[2]={2166136261u,2166136261u};
        int count[2]={0,0},faces[2]={0,0},chests[2]={0,0};
        pose.bench_ticks=GH_BENCH_STEAM-tick;
        gh_draw();
        const uint16_t *fb=gh_pixels();
        if(!feet_on_floor(fb)) {
            printf("Lost a planted foot at duet tick %d\n",tick);
            return 1;
        }
        for(int i=0;i<2;++i) {
            for(int y=57;y<118;++y)for(int x=61;x<201;++x) {
                uint16_t c=fb[y*GH_WIDTH+x];
                if(owners[c&32767]==(1<<i)) {
                    hash[i]=(hash[i]^(unsigned)(y*GH_WIDTH+x))*16777619u;
                    ++count[i];
                    if(y<85)++faces[i];
                    if(y>=92)++chests[i];
                }
            }
            if(faces[i]<45 || chests[i]<220) {
                printf("Obscured face or chest for actor %d at towel tick %d\n",i,tick);
                return 1;
            }
            if(count[i]<minimum[i])minimum[i]=count[i];
            if(tick>24 && hash[i]!=previous[i])++changed[i];
            previous[i]=hash[i];
        }
    }
    printf("Towel duet at DS resolution: %d/%d exposed upper-body pixels, %d/%d moving samples\n",
           minimum[0],minimum[1],changed[0],changed[1]);
    return changed[0]<45 || changed[1]<45;
}
/* The towel-hook choice must be visible on the character himself, on
   both reverse cuts, before the separate pickup prop crosses the waist. */
static int rear_costume(void) {
    int ticks[]={GH_BENCH_ROCK-58,GH_BENCH_STEAM+14};
    for(unsigned n=0;n<sizeof ticks/sizeof ticks[0];++n) {
        int warmth[2]={0,0},fabric[2]={0,0};
        for(int bare=0;bare<=1;++bare) {
            pose.bench_ticks=ticks[n];pose.bath_bare=bare;
            gh_draw();
            for(int y=126;y<=136;++y)for(int x=128;x<=146;++x) {
                unsigned c=gh_pixels()[y*GH_WIDTH+x];
                int r=c&31,g=(c>>5)&31,b=(c>>10)&31;
                if(r>=12 && r>g+4 && g>=b)++warmth[bare];
                if(wrap_color[c&32767])++fabric[bare];
            }
        }
        printf("Rear costume at %d: fabric %d/%d, skin %d/%d\n",ticks[n],fabric[0],fabric[1],warmth[0],warmth[1]);
        if(fabric[0]<25 || fabric[1]!=0 || warmth[1]<warmth[0]+60)return 1;
    }
    return 0;
}

static int connected_speaker(int guest) {
    static unsigned char palette[32768],seen[GH_WIDTH*GH_HEIGHT];
    static unsigned short queue[GH_WIDTH*GH_HEIGHT];
    for(int i=0;i<32768;++i)palette[i]=0;
    for(int i=1;i<=60;++i)palette[portrait_palette[guest][i]&32767]=1;
    int min_hand=GH_WIDTH,max_hand=0;
    for(int tick=2;tick<89;tick+=6) {
        pose.bench_ticks=(guest?GH_BENCH_GREETING:GH_BENCH_REPLY)-tick;
        gh_draw();
        const Color *pixels=gh_pixels();
        int left=guest?72:32;
        int start=105*GH_WIDTH+left+85;
        if(!palette[pixels[start]&32767])return 1;
        for(int i=0;i<GH_WIDTH*GH_HEIGHT;++i)seen[i]=0;
        int take=0,put=0;queue[put++]=(unsigned short)start;seen[start]=1;
        int hand=GH_WIDTH,face_pixels=0,hip_pixels=0;
        while(take<put) {
            int at=queue[take++],x=at%GH_WIDTH,y=at/GH_WIDTH;
            if(y>=73 && y<=114 && x<hand)hand=x;
            if(y>=32 && y<53)++face_pixels;
            if(y>=139 && y<154)++hip_pixels;
            const int offsets[]={-1,1,-GH_WIDTH,GH_WIDTH};
            for(int k=0;k<4;++k) {
                int n=at+offsets[k];
                if(n<(left+14*GH_WIDTH) || n>=164*GH_WIDTH || n%GH_WIDTH<left ||
                   n%GH_WIDTH>=left+160 || seen[n] || !palette[pixels[n]&32767])continue;
                seen[n]=1;queue[put++]=(unsigned short)n;
            }
        }
        /* The palm or bent elbow is outside the rib cage. Only pixels
           reached from the chest can extend this observed silhouette. */
        if(hand>left+28 || face_pixels<350 || hip_pixels<700)return 1;
        if(hand<min_hand)min_hand=hand;
        if(hand>max_hand)max_hand=hand;
    }
    printf("Connected %s portrait: outer arm travels %d native pixels\n",
           guest?"bather":"Mandex",max_hand-min_hand);
    return max_hand-min_hand<(guest?4:2);
}

/* Verify possible destination shifts for every opaque front-portrait
   pixel, including diagonal movements over adjacent tile boundaries. */
static int portrait_mask_coverage(void){
    unsigned checked=0;
    for(int model=0;model<2;++model)for(int y=0;y<GH_PORTRAIT_H;++y)
        for(int x=0;x<GH_PORTRAIT_W;++x){
            if((unsigned char)portrait_art[model][y][x]<='@')continue;
            for(int dy=-4;dy<=4;dy+=4)for(int dx=-4;dx<=4;dx+=4){
                int tx=x+dx,ty=y+dy;
                if((unsigned)tx>=GH_PORTRAIT_W||(unsigned)ty>=GH_PORTRAIT_H)continue;
                unsigned mask=gh_cine_portrait_mask(portrait_tiles[model],ty/16,GH_PORTRAIT_H/16,GH_PORTRAIT_W/16);
                if(!(mask&(1u<<(tx/16))))return 1;
                ++checked;
            }
        }
    printf("PORTRAIT_MASK_PASS %u bounded foreground samples\n",checked);
    return 0;
}
int main(void){
  pose.area=GH_BATH;
  pose.x=GH_BATHER;
  pose.y=GH_GROUND;
  pose.camera=pose.x-110;
  pose.facing=1;
  pose.grounded=1;
  pose.bench_seen=1;
  pose.won=1;
  pose.frame=127;
  pose.bath_bare=1;
  int wide=check_motion("Seated dance",GH_BENCH_DANCE,GH_BENCH_ROCK);
  int close=check_motion("Close shots",GH_BENCH_ROCK,GH_BENCH_STEAM);
  /* Freeze ambient time, and verify distinct framing and reaction motion. */
  pose.bath_bare=0;
  unsigned greeting=bench_pixels(GH_BENCH_GREETING-1);
  unsigned reply=bench_pixels(GH_BENCH_REPLY-1);
  unsigned welcome=bench_pixels(GH_BENCH_WELCOME-1);
  unsigned settle=bench_pixels(GH_BENCH_SETTLE-1);
  unsigned goodbye=bench_pixels(GH_BENCH_OUTRO-1);
  unsigned returned=bench_pixels(GH_BENCH_RETURN-1);
  int reaction_failure=(greeting==reply || goodbye==returned ||
      greeting==bench_pixels(GH_BENCH_GREETING-22) ||
      reply==bench_pixels(GH_BENCH_REPLY-22) ||
      goodbye==bench_pixels(GH_BENCH_OUTRO-22) ||
      welcome==bench_pixels(GH_BENCH_WELCOME-60) ||
      settle==bench_pixels(GH_BENCH_SETTLE-60));
  if(reaction_failure) puts("Invitation framing lacks a distinct animated reaction");
  int geometry=support_geometry();
  if(geometry)puts("Covered support geometry lost planted feet or a connected joint");
  int profiles=body_profile_geometry();
  if(profiles)puts("Invitation body contour or waist shape regressed");
  int balance=balance_step_geometry();
  if(balance)puts("Covered balance step lost its planted foot or smooth return");
  pose.bath_bare=0;
  for(int i=1;i<=60;++i) {
    Color c=twist_palette[i];int r=c&31,g=(c>>5)&31,b=(c>>10)&31;
    if(g>=r+2 && b>=r+1)wrap_color[c&32767]=1;
  }
  int entry=cloth_width(GH_BENCH_ROCK-120,0),seated=cloth_width(GH_BENCH_STEAM+2,0);
  printf("Wrapped seat width at native resolution: %d to %d pixels\n",entry,seated);
  if(entry<30 || seated<entry+3 || seated_twist())return 1;
  pose.bath_bare=1;
  for(int t=GH_BENCH_ROCK-120;t>GH_BENCH_STEAM;--t) {
    if(cloth_width(t,1)) {
      puts("Towel appeared before pickup on a bare visit");
      return 1;
    }
  }
  if(!cloth_width(GH_BENCH_STEAM-8,1)) {
    puts("Missing shared towel during the lift");
    return 1;
  }
  if(rear_costume()){ puts("Rear view lost the towel-hook costume choice");return 1; }
  return portrait_mask_coverage() || connected_speaker(1) || connected_speaker(0) || towel_duet_visible() || wide || close || reaction_failure || geometry || profiles || balance;
}
