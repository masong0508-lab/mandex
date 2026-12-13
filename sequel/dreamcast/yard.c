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
static void build(Yard *y,int id,float x,float z,int floors){
    int width=id?5:7;
    Facade *g=&y->building[id];
    *g=(Facade){.x=x,.z=z,.first=y->count,.width=width,.standing=floors,.side=id!=0};
    for(int j=0;j<floors;j++)for(int i=0;i<width;i++){
        float u=3*(i-width/2);
        Vec p={x+(id?0:u),1.5f+j*3,z+(id?u:0)};
        Vec r={id?3.5f:1.5f,1.5f,id?1.5f:3.5f};
        int k=add(y,Y_ROOM,p,r,id%3==1?0xffd1ba:id%3==2?0xb2d5ff:0xfff5df);
        y->body[k].group=id;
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
    for(int i=0;i<7;i++){
        Chip *c=&y->chips[y->chip++%Y_CHIPS];
        c->life=1;c->p=p;c->color=i<2?0xffc55d:color;
        c->v.x=random01(y)*17-8.5f;c->v.y=random01(y)*12;c->v.z=random01(y)*17-8.5f;
    }
}
static void detach(Yard *y,Piece *b,Vec v){
    if(b->state==Y_FIXED || b->state==Y_FALL){
        cue(y,Y_BREAK,b->p.x,b->p.z);
        score(y,b->kind==Y_TRAM?350:b->kind==Y_VAN?100:50);
        burst(y,b->p,b->color);
        if(b->group>=0){
            y->building[b->group].dirty=1;
            b->r.x=b->r.z=1.425f;
        }
    }
    if(y->express && b->kind==Y_TRAM)y->trainDown=1;
    b->thrown=0;b->state=Y_LOOSE;b->v=v;b->spin=random01(y)*4-2;b->age=0;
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
    float pos=y->express?13*sinf(phase):0,speed=y->express?6.89f*cosf(phase):0;
    for(int i=y->tram;i<y->carsEnd;i++){
        Piece *car=&y->body[i];
        if(car->state!=Y_FIXED)continue;
        car->p.x=car->offset+pos;car->v.x=speed;
        if(deck->state!=Y_FIXED && fabsf(car->p.x)<5.7f)
            detach(y,car,(Vec){speed-deck->roll*8,-1,-2.5f});
        else if(!y->express){
            car->roll=deck->roll;
            car->p.x=deck->p.x-2*sinf(car->roll);
            car->p.y=deck->p.y+2*cosf(car->roll);
        }
    }
}
static void reset(Yard *y,int job){
    memset(y,0,sizeof *y);
    int express=job==Y_DAWN;
    y->job=job;y->active=1;y->express=express;y->seed=1807;
    y->eye=(Vec){0,1.86f,-14};y->pitch=job==Y_FOUNDRY?.2f:.319f;y->held=y->hook=-1;
    build(y,0,0,31,express?8:12);
    build(y,1,-15,-11,5);build(y,2,-15,12,8);build(y,3,-15,30,6);
    build(y,4,15,-11,6);build(y,5,15,12,4);build(y,6,15,30,8);
    y->bridge=y->count;
    if(job==Y_FOUNDRY){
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
        if(express)for(int i=-3;i<=3;i++)if(i)
            y->body[add(y,Y_FREIGHT,car,size,i%2?0xe0573b:0x66799d)].offset=i*10.35f;
        y->carsEnd=y->count;
        rail(y);
    }
    static const int vans[][3]={{-4,-7,0xff9643},{5,-1,0x34b5c6},{4,15,0xe95748},
        {-5,21,0xf5ce69},{6,25,0x939fc8},{-5,-17,0xc0473c},{5,-17,0x68bbac}};
    for(int i=0;i<7;i++)add(y,Y_VAN,(Vec){vans[i][0],.8f,vans[i][1]},
                            (Vec){1.075f,.8f,2.05f},vans[i][2]);
    for(int s=-1;s<=1;s+=2)for(int j=0;j<3;j++)for(int i=0;i<3;i++)
        add(y,Y_CRATE,(Vec){s*(8.3f+i*.97f),.5f,j==0?-8:j==1?8:21},
            (Vec){.475f,.5f,.48f},i==1?0x50ac9d:0xe08338);
    y->target=job==Y_FOUNDRY?y->weight:y->tram;y->aim=(Vec){0,sinf(y->pitch),cosf(y->pitch)};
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
        if(i!=y->held && slab(b->p.z-p.z,b->r.z,iz,&lo,&hi) &&
           slab(b->p.x-p.x,b->r.x,ix,&lo,&hi) && slab(b->p.y-p.y,b->r.y,iy,&lo,&hi)
           && hi>0 && lo<best){y->target=i;best=lo;}
    }
    return best;
}
static float outside(float d,float r){return fabsf(d)>r?fabsf(d)-r:0;}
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
        if(b->state==Y_FIXED && b->kind==Y_ROOM && force<.46f && !b->hits++)continue;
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
            int first=g->first+j*g->width,n=0,moment=0;
            for(int i=0;i<g->width;i++)if(y->body[first+i].state==Y_FIXED){
                n++;moment+=i-g->width/2;
            }
            if(100*n>41*g->width && 4*(moment<0?-moment:moment)<n*g->width)continue;
            cue(y,Y_RUMBLE,g->x,g->z);
            g->standing=j;g->direction=moment<0?1:-1;g->age=0;
            for(int i=first;i<g->end;i++)if(y->body[i].state==Y_FIXED)y->body[i].state=Y_FALL;
            break;
        }
    }
    if(!g->direction)return;
    g->age+=dt;
    float angle=g->direction*g->age*g->age*.12f,drop=4.7f*g->age*g->age;
    float c=cosf(angle),s=sinf(angle),base=3*g->standing;
    int left=0,first=g->first+g->standing*g->width;
    for(int i=first;i<g->end;i++){
        Piece *b=&y->body[i];
        if(b->state!=Y_FALL)continue;
        float u=((i-first)%g->width-g->width/2)*3,h=1.5f+3*((i-first)/g->width);
        b->p.y=base+h*c-u*s-drop;
        if(g->side){b->p.z=g->z+u*c+h*s;b->tilt=angle;}
        else{b->p.x=g->x+u*c+h*s;b->roll=-angle;b->p.z=g->z-.11f*drop;}
        if(b->p.y<=base+1.52f || g->age>2.25f){
            if(b->p.y<base+1.5f)b->p.y=base+1.5f;
            Vec v;
            v.x=g->direction*(random01(y)*6+1);v.y=2+random01(y)*4;v.z=-random01(y)*9;
            detach(y,b,v);
        }else left++;
    }
    if(!left){
        g->direction=0;
        if(g==y->building && g->standing<=1)y->towerDown=1;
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
    for(int i=0;i<Y_BUILDINGS;i++){
        Facade *g=&y->building[i];
        if(fabsf(b->p.z-g->z)>=b->r.z+(i?7.5f:3.5f) ||
           fabsf(b->p.x-g->x)>=b->r.x+(i?3.5f:10.5f))continue;
        int j=(int)limit((b->p.y-b->r.y)/3,0,g->standing);
        int end=(int)limit((b->p.y+b->r.y)/3+1,0,g->standing);
        Piece *o=overlap(y,b,g->first+j*g->width,g->first+end*g->width);
        if(o)return o;
    }
    /* Fixed supports have priority over resting street props. Skip
       sleeping masonry to bound the scan even after every wall falls. */
    Piece *sleeper=NULL;
    for(int i=y->bridge;i<y->count;i++){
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
static void chime(Yard *y,Piece *b,Piece *bell){
    int i=(int)(bell-y->body)-y->bell;
    float speed=b->v.z+6*bell->spin*cosf(bell->tilt);
    bell->spin=limit(bell->spin-.046f*speed,-1.9f,1.9f);
    if(b->thrown && fabsf(speed)>8){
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
    b->v.x*=.55f;b->v.y*=.6f;b->v.z*=-.34f;b->age=0;b->thrown=0;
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
    Vec v=b->v;
    if(b->age>.065f && v.x*v.x+v.y*v.y+v.z*v.z>144){
        Piece *o=contact(y,b);
        if(o && o->kind==Y_BELL)chime(y,b,o);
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
    if(b->p.y<=b->r.y && b->v.y<0){
        if(b->v.y<-8){burst(y,b->p,b->color);cue(y,Y_IMPACT,b->p.x,b->p.z);}
        if(!y->express && b->kind==Y_TRAM && !y->trainDown){y->trainDown=1;score(y,500);}
        b->v.x*=.62f;b->v.z*=.62f;b->spin*=.6f;
        b->p.y=b->r.y;
        if(b->v.y < -4)b->v.y*=-.32f;
        else{
            b->state=Y_REST;b->roll*=.17f;b->tilt*=.12f;
            if(b->kind==Y_ROOM)b->p.y=b->r.y=.175f+random01(y)*.4f;
        }
    }
    float edge=(express || b->kind==Y_FREIGHT)?45:19;
    b->p.x=limit(b->p.x,-edge,edge);b->p.z=limit(b->p.z,-24,40);
}
static float stick(int val){
    float n=limit((fabsf((float)val)-18)/109,0,1);
    return (val<0?-n:n)*(.32f+.68f*n);
}
static void tick(Yard *y,YardPad pad,unsigned pressed){
    unsigned keys=pad.keys;
    float dt=(keys&Y_FOCUS)?1.f/180:1.f/60;
    y->time+=dt;y->cool-=dt;y->flash-=dt;
    if((y->combo-=dt)<=0)y->chain=0;
    float turn=(keys&Y_FOCUS)?.45f:1;
    y->yaw+=stick(pad.x)*.049f*turn;
    y->pitch=limit(y->pitch-stick(pad.y)*.019f*turn,-1.22f,1.35f);
    float sy=sinf(y->yaw),cy=cosf(y->yaw),cp=cosf(y->pitch);
    y->aim=(Vec){sy*cp,sinf(y->pitch),cy*cp};
    int f=!!(keys&Y_UP)-!!(keys&Y_DOWN),s=!!(keys&Y_RIGHT)-!!(keys&Y_LEFT);
    Vec *p=&y->eye;
    if((pressed&Y_A) && p->y<=1.86f){y->vy=8.5f;center(y,Y_HOP);}
    y->vy-=20*dt;p->y+=y->vy*dt;
    if(p->y<1.86f){p->y=1.86f;y->vy=0;}
    if(f || s){
        float step=dt*(f && s?6.364f:9);
        float x=limit(p->x+(sy*f+cy*s)*step,-10.7f,10.7f);
        float z=limit(p->z+(cy*f-sy*s)*step,-21,38);
        for(int i=0;i<y->count;i++){
            if(i==14)i=y->bridge;
            Piece *b=&y->body[i];
            if(b->state!=Y_FIXED || b->p.y-b->r.y>p->y || b->p.y+b->r.y<p->y-1.71f)continue;
            float rx=b->r.x+.34f,rz=b->r.z+.34f;
            if(fabsf(b->p.z-p->z)<rz && fabsf(b->p.x-x)<rx)x=p->x;
            if(fabsf(b->p.x-x)<rx && fabsf(b->p.z-z)<rz)z=p->z;
        }
        p->x=x;p->z=z;
    }
    float range=trace(y);
    winch(y,dt,keys,pressed);
    if((keys&(Y_PULSE|Y_B)) && y->cool<=0 && y->held<0 && y->hook<0)pulse(y,range);
    if(y->job==Y_FOUNDRY)swing(y,dt);
    else{
        if(y->body[y->bridge].state!=Y_FIXED || y->body[y->bridge+1].state!=Y_FIXED)y->lean+=dt;
        rail(y);
        if(y->express && !y->trainDown && (int)(y->time*2)!=(int)((y->time-dt)*2))
            cue(y,Y_RAIL,y->body[y->tram].p.x,4);
    }
    for(int i=0;i<Y_BUILDINGS;i++)structure(y,&y->building[i],dt);
    for(int i=0;i<y->count;i++)if(y->body[i].state==Y_LOOSE)integrate(y,&y->body[i],dt);
    for(int i=0;i<Y_CHIPS;i++){
        Chip *c=&y->chips[i];
        if(c->life<=0)continue;
        advance(&c->p,c->v,dt);c->v.y-=22*dt;c->life-=dt;
        if(c->p.y<0){c->p.y=0;c->v.y*=-.4f;}
    }
    int complete=y->job==Y_FOUNDRY?y->rung==3:y->trainDown && (y->express?y->delivered:y->towerDown);
    if(complete && !y->done){y->done=1;center(y,Y_WIN);}
}

void yard_enter(Yard *y,YardPad pad){
    reset(y,0);y->board=1;y->previous=y->blocked=pad.keys;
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
        if(pressed&(Y_DOWN|Y_UP))y->cursor=(y->cursor+(pressed&Y_DOWN?1:Y_JOBS-1))%Y_JOBS;
        if(pressed&Y_B)y->active=0;
        else if(pressed&(Y_A|Y_START|Y_Y|Y_X)){
            if((pressed&Y_X) || y->cursor!=y->job)reset(y,y->cursor);
            /* Releasing while paused drops the piece safely on resume. */
            if(!(pad.keys&Y_X)){
                if(y->held>=0)detach(y,&y->body[y->held],(Vec){0});
                y->held=y->hook=-1;
            }
            y->previous=y->blocked=pad.keys;y->board=0;
        }
        return;
    }
    if(pressed&(Y_START|Y_Y)){
        y->board=1;y->cursor=y->job;y->pressed=0;
        return;
    }
    pad.keys&=~y->blocked;
    y->pressed|=pressed;
    for(unsigned i=0;i<steps;i++){tick(y,pad,y->pressed);y->pressed=0;}
}
