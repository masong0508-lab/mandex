"use strict";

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
    if (area || lastArea > 0) saveRun();
    if(town || lastTown>0)saveTown();
    if (ptr !== lastCaption || prompt !== lastPrompt || board !== lastBoard || area !== lastArea || town!==lastTown || total!==lastTownTotal) {
      const cue = town ? `District jobs: ${total} of ${areaCount} delivered.` : area ? `Wreck Run, area ${area} of ${areaCount}.` : "";
      const gate=storyGate();
      const dispatch=gate>=0 && salvage.storyAvailable()?"Use · Enter the next 3D story district.":readText(prompt);
      caption.textContent = [cue, readText(ptr), dispatch].filter(Boolean).join(" ");
      lastCaption = ptr;
      lastPrompt = prompt;
    }
    const name = game.gh_location_name();
    if (name !== lastLocation || area !== lastArea || town!==lastTown || total!==lastTownTotal || (control === entrance) !== (lastControl === entrance)) {
      const district = readText(name);
      location.textContent = district;
      screen.setAttribute("aria-label", town ? `${district}, ${town===1?"district hub":`property ${area}`}` : area ? `Wreck Run, ${district}, area ${area}` : district);
      series.toggleAttribute("data-run", area > 0 || control === entrance);
      series.textContent = town ? `District jobs · ${total}/${areaCount}` : area ? `Wreck Run · ${area}/${areaCount}`
        : control === entrance ? `Use · District hub / Jump+Use Wreck Run`
        : seriesTitle;
      lastLocation = name;
    }
    const percent = game.gh_route_percent();
    if (percent !== lastPercent) {
      position.style.left = percent + "%";
      ruler.setAttribute("aria-valuenow", percent);
      lastPercent = percent;
    }
    if ((board >= 0) !== (lastBoard >= 0) || control !== lastControl) {
      const labels = board >= 0 ? directoryLabels : control === chooser ? chooserLabels : normalLabels;
      buttons.forEach((button, i) => {
        const use = button.dataset.bit === "16";
        const punch = button.dataset.bit === "8";
        const aiming = control === straight || control === lob;
        const label = aiming && i === 2 ? (control === straight ? "Lob" : "Low")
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
  const salvage=midnightSalvage(clear,advanceStory);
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
      tip = "Use at the start enters the district hub. Jump+Use resumes arcade Wreck Run. Left picks arcade areas, right follows the story.";
    }
    ["move", "jump", "punch", "use"].forEach((id, i) => {
      document.querySelector(`#${id}-help`).textContent = labels[i];
    });
    document.querySelector("#field-tip").textContent = tip;
    const status = document.querySelector("#checkpoint");
    status.hidden = !run && !checkpoint && !townTotal && !game.gh_town_mode();
    status.textContent = (game.gh_town_mode() ? `District permits · ${townTotal} of ${areaCount} delivered. ` : `Wreck Run · ${checkpoint} of ${areaCount} cleared. `) +
      (canSave ? "This browser saves completed routes." : "Storage unavailable. Keep this tab open to retain progress.");
    show(pauseDialog);
  }
  document.querySelector("#pause").addEventListener("click", pause);
  document.querySelector("#restart").addEventListener("click", () => show(restartDialog));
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
        const gate=(buttons&16) && !(buttons&(4|8|32))?storyGate():-1;
        if(gate>=0 && salvage.enterStory(gate)){
          // The intercepted action never reached gh_step. Keep the latch
          // synchronized with the last action actually consumed by the core.
          sampled=priorSample;elapsed=0;break;
        }
        game.gh_step(buttons);
        if (buttons === 32) {restoreRun();restoreTown();}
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
