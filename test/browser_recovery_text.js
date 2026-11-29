// Runs in a real Canvas environment supplied by browser_recovery_presentation_live.py.
() => {
  const painted=[],ink=ctx.fillText.bind(ctx);
  ctx.fillText=(s,x,y,maxWidth)=>{
    if(s)painted.push({s,x,y,width:Math.min(ctx.measureText(s).width,maxWidth??Infinity),
      size:parseFloat(ctx.font.match(/[\d.]+px/)[0])});
    if(maxWidth===undefined)ink(s,x,y);else ink(s,x,y,maxWidth);
  };
  try{
    const name='Long recovered district — '+ '超級🚀'.repeat(75);
    trialTextFit(name,120,52,200,18,'#fff');
    if(painted.some(t=>t.width>200))throw Error('level title exceeds its 200px cell');
    for(const portrait of [true,false]){
      W=portrait?540:960;H=portrait?840:540;
      WEB_UI.portrait=portrait;
      for(let page=0;page<4;page++){
        WEB_UI.page.options=page;painted.length=0;hits=[];drawSettings();
        for(const t of painted)if(t.width>W||t.y<0||t.y>H)throw Error('settings bounds '+page+' '+t.s);
        for(let i=0;i<hits.length;i++)for(let j=0;j<i;j++){
          const a=hits[i],b=hits[j];
          if(Math.min(a.x+a.w,b.x+b.w)>Math.max(a.x,b.x)&&Math.min(a.y+a.h,b.y+b.h)>Math.max(a.y,b.y))throw Error('settings overlap');
        }
      }
    }
    const probe='A giant cutscene caption '+ 'alpha beta '.repeat(13)+'END';
    const plan=uiText(probe,20,20,320,180,{size:18,min:12,lines:8});
    if(plan.lines.length<2||plan.lines.join(' ')!==probe)throw Error('caption wrap lost text');
    for(const line of plan.lines){ctx.font=uiFont(plan.size);if(ctx.measureText(line).width>316)throw Error('caption overflow')}
    const saved=W;
    for(const portrait of [true,false]){
      W=portrait?540:960;H=portrait?840:540;WEB_UI.portrait=portrait;
      startCut();cutT=999;let calls=0;const drawText=uiText;
      uiText=(v,...args)=>{if(CUTS[cutI].lines.includes(v))calls++;return drawText(v,...args)};
      try{if(portrait)drawMobileCutscene();else drawCutscene();}finally{uiText=drawText}
      if(calls!==CUTS[cutI].lines.length)throw Error('actual cutscene text not measured');
    }
    W=saved;
  }finally{ctx.fillText=ink;layoutTick()}
}
