/* Every material pair, every damage-class boundary, and the fracture
 * threshold on both sides. The oracle is the original production limit. */
#include <stdio.h>
#include "../core/mx.c"
static MxWorld world;
#ifdef MX_FIXED
/* Check the actual solver against the former Q12 stiffness product.
   Use a single live joint with a stationary anchor and the smallest
   representable step, so even the stiffest pull stays below the cap. */
static int check_forces(void){
  unsigned checks=0;
  real dt=1,fd[MX_NMAT];
  for(int m=1;m<MX_NMAT;m++)fd[m]=RI(1)-rmul(MATS[m].damp,dt);
  wob_nact=1;wob_act[0]=0;wob_nb[0]=1;
  for(int m=1;m<MX_NMAT;m++)for(int j=1;j<MX_NMAT;j++){
    world.grid[0]=m;world.grid[1]=j;
    int k=MATS[m].K<MATS[j].K?MATS[m].K:MATS[j].K;
    if(k<=0 || k>18000)return 1;
    for(int x=-RI(2)-1;x<=RI(2)+1;x++){
      world.ox[0]=world.oy[0]=world.ovx[0]=world.ovy[0]=0;
      world.ox[1]=x;world.oy[1]=-x;
      real force=rmul(RI(k),rclamp(x,-RI(2),RI(2)));
      real vx=rmul(rmul(rmul(force,invd[m]),dt),fd[m]);
      real vy=rmul(rmul(rmul(-force,invd[m]),dt),fd[m]);
#if MX_WOB_CACHE_DAMP
      wobble_step(&world,dt,fd);
#else
      wobble_step(&world,dt);
#endif
      if(world.ovx[0]!=vx || world.ovy[0]!=vy){
        fprintf(stderr,"spring mismatch materials=%d/%d extension=%d\n",m,j,x);
        return 1;
      }
      checks++;
    }
  }
  printf("WOB_FORCE_PASS cases=%u\n",checks);
  return 0;
}
#endif
int main(void){
  init_mats();
  unsigned checks=0,small=0;
#ifdef MX_FIXED
  if(check_forces())return 1;
  const real eps=1;
#else
  const real eps=R(0.00001);
#endif
  for(int m=1;m<MX_NMAT;m++)for(int j=1;j<MX_NMAT;j++){
    real mh=RI(MATS[m].hp),jh=RI(MATS[j].hp);
    const real a[]={0,mh/4-eps,mh/4,mh/4+eps,mh/2-eps,mh/2,mh/2+eps,mh};
    const real b[]={0,jh/4-eps,jh/4,jh/4+eps,jh/2-eps,jh/2,jh/2+eps,jh};
    world.grid[0]=(uint8_t)m;world.grid[1]=(uint8_t)j;
    for(unsigned u=0;u<sizeof a/sizeof *a;u++)for(unsigned v=0;v<sizeof b/sizeof *b;v++){
      world.hp[0]=a[u];world.hp[1]=b[v];
      real lim=joint_break_limit(&world,0,1,m,j);
      const real probes[]={0,R(0.04),R(0.08),R(0.084),R(0.1),R(0.2),
                           lim-eps,lim,lim+eps,R(1),R(3),R(6),R(100)};
      for(unsigned n=0;n<sizeof probes/sizeof *probes;n++){
        real strain=probes[n];
        int expect=strain>lim;
        int actual=joint_should_break(&world,0,1,m,j,strain);
        checks++;
#if MX_WOB_JOINT_EARLY_REJECT
        if(strain<=wob_min_joint)small++;
#endif
        if(actual!=expect){
          fprintf(stderr,"joint mismatch materials=%d/%d hp=%g/%g strain=%g limit=%g\n",m,j,
                  (double)RTOF(a[u]),(double)RTOF(b[v]),(double)RTOF(strain),(double)RTOF(lim));
          return 1;
        }
      }
    }
  }
  printf("WOB_JOINT_THRESHOLD_PASS checks=%u conservative_early_rejections=%u\n",checks,small);
  return 0;
}
