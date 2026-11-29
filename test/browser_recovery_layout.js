() => {
  const check=(v,m)=>{if(!v)throw Error(m)};
  const ink=ctx.fillText,labels=[];
  ctx.fillText=function(s,x,y,...args){labels.push([s,x,y]);return ink.call(this,s,x,y,...args)};
  try{
    toasts.length=0;toast('ach','First','A');toast('outfit','Second','B');drawToasts(1);
    check(labels.some(v=>v[0]==='First')&&!labels.some(v=>v[0]==='Second')&&toasts[1].t===0,'queued notifications retain their visible lifetime');
    drawToasts(4);drawToasts(.1);check(labels.some(v=>v[0]==='Second'),'next notification displayed');toasts.length=0;
    layoutTick();
    if(innerHeight>2.65*innerWidth)check(H===1440,'tall phone retains the extra card rows');
    for(const [key,items,n] of [['ach',ACH,'n'],['outfit',OUTFITS,'n']]){
      WEB_UI.page[key]=0;const seen=new Set();
      for(let i=0;i<20;i++){
        state=key;hits=[];labels.length=0;draw();
        const next=labels.find(a=>a[0]==='NEXT >');
        for(const [label,x,y] of labels){
          const item=items.find(o=>o[n]===label);
          if(item){check(Number.isFinite(x)&&x>=0&&x<=W&&y>=0&&y<=H,'card lies outside canvas');seen.add(item.id)}
        }
        if(seen.size===items.length)break;
        check(next,'missing '+key+' pager');
        const hit=hits.find(b=>next[1]>=b.x&&next[1]<=b.x+b.w&&next[2]>=b.y&&next[2]<=b.y+b.h);
        check(hit,'next page has a live button');hit.fn();
      }
      check(seen.size===items.length,'all '+key+' entries reachable');
    }
  }finally{ctx.fillText=ink;load(1)}
}
