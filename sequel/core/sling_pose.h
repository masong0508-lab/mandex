#ifndef GH_SLING_POSE_H
#define GH_SLING_POSE_H

/* Camera-relative secondary motion for Wreck Run. Only the simulation
   writes these values. A dropped render or additional draw is harmless. */
typedef struct { float x,v; } SlingSpring;
typedef struct {
    float vx,vy,vz;
    SlingSpring belly,hip,sway,towel;
    float lean,show,inflate;
    int airborne;
} SlingPose;

static inline float sling_bound(float x,float cap){
    return x < -cap ? -cap : x > cap ? cap : x;
}
static inline void sling_spring(SlingSpring *s,float impulse,float k,float damping,float dt){
    s->v=sling_bound(s->v+impulse,40);
    s->v-=(k*s->x+damping*s->v)*dt;
    s->x=sling_bound(s->x+s->v*dt,1.5f);
}
static inline void sling_step(SlingPose *p,float dt,float vx,float vy,float vz,
        float sy,float cy,float gravity,int airborne,int charging,int flying,int diving,float valve){
    if(dt<=0)return;
    float dx=vx-p->vx,dz=vz-p->vz,dy=vy-p->vy;
    /* Exclude free fall, including the reduced gravity of the Towel. */
    if(airborne || p->airborne)dy+=gravity*dt;
    p->vx=vx;p->vy=vy;p->vz=vz;p->airborne=airborne;
    float thrust=dx*sy+dz*cy,side=dx*cy-dz*sy;
    /* Original Mandex spring rates and gains. The launch stretches
       back along the flight path, a landing compresses vertically. */
    sling_spring(&p->belly,-.45f*(dy+thrust*.65f),400,7,dt);
    sling_spring(&p->hip,-.35f*(dy+thrust*.48f)+dt*32*p->belly.x,250,6,dt);
    sling_spring(&p->sway,-.45f*side,280,9,dt);
    sling_spring(&p->towel,-.38f*thrust+.18f*dy,115,5,dt);
    p->lean+=((flying?(diving?.43f:1.f):0)-p->lean)*dt*17;
    p->inflate+=(valve-p->inflate)*dt*13;
    if(airborne || flying)p->show=.95f;
    else if(charging)p->show=0;
    else if(p->show>0)p->show-=dt;
}
#endif
