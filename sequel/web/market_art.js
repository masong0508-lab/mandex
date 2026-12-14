// Metric finishes use tightly packed, wrapping height fields. A single
// profile generates both the normals and the parallax/occlusion channels.
// Layer 25 is cast concrete, 29 brick, 30 steel and 31 ceramic.
function reliefField(layer){
  const height=new Float32Array(128*128),field=new Uint8Array(128*128*2);
  function bevel(d,width){
    const a=Math.max(0,Math.min(1,d/width));
    return a*a*(3-2*a);
  }
  function dist(u,n){return Math.abs(u-n*Math.round(u/n));}
  for(let y=0;y<128;y++)for(let x=0;x<128;x++){
    const i=y*128+x,u=x+.5,v=y+.5;
    let h,shade;
    if(layer===29){
      // A two metre repeat. Stagger the headers and round the clay edges.
      const row=y>>4,offset=u+(row&1)*16;
      const dx=dist(offset,32),dy=dist(v,16);
      const face=bevel(Math.min(dx,dy)-.47,2.14);
      const variation=((Math.floor(offset/32)%4*13+row*17)%7)/6;
      h=face*(.9+.075*variation+.025*bevel(Math.min(dx,dy),6));
      shade=.73+face*(.19+.08*variation);
    }else if(layer===30){
      // Folded steel, recessed seam, raised rim and domed fasteners.
      const a=dist(u,64),b=dist(v,128);
      const lip=bevel(a-1,2.7)*(1-bevel(a-4,3));
      const rivet=Math.hypot(dist(u-32,64),Math.abs(b-10));
      const pin=1-bevel(rivet-1.7,2.3);
      h=.38*bevel(a,3)*bevel(b-.5,2)+.39*lip+.57*pin;
      shade=.74+.20*bevel(Math.min(a,b),3)+.05*pin;
    }else if(layer===31){
      const a=dist(u,64),b=dist(v,64);
      const face=bevel(Math.min(a,b)-.26,2.9);
      h=face*(.88+.1*bevel(Math.min(a,b),14));
      shade=.71+.27*face;
    }else{
      // Precast panels with round recessed form-tie sockets.
      const a=dist(u,128),b=dist(v,64);
      const bore=Math.hypot(a-12,b-12);
      const slab=bevel(Math.min(a,b)-.38,2.3);
      h=.22+.7*slab-.6*(1-bevel(bore-1,2.1));
      shade=.77+.22*slab-.28*(1-bevel(bore-1,2.1));
    }
    height[i]=h;
    field[i*2]=Math.round(255*h);field[i*2+1]=Math.round(255*shade);
  }
  return {field,normal:heightNormals(height,layer===30?2.3:layer===31?1.3:1.68)};
}
function heightNormals(height,scale){
  const rg=new Uint8Array(128*128*2);
  for(let y=0;y<128;y++)for(let x=0;x<128;x++){
    const i=y*128+x;
    const dx=(height[y*128+((x+127)&127)]-height[y*128+((x+1)&127)])*scale;
    const dy=(height[(i+16256)&16383]-height[(i+128)&16383])*scale;
    const k=126/Math.sqrt(4+dx*dx+dy*dy);
    rg[2*i]=128+Math.round(dx*k);rg[2*i+1]=128+Math.round(dy*k);
  }
  return rg;
}
// Periodic wave crests and small rings from raindrops. Only gradients
// are uploaded. The same tile sampled at a second scale breaks repetition.
function roadNormals(){
  const h=new Float32Array(128*128);
  const turn=Math.PI/64;
  for(let y=0;y<128;y++)for(let x=0;x<128;x++){
    const u=x*turn,v=y*turn;
    h[y*128+x]=.37*Math.sin(4*u+5*v+.82*Math.sin(u-3*v))+
      .21*Math.cos(2*u-11*v+.8*Math.cos(3*u+v))+
      .08*Math.sin(9*u+17*v+1.8*Math.cos(4*u-2*v));
  }
  for(let drop=0;drop<19;drop++){
    const cx=(drop*57+13)&127,cy=(drop*drop*27+41*drop+11)&127;
    const radius=5+drop%8;
    for(let j=-radius;j<=radius;j++)for(let i=-radius;i<=radius;i++){
      const r=Math.sqrt(i*i+j*j)/radius;
      if(r<1)h[((cy+j)&127)*128+((cx+i)&127)]-=.72*Math.cos(11*r)*(1-r*r)**2;
    }
  }
  return heightNormals(h,2);
}
// Sculpt relief separately from the paint so a printed letter, reflection
// or lit window never becomes a raised edge. RG stores tangent-space XY.
function marketNormals(layer){
  if(layer===20)return roadNormals();
  if(layer===25 || (layer>=29 && layer<=31))return reliefField(layer).normal;
  if(!((layer>=1 && layer<=7) || (layer>=16 && layer<=18) ||
      (layer>=22 && layer<=24)))return null;
  const height=new Uint8Array(128*128);
  for(let y=0;y<128;y++)for(let x=0;x<128;x++){
    const i=y*128+x;
    let h=0;
    if(layer<=3){
      h=y%8===7 || (x+((y>>3)&1)*8)%16===15?1:9;
      if(y<9 || y>=114)h=y<7 || y>=117?3:16;
      const a=x-16,local=a%54;
      if(a>=-3 && a<99 && y>=19 && y<=102){
        h=14;
        if(a>=0 && local<42 && y>=22 && y<100)
          h=local===21 || y===49 || y===50?12:3;
      }
    }else if(layer===4 || layer===5){
      const tram=layer===4;
      const u=(x+(tram?16:32))%(tram?18:40);
      h=y<(tram?70:28)?10:4;
      if(y>=(tram?21:33) && y<(tram?60:108))h=u< (tram?14:32)?2:14;
      if(y>110)h=11;
    }else if(layer===6 || (layer>=16 && layer<=18)){
      h=x%(layer===6?13:5)<2?5:13;
      if(y<10 || y>116)h=16;
      if(layer>=16 && x>8 && x<119 && y>25 && y<99)h=6;
    }else if(layer===7){
      h=y%21<2?1:11;
      if(x<14 || x>=114)h=15;
    }else{
      const rim=layer===23?1:8;
      h=x%32===0 || y%24===0?4:10;
      if(x>=rim && x<128-rim && y>=11 && y<112){
        const u=(x-rim-2)%((125-2*rim)/3);
        h=u<2 || y<14 || (y>=41 && y<44)?14:3;
      }
      if(y<6 || (y>=112 && y<117) || y>=122)h=16;
    }
    height[i]=h;
  }
  return heightNormals(height,1/6);
}
function uploadNormals(gl){
  gl.activeTexture(gl.TEXTURE2);
  const target=gl.TEXTURE_2D_ARRAY;
  gl.bindTexture(target,gl.createTexture());
  gl.texStorage3D(target,8,gl.RG8,128,128,36);
  const flat=new Uint8Array(128*128*2).fill(128);
  const upload=(i,data)=>gl.texSubImage3D(target,0,0,0,i,128,128,1,gl.RG,gl.UNSIGNED_BYTE,data);
  for(let i=0;i<32;i++){
    if(i===25||i>=29){
      const maps=reliefField(i);
      upload(i,maps.normal);
      upload(i===25?32:i+4,maps.field);
    }else upload(i,marketNormals(i)||flat);
  }
  gl.generateMipmap(target);
  gl.texParameteri(target,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
  gl.texParameteri(target,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
  gl.activeTexture(gl.TEXTURE0);
}

// Procedural enamel, masonry and shopfronts. Generate once per GL context.
// Layers are individually mipmapped so lighted signs don't bleed into brick.
function marketTiles(gl) {
  const canvas=document.createElement("canvas");
  // 36 MiB including mips at 512, 9 MiB at 256. Keep unknown and
  // touch devices on the smaller allocation. Rasterize in design units.
  const hd=navigator.deviceMemory>=8 && matchMedia("(pointer:fine)").matches &&
    Math.max(innerWidth,innerHeight)*devicePixelRatio>=1440;
  const size=hd?512:256;
  canvas.width=canvas.height=size;
  const c=canvas.getContext("2d");
  c.scale(size/256,size/256);
  const texture=gl.createTexture();
  gl.activeTexture(gl.TEXTURE0);
  gl.bindTexture(gl.TEXTURE_2D_ARRAY,texture);
  gl.texStorage3D(gl.TEXTURE_2D_ARRAY,hd?10:9,gl.RGBA8,size,size,29);
  const rect=(x,y,w,h,col)=>{c.fillStyle=col;c.fillRect(x,y,w,h);};
  function save(layer) {
    gl.texSubImage3D(gl.TEXTURE_2D_ARRAY,0,0,0,layer,size,size,1,gl.RGBA,gl.UNSIGNED_BYTE,canvas);
  }
  function print(label,y,size,color,width=232) {
    c.fillStyle=color;
    c.font="900 "+size+"px sans-serif";
    c.textAlign="center";
    c.fillText(label,128,y,width);
  }
  function glass(x,y,w,h,warm) {
    rect(x-5,y-7,w+10,h+14,"#0c1931");
    const gradient=c.createLinearGradient(0,y,0,y+h);
    gradient.addColorStop(0,warm?"#ff9353":"#121930");
    gradient.addColorStop(.66,warm?"#ffdf8d":"#315275");
    gradient.addColorStop(1,warm?"#e98250":"#946787");
    rect(x,y,w,h,gradient);
    for(let i=0;i<3;i++)rect(x,y+i*5,w,2,"#20243766");
    if(warm){
      // Pendant lamp and curtains behind the sash.
      rect(x+w*.28,y,w*.018,h*.23,"#481e32");
      rect(x+w*.18,y+h*.22,w*.22,4,"#fff2ae");
      for(let j=0;j<4;j++)rect(x+j*w*.04,y,w*.025,h,"#97293566");
    }else{
      for(let j=0;j<5;j++){
        const rise=h*(.12+(j*17%7)*.04);
        rect(x+j*w/5,y+h-rise,w/5,rise,"#19224088");
        rect(x+j*w/5+2,y+h-rise+3,2,2,"#ffd08e");
      }
    }
    rect(x+w*.5-2,y,4,h,"#1c2138");
    rect(x,y+h*.34,w,5,"#21243a");
    rect(x-6,y+h+6,w+12,4,"#ffcc9b");
  }
  rect(0,0,256,256,"white");save(0);
  for(let k=1;k<=3;k++){
    rect(0,0,256,256,["","#5b4551","#773e4a","#27344d"][k]);
    for(let y=0;y<256;y+=16)for(let x=-((y/16)%2)*16;x<256;x+=32)
    {
      rect(x,y,30,14,["","#cf9576","#ac5450","#425678"][k]);
      const wear=((x+32)*13+y*7+(x+32)*y/512+k*19)%23;
      rect(x,y,30,1,"#ffffda50");
      rect(x+wear,y,6,1.5,"#24172955");
      rect(x+2,y+4,wear,0.5,"#fff0ba33");
      rect(x+29,y,1,14,"#311b3044");
    }
    rect(0,0,256,14,"#191d38");rect(0,13,256,4,"#e6ae88");
    rect(0,229,256,27,"#28293e");rect(0,228,256,5,"#d48360");
    rect(0,0,12,256,"#1a1c3544");
    for(let i=0;i<2;i++)glass(32+i*108,44,84,155,k===1?i===0:k===2&&i===1);
    save(k);
  }
  rect(0,0,256,256,"#ffd049");
  rect(0,0,256,18,"#30334a");rect(0,19,256,6,"#fff7ba");
  rect(0,30,256,109,"#542d34");
  for(let i=0;i<7;i++)glass(5+36*i,43,29,76,i!==1&&i!==5);
  rect(0,148,256,8,"#fff9cc");rect(0,227,256,29,"#35243c");
  print("M I D N I G H T    •    0 7",209,47,"#631c33");save(4);
  rect(0,0,256,256,"#182038");
  for(let i=0;i<3;i++)glass(16+i*80,66,64,150,i!==2);
  for(let i=0;i<10;i++)rect(i*26,8,26,47,i%2?"#e85038":"#ffcf81");
  rect(0,55,256,10,"#060d2199");rect(0,239,256,10,"#ce805d");save(5);
  rect(0,0,256,256,"#19304a");rect(0,0,256,9,"#bac4c8");rect(0,237,256,19,"#101e31");
  for(let i=0;i<10;i++){
    rect(i*26,10,4,226,"#4b6675");
    for(let j=0;j<5;j++)rect(i*26+9,35+42*j,3,10,"#a78d78");
  }
  save(6);
  rect(0,0,256,256,"#ffe7c4");
  for(let i=0;i<6;i++)rect(0,42*i,256,3,"#462337");
  for(let i=0;i<2;i++)rect(8+219*i,0,22,256,"#53404d");
  rect(48,70,160,115,"#502637");print("M",163,104,"#ffd089");save(7);
  const signs=[
    ["C R O W N","#4b1e3c","#ffcf65"],["EEL  BAR","#b43039","#ffefac"],
    ["DUMPLINGS","#0e525e","#9fffe8"],["WHARF","#20284a","#ff8979"],
    ["M A R K E T","#ab393d","#ffe699"],["07   /   NIGHT LINE","#263344","#f1b84a"],
    ["H O T E L","#422348","#ffaa96"],["SALVAGE","#0d5a67","#ffdfa3"]
  ];
  signs.forEach(([label,bg,fg],i)=>{
    rect(0,0,256,256,bg);
    rect(4,8,248,5,fg);rect(4,243,248,5,fg);
    c.shadowColor=fg;c.shadowBlur=9*size/256;
    print(label,184,154,fg);
    c.shadowBlur=0;save(i+8);
  });
  // The long sides of the Dawn Express wagons use a 3:1 aspect ratio.
  for(let k=0;k<3;k++){
    const brand=k===0;
    const paper=brand?"#efffc8":"#ffdb99";
    rect(0,0,256,256,["#008d8d","#bb4330","#334963"][k]);
    for(let x=0;x<256;x+=10){
      rect(x,0,2,256,"#162e4888");
      rect(x+2,0,1,256,"#fff3bd55");
    }
    for(const y of [12,218]){
      rect(0,y,256,20,"#19263e");rect(0,y+7,256,5,paper);
    }
    if(brand){
      rect(18,52,220,144,"#05374b");
      rect(18,52,220,6,paper);rect(18,190,220,6,paper);
      print("E X P R E S S   08",158,94,paper,190);
    }else{
      rect(91,47,74,153,"#1b2e48");print("M",170,127,paper,62);
    }
    for(const y of [5,245])for(let x=6;x<256;x+=16){
      rect(x,y,4,5,"#111d34");
      rect(x,y,3,2,paper);
    }
    save(16+k);
  }
  rect(0,0,256,256,"#15334a");
  rect(0,9,256,10,"#57ffdc");rect(0,236,256,10,"#57ffdc");
  print("F E A S T   D E P O T",189,185,"#fcf59d");save(19);
  // Tileable cloud density for the dawn sky. Build the octaves once
  // so the sky only needs a single filtered texture lookup per pixel.
  const cloud=c.createImageData(size,size),density=new Float32Array(size*size);
  // The same sampling grid applies to every row and column of an octave.
  const cell=new Uint16Array(size),blend=new Float64Array(size);
  let seed=733;
  for(let n=4,weight=.5;n<=size/2;n*=2,weight*=.54){
    const field=Float32Array.from({length:n*n},()=>((seed=Math.imul(seed,48271)>>>0)/4294967296));
    for(let i=0;i<size;i++){
      const v=i*n/size,t=v-Math.floor(v);
      cell[i]=Math.floor(v);blend[i]=t*t*(3-2*t);
    }
    for(let y=0;y<size;y++){
      const row=cell[y],fy=blend[y];
      const lo=row*n,hi=((row+1)%n)*n;
      for(let x=0;x<size;x++){
        const a=cell[x],b=(a+1)&(n-1),fx=blend[x];
        const north=field[lo+a]*(1-fx)+field[lo+b]*fx;
        const south=field[hi+a]*(1-fx)+field[hi+b]*fx;
        density[y*size+x]+=weight*(north*(1-fy)+south*fy);
      }
    }
  }
  for(let i=0;i<density.length;i++){
    cloud.data[i*4]=density[i]*242;cloud.data[i*4+3]=255;
  }
  c.putImageData(cloud,0,0);save(20);
  rect(0,0,256,256,"#53253c");
  rect(0,12,256,8,"#ffac54");rect(0,236,256,8,"#ffac54");
  print("F O U N D R Y",180,151,"#ffdf86");save(21);
  // Limestone bays, coated office glass and exposed floor edges.
  // Bake mullions, highlights and reflections into the mip chain once.
  for(let k=22;k<=24;k++){
    const office=k===23,inside=k===24;
    rect(0,0,256,256,office?"#97a4ad":inside?"#3a3740":"#bcab95");
    const span=office?2:15;
    for(let x=0;x<256;x+=64){
      rect(x,0,2,256,"#15263744");
      for(let y=0;y<256;y+=48)rect(x,y,64,2,"#2f263144");
    }
    rect(span,22,256-2*span,212,"#13232f");
    for(let i=0;i<3;i++){
      const left=span+5+i*(250-2*span)/3,w=(250-2*span)/3-4;
      const g=c.createLinearGradient(0,24,0,222);
      g.addColorStop(0,inside?"#110f1b":office?"#5485ab":"#2b4258");
      g.addColorStop(.57,inside?"#403542":office?"#beddeb":"#94abb4");
      g.addColorStop(1,inside?"#504452":"#334257");
      rect(left,28,w,196,g);
      if(!inside){
        for(let j=0;j<4;j++){
          const h=28+(j*37+i*19)%58;
          rect(left+j*w/4,224-h,w/4+1,h,"#18233b66");
          for(let row=5;row<h;row+=9)
            for(let col=2;col<w/4-2;col+=5)
              rect(left+j*w/4+col,224-h+row,2,3,
                (row+col+j)%7?"#0c244044":"#ffda8eaa");
        }
        rect(left,30,3,191,"#e2f1ff66");
        for(let j=0;j<(i===1?7:3);j++)rect(left,32+j*8,w,4,"#dfc49e77");
      }
      rect(left,82,w,6,inside?"#301e22":"#263347");
      rect(left,85,w,1,"#ded4b6");
    }
    if(inside){
      rect(28,167,85,54,"#8b6151");rect(24,162,93,8,"#bb9171");
      rect(155,54,55,164,"#211f2e");rect(57,36,79,5,"#ffe6ab");
    }else if(!office){
      for(const x of [2,238]){
        rect(x,0,17,256,"#ecd4ae");rect(x+9,0,6,256,"#76685c");
        rect(x+4,0,2,256,"#fff6df");
      }
    }
    for(const y of [2,224,244]){
      rect(0,y,256,9,inside?"#736b64":office?"#ced1ca":"#decab0");
      rect(0,y+8,256,5,"#303441");
    }
    save(k);
  }
  rect(0,0,256,256,"#e9e6de");save(25);
  rect(0,0,256,256,"#103748");
  rect(0,10,256,8,"#ecc47e");rect(0,238,256,8,"#ecc47e");
  print("A R C A D E",175,152,"#ffe6a8");save(26);
  for(const label of ["STAIRS","MARKET"]){
    rect(0,0,256,256,"#103438");
    rect(0,4,256,8,"#e7984e");rect(0,244,256,8,"#e7984e");
    print(label,196,190,"#ffdf95",173);
    for(const edge of [0,218])for(let i=0;i<3;i++)
      rect(edge+6+i*9,159-i*40,9,34+i*40,"#ffe8a9");
    save(label==="STAIRS"?27:28);
  }
  gl.generateMipmap(gl.TEXTURE_2D_ARRAY);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
}

// Immutable geometry outside the breakable storefronts.
function marketStreet(box) {
  let seed=732;
  const rand=()=>((seed=Math.imul(seed,48271)>>>0)/4294967296);
  // Low boundary rails leave the main routes into open country clear.
  for(const side of [-1,1]){
    for(const z of [-36.6,47.6])box(0,.36,z,38,.72,.4,0x887875);
    for(const [a,b] of [[-36,-26.5],[-23.5,-10.5],[-7.5,0],[8,13.5],[16.5,30.5],[33.5,47]])
      box(side*28.6,.36,(a+b)/2,.4,.72,b-a,0x887875);
  }
  for(const side of [-1,1]){
    const edge=side*7.5;
    for(let n=-9;n<13;n++){
      const z=n*4;
      if(n===0 || n===1 || n===-7 || n===11)continue;
      box(side*28,.07,z,3,.15,3.98,0x9c8c80,31);
      box(side*26.5,.14,z,.22,.27,3.98,0xe1b88f);
      if(z>=-18 && z<=38)box(side*19,.06,z,1.3,.14,3.98,0x746477,31);
      box(side*10,.06,z,5,.14,3.97,0x746477,31);
      box(edge,.15,z,.28,.29,3.96,0xa6928f,25);
    }
    for(const z of [-19,-6,9,24,37]){

      const tx=side*9.8;
      box(tx,1.9,z+2,.46,3.8,.46,0x462c3c);
      for(let j=0;j<9;j++)box(tx+rand()*2.2-1.1,3.2+rand()*2.2,z+1+rand()*2,
        1.8,1.55,1.6,[0x285562,0x186162,0x39947b,0x537e64][j%4],0,rand()*.7,rand()*.7);
    }
  }
  for(const z of [-5,10,22]){
    for(let i=-10;i<=10;i++){
      const x=i*1.18,y=8.8+x*x*.018,angle=x*.036;
      box(x,y,z,1.27,.052,.05,0x392131,0,angle);
      if(i%2===0){
        box(x,y-.22,z,.05,.48,.05,0x382336);
        box(x,y-.63,z,.41,.61,.41,i%4?0xff8248:0xffcf66);
        box(x,y-.96,z,.31,.08,.31,0x4a243a);
      }
    }
  }
}

function receivingBay(world,box) {
  const {x,y,z,halfWidth:r,height:h}=world.dock;
  const light=world.delivered?0xffc15a:0x6cffe5;
  for(const side of [-1,1]){
    const px=x+side*r;
    box(px,y,z,.69,h,.95,0x19394c);
    box(px,y,z-.52,.27,h,.13,light);
    box(px,.47,z,1.25,.94,1.45,0xff9f4d);
    for(let i=0;i<4;i++){
      const a=y-2.7+i*1.72;
      box(px+side*.48,a,z,.65,.78,.35,0x1c2a43);
      box(px+side*.48,a,z-.23,.46,.55,.13,0xffdf82);
    }
  }
  box(x,h+.88,z,2*r+1.1,1.72,1.12,0xffffff,19);
  if(world.delivered)return;
  // Moving chevrons and a striped threshold mark the actual scoring plane.
  for(let i=0;i<3;i++){
    const n=world.time*2.5+i,dist=4.54-(n%3)*.98;
    for(const side of [-1,1])for(const up of [-1,1])
      box(x+side*dist,y+up*.42,z-.61,.21,1.17,.14,light,0,-side*up*.68);
  }
  for(let i=-7;i<=7;i++)box(i*.7,.038,z,.47,.04,1.18,i%2?0x173246:light);
}

// Physics materials change between floors even when the painted facade
// does not. Merge runs by the texture actually submitted to the GPU.
function roomFinish(b,daylight){
  if(b.hits>=2731)return 24;
  if(b.material.name==="stone")return 22;
  const g=b.building;
  return b.j && daylight?(!g.side || g.z>20?23:g.side<0?22:b.skin):b.skin;
}
function drawStreetPeople(world,box){
  const pop=world.population,p=world.player;
  if(!pop)return;
  const tier=Math.max(0,Math.min(2,world.renderTier??2));
  const detail=pop.settings.detail,range=Math.min([24,39,57][detail],[26,43,57][tier]);
  const limit=[96,176,256][tier],detailLimit=[8,24,48][tier];
  let detailed=0,drawn=0;
  for(const a of pop.visible){
    const dx=a.x-p.x,dz=a.z-p.z,d2=dx*dx+dz*dz;
    if(d2>range*range)continue;
    if(drawn++>=limit)break;
    const high=detailed<detailLimit&&(a.rig?d2<24*24:detail>0&&d2<(detail===2?32*32:19*19));
    if(high)++detailed;
    // Avoid constructing thirteen animated joint objects for distant
    // standing actors. Their silhouette still walks with its own phase.
    if(!high&&!a.rig&&a.state==="walk"){
      const step=Math.sin(a.phase)*.16,c=Math.cos(a.yaw),s=Math.sin(a.yaw);
      box(a.x,a.y+1.14,a.z,.38,.55,.28,a.color);
      box(a.x,a.y+1.64,a.z,.245,.28,.245,a.skin);
      for(const side of [-1,1])box(a.x+side*(.115*c+step*s),a.y+.49,a.z+side*(-.115*s+step*c),.17,.94,.18,0x343d4b);
      continue;
    }
    const j=pop.joints(a);
    const limb=(i,k,w,color)=>{
      const b=j[i],c=j[k],x=c.x-b.x,y=c.y-b.y,z=c.z-b.z,len=Math.hypot(x,y,z);
      if(len<.001)return;
      box((b.x+c.x)*.5,(b.y+c.y)*.5,(b.z+c.z)*.5,w,len+w*.35,w,color,0,-Math.asin(Math.max(-1,Math.min(1,x/len))),Math.atan2(z,y));
    };
    // A single silhouette and two legs at distance; actual joints near
    // the camera, with headgear and shoes at the highest visual setting.
    limb(0,1,.38,a.color);limb(1,2,.17,a.skin);
    box(j[2].x,j[2].y,j[2].z,.245,.28,.245,a.skin);
    if(high){
      for(const [i,k] of [[1,3],[3,4],[4,5],[1,6],[6,7],[7,8]])limb(i,k,i===4||i===7?.11:.15,i===4||i===7?a.skin:a.color);
      for(const [i,k] of [[0,9],[9,10],[0,11],[11,12]])limb(i,k,.17,0x343d4b);
      if(detail===2&&!a.rig)for(const i of [10,12])box(j[i].x,j[i].y-.04,j[i].z,.19,.13,.27,0x292630);
    }else{limb(0,10,.17,0x343d4b);limb(0,12,.17,0x343d4b);}
    if(!a.rig){
      const top=a.enemy?0x392e36:0x534235;
      box(j[2].x,j[2].y+.13,j[2].z,.275,a.enemy?.1:.07,.26,top);
    }
  }
}
// Only intact sections are subdivided into four treads. The same quarter
// flight becomes a loose chunk when the surrounding frame fails.
function stairDetail(box,m,s,side,detailed){
  const step=s.run/16,dir=s.axis,w=s.width;
  const part=(u,v,l,width,height,depth,color,slope=0)=>{
    const f=dir*l;
    box(m.x+(side?f:u),m.y+v,m.z+(side?u:f),side?depth:width,height,side?width:depth,
        color,height>.12?25:30,side?dir*slope:0,side?0:-dir*slope);
  };
  const angle=Math.atan2(3,s.run),span=Math.hypot(3,s.run)/4;
  if(!detailed){
    part(0,-.095,0,w,.2,span,0xa09f99,angle);
    return;
  }
  for(let n=0;n<4;n++){
    const y=(n-1)*.1875,l=(n-1.5)*step;
    part(0,y-.157,l,w,.31,step+.002,0x686b72);
    part(0,y-.021,l-.008,w+.012,.042,step+.024,n===3?0xffbb56:0xd9cdb2);
  }
  for(const edge of [-1,1]){
    const u=edge*(w/2-.055);
    part(u,.49,0,.052,.94,.052,0x253743);
    part(u,.96,0,.079,.076,span+.003,0xe7a553,angle);
    part(u,.08,0,.10,.16,span+.01,0x23444b,angle);
  }
}
function lobbyDetail(box,m,g){
  const side=g.side;
  const part=(u,y,f,w,h,d,color,skin=0)=>{
    const l=f*g.front;
    box(m.x+(side?-side*l:u),y,m.z+(side?u:l),side?d:w,h,side?w:d,color,skin);
  };
  // Deep enamel surround and a warm transom stay attached to the lintel.
  for(const edge of [-1,1]){
    part(edge*.89,1.07,.13,.125,2.14,.21,0x16434a);
    part(edge*.89,1.12,.24,.042,1.89,.025,0xffce87);
  }
  part(0,2.405,.18,2.47,.48,.28,0xffffff,g.rows.length>1?27:28);
  part(0,2.135,.40,2.63,.07,.86,0x163438);
  part(0,2.092,.41,1.63,.02,.11,0xffd092);
  part(0,.204,-.13,1.66,.035,.64,0xcb873c);
}
function indoorDetail(box,m,g,b){
  const side=g.side;
  const part=(u,y,f,w,h,d,color,skin=0)=>{
    const l=f*g.front;
    box(m.x+(side?-side*l:u),m.y+y,m.z+(side?u:l),side?d:w,h,side?w:d,color,skin);
  };
  if(m.role==="shelf"){
    for(let i=-1;i<=1;i++){
      const y=i*.43;
      part(0,y-.18,.12,1.69,.056,.37,0xd1ac79);
      for(let k=-2;k<=2;k++)
        part(k*.30,y,.24,.25,.29,.12,[0xf5bc6a,0xbe4e39,0x59afa3,0xdab489][(k+i+b.j+4)%4]);
    }
  }else if(m.role==="sofa"){
    part(0,.04,.44,1.43,.23,.49,0x58a5a1);
    for(const k of [-1,1])part(k*.74,.1,.32,.16,.51,.72,0x295762);
  }else if(m.role==="desk"&&m.h<.2){
    part(0,.22,0,.09,.35,.085,0x272732);
    part(0,.42,0,.62,.39,.08,0x292a36);
    part(0,.42,.05,.56,.32,.02,0x5ec3be);
  }else if(m.role==="pallet"){
    for(const k of [-1,1])part(k*.55,0,0,.085,1.31,1.48,0x394651);
  }
}
function marketObjects(world,box) {
  drawStreetPeople(world,box);
  for(let i=0;i<world.lamps.length;i++){
    const side=i<5?-1:1,x=side*7.9,z=world.lampZ[i%5];
    const angle=side*world.lamps[i],s=Math.sin(angle),c=Math.cos(angle);
    const pole=(u,v,w,h,d,color)=>box(x+u*c-v*s,.19+u*s+v*c,z,w,h,d,color,0,angle);
    pole(0,2.86,.16,5.72,.16,0x24293d);
    pole(-side*.74,5.7,1.63,.15,.16,0x283041);
    pole(-side*1.45,5.57,.83,.23,.54,angle?0x535566:0xffdf90);
    pole(side*.52,4.11,.89,1.51,.09,side>0?0xc44431:0x16746c);
    pole(side*.52,4.22,.91,.37,.1,0xffe0ab);
  }
  if(world.express)receivingBay(world,box);
  // Preserve the main rigid-body collision bounds but draw fractured
  // masonry as slabs and smaller cores. Secondary fragments are actual
  // ballistic pieces, not billboard sparks, with a bounded draw budget.
  const px=world.player.x,pz=world.player.z;
  let rubbleDraw=0;
  for(const p of world.rubble){
    const dx=p.x-px,dz=p.z-pz;
    if(dx*dx+dz*dz>48*48 || rubbleDraw>=220)continue;
    box(p.x,p.y,p.z,p.w,p.h,p.d,p.color,p.skin,p.roll,p.pitch,1,p);rubbleDraw++;
  }
  for(const b of world.bodies){
    const {x,y,z,w,h,d,color,roll,pitch}=b;
    const dx=x-px,dz=z-pz,range2=dx*dx+dz*dz;
    if(range2>220*220&&!b.building)continue;
    if(b.building){
      const g=b.building,near=range2<30*30,mid=range2<75*75;
      const wall=g.plan.kind==="office"||g.plan.kind==="industrial"?25:29;
      const cr=b.roll?Math.cos(b.roll):1,sr=b.roll?Math.sin(b.roll):0;
      const cp=b.pitch?Math.cos(b.pitch):1,sp=b.pitch?Math.sin(b.pitch):0;
      for(const m of b.viewMembers||b.members){
        if(m.state==="spent"||m.state==="split")continue;
        if(m.state==="fixed"){
          if(range2>220*220 || !m.fixture&&(m.detail===2&&!near || m.detail===1&&!mid))continue;
          if(b.state!=="fixed" && b.state!=="falling" && m.role!=="foundation")continue;
          if(m.hiddenBy?.every(part=>part.state==="fixed")&&g!==world.interior)continue;
          const v=sr*m.dx+cr*m.dy;
          const xx=b.state==="loose"||b.state==="rest"?m.x:b.x+cr*m.dx-sr*m.dy;
          const yy=b.state==="loose"||b.state==="rest"?m.y:b.y+v*cp-m.dz*sp;
          const zz=b.state==="loose"||b.state==="rest"?m.z:b.z+v*sp+m.dz*cp;
          if(m.layerParts&&!m.expanded){
            // Merge each intact face, retaining the actual cavity and two
            // distinct finishes. Hidden studs add no static draw instances.
            const end=m.w<m.d;
            for(const piece of [m.layerParts[0],m.layerParts[2]]){
              const n=end?piece.dx-m.dx:piece.dz-m.dz;
              box(xx+(end?cr*n:0),yy+(end?sr*cp:-sp)*n,zz+(end?sr*sp:cp)*n,
                end?piece.w:m.w,m.h,end?m.d:piece.d,piece.color,piece.material==="steel"?30:0,
                b.roll,b.pitch,1,m,end?n:0,0,end?0:n);
            }
            continue;
          }
          if(m.fixture){
            const roof=m.fixture.mount==="roof",fx=xx-px,fz=zz-pz,fy=yy-world.player.y;
            // Roof silhouettes retain the old middle-distance visibility.
            // Room components only draw near the relevant occupied floors.
            if(roof?fx*fx+fz*fz>75*75:fx*fx+fz*fz>30*30 || Math.abs(fy)>6)continue;
          }
          // Sunlight and interior darkness give the windows architectural
          // depth; glazing is a thin panel, never a solid room-sized cube.
          const tone=m.damage>.4?(m.color&0xfefefe)>>1:m.color;
          if(b.state==="fixed"&&m.role==="stair"){
            if(!near)continue;
            stairDetail(box,m,g.stairs,g.side,Math.abs(yy-world.player.y)<5&&range2<15*15);
            continue;
          }
          if(b.state==="fixed"&&m.role==="lintel"&&mid)lobbyDetail(box,m,g);
          const close=range2<13*13&&Math.abs(yy-world.player.y)<4;
          if(b.state==="fixed"&&m.detail===2&&!m.fixture&&close)indoorDetail(box,m,g,b);
          if(b.state==="fixed"&&m.role==="floor"&&close){
            // Nosing on the landings and a short guard above the open well.
            if(b.flight&&(g.side?m.d:m.w)<1){
              const edge=Math.sign(g.side?m.dz:m.dx)*(g.stairs.width*.5+.04);
              const rx=x+(g.side?0:edge),rz=z+(g.side?edge:0),len=g.stairs.run;
              box(rx,yy+1.03,rz,g.side?len:.064,.065,g.side?.064:len,0xd69e4a);
              for(const k of [-1,0,1])box(rx+(g.side?k*(len*.5-.04):0),yy+.57,rz+(g.side?0:k*(len*.5-.04)),.052,.91,.052,0x273747);
            }else if(!b.flight&&m.dy>0){
              box(xx,yy-.18,zz,g.side?.3:1.26,.065,g.side?1.26:.3,0xffe7b1);
            }
          }
          // Nearby windows reveal the working interior and the street beyond.
          // Distant buildings use opaque glass without another draw pass.
          const glazed=m.role==="glass"&&b.state==="fixed";
          const clear=glazed&&(g===world.interior||range2<17*17&&Math.abs(yy-world.player.y)<6);
          const slab=m.role==="floor"||m.role==="foundation";
          const finish=slab?0xbdbab0:m.role==="column"?g.plan.trim:tone;
          const surface=slab?31:m.material==="steel"?30:m.material==="masonry"?wall:m.skin;
          box(xx,yy,zz,m.w,m.h,m.d,glazed&&!clear?0xffffff:finish,
              clear?-3:glazed?(g.plan.kind==="office"?23:22):surface,b.roll,b.pitch,
              1,m);
        }else if((m.x-px)**2+(m.z-pz)**2<96*96){
          // Keep the finish and its original phase while the piece moves.
          const slab=m.role==="floor"||m.role==="foundation";
          const finish=slab?31:m.material==="steel"?30:m.material==="masonry"?wall:m.skin;
          const tint=slab?0xbdbab0:m.role==="column"?g.plan.trim:m.color;
          const alpha=m.state==="rest"||m.prevX===undefined||world.renderAlpha===undefined?1:
            Math.max(0,Math.min(1,((world.time-m.poseAt)+world.renderAlpha/60)/(m.poseDt||1/60)));
          const mix=(old,current)=>old===undefined?current:old+(current-old)*alpha;
          box(mix(m.prevX,m.x),mix(m.prevY,m.y),mix(m.prevZ,m.z),m.w,m.h,m.d,tint,finish,
            mix(m.prevRoll,m.roll),mix(m.prevPitch,m.pitch),1,m);
        }
      }
      // Roof plant and chimneys are finite fixtures in the same member list.
      continue;
    }
    // Every fitting on the vehicle or swinging bell shares one rotation.
    const cs=roll?Math.cos(roll):1,sn=roll?Math.sin(roll):0;
    const cy=pitch?Math.cos(pitch):1,sy=pitch?Math.sin(pitch):0;
    const part=(u,v,l,a,e,f,t,skin=0)=>{
      const vy=sn*u+cs*v;
      box(x+cs*u-sn*v,y+vy*cy-l*sy,z+vy*sy+l*cy,a,e,f,t,skin,roll,pitch,1,b,u,v,l);
    };
    if(b.kind==="slab"){
      // Steel base stays planted. The illuminated bands rotate with
      // the face, changing to white after the contact has propagated.
      box(x,.42,b.offset,3.78,.84,1.2,0x213143);
      part(0,0,0,w,h,d,color);
      for(const sign of [-1,1]){
        part(0,sign*3.31,0,w+.05,.26,1.02,0x213143);
        part(sign*1.51,0,0,.13,h+.02,1.01,0x513b43);
        part(0,sign*1.65,0,.64,.64,1.04,0x263349);
        part(0,sign*1.65,0,.33,.33,1.07,0xfff2bd);
      }
      part(0,0,0,w+.05,.55,1.06,b.hits?0xffffff:0xffecae);
    }else if(b.kind==="bell"){
      const rim=world.rung&(b===world.bells[0]?1:2)?0xfffed2:0x563544;
      const tier=(height,width,thickness,tint)=>part(0,height,0,width,thickness,width,tint);
      // The hanger rotates about a fixed six-metre suspension point.
      box(x,10.8,b.offset,5.4,.55,.62,0x673749);
      for(const side of [-1,1]){
        box(x+side*2.35,5.4,b.offset,.35,10.8,.4,0x433346);
        box(x+side*2.35,.42,b.offset,.82,.84,1.2,0xd8553a);
      }
      tier(3.86,.17,4.28,0x543445);
      tier(1.63,.72,.55,rim);
      tier(1.16,1.54,.55,color);
      tier(.56,2.05,.83,color);
      tier(.14,2.16,.14,0xfff3ab);
      tier(-.35,2.37,.87,color);
      tier(-.86,2.67,.28,rim);
      tier(-1.14,3.1,.36,color);
      tier(-1.49,.76,.62,rim);
    }else if(b.kind==="weight"){
      if(b.state==="fixed"){
        box(0,7.1,-3,.14,4,.14,0x493145);
        box(0,9.1,-3,24,.4,.55,0x793748);
      }
      part(0,0,0,w,h,d,color);
      for(const side of [-1,1]){
        part(0,side*.68,0,2.17,.21,2.17,0xffca5a);
        part(side*.65,0,0,.14,2.14,2.14,0x67273c);
      }
    }else if(b.kind==="van"){
      part(0,-.11,0,w,.81,d,color);
      const wreck=b.state!=="fixed",front=b.direction||-1;
      // The reversible cabs have a lamp bank and a screen at each end.
      const headlight=wreck?0x524f4c:0xffedba,tail=wreck?0x4d2a30:b.brake?0xff3919:0x972431;
      part(0,wreck?.28:.42,.15,w*.89,wreck?.32:.64,d*.65,wreck?0x182132:0x354963);
      part(0,wreck?.45:.76,.15,w*.89,.12,d*.62,color);
      part(0,wreck?.29:.43,-1.21,1.82,wreck?.24:.51,.085,wreck?0x1d2933:0x708da2);
      if(!wreck && b.direction)part(0,.43,1.51,1.82,.51,.085,0x708da2);
      if(!wreck && color===0xff9643)part(0,.91,0,.83,.21,.38,0xffde81);
      if(wreck)part(.11,.32,-1.7,1.73,.13,.87,0x403541);
      for(const j of [-1,1]){
        part(j*.94,wreck?.28:.44,.14,.08,wreck?.32:.64,.18,color);
        part(j*.73,-.03,front*2.07,.48,.23,.12,headlight);
        part(j*.73,.01,-front*2.07,.47,.22,.12,tail);
        if(!wreck && color===0xff9643)part(j*1.08,.08,0,.03,.16,3.95,0x232634);
        for(const k of [-1,1]){
          part(j*.96,-.44,k*1.24,.34,.69,.68,0x171b2c);
          part(j*1.15,-.44,k*1.24,.05,.36,.36,0x84909c);
        }
      }
      part(0,-.33,front*2.11,2.1,.14,.13,0xdab79f,30);
      part(0,-.03,front*2.07,.87,.28,.12,0x151e2b);
      part(0,-.31,front*2.19,.48,.16,.05,0xf8d68a);
    }else if(b.kind==="rail-span"){
      part(0,0,0,w,h,d,color,6);
      part(0,.45,0,w,.14,3.6,0x29283c);
      for(const j of [-1,1]){
        part(0,.59,j*.93,w,.14,.15,0xe0aa80,30);
        part(0,1.08,j*1.87,w,.1,.09,0xce935a,30);
        part(0,.77,j*1.87,.09,.64,.09,0xd98457,30);
        part(0,-.35,j*1.85,w,.12,.15,0xe47548,30);
      }
    }else if(b.kind==="parked-tram"){
      part(0,0,0,w,h,d,color,4);
      part(0,1.39,0,w+.16,.2,3,0x312f46);
      for(const j of [-1,1])part(j*3.6,-1.31,0,1.6,.57,2.7,0x191f32);
    }else if(b.rail){
      const marked=world.rush?!!b.mark:b===world.tram;
      const lamp=marked?(world.rush?0xffdd78:0x7bffda):0xffb75d;
      part(0,.12,0,w,2.43,d,0xffffff,marked?(world.rush?4:16):b.color===0xb54639?17:18);
      part(0,1.38,0,w+.12,.16,d+.11,0x35455b);
      part(0,-1.14,0,w+.15,.24,d+.12,0x1b2037);
      for(const j of [-1,1]){
        part(j*4.5,.14,0,.16,2.55,d+.09,0x34465a);
        part(j*3.24,-1.33,0,2.12,.49,2.8,0x191d33);
        part(j*4.21,1.57,0,.41,.27,1.12,lamp);
        if(marked){
          part(j*4.36,.15,0,.15,2.5,d+.13,lamp);
          part(0,1.27,j*1.55,8.8,.12,.08,lamp);
          part(0,-1.01,j*1.55,8.8,.12,.08,lamp);
        }
      }
    }else if(b.kind==="tram"){
      part(0,0,0,w,2.72,d,0xffffff,4);
      part(0,1.39,0,w+.14,.18,d+.18,0x713747);
      part(0,1.59,0,3.8,.3,2.25,0x57576b);
      for(const j of [-1,1]){
        part(j*3.4,-1.24,0,1.95,.65,2.74,0x292538);
        part(j*4.4,-.56,-1.51,.32,.25,.06,0xfff8a3);
      }
    }else{
      part(0,0,0,w,h,d,color,b.skin);
      if(b.kind==="pier"){
        part(0,2.21,0,2.13,.81,3.74,0xfc9053,30);
        part(0,-2.1,0,1.64,1.09,3.73,0x5b4858);
        part(0,0,-1.73,.48,3.35,.1,0xffb84b);
      }
      if(b.kind==="deck")part(0,.02,-1.98,4.7,.62,.08,0xffffff,13);
    }
    if(b.y<3.8 && !b.building)box(x,.032,z,w*1.07,.02,d*1.04,0x201f34);
  }
}

const cuffColors={Beans:0x84ad39,Towel:0x64fff0,Splat:0x91e448,Turbo:0xff612d,
  Quake:0xc161b2,Breaker:0x648cdf,Burp:0xffad38,"Air valve":0x38c6fa};
// The first-person torso is visible only when looking down.
function mandexTorso(world,box,reduced,aspect){
  const skin=0xec9665,shadow=0xa94c44;
  const scale=Math.min(1,aspect*.86);
  const offset=reduced?0:game.gh_sling_pose(3)*.007;
  if(world.player.pitch<-.18){
    const y=-.391-(world.player.pitch+.18)*.155+(reduced?0:game.gh_sling_pose(1)*.021);
    const size=.063*scale;
    for(let j=-3;j<=3;j++)box(offset+j*size*.9,y-j*j*.005,.38,size,.2,.05,skin);
    box(offset,y+.043,.35,.017,.009,.008,shadow);
    box(offset,y-.018,.35,.31*scale,.03,.01,0xf43651);
  }
}

// The feast engine's copper serving fork. Draw in camera space, with
// the prongs opening under tension and the enamel gauge lighting up.
function salvageFork(world,box,reduced,aspect) {
  const grip=world.held || world.winching, light=grip?0x67fff1:0xffbf49;
  const kick=reduced?0:world.flash*.046;
  const lean=.73,cs=Math.cos(lean),sn=Math.sin(lean);
  const x=.218*Math.min(aspect,1.9),y=-.251-kick;
  const size=Math.min(.77,aspect*.88);
  function part(u,v,z,w,h,d,color,angle=0,skin=0) {
    box(x+(u*cs-v*sn)*size,y+(u*sn+v*cs)*size,.48+z*size,w*size,h*size,d*size,
        color,skin,lean+angle);
  }
  const ink=0x1c2339,copper=0xad5436,edge=0xffb45c,shadow=0x533141;
  part(0,0,-.122,.118,.145,.30,ink);
  for(let i=0;i<5;i++)part(0,0,-.06-i*.034,.144,.156,.017,i===0?edge:shadow);
  part(0,0,.011,.289,.158,.15,ink);
  part(0,0,.023,.286,.169,.109,copper);
  part(0,0,.071,.30,.182,.022,edge);
  part(0,0,-.034,.296,.172,.021,shadow);
  for(const s of [-1,0,1]){
    const u=s*(grip?.127:.106);
    part(u,.015,.177,.051,.092,.215,ink);
    part(u,.031,.179,.041,.075,.205,copper);
    part(u,.074,.20,.043,.012,.211,edge);
    part(u,.038,.256,.048,.093,.025,light);
    part(u,.043,.327,.033,.079,.126,edge);
    part(u,.058,.40,.022,.048,.035,light);
    part(u,.095,.012,.046,.01,.072,ink);
    part(u,.101,.011,.024,.007,.052,light);
  }
  for(const s of [-1,1]){
    part(.118*s,0,-.054,.026,.122,.033,edge);
    for(const k of [-1,1])part(.117*s,.044*k,-.077,.019,.019,.02,ink,.785);
  }
  for(let i=0;i<12;i++){
    const a=i*Math.PI/6;
    part(Math.cos(a)*.073,Math.sin(a)*.073,-.075,.022,.041,.05,
      i%3===0?light:copper,a);
  }
  part(0,0,-.081,.112,.112,.051,ink);
  part(0,0,-.113,.069,.069,.02,light,.785);
  part(0,0,-.125,.043,.043,.01,ink,.785);
  part(0,0,-.132,.022,.022,.012,light,.785);
}
