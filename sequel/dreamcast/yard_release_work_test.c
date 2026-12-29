/* Whole-bay release must preserve finite emissions and ownership while
   decoding each primary member only once. Keep the old release loop as
   an independent traversal oracle; all emission/admission code is real. */
#include "yard.h"
#include "yard_construction.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* The headers are already included: only yard.c's member decoder sees
   this wrapper. A plan lookup marks actual base-geometry work, including
   absent door/end-wall recipes, without changing any production method. */
static unsigned member_work;
static int measuring;
static YardPlan observed_plan(int id){
    if(measuring)member_work++;
    return yard_plan(id);
}
#define yard_plan observed_plan
#include "yard.c"
#undef yard_plan

static Yard initial,expected,actual;
static unsigned cases,old_work,new_work,worst_work;

static void reference_release(Yard *y,Piece *b,Vec velocity){
    const Facade *g=&y->building[b->group];
    int index=(int)(b-y->body);
    static const unsigned char slots[]={0,1,2,3,4,5,6,9,10,13,14,15};
    yf_begin_emission(&y->fragments);
    if(y->hook==index&&y->hookMember>=0){
        int slot=y->hookMember,part=y->hookLayer;YardMember m;
        if(yard_construction_part(g,b,index,slot,part,&m)){
            emit_member_part(y,b,slot,part,&m,velocity);
            b->layersBroken[slot]|=(uint16_t)(1u<<part);
        }
    }
    for(unsigned i=0;i<sizeof slots/sizeof *slots;i++){
        int slot=slots[i],count=yard_construction_count(g,b,index,slot);
        for(int part=0;part<count;part++){
            YardMember m;
            if(yard_construction_part(g,b,index,slot,part,&m))emit_member_part(y,b,slot,part,&m,velocity);
        }
        b->layersBroken[slot]=(uint16_t)((1u<<count)-1u);
    }
    yf_end_emission(&y->fragments);
    b->broken=(1u<<Y_MEMBER_COUNT)-1;
    yard_furniture_support_changed(y,(int)(b-y->body));
}

static unsigned compare_release(int bay){
    memcpy(&expected,&initial,sizeof expected);memcpy(&actual,&initial,sizeof actual);
    Vec velocity={2.125f,-7.75f,-3.375f};
    member_work=0;measuring=1;
    reference_release(&expected,expected.body+bay,velocity);
    measuring=0;unsigned before=member_work;
    member_work=0;measuring=1;
    release_structure(&actual,actual.body+bay,velocity);
    measuring=0;unsigned after=member_work;
    if(memcmp(&expected,&actual,sizeof actual)){
        const unsigned char *a=(const unsigned char *)&actual,*e=(const unsigned char *)&expected;
        size_t byte=0;while(byte<sizeof actual&&a[byte]==e[byte])byte++;
        fprintf(stderr,"release state mismatch case%u bay%d byte%zu actual%u expected%u\n",
            cases,bay,byte,a[byte],e[byte]);
        assert(0);
    }
    assert(actual.body[bay].broken==0x00ffffffu);
    assert(actual.fragments.count<=YF_CAP&&!actual.fragments.admissionDepth);
    old_work+=before;new_work+=after;if(after>worst_work)worst_work=after;cases++;
    return after;
}

static int fixture(int plan,int side,int location){
    memset(&initial,0,sizeof initial);YardPlan recipe=yard_plan(plan);
    int width=recipe.width,floors=3;
    initial.count=initial.homeCount=initial.bridge=width*floors;initial.buildingCount=1;
    Facade *g=initial.building;
    *g=(Facade){.first=0,.end=initial.count,.width=width,.standing=floors,
        .x=13.25f,.z=-21.375f,.plan=plan,.depth=recipe.depth,.front=1,.side=side};
    for(int i=0;i<initial.count;i++){
        int row=i/width,col=i%width;float across=3*(col-(width-1)*.5f);
        initial.body[i]=(Piece){.p={g->x+(side?0:across),row*3+1.5f,g->z+(side?across:0)},
            .r=side?(Vec){g->depth*.5f,1.5f,1.495f}:(Vec){1.495f,1.5f,g->depth*.5f},
            .kind=Y_ROOM,.state=Y_FIXED,.group=0,.material=YM_CONCRETE};
    }
    for(int i=0;i<Y_FURNITURE_ACTIVE;i++)initial.furnitureMotion[i].owner=UINT16_MAX;
    initial.held=initial.hook=initial.target=initial.heldPart=initial.hookPart=initial.targetPart=-1;
    initial.hookMember=initial.hookLayer=initial.heldFragment=initial.hookFragment=initial.targetFragment=-1;
    initial.interior=-1;initial.seed=0x75218c9bu;initial.time=12;initial.furnitureTick=720;
    initial.score=417;initial.events=0x205;initial.pull=.43f;
    initial.townJournal[0]=0x91;initial.townJournal[Y_TOWN_BYTES-1]=0x6b;
    int bay=location==0?0:location==1?width+width/2:initial.count-1;
    initial.eye=initial.body[bay].p;initial.eye.z-=6;initial.aim=(Vec){0,0,1};
    initial.fragments.clock=53;yf_focus(&initial.fragments,initial.eye,initial.aim);
    return bay;
}

static void fill_fragments(int mode){
    int n=mode==0?0:mode==1?YF_CAP-2:YF_CAP;
    for(int i=0;i<n;i++){
        Vec p={initial.eye.x+(i%5)*.07f,initial.eye.y,initial.eye.z+(i%7)*.11f};
        int slot=yf_spawn(&initial.fragments,p,(Vec){.17f,.12f,.21f},(Vec){.5f,-.7f,1},
            YM_BRICK,0x817263,(Vec){.2f,0,-.1f});
        assert(slot==i);
        initial.fragments.body[i].owner=UINT16_MAX;
        if(mode==3||((mode==2||mode==4)&&i%7==0))initial.fragments.body[i].state=3;
    }
    if(n){
        yf_pin(&initial.fragments,initial.fragments.body[n/2].serial);
        if(mode>=2){initial.heldFragment=0;initial.heldFragmentSerial=initial.fragments.body[0].serial;}
    }
}

static void geometry_matrix(void){
    unsigned variant=0;
    for(int plan=0;plan<YP_COUNT;plan++)for(int side=-1;side<=1;side++)for(int location=0;location<3;location++,variant++){
        int bay=fixture(plan,side,location);Piece *b=initial.body+bay;
        initial.building[0].front=variant&1?-1:1;
        b->roll=variant&1?.47f:0;b->tilt=variant&2?-.39f:0;
        b->state=variant&3?Y_FALL:Y_FIXED;b->material=(int)(variant%5);
        if(variant%4==1){
            b->broken=(1u<<2)|(1u<<9);b->layersBroken[13]=0x25;b->layersBroken[14]=0x82;b->layersBroken[15]=0x5a;
            b->layersHurt[13]=0xf7;b->memberDamage[5]=173;
        }else if(variant%4==2){
            b->layersBroken[7]=b->layersBroken[13]=0xff;b->layersHurt[15]=0x31;
        }else if(variant%4==3){b->broken=0x00ffffffu;b->layersBroken[13]=0xff;}
        int mode=(int)(variant%5);fill_fragments(mode);
        if(mode==4){initial.eye.x+=220;yf_focus(&initial.fragments,initial.eye,initial.aim);}
        if(variant%4){
            static const int members[]={7,13,15},parts[]={1,5,0};int selected=(int)(variant%3);
            initial.hook=bay;initial.hookMember=members[selected];initial.hookLayer=parts[selected];
        }
        /* Release through the production deferred furnishing path before
           whole-bay construction emits its fragments. */
        yard_furniture_release(&initial,bay,(Vec){1,-3,2});
        compare_release(bay);
    }
}

static void protected_hook(void){
    for(int mode=0;mode<=4;mode++)for(int selected=0;selected<3;selected++){
        fixture(YP_COTTAGE,-1,2);int bay=initial.building[0].end-initial.building[0].width;
        Piece *b=initial.body+bay;initial.eye=b->p;initial.eye.z-=6;
        yf_focus(&initial.fragments,initial.eye,initial.aim);
        b->state=Y_FALL;b->roll=.47f;b->tilt=-.39f;
        static const int members[]={7,13,15},parts[]={1,5,0};
        initial.hook=bay;initial.hookMember=members[selected];initial.hookLayer=parts[selected];
        fill_fragments(mode);uint32_t prior=initial.fragments.serial;
        if(mode==4){initial.eye.x+=220;yf_focus(&initial.fragments,initial.eye,initial.aim);}
        compare_release(bay);
        if(mode!=3){
            assert(actual.hook==-1&&actual.hookFragment>=0);
            const YFragment *f=actual.fragments.body+actual.hookFragment;
            assert(f->serial==prior+1&&f->serial==actual.hookFragmentSerial&&f->serial==actual.fragments.pinnedSerial);
            assert(f->owner==bay&&f->member==members[selected]&&f->part==parts[selected]);
        }
        if(mode>=2)assert(actual.fragments.body[0].state==3&&
            actual.fragments.body[0].serial==initial.fragments.body[0].serial);
    }
}

static void furniture_pressure(void){
    memset(&initial,0,sizeof initial);yard_enter_story(&initial,Y_NIGHT,(YardPad){.connected=1});
    int filled=0,heldBay=-1,heldSlot=-1;
    for(int bay=0;bay<initial.bridge&&filled<Y_FURNITURE_ACTIVE;bay++){
        YardFurnishing parts[Y_FURNITURE_SLOTS];int count=yard_furnishings(&initial,bay,parts);
        for(int slot=0;slot<count&&filled<Y_FURNITURE_ACTIVE;slot++){
            yard_furniture_throw(&initial,bay,slot,(Vec){2,-1,3});
            if(!filled){heldBay=bay;heldSlot=slot;}
            filled++;
        }
    }
    assert(filled==Y_FURNITURE_ACTIVE);yard_furniture_hold(&initial,heldBay,heldSlot);
    int bay=initial.building[1].end-1;Piece *b=initial.body+bay;
    b->state=Y_FALL;b->roll=-.37f;b->tilt=.28f;initial.eye=b->p;
    yf_focus(&initial.fragments,initial.eye,initial.aim);
    yard_furniture_release(&initial,bay,(Vec){1,-3,2});
    unsigned pending=initial.furniturePendingCount;
    compare_release(bay);
    assert(actual.furnishings[heldBay][heldSlot].state==Y_HELD);
    if(Y_MOTION_ACTIVE<Y_FURNITURE_ACTIVE+YF_CAP)assert(actual.furniturePendingCount>pending);
    else assert(actual.furniturePendingCount==pending);
}

static void work_bound(void){
    /* A top-floor cottage bay has nine primary members and three
       eight-child assemblies. The old path decodes 12 + 9 + 24 bases;
       one decode for each of its twelve member identities is sufficient. */
    int bay=fixture(YP_COTTAGE,0,2);Facade *g=initial.building;
    g->width=1;g->first=bay-1;g->end=bay+1;g->standing=2;
    unsigned before=old_work,work=compare_release(bay);
    assert(old_work-before==45);
    if(work>12){fprintf(stderr,"release work bound: %u base decodes, maximum12 (original45)\n",work);assert(0);}
    assert(worst_work<=13); /* one extra decode for a selected hook */
    printf("YARD_RELEASE_WORK_PASS %u exact full-world cases; base decodes%u->%u, top bay45->%u; hook,mask,capacity,pose,deferred continuity\n",
        cases,old_work,new_work,work);
}

int main(void){
    geometry_matrix();protected_hook();furniture_pressure();work_bound();return 0;
}
