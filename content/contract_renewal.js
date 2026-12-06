/* Append-only catalog: six building plans with four tactical variants.
   Widths and floor heights vary; all IDs before 1494 stay fixed. */
function renewalContracts(){
  const plans=[
    ['Harbor Crane Yard','#b5cbd0',[[36,17,2,11],[63,25,3,8],[99,16,1,12]],true],
    ['Harbor Signal Loft','#d4c5a7',[[39,26,2,12],[83,29,4,9]],false],
    ['Harbor Pump Gallery','#b4d7cd',[[33,23,3,8],[72,35,2,11]],true],
    ['Hilltop Tram Works','#e0c6ac',[[37,21,2,13],[69,19,3,11],[99,15,4,8]],true],
    ['Hilltop Water Tower','#d3dbe8',[[43,29,4,10],[89,20,2,13]],false],
    ['Hilltop Switch House','#d9c3d1',[[34,15,1,14],[60,27,4,8],[99,17,2,10]],true]
  ];
  const variants=[
    ['Open',8,'Clear each occupied floor',0],
    ['Bank',6,'Bounce from the rubber step',4],
    ['Chain',7,'Trigger the support charges',5],
    ['Guard',10,'Watch for shields and bats',6]
  ];
  const jobs=[];
  for(const [plan,paper,buildings,walk] of plans)for(let v=0;v<variants.length;v++){
    const [variant,men,tip,power]=variants[v],ops=[];
    if(v===1)ops.push(['r',27,57,6,3,3],['r',27,55,6,2,7]);
    for(const [x,w,n,fh] of buildings){
      const wt=v===3?2:1;
      ops.push(['h',x,59,w,n,fh,wt,2,6,6,6,0,0]);
      if(v===2)ops.push(['r',x,57,2,2,5],['r',x+w-2,57,2,2,5]);
      if(v===3)ops.push(['r',x,54,2,3,3],['r',x+w-2,54,2,3,3]);
      ops.push(['t',x+4,59,v===3?4:v===2?5:1,6],
               ['t',x+w-5,59-(n-1)*fh,v===3?3:v===1?2:0,6]);
      if(n>=3&&v>=2)ops.push(['t',x+4,59-fh,v===3?7:0,6]);
    }
    jobs.push({name:plan+' / '+variant,men,tip,brief:plan+'. '+tip+'.',
      walk,power,paper,ops});
  }
  return jobs;
}
