/* Real packaged Wasm/codec and browser adapter. Only localStorage is modeled.
   Literal fixtures describe the documented GHP1/GHPB formats independently. */
"use strict";
const fs=require("node:fs"),path=require("node:path"),vm=require("node:vm");
const assert=require("node:assert/strict");
const htmlPath=process.argv[2]||path.join(__dirname,"../web/build/gastronomical-horrors.html");
const sourcePath=process.argv[3]||path.join(__dirname,"../web/play.js");
const html=fs.readFileSync(htmlPath,"utf8"),source=fs.readFileSync(sourcePath,"utf8");
const wasm=Buffer.from(html.match(/<script id="engine"[^>]*>([\s\S]*?)<\/script>/)[1],"base64");
const scope={Uint8Array,atob,btoa};
vm.runInNewContext(source.slice(0,source.indexOf("(async function play()")),scope);
assert.equal(typeof scope.profileCheckpoint,"function","Legacy records have no browser persistence adapter");
const keys=["mandex.gh.profile.a.v1","mandex.gh.profile.b.v1"],size=3273,recordSize=3289;
function put16(p,n,x){p[n]=x&255;p[n+1]=(x>>>8)&255;}
function put32(p,n,x){for(let i=0;i<4;i++)p[n+i]=(x>>>(i*8))&255;}
function hash(p,end){let h=2166136261;for(let i=0;i<end;i++)h=Math.imul(h^p[i],16777619)>>>0;return h;}
function seal(p){put32(p,size-4,hash(p,size-4));return p;}
function fixture(visits=0){
  const p=new Uint8Array(size);p.set([71,72,80,49]);put16(p,6,size);p[11]=visits;
  p.set([1,1,1,1,0,1],124);return seal(p);
}
function district(permits,cart){
  const p=fixture();p[76]=permits;p[40]=cart;return seal(p);
}
function complete(){
  const p=fixture(7);p[8]=15;p[9]=p[10]=p[12]=p[13]=3;p[14]=3;p[15]=2;
  p[16]=10;p[18]=34;p[19]=3;p[20]=p[21]=8;p[22]=p[23]=p[24]=p[25]=255;
  put16(p,26,65535);put16(p,28,1023);put16(p,30,1001);put32(p,32,0xffffffff);put32(p,36,7750);p[40]=24;
  for(let i=0;i<16;i++)put16(p,42+i*2,100+i);
  p.fill(20,74,124);p[123]=21;p.set([3,2,2,0,4,3],124);
  for(let i=0;i<5;i++)put16(p,130+i*2,5000);
  p.fill(255,144,size-4);return seal(p);
}
function journal(p,generation,practice=0,version=1){
  const out=new Uint8Array(recordSize);out.set([71,72,80,66,version,practice]);put16(out,6,recordSize);
  put32(out,8,generation);out.set(p,12);put32(out,recordSize-4,hash(out,recordSize-4));
  return Buffer.from(out).toString("base64");
}
function snapshot(e){const p=e.gh_profile_save_buffer();e.gh_profile_encode(p);return new Uint8Array(e.memory.buffer,p,size).slice();}
function apply(e,bytes){const p=e.gh_profile_save_buffer();new Uint8Array(e.memory.buffer,p,size).set(bytes);assert.equal(e.gh_profile_restore(p,size,0),1);}
function memoryStorage(entries=[]){
  const records=new Map(entries),calls={read:0,write:0};
  return {records,calls,getItem(k){calls.read++;return records.get(k)??null;},setItem(k,v){calls.write++;records.set(k,v);}};
}
function earn(e,x,visits){
  for(let i=0;i<500;i++){
    const current=new Int32Array(e.memory.buffer,e.gh_state(),1)[0];
    if(Math.abs(current-x)<=1)break;
    e.gh_step(current<x?2:1);
    assert.ok(i<499,"Public walk failed to reach the stall");
  }
  e.gh_step(0);e.gh_step(16);e.gh_step(0);for(let i=0;i<130;i++)e.gh_step(0);
  assert.equal(snapshot(e)[11],visits);
}
async function fresh(){const {instance}=await WebAssembly.instantiate(wasm);const e=instance.exports;e.gh_init();return e;}

(async()=>{
  const e=await fresh();
  assert.equal(e.gh_profile_save_size(),size);assert.equal(e.gh_profile_key_size(),144);
  const legacy=[["mandex.gh.campaign.v1","campaign bytes stay exact"],["mandex.gh.wreck.v1","77"],
    ["mandex.gh.districts.v1",JSON.stringify([1,...Array(49).fill(0)])],["mandex.gh.yard.options","unchanged"]];
  const storage=memoryStorage(legacy);let encodes=0;
  const counted={...e,gh_profile_encode(p){encodes++;return e.gh_profile_encode(p);}};
  const save=scope.profileCheckpoint(counted,()=>storage);
  assert.equal(save.save(),true);earn(e,78,1);assert.equal(save.save(),true);
  const earned=snapshot(e),writes=storage.calls.write,reads=storage.calls.read,copies=encodes;
  for(let i=0;i<300;i++)assert.equal(save.save(),true);
  assert.equal(storage.calls.write,writes);assert.equal(storage.calls.read,reads);assert.equal(encodes,copies);
  const cold=await fresh(),loaded=scope.profileCheckpoint(cold,()=>storage);
  assert.equal(loaded.status(),1);assert.deepEqual(snapshot(cold),earned);assert.equal(loaded.save(),true);
  assert.equal(storage.calls.write,writes);for(const [k,v] of legacy)assert.equal(storage.records.get(k),v);
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS public earned discovery, exact cold reload, idle compact key and legacy isolation");

  for(const permits of [1,2,3]){
    e.gh_init();e.gh_town_restore(2,permits);
    const records=memoryStorage([[keys[0],journal(district(2,7),4)]]);
    const restored=scope.profileCheckpoint(e,()=>records),current=snapshot(e);
    assert.equal(current[76],Math.max(2,permits));
    assert.equal(current[40],permits<=2?7:0,"Legacy permit import discarded matching saved cargo or replaced a higher checkpoint");
    assert.equal(e.gh_campaign_cursor(),0);assert.equal(restored.save(),true);
  }
  e.gh_init();e.gh_town_restore(2,2);
  scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],journal(district(2,3),9)],[keys[1],journal(district(2,7),10)]]));
  assert.equal(snapshot(e)[40],7,"Equal-permit cargo did not follow the newer generation");
  e.gh_init();e.gh_town_restore(2,2);
  scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],journal(district(3,9),9)],[keys[1],journal(district(2,7),10)]]));
  assert.equal(snapshot(e)[40],9);assert.equal(snapshot(e)[76],3);
  for(const advanced of [false,true])for(const remote of [2,4]){
    e.gh_init();e.gh_town_restore(2,2);let unread=true;
    const records=memoryStorage([[keys[0],journal(district(remote,7),4)]]);
    const media={getItem(k){if(unread)throw new Error("Unread profile");return records.getItem(k);},setItem:(k,v)=>records.setItem(k,v)};
    const recover=scope.profileCheckpoint(e,()=>media);assert.equal(recover.status(),2);
    if(advanced)apply(e,district(3,9)); // Explicit synthetic checkpoint to exercise merge precedence.
    assert.equal(recover.save(),false);assert.equal(recover.retry(),false);assert.equal(records.calls.write,0);
    unread=false;assert.equal(recover.retry(),true);
    assert.equal(snapshot(e)[40],advanced&&remote<3?9:7);
    assert.equal(snapshot(e)[76],Math.max(remote,advanced?3:2));
    assert.equal(e.gh_campaign_cursor(),0);
  }
  for(const mode of ["quota","silent","readback"]){
    e.gh_init();let failing=true,attempts=0;
    const records=memoryStorage([[keys[0],journal(district(1,3),8)]]);
    const media={getItem(k){if(mode==="readback"&&failing&&attempts&&k===keys[1])throw new Error("Readback unavailable");return records.getItem(k);},
      setItem(k,v){attempts++;if(failing&&mode==="quota")throw new Error("Quota");if(!failing||mode!=="silent")records.setItem(k,v);}};
    const recover=scope.profileCheckpoint(e,()=>media);apply(e,district(2,9));assert.equal(recover.save(),false);
    assert.equal(recover.retry(),false);assert.equal(snapshot(e)[40],9);
    failing=false;assert.equal(recover.retry(),true);assert.equal(snapshot(e)[40],9);assert.equal(snapshot(e)[76],2);
    const reloaded=await fresh();reloaded.gh_town_restore(2,2);scope.profileCheckpoint(reloaded,()=>records);
    assert.equal(snapshot(reloaded)[40],9);assert.equal(snapshot(reloaded)[76],2);
  }
  e.gh_init();const competing=memoryStorage([[keys[0],journal(district(1,3),8)]]);
  const localSave=scope.profileCheckpoint(e,()=>competing);apply(e,district(2,9));
  competing.records.set(keys[1],journal(district(2,7),9));
  assert.equal(localSave.save(),false);assert.equal(localSave.retry(),true);
  assert.equal(snapshot(e)[40],9,"A competing equal-progress record replaced unsaved local cargo");
  assert.equal(snapshot(e)[76],2);
  // A partially readable higher record must not be mistaken for a local
  // delivery on the next Retry; its newer equal-progress partner wins.
  e.gh_init();e.gh_town_restore(2,1);let blocked=true;
  const partial=memoryStorage([[keys[0],journal(district(3,8),5)],[keys[1],journal(district(3,12),6)]]);
  const partialSave=scope.profileCheckpoint(e,()=>({
    getItem(k){if(k===keys[1]&&blocked)throw new Error("Unread newest slot");return partial.getItem(k);},
    setItem:(k,v)=>partial.setItem(k,v)}));
  assert.equal(snapshot(e)[40],8);assert.equal(partialSave.status(),2);
  assert.equal(partialSave.retry(),false);blocked=false;assert.equal(partialSave.retry(),true);
  assert.equal(snapshot(e)[40],12);assert.equal(snapshot(e)[76],3);
  e.gh_init();let readable=0;
  const higher=memoryStorage([[keys[0],journal(district(4,8),5)],[keys[1],journal(district(4,12),6)]]);
  const higherSave=scope.profileCheckpoint(e,()=>({
    getItem(k){if(!readable||(readable===1&&k===keys[1]))throw new Error("Unread slot");return higher.getItem(k);},
    setItem:(k,v)=>higher.setItem(k,v)}));
  apply(e,district(3,9));assert.equal(higherSave.save(),false);readable=1;
  assert.equal(higherSave.retry(),false);assert.equal(snapshot(e)[40],8);
  assert.equal(higherSave.retry(),false);readable=2;assert.equal(higherSave.retry(),true);
  assert.equal(snapshot(e)[40],12);assert.equal(snapshot(e)[76],4);
  const otherStreet=district(0,11);otherStreet[75]=2;seal(otherStreet);e.gh_init();e.gh_town_restore(2,2);
  scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],journal(otherStreet,1)]]));
  assert.equal(snapshot(e)[40],0,"Equal totals with different permit maps replaced checkpoint cargo");
  assert.equal(e.gh_town_total(),4);
  const beforeInvalid=snapshot(e),invalidCargo=district(4,25),cargoPtr=e.gh_profile_save_buffer();
  for(const bytes of [invalidCargo,Uint8Array.from(beforeInvalid,(n,i)=>i===40?n^1:n)]){
    new Uint8Array(e.memory.buffer,cargoPtr,size).set(bytes);
    assert.equal(e.gh_profile_restore_browser(cargoPtr,size,0,0),0);
    assert.deepEqual(snapshot(e),beforeInvalid,"Browser cargo wrapper mutated an invalid record");
  }
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS equal/lower/higher legacy cargo, generation, unread Retry and unsaved session checkpoint precedence");

  const version1=journal(fixture(1),20),practiceStore=memoryStorage([[keys[0],version1]]);e.gh_init();
  const practiceSave=scope.profileCheckpoint(e,()=>practiceStore);
  assert.equal(practiceSave.practice(),0);assert.equal(practiceSave.save(),true);assert.equal(practiceStore.calls.write,0);
  for(const invalid of [-1,6,1.5,NaN,"2",null])assert.equal(practiceSave.markPractice(invalid),false);
  assert.equal(practiceSave.practice(),0);assert.equal(practiceStore.calls.write,0);
  assert.equal(practiceSave.markPractice(2),true);
  const migrated=Buffer.from(practiceStore.records.get(keys[1]),"base64");
  assert.equal(migrated.length,recordSize);assert.equal(migrated[4],2);assert.equal(migrated[5],4);
  assert.equal(migrated.readUInt32LE(8),21);assert.equal(practiceStore.records.get(keys[0]),version1);
  assert.equal(e.gh_campaign_cursor(),0);assert.equal(snapshot(e)[11],1);
  const practiceCold=await fresh(),practiceLoaded=scope.profileCheckpoint(practiceCold,()=>practiceStore);
  assert.equal(practiceLoaded.practice(),4);assert.equal(practiceLoaded.status(),1);assert.equal(practiceLoaded.save(),true);
  assert.equal(practiceStore.calls.write,1);assert.equal(practiceCold.gh_campaign_cursor(),0);
  e.gh_init();assert.equal(scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],journal(fixture(),1,63,2)]])).practice(),63);
  const practiceOld=journal(fixture(1),0xffffffff,1,2),practiceNew=journal(fixture(3),0,32,2);
  const practiceBoth=memoryStorage([[keys[0],practiceOld],[keys[1],practiceNew]]);e.gh_init();
  const practiceUnion=scope.profileCheckpoint(e,()=>practiceBoth);assert.equal(practiceUnion.practice(),33);
  assert.equal(practiceUnion.save(),true);assert.equal(Buffer.from(practiceBoth.records.get(keys[0]),"base64")[5],33);
  e.gh_init();let practiceUnread=true;
  const unseen=memoryStorage([[keys[0],practiceNew]]);
  const practiceRecover=scope.profileCheckpoint(e,()=>({
    getItem(k){if(practiceUnread)throw new Error("Unread practice profile");return unseen.getItem(k);},
    setItem:(k,v)=>unseen.setItem(k,v)}));
  assert.equal(practiceRecover.markPractice(2),false);assert.equal(practiceRecover.retry(),false);
  assert.equal(unseen.calls.write,0);practiceUnread=false;assert.equal(practiceRecover.retry(),true);
  assert.equal(practiceRecover.practice(),36);assert.equal(snapshot(e)[11],3);assert.equal(e.gh_campaign_cursor(),0);
  for(const [version,mask] of [[1,1],[1,63],[2,64],[2,128],[2,255],[3,0]]){
    e.gh_init();const fallback=scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],version1],[keys[1],journal(fixture(7),21,mask,version)]]));
    assert.equal(snapshot(e)[11],1);assert.equal(fallback.practice(),0);assert.equal(fallback.status(),1);
  }
  const damagedPractice=Buffer.from(journal(fixture(3),21,1,2),"base64");damagedPractice[5]^=2;e.gh_init();
  const fallback=scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],version1],[keys[1],damagedPractice.toString("base64")]]));
  assert.equal(snapshot(e)[11],1);assert.equal(fallback.practice(),0);
  for(const mode of ["quota","silent","readback"]){
    e.gh_init();let failing=true,attempts=0;const records=memoryStorage([[keys[0],version1]]);
    const media={getItem(k){if(mode==="readback"&&failing&&attempts&&k===keys[1])throw new Error("Readback unavailable");return records.getItem(k);},
      setItem(k,v){attempts++;if(failing&&mode==="quota")throw new Error("Quota");if(!failing||mode!=="silent")records.setItem(k,v);}};
    const recover=scope.profileCheckpoint(e,()=>media);assert.equal(recover.markPractice(5),false);assert.equal(recover.practice(),32);
    for(let i=0;i<100;i++)assert.equal(recover.save(),false);assert.equal(attempts,1);
    assert.equal(records.records.get(keys[0]),version1);failing=false;assert.equal(recover.retry(),true);
    const reloaded=await fresh(),durable=scope.profileCheckpoint(reloaded,()=>records);
    assert.equal(durable.practice(),32);assert.equal(reloaded.gh_campaign_cursor(),0);
  }
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS v1/v2 practice migration, six-bit domains, checksum fallback, generation union and failed-save recovery; no campaign credit");

  e.gh_init();const full=complete(),all=memoryStorage([[keys[0],journal(full,100)]]);
  const fullSave=scope.profileCheckpoint(e,()=>all);assert.equal(fullSave.status(),1);
  assert.deepEqual(snapshot(e),full);e.gh_profile_keep_on_restart();e.gh_step(2);e.gh_step(32);
  assert.deepEqual(snapshot(e),full);assert.equal(fullSave.save(),true);
  assert.equal(all.calls.write,0);assert.equal(e.gh_campaign_cursor(),0);
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS all 25,000 contact bits, 34 story routes, optional records and Restart; no campaign credit");

  const older=journal(fixture(1),0xffffffff),newest=journal(fixture(3),0);
  e.gh_init();scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],older],[keys[1],newest]]));
  assert.equal(snapshot(e)[11],3,"Generation wrap selected the older snapshot");
  const raw=Buffer.from(newest,"base64");
  for(let n=0;n<recordSize;n++){
    const damaged=Buffer.from(raw);damaged[n]^=1;e.gh_init();
    const fallback=scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],older],[keys[1],damaged.toString("base64")]]));
    assert.equal(snapshot(e)[11],1,`Corruption at ${n} replaced the last good slot`);assert.equal(fallback.status(),1);
  }
  for(let n=0;n<recordSize;n++){
    e.gh_init();scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],older],[keys[1],raw.subarray(0,n).toString("base64")]]));
    assert.equal(snapshot(e)[11],1,`Truncated record ${n} replaced the last good slot`);
  }
  const invalid=fixture(3);invalid[124]=4;seal(invalid);e.gh_init();
  scope.profileCheckpoint(e,()=>memoryStorage([[keys[0],older],[keys[1],journal(invalid,1)]]));
  assert.equal(snapshot(e)[11],1,"Resealed invalid core fields bypassed shared validation");
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS every byte corruption/truncation, generation wrap and shared domain validation");

  const a=fixture(1),b=fixture(2);a[144]=1;put16(a,130,1);a[124]=3;seal(a);
  b[144+624]=128;put16(b,130,1);b[124]=0;seal(b);
  const divergent=memoryStorage([[keys[0],journal(a,4)],[keys[1],journal(b,5)]]);e.gh_init();
  const union=scope.profileCheckpoint(e,()=>divergent),merged=snapshot(e);
  assert.equal(merged[11],3);assert.equal(merged[130],2);assert.equal(merged[144],1);assert.equal(merged[768],128);
  assert.equal(merged[124],0);assert.equal(union.status(),0);assert.equal(union.save(),true);

  for(const changed of [false,true]){
    e.gh_init();let unread=true;const base=memoryStorage([[keys[0],journal(a,4)],[keys[1],journal(b,5)]]);
    const media={getItem(k){if(k===keys[1]&&unread)throw new Error("Unavailable");return base.getItem(k);},setItem:(k,v)=>base.setItem(k,v)};
    const recover=scope.profileCheckpoint(e,()=>media);assert.equal(recover.status(),2);
    if(changed){const local=snapshot(e);local[124]=2;seal(local);apply(e,local);}
    assert.equal(recover.save(),false);assert.equal(base.calls.write,0);
    assert.equal(recover.retry(),false);assert.equal(base.calls.write,0);
    if(changed)assert.equal(snapshot(e)[124],2,"A failed Retry discarded changed local preferences");
    unread=false;assert.equal(recover.retry(),true);
    const result=snapshot(e);assert.equal(result[11],3);assert.equal(result[130],2);assert.equal(result[124],changed?2:0);
  }
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS divergent journal merge, unread-slot overwrite guard and local preference recovery");

  for(const mode of ["quota","silent","readback"]){
    e.gh_init();let failing=true,attempts=0;const base=memoryStorage([[keys[0],journal(fixture(1),8)]]);
    const media={getItem(k){if(mode==="readback"&&failing&&attempts&&k===keys[1])throw new Error("Readback unavailable");return base.getItem(k);},
      setItem(k,v){attempts++;if(failing&&mode==="quota")throw new Error("Quota");if(!failing||mode!=="silent")base.setItem(k,v);}};
    const recover=scope.profileCheckpoint(e,()=>media);apply(e,fixture(3));assert.equal(recover.save(),false);assert.equal(recover.status(),2);
    for(let i=0;i<100;i++)assert.equal(recover.save(),false);assert.equal(attempts,1,"Failed saves retried every frame");
    assert.equal(base.records.get(keys[0]),journal(fixture(1),8));
    failing=false;assert.equal(recover.retry(),true);assert.equal(recover.status(),1);assert.equal(snapshot(e)[11],3);
    const restarted=await fresh();scope.profileCheckpoint(restarted,()=>base);assert.equal(snapshot(restarted)[11],3);
  }
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS quota, silently dropped write, readback failure, no retry storm and explicit recovery");

  const shared=memoryStorage([[keys[0],journal(fixture(1),20)]]),first=await fresh(),second=await fresh();
  const left=scope.profileCheckpoint(first,()=>shared),right=scope.profileCheckpoint(second,()=>shared);
  earn(first,288,5);earn(second,164,3);assert.equal(left.save(),true);
  const beforeConflict=new Map(shared.records);assert.equal(right.save(),false);assert.equal(right.status(),2);
  assert.deepEqual(shared.records,beforeConflict);assert.equal(snapshot(second)[11],3);
  second.gh_campaign_resume();assert.equal(right.retry(),false,"Active campaign allowed replacement");second.gh_campaign_suspend();
  assert.equal(right.retry(),true);assert.equal(snapshot(second)[11],7);
  const final=await fresh();scope.profileCheckpoint(final,()=>shared);assert.equal(snapshot(final)[11],7);
  console.log("GH_BROWSER_PROFILE_STORAGE_PASS observed competing-tab write protection and explicit union recovery");
})().catch(error=>{console.error(error);process.exitCode=1;});
