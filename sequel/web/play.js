"use strict";

(async function play() {
  const screen = document.querySelector("#screen");
  const context = screen.getContext("2d", { alpha: false });
  const bytes = Uint8Array.from(atob(document.querySelector("#engine").textContent), c => c.charCodeAt(0));
  const { instance } = await WebAssembly.instantiate(bytes);
  const game = instance.exports;
  game.gh_init();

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
  const position = document.querySelector("#position");
  const ruler = document.querySelector(".rail");
  const buttons = [...document.querySelectorAll("[data-bit]")];
  const normalLabels = buttons.map(button => button.getAttribute("aria-label"));
  const directoryLabels = ["Previous contact", "Next contact", "Next district", "Back", "Accept"];
  const memory = new Uint8Array(game.memory.buffer);
  const decoder = new TextDecoder();
  let lastCaption = -1;
  let lastPrompt = -1;
  let lastLocation = -1;
  let lastPercent = -1;
  let lastBoard = -2;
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
    if (ptr !== lastCaption || prompt !== lastPrompt || board !== lastBoard) {
      caption.textContent = [readText(ptr), readText(prompt)].filter(Boolean).join(" ");
      lastCaption = ptr;
      lastPrompt = prompt;
    }
    const name = game.gh_location_name();
    if (name !== lastLocation) {
      location.textContent = readText(name);
      screen.setAttribute("aria-label", location.textContent);
      lastLocation = name;
    }
    const percent = game.gh_route_percent();
    if (percent !== lastPercent) {
      position.style.left = percent + "%";
      ruler.setAttribute("aria-valuenow", percent);
      lastPercent = percent;
    }
    if ((board >= 0) !== (lastBoard >= 0)) {
      const labels = board >= 0 ? directoryLabels : normalLabels;
      buttons.forEach((button, i) => {
        button.setAttribute("aria-label", labels[i]);
        const verb = button.querySelector(".verb");
        if (verb) verb.textContent = board >= 0 && i === 2 ? "District" : labels[i];
      });
    }
    lastBoard = board;
    return painted;
  }
  // Repopulate a restored canvas even when the selected record is unchanged.
  screen.addEventListener("contextrestored",()=>draw(true));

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
    // Assistive technologies can activate a button without generating key events.
    button.addEventListener("click", event => {
      if (event.detail === 0) queuePress(bit);
    });
    button.addEventListener("contextmenu", event => event.preventDefault());
  }
  window.addEventListener("keydown", event => {
    if (event.defaultPrevented || restartDialog.open || pauseDialog.open ||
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
    document.querySelector("#paused-location").textContent = location.textContent;
    document.querySelector("#move-help").textContent = directory ? "Browse contacts" : "Walk";
    document.querySelector("#jump-help").textContent = directory ? "Next district" : "Jump";
    document.querySelector("#punch-help").textContent = directory ? "Back" : "Punch";
    document.querySelector("#use-help").textContent = directory ? "Accept assignment" : "Use / talk";
    document.querySelector("#field-tip").textContent = directory
      ? "Jump + Right finds unfinished work. Jump + Left finds unclaimed rewards."
      : game.gh_area() === 3 ? "Hold Jump in midair and press Punch to slam down."
      : game.gh_area() === 0 ? "At the rooftop sling, hold Use to draw, then release to launch."
      : "Use opens doors, climbs ladders and starts conversations.";
    show(pauseDialog);
  }
  document.querySelector("#pause").addEventListener("click", pause);
  document.querySelector("#restart").addEventListener("click", () => show(restartDialog));
  for (const dialog of [restartDialog, pauseDialog]) {
    dialog.addEventListener("close", () => {
      clear();
      if (dialog === restartDialog && dialog.returnValue === "restart") restartPending = true;
      screen.focus({ preventScroll: true });
    });
  }

  const step=1000/60,maxSteps=4;
  function animate(now) {
    if (!document.hidden && !restartDialog.open && !pauseDialog.open) {
      const raw=previous===null?0:Math.max(0,now-previous);
      const start=performance.now();
      elapsed=Math.min(maxSteps*step,elapsed+raw);
      const steps=Math.min(maxSteps,Math.floor((elapsed+1e-7)/step));
      for(let i=0;i<steps;i++)game.gh_step(sampleButtons());
      elapsed=Math.max(0,elapsed-steps*step);
      const painted=steps>0&&draw();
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
  document.querySelector("main").dataset.ready = "true";
  requestAnimationFrame(animate);
})().catch(error => {
  const alert = document.querySelector("#error");
  alert.textContent = "The game could not start. Open this file in a browser with WebAssembly and Canvas support.";
  alert.hidden = false;
  console.error(error);
});
