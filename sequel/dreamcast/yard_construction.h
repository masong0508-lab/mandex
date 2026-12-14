#ifndef GH_YARD_CONSTRUCTION_H
#define GH_YARD_CONSTRUCTION_H
#include "yard.h"

/* Stable parts of one authored assembly. The aggregate member still owns
   its address, openings and load-bearing role; only these finite masks
   and detached transforms need to survive a streamed-town visit. */
enum { YC_PRIMARY, YC_EXTERIOR, YC_PLASTER, YC_FRAME, YC_ROOF };
enum { YC_PARTS=8 };
static inline const char *yard_construction_name(int slot,int part){
    if(slot==7||slot==8||(slot>=11&&slot<=14))
        return part<2?"CLADDING PANEL":part<4?"PLASTER PANEL":"FRAME MEMBER";
    if(slot==15)return part<2?"ROOF PANEL":"ROOF FRAME";
    if(slot>=1&&slot<=4)return "SUPPORT COLUMN";
    if(slot==5||slot==6)return "FRAME BEAM";
    if(slot==9||slot==10)return "WINDOW / SHUTTER";
    return "FLOOR SECTION";
}
static const uint8_t yard_construction_faces[6][4]={
    {0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}
};
static inline int yard_construction_wall(int slot){
    return slot==7||slot==8||(slot>=11&&slot<=14);
}
static inline int yard_construction_pitched(const Facade *g){
    int kind=yard_plan(g->plan).kind;
    return kind==YP_HOUSE||kind==YP_RETAIL;
}
static inline int yard_construction_count_from_base(const Facade *g,int slot){
    return yard_construction_wall(slot)||(slot==15&&yard_construction_pitched(g))?YC_PARTS:1;
}
/* The prompt and input share the same local-pull eligibility. Mission
   recalls keep their established priority; primary bays keep their old
   aggregate winch rather than advertising a secondary-component pull. */
static inline int yard_construction_target_layer(const Yard *y){
    if((y->express&&y->trainDown&&!y->delivered)||
       (y->job==Y_FOUNDRY&&!y->done&&(unsigned)y->weight<(unsigned)y->count&&
        y->body[y->weight].state!=Y_FIXED))return 0;
    if((unsigned)y->target>=(unsigned)y->count||y->targetPart>=0||
       (unsigned)y->targetMember>=Y_MEMBER_COUNT||(unsigned)y->targetLayer>=YC_PARTS)return 0;
    const Piece *b=y->body+y->target;
    return b->state==Y_FIXED&&(unsigned)b->group<(unsigned)y->buildingCount&&
        !(b->broken&(1u<<y->targetMember))&&!(b->layersBroken[y->targetMember]&(1u<<y->targetLayer))&&
        yard_construction_count_from_base(y->building+b->group,y->targetMember)>1;
}
typedef struct {float depth,length,angle,sine,cosine;} YardRoofSlope;
static inline const YardRoofSlope *yard_construction_roof_slope(float depth){
    /* Every part/bay of this roof shares its depth. Cache the exact input,
       retaining the original arithmetic for arbitrary restored layouts. */
    static YardRoofSlope cached={-1,0,0,0,1};
    if(cached.depth!=depth){
        cached.depth=depth;cached.length=sqrtf(depth*depth+.93f*.93f);
        cached.angle=atan2f(.93f,depth);
        cached.sine=sinf(cached.angle);cached.cosine=cosf(cached.angle);
    }
    return &cached;
}
static inline int yard_construction_partial(const Piece *b){
    return b->layersBroken[7]|b->layersBroken[8]|b->layersBroken[11]|
        b->layersBroken[12]|b->layersBroken[13]|b->layersBroken[14]|b->layersBroken[15];
}
static inline int yard_construction_count(const Facade *g,const Piece *b,int index,int slot){
    YardMember base;
    if(!g||!b||g->width<=0||!yard_member(g,b,index,slot,&base))return 0;
    return yard_construction_count_from_base(g,slot);
}
static inline Vec yard_construction_rotate(Vec p,float roll,float tilt){
    float sr=roll?sinf(roll):0,cr=roll?cosf(roll):1;
    float st=tilt?sinf(tilt):0,ct=tilt?cosf(tilt):1;
    float x=p.x*cr-p.y*sr,y=p.x*sr+p.y*cr;
    return (Vec){x,y*ct-p.z*st,p.z*ct+y*st};
}
typedef struct {float roll,tilt,sr,cr,st,ct;} YardRenderRotation;
enum { YC_RENDER_ROTATIONS=16,YC_RENDER_ROTATION_BYTES=YC_RENDER_ROTATIONS*sizeof(YardRenderRotation) };
static inline const YardRenderRotation *yard_construction_render_rotation(float roll,float tilt){
    static YardRenderRotation cache[YC_RENDER_ROTATIONS];
    static const YardRenderRotation identity={0,0,0,1,0,1};
    if(!roll&&!tilt)return &identity;
    union {float f;uint32_t u;} r={roll},t={tilt};
    unsigned key=(r.u^(r.u>>13)^(r.u>>28)^t.u^(t.u>>16)^(t.u>>28))&(YC_RENDER_ROTATIONS-1);
    YardRenderRotation *entry=cache+key;
    if(entry->roll!=roll||entry->tilt!=tilt){
        *entry=(YardRenderRotation){roll,tilt,roll?sinf(roll):0,roll?cosf(roll):1,
            tilt?sinf(tilt):0,tilt?cosf(tilt):1};
    }
    return entry;
}
static inline Vec yard_construction_render_turn(Vec p,const YardRenderRotation *rotation){
    float x=p.x*rotation->cr-p.y*rotation->sr,y=p.x*rotation->sr+p.y*rotation->cr;
    return (Vec){x,y*rotation->ct-p.z*rotation->st,p.z*rotation->ct+y*rotation->st};
}
/* Box bounds deliberately enclose a trapezoid: collision broad phases may
   reject against these before using the actual six convex face planes. */
static inline Vec yard_construction_bounds(const YardMember *m){
    if(m->restRoll||m->restTilt){
        YardBasis basis=yard_pose_basis(m->roll,m->tilt,m->restRoll,m->restTilt);
        return yard_basis_bounds(&basis,m->r);
    }
    if(!m->roll&&!m->tilt)return m->r;
    float sr=fabsf(sinf(m->roll)),cr=fabsf(cosf(m->roll));
    float st=fabsf(sinf(m->tilt)),ct=fabsf(cosf(m->tilt));
    float y=sr*m->r.x+cr*m->r.y;
    return (Vec){cr*m->r.x+sr*m->r.y,ct*y+st*m->r.z,st*y+ct*m->r.z};
}
/* Standard corner bits x=1,y=2,z=4, with a diagonal cut in the broad
   wall plane. Normal X/Z follows the thin unrotated half extent, so a
   detached panel keeps its shape while rotating in either renderer.
   A pair's seam runs from -.16 to +.16 of the original half width.
   The inner pair reverses that seam; neither pair has missing volume. */
static inline Vec yard_construction_corner(const YardMember *m,int corner){
    Vec p={(corner&1)?m->r.x:-m->r.x,(corner&2)?m->r.y:-m->r.y,
        (corner&4)?m->r.z:-m->r.z};
    if(m->shape>=YC_PANEL_LEFT&&m->shape<=YC_PANEL_RIGHT_REV){
        int normalX=m->r.x<m->r.z,horizontal=normalX?4:1;
        int left=m->shape==YC_PANEL_LEFT||m->shape==YC_PANEL_LEFT_REV;
        int reverse=m->shape==YC_PANEL_LEFT_REV||m->shape==YC_PANEL_RIGHT_REV;
        int upper=!!(corner&2);
        if((left&&(corner&horizontal)&&upper==reverse)||
           (!left&&!(corner&horizontal)&&upper!=reverse)){
            if(normalX)p.z*=13.f/29.f;else p.x*=13.f/29.f;
        }
    }
    return p;
}
static inline void yard_construction_vertices(const YardMember *m,Vec out[8]){
    if(m->restRoll||m->restTilt){
        YardBasis basis=yard_pose_basis(m->roll,m->tilt,m->restRoll,m->restTilt);
        for(int i=0;i<8;i++){
            Vec p=yard_basis_vector(&basis,yard_construction_corner(m,i));
            out[i]=(Vec){m->p.x+p.x,m->p.y+p.y,m->p.z+p.z};
        }
        return;
    }
    float sr=m->roll?sinf(m->roll):0,cr=m->roll?cosf(m->roll):1;
    float st=m->tilt?sinf(m->tilt):0,ct=m->tilt?cosf(m->tilt):1;
    for(int i=0;i<8;i++){
        Vec p=yard_construction_corner(m,i);
        float x=p.x*cr-p.y*sr,y=p.x*sr+p.y*cr;
        out[i]=(Vec){m->p.x+x,m->p.y+y*ct-p.z*st,m->p.z+p.z*ct+y*st};
    }
}
/* Callers scanning all children decode the aggregate member once. This
   preserves the same child recipe and live masks without repeated plan,
   opening and floor calculations for each visible/contacted child. */
static inline int yard_construction_part_from_base(const Facade *g,const Piece *b,int slot,int part,
    const YardMember *source,YardMember *out){
    if(!g||!b||!source||!out||g->width<=0||(unsigned)slot>=Y_MEMBER_COUNT||(unsigned)part>=YC_PARTS||
       (b->broken&(1u<<slot))||(b->layersBroken[slot]&(1u<<part)))return 0;
    YardMember base=*source;
    *out=base;out->fastener=YC_BOLT;
    if(yard_construction_wall(slot)){
        YardPlan plan=yard_plan(g->plan);
        int metal=plan.kind==YP_OFFICE||plan.kind==YP_INDUSTRIAL;
        int normalX=base.r.x<base.r.z;
        float half=normalX?base.r.x:base.r.z,span=normalX?base.r.z:base.r.x;
        float offset=normalX?base.p.x-b->p.x:base.p.z-b->p.z;
        float sign=offset<0?-1.f:1.f;
        float outer=fminf(.022f,half*.4f),inner=fminf(.014f,half*.3f);
        float normal=0,horizontal=0,width=span,height=base.r.y,vertical=0;
        if(part<4){
            int inside=part>=2,right=part&1;
            float thick=inside?inner:outer;
            normal=sign*(inside?-half+thick*.5f:half-thick*.5f);
            horizontal=(right?1.f:-1.f)*span*.42f;width=span*.58f;
            out->shape=(uint8_t)(inside?(right?YC_PANEL_RIGHT_REV:YC_PANEL_LEFT_REV):
                (right?YC_PANEL_RIGHT:YC_PANEL_LEFT));
            out->layer=(uint8_t)(inside?YC_PLASTER:YC_EXTERIOR);
            out->fastener=(uint8_t)(inside?YC_SCREW:YC_NAIL);
            out->material=inside?YM_CONCRETE:metal?YM_STEEL:YM_WOOD;
            out->color=inside?0xe4dfd2:base.color;
            half=thick*.5f;
        }else{
            normal=sign*(inner-outer)*.5f;half-=(outer+inner)*.5f;
            float plate=fminf(.075f,base.r.y*.32f);
            out->layer=YC_FRAME;out->material=metal?YM_STEEL:YM_WOOD;
            out->color=metal?0x78878c:0x9b7650;
            if(part<7){
                horizontal=(part-5)*span*.8f;width=fminf(.0375f,span*.16f);
                height-=plate*.5f;vertical=-plate*.5f;
            }else{height=plate*.5f;vertical=base.r.y-height;}
        }
        out->p.y+=vertical;out->r.y=height;
        if(normalX){out->p.x+=normal;out->p.z+=horizontal;out->r.x=half;out->r.z=width;}
        else{out->p.z+=normal;out->p.x+=horizontal;out->r.z=half;out->r.x=width;}
        return 1;
    }
    if(slot==15&&yard_construction_pitched(g)){
        /* The old roof underside is the top of the existing concrete deck.
           Ridge runs along bay U, so every neighbouring bay shares its
           height. Endpoints match the browser's authored roof recipe. */
        float depth=(g->depth?g->depth:7)*.5f,top=base.p.y-base.r.y;
        float length=0,angle=0,sine=0,cosine=1;
        if(part<6){
            const YardRoofSlope *profile=yard_construction_roof_slope(depth);
            length=profile->length;angle=profile->angle;sine=profile->sine;cosine=profile->cosine;
        }
        int slope=(part&1)?1:-1;
        out->p=b->p;out->p.y=top+.585f;
        out->color=yard_plan(g->plan).roof;out->material=YM_TILE;
        out->layer=YC_ROOF;out->fastener=YC_NAIL;
        float along=0,across=slope*depth*.5f;
        Vec r={1.53f,.0225f,length*.5f};
        if(part<6){
            out->roll=g->side?g->side*slope*angle:0;
            out->tilt=g->side?0:slope*angle;
            if(part>=2){
                along=part<4?-.95f:.95f;r.x=.05f;r.y=.07f;
                out->material=YM_WOOD;out->color=0x9b7650;out->layer=YC_FRAME;out->fastener=YC_BOLT;
            }
        }else{
            out->material=YM_WOOD;out->color=0x9b7650;out->layer=YC_FRAME;out->fastener=YC_BOLT;
            across=0;
            if(part==6){out->p.y=top+1.00f;r=(Vec){1.53f,.06f,.06f};}
            else{out->p.y=top+.18f;r=(Vec){.05f,.05f,depth};}
        }
        if(g->side){out->p.x-=g->side*across;out->p.z+=along;out->r=(Vec){r.z,r.y,r.x};}
        else{out->p.x+=along;out->p.z+=across;out->r=r;}
        if(part>=2&&part<6){
            Vec below=g->side?(Vec){.0925f*(g->side*slope*sine),-.0925f*cosine,0}:
                (Vec){0,-.0925f*cosine,-.0925f*(slope*sine)};
            out->p.x+=below.x;out->p.y+=below.y;out->p.z+=below.z;
        }
        return 1;
    }
    return part==0;
}
static inline int yard_construction_part(const Facade *g,const Piece *b,int index,int slot,int part,YardMember *out){
    if(!g||!b||!out||g->width<=0||(unsigned)slot>=Y_MEMBER_COUNT||(unsigned)part>=YC_PARTS||
       (b->layersBroken[slot]&(1u<<part)))return 0;
    YardMember base;if(!yard_member(g,b,index,slot,&base))return 0;
    return yard_construction_part_from_base(g,b,slot,part,&base,out);
}
/* Remove a dependent only after its complete set of bearings is gone.
   The graph is acyclic: skins -> ridge/rafters -> primary bay frame. */
static inline uint16_t yard_construction_support(const Facade *g,const Piece *b,int index,int slot,int part){
    (void)b;(void)index;
    if((unsigned)part>=YC_PARTS)return 0;
    if(yard_construction_wall(slot)){
        if(part<4)return (uint16_t)((1u<<5)|(1u<<((part&1)?6:4)));
        return part==7?(uint16_t)((1u<<4)|(1u<<5)|(1u<<6)):0;
    }
    if(slot==15&&yard_construction_pitched(g)){
        if(part<2)return (uint16_t)((1u<<(part+2))|(1u<<(part+4))|(1u<<6));
        if(part==6)return (uint16_t)((1u<<2)|(1u<<3)|(1u<<4)|(1u<<5));
    }
    return 0;
}
/* Intact skins hide their studs. Merge complementary halves for drawing
   while preserving their independent collision and damage identities.
   Once a skin is missing, draw the surviving actual prism and framing. */
static inline int yard_construction_render_from_base(const Facade *g,const Piece *b,int slot,int part,
    const YardMember *base,YardMember *out){
    if(yard_construction_wall(slot)){
        unsigned broken=b->layersBroken[slot],changed=broken|b->layersHurt[slot];
        if(part>=4&&!(broken&15u))return 0;
        if(part<4&&!(changed&(3u<<(part&~1)))){
            if(part&1)return 0;
            if(!yard_construction_part_from_base(g,b,slot,part,base,out))return 0;
            if(base->r.x<base->r.z){out->p.z=base->p.z;out->r.z=base->r.z;}
            else{out->p.x=base->p.x;out->r.x=base->r.x;}
            out->shape=YC_BOX;return 1;
        }
    }
    return yard_construction_part_from_base(g,b,slot,part,base,out);
}
static inline int yard_construction_render_part(const Facade *g,const Piece *b,int index,int slot,int part,YardMember *out){
    YardMember base;if(!yard_member(g,b,index,slot,&base))return 0;
    return yard_construction_render_from_base(g,b,slot,part,&base,out);
}
/* If the camera lies inside the wall rectangle, every ray to the far
   skin crosses the near opaque skin. Retain both at openings/edges, in
   the cavity, and after any local damage. The margin covers fixed-point
   rounding of both the camera and skin rectangle on the DS. */
static inline int yard_construction_hidden_skin(const Piece *b,int slot,const YardMember *base,Vec eye){
    if(!yard_construction_wall(slot)||b->state!=Y_FIXED||b->roll||b->tilt||
       b->layersBroken[slot]||b->layersHurt[slot])return -1;
    if(fabsf(eye.y-base->p.y)>=base->r.y-.02f)return -1;
    int normalX=base->r.x<base->r.z;
    float along=normalX?eye.z-base->p.z:eye.x-base->p.x;
    if(fabsf(along)>=(normalX?base->r.z:base->r.x)-.02f)return -1;
    float normal=normalX?eye.x-base->p.x:eye.z-base->p.z;
    if(fabsf(normal)<=(normalX?base->r.x:base->r.z)+.02f)return -1;
    float outward=normalX?base->p.x-b->p.x:base->p.z-b->p.z;
    return (normal<0)==(outward<0)?2:0;
}
#endif
