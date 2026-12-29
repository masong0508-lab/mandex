// Rendering adaptation never changes the fixed simulation clock or the
// player's chosen population and physics settings.
function yardPerformance(mode=0,mobile=false){
  const q={mode:-1,tier:2,scale:1};
  let poor=0,good=0;
  q.configure=value=>{
    value=Number.isInteger(+value)?Math.max(0,Math.min(3,+value)):0;
    if(value===q.mode)return;
    q.mode=value;q.tier=value?value-1:mobile?1:2;
    q.scale=q.tier===2?1:.9;poor=good=0;
  };
  q.sample=(fps,cpu=0)=>{
    if(!Number.isFinite(fps)||fps<=0)return;
    const slow=fps<53||cpu>19,fast=fps>=58&&cpu<13;
    if(slow){
      poor++;good=0;
      q.scale=Math.max(.55,q.scale*.88);
      if(!q.mode&&q.tier>0&&poor>=2&&q.scale<=.72){
        q.tier--;q.scale=.88;poor=0;
      }
    }else if(fast){
      poor=0;good++;
      if(good>=3){
        q.scale=Math.min(1,q.scale+.045);
        if(!q.mode&&q.scale>=.999&&q.tier<2&&good>=9){
          q.tier++;q.scale=.84;good=0;
        }
      }
    }else{poor=good=0;}
  };
  q.configure(mode);return q;
}

function midnightSalvage(clearCampaign,onStoryComplete,campaign) {
  let storyJob=-1,storyUnavailable=false;
  let campaignJob=-1,campaignEarned=false,campaignReported=false,hub=false,hubTalk=0;
  const storyBriefs=[
    "Ferry clearance: bring down the stranded tram and unsafe Crown Tower.",
    "Supply route: guide the express cargo into the depot.",
    "Foundry repair: ring both signal bells to restore the route.",
    "Dock clearance: remove both rows of unstable slabs and the warehouse.",
    "Commercial district: dismantle the two condemned arcade towers.",
    "Rail corridor: clear the three marked freight cars."];
  let jumpQueue=0,jumpSample=false;
  const pendingKeys=new Set();
  const motionKeys=new Set(["KeyW","KeyA","KeyS","KeyD","ArrowLeft","ArrowRight","ArrowUp","ArrowDown"]);
  const byId=id=>document.getElementById(id);
  const section=byId("salvage"),main=document.querySelector("main");
  const board=byId("job-board");
  const hubBoard=byId("hub-board"),dispatch={x:0,y:2.2,z:-10};
  const residentNames=["Ada","Leon","Mina","Jules","Rosa","Theo","Sam","Inez"];
  let cleared=campaign.info().practice||0,tools=false;
  const optionIds=["corner-model","impact-view","yard-hints","yard-meter","yard-bump"];
  const prefsKey="mandex.gh.yard.display.v1";
  const saved=(()=>{try{return localStorage.getItem(prefsKey)||"";}catch{return "";}})();
  let inheritMeter=!saved;
  for(const [i,id] of optionIds.entries()){
    const input=byId(id);
    if(saved[i])input.checked=saved[i]==="1";
    input.onchange=()=>{
      inheritMeter=false;
      try{localStorage.setItem(prefsKey,optionIds.map(name=>byId(name).checked?"1":"0").join(""));}catch{}
      displayOptions();
    };
  }
  const populationKeys={pedestrians:"yard-pedestrians",enemies:"yard-enemies",detail:"yard-person-detail",ragdoll:"yard-ragdolls",multiplier:"yard-population-scale",ragdollCapacity:"yard-ragdoll-capacity"};
  const crowdKey="mandex.gh.population.v1";
  let crowdPrefs={};
  try{crowdPrefs=JSON.parse(localStorage.getItem(crowdKey)||"{}")||{};}catch{}
  for(const [key,id] of Object.entries(populationKeys)){
    const input=byId(id);
    if(Number.isInteger(crowdPrefs[key])&&Array.from(input.options).some(o=>+o.value===crowdPrefs[key]))input.value=String(crowdPrefs[key]);
    input.onchange=()=>{
      crowdPrefs=Object.fromEntries(Object.entries(populationKeys).map(([k,i])=>[k,+byId(i).value]));
      try{localStorage.setItem(crowdKey,JSON.stringify(crowdPrefs));}catch{}
      displayOptions();
    };
  }
  function displayOptions(){
    if(!world)return;
    world.population.configure(Object.fromEntries(Object.entries(populationKeys).map(([k,i])=>[k,+byId(i).value])));
    const pop=world.population.stats();
    write("yard-population-count",pop.total.toLocaleString()+" residents / "+pop.enemies.toLocaleString()+" patrols / "+pop.ragdollBudget+" articulated bodies maximum.");
    world.renderTier=perf.tier;
    world.showModel=byId("corner-model").checked;
    world.bump=byId("yard-bump").checked;
    world.impactView=byId("impact-view").checked;
    section.toggleAttribute("data-quiet",!byId("yard-hints").checked);
    if(!byId("yard-meter").checked)write("salvage-fps","");
    dirty=true;
  }
  const views=["jobs","options","guide"];
  function menuPage(page){
    if(hub&&page==="jobs")page="options";
    for(const name of views){
      byId("yard-"+name).hidden=page!==name;
      byId("view-"+name).setAttribute("aria-pressed",String(page===name));
    }
    if(page==="jobs" && world)brief(world.job);
    if(page==="options"&&world)displayOptions();
    board.scrollTop=0;
  }
  for(const name of views)byId("view-"+name).onclick=()=>menuPage(name);
  const tips={"Body sling":"",Beans:"Tap again for a fart jet",Towel:"Glide with stronger air steering",
    Splat:"Wide goo splash on landing",Turbo:"Launch 35% faster",Quake:"Dive for a harder quake",
    Breaker:"Punch through the first wall",Burp:"Tap again to burp in flight","Air valve":"Inflate for a wider hit"};
  const keys=new Set(),holds=new Map();
  let canvas,render,world,hubWorld,audio,noise,lastSound=0,drag=null,stick=null;
  let strafeStick=0,walkStick=0,elapsed=0,frames=0,interval=0,workMs=0,dirty=true;
  const reduced=matchMedia("(prefers-reduced-motion: reduce)");
  const coarse=matchMedia("(pointer:coarse)");
  const profileInput=byId("yard-performance");
  const profileKey="mandex.gh.performance.v1";
  try{const saved=localStorage.getItem(profileKey);if(["0","1","2","3"].includes(saved))profileInput.value=saved;}catch{}
  const perf=yardPerformance(+profileInput.value,coarse.matches);
  profileInput.onchange=()=>{
    perf.configure(+profileInput.value);
    try{localStorage.setItem(profileKey,profileInput.value);}catch{}
    displayOptions();
  };
  const active=()=>!section.hidden;
  function sound(name) {
    if(!audio)return;
    const now=audio.currentTime;
    if(name==="crack" && now-lastSound<.07)return;
    lastSound=now;
    const bell=name==="low" || name==="high";
    const special=name==="jet" || name==="belch" || name==="goo";
    const tone=bell || special || name==="win" || name==="pull";
    const length=bell?1.6:name==="rumble"?1.05:tone?.41:.24;
    const gain=audio.createGain();
    gain.gain.setValueAtTime(.0001,now);
    gain.gain.exponentialRampToValueAtTime(tone?.085:.42,now+.008);
    gain.gain.exponentialRampToValueAtTime(.0001,now+length);
    gain.connect(audio.destination);
    if(bell){
      for(const ratio of [1,2.39,3.11]){
        const osc=audio.createOscillator(),partial=audio.createGain();
        osc.frequency.value=(name==="low"?294:440)*ratio;
        partial.gain.value=1/ratio;
        osc.connect(partial);partial.connect(gain);osc.start(now);osc.stop(now+length);
      }
    }else if(special){
      const osc=audio.createOscillator();
      osc.type=name==="goo"?"triangle":"sawtooth";
      const hz=name==="goo"?420:name==="jet"?78:185;
      osc.frequency.setValueAtTime(hz,now);
      for(let i=1;i<=12;i++){
        const target=name==="jet"?hz+i*7:hz*(1-i*.06);
        osc.frequency.linearRampToValueAtTime(target*(i%2?1.2:.83),now+length*i/12);
      }
      osc.connect(gain);osc.start(now);osc.stop(now+length);
    }else if(tone){
      const osc=audio.createOscillator();
      osc.frequency.value=name==="win"?440:145;
      osc.frequency.exponentialRampToValueAtTime(osc.frequency.value*2,now+length);
      osc.connect(gain);osc.start(now);osc.stop(now+length);
    }else{
      const source=audio.createBufferSource(),filter=audio.createBiquadFilter();
      source.buffer=noise;
      filter.frequency.value=name==="rumble"?240:name==="crack"?3000:1250;
      filter.frequency.exponentialRampToValueAtTime(65,now+length);
      source.connect(filter);filter.connect(gain);source.start(now);source.stop(now+length);
    }
  }
  function enableSound() {
    if(!window.AudioContext)return;
    if(!audio){
      audio=new AudioContext();
      noise=audio.createBuffer(1,Math.ceil(audio.sampleRate*1.2),audio.sampleRate);
      const samples=noise.getChannelData(0);
      for(let i=0;i<samples.length;i++)samples[i]=Math.random()*2-1;
    }
    if(audio.state==="suspended")audio.resume().catch(()=>{});
  }
  function resetInput() {
    keys.clear();holds.clear();pendingKeys.clear();jumpQueue=0;jumpSample=false;drag=stick=null;
    strafeStick=walkStick=elapsed=frames=interval=workMs=0;
    write("salvage-fps","");
    byId("stick").firstElementChild.style.transform="";
    if(world)world.release(true);
  }
  const jobs=["night-job","day-job","foundry-job","docks-job","arcade-job","rush-job"].map(byId);
  const tipsByJob=[
    "Launch straight at the tram. Once it drops, aim low at Crown Tower.",
    "Watch the teal car and time your launch as it crosses the depot.",
    "Aim at each hanging bell. Listen for two different notes.",
    "Hit the front slab of each row. Let the rest fall like dominoes.",
    "Start low on either tower, then turn to face the other one.",
    "Break the supports first. Stay to watch all three gold cars fall."
  ];
  function brief(job){
    write("brief-job",jobs[job].querySelector("strong").textContent);
    write("brief-tip",tipsByJob[job]);
  }
  const stamps=jobs.map((card,job)=>{
    card.onfocus=()=>brief(job);
    card.onpointerenter=e=>{if(e.pointerType==="mouse")brief(job);};
    const stamp=document.createElement("i");
    byId("punches").append(stamp);
    return stamp;
  });
  function applyKit(){
    world.tools=tools;
    byId("power3d").hidden=tools;
    write("pulse3d",tools?"Pulse":"Punch");
    write("strike-key",tools?"Pulse":"Punch");
    write("sling-key",tools?"Hold to pull · Release to throw":"Charge · Release to fly");
    dirty=true;
  }
  function rebuild(job=world?.job??0,returning=false) {
    if(campaignJob>=0&&job!==campaignJob||storyJob>=0&&job!==storyJob)return;
    resetInput();hubTalk=0;game.gh_sling_reset();
    // Travel pauses the actual city, including its finite parts and reward
    // ledger. Only an explicit Rebuild replaces that session's hub inventory.
    const retained=hub&&returning&&hubWorld;
    world=retained||salvageYard(sound,job,hub);
    if(hub){if(!retained)world.player.pitch=0;hubWorld=world;}
    applyKit();displayOptions();
    byId("next-job").hidden=!campaignEarned;
    write("job-ticket",hub?"Midnight Market / City hub":
      (campaignJob>=0?"Campaign / ":storyJob>=0?"Chapter "+(storyJob+3)+" / ":"Practice / ")+jobs[job].querySelector("strong").textContent);
    write("next-job",campaignJob>=0?"Continue campaign →":storyJob>=0?"Continue story →":"Next job →");
    write("menu-next",campaignJob>=0?"Continue campaign →":storyJob>=0?"Continue story →":"Next job →");
    section.toggleAttribute("data-dawn",world.daylight);
    const extra=byId("tally").children[2];
    extra.hidden=!world.rush;
    extra.classList.remove("won");
    section.toggleAttribute("data-foundry",world.foundry);
    section.toggleAttribute("data-docks",world.docks);
    dirty=true;canvas.focus({preventScroll:true});
  }
  function closeOverlay(){
    if(board.open)board.close();
    if(hubBoard.open)hubBoard.close();
    resetInput();clearCampaign();section.hidden=true;main.inert=false;
    if(audio)audio.suspend().catch(()=>{});
  }
  function exit(original=false) {
    const completed=storyJob>=0 && world?.finished?storyJob:-1;
    const wasStory=storyJob>=0,wasCampaign=campaignJob>=0,wasHub=hub;
    closeOverlay();storyJob=campaignJob=-1;hub=false;
    if(completed>=0)onStoryComplete(completed);
    else if(wasCampaign){
      if(original)campaign.unavailable();else campaign.leave();
    }else if(!wasStory&&!wasHub&&!original){campaign.hub();}
    else if(!wasStory){campaign.original();}
    byId("screen").focus({preventScroll:true});
  }
  function fail(error) {
    console.warn(error.message);
    render=null;if(storyJob>=0)storyUnavailable=true;byId("salvage-error").hidden=false;byId("salvage-hud").hidden=true;
    write("salvage-error-message",campaignJob>=0?
      "This mission needs WebGL 2. Your campaign checkpoint is kept; return to the original story and resume when 3D is available.":
      "The city and its 3D jobs need WebGL 2. The original story and arcade remain available.");
    write("go-back","Return to the original story");
    byId("go-back").focus();
  }
  function enter(job=0,story=false,mode="practice") {
    if(active())return false;
    if(story && storyUnavailable)return false;
    storyJob=story?job:-1;
    campaignJob=mode==="campaign"?job:-1;campaignEarned=campaignReported=false;hub=mode==="hub";
    section.toggleAttribute("data-hub",hub);
    section.toggleAttribute("data-campaign",campaignJob>=0);
    section.setAttribute("aria-label",hub?"Midnight Market city hub":campaignJob>=0?"Campaign mission":"Wreck Run 3D");
    byId("hub-use").hidden=!hub;
    byId("hub-dialogue").hidden=true;
    byId("yard-save").hidden=!hub&&campaignJob<0;
    byId("view-jobs").hidden=hub;
    write("jobs",hub?"Options":"Menu");
    write("menu-leave",hub?"‹ Original story":story?"‹ Story":"‹ City hub");
    byId("leave").setAttribute("aria-label",hub?"Return to original story":story?"Return to story":"Return to city hub");
    byId("leave").title=byId("leave").getAttribute("aria-label");
    if(inheritMeter)byId("yard-meter").checked=byId("show-performance").checked;
    clearCampaign();main.inert=true;section.hidden=false;
    byId("salvage-error").hidden=true;byId("salvage-hud").hidden=false;
    if(!canvas){
      canvas=document.createElement("canvas");
      canvas.setAttribute("aria-label","First-person salvage yard. Drag or use arrow keys to look.");
      canvas.tabIndex=0;
      byId("yard").appendChild(canvas);
      attachLook();
      canvas.addEventListener("webglcontextlost",e=>{
        e.preventDefault();render=null;
        if(active())exit();
      });
    }
    try {
      if(!render)render=marketRenderer(canvas);
      rebuild(job,true);
      render(world,perf.scale,reduced.matches);hud();
      if(story){write("order",storyBriefs[job]);enableSound();}
      else if(campaignJob>=0){write("order",campaign.info().brief);enableSound();}
      else if(!hub)showJobs();
    }catch(e){fail(e);}
    return true;
  }
  function look(dx,dy) {
    const p=world.player;
    if(dx || dy)world.cutaway=0;
    p.yaw+=dx;
    p.pitch=Math.max(-1.3,Math.min(1.35,p.pitch+dy));
  }
  function attachLook() {
    canvas.oncontextmenu=e=>e.preventDefault();
    canvas.onpointerdown=e=>{
      if(!render)return;
      e.preventDefault();canvas.setPointerCapture(e.pointerId);
      canvas.focus({preventScroll:true});enableSound();
      if(e.button===2){const already=grip();holds.set(e.pointerId,"grab");if(!already)world.grab();}
      if(!drag)drag={id:e.pointerId,x:e.clientX,y:e.clientY,moved:false};
    };
    canvas.onpointermove=e=>{
      if(drag?.id!==e.pointerId)return;
      const x=e.clientX-drag.x,y=e.clientY-drag.y;
      if(!drag.moved && Math.hypot(x,y)<3)return;
      const speed=2/Math.min(680,canvas.clientHeight);
      look(x*speed,-y*speed);dirty=true;
      drag.x=e.clientX;drag.y=e.clientY;drag.moved=true;
    };
    canvas.onpointerup=e=>{
      if(drag?.id===e.pointerId && !drag.moved && e.button===0)world.pulse();
    };
  }
  byId("rebuild").onclick=()=>rebuild();
  function showJobs() {
    cleared|=campaign.info().practice||0;
    resetInput();
    menuPage(hub?"options":"jobs");
    board.toggleAttribute("data-hub-menu",hub);
    write("board-label",hub?"City":"Wreck Run");
    write("board-kind",hub?"Hub":"3D");
    byId("menu-resume").textContent=hub?"Return to street":(world.time?"Resume":"Play")+" 0"+(world.job+1);
    byId("menu-next").hidden=hub||!(campaignJob>=0?campaignEarned:world.finished);
    byId("menu-rebuild").hidden=!world.time;
    byId("job-count").textContent=jobs.filter((_,i)=>cleared&(1<<i)).length+" / "+jobs.length+" cleared";
    for(const [job,card] of jobs.entries()){
      card.disabled=hub||(storyJob>=0&&storyJob!==job)||(campaignJob>=0&&campaignJob!==job);
      card.toggleAttribute("data-current",world.job===job);
      card.toggleAttribute("data-won",!!(cleared&(1<<job)));
      const status=cleared&(1<<job)?"✓  Cleared  ·  ":"";
      card.querySelector("b").textContent=status+(world.job===job?(world.time?"Resume":"Play  →"):"Start job  →");
    }
    stamps.forEach((stamp,i)=>stamp.classList.toggle("won",!!(cleared&(1<<i))));
    const unlocked=cleared!==0||campaign.info().missions>0;
    const kit=byId("switch-kit");
    kit.disabled=!unlocked || world.flying;
    write("switch-kit",!unlocked?"Winch locked":tools?"Use Mandex":"Equip winch");
    write("kit-info",campaignJob>=0?campaign.info().brief+" "+campaign.info().save:
      storyJob>=0?storyBriefs[storyJob]:!unlocked?"Clear any job to unlock the winch and pulse.":world.flying?
      "Land before changing kit.":"Switching jobs restores your powers. Your campaign stays paused.");
    board.showModal();
    brief(world.job);
    if(hub)byId("view-options").focus({preventScroll:true});
    else{jobs[world.job].focus({preventScroll:true});if(world.job)jobs[world.job].scrollIntoView({block:"nearest"});}
  }
  board.addEventListener("keydown",e=>{
    if(e.altKey || e.metaKey || e.ctrlKey)return;
    const current=jobs.indexOf(e.target);
    if(current<0 || !e.key.startsWith("Arrow"))return;
    const columns=jobs.filter(job=>job.offsetTop===jobs[0].offsetTop).length;
    const delta={ArrowRight:1,ArrowLeft:-1,ArrowDown:columns,ArrowUp:-columns};
    const next=jobs[(current+delta[e.key]+jobs.length)%jobs.length];
    e.preventDefault();
    if(next.disabled)return;
    next.focus({preventScroll:true});
    next.scrollIntoView({block:"nearest"});
  });
  byId("jobs").onclick=showJobs;
  byId("switch-kit").onclick=()=>{
    if(!(cleared||campaign.info().missions>0)||world.flying)return;
    tools=!tools;applyKit();board.close();
  };
  byId("power3d").onclick=()=>{enableSound();world.cycle();canvas.focus({preventScroll:true});};
  byId("menu-leave").onclick=()=>exit();
  byId("menu-rebuild").onclick=()=>{board.close();rebuild();};
  byId("next-job").onclick=byId("menu-next").onclick=()=>{
    if(campaignJob>=0){
      if(!campaignEarned)return;
      closeOverlay();campaignJob=-1;hub=false;campaign.continue();return;
    }
    if(hub||!world.finished)return;
    if(storyJob>=0){exit();return;}
    if(board.open)board.close();
    rebuild((world.job+1)%jobs.length);
  };
  byId("menu-resume").onclick=byId("resume-job").onclick=()=>board.close();
  for(const [job,card] of jobs.entries()){
    card.onclick=()=>{
      if(hub||storyJob>=0&&storyJob!==job||campaignJob>=0&&campaignJob!==job)return;
      board.close();
      if(world.job!==job)rebuild(job);
    };
  }
  board.onclose=()=>{if(active())canvas.focus({preventScroll:true});};
  byId("leave").onclick=()=>exit();
  byId("go-back").onclick=()=>exit(true);
  function hubTarget(){
    if(!hub||!world||world.flying||world.charging)return null;
    const p=world.player;
    if(Math.abs(p.y-1.86)<.2&&Math.abs(p.vy||0)<.2&&Math.hypot(p.x-dispatch.x,p.z-dispatch.z)<=3.5)
      return {dispatch:true};
    let target=null,nearest=3;
    for(const person of world.population.visible){
      if(person.enemy||person.state==="down"||Math.abs(person.y-(p.y-1.86))>1)continue;
      const dx=person.x-p.x,dz=person.z-p.z,d=Math.hypot(dx,dz);
      if(d>nearest||(dx*Math.sin(p.yaw)+dz*Math.cos(p.yaw))/Math.max(.01,d)<.45)continue;
      if(!world.population.canSee(person,p,d))continue;
      target=person;nearest=d;
    }
    return target;
  }
  function updateDispatch(){
    const info=campaign.info();
    write("campaign-label",info.complete?"Campaign ending":info.cursor?"Continue campaign":"Start campaign");
    write("hub-campaign-progress",info.levels.toLocaleString()+" / 1,001 properties · "+info.missions+" / 6 missions");
    write("hub-campaign-next",(info.level?"Property "+info.level+" · ":"")+info.title+". "+info.brief);
    write("hub-campaign-save",info.save);
    byId("hub-retry-save").hidden=!info.failed;
  }
  function useHub(){
    if(!hub||!render||board.open||hubBoard.open)return;
    const target=hubTarget();
    if(!target)return;
    resetInput();
    if(target.dispatch){
      updateDispatch();hubBoard.showModal();byId("campaign-entry").focus();return;
    }
    const name=residentNames[target.id%residentNames.length],info=campaign.info();
    const frightened=target.alarm||target.evading||target.brace;
    const lines=["The stairs are open. Try the rooms above the shops.",
      "Dispatch has the route. Walk up to the sign at the south end of the street.",
      "Every room has its own stock. Once it is broken, it stays broken until a rebuild.",
      "The workshops and apartments are open. Take a look around."];
    write("hub-dialogue",name+": "+(frightened?"Mind the falling masonry! Give us a little room to get clear.":
      info.complete?"The deliveries made it. The city can finally sit down to dinner.":lines[target.id%lines.length]));
    hubTalk=6;byId("hub-dialogue").hidden=false;dirty=true;
  }
  byId("hub-use").onclick=useHub;
  function chooseHub(action){
    if(!hub)return;
    closeOverlay();hub=false;storyJob=campaignJob=-1;
    if(action==="practice")enter();
    else campaign[action]();
  }
  byId("campaign-entry").onclick=()=>chooseHub("start");
  byId("hub-original").onclick=()=>chooseHub("original");
  byId("hub-practice").onclick=()=>chooseHub("practice");
  byId("hub-districts").onclick=()=>chooseHub("districts");
  byId("hub-explore").onclick=()=>hubBoard.close();
  byId("hub-retry-save").onclick=()=>{campaign.retry();updateDispatch();hubHud();};
  hubBoard.onclose=()=>{resetInput();if(active())canvas.focus({preventScroll:true});};
  function hubHud(){
    const target=hubTarget(),p=world.player;
    write("job","Explore the city");
    write("order",target?.dispatch?"T / Use · Visit dispatch for your next route.":target?
      "T / Use · Talk to "+residentNames[target.id%residentNames.length]+".":"Walk to dispatch, visit the rooms, or meet a resident.");
    write("bearing",Math.round(Math.hypot(p.x-dispatch.x,p.z-dispatch.z))+" m to dispatch");
    write("hub-use",target?.dispatch?"Use · Dispatch":target?"Talk · "+residentNames[target.id%residentNames.length]:"Use · Come closer");
    byId("hub-use").disabled=!target;
    byId("next-job").hidden=true;
    byId("hub-dialogue").hidden=hubTalk<=0;
    markGoal(dispatch,"Dispatch");
    write("yard-save",campaign.info().save);
  }
  function recordCompletion(){
    if(hub||!world.finished)return;
    if(campaignJob<0&&!(cleared&(1<<world.job))){
      cleared|=1<<world.job;
      campaign.completePractice?.(world.job);
    }
    if(campaignJob>=0&&!campaignReported){
      campaignReported=true;
      campaignEarned=!!campaign.complete(campaignJob);
    }
  }
  const grip=()=>keys.has("KeyQ") || [...holds.values()].includes("grab");
  function endPointer(e) {
    if(!active())return;
    if(drag?.id===e.pointerId)drag=null;
    if(stick===e.pointerId){
      stick=null;strafeStick=walkStick=0;
      byId("stick").firstElementChild.style.transform="";
    }
    const mode=holds.get(e.pointerId);
    holds.delete(e.pointerId);
    if(mode==="grab" && !grip())world.release(e.type!=="pointerup");
  }
  for(const type of ["pointerup","pointercancel","lostpointercapture"])
    window.addEventListener(type,endPointer);
  for(const [id,action] of [["pull3d","grab"],["pulse3d","pulse"],["jump3d","jump"]]){
    const button=byId(id);
    button.onpointerdown=e=>{
      e.preventDefault();button.setPointerCapture(e.pointerId);
      enableSound();const already=grip();holds.set(e.pointerId,action);
      if(action==="grab" && !already)world.grab();
      if(action==="pulse")world.pulse();
      if(action==="jump")jumpQueue=Math.min(2,jumpQueue+1);
      dirty=true;
    };
    button.oncontextmenu=e=>e.preventDefault();
  }
  const pad=byId("stick");
  pad.onpointerdown=e=>{e.preventDefault();if(stick!==null)return;stick=e.pointerId;pad.setPointerCapture(stick);pad.onpointermove(e);};
  pad.onpointermove=e=>{
    if(stick!==e.pointerId)return;
    const r=pad.getBoundingClientRect(),x=e.clientX-r.x-r.width/2,y=e.clientY-r.y-r.height/2;
    const magnitude=Math.hypot(x,y),range=Math.max(31,magnitude);
    const gain=magnitude<=3?0:Math.min(1,(magnitude-3)/Math.max(1,range-3))/Math.max(1,magnitude);
    strafeStick=x*gain;walkStick=-y*gain;
    pad.firstElementChild.style.transform="translate("+31*strafeStick+"px,"+-31*walkStick+"px)";
  };
  window.addEventListener("keydown",e=>{
    if(!active() || board.open || hubBoard.open || e.ctrlKey || e.altKey || e.metaKey)return;
    if(e.code==="Escape"){e.preventDefault();exit();return;}
    if(!render || e.target.closest?.("button") && e.code==="Space")return;
    if(!/^(Key[WASDQEFRJT]|Arrow(Left|Right|Up|Down)|Space|Shift(Left|Right))$/.test(e.code))return;
    e.preventDefault();
    if(e.repeat)return;
    if(e.code==="KeyT"){useHub();return;}
    enableSound();
    const already=grip();keys.add(e.code);
    if(motionKeys.has(e.code))pendingKeys.add(e.code);
    if(e.code==="Space")jumpQueue=Math.min(2,jumpQueue+1);
    if(e.code==="KeyQ" && !already)world.grab();
    if(e.code==="KeyE")world.cycle();
    if(e.code==="KeyF")world.pulse();
    if(e.code==="KeyR")rebuild();
    if(e.code==="KeyJ")showJobs();
  });
  window.addEventListener("keyup",e=>{
    if(!active())return;
    keys.delete(e.code);
    if(e.code==="KeyQ" && world && !grip())world.release();
  });
  window.addEventListener("blur",resetInput);
  document.addEventListener("visibilitychange",resetInput);
  window.addEventListener("resize",()=>dirty=true);
  function write(id,text) {
    const node=byId(id);
    if(node.textContent!==text)node.textContent=text;
  }
  // Project the objective using the same field of view as the
  // renderer. The marker stays legible through a held wagon or smoke.
  function markGoal(dock,label) {
    const marker=byId("dock-marker");
    if(!dock){marker.hidden=true;return;}
    if(marker.lastChild.nodeValue!==label)marker.lastChild.nodeValue=label;
    const p=world.player;
    const dx=dock.x-p.x,dy=dock.y-p.y,dz=dock.z-p.z;
    const side=dx*Math.cos(p.yaw)-dz*Math.sin(p.yaw);
    const along=dx*Math.sin(p.yaw)+dz*Math.cos(p.yaw);
    const up=dy*Math.cos(p.pitch)-along*Math.sin(p.pitch);
    const depth=dy*Math.sin(p.pitch)+along*Math.cos(p.pitch);
    const aspect=canvas.width/canvas.height,lens=Math.min(1.47,1.14*aspect);
    const x=side*lens/(depth*aspect),y=up*lens/depth;
    marker.hidden=depth<=0 || Math.abs(x)>.91 || Math.abs(y)>.8;
    if(!marker.hidden){
      marker.style.left=(50+x*50)+"%";
      marker.style.top=(50-y*50)+"%";
    }
  }
  function hud() {
    const w=world, grip=w.held || w.winching;
    const touch=coarse.matches;
    const grab=touch?"Pull":"Q", blast=touch?"Pulse":"F";
    section.toggleAttribute("data-gripping",!!grip);
    const recovery=w.express && w.trainDown && !w.delivered;
    const aiming=recovery && w.held===w.tram;
    const recall=w.foundry && !w.finished && w.weight.state!=="fixed";
    const slab=w.docks && w.slabs.find(b=>b.state==="fixed");
    const span=w.rush && w.deck.state==="fixed";
    const goal=w.arcade?w.fronts[w.progress&1]:w.rush?(span?w.piers[0]:
      w.cars.find(car=>car.mark && !(w.progress&car.mark)) || w.tram):w.docks?(slab || w.tower):w.foundry?w.bells[w.rung&1]:w.trainDown?(w.express?w.dock:w.tower):w.tram;
    byId("next-job").hidden=hub||!(campaignJob>=0?campaignEarned:w.finished)||(!!w.finished&&w.time-w.finished<.55);
    section.toggleAttribute("data-impact",w.impactView && !reduced.matches && w.cutaway>.25 && w.cutaway<(w.arcade?4.05:2.95));
    section.toggleAttribute("data-charging",w.charging);
    if(tools)write("pull3d","Pull");
    else{
      write("pulse3d",w.charging?"Cancel":"Punch");
      write("strike-key",w.charging?"Cancel":"Punch");
    }
    if(!tools){
      const button=touch?"Sling":"Q";
      const task=w.foundry?(w.rung===1?"Ring the teal bell":w.rung===2?"Ring the gold bell":"Ring both bells"):
        w.express?(w.trainDown?"Drive it into Bay 08":"Hit Express 08"):
        w.trainDown?"Topple Crown Tower":"Bring down the tram";
      write("job",w.finished?"Job complete":task);
      write("order",w.finished?"Winch unlocked  ·  Open Jobs to equip":w.flying?"Tap "+button+" in flight":
        w.charging?(w.charge>=1?"Full charge. Release to fly!":
          w.express && !w.trainDown?"Charge to full as the teal car crosses.":"Release to launch Mandex."):
        w.trainDown && !w.express?"Aim low and launch at the tower.":
        w.foundry?"Launch into a bell or strike the weight.":"Hold "+button+" to charge. Release to fly.");
      write("power-name",(touch?"":"E · ")+w.power);
      byId("power-meter").style.transform="scaleX("+w.charge+")";
    }else if(w.foundry){
      write("job",w.finished?"Both bells rung":w.rung===1?"Ring the teal bell":w.rung===2?"Ring the gold bell":"Ring both bells");
      write("order",w.finished?"Foundry cleared  ·  Free play":grip?"Aim at a bell and release.":
        "Hold "+grab+(recall?" to recall the weight.":" on the red weight."));
    }else if(w.express){
      write("job",w.delivered?"Delivery made":recovery?"Break into Bay 08":"Catch Express 08");
      write("order",w.delivered?"Depot cleared  ·  Free play":!recovery?
        "Hold "+grab+" on the moving teal car.":aiming?
        (w.tram.z+w.tram.d/2>=w.dock.z?"Back up from the bay.":"Aim at the diamond and release."):
        "Hold "+grab+" to recall the car.");
    }else{
      write("job",w.finished?"Street cleared":!w.trainDown?"Bring down the tram":"Topple Crown Tower");
      write("order",w.finished?"Free play  ·  Rebuild for a new run":!w.trainDown?
        "Hold "+grab+" on the gold car, then release.":"Hit the lower floors with "+blast+".");
    }
    if(w.arcade){
      write("job",w.finished?"Arcade cleared":w.progress===1?"Topple the east tower":w.progress===2?"Topple the west tower":"Topple both towers");
      write("order",w.finished?"Job complete  ·  Free play":tools?"Pull out the lower walls.":"Aim at the base and release at full charge.");
    }else if(w.rush){
      write("job",w.finished?"All three down":span?"Break a red pier":"Drop the gold cars");
      write("order",w.finished?"Job complete  ·  Free play":span?"Take out either support under the line.":"Watch the gap as each gold car crosses.");
    }else if(w.docks){
      write("job",w.finished?"Warehouse down":w.lanes===3?"Topple the warehouse":
        w.lanes===1?"Tip the teal row":w.lanes===2?"Tip the gold row":"Tip both rows");
      const count=w.slabs.reduce((n,b)=>n+Number(b.state!=="fixed"),0);
      write("order",w.finished?"Job complete  ·  Free play":count+"/10  ·  "+
        (w.charging?"Release to launch.":w.flying?"Steer in the air.":
         !slab?"Watch the warehouse.":tools?"Pulse a standing slab.":"Launch into the first slab in each row."));
    }else if(!tools && w.flying && !w.finished){
      write("order",(touch?"Stick":"WASD")+" to steer  ·  "+(touch?"Tap":"Q")+" to "+(w.airMove || "dive"));
    }
    if(w.arcade || w.rush){
      markGoal(w.finished?null:goal,w.arcade?(goal.x<0?"West":"East"):span?"Pier":"Gold");
      for(let i=0;i<3;i++)byId("tally").children[i].classList.toggle("won",!!(w.progress&(1<<i)));
    }else{
      markGoal(w.docks?slab:aiming || (w.foundry && (grip || !tools) && !w.finished) || (!tools && recovery)?goal:null,w.docks?(slab && slab.x<0?"Gold":"Teal"):w.foundry?(w.rung&1?"Teal":"Gold"):"Bay 08");
      byId("tally").children[0].classList.toggle("won",w.docks?!!(w.lanes&1):w.foundry?!!(w.rung&1):w.trainDown);
      byId("tally").children[1].classList.toggle("won",w.docks?!!(w.lanes&2):w.foundry?!!(w.rung&2):w.express?w.delivered:w.towerDown);
    }
    const bearing=Math.atan2(goal.x-w.player.x,goal.z-w.player.z)-w.player.yaw;
    const turn=Math.atan2(Math.sin(bearing),Math.cos(bearing));
    const outside=Math.abs(turn)>.62;
    write("bearing",w.finished?"":(outside?(turn<0?"◀ ":"▶ "):"")+
        Math.round(Math.hypot(goal.x-w.player.x,goal.z-w.player.z))+" m");
    write("total",w.score.toLocaleString("en-US"));
    write("streak",w.chain>1?"×"+w.chain+" chain":"salvage");
    const property=w.propertyPrompt();
    const contact=grip || w.flying?null:w.trace();
    const sight=contact?.target,fixture=contact?.member?.fixture;
    const piece=contact?.member,local=w.fragmentTarget(contact);
    const pieceName=piece?({cladding:"Painted cladding",plaster:"Plaster lining",stud:"Wall stud",wallPlate:"Wall plate",
      roofSkin:"Roof panel",rafter:"Rafter",ridge:"Ridge beam",roofTie:"Roof tie",column:"Column",beam:"Beam",
      floor:"Floor slab",glass:"Glass panel",mullion:"Window frame",wall:"Wall panel",lintel:"Lintel",stair:"Stair section"})[piece.role]||"Building fragment":"";
    const structure=sight?.material && sight.state==="fixed";
    write("structure",fixture?fixture.label+" · "+(contact.member.state==="fixed"?"Breakable":"Loose piece"):
      piece&&(piece.parent||piece.secondary||piece.state!=="fixed")?pieceName+" · "+(piece.state==="fixed"?"Breakable":"Loose piece"):
      property?.enter?property.name+" · Walk in":property&&w.interior?
      (property.climbing?"Stairs":property.room)+" · Floor "+(property.floor+1)+
      (property.totalFurnishings&&!property.furnishings?" · Cleared":""):w.guardWarning>0?"Guard nearby · Energy "+Math.round(w.stamina):structure?
      "F"+(sight.j+1)+" · "+sight.material.name+(sight.beam?" support beam":" wall")+
      (sight.hits?" · "+Math.ceil(sight.strain*100)+"% damaged":""):
      sight?.kind==="pier"||sight?.kind==="rail-support"?"Railway support · Breakable":
      sight?.kind==="rail-span"?"Railway span · Breakable":w.country.label);
    if(storyJob>=0 && w.finished)write("order","Route secured · Continue story to return to the campaign.");
    if(campaignJob>=0){
      const info=campaign.info();
      write("yard-save",info.save);
      if(campaignEarned)write("order",info.complete?"Route secured · Continue to the Grand Banquet.":
        "Route secured · Continue to property "+info.level+".");
    }
    if(!tools){
      const action=touch?"Sling":"Q";
      write("target",w.held?"Release to throw":w.winching?"Pulling…":w.charging?Math.round(100*w.charge)+"%  ·  Release":w.diving?"Belly slam":
        w.flying?action+" · "+(w.airMove || "Belly slam"):w.fist>0?"Punch":
        local?action+" · Grab fragment":
        property?.more?"Walk around to climb again":property?.climbing?"Follow the steps":
        tips[w.power] || action+" · Hold to launch");
      write("pull3d",w.held?"Throw":w.winching||local?"Grab":w.flying?(w.airMove || "Dive"):"Sling");
      if(hub)hubHud();
      return;
    }
    const target=grip?null:recall?w.weight:recovery?w.tram:sight;
    const name=target?.mark?"Gold car":target===sight&&fixture?fixture.label:target===sight&&piece?pieceName:target?({slab:"Slab",weight:"Weight",express:"Express 08",freight:"Freight",van:"Van",tram:"Night tram",room:target.beam?"Beam":"Bay",pier:"Pier","rail-support":"Railway support","rail-span":"Railway span","parked-tram":"Parked tram",crate:"Cargo",deck:"Track"})[target.kind]:"";
    write("target",aiming || (w.foundry && w.held && !w.finished)?"":w.held?"Release to throw":target?.kind==="slab"?blast+" · Tip slab":w.winching?"Pulling…":name?grab+" · "+name:"");
    if(hub)hubHud();
  }
  function frame(ms) {
    if(!render || board.open || hubBoard.open)return;
    const started=performance.now();
    if(ms>250){frames=interval=workMs=0;}
    const slow=keys.has("ShiftLeft") || keys.has("ShiftRight");
    elapsed=Math.min(100,elapsed+ms);
    const held=[...holds.values()];
    const axis=(a,b)=>Number(keys.has(a)||pendingKeys.has(a))-Number(keys.has(b)||pendingKeys.has(b));
    let steps=0;
    while(elapsed>=1000/60-1e-7){
      elapsed-=1000/60;
      look(axis("ArrowRight","ArrowLeft")*.026,axis("ArrowUp","ArrowDown")*.019);
      const {x,z}=world.player,dt=(slow?.28:1)/60;
      const heldJump=keys.has("Space")||held.includes("jump");
      let jump=heldJump;
      if(jumpQueue){if(jumpSample)jump=false;else {jump=true;jumpQueue--;}}
      jumpSample=jump;
      world.step(dt,walkStick+axis("KeyW","KeyS"),strafeStick+axis("KeyD","KeyA"),
        jump,keys.has("KeyF")||held.includes("pulse"));
      recordCompletion();
      if(hubTalk>0)hubTalk=Math.max(0,hubTalk-dt);
      pendingKeys.clear();
      const p=world.player;
      game.gh_sling_step(dt,(p.x-x)/dt,p.speedY,(p.z-z)/dt,Math.sin(p.yaw),Math.cos(p.yaw),
        p.gravity,p.y>1.86,world.charging,world.flying,world.diving,
        world.power==="Air valve"?(world.flying?1:world.charge):0);
      steps++;
    }
    // At 120/144 Hz many callbacks fall between simulation ticks.
    // Their time still counts toward presentation rate and render scale.
    interval+=ms;
    if(!steps && !dirty && !world.activeMembers.length && !world.held?.bay)return;
    dirty=false;
    world.renderTier=perf.tier;
    world.renderAlpha=Math.max(0,Math.min(1,elapsed/(1000/60)));
    try {render(world,perf.scale,reduced.matches);hud();}catch(e){fail(e);return;}
    if(ms>0){frames++;workMs+=Math.max(0,performance.now()-started);}
    if(interval>=1250){
      const rate=frames*1000/interval;
      perf.sample(rate,workMs/Math.max(1,frames));
      write("salvage-fps",byId("yard-meter").checked?Math.round(rate)+" FPS":"");
      frames=interval=workMs=0;
    }
  }
  return {active,frame,enter,enterHub:()=>enter(0,false,"hub"),enterCampaign:job=>enter(job,false,"campaign"),
    enterStory:job=>enter(job,true),storyAvailable:()=>!storyUnavailable};
}
