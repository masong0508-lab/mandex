/* Native counterpart of web/salvage.js. No campaign state, allocations
   or renderer dependencies. Every physics tick has a bounded workload. */
#include "yard.h"
#include <math.h>
#include <string.h>

_Static_assert(Y_BODIES>=7*12+5*(5+8+6+6+4+8)+3+7+7+18,"yard capacity");
static float limit(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static float random01(Yard *y){
    y->seed=y->seed*1664525u+1013904223u;
    return (y->seed>>8)*(1.f/16777216);
}
static void advance(Vec *p,Vec v,float dt){
    p->x+=v.x*dt;p->y+=v.y*dt;p->z+=v.z*dt;
}
static int add(Yard *y,int kind,Vec p,Vec r,uint32_t color){
    int i=y->count++;
    y->body[i]=(Piece){.kind=kind,.p=p,.r=r,.color=color,.group=-1};
    return i;
}
/* Match the browser bay profiles. Store inverse strength for SH-4. */
static const struct { float mass,invStrength,delay,bounce; unsigned chip; } profile[]={
    [YM_CONCRETE]={4,1,.067f,.12f,0xc6beb0},
    [YM_BRICK]={3,1/.84f,.048f,.19f,0xb97151},
    [YM_GLASS]={2,1/.66f,.032f,.23f,0xb8ebff},
    [YM_STEEL]={5,1/1.45f,.074f,.17f,0xffb653},
    [YM_STONE]={4.5f,1/1.18f,.061f,.09f,0xd8c6a1}
};
static int chipped(Yard *y,Piece *b,float load){
    if(b->kind!=Y_ROOM || b->state!=Y_FIXED)return 0;
    if(load<=0)return 1;
    b->strain=limit(b->strain+load*profile[b->material].invStrength,0,1);
    b->hits=(int)(4096*b->strain);
    y->building[b->group].dirty=1;
    return b->strain<1;
}
static void build(Yard *y,int id,float x,float z,int floors){
    int arcade=y->job==Y_ARCADE && id<2;
    int side=id && !arcade,width=arcade?3:side?5:7;
    Facade *g=&y->building[id];
    *g=(Facade){.x=x,.z=z,.first=y->count,.width=width,.standing=floors,.side=side,
        .plan=arcade?YP_ARCADE:!id?(y->express?YP_WAREHOUSE:YP_TOWER):id%3==2?YP_OFFICES:YP_SHOP,
        .front=side?(x<0?1:-1):-1};
    for(int j=0;j<floors;j++)for(int i=0;i<width;i++){
        float u=3*(i-width/2);
        Vec p={x+(side?0:u),1.5f+j*3,z+(side?u:0)};
        Vec r={side?3.5f:1.5f,1.5f,side?1.5f:3.5f};
        int k=add(y,Y_ROOM,p,r,id%3==1?0xffd1ba:id%3==2?0xb2d5ff:0xfff5df);
        y->body[k].group=id;
        y->body[k].material=j%4==0?((!i || i==width-1)?YM_STEEL:YM_CONCRETE):
            arcade || id%3==2?YM_GLASS:j==1?YM_STONE:YM_BRICK;
    }
    g->end=y->count;
}

/* Collapse bursts can contain dozens of hits on a tick. Store at
   most one request per voice, with stereo position in camera space. */
static void cue(Yard *y,int id,float x,float z){
    if(y->events&(1u<<id))return;
    float side=(x-y->eye.x)*cosf(y->yaw)-(z-y->eye.z)*sinf(y->yaw);
    y->pan[id]=(uint8_t)limit(128+side*9,28,228);
    y->events|=1u<<id;
}
static void center(Yard *y,int id){cue(y,id,y->eye.x,y->eye.z);}
static void score(Yard *y,int points){
    if(y->chain<8)y->chain++;
    y->combo=1.8f;y->score+=y->chain*points;
}
static void burst(Yard *y,Vec p,uint32_t color){
    /* Keep visual effects out of the seeded contact sequence. */
    unsigned index=y->dustCount++;
    Chip *cloud=y->dust+index%Y_DUST;
    *cloud=(Chip){.p=p,.life=1,.v={(int)(index*7%13)*.32f-2,1+(index%4)*.4f,-1.8f}};
    if(p.y<6)for(int i=0;i<Y_LAMPS;i++){
        Vec base=yard_lamp(i);
        float dx=p.x-base.x,dz=p.z-base.z;
        if(!y->lamp[i] && dx*dx+dz*dz<13)y->lamp[i]=.08f;
    }
    for(int i=0;i<7;i++){
        Chip *c=&y->chips[y->chip++%Y_CHIPS];
        c->life=1;c->p=p;c->color=i<2?0xffc55d:color;
        c->v.x=random01(y)*17-8.5f;c->v.y=random01(y)*12;c->v.z=random01(y)*17-8.5f;
    }
}
/* A dock slab is pinned to a one-way hinge. Convert the impulse at
   the contact height to angular speed. Grazes below the catch do not
   trip the ratchet, and the same slab cannot award twice. */
static void tip(Yard *y,Piece *b,float speed,float height){
    if(b->state!=Y_FIXED || speed<4)return;
    b->state=Y_FALL;b->spin=limit(speed*limit(height,1,7.6f)*.016f,.5f,3.6f);
    score(y,150);cue(y,Y_BREAK,b->p.x,b->p.z);burst(y,b->p,b->color);
}
/* A detached slab or wall stays a visible rigid body. Long members are
   divided once so the spatial grid never receives an oversized shape.
   These fragments use their own deterministic pool, not the mission RNG. */
static void emit_member(Yard *y,const Piece *b,const YardMember *m,Vec velocity){
    Vec lever={m->p.x-b->p.x,m->p.y-b->p.y,m->p.z-b->p.z};
    float dx=m->p.x-y->eye.x,dz=m->p.z-y->eye.z;
    if(dx*dx+dz*dz>96*96)return;
    int axis=m->r.x>m->r.z?0:2;
    float extent=axis==0?m->r.x:m->r.z;
    int count=extent>2.5f?3:extent>1.5f?2:1;
    for(int i=0;i<count;i++){
        Vec p=m->p,r=m->r;
        float offset=extent*((2.f*i+1)/count-1);
        if(axis==0){p.x+=offset;r.x/=count;}
        else {p.z+=offset;r.z/=count;}
        Vec v=velocity;
        v.x+=lever.x*.7f;v.z+=lever.z*.7f;
        yf_spawn(&y->fragments,p,r,v,m->material,m->color,lever);
    }
}
static void release_structure(Yard *y,Piece *b,Vec velocity){
    const Facade *g=&y->building[b->group];
    int index=(int)(b-y->body);
    /* Plates, columns and beams are enough to convey a structural fall
       at the Dreamcast budget. Preserve the independent glazing release. */
    static const unsigned char slots[]={0,1,2,3,4,5,6,9,10,13,14,15};
    for(unsigned i=0;i<sizeof slots/sizeof *slots;i++){
        YardMember m;
        if(yard_member(g,b,index,slots[i],&m))emit_member(y,b,&m,velocity);
    }
    b->broken=0xffffu;
}
static void detach(Yard *y,Piece *b,Vec v){
    if(b->kind==Y_SLAB){tip(y,b,fabsf(v.z),b->p.y);return;}
    if(b->state==Y_FIXED || b->state==Y_FALL){
        cue(y,Y_BREAK,b->p.x,b->p.z);
        score(y,b->kind==Y_TRAM?350:b->kind==Y_VAN?100:50);
        burst(y,b->p,b->kind==Y_ROOM?profile[b->material].chip:b->color);
        if(b->group>=0){
            release_structure(y,b,v);
            y->building[b->group].dirty=1;
            b->r.x=b->r.z=1.425f;
        }
    }
    if(y->express && b->kind==Y_TRAM)y->trainDown=1;
    if(b==y->body+y->taxi && b->state==Y_FIXED)v.z+=b->v.z;
    b->thrown=0;b->state=Y_LOOSE;b->v=v;b->spin=random01(y)*4-2;b->age=0;
}
/* Keep the central mission resident; stream just one nearby settlement.
   Cache only modified towns, preserving the actual debris and load state. */
static void build_remote(Yard *y,const YardLot *lot){
    int id=y->buildingCount++;
    Facade *g=&y->building[id];
    YardPlan plan=yard_plan(lot->plan);
    *g=(Facade){.x=lot->x,.z=lot->z,.first=y->count,.width=plan.width,.standing=lot->floors,
        .plan=lot->plan,.front=lot->front,.depth=plan.depth};
    for(int j=0;j<lot->floors;j++)for(int i=0;i<plan.width;i++){
        int k=add(y,Y_ROOM,(Vec){lot->x+3*(i-(plan.width-1)*.5f),1.5f+j*3,lot->z},
            (Vec){1.5f,1.5f,plan.depth*.5f},plan.wall);
        Piece *b=&y->body[k];
        b->group=id;
        b->material=j%4==0?(i==0||i==plan.width-1?YM_STEEL:YM_CONCRETE):
            lot->skin==3?YM_GLASS:j==1?YM_STONE:YM_BRICK;
    }
    g->end=y->count;
}
static void country_stream(Yard *y){
    int cx=yard_cell(y->eye.x),cz=yard_cell(y->eye.z-4);
    if(cx==y->cellX && cz==y->cellZ)return;
    y->cellX=cx;y->cellZ=cz;
    int nx=((cx>=0?cx+1:cx-1)/3)*3,nz=((cz>=0?cz+1:cz-1)/3)*3;
    if(nx==y->townX && nz==y->townZ)return;
    if(y->held>=y->homeCount){detach(y,&y->body[y->held],(Vec){0});y->held=-1;}
    if(y->hook>=y->homeCount)y->hook=-1;
    if(y->target>=y->homeCount)y->target=-1;
    int changed=0;
    for(int i=y->homeCount;i<y->count;i++)
        if(y->body[i].state!=Y_FIXED || y->body[i].strain>0 || y->body[i].broken){
            changed=1;break;
        }else{
            for(int j=0;j<Y_MEMBER_COUNT;j++)if(y->body[i].memberDamage[j]){changed=1;break;}
            if(changed)break;
        }
    if(changed){
        int slot=0;
        for(int i=0;i<Y_TOWN_CACHE;i++){
            if(!y->townCache[i].valid){slot=i;break;}
            if(y->townCache[i].stamp<y->townCache[slot].stamp)slot=i;
        }
        YardTownCache *c=&y->townCache[slot];
        c->valid=1;c->x=y->townX;c->z=y->townZ;c->stamp=++y->townClock;
        c->count=y->count-y->homeCount;c->facades=y->buildingCount-Y_HOME_BUILDINGS;
        memcpy(c->body,y->body+y->homeCount,c->count*sizeof(Piece));
        memcpy(c->building,y->building+Y_HOME_BUILDINGS,c->facades*sizeof(Facade));
    }
    y->count=y->homeCount;y->buildingCount=Y_HOME_BUILDINGS;
    y->townX=nx;y->townZ=nz;
    if(!nx && !nz)return;
    for(int i=0;i<Y_TOWN_CACHE;i++){
        YardTownCache *c=&y->townCache[i];
        if(!c->valid || c->x!=nx || c->z!=nz)continue;
        memcpy(y->body+y->homeCount,c->body,c->count*sizeof(Piece));
        memcpy(y->building+Y_HOME_BUILDINGS,c->building,c->facades*sizeof(Facade));
        y->count+=c->count;y->buildingCount+=c->facades;c->valid=0;
        return;
    }
    YardLot lots[Y_REMOTE_BUILDINGS];
    int n=yard_lots(nx,nz,lots);
    for(int i=0;i<n;i++)build_remote(y,lots+i);
}
/* The original arena bounds remain except at the east-west crossing.
   Outside the arena the same controls allow travel through the road grid. */
static void country_bounds(Vec from,float *x,float *z){
    *x=limit(*x,-24576,24576);*z=limit(*z,-24576,24576);
    if(fabsf(from.x)<=10.7f && from.z>=-21 && from.z<=38){
        if(fabsf(from.z-4)>4)*x=limit(*x,-10.7f,10.7f);
        *z=limit(*z,-21,38);
    }
}
static void slide_piece(const Piece *b,const Vec *p,float *x,float *z){
    if(b->state!=Y_FIXED || b->p.y-b->r.y>p->y || b->p.y+b->r.y<p->y-1.71f)return;
    float rx=b->r.x+.34f,rz=b->r.z+.34f;
    if(fabsf(b->p.z-p->z)<rz && fabsf(b->p.x-*x)<rx)*x=p->x;
    if(fabsf(b->p.x-*x)<rx && fabsf(b->p.z-*z)<rz)*z=p->z;
}
/* Gravity on a rod about one end gives 3g sin(theta)/(2L).
   The leading corner fires once as it crosses the next face. Visit
   back to front so a newly struck slab starts on the following tick. */
static void cascade(Yard *y,float dt){
    for(int i=9;i>=0;i--){
        Piece *b=&y->body[y->bridge+i];
        if(b->state!=Y_FALL || !b->spin)continue;
        float length=2*b->r.y;
        b->spin+=(30/length*sinf(b->tilt)-.22f*b->spin)*dt;
        b->tilt=limit(b->tilt+b->spin*dt,0,1.5707963f);
        float s=sinf(b->tilt),c=cosf(b->tilt);
        b->p.y=b->r.z+b->r.y*c;b->p.z=b->offset+b->r.y*s;
        int last=i%5==4;
        float front=b->offset+length*s+b->r.z*c;
        if(!b->hits && front>=(last?27.5f:b[1].offset-b[1].r.z)){
            b->hits=1;
            float height=length*c,impact=height*b->spin;
            if(!last)tip(y,b+1,impact,height);
            else{
                /* Two lanes shear overlapping bays out of the load path.
                   Let the normal support solver decide when it falls. */
                int side=i/5;
                y->lanes|=1<<side;
                for(int j=0;j<2;j++)for(int k=0;k<3;k++){
                    Piece *o=y->body+7*j+3+(side?1:-1)*k;
                    if(o->state==Y_FIXED)detach(y,o,(Vec){o->p.x,6+j*3,impact*.72f});
                }
                score(y,750);cue(y,Y_RUMBLE,b->p.x,27);
            }
            b->spin*=.52f;
        }
        if(b->tilt>=1.57f){
            b->spin=0;cue(y,Y_IMPACT,b->p.x,b->p.z);
            burst(y,b->p,b->color);
        }
    }
}
static void rail(Yard *y){
    Piece *deck=&y->body[y->bridge+2];
    int left=deck[-2].state==Y_FIXED,right=deck[-1].state==Y_FIXED;
    if(deck->state==Y_FIXED && !(left && right)){
        /* A single surviving pier acts as a hinge before it tears out.
           Rotate the deck about that bearing, then release the load. */
        float side=right?1.f:-1.f;
        if(left || right){
            deck->roll=side*.64f*y->lean*y->lean;
            deck->p.x=side*5*(1-cosf(deck->roll));
            deck->p.y=5.65f-side*5*sinf(deck->roll);
        }
        if((!left && !right) || y->lean>=.76f){
            detach(y,deck,(Vec){0,-2,0});
            deck->spin=(left || right)?side*.8f:0;
        }
    }
    float phase=y->time*.53f-.26f;
    int moving=y->express || y->job==Y_RUSH;
    float pos=moving?13*sinf(phase):0,speed=moving?6.89f*cosf(phase):0;
    for(int i=y->tram;i<y->carsEnd;i++){
        Piece *car=&y->body[i];
        if(car->state!=Y_FIXED)continue;
        car->p.x=car->offset+pos;car->v.x=speed;
        if(deck->state!=Y_FIXED && fabsf(car->p.x)<5.7f)
            detach(y,car,(Vec){speed-deck->roll*8,-1,-2.5f});
        else if(!moving){
            car->roll=deck->roll;
            car->p.x=deck->p.x-2*sinf(car->roll);
            car->p.y=deck->p.y+2*cosf(car->roll);
        }
    }
}
static void reset(Yard *y,int job){
    int earned=y->cleared,tools=earned && y->tools;
    unsigned settings=y->settings;int story=y->story;
    memset(y,0,sizeof *y);y->settings=settings;y->story=story;
    y->cleared=earned;y->unlocked=!!earned;y->tools=tools;
    int express=job==Y_DAWN;
    y->job=job;y->active=1;y->express=express;y->seed=1807;
    y->eye=(Vec){0,1.86f,-14};y->pitch=job==Y_DOCKS?.12f:job==Y_FOUNDRY?.2f:.319f;y->held=y->hook=-1;
    if(job==Y_ARCADE){
        y->yaw=-.196f;y->pitch=.058f;
        build(y,0,-5.75f,18.5f,9);build(y,1,5.75f,18.5f,11);
    }else{
        if(job==Y_RUSH){y->yaw=-.272f;y->pitch=-.04f;}
        build(y,0,0,31,express?8:job==Y_RUSH?10:12);
        build(y,1,-15,-11,5);
    }
    build(y,2,-15,12,8);build(y,3,-15,30,6);
    build(y,4,15,-11,6);build(y,5,15,12,4);build(y,6,15,30,8);
    y->bridge=y->count;
    if(job==Y_ARCADE)y->tram=-1;
    else if(job==Y_DOCKS){
        y->tram=-1;
        for(int side=-1;side<=1;side+=2)for(int j=0;j<5;j++){
            float z=-2+6*j;
            int k=add(y,Y_SLAB,(Vec){side*3.5f,4.28f,z},(Vec){1.65f,3.8f,.48f},
                      side<0?0xff9d34:0x23d6cb);
            y->body[k].offset=z;
        }
    }else if(job==Y_FOUNDRY){
        y->tram=-1;
        y->weight=add(y,Y_WEIGHT,(Vec){0,4.1f,-3},(Vec){1.05f,1.05f,1.05f},0xf95546);
        y->bell=y->count;
        for(int i=0;i<2;i++){
            float z=i?21:10;
            int k=add(y,Y_BELL,(Vec){i?5:-5,4.8f,z},(Vec){1.55f,1.62f,1.55f},i?0x3dccda:0xffac45);
            y->body[k].offset=z;
        }
    }else{
        for(int s=-1;s<=1;s+=2)add(y,Y_PIER,(Vec){s*5,2.65f,4},(Vec){.62f,2.65f,1.7f},0xde6545);
        add(y,Y_DECK,(Vec){0,5.65f,4},(Vec){6,.35f,1.95f},0x546483);
        Vec car={0,7.65f,4},size={4.7f,1.5f,1.5f};
        y->tram=add(y,Y_TRAM,car,size,express?0x20cabc:0xffab18);
        if(express || job==Y_RUSH)for(int i=-3;i<=3;i++)if(i)
            y->body[add(y,Y_FREIGHT,car,size,i%2?0xe0573b:0x66799d)].offset=i*10.35f;
        y->carsEnd=y->count;
        rail(y);
    }
    static const int vans[][3]={{-4,-7,0xff9643},{5,-1,0x34b5c6},{4,15,0xe95748},
        {-5,21,0xf5ce69},{6,25,0x939fc8},{-5,-17,0xc0473c},{5,-17,0x68bbac}};
    int firstVan=job==Y_DOCKS?4:(job==Y_ARCADE || job==Y_RUSH)?5:0;
    for(int i=firstVan;i<7;i++)add(y,Y_VAN,(Vec){vans[i][0],.8f,vans[i][1]},
                            (Vec){1.075f,.8f,2.05f},vans[i][2]);
    /* The cab brakes before the crosswalk. Detachment transfers
       control to the normal rigid-body integrator permanently. */
    y->taxi=y->count-1;
    y->body[y->taxi].v.z=5.5f;y->body[y->taxi].color=0xff9643;
    for(int s=-1;s<=1;s+=2)for(int j=0;j<3;j++)for(int i=0;i<3;i++)
        add(y,Y_CRATE,(Vec){s*(8.3f+i*.97f),.5f,j==0?-8:j==1?8:21},
            (Vec){.475f,.5f,.48f},i==1?0x50ac9d:0xe08338);
    y->homeCount=y->count;y->buildingCount=Y_HOME_BUILDINGS;
    y->target=job==Y_DOCKS?y->bridge:job==Y_FOUNDRY?y->weight:y->tram;
    y->aim=(Vec){sinf(y->yaw)*cosf(y->pitch),sinf(y->pitch),cosf(y->yaw)*cosf(y->pitch)};
}

static int slab(float mid,float radius,float inverse,float *lo,float *hi){
    if(!inverse)return fabsf(mid)<=radius;
    float a=mid*inverse,r=radius*fabsf(inverse);
    if(a-r>*lo)*lo=a-r;
    if(a+r<*hi)*hi=a+r;
    return *hi>=*lo;
}
static float reciprocal(float x){return fabsf(x)<.00001f?0:1/x;}
static float trace(Yard *y){
    Vec v=y->aim,p=y->eye;
    float ix=reciprocal(v.x),iy=reciprocal(v.y),iz=reciprocal(v.z);
    float best=86;
    y->target=-1;
    for(int i=0;i<y->count;i++){
        Piece *b=&y->body[i];
        float lo=0,hi=best;
        if(b->kind==Y_SLAB && b->state!=Y_FIXED)continue;
        if(i!=y->held && b->group>=Y_HOME_BUILDINGS && b->state==Y_FIXED){
            Facade *g=&y->building[b->group];
            if(!slab(b->p.z-p.z,b->r.z,iz,&lo,&hi) || !slab(b->p.x-p.x,b->r.x,ix,&lo,&hi) ||
               !slab(b->p.y-p.y,b->r.y+.25f,iy,&lo,&hi))continue;
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                YardMember m;
                if(!yard_member(g,b,i,slot,&m))continue;
                lo=0;hi=best;
                if(slab(m.p.z-p.z,m.r.z,iz,&lo,&hi) && slab(m.p.x-p.x,m.r.x,ix,&lo,&hi) &&
                   slab(m.p.y-p.y,m.r.y,iy,&lo,&hi) && hi>0 && lo<best){y->target=i;best=lo;}
            }
            continue;
        }
        if(i!=y->held && slab(b->p.z-p.z,b->r.z,iz,&lo,&hi) &&
           slab(b->p.x-p.x,b->r.x,ix,&lo,&hi) && slab(b->p.y-p.y,b->r.y,iy,&lo,&hi)
           && hi>0 && lo<best){y->target=i;best=lo;}
    }
    return best;
}
static float outside(float d,float r){return fabsf(d)>r?fabsf(d)-r:0;}
static float member_distance(Vec p,const YardMember *m){
    float x=outside(m->p.x-p.x,m->r.x),y=outside(m->p.y-p.y,m->r.y),z=outside(m->p.z-p.z,m->r.z);
    return x*x+y*y+z*z;
}
static int damage_member(Yard *y,Piece *b,int slot,const YardMember *m,float load,Vec velocity){
    static const float toughness[]={1.5f,.85f,.18f,3.2f,1.18f};
    int delta=(int)(load*(255.f/toughness[m->material]));
    if(delta<1)return 0;
    int value=b->memberDamage[slot]+delta;
    b->memberDamage[slot]=(uint8_t)(value>255?255:value);
    if(slot>=1 && slot<=4)y->building[b->group].dirty=1;
    if(value<255)return 0;
    b->broken|=(uint16_t)(1u<<slot);
    emit_member(y,b,m,velocity);
    burst(y,m->p,m->color);
    score(y,slot>=1&&slot<=4?50:10);
    cue(y,Y_BREAK,m->p.x,m->p.z);
    return 1;
}
/* Apply a local impact to actual masonry, glazing and support members.
   Keep the mission bay as a coarse load-bearing group, not a solid hitbox. */
static int remote_strike(Yard *y,Piece *b,Vec p,float radius,float load,Vec v){
    if(b->group<Y_HOME_BUILDINGS || b->state!=Y_FIXED)return 0;
    Facade *g=&y->building[b->group];int index=(int)(b-y->body);
    float rr=radius*radius;
    int hit=-1;float best=rr;
    YardMember selected={0};
    for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
        YardMember m;
        if(!yard_member(g,b,index,slot,&m))continue;
        float d=member_distance(p,&m);
        if(d<best){hit=slot;best=d;selected=m;}
    }
    if(hit>=0)damage_member(y,b,hit,&selected,load*(1-sqrtf(best)/radius),v);
    if((b->broken&Y_COLUMN_MASK)==Y_COLUMN_MASK)detach(y,b,v);
    return 1;
}
static void pulse(Yard *y,float distance){
    center(y,Y_IMPACT);y->cool=.31f;y->flash=.14f;
    if(y->target<0)return;
    Vec hit=y->eye;
    advance(&hit,y->aim,distance);
    for(int i=0;i<y->count;i++){
        Piece *b=&y->body[i];
        if(b->kind==Y_BELL)continue;
        Vec d={b->p.x-hit.x,b->p.y-hit.y,b->p.z-hit.z};
        float dz=outside(d.z,b->r.z);
        if(dz>3.9f)continue;
        float dx=outside(d.x,b->r.x),dy=outside(d.y,b->r.y),q=dz*dz+dx*dx+dy*dy;
        if(q>3.9f*3.9f)continue;
        float force=1-sqrtf(q)/3.9f;
        if(remote_strike(y,b,hit,.85f,force*(1/.46f),(Vec){y->aim.x*9,4,y->aim.z*9}))continue;
        if(chipped(y,b,force*(1/.46f)))continue;
        float k=9*force/limit(sqrtf(d.x*d.x+d.y*d.y+d.z*d.z),1,100);
        float vx=b->state==Y_FIXED?b->v.x:0;
        detach(y,b,(Vec){vx+d.x*k+y->aim.x*9,4+force*5+d.y*k,d.z*k+y->aim.z*9});
    }
    burst(y,hit,0xffb153);
}
static void winch(Yard *y,float dt,unsigned keys,unsigned pressed){
    if((pressed&Y_X) && y->held<0 && y->hook<0){
        y->hook=y->express && y->trainDown && !y->delivered?y->tram:y->target;
        if(y->job==Y_FOUNDRY){
            if(!y->done && y->body[y->weight].state!=Y_FIXED)y->hook=y->weight;
            else if(y->hook>=0 && y->body[y->hook].kind==Y_BELL)y->hook=-1;
        }
        if(y->hook>=0 && y->body[y->hook].kind==Y_SLAB)y->hook=-1;
        if(y->hook>=0)center(y,Y_PULL);
        y->pull=0;
    }
    if(!(keys&Y_X)){
        if(y->held>=0){
            Piece *b=&y->body[y->held];
            Vec v={0,((y->express && y->held==y->tram) || b->kind==Y_WEIGHT)?8:4,0};
            advance(&v,y->aim,34);detach(y,b,v);b->thrown=1;center(y,Y_THROW);
        }
        y->hook=y->held=-1;
        return;
    }
    if(y->hook>=0){
        Piece *b=&y->body[y->hook];
        y->pull+=dt;
        if(y->pull>=(b->state==Y_FIXED?.34f:.06f)){
            y->held=y->hook;y->hook=-1;
            detach(y,b,(Vec){0});b->state=Y_HELD;center(y,Y_CATCH);
        }
    }
    if(y->held>=0){
        Piece *b=&y->body[y->held];
        Vec grip=y->eye;
        advance(&grip,y->aim,4+(b->r.x>b->r.z?b->r.x:b->r.z));
        grip.y=limit(grip.y-(b->kind==Y_WEIGHT?1.68f:1.35f),.25f+b->r.y,40);
        advance(&b->p,(Vec){grip.x-b->p.x,grip.y-b->p.y,grip.z-b->p.z},9*dt);
        b->roll*=.85f;b->tilt*=.85f;
    }
}

/* Only rescan load paths on damage. Leave the surviving base eligible
   for a second collapse while the upper floors are breaking apart. */
static void structure(Yard *y,Facade *g,float dt){
    if(g->dirty && !g->direction){
        g->dirty=0;
        for(int j=0;j<g->standing;j++){
            int first=g->first+j*g->width;
            float n=0,moment=0;
            int span=0,gap=0;
            for(int i=0;i<g->width;i++)if(y->body[first+i].state==Y_FIXED){
                gap=0;
                Piece *b=y->body+first+i;
                float capacity=(b->material==YM_STEEL?1.35f:1)*(1-.55f*b->strain);
                if(g->depth){
                    float supports=0;
                    for(int slot=1;slot<=4;slot++)if(!(b->broken&(1u<<slot)))
                        supports+=1.f-b->memberDamage[slot]*(.5f/255);
                    capacity*=supports*.25f;
                }
                n+=capacity;moment+=capacity*(i-(g->width-1)*.5f);
            }else if(++gap>span)span=gap;
            /* Surviving edge columns cannot bridge four missing bays. */
            if((span<3 || j+1==g->standing) && 100*n>41*g->width && 4*(moment<0?-moment:moment)<n*g->width)continue;
            cue(y,Y_RUMBLE,g->x,g->z);
            if(g==y->building && y->job==Y_NIGHT && !y->tools && y->eye.z>16 && !y->cutaway)
                y->cutaway=3.1f;
            g->standing=j;g->direction=moment<0?1:-1;g->age=0;
            g->lean=n?limit(-4*moment/(n*g->width),-1,1):0;
            float delay=0;
            for(int k=first;k<g->end;k+=g->width){
                Piece *row=y->body+k;
                row->offset=delay;
                int beam=row->material==YM_STEEL &&
                    (row->state==Y_FIXED || row[g->width-1].state==Y_FIXED);
                delay+=profile[beam?YM_STEEL:row[1].material].delay;
            }
            for(int i=first;i<g->end;i++)if(y->body[i].state==Y_FIXED)y->body[i].state=Y_FALL;
            break;
        }
    }
    if(!g->direction)return;
    g->age+=dt;
    int left=0;
    float base=3*g->standing;
    for(int j=g->standing,k=g->first+j*g->width;k<g->end;j++,k+=g->width){
        Piece *row=y->body+k;
        float t=g->age-row->offset;
        if(t<=0){left=1;break;}
        float drop=10*t*t,angle=g->lean*limit(.14f*t*t,0,.36f);
        float c=angle?cosf(angle):1,s=angle?sinf(angle):0;
        for(int i=0;i<g->width;i++){
            Piece *b=row+i;
            if(b->state!=Y_FALL)continue;
            float u=(i-(g->width-1)*.5f)*3,shift=u*c+g->lean*drop*.09f;
            b->p.y=1.5f+3*j-drop-u*s;
            if(g->side){b->p.z=g->z+shift;b->tilt=angle;}
            else{b->p.x=g->x+shift;b->roll=-angle;}
            if(b->p.y>base+1.5f){left=1;continue;}
            b->p.y=base+1.5f;
            float speed=limit(t*20,0,24),spread=2+speed*.23f;
            float along=g->lean*speed*.16f+(random01(y)-.5f)*spread;
            float out=(.35f+random01(y))*spread;
            detach(y,b,(Vec){g->side?(g->x<0?out:-out):along,
                speed*profile[b->material].bounce,g->side?along:-out});
        }
    }
    if(!left){
        g->direction=0;
        if(g==y->building && g->standing<=1)y->towerDown=1;
        if(y->job==Y_ARCADE && g-y->building<2 && !g->side && g->standing<=1)
            y->progress|=1u<<(g-y->building);
    }
}
static Piece *overlap(Yard *y,Piece *b,int first,int end){
    for(int i=first;i<end;i++){
        Piece *o=&y->body[i];
        if(o->state==Y_FIXED && fabsf(o->p.z-b->p.z)<o->r.z+b->r.z &&
           fabsf(o->p.x-b->p.x)<o->r.x+b->r.x && fabsf(o->p.y-b->p.y)<o->r.y+b->r.y)return o;
    }
    return NULL;
}
static Piece *contact(Yard *y,Piece *b){
    for(int i=0;i<y->buildingCount;i++){
        Facade *g=&y->building[i];
        if(fabsf(b->p.z-g->z)>=b->r.z+(g->side?7.5f:g->depth?g->depth*.5f:3.5f) ||
           fabsf(b->p.x-g->x)>=b->r.x+(g->side?3.5f:g->width*1.5f))continue;
        int j=(int)limit((b->p.y-b->r.y)/3,0,g->standing);
        int end=(int)limit((b->p.y+b->r.y)/3+1,0,g->standing);
        Piece *o=overlap(y,b,g->first+j*g->width,g->first+end*g->width);
        if(o)return o;
    }
    /* Fixed supports have priority over resting street props. Skip
       sleeping masonry to bound the scan even after every wall falls. */
    Piece *sleeper=NULL;
    for(int i=y->bridge;i<y->homeCount;i++){
        Piece *o=&y->body[i];
        if(o->state!=Y_FIXED && (sleeper || o->state!=Y_REST))continue;
        if(fabsf(b->p.z-o->p.z)>=b->r.z+o->r.z ||
           fabsf(b->p.x-o->p.x)>=b->r.x+o->r.x ||
           fabsf(b->p.y-o->p.y)>=b->r.y+o->r.y)continue;
        if(o->state==Y_FIXED)return o;
        float closing=(o->p.x-b->p.x)*b->v.x+(o->p.z-b->p.z)*b->v.z;
        if(closing>2)sleeper=o;
    }
    return sleeper;
}

/* A six-metre suspension link constrains each bell to an arc. Its
   clapper can only release the gallery on an actual throw or relay. */
static void swing(Yard *y,float dt){
    for(int i=0;i<2;i++){
        Piece *b=&y->body[y->bell+i];
        if(!b->spin && !b->tilt)continue;
        b->spin-=(20.f/6*sinf(b->tilt)+.72f*b->spin)*dt;
        b->tilt+=dt*b->spin;
        if(fabsf(b->spin)+fabsf(b->tilt)<.003f)b->spin=b->tilt=0;
        b->p.y=10.8f-6*cosf(b->tilt);
        b->p.z=b->offset-6*sinf(b->tilt);
    }
}
static void strike_bell(Yard *y,Piece *bell,float vz,int credit){
    int i=(int)(bell-y->body)-y->bell;
    float speed=vz+6*bell->spin*cosf(bell->tilt);
    bell->spin=limit(bell->spin-.046f*speed,-1.9f,1.9f);
    if(credit && fabsf(speed)>8){
        cue(y,i?Y_HIGH:Y_LOW,bell->p.x,bell->p.z);
        burst(y,bell->p,bell->color);
        if(!(y->rung&(1<<i))){
            y->rung|=1<<i;score(y,900);
            Facade *g=&y->building[i?5:2];
            for(int k=g->first;k<g->first+g->width;k++){
                Piece *o=&y->body[k];
                if(o->state==Y_FIXED)detach(y,o,(Vec){i?-6:6,5,-3});
            }
        }
    }
}
static void chime(Yard *y,Piece *b,Piece *bell){
    strike_bell(y,bell,b->v.z,b->thrown);
    b->v.x*=.55f;b->v.y*=.6f;b->v.z*=-.34f;b->age=0;b->thrown=0;
}
static float piece_mass(const Yard *y,const Piece *b){
    static const float mass[]={3,4,12,18,6,5,1,1,6,1};
    if(b->kind==Y_ROOM)return profile[b->material].mass;
    if(y->express && b->kind==Y_TRAM)return 36;
    return mass[b->kind];
}
/* Latest face entered this tick. Compare penetration / speed by cross
   multiplication so glancing and receding hits need no SH-4 divides. */
static void wall_hit(Yard *y,Piece *b,Piece *wall,float dt){
    float best=dt+.000001f,den=1,speed=0;
    int axis=-1;
    float d[]={wall->p.x-b->p.x,wall->p.y-b->p.y,wall->p.z-b->p.z};
    float r[]={wall->r.x+b->r.x,wall->r.y+b->r.y,wall->r.z+b->r.z};
    float v[]={b->v.x,b->v.y,b->v.z};
    for(int k=0;k<3;k++){
        float depth=r[k]-fabsf(d[k]),closing=fabsf(v[k]);
        if(d[k]*v[k]>0 && depth*den<=best*closing){
            axis=k;best=depth;den=speed=closing;
        }
    }
    if(axis<0)return;
    Vec n={0};
    float sign=d[axis]<0?-1:1;
    if(axis==0)n.x=sign;else if(axis==1)n.y=sign;else n.z=sign;
    float m=piece_mass(y,b),load=m*speed*speed*(1.f/600);
    if(load<.015f || chipped(y,wall,load)){
        advance(&b->p,n,-best);
        advance(&b->v,n,-speed*(1+profile[wall->material].bounce));
        if(load>=.1f)cue(y,Y_IMPACT,b->p.x,b->p.z);
    }else{
        float mw=profile[wall->material].mass,k=1.1f*speed/(m+mw);
        Vec transfer={0};
        advance(&transfer,n,k*m);
        detach(y,wall,transfer);
        wall->thrown=b->thrown;
        advance(&b->v,n,-k*mw);
    }
}
/* Moving salvage can meet in flight. Use the shallowest overlap as
   the contact normal. Only the normal component changes, so a glancing
   hit keeps its lateral momentum. Masses are relative to one crate. */
static void collide(Yard *y,Piece *a,Piece *b){
    float dz=b->p.z-a->p.z,pz=a->r.z+b->r.z-fabsf(dz);
    if(pz<=0)return;
    float dx=b->p.x-a->p.x,px=a->r.x+b->r.x-fabsf(dx);
    if(px<=0)return;
    float dy=b->p.y-a->p.y,py=a->r.y+b->r.y-fabsf(dy);
    if(py<=0)return;
    Vec n={0};
    float depth;
    if(pz<=px && pz<=py){n.z=dz<0?-1:1;depth=pz;}
    else if(px<=py){n.x=dx<0?-1:1;depth=px;}
    else{n.y=dy<0?-1:1;depth=py;}
    float closing=(a->v.x-b->v.x)*n.x+(a->v.y-b->v.y)*n.y+(a->v.z-b->v.z)*n.z;
    if(closing<=0)return;
    float ma=piece_mass(y,a),mb=piece_mass(y,b);
    float share=mb/(ma+mb);
    float impulse=closing*(closing>2?1.22f:1);
    advance(&a->v,n,-impulse*share);
    advance(&b->v,n,impulse*(1-share));
    /* Limit corrections in a dense pile. A chain of contacts must
       never push a piece through the ground. */
    float correction=limit((depth-.01f)*.65f,0,.25f);
    advance(&a->p,n,-correction*share);
    advance(&b->p,n,correction*(1-share));
    if(a->p.y<a->r.y)a->p.y=a->r.y;
    if(b->p.y<b->r.y)b->p.y=b->r.y;
    if(closing>7){
        float torque=limit((dx*n.z-dz*n.x)*.14f,-.5f,.5f)*closing;
        a->spin=limit(a->spin+torque*share,-5,5);
        b->spin=limit(b->spin-torque*(1-share),-5,5);
        if(a->thrown || b->thrown)a->thrown=b->thrown=1;
        cue(y,Y_IMPACT,b->p.x,b->p.z);
    }
}
static void moving_contacts(Yard *y){
    /* The widest Z extent is a 4.1 m van. Two touching centres must
       share a 5 m band or adjacent bands. Visit each pair once. */
    int16_t head[64]={0},next[Y_BODIES];
    for(int i=0;i<y->count;i++){
        Piece *a=&y->body[i];
        if(a->state!=Y_LOOSE || a->age<=.065f)continue;
        int lane=(int)floorf(a->p.z*.2f);
        for(int j=lane-1;j<=lane+1;j++)
            for(int k=head[(unsigned)j&63];k;k=next[k-1])collide(y,a,&y->body[k-1]);
        next[i]=head[(unsigned)lane&63];head[(unsigned)lane&63]=i+1;
    }
}

static void integrate(Yard *y,Piece *b,float dt){
    int express=y->express && b->kind==Y_TRAM;
    float front=b->p.z+b->r.z;
    b->age+=dt;b->v.y-=20*dt;advance(&b->p,b->v,dt);
    b->roll+=b->spin*dt;b->tilt+=b->v.z*dt*.12f;
    if(express && !y->delivered && b->v.z>4 && front<26 && b->p.z+b->r.z>=26){
        float back=(b->p.z+b->r.z-26)/b->v.z;
        if(fabsf(b->p.x-back*b->v.x)<=5.6f && b->p.y-back*b->v.y<=7.8f){
            y->delivered=1;score(y,1500);
            for(int i=0;i<14;i++){
                Piece *o=&y->body[i];
                if(o->state==Y_FIXED && fabsf(o->p.x)<=6)detach(y,o,(Vec){o->p.x*1.4f,9,-11});
            }
            burst(y,(Vec){0,3.9f,26},0x51fdef);
        }
    }
    /* Only scan footprints when rubble crosses a three-metre floor.
       Fast impacts on neighbouring walls still go to the impact solver. */
    float floor=0;
    int support=0;
    if(b->kind==Y_ROOM && b->v.y<0){
        float bottom=b->p.y-b->r.y;
        int level=(int)((bottom-b->v.y*dt+.00001f)*(1.f/3));
        if(level>0 && bottom<=3*level){
            for(int k=0;k<y->buildingCount && !support;k++){
                Facade *g=y->building+k;
                if(level>g->standing || (k!=b->group && b->v.y < -12))continue;
                int first=g->first+(level-1)*g->width;
                for(int j=first;j<first+g->width;j++){
                    Piece *o=y->body+j;
                    if(o->state==Y_FIXED && !(o->broken&1u) && fabsf(o->p.x-b->p.x)<=o->r.x+b->r.x &&
                       fabsf(o->p.z-b->p.z)<=o->r.z+b->r.z){
                        floor=3*level;support=j+1;break;
                    }
                }
            }
        }
    }
    Vec v=b->v;
    if(!support && b->age>.065f && v.x*v.x+v.y*v.y+v.z*v.z>144){
        Piece *o=contact(y,b);
        if(o && o->kind==Y_ROOM)wall_hit(y,b,o,dt);
        else if(o && o->kind==Y_SLAB){
            tip(y,o,fabsf(v.z),b->p.y);
            b->v.z*=-.35f;
        }else if(o && o->kind==Y_BELL)chime(y,b,o);
        else if(o){
            int sleeping=o->state==Y_REST;
            float carry=sleeping?.56f:.64f;
            float railSpeed=o->state==Y_FIXED?o->v.x:0;
            /* The ground absorbs downward momentum. Keep a struck prop
               airborne long enough to clear the moving car. */
            float lift=3+(sleeping && v.y<0?0:v.y*.35f);
            detach(y,o,(Vec){railSpeed+v.x*carry,lift,v.z*carry});
            o->thrown=b->thrown;
            if(sleeping){
                burst(y,o->p,o->color);
                cue(y,Y_IMPACT,o->p.x,o->p.z);
            }
            float keep=express?.94f:sleeping?.57f:.43f;
            b->v=(Vec){v.x*keep,v.y*keep,v.z*keep};
        }
    }
    if(b->p.y<=floor+b->r.y && b->v.y<0){
        if(b->v.y<-8){burst(y,b->p,b->color);cue(y,Y_IMPACT,b->p.x,b->p.z);}
        if(y->job==Y_RUSH && (b->kind==Y_TRAM || b->kind==Y_FREIGHT) && fabsf(b->offset)<11){
            unsigned bit=b->offset<0?1:b->offset>0?4:2;
            if(!(y->progress&bit)){y->progress|=bit;score(y,500);center(y,Y_RUMBLE);}
        }else if(!y->express && b->kind==Y_TRAM && !y->trainDown){y->trainDown=1;score(y,500);}
        b->p.y=floor+b->r.y;
        if(b->v.y < -4){
            float bounce=b->kind==Y_CRATE?.42f:b->kind==Y_ROOM?profile[b->material].bounce:.32f;
            b->v.y*=-bounce;b->v.x*=.62f;b->v.z*=.62f;b->spin*=.6f;
        }else{
            /* Sliding friction removes speed per second, including
               in slow motion. Settle without any residual velocity. */
            b->v.y=0;
            float speed2=b->v.x*b->v.x+b->v.z*b->v.z;
            float drag=(b->kind==Y_ROOM?17:11)*dt;
            if(speed2>drag*drag){
                float f=1-drag/sqrtf(speed2);
                b->v.x*=f;b->v.z*=f;b->spin*=1-6*dt;
                b->roll*=1-9*dt;b->tilt*=1-9*dt;
            }else{
                b->state=Y_REST;b->v=(Vec){0};b->spin=b->roll=b->tilt=0;
                if(b->kind==Y_ROOM){
                    /* A stone lands on an edge, with its low face grounded.
                       Reuse its index for a stable fracture profile. */
                    int k=(int)(b-y->body);
                    b->tilt=((k*7)%13-6)*.056f;
                    b->roll=((k*11)%9-4)*.05f;
                    b->r.y=.175f+random01(y)*.4f;
                    b->support=support;
                    b->p.y=floor+b->r.y+.94f*(fabsf(b->roll)+fabsf(b->tilt));
                }
            }
        }
    }
    if(b->group>=Y_HOME_BUILDINGS){
        float x=y->townX*96.f,z=y->townZ*96.f+4;
        b->p.x=limit(b->p.x,x-64,x+64);b->p.z=limit(b->p.z,z-64,z+64);
        return;
    }
    float edge=(express || b->kind==Y_FREIGHT)?45:19;
    if((b->p.x<-edge && b->v.x<0) || (b->p.x>edge && b->v.x>0))b->v.x*=-.36f;
    if((b->p.z<-24 && b->v.z<0) || (b->p.z>40 && b->v.z>0))b->v.z*=-.36f;
    b->p.x=limit(b->p.x,-edge,edge);b->p.z=limit(b->p.z,-24,40);
}
/* Mandex is the projectile. A punch checks arm's reach and a launch
   tests the moving body against the actual rooms, cars and bells. */
static Piece *body_contact(Yard *y){
    Vec p=y->eye;
    p.y-=.4f;
    float r=y->flight==Y_VALVE?1.65f:.9f;
    for(int i=0;i<y->count;i++){
        Piece *b=y->body+i;
        /* Loose floor fragments should not cancel a rising launch. */
        if(b->kind==Y_ROOM && b->state==Y_REST && y->velocity.y>0)continue;
        if(b->state==Y_LOOSE || (b->kind==Y_SLAB && b->state!=Y_FIXED) || fabsf(b->p.z-p.z)>b->r.z+r ||
           fabsf(b->p.x-p.x)>b->r.x+r || fabsf(b->p.y-p.y)>b->r.y+r)continue;
        if(b->group>=Y_HOME_BUILDINGS && b->state==Y_FIXED){
            Facade *g=&y->building[b->group];
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                YardMember m;
                if(!yard_member(g,b,i,slot,&m) || member_distance(p,&m)>r*r)continue;
                Vec d={m.p.x-p.x,m.p.y-p.y,m.p.z-p.z};
                if(d.x*y->velocity.x+d.y*y->velocity.y+d.z*y->velocity.z>0)return b;
            }
            continue;
        }
        Vec d={b->p.x-p.x,b->p.y-p.y,b->p.z-p.z};
        if(d.x*y->velocity.x+d.y*y->velocity.y+d.z*y->velocity.z>0)return b;
    }
    return NULL;
}
static void smash(Yard *y,Vec p,Piece *direct,int power,float radius,float force){
    Vec heading=y->flying?y->velocity:y->aim;
    float speed=sqrtf(heading.x*heading.x+heading.z*heading.z);
    if(speed<.01f)speed=1;
    heading.x/=speed;heading.z/=speed;
    for(int i=0;i<y->count;i++){
        Piece *b=y->body+i;
        float x=b->p.x-p.x,z=b->p.z-p.z,h=b->p.y-p.y;
        float dz=outside(z,b->r.z);
        if(b!=direct && dz>=radius)continue;
        float dx=outside(x,b->r.x),dy=outside(h,b->r.y);
        float d2=dx*dx+dy*dy+dz*dz;
        if(b!=direct && d2>=radius*radius)continue;
        float strength=b==direct?1:1-sqrtf(d2)/radius;
        if(b->kind==Y_BELL){
            if(b==direct)strike_bell(y,b,(heading.z<0?-1:1)*force,1);
            continue;
        }
        if(remote_strike(y,b,p,b==direct?1.6f:radius,strength*force*(1/9.f),
                         (Vec){heading.x*force,4,heading.z*force}))continue;
        if(b!=direct && chipped(y,b,strength*force*(1/9.f)))continue;
        float f=force*strength;
        float spread=b==direct?0:f/limit(sqrtf(x*x+z*z),1,60);
        Vec v={heading.x*f*.25f+x*spread,3+f*.28f,heading.z*f*.25f+z*spread};
        if(b->kind==Y_SLAB){
            tip(y,b,b==direct?f:f*.7f,p.y);
            continue;
        }
        if(b==direct)v=(Vec){heading.x*f,b->kind==Y_TRAM?1.8f:4+f*.12f,heading.z*f};
        detach(y,b,v);b->thrown=1;
    }
    burst(y,p,power==Y_SPLAT?0x91e448:power==Y_BURP?0xffad38:0xffca61);
    center(y,power==Y_SPLAT?Y_GOO:power==Y_BURP?Y_BELCH:force>=28?Y_RUMBLE:Y_IMPACT);
}
static void body_controls(Yard *y,unsigned keys,unsigned pressed,float dt){
    if((pressed&Y_PULSE) && !y->flying){
        do{y->power=(y->power+1)%Y_POWERS;}while(y->used&(1<<y->power));
        center(y,Y_CLICK);
    }
    if(!y->flying && (pressed&Y_X)){
        if(y->eye.y<=1.86f){y->charging=1;y->charge=0;center(y,Y_PULL);}
        else{y->flying=1;y->diving=1;y->flight=Y_BODY;y->velocity=(Vec){0,-30,0};}
    }
    if(y->charging){
        if(pressed&Y_B){
            y->charging=0;y->charge=0;y->cool=.18f;center(y,Y_CLICK);
        }else if(keys&Y_X)y->charge=limit(y->charge+dt/.6f,0,1);
        else{
            int power=y->power;
            if(power)y->used|=1<<power;
            y->power=Y_BODY;y->flight=power;y->airtime=0;
            y->flying=1;y->charging=y->diving=y->airAction=0;
            float speed=(14+20*y->charge)*(power==Y_TURBO?1.35f:power==Y_VALVE?.75f:1);
            y->velocity=(Vec){0,3+4*y->charge,0};
            advance(&y->velocity,y->aim,speed);
            y->charge=0;center(y,Y_THROW);
        }
    }else if(y->flying && !y->diving && (pressed&(Y_A|Y_X))){
        if(!y->airAction && y->flight==Y_BEANS){
            y->velocity.x*=1.55f;y->velocity.z*=1.55f;
            y->velocity.y=limit(y->velocity.y+6,7,35);
            y->airAction=1;center(y,Y_JET);
        }else if(!y->airAction && y->flight==Y_BURP){
            smash(y,y->eye,NULL,Y_BURP,6,32);y->airAction=1;
        }else{
            y->velocity.x*=.4f;y->velocity.z*=.4f;y->velocity.y=-30;y->diving=1;
            center(y,Y_THROW);
        }
    }
}
static void fly(Yard *y,float dt,int f,int strafe,float sy,float cy){
    int power=y->flight;
    y->airtime+=dt;
    if(!y->diving && (f || strafe)){
        /* Camera-relative steering. Keep the original ballistic arc
           with neutral input and cap the horizontal speed of a jet. */
        float steer=(power==Y_TOWEL?28:power==Y_VALVE?8:16)*dt;
        if(f && strafe)steer*=.7071068f;
        Vec *v=&y->velocity;
        v->x+=(sy*f+cy*strafe)*steer;v->z+=(cy*f-sy*strafe)*steer;
        float v2=v->x*v->x+v->z*v->z;
        if(v2>3136){float k=56/sqrtf(v2);v->x*=k;v->z*=k;}
    }
    y->velocity.y-=(power==Y_TOWEL && y->airtime<1.8f && !y->diving?6:20)*dt;
    Vec *p=&y->eye;
    Vec previous=*p;
    advance(p,y->velocity,dt);
    country_bounds(previous,&p->x,&p->z);
    country_stream(y);
    Piece *hit=body_contact(y);
    if(!hit && p->y>1.86f)return;
    if(p->y<1.86f)p->y=1.86f;
    Vec centerPoint=*p;centerPoint.y-=.4f;
    float radius=y->diving?4.8f:hit?2.9f:2;
    float force=limit(sqrtf(y->velocity.x*y->velocity.x+y->velocity.z*y->velocity.z)+2,15,46);
    if(y->diving)force=36;
    if(power==Y_QUAKE){radius=y->diving?6:5;force=y->diving?52:44;}
    if(power==Y_SPLAT){radius=7;force=26;}
    if(power==Y_BURP && !y->airAction){radius=6;force=32;}
    if(power==Y_VALVE){radius=5;force=33;}
    smash(y,centerPoint,hit,power,radius,force);
    if(power==Y_BREAKER && hit && hit->kind==Y_ROOM && !y->airAction && p->y>1.86f){
        y->airAction=1;y->velocity.x*=.8f;y->velocity.z*=.8f;return;
    }
    /* A wall kicks Mandex back out of the falling facade. Use the
       impact heading, independent of where the player looks next. */
    int rebound=hit && hit->kind==Y_ROOM;
    if(rebound && hit->group<Y_HOME_BUILDINGS && !y->building[hit->group].side)y->cutaway=3.1f;
    y->impact=hit && hit->kind==Y_SLAB?.52f:rebound?.38f:0;y->vy=rebound?3:0;
    y->flying=y->diving=y->flight=0;
}

static float stick(int val){
    float n=limit((fabsf((float)val)-12)/115,0,1);
    return (val<0?-n:n)*(.48f+.52f*n);
}
static void tick(Yard *y,YardPad pad,unsigned pressed){
    unsigned keys=pad.keys;
    float dt=(keys&Y_FOCUS)?1.f/180:1.f/60;
    y->time+=dt;y->cool-=dt;y->flash-=dt;
    if((y->combo-=dt)<=0)y->chain=0;
    float turn=(keys&Y_FOCUS)?.45f:1;
    y->yaw+=stick(pad.x)*.049f*turn;
    /* Blend to the impact view along the short arc. */
    if(y->yaw>3.14159265f)y->yaw-=6.28318531f;
    if(y->yaw< -3.14159265f)y->yaw+=6.28318531f;
    y->pitch=limit(y->pitch-stick(pad.y)*.019f*turn,-1.22f,1.35f);
    float sy=sinf(y->yaw),cy=cosf(y->yaw),cp=cosf(y->pitch);
    y->aim=(Vec){sy*cp,sinf(y->pitch),cy*cp};
    int f=!!(keys&Y_UP)-!!(keys&Y_DOWN),s=!!(keys&Y_RIGHT)-!!(keys&Y_LEFT);
    Vec *p=&y->eye;
    Vec start=*p;
    if(y->cutaway>0){
        y->cutaway-=dt;
        if((y->settings&Y_NO_CAMERA) || y->cutaway<0 || y->tools || keys || stick(pad.x) || stick(pad.y))y->cutaway=0;
    }
    y->fist-=dt;y->impact-=dt;
    if(!y->tools)body_controls(y,keys,pressed,dt);
    int gliding=y->flying && y->flight==Y_TOWEL && y->airtime+dt<1.8f && !y->diving;
    if(y->flying)fly(y,dt,f,s,sy,cy);
    else{
        if(!y->charging && (pressed&Y_A) && p->y<=1.86f){y->vy=8.5f;center(y,Y_HOP);}
        y->vy-=20*dt;p->y+=y->vy*dt;
        if(p->y<1.86f){p->y=1.86f;y->vy=0;}
        if(f || s || y->impact>0){
            float step=dt*(f && s?6.364f:9);
            float recoil=y->impact>0?y->impact*dt*1.8f:0;
            float x=p->x+(sy*f+cy*s)*step-y->velocity.x*recoil;
            float z=p->z+(cy*f-sy*s)*step-y->velocity.z*recoil;
            country_bounds(*p,&x,&z);
            for(int i=0;i<y->buildingCount;i++){
                Facade *g=&y->building[i];
                float rx=g->side?4:g->width*1.5f+.5f,rz=g->side?g->width*1.5f+.5f:g->depth?g->depth*.5f+.5f:4;
                if(fabsf(g->x-p->x)>rx+1 || fabsf(g->z-p->z)>rz+1)continue;
                int row=(int)limit((p->y-1.71f)/3,0,100);
                int first=g->first+row*g->width;
                int end=first+2*g->width;if(end>g->end)end=g->end;
                for(int k=first;k<end;k++){
                    Piece *b=&y->body[k];
                    if(!g->depth){slide_piece(b,p,&x,&z);continue;}
                    if(b->state!=Y_FIXED)continue;
                    for(int slot=1;slot<Y_MEMBER_COUNT;slot++){
                        YardMember m;
                        if(yard_member(g,b,k,slot,&m)){
                            Piece shape={.p=m.p,.r=m.r,.state=Y_FIXED};
                            slide_piece(&shape,p,&x,&z);
                        }
                    }
                }
            }
            for(int i=y->bridge;i<y->homeCount;i++)slide_piece(&y->body[i],p,&x,&z);
            p->x=x;p->z=z;
        }
    }
    country_stream(y);
    float rate=1/dt;
    sling_step(&y->pose,dt,(p->x-start.x)*rate,y->flying?y->velocity.y:y->vy,(p->z-start.z)*rate,
        sy,cy,gliding?6:20,p->y>1.86f,y->charging,y->flying,y->diving,
        y->flying?(y->flight==Y_VALVE):y->power==Y_VALVE?y->charge:0);
    if(y->tools){
        float range=trace(y);
        winch(y,dt,keys,pressed);
        if((keys&(Y_PULSE|Y_B)) && y->cool<=0 && y->held<0 && y->hook<0)pulse(y,range);
    }else if(!y->flying && !y->charging && (keys&Y_B) && y->cool<=0){
        float range=trace(y);
        y->fist=y->cool=.28f;
        if(y->target>=0 && range<=3.4f){
            Vec punch=*p;advance(&punch,y->aim,range);
            smash(y,punch,y->body+y->target,Y_BODY,1.5f,25);
        }else center(y,Y_THROW);
    }
    Piece *cab=y->body+y->taxi;
    if(cab->state==Y_FIXED && cab->v.z>0){
        /* Keep the crossing clear while the player is in the lane,
           including a jump that might land on the next tick. */
        float next=cab->p.z+cab->v.z*dt;
        if(p->z<=cab->p.z || fabsf(p->x-cab->p.x)>=cab->r.x+.34f ||
           p->z-next>=cab->r.z+.34f)cab->p.z=next;
        cab->v.z=limit((-6-cab->p.z)*2,0,5.5f);
        if(cab->v.z<.02f)cab->v.z=0;
    }
    if(y->job==Y_DOCKS)cascade(y,dt);
    else if(y->job==Y_FOUNDRY)swing(y,dt);
    else if(y->tram>=0){
        if(y->body[y->bridge].state!=Y_FIXED || y->body[y->bridge+1].state!=Y_FIXED)y->lean+=dt;
        rail(y);
        if(((y->express && !y->trainDown) || (y->job==Y_RUSH && !y->done)) && (int)(y->time*2)!=(int)((y->time-dt)*2))
            cue(y,Y_RAIL,y->body[y->tram].p.x,4);
    }
    for(int i=0;i<y->buildingCount;i++)structure(y,&y->building[i],dt);
    for(int i=0;i<y->count;i++){
        Piece *b=y->body+i;
        if(b->state==Y_REST && b->support && y->body[b->support-1].state!=Y_FIXED){
            b->state=Y_LOOSE;b->support=0;b->age=0;
        }
        if(b->state==Y_LOOSE)integrate(y,b,dt);
    }
    moving_contacts(y);
    yf_step(&y->fragments,y->eye,dt);
    if(y->settings&Y_NO_CAMERA)y->cutaway=0;
    for(int i=0;i<Y_LAMPS;i++){
        float a=y->lamp[i];
        if(a>0 && a<1.54f)y->lamp[i]=limit(a+(1.1f+2*a)*dt,0,1.54f);
    }
    for(int i=0;i<Y_DUST;i++){
        Chip *cloud=y->dust+i;
        if(cloud->life<=0)continue;
        advance(&cloud->p,cloud->v,dt);
        cloud->life-=dt*.54f;
    }
    for(int i=0;i<Y_CHIPS;i++){
        Chip *c=&y->chips[i];
        if(c->life<=0)continue;
        advance(&c->p,c->v,dt);c->v.y-=22*dt;c->life-=dt;
        if(c->p.y<0){c->p.y=0;c->v.y*=-.4f;}
    }
    int complete=y->job==Y_ARCADE?y->progress==3:y->job==Y_RUSH?y->progress==7:
        y->job==Y_DOCKS?(y->lanes==3 && y->towerDown):y->job==Y_FOUNDRY?y->rung==3:y->trainDown && (y->express?y->delivered:y->towerDown);
    if(complete && !y->done){y->done=1;y->cleared|=1<<y->job;y->unlocked=1;center(y,Y_WIN);}
}

void yard_enter(Yard *y,YardPad pad){
    y->story=0;reset(y,0);y->board=1;y->previous=y->blocked=pad.keys;
}
void yard_enter_story(Yard *y,int job,YardPad pad){
    y->story=1;reset(y,job);y->cursor=job;y->previous=y->blocked=pad.keys;
}
void yard_update(Yard *y,YardPad pad,unsigned steps){
    y->events=0;
    if(!pad.connected){
        y->board=1;y->cursor=y->job;y->previous=y->pressed=0;
        return;
    }
    unsigned pressed=pad.keys&~y->previous;
    y->previous=pad.keys;y->blocked&=pad.keys;
    if(y->board){
        if(pressed&(Y_LEFT|Y_RIGHT)){
            y->board=1+(y->board+(pressed&Y_RIGHT?0:1))%3;
            return;
        }
        if(y->board!=1){
            if(pressed&(Y_B|Y_Y|Y_START)){y->board=1;return;}
            if(y->board==2){
                if(pressed&(Y_UP|Y_DOWN))y->option=(y->option+(pressed&Y_DOWN?1:3))%4;
                if(pressed&Y_A){
                    y->settings^=1u<<y->option;
                    if(y->settings&Y_NO_CAMERA)y->cutaway=0;
                }
            }
            return;
        }
        if(y->story && y->done && (pressed&Y_FOCUS)){y->active=0;return;}
        if(y->done && (pressed&Y_FOCUS)){
            reset(y,(y->job+1)%Y_JOBS);
            y->previous=y->blocked=pad.keys;
            return;
        }
        if(!y->story && (pressed&(Y_DOWN|Y_UP)))y->cursor=(y->cursor+(pressed&Y_DOWN?1:Y_JOBS-1))%Y_JOBS;
        if((pressed&Y_PULSE) && y->unlocked && !y->flying)y->tools=!y->tools;
        if(pressed&Y_B)y->active=0;
        else if(pressed&(Y_A|Y_START|Y_Y|Y_X)){
            if((pressed&Y_X) || y->cursor!=y->job)reset(y,y->cursor);
            y->charging=0;y->charge=0;
            /* Releasing while paused drops the piece safely on resume. */
            if(!(pad.keys&Y_X)){
                if(y->held>=0)detach(y,&y->body[y->held],(Vec){0});
                y->held=y->hook=-1;
            }
            y->previous=y->blocked=pad.keys;y->board=0;
        }
        return;
    }
    if(y->story && y->done && (pressed&Y_START)){y->active=0;return;}
    if(pressed&(Y_START|Y_Y)){
        y->board=1;y->cursor=y->job;y->pressed=0;
        return;
    }
    pad.keys&=~y->blocked;
    y->pressed|=pressed&~y->blocked;
    for(unsigned i=0;i<steps;i++){
        YardPad effective=pad;
        effective.keys|=y->pressed&(Y_A|Y_B|Y_X|Y_PULSE|Y_UP|Y_DOWN|Y_LEFT|Y_RIGHT);
        tick(y,effective,y->pressed);y->pressed=0;
    }
}
