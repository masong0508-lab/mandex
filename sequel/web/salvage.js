// Midnight Salvage. Units are metres and seconds. Keep the simulation
// independent of the graphics context and of the campaign's saved state.
// Integer counterpart of core/structure_load.h. Each authored bay has four
// column junctions, two beams and two deck links. Only damaged frames solve.
function yardStructureSolve(width,floors,cells){
  if(width<1||width>8||floors<1||floors>16)throw new RangeError("Structural frame bounds");
  const count=width*floors,nodes=width*4;
  const result=Array.from({length:count},()=>({connected:0,damage:Array(8).fill(0),load:Array(4).fill(0)}));
  const design=new Uint16Array(count),incoming=new Uint16Array(count*4),distance=new Uint8Array(count*4).fill(255);
  for(let j=floors-1;j>=0;j--)for(let i=0;i<width;i++){
    const k=j*width+i;design[k]=Math.floor((cells[k].mass+3)/4)+(j+1<floors?design[k+width]:0);
  }
  function edges(first){
    const row=[];
    function edge(a,b,cell,part,strength,capacity,cell2=-1,strength2=0,design2=0){
      if(strength)row.push({a,b,cell,part,strength,design:capacity,cell2,strength2,design2});
    }
    for(let i=0;i<width;i++){
      const c=cells[first+i];if(!c.fixed)continue;const n=i*4;
      edge(n,n+1,i,4,c.beam[0],design[first+i]);edge(n+2,n+3,i,5,c.beam[1],design[first+i]);
      edge(n,n+2,i,6,c.deck[0],design[first+i]);edge(n+1,n+3,i,7,c.deck[1],design[first+i]);
      if(i+1<width&&cells[first+i+1].fixed)for(let side=0;side<2;side++){
        const left=c.beam[side],right=cells[first+i+1].beam[side];
        if(left&&right)edge(n+1+side*2,n+4+side*2,i,4+side,left,design[first+i],i+1,right,design[first+i+1]);
      }
    }return row;
  }
  function damage(out,part,load,capacity){
    if(load>capacity)out.damage[part]=Math.max(out.damage[part],Math.min(64,capacity?Math.ceil((load-capacity)*128/capacity):255));
  }
  for(let j=0;j<floors;j++){
    const first=j*width,row=edges(first),dist=distance.subarray(first*4,(first+width)*4),queue=[];
    for(let n=0;n<nodes;n++){
      const k=first+(n>>2),q=n&3;
      if(cells[k].fixed&&cells[k].column[q]&&(!j||(result[k-width].connected&(1<<q)))){dist[n]=0;queue.push(n);}
    }
    for(let head=0;head<queue.length;head++){
      const n=queue[head];
      for(const a of row){const other=a.a===n?a.b:a.b===n?a.a:-1;
        if(other>=0&&dist[other]===255){dist[other]=dist[n]+1;queue.push(other);}}
    }
    for(let n=0;n<nodes;n++)if(dist[n]!==255)result[first+(n>>2)].connected|=1<<(n&3);
  }
  for(let j=floors-1;j>=0;j--){
    const first=j*width,row=edges(first),dist=distance.subarray(first*4,(first+width)*4),load=new Uint32Array(nodes),edgeLoad=new Uint32Array(row.length);
    let max=0;
    for(let n=0;n<nodes;n++){
      const k=first+(n>>2),q=n&3;if(!cells[k].fixed)continue;
      if(dist[n]===255){result[k].damage[q]=255;continue;}
      load[n]=incoming[k*4+q]+Math.floor(cells[k].mass/4)+(q<cells[k].mass%4?1:0);max=Math.max(max,dist[n]);
    }
    for(let d=max;d>0;d--)for(let n=0;n<nodes;n++)if(dist[n]===d){
      let paths=0;
      for(const a of row){const other=a.a===n?a.b:a.b===n?a.a:-1;if(other>=0&&dist[other]+1===d)paths++;}
      let remain=load[n];
      for(let e=0;e<row.length;e++){
        const a=row[e],other=a.a===n?a.b:a.b===n?a.a:-1;
        if(other>=0&&dist[other]+1===d){const share=Math.floor(remain/paths--);remain-=share;load[other]+=share;edgeLoad[e]+=share;}
      }
    }
    for(let e=0;e<row.length;e++){
      const a=row[e],r=result[first+a.cell],second=a.cell2<0?null:result[first+a.cell2];
      if(dist[a.a]===255&&dist[a.b]===255){r.damage[a.part]=255;if(second)second.damage[a.part]=255;continue;}
      damage(r,a.part,edgeLoad[e],Math.floor(a.design*(a.part<6?192:160)*a.strength/(256*255)));
      if(second)damage(second,a.part,edgeLoad[e],Math.floor(a.design2*192*a.strength2/(256*255)));
    }
    for(let n=0;n<nodes;n++)if(dist[n]===0){
      const k=first+(n>>2),q=n&3,c=cells[k];
      result[k].load[q]=load[n];damage(result[k],q,load[n],Math.floor(design[k]*(c.steel?480:368)*c.column[q]/(256*255)));
      if(j)incoming[(k-width)*4+q]+=load[n];
    }
  }return result;
}
// Two complementary, closed trapezoid prisms. Shape 3/4 turn the same
// section onto an end wall. The split belongs to the recipe, not a hit RNG.
function yardPanelPolygon(shape){
  return shape===1||shape===3?[[-.5,-.5],[.224137931,-.5],[.5,.5],[-.5,.5]]:
    [[-.5,-.5],[.5,-.5],[.5,.5],[-.224137931,.5]];
}
function salvageYard(sound,job=0,hub=false) {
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
          add(x+dx+(plan.width%2?0:1.5),.18,z+dz+front*(d/2+1),1.2,.04,2.6,0xb8b0a0);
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
      if((world.held?.building||world.held?.bay?.building)?.remote ||
        (world.winching?.building||world.winching?.bay?.building)?.remote)release(true);
      for(const g of buildings.slice(homeBlocks)){
        if(g.rows.some(row=>row.some(b=>b.strain || b.state!=="fixed" || b.members.some(m=>m.state!=="fixed" || m.damage))))changed.set(g.key,g);
        parkFurniture(g);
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
        linkFurniture(old);
        for(const row of old.rows)for(const bay of row){
          bodies.push(bay);
          for(const m of bay.viewMembers||bay.members)if(m.state==="loose")activate(m);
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
    const b={x,y,z,w,h,d,color,skin,kind,mapX:x,mapY:y,mapZ:z,roll:0,pitch:0,vx:0,vy:0,vz:0,spin:0,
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
  const deferredMembers=world.deferredMembers=new Set();
  let deferredCursor=null,memberCursor=0,memberPairQuery=0;
  // Signed, non-overlapping integer coordinates for the two spatial grids.
  // Unbounded countryside travel uses an exact fallback outside this window.
  function cellKey(x,y,z){
    if(x>=-1024&&x<1024&&z>=-1024&&z<1024&&y>=-128&&y<128)
      return ((y+128)*2048+x+1024)*2048+z+1024;
    return x+","+y+","+z;
  }
  const memberGrid=new Map(),pairBuckets=[];
  const fixtureGrid=new Map(),fixtureImpactGrid=new Map();
  let fixtureQuery=0;
  const memberMaterial={concrete:{density:2.4,strength:1.5,bounce:.12},steel:{density:7.8,strength:3.2,bounce:.22},
    masonry:{density:1.9,strength:.85,bounce:.12},glass:{density:1.1,strength:.18,bounce:.08},wood:{density:.65,strength:.65,bounce:.23},
    plaster:{density:.85,strength:.28,bounce:.08}};
  const fixings=Object.freeze({nail:.42,screw:.72,bolt:1.8});
  world.fixings=fixings;
  function makeMembers(b,g,top){
    const a=[],D=g.depth,plan=g.plan,front=g.front;
    const axis=(u,l)=>g.side?{x:-g.side*l,z:u}:{x:u,z:l};
    function part(role,u,v,l,w,h,d,material,color,detail=0){
      const q=axis(u,l),p=memberMaterial[material],width=g.side?d:w,depth=g.side?w:d;
      a.push({bay:b,id:g.x+","+g.z+":"+b.i+","+b.j+":"+a.length,role,material,p,u,l,x:b.x+q.x,y:b.y+v,z:b.z+q.z,dx:q.x,dy:v,dz:q.z,
        mapX:b.x+q.x,mapY:b.y+v,mapZ:b.z+q.z,
        w:width,h,d:depth,color,detail,skin:material==="concrete"?25:0,state:"fixed",damage:0,
        mass:Math.max(.035,w*h*d*p.density),vx:0,vy:0,vz:0,roll:0,pitch:0,wr:0,wp:0,
        fastener:material==="wood"?"nail":"bolt",jointDamage:0});
      return a[a.length-1];
    }
    function layers(m){
      const end=m.w<m.d,W=end?m.d:m.w,H=m.h,T=end?m.w:m.d;
      const outward=Math.sign(end?m.dx:m.dz)||1,wood=plan.kind!=="industrial"&&plan.kind!=="office";
      const exterior=Math.min(.022,T*.18),interior=Math.min(.014,T*.12);
      const frameDepth=Math.max(.025,T-exterior-interior-.024),plate=Math.min(.075,H*.22);
      const parts=m.layerParts=[];
      function layer(role,u,v,n,w,h,d,material,color,shape,fastener){
        const p=memberMaterial[material],x=m.x+(end?n:u),z=m.z+(end?u:n);
        const item={bay:b,parent:m,id:m.id+"/"+parts.length,role,material,p,x,y:m.y+v,z,
          dx:x-b.x,dy:m.dy+v,dz:z-b.z,mapX:x,mapY:m.y+v,mapZ:z,
          w:end?d:w,h,d:end?w:d,color,skin:0,detail:0,shape,state:"fixed",damage:0,
          mass:Math.max(.012,w*h*d*p.density*(shape?1/1.16:1)),fastener,jointDamage:0,
          vx:0,vy:0,vz:0,roll:0,pitch:0,wr:0,wp:0};
        parts.push(item);return item;
      }
      for(let side=0;side<2;side++)layer("cladding",(side?1:-1)*W*.21,0,
        outward*(T-exterior)*.5,W*.58,H,exterior,wood?"wood":"steel",m.color,
        (end?3:1)+side,wood?"nail":"screw");
      for(let side=0;side<2;side++){
        const inside=layer("plaster",(side?1:-1)*W*.21,0,
          -outward*(T-interior)*.5,W*.58,H,interior,"plaster",0xe5dcc6,(end?3:1)+side,"screw");
        // Reverse the inside seam so both layers cannot leave the same
        // clean crack. It is a rest-basis flip of the shared prism mesh.
        inside.restRoll=end?Math.PI:0;inside.restPitch=end?0:Math.PI;
      }
      for(const u of [-.4,0,.4])layer("stud",u*W,-plate*.5,0,Math.min(.075,W*.16),H-plate,frameDepth,
        wood?"wood":"steel",wood?0xb4864c:0x808e91,0,wood?"screw":"bolt");
      layer("wallPlate",0,(H-plate)*.5,0,W,plate,frameDepth,wood?"wood":"steel",wood?0x987040:0x7b8589,0,"bolt");
      for(let i=0;i<4;i++)parts[i].supports=i&1?[parts[5],parts[6],parts[7]]:[parts[4],parts[5],parts[7]];
      m.mass=parts.reduce((sum,p)=>sum+p.mass,0);
    }
    // The centre bay has two landings and side strips around a real
    // stairwell. Four breakable, four-tread sections span the opening.
    const s=g.stairs,core=b.i===s.bay;
    if(core&&!top){
      const landing=(D-s.run)/2,strip=(3-s.width)/2;
      b.strips=[];
      for(const side of [-1,1]){
        part("floor",0,1.36,side*(D-landing)/2,3,.28,landing,"concrete",0xb7b3aa);
        part("floor",side*(3-strip)/2,1.36,0,strip,.28,s.run,"concrete",0xb7b3aa);
        b.strips.push(a[a.length-1]);
      }
      b.flight=[];
      for(let k=0;k<4;k++){
        const t=(k+.5)/4;
        part("stair",0,3*t-1.5,front*(.5-t)*s.run,s.width,.75,s.run/4,"concrete",0xc1b6a6);
        b.flight.push(a[a.length-1]);
      }
    }else for(const side of [-1,1])part("floor",0,1.36,side*D/4,3,.28,D/2,"concrete",0xb7b3aa);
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
        for(const edge of [-1,1])part("wall",edge*1.11,-.4,side*(D/2-.05),.57,2.2,.15,"masonry",plan.wall);
      }else{
        part("wall",0,-1.44+sill*.5,side*(D/2-.05),2.66,sill+.12,.18,"masonry",plan.wall);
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
    if(b.i===0 || b.i===g.width-1)part("wall",b.i===0?-1.46:1.46,-.1,0,.18,2.8,D-.36,"masonry",plan.wall);
    const pitched=top&&(plan.kind==="house"||plan.kind==="retail");
    if(top&&!pitched){
      for(const side of [-1,1])part("parapet",0,1.67,side*(D/2-.13),2.99,.43,.22,"masonry",plan.roof);
      if(b.i===0 || b.i===g.width-1)part("parapet",b.i===0?-1.4:1.4,1.67,0,.22,.43,D,"masonry",plan.roof,1);
    }
    // Existing wall envelopes remain intact until the first local failure.
    // The eight parts already exist; revealing them never creates stock.
    for(const m of a)if((m.role==="wall"||m.role==="lintel")&&Math.min(m.w,m.d)<.25)layers(m);
    if(pitched){
      const roof=b.roofParts=[],rise=.93,run=D*.5,span=Math.hypot(run,rise),slope=Math.atan2(rise,run);
      function roofPart(role,u,v,l,w,h,d,material,color,angle=0){
        const m=part(role,u,v,l,w,h,d,material,color);
        m.restRoll=g.side?g.side*angle:0;m.restPitch=g.side?0:angle;
        m.secondary=true;m.fastener=role==="roofSkin"?"nail":role==="ridge"?"bolt":"screw";
        roof.push(m);return m;
      }
      for(const side of [-1,1])roofPart("roofSkin",0,2.085,side*D*.25,3.06,.045,span,"wood",plan.roof,side*slope);
      for(const u of [-.95,.95])for(const side of [-1,1]){
        const m=roofPart("rafter",u,2.005,side*D*.25,.10,.14,span,"wood",0xb78d52,side*slope);
        m.hiddenBy=[roof[side<0?0:1]];
      }
      roofPart("ridge",0,2.55,0,3.06,.12,.12,"wood",0x9d743f);
      roofPart("roofTie",0,1.68,0,.10,.10,D,"wood",0x95703f);
      roof[6].hiddenBy=roof[7].hiddenBy=roof.slice(0,2);
      roof[0].supports=[roof[2],roof[4],roof[6]];roof[1].supports=[roof[3],roof[5],roof[6]];
      const plates=a.filter(m=>m.role==="floor");
      for(const m of roof.slice(2))m.supports=plates.filter(p=>Math.abs(p.dz-m.dz)<p.d*.5+.01&&Math.abs(p.dx-m.dx)<p.w*.5+.01);
    }
    yardFurnishRoom(b,g,part,top);
    return a;
  }
  function block(x,z,width,height,side,color,skin,plan=null,front=null) {
    const depth=plan?plan.depth:7;
    plan=plan??(skin===3?plans.office:skin===2?plans.shop:plans.civic);
    const building={x,z,side,width,depth,plan,front:front??(side?1:-1),standing:height,rows:[],fall:null,dirty:false};
    building.halfX=side?depth*.5:width*1.5;
    building.halfZ=side?width*1.5:depth*.5;
    building.stairs=stairPlan(building);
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
        b.frame={columns:Array(4),beams:Array(2),decks:[[],[]]};
        for(const m of b.members){
          if(m.role==="column")b.frame.columns[(m.u>0?1:0)+(m.l>0?2:0)]=m;
          if(m.role==="beam")b.frame.beams[m.l>0?1:0]=m;
        }
        if(b.strips){b.frame.decks[0]=[b.strips[0]];b.frame.decks[1]=[b.strips[1]];}
        else {const slabs=b.members.filter(m=>m.role==="floor");b.frame.decks=[slabs,slabs];}
        row.push(b);
      }
      building.rows.push(row);
    }
    linkFurniture(building);
    return building;
  }
  const tower=arcade?block(-5.75,18.5,3,9,0,0xffcd71,3):
    block(0,31,7,express?8:rush?10:12,0,0xfff5db,express?3:1);
  const east=arcade?block(5.75,18.5,3,11,0,0x81ffff,3):null;
  const fronts=arcade?[{x:-5.75,y:1.5,z:15},{x:5.75,y:1.5,z:15}]:[];
  // Keep the tested street footprints while giving the starting district
  // homes, guest rooms and workspaces as well as shops and office floors.
  const localPlan=plan=>({...plan,depth:7});
  for(const side of [-1,1]){
    if(!arcade || side>0)block(15*side,-11,5,side===1?6:5,side,0xffe0c5,2);
    block(15*side,12,5,side===1?4:8,side,0xffede1,side===1?3:2,
      side<0?localPlan(plans.apartments):null);
    block(15*side,30,5,side===1?8:6,side,0xdfedff,3,
      side>0?localPlan(plans.hotel):null);
  }
  const outerDoors=[-25,-9,15,32];
  // Outer markets leave the rail crossing and both connecting streets open.
  for(const side of [-1,1]){
    block(side*33,-25,5,3,side,0xffcf99,2,side<0?localPlan(plans.workshop):null);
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
      else{
        // Track coordinates remain fixed while the broken span itself falls.
        const span=world.railApproaches?.spans.find(s=>Math.abs(s.trackX-car.x)<=s.w*.5+.001);
        if(span&&span.state!=="fixed")detach(car,car.vx+span.vx*.2,-1,span.vz*.2);
      }
    }
  }
  // Keep the original street body slots. Drivers relinquish each body
  // permanently when it is struck, so a wreck never snaps back to its route.
  const traffic=[];
  function drive(car,from,to,speed){
    Object.assign(car,{from,to,cruise:Math.abs(speed),direction:Math.sign(speed),vz:speed,wait:0,brake:false});
    traffic.push(car);
  }
  for(const [x,z,color] of [[-4,-7,0xff9643],[5,-1,0x34b5c6],[3.9,15,0xe95748],
      [-4.5,21,0xf5ce69],[6,25,0x939fc8],[-5,-17,0xc0473c],[5,-17,0x68bbac]]){
    if((docks && z>-10 && z<24) || ((arcade || rush) && z>-10))continue;
    const van=body(x,.8,z,2.15,1.6,4.1,color,"van");
    if(z===-17 && x>0){van.color=0xff9643;drive(van,-31,-5.9,5.5);}
    else if(z===-7)drive(van,-12,-1,3.4);
    else if((z===15 || z===21) && !express && !foundry)drive(van,8.6,24,z===15?4.7:-4.1);
    else traffic.push(van);
  }
  for(const side of [-1,1]){
    const bus=body(side*23.5,.8,side*28,2.15,1.6,4.1,side<0?0xffb647:0x59d7cf,"van");
    drive(bus,-31,42,-side*6);
  }
  for(const side of [-1,1]){
    for(const z of [-8,8,21]){
      for(let i=0;i<3;i++)body(side*(8.3+i*.97),.5,z, .95,1,.96,
        i===1?0x50ac9d:0xe08338,"crate",7);
    }
  }
  // The side viaduct is reachable from the pavement. Give its visible
  // supports and spans a finite physical inventory, like the central bridge.
  const railApproaches=world.railApproaches={supports:[],spans:[],parked:[]};
  if(!arcade)for(const side of [-1,1]){
    const caps=[];
    for(let i=0;i<7;i+=2){
      const x=side*(9+i*6);
      const foot=body(x,.38,4,1.9,.76,3.9,0x473851,"rail-support",25);
      foot.approach=true;railApproaches.supports.push(foot);
      let previous=foot;
      for(let k=0;k<3;k++){
        const stem=body(x,.76+(k+.5)*1.4,4,1.3,1.4,3.4,0x763c50,"rail-support",25);
        stem.approach=true;stem.supports=[previous];previous=stem;
        railApproaches.supports.push(stem);
      }
      const cap=body(x,4.98,4,2.6,.78,3.8,0xa6584f,"rail-support",30);
      cap.approach=true;cap.supports=[previous];caps.push(cap);
      railApproaches.supports.push(cap);
    }
    const spans=[];
    for(let i=0;i<7;i++){
      const span=body(side*(9+i*6),5.65,4,6,.7,3.9,0xbdc8dc,"rail-span",6);
      span.approach=true;span.trackX=span.x;span.supports=caps.filter(p=>Math.abs(p.x-span.x)<=6.01);
      spans.push(span);railApproaches.spans.push(span);
    }
    if(!job)for(let k=0;k<3;k++){
      const car=body(side*(11.6+10.3*k),7.65,4,9.8,2.65,2.85,0x9e7e8a,"parked-tram",4);
      car.approach=true;car.supports=spans.filter(p=>Math.abs(p.x-car.x)<(p.w+car.w)*.5);
      railApproaches.parked.push(car);
    }
  }
  function stepRailApproaches(){
    for(const list of [railApproaches.supports,railApproaches.spans,railApproaches.parked])for(const b of list){
      if(b.state!=="fixed"||!b.supports?.some(p=>p.state!=="fixed"))continue;
      const failed=b.supports.find(p=>p.state!=="fixed");
      detach(b,failed.vx*.24,-1,failed.vz*.24);
    }
  }
  if(hub){
    // The dispatch sign belongs to the finite home inventory. Include it
    // before capturing the prefix restored when an outer town is unloaded.
    body(-.78,.8,-10,.12,1.6,.14,0x56746b,"crate",5);
    body(.78,.8,-10,.12,1.6,.14,0x56746b,"crate",5);
    body(0,1.56,-10,1.95,.76,.16,0xf3c276,"crate",5);
  }
  const homeBodies=bodies.length,homeBlocks=buildings.length;
  stream();
  // A flight rises three metres away from the street. The landings line up
  // with the door even in an even-width cottage or a rotated market block.
  function stairPlan(g){
    const bay=Math.floor(g.width/2),u=(bay-(g.width-1)*.5)*3;
    const run=Math.min(5.6,g.depth-3.2),width=1.84;
    const cx=g.x+(g.side?0:u),cz=g.z+(g.side?u:0);
    const axis=g.side?g.side*g.front:-g.front;
    return {bay,run,width,axis,cx,cz,
      point(t,lateral=0){
        const depth=axis*(t-.5)*run;
        return {x:cx+(g.side?depth:lateral),z:cz+(g.side?lateral:depth)};
      },
      along(x,z){return .5+axis*(g.side?x-cx:z-cz)/run;},
      across(x,z){return g.side?z-cz:x-cx;}
    };
  }
  world.interior=null;
  const inside=(g,x,z,margin=0)=>Math.abs(x-g.x)<g.halfX+margin&&Math.abs(z-g.z)<g.halfZ+margin;
  function door(g,offset){
    return g.stairs.point(.5-(g.depth*.5+offset)/g.stairs.run);
  }
  function plateAt(g,x,z,foot){
    if(!g||!inside(g,x,z))return 0;
    for(let j=Math.min(g.standing,Math.floor((foot+.05)/3))-1;j>=0;j--){
      for(const b of g.rows[j]){
        if(b.state!=="fixed"||Math.abs(x-b.x)>b.w*.5+.01||Math.abs(z-b.z)>b.d*.5+.01)continue;
        for(const m of b.members)if(m.role==="floor"&&m.state==="fixed"&&
          Math.abs(x-m.x)<=m.w*.5+.006&&Math.abs(z-m.z)<=m.d*.5+.006)return 3*(j+1);
      }
    }
    return 0;
  }
  function section(g,j,t){
    const b=g.rows[j]?.[g.stairs.bay];
    const m=b?.flight?.[Math.min(3,Math.floor(t*4))];
    return j<g.standing && b?.state==="fixed" && m?.state==="fixed";
  }
  // Use the walking line of the treads for a smooth camera. At a given
  // height only the flight underfoot or the one below it can be reached.
  function walkHeight(g,x,z,foot){
    if(!g||!inside(g,x,z))return 0;
    const s=g.stairs,t=s.along(x,z);
    if(t>=0&&t<=1&&Math.abs(s.across(x,z))<=s.width*.5){
      const j=Math.floor((foot+.28)/3-t);
      if(j>=0&&section(g,j,t))return 3*(j+t);
    }
    return plateAt(g,x,z,foot+.23);
  }
  function fixtureBlocked(x,z,foot,radius=.2,origin=null){
    let furnishing=false;
    const blocks=m=>{
      if(!m.bay||m.state==="spent"||m.state==="fixed"||m.state==="split")return;
      if(m.y+memberHalfY(m)<=foot+.11||m.y-memberHalfY(m)>=foot+1.94)return;
      const hx=memberHalfX(m)+radius,hz=memberHalfZ(m)+radius;
      const dx=Math.abs(m.x-x),dz=Math.abs(m.z-z);
      if(dx>=hx||dz>=hz)return;
      if(origin){
        const ox=Math.abs(m.x-origin.x),oz=Math.abs(m.z-origin.z);
        if(ox<hx&&oz<hz&&(dx>ox+.00001||dz>oz+.00001))return;
      }
      furnishing=true;
    };
    nearbyFixtures(x,foot+.97,z,radius,.97,radius,blocks);
    return furnishing;
  }
  function walkBlocked(g,x,z,foot,radius=.2,origin=null){
    if(fixtureBlocked(x,z,foot,radius,origin))return true;
    if(!g || !inside(g,x,z,radius+.12))return false;
    const s=g.stairs,t=s.along(x,z),side=Math.abs(s.across(x,z));
    const low=Math.max(0,Math.floor((foot-.3)/3));
    const high=Math.min(g.standing-1,Math.floor((foot+1.94)/3));
    for(let j=low;j<=high;j++){
      // The rails along the opening protect the return path. A gap
      // reopens as soon as the strip supporting that rail breaks away.
      if(j>0&&t>0&&t<1&&Math.abs(side-s.width*.5-.04)<radius+.03){
        const below=g.rows[j-1][s.bay];
        if(below.flight&&below.state==="fixed"){
          const strip=below.strips[s.across(x,z)<0?0:1];
          if(strip.state==="fixed")return true;
        }
      }
      if(t>0&&t<1&&side<s.width*.5+radius&&section(g,j,t)){
        const rise=3*(j+t)-foot;
        // No sideways entry through the railing or a stair soffit.
        if(rise>-.95&&rise<2.16&&(side>s.width*.5-radius||rise>.28))return true;
      }
      for(const b of g.rows[j]){
        if(b.state!=="fixed"||Math.abs(x-b.x)>b.w*.5+radius+.1||Math.abs(z-b.z)>b.d*.5+radius+.1)continue;
        for(const m of b.viewMembers||b.members){
          if(m.state!=="fixed"||m.role==="foundation"||m.role==="stair")continue;
          const floor=m.role==="floor",pad=floor?0:radius;
          if(m.y+m.h*.5<=foot+(floor?.28:.11)||m.y-m.h*.5>=foot+1.94)continue;
          if(Math.abs(m.x-x)<m.w*.5+pad&&Math.abs(m.z-z)<m.d*.5+pad)return true;
        }
      }
    }
    return false;
  }
  function ceilingAt(g,x,z,eye){
    let ceiling=Infinity;
    if(!g)return ceiling;
    const s=g.stairs,t=s.along(x,z);
    for(let j=Math.max(0,Math.floor(eye/3));j<g.standing&&3*j<eye+1;j++){
      if(t>0&&t<1&&Math.abs(s.across(x,z))<s.width*.5&&section(g,j,t)){
        const bottom=3*(j+t)-.26;
        if(bottom>=eye-.001)ceiling=Math.min(ceiling,bottom);
      }
      for(const b of g.rows[j])if(b.state==="fixed")for(const m of b.viewMembers||b.members){
        if(m.state!=="fixed"||m.role==="stair"||m.role==="foundation")continue;
        const bottom=m.y-m.h*.5-.09;
        if(bottom>=eye-.001&&Math.abs(x-m.x)<=m.w*.5+.006&&Math.abs(z-m.z)<=m.d*.5+.006)
          ceiling=Math.min(ceiling,bottom);
      }
    }
    return ceiling;
  }
  function propertyPrompt(){
    const p=player,g=world.interior;
    if(world.flying||world.charging||world.held)return null;
    if(g){
      const foot=p.y-1.86,s=g.stairs,t=s.along(p.x,p.z);
      const floor=Math.max(0,Math.floor((foot+.035)/3));
      const climbing=t>0&&t<1&&Math.abs(s.across(p.x,p.z))<=s.width*.5&&
        section(g,Math.round(foot/3-t),t)&&Math.abs(foot-walkHeight(g,p.x,p.z,foot))<.03;
      const across=g.side?p.z-g.z:p.x-g.x;
      const bay=g.rows[floor]?.[clamp(Math.floor((across+g.width*1.5)/3),0,g.width-1)];
      let remaining=0,total=0;
      for(const fixture of bay?.fixtures||[])if(fixture.mount!=="roof"){
        total++;if(fixture.parts.some(m=>m.state!=="spent"))remaining++;
      }
      return {name:g.plan.name,room:bay?.roomName||g.plan.name,furnishings:remaining,totalFurnishings:total,floor,climbing,more:floor>0&&floor+1<g.standing&&t>=1&&
        g.rows[floor][s.bay].state==="fixed"&&g.rows[floor][s.bay].flight?.every(m=>m.state==="fixed")};
    }
    if(Math.abs(p.y-1.86)>.15)return null;
    for(const g of buildings){
      if(!g.standing||!inside(g,p.x,p.z,3))continue;
      const d=door(g,.6);
      if(g.rows[0][g.stairs.bay].state==="fixed"&&Math.hypot(p.x-d.x,p.z-d.z)<2)
        return {name:g.plan.name,enter:true,building:g};
    }
    return null;
  }
  function trackInterior(){
    const p=player,g=world.interior;
    if(g&&(!buildings.includes(g)||!inside(g,p.x,p.z)||!g.standing||p.y>=g.standing*3+1.86))world.interior=null;
    if(!world.interior&&!world.flying)for(const b of buildings){
      if(b.standing&&inside(b,p.x,p.z)&&p.y<b.standing*3+1.86){world.interior=b;break;}
    }
  }
  Object.assign(world,{propertyPrompt,walkHeight,walkBlocked,fixtureBlocked});
  const population=world.population=yardPopulation(world,door,inside,walkHeight);
  // Reuse one short list across all drivers. Only the home district has
  // service lanes, so a neighbouring city's population is never scanned.
  const hazards=[];
  function driveTraffic(dt){
    if(dt<=0)return;
    hazards.length=0;
    for(let i=0;i<homeBodies;i++){
      const b=bodies[i];
      if((i>=streetStart || b.state!=="fixed") && b.y-b.h*.5<1.8)hazards.push(b);
    }
    for(const m of activeMembers)if(m.mass>.35 && Math.abs(m.x)<29 && Math.abs(m.z)<48 && m.y-memberHalfY(m)<1.8)hazards.push(m);
    for(const car of traffic){
      if(car.state!=="fixed")continue;
      const dir=car.direction,hx=car.w*.5,hz=car.d*.5;
      let gap=!dir?0:dir>0?car.to-car.z:car.z-car.from;
      for(const b of hazards){
        if(b===car || Math.abs(car.x-b.x)>hx+b.w*.5+.12)continue;
        const dz=(b.z-car.z)*(dir||1),clear=Math.abs(dz)-hz-b.d*.5;
        // Heavy falling masonry can hit a cab even if the coarser bay
        // proxy misses. Transfer momentum once, without score or RNG.
        if(b.bay && clear<0 && b.y-memberHalfY(b)<car.h && Math.abs(car.x-b.x)<hx+b.w*.5){
          const dx=b.vx-car.vx,dzv=b.vz-car.vz,drop=Math.max(0,-b.vy);
          const share=b.mass/(b.mass+mass.van);
          if((dx*dx+dzv*dzv+drop*drop)*share*share>4){
            car.state="loose";car.age=0;
            car.vx+=dx*share;car.vz+=dzv*share;
            car.spin=clamp((b.x-car.x)*drop*share,-4,4);
            b.vx-=dx*(1-share);b.vz-=dzv*(1-share);b.vy*=.3;
            if(Math.abs(car.x-player.x)+Math.abs(car.z-player.z)<36)sound("crack");
            break;
          }
        }
        if(dz>=0)gap=Math.min(gap,clear-.32);
      }
      if(!dir || car.state!=="fixed")continue;
      if(player.y<3.45 && Math.abs(player.x-car.x)<hx+.5 && (player.z-car.z)*dir>=0)
        gap=Math.min(gap,Math.abs(player.z-car.z)-hz-.72);
      if(!country.active)for(const a of population.people){
        if(a.y<1.6 && Math.abs(a.x-car.x)<hx+.53 && (a.z-car.z)*dir>=0)
          gap=Math.min(gap,Math.abs(a.z-car.z)-hz-.68);
      }
      // Brake over stopping distance. A short crossing just interrupts the
      // route. A persistent obstruction sends the driver back the other way.
      const speed=Math.abs(car.vz);
      const next=Math.min(car.cruise,speed+dt*3.8,Math.sqrt(15*Math.max(0,gap)),Math.max(0,gap)/dt);
      car.brake=next<speed || next<.1;
      car.vz=next*dir;car.z+=car.vz*dt;
      car.wait=next<.05?car.wait+dt:0;
      if(car.wait>1.4){car.direction=-dir;car.wait=car.vz=0;}
    }
  }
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
  // Keep heavy powder separate from short contact sparks. Adjacent slabs
  // landing together displace one cloud. Motion is evaluated at draw time.
  const powder=world.powder=[];
  let powderHead=0;
  function billow(x,y,z,vx,vz,force){
    if(Math.abs(x-player.x)>90 || Math.abs(z-player.z)>90)return;
    for(const a of powder){
      if(world.time-a.start>.27)continue;
      const dx=x-a.x,dy=y-a.y,dz=z-a.z;
      if(dx*dx+dy*dy+dz*dz<12){
        a.force=Math.max(force,a.force);
        return;
      }
    }
    const i=powderHead++%24,a=powder[i]??(powder[i]={});
    a.start=world.time;a.x=x;a.y=y;a.z=z;a.force=force;
    a.vx=clamp(vx,-6,6);a.vz=clamp(vz,-6,6);
    a.seed=(i*17%31)/31;
  }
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
    population.react(b,"structure",Math.min(3,speed/8));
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
      p.mapX=p.x;p.mapY=p.y;p.mapZ=p.z;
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
  function memberBounds(m){
    const r=m.roll,t=m.pitch,w=m.w,h=m.h,d=m.d,rr=m.restRoll||0,rt=m.restPitch||0,old=m.bounds;
    if(old&&old[0]===r&&old[1]===t&&old[2]===w&&old[3]===h&&old[4]===d&&old[8]===rr&&old[9]===rt)return old;
    const sr=Math.sin(r),cr=Math.cos(r),sp=Math.sin(t),cp=Math.cos(t),b=old||(m.bounds=[]);
    b[0]=r;b[1]=t;b[2]=w;b[3]=h;b[4]=d;
    b[8]=rr;b[9]=rt;
    // The common uncut box has no local rest rotation.
    if(!rr&&!rt){
      b[10]=cr;b[11]=cp*sr;b[12]=sp*sr;
      b[13]=-sr;b[14]=cp*cr;b[15]=sp*cr;
      b[16]=0;b[17]=-sp;b[18]=cp;
      b[5]=.5*(Math.abs(cr)*w+Math.abs(sr)*h);
      b[6]=.5*(Math.abs(b[11])*w+Math.abs(b[14])*h+Math.abs(sp)*d);
      b[7]=.5*(Math.abs(b[12])*w+Math.abs(b[15])*h+Math.abs(cp)*d);
      return b;
    }
    const a=Math.cos(rr),e=Math.sin(rr),c=Math.cos(rt),s=Math.sin(rt);
    // Columns of R(pitch) R(roll) R(restPitch) R(restRoll). The same
    // rest basis drives the prism shader, contact bounds and ray clipping.
    for(let i=0;i<3;i++){
      const x=i===0?a:i===1?-e:0,y=i===0?c*e:i===1?c*a:-s,z=i===0?s*e:i===1?s*a:c;
      const xx=cr*x-sr*y,yy=sr*x+cr*y;
      b[10+i*3]=xx;b[11+i*3]=cp*yy-sp*z;b[12+i*3]=sp*yy+cp*z;
    }
    b[5]=.5*(Math.abs(b[10])*w+Math.abs(b[13])*h+Math.abs(b[16])*d);
    b[6]=.5*(Math.abs(b[11])*w+Math.abs(b[14])*h+Math.abs(b[17])*d);
    b[7]=.5*(Math.abs(b[12])*w+Math.abs(b[15])*h+Math.abs(b[18])*d);
    return b;
  }
  function memberHalfX(m){return memberBounds(m)[5];}
  function memberHalfY(m){return memberBounds(m)[6];}
  function memberHalfZ(m){return memberBounds(m)[7];}
  function indexFixtureImpact(m,solid){
    for(const key of m.fixtureCells){
      let cell=fixtureImpactGrid.get(key);
      if(solid){if(!cell)fixtureImpactGrid.set(key,cell=new Set());cell.add(m);}
      else if(cell){cell.delete(m);if(!cell.size)fixtureImpactGrid.delete(key);}
    }
    m.fixtureStatic=solid;
  }
  function removeFixtureCollider(m){
    if(!m.fixtureCells)return;
    if(m.fixtureStatic)indexFixtureImpact(m,false);
    for(const key of m.fixtureCells){const cell=fixtureGrid.get(key);cell.delete(m);if(!cell.size)fixtureGrid.delete(key);}
    m.fixtureCells=m.fixtureRange=null;
  }
  function addFixtureCollider(m){
    if(!m.bay||m.bay.building.furnitureActive===false||m.state==="spent"||m.state==="split"||m.state==="held"||
      m.state==="fixed"&&m.bay.state!=="fixed"){removeFixtureCollider(m);return;}
    const bounds=memberBounds(m),hx=bounds[5],hy=bounds[6],hz=bounds[7],solid=m.state==="fixed"||m.state==="rest";
    const x0=Math.floor((m.x-hx)/4),x1=Math.floor((m.x+hx)/4),y0=Math.floor((m.y-hy)/4),
      y1=Math.floor((m.y+hy)/4),z0=Math.floor((m.z-hz)/4),z1=Math.floor((m.z+hz)/4),old=m.fixtureRange;
    if(old&&old[0]===x0&&old[1]===x1&&old[2]===y0&&old[3]===y1&&old[4]===z0&&old[5]===z1){
      if(m.fixtureStatic!==solid)indexFixtureImpact(m,solid);
      return;
    }
    removeFixtureCollider(m);
    m.fixtureRange=[x0,x1,y0,y1,z0,z1];const cells=m.fixtureCells=[];
    for(let x=x0;x<=x1;x++)
      for(let y=y0;y<=y1;y++)
        for(let z=z0;z<=z1;z++){
          const key=cellKey(x,y,z);let cell=fixtureGrid.get(key);
          if(!cell)fixtureGrid.set(key,cell=new Set());cell.add(m);cells.push(key);
        }
    if(solid)indexFixtureImpact(m,true);
  }
  function nearbyFixtures(x,y,z,hx,hy,hz,visit,index=fixtureGrid){
    const stamp=++fixtureQuery;
    for(let ix=Math.floor((x-hx)/4);ix<=Math.floor((x+hx)/4);ix++)
      for(let iy=Math.floor((y-hy)/4);iy<=Math.floor((y+hy)/4);iy++)
        for(let iz=Math.floor((z-hz)/4);iz<=Math.floor((z+hz)/4);iz++){
          const cell=index.get(cellKey(ix,iy,iz));if(!cell)continue;
          // State changes can remove entries from this Set during the visit.
          for(const m of cell)if(m.fixtureQuery!==stamp&&!(m.state==="fixed"&&m.bay.state!=="fixed")){
            m.fixtureQuery=stamp;visit(m);
          }
        }
  }
  function parkFurniture(g){
    g.furnitureActive=false;
    for(const row of g.rows)for(const b of row)for(const m of b.viewMembers||b.members){
      deferredMembers.delete(m);removeFixtureCollider(m);
    }
  }
  function linkFurniture(g){
    g.furnitureActive=true;
    if(g.furnitureLinked){
      for(const row of g.rows)for(const b of row)for(const m of b.viewMembers||b.members)addFixtureCollider(m);
      return;
    }
    g.furnitureLinked=true;
    g.floorPlates=g.rows.map(row=>row.flatMap(b=>b.members.filter(m=>m.role==="floor")));
    const plates=g.floorPlates.flat();
    for(const row of g.rows)for(const b of row){
      b.fixtureParts=(b.fixtures||[]).flatMap(f=>f.parts);
      for(const m of b.fixtureParts){
        const parents=m.supports||[];
        if(!parents.length){
          const ceiling=m.fixture.mount==="ceiling",edge=m.y+(ceiling?1:-1)*m.h*.5;
          let best=Infinity,support=null;
          for(const plate of plates){
            if(Math.abs(m.x-plate.x)>plate.w*.5+.01||Math.abs(m.z-plate.z)>plate.d*.5+.01)continue;
            const face=plate.y+(ceiling?-1:1)*plate.h*.5;
            const gap=ceiling?face-edge:edge-face;
            if(gap>=-.22&&gap<best){best=gap;support=plate;}
          }
          // Ground-floor furniture is supported by the pavement itself.
          m.mountSupport=best<.65?support:null;
          if(m.mountSupport)(m.mountSupport.supportedParts??=[]).push(m);
        }
        for(const support of parents)(support.supportedParts??=[]).push(m);
        addFixtureCollider(m);
      }
      for(const m of b.members)if(!m.fixture){
        for(const support of m.supports||[])(support.supportedParts??=[]).push(m);
        if(m.role!=="foundation")addFixtureCollider(m);
      }
    }
  }
  function clearMemberSupport(m){
    m.support?.riders?.delete(m);m.support=null;
  }
  function wakeMember(m){
    if(m.state==="spent")return;
    clearMemberSupport(m);m.tip=null;m.state="loose";m.recent=world.time+1.2;activate(m);
  }
  function loseMemberSupport(m){
    for(const child of m.supportedParts||[])if(child.state==="fixed")releaseMember(child,m.vx*.5,Math.min(0,m.vy),m.vz*.5);
    if(m.riders){for(const rider of m.riders)wakeMember(rider);m.riders.clear();}
  }
  function floorBelow(m,bottom){
    let support=null,height=0;
    const hx=memberHalfX(m),hz=memberHalfZ(m),row=Math.floor((bottom+.04)/3);
    // Inventory ownership stays with the authored bay after a throw or
    // carry. Landing support belongs to the piece's current footprint.
    for(const g of buildings){
      if(!g.standing||g.standing*3<=height||m.x<g.x-g.halfX-hx||m.x>g.x+g.halfX+hx||
        m.z<g.z-g.halfZ-hz||m.z>g.z+g.halfZ+hz)continue;
      for(let j=Math.min(g.standing-1,row);j>=0&&3*(j+1)>height;j--){
        let found=false;
        for(const plate of g.floorPlates[j]){
          if(plate.state!=="fixed"||plate.bay.state!=="fixed")continue;
          const top=plate.y+plate.h*.5;
          if(top>bottom+.03||top<=height||Math.abs(m.x-plate.x)>hx+plate.w*.5||Math.abs(m.z-plate.z)>hz+plate.d*.5)continue;
          support=plate;height=top;found=true;
        }
        if(found)break;
      }
    }
    return support;
  }
  function damageFurniture(m,amount,vx,vy,vz){
    if(!m.fixture||m.state==="spent"||amount<=0)return false;
    m.damage=Math.min(1,m.damage+amount);
    if(m.damage>=1){
      removeFixtureCollider(m);clearMemberSupport(m);m.tip=null;m.state="spent";
      deferredMembers.delete(m);
      m.vx=m.vy=m.vz=m.wr=m.wp=0;
      const i=activeMembers.indexOf(m);if(i>=0)activeMembers.splice(i,1);
      loseMemberSupport(m);
      burst(m.x,m.y,m.z,m.color,.23);
    }else if(m.state==="fixed")releaseMember(m,vx,vy,vz);
    else{
      wakeMember(m);m.vx=clamp(m.vx+vx,-24,24);m.vy=clamp(m.vy+vy,-24,24);m.vz=clamp(m.vz+vz,-24,24);
    }
    population.react?.(m,"furnishing",amount);
    return true;
  }
  function expandPanel(m){
    if(!m.layerParts||m.expanded)return;
    m.expanded=true;m.state="split";removeFixtureCollider(m);
    const b=m.bay,list=b.viewMembers||(b.viewMembers=b.members.slice()),at=list.indexOf(m);
    if(at>=0)list.splice(at,1,...m.layerParts);
    for(const child of m.layerParts){
      for(const support of child.supports||[])(support.supportedParts??=[]).push(child);
      addFixtureCollider(child);
    }
  }
  function closestLayer(m,hit){
    let best=null,distance=Infinity;
    for(const part of m.layerParts){
      if(part.state!=="fixed")continue;
      const d=Math.max(0,Math.abs(hit.x-part.x)-part.w*.5)**2+
        Math.max(0,Math.abs(hit.y-part.y)-part.h*.5)**2+
        Math.max(0,Math.abs(hit.z-part.z)-part.d*.5)**2;
      if(d<distance){best=part;distance=d;}
    }
    return best;
  }
  function damageArchitecture(m,hit,energy,vx,vy,vz){
    if(m.layerParts){expandPanel(m);m=closestLayer(m,hit);if(!m)return false;}
    if(m.state==="spent"||m.state==="split"||m.role==="foundation")return false;
    if(m.fixture)return damageFurniture(m,energy,vx,vy,vz);
    if(m.state==="fixed"){
      // Fasteners fail independently of the material. A nailed skin can
      // peel away while its screwed lining and bolted frame keep carrying.
      const resistance=(fixings[m.fastener]||fixings.bolt)+m.p.strength*.12;
      m.jointDamage=(m.jointDamage||0)+energy/resistance;
      m.damage=Math.min(.98,m.damage+energy*.16/m.p.strength);
      if(m.jointDamage<1)return false;
      releaseMember(m,vx,vy,vz);
    }else{
      wakeMember(m);m.vx=clamp(m.vx+vx,-24,24);m.vy=clamp(m.vy+vy,-24,24);m.vz=clamp(m.vz+vz,-24,24);
    }
    return true;
  }
  function impactFixtures(a){
    if(a.vx*a.vx+a.vy*a.vy+a.vz*a.vz<9||!fixtureImpactGrid.size)return;
    const bounds=memberBounds(a),hx=bounds[5],hy=bounds[6],hz=bounds[7];
    nearbyFixtures(a.x,a.y,a.z,hx,hy,hz,m=>{
      if(m===a||!(m.state==="fixed"||m.state==="rest"))return;
      // Mission envelopes already handle cargo against intact buildings.
      // Independent members contact the real construction at every range.
      if(!m.fixture&&m.state==="fixed"&&(!a.bay||!(m.layerParts||m.parent||m.secondary)))return;
      const dx=m.x-a.x,dy=m.y-a.y,dz=m.z-a.z;
      const b=m.bounds,px=hx+b[5]-Math.abs(dx),py=hy+b[6]-Math.abs(dy),pz=hz+b[7]-Math.abs(dz);
      if(px<=0||py<=0||pz<=0)return;
      let nx=0,ny=0,nz=0;
      if(px<=py&&px<=pz)nx=dx<0?-1:1;
      else if(py<=pz)ny=dy<0?-1:1;else nz=dz<0?-1:1;
      const closing=a.vx*nx+a.vy*ny+a.vz*nz;
      if(closing<3)return;
      const weight=a.mass??a.material?.mass??mass[a.kind]??1;
      const amount=Math.min(.72,.14+closing*.045*Math.sqrt(Math.min(8,weight)));
      const share=Math.min(1,weight/(m.mass+.2));
      if(m.fixture)damageFurniture(m,amount,a.vx*share*.55,Math.max(1,a.vy*share*.55),a.vz*share*.55);
      else damageArchitecture(m,{x:a.x+nx*hx,y:a.y+ny*hy,z:a.z+nz*hz},amount,
        a.vx*share*.55,Math.max(1,a.vy*share*.55),a.vz*share*.55);
      // Coarse cargo and room bodies already exchange momentum through
      // their primary envelopes. They wake and push architectural pieces
      // without counting that same rubble as a second mission-body brake.
      if(!a.bay&&!m.fixture)return;
      const brake=1-.25*m.mass/(weight+m.mass);
      a.vx*=brake;a.vy*=brake;a.vz*=brake;
    },fixtureImpactGrid);
  }
  // Residual contact can leave a detached pane balanced on its thin edge.
  // Settle toward the nearest broad face, keeping the lowest corner grounded.
  // Small differences in the final lean keep overlapping sheets distinct.
  function tipToGround(m,support=null){
    clearMemberSupport(m);m.support=support;
    if(support)(support.riders??=new Set()).add(m);
    const edge=m.d<Math.min(m.w,m.h),end=m.w<m.h&&!edge;
    const near=(a,offset)=>offset+Math.PI*Math.round((a-offset)/Math.PI);
    const r=(edge?m.roll:near(m.roll,end?Math.PI/2:0))-(m.restRoll||0)+.045*Math.sin(m.x*6+m.z);
    const t=near(m.pitch,edge?Math.PI/2:0)-(m.restPitch||0)+.045*Math.sin(m.z*5+m.x);
    m.tip={r:m.roll,t:m.pitch,dr:r-m.roll,dt:t-m.pitch,time:0};
    m.vx=m.vy=m.vz=m.wr=m.wp=0;
  }
  function finishTip(m,dt){
    if(m.support&&(m.support.state!=="fixed"||m.support.bay.state!=="fixed")){wakeMember(m);return false;}
    const a=m.tip;
    a.time=Math.min(1,a.time+dt*2.8);
    const f=a.time*a.time*(3-2*a.time);
    m.roll=a.r+a.dr*f;m.pitch=a.t+a.dt*f;
    m.y=(m.support?m.support.y+m.support.h*.5:0)+memberHalfY(m);
    if(a.time===1){m.state="rest";m.tip=null;addFixtureCollider(m);return true;}
    return false;
  }
  function memberPriority(m){
    if(m===world.held||m===world.winching)return 4;
    if(m.recent>world.time)return 3;
    const dx=m.x-player.x,dz=m.z-player.z,distance=dx*dx+dz*dz;
    if(distance<24*24)return 3;
    const forward=dx*Math.sin(player.yaw)+dz*Math.cos(player.yaw);
    return forward>0&&forward*forward>distance*.16?2:1;
  }
  function deferMember(m){
    if(deferredMembers.has(m))return;
    m.fallAt=m.deferredAt=world.time;deferredMembers.add(m);
  }
  function activate(m){
    if(m.state==="spent"||activeMembers.includes(m))return;
    removeFixtureCollider(m);deferredMembers.delete(m);
    if(activeMembers.length<MAX_MEMBERS){activeMembers.push(m);m.scheduledAt=world.time;}
    else{
      let slot=-1,priority=memberPriority(m);
      for(let i=0;i<activeMembers.length;i++){
        const old=activeMembers[i],rank=old.state==="loose"?memberPriority(old):0;
        if(rank<priority){slot=i;priority=rank;if(!rank)break;}
      }
      // Admission changes scheduling only. Never finish an airborne
      // part's fall, zero its velocity, or invent a landing to free a slot.
      if(slot<0)deferMember(m);
      else{
        const old=activeMembers[slot];if(old.state==="loose")deferMember(old);
        activeMembers[slot]=m;m.scheduledAt=world.time;
      }
    }
    addFixtureCollider(m);
  }
  function promoteMembers(){
    if(!deferredMembers.size)return;
    // Inspect a bounded rotating window, then prefer held/recent/near and
    // visible parts. Equal-priority work shares slots after a short lease.
    const candidates=[],count=Math.min(64,deferredMembers.size);
    for(let i=0;i<count;i++){
      if(!deferredCursor)deferredCursor=deferredMembers.values();
      let next=deferredCursor.next();
      if(next.done){deferredCursor=deferredMembers.values();next=deferredCursor.next();}
      if(next.done)break;
      const m=next.value;
      if(m.state!=="loose"||m.bay.building.furnitureActive===false){deferredMembers.delete(m);continue;}
      m.schedulePriority=memberPriority(m);candidates.push(m);
    }
    candidates.sort((a,b)=>b.schedulePriority-a.schedulePriority||a.deferredAt-b.deferredAt);
    let rotated=0,checked=0;
    for(const m of candidates){
      let slot=activeMembers.length;
      if(slot===MAX_MEMBERS){
        if(rotated>=16||checked>=128)break;
        slot=-1;
        while(checked++<128){
          const i=memberCursor++%activeMembers.length,old=activeMembers[i];
          const rank=old.state==="loose"?memberPriority(old):0;
          if(rank<m.schedulePriority||rank===m.schedulePriority&&
            world.time-(old.scheduledAt??-1)>=.1&&world.time-m.deferredAt>=.1){slot=i;break;}
        }
        if(slot<0)continue;
        const old=activeMembers[slot];if(old.state==="loose")deferMember(old);
        rotated++;
      }
      deferredMembers.delete(m);activeMembers[slot]=m;m.scheduledAt=world.time;
    }
  }
  function memberPosition(m){
    const b=m.bay,cr=Math.cos(b.roll),sr=Math.sin(b.roll),cp=Math.cos(b.pitch),sp=Math.sin(b.pitch);
    const v=sr*m.dx+cr*m.dy;
    m.x=b.x+cr*m.dx-sr*m.dy;m.y=b.y+v*cp-m.dz*sp;m.z=b.z+v*sp+m.dz*cp;
    m.roll=b.roll;m.pitch=b.pitch;
  }
  function releaseMember(m,vx,vy,vz){
    if(m.parent&&!m.parent.expanded)expandPanel(m.parent);
    if(m.layerParts){
      expandPanel(m);
      for(const child of m.layerParts)releaseMember(child,vx,vy,vz);
      return;
    }
    if(m.state!=="fixed")return;
    memberPosition(m);
    m.state="loose";m.vx=vx;m.vy=vy;m.vz=vz;m.recent=world.time+1.2;
    m.prevX=m.x;m.prevY=m.y;m.prevZ=m.z;m.prevRoll=m.roll;m.prevPitch=m.pitch;m.poseAt=world.time;m.poseDt=1/60;
    // Off-centre impulses generate angular acceleration about the
    // approximate box inertia, rather than arbitrary spinning blocks.
    const inertiaR=(m.w*m.w+m.h*m.h)/12+.06,inertiaP=(m.d*m.d+m.h*m.h)/12+.06;
    m.wr=clamp((m.dx*vy-m.dy*vx)*.16/inertiaR,-5,5);
    m.wp=clamp((m.dy*vz-m.dz*vy)*.16/inertiaP,-5,5);
    activate(m);
    loseMemberSupport(m);
    if(m.role==="column"||m.role==="beam"||m.role==="floor")m.bay.building.dirty=true;
  }
  function memberDamage(b,hit,energy,vx,vy,vz){
    if(!b.building || b.state!=="fixed" || energy<=0)return;
    // Select the actual element nearest the contact, not the entire bay.
    let nearest=null,dist=Infinity;
    for(const m of b.viewMembers||b.members){
      if(m.state!=="fixed" || m.detail===2 || m.role==="foundation")continue;
      const dx=Math.max(0,Math.abs(hit.x-m.x)-m.w*.5),dy=Math.max(0,Math.abs(hit.y-m.y)-m.h*.5),dz=Math.max(0,Math.abs(hit.z-m.z)-m.d*.5);
      const q=dx*dx+dy*dy+dz*dz+.001*(Math.abs(hit.x-m.x)+Math.abs(hit.y-m.y)+Math.abs(hit.z-m.z));
      if(q<dist){dist=q;nearest=m;}
    }
    if(!nearest&&!b.fixtureParts?.length)return;
    const reach=energy>2?1.2:.45;
    for(const m of b.viewMembers||b.members){
      if(m.state==="spent"||m.role==="foundation"||m.state!=="fixed"&&!m.fixture)continue;
      const d=Math.hypot(Math.max(0,Math.abs(hit.x-m.x)-m.w*.5),Math.max(0,Math.abs(hit.y-m.y)-m.h*.5),Math.max(0,Math.abs(hit.z-m.z)-m.d*.5));
      if(m!==nearest && d>reach)continue;
      if(m.fixture){damageFurniture(m,Math.min(.7,energy*.2)*Math.max(0,1-d/reach),vx,vy,vz);continue;}
      if(m.layerParts||m.parent||m.secondary){
        damageArchitecture(m,hit,energy*(m===nearest?1:Math.max(0,1-d/reach)*.64),vx,vy,vz);continue;
      }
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
      if(standing<4)b.building.dirty=true;
    }
    b.building.dirty=true;
  }
  function memberCollision(a,b){
    const dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
    // stepMembers computes both poses before inserting them into its grid.
    // Pair impulses alter velocity and position, not the current box extent.
    const px=a.bounds[5]+b.bounds[5]-Math.abs(dx),py=a.bounds[6]+b.bounds[6]-Math.abs(dy),pz=a.bounds[7]+b.bounds[7]-Math.abs(dz);
    if(px<=0 || py<=0 || pz<=0)return;
    let nx=0,ny=0,nz=0,depth;
    if(py<=px && py<=pz){ny=dy<0?-1:1;depth=py;}
    else if(px<=pz){nx=dx<0?-1:1;depth=px;}else{nz=dz<0?-1:1;depth=pz;}
    const closing=(a.vx-b.vx)*nx+(a.vy-b.vy)*ny+(a.vz-b.vz)*nz;
    const invA=1/a.mass,invB=1/b.mass,den=invA+invB;
    if(closing>0){
      // Suppress tiny rebound impulses in resting piles. Tangential drag is
      // capped by both Coulomb friction and the impulse needed to stop slip.
      const restitution=closing<.65?0:Math.min(a.p.bounce,b.p.bounce);
      const J=(1+restitution)*closing/den;
      const tx=a.vx-b.vx-closing*nx,ty=a.vy-b.vy-closing*ny,tz=a.vz-b.vz-closing*nz;
      const slip=tx*tx+ty*ty+tz*tz;
      if(slip>1e-8){
        const mu=a.material==="glass"||b.material==="glass"?.17:
                 a.material==="steel"||b.material==="steel"?.28:.48;
        const drag=Math.min(1/den,mu*J/Math.sqrt(slip));
        const fa=drag*invA,fb=drag*invB;
        a.vx-=tx*fa;a.vy-=ty*fa;a.vz-=tz*fa;
        b.vx+=tx*fb;b.vy+=ty*fb;b.vz+=tz*fb;
      }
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
  // A rotating, bounded set of overflow pieces can continue their arcs
  // without entering the detailed pair solver. Wait for actual contact
  // with a surviving plate or street before damping the stored velocity.
  let fallCursor;
  function stepDeferred(){
    const count=Math.min(192,deferredMembers.size);
    for(let i=0;i<count;i++){
      if(!fallCursor)fallCursor=deferredMembers.values();
      let next=fallCursor.next();
      if(next.done){fallCursor=deferredMembers.values();next=fallCursor.next();}
      if(next.done)break;
      const m=next.value;
      if(m.state!=="loose"||m.bay.building.furnitureActive===false||m.tip)continue;
      const step=Math.min(.1,world.time-m.fallAt);
      if(!(step>0))continue;
      m.fallAt=world.time;
      const bottom=m.y-memberHalfY(m);
      m.prevX=m.x;m.prevY=m.y;m.prevZ=m.z;m.prevRoll=m.roll;m.prevPitch=m.pitch;
      m.poseAt=world.time;m.poseDt=step;
      m.x+=m.vx*step;m.z+=m.vz*step;m.y+=(m.vy-10*step)*step;m.vy-=20*step;
      m.roll+=m.wr*step;m.pitch+=m.wp*step;
      const hy=memberHalfY(m);
      if(m.vy<0){
        const support=floorBelow(m,bottom),floor=support?support.y+support.h*.5:0;
        if(m.y-hy<=floor){
          m.y=floor+hy;m.vy=m.vy < -2?-m.vy*m.p.bounce:0;
          const drag=m.vy>0?.63:Math.max(0,1-9*step);
          m.vx*=drag;m.vz*=drag;m.wr*=drag;m.wp*=drag;
        }
      }
      addFixtureCollider(m);
    }
  }
  function stepMembers(dt){
    const grid=memberGrid;
    grid.clear();
    let used=0;
    for(let i=activeMembers.length-1;i>=0;i--)if(activeMembers[i].state!=="loose")activeMembers.splice(i,1);
    promoteMembers();
    stepDeferred();
    const stats=world.debrisStats||(world.debrisStats={});
    stats.active=activeMembers.length;stats.deferred=deferredMembers.size;stats.integrated=stats.coarse=stats.pairs=0;
    for(let i=activeMembers.length-1;i>=0;i--){
      const m=activeMembers[i];if(m.state!=="loose"){activeMembers.splice(i,1);continue;}
      const dx=m.x-player.x,dz=m.z-player.z,distance=dx*dx+dz*dz;
      const priority=memberPriority(m)>=2;
      m.coarseClock=(m.coarseClock||0)+dt;
      if(!priority&&distance>48*48&&m.coarseClock<1/15-1e-6){stats.coarse++;continue;}
      const elapsed=m.coarseClock;m.coarseClock=0;
      m.prevX=m.x;m.prevY=m.y;m.prevZ=m.z;m.prevRoll=m.roll;m.prevPitch=m.pitch;
      m.poseAt=world.time;m.poseDt=elapsed;stats.integrated++;
      const step=elapsed;
      if(m.tip){if(finishTip(m,step))activeMembers.splice(i,1);continue;}
      const oldBottom=m.y-memberHalfY(m);
      m.vy-=20*step;m.x+=m.vx*step;m.y+=m.vy*step;m.z+=m.vz*step;
      m.roll+=m.wr*step;m.pitch+=m.wp*step;
      impactFixtures(m);
      if(m.state!=="loose")continue;
      const hy=memberHalfY(m);
      const support=floorBelow(m,oldBottom);
      const floor=support?support.y+support.h*.5:0;
      // Falling plates and columns can land on surviving floor plates;
      // when a plate loses its support, gravity resumes next tick.
      if(m.y-hy<=floor && m.vy<0){
        m.y=floor+hy;const speed=-m.vy;
        if(speed>7 && (m.material==="masonry" || m.material==="concrete"))
          billow(m.x,floor,m.z,m.vx,m.vz,Math.min(.85,speed*.04));
        m.vy=speed>2?speed*m.p.bounce:0;
        // Concrete grips the road while glass slides. At constant gravity
        // scale the slow-contact drag by elapsed time, including distant ticks.
        const grip=m.material==="glass"?.59:m.material==="steel"?.78:m.material==="wood"?.92:1.12;
        const friction=Math.max(0,1-grip*(speed>2?.38:7*step));
        m.vx*=friction;m.vz*=friction;m.wr*=friction;m.wp*=friction;
        if(speed<2 && m.vx*m.vx+m.vz*m.vz+m.wr*m.wr+m.wp*m.wp<.08){
          tipToGround(m,support);continue;
        }
      }
      // Spatial bins bound pair processing; the larger plates occupy
      // several bins and the pair is tested once using its local index.
      const bounds=memberBounds(m),x0=Math.floor((m.x-bounds[5])/5),x1=Math.floor((m.x+bounds[5])/5),
        y0=Math.floor((m.y-bounds[6])/5),y1=Math.floor((m.y+bounds[6])/5),
        z0=Math.floor((m.z-bounds[7])/5),z1=Math.floor((m.z+bounds[7])/5),stamp=++memberPairQuery;
      let checked=0;
      for(let x=x0;x<=x1&&checked<24;x++)for(let y=y0;y<=y1&&checked<24;y++)for(let z=z0;z<=z1&&checked<24;z++){
        const list=grid.get(cellKey(x,y,z));if(!list)continue;
        for(const other of list){
          if(other.memberPairQuery===stamp)continue;
          other.memberPairQuery=stamp;memberCollision(m,other);stats.pairs++;if(++checked>=24)break;
        }
      }
      for(let x=x0;x<=x1;x++)for(let y=y0;y<=y1;y++)for(let z=z0;z<=z1;z++){
        const key=cellKey(x,y,z);let list=grid.get(key);
        if(!list){
          list=pairBuckets[used]||(pairBuckets[used]=[]);
          used++;grid.set(key,list);
        }
        list.push(m);
      }
    }
    // Release references to unloaded buildings, retaining ordinary bucket capacity.
    for(let i=0;i<used;i++)pairBuckets[i].length=0;
    if(pairBuckets.length>4096)pairBuckets.length=4096;
    // Collision correction can also move an earlier piece. Refresh only
    // changed cell ranges once, after the bounded active pass has finished.
    for(const m of activeMembers)addFixtureCollider(m);
  }
  function detach(b,vx,vy,vz) {
    if(b.kind==="slab"){tip(b,Math.abs(vz),b.y);return;}
    if(b.state==="fixed" || b.state==="falling"){
      population.react(b,b.building||b.approach||b.kind==="pier"||b.kind==="deck"?"structure":"impact",
        b.building?Math.min(3,1+Math.abs(vy)/10):b.approach?2:1);
      award(b===tram?350:b.kind==="van"?100:50);
      burst(b.x,b.y,b.z,b.material?.chip??b.color,.8);
      if(b.building){
        b.building.dirty=true;
        fracture(b,vx,vy,vz);
        // Displaced air escapes at the facade, even on upper floors.
        const g=b.building,dx=-g.side*g.front,dz=g.side?0:g.front;
        const force=b.state==="falling"?Math.min(1.45,.85+(b.oy-b.y)*.04):.65;
        billow(b.x+dx*g.depth*.5,b.y-1.5,b.z+dz*g.depth*.5,dx*4+vx*.3,dz*4+vz*.3,force);
        for(const m of b.viewMembers||b.members){
          if(m.role==="foundation")continue;
          const scale=Math.min(1,2/(m.mass+.3));
          releaseMember(m,vx*scale,vy*scale,vz*scale);
        }
        // Preserve the mission envelope only as a conservative collision proxy.
        b.w=Math.min(2.85,b.w); b.d=Math.min(2.85,b.d);
      }
    }
    if(b.rail && b===tram)world.trainDown=true;
    if(b.kind==="van" && b.state==="fixed")vz+=b.vz;
    b.thrown=false;b.state="loose";b.vx=vx;b.vy=vy;b.vz=vz;b.spin=random()*4-2;b.age=0;
  }
  function aim() {
    const {yaw,pitch}=player;
    return {x:Math.sin(yaw)*Math.cos(pitch),y:Math.sin(pitch),z:Math.cos(yaw)*Math.cos(pitch)};
  }
  function trace() {
    const v=aim(),p=player;
    let best=86,target=null,member=null;
    // Slab test with explicit parallel-axis handling. Do not create
    // three iterators or look up properties by string per candidate.
    const alongX=Math.abs(v.x)>=.00001,alongY=Math.abs(v.y)>=.00001,alongZ=Math.abs(v.z)>=.00001;
    function intersect(b,bay){
      let near=0,far=best;
      if(b.bay&&!b.fixture){
        const a=memberBounds(b),dx=p.x-b.x,dy=p.y-b.y,dz=p.z-b.z;
        const local=[dx*a[10]+dy*a[11]+dz*a[12],dx*a[13]+dy*a[14]+dz*a[15],dx*a[16]+dy*a[17]+dz*a[18]];
        const ray=[v.x*a[10]+v.y*a[11]+v.z*a[12],v.x*a[13]+v.y*a[14]+v.z*a[15],v.x*a[16]+v.y*a[17]+v.z*a[18]];
        const extent=[b.w*.5,b.h*.5,b.d*.5];
        function clip(distance,speed){
          if(Math.abs(speed)<1e-7)return distance>=-1e-7;
          const at=distance/speed;
          if(speed>0)far=Math.min(far,at);else near=Math.max(near,at);
          return near<=far;
        }
        for(let axis=0;axis<3;axis++)if(!clip(extent[axis]-local[axis],ray[axis])||!clip(extent[axis]+local[axis],-ray[axis]))return;
        if(b.shape){
          const polygon=yardPanelPolygon(b.shape),u=b.shape>2?2:0,w=extent[u]*2,h=b.h;
          for(let i=0;i<polygon.length;i++){
            const a=polygon[i],c=polygon[(i+1)%polygon.length],nx=c[1]-a[1],ny=a[0]-c[0];
            if(!clip(nx*a[0]+ny*a[1]-nx*local[u]/w-ny*local[1]/h,nx*ray[u]/w+ny*ray[1]/h))return;
          }
        }
        if(near<best&&far>0){best=near;target=bay;member=b;}
        return;
      }
      const turned=b.fixture&&(b.state!=="fixed"||bay.state!=="fixed");
      const dz=b.z-p.z,rz=turned?memberHalfZ(b):b.d*.5;
      if(alongZ){
        const a=(dz-rz)/v.z,c=(dz+rz)/v.z;
        near=Math.max(near,Math.min(a,c));far=Math.min(far,Math.max(a,c));
        if(near>far)return;
      }else if(Math.abs(dz)>rz)return;
      const dx=b.x-p.x,rx=turned?memberHalfX(b):b.w*.5;
      if(alongX){
        const a=(dx-rx)/v.x,c=(dx+rx)/v.x;
        near=Math.max(near,Math.min(a,c));far=Math.min(far,Math.max(a,c));
        if(near>far)return;
      }else if(Math.abs(dx)>rx)return;
      const dy=b.y-p.y,ry=turned?memberHalfY(b):b.h*.5;
      if(alongY){
        const a=(dy-ry)/v.y,c=(dy+ry)/v.y;
        near=Math.max(near,Math.min(a,c));far=Math.min(far,Math.max(a,c));
      }else if(Math.abs(dy)>ry)return;
      if(near<=far && near<best && far>0){best=near;target=bay;member=b===bay?null:b;}
    }
    for(const bay of bodies){
      if(bay===world.held || (bay.kind==="slab" && bay.state!=="fixed"))continue;
      const g=bay.building;
      const precise=g&&bay.state==="fixed"&&(g.remote||g===world.interior||
        Math.abs(p.x-bay.x)<bay.w*.5+3.5&&Math.abs(p.z-bay.z)<bay.d*.5+3.5);
      const candidates=precise?(bay.viewMembers||bay.members):g&&bay.state!=="fixed"&&bay.fixtureParts?.length?bay.fixtureParts:[bay];
      for(const b of candidates){
        if(b===world.held||b.state==="held")continue;
        if(b!==bay && (b.state==="spent"||b.state!=="fixed"&&!b.fixture||b.role==="foundation"||
            b.detail===2&&!b.fixture&&g!==world.interior))continue;
        if(b.bay&&b.state==="fixed"&&bay.state==="falling")memberPosition(b);
        intersect(b,bay);
      }
    }
    // Detached pieces are queried at their real positions, independently of
    // their original bay. Walk only crossed cells for sleeping street debris.
    let ix=Math.floor(p.x/4),iy=Math.floor(p.y/4),iz=Math.floor(p.z/4);
    const sx=Math.sign(v.x),sy=Math.sign(v.y),sz=Math.sign(v.z);
    const dx=alongX?4/Math.abs(v.x):Infinity,dy=alongY?4/Math.abs(v.y):Infinity,dz=alongZ?4/Math.abs(v.z):Infinity;
    let tx=alongX?((ix+(sx>0?1:0))*4-p.x)/v.x:Infinity;
    let ty=alongY?((iy+(sy>0?1:0))*4-p.y)/v.y:Infinity;
    let tz=alongZ?((iz+(sz>0?1:0))*4-p.z)/v.z:Infinity;
    const stamp=++fixtureQuery;
    for(let cell=0;cell<80;cell++){
      const group=fixtureGrid.get(cellKey(ix,iy,iz));
      if(group)for(const m of group)if((m.state==="rest"||m.state==="loose")&&m.fixtureQuery!==stamp){
        m.fixtureQuery=stamp;intersect(m,m.bay);
      }
      const next=Math.min(tx,ty,tz);if(next>best)break;
      if(tx<=next){ix+=sx;tx+=dx;}if(ty<=next){iy+=sy;ty+=dy;}if(tz<=next){iz+=sz;tz+=dz;}
    }
    return {target,member,v,x:p.x+best*v.x,y:p.y+best*v.y,z:p.z+best*v.z};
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
    if(hit?.building && !hit.building.side)world.cutaway=arcade?4.2:3.1;
    world.impact=hit?.kind==="slab" ? .52 : hit?.building ? .38 : 0;player.vy=hit?.building?3:0;
    world.flying=world.diving=false;world.power=powers[selected];flight=0;
  }

  function dislodge(hit){
    const m=hit.member;
    if(m?.fixture){
      const v=hit.v;
      if(!damageFurniture(m,.56,v.x*5,2+v.y*5,v.z*5))return true;
      population.hit(hit,1.1,8,v.x,v.z);sound("crack");return true;
    }
    if(m&&(m.layerParts||m.parent||m.secondary||m.state!=="fixed")){
      const v=hit.v;
      damageArchitecture(m,hit,.58,v.x*6,2+v.y*6,v.z*6);
      burst(hit.x,hit.y,hit.z,m.color,.28);sound("crack");return true;
    }
    if(!m||!(m.detail===2||m.role==="glass"||m.role==="mullion"||m.role==="stair"))return false;
    const v=hit.v,force=m.role==="stair"?3:7;
    // A desk is two pieces. A pane and its narrow centre frame share a
    // fixing. Knocking out either should not uproot an entire room.
    for(const part of m.bay.members){
      if(part!==m && !(m.role==="desk"&&part.role==="desk") &&
         !((m.role==="glass"||m.role==="mullion")&&(part.role==="glass"||part.role==="mullion")&&
           Math.abs(part.x-m.x)+Math.abs(part.z-m.z)<.15))continue;
      releaseMember(part,v.x*force,2+v.y*force,v.z*force);
    }
    burst(hit.x,hit.y,hit.z,m.color,.42);
    population.hit(hit,1.1,8,v.x,v.z);
    sound("crack");
    return true;
  }
  function pulse() {
    if(!world.tools){
      if(world.charging){release(true);cool=.18;return;}
      if(world.flying || cool>0)return;
      world.fist=cool=.28;
      const hit=trace();
      if(hit.target && Math.hypot(hit.x-player.x,hit.y-player.y,hit.z-player.z)<=3.4){
        if(!dislodge(hit))smash(hit,hit.target,0,1.5,25);
      }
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
    if(hit.member?.fixture){
      damageFurniture(hit.member,.56,hit.v.x*7,2+hit.v.y*7,hit.v.z*7);
      nearbyFixtures(hit.x,hit.y,hit.z,1.4,1.4,1.4,m=>{
        if(m===hit.member)return;
        const distance=Math.hypot(m.x-hit.x,m.y-hit.y,m.z-hit.z);
        if(distance<1.4)damageFurniture(m,.3*(1-distance/1.4),hit.v.x*3,1,hit.v.z*3);
      });
      return;
    }
    if(hit.member&&(hit.member.layerParts||hit.member.parent||hit.member.secondary||hit.member.state!=="fixed")){
      damageArchitecture(hit.member,hit,1.3,hit.v.x*9,3+hit.v.y*9,hit.v.z*9);
      burst(hit.x,hit.y,hit.z,hit.member.color,.45);return;
    }
    for(const b of bodies)kick(b,hit,3.9);
    burst(hit.x,hit.y,hit.z,0xffb153,1.4);
  }
  function fragmentTarget(hit=trace()){
    if(world.flying||world.held||world.winching||player.y>1.9+walkHeight(world.interior,player.x,player.z,player.y-1.86))return null;
    const m=hit?.member;
    return m&&(m.state==="loose"||m.state==="rest")&&Math.hypot(hit.x-player.x,hit.y-player.y,hit.z-player.z)<=(player.pitch>0?3.4:4)?m:null;
  }
  function grab() {
    let hit=null,local=null;
    if(!world.tools){hit=trace();local=fragmentTarget(hit);}
    if(!world.tools&&!local){
      if(world.held||world.winching)return;
      if(world.flying)dive();
      else if(player.y>1.9+walkHeight(world.interior,player.x,player.z,player.y-1.86)){
        world.flying=world.diving=true;world.airMove="";flight=0;
        velocity.x=velocity.z=0;velocity.y=-30;
      }else{world.charging=true;world.charge=0;sound("pull");}
      return;
    }
    if(world.held || world.winching)return;
    // After a miss the magnetic tag stays paired until delivery. Even
    // a car buried in rubble or behind the depot can be recovered.
    hit=hit||trace();
    let b=local||(foundry && !world.finished && weight.state!=="fixed"?weight:
      express && world.trainDown && !world.delivered?tram:hit.member||hit.target);
    if(b?.layerParts){expandPanel(b);b=closestLayer(b,hit);}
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
    if(b&&b.state!=="spent"){
      const v=aim();
      const speed=cancel?0:34;
      const vy=cancel?0:v.y*speed+((express && b===tram) || b===weight?8:4);
      if(b.bay){
        clearMemberSupport(b);b.tip=null;b.state="loose";
        b.recent=world.time+1.2;
        b.vx=v.x*speed;b.vy=vy;b.vz=v.z*speed;activate(b);
      }else detach(b,v.x*speed,vy,v.z*speed);
      if(!cancel){b.thrown=true;world.shake=.09;sound("pitch");}
    }
    world.held=world.winching=null;
  }
  function tether(dt) {
    if(world.winching?.state==="spent")world.winching=null;
    if(world.held?.state==="spent")world.held=null;
    if(world.winching){
      pull+=dt;
      if(pull>=(world.winching.state==="fixed"?.34:.06)){
        const b=world.held=world.winching;
        world.winching=null;
        if(b.bay){
          // Pull the actual component. Its original bay remains a sound room.
          releaseMember(b,0,0,0);clearMemberSupport(b);b.tip=null;
          deferredMembers.delete(b);
          const i=activeMembers.indexOf(b);if(i>=0)activeMembers.splice(i,1);
          removeFixtureCollider(b);b.vx=b.vy=b.vz=b.wr=b.wp=0;
        }else detach(b,0,0,0);
        b.state="held";
        world.shake=.065;
        sound("crack");
      }
    }
    if(world.held){
      const b=world.held,v=aim();
      if(b.bay){b.prevX=b.x;b.prevY=b.y;b.prevZ=b.z;b.prevRoll=b.roll;b.prevPitch=b.pitch;b.poseAt=world.time;b.poseDt=dt;}
      const range=4+Math.max(b.w,b.d)*.5;
      // Offset the carried body below the sight line to leave the target visible.
      b.x+=(player.x+v.x*range-b.x)*dt*9;
      b.z+=(player.z+v.z*range-b.z)*dt*9;
      b.y+=(Math.max(.25+b.h/2,player.y+v.y*range-(b===weight?1.68:1.35))-b.y)*dt*9;
      b.roll*=.85;b.pitch*=.85;
    }
  }
  // The unsupported wing folds about its last intact edge. Motion at
  // the broken joint carries through the stack with a longer lever arm.
  function fallVelocity(g,b,x,z){
    const u=g.width>1?(2*b.i-g.width+1)/(g.width-1):0;
    const row=b.j?g.rows[b.j-1]:null,lower=row?.[b.i];
    if(lower?.state==="falling"&&lower.age===0){
      x=lower.vx*1.068;z=lower.vz*1.068;b.spin=lower.spin;
    }else{
      let cant=0;
      if(lower&&lower.state!=="fixed"){
        cant=Number(row[b.i-1]?.state==="fixed")-Number(row[b.i+1]?.state==="fixed");
        if(lower.state==="loose"||lower.state==="falling"){
          x+=clamp(lower.vx*.23,-4.8,4.8);z+=clamp(lower.vz*.23,-4.8,4.8);
        }
      }
      b.spin=cant*1.6-u*.92;
      if(g.side)z+=cant*1.35-u*.28;else x+=cant*1.35-u*.28;
    }
    b.vx=clamp(x,-8,8);b.vz=clamp(z,-8,8);b.vy=0;b.age=0;b.state="falling";
  }
  // Test only the leading edge, once as it crosses another building.
  // Weak blows bruise a real column or deck. A hard strike can open a
  // gap and wake the neighbouring building's own load solver.
  function fallNeighbour(b,prevX,prevZ,reachX,reachZ,oldX,oldZ,bottom,oldBottom){
    const vx=b.vx,vz=b.vz,down=-b.vy;
    if(vx*vx+vz*vz<.04&&down<3)return false;
    for(const g of buildings){
      if(g===b.building||g.standing<=0||bottom>=g.standing*3)continue;
      const dx=b.x-g.x,dz=b.z-g.z;
      const px=g.halfX+reachX-Math.abs(dx),pz=g.halfZ+reachZ-Math.abs(dz);
      if(px<=0||pz<=0)continue;
      const col=clamp(Math.floor(((g.side?dz:dx)+g.width*1.5)/3),0,g.width-1);
      const top=Math.min(g.standing-1,Math.floor((2*b.y-bottom-.001)/3));
      for(let j=Math.max(0,Math.floor(bottom/3));j<=top;j++){
        const o=g.rows[j][col];if(o.state!=="fixed")continue;
        const roof=oldBottom>=3*(j+1)-.001&&bottom<=3*(j+1);
        const axis=px<pz,sign=(axis?dx:dz)>0?1:-1;
        const speed=roof?down:-(axis?vx:vz)*sign;
        const travel=Math.abs(axis?b.x-prevX:b.z-prevZ)+(axis?reachX-oldX:reachZ-oldZ);
        if(speed<.8||(!roof&&(axis?px:pz)>travel+.07))continue;
        const mass=b.material.mass,share=mass/(mass+o.material.mass);
        const energy=mass*speed*speed/148;
        const tx=vx*share,ty=-down*share*(roof?1:.18),tz=vz*share;
        const survived=chipped(o,energy);
        if(survived){
          const u=g.side?b.z-o.z:b.x-o.x,d=g.side?-g.side*(b.x-o.x):b.z-o.z;
          const m=roof?o.members.find(m=>m.role==="floor"&&(m.l>0)===(d>0)):
            o.frame.columns[Number(u>0)+2*Number(d>0)];
          if(m?.state==="fixed"){
            m.damage=Math.min(1,m.damage+energy*1.65/m.p.strength);
            if(m.damage>=1)releaseMember(m,tx,ty,tz);
          }
        }else detach(o,tx,ty,tz);
        if(roof)b.vy=survived?0:b.vy*share;
        else if(axis)b.vx=survived?-vx*.12:vx*share;
        else b.vz=survived?-vz*.12:vz*share;
        if(survived||energy>.38){
          if(roof)b.y+=3*(j+1)-bottom;
          else if(axis)b.x+=sign*px;else b.z+=sign*pz;
          detach(b,b.vx*.76,b.vy*.22,b.vz*.76);sound("crack");return true;
        }
        return false;
      }
    }
    return false;
  }
  function crushJoint(g,b,speed){
    const upper=g.rows[b.j+1]?.[b.i];
    if(speed<5||upper?.state!=="falling"||upper.y-b.y>3.48||
       Math.abs(upper.x-b.x)>2.8||Math.abs(upper.z-b.z)>2.8)return;
    const kick=Math.min(18,speed)*b.material.mass/(b.material.mass+upper.material.mass);
    upper.vy=Math.min(0,upper.vy+kick*.66);
    const u=b.spin*kick*.36;
    upper.vx=clamp(upper.vx*.72+(g.side?0:u),-10,10);
    upper.vz=clamp(upper.vz*.72+(g.side?u:0),-10,10);
    upper.spin*=-.62;
  }

  // One pivot for an island of newly disconnected rooms. Follow only
  // unbroken beam and column links, never a hole or an earlier fall.
  function swingStart(g,bays,cells){
    if(g.standing||g.swing||g.rows.length<4)return;
    const w=g.width,seen=new Uint8Array(bays.length);
    for(let root=0;root<bays.length;root++){
      if(seen[root]||bays[root].state!=="falling"||bays[root].age!==0)continue;
      const queue=[root],low=bays[root].j;
      let high=low,feet=0,bearing=0,columns=0,vx=0,vz=0,spread=0;
      seen[root]=1;
      for(let a=0;a<queue.length;a++){
        const k=queue[a],b=bays[k];
        high=Math.max(high,b.j);
        columns+=b.i;
        if(b.j===low){feet++;bearing+=b.i;}
        vx+=b.vx;vz+=b.vz;spread+=Math.abs(b.vx)+Math.abs(b.vz);
        for(const j of [b.i?k-1:-1,b.i+1<w?k+1:-1,k-w,k+w]){
          const o=bays[j];if(!o||seen[j]||o.state!=="falling"||o.age!==0)continue;
          if(o.j===b.j){
            if(!cells[k].beam.some((v,q)=>v&&cells[j].beam[q]))continue;
          }else if(!cells[Math.max(k,j)].column.some(Boolean))continue;
          seen[j]=1;queue.push(j);
        }
      }
      if(high-low<3)continue;
      vx/=queue.length;vz/=queue.length;
      spread=spread/queue.length-Math.abs(vx)-Math.abs(vz);
      const eccentric=3*(columns/queue.length-bearing/feet);
      if(g.side)vz+=eccentric;else vx+=eccentric;
      const kick=Math.max(Math.abs(vx),Math.abs(vz));
      if(kick<.08||(feet===w&&spread<.12&&kick<3))continue;
      const z=Math.abs(vz)*.65>Math.abs(vx),sign=(z?vz:vx)<0?-1:1;
      g.swing={z,sign,base:3*low,height:3*(high-low+1),toe:z?g.halfZ:g.halfX,
        rate:feet===w?-.62:-.89,drive:1.62+Math.min(kick*.17,.95),angle:0,clock:0,rooms:queue.map(k=>bays[k])};
      for(const b of g.swing.rooms)b.offset=-1;
      return;
    }
  }
  // Match the native damped rocking, ground catch and overturning
  // moment. The rotating extents are shared by the entire frame.
  function swingStep(g,dt){
    const s=g.swing;if(!s)return false;
    const {z,sign}=s,stop=Math.PI/2,landed=s.angle>=stop;
    const oldS=Math.abs(Math.sin(s.angle)),oldC=Math.cos(s.angle);
    const gap=s.base-10*s.clock*s.clock;
    s.clock+=dt;
    if(!landed){
      if(s.clock<.54)s.rate+=(34*(.072-s.angle)-3.2*s.rate)*dt;
      else s.rate+=(s.drive+(oldS-2*s.toe/s.height*oldC)*30/s.height)*dt;
      if(s.base>3&&gap>0&&10*s.clock*s.clock>=s.base&&s.angle<.24)s.rate*=-.34;
      s.angle=Math.min(stop,s.angle+s.rate*dt);
      if(s.angle>=stop)s.clock=0;
    }
    const a=s.angle,sine=Math.sin(a),sn=Math.abs(sine),cs=Math.cos(a),toe=a<0?-s.toe:s.toe;
    const base=a>=stop?0:Math.max(0,s.base-10*s.clock*s.clock),origin=z?g.z:g.x;
    const along=z===!!g.side,radius=along?1.5:s.toe,across=along?g.depth*.5:1.5;
    const reach=cs*radius+sn*1.5,last=oldC*radius+oldS*1.5;
    const ry=sn*radius+cs*1.5,oldY=oldS*radius+oldC*1.5;
    let left=false;
    for(const b of s.rooms){
      if(b.state!=="falling")continue;
      const h=b.oy-s.base;
      if(!landed){
        const px=b.x,py=b.y,pz=b.z,u=sign*((z?b.oz:b.ox)-origin);
        const pos=origin+sign*(toe+(u-toe)*cs+h*sine);
        if(z)b.z=pos;else b.x=pos;
        b.y=base+h*cs-(u-toe)*sine;
        b.vx=(b.x-px)/dt;b.vy=(b.y-py)/dt;b.vz=(b.z-pz)/dt;
        b.age+=dt;b.roll=z?0:-sign*a;b.pitch=z?sign*a:0;
        if(fallNeighbour(b,px,pz,z?across:reach,z?reach:across,z?across:last,z?last:across,b.y-ry,py-oldY))continue;
        if(a<stop){left=true;continue;}
      }
      const bottom=b.y-ry,lag=(s.height-h)*.004+Math.max(0,bottom)*.012;
      if(s.clock<lag){left=true;continue;}
      b.offset=0;b.y=Math.max(b.h*.5,b.y);
      detach(b,b.vx*.52,bottom<.05?-b.vy*b.material.bounce*.36:b.vy*.44,b.vz*.52);
      world.shake=.14;sound("crack");
    }
    if(!left)g.swing=null;
    return left;
  }

  function checkLoads(g) {
    const bays=g.rows.flat(),strength=m=>m?.state==="fixed"?Math.max(0,255-Math.floor(m.damage*255)):0;
    const cells=bays.map(b=>({fixed:b.state==="fixed"?1:0,mass:Math.round(b.material.mass*16),steel:b.beam?1:0,
      column:b.frame.columns.map(m=>Math.floor(strength(m)*(1-.55*b.strain))),
      beam:b.frame.beams.map(strength),deck:b.frame.decks.map(a=>Math.min(...a.map(strength)))}));
    const loads=yardStructureSolve(g.width,g.rows.length,cells);g.dirty=false;
    let pending=false,fractured=false;
    for(let k=0;k<bays.length;k++){
      const b=bays[k],r=loads[k];if(b.state!=="fixed")continue;
      if(!r.connected){
        let base=b.j;while(base>0&&g.rows[base-1][b.i].state!=="fixed")base--;
        const support=b.j?g.rows[b.j-1][b.i]:b;
        let x=0,z=0,total=0;
        for(let q=0;q<4;q++){const a=strength(support.frame.columns[q]);x+=(q&1)?a:-a;z+=(q&2)?a:-a;total+=a;}
        x=total?-x/total:0;z=total?-z/total:0;
        fallVelocity(g,b,g.side?-g.side*z:x,g.side?x:z);b.offset=base*3;
        for(const m of b.fixtureParts||[])if(m.state==="fixed")releaseMember(m,b.vx,0,b.vz);
        for(const m of b.members)if(m.riders)loseMemberSupport(m);
        population.react(b,"structure",3);
        if(!g.fall){g.fall={age:0};sound("rumble");}
        if(g===tower&&!job&&!world.tools&&player.z>16&&!world.cutaway)world.cutaway=arcade?4.2:3.1;
        fractured=true;continue;
      }
      for(let q=0;q<8;q++)if(r.damage[q]){
        const m=q<4?b.frame.columns[q]:q<6?b.frame.beams[q-4]:
          b.strips?b.frame.decks[q-6][0]:b.frame.decks[q-6][q-6];
        if(!m||m.state!=="fixed")continue;
        pending=true;m.damage=Math.min(1,m.damage+r.damage[q]/255);
        if(m.damage>=1){releaseMember(m,0,-.6,0);burst(m.x,m.y,m.z,m.color,.3);award(10);sound("crack");fractured=true;}
      }
    }
    g.standing=0;for(const b of bays)if(b.state==="fixed")g.standing=b.j+1;
    if(fractured)swingStart(g,bays,cells);
    g.dirty=fractured;g.loadPending=pending;g.loadDelay=pending?.1:0;
    if(!g.fall&&g.standing<=1){
      if(g===tower)world.towerDown=true;
      if(arcade&&(g===tower||g===east))world.progress|=g===tower?1:2;
    }
  }
  function collapse(g,dt) {
    g.fall.age+=dt;let remaining=swingStep(g,dt);
    for(const row of g.rows)for(const b of row)if(b.state==="falling"&&b.offset>=0){
      const prevX=b.x,prevZ=b.z;
      let sr=Math.abs(Math.sin(b.roll)),cr=Math.cos(b.roll),st=Math.abs(Math.sin(b.pitch)),ct=Math.cos(b.pitch);
      let h=sr*b.w+cr*b.h;
      const oldX=.5*(cr*b.w+sr*b.h),oldZ=.5*(st*h+ct*b.d),oldBottom=b.y-.5*(ct*h+st*b.d);
      b.age+=dt;
      const shear=b.spin*clamp((b.age-.2)*3,0,1)*2.2;
      b.vx=clamp(b.vx+((g.side?0:shear)-b.roll*2.5)*dt,-11,11);
      b.vz=clamp(b.vz+((g.side?shear:0)+b.pitch*2.5)*dt,-11,11);
      b.x+=b.vx*dt;b.y+=b.vy*dt-10*dt*dt;b.z+=b.vz*dt;b.vy-=20*dt;
      b.roll=clamp(b.roll-(b.vx*.18+b.roll*.38)*dt,-1.18,1.18);
      b.pitch=clamp(b.pitch+(b.vz*.18-b.pitch*.38)*dt,-1.18,1.18);
      sr=Math.abs(Math.sin(b.roll));cr=Math.cos(b.roll);st=Math.abs(Math.sin(b.pitch));ct=Math.cos(b.pitch);
      h=sr*b.w+cr*b.h;
      const rx=.5*(cr*b.w+sr*b.h),rz=.5*(st*h+ct*b.d),bottom=b.y-.5*(ct*h+st*b.d);
      if(fallNeighbour(b,prevX,prevZ,rx,rz,oldX,oldZ,bottom,oldBottom))continue;
      const level=Math.floor((oldBottom+.0001)/3);
      let below=null;
      if(level>0&&level<=g.standing&&bottom<=level*3){
        const dx=b.x-g.x,dz=b.z-g.z,along=g.side?dz:dx,across=g.side?dx:dz;
        const col=clamp(Math.floor((along+g.width*1.5)/3),0,g.width-1);
        const o=g.rows[level-1][col];
        if(Math.abs(along)<g.width*1.5+(g.side?rz:rx)-.1&&Math.abs(across)<g.depth*.5+(g.side?rx:rz)-.1&&o.state==="fixed")below=o;
      }
      if(!below&&bottom>0){remaining=true;continue;}
      b.offset=below?level*3:0;b.y+=b.offset-bottom;
      const speed=-b.vy;crushJoint(g,b,speed);
      if(below&&speed>6){
        for(const m of below.members)if(m.role==="floor"&&m.state==="fixed"){
          m.damage+=speed*.11/m.p.strength;if(m.damage>=1)releaseMember(m,b.vx,-speed*.25,b.vz);
        }
        below.strain=clamp(below.strain+speed*.018/below.material.resistance,0,1);below.hits=Math.floor(4096*below.strain);g.dirty=true;
        if(below.strain>=1){detach(below,b.vx,-speed*.2,b.vz);b.offset-=3;remaining=true;continue;}
      }
      detach(b,b.vx*.65,speed*b.material.bounce*.2,b.vz*.65);world.shake=.14;sound("crack");
    }
    if(!remaining){
      g.fall=null;
      if(g===tower&&g.standing<=1)world.towerDown=true;
      if(arcade&&g.standing<=1&&(g===tower||g===east))world.progress|=g===tower?1:2;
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
  const mass={room:3,pier:4,deck:12,tram:18,express:36,freight:6,van:5,crate:1,weight:6,
    "rail-support":4,"rail-span":12,"parked-tram":18};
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
    const previousZ=b.z,previousBottom=b.y-b.h*.5;
    b.age+=dt;
    b.vy-=20*dt;
    b.x+=b.vx*dt;b.z+=b.vz*dt;b.y+=b.vy*dt;
    b.roll+=b.spin*dt;b.pitch+=b.vz*dt*.12;
    impactFixtures(b);
    if(express && b===tram && !world.delivered)deliver(b,previousZ);
    // Catch slow landings on any exposed storey. Check footprints only
    // when the bottom crosses a floor plane, including holes in the roof.
    let roof=null;
    const g=b.building;
    const speed2=b.vx*b.vx+b.vy*b.vy+b.vz*b.vz;
    const bottom=b.y-b.h*.5,level=Math.ceil(bottom/3);
    if(b.vy<=0 && level>0 && previousBottom>=level*3-.00001){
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
    const edge=b.approach||b.rail?52:limit+9;
    if((b.x<-edge && b.vx<0) || (b.x>edge && b.vx>0))b.vx*=-.36;
    if((b.z<south-3 && b.vz<0) || (b.z>north+3 && b.vz>0))b.vz*=-.36;
    b.x=clamp(b.x,-edge,edge);b.z=clamp(b.z,south-3,north+3);
  }
  function walk(dt,forward,strafe,jump) {
    const p=player,g=world.interior,foot=p.y-1.86;
    const floor=walkHeight(g,p.x,p.z,foot);
    const grounded=p.vy<=0&&Math.abs(foot-floor)<.025;
    const v=dt*(g?4.8:9)*(.65+.35*Math.min(1,(world.stamina??100)/45))/Math.max(1,Math.hypot(forward,strafe));
    const recoil=world.impact*dt*1.8;
    const dx=(Math.sin(p.yaw)*forward+Math.cos(p.yaw)*strafe)*v-velocity.x*recoil;
    const dz=(Math.cos(p.yaw)*forward-Math.sin(p.yaw)*strafe)*v-velocity.z*recoil;
    if(jump&&grounded)p.vy=8.5;
    p.vy-=20*dt;
    let nextY=p.y+p.vy*dt;
    if(g&&p.vy>0){
      const ceiling=ceilingAt(g,p.x,p.z,p.y);
      if(nextY>ceiling){nextY=ceiling;p.vy=0;}
    }
    p.y=Math.max(1.86+floor,nextY);
    if(p.y===1.86+floor)p.vy=0;
    if(!dx&&!dz)return;
    let x=p.x+dx,z=p.z+dz;
    if(fixtureBlocked(x,p.z,p.y-1.86,.29,p))x=p.x;
    if(fixtureBlocked(x,z,p.y-1.86,.29,p))z=p.z;
    // The breaks in the outer railing open on the four shop forecourts.
    if(Math.abs(p.x)<=limit && p.z>=south && p.z<=north){
      if(Math.abs(p.z-4)>4&&!outerDoors.some(d=>Math.abs(p.z-d)<1.5))x=clamp(x,-limit,limit);
      if(Math.abs(Math.abs(p.x)-23)>4)z=clamp(z,south,north);
    }
    function slide(b){
      if(b.state!=="fixed" || b.y-b.h*.5>p.y || b.y+b.h*.5<p.y-1.71)return;
      const rx=b.w/2+.34,rz=b.d/2+.34;
      if(Math.abs(b.z-p.z)<rz && Math.abs(b.x-x)<rx)x=p.x;
      if(Math.abs(b.x-x)<rx && Math.abs(b.z-z)<rz)z=p.z;
    }
    for(const b of buildings){
      if(!inside(b,x,z,.68))continue;
      if(walkBlocked(b,x,p.z,p.y-1.86,.29,p))x=p.x;
      if(walkBlocked(b,x,z,p.y-1.86,.29,p))z=p.z;
    }
    for(let i=streetStart;i<homeBodies;i++)slide(bodies[i]);
    for(const b of country.local.solids)slide(b);
    p.x=x;p.z=z;
    if(g&&grounded&&p.vy===0){
      const support=walkHeight(g,x,z,foot);
      // Follow short steps down as well as up. Losing support takes the
      // normal ballistic path instead of snapping straight to the street.
      if(Math.abs(support-foot)<=.28)p.y=1.86+support;
    }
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
    driveTraffic(dt);
    stepRailApproaches();
    if(docks)cascade(dt);else if(foundry)swing(dt);else if(deck)bridge(dt);
    for(const g of buildings){
      if(g.loadPending){g.loadDelay-=dt;if(g.loadDelay<=1e-6)g.dirty=true;}
      if(g.dirty)checkLoads(g);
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
      const drag=1/(1+2.1*dt);
      p.vx=(p.vx+.62*dt)*drag;p.vz*=drag;p.vy=(p.vy+.56*dt)*drag;
      p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;p.life-=dt*.57;p.size+=dt*(.8+1.9*p.life);
    }
    for(const p of chips)if(p.life>0){
      p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;p.vy-=22*dt;p.life-=dt*.71;
      const hot=p.color===0xffbe5d;
      if(hot)p.life-=dt*.93;
      if(p.y<p.size*.16){
        p.y=p.size*.16;
        if(p.vy<0){
          const hard=p.vy<-1.2;
          p.vy=hard?-p.vy*(hot?.23:.36):0;
          const drag=hard?.67:1/(1+14*dt);
          p.vx*=drag;p.vz*=drag;
          if(!hard&&p.vx*p.vx+p.vz*p.vz<.04)p.life=0;
        }
      }
    }
    const complete=arcade?world.progress===3:rush?world.progress===7:
      docks?world.lanes===3 && world.towerDown:foundry?world.rung===3:world.trainDown && (express?world.delivered:world.towerDown);
    if(complete && !world.finished){world.finished=world.time;sound("win");}
  }
  return Object.assign(world,{step,trace,fragmentTarget,pulse,grab,release,cycle,tower,tram,weight,bells,slabs,fronts,piers,deck,cars});
}

// Furnish a room once. Every visible component has a finite member identity,
// an actual collider and an acyclic support path; drawing never creates stock.
function yardFurnishRoom(b,g,part,top){
  b.fixtures=[];
  const core=b.i===g.stairs.bay,kind=g.plan.kind,side=b.i<g.stairs.bay?-1:1;
  const u=side*.34,K=g.stairs.run*.5-.15,rear=-Math.min(g.depth*.23,K-.12),front=K-.36;
  const oak=0xa68056,dark=0x434a50,cream=0xcbd0c6,cloth=[0x407e81,0x8d655c,0x738756][(b.i+b.j)%3];
  function fixture(type,label,mount="floor"){
    const f={id:b.i+","+b.j+","+b.fixtures.length,kind:type,label,parts:[],mount};
    b.fixtures.push(f);return f;
  }
  function piece(f,role,x,y,z,w,h,d,material,color,supports=null,skin=0){
    const m=part(role,x,y-1.5,z*g.front,w,h,d,material,color,2);
    m.fixture=f;f.parts.push(m);if(supports?.length)m.supports=supports;
    if(skin)m.skin=skin;return m;
  }
  function table(type,label,x,z,w=1.52,d=.70,h=.80){
    const f=fixture(type,label),legs=[];
    for(const a of [-1,1])for(const c of [-1,1])
      legs.push(piece(f,type+"Leg",x+a*(w*.5-.10),(h-.08)*.5,z+c*(d*.5-.10),.09,h-.08,.09,"wood",dark));
    const top=piece(f,type==="desk"?"desk":type+"Top",x,h-.04,z,w,.08,d,"wood",oak,legs);
    return {f,top};
  }
  function chair(x,z,facing=1){
    const f=fixture("chair","Chair"),legs=[];
    for(const a of [-1,1])for(const c of [-1,1])
      legs.push(piece(f,"chairLeg",x+a*.17,.20,z+c*.16,.055,.40,.055,"wood",dark));
    const seat=piece(f,"chairSeat",x,.445,z,.46,.09,.44,"wood",cloth,legs);
    piece(f,"chairBack",x,.73,z-facing*.19,.46,.49,.075,"wood",cloth,[seat]);
    return f;
  }
  function shelf(x,z,industrial=false){
    const f=fixture(industrial?"storageRack":"stockedShelf",industrial?"Storage rack":"Stocked shop shelf");
    const material=industrial?"steel":"wood",tone=industrial?0x647b80:0x6e5140;
    // Keep the rear panel as the legacy shelf target. The gap between the
    // middle and upper stock rows leaves the existing aimed punch unobscured.
    const back=piece(f,"shelf",x,.91,z,1.64,1.82,.065,material,tone);
    for(const a of [-1,1])piece(f,"shelfSide",x+a*.795,.91,z+.17,.07,1.82,.41,material,tone,[back]);
    for(const [row,y] of [.17,.70,1.42].entries()){
      const board=piece(f,"shelfBoard",x,y,z+.18,1.64,.055,.42,material,industrial?0x879092:oak,[back]);
      for(const a of [-1,1])piece(f,"stock",x+a*.35,y+.18,z+.20,.49,.28,.27,"wood",
        [0xc99550,0x548e87,0xb65843,0xbba98a][(row+(a+1)/2+b.j)%4],[board]);
    }
    return f;
  }
  function cabinet(type,label,x,z,w=1.48,h=1.28,d=.52){
    const f=fixture(type,label),base=piece(f,type+"Base",x,.08,z,w,.16,d,"wood",dark);
    const sides=[];
    for(const a of [-1,1])sides.push(piece(f,type+"Side",x+a*(w*.5-.04),h*.5+.04,z,.08,h-.08,d,"wood",oak,[base]));
    const back=piece(f,type+"Back",x,h*.5,z-d*.5+.025,w-.12,h-.12,.05,"wood",dark,[base]);
    piece(f,type+"Top",x,h-.035,z,w,.07,d,"wood",oak,sides);
    const rows=type==="wardrobe"?2:3;
    for(let i=0;i<rows;i++){
      const doors=type==="wardrobe",xx=doors?x+(i-.5)*(w-.14)*.5:x;
      piece(f,doors?"wardrobeDoor":"drawer",xx,doors?h*.52:.27+i*(h-.22)/3,z+d*.5+.025,
        doors?(w-.18)*.5:w-.14,doors?h-.18:(h-.26)/3,.06,"wood",doors?0x8e6f54:0x717d80,[back]);
    }
    return f;
  }
  function monitor(f,top,x,z){
    const y=top.y-b.y+1.5+top.h*.5;
    const base=piece(f,"monitorFoot",x,y+.025,z,.28,.05,.20,"steel",dark,[top]);
    const stem=piece(f,"monitorStem",x,y+.15,z,.065,.23,.06,"steel",dark,[base]);
    const rim=piece(f,"monitorCase",x,y+.37,z,.58,.38,.075,"wood",0x29363e,[stem]);
    piece(f,"monitorScreen",x,y+.37,z+.046,.50,.30,.018,"glass",0x5ca6a2,[rim]);
    piece(f,"keyboard",x,y+.02,z+.22,.38,.035,.14,"wood",0x384449,[top]);
  }
  function sofa(x,z){
    const f=fixture("sofa","Upholstered sofa"),feet=[];
    for(const a of [-1,1])feet.push(piece(f,"sofaFoot",x+a*.57,.065,z,.15,.13,.65,"wood",dark));
    const frame=piece(f,"sofaFrame",x,.23,z,1.65,.24,.73,"wood",0x365459,feet);
    piece(f,"sofaBack",x,.64,z-.285,1.65,.64,.16,"wood",cloth,[frame]);
    for(const a of [-1,1]){
      piece(f,"sofaArm",x+a*.76,.49,z+.02,.13,.40,.70,"wood",cloth,[frame]);
      piece(f,"sofaCushion",x+a*.35,.43,z+.07,.66,.16,.53,"wood",0x6fa5a0,[frame]);
    }
  }
  function consoleUnit(x,z){
    const {f,top}=table("mediaConsole","Television console",x,z,1.35,.40,.48);
    const foot=piece(f,"tvFoot",x,.54,z,.34,.08,.24,"wood",dark,[top]);
    const rim=piece(f,"television",x,.91,z,1.04,.66,.10,"wood",0x25343d,[foot]);
    piece(f,"tvScreen",x,.91,z+.059,.93,.55,.018,"glass",0x547e88,[rim]);
  }
  function kitchen(x,z){
    const f=fixture("kitchenette","Kitchen counter, sink and cooker");
    const base=piece(f,"kitchenPlinth",x,.08,z,1.62,.16,.55,"wood",dark);
    const units=[];
    for(const a of [-1,1])units.push(piece(f,"kitchenCabinet",x+a*.40,.45,z,.77,.62,.53,"wood",0xb5bcad,[base]));
    const top=piece(f,"worktop",x,.81,z,1.65,.10,.59,"wood",0x898b83,units);
    piece(f,"sink",x-.40,.87,z,.53,.035,.39,"steel",0x829b9c,[top]);
    piece(f,"tap",x-.40,.98,z-.16,.055,.22,.055,"steel",0xa8b6b3,[top]);
    const hob=piece(f,"cooker",x+.40,.87,z,.54,.035,.43,"wood",0x354349,[top]);
    for(const a of [-1,1])piece(f,"hotplate",x+.40+a*.13,.90,z,.18,.035,.24,"steel",0x30363b,[hob]);
  }
  function fridge(x,z){
    const f=fixture("refrigerator","Refrigerator");
    const body=piece(f,"fridgeCase",x,.87,z,.53,1.74,.57,"wood",cream);
    for(const [y,h] of [[.55,1.02],[1.40,.58]])piece(f,"fridgeDoor",x,y,z+.30,.49,h,.055,"wood",0xbac6c3,[body]);
  }
  function bed(x,z){
    const f=fixture("bed","Bed with mattress, pillows and blanket"),runners=[];
    for(const a of [-1,1])runners.push(piece(f,"bedRunner",x+a*.46,.13,z,.12,.26,1.88,"wood",dark));
    const frame=piece(f,"bedFrame",x,.30,z,1.34,.14,2.00,"wood",oak,runners);
    const mattress=piece(f,"mattress",x,.44,z,1.28,.18,1.96,"wood",cream,[frame]);
    piece(f,"headboard",x,.64,z-.99,1.38,.95,.075,"wood",0x866a54,[frame]);
    for(const a of [-1,1])piece(f,"pillow",x+a*.30,.58,z-.70,.52,.10,.40,"wood",0xd8d8c4,[mattress]);
    piece(f,"blanket",x,.548,z+.27,1.29,.036,1.35,"wood",cloth,[mattress]);
  }
  function nightstand(x,z){
    const f=fixture("nightstand","Bedside cabinet");
    const base=piece(f,"nightstandBase",x,.23,z,.32,.46,.37,"wood",oak);
    piece(f,"nightstandTop",x,.48,z,.36,.055,.40,"wood",0xc4aa7b,[base]);
    piece(f,"nightstandDrawer",x,.29,z+.20,.27,.20,.035,"wood",0x706655,[base]);
  }
  function bathroom(z,compact=false){
    const f=fixture("washroom","Washbasin, toilet and privacy screen");
    const sx=u+side*.44,tx=-side*.19;
    const pedestal=piece(f,"basinPedestal",sx,.36,z,.21,.72,.22,"concrete",cream,null,31);
    const basin=piece(f,"washbasin",sx,.77,z,.56,.16,.40,"concrete",cream,[pedestal],31);
    piece(f,"basinTap",sx,.92,z-.13,.055,.18,.055,"steel",0xa8b6b3,[basin]);
    const foot=piece(f,"toiletFoot",tx,.16,z,.28,.32,.38,"concrete",cream,null,31);
    piece(f,"toiletBowl",tx,.37,z+.06,.43,.18,.58,"concrete",cream,[foot],31);
    piece(f,"cistern",tx,.61,z-.23,.42,.43,.16,"concrete",cream,[foot],31);
    piece(f,"privacyScreen",u,.72,z+(compact?-.39:.48),1.48,1.44,.065,"wood",0xc0c4b4);
  }
  function pallet(x,z){
    const f=fixture("loadedPallet","Pallet and individual cargo boxes"),runners=[];
    for(const a of [-1,1])runners.push(piece(f,"palletRunner",x+a*.51,.07,z,.14,.14,1.05,"wood",0x685b40));
    const planks=[];
    for(const a of [-1,0,1])planks.push(piece(f,"palletPlank",x,.185,z+a*.35,1.48,.09,.24,"wood",oak,runners));
    for(const a of [-1,1])piece(f,"cargoBox",x+a*.35,.54,z,.63,.62,.78,"wood",a<0?0xa57948:0xc0965d,planks);
  }
  function light(){
    const f=fixture("ceilingLight","Ceiling light","ceiling");
    const base=piece(f,"lightHousing",u,2.66,0,1.05,.08,.20,"steel",dark);
    piece(f,"lightDiffuser",u,2.607,0,.96,.026,.16,"wood",0xf2ddb2,[base]);
  }
  if(core){
    b.roomName="Stairwell and landings";
    if(top){
      if(kind==="house"){
        const f=fixture("chimney","Roof chimney","roof");
        const base=piece(f,"chimneyBase",.50,3.09,.55,.64,.18,.64,"masonry",0x8b6653);
        const shaft=piece(f,"chimneyShaft",.50,3.65,.55,.47,.98,.47,"masonry",0x9c7057,[base]);
        piece(f,"chimneyCap",.50,4.19,.55,.67,.12,.67,"concrete",0x8a8980,[shaft]);
      }else{
        const f=fixture("roofPlant","Roof ventilation plant","roof");
        const curb=piece(f,"plantCurb",0,3.08,0,1.95,.16,1.50,"steel",dark);
        const body=piece(f,"plantHousing",0,3.48,0,1.80,.64,1.32,"steel",0x819397,[curb]);
        for(const a of [-1,1])piece(f,"fanCover",a*.48,3.825,0,.60,.055,.70,"steel",0x40585d,[body]);
        piece(f,"plantDuct",0,3.24,.90,.56,.40,.53,"steel",0x8b9b9b,[curb]);
      }
    }
    return;
  }
  // Outward-shifted assemblies leave the inner aisle unobstructed. The
  // existing return route is 1.68 m beside the core, outside its own bay.
  // Keeping all floor fixtures inside +/-K also clears both landing belts.
  if(kind==="retail"){
    shelf(u,rear);
    if(b.j===0){
      b.roomName=b.i<g.stairs.bay?"Groceries and display counter":"Checkout and dry goods";
      const {f,top}=table("checkout","Checkout counter",u,front,1.55,.56,.88);
      piece(f,"counterFront",u,.43,front+.25,1.45,.70,.055,"wood",0x548782,[top]);
      const till=piece(f,"tillBase",u+.30,.94,front,.34,.12,.28,"wood",dark,[top]);
      piece(f,"tillDisplay",u+.30,1.08,front-.04,.31,.20,.045,"glass",0x71aaa3,[till]);
      const display=table("displayTable","Low display table",u,-.10,1.20,.58,.48);
      for(const a of [-1,1])piece(display.f,"displayStock",u+a*.29,.62,-.10,.44,.22,.40,"wood",a<0?0xd0a04f:0xa55643,[display.top]);
    }else{
      b.roomName=b.j%2?"Stockroom and packing bench":"Showroom and stock shelves";
      const {f,top}=table("packingBench","Packing bench",u,front,1.55,.60,.82);
      for(const a of [-1,1])piece(f,"stockCarton",u+a*.36,1.02,front,.55,.39,.47,"wood",0xb89159,[top]);
      cabinet("supplyCabinet","Supply cabinet",u,0,1.35,.95,.44);
    }
  }else if(kind==="office" || kind==="hotel"&&b.j===0&&b.i<g.stairs.bay){
    const reception=b.j===0;
    if(!reception&&(b.i+b.j)%3===0){
      b.roomName="Meeting room";
      table("conferenceTable","Conference table",u,0,1.65,.85,.78);
      for(const x of [-.46,.46])for(const z of [-.94,.94])chair(u+x,z,z<0?1:-1);
    }else{
      b.roomName=kind==="hotel"?"Hotel reception":reception?"Reception and waiting area":"Office workroom and files";
      const desk=table("desk",reception?"Reception desk":"Work desk",u,-K+.48,1.58,.72,.80);
      monitor(desk.f,desk.top,u,-K+.43);
      if(reception){
        piece(desk.f,"deskScreen",u,.43,-K+.80,1.46,.64,.055,"wood",0x718b84,[desk.top]);
        chair(u-.43,.05,-1);chair(u+.43,.05,-1);
      }else chair(u,-K+1.43,-1);
      cabinet("filingCabinet","Filing cabinet",u,front);
    }
  }else if(kind==="house"||kind==="hotel"){
    const apartment=g.plan.name==="Apartment building";
    const sleeping=kind==="hotel"?b.j>0:apartment?b.i<g.stairs.bay:b.j>0;
    if(sleeping){
      b.roomName=kind==="hotel"?"Guest bedroom and washroom":apartment?"Apartment bedroom":"Bedroom and washroom";
      bed(u,-K+1.06);nightstand(-side*.65,-K+.64);
      if(g.depth<8)bathroom(K-.42,true);
      else{
        cabinet("wardrobe","Wardrobe",u,K-.36,1.52,1.85,.57);
        if(g.depth>=9.5)bathroom(.82);
      }
    }else if(kind==="hotel"){
      b.roomName="Guest lounge";
      sofa(u,-K+.43);table("coffeeTable","Lounge coffee table",u,-.08,.95,.58,.43);consoleUnit(u,front);
    }else if(g.width===2||apartment){
      b.roomName="Living room and kitchenette";
      sofa(u,-K+.43);table("coffeeTable","Small dining table",u,-.08,.96,.55,.53);kitchen(u,front);
    }else if(b.i<g.stairs.bay){
      b.roomName="Living room";
      sofa(u,-K+.43);table("coffeeTable","Coffee table",u,-.08,.95,.58,.43);consoleUnit(u,front);
    }else{
      b.roomName="Kitchen and dining room";
      kitchen(u,-K+.35);table("diningTable","Dining table",u,0,1.05,.65,.76);
      chair(u,-.78,1);chair(u,.78,-1);fridge(u+side*.65,front);
    }
  }else{
    const warehouse=g.plan.name.includes("warehouse");
    b.roomName=warehouse?(b.j?"Packing loft":"Warehouse receiving and storage"):"Workshop and tool store";
    if(warehouse){
      shelf(u,rear,true);pallet(u,K-.64);
      const {f,top}=table("packingBench","Packing bench",u,-.12,1.42,.65,.85);
      piece(f,"packingCase",u,.99,-.12,.65,.25,.45,"wood",0xb58b57,[top]);
    }else{
      const {f,top}=table("workbench","Workshop bench and tools",u,-K+.48,1.64,.72,.86);
      const posts=[];
      for(const a of [-1,1])posts.push(piece(f,"toolBoardPost",u+a*.66,1.20,-K+.08,.055,.70,.055,"steel",dark,[top]));
      const board=piece(f,"toolBoard",u,1.55,-K+.08,1.47,.71,.055,"wood",0x707d79,posts);
      for(const a of [-1,1])piece(f,"hangingTool",u+a*.31,1.54,-K+.13,.07,.42,.05,"steel",0xb0b2a0,[board]);
      const vice=piece(f,"viceBase",u+.37,.94,-K+.58,.31,.13,.28,"steel",0x415d66,[top]);
      piece(f,"viceJaw",u+.37,1.04,-K+.58,.35,.09,.14,"steel",0x81969b,[vice]);
      pallet(u,K-.64);cabinet("toolCabinet","Tool cabinet",u,0,1.35,1.10,.45);
    }
  }
  light();
}

/* Bounded local street life. No simulation RNG or objective dependencies.
   Preserve the four most recently visited populations independently of
   the settlement building cache. Physics quality does not change counts. */
function yardPopulation(world,door,inside,walkHeight){
  const people=[],visible=[],nearby=[],ranked=[],settings={pedestrians:1,enemies:1,detail:1,ragdoll:1,multiplier:0,ragdollCapacity:1},cache=new Map();
  const events=[],EVENTS=12;
  const counts=[0,8,16,28],guards=[0,2,5,8],colors=[0x648c9c,0xc49169,0x779e76,0x926d9e,0xb2a66f];
  const skins=[0xe2b996,0xbc8966,0x946047,0x70483b],MAX=4608,ACTIVE=192,VISIBLE=256,RIGS=192;
  const rigBudgets=[24,48,96,192];
  const rigBudget=()=>settings.ragdoll?rigBudgets[settings.ragdollCapacity]:0;
  const scales=[1,4,16,64,128];
  let zone=undefined,dirty=true,tick=0,rigCount=0,selectX=Infinity,selectZ=Infinity,elapsed=0,eventId=0;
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
    zone=key;people.length=visible.length=nearby.length=events.length=0;rigCount=0;selectX=Infinity;selectZ=Infinity;
    if(!dirty&&cache.has(key)){
      people.push(...cache.get(key));cache.delete(key);
      rigCount=people.reduce((n,a)=>n+!!a.rig,0);
      for(const a of people){
        if(a.building)a.building=lotAt(a.x,a.z);
        if(a.visit)a.visit=world.buildings.find(g=>g.x===a.visit.x&&g.z===a.visit.z)||null;
        a.alarm=a.brace=a.evading=a.memory=a.investigate=a.provoked=0;a.reaction="walk";a.senseAt=elapsed+(a.id%6)/60;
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
      // A few residents travel from the pavement up to the first landing
      // and back again. The patrol endpoints remain outside the front door.
      const visit=(i<gs.length&&i%2===1)||(tile&&enemy&&i%12===0&&i<n+24);
      const d=door(g,1.55+(mult>1?(hash%9)*.24:0));
      let ax=d.x-(g.side?0:2.1),bx=d.x+(g.side?0:2.1),az=d.z-(g.side?2.1:0),bz=d.z+(g.side?2.1:0);
      if(!tile){ax=bx=Math.sign(g.x)*(g.z>20?11:10.5);az=g.z-2.5;bz=g.z+2.5;}
      if(mult>1&&tile){
        const span=Math.max(2.1,g.width*1.5-.3);
        if(g.side){az=d.z-span;bz=d.z+span;}else{ax=d.x-span;bx=d.x+span;}
      }
      const t=mult>1?(hash>>>8)/16777216:(i*7%11)/11;
      people.push({id:i,enemy,visit:visit?g:null,stop:visit?1:0,building:null,x:ax+(bx-ax)*t,y:0,z:az+(bz-az)*t,
        ax,bx,az,bz,dir:visit||(i&1)?1:-1,yaw:0,phase:i*.73,speed:enemy?2.1:1+(i%5)*.12,
        color:enemy?0x9e4c42:colors[i%colors.length],skin:skins[i%skins.length],
        state:"walk",timer:0,cool:0,rig:null,alarm:0,evading:0,brace:0,memory:0,investigate:0,provoked:0,
        reaction:"walk",heard:0,senseAt:elapsed+(i%6)/60,reactionAt:-1,fall:0,clear:0,stalled:0,best:Infinity,vx:0,vy:0,vz:0,lastCoarse:elapsed,active:false});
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
      if(a.timer<=0)stand(a);
      return;
    }
    if(a.visit||a.building||a.y>0||a.alarm||a.evading||a.brace||a.memory||a.investigate||a.provoked){walk(a,dt,false);return;}
    a.reaction="walk";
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
    enemies:people.reduce((n,a)=>n+!!a.enemy,0),active:nearby.length,visible:visible.length,ragdolls:rigCount,ragdollBudget:rigBudget(),events:events.length,eventMax:EVENTS};}
  function pose(a){
    const c=Math.cos(a.yaw),s=Math.sin(a.yaw),stride=Math.sin(a.phase);
    return rest.map(([x,y,z],i)=>{
      if(i>=9)z+=(i<=10?stride:-stride)*(i===10||i===12?.22:.1);
      if(i>=3&&i<=8)z+=(i<=5?-stride:stride)*(i===5||i===8?.15:.07);
      const shield=a.reaction==="brace"||a.reaction==="dodge"||a.reaction==="flee";
      if(shield){
        if(i===2){y-=.1;z+=.08;}
        if(i===4||i===7){x=(i===4?-1:1)*.38;y=1.49;z=.05;}
        if(i===5||i===8){x=(i===5?-1:1)*.20;y=1.61;z=.14;}
      }else if(a.reaction==="guard"||a.reaction==="alert"){
        if(i===2)z+=.045;
        if(i===4||i===7){x=(i===4?-1:1)*.28;y=1.13;z=.17;}
        if(i===5||i===8){x=(i===5?-1:1)*.20;y=1.31;z=.29;}
      }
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
    react(p,"impact",force/12);
    let hits=0;const reach2=(radius+.32)*(radius+.32);
    for(const a of people){
      const x=a.x-p.x,y=a.y+.9-p.y,z=a.z-p.z,d2=x*x+y*y+z*z;
      if(d2>reach2)continue;
      const d=Math.sqrt(d2),len=Math.hypot(x,z);
      hits+=knock(a,len>.15?x/len:nx,len>.15?z/len:nz,force*Math.max(.25,1-d/(radius+.4)));
    }
    return hits;
  }
  // Reuse the impact grid for pedestrian navigation. Keep the work bounded
  // even when a whole tower sheds hundreds of moving members at once.
  const bins=new Map();
  const cell=(x,z)=>Math.floor(x/5)*65536+Math.floor(z/5);
  function lotAt(x,z,margin=0){
    for(const g of world.buildings)if(g.standing&&inside(g,x,z,margin))return g;
    return null;
  }
  function startle(a,x,z){
    if(elapsed-a.reactionAt>.85){a.brace=.2+(a.id%3)*.025;a.reactionAt=elapsed;}
    a.lookX=x;a.lookZ=z;
  }
  function alert(a,x,z,duration=2.8,brace=true){
    if(brace&&!a.alarm)startle(a,x,z);
    if(!brace)a.brace=0;
    a.alarm=Math.max(a.alarm,duration);a.dangerX=x;a.dangerZ=z;
    if(a.visit&&a.building){a.stop=1;a.dir=-1;}
  }
  // A collapsing assembly can report many children in one frame. Merge
  // local reports and expire a fixed twelve-slot queue; hearing is checked
  // only by the selected active cohort, never by the whole city each tick.
  function react(p,kind="impact",strength=1){
    if(!p||!Number.isFinite(p.x)||!Number.isFinite(p.z))return false;
    sync();
    if(kind!=="structure"&&kind!=="furnishing")kind="impact";
    strength=Math.max(.25,Math.min(3,Number.isFinite(strength)?strength:1));
    for(let i=events.length-1;i>=0;i--)if(events[i].until<=elapsed)events.splice(i,1);
    let e=events.find(e=>e.kind===kind&&elapsed-e.last<.25&&(e.x-p.x)**2+(e.z-p.z)**2<4);
    if(!e){
      e={id:++eventId,x:p.x,y:Number.isFinite(p.y)?p.y:0,z:p.z,kind,strength:0};
      if(events.length===EVENTS)events.shift();events.push(e);
    }
    e.strength=Math.max(e.strength,strength);e.last=elapsed;
    const s=e.strength;
    e.radius=kind==="structure"?8+4*s:kind==="furnishing"?4+2*s:6+3*s;
    e.danger=kind==="structure"?5+2*s:kind==="furnishing"?1.2+.6*s:2+1.2*s;
    e.until=elapsed+2.2+.4*s;e.dangerUntil=elapsed+(kind==="structure"?1.2:.35)+.3*s;
    return true;
  }
  function hear(a){
    let hazard=null,nearest=Infinity;
    for(const e of events){
      const dx=a.x-e.x,dz=a.z-e.z,dy=(a.y+.85-e.y)*.45,d2=dx*dx+dz*dz+dy*dy;
      if(d2>e.radius*e.radius)continue;
      if(e.id>a.heard){
        a.heard=e.id;startle(a,e.x,e.z);
        if(a.enemy){
          a.investigate=5+.5*e.strength;a.eventX=e.x;a.eventZ=e.z;
          const p=world.player;
          if((p.x-e.x)**2+(p.z-e.z)**2<e.radius*e.radius)a.provoked=6+e.strength;
        }else alert(a,e.x,e.z);
      }
      if(elapsed<e.dangerUntil&&d2<e.danger*e.danger&&d2<nearest){hazard=e;nearest=d2;}
    }
    if(hazard)alert(a,hazard.x,hazard.z,.8,false);
  }
  function stand(a){
    clearRig(a);a.state="walk";a.building=lotAt(a.x,a.z);
    a.fall=0;a.cool=.4;
    // Recover at the actual landing position, even on a surviving floor.
    if(a.building){a.visit=a.building;a.stop=1;a.dir=-1;}
  }
  function sense(a){
    const scan=elapsed+1e-9>=a.senseAt;
    if(scan){
      a.senseAt=elapsed+.1;hear(a);
      for(const g of world.buildings)if(g.fall&&inside(g,a.x,a.z,9)){
        alert(a,g.x,g.z,.9,false);break;
      }
    }
    const key=cell(a.x,a.z);
    const horizon=scan?2:1;
    for(let j=-horizon;j<=horizon;j++)for(let i=-1;i<=1;i++){
      const group=bins.get(key+65536*i+j);if(!group)continue;
      for(const b of group){
        const speed2=b.vx*b.vx+b.vy*b.vy+b.vz*b.vz;
        if(!(speed2>=12))continue;
        const dx=a.x-b.x,dz=a.z-b.z,dy=a.y+.85-b.y;
        const rx=b.w*.5+.28,rz=b.d*.5+.28,ry=b.h*.5+.8;
        if(Math.abs(dx)<=rx&&Math.abs(dz)<=rz&&Math.abs(dy)<=ry){
          const h=Math.hypot(b.vx,b.vz)||1;
          knock(a,b.vx/h,b.vz/h,Math.min(42,Math.sqrt(speed2)));return;
        }
        if(!scan||a.building&&b.kind==="van")continue;
        // Closest approach over the next second, in three dimensions.
        const t=(dx*b.vx+dz*b.vz+dy*b.vy)/speed2;
        if(t<=0||t>1||Math.abs(dy-t*b.vy)>ry+.4||
          Math.abs(dx-t*b.vx)>rx+.45||Math.abs(dz-t*b.vz)>rz+.45)continue;
        if(b.kind==="van"){
          a.evading=.86;a.evadeX=dx<0?-1:1;a.evadeZ=0;
        }else{
          alert(a,b.x,b.z,1.1,false);
          const h=Math.hypot(b.vx,b.vz);
          if(h>.2){
            const side=(-b.vz*dx+b.vx*dz)<0?-1:1;
            a.evading=.65;a.evadeX=-b.vz/h*side;a.evadeZ=b.vx/h*side;
          }
        }
      }
    }
  }
  function open(a,x,z,props){
    const g=lotAt(x,z,.21);
    if(g?world.walkBlocked(g,x,z,a.y,.2,a):world.fixtureBlocked?.(x,z,a.y,.2,a))return false;
    if(a.y>.31&&(!g||walkHeight(g,x,z,a.y)<a.y-.31))return false;
    if(!props)return true;
    if(a.alarm&&!a.building&&Math.hypot(x-a.dangerX,z-a.dangerZ)<Math.hypot(a.x-a.dangerX,a.z-a.dangerZ)-.01)return false;
    const key=cell(x,z);
    for(let i=-1;i<=1;i++)for(let j=-1;j<=1;j++){
      const group=bins.get(key+65536*i+j);if(!group)continue;
      for(const b of group){
        if(b.y-b.h*.5>a.y+1.7||b.y+b.h*.5<a.y+.28)continue;
        const dx=Math.abs(b.x-x),dz=Math.abs(b.z-z);
        if(dx>=b.w*.5+.21||dz>=b.d*.5+.21)continue;
        // Allow a person caught underneath a newly dropped piece to get out.
        const ox=Math.abs(b.x-a.x),oz=Math.abs(b.z-a.z);
        if(ox<b.w*.5+.21&&oz<b.d*.5+.21&&(dx>ox||dz>oz))continue;
        return false;
      }
    }
    return true;
  }
  function canSee(a,p,d){
    const n=Math.ceil(d/.26);
    for(let i=1;i<=n;i++)if(!open(a,a.x+(p.x-a.x)*i/n,a.z+(p.z-a.z)*i/n,false))return false;
    return true;
  }
  // Try the direct route, then slide around obstructions on one chosen
  // side. Retain the choice long enough to round the corner without jitter.
  function walk(a,dt,active){
    const p=world.player,g=a.visit;
    a.alarm=Math.max(0,a.alarm-dt);a.evading=Math.max(0,a.evading-dt);
    a.brace=Math.max(0,a.brace-dt);a.memory=Math.max(0,a.memory-dt);
    a.investigate=Math.max(0,a.investigate-dt);a.provoked=Math.max(0,a.provoked-dt);
    a.reaction="walk";
    if(g&&!g.standing)a.visit=null;
    const floor=a.building?walkHeight(a.building,a.x,a.z,a.y):0;
    if(a.y>floor+.31){
      a.fall+=20*dt;a.y=Math.max(floor,a.y-a.fall*dt);return;
    }
    a.y=floor;a.fall=0;
    const d=Math.hypot(a.x-p.x,a.z-p.z);
    const chase=active&&a.enemy&&!a.alarm&&!a.evading&&!a.brace&&(zone!=="home"||world.finished||a.provoked)&&
      d<(a.memory||a.investigate?11:7)&&Math.abs(p.y-a.y-1.86)<1.2&&canSee(a,p,d);
    if(chase){a.memory=3.4;a.lastSeenX=p.x;a.lastSeenZ=p.z;}
    const investigate=active&&a.enemy&&!a.alarm&&!a.evading&&(a.memory||a.investigate);
    let x=a.dir>0?a.bx:a.ax,z=a.dir>0?a.bz:a.az,rate=1;
    if(a.evading){
      x=a.x+a.evadeX*2;z=a.z+a.evadeZ*2;rate=2.9;a.reaction="dodge";
    }else if(a.brace){
      a.yaw=Math.atan2(a.lookX-a.x,a.lookZ-a.z);a.reaction="brace";return;
    }else if(a.alarm&&!a.building){
      x=a.x+(a.x-a.dangerX);z=a.z+(a.z-a.dangerZ);rate=2.15;a.reaction="flee";
      if(Math.abs(x-a.x)+Math.abs(z-a.z)<.2)x+=a.dir;
    }else if(chase){
      x=p.x;z=p.z;rate=1.35;a.reaction="guard";
      if(d<1.15&&!a.cool){a.cool=1.2;world.stamina=Math.max(0,world.stamina-10);world.guardWarning=.48;}
      if(d<.7)return;
    }else if(a.visit&&(!investigate||a.y>.31)||a.alarm&&a.building){
      if(!a.visit){a.visit=a.building;a.stop=1;a.dir=-1;}
      if(a.alarm){a.stop=1;a.dir=-1;rate=2.15;a.reaction="flee";}
      const site=a.visit;
      if(a.stop===1)({x,z}=door(site,site.side&&site.z>20?.5:.93));
      if(a.stop===2){
        const s=site.stairs,core=site.rows[0][s.bay];
        const intact=site.standing>1&&core.state==="fixed"&&core.flight?.every(m=>m.state==="fixed");
        // Keep a short ground-level visit when a flight has been severed.
        ({x,z}=intact?s.point(1.11):door(site,site.rows.length===1?-site.depth*.5:-.85));
      }
    }else if(investigate){
      x=a.memory?a.lastSeenX:a.eventX;z=a.memory?a.lastSeenZ:a.eventZ;rate=1.16;a.reaction="alert";
    }
    const dx=x-a.x,dz=z-a.z,len=Math.hypot(dx,dz);
    if(len<.12){
      if(investigate){
        // Search briefly at the last known location instead of acquiring
        // the hidden player's coordinates or circling a spent event forever.
        a.reaction="alert";a.yaw+=dt*.8;
      }else if(!chase){
        if(a.visit){
          if(a.stop===2)a.dir=-1;
          if(a.stop===0)a.dir=1;
          a.stop+=a.dir;
        }else a.dir*=-1;
      }
      a.trackX=a.trackZ=a.stalled=0;a.best=Infinity;return;
    }
    // A buried entrance or patrol endpoint can stay unreachable. Abandon
    // an approach that makes no progress and revisit on the next circuit.
    if(chase||a.alarm||a.evading||len<a.best-.12){a.best=len;a.stalled=0;}
    else if((a.stalled+=dt)>2.4){
      a.best=Infinity;a.stalled=a.trackX=a.trackZ=0;a.dir*=-1;
      if(a.visit){
        if(a.building){a.stop=1;a.dir=-1;}
        else {a.stop=0;a.visit=null;}
      }
      return;
    }
    const speed=Math.min(len,a.speed*rate*dt,.25);
    let u=dx/len,v=dz/len;
    if(!open(a,a.x+u*speed,a.z+v*speed,active)){
      const bias=(a.id&1)?1:-1;
      // Follow the face of the obstacle, remembering the tangent until
      // the way through is clear. A new target can reset both tangents.
      const sx=a.trackX||Math.sign(dx)||bias,sz=a.trackZ||Math.sign(dz)||bias;
      if(Math.abs(dx)>Math.abs(dz)&&open(a,a.x+sx*speed,a.z,active)){u=sx;v=0;}
      else if(open(a,a.x,a.z+sz*speed,active)){u=0;v=sz;}
      else if(open(a,a.x+sx*speed,a.z,active)){u=sx;v=0;}
      else if(open(a,a.x-sx*speed,a.z,active)){u=-sx;v=0;}
      else if(open(a,a.x,a.z-sz*speed,active)){u=0;v=-sz;}
      else return;
      if(u)a.trackX=u;
      if(v)a.trackZ=v;
      a.clear=0;
    }else if((a.clear+=speed)>.38)a.trackX=a.trackZ=0;
    a.x+=u*speed;a.z+=v*speed;a.yaw=Math.atan2(u,v);a.phase+=speed*4.6;
    a.building=lotAt(a.x,a.z);
    a.y=a.building?walkHeight(a.building,a.x,a.z,a.y):0;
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
      for(const p of rig){const floor=walkHeight(a.building,p.x,p.z,p.py)+.075;if(p.y<floor){p.y=p.py=floor;p.px=p.x-(p.x-p.px)*.56;p.pz=p.z-(p.z-p.pz)*.56;}}
    }
    a.x=rig[0].x;a.z=rig[0].z;a.y=Math.max(0,rig[0].y-.94);
  }
  function step(dt){
    sync();const p=world.player;
    world.stamina=Math.min(100,(world.stamina??100)+dt*6);world.guardWarning=Math.max(0,(world.guardWarning||0)-dt);
    elapsed+=dt;++tick;
    for(let i=events.length-1;i>=0;i--)if(events[i].until<=elapsed)events.splice(i,1);
    if(!people.length){nearby.length=visible.length=0;return;}
    if(tick%8===0||!Number.isFinite(selectX)||Math.abs(p.x-selectX)>8||Math.abs(p.z-selectZ)>8)select();
    for(let i=tick%12;i<people.length;i+=12)if(!people[i].active)coarse(people[i]);
    if(!nearby.length)return;
    bins.clear();
    function add(b){
      if(Math.abs(b.x-p.x)>68||Math.abs(b.z-p.z)>68)return;
      const key=cell(b.x,b.z);let arr=bins.get(key);if(!arr)bins.set(key,arr=[]);if(arr.length<24)arr.push(b);
    }
    for(const b of world.bodies)if(!b.building||b.state==="loose"||b.state==="rest")add(b);
    for(const b of world.activeMembers)if(b.state==="loose")add(b);
    for(const b of world.rubble)if(b.rest&&b.h>.38)add(b);
    for(const a of nearby){
      if(Math.abs(a.x-p.x)>64||Math.abs(a.z-p.z)>64)continue;
      a.cool=Math.max(0,a.cool-dt);
      a.impactCooldown=Math.max(0,(a.impactCooldown||0)-dt);
      if(a.building&&!a.building.standing)a.building=null;
      if(a.state==="down"){
        if(a.rig&&settings.ragdoll)rag(a,dt);
        else {clearRig(a);a.vy-=20*dt;a.x+=a.vx*dt;a.z+=a.vz*dt;const floor=walkHeight(a.building,a.x,a.z,a.y);a.y=Math.max(floor,a.y+a.vy*dt);if(a.y===floor){a.vy=0;a.vx*=Math.max(0,1-6*dt);a.vz*=Math.max(0,1-6*dt);}}
        if((a.timer-=dt)<=0)stand(a);
        continue;
      }
      sense(a);
      if(a.state==="walk")walk(a,dt,true);
    }
  }
  function joints(a){
    if(a.rig)return a.rig;
    if(a.state==="down")return pose(a).map(p=>({x:a.x+(p.y-a.y)*.8,y:a.y+.13+(p.x-a.x)*.25,z:p.z}));
    return pose(a);
  }
  return {people,visible,settings,configure,step,hit,react,joints,links,stats,canSee,max:MAX,activeMax:ACTIVE,rigMax:RIGS};
}
