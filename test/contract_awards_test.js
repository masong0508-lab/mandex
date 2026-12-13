/* Run the actual browser contract achievement projection and cache. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
const a=html.indexOf('function contractAwardProgress(){'),b=html.indexOf('const ACH=[',a);
const end=html.indexOf('const achCount=',b);
assert(a>=0&&b>a&&end>b);
const run=new Function('assert',`
 const CONTRACT_START=1110,CONTRACTS=Array(504);
 let PD={stars:{},ach:{}},contractAwardCache=null;
 ${html.slice(a,end)}
 const award=ACH.slice(-6);
 assert.strictEqual(award.length,6);
 let cases=0;
 for(let rating=0;rating<=3;rating++)for(let n=0;n<=CONTRACTS.length;n++){
   PD.stars={0:3,1109:3};
   for(let i=0;i<n;i++)PD.stars[CONTRACT_START+i]=rating;
   const p=contractAwardProgress(),g=n<16?0:n<24?1:2+Math.floor((n-24)/4);
   assert.strictEqual(p.clear,rating?n:0);assert.strictEqual(p.three,rating===3?n:0);
   assert.strictEqual(p.groups,rating?g:0);assert.strictEqual(p.perfect,rating===3?g:0);
   for(const a of award){const [v,t]=a.p();assert.strictEqual(a.t(),v>=t)}
   assert.strictEqual(contractAwardProgress(),p);cases++;
 }
 for(let j=0;j<CONTRACTS.length;j++){
   PD.stars={};for(let i=0;i<CONTRACTS.length;i++)if(i!==j)PD.stars[CONTRACT_START+i]=3;
   const p=contractAwardProgress();
   assert.strictEqual(p.clear,503);assert.strictEqual(p.three,503);
   assert.strictEqual(p.groups,121);assert.strictEqual(p.perfect,121);cases++;
 }
 // A single scan on the first query; repeated predicates do not reread stars.
 let reads=0,stars={1110:1};
 PD.stars=new Proxy(stars,{get:(o,k)=>{reads++;return o[k]}});
 contractAwardProgress();assert.strictEqual(reads,504);
 for(let i=0;i<100;i++)for(const a of award){a.t();a.p()}
 assert.strictEqual(reads,504);
 stars[1110]=3;contractAwardCache=null;
 assert.strictEqual(contractAwardProgress().three,1);assert.strictEqual(reads,1008);
 return cases;
`);
console.log('CONTRACT_AWARDS_BROWSER_PASS cases='+run(assert)+' cached_reads=504');
