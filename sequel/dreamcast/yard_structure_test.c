/* Exercise production member damage, load scheduling, falling sections and
   town journals directly, without a renderer or a replacement simulation. */
#include "yard.c"
#include <assert.h>
#include <stdio.h>

static Yard world;

static void frame(int width,int floors,int side){
    Yard *y=&world;memset(y,0,sizeof *y);y->count=y->homeCount=width*floors;y->buildingCount=1;
    y->held=y->heldPart=y->hook=y->hookPart=y->target=y->targetPart=y->targetMember=-1;
    y->eye=(Vec){0,1.86f,-12};y->job=Y_NIGHT;y->seed=1807;
    yp_defaults(y);yp_configure(y,0,0);yp_configure(y,1,0);
    Facade *g=y->building;*g=(Facade){.first=0,.end=y->count,.width=width,.standing=floors,
        .side=side,.front=-1,.depth=7,.plan=YP_CIVIC};
    for(int j=0;j<floors;j++)for(int i=0;i<width;i++){
        Vec p=city_axis(g,(Vec){3*(i-(width-1)*.5f),1.5f+j*3,0});
        y->body[j*width+i]=(Piece){.p=p,.r={side?3.5f:1.5f,1.5f,side?1.5f:3.5f},
            .kind=Y_ROOM,.state=Y_FIXED,.group=0,.material=YM_CONCRETE};
    }
}
static void break_member(int bay,int slot){
    Piece *b=world.body+bay;YardMember m;
    assert(yard_member(world.building+b->group,b,bay,slot,&m));
    assert(damage_member(&world,b,slot,&m,4,(Vec){0}));
    assert(b->broken&(1u<<slot));
}
static void bounded(void){
    assert(world.fragments.count<=YF_CAP&&world.furnitureActive<=Y_FURNITURE_ACTIVE);
    unsigned active=world.fragments.count;
    for(int i=0;i<world.furnitureActive;i++)active+=world.furnitureMotion[i].owner!=UINT16_MAX;
    assert(active<=Y_MOTION_ACTIVE);
}

static void actual_corner(void){
    for(int side=-1;side<=1;side++){
        frame(1,2,side);Facade *g=world.building;Piece *b=world.body;
        YardMember column[4];for(int q=0;q<4;q++)assert(yard_member(g,b,0,q+1,column+q));
        /* Stable indices retain the same physical corners when the facade
           turns. The graph reads the actual member the player damaged. */
        for(int q=0;q<4;q++){
            Vec local={(q&1)?1.27f:-1.27f,0,(q&2)?3.26f:-3.26f};local=city_axis(g,local);
            assert(fabsf(column[q].p.x-b->p.x-local.x)<.00001f);
            assert(fabsf(column[q].p.z-b->p.z-local.z)<.00001f);
        }
        break_member(0,1);assert(g->dirty==1);assert(!b->strain);
        structural_loads(&world,g);
        assert(b->state==Y_FIXED&&world.body[1].state==Y_FIXED);
        assert(b->memberDamage[2]==6&&b->memberDamage[3]==6&&!b->memberDamage[4]);
        assert(g->dirty==2&&fabsf(g->lean-.1f)<.00001f);
        structure(&world,g,1.f/60);assert(b->memberDamage[2]==6);
        for(int i=0;i<5;i++)structure(&world,g,1.f/60);
        assert(b->memberDamage[2]>6&&b->memberDamage[3]>6);bounded();
    }
    puts("YARD_STRUCTURE_CORNER_PASS actual rotated member, redistributed load, scheduled overload");
}

static void disconnected_wing(void){
    for(int hz=30;hz<=120;hz*=2){
        frame(4,3,0);Facade *g=world.building;
        detach(&world,world.body+2,(Vec){0});detach(&world,world.body+3,(Vec){0});
        for(int j=1;j<3;j++){break_member(j*4+1,5);break_member(j*4+1,6);}
        structural_loads(&world,g);assert(g->direction&&g->standing==3);
        for(int j=1;j<3;j++)for(int i=0;i<4;i++)assert(world.body[j*4+i].state==(i<2?Y_FIXED:Y_FALL));
        for(int n=0;n<hz/5;n++)structure(&world,g,1.f/hz);
        for(int j=1;j<3;j++)for(int i=0;i<4;i++){
            Piece *b=world.body+j*4+i;
            assert(fabsf(b->p.y-(1.5f+j*3-(i<2?0:.4f)))<.00003f);
            assert(fabsf(b->v.y-(i<2?0:-4))<.00002f);
        }
        /* A second cut is processed while the first wing is still falling;
           it cannot be hidden behind the existing fall animation/state. */
        for(int slot=1;slot<=6;slot++)break_member(8,slot);
        float falling=world.body[10].p.y;structure(&world,g,1.f/hz);
        assert(world.body[8].state!=Y_FIXED&&world.body[9].state==Y_FIXED);
        assert(world.body[10].p.y<falling&&g->standing==3);bounded();
    }
    puts("YARD_STRUCTURE_WING_PASS sound wing, independent gravity at 30/60/120Hz, new cut during fall");
}

static void impacted_core(void){
    frame(2,4,0);Facade *g=world.building;YardMember strip;
    g->plan=YP_COTTAGE;
    assert(yard_member(g,world.body+1,1,18,&strip));
    YardFurnishing f;assert(yard_furniture_at(&world,0,0,&f));
    yard_furniture_hold(&world,0,0);
    YardFurnitureState *rider=&world.furnishings[0][0];
    YardFurnitureMotion *motion=world.furnitureMotion+rider->support-1;
    motion->p=(Vec){strip.p.x,3+yard_furniture_bounds(&f).y+.15f,strip.p.z};
    yard_furniture_throw(&world,0,0,(Vec){0});
    for(int i=0;i<240;i++)yard_furniture_step(&world,1.f/60);
    assert(rider->state==Y_REST&&rider->support==1*Y_MEMBER_COUNT+18+1);
    detach(&world,world.body+3,(Vec){0});
    for(int bay=5;bay<=7;bay+=2){break_member(bay,5);break_member(bay,6);}
    structural_loads(&world,g);
    assert(world.body[5].state==Y_FALL&&world.body[7].state==Y_FALL);
    int ticks=0;
    while(!(world.body[1].broken&(1u<<17))&&ticks++<90)structure(&world,g,1.f/60);
    assert(ticks<90&&(world.body[1].broken&(1u<<17))&&(world.body[1].broken&(1u<<18)));
    assert(world.body[1].memberDamage[17]==255&&world.body[1].memberDamage[18]==255);
    yard_furniture_step(&world,1.f/60);
    assert(rider->state==Y_LOOSE);bounded();
    puts("YARD_STRUCTURE_IMPACT_PASS lower stair strips break and resting rider wakes");
}

/* Break only the west foundation. Advance the two frames in isolation so
   no projectile, loose car or secondary player action can touch the east. */
static void arcade_cascade(int hz,int speed){
    Yard *y=&world;memset(y,0,sizeof *y);yard_enter_story(y,Y_ARCADE,(YardPad){.connected=1});
    yp_configure(y,0,0);yp_configure(y,1,0);
    Facade *west=y->building,*east=west+1;
    assert(west->width==3&&east->standing==11&&east->end-east->first==33);
    Piece *left=y->body+west->end-west->width,*right=y->body+west->end-1;
    float span=right->p.x-left->p.x;
    for(int i=0;i<west->width;i++)detach(y,y->body+west->first+i,(Vec){speed,0,0});
    int contact=0,failure=0;
    for(int tick=1;tick<=3*hz;tick++){
        structure(y,west,1.f/hz);structure(y,east,1.f/hz);
        if(!speed&&tick==hz/2){
            /* A symmetric loss folds the two sides in opposite directions. */
            assert(left->state==Y_FALL&&right->state==Y_FALL);
            assert(left->roll<-.03f&&right->roll>.03f&&right->p.x-left->p.x<span-.4f);
        }
        for(int i=east->first;i<east->end;i++)if(y->body[i].strain>0&&!contact)contact=tick;
        if(east->standing<11&&!failure)failure=tick;
    }
    assert(!west->standing&&!west->direction&&!east->direction);
    assert(y->progress==(speed==16?3:1));
    if(speed>0)assert(contact>hz/4);
    else assert(!contact);
    if(speed==16)assert(failure>contact&&east->standing==0);
    else assert(!failure&&east->standing==11);
    for(int i=east->first;i<east->end;i++){
        Piece *b=y->body+i;
        assert((b->state==Y_FIXED)==(speed!=16));
        if(speed<=0){
            assert(!b->broken);
            for(int k=0;k<Y_MEMBER_COUNT;k++)assert(!b->memberDamage[k]);
        }
    }
    bounded();
}

static void persisted_fall(void){
    Yard *y=&world;memset(y,0,sizeof *y);yard_enter_story(y,Y_NIGHT,(YardPad){.connected=1});
    yp_configure(y,0,0);yp_configure(y,1,0);
    y->eye=(Vec){288,1.86f,4};country_stream(y);
    int id=-1;
    for(int i=Y_HOME_BUILDINGS;i<y->buildingCount;i++)if((y->building[i].end-y->building[i].first)/y->building[i].width>=3){id=i;break;}
    assert(id>=0);Facade *g=y->building+id;
    for(int i=g->first+g->width;i<g->first+g->width*2;i++)detach(y,y->body+i,(Vec){0});
    structural_loads(y,g);structure(y,g,1.f/60);
    int index=g->first+g->width*2;assert(y->body[index].state==Y_FALL);
    Facade saved=*g;Piece body=y->body[index];
    y->eye=(Vec){576,1.86f,4};country_stream(y);assert(y->townX==6);
    y->eye=(Vec){288,1.86f,4};country_stream(y);assert(y->townX==3);
    g=y->building+id;assert(!memcmp(g,&saved,sizeof saved));assert(!memcmp(y->body+index,&body,sizeof body));
    structure(y,g,1.f/60);assert(y->body[index].p.y<body.p.y&&y->body[index].v.y<body.v.y);
    assert(y->body[g->first+g->width].broken==((1u<<Y_MEMBER_COUNT)-1));bounded();
    puts("YARD_STRUCTURE_PERSIST_PASS mid-fall pose, velocity, load clock and broken members survive return");
}

/* Drive the mass away from a clear frontage. While the frame rolls,
   adjacent floors must stay three units apart, including on a side lot. */
static void rocking_frame(int hz,int side,int sign){
    frame(3,9,side);Facade *g=world.building;float dt=1.f/hz;
    Vec impulse=city_axis(g,(Vec){0,0,sign*16});
    for(int i=0;i<3;i++)detach(&world,world.body+i,impulse);
    int counter=0,recovered=0,sideways=0,staged=0;
    Piece *roof=world.body+25,*next=roof-3;
    for(int tick=1;tick<=hz*3;tick++){
        structure(&world,g,dt);
        if(roof->state!=Y_FALL){if(world.body[4].state==Y_FALL)staged=1;continue;}
        assert(next->state==Y_FALL);
        float dx=roof->p.x-next->p.x,dz=roof->p.z-next->p.z,dy=roof->p.y-next->p.y;
        assert(fabsf(dx*dx+dy*dy+dz*dz-9)<.002f);
        float travel=(side?-side*roof->p.x:roof->p.z)*sign;
        if(travel<-.5f)counter=1;
        if(counter&&travel>1)recovered=1;
        if(recovered&&travel>20&&dy<1)sideways=1;
    }
    assert(sideways&&staged&&!g->direction&&!g->swing.axis);bounded();
}


int main(void){
    actual_corner();disconnected_wing();impacted_core();persisted_fall();
    for(int hz=30;hz<=120;hz*=2){
        for(int side=-1;side<=1;side++)for(int sign=-1;sign<=1;sign+=2)rocking_frame(hz,side,sign);
        arcade_cascade(hz,0);arcade_cascade(hz,-16);arcade_cascade(hz,16);
    }
    arcade_cascade(60,8); /* A grazing blow at the normal game timestep. */
    puts("YARD_STRUCTURE_CASCADE_PASS inward fold, miss, graze and delayed neighbour collapse");
    puts("YARD_STRUCTURE_ROCK_PASS counter-swing, rigid storeys, overturn and progressive breakup");
    puts("YARD_STRUCTURE_PASS");return 0;
}
