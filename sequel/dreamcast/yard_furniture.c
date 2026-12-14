/* Finite component identities and shared native furnishing physics.
   Static recipe geometry is immutable; sleeping transforms use 16 bytes. */
#include "yard.h"
#include "yard_furniture.h"
#include <string.h>
#include <limits.h>

static float fc(float v,float a,float b){return v<a?a:v>b?b:v;}
static const YFurnitureRecipe *recipe(const Yard *y,int bay){
    if((unsigned)bay>=(unsigned)y->count || y->body[bay].group<0)return NULL;
    const Facade *g=y->building+y->body[bay].group;
    int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
    if(col<0||col>=7||row<0)return NULL;
    if(row>11)row=11;
    for(unsigned i=0;i<sizeof furnitureLayouts/sizeof *furnitureLayouts;i++){
        const YFurnitureLayout *l=furnitureLayouts+i;
        if(l->plan==g->plan && l->width==g->width && l->depth==(int)g->depth)
            return furnitureRecipes+l->recipe[(row*7+col)*2+(bay+g->width>=g->end)];
    }
    return NULL;
}
static const YFurniturePart *part(const Yard *y,int bay,int slot){
    const YFurnitureRecipe *r=recipe(y,bay);
    return r && (unsigned)slot<r->count?furnitureParts+furnitureIndices[r->first+slot]:NULL;
}
static Vec axis(const Facade *g,Vec p){
    p.z*=g->front;if(g->side){float x=p.x;p.x=-g->side*p.z;p.z=x;}return p;
}
static Vec rotated(Vec d,float roll,float tilt){
    float cr=cosf(roll),sr=sinf(roll),ct=cosf(tilt),st=sinf(tilt),u=sr*d.x+cr*d.y;
    return (Vec){cr*d.x-sr*d.y,u*ct-d.z*st,d.z*ct+u*st};
}
int yard_furniture_at(const Yard *y,int bay,int slot,YardFurnishing *f){
    const YFurniturePart *p=part(y,bay,slot);if(!p)return 0;
    const Piece *b=y->body+bay;const Facade *g=y->building+b->group;
    const YardFurnitureState *s=&y->furnishings[bay][slot];
    Vec d=axis(g,(Vec){p->p[0]/512.f,p->p[1]/512.f,p->p[2]/512.f});
    Vec r={p->r[0]/512.f,p->r[1]/512.f,p->r[2]/512.f};if(g->side){float a=r.x;r.x=r.z;r.z=a;}
    int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
    Vec anchor={g->x+(g->side?0:3*(col-(g->width-1)*.5f)),row*3+1.5f,g->z+(g->side?3*(col-(g->width-1)*.5f):0)};
    anchor.x+=d.x;anchor.y+=d.y;anchor.z+=d.z;
    *f=(YardFurnishing){.p=anchor,.r=r,.anchor=anchor,.color=p->color,.material=p->material,.owner=bay,.slot=slot,.state=s->state,.fixture=p->fixture};
    if(s->state==Y_FIXED){d=rotated(d,b->roll,b->tilt);f->p=(Vec){b->p.x+d.x,b->p.y+d.y,b->p.z+d.z};f->roll=b->roll;f->tilt=b->tilt;}
    else if((s->state==Y_LOOSE||s->state==Y_HELD) && s->support && s->support<=Y_FURNITURE_ACTIVE){
        const YardFurnitureMotion *m=y->furnitureMotion+s->support-1;
        f->p=m->p;f->roll=m->roll;f->tilt=m->tilt;
    }else{
        f->p=(Vec){s->x/64.f,s->y/64.f,s->z/64.f};f->roll=s->roll*(3.14159265f/128);f->tilt=s->tilt*(3.14159265f/128);
    }return 1;
}
int yard_furnishings(const Yard *y,int bay,YardFurnishing out[Y_FURNITURE_SLOTS]){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return 0;
    for(int i=0;i<r->count;i++)yard_furniture_at(y,bay,i,out+i);
    return r->count;
}
const char *yard_room_name(const Yard *y,int bay){const YFurnitureRecipe *r=recipe(y,bay);return r?furnitureRooms[r->name]:"Street";}
const char *yard_furniture_name(int fixture){return (unsigned)fixture<sizeof furnitureLabels/sizeof *furnitureLabels?furnitureLabels[fixture]:"Furnishing";}
int yard_furniture_remaining(const Yard *y,int bay){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return 0;uint64_t seen=0;
    for(int i=0;i<r->count;i++){const YFurniturePart *p=part(y,bay,i);if(y->furnishings[bay][i].state!=Y_SPENT && p->mount!=1)seen|=UINT64_C(1)<<p->assembly;}
    int n=0;while(seen){seen&=seen-1;n++;}return n;
}
Vec yard_furniture_bounds(const YardFurnishing *f){
    float cr=fabsf(cosf(f->roll)),sr=fabsf(sinf(f->roll)),ct=fabsf(cosf(f->tilt)),st=fabsf(sinf(f->tilt));
    float y=sr*f->r.x+cr*f->r.y;return (Vec){cr*f->r.x+sr*f->r.y,ct*y+st*f->r.z,st*y+ct*f->r.z};
}
static void changed(Yard *y,int bay,int slot){
    if(y->furnishings[bay][slot].state==Y_FIXED && !y->furnishings[bay][slot].damage)
        y->furnitureChanged[y->furnitureChangedCount++]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
    y->furnitureDirty[bay]=1;
}
static int8_t angle_byte(float a){
    a=fmodf(a+3.14159265f,6.28318531f);if(a<0)a+=6.28318531f;
    return (int8_t)fc(roundf((a-3.14159265f)*(128/3.14159265f)),-128,127);
}
static void store_pose(YardFurnitureState *s,Vec p,float roll,float tilt){
    s->x=(int32_t)lrintf(fc(p.x*64,-2147483000.f,2147483000.f));
    s->z=(int32_t)lrintf(fc(p.z*64,-2147483000.f,2147483000.f));
    s->y=(int16_t)lrintf(fc(p.y*64,-32768,32767));s->roll=angle_byte(roll);s->tilt=angle_byte(tilt);
}
static void forget_motion(Yard *y,YardFurnitureState *s){
    if((s->state==Y_LOOSE||s->state==Y_HELD)&&s->support && s->support<=Y_FURNITURE_ACTIVE)y->furnitureMotion[s->support-1].owner=UINT16_MAX;
    s->support=0;
}
static void settle(Yard *y,int index){
    YardFurnitureMotion *m=y->furnitureMotion+index;if(m->owner==UINT16_MAX)return;
    YardFurnishing f;if(!yard_furniture_at(y,m->owner,m->slot,&f))return;
    YardFurnitureState *s=&y->furnishings[m->owner][m->slot];Vec r=yard_furniture_bounds(&f);int support=0;
    float floor=yard_floor_below(y,m->p,r,m->p.y-r.y+.03f,&support);
    m->p.y=floor+r.y;store_pose(s,m->p,m->roll,m->tilt);s->state=Y_REST;s->support=(uint16_t)support;m->owner=UINT16_MAX;
}
void yard_furniture_reserve(Yard *y,int extra){
    int moving=extra;
    for(int i=0;i<y->fragments.count;i++)moving+=y->fragments.body[i].state==1;
    for(int i=0;i<y->furnitureActive;i++)moving+=y->furnitureMotion[i].owner!=UINT16_MAX;
    for(int n=0;moving>Y_FURNITURE_ACTIVE && n<y->furnitureActive;n++){
        int i=(y->furnitureCursor+n)%y->furnitureActive;YardFurnitureMotion *m=y->furnitureMotion+i;
        if(m->owner==UINT16_MAX || y->furnishings[m->owner][m->slot].state==Y_HELD)continue;
        settle(y,i);moving--;y->furnitureCursor=(i+1)%y->furnitureActive;
    }
}
static YardFurnitureMotion *motion(Yard *y,int bay,int slot){
    YardFurnitureState *s=&y->furnishings[bay][slot];
    if((s->state==Y_LOOSE||s->state==Y_HELD)&&s->support)return y->furnitureMotion+s->support-1;
    YardFurnishing f;if(!yard_furniture_at(y,bay,slot,&f)||s->state==Y_SPENT)return NULL;
    yard_furniture_reserve(y,1);
    int index=-1;
    for(int i=0;i<y->furnitureActive;i++)if(y->furnitureMotion[i].owner==UINT16_MAX){index=i;break;}
    if(index<0 && y->furnitureActive<Y_FURNITURE_ACTIVE)index=y->furnitureActive++;
    if(index<0){
        for(int i=0;i<Y_FURNITURE_ACTIVE;i++){
            int a=(y->furnitureCursor+i)%Y_FURNITURE_ACTIVE;YardFurnitureMotion *m=y->furnitureMotion+a;
            if(y->furnishings[m->owner][m->slot].state==Y_HELD)continue;
            settle(y,a);index=a;y->furnitureCursor=(a+1)%Y_FURNITURE_ACTIVE;break;
        }
    }
    if(index<0)return NULL;
    changed(y,bay,slot);
    YardFurnitureMotion *m=y->furnitureMotion+index;
    *m=(YardFurnitureMotion){.p=f.p,.roll=f.roll,.tilt=f.tilt,.owner=(uint16_t)bay,.slot=(uint8_t)slot};
    s->support=(uint16_t)(index+1);s->state=Y_LOOSE;return m;
}
static void release_one(Yard *y,int bay,int slot,Vec v){
    YardFurnitureMotion *m=motion(y,bay,slot);if(!m)return;
    m->v=v;m->wr=fc(v.y*.15f-v.x*.11f,-4,4);m->wt=fc(v.z*.13f-v.y*.08f,-4,4);
}
void yard_furniture_hold(Yard *y,int bay,int slot){
    YardFurnitureMotion *m=motion(y,bay,slot);if(!m)return;
    m->v=(Vec){0};m->wr=m->wt=0;y->furnishings[bay][slot].state=Y_HELD;y->furnitureDirty[bay]=1;
}
void yard_furniture_throw(Yard *y,int bay,int slot,Vec v){
    YardFurnitureMotion *m=motion(y,bay,slot);if(!m)return;
    y->furnishings[bay][slot].state=Y_LOOSE;m->v=v;m->quiet=0;y->furnitureDirty[bay]=1;
}
void yard_furniture_release(Yard *y,int bay,Vec v){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return;
    for(int i=0;i<r->count;i++)if(y->furnishings[bay][i].state==Y_FIXED)release_one(y,bay,i,v);
}
int yard_furniture_damage(Yard *y,int bay,int slot,float amount,Vec v){
    YardFurnishing f;if(amount<=0 || !yard_furniture_at(y,bay,slot,&f)||f.state==Y_SPENT)return 0;
    YardFurnitureState *s=&y->furnishings[bay][slot];int damage=s->damage+(int)ceilf(amount*255);
    if(damage>=255){changed(y,bay,slot);forget_motion(y,s);store_pose(s,f.p,f.roll,f.tilt);s->state=Y_SPENT;s->damage=255;y->score+=10;}
    else{release_one(y,bay,slot,v);s->damage=(uint8_t)damage;}
    yp_react(y,f.p,YP_EVENT_FURNISHING,amount);return 1;
}
void yard_furniture_support_changed(Yard *y,int bay){
    if((unsigned)bay>=(unsigned)y->count)return;
    y->furnitureDirty[bay]=1;
    int group=y->body[bay].group;if(group>=0){const Facade *g=y->building+group;if(bay+g->width<g->end)y->furnitureDirty[bay+g->width]=1;}
}
static int alive_support(const Yard *y,unsigned id){
    if(!id)return 1;
    id--;unsigned bay=id/Y_MEMBER_COUNT,slot=id%Y_MEMBER_COUNT;
    return bay<(unsigned)y->count && y->body[bay].state==Y_FIXED && !(y->body[bay].broken&(1u<<slot));
}
static void dependencies(Yard *y,int bay){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return;
    const Piece *b=y->body+bay;const Facade *g=y->building+b->group;int row=(bay-g->first)/g->width;
    for(int slot=0;slot<r->count;slot++){
        YardFurnitureState *s=&y->furnishings[bay][slot];if(s->state!=Y_FIXED)continue;
        const YFurniturePart *p=part(y,bay,slot);uint64_t parents=p->parents|((uint64_t)p->parentsHi<<32);int lost=b->state!=Y_FIXED;
        if(parents){for(int a=0;a<slot&&!lost;a++)if((parents&(UINT64_C(1)<<a))&&y->furnishings[bay][a].state!=Y_FIXED)lost=1;}
        else if(row || p->mount){
            YardFurnishing f;yard_furniture_at(y,bay,slot,&f);int support=0;
            float expected=p->mount?3*(row+1):3*row;
            float floor=yard_floor_below(y,f.p,(Vec){0},expected+.035f,&support);
            if(floor<expected-.04f)lost=1;
        }
        if(lost)release_one(y,bay,slot,(Vec){0});
    }
    y->furnitureDirty[bay]=0;
}
static int ray_axis(float d,float r,float v,float *lo,float *hi){
    if(fabsf(v)<.00001f)return fabsf(d)<=r;
    float a=(d-r)/v,b=(d+r)/v;if(a>b){float c=a;a=b;b=c;}
    if(a>*lo)*lo=a;
    if(b<*hi)*hi=b;
    return *hi>=*lo;
}
float yard_furniture_trace(const Yard *y,Vec eye,Vec aim,float best,int *bay,int *slot){
    /* Fixed furniture is queried only in intersected rooms. Detached pieces
       are queried by identity, even after being thrown into another street. */
    for(int i=0;i<y->count;i++){
        const Piece *b=y->body+i;if(b->kind!=Y_ROOM||b->state!=Y_FIXED)continue;
        float lo=0,hi=best;
        if(!ray_axis(b->p.x-eye.x,b->r.x+.5f,aim.x,&lo,&hi)||!ray_axis(b->p.z-eye.z,b->r.z+.5f,aim.z,&lo,&hi)||!ray_axis(b->p.y-eye.y,b->r.y+1.5f,aim.y,&lo,&hi))continue;
        const YFurnitureRecipe *r=recipe(y,i);if(!r)continue;
        for(int a=0;a<r->count;a++)if(y->furnishings[i][a].state==Y_FIXED){
            YardFurnishing f;yard_furniture_at(y,i,a,&f);Vec extent=yard_furniture_bounds(&f);lo=0;hi=best;
            if(ray_axis(f.p.x-eye.x,extent.x,aim.x,&lo,&hi)&&ray_axis(f.p.y-eye.y,extent.y,aim.y,&lo,&hi)&&ray_axis(f.p.z-eye.z,extent.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
        }
    }
    for(unsigned j=0;j<y->furnitureChangedCount;j++){
        unsigned id=y->furnitureChanged[j];int i=id/Y_FURNITURE_SLOTS,a=id%Y_FURNITURE_SLOTS;
        const YardFurnitureState *s=&y->furnishings[i][a];if(s->state==Y_FIXED||s->state==Y_SPENT||s->state==Y_HELD)continue;
        YardFurnishing f;if(!yard_furniture_at(y,i,a,&f))continue;Vec r=yard_furniture_bounds(&f);float lo=0,hi=best;
        if(ray_axis(f.p.x-eye.x,r.x,aim.x,&lo,&hi)&&ray_axis(f.p.y-eye.y,r.y,aim.y,&lo,&hi)&&ray_axis(f.p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
    }return best;
}
static float mass(const YardFurnishing *f){static const float rho[]={2.4f,1.9f,1.1f,7.8f,2.5f,.65f,2.4f};return fmaxf(.035f,8*f->r.x*f->r.y*f->r.z*rho[f->material]);}
void yard_furniture_impact(Yard *y,Vec p,Vec r,Vec *v,float weight,int skipBay,int skipSlot){
    float speed2=v->x*v->x+v->y*v->y+v->z*v->z;if(speed2<9)return;
    int checked=0;
    for(int i=0;i<y->count&&checked<24;i++){
        const Piece *b=y->body+i;if(b->kind!=Y_ROOM||b->state!=Y_FIXED||fabsf(p.x-b->p.x)>r.x+b->r.x+.5f||fabsf(p.z-b->p.z)>r.z+b->r.z+.5f||fabsf(p.y-b->p.y)>r.y+3)continue;
        const YFurnitureRecipe *q=recipe(y,i);if(!q)continue;
        for(int a=0;a<q->count&&checked<24;a++){
            if((i==skipBay&&a==skipSlot)||y->furnishings[i][a].state!=Y_FIXED)continue;
            YardFurnishing f;yard_furniture_at(y,i,a,&f);Vec z=yard_furniture_bounds(&f);
            float px=r.x+z.x-fabsf(f.p.x-p.x),py=r.y+z.y-fabsf(f.p.y-p.y),pz=r.z+z.z-fabsf(f.p.z-p.z);
            if(px<=0||py<=0||pz<=0)continue;
            checked++;
            float closing=px<=py&&px<=pz?v->x*(f.p.x<p.x?-1:1):py<=pz?v->y*(f.p.y<p.y?-1:1):v->z*(f.p.z<p.z?-1:1);
            if(closing<3)continue;
            float share=fminf(1,weight/(mass(&f)+.2f));
            yard_furniture_damage(y,i,a,fminf(.72f,.14f+closing*.045f*sqrtf(fminf(8,weight))),(Vec){v->x*share*.55f,fmaxf(1,v->y*share*.55f),v->z*share*.55f});
            float brake=1-.25f*mass(&f)/(weight+mass(&f));v->x*=brake;v->y*=brake;v->z*=brake;
        }
    }
}
void yard_furniture_park(Yard *y,int first){
    for(int i=0;i<y->furnitureActive;i++)if(y->furnitureMotion[i].owner!=UINT16_MAX&&y->furnitureMotion[i].owner>=first)settle(y,i);
    unsigned n=0;for(unsigned i=0;i<y->furnitureChangedCount;i++)if(y->furnitureChanged[i]/Y_FURNITURE_SLOTS<(unsigned)first)y->furnitureChanged[n++]=y->furnitureChanged[i];
    y->furnitureChangedCount=n;
}
void yard_furniture_step(Yard *y,float dt){
    for(int i=0;i<y->count;i++)if(y->furnitureDirty[i])dependencies(y,i);
    for(unsigned k=0;k<y->furnitureChangedCount;k++){
        unsigned id=y->furnitureChanged[k];int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;YardFurnitureState *s=&y->furnishings[bay][slot];
        if(s->state==Y_REST&&!alive_support(y,s->support))release_one(y,bay,slot,(Vec){0});
    }
    int16_t head[128]={0},next[Y_FURNITURE_ACTIVE];
    for(int i=0;i<y->furnitureActive;i++){
        YardFurnitureMotion *m=y->furnitureMotion+i;if(m->owner==UINT16_MAX)continue;
        YardFurnitureState *s=&y->furnishings[m->owner][m->slot];if(s->state==Y_HELD)continue;
        YardFurnishing f;yard_furniture_at(y,m->owner,m->slot,&f);Vec r=yard_furniture_bounds(&f);float old=m->p.y-r.y;
        m->v.y-=20*dt;m->p.x+=m->v.x*dt;m->p.y+=m->v.y*dt;m->p.z+=m->v.z*dt;m->roll+=m->wr*dt;m->tilt+=m->wt*dt;
        f.roll=m->roll;f.tilt=m->tilt;r=yard_furniture_bounds(&f);int support=0;
        float floor=yard_floor_below(y,m->p,r,old+.035f,&support);
        if(m->p.y-r.y<=floor && m->v.y<0){
            m->p.y=floor+r.y;m->v.y=m->v.y < -2.5f?-m->v.y*(f.material==YM_WOOD?.23f:.12f):0;
            float drag=m->v.y>0?.63f:fmaxf(0,1-9*dt);m->v.x*=drag;m->v.z*=drag;m->wr*=drag;m->wt*=drag;
            if(m->v.x*m->v.x+m->v.z*m->v.z+m->wr*m->wr+m->wt*m->wt<.045f && !m->v.y){
                if(++m->quiet>=8){settle(y,i);continue;}
            }else m->quiet=0;
        }
        yard_furniture_impact(y,m->p,r,&m->v,mass(&f),m->owner,m->slot);
        int x=(int)floorf(m->p.x/5),z=(int)floorf(m->p.z/5),checked=0;
        for(int dz=-1;dz<=1&&checked<20;dz++)for(int dx=-1;dx<=1&&checked<20;dx++)for(int id=head[yf_hash(x+dx,z+dz)];id&&checked<20;id=next[id-1]){
            YardFurnitureMotion *a=y->furnitureMotion+id-1;if(a->owner==UINT16_MAX)continue;
            if((int)floorf(a->p.x/5)!=x+dx||(int)floorf(a->p.z/5)!=z+dz)continue;
            checked++;
            YardFurnishing other;yard_furniture_at(y,a->owner,a->slot,&other);Vec q=yard_furniture_bounds(&other);
            YFragment fa={.p=m->p,.v=m->v,.r=r,.invMass=1/mass(&f),.bounce=.15f,.state=1},fb={.p=a->p,.v=a->v,.r=q,.invMass=1/mass(&other),.bounce=.15f,.state=1};
            yf_pair(&fa,&fb);m->p=fa.p;m->v=fa.v;a->p=fb.p;a->v=fb.v;
        }
        int hash=yf_hash(x,z);next[i]=head[hash];head[hash]=(int16_t)(i+1);
    }
}
