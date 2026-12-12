/* Pneumatic dispatch network. Each route lists the balcony served by
   the high, middle and street inlets, in that order. */
function dispatchContracts(){
  const stations=[
    ['Air Mail Row',   [47,33,19], [0,1,2]],
    ['Parcel Arcade',  [25,46,28], [2,0,1]],
    ['Customs Steps',  [17,32,48], [1,2,0]],
    ['Sorting Hall',   [41,17,43], [0,2,1]],
    ['Night Depot',    [31,48,16], [2,1,0]],
    ['Last Collection',[49,24,37], [1,0,2]]
  ];
  const routes=[
    ['Express',7,4,[1,1,1], 'Shoot through the open lanes'],
    ['Return', 8,2,[2,1,2], 'Bank off the pink end stops'],
    ['Fuse',   8,5,[5,5,5], 'Strike the red parcel stacks'],
    ['Escort',10,6,[3,4,3], 'Break the middle shield first']
  ];
  const jobs=[];
  for(const [district,heights,order] of stations){
    for(const [variant,[name,men,power,kinds,tip]] of routes.entries()){
      const ops=[],floors=[],starts=[41,67,93];
      const rect=(x,y,w,h,m)=>ops.push(['r',x,y,w,h,m]);
      for(let i=0;i<3;i++){
        const x=starts[i],y=heights[i]+[0,2,-2,1][variant];
        floors.push(y);
        // Two load-bearing legs and a steel crossbeam. Leave the
        // first half of every deck clear for a full-sized exit.
        for(const leg of [x+1,x+17]){
          rect(leg,y+2,2,58-y,6);
          if(variant===0)rect(leg,y+3,2,2,4);
          if(variant===2)rect(leg,54,2,2,5);
        }
        rect(x,y,20,2,6);
        if(variant===1)rect(x+18,y-7,2,7,7);
        if(variant===2)rect(x+17,y-4,2,4,5);
        if(variant===3)rect(x+18,y-5,2,5,2);
        ops.push(['t',x+12,y,kinds[i],3]);
      }
      const stops=order.slice();
      if(variant===1)stops.reverse();
      if(variant===2)stops.push(stops.shift());
      if(variant===3)stops.unshift(stops.pop());
      const labels=['near','middle','far'];
      for(const [slot,i] of stops.entries())
        ops.push(['u',33,[27,40,54][slot],starts[i]+4.5,floors[i]-3]);
      jobs.push({name:district+' / '+name,men,power,walk:true,preview:true,paper:null,ops,tip,
        brief:'High to low, tubes serve '+stops.map(i=>labels[i]).join(', ')+'. '+tip+'.'});
    }
  }
  return jobs;
}
