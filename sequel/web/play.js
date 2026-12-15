"use strict";

function campaignCheckpoint(game,storage=()=>localStorage) {
  const key="mandex.gh.campaign.v1",size=16;
  let retained=null,written=null,observed=null,writable=true;
  function encode(){
    const ptr=game.gh_campaign_save_buffer();
    game.gh_campaign_encode(ptr);
    return JSON.stringify(Array.from(new Uint8Array(game.memory.buffer,ptr,size)));
  }
  function apply(value){
    let bytes;
    try{bytes=JSON.parse(value);}catch{return null;}
    if(!Array.isArray(bytes)||bytes.length!==size||bytes.some(n=>!Number.isInteger(n)||n<0||n>255))return null;
    const ptr=game.gh_campaign_save_buffer();
    new Uint8Array(game.memory.buffer,ptr,size).set(bytes);
    return game.gh_campaign_restore(ptr,size)?JSON.stringify(bytes):null;
  }
  function restore(){
    if(retained)apply(retained);
    try{observed=storage().getItem(key);written=apply(observed);}catch{writable=false;}
    retained=encode();
    game.gh_campaign_set_save_status(!writable?2:written===retained?1:0);
  }
  function save(){
    const value=encode();
    if(value===retained&&value===written)return true;
    retained=value;
    if(!writable){game.gh_campaign_set_save_status(2);return false;}
    try{
      const slot=storage(),current=slot.getItem(key);
      // Do not replace a competing update observed since our last safe read.
      // The hub can reconcile it while the campaign controller is inactive.
      if(current!==observed&&current!==value)throw new Error("Checkpoint changed in another tab");
      if(current!==value)slot.setItem(key,value);
      const verified=slot.getItem(key);
      if(verified!==value)throw new Error("Checkpoint was not retained");
      observed=verified;written=value;
      game.gh_campaign_set_save_status(1);
      return true;
    }catch{
      writable=false;
      game.gh_campaign_set_save_status(2);
      return false;
    }
  }
  function retry(){
    if(game.gh_campaign_active())return false;
    if(retained)apply(retained);
    try{
      // Reconcile the existing slot before enabling writes again. A failed
      // initial read may have hidden a checkpoint ahead of this session.
      observed=storage().getItem(key);written=apply(observed);
      retained=encode();writable=true;
      game.gh_campaign_set_save_status(written===retained?1:0);
      return save();
    }catch{
      writable=false;game.gh_campaign_set_save_status(2);return false;
    }
  }
  restore();
  return {restore,save,retry};
}

function profileCheckpoint(game,storage=()=>localStorage) {
  // A separate bounded journal for the shared GHP1 codec. Neither slot uses
  // the existing campaign, arcade, district or browser Options keys.
  const keys=["mandex.gh.profile.a.v1","mandex.gh.profile.b.v1"];
  const size=game.gh_profile_save_size(),coreKeySize=game.gh_profile_key_size(),keySize=coreKeySize+1;
  const recordSize=12+size+4,encodedSize=4*Math.ceil(recordSize/3);
  const ptr=game.gh_profile_save_buffer();
  let observed=[null,null],active=-1,generation=0,writtenKey=null,writable=true,status=0;
  let preferences=null,preferencesChanged=false;
  let practice=0,town=null,localTown=null;
  const equal=(a,b)=>a!==null&&b!==null&&a.length===b.length&&a.every((n,i)=>n===b[i]);
  const newer=(a,b)=>{const delta=(a-b)>>>0;return delta!==0&&delta<0x80000000;};
  const get32=(a,n)=>(a[n]|(a[n+1]<<8)|(a[n+2]<<16)|(a[n+3]<<24))>>>0;
  function put32(a,n,value){for(let i=0;i<4;i++)a[n+i]=(value>>>(i*8))&255;}
  function checksum(a,end){let h=2166136261;for(let i=0;i<end;i++)h=Math.imul(h^a[i],16777619)>>>0;return h;}
  function compactKey(data,marks){
    const key=new Uint8Array(keySize);key.set(data.subarray(0,coreKeySize));key[coreKeySize]=marks;return key;
  }
  const townTotal=key=>key.subarray(74,124).reduce((total,n)=>total+n,0);
  function sameTown(a,b){
    if(!a||!b||a[40]!==b[40])return false;
    for(let i=74;i<124;i++)if(a[i]!==b[i])return false;
    return true;
  }
  function noteChanges(key){
    if(preferences&&!equal(key.slice(124,130),preferences))preferencesChanged=true;
    if(town&&!sameTown(key,town))localTown=key;
    town=key;
  }
  function currentKey(){
    game.gh_profile_key(ptr);
    return compactKey(new Uint8Array(game.memory.buffer,ptr,coreKeySize),practice);
  }
  function encode(){
    game.gh_profile_encode(ptr);
    if(!game.gh_profile_valid(ptr,size))throw new Error("Invalid progress snapshot");
    return new Uint8Array(game.memory.buffer,ptr,size).slice();
  }
  function apply(data,keepPreferences,keepCargo){
    new Uint8Array(game.memory.buffer,ptr,size).set(data);
    if(!game.gh_profile_restore_browser(ptr,size,keepPreferences?1:0,keepCargo?1:0))throw new Error("Invalid progress record");
  }
  function decode(value,slot){
    if(typeof value!=="string"||value.length!==encodedSize)return null;
    try{
      const text=atob(value);
      if(text.length!==recordSize||btoa(text)!==value)return null;
      const bytes=Uint8Array.from(text,c=>c.charCodeAt(0));
      if(bytes[0]!==71||bytes[1]!==72||bytes[2]!==80||bytes[3]!==66||
         !((bytes[4]===1&&bytes[5]===0)||(bytes[4]===2&&bytes[5]<=63))||
         (bytes[6]|bytes[7]<<8)!==recordSize||get32(bytes,recordSize-4)!==checksum(bytes,recordSize-4))return null;
      const data=bytes.slice(12,12+size);
      new Uint8Array(game.memory.buffer,ptr,size).set(data);
      return game.gh_profile_valid(ptr,size)?{data,practice:bytes[5],generation:get32(bytes,8),slot}:null;
    }catch{return null;}
  }
  function record(data,nextGeneration){
    const bytes=new Uint8Array(recordSize);
    bytes.set([71,72,80,66,2,practice,recordSize&255,recordSize>>>8]);
    put32(bytes,8,nextGeneration);bytes.set(data,12);
    put32(bytes,recordSize-4,checksum(bytes,recordSize-4));
    return btoa(String.fromCharCode(...bytes));
  }
  function restore(keepPreferences){
    const found=[];writable=true;
    for(let slot=0;slot<2;slot++){
      try{
        observed[slot]=storage().getItem(keys[slot]);
        const entry=decode(observed[slot],slot);if(entry)found.push(entry);
      }catch{writable=false;}
    }
    if(found.length===2&&newer(found[0].generation,found[1].generation))found.reverse();
    // Merge both valid records so a divergent older tab cannot erase earned
    // marks. Newer preferences win unless the player changed them locally.
    const localTotal=localTown?townTotal(localTown):-1;
    for(const entry of found){
      apply(entry.data,keepPreferences,localTotal>=townTotal(entry.data));
      practice|=entry.practice;
    }
    const newest=found[found.length-1];
    active=newest?newest.slot:-1;generation=newest?newest.generation:0;
    writtenKey=newest?compactKey(newest.data,newest.practice):null;
    // Imported state is not a new session delivery, even after a failed
    // partial read. Keep that provenance until a verified write succeeds.
    town=currentKey();
    status=!writable?2:equal(currentKey(),writtenKey)?1:0;
  }
  function save(){
    const key=currentKey();
    noteChanges(key);
    if(!writable){status=2;return false;}
    if(equal(key,writtenKey)){status=1;preferences=key.slice(124,130);preferencesChanged=false;localTown=null;return true;}
    try{
      const slot=storage();
      // localStorage has no compare-and-swap. Detect observed competing
      // writes before replacement; explicit Retry rereads and merges them.
      for(let i=0;i<2;i++)if(slot.getItem(keys[i])!==observed[i])throw new Error("Progress changed in another tab");
      const data=encode(),target=active<0?0:1-active,next=(generation+1)>>>0;
      const value=record(data,next);
      slot.setItem(keys[target],value);
      if(slot.getItem(keys[target])!==value)throw new Error("Progress was not retained");
      observed[target]=value;active=target;generation=next;writtenKey=compactKey(data,practice);status=1;
      preferences=data.slice(124,130);preferencesChanged=false;
      town=writtenKey;localTown=null;
      return true;
    }catch{writable=false;status=2;return false;}
  }
  restore(false);
  preferences=currentKey().slice(124,130); // GHP1's six side-view preference bytes.
  function retry(){
    if(game.gh_campaign_active())return false;
    noteChanges(currentKey());
    const keepPreferences=preferencesChanged;
    preferencesChanged=keepPreferences;
    restore(keepPreferences);
    if(!keepPreferences)preferences=currentKey().slice(124,130);
    const saved=writable&&save();
    if(saved){preferences=currentKey().slice(124,130);preferencesChanged=false;}
    return saved;
  }
  function markPractice(job){
    if(!Number.isInteger(job)||job<0||job>=6)return false;
    practice|=1<<job;return save();
  }
  return {save,retry,status:()=>status,practice:()=>practice,markPractice};
}

(async function play() {
  /* SALVAGE */
  const screen = document.querySelector("#screen");
  const context = screen.getContext("2d", { alpha: false });
  const bytes = Uint8Array.from(atob(document.querySelector("#engine").textContent), c => c.charCodeAt(0));
  const { instance } = await WebAssembly.instantiate(bytes);
  const game = instance.exports;
  game.gh_init();

  // Keep only cleared areas. A blocked file:// storage API must never
  // prevent the standalone edition from starting or resuming in memory.
  const checkpointKey = "mandex.gh.wreck.v1";
  const areaCount = 1001;
  let checkpoint = 0;
  let canSave = true;
  function storedCheckpoint() {
    const value = Number(localStorage.getItem(checkpointKey));
    return Number.isInteger(value) && value >= 0 && value <= areaCount ? value : 0;
  }
  function restoreRun() {
    try {
      checkpoint = Math.max(checkpoint, storedCheckpoint());
    } catch {
      canSave = false;
    }
    if (checkpoint) game.gh_wreck_restore(checkpoint);
  }
  function saveRun() {
    const cleared = game.gh_wreck_progress();
    if (cleared <= checkpoint) return;
    checkpoint = cleared;
    // Another tab may already have advanced farther.
    try {
      if (canSave && storedCheckpoint() < cleared) localStorage.setItem(checkpointKey, String(cleared));
    } catch {
      canSave = false;
    }
  }
  restoreRun();
  const townKey = "mandex.gh.districts.v1";
  let townCheckpoint = Array(50).fill(0), townTotal = 0;
  function storedTown() {
    let a;
    try {a=JSON.parse(localStorage.getItem(townKey)||"null");}catch(e){if(e instanceof SyntaxError)a=null;else throw e;}
    const clean=Array.from({length:50},(_,i)=>Array.isArray(a)&&Number.isInteger(a[i])&&a[i]>=0&&a[i]<=(i===49?21:20)?a[i]:0);
    if(clean[49]===21&&clean.slice(0,49).reduce((n,v)=>n+v,0)!==980)clean[49]=20;
    return clean;
  }
  function restoreTown(){
    try { const a=storedTown();townCheckpoint=townCheckpoint.map((n,i)=>Math.max(n,a[i])); } catch {canSave=false;}
    for(let i=0;i<50;i++)game.gh_town_restore(i,townCheckpoint[i]);
    townTotal=game.gh_town_total();
  }
  function saveTown(){
    const total=game.gh_town_total();if(total<=townTotal)return;
    townTotal=total;for(let i=0;i<50;i++)townCheckpoint[i]=Math.max(townCheckpoint[i],game.gh_town_progress(i));
    try {if(canSave){const a=storedTown();localStorage.setItem(townKey,JSON.stringify(townCheckpoint.map((n,i)=>Math.max(n,a[i]))));}}catch{canSave=false;}
  }
  restoreTown();
  const campaignSave=campaignCheckpoint(game);
  const profileSave=profileCheckpoint(game);
  game.gh_profile_keep_on_restart();

  const frame = context.createImageData(screen.width, screen.height);
  const rgba = new Uint32Array(frame.data.buffer);
  const pixels = new Uint16Array(game.memory.buffer, game.gh_pixels(), rgba.length);
  const palette = new Uint32Array(32768);
  const channels = new Uint8Array(palette.buffer);
  for (let i = 0; i < palette.length; i++) {
    for (let channel = 0; channel < 3; channel++) {
      const five = (i >>> (channel * 5)) & 31;
      channels[4 * i + channel] = (five << 3) | (five >>> 2);
    }
    channels[4 * i + 3] = 255;
  }

  const caption = document.querySelector("#caption");
  const location = document.querySelector("#location");
  const series = document.querySelector(".series");
  const seriesTitle = series.textContent;
  const position = document.querySelector("#position");
  const ruler = document.querySelector(".rail");
  const buttons = [...document.querySelectorAll("[data-bit]")];
  const normalLabels = buttons.map(button => button.getAttribute("aria-label"));
  const directoryLabels = ["Previous contact", "Next contact", "Next district", "Back", "Accept"];
  const chooserLabels = ["Previous area", "Next area", "Next district", "Back", "Play"];
  const memory = new Uint8Array(game.memory.buffer);
  const decoder = new TextDecoder();
  let lastCaption = -1;
  let lastPrompt = -1;
  let lastLocation = -1;
  let lastPercent = -1;
  let lastBoard = -2;
  let lastArea = -1;
  let lastControl = -1, lastTown = -1, lastTownTotal = -1;
  let lastCampaign=-1,lastCampaignCursor=-1,lastCampaignSave=-1;
  // gh_wreck_controls() describes the action at Mandex's feet.
  const entrance = 1, pad = 2, drawing = 3, full = 4, airborne = 5, chooser = 6, finish = 7, straight = 8, lob = 9;
  function readText(ptr) {
    return ptr ? decoder.decode(memory.subarray(ptr, memory.indexOf(0, ptr))) : "";
  }
  function draw(force = false) {
    const board = game.gh_board_selection();
    // While the contact directory is open, the engine pauses world
    // changes. Only the selected record changes its static artwork.
    // Retain real simulation/input ticks and accessibility updates, but
    // do not rerasterize or upload the same 49,152 pixels every tick.
    const painted = force || board < 0 || board !== lastBoard;
    if (painted) {
      game.gh_draw();
      for (let i = 0; i < rgba.length; i++) rgba[i] = palette[pixels[i] & 32767];
      context.putImageData(frame, 0, 0);
    }
    const ptr = game.gh_caption();
    const prompt = game.gh_prompt();
    const area = game.gh_wreck_number();
    const control = game.gh_wreck_controls(), town = game.gh_town_mode();
    const total=game.gh_town_total();
    const campaign=game.gh_campaign_active(),cursor=game.gh_campaign_cursor();
    campaignSave.save();
    profileSave.save();
    const saved=game.gh_campaign_save_status();
    const campaignChanged=campaign!==lastCampaign||cursor!==lastCampaignCursor||saved!==lastCampaignSave;
    if (area || lastArea > 0) saveRun();
    if(town || lastTown>0)saveTown();
    if (ptr !== lastCaption || prompt !== lastPrompt || board !== lastBoard || area !== lastArea || town!==lastTown || total!==lastTownTotal || campaignChanged) {
      const cue = campaign ? `Campaign: ${game.gh_campaign_cleared()} of ${areaCount} properties and ${game.gh_campaign_missions()} of 6 missions complete.`
        : town ? `District jobs: ${total} of ${areaCount} delivered.` : area ? `Wreck Run, area ${area} of ${areaCount}.` : "";
      const gate=storyGate();
      const dispatch=control===entrance?"Use · Explore the city hub. Jump+Use · Arcade Wreck Run.":
        gate>=0 && salvage.storyAvailable()?"Use · Enter the next 3D story district.":readText(prompt);
      caption.textContent = [cue, readText(ptr), dispatch].filter(Boolean).join(" ");
      lastCaption = ptr;
      lastPrompt = prompt;
    }
    const name = game.gh_location_name();
    if (name !== lastLocation || area !== lastArea || town!==lastTown || total!==lastTownTotal || campaignChanged || (control === entrance) !== (lastControl === entrance)) {
      const district = readText(name);
      location.textContent = district;
      screen.setAttribute("aria-label", campaign?`Campaign, ${area?`property ${area}, `:""}${district}`:
        town ? `${district}, ${town===1?"district hub":`property ${area}`}` : area ? `Wreck Run, ${district}, area ${area}` : district);
      series.toggleAttribute("data-run", campaign || area > 0 || control === entrance);
      series.textContent = campaign ? `Campaign · ${game.gh_campaign_cleared()}/${areaCount} · ${game.gh_campaign_missions()}/6 missions`
        : town ? `District jobs · ${total}/${areaCount}` : area ? `Wreck Run · ${area}/${areaCount}`
        : control === entrance ? `Use · City hub / Jump+Use Wreck Run`
        : seriesTitle;
      lastLocation = name;
    }
    const percent = game.gh_route_percent();
    if (percent !== lastPercent) {
      position.style.left = percent + "%";
      ruler.setAttribute("aria-valuenow", percent);
      lastPercent = percent;
    }
    if ((board >= 0) !== (lastBoard >= 0) || control !== lastControl || campaignChanged) {
      const labels = board >= 0 ? directoryLabels : control === chooser ? chooserLabels : normalLabels;
      buttons.forEach((button, i) => {
        const use = button.dataset.bit === "16";
        const punch = button.dataset.bit === "8";
        const aiming = control === straight || control === lob;
        const label = campaign && !area && use ? (game.gh_campaign_complete()?"Hub":"Enter")
          : campaign && !area && punch ? "Hub"
          : aiming && i === 2 ? (control === straight ? "Lob" : "Low")
          : aiming && use ? "Let go"
          : punch && control === airborne ? "Dive" : use && control === full ? "Let go"
          : control === finish && use ? "Market" : control === finish && punch ? "Pick"
          : use && control === drawing ? "Hold" : labels[i];
        button.toggleAttribute("data-launch", use && control >= entrance && control <= full);
        button.toggleAttribute("data-full", use && (control === full || aiming));
        button.setAttribute("aria-label", use && control === pad ? "Use (hold to charge)" : label);
        const verb = button.querySelector(".verb");
        if (verb) verb.textContent = (board >= 0 || control === chooser) && i === 2 ? "District" : label;
      });
    }
    lastControl = control;
    lastTown=town;lastTownTotal=total;
    lastArea = area;
    lastBoard = board;
    lastCampaign=campaign;lastCampaignCursor=cursor;lastCampaignSave=saved;
    return painted;
  }
  // Repopulate a restored canvas even when the selected record is unchanged.
  screen.addEventListener("contextrestored",()=>draw(true));

  const storyState=new DataView(game.memory.buffer);
  function storyGate(){
    if(typeof game.gh_story_yard_dispatch==="function")return game.gh_story_yard_dispatch();
    const p=game.gh_state(),field=n=>storyState.getInt32(p+4*n,true);
    const chapter=field(35),area=game.gh_area(),prompt=readText(game.gh_prompt());
    if(chapter<2 || chapter>7 || !field(9) || field(1)!==159 || field(36))return -1;
    if(!prompt.startsWith("USE  Continue"))return -1;
    if(area===2 && field(34))return chapter-2;
    if(area===3 && field(44) && field(40)===chapter)return chapter-2;
    return -1;
  }
  function advanceStory(job){
    if(storyGate()!==job)return;
    game.gh_step(0);game.gh_step(16);game.gh_step(0);
    sampled=0;draw(true);
  }
  function campaignInfo(){
    const saved=game.gh_campaign_save_status(),profile=profileSave.status();
    const failed=saved===2||profile===2;
    return {cursor:game.gh_campaign_cursor(),levels:game.gh_campaign_cleared(),
      missions:game.gh_campaign_missions(),level:game.gh_campaign_level(),complete:!!game.gh_campaign_complete(),
      practice:profileSave.practice(),
      title:readText(game.gh_campaign_title()),brief:readText(game.gh_campaign_brief()),
      failed,
      save:failed?"Some progress is not saved. Retry at dispatch; keep this tab open.":
        saved===1&&profile===1?"Campaign and discoveries saved.":"Progress stays in this tab."};
  }
  function openHub(){
    campaignSave.save();
    profileSave.save();
    if(game.gh_campaign_active())game.gh_campaign_suspend();
    clear();sampled=0;draw(true);
    salvage.enterHub();
  }
  function resumeCampaign(){
    clear();sampled=0;
    game.gh_campaign_resume();
    campaignSave.save();draw(true);
    screen.focus({preventScroll:true});
  }
  function launchCampaign(job){
    if(!game.gh_campaign_begin_job(job))return false;
    clear();sampled=0;
    // A renderer failure remains on the pending mission until the player
    // chooses a return. It never falls through to a core Use action.
    salvage.enterCampaign(job);
    return true;
  }
  const salvage=midnightSalvage(clear,advanceStory,{
    info:campaignInfo,hub:openHub,start:resumeCampaign,continue:resumeCampaign,
    complete(job){
      if(!game.gh_campaign_complete_job(job))return false;
      campaignSave.save();
      return true;
    },
    completePractice:job=>profileSave.markPractice(job),
    leave:openHub,
    retry:()=>{const campaign=campaignSave.retry(),profile=profileSave.retry();return campaign&&profile;},
    unavailable(){game.gh_campaign_suspend();clear();sampled=0;draw(true);screen.focus({preventScroll:true});},
    districts(){clear();sampled=0;game.gh_hub_districts();draw(true);screen.focus({preventScroll:true});},
    original(){clear();sampled=0;draw(true);screen.focus({preventScroll:true});}
  });
  const restartDialog = document.querySelector("#restart-dialog");
  const pauseDialog = document.querySelector("#pause-dialog");
  const keys = { ArrowLeft: 1, KeyA: 1, ArrowRight: 2, KeyD: 2, Space: 4, KeyX: 8, KeyE: 16 };
  const inputs = new Map();
  const presses = new Map();
  let held = 0;
  let sampled = 0;
  let restartPending = false;
  let previous = null;
  let elapsed = 0;
  const meter = document.querySelector("#performance-meter");
  const meterToggle = document.querySelector("#show-performance");
  let meterTime=0,meterSteps=0,meterDraws=0,meterCPU=0;
  let meterReading="Measuring...";
  meterToggle.addEventListener("change",()=>{
    meter.hidden=!meterToggle.checked;
    meter.textContent=meterReading;
  });
  function resetMeterWindow(){meterTime=meterSteps=meterDraws=meterCPU=0;}

  function updateHeld() {
    held = 0;
    for (const bit of inputs.values()) held |= bit;
    for (const button of buttons) button.toggleAttribute("data-held", !!(held & Number(button.dataset.bit)));
  }

  function queuePress(bit) {
    if (!(held & bit)) presses.set(bit, (presses.get(bit) || 0) + 1);
  }

  function sampleButtons() {
    if (restartPending) {
      restartPending = false;
      sampled = 0;
      return 32;
    }
    let next = held;
    for (const [bit, count] of presses) {
      // The core detects rising edges. Deliver a release tick between taps
      // even when the browser reports several presses within a single frame.
      if (sampled & bit) {
        next &= ~bit;
      } else {
        next |= bit;
        if (count === 1) presses.delete(bit);
        else presses.set(bit, count - 1);
      }
    }
    sampled = next;
    return next;
  }

  function press(source, bit) {
    if (inputs.has(source)) return;
    inputs.set(source, bit);
    queuePress(bit);
    updateHeld();
  }

  function release(source) {
    if (inputs.delete(source)) updateHeld();
  }

  function clear() {
    inputs.clear();
    presses.clear();
    updateHeld();
    elapsed = 0;
    previous = null;
    resetMeterWindow();
  }

  for (const button of buttons) {
    const bit = Number(button.dataset.bit);
    button.addEventListener("pointerdown", event => {
      if (event.button !== 0) return;
      event.preventDefault();
      button.setPointerCapture(event.pointerId);
      press(event.pointerId, bit);
    });
    for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) {
      button.addEventListener(type, event => release(event.pointerId));
    }
    // Enter and Space on a focused touch control can be held just like a pointer.
    button.addEventListener("keydown", event => {
      if (!["Space", "Enter"].includes(event.code)) return;
      event.preventDefault();
      if (!event.repeat) press(event.code, bit);
    });
    // A tap can also emit a zero-detail click after pointerup. It is
    // already queued, unlike an activation from assistive technology.
    button.addEventListener("click", event => {
      if (event.detail === 0 && !event.pointerType) queuePress(bit);
    });
    button.addEventListener("contextmenu", event => event.preventDefault());
  }
  window.addEventListener("keydown", event => {
    if (salvage.active() || event.defaultPrevented || restartDialog.open || pauseDialog.open ||
        event.metaKey || event.ctrlKey || event.altKey) return;
    if (event.code === "Escape") {
      event.preventDefault();
      if (!event.repeat) pause();
      return;
    }
    const bit = keys[event.code];
    if (!bit) return;
    if (event.target.closest?.("button") && ["Space", "Enter"].includes(event.code)) return;
    event.preventDefault();
    if (!event.repeat) press(event.code, bit);
  });
  window.addEventListener("keyup", event => release(event.code));
  window.addEventListener("blur", clear);
  window.addEventListener("pagehide", clear);
  document.addEventListener("visibilitychange", clear);

  function show(dialog) {
    clear();
    dialog.returnValue = "";
    dialog.showModal();
  }

  function pause() {
    const directory = game.gh_board_selection() >= 0;
    const run = game.gh_wreck_number();
    const control = game.gh_wreck_controls();
    document.querySelector("#paused-location").textContent =
      run ? `${game.gh_town_mode()===2?"Property":"Wreck Run"} ${run} · ${location.textContent}` : location.textContent;
    let labels = ["Walk", "Jump", "Punch", "Use / talk"];
    let tip = "Use opens doors, climbs ladders and starts conversations.";
    if (directory) {
      labels = ["Browse contacts", "Next district", "Back", "Accept assignment"];
      tip = "Jump + Right finds unfinished work. Jump + Left finds unclaimed rewards.";
    } else if (control === chooser) {
      labels = ["Pick an area", "Next district", "Back", "Play"];
      tip = "Hold a direction to skip ahead. Your checkpoint advances when you clear the next area in order.";
    } else if (control === finish) {
      labels = ["—", "—", "Pick another area", "Return to the market"];
      tip = "The cart made it through the final arch!";
    } else if (game.gh_town_mode()===1) {
      tip = "Walk to a named street and press Use. Recover one permit from each street to open the next district. Jump+Use at a door replays its first property.";
    } else if (run) {
      labels = ["Run / steer", "Jump", "Hold to punch / tap to dive", "Hold, then release to launch"];
      tip = game.gh_town_mode()===2 ? "Break the supports, scare off the guard, recover the permit and cross the right gate to deliver it. Use the left arch to abandon the job." : "Break the gold supports and run through the right gate. Off a pad, hold Punch and press Use to winch a support. While holding Use, tap Jump to swap high and low. Release Use to throw. Use alone rushes for 8 parts. Use the left arch to return.";
    } else if (game.gh_area() === 3) {
      tip = "Hold Jump in midair and press Punch to slam down.";
    } else if (game.gh_area() === 0) {
      tip = "Use at the sign enters the city hub. Visit dispatch for the campaign and practice jobs. Jump+Use resumes arcade Wreck Run. Walk right for the original story.";
    }
    if(game.gh_campaign_active()){
      if(!run){labels=["—","—","Return to hub",game.gh_campaign_complete()?"Return to hub":"Enter mission"];}
      tip=readText(game.gh_campaign_brief());
    }
    ["move", "jump", "punch", "use"].forEach((id, i) => {
      document.querySelector(`#${id}-help`).textContent = labels[i];
    });
    document.querySelector("#field-tip").textContent = tip;
    const status = document.querySelector("#checkpoint");
    const campaign=campaignInfo();
    status.hidden = false;
    status.textContent = game.gh_campaign_active()||campaign.cursor?
      `Campaign · ${campaign.levels} of ${areaCount} properties · ${campaign.missions} of 6 missions. ${campaign.save}`:
      (game.gh_town_mode() ? `District permits · ${game.gh_town_total()} of ${areaCount} delivered. ` :
        run||game.gh_wreck_progress()?`Wreck Run · ${game.gh_wreck_progress()} of ${areaCount} cleared. `:"") + campaign.save;
    show(pauseDialog);
  }
  document.querySelector("#pause").addEventListener("click", pause);
  document.querySelector("#restart").addEventListener("click", () => {
    const campaign=game.gh_campaign_active();
    document.querySelector("#restart-title").textContent=campaign?"Retry this encounter?":"Restart this visit?";
    document.querySelector("#restart-detail").textContent=campaign?
      "Rebuild the current property or return to the pending mission. Every completed campaign encounter stays saved.":
      "Return to the market entrance and replay unfinished work. You keep earned discoveries, story and contact records, campaign progress, arcade checkpoints and district permits.";
    show(restartDialog);
  });
  document.querySelector("#return-hub").addEventListener("click",()=>{pauseDialog.close();openHub();});
  for (const dialog of [restartDialog, pauseDialog]) {
    dialog.addEventListener("close", () => {
      clear();
      if (dialog === restartDialog && dialog.returnValue === "restart") restartPending = true;
      // Native focus restoration precedes the queued close event. A player
      // may already have tabbed to the other control in that interval.
      const opener = document.querySelector(dialog === restartDialog ? "#restart" : "#pause");
      const active = document.activeElement;
      if (active === opener || active === document.body || dialog.contains(active)) {
        screen.focus({ preventScroll: true });
      }
    });
  }

  const step=1000/60,maxSteps=4;
  function animate(now) {
    if (salvage.active()) {
      if (!document.hidden) salvage.frame(previous===null?0:Math.max(0,now-previous));
    } else if (!document.hidden && !restartDialog.open && !pauseDialog.open) {
      const raw=previous===null?0:Math.max(0,now-previous);
      const start=performance.now();
      elapsed=Math.min(maxSteps*step,elapsed+raw);
      const steps=Math.min(maxSteps,Math.floor((elapsed+1e-7)/step));
      for(let i=0;i<steps;i++){
        const priorSample = sampled;
        const buttons = sampleButtons();
        const freshUse=(buttons&16)&&!(priorSample&16)&&!(buttons&(4|8|32));
        const campaignBefore=game.gh_campaign_active();
        const campaignJob=game.gh_campaign_job();
        if(freshUse&&campaignJob>=0){
          launchCampaign(campaignJob);elapsed=0;break;
        }
        if(freshUse&&!campaignBefore&&game.gh_wreck_controls()===entrance){
          openHub();elapsed=0;break;
        }
        const gate=(buttons&16) && !(buttons&(4|8|32))?storyGate():-1;
        if(gate>=0 && salvage.enterStory(gate)){
          // The intercepted action never reached gh_step. Keep the latch
          // synchronized with the last action actually consumed by the core.
          sampled=priorSample;elapsed=0;break;
        }
        game.gh_step(buttons);
        if (buttons === 32) {
          restoreRun();restoreTown();
          if(!game.gh_campaign_active())campaignSave.restore();
        }
        if(campaignBefore&&!game.gh_campaign_active()){
          openHub();elapsed=0;break;
        }
        if(campaignBefore&&campaignJob<0&&game.gh_campaign_job()>=0){
          clear();sampled=0;elapsed=0;break;
        }
      }
      elapsed=Math.max(0,elapsed-steps*step);
      const painted=steps>0&&!salvage.active()&&draw();
      if(raw>250)resetMeterWindow();
      else if(raw>0){
        meterTime+=raw;meterSteps+=steps;meterDraws+=painted?1:0;
        meterCPU+=performance.now()-start;
        if(meterTime>=1000-1e-7){
          const fps=Math.round(meterDraws*1000/meterTime),sps=Math.round(meterSteps*1000/meterTime);
          const cpu=(meterCPU/Math.max(1,meterDraws)).toFixed(1);
          meterReading=fps+" FPS"+(lastBoard>=0&&!fps?" (static)":"")+" · "+sps+" SPS · "+cpu+" ms CPU/frame";
          if(!meter.hidden)meter.textContent=meterReading;
          resetMeterWindow();
        }
      }
    }
    previous=now;
    requestAnimationFrame(animate);
  }
  draw();
  if (window.location.hash==="#salvage") salvage.enter();
  document.querySelector("main").dataset.ready = "true";
  requestAnimationFrame(animate);
})().catch(error => {
  const alert = document.querySelector("#error");
  alert.textContent = "The game could not start. Open this file in a browser with WebAssembly and Canvas support.";
  alert.hidden = false;
  console.error(error);
});
