([style,w,h,k]) => {
  const check=(v,m)=>{if(!v)throw Error(m)};
  const pixels=()=>ctx.getImageData(0,0,cv.width,cv.height).data;
  const equal=(a,b)=>a.length===b.length&&a.every((v,k)=>v===b[k]);
  const background=()=>{ctx.setTransform(1,0,0,1,0,0);ctx.fillStyle='#778cba';ctx.fillRect(0,0,cv.width,cv.height)};
  // Reference painters use fresh masks and the original logical-resolution
  // gradient. In particular, transparent edge pixels are composited on colour.
  const logicalVignette=()=>{
    const c=mkCanvas(W,H),x=c.getContext('2d');
    let g=x.createRadialGradient(W*.5,H*.46,H*.35,W*.5,H*.5,H*.98);
    g.addColorStop(0,'rgba(20,30,70,0)');g.addColorStop(1,'rgba(15,20,55,.42)');x.fillStyle=g;x.fillRect(0,0,W,H);
    g=x.createLinearGradient(W,0,0,H*.9);g.addColorStop(0,'rgba(255,214,150,.34)');g.addColorStop(.5,'rgba(255,214,150,0)');
    x.globalCompositeOperation='soft-light';x.fillStyle=g;x.fillRect(0,0,W,H);
    g=x.createLinearGradient(0,H*.55,0,H);g.addColorStop(0,'rgba(60,70,140,0)');g.addColorStop(1,'rgba(60,70,140,.35)');x.fillStyle=g;x.fillRect(0,0,W,H);return c;
  };
  const sample=(fn,count)=>{const start=performance.now();for(let i=0;i<count;i++)fn();ctx.getImageData(0,0,1,1);return performance.now()-start};
  let costs=[];
  CEL_ACTIVE=style==='golden-cels';
  {
    const mask=(size,reset,hl)=>{
      if(reset)SBA=SBB=null;
      background();ctx.translate(120,105);ctx.rotate(.43);
      const parts=[pEll(1,2,size,size*.53),pEll(7,5,size*.27,size)];
      blobShade(parts,ctx.getTransform(),1,{hl});return ctx.getImageData(0,0,240,210).data;
    };
    if(k===1)for(const hl of [1,0,1]){
      const expected=[64,3,37,64].map(n=>mask(n,true,hl));
      for(const [i,n] of [64,3,37,64].entries())check(equal(expected[i],mask(n,false,hl)),'large/small mask '+style+' '+n);
    }
    {
      W=w;H=h;cv.width=Math.round(w*k);cv.height=Math.round(h*k);
      const logical=logicalVignette();
      const legacy=()=>{ctx.save();ctx.setTransform(cv.width/W,0,0,cv.height/H,0,0);ctx.drawImage(logical,0,0);ctx.restore()};
      background();legacy();const ref=pixels();background();grade();
      check(equal(ref,pixels()),'exact vignette pixels at '+w+'x'+h+' '+k);
      check(_vig.width===cv.width&&_vig.height===cv.height,'vignette retained at backing resolution '+k);
      if(k<1){
        sample(legacy,30);sample(grade,30);
        const a=[],b=[];
        for(let i=0;i<5;i++){if(i&1){b.push(sample(grade,100));a.push(sample(legacy,100))}
          else{a.push(sample(legacy,100));b.push(sample(grade,100))}}
        costs.push([style,k,a.sort((x,y)=>x-y)[2],b.sort((x,y)=>x-y)[2]]);
      }
    }
  }
  return costs;
}
