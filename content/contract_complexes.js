/* New complexes: elevated steel spans with real support piers and open
   tenant lanes. Variants alter materials and enemy tactics, not old IDs. */
function complexContracts(){
 const plans=[
  ['Rail Junction','#c4ced7',[[35,53,49],[59,80,36],[88,111,23]]],
  ['Canal Sluice','#b7d4d1',[[35,62,30],[70,87,49],[93,114,39]]],
  ['Crown Gantry','#d6c3a0',[[36,59,45],[66,89,23],[96,115,48]]],
  ['Frost Terminal','#bcd2e5',[[34,52,34],[59,86,46],[93,115,19]]],
  ['Prism Freight','#d4c7e1',[[37,65,19],[72,91,38],[98,115,51]]],
  ['Ember Transfer','#d7ad9a',[[34,57,42],[63,84,28],[90,115,15]]],
  ['Tower Concourse','#cbd4e4',[[35,61,17],[67,87,33],[93,114,47]]],
  ['Orchard Exchange','#c9dbb4',[[33,54,50],[60,87,30],[93,115,42]]],
  ['Quarry Viaduct','#c9c6be',[[36,112,29],[40,54,48],[93,109,45]]],
  ['Signal Overpass','#d8c8a4',[[34,114,22],[35,52,44],[94,112,50]]],
  ['Moonlight Docks','#bdc5df',[[37,113,35],[42,58,51],[93,108,50]]],
  ['Summit Foundry','#d1c0b2',[[35,115,16],[40,57,37],[95,110,43]]]
 ];
 const modes=[
  ['Open',8,'Clear each raised deck',0],
  ['Bank',7,'Use the rubber rebound strips',4],
  ['Chain',8,'Break the charged piers',5],
  ['Guard',10,'Watch for bats and shield guards',6]
 ];
 const jobs=[];
 for(const [name,paper,decks] of plans)for(let v=0;v<4;v++){
  const [variant,men,tip,power]=modes[v],ops=[['r',32,58,84,2,3]];
  if(v===1)ops.push(['r',28,57,5,3,3],['r',28,55,5,2,7]);
  const rect=(a,y,b,z,m)=>{if(b>=a&&z>=y)ops.push(['r',a,y,b-a+1,z-y+1,m]);};
  for(let i=0;i<decks.length;i++){
   const [a,b,base]=decks[i],y=base+2*((v+i)%3-1);
   const posts=[a,b-1];
   if(b-a>=40)for(let x=a+19;x<b-8;x+=19)posts.splice(posts.length-1,0,x);
   for(const x of posts)rect(x,y+2,x+1,57,6);
   rect(a,y,b,y+1,6);
   if(v===1)for(const x of posts)rect(x,y,Math.min(b,x+3),y,7);
   if(v===2)for(const x of posts)rect(x,53,x+1,54,5);
   if(v===3)for(const x of posts)rect(x,y+5,x+1,Math.min(y+6,52),4);
   // A tenant in each clear lane between adjacent load-bearing piers.
   for(let k=0;k<posts.length-1;k++){
    const x=Math.floor((posts[k]+1+posts[k+1])/2);
    ops.push(['t',x,y,v===3?(k%2?3:4):v===2?5:v===1?2:1,5]);
   }
  }
  jobs.push({name:name+' / '+variant,men,tip,brief:name+'. '+tip+'.',walk:true,power,paper,ops});
 }
 return jobs;
}
