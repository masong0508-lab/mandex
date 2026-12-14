#ifndef GH_YARD_FRAGMENTS_H
#define GH_YARD_FRAGMENTS_H
/* Independent compact structural rubble. Uses Vec and YM_* from yard.h. */
#ifndef Y_FRAGMENT_LIMIT
#ifdef GH_HANDHELD_DS
#define Y_FRAGMENT_LIMIT 32
#else
#define Y_FRAGMENT_LIMIT 384
#endif
#endif
enum {YF_CAP=Y_FRAGMENT_LIMIT,YF_BINS=128,YF_CELL=5};
typedef struct {
    Vec p,v,r;
    float roll,tilt,wr,wt,invMass,bounce;
    uint32_t color;
    unsigned char state,material,quiet;
    uint16_t support; /* stable native floor member identity; zero is street */
} YFragment;
typedef struct {YFragment body[YF_CAP];int count;unsigned recycle;
#ifdef GH_HANDHELD_DS
    Vec focus;
#endif
} YFragmentPool;
#ifdef GH_HANDHELD_DS
static inline unsigned yf_nearness(Vec p,Vec eye){
    int dx=(int)p.x-(int)eye.x,dy=(int)p.y-(int)eye.y,dz=(int)p.z-(int)eye.z;
    return (unsigned)(dx<0?-dx:dx)+(unsigned)(dy<0?-dy:dy)+(unsigned)(dz<0?-dz:dz);
}
#endif
static inline float yf_clamp(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
static inline float yf_half_y(const YFragment *f){
    if(!f->roll&&!f->tilt)return f->r.y;
    float sr=f->roll?sinf(f->roll):0,cr=f->roll?cosf(f->roll):1;
    float st=f->tilt?sinf(f->tilt):0,ct=f->tilt?cosf(f->tilt):1;
    return fabsf(sr*ct)*f->r.x+fabsf(cr*ct)*f->r.y+fabsf(st)*f->r.z;
}
static inline Vec yf_bounds(const YFragment *f){
    if(!f->roll&&!f->tilt)return f->r;
    float sr=fabsf(sinf(f->roll)),cr=fabsf(cosf(f->roll));
    float st=fabsf(sinf(f->tilt)),ct=fabsf(cosf(f->tilt));
    float y=sr*f->r.x+cr*f->r.y;
    return (Vec){cr*f->r.x+sr*f->r.y,sr*ct*f->r.x+cr*ct*f->r.y+st*f->r.z,st*y+ct*f->r.z};
}
static inline void yf_spawn(YFragmentPool *p,Vec pos,Vec r,Vec velocity,int material,uint32_t color,Vec lever){
    static const float density[]={2.4f,1.9f,1.1f,7.8f,2.5f},bounce[]={.12f,.19f,.08f,.22f,.09f};
    if((unsigned)material>=5u)return;
    float mass=yf_clamp(8*r.x*r.y*r.z*density[material],.08f,80);
    int k;
    if(p->count<YF_CAP)k=p->count++;
    else{
#ifdef GH_HANDHELD_DS
        k=0;unsigned distance=0;
        for(int i=0;i<YF_CAP;i++){
            unsigned d=yf_nearness(p->body[i].p,p->focus);if(d>=distance){distance=d;k=i;}
        }
        if(yf_nearness(pos,p->focus)>distance)return;
#else
        k=(int)(p->recycle++%YF_CAP);
        for(int i=0;i<32;i++){int j=(k+i)%YF_CAP;if(p->body[j].state==2){k=j;break;}}
#endif
    }
    float scale=yf_clamp(2/(mass+.4f),.12f,1);
    Vec v={velocity.x*scale,velocity.y*scale,velocity.z*scale};
    float ir=(r.x*r.x+r.y*r.y)/3+.08f,it=(r.z*r.z+r.y*r.y)/3+.08f;
    p->body[k]=(YFragment){.p=pos,.r=r,.v=v,.invMass=1/mass,.bounce=bounce[material],.color=color,
      .wr=yf_clamp((lever.x*v.y-lever.y*v.x)*.18f/ir,-5,5),
      .wt=yf_clamp((lever.y*v.z-lever.z*v.y)*.18f/it,-5,5),.state=1,.material=(unsigned char)material};
}
static inline int yf_pair_extents(YFragment *a,YFragment *b,Vec ar,Vec br){
    if(a->state==2&&b->state==2)return 0;
    float dx=b->p.x-a->p.x,dz=b->p.z-a->p.z,dy=b->p.y-a->p.y;
    float px=ar.x+br.x-fabsf(dx),pz=ar.z+br.z-fabsf(dz);
    if(px<=0||pz<=0)return 0;
    float ay=ar.y,by=br.y,py=ay+by-fabsf(dy);
    if(py<=0)return 0;
    Vec n={0};float depth;
    if(py<=px&&py<=pz){n.y=dy<0?-1:1;depth=py;}
    else if(px<=pz){n.x=dx<0?-1:1;depth=px;}
    else {n.z=dz<0?-1:1;depth=pz;}
    float closing=(a->v.x-b->v.x)*n.x+(a->v.y-b->v.y)*n.y+(a->v.z-b->v.z)*n.z;
    if(closing<=0)return 0;
    if(closing<1.25f&&(a->state==2||b->state==2))return 0;
    float den=a->invMass+b->invMass;
    float J=(1+fminf(a->bounce,b->bounce))*closing/den;
    float av=J*a->invMass,bv=J*b->invMass;
    a->v.x-=av*n.x;a->v.y-=av*n.y;a->v.z-=av*n.z;
    b->v.x+=bv*n.x;b->v.y+=bv*n.y;b->v.z+=bv*n.z;
    float correction=yf_clamp((depth-.015f)*.4f,0,.18f)/den;
    a->p.x-=correction*a->invMass*n.x;a->p.y-=correction*a->invMass*n.y;a->p.z-=correction*a->invMass*n.z;
    b->p.x+=correction*b->invMass*n.x;b->p.y+=correction*b->invMass*n.y;b->p.z+=correction*b->invMass*n.z;
    if(a->p.y<ay)a->p.y=ay;
    if(b->p.y<by)b->p.y=by;
    a->state=b->state=1;a->quiet=b->quiet=0;
    return 1;
}
static inline void yf_pair(YFragment *a,YFragment *b){
    if(a->state==2&&b->state==2)return;
    yf_pair_extents(a,b,yf_bounds(a),yf_bounds(b));
}
static inline int yf_hash(int x,int z){return (int)(((uint32_t)x*73856093u^(uint32_t)z*19349663u)&(YF_BINS-1));}
static inline void yf_step_supported(YFragmentPool *p,Vec eye,float dt,const void *world,
    float (*floor_at)(const void *,Vec,Vec,float,int *),int (*support_alive)(const void *,unsigned)){
#ifdef GH_HANDHELD_DS
    p->focus=eye;
#endif
    int16_t head[YF_BINS]={0},next[YF_CAP];Vec bounds[YF_CAP];int cellX[YF_CAP],cellZ[YF_CAP];
    for(int i=0;i<p->count;i++){
        YFragment *f=p->body+i;
        float dx=f->p.x-eye.x,dz=f->p.z-eye.z;
        if(dx*dx+dz*dz>96*96)continue;
        if(f->support && support_alive && !support_alive(world,f->support)){
            f->state=1;f->quiet=0;f->support=0;
        }
        Vec extent=yf_bounds(f);
        if(f->state==1){
            float previous=f->p.y-extent.y;
            f->v.y-=20*dt;f->p.x+=f->v.x*dt;f->p.y+=f->v.y*dt;f->p.z+=f->v.z*dt;
            f->roll+=f->wr*dt;f->tilt+=f->wt*dt;
            if(f->wr||f->wt)extent=yf_bounds(f);
            float h=extent.y;int support=0;
            float ground=floor_at?floor_at(world,f->p,extent,previous+.035f,&support):0;
            if(f->p.y<ground+h && f->v.y<0){
                f->p.y=ground+h;f->support=(uint16_t)support;float speed=fabsf(f->v.y);
                f->v.y=f->v.y<-2.5f?speed*f->bounce:0;
                float drag=f->v.y>0?.63f:yf_clamp(1-9*dt,0,1);
                f->v.x*=drag;f->v.z*=drag;f->wr*=drag;f->wt*=drag;
                if(f->v.x*f->v.x+f->v.z*f->v.z+f->wr*f->wr+f->wt*f->wt<.045f && f->v.y==0){
                    if(++f->quiet>=8){f->state=2;f->v=(Vec){0};f->wr=f->wt=0;}
                }else f->quiet=0;
            }
        }
        bounds[i]=extent;
        int x=(int)floorf(f->p.x/YF_CELL),z=(int)floorf(f->p.z/YF_CELL),checked=0,moved=0;
        for(int dz0=-1;dz0<=1&&checked<20;dz0++)for(int dx0=-1;dx0<=1&&checked<20;dx0++){
            int cx=x+dx0,cz=z+dz0;
            for(int j=head[yf_hash(cx,cz)];j&&checked<20;j=next[j-1]){
                YFragment *b=p->body+j-1;
                if(cellX[j-1]!=cx||cellZ[j-1]!=cz)continue;
                if(yf_pair_extents(f,b,extent,bounds[j-1])){
                    cellX[j-1]=(int)floorf(b->p.x/YF_CELL);cellZ[j-1]=(int)floorf(b->p.z/YF_CELL);moved=1;
                }
                checked++;
            }
        }
        cellX[i]=moved?(int)floorf(f->p.x/YF_CELL):x;cellZ[i]=moved?(int)floorf(f->p.z/YF_CELL):z;
        int bucket=yf_hash(x,z);next[i]=head[bucket];head[bucket]=(int16_t)(i+1);
    }
}
static inline void yf_step(YFragmentPool *p,Vec eye,float dt){
    yf_step_supported(p,eye,dt,0,0,0);
}
#endif
