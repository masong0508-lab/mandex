/* Finite component identities and shared native furnishing physics.
   Static recipe geometry is immutable; sleeping transforms use 16 bytes. */
#include "yard.h"
#include "yard_furniture.h"
#include <string.h>
#include <limits.h>
#include <float.h>

static float fc(float v,float a,float b){return v<a?a:v>b?b:v;}
void yard_furniture_begin_tick(Yard *y){
    y->furnitureTick++;y->furnitureTickOpen=1;
    y->furnitureAdmissions=y->furnitureAttempts=y->furnitureDependencyWork=y->furnitureWakeWork=0;
    y->furniturePriorityValid=0;
}
static const YFurnitureRecipe *recipe(const Yard *y,int bay){
    if((unsigned)bay>=(unsigned)y->count || y->body[bay].group<0)return NULL;
    const Facade *g=y->building+y->body[bay].group;
    if(g->width<=0)return NULL;
#ifdef GH_HANDHELD_DS
    /* Consecutive component queries share the complete immutable recipe,
       not only its layout. Preserve the live owner guards above, then
       avoid repeated signed division and soft-float depth conversion.
       Raw depth bits and relative bay identity keep this valid through
       town streaming, rebuilds and edits to the same facade address. */
    static uint32_t previous[5];static const YFurnitureRecipe *cached;static int valid;
    uint32_t key[5]={(uint32_t)(bay-g->first),(uint32_t)g->width,(uint32_t)g->plan,0,
        (uint32_t)(bay+g->width>=g->end)};
    memcpy(key+3,&g->depth,sizeof(float));
    if(valid&&key[0]==previous[0]&&key[1]==previous[1]&&key[2]==previous[2]&&
       key[3]==previous[3]&&key[4]==previous[4])return cached;
    memcpy(previous,key,sizeof key);valid=1;cached=NULL;
#endif
    int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
    if(col<0||col>=7||row<0)return NULL;
    if(row>11)row=11;
    /* Consecutive parts normally share a plan. This immutable-key cache
       remains valid across worlds, resets and town changes. */
    static const YFurnitureLayout *last;
    const YFurnitureLayout *l=last;
    if(!l||l->plan!=g->plan||l->width!=g->width||l->depth!=(int)g->depth){
        l=NULL;
        for(unsigned i=0;i<sizeof furnitureLayouts/sizeof *furnitureLayouts;i++){
            const YFurnitureLayout *candidate=furnitureLayouts+i;
            if(candidate->plan==g->plan&&candidate->width==g->width&&candidate->depth==(int)g->depth){l=last=candidate;break;}
        }
    }
    const YFurnitureRecipe *result=l?furnitureRecipes+l->recipe[(row*7+col)*2+(bay+g->width>=g->end)]:NULL;
#ifdef GH_HANDHELD_DS
    cached=result;
#endif
    return result;
}
static const YFurniturePart *part(const Yard *y,int bay,int slot){
    const YFurnitureRecipe *r=recipe(y,bay);
    return r && (unsigned)slot<r->count?furnitureParts+furnitureIndices[r->first+slot]:NULL;
}
static Vec axis(const Facade *g,Vec p){
    p.z*=g->front;if(g->side){float x=p.x;p.x=-g->side*p.z;p.z=x;}return p;
}
static Vec rotated(Vec d,float roll,float tilt){
    if(!roll&&!tilt)return d;
    /* Deferred components of one falling bay share the same transform.
       Cache exact angle inputs so its thirty finite parts do not repeat
       four soft-float trigonometric calls apiece during trace and draw. */
    static float lastRoll,lastTilt,cr,sr,ct,st;static int valid;
    if(!valid||lastRoll!=roll||lastTilt!=tilt){
        lastRoll=roll;lastTilt=tilt;cr=cosf(roll);sr=sinf(roll);ct=cosf(tilt);st=sinf(tilt);valid=1;
    }
    float u=sr*d.x+cr*d.y;return (Vec){cr*d.x-sr*d.y,u*ct-d.z*st,d.z*ct+u*st};
}
static inline float authored_q9(int16_t value){
#if defined(GH_HANDHELD_DS) && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    /* Every signed 16-bit recipe coordinate is exactly representable as
       binary32, including after the power-of-two Q9 scale. Construct that
       same representation with ARM9 integer operations instead of a
       software int-to-float conversion followed by float multiplication. */
    if(!value)return 0;
    uint32_t magnitude=value<0?(uint32_t)(-(int32_t)value):(uint32_t)value;
    unsigned top=31u-(unsigned)__builtin_clz(magnitude);
    uint32_t bits=(value<0?UINT32_C(0x80000000):0)|((top+118u)<<23)|
        ((magnitude<<(23u-top))&UINT32_C(0x7fffff));
    float result;memcpy(&result,&bits,sizeof result);return result;
#else
    return value/512.f;
#endif
}
static Vec authored_anchor(const Facade *g,int bay){
#ifdef GH_HANDHELD_DS
    /* Parts decoded consecutively share this immutable bay origin. Keep
       exact footprint inputs so rebuilds, town changes and edited facades
       cannot reuse a different anchor. Avoid repeating division and
       soft-float conversion for every visible part in the same bay. */
    static uint32_t previous[5];static Vec cached;static int valid;
    uint32_t key[5];memcpy(key,&g->x,sizeof(float));memcpy(key+1,&g->z,sizeof(float));
    key[2]=(uint32_t)(bay-g->first);key[3]=(uint32_t)g->width;key[4]=g->side!=0;
    if(valid&&key[0]==previous[0]&&key[1]==previous[1]&&key[2]==previous[2]&&
       key[3]==previous[3]&&key[4]==previous[4])return cached;
#endif
    int col=(bay-g->first)%g->width,row=(bay-g->first)/g->width;
    Vec anchor={g->x+(g->side?0:3*(col-(g->width-1)*.5f)),row*3+1.5f,
        g->z+(g->side?3*(col-(g->width-1)*.5f):0)};
#ifdef GH_HANDHELD_DS
    memcpy(previous,key,sizeof key);cached=anchor;valid=1;
#endif
    return anchor;
}
static inline void decode_furnishing(const Yard *y,int bay,int slot,const YFurniturePart *p,YardFurnishing *f,int visual,Vec *extent){
    const Piece *b=y->body+bay;const Facade *g=y->building+b->group;
    const YardFurnitureState *s=&y->furnishings[bay][slot];
    int attached=s->state==Y_FIXED||(s->state==Y_FALL&&!(y->furniturePendingStored[bay]&(UINT64_C(1)<<slot)));
    Vec d={0};if(visual||attached)d=axis(g,(Vec){authored_q9(p->p[0]),authored_q9(p->p[1]),authored_q9(p->p[2])});
    Vec r={authored_q9(p->r[0]),authored_q9(p->r[1]),authored_q9(p->r[2])};if(g->side){float a=r.x;r.x=r.z;r.z=a;}
    *f=(YardFurnishing){.r=r,.material=p->material,.owner=bay,.slot=slot,.state=s->state};
    if(visual){
        Vec anchor=authored_anchor(g,bay);
        anchor.x+=d.x;anchor.y+=d.y;anchor.z+=d.z;
        f->anchor=anchor;f->color=p->color;f->fixture=p->fixture;
    }
    if(attached){
        d=rotated(d,b->roll,b->tilt);f->p=(Vec){b->p.x+d.x,b->p.y+d.y,b->p.z+d.z};f->roll=b->roll;f->tilt=b->tilt;
        /* Unselected components travel with their falling section. Once
           its coarse body rests, keep them above that same supporting
           plane until their independent motion is admitted. */
        if(s->state==Y_FALL&&b->state==Y_REST){
            float floor=0;
            if(b->support>0&&b->support<=y->count&&y->body[b->support-1].state==Y_FIXED)floor=y->body[b->support-1].p.y+1.5f;
            Vec bounds=yard_furniture_bounds(f);
            float bottom=floor+bounds.y;if(f->p.y<bottom)f->p.y=bottom;
            /* Clamping changes position only. A caller that also needs
               these same extents can keep the exact result just used. */
            if(extent){*extent=bounds;extent=NULL;}
        }
    }
    else if((s->state==Y_LOOSE||s->state==Y_HELD) && s->support && s->support<=Y_FURNITURE_ACTIVE){
        const YardFurnitureMotion *m=y->furnitureMotion+s->support-1;
        f->p=m->p;f->roll=m->roll;f->tilt=m->tilt;
    }else{
        f->p=(Vec){s->x/64.f,s->y/64.f,s->z/64.f};f->roll=s->roll*(3.14159265f/128);f->tilt=s->tilt*(3.14159265f/128);
    }
    if(extent)*extent=yard_furniture_bounds(f);
}
static void furnishing_at(const Yard *y,int bay,int slot,const YFurniturePart *p,YardFurnishing *f){
    decode_furnishing(y,bay,slot,p,f,1,NULL);
}
static void collider_at(const Yard *y,int bay,int slot,const YFurniturePart *p,YardFurnishing *f){
    decode_furnishing(y,bay,slot,p,f,0,NULL);
}
static int furniture_collider_at(const Yard *y,int bay,int slot,YardFurnishing *f){
    const YFurniturePart *p=part(y,bay,slot);if(!p)return 0;
    collider_at(y,bay,slot,p,f);return 1;
}
static int furniture_collider_extent_at(const Yard *y,int bay,int slot,YardFurnishing *f,Vec *extent){
    const YFurniturePart *p=part(y,bay,slot);if(!p)return 0;
    decode_furnishing(y,bay,slot,p,f,0,extent);return 1;
}
int yard_furniture_at(const Yard *y,int bay,int slot,YardFurnishing *f){
    const YFurniturePart *p=part(y,bay,slot);if(!p)return 0;
    furnishing_at(y,bay,slot,p,f);return 1;
}
int yard_furnishings(const Yard *y,int bay,YardFurnishing out[Y_FURNITURE_SLOTS]){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return 0;
    for(int i=0;i<r->count;i++)furnishing_at(y,bay,i,furnitureParts+furnitureIndices[r->first+i],out+i);
    return r->count;
}
int yard_furnishings_fixed(const Yard *y,int bay,YardFurnishing out[Y_FURNITURE_SLOTS]){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return 0;
    int count=0;
    /* Detached components are submitted through their changed identities.
       Reject them before decoding the room's immutable recipe transforms. */
    for(int i=0;i<r->count;i++)if(y->furnishings[bay][i].state==Y_FIXED)
        furnishing_at(y,bay,i,furnitureParts+furnitureIndices[r->first+i],out+count++);
    return count;
}
const char *yard_room_name(const Yard *y,int bay){const YFurnitureRecipe *r=recipe(y,bay);return r?furnitureRooms[r->name]:"Street";}
const char *yard_furniture_name(int fixture){return (unsigned)fixture<sizeof furnitureLabels/sizeof *furnitureLabels?furnitureLabels[fixture]:"Furnishing";}
int yard_furniture_remaining(const Yard *y,int bay){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return 0;uint64_t seen=0;
    for(int i=0;i<r->count;i++){const YFurniturePart *p=furnitureParts+furnitureIndices[r->first+i];if(y->furnishings[bay][i].state!=Y_SPENT && p->mount!=1)seen|=UINT64_C(1)<<p->assembly;}
    int n=0;while(seen){seen&=seen-1;n++;}return n;
}
static Vec furniture_bounds_uncached(const YardFurnishing *f){
    if(!f->roll&&!f->tilt)return f->r;
#ifdef GH_HANDHELD_DS
    /* Deferred fittings of one falling bay share angles even when their
       dimensions differ. Reuse only the four exact trigonometric values;
       keep the original extent arithmetic and full-pose cache unchanged. */
    static uint32_t previous[2];static float coefficients[4];static int valid;
    uint32_t key[2];memcpy(key,&f->roll,sizeof key);
    if(!valid||key[0]!=previous[0]||key[1]!=previous[1]){
        coefficients[0]=fabsf(cosf(f->roll));coefficients[1]=fabsf(sinf(f->roll));
        coefficients[2]=fabsf(cosf(f->tilt));coefficients[3]=fabsf(sinf(f->tilt));
        memcpy(previous,key,sizeof key);valid=1;
    }
    float cr=coefficients[0],sr=coefficients[1],ct=coefficients[2],st=coefficients[3];
#else
    float cr=fabsf(cosf(f->roll)),sr=fabsf(sinf(f->roll)),ct=fabsf(cosf(f->tilt)),st=fabsf(sinf(f->tilt));
#endif
    float y=sr*f->r.x+cr*f->r.y;return (Vec){cr*f->r.x+sr*f->r.y,ct*y+st*f->r.z,st*y+ct*f->r.z};
}
Vec yard_furniture_bounds(const YardFurnishing *f){
    if(!f->roll&&!f->tilt)return f->r;
#ifdef GH_HANDHELD_DS
    /* Rooms contain repeated physical shapes. Address the existing fixed
       memo by all five geometry inputs so identical fittings in different
       rooms can share a result instead of evicting one another by identity.
       Full bitwise keys still guard every hit; changed dimensions/angles,
       rebuilds and town streaming cannot retain stale collider bounds. */
    typedef struct {uint32_t key[5];Vec result;} BoundsMemo;
    static BoundsMemo memo[512];
    uint32_t key[5];
    memcpy(key,&f->r,sizeof f->r);memcpy(key+3,&f->roll,2*sizeof(float));
    uint32_t hash=key[0]^((key[1]<<7)|(key[1]>>25))^((key[2]<<14)|(key[2]>>18))^
        ((key[3]<<21)|(key[3]>>11))^((key[4]<<28)|(key[4]>>4));
    hash*=UINT32_C(2654435761);hash^=hash>>16;
    BoundsMemo *m=memo+(hash&511);
    if(m->key[0]==key[0]&&m->key[1]==key[1]&&m->key[2]==key[2]&&m->key[3]==key[3]&&m->key[4]==key[4])return m->result;
    m->result=furniture_bounds_uncached(f);memcpy(m->key,key,sizeof key);return m->result;
#else
    return furniture_bounds_uncached(f);
#endif
}
static int walk_box(Vec from,Vec next,float radius,Vec p,Vec r,float height,float foot,float epsilon){
    if(p.y+r.y<=next.y+foot||p.y-r.y>=next.y+height)return 0;
    float nx=next.x-p.x,nz=next.z-p.z,dx=fabsf(nx),dz=fabsf(nz),rx=r.x+radius,rz=r.z+radius;
    if(dx>=rx||dz>=rz)return 0;
    float fx=from.x-p.x,fz=from.z-p.z,ox=fabsf(fx),oz=fabsf(fz);
    int awayX=dx>ox+epsilon&&(!fx||(fx<0?nx<=0:nx>=0));
    int awayZ=dz>oz+epsilon&&(!fz||(fz<0?nz<=0:nz>=0));
    return !(ox<rx&&oz<rz&&(awayX||awayZ));
}
int yard_furniture_blocks_walk(const Yard *y,int bay,Vec from,Vec next,float radius){
    const YFurnitureRecipe *q=recipe(y,bay);if(!q)return 0;
    const Piece *b=y->body+bay;const Facade *g=y->building+b->group;
    if(b->roll||b->tilt){
        for(int s=0;s<q->count;s++)if(y->furnishings[bay][s].state==Y_FIXED){
            YardFurnishing f;collider_at(y,bay,s,furnitureParts+furnitureIndices[q->first+s],&f);
            if(walk_box(from,next,radius,f.p,yard_furniture_bounds(&f),1.94f,.11f,.00001f))return 1;
        }
        return 0;
    }
    /* Test the exact authored boxes in their Q9 local space. Navigation
       needs neither render metadata nor world transforms for every part. */
    Vec a={(g->side?from.z-b->p.z:from.x-b->p.x)*512,(from.y-b->p.y)*512,
        (g->side?-g->side*(from.x-b->p.x):from.z-b->p.z)*g->front*512};
    Vec n={(g->side?next.z-b->p.z:next.x-b->p.x)*512,(next.y-b->p.y)*512,
        (g->side?-g->side*(next.x-b->p.x):next.z-b->p.z)*g->front*512};
    float rr=radius*512;
    /* The recipe already stores Q9 boxes. Reject distant parts before
       converting six coordinates to soft floats. Expanded integer bounds
       only reject definite misses; the original test decides every edge
       and overlap-escape case, including fractional actor positions. */
    uint32_t bits[4];memcpy(bits,&n,sizeof n);memcpy(bits+3,&rr,sizeof rr);
    int bounded=1;for(int axis=0;axis<4;axis++)if((bits[axis]&0x7fffffffu)>=0x47800000u)bounded=0;
    int nx=0,ny=0,nz=0,nr=0;
    if(bounded){nx=(int)n.x;ny=(int)n.y;nz=(int)n.z;nr=(int)rr+2;}
    for(int s=0;s<q->count;s++)if(y->furnishings[bay][s].state==Y_FIXED){
        const YFurniturePart *p=furnitureParts+furnitureIndices[q->first+s];
        if(bounded&&(nx<p->p[0]-p->r[0]-nr||nx>p->p[0]+p->r[0]+nr||
            nz<p->p[2]-p->r[2]-nr||nz>p->p[2]+p->r[2]+nr||
            p->p[1]+p->r[1]<ny+54||p->p[1]-p->r[1]>ny+996))continue;
        if(walk_box(a,n,rr,(Vec){p->p[0],p->p[1],p->p[2]},(Vec){p->r[0],p->r[1],p->r[2]},1.94f*512,.11f*512,.00001f*512))return 1;
    }
    return 0;
}
static unsigned changed(Yard *y,int bay,int slot){
    unsigned id=(unsigned)bay*Y_FURNITURE_SLOTS+(unsigned)slot;
    unsigned node=y->furnitureRank[id];
    if(!node){
        node=++y->furnitureChangedCount;y->furnitureChanged[node-1]=(uint16_t)id;y->furnitureRank[id]=(uint16_t)node;
    }
    y->furnitureDirty[bay]=1;return node-1;
}
static int rest_cell(int64_t value){return (int)(value>=0?value/256:-((-value+255)/256));}
static unsigned rest_bucket(const YardFurnitureState *s){return (unsigned)yf_hash(rest_cell(s->x),rest_cell(s->z));}
static void support_add(Yard *y,unsigned rank,unsigned support){
    if(!support)return;
    unsigned bay=yard_support_owner(support);if(bay>=Y_BODIES)return;
    unsigned id=y->furnitureChanged[rank];
    y->furnitureSupportNext[id]=y->furnitureSupportHead[bay];y->furnitureSupportHead[bay]=(uint16_t)(id+1);
}
static void support_remove(Yard *y,unsigned rank,unsigned support){
    if(!support)return;
    unsigned bay=yard_support_owner(support);if(bay>=Y_BODIES)return;
    unsigned id=y->furnitureChanged[rank];uint16_t *link=y->furnitureSupportHead+bay;
    while(*link){
        unsigned other=*link-1;
        if(other==id){*link=y->furnitureSupportNext[id];return;}
        link=y->furnitureSupportNext+other;
    }
}
static void rest_add(Yard *y,int bay,int slot){
    unsigned id=bay*Y_FURNITURE_SLOTS+slot,node=y->furnitureRank[id];if(!node)return;
    unsigned rank=node-1;uint16_t value=(uint16_t)node,*link=y->furnitureRestHead+rest_bucket(&y->furnishings[bay][slot]);
    while(*link&&*link<value)link=y->furnitureRest+*link-1;
    if(*link==value)return;
    y->furnitureRest[rank]=*link;*link=value;y->furnitureRestCount++;y->furnitureRestRevision++;
    support_add(y,rank,y->furnishings[bay][slot].support);
}
static void rest_remove(Yard *y,int bay,int slot){
    unsigned id=bay*Y_FURNITURE_SLOTS+slot,node=y->furnitureRank[id];if(!node)return;
    uint16_t *link=y->furnitureRestHead+rest_bucket(&y->furnishings[bay][slot]);
    while(*link){
        unsigned rank=*link-1;
        if(*link==node){
            *link=y->furnitureRest[rank];y->furnitureRestCount--;y->furnitureRestRevision++;
            support_remove(y,rank,y->furnishings[bay][slot].support);return;
        }
        link=y->furnitureRest+rank;
    }
}
void yard_furniture_reindex(Yard *y){
    uint16_t *tail[Y_FURNITURE_BINS];
    memset(y->furnitureRestHead,0,sizeof y->furnitureRestHead);y->furnitureRestCount=0;y->furnitureRestRevision++;
    memset(y->furnitureRank,0,sizeof y->furnitureRank);
    memset(y->furnitureSupportHead,0,sizeof y->furnitureSupportHead);
    memset(y->furnitureSupportDirty,0,sizeof y->furnitureSupportDirty);
    memset(y->furniturePending,0,sizeof y->furniturePending);y->furniturePendingCount=0;
    for(int i=0;i<Y_FURNITURE_BINS;i++)tail[i]=y->furnitureRestHead+i;
    for(unsigned rank=0;rank<y->furnitureChangedCount;rank++){
        unsigned id=y->furnitureChanged[rank],bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        const YardFurnitureState *s=&y->furnishings[bay][slot];y->furnitureRank[id]=(uint16_t)(rank+1);
        if(s->state==Y_REST){
            unsigned bucket=rest_bucket(s);*tail[bucket]=(uint16_t)(rank+1);tail[bucket]=y->furnitureRest+rank;y->furnitureRestCount++;
            support_add(y,rank,s->support);
            if(s->support){unsigned supporting=yard_support_owner(s->support);if(supporting<Y_BODIES)y->furnitureSupportDirty[supporting/32]|=1u<<(supporting&31);}
        }else if(s->state==Y_FALL){y->furniturePending[bay]|=UINT64_C(1)<<slot;y->furniturePendingCount++;}
    }
    for(int i=0;i<Y_FURNITURE_BINS;i++)*tail[i]=0;
    for(int i=0;i<Y_BODIES;i++)y->furniturePendingStored[i]&=y->furniturePending[i];
}
typedef struct {
    uint16_t bucket[Y_FURNITURE_BINS],next[Y_FURNITURE_BINS];
    const YFurniturePart *candidate[Y_FURNITURE_BINS];
    unsigned count,after,limit,revision;
    int64_t minX,maxX,minY,maxY,minZ,maxZ;
    const YFurniturePart *part;
} RestQuery;
static inline int64_t rest_q6(float value){
#ifdef GH_HANDHELD_DS
    /* Emit exactly trunc(value * 64) in the local coordinate range without
       an ARM software float-to-int64 call. Distant towns retain the full
       scaled int64 path and its original cell bounds. */
    uint32_t bits;memcpy(&bits,&value,sizeof bits);
    if((bits&0x7fffffffu)<0x4c000000u)return yard_trunc_scaled(value,6);
#endif
    return (int64_t)(value*64);
}
static void rest_query(const Yard *y,RestQuery *q,Vec p,Vec r){
    int64_t px=rest_q6(p.x),py=rest_q6(p.y),pz=rest_q6(p.z);
    int64_t rx=rest_q6(r.x+Y_FURNITURE_RADIUS)+2,ry=rest_q6(r.y+Y_FURNITURE_RADIUS)+2,rz=rest_q6(r.z+Y_FURNITURE_RADIUS)+2;
    q->minX=px-rx;q->maxX=px+rx;q->minY=py-ry;q->maxY=py+ry;q->minZ=pz-rz;q->maxZ=pz+rz;
    int x0=rest_cell(q->minX),x1=rest_cell(q->maxX),z0=rest_cell(q->minZ),z1=rest_cell(q->maxZ);
    uint32_t mask[Y_FURNITURE_BINS/32]={0};
    if(x1-x0>16||z1-z0>16)for(int i=0;i<Y_FURNITURE_BINS/32;i++)mask[i]=UINT32_MAX;
    else for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){unsigned b=(unsigned)yf_hash(x,z);mask[b/32]|=1u<<(b&31);}
    q->count=q->after=0;q->limit=y->furnitureChangedCount;q->revision=~y->furnitureRestRevision;
    /* Most moving pieces cover only four or six cells. Enumerate the
       selected buckets in the same ascending order, including currently
       empty ones so later rest revisions can still repopulate them. */
    for(unsigned word=0;word<Y_FURNITURE_BINS/32;word++)
        for(uint32_t m=mask[word];m;m&=m-1)
            q->bucket[q->count++]=(uint16_t)(32*word+(unsigned)__builtin_ctz(m));
}
static int rest_next(const Yard *y,RestQuery *q){
    if(q->revision!=y->furnitureRestRevision){
        for(unsigned i=0;i<q->count;i++){
            unsigned node=y->furnitureRestHead[q->bucket[i]];
            while(node&&node<=q->after)node=y->furnitureRest[node-1];
            q->next[i]=(uint16_t)node;
            q->candidate[i]=NULL;
        }
        q->revision=y->furnitureRestRevision;
    }
    unsigned best=0,selected=0;const YFurniturePart *bestPart=NULL;
    for(unsigned i=0;i<q->count;i++){
        unsigned node=q->next[i];const YFurniturePart *candidate=q->candidate[i];
        /* A bucket's first eligible sleeper remains eligible until it is
           consumed or a rest mutation changes the revision. Keep its
           immutable recipe while other buckets yield earlier ranks. */
        if(!candidate)while(node&&node<=q->limit){
            unsigned id=y->furnitureChanged[node-1];const YardFurnitureState *s=&y->furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS];
            if(s->state==Y_REST&&s->x>=q->minX&&s->x<=q->maxX&&s->y>=q->minY&&s->y<=q->maxY&&s->z>=q->minZ&&s->z<=q->maxZ){
                candidate=part(y,id/Y_FURNITURE_SLOTS,id%Y_FURNITURE_SLOTS);
                if(candidate){
                    /* Replace the universal two-metre component radius
                       with this authored box's rotation-safe Q6 sphere.
                       No trigonometry or float reconstruction is needed. */
                    int trim=(int)(Y_FURNITURE_RADIUS*64)-candidate->radius;
                    if(s->x>=q->minX+trim&&s->x<=q->maxX-trim&&s->y>=q->minY+trim&&s->y<=q->maxY-trim&&s->z>=q->minZ+trim&&s->z<=q->maxZ-trim)break;
                }
            }
            node=y->furnitureRest[node-1];
        }
        if(node>q->limit)node=0;
        q->next[i]=(uint16_t)node;
        q->candidate[i]=node?candidate:NULL;
        if(node&&(!best||node<best)){best=node;selected=i;bestPart=candidate;}
    }
    if(!best)return -1;
    q->after=best;q->part=bestPart;q->next[selected]=y->furnitureRest[best-1];q->candidate[selected]=NULL;
    return y->furnitureChanged[best-1];
}
/* Physics only needs the current pose and material. Keep renderer anchors,
   colors and original world transforms out of repeated sleeping contacts. */
static void rest_collider(const Yard *y,int bay,int slot,const YFurniturePart *p,YardFurnishing *f){
    const YardFurnitureState *s=&y->furnishings[bay][slot];const Facade *g=y->building+y->body[bay].group;
    Vec r={authored_q9(p->r[0]),authored_q9(p->r[1]),authored_q9(p->r[2])};if(g->side){float x=r.x;r.x=r.z;r.z=x;}
    *f=(YardFurnishing){.p={s->x/64.f,s->y/64.f,s->z/64.f},.r=r,
        .roll=s->roll*(3.14159265f/128),.tilt=s->tilt*(3.14159265f/128),
        .material=p->material,.owner=bay,.slot=slot,.state=s->state};
}
int yard_furniture_rest_blocked(const Yard *y,Vec from,Vec next,float radius){
    if(!y->furnitureRestCount)return 0;
    Vec centre=next;centre.y+=1.025f;
    RestQuery q;rest_query(y,&q,centre,(Vec){radius,.915f,radius});int id;
    while((id=rest_next(y,&q))>=0){
        YardFurnishing f;int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
        rest_collider(y,bay,slot,q.part,&f);
        if(walk_box(from,next,radius,f.p,yard_furniture_bounds(&f),1.94f,.11f,.00001f))return 1;
    }
    return 0;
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
enum { F_RELEASE,F_INTERACT,F_IMPACT };
enum { MOTION_WORDS=(Y_FURNITURE_ACTIVE+31)/32 };
typedef struct {
    unsigned score[Y_FURNITURE_ACTIVE];
    uint32_t valid[MOTION_WORDS];
    /* No fragment spawns during admission. Track occupancy and vacant
       indices alongside score validity so a full pool only needs one
       count, even when rapid admissions displace dozens of pieces. */
    uint32_t holes[MOTION_WORDS];
    int16_t minimum[MOTION_WORDS]; /* -2 invalid, -1 all held or empty */
    int moving;
} FurniturePriorityMemo;
static void priority_open(FurniturePriorityMemo *memo,const Yard *y){
    memset(memo->valid,0,sizeof memo->valid);
    memset(memo->holes,0,sizeof memo->holes);
    for(int w=0;w<MOTION_WORDS;w++)memo->minimum[w]=-2;
    int moving=0;
    if(Y_MOTION_ACTIVE<Y_FURNITURE_ACTIVE+YF_CAP)
        for(int i=0;i<y->fragments.count;i++)moving+=y->fragments.body[i].state==1||y->fragments.body[i].state==3;
    for(int i=0;i<y->furnitureActive;i++){
        if(y->furnitureMotion[i].owner==UINT16_MAX)memo->holes[i>>5]|=1u<<(i&31);
        else moving++;
    }
    memo->moving=moving;
}
static void priority_slot_changed(FurniturePriorityMemo *memo,int index,int empty){
    if(!memo)return;
    unsigned word=(unsigned)index>>5,bit=1u<<(index&31);
    memo->valid[word]&=~bit;memo->minimum[word]=-2;
    if(empty){memo->holes[word]|=bit;memo->moving--;}
    else{memo->holes[word]&=~bit;memo->moving++;}
}
static void priority_changed(Yard *y){y->furniturePriorityValid=0;}
static unsigned furniture_priority(const Yard *y,Vec p,int bay,int slot,unsigned priority,unsigned recent){
    unsigned distance=yf_nearness(p,y->eye);if(distance>65535)distance=65535;
    unsigned age=(uint16_t)(y->furnitureTick-recent),fresh=priority==3?90:priority==2?30:8;
    unsigned score=(yf_visible(p,y->eye,y->aim)?1u<<22:0)+(65535-distance);
    if(age<fresh)score+=(priority==3?1u<<25:priority==2?1u<<23:1u<<20);
    if((y->target==bay&&y->targetPart==slot)||(y->hook==bay&&y->hookPart==slot))score+=1u<<26;
    return score;
}
static int priority_choice(Yard *y,unsigned *score,FurniturePriorityMemo *memo){
    if(y->furniturePriorityValid&&y->furniturePriorityTime==y->time){
        int index=y->furniturePriorityIndex;
        if(index<0){*score=UINT32_MAX;return -1;}
        const YardFurnitureMotion *m=y->furnitureMotion+index;
        if(m->owner!=UINT16_MAX&&y->furnishings[m->owner][m->slot].state!=Y_HELD){*score=y->furniturePriorityScore;return index;}
    }
    int index=-1;*score=UINT32_MAX;
    /* The lowest eligible score loses its slot. On a tie the original
       ascending scan chose the last index. Keep that tie rule both inside
       each block and between blocks, and retest only changed blocks. */
    for(int word=0;word*32<y->furnitureActive;word++){
        int local=memo?memo->minimum[word]:-2;
        unsigned low=UINT32_MAX;
        if(local==-2){
            local=-1;
            int end=(word+1)*32;if(end>y->furnitureActive)end=y->furnitureActive;
            for(int a=word*32;a<end;a++){
                const YardFurnitureMotion *m=y->furnitureMotion+a;
                if(m->owner==UINT16_MAX||y->furnishings[m->owner][m->slot].state==Y_HELD)continue;
                unsigned q;
                if(memo&&(memo->valid[word]&(1u<<(a&31))))q=memo->score[a];
                else{
                    q=furniture_priority(y,m->p,m->owner,m->slot,m->priority,m->recent);
                    if(memo){memo->score[a]=q;memo->valid[word]|=1u<<(a&31);}
                }
                if(q<=low){low=q;local=a;}
            }
            if(memo)memo->minimum[word]=(int16_t)local;
        }else if(local>=0)low=memo->score[local];
        if(local>=0&&low<=*score){*score=low;index=local;}
    }
    y->furniturePriorityIndex=index;y->furniturePriorityScore=*score;
    y->furniturePriorityTime=y->time;y->furniturePriorityValid=1;return index;
}
static void pending_remove(Yard *y,int bay,int slot){
    uint64_t bit=UINT64_C(1)<<slot;
    if(y->furniturePending[bay]&bit){y->furniturePending[bay]&=~bit;y->furniturePendingCount--;}
    y->furniturePendingStored[bay]&=~bit;
}
static void pending_velocity(Yard *y,int bay,int slot,Vec v,unsigned priority){
    int x=(int)roundf(fc(v.x*2,-128,127)),z=(int)roundf(fc(v.z*2,-128,127));
    int h=(int)roundf(fc(v.y*32,-8192,8191));unsigned id=bay*Y_FURNITURE_SLOTS+slot;
    y->furnishings[bay][slot].support=(uint16_t)((uint8_t)x|((unsigned)(uint8_t)z<<8));
    y->furnitureSupportNext[id]=(uint16_t)(((unsigned)h&0x3fffu)|((priority&3u)<<14));
}
static Vec pending_speed(const Yard *y,int bay,int slot){
    unsigned id=bay*Y_FURNITURE_SLOTS+slot,q=y->furnishings[bay][slot].support;
    int h=y->furnitureSupportNext[id]&0x3fff;if(h&0x2000)h-=0x4000;
    return (Vec){(int8_t)(q&255)*.5f,h*(1.f/32),(int8_t)(q>>8)*.5f};
}
static void pending_add(Yard *y,int bay,int slot,int stored,Vec v,unsigned priority){
    uint64_t bit=UINT64_C(1)<<slot;
    if(!y->furniturePending[bay])y->furniturePendingBorn[bay]=(uint16_t)y->furnitureTick;
    if(!(y->furniturePending[bay]&bit)){y->furniturePending[bay]|=bit;y->furniturePendingCount++;}
    if(stored)y->furniturePendingStored[bay]|=bit;else y->furniturePendingStored[bay]&=~bit;
    y->furnishings[bay][slot].state=Y_FALL;pending_velocity(y,bay,slot,v,priority);
}
static void defer_part(Yard *y,int bay,int slot,Vec v,unsigned priority){
    YardFurnitureState *s=&y->furnishings[bay][slot];if(s->state==Y_SPENT)return;
    int stored=s->state==Y_REST||(s->state==Y_FALL&&(y->furniturePendingStored[bay]&(UINT64_C(1)<<slot)));
    changed(y,bay,slot);
    if(s->state==Y_REST)rest_remove(y,bay,slot);
    pending_add(y,bay,slot,stored,v,priority);
}
static void forget_motion(Yard *y,YardFurnitureState *s){
    if((s->state==Y_LOOSE||s->state==Y_HELD)&&s->support&&s->support<=Y_FURNITURE_ACTIVE){
        y->furnitureMotion[s->support-1].owner=UINT16_MAX;priority_changed(y);
    }
    s->support=0;
}
static void settle_on(Yard *y,int index,float floor,int support,Vec r){
    YardFurnitureMotion *m=y->furnitureMotion+index;if(m->owner==UINT16_MAX)return;
    YardFurnitureState *s=&y->furnishings[m->owner][m->slot];
    m->p.y=floor+r.y;store_pose(s,m->p,m->roll,m->tilt);s->state=Y_REST;s->support=(uint16_t)support;
    rest_add(y,m->owner,m->slot);m->owner=UINT16_MAX;priority_changed(y);
}
static void settle(Yard *y,int index){
    YardFurnitureMotion *m=y->furnitureMotion+index;if(m->owner==UINT16_MAX)return;
    YardFurnishing f;if(!furniture_collider_at(y,m->owner,m->slot,&f))return;
    Vec r=yard_furniture_bounds(&f);int support=0;
    float floor=yard_floor_below(y,m->p,r,m->p.y-r.y+.03f,&support);
    settle_on(y,index,floor,support,r);
}
static void settle_pose(Yard *y,int index,Vec r){
    YardFurnitureMotion *m=y->furnitureMotion+index;if(m->owner==UINT16_MAX)return;
    int support=0;float floor=yard_floor_below(y,m->p,r,m->p.y-r.y+.03f,&support);
    if(m->p.y<floor+r.y)m->p.y=floor+r.y;
    YardFurnitureState *s=&y->furnishings[m->owner][m->slot];
    store_pose(s,m->p,m->roll,m->tilt);s->state=Y_REST;s->support=(uint16_t)support;
    rest_add(y,m->owner,m->slot);m->owner=UINT16_MAX;priority_changed(y);
}
static void defer_motion(Yard *y,int index,uint32_t *pendingBays,FurniturePriorityMemo *memo){
    YardFurnitureMotion *m=y->furnitureMotion+index;if(m->owner==UINT16_MAX)return;
    YardFurnitureState *s=&y->furnishings[m->owner][m->slot];
    store_pose(s,m->p,m->roll,m->tilt);
    pending_add(y,m->owner,m->slot,1,m->v,m->priority);
    if(pendingBays)pendingBays[m->owner>>5]|=1u<<(m->owner&31);
    m->owner=UINT16_MAX;priority_slot_changed(memo,index,1);priority_changed(y);
}
static void reserve_motions(Yard *y,int extra,uint32_t *pendingBays,FurniturePriorityMemo *memo){
    if(Y_MOTION_ACTIVE>=Y_FURNITURE_ACTIVE+YF_CAP)return;
    int moving=extra;
    if(memo)moving+=memo->moving;
    else{
        for(int i=0;i<y->fragments.count;i++)moving+=y->fragments.body[i].state==1||y->fragments.body[i].state==3;
        for(int i=0;i<y->furnitureActive;i++)moving+=y->furnitureMotion[i].owner!=UINT16_MAX;
    }
    while(moving>Y_MOTION_ACTIVE){
        unsigned score;int index=priority_choice(y,&score,memo);if(index<0)break;
        defer_motion(y,index,pendingBays,memo);moving--;
    }
}
void yard_furniture_reserve(Yard *y,int extra){reserve_motions(y,extra,NULL,NULL);}
static YardFurnitureMotion *motion_tracked(Yard *y,int bay,int slot,int mode,uint32_t *pendingBays,FurniturePriorityMemo *memo){
    YardFurnitureState *s=&y->furnishings[bay][slot];
    if((s->state==Y_LOOSE||s->state==Y_HELD)&&s->support)return y->furnitureMotion+s->support-1;
    YardFurnishing f;if(!furniture_collider_at(y,bay,slot,&f)||s->state==Y_SPENT)return NULL;
    unsigned priority=mode==F_INTERACT?3:mode==F_IMPACT?2:1;
    unsigned recent=y->furnitureTick;
    if(s->state==Y_FALL&&mode!=F_INTERACT){
        priority=y->furnitureSupportNext[bay*Y_FURNITURE_SLOTS+slot]>>14;recent=y->furniturePendingBorn[bay];
    }
    reserve_motions(y,1,pendingBays,memo);
    int index=-1;
    if(memo){
        for(int w=0;w<MOTION_WORDS;w++)if(memo->holes[w]){
            index=w*32+__builtin_ctz(memo->holes[w]);break;
        }
    }else for(int i=0;i<y->furnitureActive;i++)if(y->furnitureMotion[i].owner==UINT16_MAX){index=i;break;}
    if(index<0&&y->furnitureActive<Y_FURNITURE_ACTIVE)index=y->furnitureActive++;
    if(index<0){
        unsigned score;index=priority_choice(y,&score,memo);
        unsigned incoming=furniture_priority(y,f.p,bay,slot,priority,recent);
        /* Keep equal-priority piles stable. A local interaction always has
           a slot; background admissions need a material priority gain. */
        if(index<0||(mode!=F_INTERACT&&incoming<=score+4))return NULL;
        defer_motion(y,index,pendingBays,memo);
    }
    if(s->state==Y_REST)rest_remove(y,bay,slot);
    if(s->state==Y_FALL)pending_remove(y,bay,slot);
    changed(y,bay,slot);
    YardFurnitureMotion *m=y->furnitureMotion+index;
    *m=(YardFurnitureMotion){.p=f.p,.roll=f.roll,.tilt=f.tilt,.owner=(uint16_t)bay,.slot=(uint8_t)slot,
        .recent=(uint16_t)recent,.priority=(uint8_t)priority};
    s->support=(uint16_t)(index+1);s->state=Y_LOOSE;
    priority_slot_changed(memo,index,0);priority_changed(y);
    if(mode!=F_INTERACT)y->furnitureAdmissions++;
    return m;
}
static YardFurnitureMotion *motion(Yard *y,int bay,int slot,int mode){return motion_tracked(y,bay,slot,mode,NULL,NULL);}
static void release_mode(Yard *y,int bay,int slot,Vec v,int mode){
    YardFurnitureState *s=&y->furnishings[bay][slot];
    if(mode!=F_INTERACT&&s->state!=Y_LOOSE&&s->state!=Y_HELD){
        defer_part(y,bay,slot,v,mode==F_IMPACT?2:1);return;
    }
    YardFurnitureMotion *m=motion(y,bay,slot,mode);if(!m)return;
    m->v=v;m->wr=fc(v.y*.15f-v.x*.11f,-4,4);m->wt=fc(v.z*.13f-v.y*.08f,-4,4);m->quiet=0;
    m->recent=(uint16_t)y->furnitureTick;m->priority=(uint8_t)(mode==F_INTERACT?3:mode==F_IMPACT?2:1);priority_changed(y);
}
static void release_one(Yard *y,int bay,int slot,Vec v){release_mode(y,bay,slot,v,F_RELEASE);}
void yard_furniture_hold(Yard *y,int bay,int slot){
    YardFurnitureMotion *m=motion(y,bay,slot,F_INTERACT);if(!m)return;
    m->v=(Vec){0};m->wr=m->wt=0;m->quiet=0;m->recent=(uint16_t)y->furnitureTick;m->priority=3;
    y->furnishings[bay][slot].state=Y_HELD;y->furnitureDirty[bay]=1;priority_changed(y);
}
void yard_furniture_throw(Yard *y,int bay,int slot,Vec v){
    YardFurnitureMotion *m=motion(y,bay,slot,F_INTERACT);if(!m)return;
    y->furnishings[bay][slot].state=Y_LOOSE;m->v=v;m->quiet=0;m->recent=(uint16_t)y->furnitureTick;m->priority=3;
    y->furnitureDirty[bay]=1;priority_changed(y);
}
void yard_furniture_release(Yard *y,int bay,Vec v){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return;
    for(int i=0;i<r->count;i++)if(y->furnishings[bay][i].state==Y_FIXED)release_one(y,bay,i,v);
}
static int damage_part(Yard *y,int bay,int slot,float amount,Vec v,int mode){
    YardFurnishing f;if(amount<=0||!furniture_collider_at(y,bay,slot,&f)||f.state==Y_SPENT)return 0;
    YardFurnitureState *s=&y->furnishings[bay][slot];int damage=s->damage+(int)ceilf(amount*255);
    if(damage>=255){
        changed(y,bay,slot);if(s->state==Y_REST)rest_remove(y,bay,slot);if(s->state==Y_FALL)pending_remove(y,bay,slot);
        forget_motion(y,s);store_pose(s,f.p,f.roll,f.tilt);s->state=Y_SPENT;s->damage=255;y->score+=10;
    }else{release_mode(y,bay,slot,v,mode);s->damage=(uint8_t)damage;}
    yp_react(y,f.p,YP_EVENT_FURNISHING,amount);return 1;
}
int yard_furniture_damage(Yard *y,int bay,int slot,float amount,Vec v){return damage_part(y,bay,slot,amount,v,F_INTERACT);}
void yard_furniture_support_changed(Yard *y,int bay){
    if((unsigned)bay>=(unsigned)y->count)return;
    y->furnitureDirty[bay]=1;y->furnitureSupportDirty[bay/32]|=1u<<(bay&31);
    int group=y->body[bay].group;if(group>=0){const Facade *g=y->building+group;if(bay+g->width<g->end)y->furnitureDirty[bay+g->width]=1;}
}
static int alive_support(const Yard *y,unsigned id){return yard_support_alive(y,id);}
static void dependencies(Yard *y,int bay){
    const YFurnitureRecipe *r=recipe(y,bay);if(!r)return;
    const Piece *b=y->body+bay;const Facade *g=y->building+b->group;int row=(bay-g->first)/g->width;
    for(int slot=0;slot<r->count;slot++){
        YardFurnitureState *s=&y->furnishings[bay][slot];if(s->state!=Y_FIXED)continue;
        const YFurniturePart *p=part(y,bay,slot);uint64_t parents=p->parents|((uint64_t)p->parentsHi<<32);int lost=b->state!=Y_FIXED;
        if(parents){for(int a=0;a<slot&&!lost;a++)if((parents&(UINT64_C(1)<<a))&&y->furnishings[bay][a].state!=Y_FIXED)lost=1;}
        else if(row || p->mount){
            YardFurnishing f;collider_at(y,bay,slot,p,&f);int support=0;
            float expected=p->mount?3*(row+1):3*row;
            float floor=yard_floor_below(y,f.p,(Vec){0},expected+.035f,&support);
            if(floor<expected-.04f)lost=1;
        }
        if(lost)release_one(y,bay,slot,(Vec){0});
    }
    y->furnitureDirty[bay]=0;
}
static void wake_supports(Yard *y){
    for(unsigned word=0;word<(Y_BODIES+31)/32;word++){
        uint32_t dirty=y->furnitureSupportDirty[word];if(!dirty)continue;
        y->furnitureSupportDirty[word]=0;
        while(dirty){
            unsigned bit=(unsigned)__builtin_ctz(dirty),bay=word*32+bit;dirty&=dirty-1;
            if(bay>=Y_BODIES)continue;
            for(unsigned node=y->furnitureSupportHead[bay];node;){
                unsigned id=node-1;node=y->furnitureSupportNext[id];
                int owner=(int)(id/Y_FURNITURE_SLOTS),slot=(int)(id%Y_FURNITURE_SLOTS);
                YardFurnitureState *s=&y->furnishings[owner][slot];y->furnitureWakeWork++;
                if(s->state==Y_REST&&!alive_support(y,s->support))release_one(y,owner,slot,(Vec){0});
            }
        }
    }
}
/* A quiet street has no dependency flags. Read only live bays, accepting
   any nonzero byte. Leave the ordered walk and its cursor untouched when
   there is work, including after the interior releases another fitting. */
static int dependencies_pending(const Yard *y){
    int i=0;
    for(;i+4<=y->count;i+=4){
        uint32_t flags;memcpy(&flags,y->furnitureDirty+i,sizeof flags);
        if(flags)return 1;
    }
    for(;i<y->count;i++)if(y->furnitureDirty[i])return 1;
    return 0;
}
static void dependency_work(Yard *y){
    /* Parent chains are local and ordered within each authored recipe.
       Limit rooms inspected in detail, keeping a fair cursor across a
       large simultaneous collapse. The first-person room goes first. */
    int current=y->interior;
    if(current>=0&&current<y->count&&y->furnitureDirty[current]){dependencies(y,current);y->furnitureDependencyWork++;}
    if(!dependencies_pending(y))return;
    int bay=y->furnitureDependencyCursor%y->count;
    for(int n=0;n<y->count&&y->furnitureDependencyWork<Y_FURNITURE_DEPEND;n++){
        int next=bay+1;if(next==y->count)next=0;
        if(y->furnitureDirty[bay]){
            dependencies(y,bay);y->furnitureDependencyWork++;y->furnitureDependencyCursor=next;
        }
        bay=next;
    }
}
static void admit_pending(Yard *y){
    if(!y->furniturePendingCount)return;
    /* Scores for untouched active slots stay exact for this pass: camera,
       tick, target/hook and motion poses cannot change until it returns.
       Keep the global minimum cache and its ordered scan, but avoid
       redoing every slot's soft-float score after each accepted entrant.
       Eviction and every slot assignment invalidate only that slot. */
    FurniturePriorityMemo memo;priority_open(&memo,y);
    uint64_t attempted[Y_BODIES]={0};
    enum { WORDS=(Y_BODIES+31)/32 };
    unsigned scores[Y_BODIES];uint8_t selected[Y_BODIES];
    uint32_t dirty[WORDS]={0},ready[WORDS]={0};
    int16_t winner[WORDS];
    unsigned words=(unsigned)(y->count+31)/32;
    for(int bay=0;bay<y->count;bay++)if(y->furniturePending[bay])dirty[bay>>5]|=1u<<(bay&31);
    /* Only the attempted bay and any evicted parts' bays can change their
       front candidate during this pass. Keep a winner for each 32-bay block.
       Process dirty candidates, then compare the block winners in bay order
       so ties still select the lowest bay even after cross-block evictions. */
    memset(winner,255,sizeof winner);
    while(y->furnitureAttempts<Y_FURNITURE_ADMIT){
        int bestBay=-1;unsigned best=0;
        for(unsigned word=0;word<words;word++){
            if(dirty[word]){
                for(uint32_t bits=dirty[word];bits;bits&=bits-1){
                    unsigned bit=(unsigned)__builtin_ctz(bits);
                    int bay=(int)(word*32+bit);
                    uint64_t mask=y->furniturePending[bay]&~attempted[bay];
                    if(!mask){ready[word]&=~(1u<<bit);continue;}
                    int slot=(int)__builtin_ctzll(mask);
                    if(y->target==bay&&y->targetPart>=0&&(mask&(UINT64_C(1)<<y->targetPart)))slot=y->targetPart;
                    if(y->hook==bay&&y->hookPart>=0&&(mask&(UINT64_C(1)<<y->hookPart)))slot=y->hookPart;
                    if((ready[word]&(1u<<bit))&&selected[bay]==slot)continue;
                    const YardFurnitureState *s=&y->furnishings[bay][slot];
                    Vec p=y->furniturePendingStored[bay]&(UINT64_C(1)<<slot)?(Vec){s->x/64.f,s->y/64.f,s->z/64.f}:y->body[bay].p;
                    unsigned priority=y->furnitureSupportNext[bay*Y_FURNITURE_SLOTS+slot]>>14;
                    scores[bay]=furniture_priority(y,p,bay,slot,priority,y->furniturePendingBorn[bay]);
                    selected[bay]=(uint8_t)slot;ready[word]|=1u<<bit;
                }
                int local=-1;
                for(uint32_t bits=ready[word];bits;bits&=bits-1){
                    int bay=(int)(word*32+(unsigned)__builtin_ctz(bits));
                    if(local<0||scores[bay]>scores[local])local=bay;
                }
                winner[word]=(int16_t)local;dirty[word]=0;
            }
            int bay=winner[word];
            if(bay>=0&&(bestBay<0||scores[bay]>best)){best=scores[bay];bestBay=bay;}
        }
        if(bestBay<0)break;
        int bestSlot=selected[bestBay];dirty[bestBay>>5]|=1u<<(bestBay&31);
        attempted[bestBay]|=UINT64_C(1)<<bestSlot;y->furnitureAttempts++;
        Vec v=pending_speed(y,bestBay,bestSlot);
        if(!(y->furniturePendingStored[bestBay]&(UINT64_C(1)<<bestSlot))&&
           (y->body[bestBay].state==Y_FALL||y->body[bestBay].state==Y_LOOSE))v=y->body[bestBay].v;
        YardFurnitureMotion *m=motion_tracked(y,bestBay,bestSlot,F_RELEASE,dirty,&memo);if(!m)continue;
        m->v=v;m->wr=fc(v.y*.15f-v.x*.11f,-4,4);m->wt=fc(v.z*.13f-v.y*.08f,-4,4);
    }
}
static int ray_axis(float d,float r,float v,float *lo,float *hi){
    if(fabsf(v)<.00001f)return fabsf(d)<=r;
    float a=(d-r)/v,b=(d+r)/v;if(a>b){float c=a;a=b;b=c;}
    if(a>*lo)*lo=a;
    if(b<*hi)*hi=b;
    return *hi>=*lo;
}
/* Reject detached parts before decoding their recipe or rotating their box.
   Every authored half extent stays within Y_FURNITURE_RADIUS after rotation;
   7/4 times that radius encloses the resulting AABB. Q6 position and Q12
   direction error get a further 1/8 metre margin. The final ray test remains
   unchanged, including its ordered tie handling. */
static int changed_ray_near(const Yard *y,const YardFurnitureState *s,int bay,int slot,
        const int32_t eye[3],const int32_t aim[3],int reach){
    int64_t x=s->x,z=s->z;int64_t h=s->y;
    int radius=Y_FURNITURE_RADIUS*112+8;
    if(s->state==Y_FALL&&!(y->furniturePendingStored[bay]&(UINT64_C(1)<<slot))){
        const Piece *b=y->body+bay;const Facade *g=y->building+b->group;
        x=yard_trunc_scaled(b->p.x,6);h=yard_trunc_scaled(b->p.y,6);z=yard_trunc_scaled(b->p.z,6);
        int extra=yard_trunc_scaled(g->depth+4,6);radius+=extra;reach+=extra;
    }
    if(s->state==Y_LOOSE && s->support && s->support<=Y_FURNITURE_ACTIVE){
        const Vec p=y->furnitureMotion[s->support-1].p;
        if(!(fabsf(p.x)<1000000)||!(fabsf(p.y)<1000000)||!(fabsf(p.z)<1000000))return 1;
        x=yard_trunc_scaled(p.x,6);h=yard_trunc_scaled(p.y,6);z=yard_trunc_scaled(p.z,6);
    }
    x-=eye[0];h-=eye[1];z-=eye[2];
    if(x>reach||x< -reach||h>reach||h< -reach||z>reach||z< -reach)return 0;
    const int limit=radius*4200;
    int32_t dx=(int32_t)x,dy=(int32_t)h,dz=(int32_t)z;
    int32_t a=dy*aim[2]-dz*aim[1],b=dz*aim[0]-dx*aim[2],c=dx*aim[1]-dy*aim[0];
    return a>=-limit&&a<=limit&&b>=-limit&&b<=limit&&c>=-limit&&c<=limit;
}
/* The ARM9 route measurement did not improve with this prefilter. Keep
   its previous query path while using the cheaper host-verified traversal
   on the floating-point native ports. Test builds can inspect its bounds. */
#if !defined(GH_HANDHELD_DS) || defined(GH_RECIPE_RAY_TEST)
typedef struct { int32_t middle[3],direction[3],distance[3];int valid; } FurnitureRecipeRay;
static int recipe_coordinate(Vec p,uint32_t exclusive){
    uint32_t bits[3];memcpy(bits,&p,sizeof bits);
    return (bits[0]&0x7fffffffu)<exclusive&&(bits[1]&0x7fffffffu)<exclusive&&(bits[2]&0x7fffffffu)<exclusive;
}
static FurnitureRecipeRay recipe_ray_begin(Vec eye,Vec aim,float reach){
    FurnitureRecipeRay ray={0};uint32_t limit;memcpy(&limit,&reach,sizeof limit);
    /* Do these camera-wide guards and endpoints once per ray, using the
       IEEE magnitude order already used by the native broad phases. This
       rejects NaN/infinity without repeated DS soft-float comparisons. */
    if((limit&0x7fffffffu)>0x43000000u||((limit&0x80000000u)&&(limit&0x7fffffffu))||
       !recipe_coordinate(aim,0x3f800001u)||!recipe_coordinate(eye,0x47000000u))return ray;
    Vec end={eye.x+aim.x*reach,eye.y+aim.y*reach,eye.z+aim.z*reach};
    int32_t begin[3]={yard_trunc_scaled(eye.x,9),yard_trunc_scaled(eye.y,9),yard_trunc_scaled(eye.z,9)};
    int32_t finish[3]={yard_trunc_scaled(end.x,9),yard_trunc_scaled(end.y,9),yard_trunc_scaled(end.z,9)};
    for(int axis=0;axis<3;axis++){
        ray.middle[axis]=begin[axis]+finish[axis];ray.direction[axis]=finish[axis]-begin[axis];
        ray.distance[axis]=ray.direction[axis]<0?-ray.direction[axis]:ray.direction[axis];
    }
    ray.valid=1;return ray;
}
static FurnitureRecipeRay recipe_ray(const Facade *g,const Piece *b,const FurnitureRecipeRay *world){
    FurnitureRecipeRay ray={0};
    /* Authored Q9 boxes are immutable. A fixed, unturned bay needs no
       world-space furnishing decode to reject a definite ray miss. Keep
       all large/nonfinite or unauthored orientations on the original path.
       Sixteen Q9 units cover endpoint/origin truncation and cancellation
       near +/-32768 in the original world-space add/subtract operations.
       The slab's |direction|<.00001 parallel rule adds less than one Q9
       unit over the guarded 128-metre segment. All survivors retain the
       original world-space arithmetic below. */
    if(!world->valid||b->roll||b->tilt||g->side< -1||g->side>1||(g->front!=1&&g->front!=-1)||
       !recipe_coordinate(b->p,0x47000000u))return ray;
    ray=*world;
    ray.middle[0]-=2*yard_trunc_scaled(b->p.x,9);ray.middle[1]-=2*yard_trunc_scaled(b->p.y,9);ray.middle[2]-=2*yard_trunc_scaled(b->p.z,9);
    if(g->side){
        int x=ray.middle[0];ray.middle[0]=ray.middle[2];ray.middle[2]=g->side>0?-x:x;
        x=ray.direction[0];ray.direction[0]=ray.direction[2];ray.direction[2]=g->side>0?-x:x;
        x=ray.distance[0];ray.distance[0]=ray.distance[2];ray.distance[2]=x;
    }
    if(g->front<0){ray.middle[2]=-ray.middle[2];ray.direction[2]=-ray.direction[2];}
    return ray;
}
static int recipe_ray_near(const FurnitureRecipeRay *ray,const YFurniturePart *part){
    if(!ray->valid)return 1;
    int32_t d[3],r[3];
    for(int axis=0;axis<3;axis++){
        d[axis]=2*(int32_t)part->p[axis]-ray->middle[axis];r[axis]=2*((int32_t)part->r[axis]+16);
        int32_t span=r[axis]+ray->distance[axis];if(d[axis]< -span||d[axis]>span)return 0;
    }
    /* Separating axes for the finite ray segment and the expanded box.
       These only reject; every survivor still uses the unchanged float
       slabs below, preserving nearest-hit distances and ordered ties. */
    for(int axis=0;axis<3;axis++){
        int a=(axis+1)%3,b=(axis+2)%3;
        int64_t cross=(int64_t)d[a]*ray->direction[b]-(int64_t)d[b]*ray->direction[a];
        int64_t span=(int64_t)r[a]*ray->distance[b]+(int64_t)r[b]*ray->distance[a];
        if(cross< -span||cross>span)return 0;
    }
    return 1;
}
#endif
float yard_furniture_trace(const Yard *y,Vec eye,Vec aim,float best,int *bay,int *slot){
    /* Fixed furniture is queried only in intersected rooms. Detached pieces
       are queried by identity, even after being thrown into another street. */
    YardRayQuery fixed;yard_fixed_ray_query(y,eye,aim,best,&fixed);
#ifndef GH_HANDHELD_DS
    FurnitureRecipeRay rayWorld={0};int rayReady=0;
#endif
    for(int i=0;i<y->count;i++){
        const Piece *b=y->body+i;if(b->kind!=Y_ROOM||b->state!=Y_FIXED)continue;
        if(b->group>=0&&(!(fixed.mask&(1u<<b->group))||i<fixed.first[b->group]||i>=fixed.end[b->group]))continue;
        float lo=0,hi=best;
        if(!ray_axis(b->p.x-eye.x,b->r.x+.5f,aim.x,&lo,&hi)||!ray_axis(b->p.z-eye.z,b->r.z+.5f,aim.z,&lo,&hi)||!ray_axis(b->p.y-eye.y,b->r.y+1.5f,aim.y,&lo,&hi))continue;
        const YFurnitureRecipe *r=recipe(y,i);if(!r)continue;
#ifndef GH_HANDHELD_DS
        if(!rayReady){rayWorld=recipe_ray_begin(eye,aim,best);rayReady=1;}
        FurnitureRecipeRay ray=recipe_ray(y->building+b->group,b,&rayWorld);
#endif
        for(int a=0;a<r->count;a++)if(y->furnishings[i][a].state==Y_FIXED){
#ifndef GH_HANDHELD_DS
            const YFurniturePart *part=furnitureParts+furnitureIndices[r->first+a];
            if(!recipe_ray_near(&ray,part))continue;
            YardFurnishing f;collider_at(y,i,a,part,&f);Vec extent=yard_furniture_bounds(&f);lo=0;hi=best;
#else
            YardFurnishing f;collider_at(y,i,a,furnitureParts+furnitureIndices[r->first+a],&f);Vec extent=yard_furniture_bounds(&f);lo=0;hi=best;
#endif
            if(ray_axis(f.p.x-eye.x,extent.x,aim.x,&lo,&hi)&&ray_axis(f.p.y-eye.y,extent.y,aim.y,&lo,&hi)&&ray_axis(f.p.z-eye.z,extent.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
        }
    }
    float length2=aim.x*aim.x+aim.y*aim.y+aim.z*aim.z;
    int coarse=best>=0&&best<=128&&length2>.99f&&length2<1.01f&&
        fabsf(eye.x)<1000000&&fabsf(eye.y)<1000000&&fabsf(eye.z)<1000000;
    int32_t eq[3]={0},aq[3]={0};int reach=0;
    if(coarse){
        eq[0]=yard_trunc_scaled(eye.x,6);eq[1]=yard_trunc_scaled(eye.y,6);eq[2]=yard_trunc_scaled(eye.z,6);
        aq[0]=yard_trunc_scaled(aim.x,12);aq[1]=yard_trunc_scaled(aim.y,12);aq[2]=yard_trunc_scaled(aim.z,12);
        reach=yard_trunc_scaled(best*1.01f+Y_FURNITURE_RADIUS*2+1,6);
    }
    /* Deferred parts still attached to one bay have the same conservative
       broad bound. This read-only query cannot move their parent: test it
       once, then retain the original ordered per-part narrow phase. Stored
       pending poses and independent moving/resting parts never share it. */
    uint32_t tested[(Y_BODIES+31)/32]={0},accepted[(Y_BODIES+31)/32]={0};
    for(unsigned j=0;j<y->furnitureChangedCount;j++){
        unsigned id=y->furnitureChanged[j];int i=id/Y_FURNITURE_SLOTS,a=id%Y_FURNITURE_SLOTS;
        const YardFurnitureState *s=&y->furnishings[i][a];if(s->state==Y_FIXED||s->state==Y_SPENT||s->state==Y_HELD)continue;
        if(coarse){
            if(s->state==Y_FALL&&!(y->furniturePendingStored[i]&(UINT64_C(1)<<a))){
                unsigned word=(unsigned)i>>5;uint32_t bit=UINT32_C(1)<<(i&31);
                if(!(tested[word]&bit)){
                    tested[word]|=bit;
                    if(changed_ray_near(y,s,i,a,eq,aq,reach))accepted[word]|=bit;
                }
                if(!(accepted[word]&bit))continue;
            }else if(!changed_ray_near(y,s,i,a,eq,aq,reach))continue;
        }
        YardFurnishing f;Vec r;if(!furniture_collider_extent_at(y,i,a,&f,&r))continue;float lo=0,hi=best;
        if(ray_axis(f.p.x-eye.x,r.x,aim.x,&lo,&hi)&&ray_axis(f.p.y-eye.y,r.y,aim.y,&lo,&hi)&&ray_axis(f.p.z-eye.z,r.z,aim.z,&lo,&hi)&&hi>0&&lo<best){best=lo;*bay=i;*slot=a;}
    }return best;
}
static float mass(const YardFurnishing *f){static const float rho[]={2.4f,1.9f,1.1f,7.8f,2.5f,.65f,2.4f};return fmaxf(.035f,8*f->r.x*f->r.y*f->r.z*rho[f->material]);}
static int impact_part(Yard *y,int bay,int slot,const YardFurnishing *f,Vec p,Vec r,Vec *v,float weight){
    Vec z=yard_furniture_bounds(f);
    float px=r.x+z.x-fabsf(f->p.x-p.x),py=r.y+z.y-fabsf(f->p.y-p.y),pz=r.z+z.z-fabsf(f->p.z-p.z);
    if(px<=0||py<=0||pz<=0)return 0;
    float closing=px<=py&&px<=pz?v->x*(f->p.x<p.x?-1:1):py<=pz?v->y*(f->p.y<p.y?-1:1):v->z*(f->p.z<p.z?-1:1);
    if(closing>=3){
        float targetMass=mass(f),share=fminf(1,weight/(targetMass+.2f));
        damage_part(y,bay,slot,fminf(.72f,.14f+closing*.045f*sqrtf(fminf(8,weight))),
            (Vec){v->x*share*.55f,fmaxf(1,v->y*share*.55f),v->z*share*.55f},F_IMPACT);
        float brake=1-.25f*targetMass/(weight+targetMass);v->x*=brake;v->y*=brake;v->z*=brake;
    }
    return 1;
}
static int impact_moving(Vec v){
    /* Contact normals are coordinate axes and require closing speed >=3.
       An integer magnitude test avoids soft-float squares, and proves that
       a sufficiently braked body cannot affect any later candidate. */
    uint32_t bits[3];memcpy(bits,&v,sizeof bits);
    return (bits[0]&0x7fffffffu)>=0x40400000u||
           (bits[1]&0x7fffffffu)>=0x40400000u||
           (bits[2]&0x7fffffffu)>=0x40400000u;
}
void yard_furniture_impact(Yard *y,Vec p,Vec r,Vec *velocity,float weight,int skipBay,int skipSlot){
    if(!impact_moving(*velocity))return;
    /* A pool-pressure settlement can reuse the incoming part's motion slot
       during this impact. Keep its impulse local until identity is checked. */
    Vec v=*velocity;int checked=0;uint32_t lots=yard_impact_lots(y,p,r);
    for(int k=0;k<y->buildingCount&&checked<24;k++){
        if(!(lots&(1u<<k)))continue;
        const Facade *g=y->building+k;float half=(g->depth?g->depth:7)*.5f,width=g->width*1.5f;
        if(!g->standing || fabsf(p.x-g->x)>r.x+(g->side?half:width)+.5f ||
           fabsf(p.z-g->z)>r.z+(g->side?width:half)+.5f)continue;
        int low=yard_floor_int((p.y-r.y-4.5f)*(1.f/3)),high=yard_floor_int((p.y+r.y+1.5f)*(1.f/3));
        if(low<0)low=0;
        if(high>=g->standing)high=g->standing-1;
        for(int i=g->first+low*g->width;i<g->first+(high+1)*g->width&&checked<24;i++){
            const Piece *b=y->body+i;if(b->state!=Y_FIXED||fabsf(p.x-b->p.x)>r.x+b->r.x+.5f||fabsf(p.z-b->p.z)>r.z+b->r.z+.5f||fabsf(p.y-b->p.y)>r.y+3)continue;
            const YFurnitureRecipe *q=recipe(y,i);if(!q)continue;
            int local=!b->roll&&!b->tilt;
            int32_t x=(int32_t)((g->side?p.z-b->p.z:p.x-b->p.x)*512),
                z=(int32_t)((g->side?-g->side*(p.x-b->p.x):p.z-b->p.z)*g->front*512),
                h=(int32_t)((p.y-b->p.y)*512);
            int32_t rx=(int32_t)((g->side?r.z:r.x)*512)+2,rz=(int32_t)((g->side?r.x:r.z)*512)+2,ry=(int32_t)(r.y*512)+2;
            for(int a=0;a<q->count&&checked<24;a++){
                if((i==skipBay&&a==skipSlot)||y->furnishings[i][a].state!=Y_FIXED)continue;
                const YFurniturePart *part=furnitureParts+furnitureIndices[q->first+a];
                if(local){
                    int dx=part->p[0]-x,dz=part->p[2]-z,dy=part->p[1]-h;
                    if(dx< -rx-part->r[0]||dx>rx+part->r[0]||dz< -rz-part->r[2]||dz>rz+part->r[2]||dy< -ry-part->r[1]||dy>ry+part->r[1])continue;
                }
                YardFurnishing f;collider_at(y,i,a,part,&f);
                int hit=impact_part(y,i,a,&f,p,r,&v,weight);checked+=hit;
                if(hit&&!impact_moving(v))goto finished;
            }
        }
    }
    /* Merge nearby spatial buckets by stable changed rank, retaining the
       original hit order even when an impact wakes or settles a part. */
    if(y->furnitureRestCount&&checked<24){
        RestQuery q;rest_query(y,&q,p,r);int id;
        while(checked<24&&(id=rest_next(y,&q))>=0){
            int bay=id/Y_FURNITURE_SLOTS,slot=id%Y_FURNITURE_SLOTS;
            if(bay==skipBay&&slot==skipSlot)continue;
            YardFurnishing f;rest_collider(y,bay,slot,q.part,&f);
            int hit=impact_part(y,bay,slot,&f,p,r,&v,weight);checked+=hit;
            if(hit&&!impact_moving(v))break;
        }
    }
finished:
    if(skipBay>=0){
        const YardFurnitureState *s=&y->furnishings[skipBay][skipSlot];
        if(s->state!=Y_LOOSE || !s->support || &y->furnitureMotion[s->support-1].v!=velocity)return;
    }
    *velocity=v;
}
void yard_furniture_park(Yard *y,int first){
    for(int i=0;i<y->furnitureActive;i++)if(y->furnitureMotion[i].owner!=UINT16_MAX&&y->furnitureMotion[i].owner>=first)settle(y,i);
    /* Canonical REST records keep the existing compact town journal.
       This happens only when leaving a town, outside the collapse queue. */
    for(int bay=first;bay<y->count;bay++)while(y->furniturePending[bay]){
        int slot=(int)__builtin_ctzll(y->furniturePending[bay]);YardFurnishing f;
        if(furniture_collider_at(y,bay,slot,&f)){
            Vec r=yard_furniture_bounds(&f);int support=0;
            f.p.y=yard_floor_below(y,f.p,r,f.p.y-r.y+.03f,&support)+r.y;
            YardFurnitureState *s=&y->furnishings[bay][slot];pending_remove(y,bay,slot);
            store_pose(s,f.p,f.roll,f.tilt);s->state=Y_REST;s->support=(uint16_t)support;rest_add(y,bay,slot);
        }else pending_remove(y,bay,slot);
    }
    unsigned n=0;for(unsigned i=0;i<y->furnitureChangedCount;i++)if(y->furnitureChanged[i]/Y_FURNITURE_SLOTS<(unsigned)first)y->furnitureChanged[n++]=y->furnitureChanged[i];
    y->furnitureChangedCount=n;yard_furniture_reindex(y);
}
typedef YFPairBounds FurniturePairBounds;
static inline void furniture_pair_bounds(FurniturePairBounds *q,Vec p,Vec r){
    yf_pair_bounds(q,p,r);
}
static inline int furniture_pair_near(const FurniturePairBounds *a,const FurniturePairBounds *b){
    /* The dense pile on a collapsing floor has many common y intervals.
       Test both horizontal intervals together before testing height. */
    return ((a->low[2]<=b->high[2]) & (b->low[2]<=a->high[2]) &
            (a->low[0]<=b->high[0]) & (b->low[0]<=a->high[0])) &&
        a->low[1]<=b->high[1]&&b->low[1]<=a->high[1];
}
static inline int furniture_cell(float x){
#if defined(GH_HANDHELD_DS) && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    /* In this range every multiple of five is exact in binary32. Adjacent
       representable inputs differ by at least 4/5 of one quotient ULP,
       so division cannot round across an integer floor. Integer division
       by the constant five avoids four ARM9 soft divides per correction.
       Keep the old expression near underflow and outside the local range. */
    uint32_t bits;memcpy(&bits,&x,sizeof bits);
    unsigned magnitude=bits&0x7fffffffu;
    if(magnitude>=0x02000000u&&magnitude<0x4b800000u){
        int n=yard_floor_int(x);
        return n>=0?n/5:-((-n+4)/5);
    }
#endif
    return yard_floor_int(x/5);
}
/* Eviction preserves the exact pose at admission. On subsequent physics
   ticks, keep unsupported stored poses falling even when there is no room
   in the pair solver. Unstored fittings already ride their parent section.
   Rotate the starting bay so a busy street cannot starve the end of town. */
static void pending_gravity(Yard *y,float dt){
    if(!y->furniturePendingCount||!y->count)return;
    unsigned left=4*Y_FURNITURE_ADMIT;
    int bay=(int)((y->furnitureTick*11u)%(unsigned)y->count);
    for(int i=0;i<y->count&&left;i++,bay=bay+1==y->count?0:bay+1){
        uint64_t bits=y->furniturePendingStored[bay]&y->furniturePending[bay];
        while(bits&&left){
            int slot=__builtin_ctzll(bits);bits&=bits-1;
            YardFurnitureState *s=&y->furnishings[bay][slot];
            if(s->state!=Y_FALL)continue;
            --left;
            YardFurnishing f;Vec r;
            if(!furniture_collider_extent_at(y,bay,slot,&f,&r))continue;
            Vec v=pending_speed(y,bay,slot);
            float bottom=f.p.y-r.y;
            f.p.x+=v.x*dt;f.p.z+=v.z*dt;
            v.y-=20*dt;f.p.y+=v.y*dt;
            if(v.y<0){
                float floor=yard_floor_below(y,f.p,r,bottom+.035f,NULL);
                if(f.p.y-r.y<=floor){
                    f.p.y=floor+r.y;
                    v.y=v.y < -2.5f?-v.y*(f.material==YM_WOOD?.23f:.12f):0;
                    v.x*=.63f;v.z*=.63f;
                }
            }
            unsigned id=bay*Y_FURNITURE_SLOTS+slot;
            store_pose(s,f.p,f.roll,f.tilt);
            pending_velocity(y,bay,slot,v,y->furnitureSupportNext[id]>>14);
        }
    }
}
void yard_furniture_step(Yard *y,float dt){
    if(!y->furnitureTickOpen)yard_furniture_begin_tick(y);
    priority_changed(y);wake_supports(y);dependency_work(y);
    if(y->furniturePendingCount){admit_pending(y);pending_gravity(y,dt);}
    /* Wakes and deferred admissions can populate an initially empty pool.
       After those steps, skip clearing pair buffers if it is still empty. */
    if(!y->furnitureActive){y->furnitureTickOpen=0;return;}
    int16_t head[128]={0},next[Y_FURNITURE_ACTIVE];
    Vec bounds[Y_FURNITURE_ACTIVE],starts[Y_FURNITURE_ACTIVE];
    float inverseMass[Y_FURNITURE_ACTIVE],floors[Y_FURNITURE_ACTIVE];
    uint16_t identity[Y_FURNITURE_ACTIVE],supports[Y_FURNITURE_ACTIVE];uint8_t grounded[Y_FURNITURE_ACTIVE]={0};
    int cellX[Y_FURNITURE_ACTIVE],cellZ[Y_FURNITURE_ACTIVE];
#ifdef GH_HANDHELD_DS
    FurniturePairBounds pairBounds[Y_FURNITURE_ACTIVE];
#endif
    memset(identity,255,sizeof identity);
    for(int i=0;i<y->furnitureActive;i++){
        YardFurnitureMotion *m=y->furnitureMotion+i;if(m->owner==UINT16_MAX)continue;
        YardFurnitureState *s=&y->furnishings[m->owner][m->slot];if(s->state==Y_HELD)continue;
        YardFurnishing f;furniture_collider_at(y,m->owner,m->slot,&f);Vec r=yard_furniture_bounds(&f);float old=m->p.y-r.y;
        starts[i]=m->p;
        m->v.y-=20*dt;m->p.x+=m->v.x*dt;m->p.y+=m->v.y*dt;m->p.z+=m->v.z*dt;m->roll+=m->wr*dt;m->tilt+=m->wt*dt;
        f.roll=m->roll;f.tilt=m->tilt;if(m->wr||m->wt)r=yard_furniture_bounds(&f);
        int support=0;float floor=0;
        if(m->v.y<0){
            floor=yard_floor_below(y,m->p,r,old+.035f,&support);
            if(m->p.y-r.y<=floor){
                grounded[i]=1;floors[i]=floor;supports[i]=(uint16_t)support;m->p.y=floor+r.y;m->v.y=m->v.y < -2.5f?-m->v.y*(f.material==YM_WOOD?.23f:.12f):0;
                float drag=m->v.y>0?.63f:fmaxf(0,1-9*dt);m->v.x*=drag;m->v.z*=drag;m->wr*=drag;m->wt*=drag;
            }
        }
        float weight=mass(&f);
        yard_furniture_impact(y,m->p,r,&m->v,weight,m->owner,m->slot);
        if(m->owner!=f.owner||m->slot!=f.slot)continue;
        bounds[i]=r;inverseMass[i]=1/weight;identity[i]=(uint16_t)(m->owner*Y_FURNITURE_SLOTS+m->slot);
#ifdef GH_HANDHELD_DS
        furniture_pair_bounds(pairBounds+i,m->p,r);
#endif
        int x=furniture_cell(m->p.x),z=furniture_cell(m->p.z),checked=0,moved=0;
        for(int dz=-1;dz<=1&&checked<20;dz++)for(int dx=-1;dx<=1&&checked<20;dx++)for(int id=head[yf_hash(x+dx,z+dz)];id&&checked<20;id=next[id-1]){
            /* Only integrated, live slots enter these chains. All admissions
               finish before integration, and impacts wake fixed or resting
               pieces into the deferred queue only. Thus a chain member cannot
               be replaced until after this sweep. Pair impulses still update
               its cell and conservative bounds immediately. */
            if(cellX[id-1]!=x+dx||cellZ[id-1]!=z+dz)continue;
            checked++;
#ifdef GH_HANDHELD_DS
            if(!furniture_pair_near(pairBounds+i,pairBounds+id-1))continue;
#endif
            YardFurnitureMotion *a=y->furnitureMotion+id-1;
            if(yf_pair_motion(&m->p,&m->v,inverseMass[i],.15f,1,
                    &a->p,&a->v,inverseMass[id-1],.15f,1,r,bounds[id-1])){
                cellX[id-1]=furniture_cell(a->p.x);cellZ[id-1]=furniture_cell(a->p.z);moved=1;
#ifdef GH_HANDHELD_DS
                furniture_pair_bounds(pairBounds+i,m->p,r);
                furniture_pair_bounds(pairBounds+id-1,a->p,bounds[id-1]);
#endif
            }
        }
        cellX[i]=moved?furniture_cell(m->p.x):x;cellZ[i]=moved?furniture_cell(m->p.z):z;
        int hash=yf_hash(x,z);next[i]=head[hash];head[hash]=(int16_t)(i+1);
    }
    /* Evaluate quiet poses after all pairs, so a supported pile's small
       solver corrections do not keep earlier slots awake indefinitely. */
    for(int i=0;i<y->furnitureActive;i++){
        YardFurnitureMotion *m=y->furnitureMotion+i;if(m->owner==UINT16_MAX)continue;
        unsigned id=m->owner*Y_FURNITURE_SLOTS+m->slot;
        if(identity[i]!=id||y->furnishings[m->owner][m->slot].state!=Y_LOOSE)continue;
        float dx=m->p.x-starts[i].x,dy=m->p.y-starts[i].y,dz=m->p.z-starts[i].z;
        float quiet=m->v.x*m->v.x+m->v.z*m->v.z+m->wr*m->wr+m->wt*m->wt;
        if(quiet<.045f&&fabsf(m->v.y)<.75f&&dx*dx+dy*dy+dz*dz<.000625f){
            if(++m->quiet>=8){
                if(grounded[i]&&m->p.y-bounds[i].y<=floors[i]+.02f)settle_on(y,i,floors[i],supports[i],bounds[i]);
                else settle_pose(y,i,bounds[i]);
            }
        }else m->quiet=0;
    }
    y->furnitureTickOpen=0;
}
