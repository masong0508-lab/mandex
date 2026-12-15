/* Shared fixtures, not an output oracle: each backend below retains its
   own pre-change traversal, exact visibility and emitted-output recorder. */
#ifndef GH_YARD_FURNITURE_VIEW_TEST_H
#define GH_YARD_FURNITURE_VIEW_TEST_H
typedef struct { Vec eye;float yaw,pitch,cut;int bump,low,limit; } FurnitureTestCamera;
static unsigned visibility_cases,range_checks;
static unsigned compare_visibility(const char *name,FurnitureTestCamera view,int work);
static void visibility_start(int job){
    memset(&world,0,sizeof world);yard_enter_story(&world,job,(YardPad){.connected=1});
    world.fragments.count=0;memset(world.chips,0,sizeof world.chips);
}
static int visibility_bay(int bay,int state,int stored,Vec center){
    YardFurnishing all[Y_FURNITURE_SLOTS];int n=yard_furnishings(&world,bay,all);assert(n>0);
    world.furnitureChangedCount=0;world.furniturePendingStored[bay]=0;
    for(int s=0;s<n;s++){
        int value=state<0?s%6:state;
        world.furnishings[bay][s]=(YardFurnitureState){.state=(uint8_t)value,
            .x=(int32_t)(center.x*64),.y=(int16_t)(center.y*64),.z=(int32_t)(center.z*64),
            .roll=(int8_t)(s%7-3),.tilt=(int8_t)(s%5-2)};
        if(value==Y_FALL&&(stored||(state<0&&((s/6)&1))))world.furniturePendingStored[bay]|=UINT64_C(1)<<s;
        if(value==Y_LOOSE||value==Y_HELD){
            world.furnishings[bay][s].support=(uint16_t)(s+1);
            world.furnitureMotion[s]=(YardFurnitureMotion){.p=center,.roll=s*.07f,.tilt=-s*.03f,.owner=(uint16_t)bay,.slot=(uint8_t)s};
        }
        world.furnitureChanged[world.furnitureChangedCount++]=(uint16_t)(bay*Y_FURNITURE_SLOTS+s);
    }
    return n;
}
static void visibility_ranges(void){
    for(unsigned i=0;i<world.furnitureChangedCount;i++){
        unsigned id=world.furnitureChanged[i];int bay=(int)(id/Y_FURNITURE_SLOTS),slot=(int)(id%Y_FURNITURE_SLOTS);
        YardFurnishing f;if(!yard_furniture_at(&world,bay,slot,&f)||f.state==Y_FIXED||f.state==Y_SPENT)continue;
        int attached=f.state==Y_FALL&&!(world.furniturePendingStored[bay]&(UINT64_C(1)<<slot));
        YardFurnitureRange q;if(!yard_furniture_render_range(&world,bay,attached?-1:slot,&q))continue;
        float p[]={f.p.x,f.p.y,f.p.z};
        for(int a=0;a<3;a++)assert(p[a]>=q.lo[a]/128.f&&p[a]<=q.hi[a]/128.f);
        assert(f.r.x+f.r.y+f.r.z<=q.radius/128.f);range_checks++;
    }
}
static unsigned visibility_case(const char *name,FurnitureTestCamera v,int work){
    before=world;visibility_ranges();unsigned n=compare_visibility(name,v,work);visibility_cases++;return n;
}
static void visibility_work_cases(void){
    visibility_start(Y_NIGHT);int bay=world.building[0].first;
    world.body[bay].p=(Vec){0,1.5f,-250};world.body[bay].roll=.31f;world.body[bay].tilt=-.22f;
    world.body[bay].state=Y_FALL;
    FurnitureTestCamera view={.eye={0,1.8f,0},.bump=1,.low=1,.limit=1150};
    for(int state=Y_FALL;state<=Y_REST;state++)for(int stored=0;stored<2;stored++){
        visibility_bay(bay,state,stored,(Vec){0,1.5f,-250});
        assert(!visibility_case("definite invisible work",view,0));
    }
    /* Visible detached centres have no relationship to their remote owner. */
    visibility_bay(bay,-1,0,(Vec){0,1.5f,8});world.body[bay].p=(Vec){2000,-200,-2200};
    assert(visibility_case("remote owner live motion",view,-1)>0);
    for(int step=0;step<8;step++){
        for(int s=0;s<Y_FURNITURE_SLOTS;s++){
            world.furnitureMotion[s].p=(Vec){step&1?300.f:(s%3-1)*.7f,1.5f,8};
            /* The visual accessor follows this slot even after reuse. */
            world.furnitureMotion[s].owner=(uint16_t)(bay+1);world.furnitureMotion[s].slot=(uint8_t)(39-s);
        }
        world.furniturePendingStored[bay]^=UINT64_C(0xaaaaaaaaaa);
        view.yaw=(step-3)*.08f;view.pitch=(step%3-1)*.12f;
        visibility_case("motion reuse and pending mutation",view,-1);
    }
    world.furnitureChangedCount=1;world.furnishings[bay][0]=(YardFurnitureState){.state=Y_LOOSE,.x=0,.y=96,.z=512};
    world.furnitureMotion[0].p=(Vec){0,1.5f,-250};view.yaw=view.pitch=0;
    for(int invalid=0;invalid<2;invalid++){
        world.furnishings[bay][0].support=(uint16_t)(invalid?Y_FURNITURE_ACTIVE+1:0);
        assert(visibility_case("missing motion slot uses stored centre",view,-1)>0);
    }
}
static void visibility_support_cases(void){
    visibility_start(Y_NIGHT);int bay=world.building[0].first,support=bay+1;
    world.body[bay].p=(Vec){0,-200,8};world.body[bay].state=Y_REST;world.body[bay].support=support+1;
    world.body[support].state=Y_FIXED;world.body[support].p.y=0;
    visibility_bay(bay,Y_FALL,0,(Vec){0});
    FurnitureTestCamera view={.eye={0,2,0},.bump=1,.low=1,.limit=1150};
    assert(visibility_case("deferred support lifts remote owner",view,-1)>0);
    for(int pose=0;pose<12;pose++)for(int support_state=Y_FIXED;support_state<=Y_REST;support_state++){
        world.body[bay].roll=(pose-6)*.47f;world.body[bay].tilt=(pose%5-2)*.63f;
        world.body[support].state=support_state;world.body[support].p.y=pose%3==0?55:pose%3==1?-127.9f:0;
        view.eye.y=pose%3==0?57:2;
        visibility_case("support state height and rotated floor",view,-1);
    }
    world.body[support].state=Y_FIXED;world.body[support].p.y=0;view.eye.y=2;
    for(int identity=0;identity<3;identity++){
        world.body[bay].support=identity==0?0:identity==1?world.count+1:support+1;
        visibility_case("support identity mutation",view,-1);
    }
    for(int state=Y_FIXED;state<=Y_SPENT;state++){
        world.body[bay].state=state;visibility_case("owner finite state mutation",view,state==Y_REST?-1:0);
    }
}
static void visibility_orientation_cases(void){
    for(int job=0;job<Y_JOBS;job++){
        visibility_start(job);int bay=world.building[0].first;Facade *g=world.building+world.body[bay].group;
        for(int side=-1;side<=1;side++)for(int front=-1;front<=1;front+=2)for(int pose=0;pose<4;pose++){
            g->side=side;g->front=front;world.body[bay].state=pose==2?Y_REST:Y_FALL;
            world.body[bay].p=(Vec){-45.125f+pose*.003f,pose==2?-30:1.5f,22.375f};
            world.body[bay].roll=(pose-2)*.41f;world.body[bay].tilt=(pose%3-1)*.29f;
            visibility_bay(bay,-1,0,(Vec){-44.5f,1.5f,22});
            world.furnitureChanged[world.furnitureChangedCount++]=UINT16_MAX;
            FurnitureTestCamera v={.eye={-45,2,15},.yaw=(pose-1)*.17f,.pitch=(pose-2)*.11f,
                .cut=pose==3?.6f:0,.bump=pose&1,.low=pose&1,.limit=1150};
            visibility_case("jobs facade pose camera cutaway",v,-1);
            visibility_case("repeated frame",v,-1);
            v.limit=5;visibility_case("face saturation",v,-1);
        }
        /* Reuse the same facade/body address with different recipe sizes. */
        for(int plan=0;plan<YP_COUNT;plan++){
            YardPlan p=yard_plan(plan);g->plan=plan;g->width=p.width;g->depth=p.depth;g->first=bay;g->end=bay+p.width*p.floors;
            world.body[bay].p=(Vec){0,1.5f,8};visibility_bay(bay,Y_FALL,0,(Vec){0});
            visibility_case("recipe size identity mutation",(FurnitureTestCamera){.eye={0,2,0},.low=1,.limit=1150},-1);
        }
    }
}
static void visibility_edge_cases(void){
    visibility_start(Y_NIGHT);int bay=world.building[0].first;
    visibility_bay(bay,Y_LOOSE,0,(Vec){0,0,8});world.furnitureChangedCount=1;
    YardFurnishing f;assert(yard_furniture_at(&world,bay,0,&f));float r=f.r.x+f.r.y+f.r.z;
    static const float delta[]={-.015625f,-.000001f,0,.000001f,.015625f};
    static const float hx[]={2498/4096.f,1/(2*.82f),.921f},hy[]={1873/4096.f,192/(512*.82f),.691f};
    for(int edge=0;edge<10;edge++)for(int kind=0;kind<3;kind++)for(unsigned k=0;k<sizeof delta/sizeof *delta;k++){
        float d=delta[k];Vec p={0,0,8};
        if(edge==0)p.z=.18f-r+d;
        if(edge==1)p.z=.32f-r+d;
        if(edge==2)p.z=105+r+d;
        if(edge==3)p.z=155+r+d;
        if(edge==4)p.z=52+d;
        if(edge==5)p.z=-r+d;
        if(edge==6||edge==7)p.x=(edge==6?1:-1)*(8*hx[kind]+r*(kind==2?1.37f:1)+d);
        if(edge==8||edge==9)p.y=(edge==8?1:-1)*(8*hy[kind]+r*(kind==2?1.23f:1)+d);
        world.furnitureMotion[0].p=p;
        FurnitureTestCamera view={.eye={0},.bump=(int)(k&1),.low=kind&1,.limit=1150};
        visibility_case("near far frustum distance boundary",view,-1);
    }
    static const Vec origins[]={{-.00390625f,-.0078125f,.00390625f},{-4096.125f,4,8192.375f},{65535,12,-65535}};
    for(unsigned i=0;i<sizeof origins/sizeof *origins;i++)for(int pose=0;pose<6;pose++){
        Vec e=origins[i];world.furnitureMotion[0].p=(Vec){e.x+(pose-2)*1.1f,e.y+(pose%3-1)*.3f,e.z+8};
        visibility_case("fractional negative streamed camera",(FurnitureTestCamera){.eye=e,.yaw=(pose-3)*.29f,
            .pitch=(pose-2)*.13f,.low=pose&1,.limit=1150},-1);
    }
}
static void visibility_saturation_cases(void){
    visibility_start(Y_NIGHT);world.furnitureChangedCount=0;
    for(int bay=0;bay<world.count&&world.furnitureChangedCount<600;bay++){
        YardFurnishing all[Y_FURNITURE_SLOTS];int n=yard_furnishings(&world,bay,all);
        for(int slot=0;slot<n;slot++){
            world.furnishings[bay][slot]=(YardFurnitureState){.state=Y_REST,.x=0,.y=96,.z=640};
            world.furnitureChanged[world.furnitureChangedCount++]=(uint16_t)(bay*Y_FURNITURE_SLOTS+slot);
        }
    }
    assert(world.furnitureChangedCount>=600);
    /* Held candidates share zero priority; all others share equal distance. */
    for(unsigned i=0;i<world.furnitureChangedCount;i+=11){
        unsigned id=world.furnitureChanged[i];world.furnishings[id/Y_FURNITURE_SLOTS][id%Y_FURNITURE_SLOTS].state=Y_HELD;
    }
    for(int order=0;order<2;order++){
        for(int budget=0;budget<4;budget++){
            static const int limits[]={5,17,1150,3400};
            visibility_case("distance ties held priority saturated caches",(FurnitureTestCamera){.eye={0,2,0},
                .low=1,.bump=budget&1,.limit=limits[budget]},-1);
        }
        for(unsigned i=0;i<world.furnitureChangedCount/2;i++){
            unsigned j=world.furnitureChangedCount-1-i;uint16_t id=world.furnitureChanged[i];
            world.furnitureChanged[i]=world.furnitureChanged[j];world.furnitureChanged[j]=id;
        }
    }
}
static void visibility_fallback_cases(void){
    visibility_start(Y_NIGHT);int bay=world.building[0].first;Piece *b=world.body+bay;Facade *g=world.building+b->group;
    visibility_bay(bay,Y_FALL,0,(Vec){0});b->state=Y_FALL;b->p=(Vec){70000,1.5f,8};
    FurnitureTestCamera v={.eye={70000,2,0},.low=1,.limit=1150};
    YardFurnitureRange q;assert(!yard_furniture_render_range(&world,bay,-1,&q));
    visibility_case("finite numeric fallback",v,-2);
    b->p=(Vec){0,1.5f,8};v.eye.x=0;
    for(int transform=0;transform<3;transform++){
        g->side=transform==0?2:0;g->front=transform==1?3:transform==2?0:1;
        assert(!yard_furniture_render_range(&world,bay,-1,&q));visibility_case("nonstandard facade fallback",v,-2);
    }
    g->side=0;g->front=1;Piece saved=*b;
    static const float unsupported[]={INFINITY,-INFINITY,NAN,65536,-65538,1e30f};
    for(unsigned i=0;i<sizeof unsupported/sizeof *unsupported;i++){
        b->p.x=unsupported[i];assert(!yard_furniture_render_range(&world,bay,-1,&q));*b=saved;
        b->roll=unsupported[i];if(!isfinite(unsupported[i]))assert(!yard_furniture_render_range(&world,bay,-1,&q));*b=saved;
        b->state=Y_REST;b->support=bay+2;world.body[bay+1].state=Y_FIXED;world.body[bay+1].p.y=unsupported[i];
        assert(!yard_furniture_render_range(&world,bay,-1,&q));*b=saved;
    }
    visibility_bay(bay,Y_LOOSE,0,(Vec){0,1,8});
    for(unsigned i=0;i<sizeof unsupported/sizeof *unsupported;i++){
        world.furnitureMotion[0].p.z=unsupported[i];assert(!yard_furniture_render_range(&world,bay,0,&q));
    }
}
static void visibility_town_cases(void){
    for(int visit=0;visit<4;visit++){
        visibility_start(visit%Y_JOBS);int cell=visit&1?-15:12;
        world.eye=(Vec){cell*96.f,1.86f,visit*3*96.f+4};yard_update(&world,(YardPad){.connected=1},1);
        assert(world.count>world.homeCount);int bay=world.homeCount;
        while(bay<world.count&&!recipe(&world,bay))bay++;
        assert(bay<world.count);Vec p=world.body[bay].p;
        visibility_bay(bay,-1,0,p);
        visibility_case("rebuild and town address reuse",(FurnitureTestCamera){.eye={p.x,p.y+.3f,p.z-8},.low=1,.limit=1150},-1);
    }
}
static void visibility_recipe_bounds(void){
    /* Decode every authored row/column/roof recipe independently at the
       fast domain's numerical extremes, including a distant support plane. */
    for(int plan=0;plan<YP_COUNT;plan++)for(int side=-1;side<=1;side++)for(int front=-1;front<=1;front+=2){
        memset(&world,0,sizeof world);YardPlan p=yard_plan(plan);world.count=p.width*p.floors;world.buildingCount=1;
        world.building[0]=(Facade){.first=0,.end=world.count,.width=p.width,.plan=plan,.front=front,.side=side,.depth=p.depth};
        for(int bay=0;bay<world.count;bay++)for(int pose=0;pose<4;pose++){
            Piece *b=world.body+bay;int supporting=(bay+1)%world.count;
            world.body[supporting].state=Y_FIXED;world.body[supporting].p.y=pose==3?65530:0;
            *b=(Piece){.p={pose&1?65535.5f:-65535.5f,pose==3?-65535.f:1.5f,pose&2?-65535.25f:65535.25f},
                .state=pose==3?Y_REST:Y_FALL,.roll=pose==0?0:pose==1?1e20f:-2.31f,.tilt=pose==2?-.0000001f:2.71f,
                .support=pose==3?supporting+1:0,.group=0,.kind=Y_ROOM};
            const YFurnitureRecipe *r=recipe(&world,bay);assert(r);
            for(int slot=0;slot<r->count;slot++)world.furnishings[bay][slot].state=Y_FALL;
            YardFurnitureRange q;assert(yard_furniture_render_range(&world,bay,-1,&q));
            for(int slot=0;slot<r->count;slot++){
                YardFurnishing f;assert(yard_furniture_at(&world,bay,slot,&f));float center[]={f.p.x,f.p.y,f.p.z};
                for(int a=0;a<3;a++)assert(center[a]>=q.lo[a]/128.f&&center[a]<=q.hi[a]/128.f);
                assert(f.r.x+f.r.y+f.r.z<=q.radius/128.f);range_checks++;
            }
        }
    }
}
static void visibility_all_cases(void){
    visibility_work_cases();visibility_support_cases();visibility_orientation_cases();visibility_edge_cases();
    visibility_saturation_cases();visibility_fallback_cases();visibility_town_cases();visibility_recipe_bounds();
}
#endif
