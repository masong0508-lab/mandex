/* Append after the 480 archived contracts. Six designed properties,
   four demolition assignments per property, with a shared preflight. */
function civicContracts(){
  const plans=[
    {name:'Westgate Offices',paper:'#c8d7de',buildings:[[35,24,3,10,6],[76,32,4,9,4]],brief:'Two office wings share a service courtyard.'},
    {name:'Crown Shopping Court',paper:'#e4c5a5',buildings:[[34,30,2,12,2],[78,32,2,11,4]],brief:'A department store faces a glass arcade.'},
    {name:'Northbank Hotel',paper:'#dcc7b7',buildings:[[41,24,5,9,2],[84,24,3,12,3]],brief:'The hotel tower overlooks its dining annex.'},
    {name:'Municipal Works',paper:'#b8cfc5',buildings:[[33,23,2,13,3],[69,19,4,10,6],[100,15,2,11,2]],brief:'Service offices surround a pump and repair yard.'},
    {name:'Riverside Clinic',paper:'#d9e2cf',buildings:[[38,25,3,11,2],[81,28,2,14,4]],brief:'The clinic and reception hall have separate frames.'},
    {name:'Summit Residences',paper:'#cec2db',buildings:[[35,18,4,10,2],[65,22,5,8,6],[100,15,3,11,2]],brief:'Stepped apartment blocks form a hillside terrace.'}
  ];
  const modes=[
    ['Survey',9,0,'Clear each occupied floor'],
    ['Rebound',8,4,'Use the rubber entry and roof pads'],
    ['Foundation',9,5,'Break the charged support feet'],
    ['Security',10,6,'Evict the guarded upper offices']
  ];
  const result=[];
  for(const p of plans)for(let v=0;v<4;v++){
    const [name,men,power,tip]=modes[v],ops=[];
    const rect=(x,y,w,h,m)=>ops.push(['r',x,y,w,h,m]);
    if(v===1){rect(26,57,5,3,3);rect(26,55,5,2,7);}
    for(const [x,w,n,fh,wall] of p.buildings){
      const wt=v===3?2:1;
      ops.push(['h',x,59,w,n,fh,wt,2,wall,6,6,0,0]);
      if(v===1){rect(x+1,59-n*fh-2,w-2,1,7);ops.push(['p',x+3,59-n*fh-3,Math.min(6,w-6)]);}
      if(v===2){rect(x,55,2,3,5);rect(x+w-2,55,2,3,5);}
      if(v===3){rect(x,53,2,4,3);rect(x+w-2,53,2,4,3);}
      ops.push(['t',x+5,59,v===3?4:1,5],['t',x+w-6,59-(n-1)*fh,v===3?3:v===1?2:0,5]);
      if(n>=3)ops.push(['t',x+5,59-fh,v===3?2:v===2?5:0,5]);
    }
    result.push({name:p.name+' / '+name,men,tip,brief:p.brief+' '+tip+'.',walk:true,power,paper:p.paper,preview:true,ops});
  }
  return result;
}
