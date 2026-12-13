// Midnight Salvage. Units are metres and seconds. Keep the simulation
// independent of the graphics context and of the campaign's saved state.
function salvageYard(sound,job=0) {
  const express=job===1 || job===true,foundry=job===2;
  let seed=1807;
  function random() {
    seed=(Math.imul(seed,1664525)+1013904223)>>>0;
    return seed/4294967296;
  }
  const clamp=(x,min,max)=>Math.min(max,Math.max(min,x));
  const player={x:0,y:1.86,z:-14,yaw:0,pitch:foundry?.2:.319,vy:0};
  const buildings=[], bodies=[], dust=[], chips=[];
  const dock={x:0,y:3.9,z:26,halfWidth:5.6,height:7.8};
  const world={job:Number(job),express,foundry,rung:0,dock,delivered:false,player,bodies,dust,chips,score:0,chain:0,time:0,shake:0,flash:0,
    line:null,held:null,winching:null,trainDown:false,towerDown:false,finished:0};
  let chainLeft=0, cool=0, pull=0, lean=0;
  function body(x,y,z,w,h,d,color,kind,skin=0) {
    const b={x,y,z,w,h,d,color,skin,kind,roll:0,pitch:0,vx:0,vy:0,vz:0,spin:0,
             state:"fixed",hits:0,thrown:false,age:0,rail:false,offset:0,building:null};
    bodies.push(b);
    return b;
  }
  function block(x,z,width,height,side,color,skin) {
    const building={x,z,side,width,standing:height,rows:[],fall:null,dirty:false};
    building.halfX=side?3.5:width*1.5;
    building.halfZ=side?width*1.5:3.5;
    buildings.push(building);
    for(let j=0;j<height;j++){
      const row=[];
      for(let i=0;i<width;i++){
        const u=(i-(width-1)*.5)*3;
        const b=body(x+(side?0:u),1.5+3*j,z+(side?u:0),side?7:3,3,side?3:7,
          color,"room",j===0?5:skin);
        Object.assign(b,{building,i,j,ox:b.x,oy:b.y,oz:b.z});
        row.push(b);
      }
      building.rows.push(row);
    }
    return building;
  }
  const tower=block(0,31,7,express?8:12,0,0xfff5db,express?3:1);
  for(const side of [-1,1]){
    block(15*side,-11,5,side===1?6:5,side,0xffe0c5,2);
    block(15*side,12,5,side===1?4:8,side,0xffede1,side===1?3:2);
    block(15*side,30,5,side===1?8:6,side,0xdfedff,3);
  }
  // Two independent bridge piers. The deck can also be pulled directly.
  const streetStart=bodies.length;
  const piers=foundry?[]:[-5,5].map(x=>body(x,2.65,4,1.24,5.3,3.4,0xc05137,"pier"));
  const deck=foundry?null:body(0,5.65,4,12,.7,3.9,0x42506a,"deck",6);
  const tram=foundry?null:body(0,7.65,4,9.4,3,3,express?0x20cabc:0xffab18,express?"express":"tram",4);
  const weight=foundry?body(0,4.1,-3,2.1,2.1,2.1,0xf95546,"weight"):null;
  const bells=[];
  if(foundry){
    for(const side of [-1,1]){
      const z=side<0?10:21;
      const b=body(side*5,4.8,z,3.1,3.24,3.1,side<0?0xffac45:0x3dccda,"bell");
      b.offset=z;bells.push(b);
    }
  }
  const cars=[];
  if(express){
    // The train shuttles as one consist. A detached car keeps the
    // velocity of the rail service at the instant it lost support.
    for(let i=-3;i<=3;i++){
      const car=i===0?tram:body(0,7.65,4,9.4,3,3,i%2?0xb54639:0x354968,"freight",6);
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
    body(x,.8,z,2.15,1.6,4.1,color,"van");
  }
  for(const side of [-1,1]){
    for(const z of [-8,8,21]){
      for(let i=0;i<3;i++)body(side*(8.3+i*.97),.5,z, .95,1,.96,
        i===1?0x50ac9d:0xe08338,"crate",7);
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
    if(express)moveTrain();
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
    for(let i=0;i<3;i++){
      dust[plume++%144]={x,y,z,vx:(random()-.5)*6,vy:random()*2.7,vz:(random()-.5)*6,
        size:scale*(1+random()),life:1};
    }
    for(let i=0;i<8;i++){
      chips[chip++%384]={x,y,z,vx:(random()-.5)*17,vy:random()*12,vz:(random()-.5)*17,
        size:.055+random()*.26,color:i<2?0xffbe5d:color,life:1};
    }
  }
  function detach(b,vx,vy,vz) {
    if(b.state==="fixed" || b.state==="falling"){
      award(b===tram?350:b.kind==="van"?100:50);
      burst(b.x,b.y,b.z,b.color,.8);
      if(b.building){
        b.building.dirty=true;
        // Each bay sheds its shell, leaving the masonry core as physical rubble.
        b.w=Math.min(2.85,b.w); b.d=Math.min(2.85,b.d);
      }
    }
    if(b.rail && b===tram)world.trainDown=true;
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
    for(const b of bodies){
      if(b===world.held)continue;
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
      if(near<=far && near<best && far>0){best=near;target=b;}
    }
    return {target,v,x:p.x+best*v.x,y:p.y+best*v.y,z:p.z+best*v.z};
  }
  function kick(b,hit,power) {
    if(b.kind==="bell")return;
    const dx=b.x-hit.x, dy=b.y-hit.y, dz=b.z-hit.z;
    if(Math.abs(dx)>power+b.w/2 || Math.abs(dy)>power+b.h/2 || Math.abs(dz)>power+b.d/2)return;
    const distance=Math.hypot(Math.max(0,Math.abs(dx)-b.w/2),
      Math.max(0,Math.abs(dy)-b.h/2),Math.max(0,Math.abs(dz)-b.d/2));
    if(distance>power || b===world.held)return;
    const f=1-distance/power;
    const impulse=9*f/Math.max(1,Math.hypot(dx,dy,dz));
    // Outer edge chips reinforced stone. Subsequent hits break through.
    if(b.state==="fixed" && b.building && f<.46 && !b.hits++){
      burst(hit.x+dx*.3,hit.y+dy*.3,hit.z,b.color,.36);
      return;
    }
    detach(b,(b.rail && b.state==="fixed"?b.vx:0)+dx*impulse+hit.v.x*9,4+f*5+dy*impulse,dz*impulse+hit.v.z*9);
  }
  function pulse() {
    if(cool>0 || world.held || world.winching)return;
    const hit=trace();
    cool=.31;world.flash=1;world.line=hit;
    world.shake=.08;
    sound("pulse");
    if(!hit.target)return;
    for(const b of bodies)kick(b,hit,3.9);
    burst(hit.x,hit.y,hit.z,0xffb153,1.4);
  }
  function grab() {
    if(world.held || world.winching)return;
    // After a miss the magnetic tag stays paired until delivery. Even
    // a car buried in rubble or behind the depot can be recovered.
    const b=foundry && !world.finished && weight.state!=="fixed"?weight:
      express && world.trainDown && !world.delivered?tram:trace().target;
    if(!b || b.kind==="bell")return;
    world.winching=b;pull=0;
    sound("pull");
  }
  function release(cancel=false) {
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
    // Defer that check until the rotating group has separated, and
    // never reconsider storeys that have already been released.
    g.dirty=false;
    for(let j=0;j<g.standing;j++){
      const row=g.rows[j];
      let n=0,moment=0;
      for(const b of row)if(b.state==="fixed"){n++;moment+=b.i-(g.width-1)/2;}
      // A narrow footprint or a one-sided cantilever can no longer
      // carry the upper storeys. Preserve the sign of the missing load.
      if(n>g.width*.41 && Math.abs(moment)<n*g.width*.25)continue;
      g.standing=j;
      g.fall={base:j*3,dir:moment<0?1:-1,age:0};
      for(const above of g.rows.slice(j))for(const b of above)
        if(b.state==="fixed")b.state="falling";
      sound("rumble");
      break;
    }
  }
  function collapse(g,dt) {
    const f=g.fall;
    f.age+=dt;
    const angle=f.dir*f.age*f.age*.12,drop=4.7*f.age*f.age;
    const c=Math.cos(angle),s=Math.sin(angle);
    let remaining=0;
    for(const row of g.rows)for(const b of row)if(b.state==="falling"){
      const u=g.side?b.oz-g.z:b.ox-g.x, h=b.oy-f.base;
      b.y=f.base+h*c-u*s-drop;
      if(g.side){b.z=g.z+u*c+h*s;b.pitch=angle;}
      else {b.x=g.x+u*c+h*s;b.roll=-angle;b.z=g.z-.11*drop;}
      if(b.y<=f.base+1.52 || f.age>2.25){
        b.y=Math.max(f.base+1.5,b.y);
        detach(b,f.dir*(random()*6+1),2+random()*4,-random()*9);
        world.shake=.14;
        if(b.i===1)sound("crack");
      }else remaining++;
    }
    if(!remaining){
      g.fall=null;
      if(g===tower && f.base<=3)world.towerDown=true;
    }
  }
  // Check only overlapping storeys for moving debris. Rows stay in
  // construction order so simultaneous contacts have a stable winner.
  function contact(b) {
    const hx=b.w*.5,hy=b.h*.5,hz=b.d*.5;
    for(const g of buildings){
      if(Math.abs(g.z-b.z)>=g.halfZ+hz || Math.abs(g.x-b.x)>=g.halfX+hx)continue;
      const end=Math.min(g.standing,Math.ceil((b.y+hy)/3));
      for(let j=Math.max(0,Math.floor((b.y-hy)/3));j<end;j++){
        for(const other of g.rows[j]){
          if(other.state==="fixed" && Math.abs(other.z-b.z)*2<b.d+other.d &&
             Math.abs(other.x-b.x)*2<b.w+other.w && Math.abs(other.y-b.y)*2<b.h+other.h)return other;
        }
      }
    }
    // Only consider resting street objects, never the whole rubble
    // pile. A receding contact cannot wake a piece or earn new points.
    let sleeper=null;
    for(let i=streetStart;i<bodies.length;++i){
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
  function chime(b,bell) {
    const i=bell===bells[0]?0:1;
    const speed=b.vz+6*bell.spin*Math.cos(bell.pitch);
    bell.spin=clamp(bell.spin-.046*speed,-1.9,1.9);
    if(b.thrown && Math.abs(speed)>8){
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
  function integrate(b,dt) {
    const previousZ=b.z;
    b.age+=dt;
    b.vy-=20*dt;
    b.x+=b.vx*dt;b.z+=b.vz*dt;b.y+=b.vy*dt;
    b.roll+=b.spin*dt;b.pitch+=b.vz*dt*.12;
    if(express && b===tram && !world.delivered)deliver(b,previousZ);
    const speed2=b.vx*b.vx+b.vy*b.vy+b.vz*b.vz;
    if(speed2>144 && b.age>.065){
      // Up to 0.65m per tick at throwing speed. The thinnest bridge
      // contact plus the smallest cargo is thicker than that travel.
      const other=contact(b);
      if(other?.kind==="bell")chime(b,other);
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
    if(b.y<=b.h*.5 && b.vy<0){
      if(b.vy<-8)burst(b.x,.3,b.z,b.color,.8);
      if(!express && b===tram && !world.trainDown){world.trainDown=true;award(500);sound("rumble");}
      b.vx*=.62;b.vz*=.62;b.spin*=.6;
      b.y=b.h*.5;
      if(b.vy < -4){b.vy*=-.32;}
      else{
        b.state="rest";b.roll*=.17;b.pitch*=.12;
        if(b.building){b.h=.35+random()*.8;b.y=b.h*.5;}
      }
    }
    // Keep the salvage retrievable even after a long throw.
    const edge=b.rail?45:19;
    b.x=clamp(b.x,-edge,edge);b.z=clamp(b.z,-24,40);
  }
  function walk(dt,forward,strafe,jump) {
    const p=player, v=dt*9/Math.max(1,Math.hypot(forward,strafe));
    const dx=(Math.sin(p.yaw)*forward+Math.cos(p.yaw)*strafe)*v;
    const dz=(Math.cos(p.yaw)*forward-Math.sin(p.yaw)*strafe)*v;
    if(jump && p.y<=1.86)p.vy=8.5;
    p.vy-=20*dt;p.y=Math.max(1.86,p.y+p.vy*dt);
    if(p.y===1.86)p.vy=0;
    let x=clamp(p.x+dx,-10.7,10.7),z=clamp(p.z+dz,-21,38);
    // The player cannot reach the side facades from the street. Only
    // Crown's bottom two floors and street props are within jump height.
    if(!dx && !dz)return;
    for(let i=0;i<bodies.length;++i){
      if(i===tower.width*2)i=streetStart;
      const b=bodies[i];
      if(b.state!=="fixed" || b.y-b.h*.5>p.y || b.y+b.h*.5<p.y-1.71)continue;
      const rx=b.w/2+.34,rz=b.d/2+.34;
      if(Math.abs(b.z-p.z)<rz && Math.abs(b.x-x)<rx)x=p.x;
      if(Math.abs(b.x-x)<rx && Math.abs(b.z-z)<rz)z=p.z;
    }
    p.x=x;p.z=z;
  }
  function step(dt,forward,strafe,jump,pulsing) {
    world.time+=dt;
    cool=Math.max(0,cool-dt);
    if((chainLeft-=dt)<=0)world.chain=0;
    world.shake=Math.max(0,world.shake-dt*.52);
    world.flash=Math.max(0,world.flash-dt*6);
    walk(dt,forward,strafe,jump);
    tether(dt);
    if(pulsing)pulse();
    if(foundry)swing(dt);else bridge(dt);
    for(const g of buildings){
      if(g.dirty && !g.fall)checkLoads(g);
      if(g.fall)collapse(g,dt);
    }
    for(const b of bodies)if(b.state==="loose")integrate(b,dt);
    for(const p of dust)if(p.life>0){
      p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;p.life-=dt*.57;p.size+=dt*2;
    }
    for(const p of chips)if(p.life>0){
      p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;p.vy-=22*dt;p.life-=dt*.71;
      if(p.y<0){p.y=0;p.vy*=-.4;}
    }
    const complete=foundry?world.rung===3:world.trainDown && (express?world.delivered:world.towerDown);
    if(complete && !world.finished){world.finished=world.time;sound("win");}
  }
  return Object.assign(world,{step,trace,pulse,grab,release,tower,tram,weight,bells});
}
