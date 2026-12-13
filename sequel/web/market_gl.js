// Cull city and salvage separately for the street and its reflection.
// Reflections use a quarter-size buffer. No object allocates a GL resource.
function marketRenderer(canvas) {
  const gl=canvas.getContext("webgl2",{alpha:false,antialias:false});
  if(!gl)throw new Error("WebGL 2 is unavailable");
  function program(vertex,fragment) {
    const p=gl.createProgram();
    for(const [type,source] of [[gl.VERTEX_SHADER,vertex],[gl.FRAGMENT_SHADER,fragment]]){
      const s=gl.createShader(type);
      gl.shaderSource(s,"#version 300 es\nprecision highp float;\n"+source);
      gl.compileShader(s);
      if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));
      gl.attachShader(p,s);gl.deleteShader(s);
    }
    gl.linkProgram(p);
    if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));
    const u={};
    for(let i=0;i<gl.getProgramParameter(p,gl.ACTIVE_UNIFORMS);i++){
      const name=gl.getActiveUniform(p,i).name;
      u[name]=gl.getUniformLocation(p,name);
    }
    return {p,u};
  }
  const camera=`
    uniform vec3 eye,right,up,look;
    uniform vec2 lens;
    uniform float mirror;
  `;
  const solid=program(camera+`
    layout(location=0) in vec3 corner;
    layout(location=1) in vec3 face;
    layout(location=2) in vec3 center;
    layout(location=3) in vec3 extent;
    layout(location=4) in vec4 paint;
    layout(location=5) in vec2 angles;
    out vec3 normal,pos,tint;
    flat out vec3 tangent,bitangent;
    out vec2 uv;
    flat out float layer;
    mat2 turn(float a) {float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
    void main(){
      // Non-negative tile IDs occupy the low five bits. A negative
      // material is the dust billboard and has no repeated rows.
      float extra=floor(max(paint.w,0.)/32.);
      tint=paint.rgb;layer=paint.w-extra*32.;
      vec3 v=corner*extent;
      normal=face;
      // These axes follow the actual UV winding on each box face.
      tangent=face.y!=0.?vec3(1.,0.,0.):vec3(-face.z,0.,face.x);
      bitangent=face.y!=0.?vec3(0.,0.,1.):vec3(0.,-1.,0.);
      if(layer==-1.||layer==-2.){
        v=right*v.x+up*v.y;
        normal=vec3(angles,extent.z);
      }else if(any(notEqual(angles,vec2(0.)))){
        mat2 r=turn(angles.x),p=turn(angles.y);
        v.xy=r*v.xy;v.yz=p*v.yz;
        normal.xy=r*face.xy;normal.yz=p*normal.yz;
        tangent.xy=r*tangent.xy;tangent.yz=p*tangent.yz;
        bitangent.xy=r*bitangent.xy;bitangent.yz=p*bitangent.yz;
      }
      pos=center+v;
      uv=vec2(face.z!=0.?-corner.x*face.z:corner.z*face.x,-corner.y)+.5;
      if(face.y!=0.)uv=corner.xz+.5;
      else uv.y*=1.+extra;
      vec3 delta=pos*vec3(1.,mirror,1.)-eye;
      vec3 view=vec3(dot(delta,right),dot(delta,up),dot(delta,look));
      gl_Position=vec4(view.xy*lens,view.z*1.0008-.161,view.z);
    }`,`
    uniform highp sampler2DArray tiles;
    uniform vec3 eye,flashPoint;
    uniform float flash;
    uniform bool dawn;
    in vec3 normal,pos,tint;
    flat in vec3 tangent,bitangent;
    uniform highp sampler2DArray normals;
    uniform float relief;
    in vec2 uv;
    flat in float layer;
    out vec4 pixel;
    void main(){
      if(layer==-3.){
        float edge=smoothstep(.4,.5,max(abs(uv.x-.5),abs(uv.y-.5)));
        float streak=smoothstep(.86,.99,cos(uv.x*8.+uv.y*4.));
        pixel=vec4(tint,.15+.30*edge+.09*streak);return;
      }
      if(layer==-4.){
        // World-space seams stay aligned across independently breakable slabs.
        vec2 seam=abs(fract(pos.xz*1.25)-.5);
        float joint=smoothstep(.475,.499,max(seam.x,seam.y));
        vec3 tile=normal.y>.5?vec3(.89,.88,.84):normal.y<-.5?vec3(.69,.74,.78):vec3(.42,.48,.54);
        vec3 ceramic=tile*tint*(1.-.16*joint);
        pixel=vec4(mix(ceramic,tint*.76,smoothstep(7.,21.,distance(eye,pos))),1.);return;
      }
      if(layer<0.){
        vec2 q=uv*2.-1.;
        float fade=max(0.,1.-dot(q,q));
        if(layer<-1.){
          // Sample the existing tileable sky noise once. Unused box
          // rotation and depth carry age, phase and density.
          vec2 offset=vec2(normal.y,normal.y*.41+normal.x*.22);
          float cloud=texture(tiles,vec3(uv*.81+offset,20.)).r;
          float density=smoothstep(.20,.83,cloud+.13*fade);
          vec3 shade=tint*(1.13-.28*uv.y+.24*(cloud-.5));
          pixel=vec4(shade,normal.z*fade*fade*(.31+density));
        }else{
          pixel=vec4(tint,fade*fade*fade*.38);
        }
        return;
      }
      vec3 base=tint;
      if(layer!=0.)base*=texture(tiles,vec3(uv,layer),-.85).rgb;
      float range=distance(eye,pos);
      vec3 n=normal;
      // Adjacent fragments may straddle the distance cutoff.
      vec2 gx=dFdx(uv),gy=dFdy(uv);
      if(relief>0. && layer>0. && range<relief){
        vec2 slope=(textureGrad(normals,vec3(uv,layer),gx,gy).rg*255.-128.)/127.;
        slope*=1.-smoothstep(relief*.65,relief,range);
        n=normal*sqrt(max(0.,1.-dot(slope,slope)))+tangent*slope.x+bitangent*slope.y;
      }
      float lit=max(0.,dot(n,normalize(vec3(-.65,.65,-.37))));
      vec3 color=base*(vec3(.52,.57,.74)+lit*vec3(.65,.48,.31));
      if(dawn)color+=base*(vec3(.23,.25,.23)+vec3(.16,.09,.04)*max(0.,n.x));
      if((layer>=8. && layer<22.) || layer==26. || base.r>.88 && base.g>.38)color=max(color,base*1.08);
      vec3 light=flashPoint-pos;
      color+=vec3(1.,.57,.25)*(flash*10./(1.+dot(light,light)));
      float fog=smoothstep(12.,105.,range);
      float height=smoothstep(0.,58.,pos.y);
      vec3 haze=dawn?mix(vec3(1.,.77,.54),vec3(.38,.66,.81),height)
                    :mix(vec3(.88,.46,.45),vec3(.42,.36,.60),height);
      pixel=vec4(mix(color,haze,fog*.94),1.);
    }`);
  // Shards share a three-vertex strip of the cube mesh. Store velocity
  // in the extent slot, signed remaining life in paint.w and size in
  // angles.x. The long edge of a spark follows its path in either view.
  const shards=program(camera+`
    layout(location=0) in vec3 corner;
    layout(location=2) in vec3 center;
    layout(location=3) in vec3 velocity;
    layout(location=4) in vec4 paint;
    layout(location=5) in vec2 size;
    out vec3 shade;
    void main(){
      vec3 flip=vec3(1.,mirror,1.);
      vec3 delta=center*flip-eye,vel=velocity*flip;
      vec3 view=vec3(dot(delta,right),dot(delta,up),dot(delta,look));
      vec2 drift=vec2(dot(vel,right),dot(vel,up));
      vec2 axis=drift+vec2(.18,.11);
      axis*=inversesqrt(dot(axis,axis)+.001);
      bool hot=paint.w>0.,tip=corner.x>corner.y;
      float radius=size.x*(.22+.42*abs(paint.w));
      vec2 tail=hot?.024*drift:axis*radius;
      vec2 side=vec2(-axis.y,axis.x)*radius*(hot?.36:.91);
      view.xy+=tip?axis*radius:-tail+side*sign(corner.x);
      shade=hot?(tip?vec3(1.,.97,.71):vec3(1.,.38,.08))*min(1.,paint.w*3.):
        paint.rgb*(tip?1.:.55+corner.x*.25);
      gl_Position=vec4(view.xy*lens,view.z*1.0008-.161,view.z);
    }`,`
    in vec3 shade;
    out vec4 pixel;
    void main(){pixel=vec4(shade,1.);}
  `);
  const ground=program(`
    out vec2 clip;
    void main(){
      clip=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
      gl_Position=vec4(clip,1.,1.);
    }`,camera+`
    uniform sampler2D wet;
    uniform bool reflectRoad;
    uniform highp sampler2DArray normals;
    uniform float relief;
    uniform highp sampler2DArray clouds;
    uniform bool dawn,foundry,docks;
    in vec2 clip;
    out vec4 pixel;
    float noise(vec2 p){
      vec3 q=fract(vec3(p.xyx)*vec3(.1031,.11369,.13787));
      q+=dot(q,q.yzx+19.19);
      return fract((q.x+q.y)*q.z);
    }
    void main(){
      vec3 ray=normalize(look+right*clip.x/lens.x+up*clip.y/lens.y);
      float h=max(ray.y*mirror,0.);
      vec3 sky=mix(vec3(1.,.57,.41),vec3(.38,.29,.57),smoothstep(-.04,.45,h));
      sky=mix(sky,vec3(.035,.10,.24),smoothstep(.22,.95,h));
      if(docks){
        sky=mix(vec3(.94,.73,.44),vec3(.16,.62,.62),smoothstep(.01,.38,h));
        sky=mix(sky,vec3(.04,.16,.29),smoothstep(.25,.94,h));
      }else if(foundry){
        sky=mix(vec3(1.,.67,.21),vec3(.89,.29,.28),smoothstep(.02,.35,h));
        sky=mix(sky,vec3(.21,.12,.36),smoothstep(.23,.86,h));
      }else if(dawn){
        sky=mix(vec3(1.,.74,.44),vec3(.39,.76,.88),smoothstep(.08,.62,h));
        sky=mix(sky,vec3(.13,.39,.67),smoothstep(.46,1.,h));
        float cloud=texture(clouds,vec3(.24*ray.xz/(h+.15),20.)).r;
        sky=mix(sky,vec3(1.,.94,.82),smoothstep(.34,.64,cloud)*.92);
      }
      float sun=distance(ray*vec3(1.,mirror,1.),normalize(vec3(-.28,.23,1.)));
      sky+=vec3(1.,.54,.25)*(.032/(sun+.01)+.54*(1.-smoothstep(.048,.05,sun)));
      if(ray.y>=0. || mirror<0.){
        vec2 star=ray.xz/(.12+h)*200.;
        if(!dawn && !docks)sky+=step(.9988,noise(floor(star)))*smoothstep(.25,.85,h);
        pixel=vec4(sky,1.);return;
      }
      vec2 p=eye.xz-ray.xz*eye.y/ray.y;
      float grain=noise(floor(p*vec2(9.,68.)));
      vec2 slope=vec2(0.);
      if(relief>0.)slope=(texture(normals,vec3(p*.17,20.)).rg-.502)*.88;
      vec3 road=vec3(.095,.105,.155)+grain*.046;
      if(dawn)road+=vec3(.13,.12,.13);
      float x=abs(p.x);
      float crossDist=min(abs(p.y-4.),min(abs(p.y+28.),abs(p.y-44.)));
      if(x>7. && crossDist<.09 && mod(x,4.)<2.)road=vec3(.94,.51,.14);
      if(crossDist>4. && abs(x-23.)<.09 && mod(p.y,4.)<2.)road=vec3(.85,.79,.68);
      if(abs(x-.19)<.05 && crossDist>4.)road=vec3(.94,.51,.14);
      if(abs(x-3.35)<.06 && mod(p.y,5.)<2.35)road=vec3(.78,.72,.68);
      if(abs(x-6.92)<.08)road=vec3(.87,.75,.61);
      if(abs(abs(p.y-4.)-6.)<1.36 && x<6.7 && mod(p.x,1.16)<.67)road=vec3(.78,.71,.69);
      if(docks && x>1.74 && x<5.26 && p.y>-6. && p.y<27.){
        float chevron=mod(p.y+abs(x-3.5)*.48,6.);
        if(chevron<.28 || abs(x-3.5)>1.6)
          road=p.x<0.?vec3(1.,.62,.15):vec3(.16,.89,.79);
      }
      if(x>38. || abs(p.y-4.)>44.){
        vec2 cell=abs(mod(p-vec2(23.,4.)+48.,96.)-48.);
        // Join the western boulevard to the same countryside grid.
        float lane=min(min(cell.x,cell.y),abs(p.x+23.));
        float lot=max(abs(mod(p.x+144.,288.)-144.),abs(mod(p.y-4.+144.,288.)-144.));
        float field=noise(floor(p/24.));
        vec3 grass=mix(vec3(.08,.22,.15),vec3(.48,.49,.19),field)*(.8+grain*.25);
        road=lane>4. && lot>44.?grass*(dawn?1.:.55):vec3(.16,.17,.21)+grain*.04;
        if(abs(lane-3.8)<.09 || (lane<.09 && mod(p.x+p.y,5.)<2.))road=vec3(.94,.76,.39);
      }
      road*=1.+dot(slope,vec2(-.47,.28));
      vec3 c=road;
      if(reflectRoad){
        float ripple=noise(floor(p*vec2(3.,32.)))-.5;
        vec2 uv=clip*.5+.5+vec2(ripple*.009,ripple*.033)+slope*vec2(.015,.026);
        vec3 reflection=texture(wet,uv).rgb;
        float pool=texture(clouds,vec3(p*vec2(.074,.17),20.)).r;
        float fresnel=(.13+.55*pow(1.+ray.y,3.))*(.58+.72*smoothstep(.3,.58,pool));
        c=mix(road,reflection,fresnel*(.7+grain*.43));
      }
      pixel=vec4(mix(c,sky,smoothstep(36.,116.,length(p-eye.xz))),1.);
    }`);
  marketTiles(gl);
  uploadNormals(gl);
  for(const shader of [solid,ground]){
    gl.useProgram(shader.p);
    gl.uniform1i(shader.u.normals,2);
    gl.uniform1f(shader.u.relief,0);
  }
  const cube=[],indices=[];
  // First face doubles as a billboard for the dust pass.
  for(const [a,b,c,sign] of [[2,0,1,-1],[2,0,1,1],[0,2,1,-1],[0,2,1,1],[1,0,2,-1],[1,0,2,1]]){
    const base=cube.length/6;
    // The camera faces positive Z. Wind the outside of every box
    // counterclockwise in the direct view, clockwise in the mirror.
    if((a===2)===(sign<0))indices.push(base,base+1,base+2,base,base+2,base+3);
    else indices.push(base,base+2,base+1,base,base+3,base+2);
    for(const [s,t] of [[-1,-1],[1,-1],[1,1],[-1,1]]){
      const v=[0,0,0],n=[0,0,0];
      v[a]=sign*.5;v[b]=s*.5;v[c]=t*.5;n[a]=sign;
      cube.push(...v,...n);
    }
  }
  const geometry=gl.createBuffer();
  gl.bindBuffer(gl.ARRAY_BUFFER,geometry);
  gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(cube),gl.STATIC_DRAW);
  const elements=gl.createBuffer();
  gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,elements);
  gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,new Uint8Array(indices),gl.STATIC_DRAW);
  function batch(capacity) {
    const vao=gl.createVertexArray(),buffer=gl.createBuffer();
    const data=new Float32Array(capacity*12);
    let count=0;
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,elements);
    function attribute(i,size,stride,offset) {
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i,size,gl.FLOAT,false,stride*4,offset*4);
      if(i>=2)gl.vertexAttribDivisor(i,1);
    }
    gl.bindBuffer(gl.ARRAY_BUFFER,geometry);
    attribute(0,3,6,0);attribute(1,3,6,3);
    gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
    attribute(2,3,12,0);attribute(3,3,12,3);attribute(4,4,12,6);attribute(5,2,12,10);
    function box(x,y,z,w,h,d,color,skin=0,roll=0,pitch=0,floors=1) {
      if(count===capacity)throw Error("Market instance buffer full");
      let n=count++*12;
      data[n++]=x;data[n++]=y;data[n++]=z;
      data[n++]=w;data[n++]=h;data[n++]=d;
      data[n++]=((color>>16)&255)/255;data[n++]=((color>>8)&255)/255;
      data[n++]=(color&255)/255;data[n++]=skin+32*(floors-1);data[n++]=roll;data[n]=pitch;
    }
    return {box,get count(){return count;},clear(){count=0;},upload(){
      if(!count)return;
      gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
      gl.bufferData(gl.ARRAY_BUFFER,data,gl.DYNAMIC_DRAW,0,count*12);
    },draw(vertices=36){
      if(!count)return;
      gl.bindVertexArray(vao);gl.drawElementsInstanced(gl.TRIANGLES,vertices,gl.UNSIGNED_BYTE,0,count);
    }};
  }
  const city=batch(2400),main=batch(12000),smoke=batch(168),fork=batch(72);
  const windows=batch(1200);
  const wetCity=batch(2400),wetMain=batch(12000),chips=batch(384);
  // Cache the immutable mesh descriptions, including a conservative
  // rotation-independent sphere for each instance. Either the main
  // camera or the reflected one can keep an instance in the draw list.
  const scenery=[];
  function remember(x,y,z,w,h,d,color,skin=0,roll=0,pitch=0,floors=1) {
    scenery.push({x,y,z,w,h,d,color,skin,roll,pitch,floors,r:Math.hypot(w,h,d)*.5+.01});
  }
  marketStreet(remember);
  const plazaCount=scenery.length;
  marketTrack(remember);
  const dayCount=scenery.length;
  nightSiding(remember);
  let lastX,lastY,lastZ,lastYaw,lastPitch,lastAspect,lastDawn,lastReflection;
  function cityView(x,y,z,yaw,pitch,aspect,dawn,inView,country,reflection) {
    if(x===lastX && y===lastY && z===lastZ && yaw===lastYaw && pitch===lastPitch &&
       aspect===lastAspect && dawn===lastDawn && reflection===lastReflection)return false;
    lastX=x;lastY=y;lastZ=z;lastYaw=yaw;lastPitch=pitch;lastAspect=aspect;lastDawn=dawn;lastReflection=reflection;
    city.clear();wetCity.clear();
    for(let i=0;i<(dawn===4?plazaCount:dawn?dayCount:scenery.length);i++){
      const b=scenery[i];
      const mask=inView(b.x,b.y,b.z,b.w,b.h,b.d,b.roll,b.pitch,b.r);
      if(mask&1)city.box(b.x,b.y,b.z,b.w,b.h,b.d,b.color,b.skin,b.roll,b.pitch,b.floors);
      if(mask&2)wetCity.box(b.x,b.y,b.z,b.w,b.h,b.d,b.color,b.skin,b.roll,b.pitch,b.floors);
    }
    for(const tile of country.tiles.values()){
      if(Math.abs(tile.x-x)>172 || Math.abs(tile.z-z)>172)continue;
      for(const b of tile.boxes){
        const mask=inView(b.x,b.y,b.z,b.w,b.h,b.d,0,0);
        if(mask&1)city.box(b.x,b.y,b.z,b.w,b.h,b.d,b.color,b.skin);
        if(mask&2)wetCity.box(b.x,b.y,b.z,b.w,b.h,b.d,b.color,b.skin);
      }
    }
    city.upload();wetCity.upload();
    return true;
  }
  // The articulated model uses the same shaded surfaces as PowerVR.
  // Reuse one packed XYZ + BGRX buffer across jobs and pose changes.
  const actor=program(`
    layout(location=0) in vec3 point;
    layout(location=1) in vec4 bgr;
    uniform vec4 placement;
    out vec3 shade;
    void main(){
      gl_Position=vec4(placement.xy+placement.zw*point.xy,-point.z*.027,1.);
      shade=bgr.bgr;
    }`,`
    in vec3 shade;
    out vec4 color;
    void main(){color=vec4(shade,1.);}`);
  const figure=gl.createVertexArray(),stream=gl.createBuffer();
  const mesh=new Uint8Array(game.memory.buffer,game.gh_sling_vertices(),384*6*16);
  gl.bindVertexArray(figure);
  gl.bindBuffer(gl.ARRAY_BUFFER,stream);
  gl.bufferData(gl.ARRAY_BUFFER,mesh.byteLength,gl.STREAM_DRAW);
  gl.enableVertexAttribArray(0);gl.enableVertexAttribArray(1);
  gl.vertexAttribPointer(0,3,gl.FLOAT,false,16,0);
  gl.vertexAttribPointer(1,4,gl.UNSIGNED_BYTE,true,16,12);
  gl.bindVertexArray(null);
  function drawMandex(world,aspect,reduced,fullBody){
    const cuff=cuffColors[world.power]||0xd23842;
    const n=fullBody?game.gh_sling_draw(world.charge,world.diving,cuff,reduced):
      game.gh_hands_draw(Math.sin(Math.PI*world.fist/.28),cuff,reduced,aspect);
    const phone=aspect<1,short=canvas.clientHeight<=410;
    const size=Math.min(short?.016:.020,aspect*.020);
    gl.bindVertexArray(figure);
    gl.bindBuffer(gl.ARRAY_BUFFER,stream);
    gl.bufferSubData(gl.ARRAY_BUFFER,0,mesh,0,n*16);
    gl.useProgram(actor.p);
    if(!fullBody)gl.uniform4f(actor.u.placement,0,0,-.016/aspect,.016);
    else gl.uniform4f(actor.u.placement,phone?.55:.58,phone?-.38:short?-.24:-.40,-size/aspect,size);
    gl.disable(gl.CULL_FACE);
    gl.drawArrays(gl.TRIANGLES,0,n);
    gl.enable(gl.CULL_FACE);
  }
  const fbo=gl.createFramebuffer(),depth=gl.createRenderbuffer(),wet=gl.createTexture();
  gl.activeTexture(gl.TEXTURE1);
  gl.bindTexture(gl.TEXTURE_2D,wet);
  gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);
  gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);
  gl.bindRenderbuffer(gl.RENDERBUFFER,depth);
  gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0,gl.TEXTURE_2D,wet,0);
  gl.framebufferRenderbuffer(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.RENDERBUFFER,depth);
  let rw=0,rh=0,mirrorAge=0,mirrorWorld=null,lastTier=-1;
  function resize(scale,tier) {
    const w=Math.max(1,canvas.clientWidth),h=Math.max(1,canvas.clientHeight);
    const pixels=[230400,460800,1200000][tier],dpr=[.85,1.1,1.5][tier];
    const ratio=Math.min(window.devicePixelRatio||1,dpr,1550/w,1024/h,Math.sqrt(pixels/(w*h)))*scale;
    const cw=Math.max(1,Math.round(w*ratio)),ch=Math.max(1,Math.round(h*ratio));
    if(canvas.width===cw && canvas.height===ch && rw&&lastTier===tier)return;
    canvas.width=cw;canvas.height=ch;mirrorWorld=null;lastTier=tier;
    const shift=tier===1?3:2;
    rw=tier?Math.max(1,cw>>shift):1;rh=tier?Math.max(1,ch>>shift):1;
    gl.bindTexture(gl.TEXTURE_2D,wet);
    gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA8,rw,rh,0,gl.RGBA,gl.UNSIGNED_BYTE,null);
    gl.renderbufferStorage(gl.RENDERBUFFER,gl.DEPTH_COMPONENT16,rw,rh);
  }
  function draw(world,scale,reduced) {
    const tier=Math.max(0,Math.min(2,world.renderTier??2));
    resize(scale,tier);
    const player=world.player,jolt=reduced?0:world.shake;
    // Pull clear of the tram on impact. This camera never feeds back
    // into the launch arc, and any fresh input returns to the sight.
    const t=reduced || !world.impactView?0:world.cutaway;
    const cut=Math.max(0,Math.min(1,(3.1-t)*2.8,t*1.8));
    const blend=cut*cut*(3-2*cut);
    const p=blend?{x:player.x*(1-.55*blend),y:player.y+4.3*blend,z:player.z-16*blend}:player;
    const yaw=player.yaw*(1-blend)+.06*jolt*Math.sin(world.time*96);
    const pitch=player.pitch*(1-blend)+.24*blend+.11*jolt*Math.sin(world.time*76)+world.flash*(reduced?0:.012);
    const sy=Math.sin(yaw),cy=Math.cos(yaw),sp=Math.sin(pitch),cp=Math.cos(pitch);
    const lens=Math.min(1.47,1.14*canvas.width/canvas.height);
    const aspect=canvas.width/canvas.height;
    const reflectionEnabled=tier>0;
    let reflect=reflectionEnabled&&sp*lens<cp;
    // Test each moving part against both views before packing it. A
    // bounding sphere remains conservative through roll and pitch.
    const eyeY=p.y+jolt*.51,horizontal=lens/aspect;
    const rx=Math.hypot(1,horizontal),ry=Math.hypot(1,lens);
    function visible(side,fwd,dy,r){
      const depth=fwd*cp+dy*sp;
      return depth+r>=0 && side<=depth+r*rx && Math.abs(dy*cp-fwd*sp)*lens<=depth+r*ry;
    }
    function inView(x,y,z,r){
      const dx=x-p.x,dz=z-p.z,side=Math.abs(dx*cy-dz*sy)*horizontal,fwd=dx*sy+dz*cy;
      return (visible(side,fwd,y-eyeY,r)?1:0) | (reflect && visible(side,fwd,-y-eyeY,r)?2:0);
    }
    // Support of an upright box projected onto each frustum plane.
    // This keeps narrow towers out of the reflection when only their
    // old bounding sphere would graze the camera. Rotation uses spheres.
    const ax=Math.abs(sy),az=Math.abs(cy);
    const rightX=Math.abs(cy*horizontal-sy*cp),rightZ=Math.abs(sy*horizontal+cy*cp);
    const leftX=Math.abs(cy*horizontal+sy*cp),leftZ=Math.abs(sy*horizontal-cy*cp);
    const topY=Math.abs(cp*lens-sp),topZ=Math.abs(sp*lens+cp);
    const lowY=Math.abs(cp*lens+sp),lowZ=Math.abs(sp*lens-cp);
    function boxView(x,y,z,w,h,d,roll,tilt,r){
      if(Math.abs(x-p.x)>220 || Math.abs(z-p.z)>220)return 0;
      if(roll || tilt)return inView(x,y,z,r || Math.sqrt(w*w+h*h+d*d)*.5+.01);
      const dx=x-p.x,dz=z-p.z,side=(dx*cy-dz*sy)*horizontal,fwd=dx*sy+dz*cy;
      w*=.5;h*=.5;d*=.5;
      const along=ax*w+az*d;
      const edge=Math.max(-cp*along-Math.abs(sp)*h,
        side-rightX*w-rightZ*d-Math.abs(sp)*h,
        -side-leftX*w-leftZ*d-Math.abs(sp)*h)-.01;
      const above=topY*h+topZ*along+.01,below=lowY*h+lowZ*along+.01;
      let dy=y-eyeY,depth=fwd*cp+dy*sp,up=(dy*cp-fwd*sp)*lens;
      let mask=depth>=edge && up<=depth+above && -up<=depth+below?1:0;
      if(reflect){
        dy=-y-eyeY;depth=fwd*cp+dy*sp;up=(dy*cp-fwd*sp)*lens;
        if(depth>=edge && up<=depth+above && -up<=depth+below)mask|=2;
      }
      return mask;
    }
    const moved=cityView(p.x,eyeY,p.z,yaw,pitch,aspect,world.job,boxView,world.country,reflectionEnabled);
    // Keep the reflected city list intact. On a slow device with a
    // stationary camera, reuse just the wet pavement for up to two draws.
    // Motion, resize and rebuild always get a fresh reflection.
    if(reflect){
      if(!moved && world===mirrorWorld && (tier===1||scale<.8) && mirrorAge<2){
        reflect=false;mirrorAge++;
      }else{
        mirrorWorld=world;mirrorAge=0;
      }
    }
    main.clear();wetMain.clear();smoke.clear();windows.clear();
    marketObjects(world,(x,y,z,w,h,d,color,skin,roll,pitch,floors)=>{
      const mask=boxView(x,y,z,w,h,d,roll,pitch);
      if(skin===-3){
        if(mask&1)windows.box(x,y,z,w,h,d,color,skin,roll,pitch);
        if(mask&2)wetMain.box(x,y,z,w,h,d,color);
        return;
      }
      if(mask&1)main.box(x,y,z,w,h,d,color,skin,roll,pitch,floors);
      if(mask&2)wetMain.box(x,y,z,w,h,d,color,skin,roll,pitch,floors);
    });
    main.upload();wetMain.upload();windows.upload();
    chips.clear();
    for(const a of world.chips)if(a.life>0){
      if(!inView(a.x,a.y,a.z,.6))continue;
      chips.box(a.x,a.y,a.z,a.vx,a.vy,a.vz,a.color,a.color===0xffbe5d?a.life:-a.life,a.size);
    }
    chips.upload();
    // Limit transparent overdraw in screen space. Dense near-field
    // dust must never obscure the entire view or eat a dozen fills.
    let coverage=0;
    const budget=tier===0?1.6:tier===1?2.8:4;
    for(const a of world.powder){
      const age=(world.time-a.start)/(2.2+a.force*1.6);
      if(age>=1)continue;
      // Displaced air rapidly slows. Fine powder keeps lifting and
      // drifting gently down the street after the rubble has settled.
      const spread=1-(1-age)**5;
      const w=a.force*(1.6+7*spread+3*age),h=w*(.59+.19*a.seed);
      const x=a.x+a.vx*.7*spread+age*1.8,y=a.y+h*.39+age*1.2,z=a.z+a.vz*.7*spread;
      const depth=((x-p.x)*sy+(z-p.z)*cy)*cp+(y-eyeY)*sp;
      if(depth<w*.58 || !(inView(x,y,z,w*.65)&1))continue;
      const area=w*h/(depth*depth);
      if(coverage+area>budget*.85)continue;
      coverage+=area;
      const alpha=(reduced?.35:.7)*Math.min(1,age*15,(1-age)*1.7,3*(depth/w-.58));
      smoke.box(x,y,z,w,h,alpha,world.daylight?0xc7b39f:0xae9290,-2,age,a.seed);
    }
    for(const a of world.dust)if(a.life>0){
      const size=a.size*(1-(1-a.life)**5);
      const depth=((a.x-p.x)*sy+(a.z-p.z)*cy)*cp+(a.y-eyeY)*sp;
      if(depth<size*.82 || !(inView(a.x,a.y,a.z,size*.71)&1))continue;
      const area=size*size/(depth*depth);
      if(coverage+area>budget)continue;
      coverage+=area;
      smoke.box(a.x,a.y,a.z,size,size,0,a.life>.86?0xffcc8c:world.daylight?0xb3a898:0xa68884,-1);
    }
    smoke.upload();
    function use(shader,mirror) {
      const {p:prog,u}=shader;
      gl.useProgram(prog);
      gl.uniform3f(u.eye,p.x,p.y+jolt*.51,p.z);
      gl.uniform3f(u.right,cy,0,-sy);
      gl.uniform3f(u.up,-sy*sp,cp,-cy*sp);
      gl.uniform3f(u.look,sy*cp,sp,cy*cp);
      gl.uniform1f(u.mirror,mirror);
      if(u.dawn)gl.uniform1i(u.dawn,world.daylight?1:0);
      // Skip the quarter-resolution reflections. Keep contact detail
      // on nearby surfaces when the adaptive scale is under pressure.
      if(u.relief)gl.uniform1f(u.relief,mirror<0 || !world.bump || tier===0?0:tier===1||scale<.72?14:42);
      gl.uniform2f(u.lens,lens*canvas.height/canvas.width,lens);
    }
    const fullBody=world.showModel && !world.tools && (world.charging || world.flying || (game.gh_sling_pose(0)>0 && world.fist<=0));
    fork.clear();
    if(world.tools)salvageFork(world,fork.box,reduced,aspect);
    else if(!fullBody)mandexTorso(world,fork.box,reduced,aspect);
    fork.upload();
    for(const mirror of [-1,1]){
      const reflecting=mirror<0;
      if(reflecting && !reflect)continue;
      gl.bindFramebuffer(gl.FRAMEBUFFER,reflecting?fbo:null);
      gl.viewport(0,0,reflecting?rw:canvas.width,reflecting?rh:canvas.height);
      // The road samples only below the horizon. Leave room for
      // ripple displacement and bilinear filtering at the top edge.
      if(reflecting){
        const horizon=.5-.5*sp*lens/cp;
        gl.enable(gl.SCISSOR_TEST);
        gl.scissor(0,0,rw,Math.min(rh,Math.ceil((horizon+.017)*rh)+1));
      }
      gl.clear(gl.DEPTH_BUFFER_BIT);
      gl.enable(gl.DEPTH_TEST);
      gl.enable(gl.CULL_FACE);
      gl.frontFace(reflecting?gl.CW:gl.CCW);
      if(!reflecting){
        // Reserve the closest depth interval for the hands. Drawing
        // them first hides expensive street and dust pixels, and saves
        // a second full-size depth clear. Reflections never see them.
        gl.depthRange(0,.06);
        gl.useProgram(solid.p);
        gl.uniform1f(solid.u.mirror,1);
        gl.uniform1f(solid.u.relief,0);
        gl.uniform1i(solid.u.dawn,world.daylight?1:0);
        gl.uniform3f(solid.u.eye,0,0,0);
        gl.uniform3f(solid.u.right,1,0,0);
        gl.uniform3f(solid.u.up,0,1,0);
        gl.uniform3f(solid.u.look,0,0,1);
        gl.uniform2f(solid.u.lens,1.42/aspect,1.42);
        gl.uniform3f(solid.u.flashPoint,0,0,.7);
        gl.uniform1f(solid.u.flash,world.flash*.05);
        if(blend<.45){
          fork.draw();
          if(!world.tools)drawMandex(world,aspect,reduced,fullBody);
        }
        gl.depthRange(.06,1);
      }
      use(solid,mirror);
      const point=world.line||p;
      gl.uniform3f(solid.u.flashPoint,point.x,point.y,point.z);
      gl.uniform1f(solid.u.flash,world.flash);
      if(reflecting){wetMain.draw();wetCity.draw();}
      else{main.draw();city.draw();}
      gl.disable(gl.CULL_FACE);
      if(chips.count){use(shards,mirror);chips.draw(3);}
      // Shade only exposed sky and pavement. Keep the opaque depth
      // buffer for the dust pass, including when looking straight up.
      gl.depthFunc(gl.LEQUAL);
      gl.depthMask(false);
      use(ground,mirror);
      gl.uniform1i(ground.u.foundry,world.foundry?1:0);
      gl.uniform1i(ground.u.docks,world.docks?1:0);
      gl.uniform1i(ground.u.reflectRoad,!reflecting&&reflectionEnabled?1:0);
      gl.bindVertexArray(null);
      gl.bindTexture(gl.TEXTURE_2D,reflecting?null:wet);
      gl.uniform1i(ground.u.wet,1);
      gl.drawArrays(gl.TRIANGLES,0,3);
      gl.depthMask(true);
      gl.depthFunc(gl.LESS);
      if(reflecting)gl.disable(gl.SCISSOR_TEST);
    }
    gl.useProgram(solid.p);
    gl.depthMask(false);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
    if(windows.count){
      gl.enable(gl.CULL_FACE);
      windows.draw();
      gl.disable(gl.CULL_FACE);
    }
    smoke.draw(6);
    gl.disable(gl.BLEND);
    gl.depthMask(true);

    gl.depthRange(0,1);
  }
  return draw;
}
