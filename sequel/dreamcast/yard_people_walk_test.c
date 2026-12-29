/* The reference below retains the eager pursuit-distance calculation from
   7fce8a4. Compare every actor byte and both player side effects, including
   false chase gates and the exact/adjacent pursuit distance boundaries. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static unsigned root_calls;
static float observed_root(float value);
#define sqrtf observed_root
#include "yard_people.c"
#undef sqrtf
static float observed_root(float value){root_calls++;return sqrtf(value);}

static void reference_walk(Yard *y,YPerson *a,float dt,int active){
    a->alarm=fade(a->alarm,dt);a->evading=fade(a->evading,dt);a->brace=fade(a->brace,dt);
    a->memory=fade(a->memory,dt);a->investigate=fade(a->investigate,dt);a->provoked=fade(a->provoked,dt);
    a->reaction=YP_WALK;
    if(a->visit>=0&&(!valid_building(y,a->visit)||!y->building[a->visit].standing))a->visit=-1;
    int building;float floor=yard_walk_at(y,a->p,&building);a->building=(int16_t)building;
    if(a->p.y>floor+.31f){a->fall+=20*dt;a->p.y=fmaxf(floor,a->p.y-a->fall*dt);return;}
    a->p.y=floor;a->fall=0;
    float d=length2(a->p.x-y->eye.x,a->p.z-y->eye.z);
    int chase=active&&a->enemy&&!a->alarm&&!a->evading&&!a->brace&&
        (y->people.x||y->people.z||y->done||a->provoked)&&
        d<(a->memory||a->investigate?11:7)&&fabsf(y->eye.y-a->p.y-1.86f)<1.2f&&can_see(y,a,d);
    if(chase){a->memory=3.4f;a->lastSeenX=y->eye.x;a->lastSeenZ=y->eye.z;}
    int investigate=active&&a->enemy&&!a->alarm&&!a->evading&&(a->memory||a->investigate);
    Vec target=a->dir>0?a->b:a->a;float rate=1;
    if(a->evading){target.x=a->p.x+a->evadeX*2;target.z=a->p.z+a->evadeZ*2;rate=2.9f;a->reaction=YP_DODGE;}
    else if(a->brace){a->yaw=atan2f(a->lookX-a->p.x,a->lookZ-a->p.z);a->reaction=YP_BRACE;return;}
    else if(a->alarm&&a->building<0){
        target.x=2*a->p.x-a->dangerX;target.z=2*a->p.z-a->dangerZ;rate=2.15f;a->reaction=YP_FLEE;
        if(fabsf(target.x-a->p.x)+fabsf(target.z-a->p.z)<.2f)target.x+=a->dir;
    }else if(chase){
        target=y->eye;rate=1.35f;a->reaction=YP_GUARD;
        if(d<1.15f&&!a->cool){a->cool=1.2f;y->stamina=fmaxf(0,y->stamina-10);y->guardWarning=.48f;}
        if(d<.7f)return;
    }else if((a->visit>=0&&(!investigate||a->p.y>.31f))||(a->alarm&&a->building>=0)){
        if(a->visit<0){a->visit=a->building;a->stop=1;a->dir=-1;}
        if(a->alarm){a->stop=1;a->dir=-1;rate=2.15f;a->reaction=YP_FLEE;}
        if(a->stop>0)target=yard_visit_target(y,a->visit,a->stop);
    }else if(investigate){
        target.x=a->memory?a->lastSeenX:a->eventX;target.z=a->memory?a->lastSeenZ:a->eventZ;
        rate=1.16f;a->reaction=YP_ALERT;
    }
    float dx=target.x-a->p.x,dz=target.z-a->p.z,len=length2(dx,dz);
    if(len<.12f){
        if(investigate){a->reaction=YP_ALERT;a->yaw+=dt*.8f;}
        else if(!chase){
            if(a->visit>=0){if(a->stop==2)a->dir=-1;if(a->stop==0)a->dir=1;a->stop+=a->dir;}
            else a->dir=-a->dir;
        }
        a->trackX=a->trackZ=a->stalled=0;a->best=FLT_MAX;return;
    }
    if(chase||a->alarm||a->evading||len<a->best-.12f){a->best=len;a->stalled=0;}
    else if((a->stalled+=dt)>2.4f){
        a->best=FLT_MAX;a->stalled=a->trackX=a->trackZ=0;a->dir=-a->dir;
        if(a->visit>=0){if(a->building>=0){a->stop=1;a->dir=-1;}else{a->stop=0;a->visit=-1;}}
        return;
    }
    float speed=fminf(len,fminf(a->speed*rate*dt,.25f)),u=dx/len,v=dz/len;
    if(!open_path(y,a,a->p.x+u*speed,a->p.z+v*speed,active)){
        float bias=(a->id&1)?1:-1;
        float sx=a->trackX?a->trackX:dx?copysignf(1,dx):bias;
        float sz=a->trackZ?a->trackZ:dz?copysignf(1,dz):bias;
        if(fabsf(dx)>fabsf(dz)&&open_path(y,a,a->p.x+sx*speed,a->p.z,active)){u=sx;v=0;}
        else if(open_path(y,a,a->p.x,a->p.z+sz*speed,active)){u=0;v=sz;}
        else if(open_path(y,a,a->p.x+sx*speed,a->p.z,active)){u=sx;v=0;}
        else if(open_path(y,a,a->p.x-sx*speed,a->p.z,active)){u=-sx;v=0;}
        else if(open_path(y,a,a->p.x,a->p.z-sz*speed,active)){u=0;v=-sz;}
        else return;
        if(u)a->trackX=u;
        if(v)a->trackZ=v;
        a->clear=0;
    }else if((a->clear+=speed)>.38f)a->trackX=a->trackZ=0;
    a->p.x+=u*speed;a->p.z+=v*speed;a->yaw=atan2f(u,v);a->phase+=speed*4.6f;
    a->p.y=yard_walk_at(y,a->p,&building);a->building=(int16_t)building;
}

static Yard actual,reference;
static unsigned cases,avoided,chasing,nonfinite;
static void check(YPerson person,Vec eye,float dt,int active,int mission){
    actual.eye=reference.eye=eye;
    actual.stamina=reference.stamina=75;
    actual.guardWarning=reference.guardWarning=.2f;
    actual.done=reference.done=mission==1;
    actual.people.x=reference.people.x=mission==3;
    actual.people.z=reference.people.z=mission==4?-1:0;
    if(mission==2)person.provoked=.5f;
    actual.people.active[0]=reference.people.active[0]=person;
    int gate=active&&person.enemy&&!fade(person.alarm,dt)&&!fade(person.evading,dt)&&
        !fade(person.brace,dt)&&(actual.people.x||actual.people.z||actual.done||fade(person.provoked,dt));
    unsigned before=root_calls;walk(&actual,actual.people.active,dt,active);
    unsigned actual_roots=root_calls-before;before=root_calls;
    reference_walk(&reference,reference.people.active,dt,active);
    unsigned reference_roots=root_calls-before;
    if(memcmp(actual.people.active,reference.people.active,sizeof(YPerson))||
       memcmp(&actual.stamina,&reference.stamina,sizeof actual.stamina)||
       memcmp(&actual.guardWarning,&reference.guardWarning,sizeof actual.guardWarning)){
        fprintf(stderr,"walk parity failed case=%u active=%d mission=%d dt=%a eye=(%a,%a,%a)\n",
            cases,active,mission,(double)dt,(double)eye.x,(double)eye.y,(double)eye.z);assert(0);
    }
    /* Empty test terrain is at y=0; falling returns before either version
       reaches pursuit. Every other false gate must avoid exactly one root. */
    unsigned skipped=person.p.y>.31f?0:!gate;
    assert(reference_roots==actual_roots+skipped);
    avoided+=skipped;chasing+=actual.people.active[0].reaction==YP_GUARD;
    nonfinite+=!isfinite(eye.x);cases++;
}
int main(void){
    static const float rates[]={30,60,120,180};
    float distances[]={-0.f,0,nextafterf(0,INFINITY),-.7f,
        nextafterf(.7f,-INFINITY),.7f,nextafterf(.7f,INFINITY),
        nextafterf(1.15f,-INFINITY),1.15f,nextafterf(1.15f,INFINITY),
        nextafterf(7,-INFINITY),7,nextafterf(7,INFINITY),
        nextafterf(11,-INFINITY),11,nextafterf(11,INFINITY),-11,INFINITY,NAN,FLT_MAX};
    for(unsigned flags=0;flags<32;flags++)for(int mission=0;mission<5;mission++)
      for(unsigned d=0;d<sizeof distances/sizeof *distances;d++)for(int memory=0;memory<2;memory++){
        float dt=1/rates[(flags+d+mission)%4];
        YPerson p={.id=3,.p={0,0,0},.a={-2,0,-3},.b={2,0,3},.phase=.2f,.speed=1.3f,
            .dir=1,.home=-1,.visit=-1,.building=-1,.rig=-1,.state=YP_STANDING,.best=FLT_MAX,
            .enemy=(flags>>1)&1,.alarm=flags&4?.5f:0,.evading=flags&8?.5f:0,.brace=flags&16?.5f:0,
            .memory=memory?.5f:0,.investigate=memory&&d%2?.5f:0,.evadeX=1,.evadeZ=-1,
            .lookX=2,.lookZ=-1,.lastSeenX=5,.lastSeenZ=2,.eventX=-4,.eventZ=3};
        check(p,(Vec){distances[d],1.86f+(d%4==0?1.2f:0),0},dt,flags&1,mission);
      }
    for(unsigned h=0;h<4;h++)for(int falling=0;falling<2;falling++){
        float dt=1/rates[h];
        YPerson p={.id=1,.p={0,falling?2:0,0},.a={-2,0,0},.b={2,0,0},.speed=1.5f,
            .enemy=1,.dir=1,.home=-1,.visit=-1,.building=-1,.rig=-1,.state=YP_STANDING,.best=FLT_MAX,
            .alarm=dt,.evading=nextafterf(dt,-INFINITY),.brace=dt,.provoked=.5f};
        check(p,(Vec){.9f,1.86f,0},dt,1,0);
    }
    assert(avoided&&chasing&&nonfinite);
    printf("YARD_PEOPLE_WALK_PASS %u byte-exact actor transitions; %u unused roots avoided; %u pursuit and %u nonfinite-eye cases\n",
        cases,avoided,chasing,nonfinite);return 0;
}
