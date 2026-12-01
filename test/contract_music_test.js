'use strict';
const assert=require('assert'),fs=require('fs'),path=require('path'),crypto=require('crypto');
const html=fs.readFileSync('web/index.html','utf8');
const audio=html.slice(html.indexOf('const MUS_T='),html.indexOf('function noise('));
const check=new Function('assert',`
 let level=1110,state='play',muted=false,AC={currentTime:2},document={hidden:false},vol=.8;
 const opt={},OPT=()=>opt,optVol=()=>vol,created=[];
 class Audio{
   constructor(){created.push(this)}
   addEventListener(k,fn){this[k]=fn}
   play(){return {then:(on,off)=>{this.on=on;this.off=off}}}
   pause(){this.paused=true}
   removeAttribute(){this.src=''}
   load(){}
 }
 const setInterval=()=>1,clearInterval=()=>{};
 ${audio}
 musPump=()=>{};
 level=60;musUpdate();assert.equal(created.length,0);
 level=1110;musUpdate();assert.equal(created.length,1,'first contract starts one lazy recording');
 const bands=[0,6,12,16,19,22],keys=['permit-panic','concrete-shuffle','final-notice-funk','overtime-drive','night-shift-shuffle','crown-finale'];
 for(let i=0;i<bands.length;i++){
   level=1110+bands[i];musUpdate();const a=created.at(-1),old=created.at(-2);
   if(old){assert(old.paused&&!old.src);old.on();assert(musOn)}
   assert.equal(a.src,'audio/'+keys[i]+'.wav');assert(a.loop&&a.preload==='none');
   a.on();musUpdate();assert(!musOn);
   vol=.3;opt.sfxOff=true;musUpdate();assert.equal(a.volume,.7*vol);
   level++;musUpdate();assert.equal(created.length,i+1);
 }
 document.hidden=true;musUpdate();assert(created.at(-1).paused&&!musOn);
 document.hidden=false;level=1110;musUpdate();const bad=created.at(-1);bad.off();musUpdate();assert(musOn&&bad.paused);
 const n=created.length;musUpdate();assert.equal(created.length,n);
 opt.musicOff=true;musUpdate();assert(!musOn);opt.musicOff=false;muted=true;musUpdate();assert.equal(created.length,n);
 muted=false;level=1206;musUpdate();assert.equal(created.length,n);
 level=1120;musUpdate();const stale=created.at(-1);state='select';musUpdate();stale.on();assert(stale.paused&&!stale.src&&!musOn);
 level=700;state='play';musUpdate();assert.equal(created.length,n+1);
 opt.contractMusic=false;level=1110;musUpdate();assert(musOn);assert.equal(created.length,n+1);
 opt.contractMusic=true;musUpdate();const failed=created.at(-1);failed.error();musUpdate();
 assert(musOn&&failed.paused&&!failed.src);
 level=-1;musUpdate();assert.equal(created.length,n+2);
 const districtKeys=['harbor-heel','gantry-groove','last-train-lanterns'];
 for(let i=0;i<3;i++){
   level=1134+i*24;musUpdate();const a=created.at(-1);
   assert.equal(a.src,'audio/'+districtKeys[i]+'.wav');
   assert(a.loop&&a.preload==='none');
   a.on();musUpdate();assert(!musOn);
   const count=created.length;level+=23;musUpdate();assert.equal(created.length,count);
 }
 assert.equal(contractTrack(1206),'');
`);
check(assert);
const dir=process.argv[2];
if(dir){
  const manifest=JSON.parse(fs.readFileSync(path.join(dir,'manifest.json')));
  const archived=['0154789d0fcfb2d70434e244bdac3692cebd956dd23eb0c617829adbf29cba7a','3aae2656e8f81a1480d81a970d21d7ffe028a4a2e6c91eeeaee35bb97bdb36d5','5b2c11b7ff0e540ee1e553e00ab022578eb558333f7c249faea5e6eef9b61925'];
  assert.equal(manifest.tracks.length,9);let total=0;
  manifest.tracks.forEach((t,i)=>{
    const b=fs.readFileSync(path.join(dir,t.id+'.wav'));
    assert.equal(b.toString('ascii',0,4),'RIFF');assert.equal(b.length,t.bytes);total+=b.length;
    const hash=crypto.createHash('sha256').update(b).digest('hex');assert.equal(hash,t.sha256);
    if(i<3)assert.equal(hash,archived[i]);
  });assert.equal(total,11797156);
}
console.log('CONTRACT_MUSIC_PASS nine routes, lazy releases, stale/denied playback and volume');
