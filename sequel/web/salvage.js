// Midnight Salvage. Units are metres and seconds. Keep the simulation
// independent of the graphics context and of the campaign's saved state.
function salvageYard(sound,job=0) {
  const express=job===1 || job===true,foundry=job===2,docks=job===3;
  const arcade=job===4,rush=job===5,railJob=express || rush;
  let seed=1807;
  function random() {
    seed=(Math.imul(seed,1664525)+1013904223)>>>0;
    return seed/4294967296;
  }
  const clamp=(x,min,max)=>Math.min(max,Math.max(min,x));
  const player={x:0,y:1.86,z:-14,yaw:arcade?-.196:rush?-.272:0,pitch:arcade?.058:rush?-.04:docks?.12:foundry?.2:.319,vy:0};
  const limit=28,south=-36,north=47;
  const buildings=[], bodies=[], dust=[], chips=[];
  const lamps=new Float32Array(10),lampZ=[-19,-6,9,24,37];
  const dock={x:0,y:3.9,z:26,halfWidth:5.6,height:7.8};
  const world={tools:false,power:"Body sling",charge:0,charging:false,flying:false,diving:false,fist:0,impact:0,
    job:Number(job),express,foundry,docks,arcade,rush,daylight:express||arcade,progress:0,cutaway:0,lamps,lampZ,lanes:0,rung:0,dock,delivered:false,player,bodies,dust,chips,score:0,chain:0,time:0,shake:0,flash:0,
    line:null,held:null,winching:null,trainDown:false,towerDown:false,finished:0};
  // One small cache around the player. Hash integer cells independently so
  // travelling in a different order never changes a road or building.
  const country=world.country={tiles:new Map(),cx:NaN,cz:NaN,label:""};
  // Each lot has a real architectural brief. The settlement seed chooses
  // the town name and tier, not arbitrary cuboid heights and materials.
  const plans=Object.freeze({
    cottage:{name:"Detached cottage",width:2,floors:2,depth:7,skin:2,wall:0xc29a7c,trim:0xe8ddc6,roof:0x795549,kind:"house"},
    farmhouse:{name:"Farmhouse",width:3,floors:2,depth:9,skin:2,wall:0xc6b28d,trim:0xe6dfcd,roof:0x7b5140,kind:"house"},
    terrace:{name:"Terraced houses",width:3,floors:3,depth:8,skin:2,wall:0xb77a61,trim:0xe0c9ac,roof:0x4d515c,kind:"house"},
    shop:{name:"High street shops",width:3,floors:2,depth:9,skin:1,wall:0xc49e86,trim:0xdbcbb1,roof:0x635b58,kind:"retail"},
    supermarket:{name:"Supermarket",width:4,floors:1,depth:12,skin:1,wall:0xb8b6ab,trim:0x406e74,roof:0x5b6366,kind:"retail"},
    workshop:{name:"Motor workshop",width:3,floors:1,depth:11,skin:2,wall:0xa3907c,trim:0x636c6d,roof:0x656b70,kind:"industrial"},
    warehouse:{name:"Distribution warehouse",width:4,floors:2,depth:13,skin:2,wall:0xaaa8a1,trim:0x5e727d,roof:0x62676a,kind:"industrial"},
    clinic:{name:"Medical offices",width:3,floors:3,depth:10,skin:3,wall:0xd7d3c7,trim:0x7d969c,roof:0x656b70,kind:"office"},
    civic:{name:"Municipal offices",width:3,floors:3,depth:10,skin:1,wall:0xc9b99f,trim:0xe1d7c5,roof:0x69646a,kind:"office"},
    office:{name:"Office building",width:3,floors:5,depth:11,skin:3,wall:0xc1c8c7,trim:0x657a8b,roof:0x59616b,kind:"office"},
    tower:{name:"Commercial office tower",width:3,floors:8,depth:11,skin:3,wall:0xb3c3c9,trim:0x526f86,roof:0x5e6871,kind:"office"},
    hotel:{name:"Hotel and conference centre",width:3,floors:6,depth:11,skin:1,wall:0xc9b399,trim:0x937763,roof:0x635b63,kind:"hotel"},
    apartments:{name:"Apartment building",width:3,floors:4,depth:10,skin:2,wall:0xbe947d,trim:0xe2d5c0,roof:0x615b65,kind:"house"},
    arcade:{name:"Shopping arcade",width:3,floors:3,depth:9,skin:3,wall:0xc8c2ae,trim:0x739296,roof:0x66686e,kind:"retail"}
  });
  world.plans=plans;world.buildings=buildings;
  // Fixed, street-aligned site plans. Rows on either side of the cross
  // street face it, leaving room for sidewalks, forecourts and service yards.
  const neighbourhoods=[
    [[-13,-18,"cottage"],[1,-18,"shop"],[-13,18,"farmhouse"],[1,18,"workshop"]],
    [[-36,-34,"warehouse"],[-12,-34,"terrace"],[4,-34,"apartments"],[-36,-14,"workshop"],[-12,-14,"shop"],[4,-14,"clinic"],[-36,14,"supermarket"],[-12,14,"civic"],[4,14,"office"],[-36,34,"warehouse"],[-12,34,"terrace"],[4,34,"apartments"]],
    [[-36,-34,"warehouse"],[-12,-34,"apartments"],[4,-34,"hotel"],[37,-34,"clinic"],[-36,-14,"supermarket"],[-12,-14,"office"],[4,-14,"tower"],[37,-14,"arcade"],[-36,14,"warehouse"],[-12,14,"tower"],[4,14,"office"],[37,14,"civic"],[-36,34,"workshop"],[-12,34,"apartments"],[4,34,"hotel"],[37,34,"shop"]]
  ];
  function district(i,j){
    let state=(Math.imul(i,73856093)^Math.imul(j,19349663)^1807)>>>0;
    function rand(){return (state=(Math.imul(state,1664525)+1013904223)>>>0)/4294967296}
    const x=i*96,z=j*96+4;
    const town=(i || j) && i%3===0 && j%3===0;
    const tier=town?(Math.abs(i/3)+2*Math.abs(j/3)+Math.floor(rand()*3))%3:0;
    const tile={x,z,boxes:[],solids:[],lots:[],name:town?
      ["Copper","Juniper","Amber","Silver"][state%4]+[" Village"," Town"," City"][tier]:""};
    function add(x,y,z,w,h,d,color,skin=0,floors=1,solid=false){
      const b={x,y,z,w,h,d,color,skin,floors,state:"fixed"};
      tile.boxes.push(b);
      if(solid)tile.solids.push(b);
    }
    if(!i && !j)return tile;
    if(town){
      for(const [dx,dz,type] of neighbourhoods[tier]){
        const plan=plans[type],front=dz<0?1:-1;
        tile.lots.push({x:x+dx,z:z+dz,floors:plan.floors,skin:plan.skin,type,front,plan});
        const w=plan.width*3,d=plan.depth;
        add(x+dx,.055,z+dz,w+2.2,.11,d+3.0,0x92908a);
        // A distinct commercial forecourt and entrance path. Houses get
        // planted front gardens rather than random buildings in asphalt.
        if(plan.kind==="house"){
          add(x+dx,.12,z+dz+front*(d/2+1),w+.8,.10,1.5,0x59754b);
          add(x+dx,.18,z+dz+front*(d/2+1),1.2,.04,2.6,0xb8b0a0);
        }else{
          for(let i=-1;i<=1;i++)add(x+dx+i*2.6,.13,z+dz+front*(d/2+1.4),.075,.025,2,0xd9d6bd);
        }
      }
    }else{
      for(let n=0;n<14;n++){
        const dx=rand()*86-43,dz=rand()*86-43;
        if(Math.abs(dx-23)<8 || Math.abs(x+dx+23)<8 || Math.abs(dz)<8)continue;
        const h=3+rand()*6;
        add(x+dx,h*.25,z+dz,.65,h*.5,.65,0x634434,0,1,true);
        add(x+dx,h*.7,z+dz,3,h*.6,3,rand()<.5?0x356c57:0x54834f);
        add(x+dx,h,z+dz,1.9,h*.38,1.9,0x467c52);
      }
    }
    return tile;
  }
  // A 3x3 neighbourhood contains at most one settlement. Park only
  // changed buildings, preserving the exact debris and floor clocks.
  const changed=new Map();
  function switchTown(tile){
    if(country.active===tile)return;
    if(country.active){
      if(world.held?.building?.remote || world.winching?.building?.remote)release(true);
      for(const g of buildings.slice(homeBlocks)){
        if(g.rows.some(row=>row.some(b=>b.strain || b.state!=="fixed" || b.members.some(m=>m.state!=="fixed" || m.damage))))changed.set(g.key,g);
      }
      buildings.length=homeBlocks;
      bodies.length=homeBodies;
      for(let i=activeMembers.length-1;i>=0;i--)if(activeMembers[i].bay.building.remote)activeMembers.splice(i,1);
    }
    country.active=tile;
    if(!tile)return;
    for(const lot of tile.lots){
      const key=lot.x+","+lot.z,old=changed.get(key);
      if(old){
        buildings.push(old);
        for(const row of old.rows)for(const bay of row){
          bodies.push(bay);
          for(const m of bay.members)if(m.state==="loose" && activeMembers.length<MAX_MEMBERS)activeMembers.push(m);
        }
      }else{
        const g=block(lot.x,lot.z,lot.plan.width,lot.floors,0,lot.plan.wall,lot.skin,lot.plan,lot.front);
        g.key=key;g.remote={x:tile.x,z:tile.z};
      }
    }
  }
  function stream(){
    const cx=Math.round(player.x/96),cz=Math.round((player.z-4)/96);
    if(country.cx===cx && country.cz===cz)return;
    country.cx=cx;country.cz=cz;
    const tiles=new Map();
    let active;
    for(let i=cx-2;i<=cx+2;i++)for(let j=cz-2;j<=cz+2;j++){
      const key=i+","+j;
      const tile=country.tiles.get(key)||district(i,j);
      tiles.set(key,tile);
      if(tile.name && Math.abs(cx-i)<=1 && Math.abs(cz-j)<=1)active=tile;
    }
    switchTown(active);
    country.tiles=tiles;
    country.local=tiles.get(cx+","+cz);
    country.label=country.local.name || (cx || cz?"Open country":"");
  }
  let chainLeft=0, cool=0, pull=0, lean=0;
  function body(x,y,z,w,h,d,color,kind,skin=0) {
    const b={x,y,z,w,h,d,color,skin,kind,roll:0,pitch:0,vx:0,vy:0,vz:0,spin:0,
             state:"fixed",hits:0,thrown:false,age:0,rail:false,offset:0,building:null};
    bodies.push(b);
    return b;
  }
  // Relative gameplay units. The storefront sits on a concrete transfer
  // floor, with a matching band every fourth level above it.
  const concrete={name:"concrete",mass:4,resistance:1,delay:.067,bounce:.12,chip:0xc6beb0};
  const brick={name:"brick",mass:3,resistance:.84,delay:.048,bounce:.19,chip:0xb97151};
  const glass={name:"glazed frame",mass:2,resistance:.66,delay:.032,bounce:.23,chip:0xb8ebff};
  const steel={name:"steel",mass:5,resistance:1.45,delay:.074,bounce:.17,chip:0xffb653};
  const stone={name:"stone",mass:4.5,resistance:1.18,delay:.061,bounce:.09,chip:0xd8c6a1};
  // Each bay retains a coarse mission contact envelope, but the actual
  // architectural members have independent dimensions, mass and damage.
  // Active debris is bounded separately from static building descriptions.
  const MAX_MEMBERS=768,activeMembers=world.activeMembers=[];
  const memberMaterial={concrete:{density:2.4,strength:1.5,bounce:.12},steel:{density:7.8,strength:3.2,bounce:.22},
    masonry:{density:1.9,strength:.85,bounce:.12},glass:{density:1.1,strength:.18,bounce:.08},wood:{density:.65,strength:.65,bounce:.23}};
  function makeMembers(b,g,top){
    const a=[],D=g.depth,plan=g.plan,front=g.front;
    const axis=(u,l)=>g.side?{x:-g.side*l,z:u}:{x:u,z:l};
    function part(role,u,v,l,w,h,d,material,color,detail=0){
      const q=axis(u,l),p=memberMaterial[material],width=g.side?d:w,depth=g.side?w:d;
      a.push({bay:b,role,material,p,x:b.x+q.x,y:b.y+v,z:b.z+q.z,dx:q.x,dy:v,dz:q.z,
        w:width,h,d:depth,color,detail,skin:material==="concrete"?25:0,state:"fixed",damage:0,
        mass:Math.max(.035,w*h*d*p.density),vx:0,vy:0,vz:0,roll:0,pitch:0,wr:0,wp:0});
    }
    // Two continuous half-depth reinforced floor plates per bay. The
    // upper surfaces are actual slabs, not an opaque floor-high block.
    for(const side of [-1,1])part("floor",0,1.36,side*D/4,2.99,.28,D/2,"concrete",0xb7b3aa);
    if(b.j===0)part("foundation",0,-1.4,0,2.99,.18,D,"concrete",0x99958b,1);
    for(const side of [-1,1]){
      for(const end of [-1,1])part("column",side*1.27,0,end*(D/2-.24),.34,2.65,.36,b.beam?"steel":"concrete",plan.trim);
      part("beam",0,1.13,side*(D/2-.24),2.99,.25,.35,"steel",plan.trim,1);
      // Storefront, residential and curtain-wall elevations use different
      // opening proportions and ground-floor entrance locations.
      const entrance=b.j===0 && b.i===Math.floor(g.width/2) && side===front;
      const industrial=plan.kind==="industrial",office=plan.kind==="office";
      const glassH=office?2.08:plan.kind==="retail"&&b.j===0?1.98:1.35;
      const sill=office?.33:industrial?.92:.72;
      if(entrance){
        part("lintel",0,.94,side*(D/2-.05),2.62,.6,.15,"masonry",plan.wall);
        for(const edge of [-1,1])part("wall",edge*1.11,-.18,side*(D/2-.05),.57,1.9,.15,"masonry",plan.wall);
      }else{
        part("wall",0,-1.38+sill*.5,side*(D/2-.05),2.66,sill,.18,"masonry",plan.wall);
        part("wall",0,1.12,side*(D/2-.05),2.66,.47,.18,"masonry",plan.wall,1);
        if(industrial && b.j===0 && side===front){
          part("door",0,-.12,side*(D/2-.035),2.47,2.34,.12,"steel",0x7c8588);
        }else{
          const winY=-1.38+sill+glassH*.5;
          const winW=office?2.53:plan.kind==="retail"?2.38:1.95;
          part("glass",0,winY,side*(D/2-.045),winW,glassH,.06,"glass",office?0x718e9c:0x8ba3ab);
          part("mullion",0,winY,side*(D/2-.085),.075,glassH,.11,"steel",plan.trim,1);
          if(!office)for(const edge of [-1,1])part("wall",edge*(1.34-(2.66-winW)/4),winY,side*(D/2-.05),(2.66-winW)/2,glassH,.18,"masonry",plan.wall,1);
        }
      }
    }
    // End walls are thin exterior masonry panels. The interior is open,
    // with an actual service partition and fixtures instead of solid cells.
    if(b.i===0 || b.i===g.width-1)part("wall",b.i===0?-1.46:1.46,-.03,0,.18,2.68,D-.36,"masonry",plan.wall);
    if(top){
      for(const side of [-1,1])part("parapet",0,1.67,side*(D/2-.13),2.99,.43,.22,"masonry",plan.roof);
      if(b.i===0 || b.i===g.width-1)part("parapet",b.i===0?-1.4:1.4,1.67,0,.22,.43,D,"masonry",plan.roof,1);
    }
    if((plan.kind==="office" || plan.kind==="hotel") && (b.j>0 || b.i!==Math.floor(g.width/2))){
      part("partition",-.7,-.42,0,.10,1.65,2.6,"masonry",0xe2dcd0,2);
      part("desk",.42,-.67,-D*.22,1.35,.12,.72,"wood",0xa48c6b,2);
      part("desk",.42,-1.0,-D*.22,1.08,.58,.15,"wood",0x555d63,2);
    }else if(plan.kind==="retail" && b.j===0 && b.i!==Math.floor(g.width/2)){
      part("shelf",0,-.7,-front*D*.23,1.65,1.35,.46,"wood",0xa49173,2);
    }else if(plan.kind==="house"){
      part("partition",.62,-.2,0,.1,2.4,2.4,"masonry",0xded2bc,2);
    }
    return a;
  }
  function block(x,z,width,height,side,color,skin,plan=null,front=null) {
    const depth=plan?plan.depth:7;
    plan=plan??(skin===3?plans.office:skin===2?plans.shop:plans.civic);
    const building={x,z,side,width,depth,plan,front:front??(side?1:-1),standing:height,rows:[],fall:null,dirty:false};
    building.halfX=side?depth*.5:width*1.5;
    building.halfZ=side?width*1.5:depth*.5;
    buildings.push(building);
    for(let j=0;j<height;j++){
      const row=[];
      const fill=j%4===0?concrete:skin===3?glass:j===1?stone:brick;
      for(let i=0;i<width;i++){
        const u=(i-(width-1)*.5)*3;
        const b=body(x+(side?0:u),1.5+3*j,z+(side?u:0),side?depth:3,3,side?3:depth,
          color,"room",j===0?5:skin);
        const beam=j%4===0 && (i===0 || i===width-1);
        const material=beam?steel:fill;
        Object.assign(b,{building,beam,material,strain:0,i,j,ox:b.x,oy:b.y,oz:b.z});
        b.members=makeMembers(b,building,j===height-1);
        row.push(b);
      }
      building.rows.push(row);
    }
    return building;
  }
  const tower=arcade?block(-5.75,18.5,3,9,0,0xffcd71,3):
    block(0,31,7,express?8:rush?10:12,0,0xfff5db,express?3:1);
  const east=arcade?block(5.75,18.5,3,11,0,0x81ffff,3):null;
  const fronts=arcade?[{x:-5.75,y:1.5,z:15},{x:5.75,y:1.5,z:15}]:[];
  for(const side of [-1,1]){
    if(!arcade || side>0)block(15*side,-11,5,side===1?6:5,side,0xffe0c5,2);
    block(15*side,12,5,side===1?4:8,side,0xffede1,side===1?3:2);
    block(15*side,30,5,side===1?8:6,side,0xdfedff,3);
  }
  // Outer markets leave the rail crossing and both connecting streets open.
  for(const side of [-1,1]){
    block(side*33,-25,5,3,side,0xffcf99,2);
    block(side*33,-9,5,side<0?6:4,side,0xffefe2,1);
    block(side*33,15,5,side<0?4:7,side,0xa5dfea,3);
    block(side*33,32,5,3,side,0xffdbab,2);
  }
  // Two independent bridge piers. The deck can also be pulled directly.
  const streetStart=bodies.length;
  const piers=foundry||docks||arcade?[]:[-5,5].map(x=>body(x,2.65,4,1.24,5.3,3.4,0xc05137,"pier"));
  const deck=foundry||docks||arcade?null:body(0,5.65,4,12,.7,3.9,0x42506a,"deck",6);
  const tram=foundry||docks||arcade?null:body(0,7.65,4,9.4,3,3,express?0x20cabc:0xffab18,express?"express":"tram",4);
  const weight=foundry?body(0,4.1,-3,2.1,2.1,2.1,0xf95546,"weight"):null;
  const bells=[];
  if(foundry){
    for(const side of [-1,1]){
      const z=side<0?10:21;
      const b=body(side*5,4.8,z,3.1,3.24,3.1,side<0?0xffac45:0x3dccda,"bell");
      b.offset=z;bells.push(b);
    }
  }
  const slabs=[];
  if(docks)for(const side of [-1,1])for(let i=0;i<5;i++){
    const z=-2+6*i;
    const slab=body(side*3.5,4.28,z,3.3,7.6,.96,side<0?0xff9d34:0x23d6cb,"slab");
    slab.offset=z;slabs.push(slab);
  }
  const cars=[];
  if(railJob){
    // The train shuttles as one consist. A detached car keeps the
    // velocity of the rail service at the instant it lost support.
    for(let i=-3;i<=3;i++){
      const car=i===0?tram:body(0,7.65,4,9.4,3,3,i%2?0xb54639:0x354968,"freight",6);
      car.mark=rush && Math.abs(i)<=1?1<<(i+1):0;
      car.rail=true;car.offset=i*10.35;
      cars.push(car);
    }
    moveTrain();
  }
  function moveTrain(){
    const phase=world.time*.53-.26;
    for(const car of cars){
      if(car.state!=="fixed")continue;
      car.x=car.offset+13*Math.sin(phase);
      car.vx=6.89*Math.cos(phase);
      if(deck.state!=="fixed" && Math.abs(car.x)<5.7)detach(car,car.vx-deck.roll*8,-1,-2.5);
    }
  }
  for(const [x,z,color] of [[-4,-7,0xff9643],[5,-1,0x34b5c6],[3.9,15,0xe95748],
      [-4.5,21,0xf5ce69],[6,25,0x939fc8],[-5,-17,0xc0473c],[5,-17,0x68bbac]]){
    if((docks && z>-10 && z<24) || ((arcade || rush) && z>-10))continue;
    body(x,.8,z,2.15,1.6,4.1,color,"van");
  }
  const taxi=bodies[bodies.length-1];
  taxi.vz=5.5;taxi.color=0xff9643;
  const shuttles=[-1,1].map(side=>{
    const bus=body(side*23.5,.8,side*28,2.15,1.6,4.1,side<0?0xffb647:0x59d7cf,"van");
    bus.vz=-side*6;
    return bus;
  });
  for(const side of [-1,1]){
    for(const z of [-8,8,21]){
      for(let i=0;i<3;i++)body(side*(8.3+i*.97),.5,z, .95,1,.96,
        i===1?0x50ac9d:0xe08338,"crate",7);
    }
  }
  const homeBodies=bodies.length,homeBlocks=buildings.length;
  stream();
  // The floor plates are collision surfaces, including their shared seams.
  // The old yard collision remains unchanged outside entered properties.
  world.interior=null;
  const inside=(g,x,z,margin=0)=>Math.abs(x-g.x)<g.halfX+margin&&Math.abs(z-g.z)<g.halfZ+margin;
  function door(g,offset){
    const u=(Math.floor(g.width/2)-(g.width-1)*.5)*3,v=g.front*(g.depth*.5+offset);
    return {x:g.x+(g.side?-g.side*v:u),z:g.z+(g.side?u:v)};
  }
  function plateAt(g,x,z,foot){
    if(!g||!inside(g,x,z))return 0;
    let height=0;
    // One or two candidate rows are sufficient on the normal walking path.
    for(let j=Math.min(g.rows.length-1,Math.floor((foot+.05)/3)-1);j>=0;j--){
      for(const b of g.rows[j])if(b.state==="fixed"&&Math.abs(x-b.x)<=b.w*.5+.001&&Math.abs(z-b.z)<=b.d*.5+.001){
        for(const m of b.members)if(m.role==="floor"&&m.state==="fixed"&&Math.abs(x-m.x)<=m.w*.5+.002&&Math.abs(z-m.z)<=m.d*.5+.002){
          const top=m.y+m.h*.5;
          if(top<=foot+.05)height=Math.max(height,top);
        }
      }
      if(height)break;
    }
    return height;
  }
  function liftSafe(g,n){
    if(n===0)return true;
    const b=g.rows[n-1]?.[Math.floor(g.width/2)];
    return !!b&&b.state==="fixed"&&g.rows[n]?.[Math.floor(g.width/2)]?.state==="fixed"&&
      b.members.filter(m=>m.role==="floor").every(m=>m.state==="fixed");
  }
  function propertyPrompt(){
    const p=player,g=world.interior;
    if(world.flying||world.charging||world.held||Math.abs(p.vy)>.12)return null;
    if(g){
      const floor=Math.max(0,Math.round((p.y-1.86)/3)),lift=door(g,-g.depth*.5),exit=door(g,-.65);
      const atLift=Math.hypot(p.x-lift.x,p.z-lift.z)<1.45;
      return {name:g.plan.name,floor,up:atLift&&floor+1<g.standing&&liftSafe(g,floor+1),
        down:atLift&&floor>0&&liftSafe(g,floor-1),exit:floor===0&&Math.hypot(p.x-exit.x,p.z-exit.z)<1.55};
    }
    if(Math.abs(p.y-1.86)>.15)return null;
    for(const g of buildings){
      if(!g.standing||!inside(g,p.x,p.z,3))continue;
      const d=door(g,.6);
      if(g.rows[0][Math.floor(g.width/2)].state==="fixed"&&Math.hypot(p.x-d.x,p.z-d.z)<1.45)
        return {name:g.plan.name,enter:true,building:g};
    }
    return null;
  }
  function useProperty(dir=1){
    const q=propertyPrompt(),p=player;if(!q)return false;
    let g=world.interior;
    if(dir>0&&q.enter){g=world.interior=q.building;Object.assign(p,door(g,-.65),{y:1.86,vy:0});return true;}
    if(dir<0&&q.exit){Object.assign(p,door(g,.85),{y:1.86,vy:0});world.interior=null;return true;}
    if((dir>0&&q.up)||(dir<0&&q.down)){
      Object.assign(p,door(g,-g.depth*.5),{y:1.86+3*(q.floor+dir),vy:0});return true;
    }
    return false;
  }
  function trackInterior(){
    const p=player,g=world.interior;
    if(g&&(!buildings.includes(g)||!inside(g,p.x,p.z,.05)))world.interior=null;
    if(!world.interior&&!world.flying)for(let i=homeBlocks;i<buildings.length;i++){
      const b=buildings[i];if(inside(b,p.x,p.z,-.2)&&p.y<b.rows.length*3+1.86){world.interior=b;break;}
    }
  }
  world.propertyPrompt=propertyPrompt;world.useProperty=useProperty;
  const population=world.population=yardPopulation(world,door,inside,plateAt);
  function bridge(dt) {
    if(deck.state==="fixed"){
      const left=piers[0].state==="fixed",right=piers[1].state==="fixed";
      if(!left || !right){
        // Pivot about the surviving bearing until the joint tears loose.
        // Removing both piers at once leaves no pivot and no sideways kick.
        lean+=dt;
        const side=right?1:-1;
        if(left || right){
          deck.roll=side*.64*lean*lean;
          deck.x=side*5*(1-Math.cos(deck.roll));
          deck.y=5.65-side*5*Math.sin(deck.roll);
        }
        if((!left && !right) || lean>=.76){
          detach(deck,0,-2,0);
          deck.spin=left || right?side*.8:0;
        }
      }
    }
    if(railJob)moveTrain();
    else if(tram.state==="fixed"){
      if(deck.state!=="fixed")detach(tram,-deck.roll*8,-1,-2.5);
      else {
        tram.roll=deck.roll;
        tram.x=deck.x-2*Math.sin(deck.roll);
        tram.y=deck.y+2*Math.cos(deck.roll);
      }
    }
  }
  function award(points) {
    world.chain=chainLeft>0?Math.min(world.chain+1,8):1;
    chainLeft=1.8;
    world.score+=points*world.chain;
  }
  // Recycle particles at a fixed ceiling even in a simultaneous collapse.
  let plume=0,chip=0;
  function burst(x,y,z,color,scale) {
    if(y<6)for(let j=0;j<lamps.length;j++){
      const dx=x-(j<5?-7.9:7.9),dz=z-lampZ[j%5];
      if(!lamps[j] && dx*dx+dz*dz<13)lamps[j]=.08;
    }
    // Reuse the two particle rings even in a multi-storey collapse.
    for(let i=0;i<3;i++){
      const slot=plume++%144,p=dust[slot]??(dust[slot]={});
      p.x=x;p.y=y;p.z=z;p.vx=(random()-.5)*6;p.vy=random()*2.7;p.vz=(random()-.5)*6;
      p.size=scale*(1+random());p.life=1;
    }
    for(let i=0;i<8;i++){
      const slot=chip++%384,p=chips[slot]??(chips[slot]={});
      p.x=x;p.y=y;p.z=z;p.vx=(random()-.5)*17;p.vy=random()*12;p.vz=(random()-.5)*17;
      p.size=.055+random()*.26;p.color=i<2?0xffbe5d:color;p.life=1;
    }
  }
  function tip(b,speed,height){
    if(b.state!=="fixed" || speed<4)return;
    b.state="falling";b.spin=clamp(speed*clamp(height,1,b.h)*.016,.5,3.6);
    award(150);burst(b.x,b.y,b.z,b.color,.85);sound("crack");
  }
  // Tip rear to front so a newly triggered hinge waits for the next tick.
  // The front corner of each slab must reach its neighbour or the wall.
  function cascade(dt){
    for(let i=slabs.length-1;i>=0;i--){
      const b=slabs[i];
      if(!b.spin)continue;
      b.spin+=(30/b.h*Math.sin(b.pitch)-.22*b.spin)*dt;
      b.pitch=Math.min(Math.PI/2,b.pitch+b.spin*dt);
      const c=Math.cos(b.pitch),s=Math.sin(b.pitch),last=i%5===4;
      b.y=(b.d+b.h*c)/2;b.z=b.offset+b.h*s/2;
      const front=b.offset+b.h*s+b.d*c/2;
      if(!b.hits && front>=(last?tower.z-tower.halfZ:slabs[i+1].offset-b.d/2)){
        b.hits=1;
        const height=b.h*c,impact=height*b.spin;
        if(!last)tip(slabs[i+1],impact,height);
        else{
          const side=i<5?-1:1;
          world.lanes|=side<0?1:2;
          for(let j=0;j<2;j++)for(let k=0;k<3;k++){
            const room=tower.rows[j][3+side*k];
            if(room.state==="fixed")detach(room,room.x,6+j*3,impact*.72);
          }
          award(750);world.shake=.2;sound("rumble");
        }
        b.spin*=.52;
      }
      if(b.pitch>=1.57){
        b.spin=0;burst(b.x,b.y,b.z,b.color,.85);sound("crack");
      }
    }
  }
  // Secondary masonry physics uses a separate deterministic random stream.
  // Keep mission collision proxies and the gameplay RNG unchanged.
  const rubble=world.rubble=[];
  let rubbleSlot=0,rubbleSeed=0x83c2175b;
  function rubbleRand(){return (rubbleSeed=(Math.imul(rubbleSeed,1664525)+1013904223)>>>0)/4294967296;}
  function fracture(b,vx,vy,vz){
    const material=b.material.name;
    const tint=material==="brick"?0xb46b4e:material==="glazed frame"?0x8cb9c9:
      b.beam?0x84929e:material==="stone"?0xc3b297:0xada79e;
    for(let i=0;i<7;i++){
      const p=rubble[rubbleSlot]??(rubble[rubbleSlot]={});rubbleSlot=(rubbleSlot+1)%512;
      const a=rubbleRand(),e=rubbleRand(),f=rubbleRand();
      const w=.22+a*.88,h=.13+e*.43,d=.22+f*.85;
      Object.assign(p,{x:b.x+(rubbleRand()-.5)*b.w*.8,y:Math.max(h*.5,b.y+(rubbleRand()-.5)*b.h*.8),
        z:b.z+(rubbleRand()-.5)*b.d*.8,w,h,d,
        vx:vx*.66+(rubbleRand()-.5)*7,vy:Math.max(0,vy*.45)+rubbleRand()*5,
        vz:vz*.66+(rubbleRand()-.5)*7,roll:rubbleRand()*2-1,pitch:rubbleRand()*2-1,
        spin:rubbleRand()*5-2.5,color:tint,skin:b.beam?0:25,rest:false});
    }
  }
  function settleRubble(dt){
    for(const p of rubble){
      if(p.rest)continue;
      p.vy-=20*dt;p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;
      p.roll+=p.spin*dt;p.pitch+=p.vz*dt*.18;
      // Stable shallow resting angles; keep the whole piece above ground.
      const floor=p.h*.5;
      if(p.y<=floor){
        p.y=floor;
        if(p.vy<-2.8){p.vy*=-.23;p.vx*=.65;p.vz*=.65;p.spin*=.6;}
        else{
          p.vy=0;const drag=Math.max(0,1-9*dt);p.vx*=drag;p.vz*=drag;p.spin*=drag;
          if(p.vx*p.vx+p.vz*p.vz<.15){p.rest=true;p.vx=p.vz=p.spin=0;p.roll*=.12;p.pitch*=.12;}
        }
      }
    }
  }
  function memberHalfY(m){
    const r=m.roll,t=m.pitch;
    return .5*(Math.abs(Math.sin(r)*Math.cos(t))*m.w+Math.abs(Math.cos(r)*Math.cos(t))*m.h+Math.abs(Math.sin(t))*m.d);
  }
  function memberPosition(m){
    const b=m.bay,cr=Math.cos(b.roll),sr=Math.sin(b.roll),cp=Math.cos(b.pitch),sp=Math.sin(b.pitch);
    const v=sr*m.dx+cr*m.dy;
    m.x=b.x+cr*m.dx-sr*m.dy;m.y=b.y+v*cp-m.dz*sp;m.z=b.z+v*sp+m.dz*cp;
    m.roll=b.roll;m.pitch=b.pitch;
  }
  function releaseMember(m,vx,vy,vz){
    if(m.state!=="fixed")return;
    memberPosition(m);
    m.state="loose";m.vx=vx;m.vy=vy;m.vz=vz;
    // Off-centre impulses generate angular acceleration about the
    // approximate box inertia, rather than arbitrary spinning blocks.
    const inertiaR=(m.w*m.w+m.h*m.h)/12+.06,inertiaP=(m.d*m.d+m.h*m.h)/12+.06;
    m.wr=clamp((m.dx*vy-m.dy*vx)*.16/inertiaR,-5,5);
    m.wp=clamp((m.dy*vz-m.dz*vy)*.16/inertiaP,-5,5);
    if(activeMembers.length<MAX_MEMBERS)activeMembers.push(m);
    else{
      // Reclaim sleeping or oldest remote debris before exhausting the
      // bounded active set. Settled geometry remains attached to its lot.
      const victim=activeMembers.findIndex(p=>p.state==="rest");
      const i=victim<0?0:victim,old=activeMembers[i];
      old.state="rest";old.vx=old.vy=old.vz=0;old.y=Math.max(old.y,memberHalfY(old));
      activeMembers[i]=m;
    }
  }
  function memberDamage(b,hit,energy,vx,vy,vz){
    if(!b.building || b.state!=="fixed" || energy<=0)return;
    // Select the actual element nearest the contact, not the entire bay.
    let nearest=null,dist=Infinity;
    for(const m of b.members){
      if(m.state!=="fixed" || m.detail===2 || m.role==="foundation")continue;
      const dx=Math.max(0,Math.abs(hit.x-m.x)-m.w*.5),dy=Math.max(0,Math.abs(hit.y-m.y)-m.h*.5),dz=Math.max(0,Math.abs(hit.z-m.z)-m.d*.5);
      const q=dx*dx+dy*dy+dz*dz+.001*(Math.abs(hit.x-m.x)+Math.abs(hit.y-m.y)+Math.abs(hit.z-m.z));
      if(q<dist){dist=q;nearest=m;}
    }
    if(!nearest)return;
    const reach=energy>2?1.2:.45;
    for(const m of b.members){
      if(m.state!=="fixed" || m.role==="foundation")continue;
      const d=Math.hypot(Math.max(0,Math.abs(hit.x-m.x)-m.w*.5),Math.max(0,Math.abs(hit.y-m.y)-m.h*.5),Math.max(0,Math.abs(hit.z-m.z)-m.d*.5));
      if(m!==nearest && d>reach)continue;
      const resistance=m.p.strength*(m.role==="column"?1.8:m.role==="floor"?1.5:1);
      m.damage+=energy*(m===nearest?1:Math.max(0,1-d/reach)*.64)/resistance;
      if(m.damage>=1){
        const share=Math.min(1,1.8/(m.mass+.5));
        releaseMember(m,vx*share,vy*share,vz*share);
      }
    }
    if(b.building.remote){
      const supports=b.members.filter(m=>m.role==="column");
      const standing=supports.filter(m=>m.state==="fixed").length;
      b.strain=1-standing/supports.length;b.hits=Math.floor(b.strain*4096);
      if(standing<2){detach(b,vx*.35,vy*.35,vz*.35);}
      else if(standing<4)b.building.dirty=true;
    }
  }
  function memberCollision(a,b){
    const dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
    const px=(a.w+b.w)*.5-Math.abs(dx),py=memberHalfY(a)+memberHalfY(b)-Math.abs(dy),pz=(a.d+b.d)*.5-Math.abs(dz);
    if(px<=0 || py<=0 || pz<=0)return;
    let nx=0,ny=0,nz=0,depth;
    if(py<=px && py<=pz){ny=dy<0?-1:1;depth=py;}
    else if(px<=pz){nx=dx<0?-1:1;depth=px;}else{nz=dz<0?-1:1;depth=pz;}
    const closing=(a.vx-b.vx)*nx+(a.vy-b.vy)*ny+(a.vz-b.vz)*nz;
    const invA=1/a.mass,invB=1/b.mass,den=invA+invB;
    if(closing>0){
      const J=(1+Math.min(a.p.bounce,b.p.bounce))*closing/den;
      a.vx-=J*invA*nx;a.vy-=J*invA*ny;a.vz-=J*invA*nz;
      b.vx+=J*invB*nx;b.vy+=J*invB*ny;b.vz+=J*invB*nz;
      a.wr=clamp(a.wr+(dx*ny-dy*nx)*J*invA*.1,-5,5);
      b.wr=clamp(b.wr-(dx*ny-dy*nx)*J*invB*.1,-5,5);
      a.wp=clamp(a.wp+(dy*nz-dz*ny)*J*invA*.1,-5,5);
      b.wp=clamp(b.wp-(dy*nz-dz*ny)*J*invB*.1,-5,5);
    }
    const correction=Math.max(0,depth-.025)*.35/den;
    a.x-=nx*correction*invA;a.y-=ny*correction*invA;a.z-=nz*correction*invA;
    b.x+=nx*correction*invB;b.y+=ny*correction*invB;b.z+=nz*correction*invB;
  }
  function stepMembers(dt){
    const grid=new Map();
    for(let i=activeMembers.length-1;i>=0;i--){
      const m=activeMembers[i];if(m.state!=="loose"){activeMembers.splice(i,1);continue;}
      const oldBottom=m.y-memberHalfY(m);
      m.vy-=20*dt;m.x+=m.vx*dt;m.y+=m.vy*dt;m.z+=m.vz*dt;
      m.roll+=m.wr*dt;m.pitch+=m.wp*dt;
      const hy=memberHalfY(m);
      let floor=0;
      // Falling plates and columns can land on surviving floor plates;
      // when a plate loses its support, gravity resumes next tick.
      if(m.vy<0 && oldBottom>0){
        const g=m.bay.building;
        const level=Math.floor((oldBottom+.04)/3);
        for(let j=Math.max(0,level-1);j<=Math.min(g.rows.length-1,level);j++)for(const b of g.rows[j])for(const plate of b.members){
          if(plate.role!=="floor" || plate.state!=="fixed" || b.state!=="fixed")continue;
          const top=plate.y+plate.h*.5;
          if(oldBottom>=top-.03 && m.y-hy<=top && Math.abs(m.x-plate.x)<(m.w+plate.w)*.5 && Math.abs(m.z-plate.z)<(m.d+plate.d)*.5)floor=Math.max(floor,top);
        }
      }
      if(m.y-hy<=floor && m.vy<0){
        m.y=floor+hy;const speed=-m.vy;
        m.vy=speed>2?speed*m.p.bounce:0;
        const friction=Math.max(0,1-(speed>2?.38:7*dt));
        m.vx*=friction;m.vz*=friction;m.wr*=friction;m.wp*=friction;
        if(speed<2 && m.vx*m.vx+m.vz*m.vz+m.wr*m.wr+m.wp*m.wp<.08 && floor===0){
          m.state="rest";m.vx=m.vy=m.vz=m.wr=m.wp=0;activeMembers.splice(i,1);continue;
        }
      }
      // Spatial bins bound pair processing; the larger plates occupy
      // several bins and the pair is tested once using its local index.
      const ix=Math.floor(m.x/5),iy=Math.floor(m.y/5),iz=Math.floor(m.z/5);
      let checked=0;
      for(let dx=-1;dx<=1 && checked<24;dx++)for(let dy=-1;dy<=1 && checked<24;dy++)for(let dz=-1;dz<=1 && checked<24;dz++){
        const list=grid.get((ix+dx)+","+(iy+dy)+","+(iz+dz));if(!list)continue;
        for(const other of list){memberCollision(m,other);if(++checked>=24)break;}
      }
      const key=ix+","+iy+","+iz;let list=grid.get(key);if(!list)grid.set(key,list=[]);list.push(m);
    }
  }
  function detach(b,vx,vy,vz) {
    if(b.kind==="slab"){tip(b,Math.abs(vz),b.y);return;}
    if(b.state==="fixed" || b.state==="falling"){
      award(b===tram?350:b.kind==="van"?100:50);
      burst(b.x,b.y,b.z,b.material?.chip??b.color,.8);
      if(b.building){
        b.building.dirty=true;
        fracture(b,vx,vy,vz);
        for(const m of b.members){
          if(m.role==="foundation")continue;
          const scale=Math.min(1,2/(m.mass+.3));
          releaseMember(m,vx*scale,vy*scale,vz*scale);
        }
        // Preserve the mission envelope only as a conservative collision proxy.
        b.w=Math.min(2.85,b.w); b.d=Math.min(2.85,b.d);
      }
    }
    if(b.rail && b===tram)world.trainDown=true;
    if(b===taxi && b.state==="fixed")vz+=b.vz;
    b.thrown=false;b.state="loose";b.vx=vx;b.vy=vy;b.vz=vz;b.spin=random()*4-2;b.age=0;
  }
  function aim() {
    const {yaw,pitch}=player;
    return {x:Math.sin(yaw)*Math.cos(pitch),y:Math.sin(pitch),z:Math.cos(yaw)*Math.cos(pitch)};
  }
  function trace() {
    const v=aim(),p=player;
    let best=86,target=null;
    // Slab test with explicit parallel-axis handling. Do not create
    // three iterators or look up properties by string per candidate.
    const alongX=Math.abs(v.x)>=.00001,alongY=Math.abs(v.y)>=.00001,alongZ=Math.abs(v.z)>=.00001;
    for(const bay of bodies){
      if(bay===world.held || (bay.kind==="slab" && bay.state!=="fixed"))continue;
      const candidates=bay.building&&(bay.building.remote||bay.building===world.interior)&&bay.state==="fixed"?bay.members:[bay];
      for(const b of candidates){
      if(b!==bay && (b.state!=="fixed" || b.detail===2))continue;
      let near=0,far=best;
      const dz=b.z-p.z,rz=b.d*.5;
      if(alongZ){
        const a=(dz-rz)/v.z,c=(dz+rz)/v.z;
        near=Math.max(near,Math.min(a,c));far=Math.min(far,Math.max(a,c));
        if(near>far)continue;
      }else if(Math.abs(dz)>rz)continue;
      const dx=b.x-p.x,rx=b.w*.5;
      if(alongX){
        const a=(dx-rx)/v.x,c=(dx+rx)/v.x;
        near=Math.max(near,Math.min(a,c));far=Math.min(far,Math.max(a,c));
        if(near>far)continue;
      }else if(Math.abs(dx)>rx)continue;
      const dy=b.y-p.y,ry=b.h*.5;
      if(alongY){
        const a=(dy-ry)/v.y,c=(dy+ry)/v.y;
        near=Math.max(near,Math.min(a,c));far=Math.min(far,Math.max(a,c));
      }else if(Math.abs(dy)>ry)continue;
      if(near<=far && near<best && far>0){best=near;target=bay;}
      }
    }
    return {target,v,x:p.x+best*v.x,y:p.y+best*v.y,z:p.z+best*v.z};
  }
  // Keep fractional strain between contacts. Quantize only the finish.
  function chipped(b,load){
    if(!b.building || b.state!=="fixed")return false;
    b.strain=Math.min(1,b.strain+load/b.material.resistance);
    b.building.dirty=true;
    b.hits=Math.floor(4096*b.strain);
    return b.strain<1;
  }
  function kick(b,hit,power) {
    if(b.kind==="bell")return;
    const dx=b.x-hit.x, dy=b.y-hit.y, dz=b.z-hit.z;
    if(Math.abs(dx)>power+b.w/2 || Math.abs(dy)>power+b.h/2 || Math.abs(dz)>power+b.d/2)return;
    const distance=Math.hypot(Math.max(0,Math.abs(dx)-b.w/2),
      Math.max(0,Math.abs(dy)-b.h/2),Math.max(0,Math.abs(dz)-b.d/2));
    if(distance>=power || b===world.held)return;
    const f=1-distance/power;
    const impulse=9*f/Math.max(1,Math.hypot(dx,dy,dz));
    // Outer edge chips reinforced stone. Subsequent hits break through.
    if(b.building?.remote && b.state==="fixed"){
      memberDamage(b,hit,f/.28,hit.v.x*9,3+f*5,hit.v.z*9);
      return;
    }
    if(b.building && b.state==="fixed")memberDamage(b,hit,f/.46,hit.v.x*9,3,hit.v.z*9);
    if(chipped(b,f/.46)){
      burst(hit.x+dx*.3,hit.y+dy*.3,hit.z,b.color,.36);
      return;
    }
    detach(b,(b.rail && b.state==="fixed"?b.vx:0)+dx*impulse+hit.v.x*9,4+f*5+dy*impulse,dz*impulse+hit.v.z*9);
  }
  // Power stock belongs to this job. Only charge releases spend a use.
  const BEANS=1,TOWEL=2,SPLAT=3,TURBO=4,QUAKE=5,BREAKER=6,BURP=7,VALVE=8;
  const powers=["Body sling","Beans","Towel","Splat","Turbo","Quake","Breaker","Burp","Air valve"];
  let selected=0,used=0,flight=0,airtime=0,airAction=false,lastJump=false;
  const velocity={x:0,y:0,z:0};
  function cycle(){
    if(world.tools || world.flying)return;
    do{selected=(selected+1)%powers.length;}while(used&(1<<selected));
    world.power=powers[selected];sound("pull");
  }
  function smash(p,direct,power,radius,force){
    const v=world.flying?velocity:aim(),speed=Math.hypot(v.x,v.z)||1;
    const nx=v.x/speed,nz=v.z/speed;
    population.hit(p,radius,force,nx,nz);
    for(const b of bodies){
      const x=b.x-p.x,z=b.z-p.z,h=b.y-p.y;
      const dz=Math.max(0,Math.abs(z)-b.d*.5);
      if(b!==direct && dz>=radius)continue;
      const dx=Math.max(0,Math.abs(x)-b.w*.5),dy=Math.max(0,Math.abs(h)-b.h*.5);
      const d2=dx*dx+dy*dy+dz*dz;
      if(b!==direct && d2>=radius*radius)continue;
      const strength=b===direct?1:1-Math.sqrt(d2)/radius;
      if(b.kind==="bell"){
        if(b===direct)strikeBell(b,(nz<0?-1:1)*force,true);
        continue;
      }
      if(b.building?.remote && b.state==="fixed"){
        memberDamage(b,p,strength*force/6,nx*force*strength,3+force*.12,nz*force*strength);
        continue;
      }
      if(b.building && b.state==="fixed")memberDamage(b,p,strength*force/9,nx*force*strength,3,nz*force*strength);
      if(b!==direct && chipped(b,strength*force/9))continue;
      const f=force*strength;
      if(b.kind==="slab"){tip(b,b===direct?f:f*.7,p.y);continue;}
      if(b===direct)detach(b,nx*f,b===tram?1.8:4+f*.12,nz*f);
      else{
        const spread=f/Math.max(1,Math.hypot(x,z));
        detach(b,nx*f*.25+x*spread,3+f*.28,nz*f*.25+z*spread);
      }
      b.thrown=true;
    }
    burst(p.x,p.y,p.z,power===SPLAT?0x91e448:power===BURP?0xffad38:0xffca61,1.3);
    world.shake=force>=28?.21:.085;
    sound(power===SPLAT?"goo":power===BURP?"belch":force>=28?"rumble":"crack");
  }
  function dive(){
    if(world.diving)return;
    world.airMove="";
    if(!airAction && flight===BEANS){
      velocity.x*=1.55;velocity.z*=1.55;velocity.y=clamp(velocity.y+6,7,35);
      airAction=true;sound("jet");
    }else if(!airAction && flight===BURP){
      smash(player,null,flight,6,32);airAction=true;
    }else{
      velocity.x*=.4;velocity.z*=.4;velocity.y=-30;world.diving=true;
      sound("pitch");
    }
  }
  function launch(){
    flight=selected;world.airMove=flight===BEANS?"Jet":flight===BURP?"Burp":"";
    if(flight)used|=1<<flight;
    selected=0;world.flying=true;world.diving=airAction=false;airtime=0;
    const v=aim(),speed=(14+20*world.charge)*(flight===TURBO?1.35:flight===VALVE?.75:1);
    velocity.x=v.x*speed;velocity.z=v.z*speed;
    velocity.y=v.y*speed+3+4*world.charge;
    sound("pitch");
  }
  function fly(dt,forward,strafe){
    airtime+=dt;
    if(!world.diving && (forward || strafe)){
      const steer=(flight===TOWEL?28:flight===VALVE?8:16)*dt/Math.max(1,Math.hypot(forward,strafe));
      const sy=Math.sin(player.yaw),cy=Math.cos(player.yaw);
      velocity.x+=(sy*forward+cy*strafe)*steer;
      velocity.z+=(cy*forward-sy*strafe)*steer;
      const speed=Math.hypot(velocity.x,velocity.z);
      if(speed>56){velocity.x*=56/speed;velocity.z*=56/speed;}
    }
    player.gravity=flight===TOWEL && airtime<1.8 && !world.diving?6:20;
    velocity.y-=player.gravity*dt;
    const oldX=player.x,oldZ=player.z;
    player.x+=velocity.x*dt;
    player.y+=velocity.y*dt;
    player.z+=velocity.z*dt;
    for(const b of country.local.solids){
      if(Math.abs(b.x-player.x)<b.w*.5+.34 && Math.abs(b.z-player.z)<b.d*.5+.34 &&
         player.y-1.71<b.h){
        player.x=oldX;player.z=oldZ;velocity.x=velocity.z=0;
        break;
      }
    }
    const reach=flight===VALVE?1.65:.9;
    let hit=null;
    for(const b of bodies){
      if(b.building && b.state==="rest" && velocity.y>0)continue;
      if(b.building?.remote && b.state==="fixed" && !b.members.some(m=>m.state==="fixed" && m.role!=="foundation" &&
        Math.abs(m.z-player.z)<=m.d*.5+reach && Math.abs(m.x-player.x)<=m.w*.5+reach && Math.abs(m.y-player.y+.4)<=m.h*.5+reach))continue;
      if(b.state==="loose" || (b.kind==="slab" && b.state!=="fixed") || Math.abs(b.z-player.z)>b.d*.5+reach ||
         Math.abs(b.x-player.x)>b.w*.5+reach || Math.abs(b.y-player.y+.4)>b.h*.5+reach)continue;
      if((b.x-player.x)*velocity.x+(b.y-player.y+.4)*velocity.y+(b.z-player.z)*velocity.z>0){
        hit=b;break;
      }
    }
    if(!hit && player.y>1.86)return;
    player.y=Math.max(1.86,player.y);
    const point={x:player.x,y:player.y-.4,z:player.z};
    let radius=world.diving?4.8:hit?2.9:2;
    let force=world.diving?36:clamp(Math.hypot(velocity.x,velocity.z)+2,15,46);
    if(flight===QUAKE){radius=world.diving?6:5;force=world.diving?52:44;}
    if(flight===SPLAT){radius=7;force=26;}
    if(flight===BURP && !airAction){radius=6;force=32;}
    if(flight===VALVE){radius=5;force=33;}
    smash(point,hit,flight,radius,force);
    if(flight===BREAKER && hit?.building && !airAction && player.y>1.86){
      airAction=true;velocity.x*=.8;velocity.z*=.8;return;
    }
    if(hit?.building && !hit.building.side)world.cutaway=3.1;
    world.impact=hit?.kind==="slab" ? .52 : hit?.building ? .38 : 0;player.vy=hit?.building?3:0;
    world.flying=world.diving=false;world.power=powers[selected];flight=0;
  }

  function pulse() {
    if(!world.tools){
      if(world.charging){release(true);cool=.18;return;}
      if(world.flying || cool>0)return;
      world.fist=cool=.28;
      const hit=trace();
      if(hit.target && Math.hypot(hit.x-player.x,hit.y-player.y,hit.z-player.z)<=3.4)
        smash(hit,hit.target,0,1.5,25);
      else if(!population.hit({x:player.x+hit.v.x*1.8,y:player.y-.65+hit.v.y*1.8,z:player.z+hit.v.z*1.8},1.5,25,hit.v.x,hit.v.z))sound("pitch");
      return;
    }
    if(cool>0 || world.held || world.winching)return;
    const hit=trace();
    cool=.31;world.flash=1;world.line=hit;
    world.shake=.08;
    sound("pulse");
    population.hit(hit.target?hit:{x:player.x+hit.v.x*4,y:player.y-.6,z:player.z+hit.v.z*4},3.9,18,hit.v.x,hit.v.z);
    if(!hit.target)return;
    for(const b of bodies)kick(b,hit,3.9);
    burst(hit.x,hit.y,hit.z,0xffb153,1.4);
  }
  function grab() {
    if(!world.tools){
      if(world.flying)dive();
      else if(player.y>1.9+plateAt(world.interior,player.x,player.z,player.y-1.86)){
        world.flying=world.diving=true;world.airMove="";flight=0;
        velocity.x=velocity.z=0;velocity.y=-30;
      }else{world.charging=true;world.charge=0;sound("pull");}
      return;
    }
    if(world.held || world.winching)return;
    // After a miss the magnetic tag stays paired until delivery. Even
    // a car buried in rubble or behind the depot can be recovered.
    const b=foundry && !world.finished && weight.state!=="fixed"?weight:
      express && world.trainDown && !world.delivered?tram:trace().target;
    if(!b || b.kind==="bell" || b.kind==="slab")return;
    world.winching=b;pull=0;
    sound("pull");
  }
  function release(cancel=false) {
    if(world.charging){
      if(!cancel)launch();
      world.charging=false;world.charge=0;
      return;
    }
    const b=world.held;
    if(b){
      const v=aim();
      const speed=cancel?0:34;
      detach(b,v.x*speed,cancel?0:v.y*speed+((express && b===tram) || b===weight?8:4),v.z*speed);
      if(!cancel){b.thrown=true;world.shake=.09;sound("pitch");}
    }
    world.held=world.winching=null;
  }
  function tether(dt) {
    if(world.winching){
      pull+=dt;
      if(pull>=(world.winching.state==="fixed"?.34:.06)){
        const b=world.held=world.winching;
        world.winching=null;
        detach(b,0,0,0);b.state="held";
        world.shake=.065;
        sound("crack");
      }
    }
    if(world.held){
      const b=world.held,v=aim();
      const range=4+Math.max(b.w,b.d)*.5;
      // Offset the carried body below the sight line to leave the target visible.
      b.x+=(player.x+v.x*range-b.x)*dt*9;
      b.z+=(player.z+v.z*range-b.z)*dt*9;
      b.y+=(Math.max(.25+b.h/2,player.y+v.y*range-(b===weight?1.68:1.35))-b.y)*dt*9;
      b.roll*=.85;b.pitch*=.85;
    }
  }
  function checkLoads(g) {
    // A second impact can sever the base during an upper-level fall.
    // Defer that check until the last falling floor has cleared, and
    // never reconsider storeys that have already been released.
    g.dirty=false;
    for(let j=0;j<g.standing;j++){
      const row=g.rows[j];
      let support=0,moment=0,gap=0,span=0;
      for(const b of row)if(b.state==="fixed"){
        gap=0;
        const capacity=(b.beam?1.35:1)*(1-.55*b.strain);
        support+=capacity;
        moment+=capacity*(b.i-(g.width-1)/2);
      }else span=Math.max(span,++gap);
      // Damaged bays carry less weight. A centred failure drops vertically.
      // A loaded floor cannot bridge three consecutive missing bays.
      if((span<3 || j+1===g.standing) && support>g.width*.41 && Math.abs(moment)<support*g.width*.25)continue;
      if(g===tower && !job && !world.tools && player.z>16 && !world.cutaway)world.cutaway=3.1;
      g.standing=j;
      const lean=support?clamp(-moment/(support*g.width*.25),-1,1):0;
      g.fall={base:j*3,first:j,lean,age:0};
      let delay=0;
      for(let k=j;k<g.rows.length;k++){
        const floor=g.rows[k];
        floor.start=delay;
        floor.broken=false;
        delay+=floor.some(b=>b.beam && b.state==="falling")?steel.delay:floor[1].material.delay;
        for(const b of floor)if(b.state==="fixed")b.state="falling";
      }
      sound("rumble");
      break;
    }
  }
  function collapse(g,dt) {
    const f=g.fall;
    f.age+=dt;
    let remaining=false;
    // Each floor follows its own clock. Solve gravity analytically with the
    // same 20 m/s² as loose rubble. No per-bay solver or new debris bodies.
    for(let j=f.first;j<g.rows.length;j++){
      const row=g.rows[j],t=f.age-row.start;
      if(t<=0){remaining=true;break;}
      const drop=10*t*t,angle=f.lean*Math.min(.36,.14*t*t);
      const c=Math.cos(angle),s=Math.sin(angle);
      for(const b of row)if(b.state==="falling"){
        const u=g.side?b.oz-g.z:b.ox-g.x;
        b.y=b.oy-drop-u*s;
        const shift=u*c+f.lean*drop*.09;
        if(g.side){b.z=g.z+shift;b.pitch=angle;}
        else {b.x=g.x+shift;b.roll=-angle;}
        if(b.y>f.base+1.5){remaining=true;continue;}
        b.y=f.base+1.5;
        const speed=Math.min(24,20*t),spread=2+speed*.23;
        const along=f.lean*speed*.16+(random()-.5)*spread;
        const outward=(.35+random())*spread;
        detach(b,g.side?-g.side*outward:along,speed*b.material.bounce,g.side?along:-outward);
        if(!row.broken){
          row.broken=true;
          world.shake=.14;
          sound("crack");
        }
      }
    }
    if(!remaining){
      g.fall=null;
      if(g===tower && f.base<=3)world.towerDown=true;
      if(arcade && f.base<=3 && (g===tower || g===east))world.progress|=g===tower?1:2;
    }
  }
  // Only the velocity into the face contributes to fracture. A glancing
  // impact keeps its tangential motion. Ignore contacts already separating.
  function wallImpact(b,wall,dt){
    const dx=wall.x-b.x,dy=wall.y-b.y,dz=wall.z-b.z;
    const px=(wall.w+b.w)*.5-Math.abs(dx);
    const py=(wall.h+b.h)*.5-Math.abs(dy);
    const pz=(wall.d+b.d)*.5-Math.abs(dz);
    if(px<=0 || py<=0 || pz<=0)return false;
    // On corner entry choose the last face crossed in this step.
    const tx=dx*b.vx>0?px/Math.abs(b.vx):Infinity;
    const ty=dy*b.vy>0?py/Math.abs(b.vy):Infinity;
    const tz=dz*b.vz>0?pz/Math.abs(b.vz):Infinity;
    const entry=Math.min(tx,ty,tz);
    if(entry>dt+1e-6)return false;
    const nx=entry===tx?Math.sign(dx):0;
    const ny=!nx && entry===ty?Math.sign(dy):0;
    const nz=nx || ny?0:Math.sign(dz);
    const speed=b.vx*nx+b.vy*ny+b.vz*nz;
    const m=b.material?.mass??mass[b.kind]??1;
    const load=m*speed*speed/600;
    if(wall.building?.remote){
      if(load>=.015)memberDamage(wall,{x:b.x+nx*b.w*.5,y:b.y+ny*b.h*.5,z:b.z+nz*b.d*.5},load,nx*speed,ny*speed,nz*speed);
      const loss=speed*(wall.state==="fixed"?1+wall.material.bounce:.4);
      b.vx-=nx*loss;b.vy-=ny*loss;b.vz-=nz*loss;
      b.x-=nx*px;b.y-=ny*py;b.z-=nz*pz;
      return true;
    }
    if(load>=.015)memberDamage(wall,{x:b.x+nx*b.w*.5,y:b.y+ny*b.h*.5,z:b.z+nz*b.d*.5},load,nx*speed,ny*speed,nz*speed);
    if(load<.015 || chipped(wall,load)){
      const bounce=speed*(1+wall.material.bounce);
      b.vx-=nx*bounce;b.vy-=ny*bounce;b.vz-=nz*bounce;
      b.x-=nx*px;b.y-=ny*py;b.z-=nz*pz;
      if(load>=.1)burst(b.x+nx*b.w*.5,b.y+ny*b.h*.5,b.z+nz*b.d*.5,wall.material.chip,.28);
    }else{
      const impulse=1.1*speed*m/(m+wall.material.mass);
      detach(wall,nx*impulse,ny*impulse,nz*impulse);
      wall.thrown=b.thrown;
      const loss=impulse*wall.material.mass/m;
      b.vx-=nx*loss;b.vy-=ny*loss;b.vz-=nz*loss;
      world.shake=.07;sound("crack");
    }
    return true;
  }
  // Check only overlapping storeys for moving debris. Rows stay in
  // construction order so simultaneous contacts have a stable winner.
  function contact(b,dt) {
    const hx=b.w*.5,hy=b.h*.5,hz=b.d*.5;
    for(const g of buildings){
      if(Math.abs(g.z-b.z)>=g.halfZ+hz || Math.abs(g.x-b.x)>=g.halfX+hx)continue;
      const end=Math.min(g.standing,Math.ceil((b.y+hy)/3));
      for(let j=Math.max(0,Math.floor((b.y-hy)/3));j<end;j++){
        for(const other of g.rows[j]){
          if(other.state==="fixed" && wallImpact(b,other,dt))return null;
        }
      }
    }
    // Only consider resting street objects, never the whole rubble
    // pile. A receding contact cannot wake a piece or earn new points.
    let sleeper=null;
    for(let i=streetStart;i<homeBodies;++i){
      const other=bodies[i];
      if(other.state!=="fixed" && (sleeper || other.state!=="rest"))continue;
      if(Math.abs(other.z-b.z)*2>=b.d+other.d || Math.abs(other.x-b.x)*2>=b.w+other.w ||
         Math.abs(other.y-b.y)*2>=b.h+other.h)continue;
      if(other.state==="fixed")return other;
      if((other.x-b.x)*b.vx+(other.z-b.z)*b.vz>2)sleeper=other;
    }
    return sleeper;
  }
  function swing(dt) {
    for(const b of bells){
      if(!b.spin && !b.pitch)continue;
      b.spin-=(20/6*Math.sin(b.pitch)+.72*b.spin)*dt;
      b.pitch+=dt*b.spin;
      if(Math.abs(b.spin)+Math.abs(b.pitch)<.003)b.spin=b.pitch=0;
      b.y=10.8-6*Math.cos(b.pitch);
      b.z=b.offset-6*Math.sin(b.pitch);
    }
  }
  function strikeBell(bell,vz,credit) {
    const i=bell===bells[0]?0:1;
    const speed=vz+6*bell.spin*Math.cos(bell.pitch);
    bell.spin=clamp(bell.spin-.046*speed,-1.9,1.9);
    if(credit && Math.abs(speed)>8){
      sound(i?"high":"low");
      burst(bell.x,bell.y,bell.z,bell.color,1.3);
      if(!(world.rung&(1<<i))){
        world.rung|=1<<i;award(900);
        // Each bell unlatches the bottom course of its own gallery.
        for(const o of buildings[i?5:2].rows[0])
          if(o.state==="fixed")detach(o,i?-6:6,5,-3);
        world.shake=.18;
      }
    }
  }
  function chime(b,bell){
    strikeBell(bell,b.vz,b.thrown);
    b.vx*=.55;b.vy*=.6;b.vz*=-.34;b.age=0;b.thrown=false;
  }
  function deliver(b,previousZ) {
    // Test the leading face at the instant it crosses the illuminated
    // opening. Holding a car inside the marker is not a delivery.
    if(b.vz<=4 || previousZ+b.d*.5>=dock.z || b.z+b.d*.5<dock.z)return;
    const back=(b.z+b.d*.5-dock.z)/b.vz;
    if(Math.abs(b.x-back*b.vx-dock.x)>dock.halfWidth || b.y-back*b.vy>dock.height)return;
    world.delivered=true;
    award(1500);
    for(let j=0;j<2;j++)for(const wall of tower.rows[j]){
      if(wall.state==="fixed" && Math.abs(wall.x)<=6)detach(wall,wall.x*1.4,7+random()*4,-6-random()*9);
    }
    burst(dock.x,dock.y,dock.z,0x51fdef,3);
    world.shake=.2;
    sound("rumble");
  }
  // Relative to a crate. The express carries a full load.
  const mass={room:3,pier:4,deck:12,tram:18,express:36,freight:6,van:5,crate:1,weight:6};
  function collide(a,b) {
    const dz=b.z-a.z,pz=(a.d+b.d)*.5-Math.abs(dz);
    if(pz<=0)return;
    const dx=b.x-a.x,px=(a.w+b.w)*.5-Math.abs(dx);
    if(px<=0)return;
    const dy=b.y-a.y,py=(a.h+b.h)*.5-Math.abs(dy);
    if(py<=0)return;
    // Exchange normal momentum and retain tangential motion.
    let nx=0,ny=0,nz=0,depth;
    if(pz<=px && pz<=py){nz=dz<0?-1:1;depth=pz;}
    else if(px<=py){nx=dx<0?-1:1;depth=px;}
    else{ny=dy<0?-1:1;depth=py;}
    const closing=(a.vx-b.vx)*nx+(a.vy-b.vy)*ny+(a.vz-b.vz)*nz;
    if(closing<=0)return;
    const ma=a.material?.mass??mass[a.kind],mb=b.material?.mass??mass[b.kind];
    const share=mb/(ma+mb);
    const impulse=closing*(closing>2?1.22:1),va=impulse*share,vb=impulse-va;
    a.vx-=nx*va;a.vy-=ny*va;a.vz-=nz*va;
    b.vx+=nx*vb;b.vy+=ny*vb;b.vz+=nz*vb;
    const correction=clamp((depth-.01)*.65,0,.25),da=correction*share,db=correction-da;
    a.x-=nx*da;a.y=Math.max(a.h*.5,a.y-ny*da);a.z-=nz*da;
    b.x+=nx*db;b.y=Math.max(b.h*.5,b.y+ny*db);b.z+=nz*db;
    if(closing>7){
      const torque=clamp((dx*nz-dz*nx)*.14,-.5,.5)*closing;
      a.spin=clamp(a.spin+torque*share,-5,5);
      b.spin=clamp(b.spin-torque*(1-share),-5,5);
      if(a.thrown || b.thrown)a.thrown=b.thrown=true;
      if(!impactSound){sound("crack");impactSound=true;}
    }
  }
  // Seven metres covers a full room. Pad both ends for neighbour scans.
  const bands=Math.floor((north-south+6)/7)+1;
  // Remote blocks have their own 128 m debris window and at most
  // sixteen 3-bay buildings with eight floors each.
  const head=new Int16Array(bands+23),next=new Int16Array(homeBodies+16*3*8);
  let impactSound=false;
  function movingContacts(){
    head.fill(0);impactSound=false;
    for(let i=0;i<bodies.length;i++){
      const a=bodies[i];
      if(a.state!=="loose" || a.age<=.065)continue;
      const lane=i<homeBodies?clamp(1+Math.floor((a.z-south+3)/7),1,bands):
        bands+3+clamp(Math.floor((a.z-country.active.z+64)/7),0,18);
      for(let j=lane-1;j<=lane+1;j++)
        for(let k=head[j];k;k=next[k-1])collide(a,bodies[k-1]);
      next[i]=head[lane];head[lane]=i+1;
    }
  }
  function integrate(b,dt) {
    const previousZ=b.z;
    b.age+=dt;
    b.vy-=20*dt;
    b.x+=b.vx*dt;b.z+=b.vz*dt;b.y+=b.vy*dt;
    b.roll+=b.spin*dt;b.pitch+=b.vz*dt*.12;
    if(express && b===tram && !world.delivered)deliver(b,previousZ);
    // Catch slow landings on any exposed storey. Check footprints only
    // when the bottom crosses a floor plane, including holes in the roof.
    let roof=null;
    const g=b.building;
    const speed2=b.vx*b.vx+b.vy*b.vy+b.vz*b.vz;
    const bottom=b.y-b.h*.5,level=Math.ceil(bottom/3);
    if(b.vy<=0 && level>0 && bottom-b.vy*dt>=level*3-.00001){
      for(const owner of buildings){
        if(level>owner.standing || (owner!==g && b.vy < -12 && b.age>.065) ||
           Math.abs(owner.x-b.x)>owner.halfX+b.w*.5 ||
           Math.abs(owner.z-b.z)>owner.halfZ+b.d*.5)continue;
        for(const bay of owner.rows[level-1]){
          if(bay.state==="fixed" && Math.abs(bay.x-b.x)<=(bay.w+b.w)*.5 &&
             Math.abs(bay.z-b.z)<=(bay.d+b.d)*.5){roof=bay;break;}
        }
        if(roof)break;
      }
    }
    const floor=roof?3*level:0;
    if(!roof && speed2>144 && b.age>.065){
      // Up to 0.65m per tick at throwing speed. The thinnest bridge
      // contact plus the smallest cargo is thicker than that travel.
      const other=contact(b,dt);
      if(other?.kind==="slab"){
        tip(other,Math.abs(b.vz),b.y);b.vz*=-.35;
      }else if(other?.kind==="bell")chime(b,other);
      else if(other){
        const sleeping=other.state==="rest",carry=sleeping?.56:.64;
        // The street absorbs downward momentum. A woken prop needs
        // clearance or the same descending car can hit it every tick.
        const lift=3+(sleeping?Math.max(0,b.vy):b.vy)*.35;
        detach(other,(!sleeping && other.rail?other.vx:0)+b.vx*carry,lift,b.vz*carry);
        other.thrown=b.thrown;
        if(sleeping)burst(other.x,other.y,other.z,other.color,.6);
        // The loaded express car can carry through several piers.
        const retained=express && b===tram ? .94 : sleeping?.57:.43;
        b.vx*=retained;b.vz*=retained;b.vy*=retained;
        world.shake=.07;sound("crack");
      }
    }
    if(b.y<=floor+b.h*.5 && b.vy<0){
      if(b.vy<-8)burst(b.x,floor+.3,b.z,b.color,.8);
      if(b.mark && !(world.progress&b.mark)){
        world.progress|=b.mark;award(500);sound("rumble");
      }else if(!railJob && b===tram && !world.trainDown){world.trainDown=true;award(500);sound("rumble");}
      b.y=floor+b.h*.5;
      if(b.vy < -4){
        const bounce=b.kind==="crate"?.42:(b.material?.bounce??.32);
        b.vy*=-bounce;b.vx*=.62;b.vz*=.62;b.spin*=.6;
      }else{
        b.vy=0;
        const speed2=b.vx*b.vx+b.vz*b.vz,drag=(b.kind==="room"?17:11)*dt;
        if(speed2>drag*drag){
          const f=1-drag/Math.sqrt(speed2);
          b.vx*=f;b.vz*=f;b.spin*=1-6*dt;
          b.roll*=1-9*dt;b.pitch*=1-9*dt;
        }else{
          b.state="rest";b.vx=b.vz=b.spin=b.roll=b.pitch=0;
          b.support=roof;
          if(b.building){
            const k=b.j*b.building.width+b.i;
            b.pitch=((k*7)%13-6)*.056;b.roll=((k*11)%9-4)*.05;
            b.h=.35+random()*.8;b.y=floor+b.h*.5+.94*(Math.abs(b.pitch)+Math.abs(b.roll));
          }
        }
      }
    }
    // Reflect only the outward component at the edge of the yard.
    if(g?.remote){
      b.x=clamp(b.x,g.remote.x-64,g.remote.x+64);
      b.z=clamp(b.z,g.remote.z-64,g.remote.z+64);
      return;
    }
    const edge=b.rail?45:limit+9;
    if((b.x<-edge && b.vx<0) || (b.x>edge && b.vx>0))b.vx*=-.36;
    if((b.z<south-3 && b.vz<0) || (b.z>north+3 && b.vz>0))b.vz*=-.36;
    b.x=clamp(b.x,-edge,edge);b.z=clamp(b.z,south-3,north+3);
  }
  function walk(dt,forward,strafe,jump) {
    const p=player, v=dt*9*(.65+.35*Math.min(1,(world.stamina??100)/45))/Math.max(1,Math.hypot(forward,strafe));
    const recoil=world.impact*dt*1.8;
    const dx=(Math.sin(p.yaw)*forward+Math.cos(p.yaw)*strafe)*v-velocity.x*recoil;
    const dz=(Math.cos(p.yaw)*forward-Math.sin(p.yaw)*strafe)*v-velocity.z*recoil;
    const g=world.interior,floor=1.86+plateAt(g,p.x,p.z,p.y-1.86);
    if(jump&&p.y<=floor+.01)p.vy=8.5;
    p.vy-=20*dt;
    let nextY=p.y+p.vy*dt;
    if(g&&p.vy>0){
      const row=g.rows[Math.max(0,Math.floor(p.y/3))]||[];
      for(const b of row)if(b.state==="fixed")for(const m of b.members){
        const bottom=m.y-m.h*.5-.12;
        if(m.role==="floor"&&m.state==="fixed"&&bottom>=p.y&&nextY>bottom&&
           Math.abs(p.x-m.x)<=m.w*.5+.002&&Math.abs(p.z-m.z)<=m.d*.5+.002){nextY=bottom;p.vy=0;}
      }
    }
    p.y=Math.max(floor,nextY);
    if(p.y===floor)p.vy=0;
    let x=p.x+dx,z=p.z+dz;
    // Open the two boulevards and the rail crossing through the curbs.
    if(Math.abs(p.x)<=limit && p.z>=south && p.z<=north){
      if(Math.abs(p.z-4)>4)x=clamp(x,-limit,limit);
      if(Math.abs(Math.abs(p.x)-23)>4)z=clamp(z,south,north);
    }
    if(!dx && !dz)return;
    function slide(b){
      if(b.state!=="fixed" || b.y-b.h*.5>p.y || b.y+b.h*.5<p.y-1.71)return;
      const rx=b.w/2+.34,rz=b.d/2+.34;
      if(Math.abs(b.z-p.z)<rz && Math.abs(b.x-x)<rx)x=p.x;
      if(Math.abs(b.x-x)<rx && Math.abs(b.z-z)<rz)z=p.z;
    }
    for(const g of buildings){
      if(Math.abs(x-g.x)>g.halfX+.34 || Math.abs(z-g.z)>g.halfZ+.34)continue;
      for(let j=Math.max(0,Math.floor((p.y-1.71)/3));j<g.standing && j*3<=p.y;j++)
        for(const b of g.rows[j]){
          if(g.remote||g===world.interior){for(const m of b.members)if(m.role!=="floor" && m.role!=="foundation" && (m.detail!==2||g===world.interior))slide(m);}
          else slide(b);
        }
    }
    for(let i=streetStart;i<homeBodies;i++)slide(bodies[i]);
    for(const b of country.local.solids)slide(b);
    p.x=x;p.z=z;
  }
  function step(dt,forward,strafe,jump,pulsing) {
    world.time+=dt;
    // Keep the impact camera on the shortest arc after full turns.
    if(Math.abs(player.yaw)>Math.PI)player.yaw-=Math.round(player.yaw/(2*Math.PI))*2*Math.PI;
    if(world.cutaway)world.cutaway=world.tools || forward || strafe || jump || pulsing || world.charging?
      0:Math.max(0,world.cutaway-dt);
    for(let i=0;i<lamps.length;i++){
      const a=lamps[i];
      if(a>0 && a<1.54)lamps[i]=Math.min(1.54,a+(1.1+2*a)*dt);
    }
    cool=Math.max(0,cool-dt);
    if((chainLeft-=dt)<=0)world.chain=0;
    world.shake=Math.max(0,world.shake-dt*.52);
    world.flash=Math.max(0,world.flash-dt*6);
    world.fist=Math.max(0,world.fist-dt);world.impact=Math.max(0,world.impact-dt);
    if(world.charging)world.charge=Math.min(1,world.charge+dt/.6);
    if(world.flying){
      if(jump && !lastJump)dive();
      fly(dt,forward,strafe);
    }else{
      player.gravity=20;
      walk(dt,forward,strafe,jump && !world.charging);
    }
    player.speedY=world.flying?velocity.y:player.vy;
    lastJump=jump;
    stream();trackInterior();
    tether(dt);
    if(pulsing)pulse();
    for(const bus of shuttles){
      if(bus.state!=="fixed")continue;
      if(bus.z>=42 || bus.z<=-31)bus.vz=-Math.sign(bus.z)*6;
      const dz=player.z-bus.z;
      if(Math.abs(player.x-bus.x)<bus.w*.5+.34 && dz*bus.vz>=0 &&
         Math.abs(dz)<bus.d*.5+.34+Math.abs(bus.vz)*dt)continue;
      bus.z+=bus.vz*dt;
    }
    if(taxi.state==="fixed" && taxi.vz>0){
      const next=taxi.z+taxi.vz*dt;
      if(player.z<=taxi.z || Math.abs(player.x-taxi.x)>=taxi.w*.5+.34 ||
         player.z-next>=taxi.d*.5+.34)taxi.z=next;
      taxi.vz=clamp((-6-taxi.z)*2,0,5.5);
      if(taxi.vz<.02)taxi.vz=0;
    }
    if(docks)cascade(dt);else if(foundry)swing(dt);else if(deck)bridge(dt);
    for(const g of buildings){
      if(g.dirty && !g.fall)checkLoads(g);
      if(g.fall)collapse(g,dt);
    }
    for(const b of bodies){
      if(b.state==="rest" && b.support && b.support.state!=="fixed"){
        b.state="loose";b.support=null;b.age=0;
      }
      if(b.state==="loose")integrate(b,dt);
    }
    movingContacts();
    stepMembers(dt);
    settleRubble(dt);
    population.step(dt);
    for(const p of dust)if(p.life>0){
      p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;p.life-=dt*.57;p.size+=dt*2;
    }
    for(const p of chips)if(p.life>0){
      p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;p.vy-=22*dt;p.life-=dt*.71;
      if(p.y<0){p.y=0;p.vy*=-.4;}
    }
    const complete=arcade?world.progress===3:rush?world.progress===7:
      docks?world.lanes===3 && world.towerDown:foundry?world.rung===3:world.trainDown && (express?world.delivered:world.towerDown);
    if(complete && !world.finished){world.finished=world.time;sound("win");}
  }
  return Object.assign(world,{step,trace,pulse,grab,release,cycle,tower,tram,weight,bells,slabs,fronts,piers,deck,cars});
}

/* Bounded local street life. No simulation RNG or objective dependencies.
   Preserve the four most recently visited populations independently of
   the settlement building cache. Physics quality does not change counts. */
function yardPopulation(world,door,inside,plateAt){
  const people=[],visible=[],nearby=[],ranked=[],settings={pedestrians:1,enemies:1,detail:1,ragdoll:1,multiplier:0,ragdollCapacity:1},cache=new Map();
  const counts=[0,8,16,28],guards=[0,2,5,8],colors=[0x648c9c,0xc49169,0x779e76,0x926d9e,0xb2a66f];
  const skins=[0xe2b996,0xbc8966,0x946047,0x70483b],MAX=4608,ACTIVE=192,VISIBLE=256,RIGS=192;
  const rigBudgets=[24,48,96,192];
  const rigBudget=()=>settings.ragdoll?rigBudgets[settings.ragdollCapacity]:0;
  const scales=[1,4,16,64,128];
  let zone=undefined,dirty=true,tick=0,rigCount=0,selectX=Infinity,selectZ=Infinity,elapsed=0;
  const rest=[[0,.94,0],[0,1.27,0],[0,1.64,0],[-.23,1.31,0],[-.32,1.06,0],[-.36,.84,0],
    [.23,1.31,0],[.32,1.06,0],[.36,.84,0],[-.14,.52,0],[-.14,.1,0],[.14,.52,0],[.14,.1,0]];
  const links=[[0,1],[1,2],[1,3],[3,4],[4,5],[1,6],[6,7],[7,8],[0,9],[9,10],[0,11],[11,12]]
    .map(([a,b])=>[a,b,Math.hypot(...rest[a].map((v,k)=>v-rest[b][k]))]);
  function configure(opts){
    for(const key of Object.keys(settings))if(Object.hasOwn(opts,key)&&Number.isFinite(+opts[key])){
      const v=Math.max(0,Math.min(key==="multiplier"?4:key==="pedestrians"||key==="enemies"||key==="ragdollCapacity"?3:2,Math.trunc(+opts[key])));
      if(settings[key]!==v){settings[key]=v;if(key==="pedestrians"||key==="enemies"||key==="multiplier"){dirty=true;cache.clear();}}
    }
    if(rigCount>rigBudget()){
      const rigs=people.filter(a=>a.rig).sort((a,b)=>Math.hypot(a.x-world.player.x,a.z-world.player.z)-Math.hypot(b.x-world.player.x,b.z-world.player.z));
      for(let i=rigBudget();i<rigs.length;i++)clearRig(rigs[i]);
    }
    return {...settings};
  }
  function sync(){
    const tile=world.country.active,key=tile?tile.x+","+tile.z:"home";
    if(key===zone&&!dirty)return;
    if(zone!==undefined&&!dirty){for(const a of people)clearRig(a);cache.set(zone,people.slice());while(cache.size>4)cache.delete(cache.keys().next().value);}
    zone=key;people.length=visible.length=nearby.length=0;rigCount=0;selectX=Infinity;selectZ=Infinity;
    if(!dirty&&cache.has(key)){
      people.push(...cache.get(key));cache.delete(key);
      rigCount=people.reduce((n,a)=>n+!!a.rig,0);
      for(const a of people)if(a.building){
        const old=a.building;a.building=world.buildings.find(g=>g.x===old.x&&g.z===old.z)||null;
      }
      return;
    }
    dirty=false;
    const gs=world.buildings.filter(g=>tile?g.remote:g.side&&Math.abs(g.x)<17);
    const cap=tile?.name.endsWith("City")?128:tile?.name.endsWith("Town")?16:4;
    const mult=Math.min(scales[settings.multiplier],cap),n=counts[settings.pedestrians]*mult;
    for(let i=0;i<Math.min(MAX,n+guards[settings.enemies]*mult);i++){
      const g=gs[i%gs.length],enemy=i>=n;if(!g)continue;
      const hash=Math.imul(i+1,2654435761)>>>0;
      const indoor=!!(tile&&enemy&&i%3===0&&(!settings.multiplier||i%12===0));
      const d=door(g,indoor?-g.depth*.5:1.55+(mult>1?(hash%9)*.24:0));
      let ax=d.x-(g.side?0:2.1),bx=d.x+(g.side?0:2.1),az=d.z-(g.side?2.1:0),bz=d.z+(g.side?2.1:0);
      if(!tile){ax=bx=g.x>0?10.5:-10.5;az=g.z-2.5;bz=g.z+2.5;}
      if(mult>1&&tile&&!indoor){
        const span=Math.max(2.1,g.width*1.5-.3);
        if(g.side){az=d.z-span;bz=d.z+span;}else{ax=d.x-span;bx=d.x+span;}
      }
      const t=mult>1?(hash>>>8)/16777216:(i*7%11)/11;
      people.push({id:i,enemy,indoor,building:indoor?g:null,x:ax+(bx-ax)*t,y:0,z:az+(bz-az)*t,
        ax,bx,az,bz,dir:i&1?1:-1,yaw:0,phase:i*.73,speed:enemy?2.1:1+(i%5)*.12,
        color:enemy?0x9e4c42:colors[i%colors.length],skin:skins[i%skins.length],
        state:"walk",timer:0,cool:0,rig:null,vx:0,vy:0,vz:0,lastCoarse:elapsed,active:false});
    }
  }
  // Rank only periodically; all residents retain identity and patrol state.
  // The lightweight far cohort advances on staggered ticks, not full physics.
  function select(){
    const p=world.player;ranked.length=0;
    for(const a of people){
      a.active=false;
      const dx=a.x-p.x,dz=a.z-p.z,d=dx*dx+dz*dz;
      if(d<=64*64){a.rankDistance=d;ranked.push(a);}
    }
    ranked.sort((a,b)=>a.rankDistance-b.rankDistance||a.id-b.id);
    nearby.length=visible.length=0;
    for(let i=0;i<Math.min(ACTIVE,ranked.length);i++){
      const a=ranked[i];a.active=true;a.lastCoarse=elapsed;nearby.push(a);
    }
    for(let i=0;i<Math.min(VISIBLE,ranked.length);i++)visible.push(ranked[i]);
    selectX=p.x;selectZ=p.z;
  }
  function clearRig(a){if(a.rig){a.rig=null;rigCount=Math.max(0,rigCount-1);}}
  function coarse(a){
    const dt=Math.max(0,Math.min(.6,elapsed-(a.lastCoarse??elapsed)));
    a.lastCoarse=elapsed;
    a.cool=Math.max(0,a.cool-dt);
    a.impactCooldown=Math.max(0,(a.impactCooldown||0)-dt);
    if(a.state==="down"){
      clearRig(a);a.timer-=dt;
      if(a.timer<=0){a.state="walk";a.y=0;}
      return;
    }
    const x=a.dir>0?a.bx:a.ax,z=a.dir>0?a.bz:a.az;
    const dx=x-a.x,dz=z-a.z,len=Math.hypot(dx,dz);
    if(len<.12)a.dir*=-1;
    else {
      const v=Math.min(len,a.speed*dt);
      a.x+=dx/len*v;a.z+=dz/len*v;a.phase+=v*4.6;
      a.yaw=Math.atan2(dx,dz);
    }
  }
  function stats(){sync();if(!Number.isFinite(selectX))select();return {total:people.length,pedestrians:people.reduce((n,a)=>n+!a.enemy,0),
    enemies:people.reduce((n,a)=>n+!!a.enemy,0),active:nearby.length,visible:visible.length,ragdolls:rigCount,ragdollBudget:rigBudget()};}
  function pose(a){
    const c=Math.cos(a.yaw),s=Math.sin(a.yaw),stride=Math.sin(a.phase);
    return rest.map(([x,y,z],i)=>{
      if(i>=9)z+=(i<=10?stride:-stride)*(i===10||i===12?.22:.1);
      if(i>=3&&i<=8)z+=(i<=5?-stride:stride)*(i===5||i===8?.15:.07);
      return {x:a.x+x*c+z*s,y:a.y+y,z:a.z-x*s+z*c};
    });
  }
  function knock(a,dx,dz,force){
    if(a.impactCooldown>0)return false;
    if(a.state==="down"){
      a.impactCooldown=.18;
      a.timer=Math.max(a.timer,1.1);
      const vx=dx*force*.23,vz=dz*force*.23,vy=1.2+force*.035;
      if(a.rig){
        for(const p of a.rig){
          const x=p.x-p.px+vx/60,y=p.y-p.py+vy/60,z=p.z-p.pz+vz/60;
          const scale=Math.min(1,.38/Math.max(.001,Math.hypot(x,y,z)));
          p.px=p.x-x*scale;p.py=p.y-y*scale;p.pz=p.z-z*scale;
        }
      }else{
        a.vx=Math.max(-18,Math.min(18,a.vx+vx));
        a.vz=Math.max(-18,Math.min(18,a.vz+vz));
        a.vy=Math.max(-12,Math.min(12,a.vy+vy));
      }
      return true;
    }
    if(a.state!=="walk")return false;
    a.impactCooldown=.18;
    a.state="down";a.timer=a.enemy?2.8:2.2;a.vx=dx*force*.23;a.vz=dz*force*.23;a.vy=2.5+force*.035;
    a.rig=settings.ragdoll&&rigCount<rigBudget()&&(people.length<=36||a.active)?pose(a).map((p,i)=>({...p,px:p.x-(a.vx+(i%3-1)*.7)/60,py:p.y-a.vy/60,pz:p.z-a.vz/60})):null;
    if(a.rig){++rigCount;a.rigClock=0;}
    return true;
  }
  function hit(p,radius,force,nx=0,nz=1){
    sync();if(!Number.isFinite(selectX))select();
    let hits=0;const reach2=(radius+.32)*(radius+.32);
    for(const a of people){
      const x=a.x-p.x,y=a.y+.9-p.y,z=a.z-p.z,d2=x*x+y*y+z*z;
      if(d2>reach2)continue;
      const d=Math.sqrt(d2),len=Math.hypot(x,z);
      hits+=knock(a,len>.15?x/len:nx,len>.15?z/len:nz,force*Math.max(.25,1-d/(radius+.4)));
    }
    return hits;
  }
  function blocked(a,x,z){
    const g=a.building;
    if(!g){
      for(const b of world.buildings)
        if(b.standing&&inside(b,x,z,.16))return true;
      return false;
    }
    if(!inside(g,x,z,-.3))return true;
    for(const b of g.rows[0])if(b.state==="fixed")for(const m of b.members)
      if(m.state==="fixed"&&m.role!=="floor"&&m.role!=="foundation"&&m.y-m.h*.5<1.6&&Math.abs(m.x-x)<m.w*.5+.18&&Math.abs(m.z-z)<m.d*.5+.18)return true;
    return false;
  }
  function rag(a,dt){
    // Fixed 60 Hz integration preserves impulse distance and damping on
    // 30/60/120 Hz adapters. Accumulate fractional frames per active rig.
    a.rigClock=Math.min(.1,(a.rigClock||0)+dt);
    while(a.rigClock+1e-9>=1/60){a.rigClock=Math.max(0,a.rigClock-1/60);ragTick(a,1/60);}
  }
  function ragTick(a,dt){
    const rig=a.rig;
    for(const p of rig){const x=p.x,y=p.y,z=p.z;p.x+=(x-p.px)*.98;p.y+=(y-p.py)*.98-20*dt*dt;p.z+=(z-p.pz)*.98;p.px=x;p.py=y;p.pz=z;}
    for(let pass=0;pass<(settings.ragdoll===2?3:1);pass++){
      for(const [i,j,l] of links){
        const p=rig[i],q=rig[j],dx=q.x-p.x,dy=q.y-p.y,dz=q.z-p.z,k=.5*(1-l/Math.max(.001,Math.hypot(dx,dy,dz)));
        p.x+=dx*k;p.y+=dy*k;p.z+=dz*k;q.x-=dx*k;q.y-=dy*k;q.z-=dz*k;
      }
      for(const p of rig){const floor=plateAt(a.building,p.x,p.z,p.py)+.075;if(p.y<floor){p.y=p.py=floor;p.px=p.x-(p.x-p.px)*.56;p.pz=p.z-(p.z-p.pz)*.56;}}
    }
    a.x=rig[0].x;a.z=rig[0].z;a.y=Math.max(0,rig[0].y-.94);
  }
  function step(dt){
    sync();const p=world.player;
    world.stamina=Math.min(100,(world.stamina??100)+dt*6);world.guardWarning=Math.max(0,(world.guardWarning||0)-dt);
    elapsed+=dt;++tick;
    if(!people.length){nearby.length=visible.length=0;return;}
    if(tick%8===0||!Number.isFinite(selectX)||Math.abs(p.x-selectX)>8||Math.abs(p.z-selectZ)>8)select();
    for(let i=tick%12;i<people.length;i+=12)if(!people[i].active)coarse(people[i]);
    if(!nearby.length)return;
    const bins=new Map();
    function add(b){
      if(Math.abs(b.x-p.x)>68||Math.abs(b.z-p.z)>68||b.vx*b.vx+b.vy*b.vy+b.vz*b.vz<12)return;
      const key=Math.floor(b.x/5)+","+Math.floor(b.z/5);let arr=bins.get(key);if(!arr)bins.set(key,arr=[]);if(arr.length<24)arr.push(b);
    }
    for(const b of world.bodies)if(b.state==="loose"||b.kind==="van")add(b);
    for(const b of world.activeMembers)if(b.state==="loose")add(b);
    for(const a of nearby){
      if(Math.abs(a.x-p.x)>64||Math.abs(a.z-p.z)>64)continue;
      a.cool=Math.max(0,a.cool-dt);
      a.impactCooldown=Math.max(0,(a.impactCooldown||0)-dt);
      if(a.building&&(!world.buildings.includes(a.building)||!a.building.standing))a.building=null;
      if(a.state==="down"){
        if(a.rig&&settings.ragdoll)rag(a,dt);
        else {clearRig(a);a.vy-=20*dt;a.x+=a.vx*dt;a.z+=a.vz*dt;a.y=Math.max(0,a.y+a.vy*dt);if(!a.y){a.vy=0;a.vx*=Math.max(0,1-6*dt);a.vz*=Math.max(0,1-6*dt);}}
        if((a.timer-=dt)<=0){a.state="walk";clearRig(a);a.y=0;if(blocked(a,a.x,a.z)){a.x=(a.ax+a.bx)*.5;a.z=(a.az+a.bz)*.5;}}
        continue;
      }
      const d=Math.hypot(a.x-p.x,a.z-p.z),chase=a.enemy&&(zone!=="home"||world.finished)&&d<7&&Math.abs(p.y-a.y-1.86)<1.8&&(!a.building||a.building===world.interior);
      let x=a.dir>0?a.bx:a.ax,z=a.dir>0?a.bz:a.az;
      if(chase){x=p.x;z=p.z;if(d<1.15&&!a.cool){a.cool=1.2;world.stamina=Math.max(0,world.stamina-10);world.guardWarning=.48;}}
      else if(!a.enemy&&world.flash>.1&&d<5){x=a.x+(a.x-p.x);z=a.z+(a.z-p.z);}
      const dx=x-a.x,dz=z-a.z,len=Math.hypot(dx,dz);
      if(len<.15){if(!chase)a.dir*=-1;}
      else {const speed=Math.min(len,a.speed*(chase?1.35:1)*dt),nx=a.x+dx/len*speed,nz=a.z+dz/len*speed;
        if(!blocked(a,nx,nz)){a.x=nx;a.z=nz;a.yaw=Math.atan2(dx,dz);a.phase+=speed*4.6;}else a.dir*=-1;}
      const ix=Math.floor(a.x/5),iz=Math.floor(a.z/5);
      for(let j=-1;j<=1&&a.state==="walk";j++)for(let i=-1;i<=1&&a.state==="walk";i++)for(const b of bins.get((ix+i)+","+(iz+j))||[]){
        if(Math.abs(a.x-b.x)>b.w*.5+.28||Math.abs(a.z-b.z)>b.d*.5+.28||Math.abs(a.y+.85-b.y)>b.h*.5+.8)continue;
        const speed=Math.hypot(b.vx,b.vy,b.vz),h=Math.hypot(b.vx,b.vz)||1;
        knock(a,b.vx/h,b.vz/h,Math.min(42,speed));break;
      }
    }
  }
  function joints(a){
    if(a.rig)return a.rig;
    if(a.state==="down")return pose(a).map(p=>({x:a.x+(p.y-a.y)*.8,y:a.y+.13+(p.x-a.x)*.25,z:p.z}));
    return pose(a);
  }
  return {people,visible,settings,configure,step,hit,joints,links,stats,max:MAX,activeMax:ACTIVE,rigMax:RIGS};
}
