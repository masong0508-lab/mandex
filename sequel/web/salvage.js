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
  function detach(b,vx,vy,vz) {
    if(b.kind==="slab"){tip(b,Math.abs(vz),b.y);return;}
    if(b.state==="fixed" || b.state==="falling"){
      award(b===tram?350:b.kind==="van"?100:50);
      burst(b.x,b.y,b.z,b.building?0xb8ebff:b.color,.8);
      if(b.building){
        b.building.dirty=true;
        // Each bay sheds its shell, leaving the masonry core as physical rubble.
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
    for(const b of bodies){
      if(b===world.held || (b.kind==="slab" && b.state!=="fixed"))continue;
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
  // Keep fractional strain between contacts. Quantize only the finish.
  function chipped(b,load){
    if(!b.building || b.state!=="fixed")return false;
    b.strain=Math.min(1,(b.strain||0)+load);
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
    player.x=clamp(player.x+velocity.x*dt,-limit,limit);
    player.y+=velocity.y*dt;
    player.z=clamp(player.z+velocity.z*dt,south,north);
    const reach=flight===VALVE?1.65:.9;
    let hit=null;
    for(const b of bodies){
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
      else sound("pitch");
      return;
    }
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
    if(!world.tools){
      if(world.flying)dive();
      else if(player.y>1.86){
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
      if(g===tower && !job && !world.tools && player.z>16 && !world.cutaway)world.cutaway=3.1;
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
      if(arcade && f.base<=3 && (g===tower || g===east))world.progress|=g===tower?1:2;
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
    const share=mass[b.kind]/(mass[a.kind]+mass[b.kind]);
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
  const head=new Int16Array(bands+2),next=new Int16Array(bodies.length);
  let impactSound=false;
  function movingContacts(){
    head.fill(0);impactSound=false;
    for(let i=0;i<bodies.length;i++){
      const a=bodies[i];
      if(a.state!=="loose" || a.age<=.065)continue;
      const lane=clamp(1+Math.floor((a.z-south+3)/7),1,bands);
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
    const speed2=b.vx*b.vx+b.vy*b.vy+b.vz*b.vz;
    if(speed2>144 && b.age>.065){
      // Up to 0.65m per tick at throwing speed. The thinnest bridge
      // contact plus the smallest cargo is thicker than that travel.
      const other=contact(b);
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
    if(b.y<=b.h*.5 && b.vy<0){
      if(b.vy<-8)burst(b.x,.3,b.z,b.color,.8);
      if(b.mark && !(world.progress&b.mark)){
        world.progress|=b.mark;award(500);sound("rumble");
      }else if(!railJob && b===tram && !world.trainDown){world.trainDown=true;award(500);sound("rumble");}
      b.y=b.h*.5;
      if(b.vy < -4){
        const bounce=b.kind==="crate"?.42:b.kind==="room"?.2:.32;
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
          if(b.building){
            const k=b.j*b.building.width+b.i;
            b.pitch=((k*7)%13-6)*.056;b.roll=((k*11)%9-4)*.05;
            b.h=.35+random()*.8;b.y=b.h*.5+.94*(Math.abs(b.pitch)+Math.abs(b.roll));
          }
        }
      }
    }
    // Reflect only the outward component at the edge of the yard.
    const edge=b.rail?45:limit+9;
    if((b.x<-edge && b.vx<0) || (b.x>edge && b.vx>0))b.vx*=-.36;
    if((b.z<south-3 && b.vz<0) || (b.z>north+3 && b.vz>0))b.vz*=-.36;
    b.x=clamp(b.x,-edge,edge);b.z=clamp(b.z,south-3,north+3);
  }
  function walk(dt,forward,strafe,jump) {
    const p=player, v=dt*9/Math.max(1,Math.hypot(forward,strafe));
    const recoil=world.impact*dt*1.8;
    const dx=(Math.sin(p.yaw)*forward+Math.cos(p.yaw)*strafe)*v-velocity.x*recoil;
    const dz=(Math.cos(p.yaw)*forward-Math.sin(p.yaw)*strafe)*v-velocity.z*recoil;
    if(jump && p.y<=1.86)p.vy=8.5;
    p.vy-=20*dt;p.y=Math.max(1.86,p.y+p.vy*dt);
    if(p.y===1.86)p.vy=0;
    let x=clamp(p.x+dx,-limit,limit),z=clamp(p.z+dz,south,north);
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
        for(const b of g.rows[j])slide(b);
    }
    for(let i=streetStart;i<bodies.length;i++)slide(bodies[i]);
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
    for(const b of bodies)if(b.state==="loose")integrate(b,dt);
    movingContacts();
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
