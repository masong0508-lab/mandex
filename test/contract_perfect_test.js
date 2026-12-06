/* Actual contract directory code; isolated renderer/input fixtures.
   Tests priority, all sole upgrades, lock safety and footer bounds. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
const a=html.indexOf('let contractGroup=-1,contractPage=0'),b=html.indexOf('function drawContractReview(){',a);
assert(a>=0&&b>a);
const run=new Function('assert',`
 const CONTRACT_START=1110,CONTRACTS=Array.from({length:456},(_,i)=>({name:'District '+i+' / Open'}));
 let PD={stars:{},unlockAll:false},contractRouteCache=null,W=960,H=540;
 const buttons=[],txt=()=>{},btn=(x,y,w,h,n,fn,o)=>buttons.push({x,y,w,h,n,fn,o});
 const choosePr58Progress=()=>{};
 ${html.slice(a,b)}
 let cases=0;
 assert.strictEqual(contractPerfectIndex(-1),-1);
 for(let i=0;i<CONTRACTS.length;i++)PD.stars[CONTRACT_START+i]=3;
 assert.strictEqual(contractPerfectIndex(0),-1);
 for(let i=0;i<CONTRACTS.length;i++){
   PD.stars[CONTRACT_START+i]=1+i%2;
   for(let g=0;g<110;g++){assert.strictEqual(contractPerfectIndex(g),i);cases++}
   PD.stars[CONTRACT_START+i]=0;
   assert.strictEqual(contractPerfectIndex(contractGroupOf(i)),-1);
   PD.stars[CONTRACT_START+i]=3;
 }
 PD.stars={};
 for(let i=0;i<16;i++)PD.stars[CONTRACT_START+i]=3;
 for(let i=24;i<32;i++)PD.stars[CONTRACT_START+i]=3;
 PD.stars[1110]=1;PD.stars[1111]=1;PD.stars[1134]=2;PD.stars[1138]=1;
 assert.strictEqual(contractPerfectIndex(0),24);
 assert.strictEqual(contractPerfectIndex(3),28);
 PD.stars[1135]=0;assert.strictEqual(contractPerfectIndex(2),28);
 PD.stars[1138]=3;assert.strictEqual(contractPerfectIndex(2),0);
 // The five controls remain inside either logical viewport and do not
 // overlap. Use real directory cache and render functions.
 for(const [width,height,portrait] of [[960,540,false],[540,960,true],[540,720,true]]){
   W=width;H=height;contractGroup=-1;contractRouteCache=null;buttons.length=0;
   drawContracts(portrait);
   const footer=buttons.filter(b=>b.y===H-49);
   assert.strictEqual(footer.length,5);
   for(let j=0;j<footer.length;j++){
      const z=footer[j];assert(z.x>=0&&z.x+z.w<=W&&z.y+z.h<=H);
      if(j)assert(footer[j-1].x+footer[j-1].w<=z.x);
   }
   const p=footer.find(b=>b.n==='PERFECT DISTRICT');
   assert(p&&!p.o.disabled);
 }
 // Repeated routes reuse the same object and never scan the records.
 let reads=0;PD.stars=new Proxy(PD.stars,{get:(o,k)=>{reads++;return o[k]}});
 contractRouteCache=null;const cached=contractRoutes(-1),initial=reads;
 for(let i=0;i<100;i++)assert.strictEqual(contractRoutes(-1),cached);
 assert.strictEqual(reads,initial);
 return cases;
`);
console.log('CONTRACT_PERFECT_BROWSER_PASS cases='+run(assert)+' footer=5 cache=1');
