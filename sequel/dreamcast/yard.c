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
static float city_run(const Facade *g){return fminf(5.6f,(g->depth?g->depth:7)-3.2f);}
static Vec city_axis(const Facade *g,Vec p){
    if(g->side){float u=p.x;p.x=-g->side*p.z;p.z=u;}return p;
}
static Vec city_point(const Facade *g,float t,float lateral){
    float u=(g->width/2-(g->width-1)*.5f)*3;
    Vec p={u+lateral,0,g->front*(.5f-t)*city_run(g)};p=city_axis(g,p);
    p.x+=g->x;p.z+=g->z;return p;
}
static float city_along(const Facade *g,Vec p){
    return .5f+(g->side?g->side*g->front*(p.x-g->x):-g->front*(p.z-g->z))/city_run(g);
}
static float city_across(const Facade *g,Vec p){
    float u=(g->width/2-(g->width-1)*.5f)*3;
    return (g->side?p.z-g->z:p.x-g->x)-u;
}
int yard_member(const Facade *g,const Piece *b,int index,int slot,YardMember *m){
    if((unsigned)slot>=Y_MEMBER_COUNT || (b->broken&(1u<<slot)))return 0;
    YardPlan plan=yard_plan(g->plan);
    int row=(index-g->first)/g->width,col=(index-g->first)%g->width;
    int top=index+g->width>=g->end,core=col==g->width/2;
    float D=g->depth?g->depth:7,half=D*.5f,side=(slot&1)?-1.f:1.f;
    int office=plan.kind==YP_OFFICE,industrial=plan.kind==YP_INDUSTRIAL;
    float sill=office?.33f:industrial?.92f:.72f;
    float window=office?2.08f:plan.kind==YP_RETAIL&&!row?1.98f:1.35f;
    float width=office?2.53f:plan.kind==YP_RETAIL?2.38f:1.95f;
    Vec p={0},r={0};unsigned color=plan.wall;int material=YM_BRICK;
    if(slot==0 || (slot>=16 && slot<=18)){
        float run=city_run(g),landing=(D-run)*.5f,strip=(3-1.84f)*.5f;
        p.y=1.36f;color=0xb7b3aa;material=YM_CONCRETE;
        if(core&&!top){
            if(slot==0 || slot==16){p.z=(slot==0?-1:1)*(D-landing)*.5f;r=(Vec){1.495f,.14f,landing*.5f};}
            else {p.x=(slot==17?-1:1)*(3-strip)*.5f;r=(Vec){strip*.5f,.14f,run*.5f};}
        }else{
            if(slot==17||slot==18)return 0;
            p.z=(slot==0?-1:1)*D*.25f;r=(Vec){1.495f,.14f,D*.25f};
        }
    }else if(slot>=19 && slot<=22){
        if(!core||top)return 0;
        float t=(slot-19+.5f)*.25f;
        p=(Vec){0,3*t-1.5f,g->front*(.5f-t)*city_run(g)};
        r=(Vec){.92f,.375f,city_run(g)*.125f};color=0xc1b6a6;material=YM_CONCRETE;
    }else if(slot==23){
        if(row)return 0;
        p.y=-1.4f;r=(Vec){1.495f,.09f,half};color=0x99958b;material=YM_CONCRETE;
    }else if(slot<=4){
        p.x=(slot&1)?-1.27f:1.27f;p.z=(slot<3?-1.f:1.f)*(half-.24f);
        r=(Vec){.17f,1.325f,.18f};color=plan.trim;material=b->material==YM_STEEL?YM_STEEL:YM_CONCRETE;
    }else if(slot<=6){
        p.y=1.13f;p.z=side*(half-.24f);r=(Vec){1.495f,.125f,.175f};color=plan.trim;material=YM_STEEL;
    }else if(slot<=10){
        if(!row && col==g->width/2 && side==g->front)return 0;
        p.z=side*(half-.05f);
        if(slot<=8){p.y=-1.38f+sill*.5f;r=(Vec){1.33f,sill*.5f,.09f};}
        else if(industrial && !row && side==g->front){p.y=.09f;r=(Vec){1.235f,1.17f,.06f};color=0x7c8588;material=YM_STEEL;}
        else{p.y=-1.38f+sill+window*.5f;r=(Vec){width*.5f,window*.5f,.03f};color=office?0x718e9c:0x8ba3ab;material=YM_GLASS;}
    }else if(slot<=12){p.y=1.12f;p.z=side*(half-.05f);r=(Vec){1.33f,.235f,.09f};}
    else if(slot<=14){
        if((slot==13&&col!=0)||(slot==14&&col!=g->width-1))return 0;
        p.x=slot==13?-1.46f:1.46f;r=(Vec){.09f,1.34f,half-.18f};
    }else{
        if(!top)return 0;
        p.y=1.61f;r=(Vec){1.49f,.11f,half};color=plan.roof;material=YM_CONCRETE;
    }
    p=city_axis(g,p);if(g->side){float h=r.x;r.x=r.z;r.z=h;}
    m->p=(Vec){b->p.x+p.x,b->p.y+p.y,b->p.z+p.z};m->r=r;m->color=color;m->material=material;return 1;
}
int yard_lot_at(const Yard *y,Vec p){
    for(int i=0;i<y->buildingCount;i++){
        const Facade *g=y->building+i;float d=(g->depth?g->depth:7)*.5f,w=g->width*1.5f;
        if(g->standing && fabsf(p.x-g->x)<(g->side?d:w) && fabsf(p.z-g->z)<(g->side?w:d))return i;
    }return -1;
}
int yard_room_at(const Yard *y,Vec p){
    int k=yard_lot_at(y,p);if(k<0)return -1;const Facade *g=y->building+k;
    int row=(int)floorf((p.y+.035f)/3),col=(int)floorf(((g->side?p.z-g->z:p.x-g->x)+g->width*1.5f)/3);
    if(row<0||row>=g->standing||col<0||col>=g->width)return -1;
    return g->first+row*g->width+col;
}
Vec yard_door(const Yard *y,int building,float offset){
    if((unsigned)building>=(unsigned)y->buildingCount)return (Vec){0};
    const Facade *g=y->building+building;
    return city_point(g,.5f-((g->depth?g->depth:7)*.5f+offset)/city_run(g),0);
}
Vec yard_visit_target(const Yard *y,int building,int stop){
    if((unsigned)building>=(unsigned)y->buildingCount)return (Vec){0};
    const Facade *g=y->building+building;
    Vec p=stop<=0?yard_door(y,building,1.5f):city_point(g,stop==1?0:1.16f,0);
    if(stop>=2)p.y=3;
    return p;
}
static int city_section(const Yard *y,int group,int row,float t){
    const Facade *g=y->building+group;
    if(row<0 || row>=g->standing-1 || t<0 || t>1)return 0;
    int i=g->first+row*g->width+g->width/2,slot=19+(int)fminf(3,floorf(t*4));
    return y->body[i].state==Y_FIXED && !(y->body[i].broken&(1u<<slot));
}
int yard_stair(const Yard *y,int building,int floor,int step,YardMember *m){
    if((unsigned)building>=(unsigned)y->buildingCount || (unsigned)step>=12)return 0;
    const Facade *g=y->building+building;float t=(step+.5f)/12;
    if(!city_section(y,building,floor,t))return 0;
    Vec p=city_point(g,t,0);p.y=floor*3+(step+.5f)*.25f;
    m->p=p;m->r=g->side?(Vec){city_run(g)/24,.125f,.92f}:(Vec){.92f,.125f,city_run(g)/24};
    m->color=0xc1b6a6;m->material=YM_CONCRETE;return 1;
}
float yard_floor_below(const Yard *y,Vec p,Vec r,float bottom,int *support){
    float height=0;int id=0;
    for(int k=0;k<y->buildingCount;k++){
        const Facade *g=y->building+k;float hx=g->side?g->depth*.5f:g->width*1.5f,hz=g->side?g->width*1.5f:g->depth*.5f;
        if(!g->standing || fabsf(p.x-g->x)>hx+r.x || fabsf(p.z-g->z)>hz+r.z)continue;
        int top=(int)floorf((bottom+.035f)/3)-1;if(top>=g->standing)top=g->standing-1;
        for(int row=top;row>=0 && (row+1)*3>height;row--){
            for(int i=g->first+row*g->width;i<g->first+(row+1)*g->width;i++){
                if(y->body[i].state!=Y_FIXED)continue;
                for(int a=0;a<4;a++){
                    int slot=a?15+a:0;YardMember m;
                    if(!yard_member(g,y->body+i,i,slot,&m))continue;
                    float h=m.p.y+m.r.y;
                    if(h<=bottom+.035f && h>height && fabsf(p.x-m.p.x)<=m.r.x+r.x && fabsf(p.z-m.p.z)<=m.r.z+r.z){height=h;id=i*Y_MEMBER_COUNT+slot+1;}
                }
            }
        }
    }
    if(support)*support=id;
    return height;
}
float yard_walk_height(const Yard *y,Vec foot){
    int k=yard_lot_at(y,foot);if(k<0)return 0;
    const Facade *g=y->building+k;float t=city_along(g,foot);
    if(t>=0 && t<=1 && fabsf(city_across(g,foot))<=.92f){
        int row=(int)floorf((foot.y+.28f)/3-t);
        if(city_section(y,k,row,t))return 3*(row+t);
    }
    return yard_floor_below(y,foot,(Vec){0},foot.y+.23f,NULL);
}
static int city_overlap(Vec from,Vec next,float radius,Vec p,Vec r){
    if(p.y+r.y<=next.y+.11f || p.y-r.y>=next.y+1.94f)return 0;
    float dx=fabsf(next.x-p.x),dz=fabsf(next.z-p.z),rx=r.x+radius,rz=r.z+radius;
    if(dx>=rx||dz>=rz)return 0;
    float ox=fabsf(from.x-p.x),oz=fabsf(from.z-p.z);
    return !(ox<rx && oz<rz && (dx>ox+.00001f||dz>oz+.00001f));
}
int yard_walk_blocked(const Yard *y,Vec from,Vec next,float radius,int props){
    int k=yard_lot_at(y,next);
    if(k>=0){
        const Facade *g=y->building+k;float t=city_along(g,next),across=city_across(g,next);
        int low=(int)floorf((next.y-.3f)/3),high=(int)floorf((next.y+1.94f)/3);if(low<0)low=0;if(high>=g->standing)high=g->standing-1;
        for(int row=low;row<=high;row++){
            if(t>0 && t<1){
                if(row>0 && fabsf(fabsf(across)-.96f)<radius+.03f){
                    const Piece *below=y->body+g->first+(row-1)*g->width+g->width/2;
                    int strip=across<0?17:18;if(below->state==Y_FIXED && !(below->broken&(1u<<strip)))return 1;
                }
                if(fabsf(across)<.92f+radius && city_section(y,k,row,t)){
                    float rise=3*(row+t)-next.y;
                    if(rise>-.95f && rise<2.16f && (fabsf(across)>.92f-radius||rise>.28f))return 1;
                }
            }
            for(int i=g->first+row*g->width;i<g->first+(row+1)*g->width;i++){
                if(y->body[i].state!=Y_FIXED)continue;
                for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                    if(slot>=19)continue;
                    YardMember m;
                    if(!yard_member(g,y->body+i,i,slot,&m))continue;
                    int floor=slot==0||(slot>=16&&slot<=18);
                    if(floor && m.p.y+m.r.y<=next.y+.28f)continue;
                    if(city_overlap(from,next,floor?0:radius,m.p,m.r))return 1;
                }
                YardFurnishing f[Y_FURNITURE_SLOTS];int n=yard_furnishings(y,i,f);
                for(int a=0;a<n;a++)if(f[a].state==Y_FIXED && city_overlap(from,next,radius,f[a].p,yard_furniture_bounds(f+a)))return 1;
            }
        }
    }
    /* Loose parts retain collision outside the room that owns their identity. */
    if(props){
        for(int i=0;i<y->furnitureActive;i++){
            const YardFurnitureMotion *m=y->furnitureMotion+i;if(m->owner==UINT16_MAX)continue;
            YardFurnishing f;if(yard_furniture_at(y,m->owner,m->slot,&f)&&f.state!=Y_HELD&&f.state!=Y_SPENT&&city_overlap(from,next,radius,f.p,yard_furniture_bounds(&f)))return 1;
        }
        for(unsigned i=0;i<y->furnitureChangedCount;i++){
            unsigned id=y->furnitureChanged[i];int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
            const YardFurnitureState *state=&y->furnishings[bay][slot];
            if(state->state!=Y_REST||fabsf(state->x/64.f-next.x)>3||fabsf(state->z/64.f-next.z)>3)continue;
            YardFurnishing f;if(yard_furniture_at(y,bay,slot,&f)&&city_overlap(from,next,radius,f.p,yard_furniture_bounds(&f)))return 1;
        }
        for(int i=y->bridge;i<y->homeCount;i++){
            const Piece *b=y->body+i;if(b->state!=Y_SPENT&&b->state!=Y_HELD&&city_overlap(from,next,radius,b->p,b->r))return 1;
        }
    }
    return 0;
}
static float city_ceiling(const Yard *y,Vec p,float eye){
    int k=yard_lot_at(y,p);float top=1000;if(k<0)return top;
    const Facade *g=y->building+k;
    for(int i=g->first;i<g->end;i++)if(y->body[i].state==Y_FIXED)for(int s=0;s<Y_MEMBER_COUNT;s++){
        if(s>=19)continue;
        YardMember m;if(!yard_member(g,y->body+i,i,s,&m))continue;
        float bottom=m.p.y-m.r.y-.09f;
        if(bottom>=eye-.001f&&bottom<top&&fabsf(p.x-m.p.x)<=m.r.x&&fabsf(p.z-m.p.z)<=m.r.z)top=bottom;
    }return top;
}

static void build(Yard *y,int id,float x,float z,int floors){
    int arcade=y->job==Y_ARCADE && id<2;
    int side=id && !arcade?(x<0?-1:1):0,width=arcade?3:side?5:7;
    static const unsigned char plans[Y_HOME_BUILDINGS]={YP_CIVIC,YP_SHOP,YP_APARTMENTS,YP_OFFICES,YP_SHOP,YP_OFFICES,YP_LODGING,YP_WORKSHOP,YP_CIVIC,YP_OFFICES,YP_SHOP,YP_SHOP,YP_CIVIC,YP_OFFICES,YP_SHOP};
    Facade *g=&y->building[id];
    *g=(Facade){.x=x,.z=z,.first=y->count,.width=width,.standing=floors,.side=side,
        .plan=arcade||(!id&&y->express)?YP_OFFICES:plans[id],
        .front=side?1:-1,.depth=7};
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
    yard_furniture_reserve(y,count);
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
    b->broken=(1u<<Y_MEMBER_COUNT)-1;
    yard_furniture_support_changed(y,(int)(b-y->body));
}
static void detach(Yard *y,Piece *b,Vec v){
    if(b->kind==Y_SLAB){tip(y,b,fabsf(v.z),b->p.y);return;}
    if(b->group>=0 && (b->state==Y_FIXED||b->state==Y_FALL)){yard_furniture_release(y,(int)(b-y->body),v);yard_furniture_support_changed(y,(int)(b-y->body));}
    yp_react(y,b->p,b->group>=0||b->kind==Y_RAIL_SUPPORT||b->kind==Y_RAIL_SPAN?YP_EVENT_STRUCTURE:YP_EVENT_IMPACT,fminf(3,(fabsf(v.x)+fabsf(v.y)+fabsf(v.z))/12));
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
/* Compact modified-room journal. No town is evicted: exhausting the fixed
   reservation stops a transition before identities can be overwritten. */
typedef struct { uint16_t facades,bays; } TownHeader;
typedef struct { uint16_t index,parts; Piece body; } TownBay;
static unsigned changed_parts(const Yard *y,int bay){
    unsigned n=0;for(int s=0;s<Y_FURNITURE_SLOTS;s++)if(y->furnishings[bay][s].state!=Y_FIXED||y->furnishings[bay][s].damage)n++;return n;
}
static int changed_bay(const Piece *b){
    if(b->state!=Y_FIXED||b->strain||b->broken)return 1;
    for(int i=0;i<Y_MEMBER_COUNT;i++)if(b->memberDamage[i])return 1;
    return 0;
}
static int save_town(Yard *y){
    if(y->count==y->homeCount)return 1;
    yard_furniture_park(y,y->homeCount);
    unsigned n=0,bytes=sizeof(TownHeader)+(y->buildingCount-Y_HOME_BUILDINGS)*sizeof(Facade);
    for(int i=y->homeCount;i<y->count;i++){
        unsigned parts=changed_parts(y,i);if(parts||changed_bay(y->body+i)){n++;bytes+=sizeof(TownBay)+parts*(1+sizeof(YardFurnitureState));}
    }
    if(!n)return 1;
    int old=-1;for(unsigned i=0;i<y->townRecords;i++)if(y->townRecord[i].x==y->townX&&y->townRecord[i].z==y->townZ){old=(int)i;break;}
    unsigned previous=old>=0?y->townRecord[old].length:0;
    if(bytes>Y_TOWN_BYTES-y->townBytes+previous || (old<0&&y->townRecords==Y_TOWN_CACHE))return 0;
    if(old>=0){
        YardTownRecord record=y->townRecord[old];
        memmove(y->townJournal+record.offset,y->townJournal+record.offset+record.length,y->townBytes-record.offset-record.length);
        for(unsigned i=0;i<y->townRecords;i++)if(y->townRecord[i].offset>record.offset)y->townRecord[i].offset-=record.length;
        y->townBytes-=record.length;
    }else old=(int)y->townRecords++;
    y->townRecord[old]=(YardTownRecord){y->townX,y->townZ,y->townBytes,bytes};
    unsigned char *out=y->townJournal+y->townBytes;
    TownHeader h={(uint16_t)(y->buildingCount-Y_HOME_BUILDINGS),(uint16_t)n};memcpy(out,&h,sizeof h);out+=sizeof h;
    memcpy(out,y->building+Y_HOME_BUILDINGS,h.facades*sizeof(Facade));out+=h.facades*sizeof(Facade);
    for(int i=y->homeCount;i<y->count;i++){
        unsigned count=changed_parts(y,i);if(!count&&!changed_bay(y->body+i))continue;
        TownBay b={.index=(uint16_t)(i-y->homeCount),.parts=(uint16_t)count,.body=y->body[i]};memcpy(out,&b,sizeof b);out+=sizeof b;
        for(int s=0;s<Y_FURNITURE_SLOTS;s++)if(y->furnishings[i][s].state!=Y_FIXED||y->furnishings[i][s].damage){
            *out++=(unsigned char)s;memcpy(out,&y->furnishings[i][s],sizeof(YardFurnitureState));out+=sizeof(YardFurnitureState);
        }
    }
    y->townBytes+=bytes;return 1;
}
static void load_town(Yard *y){
    for(unsigned k=0;k<y->townRecords;k++){
        const YardTownRecord *r=y->townRecord+k;if(r->x!=y->townX||r->z!=y->townZ)continue;
        const unsigned char *in=y->townJournal+r->offset;TownHeader h;memcpy(&h,in,sizeof h);in+=sizeof h;
        memcpy(y->building+Y_HOME_BUILDINGS,in,h.facades*sizeof(Facade));in+=h.facades*sizeof(Facade);
        for(unsigned j=0;j<h.bays;j++){
            TownBay b;memcpy(&b,in,sizeof b);in+=sizeof b;int bay=y->homeCount+b.index;y->body[bay]=b.body;
            for(unsigned p=0;p<b.parts;p++){
                int slot=*in++;memcpy(&y->furnishings[bay][slot],in,sizeof(YardFurnitureState));in+=sizeof(YardFurnitureState);
                y->furnitureChanged[y->furnitureChangedCount++]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
            }
        }return;
    }
}
static void country_stream(Yard *y){
    int cx=yard_cell(y->eye.x),cz=yard_cell(y->eye.z-4);
    if(cx==y->cellX && cz==y->cellZ){y->streamAnchor=y->eye;return;}
    int nx=((cx>=0?cx+1:cx-1)/3)*3,nz=((cz>=0?cz+1:cz-1)/3)*3;
    if(nx==y->townX && nz==y->townZ){y->cellX=cx;y->cellZ=cz;y->streamAnchor=y->eye;return;}
    if(y->held>=y->homeCount){
        if(y->heldPart>=0)yard_furniture_throw(y,y->held,y->heldPart,(Vec){0});
        else detach(y,&y->body[y->held],(Vec){0});
        y->held=y->heldPart=-1;
    }
    if(!save_town(y)){
        y->persistenceFull=1;y->eye=y->streamAnchor;y->velocity=(Vec){0};y->flying=0;y->vy=0;
        /* Rebuild the changed-identity index after an unsuccessful park. */
        for(int i=y->homeCount;i<y->count;i++)for(int s=0;s<Y_FURNITURE_SLOTS;s++)if(y->furnishings[i][s].state!=Y_FIXED||y->furnishings[i][s].damage)
            y->furnitureChanged[y->furnitureChangedCount++]=(uint16_t)(i*Y_FURNITURE_SLOTS+s);
        return;
    }
    y->persistenceFull=0;y->cellX=cx;y->cellZ=cz;
    if(y->hook>=y->homeCount)y->hook=y->hookPart=-1;
    if(y->target>=y->homeCount)y->target=y->targetPart=y->targetMember=-1;
    /* Sleeping home-owned pieces on a departing remote floor must wake. */
    for(unsigned i=0;i<y->furnitureChangedCount;i++){
        unsigned id=y->furnitureChanged[i];int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        YardFurnitureState *s=&y->furnishings[bay][slot];
        if(s->state==Y_REST&&s->support&&(s->support-1)/Y_MEMBER_COUNT>=y->homeCount)yard_furniture_throw(y,bay,slot,(Vec){0});
    }
    memset(y->furnishings+y->homeCount,0,(Y_BODIES-y->homeCount)*sizeof y->furnishings[0]);
    memset(y->furnitureDirty+y->homeCount,0,Y_BODIES-y->homeCount);
    y->count=y->homeCount;y->buildingCount=Y_HOME_BUILDINGS;y->townX=nx;y->townZ=nz;
    if(nx||nz){YardLot lots[Y_REMOTE_BUILDINGS];int n=yard_lots(nx,nz,lots);for(int i=0;i<n;i++)build_remote(y,lots+i);load_town(y);}
    y->streamAnchor=y->eye;yp_sync_zone(y);
}

static void country_bounds(Vec from,float *x,float *z){
    (void)from;*x=limit(*x,-24576,24576);*z=limit(*z,-24576,24576);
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
static void build_approaches(Yard *y){
    y->railFirst=y->count;
    if(y->job!=Y_ARCADE)for(int side=-1;side<=1;side+=2){
        int caps[4],spans[7];
        for(int i=0;i<4;i++){
            float x=side*(9+12*i);
            int previous=add(y,Y_RAIL_SUPPORT,(Vec){x,.38f,4},(Vec){.95f,.38f,1.95f},0x473851);
            for(int k=0;k<3;k++){
                int n=add(y,Y_RAIL_SUPPORT,(Vec){x,.76f+(k+.5f)*1.4f,4},(Vec){.65f,.7f,1.7f},0x763c50);
                y->body[n].railSupport[0]=previous+1;previous=n;
            }
            caps[i]=add(y,Y_RAIL_SUPPORT,(Vec){x,4.98f,4},(Vec){1.3f,.39f,1.9f},0xa6584f);
            y->body[caps[i]].railSupport[0]=previous+1;
        }
        for(int i=0;i<7;i++){
            spans[i]=add(y,Y_RAIL_SPAN,(Vec){side*(9+6*i),5.65f,4},(Vec){3,.35f,1.95f},0xbdc8dc);
            Piece *b=y->body+spans[i];b->offset=b->p.x;b->railSupport[0]=caps[i/2]+1;
            if(i&1)b->railSupport[1]=caps[i/2+1]+1;
        }
        if(y->job==Y_NIGHT)for(int i=0;i<3;i++){
            int car=add(y,Y_PARKED_TRAM,(Vec){side*(11.6f+10.3f*i),7.65f,4},(Vec){4.9f,1.325f,1.425f},0x9e7e8a),n=0;
            for(int j=0;j<7;j++)if(fabsf(y->body[car].p.x-y->body[spans[j]].p.x)<7.9f && n<3)y->body[car].railSupport[n++]=spans[j]+1;
        }
    }
    y->railEnd=y->count;
}
static void step_approaches(Yard *y){
    /* Supports precede spans and cars: the load path can fail completely
       on one fixed tick, independent of the renderer's visible budget. */
    for(int i=y->railFirst;i<y->railEnd;i++){
        Piece *b=y->body+i;if(b->state!=Y_FIXED)continue;
        for(int k=0;k<3;k++)if(b->railSupport[k] && y->body[b->railSupport[k]-1].state!=Y_FIXED){
            const Piece *s=y->body+b->railSupport[k]-1;detach(y,b,(Vec){s->v.x*.24f,-1,s->v.z*.24f});break;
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
        else if(moving && fabsf(car->p.x)>=5.7f){
            for(int k=y->railFirst;k<y->railEnd;k++){
                const Piece *span=y->body+k;
                if(span->kind==Y_RAIL_SPAN && fabsf(span->offset-car->p.x)<=span->r.x+.001f && span->state!=Y_FIXED){
                    detach(y,car,(Vec){speed,-1,-2.5f});break;
                }
            }
        }else if(!moving){
            car->roll=deck->roll;
            car->p.x=deck->p.x-2*sinf(car->roll);
            car->p.y=deck->p.y+2*cosf(car->roll);
        }
    }
}
static void reset(Yard *y,int job){
    int earned=y->cleared,tools=earned && y->tools;
    unsigned settings=y->settings;int story=y->story;YPeopleSettings prefs=y->people.prefs;
    memset(y,0,sizeof *y);y->settings=settings;y->story=story;y->people.prefs=prefs;yp_defaults(y);
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++)y->furnitureMotion[i].owner=UINT16_MAX;
    y->targetPart=y->targetMember=y->heldPart=y->hookPart=y->interior=-1;
    y->cleared=earned;y->unlocked=!!earned;y->tools=tools;y->stamina=100;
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
    static const int outer[Y_HOME_BUILDINGS-7][3]={{-33,-25,3},{-33,-9,6},{-33,15,4},{-33,32,3},{33,-25,3},{33,-9,4},{33,15,7},{33,32,3}};
    for(int i=0;i<Y_HOME_BUILDINGS-7;i++)build(y,i+7,outer[i][0],outer[i][1],outer[i][2]);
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
    build_approaches(y);
    for(int s=-1;s<=1;s+=2)for(int j=0;j<3;j++)for(int i=0;i<3;i++)
        add(y,Y_CRATE,(Vec){s*(8.3f+i*.97f),.5f,j==0?-8:j==1?8:21},
            (Vec){.475f,.5f,.48f},i==1?0x50ac9d:0xe08338);
    y->homeCount=y->count;y->buildingCount=Y_HOME_BUILDINGS;y->streamAnchor=y->eye;yp_begin(y);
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
    y->target=y->targetPart=y->targetMember=-1;
    for(int i=0;i<y->count;i++){
        Piece *b=&y->body[i];
        float lo=0,hi=best;
        if((b->kind==Y_SLAB && b->state!=Y_FIXED) || (b->kind==Y_ROOM && b->broken && b->state!=Y_FIXED && b->state!=Y_FALL))continue;
        if(i!=y->held && b->group>=0 && b->state==Y_FIXED){
            Facade *g=&y->building[b->group];
            if(!slab(b->p.z-p.z,b->r.z,iz,&lo,&hi) || !slab(b->p.x-p.x,b->r.x,ix,&lo,&hi) ||
               !slab(b->p.y-p.y,b->r.y+.25f,iy,&lo,&hi))continue;
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                YardMember m;
                if(!yard_member(g,b,i,slot,&m))continue;
                lo=0;hi=best;
                if(slab(m.p.z-p.z,m.r.z,iz,&lo,&hi) && slab(m.p.x-p.x,m.r.x,ix,&lo,&hi) &&
                   slab(m.p.y-p.y,m.r.y,iy,&lo,&hi) && hi>0 && lo<best){y->target=i;y->targetMember=slot;best=lo;}
            }
            continue;
        }
        if(i!=y->held && slab(b->p.z-p.z,b->r.z,iz,&lo,&hi) &&
           slab(b->p.x-p.x,b->r.x,ix,&lo,&hi) && slab(b->p.y-p.y,b->r.y,iy,&lo,&hi)
           && hi>0 && lo<best){y->target=i;y->targetMember=-1;best=lo;}
    }
    best=yard_furniture_trace(y,p,v,best,&y->target,&y->targetPart);
    if(y->targetPart>=0)y->targetMember=-1;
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
    b->broken|=1u<<slot;
    yard_furniture_support_changed(y,(int)(b-y->body));
    yp_react(y,m->p,YP_EVENT_STRUCTURE,load);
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
    Vec hit=y->eye;advance(&hit,y->aim,y->target<0?4:distance);
    yp_hit(y,hit,3.9f,18,y->aim);
    if(y->target<0)return;
    if(y->targetPart>=0){
        yard_furniture_damage(y,y->target,y->targetPart,.56f,(Vec){y->aim.x*7,2+y->aim.y*7,y->aim.z*7});burst(y,hit,0xffb153);return;
    }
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
        y->hookPart=y->hook==y->target?y->targetPart:-1;
        if(y->job==Y_FOUNDRY){
            if(!y->done && y->body[y->weight].state!=Y_FIXED){y->hook=y->weight;y->hookPart=-1;}
            else if(y->hook>=0 && y->body[y->hook].kind==Y_BELL)y->hook=-1;
        }
        if(y->hook>=0 && y->body[y->hook].kind==Y_SLAB)y->hook=-1;
        if(y->hook>=0)center(y,Y_PULL);
        y->pull=0;
    }
    if(!(keys&Y_X)){
        if(y->held>=0){
            Piece *b=y->body+y->held;Vec v={0,((y->express&&y->held==y->tram)||b->kind==Y_WEIGHT)?8:4,0};advance(&v,y->aim,34);
            if(y->heldPart>=0)yard_furniture_throw(y,y->held,y->heldPart,v);else{detach(y,b,v);b->thrown=1;}
            center(y,Y_THROW);
        }
        y->hook=y->held=y->heldPart=y->hookPart=-1;return;
    }
    if(y->hook>=0){
        Piece *b=y->body+y->hook;int state=y->hookPart>=0?y->furnishings[y->hook][y->hookPart].state:b->state;
        y->pull+=dt;
        if(y->pull>=(state==Y_FIXED?.34f:.06f)){
            y->held=y->hook;y->heldPart=y->hookPart;y->hook=y->hookPart=-1;
            if(y->heldPart>=0)yard_furniture_hold(y,y->held,y->heldPart);else{detach(y,b,(Vec){0});b->state=Y_HELD;}
            center(y,Y_CATCH);
        }
    }
    if(y->held>=0){
        Vec grip=y->eye;
        if(y->heldPart>=0){
            YardFurnishing f;yard_furniture_at(y,y->held,y->heldPart,&f);
            YardFurnitureState *state=&y->furnishings[y->held][y->heldPart];
            if(state->state!=Y_HELD){y->held=y->heldPart=-1;return;}
            YardFurnitureMotion *m=y->furnitureMotion+state->support-1;
            advance(&grip,y->aim,2.8f+fmaxf(f.r.x,f.r.z));grip.y=fmaxf(f.r.y+.1f,grip.y-.4f);
            advance(&m->p,(Vec){grip.x-m->p.x,grip.y-m->p.y,grip.z-m->p.z},fminf(1,12*dt));m->roll*=.85f;m->tilt*=.85f;
        }else{
            Piece *b=y->body+y->held;advance(&grip,y->aim,4+fmaxf(b->r.x,b->r.z));
            grip.y=limit(grip.y-(b->kind==Y_WEIGHT?1.68f:1.35f),.25f+b->r.y,40);
            advance(&b->p,(Vec){grip.x-b->p.x,grip.y-b->p.y,grip.z-b->p.z},9*dt);b->roll*=.85f;b->tilt*=.85f;
        }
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
            for(int i=first;i<g->end;i++)if(y->body[i].state==Y_FIXED){
                yard_furniture_release(y,i,(Vec){0});yard_furniture_support_changed(y,i);y->body[i].state=Y_FALL;
            }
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
           fabsf(o->p.x-b->p.x)<o->r.x+b->r.x && fabsf(o->p.y-b->p.y)<o->r.y+b->r.y){
            if(o->kind!=Y_ROOM)return o;
            for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
                YardMember m;if(!yard_member(y->building+o->group,o,i,slot,&m))continue;
                if(fabsf(m.p.x-b->p.x)<m.r.x+b->r.x && fabsf(m.p.y-b->p.y)<m.r.y+b->r.y && fabsf(m.p.z-b->p.z)<m.r.z+b->r.z)return o;
            }
        }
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
    static const float mass[]={3,4,12,18,6,5,1,1,6,1,4,12,18};
    if(b->kind==Y_ROOM)return profile[b->material].mass;
    if(y->express && b->kind==Y_TRAM)return 36;
    return mass[b->kind];
}
/* Latest face entered this tick. Compare penetration / speed by cross
   multiplication so glancing and receding hits need no SH-4 divides. */
static void wall_hit(Yard *y,Piece *b,Piece *wall,float dt){
    float best=dt+.000001f,den=1,speed=0,depthBest=0;Vec normal={0};int selected=-1;
    YardMember surface={0};int index=(int)(wall-y->body);const Facade *g=y->building+wall->group;
    for(int slot=0;slot<Y_MEMBER_COUNT;slot++){
        YardMember m;if(!yard_member(g,wall,index,slot,&m))continue;
        float d[]={m.p.x-b->p.x,m.p.y-b->p.y,m.p.z-b->p.z};
        float r[]={m.r.x+b->r.x,m.r.y+b->r.y,m.r.z+b->r.z};
        float v[]={b->v.x,b->v.y,b->v.z};
        if(fabsf(d[0])>=r[0]||fabsf(d[1])>=r[1]||fabsf(d[2])>=r[2])continue;
        for(int k=0;k<3;k++){
            float before=d[k]+v[k]*dt,closing=fabsf(v[k]);if(before*v[k]<=0||closing<.001f)continue;
            float sign=before<0?-1:1,depth=r[k]-d[k]*sign;
            if(depth>=0 && depth*den<=best*closing){
                selected=slot;surface=m;best=depth;depthBest=depth;den=speed=closing;
                normal=(Vec){0};if(!k)normal.x=sign;else if(k==1)normal.y=sign;else normal.z=sign;
            }
        }
    }
    if(selected<0)return;
    float m=piece_mass(y,b),load=m*speed*speed*(1.f/600);
    /* The bay's aggregate load path still drives the original objectives;
       collision normals and local breakage come from the contacted member. */
    if(selected>=1&&selected<=4 && load>=.015f && !chipped(y,wall,load)){
        float mw=profile[wall->material].mass,k=1.1f*speed/(m+mw);Vec transfer={0};advance(&transfer,normal,k*m);
        detach(y,wall,transfer);wall->thrown=b->thrown;advance(&b->v,normal,-k*mw);return;
    }
    if(load>=.015f && damage_member(y,wall,selected,&surface,load,b->v)){
        b->v.x*=.94f;b->v.y*=.94f;b->v.z*=.94f;return;
    }
    advance(&b->p,normal,-depthBest);
    advance(&b->v,normal,-speed*(1+profile[surface.material].bounce));
    if(load>=.1f)cue(y,Y_IMPACT,b->p.x,b->p.z);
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
        if(a->state!=Y_LOOSE || a->age<=.065f || (a->kind==Y_ROOM&&a->broken))continue;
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
    if(b->kind!=Y_ROOM || !b->broken)yard_furniture_impact(y,b->p,b->r,&b->v,piece_mass(y,b),-1,-1);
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
    float edge=(express || b->kind==Y_FREIGHT || b->kind==Y_RAIL_SUPPORT || b->kind==Y_RAIL_SPAN || b->kind==Y_PARKED_TRAM)?64:52;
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
        if(b->kind==Y_ROOM && ((b->state==Y_REST && y->velocity.y>0) || (b->broken&&b->state!=Y_FIXED&&b->state!=Y_FALL)))continue;
        if(b->state==Y_LOOSE || (b->kind==Y_SLAB && b->state!=Y_FIXED) || fabsf(b->p.z-p.z)>b->r.z+r ||
           fabsf(b->p.x-p.x)>b->r.x+r || fabsf(b->p.y-p.y)>b->r.y+r)continue;
        if(b->group>=0 && b->state==Y_FIXED){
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
    yp_hit(y,p,radius,force,heading);
    Vec furnishingImpulse={heading.x*force,4,heading.z*force};
    yard_furniture_impact(y,p,(Vec){radius,radius,radius},&furnishingImpulse,8,-1,-1);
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
        if(y->vy<=0 && fabsf(y->eye.y-1.86f-yard_walk_height(y,(Vec){y->eye.x,y->eye.y-1.86f,y->eye.z}))<.04f){y->charging=1;y->charge=0;center(y,Y_PULL);}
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
    float ground=yard_floor_below(y,*p,(Vec){.15f,0,.15f},previous.y-1.86f,NULL);
    if(!hit && p->y>ground+1.86f)return;
    if(p->y<ground+1.86f)p->y=ground+1.86f;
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

static float fragment_floor(const void *world,Vec p,Vec r,float bottom,int *support){
    return yard_floor_below((const Yard *)world,p,r,bottom,support);
}
static int fragment_supported(const void *world,unsigned support){
    const Yard *y=world;if(!support)return 1;support--;
    unsigned bay=support/Y_MEMBER_COUNT,slot=support%Y_MEMBER_COUNT;
    return bay<(unsigned)y->count && y->body[bay].state==Y_FIXED && !(y->body[bay].broken&(1u<<slot));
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
        Vec foot={p->x,p->y-1.86f,p->z};float ground=yard_walk_height(y,foot);
        if(!y->charging && (pressed&Y_A) && y->vy<=0 && fabsf(foot.y-ground)<.04f){y->vy=8.5f;center(y,Y_HOP);}
        if(f || s || y->impact>0){
            float step=dt*(f && s?6.364f:9),recoil=y->impact>0?y->impact*dt*1.8f:0;
            Vec next=foot;next.x+=(sy*f+cy*s)*step-y->velocity.x*recoil;next.z+=(cy*f-sy*s)*step-y->velocity.z*recoil;
            country_bounds(*p,&next.x,&next.z);
            Vec axis=foot;axis.x=next.x;
            if(!yard_walk_blocked(y,foot,axis,.2f,1))foot.x=axis.x;
            axis=foot;axis.z=next.z;
            if(!yard_walk_blocked(y,foot,axis,.2f,1))foot.z=axis.z;
            p->x=foot.x;p->z=foot.z;
        }
        ground=yard_walk_height(y,foot);float ceiling=city_ceiling(y,foot,p->y);
        y->vy-=20*dt;p->y+=y->vy*dt;
        if(y->vy>0&&p->y>ceiling){p->y=ceiling;y->vy=0;}
        if(p->y<1.86f+ground){p->y=1.86f+ground;y->vy=0;}
    }
    country_stream(y);
    float rate=1/dt;
    sling_step(&y->pose,dt,(p->x-start.x)*rate,y->flying?y->velocity.y:y->vy,(p->z-start.z)*rate,
        sy,cy,gliding?6:20,p->y>1.86f,y->charging,y->flying,y->diving,
        y->flying?(y->flight==Y_VALVE):y->power==Y_VALVE?y->charge:0);
    float targetRange=trace(y);
    if(y->tools){
        float range=targetRange;
        winch(y,dt,keys,pressed);
        if((keys&(Y_PULSE|Y_B)) && y->cool<=0 && y->held<0 && y->hook<0)pulse(y,range);
    }else if(!y->flying && !y->charging && (keys&Y_B) && y->cool<=0){
        float range=targetRange;
        y->fist=y->cool=.28f;
        if(y->target>=0 && range<=3.4f){
            Vec punch=*p;advance(&punch,y->aim,range);
            if(y->targetPart>=0){yard_furniture_damage(y,y->target,y->targetPart,.56f,(Vec){y->aim.x*7,2+y->aim.y*7,y->aim.z*7});burst(y,punch,0xd3a875);center(y,Y_IMPACT);}
            else if(y->targetMember>=0 && y->body[y->target].group>=0){
                Piece *b=y->body+y->target;YardMember m;
                if(yard_member(y->building+b->group,b,y->target,y->targetMember,&m))damage_member(y,b,y->targetMember,&m,y->targetMember>=19?2:1,(Vec){y->aim.x*7,3,y->aim.z*7});
                yp_hit(y,punch,1.1f,8,y->aim);
            }else smash(y,punch,y->body+y->target,Y_BODY,1.5f,25);
        }else{Vec hit=*p;advance(&hit,y->aim,1.8f);hit.y-=.65f;if(!yp_hit(y,hit,1.5f,25,y->aim))center(y,Y_THROW);}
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
    step_approaches(y);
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
    yf_step_supported(&y->fragments,y->eye,dt,y,fragment_floor,fragment_supported);
    for(int i=0;i<y->fragments.count;i++)if(y->fragments.body[i].state==1){
        YFragment *f=y->fragments.body+i;yard_furniture_impact(y,f->p,f->r,&f->v,1/f->invMass,-1,-1);
    }
    yard_furniture_step(y,dt);
    yp_step(y,dt);
    y->interior=yard_room_at(y,(Vec){y->eye.x,y->eye.y-1.86f,y->eye.z});
    y->floor=y->interior<0?0:(int)fmaxf(0,floorf((y->eye.y-1.825f)/3));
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
                if(pressed&(Y_UP|Y_DOWN))y->option=(y->option+(pressed&Y_DOWN?1:9))%10;
                if(pressed&Y_A){
                    if(y->option<4)y->settings^=1u<<y->option;
                    else{static const unsigned char cap[]={4,4,3,3,5,4};int row=y->option-4;yp_configure(y,row,(yp_value(y,row)+1)%cap[row]);}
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
                if(y->held>=0){if(y->heldPart>=0)yard_furniture_throw(y,y->held,y->heldPart,(Vec){0});else detach(y,&y->body[y->held],(Vec){0});}
                y->held=y->hook=y->heldPart=y->hookPart=-1;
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
