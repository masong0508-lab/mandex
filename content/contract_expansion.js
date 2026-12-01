/* New demolition jobs, appended after the 96 recovered contracts.
   Twelve districts, six architectural plans and four tactical variants.
   Each recipe is a compact sequence of genuine game world operations. */
function expandedContracts(){
  const districts=[
    ['Dockside','#d2c4a2',6,'Clear the freight bays'],
    ['Foundry','#d7b0a5',3,'Break the furnace shells'],
    ['Transit','#bdc8d5',6,'Clear the station buildings'],
    ['Uptown','#d7c6e3',2,'Work up the apartment floors'],
    ['Canal','#b6d7d4',3,'Break the waterside blocks'],
    ['Orchard','#d1dfb9',1,'Open the garden courtyards'],
    ['Cinder','#d6ad9c',2,'Cut the lower supports'],
    ['Granite','#c8c7c1',3,'Strike the central structure'],
    ['Clockwork','#d5bfa0',6,'Reach the upper floors'],
    ['Observatory','#c1cae0',6,'Topple the tall towers'],
    ['Freeport','#c9cfb9',3,'Evict the loading crews'],
    ['Summit','#d3d9e7',2,'Work through the hillside blocks']
  ];
  const plans=[
    ['Arcade',[[35,19,2],[65,19,2],[94,18,1]]],
    ['Twin',[[39,21,4],[82,22,3]]],
    ['Steps',[[35,18,1],[64,19,3],[94,18,4]]],
    ['Exchange',[[41,23,3],[79,23,3]]],
    ['Depot',[[34,20,2],[64,20,1],[94,19,2]]],
    ['Court',[[38,22,2],[81,23,4]]]
  ];
  const tactics=[
    ['Open',8,'Use the open approach',0],
    ['Bank',6,'Bank from the rubber strip',4],
    ['Chain',7,'Detonate the foundation charges',5],
    ['Guard',10,'Watch the reinforced guards',6]
  ];
  const result=[];
  for(let d=0;d<districts.length;d++)for(let p=0;p<plans.length;p++)for(let v=0;v<tactics.length;v++){
    const [district,paper,roof,brief]=districts[d];
    const [plan,buildings]=plans[p];
    const [variant,men,tip,power]=tactics[v];
    const ops=[];
    const shift=d%4,fh=9+Math.floor(d/4),wt=v===3?2:1;
    if(v===1){ops.push(['r',29,57,5,3,3],['r',29,55,5,2,7]);}
    for(let k=0;k<buildings.length;k++){
      const [bx,w,floors]=buildings[k],x=bx+shift;
      const n=floors+(p===4&&d%3===2&&k===1?1:0);
      const roofMat=roof===1?2:roof;
      ops.push(['h',x,59,w,n,fh,wt,2,6,6,roofMat,0,0]);
      if(v===2){
        ops.push(['r',x,57,2,2,5],['r',x+w-2,57,2,2,5]);
      }
      if(v===3){
        ops.push(['r',x,54,2,3,3],['r',x+w-2,54,2,3,3]);
      }
      const lower=v===3?1:v===2?5:0,upper=v===3?4:v===1?2:0;
      ops.push(['t',x+5,59,lower,6],['t',x+w-6,59-(n-1)*fh,upper,6]);
      if(n>=3&&v>=2)ops.push(['t',x+5,59-fh,v===3?3:0,6]);
    }
    result.push({name:district+' '+plan+' / '+variant,men,tip,
      brief:brief+'. '+tip+'.',walk:p===2||p===5,power,paper,ops});
  }
  return result;
}
