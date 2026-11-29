() => {
  const errors=[];
  const check=(v,msg)=>{if(!v)throw Error(msg)};
  const near=(a,b,msg)=>check(Math.abs(a-b)<1e-5,msg+' '+a+' vs '+b);
  const run=(name,f)=>{try{load(1);f()}catch(e){errors.push(name+' — '+e.message)}};
  run('120 Hz render with one fixed update',()=>{
    CAM.on=false;shake=0;const t=targets[0],c={x:80,y:80,rot:Math.PI-.1},cell={m:1,h:80,lx:0,ly:0,wx:90,wy:100},
      ch={x:90,y:100,ang:Math.PI-.1,rad:8,cells:[cell]};
    chunks=[ch];cases=[c];man.mode='fly';man.x=100;man.y=120;
    const old={update,draw,renderMan,drawLandlord,drawCases},translate=ctx.translate,rotate=ctx.rotate;
    let observed={},which='',ticks=0,tx=t.x;
    try{
      update=()=>{ticks++;man.x+=12;t.x+=4;c.x+=8;ch.x+=10;cell.wx=ch.x;c.rot=ch.ang=-Math.PI+.1};
      renderMan=()=>{observed.hero=man.x+ctx.getTransform().e};
      drawLandlord=a=>{if(a===t)observed.target=t.x+ctx.getTransform().e-targetOffset(t)[0]};
      drawCases=(...args)=>{which='case';old.drawCases(...args);which=''};
      ctx.translate=function(x,y){if(which==='case')observed.caseX=x;if(y===100)observed.rubbleX=x;return translate.call(this,x,y)};
      ctx.rotate=function(a){if(which==='case')observed.angle=a;return rotate.call(this,a)};
      last=0;webSimCarry=0;
      draw=()=>{};loop(1000/60);loop(1500/60);layoutTick();
      ctx.save();cv.width=W;cv.height=H;CAM.on=false;old.draw();ctx.restore();
      near(ticks,1,'simulation count');near(observed.hero,106,'hero between ticks');near(man.x,112,'unaltered hero x');
      near(observed.target,tx+2,'landlord between ticks');near(observed.caseX,84,'case between ticks');
      near(Math.cos(observed.angle),-1,'short case rotation');near(observed.rubbleX,95,'rubble between ticks');
      man.mode='walk';old.draw();near(observed.hero,112,'mode change snaps');man.mode='fly';man.x+=200;old.draw();near(observed.hero,312,'teleport snaps');
      man.mode='walk';man.pT=0;loop(2000/60);loop(2500/60);man.pT=.2;old.draw();near(observed.hero,man.x,'punch snaps');man.pT=0;old.draw();near(observed.hero,man.x-6,'walk between ticks');
      retry();old.draw();near(observed.hero,man.x,'fresh man has no prior pose');
    }finally{({update,draw,renderMan,drawLandlord,drawCases}=old);ctx.translate=translate;ctx.rotate=rotate}
  });
  run('particle occupancy resets on retry and new level',()=>{
    const cap=webFxCap;
    try{
      webFxCap=220;
      for(const restart of [()=>retry(),()=>load(2)]){
        for(let i=0;i<220;i++)P({k:1,l:2,x:20,y:20,vx:0,vy:0});
        admitParticle({k:3,l:.7},true);ring(20,20,30);
        check(parts.length===220&&fxAdmissionCount()===221,'over-budget original occupancy');
        restart();
        check(parts.length===0&&fxAdmissionCount()===0,'level reset leaked old lifetimes');
      }
    }finally{webFxCap=cap}
  });
  run('affine projection matches real painter and survives mirror and dive',()=>{
    const captured={},paint=(key)=>()=>{captured[key]=ctx.getTransform()};
    const front=drawFront,side=drawSide,ball=drawBall;
    try{
      drawFront=paint('paint');drawBall=paint('paint');drawSide=paint('paint');
      ctx.setTransform(1,0,0,1,0,0);Object.assign(man,{x:140,y:100,ang:.5,spin:.8,t:.16,burpT:.4,diveAge:.05});
      for(const mode of ['stuck','fly'])for(const face of [-1,1])for(const dive of [false,true])for(const st of [0,1]){
        Object.assign(man,{mode,face,dive});Object.assign(man.jg,{sq:2,sa:-.7,fl:4,st});man.rearT=0;
        ragStep(man,1/120);renderMan();
        const m=captured.paint,x=ragXf(man);check(x,'live transform for profile');
        const p=rW(x,man,14,-9),display=m.transformPoint({x:14,y:-9});
        near(p[0],display.x,'painted x');near(p[1],display.y,'painted y');
        const local=rL(x,man,...p);near(local[0],14,'local x');near(local[1],-9,'local y');
        const opts={};ragOpts(opts,man);
        if(mode==='fly')check(opts.legs.flat().every(Number.isFinite),'finite dive chains');
      }
    }finally{drawFront=front;drawSide=side;drawBall=ball}
  });
  run('fill, release, bounded motion and pre-fill support',()=>{
    const side=drawSeatSide,front=drawFront;
    let seat,volume;
    try{
      drawSeatSide=(f,t,m)=>{seat=[f,ctx.getTransform().e,ctx.getTransform().f];side(f,t,m)};
      drawFront=(p,k,t,o)=>{volume=INF;front(p,k,t,o)};
      equipShotTool('valve');man.seated=man.vlv=true;man.x=VX;man.y=VY;
      ctx.setTransform(1,0,0,1,0,0);renderMan();const pre=seat.slice();near(pre[0],0,'pre-fill seat');
      for(let n=0;n<120;n++)update(1/120);
      renderMan();check(seat[0]>0&&man.infPump>.5,'readable pump builds');
      near(seat[1],pre[1],'fixed seat x');near(seat[2],pre[2],'fixed seat y');
      man.seated=man.vlv=false;const full=man.inf;man.inf=0;man.expressionReady=.8;
      update(1/120);renderMan();check(volume>0&&volume<full*1.3&&man.inf===0,'release eases independently');
      for(let n=0;n<180;n++)update(1/120);
      check(man.infPump<.001&&man.infVisual<.001,'release settles');
      man.inf=1e9;for(let n=0;n<120;n++)updateToolActing(man,1/120);renderMan();
      check(volume<=1.85&&volume>1.5&&man.inf===1e9,'unlimited physics bounded visually');
    }finally{drawSeatSide=side;drawFront=front}
  });
  run('credits use elapsed clips; knockback yields to a punch',()=>{
    const actor=drawResultActor,spin=drawSpin;let clips=[],poses=[];
    try{
      drawResultActor=(w,t,v)=>clips.push([w,t,v]);resultStart=time-24.2;state='ending';drawEnding();
      check(clips.length&&clips[0][2]%3===2,'rotating credits');near(clips[0][1],24.2,'credits clock');
      drawSpin=(a,p)=>poses.push(p.hr);Object.assign(man,{mode:'walk',gr:true,face:1,hurtCd:.8,pT:0});
      drawWalkMan(man);man.pT=.18;drawWalkMan(man);check(poses[0]<-1&&poses[1]===0,'recovering guard');
    }finally{drawResultActor=actor;drawSpin=spin}
  });
  run('dive limbs carry through entry, tuck and reset on tube exit',()=>{
    Object.assign(man,{mode:'fly',face:1,x:150,y:150,ang:0,spin:0,dive:false,rearT:0});
    const ell=pEll;let wrists=[];
    try{
      pEll=(x,y,rx,ry,...args)=>{if(rx===5.8&&ry===5.4)wrists.push(x);return ell(x,y,rx,ry,...args)};
      ragStep(man,1/60);const start=man.rg;renderMan();
      man.dive=true;man.diveAge=0;ragStep(man,1/120);renderMan();
      near(wrists[0],wrists[1],'first dive frame uses original reach');
      check(man.rg===start,'preserve live legs through entry');
      man.diveAge=.2;ragStep(man,1/60);renderMan();check(wrists[2]<wrists[1]-10,'near fist retracts on dive');
      man.x+=240;ragStep(man,1/60);check(man.rg!==start,'tube discontinuity resets chains');
    }finally{pEll=ell}
  });
  run('full live silhouette remains above feet; both styles grip the soda',()=>{
    const egg=pEgg,skin=skPts,spin=drawSpin,edges=[];
    try{
      Object.assign(man,{inf:1e9,bel:0,expressionReady:1});updateToolActing(man,1/60);
      pEgg=(x,y,rx,ry,...args)=>{edges.push(y+ry*1.05);return egg(x,y,rx,ry,...args)};
      skPts=(x,y,rx,ry,...args)=>{edges.push(y+ry);return skin(x,y,rx,ry,...args)};
      renderMan();check(edges.length&&Math.max(...edges)<55,'inflated silhouette covers the feet');
      const props=[];drawSpin=(th,o)=>{if(o.bottle)props.push([o.bottle.color,o.pressure])};
      for(const style of [true,false]){
        CEL_ACTIVE=style;
        for(const [ph,t] of [[2,CT_BK+.2],[4,CT_TB+.2]]){
          man.chug={ph,t,th:0,keep:0};renderMan()
        }
      }
      check(props.length===4&&props.every(([c,f],i)=>c===i%2&&f>1),'both bottle props stay on the animated hand');
    }finally{pEgg=egg;skPts=skin;drawSpin=spin}
  });
  run('soda cheek reaction changes local face pixels and retains bottle anchors',()=>{
    const bottle=bottleDraw,spin=drawSpin,anchor=[],baseStyle=CEL_ACTIVE,noTowel=NOTOWEL;
    Object.assign(man,{x:170,y:150,jg:null,inf:.12,bel:.2,chug:{ph:4,t:CT_TB+.28,th:0,keep:0}});
    const paint=(blush,omit=false)=>{
      anchor.length=0;man.expressionBlush=blush;
      ctx.setTransform(1,0,0,1,0,0);ctx.clearRect(0,0,cv.width,cv.height);ctx.scale(2,2);
      drawSpin=(th,p)=>{if(omit){p={...p};delete p.expressionBlush}spin(th,p)};
      renderMan();return {pixels:ctx.getImageData(255,220,180,150).data,anchor:anchor.slice()};
    };
    try{
      NOTOWEL=true;
      bottleDraw=(...args)=>{const a=ctx.getTransform();anchor.push(a.a,a.b,a.c,a.d,a.e,a.f);bottle(...args)};
      for(const style of [false,true]){
        CEL_ACTIVE=style;
        const reference=paint(0,true),neutral=paint(0),active=paint(.85);
        const diff=active.pixels.reduce((n,v,k)=>n+(v!==neutral.pixels[k]),0);
        check(neutral.pixels.every((v,k)=>v===reference.pixels[k]),'zero reaction changed neutral face');
        check(diff>15&&diff<1200,'live cheek pixel change '+style+' '+diff);
        check(active.anchor.length===6&&active.anchor.every((v,k)=>v===neutral.anchor[k]),'same bottle transform');
      }
    }finally{bottleDraw=bottle;drawSpin=spin;CEL_ACTIVE=baseStyle;NOTOWEL=noTowel;ctx.setTransform(1,0,0,1,0,0)}
  });
  if(errors.length)throw Error(errors.join('\n'));return true;
}
