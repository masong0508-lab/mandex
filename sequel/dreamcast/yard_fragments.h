#ifndef GH_YARD_FRAGMENTS_H
#define GH_YARD_FRAGMENTS_H
#include <float.h>
#include <string.h>
/* Independent compact structural rubble. Uses Vec and YM_* from yard.h. */
#ifndef Y_FRAGMENT_LIMIT
#ifdef GH_HANDHELD_DS
#define Y_FRAGMENT_LIMIT 32
#else
#define Y_FRAGMENT_LIMIT 384
#endif
#endif
/* Full wall plates and roof ties keep one finite identity. Every authored
   child has a rotation-safe radius below eight metres, so overlapping
   centres are always in the same or neighboring sixteen-metre cells. */
enum {YF_CAP=Y_FRAGMENT_LIMIT,YF_BINS=128,YF_CELL=16};
typedef struct {
    Vec p,v,r;
    float roll,tilt,wr,wt,invMass,bounce;
    float restRoll,restTilt; /* immutable authored orientation before body motion */
    uint32_t color;
    uint8_t state,material,quiet,shape; /* moving 1, sleeping 2, held 3 */
    uint16_t support; /* stable native floor member identity; zero is street */
    uint16_t owner;
    uint8_t member,part;
    uint32_t serial,born,recent;
} YFragment;
typedef struct { Vec r,extent;float roll,tilt,restRoll,restTilt;uint32_t serial; } YFragmentBounds;
typedef struct {
    YFragment body[YF_CAP];YFragmentBounds bounds[YF_CAP];
    int count;unsigned recycle;
    Vec focus,forward;
    uint32_t serial,clock,pinnedSerial;
    /* Only synchronous emissions share this ranking. Moving, waking or
       changing the view invalidates it; no pose is deferred or replaced
       merely to satisfy the work budget. */
    uint32_t admissionScore[YF_CAP];
    unsigned admissionDepth;
    int admissionValid,admissionIndex;
} YFragmentPool;
static inline unsigned yf_nearness(Vec p,Vec eye){
    int dx=yard_trunc_scaled(p.x,0)-yard_trunc_scaled(eye.x,0),
        dy=yard_trunc_scaled(p.y,0)-yard_trunc_scaled(eye.y,0),
        dz=yard_trunc_scaled(p.z,0)-yard_trunc_scaled(eye.z,0);
    return (unsigned)(dx<0?-dx:dx)+(unsigned)(dy<0?-dy:dy)+(unsigned)(dz<0?-dz:dz);
}
/* Use the same eligibility at integration and at external contact sites.
   An out-of-range moving fragment retains its pose and velocity, but may
   not keep striking a furnishing from that frozen position. */
static inline int yf_active(const YFragment *f,Vec eye){
    if(f->state!=1)return 0;
    float dx=f->p.x-eye.x,dz=f->p.z-eye.z;
    return dx*dx+dz*dz<=96*96;
}
static inline void yf_focus(YFragmentPool *p,Vec eye,Vec aim){
    p->focus=eye;p->forward=aim;p->admissionValid=0;
}
static inline int yf_visible(Vec position,Vec eye,Vec aim){
    /* A conservative forward cone, not a renderer or occlusion dependency.
       Near-hand contacts remain important even just behind the camera. */
    unsigned near=yf_nearness(position,eye);
    if(near<7)return 1;
    int ax=yard_trunc_scaled(aim.x,8),ay=yard_trunc_scaled(aim.y,8),az=yard_trunc_scaled(aim.z,8);
    if(!ax&&!ay&&!az)return 1;
    int x=yard_trunc_scaled(position.x,0)-yard_trunc_scaled(eye.x,0),
        h=yard_trunc_scaled(position.y,0)-yard_trunc_scaled(eye.y,0),
        z=yard_trunc_scaled(position.z,0)-yard_trunc_scaled(eye.z,0);
    return (int64_t)x*ax+(int64_t)h*ay+(int64_t)z*az>(int64_t)near*96;
}
static inline unsigned yf_priority(const YFragmentPool *p,Vec position,uint32_t recent){
    unsigned distance=yf_nearness(position,p->focus);if(distance>65535)distance=65535;
    return (yf_visible(position,p->focus,p->forward)?1u<<20:0)+
        ((uint32_t)(p->clock-recent)<45?1u<<18:0)+(65535-distance);
}
static inline void yf_pin(YFragmentPool *p,uint32_t serial){
    if(p->pinnedSerial==serial)return;
    p->pinnedSerial=serial;p->admissionValid=0;p->admissionIndex=-1;
}
static inline int yf_protected(const YFragmentPool *p,const YFragment *f){
    return f->state==3||(f->serial&&f->serial==p->pinnedSerial);
}
/* A collapsing bay can offer dozens of finite members to a small pool.
   Their existing ranks do not change during that synchronous emission.
   Compute them once, preserve the original last-slot tie order, and only
   replace the admitted slot's rank. Rejections reuse the same victim. */
static inline void yf_begin_emission(YFragmentPool *p){
    if(!p->admissionDepth++)p->admissionValid=0;
}
static inline void yf_end_emission(YFragmentPool *p){
    if(p->admissionDepth&&!--p->admissionDepth)p->admissionValid=0;
}
static inline int yf_admission_victim(YFragmentPool *p,unsigned *least){
    int cached=p->admissionDepth!=0;
    if(cached&&!p->admissionValid){
        for(int i=0;i<YF_CAP;i++){
            const YFragment *f=p->body+i;
            p->admissionScore[i]=yf_protected(p,f)?UINT32_MAX:yf_priority(p,f->p,f->recent);
        }
        p->admissionValid=1;p->admissionIndex=-1;
    }
    int k=cached?p->admissionIndex:-1;
    if(k>=0&&!yf_protected(p,p->body+k)){*least=p->admissionScore[k];return k;}
    k=-1;*least=UINT32_MAX;
    for(int i=0;i<YF_CAP;i++){
        const YFragment *f=p->body+i;if(yf_protected(p,f))continue;
        unsigned score=cached?p->admissionScore[i]:yf_priority(p,f->p,f->recent);
        if(k<0||score<=*least){*least=score;k=i;}
    }
    if(cached)p->admissionIndex=k;
    return k;
}
static inline void yf_wake(YFragmentPool *p,int index,Vec velocity){
    if((unsigned)index>=(unsigned)p->count)return;
    p->admissionValid=0;
    YFragment *f=p->body+index;f->state=1;f->quiet=0;f->support=0;f->v=velocity;f->recent=p->clock;
}
static inline float yf_clamp(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
static inline float yf_half_y(const YFragment *f){
    if(f->restRoll||f->restTilt){
        YardBasis basis=yard_pose_basis(f->roll,f->tilt,f->restRoll,f->restTilt);
        return yard_basis_bounds(&basis,f->r).y;
    }
    if(!f->roll&&!f->tilt)return f->r.y;
    float sr=f->roll?sinf(f->roll):0,cr=f->roll?cosf(f->roll):1;
    float st=f->tilt?sinf(f->tilt):0,ct=f->tilt?cosf(f->tilt):1;
    return fabsf(sr*ct)*f->r.x+fabsf(cr*ct)*f->r.y+fabsf(st)*f->r.z;
}
static inline Vec yf_bounds(const YFragment *f){
    if(f->restRoll||f->restTilt){
        YardBasis basis=yard_pose_basis(f->roll,f->tilt,f->restRoll,f->restTilt);
        return yard_basis_bounds(&basis,f->r);
    }
    if(!f->roll&&!f->tilt)return f->r;
    float sr=fabsf(sinf(f->roll)),cr=fabsf(cosf(f->roll));
    float st=fabsf(sinf(f->tilt)),ct=fabsf(cosf(f->tilt));
    float y=sr*f->r.x+cr*f->r.y;
    return (Vec){cr*f->r.x+sr*f->r.y,sr*ct*f->r.x+cr*ct*f->r.y+st*f->r.z,st*y+ct*f->r.z};
}
static inline int yf_spawn_mode(YFragmentPool *p,Vec pos,Vec r,Vec velocity,int material,uint32_t color,Vec lever,int interactive){
    static const float density[]={2.4f,1.9f,1.1f,7.8f,2.5f,.65f,2.4f},bounce[]={.12f,.19f,.08f,.22f,.09f,.23f,.10f};
    if((unsigned)material>=7u)return -1;
    int k;
    if(p->count<YF_CAP)k=p->count++;
    else{
        unsigned least; k=yf_admission_victim(p,&least);
        if(k<0)return -1;
        unsigned incoming=yf_priority(p,pos,p->clock);
        if(!interactive&&incoming<least)return -1;
        if(p->admissionDepth){p->admissionScore[k]=incoming;p->admissionIndex=-1;}
    }
    /* Rejected low-priority offers need no mass or inertia arithmetic. */
    float mass=yf_clamp(8*r.x*r.y*r.z*density[material],.08f,80);
    float scale=yf_clamp(2/(mass+.4f),.12f,1);
    Vec v={velocity.x*scale,velocity.y*scale,velocity.z*scale};
    float ir=(r.x*r.x+r.y*r.y)/3+.08f,it=(r.z*r.z+r.y*r.y)/3+.08f;
    if(!++p->serial)++p->serial;
    p->body[k]=(YFragment){.p=pos,.r=r,.v=v,.invMass=1/mass,.bounce=bounce[material],.color=color,
      .wr=yf_clamp((lever.x*v.y-lever.y*v.x)*.18f/ir,-5,5),
      .wt=yf_clamp((lever.y*v.z-lever.z*v.y)*.18f/it,-5,5),.state=1,.material=(unsigned char)material,
      .owner=UINT16_MAX,.member=UINT8_MAX,.part=UINT8_MAX,.serial=p->serial,.born=p->clock,.recent=p->clock};
    if(interactive)yf_pin(p,p->body[k].serial);
    return k;
}
static inline int yf_spawn(YFragmentPool *p,Vec pos,Vec r,Vec velocity,int material,uint32_t color,Vec lever){
    return yf_spawn_mode(p,pos,r,velocity,material,color,lever,0);
}
/* Direct manipulation outranks ambient emissions. Protect the resulting
   serial before any dependent layers can offer more fragments. */
static inline int yf_spawn_interactive(YFragmentPool *p,Vec pos,Vec r,Vec velocity,int material,uint32_t color,Vec lever){
    return yf_spawn_mode(p,pos,r,velocity,material,color,lever,1);
}
/* Resolve only the motion needed by a contact. Furniture pairs can pass
   their existing poses directly instead of clearing/copying two complete
   renderable fragments for every broad-phase candidate. Return two when
   an actual impulse also resets the individual sleep timer. */
static inline int yf_pair_motion(Vec *ap,Vec *av,float ai,float ab,int as,
        Vec *bp,Vec *bv,float bi,float bb,int bs,Vec ar,Vec br){
    if(as==3||bs==3||(as==2&&bs==2))return 0;
    float dx=bp->x-ap->x,dz=bp->z-ap->z,dy=bp->y-ap->y;
    float px=ar.x+br.x-fabsf(dx),pz=ar.z+br.z-fabsf(dz);
    if(px<=0||pz<=0)return 0;
    float ay=ar.y,by=br.y,py=ay+by-fabsf(dy);
    if(py<=0)return 0;
    Vec n={0};float depth;
    if(py<=px&&py<=pz){n.y=dy<0?-1:1;depth=py;}
    else if(px<=pz){n.x=dx<0?-1:1;depth=px;}
    else {n.z=dz<0?-1:1;depth=pz;}
    float closing=(av->x-bv->x)*n.x+(av->y-bv->y)*n.y+(av->z-bv->z)*n.z;
    if(closing<=0)return 0;
    if(closing<1.25f&&(as==2||bs==2))return 0;
    float den=ai+bi;
    float J=(1+fminf(ab,bb))*closing/den;
    float impulseA=J*ai,impulseB=J*bi;
    av->x-=impulseA*n.x;av->y-=impulseA*n.y;av->z-=impulseA*n.z;
    bv->x+=impulseB*n.x;bv->y+=impulseB*n.y;bv->z+=impulseB*n.z;
    float correction=yf_clamp((depth-.015f)*.4f,0,.18f)/den;
    ap->x-=correction*ai*n.x;ap->y-=correction*ai*n.y;ap->z-=correction*ai*n.z;
    bp->x+=correction*bi*n.x;bp->y+=correction*bi*n.y;bp->z+=correction*bi*n.z;
    if(ap->y<ay)ap->y=ay;
    if(bp->y<by)bp->y=by;
    return closing>=1.25f||as==2||bs==2?2:1;
}
static inline int yf_pair_extents(YFragment *a,YFragment *b,Vec ar,Vec br){
    int response=yf_pair_motion(&a->p,&a->v,a->invMass,a->bounce,a->state,
        &b->p,&b->v,b->invMass,b->bounce,b->state,ar,br);
    if(!response)return 0;
    if(response==2)a->quiet=b->quiet=0;
    a->state=b->state=1;
    return 1;
}
static inline void yf_pair(YFragment *a,YFragment *b){
    if(a->state==3||b->state==3||(a->state==2&&b->state==2))return;
    yf_pair_extents(a,b,yf_bounds(a),yf_bounds(b));
}
static inline int yf_hash(int x,int z){return (int)(((uint32_t)x*73856093u^(uint32_t)z*19349663u)&(YF_BINS-1));}
typedef struct { int32_t low[3],high[3]; } YFPairBounds;
static inline void yf_pair_bounds(YFPairBounds *q,Vec p,Vec r){
    uint32_t pb[3],rb[3];memcpy(pb,&p,sizeof pb);memcpy(rb,&r,sizeof rb);
    float pos[3]={p.x,p.y,p.z},radius[3]={r.x,r.y,r.z};
    for(int axis=0;axis<3;axis++){
        /* Four Q6 units on either side enclose truncation and the original
           float overlap rounding below 65536 m. Invalid or distant values
           retain the unrestricted contact path. */
        if((pb[axis]&0x7fffffffu)>=0x47800000u||rb[axis]>=0x47800000u){
            q->low[axis]=INT32_MIN;q->high[axis]=INT32_MAX;
        }else{
            int centre=yard_trunc_scaled(pos[axis],6),extent=yard_trunc_scaled(radius[axis],6)+4;
            q->low[axis]=centre-extent;q->high[axis]=centre+extent;
        }
    }
}
static inline int yf_pair_near(const YFPairBounds *a,const YFPairBounds *b){
    return a->low[0]<=b->high[0]&&b->low[0]<=a->high[0]&&
        a->low[2]<=b->high[2]&&b->low[2]<=a->high[2]&&
        a->low[1]<=b->high[1]&&b->low[1]<=a->high[1];
}
static inline int yf_cell(float value){
#if defined(GH_HANDHELD_DS) && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    /* Division by sixteen is exact outside underflow. Decode its integer
       floor directly on ARM9, retaining the original path for tiny values
       and results outside the signed integer range. */
    uint32_t bits;memcpy(&bits,&value,sizeof bits);
    unsigned exponent=(bits>>23)&255u;
    if(!(bits&UINT32_C(0x7fffffff)))return 0;
    if(YF_CELL==16&&exponent>=5u&&exponent<162u){
        if(exponent<131u)return bits>>31?-1:0;
        uint32_t magnitude=(bits&UINT32_C(0x7fffff))|UINT32_C(0x800000);
        if(exponent>=154u)magnitude<<=exponent-154u;
        else{
            unsigned shift=154u-exponent;
            uint32_t remainder=magnitude&((UINT32_C(1)<<shift)-1);
            magnitude>>=shift;
            if((bits>>31)&&remainder)magnitude++;
        }
        return bits>>31?-(int)magnitude:(int)magnitude;
    }
#endif
    return (int)floorf(value/YF_CELL);
}
static inline Vec yf_cached_bounds(YFragmentPool *p,int index){
    const YFragment *f=p->body+index;YFragmentBounds *c=p->bounds+index;
    if(c->serial!=f->serial||c->roll!=f->roll||c->tilt!=f->tilt||
       c->restRoll!=f->restRoll||c->restTilt!=f->restTilt||
       c->r.x!=f->r.x||c->r.y!=f->r.y||c->r.z!=f->r.z){
        c->extent=yf_bounds(f);c->r=f->r;c->roll=f->roll;c->tilt=f->tilt;c->serial=f->serial;
        c->restRoll=f->restRoll;c->restTilt=f->restTilt;
    }
    return c->extent;
}
static inline void yf_step_supported(YFragmentPool *p,Vec eye,float dt,const void *world,
    float (*floor_at)(const void *,Vec,Vec,float,int *),int (*support_alive)(const void *,unsigned)){
    p->focus=eye;p->clock++;p->admissionValid=0;
    int awake=0;
    for(int i=0;i<p->count;i++){
        YFragment *f=p->body+i;if(f->state==3)continue;
        float dx=f->p.x-eye.x,dz=f->p.z-eye.z;if(dx*dx+dz*dz>96*96)continue;
        if(f->support&&support_alive&&!support_alive(world,f->support)){
            f->state=1;f->quiet=0;f->support=0;f->recent=p->clock;
        }
        awake+=f->state==1;
    }
    /* Static rubble needs only support validity. It performs no bounds,
       floor, spatial-hash or pair work until an actual local wake. */
    if(!awake)return;
    int16_t head[YF_BINS]={0},next[YF_CAP];Vec bounds[YF_CAP],starts[YF_CAP];
    uint8_t advanced[YF_CAP]={0},quietBefore[YF_CAP];int cellX[YF_CAP],cellZ[YF_CAP];
#ifdef GH_HANDHELD_DS
    YFPairBounds pairBounds[YF_CAP];
#endif
    for(int i=0;i<p->count;i++){
        YFragment *f=p->body+i;if(f->state==3)continue;
        float dx=f->p.x-eye.x,dz=f->p.z-eye.z;
        if(dx*dx+dz*dz>96*96)continue;
        Vec extent=yf_cached_bounds(p,i);
        if(yf_active(f,eye)){
            starts[i]=f->p;advanced[i]=1;quietBefore[i]=f->quiet;
            float previous=f->p.y-extent.y;
            f->v.y-=20*dt;f->p.x+=f->v.x*dt;f->p.y+=f->v.y*dt;f->p.z+=f->v.z*dt;
            f->roll+=f->wr*dt;f->tilt+=f->wt*dt;
            if(f->wr||f->wt)extent=yf_cached_bounds(p,i);
            if(f->v.y<0){
                float h=extent.y;int support=0;
                float ground=floor_at?floor_at(world,f->p,extent,previous+.035f,&support):0;f->support=(uint16_t)support;
                if(f->p.y<ground+h){
                    f->p.y=ground+h;float speed=fabsf(f->v.y);
                    f->v.y=f->v.y<-2.5f?speed*f->bounce:0;
                    float drag=f->v.y>0?.63f:yf_clamp(1-9*dt,0,1);
                    f->v.x*=drag;f->v.z*=drag;f->wr*=drag;f->wt*=drag;
                }
            }
        }
        bounds[i]=extent;
#ifdef GH_HANDHELD_DS
        yf_pair_bounds(pairBounds+i,f->p,extent);
#endif
        int x=yf_cell(f->p.x),z=yf_cell(f->p.z),checked=0,moved=0;
        for(int dz0=-1;dz0<=1&&checked<20;dz0++)for(int dx0=-1;dx0<=1&&checked<20;dx0++){
            int cx=x+dx0,cz=z+dz0;
            for(int j=head[yf_hash(cx,cz)];j&&checked<20;j=next[j-1]){
                YFragment *b=p->body+j-1;
                if(cellX[j-1]!=cx||cellZ[j-1]!=cz)continue;
                checked++;
#ifdef GH_HANDHELD_DS
                if(!yf_pair_near(pairBounds+i,pairBounds+j-1))continue;
#endif
                if(yf_pair_extents(f,b,extent,bounds[j-1])){
                    f->recent=b->recent=p->clock;
                    cellX[j-1]=yf_cell(b->p.x);cellZ[j-1]=yf_cell(b->p.z);moved=1;
#ifdef GH_HANDHELD_DS
                    /* A correction can move either box into the next pair.
                       A newly woken sleeper keeps these same live bounds. */
                    yf_pair_bounds(pairBounds+i,f->p,extent);
                    yf_pair_bounds(pairBounds+j-1,b->p,bounds[j-1]);
#endif
                }
            }
        }
        cellX[i]=moved?yf_cell(f->p.x):x;cellZ[i]=moved?yf_cell(f->p.z):z;
        int bucket=yf_hash(x,z);next[i]=head[bucket];head[bucket]=(int16_t)(i+1);
    }
    for(int i=0;i<p->count;i++)if(advanced[i]){
        YFragment *f=p->body+i;if(f->state!=1)continue;
        float dx=f->p.x-starts[i].x,dy=f->p.y-starts[i].y,dz=f->p.z-starts[i].z;
        float energy=f->v.x*f->v.x+f->v.z*f->v.z+f->wr*f->wr+f->wt*f->wt;
        if(energy<.045f&&fabsf(f->v.y)<.75f&&dx*dx+dy*dy+dz*dz<.000625f){
            f->quiet=(uint8_t)(quietBefore[i]+1);
            if(f->quiet>=8){f->state=2;f->v=(Vec){0};f->wr=f->wt=0;}
        }else f->quiet=0;
    }
}
static inline void yf_step(YFragmentPool *p,Vec eye,float dt){
    yf_step_supported(p,eye,dt,0,0,0);
}
#endif
