// Original OpenPipe by Xulio Coira / OpenPipe Labs; see project README for credits.
// PicoRecorder Configurator 1.15.5
"use strict";

const prefix = [0xf0, 0x7d, 0x4f, 0x50, 0x26, 1];
const GET = 1, NAME = 2, APPLY = 3, SAVE = 4, SOUND_GET = 5, SOUND_APPLY = 6, TONIC_APPLY = 8, TOUCH_GET = 9, LAYOUT_GET = 10, LAYOUT_SET = 11, DRONE_APPLY = 12, BREATH_GET = 13, BREATH_SET = 14, BREATH_SAVE = 15, LATENCY = 16, HOLD_SET = 17, RANGE_APPLY = 19, RANGE_SAVE = 20, NONE = 127;
const byId = id => document.getElementById(id);
const connect = byId("connect");
const ports = byId("ports");
const port = byId("port");
const preset = byId("preset");
const layoutChoice = byId("layout-choice");
const saveLayout = byId("save-layout");
const apply = byId("apply");
const save = byId("save");
const status = byId("status");
const firmware = byId("firmware");
const variants = [
  "Teensy 4.0 MIDI", "XIAO MIDI", "Teensy 4.0 Audio", "XIAO Audio",
  "Teensy LC MIDI", "Teensy 3.5 MIDI", "Teensy 3.6 MIDI", "Teensy 4.1 MIDI", "Teensy 4.1 Audio",
  "ESP32-S3-Zero Audio", null, "Pico 2 W Audio", null, "XIAO nRF52840 Plus MIDI", "ESP32-S3-Zero Breath Audio", "Pico 2 W Wireless MIDI",
];
const hasAudio = variant => variant === 2 || variant === 3 || variant === 8 || variant === 9 || variant === 11 || variant === 14;
const isEsp32 = variant => variant === 9 || variant === 14;
const supportsAllBreathFingerings = state => Boolean(state?.breathSupported) ||
  (state?.variantId === 14 && (state.versionParts?.[0] > 26 ||
    (state.versionParts?.[0] === 26 &&
      (state.versionParts?.[1] > 3 ||
        (state.versionParts?.[1] === 3 && state.versionParts?.[2] >= 14)))));
const supportsExtendedEspFingerings = state => state?.variantId === 14 &&
  (state.versionParts?.[0] > 26 || (state.versionParts?.[0] === 26 &&
    (state.versionParts?.[1] > 3 || (state.versionParts?.[1] === 3 && state.versionParts?.[2] >= 14))));
const isXiao = variant => variant === 1 || variant === 3;
const shouldRetryAudioStatus = state =>
  (state.variantId === 3 || state.variantId === 11 || isEsp32(state.variantId)) && state.audioStatus === 1;

function boardName(id) {
  if (id === 15) return "OpenPipe Pico 2W";
  if (id === 11) return "Raspberry Pi Pico 2 W";
  if (id === 13) return "Seeed XIAO nRF52840 Plus";
  if (isEsp32(id)) return "Waveshare ESP32-S3-Zero";
  return isXiao(id) ? "Seeed Studio XIAO RP2040" :
    `PJRC ${variants[id].replace(/ (MIDI|Audio)$/, "")}`;
}

const soundSection = byId("sound-section");
const soundChoice = byId("sound-choice");
const applySound = byId("apply-sound");
const tonicChoice = byId("tonic-choice");
const applyTonic = byId("apply-tonic");
const droneChoice = byId("drone-choice");
const applyDrone = byId("apply-drone");
const noteNames = ["C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"];
const midiName = note => noteNames[note % 12] + (Math.floor(note / 12) - 1);
const solfege = {C: "Do", D: "Re", E: "Mi", F: "Fa", G: "Sol", A: "La", B: "Si"};
function noteLabel(note) {
  const pitch = midiName(note);
  return `${pitch} · ${solfege[pitch[0]]}${pitch.slice(1)}`;
}
tonicChoice.replaceChildren(...Array.from({length: 24}, (_, i) =>
  new Option(noteLabel(i + 60), String(i + 60))));
let droneLimit;
function setDroneLimit(limit) {
  if (droneLimit === limit) return;
  droneLimit = limit;
  const previous = droneChoice.value;
  droneChoice.replaceChildren(...Array.from({length: limit - 23}, (_, i) =>
  new Option(noteLabel(i + 24), String(i + 24))));
  if (previous && Number(previous)<=limit) droneChoice.value=previous;
}
setDroneLimit(83);
// Sound IDs are kept stable across firmware builds.
// Display order is independent of the firmware IDs used by Apply and Save.
const fingeringLabels = [
  "4-hole Highland", "OHMI Highland (7-hole)", "Great Highland Bagpipe", "Uilleann Pipes",
  "Gaita Galega", "Gaita Asturiana", "Säckpipa",
  "Northumbrian Smallpipes (High G)", "Musette de Cour (Six-Finger Tonic)", "Single Hole Recorder", "Soprano Recorder (Single Holes)",
];
const fingeringKey = label => label.normalize("NFD").replace(/\p{M}/gu, "").toUpperCase().replace(/^4-HOLE HIGHLAND$/, "OHMI HIGHLAND");
const fingeringOrder = fingeringLabels.map(fingeringKey);
function fingeringLabel(label) {
  return fingeringLabels[fingeringOrder.indexOf(fingeringKey(label))] ?? label;
}

const fingeringCharts = {
  "OHMI HIGHLAND": "Ohmi_Highland_fingering.svg",
  "OHMI HIGHLAND (7-HOLE)": "Ohmi_Highland_7_Hole_fingering.svg",
  "OH 4 C": "OH_4_C_fingering.svg",
  "OH 4 D": "OH_4_D_fingering.svg",
  "GREAT HIGHLAND BAGPIPE": "Great_Highland_Bagpipe_fingering.svg",
  "UILLEANN PIPES": "Uilleann_Pipes_fingering.svg",
  "GAITA GALEGA": "Gaita_Galega_fingering.svg",
  "GAITA ASTURIANA": "Gaita_Asturiana_fingering.svg",
  "SACKPIPA": "Sackpipa_fingering.svg",
  "NORTHUMBRIAN SMALLPIPES (HIGH G)": "Northumbrian_Smallpipes_High_G_fingering.svg",
  "MUSETTE DE COUR (SIX-FINGER TONIC)": "Musette_de_Cour_Six_Finger_Tonic_fingering.svg",
  "SINGLE HOLE RECORDER": "OpenPipe_Single_Hole_Recorder.svg",
  "SOPRANO RECORDER (SINGLE HOLES)": "Soprano_Recorder_Single_Holes_fingering.svg",
};
const chartImage = byId("chart-image");
const chartLink = byId("chart-link");
const chartStatus = byId("chart-status");
let displayedChart, failedChart;
function supportsLatency(state) {
  const [major, minor, patch] = state.versionParts;
  return (state.variantId <= 10 || state.variantId === 15 || state.variantId === 14) &&
    (major > 26 || (major === 26 && (minor > 3 || (minor === 3 && patch >= 16))));
}
function shortGaita(version) {
  return version?.[0] === 26 && (version[1] < 3 || (version[1] === 3 && version[2] <= 11));
}
function revisedGaita(version) {
  if (!version) return false;
  const [major,minor,patch] = version;
  return major>26 || (major===26 && (minor>3 || (minor===3 && patch>=15)));
}
function renderChart(connected) {
  const name = connected && preset.value !== "" ? names[Number(preset.value)] : "";
  const file = name && fingeringKey(name)==="GAITA GALEGA" && !revisedGaita(deviceState?.versionParts)
    ? (shortGaita(deviceState?.versionParts) ? "Gaita_Galega_through_26_3_11.svg" : "Gaita_Galega_pre_26_3_15.svg") : name && hasBell(fingeringKey(name)) ? (optionalBell() ? "OpenPipe_Optional_Bell.svg" : "OpenPipe_Single_Hole_Bell.svg") : name && fingeringCharts[fingeringKey(name)];
  // A pending preset shows its static preview until applied.
  const live = Boolean(chartTable && name && Number(preset.value) === deviceState.active);
  byId("live-chart").hidden = !live;
  byId("live-grid").hidden = !live;
  // Multi-row SVGs need both columns, including a pending preset preview.
  const previewTable = !live && file && liveTable(fingeringKey(name));
  const count = live ? chartColumns.length : previewTable ?
    chartPatterns(previewTable,deviceState.versionParts).length : 0;
  const section = byId("chart-section");
  const host = byId(count > 15 ? "chanter-layout" : "chanter-right");
  if (section.parentElement !== host) host.appendChild(section);
  if (file !== displayedChart) {
    displayedChart = file;
    failedChart = false;
  }
  chartLink.hidden = !file || failedChart;
  byId("chart-scroll").hidden = !file || failedChart;
  byId("chart-help").hidden = live || !file || failedChart;
  chartStatus.hidden = Boolean(file) && !failedChart;
  if (!file) {
    chartStatus.textContent = tr(name ? "No chart is available for this fingering." : "Connect your chanter first.");
    clearLiveImage(chartImage);
    chartImage.removeAttribute("src");
    chartLink.removeAttribute("href");
    return;
  }
  if (failedChart) return;
  const path = `fingering-charts/${file}?v=26.2.57`;
  chartImage.alt = tr("Fingering chart for {name}", {name});
  setLiveImage(chartImage,chartLink,path,live ? chartShift : 0,chartColumns,chartStatus,live ? window.localPlayer?.coverage : null);
}
chartImage.addEventListener("error", () => {
  failedChart = true;
  chartLink.hidden = true;
  byId("chart-scroll").hidden = true;
  byId("chart-help").hidden = true;
  chartStatus.hidden = false;
  chartStatus.textContent = tr("The fingering chart could not be loaded.");
});

const retiredFingerings = new Set([
  "LOW G CHANTER (SEVEN-FINGER TONIC)", "GRANDE CORNEMUSE (20 POUCES)", "CORNEMUSE DU CENTRE (16 POUCES)",
]);
const hiddenFingerings = new Set([
  "OH C", "OH D", "OH 4 C", "OH 4 D", "ONE HAND 4 HOLE", "ONE HAND 4 HOLE D",
]);
function orderedFingerings(labels, includeHidden = false) {
  const rank = name => {
    const i = fingeringOrder.indexOf(fingeringKey(name));
    return i < 0 ? fingeringOrder.length : i;
  };
  return labels.map((label, id) => ({label, id}))
    .filter(({label}) => !retiredFingerings.has(fingeringKey(label)))
    .filter(({label}) => includeHidden || !hiddenFingerings.has(fingeringKey(label)))
    .sort((a, b) => rank(a.label) - rank(b.label));
}

function updateFingeringChoices() {
  const layout = deviceState?.layout;
  const choices = orderedFingerings(names, supportsExtendedEspFingerings(deviceState)).filter(({label}) => {
    const originalOhmi = fingeringKey(label) === "OHMI HIGHLAND";
    return layout === 0 ? !originalOhmi : layout === 1 ? originalOhmi : true;
  });
  preset.replaceChildren(...choices.map(({label, id}) => new Option(fingeringLabel(label), String(id))));
  preset.value = String(choices.some(({id}) => id === deviceState?.active) ? deviceState.active : (choices[0]?.id ?? ""));
}

const soundNames = ["Smallpipes", "Tenor Recorder", "Legacy bank 2",
  "Great Highland Bagpipe", "Gaita Galega", "Gaita Asturiana", "Uilleann Pipes",
  "Säckpipa", "Sine Wave"];

function soundName(id) {
  const version = deviceState?.versionParts;
  const traverso = version && (version[0] > 26 || (version[0] === 26 &&
    (version[1] > 3 || (version[1] === 3 && version[2] >= 11))));
  return id === 8 && (soundState?.browserOnly || traverso) ? "Traverso" : soundNames[id];
}

function updateSoundChoices() {
  const soundOrder = [3, 4, 5, 6, 7, 0, 1, 2, 8];
  soundChoice.replaceChildren(...soundOrder.flatMap(id =>
    soundState.mask & (1 << id) && soundName(id) !== "Sine Wave"
      ? [new Option(soundName(id), String(id))] : []));
  if ([...soundChoice.options].some(option => option.value === String(soundState.sound))) {
    soundChoice.value = String(soundState.sound);
  }
}

function versionAtLeast(data, patch) {
  return data[13] > 26 || (data[13] === 26 &&
    (data[14] > 1 || (data[14] === 1 && data[15] >= patch)));
}

let midi, output, inputId, pending;
let sequence = 0, generation = 0;
const identifiedPorts = new Set();
const checkedPorts = new Set();
let identification;
let names = [], deviceState, soundState, busy = false;
let liveNote = null, speakerOn = false, speakerStarting = false;
const preview = new ChanterPreview();
const stopDelay = byId("stop-delay");
let releaseTimer, lastMelody;
stopDelay.value="12";
try {
  const saved=window.localStorage.getItem("picorecorder.stopDelayMs");
  if (saved!==null && /^([0-9]|[1-4][0-9]|50)$/.test(saved)) stopDelay.value=saved;
} catch {}
function showStopDelay(){
  const text=stopDelay.value+" ms";
  byId("stop-delay-value").textContent=text;
  stopDelay.setAttribute("aria-valuetext",text);
}
showStopDelay();
stopDelay.addEventListener("input",()=>{
  showStopDelay();
  try { window.localStorage.setItem("picorecorder.stopDelayMs",stopDelay.value); } catch {}
  if(releaseTimer!==undefined && Number(stopDelay.value)===0) finishRelease();
});
function cancelRelease(){
  clearTimeout(releaseTimer);
  releaseTimer=undefined;
  lastMelody=undefined;
}
function finishRelease(){
  cancelRelease();
  renderLive();
}
// Arm only on a real MIDI release. Polls and CC2 must never restart the timer.
function delayRelease(){
  const ms=Number(stopDelay.value);
  if(!ms || !lastMelody || document.hidden || releaseTimer!==undefined) return;
  releaseTimer=setTimeout(finishRelease,ms);
}
document.addEventListener?.("visibilitychange",()=>{
  if(document.hidden && releaseTimer!==undefined) finishRelease();
});
function playPreview(enabled,bank,note,drone,gate,level,...controls){
  // Keep only the existing melody voice alive. Drone controls and the live
  // note display follow input immediately, even during a short gap.
  if(!enabled || note!==null || lastMelody?.bank!==bank) cancelRelease();
  if(releaseTimer!==undefined){
    (window.localPlayer || preview).update(enabled,bank,lastMelody.note,drone,gate ?? false,level,...lastMelody.controls);
    return;
  }
  lastMelody=enabled && note!==null ? {bank,note,controls} : undefined;
  (window.localPlayer || preview).update(enabled,bank,note,drone,gate,level,...controls);
}
const playbackEngine = byId("playback-engine");
const sampleRateChoice = byId("sample-rate");
let previousRateChoice="0";
function selectedRate() {
  return sampleRateChoice?.value === "android" ? 48000 : Number(sampleRateChoice?.value || 0);
}
function audioControlsBusy(value) {
  if (sampleRateChoice) sampleRateChoice.disabled=value;
  if (playbackEngine) playbackEngine.disabled=value;
}
function showRate() {
  if (!sampleRateChoice) return;
  const hz = preview.context?.sampleRate;
  byId("active-rate").textContent = hz && selectedRate()===preview.requestedRate
    ? "Browser rate "+(hz/1000)+" kHz" : "Applies when the speaker starts";
}
if (sampleRateChoice && window.AudioContext) {
  byId("engine-controls").hidden=false;
  sampleRateChoice.value="0";
  showRate();
  sampleRateChoice.addEventListener("change", async () => {
    byId("engine-message").textContent="";
    if (!speakerOn) { previousRateChoice=sampleRateChoice.value; showRate(); return; }
    audioControlsBusy(true);
    speakerStarting=true;
    renderLive();
    try {
      await preview.start(selectedRate());
      previousRateChoice=sampleRateChoice.value;
    } catch {
      sampleRateChoice.value=previousRateChoice;
      byId("engine-message").textContent="Could not open that rate. Previous rate retained.";
    } finally {
      speakerStarting=false;
      audioControlsBusy(false);
      showRate();
      renderLive();
    }
  });
}
if (playbackEngine && window.isSecureContext && window.AudioWorkletNode && preview.chooseEngine) {
  byId("engine-controls").hidden=false;
  playbackEngine.value="standard";
  preview.onFallback = () => {
    playbackEngine.value="standard";
    byId("engine-message").textContent="Enhanced unavailable. Using Standard.";
    renderLive();
  };
  playbackEngine.addEventListener("change", async () => {
    audioControlsBusy(true);
    byId("engine-message").textContent="";
    try {
      await preview.chooseEngine(playbackEngine.value==="enhanced");
    } finally {
      audioControlsBusy(false);
      renderLive();
    }
  });
} else if (playbackEngine && sampleRateChoice) {
  playbackEngine.hidden=true;
  document.querySelector?.('label[for="playback-engine"]')?.setAttribute("hidden","");
}

const speaker = byId("speaker");
const droneLevel = byId("drone-level");
let levelBeforeMute;
const droneLevelValue = byId("drone-level-value");
droneLevel.addEventListener("input", () => {
  renderLive();
});
const touchMarkers = byId("touch-markers");
let lastTouchReply = 0, touchSequence = 0, latestTouchOn = null, latestBreathOn = false;
let displayedTouches;
const legacySensors = [["T1", 7], ["1", 6], ["2", 5], ["3", 4], ["4", 3], ["5", 2],
  ["T2", 10], ["6", 1], ["7", 0]];
const ohmiSensors = [["T1", 7], ["1", 3], ["2", 2], ["3", 1], ["4", 10]];
const ohmi7HoleSensors = [["T1", 7], ["1", 6], ["2", 5], ["3", 4], ["4", 3]];
// 26.3.24–25 used a strict T2 chart on the XIAO and S3 only.
function optionalBell(){
  const [a,b,c]=deviceState?.versionParts || [];
  return a>26 || (a===26 && (b>3 || (b===3 && c>=26)));
}
const localSingleHole={"name": "Single Hole Recorder", "tonic": 60, "drone": 36, "usesOn": false, "rows": [{"note": 60, "patterns": [2164195583]}, {"note": 62, "patterns": [2164130047]}, {"note": 64, "patterns": [2163998974]}, {"note": 65, "patterns": [2163933439]}, {"note": 66, "patterns": [2163605758]}, {"note": 67, "patterns": [2163212542]}, {"note": 68, "patterns": [2162950396]}, {"note": 69, "patterns": [2162163966]}, {"note": 70, "patterns": [2161508606]}, {"note": 70, "patterns": [2161115378]}, {"note": 71, "patterns": [2159018238]}, {"note": 71, "patterns": [2160066814]}, {"note": 72, "patterns": [2157969662]}, {"note": 73, "patterns": [2155872510]}, {"note": 74, "patterns": [2155806975]}, {"note": 74, "patterns": [2149581054]}, {"note": 75, "patterns": [2151547071]}, {"note": 76, "patterns": [2155610366]}, {"note": 77, "patterns": [2155479294]}, {"note": 78, "patterns": [2155086076]}, {"note": 79, "patterns": [2154823934]}, {"note": 80, "patterns": [2154299646]}, {"note": 81, "patterns": [2153775358]}, {"note": 82, "patterns": [2154168574]}, {"note": 83, "patterns": [2154561790]}, {"note": 84, "patterns": [2152464638]}, {"note": 86, "patterns": [2153382142]}, {"note": 87, "patterns": [2150629624]}, {"note": 90, "patterns": [2153513214]}, {"note": 91, "patterns": [2152202494]}]};
function dualChanter(s){
  const [major,minor,patch]=s?.versionParts || [];
  return (isXiao(s?.variantId) || s?.variantId===14) &&
    (major>26 || (major===26 && (minor>3 || (minor===3 && patch>=24))));
}
function hasBell(key){return key==="SINGLE HOLE RECORDER" && (optionalBell() || dualChanter(deviceState));}
const bellNotes=[{"note":59,"patterns":[2231305471]},{"note":61,"patterns":[2231239935]},{"note":63,"patterns":[2231108862]},{"note":85,"patterns":[2220492030]},{"note":88,"patterns":[2218132734]},{"note":89,"patterns":[2221671678]},{"note":89,"patterns":[2220623102]}];
const bellTables=new WeakMap();
// T2 is optional except where a bell note shares the hand position.
// Split D#6 by holes 5 and 6 so E6 alone owns the closed-bell overlap.
const optionalTables=new WeakMap();
function withOptionalBell(base){
  if(!optionalTables.has(base)){
    const rows=base.rows.map(row=>({...row,patterns:row.patterns.flatMap(code=>{
      if(code===0x803000f8) return [0x803000fc,0x803400fe,0x803604fe];
      const reserved=bellNotes.some(b=>b.patterns.some(p=>(p & 0xfbfffbff)===(code|0)));
      return [reserved ? (code|1024)>>>0 : code];
    })}));
    optionalTables.set(base,{...base,rows:rows.concat(bellNotes)});
  }
  return optionalTables.get(base);
}
function liveTable(key) {
  const base=key==="SINGLE HOLE RECORDER" ? localSingleHole : (window.openPipeFingerings ?? preview.fingerings)?.find(t => fingeringKey(t.name) === key);
  if(!base || !hasBell(key))return base;
  if(optionalBell())return withOptionalBell(base);
  if(!bellTables.has(base)){
    const rows=base.rows.map(r=>({...r,patterns:r.patterns.map(n=>(n|1024)>>>0)}));
    bellTables.set(base,{...base,rows:rows.concat(bellNotes)});
  }
  return bellTables.get(base);
}
function presetTonic() {
  return preview.samples?.tonics[names[deviceState?.active]] ??
    preview.samples?.tonics[Object.keys(preview.samples.tonics).find(name =>
      fingeringKey(name) === fingeringKey(names[deviceState?.active] ?? ""))] ?? liveTable(fingeringKey(names[deviceState?.active] ?? ""))?.tonic ?? 69;
}

const droneFor = tonic => tonic >= 24 ? tonic - 24 : tonic % 12;

function staffPosition(note) {
  const steps = [0, 0, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6];
  const diatonic = (Math.floor(note / 12) - 1) * 7 + steps[((note % 12) + 12) % 12];
  return 82 - (diatonic - 28) * 5;
}

function renderStaff(note) {
  const group = byId("staff-note");
  group.setAttribute("visibility", note === null ? "hidden" : "visible");
  if (note === null) return;
  const y = staffPosition(note);
  const pitch = noteNames[((note % 12) + 12) % 12];
  let ledgers = "";
  for (let line = 82; line <= y; line += 10) ledgers += `M82 ${line}h32 `;
  for (let line = 22; line >= y; line -= 10) ledgers += `M82 ${line}h32 `;
  const stemEnd = y + (y >= 52 ? -28 : 28);
  const top = Math.min(0, y - 14, stemEnd - 2);
  const bottom = Math.max(104, y + 14, stemEnd + 2);
  byId("live-staff").setAttribute("viewBox", `0 ${top} 140 ${bottom - top}`);
  byId("staff-ledgers").setAttribute("d", ledgers.trim());
  byId("staff-notehead").setAttribute("cy", y);
  byId("staff-stem").setAttribute("d", `M${y >= 52 ? 104 : 92} ${y}V${stemEnd}`);
  const accidental = byId("staff-accidental");
  accidental.textContent = pitch.slice(1);
  accidental.setAttribute("y", y + 7);
}

function playbackShift() {
  const base=soundState?.tonic !== undefined && (preview.samples || window.openPipeFingerings) ? soundState.tonic - presetTonic() : 0;
  return base+(window.localPlayer?.chanterShift?.() ?? 0);
}
function soundingNote(note, shift) {
  return Math.max(0, Math.min(127, note + shift));
}

// WARBL is a MIDI input only. Never send discovery or settings to its output.
const isWarbl = item => /warbl/i.test(item.name || "");
function playablePorts() {
  return [...midi.outputs.values()].filter(p=>p.state==="connected" && !isWarbl(p));
}
let warblActive=false, warblError="";
const heldNotes=new Map(), expressionByChannel=new Map();
// Treble staff, C4 = step zero. Keep the same sharp spelling as pcNote.
function miniStaff(n) {
  const raw=7*(Math.floor(n/12)-5)+[0,0,1,1,2,3,3,4,4,5,5,6][n%12];
  const octaves=raw>15 ? Math.ceil((raw-15)/7) : raw < -2 ? Math.floor((raw+2)/7) : 0;
  const step=raw-7*octaves, y=83-step*5, up=step<6;
  let lines="M3 33h66 M3 43h66 M3 53h66 M3 63h66 M3 73h66";
  for(let i=0;i>=step;i-=2) lines+=" M27 "+(83-i*5)+"h24";
  for(let i=12;i<=step;i+=2) lines+=" M27 "+(83-i*5)+"h24";
  const octave=octaves ? '<text x="5" y="'+(octaves>0?0:115)+'" font-size="13">'+
    (7*Math.abs(octaves)+1)+(Math.abs(octaves)===1 ? (octaves>0?"va":"vb") : (octaves>0?"ma":"mb"))+'</text>' : "";
  const sharp=pcNote(n).includes("♯") ? '<text x="10" y="'+(y+7)+'" font-size="23">♯</text>' : "";
  return '<svg class="mini-staff" aria-hidden="true" viewBox="0 -12 72 132" preserveAspectRatio="none" fill="currentColor">'+
    '<path d="'+lines+'" stroke="currentColor" stroke-width="1.4"/>'+octave+sharp+
    '<ellipse cx="39" cy="'+y+'" rx="7" ry="5" transform="rotate(-22 39 '+y+')"/>'+
    '<path d="M'+(up?45:33)+' '+y+'v'+(up?-31:31)+'" stroke="currentColor" stroke-width="2"/></svg>';
}
const fixedDo=["Do","Do♯","Re","Re♯","Mi","Fa","Fa♯","Sol","Sol♯","La","La♯","Ti"];
const pitchNames=n=>pcNote(n)+" · "+fixedDo[n%12]+(Math.floor(n/12)-1);
function showSoundingPitch(view,note,drone=null) {
  const row=byId(view+"-sounding");
  if(row.pitch===note && row.drone===drone) return;
  row.pitch=note;
  row.drone=drone;
  row.innerHTML=(note==null ? "Playing —" : "<strong>"+pitchNames(note)+"</strong>"+miniStaff(note))+
    (drone==null ? "" : "<span>Drone "+pitchNames(drone)+"</span>");
}
function chartStaff(n) {
  return miniStaff(n).replace('<svg ','<svg x="-36" y="31" width="72" height="108" color="#18362e" ');
}
const wb=id=>byId("warbl-"+id);
const bends=new Map(), buttonDown=new Set();
let droneMuted=false, suggestionKey, displayedPitch;
const seq=(start,count)=>Array.from({length:count},(_,i)=>start+i);
function choices(id,values,label,initial) {
  wb(id).replaceChildren(...values.map(v=>new Option(label(v),String(v))));
  wb(id).value=String(initial);
}
const sampleBanks = [8,3,4,5,6,7];
const sampleLabel = n => n === 8 ? "1740 Traverso" : soundNames[n];
choices("bank",sampleBanks,sampleLabel,8);
choices("shift",seq(-24,49),n=>n>0?"+"+n:String(n),0);
choices("range",[0,1,2,3,5,7,12,24,48],n=>n?"±"+n+" semitones":"Off",2);
choices("drone",[0,...seq(24,49)],n=>n?pcNote(n):"Off",0);
choices("cc",[-1,...seq(0,120).filter(n=>![2,7,11].includes(n))],n=>n<0?"Off":"CC "+n,-1);
const wbSettings=["bank","shift","range","drone","volume","mix","cc","reference"];
function restoreWarbl(id) {
  try {
    const v=window.localStorage.getItem("warbl."+id);
    if (v!==null && (["volume","mix"].includes(id) || Array.from(wb(id).options).some(o=>o.value===v))) wb(id).value=v;
  } catch {}
}
for(const id of wbSettings) {
  restoreWarbl(id);
  wb(id).addEventListener("input",()=>{
    try { window.localStorage.setItem("warbl."+id,wb(id).value); } catch {}
    if(id==="drone" || id==="cc") { droneMuted=false; buttonDown.clear(); }
    if(warblActive) playWarbl();
  });
}
async function loadReferences() {
  try { await preview.loadSamples?.(); }
  catch { wb("match").textContent="Reference charts unavailable."; return; }
  if(!warblActive || !preview.fingerings?.length) return;
  choices("reference",seq(0,preview.fingerings.length).filter(i=>!retiredFingerings.has(fingeringKey(preview.fingerings[i].name))),i=>preview.fingerings[i].name+" · "+pcNote(preview.fingerings[i].tonic),0);
  restoreWarbl("reference");
  suggestionKey=undefined;
  playWarbl();
}
let suggestedTable, suggestedColumns=[];
function suggestions(note,pitch) {
  const table=preview.fingerings?.[wb("reference").value];
  const shift=Number(wb("shift").value);
  const key=[table?.name,note,pitch,shift].join("/");
  if(key===suggestionKey) return;
  suggestionKey=key;
  const link=wb("chart"), img=wb("image"), status=wb("match");
  const name=table && fingeringKey(table.name);
  const file=fingeringCharts[name];
  link.hidden=!file;
  if(!file){ status.textContent="Choose a reference fingering."; return; }
  if(table!==suggestedTable){
    suggestedTable=table;
    suggestedColumns=chartPatterns(table,[26,3,20]);
    mountHighlights(wb("grid"),suggestedColumns,chartSensors(name).length);
    img.alt=fingeringLabel(table.name)+" fingering chart";
  }
  const matches=suggestedColumns.filter(p=>p.note===note);
  for(const p of suggestedColumns) p.node.classList.toggle("matching",p.note===note);
  status.textContent=note==null ? "Play a note to see suggested fingerings." :
    matches.length ? pcNote(pitch)+" · "+matches.length+" possible fingering"+(matches.length===1?"":"s") : "No matching pitch in this chart.";
  setLiveImage(img,link,"fingering-charts/"+file+"?v=26.2.57",shift,suggestedColumns,status);
}
function playWarbl() {
  const last=Array.from(heldNotes.values()).pop();
  const strength=last ? expressionByChannel.get(last.channel) ?? last.velocity : 0;
  const pitch=last ? soundingNote(last.note,Number(wb("shift").value)) : null;
  const bank=Number(wb("bank").value), drone=droneMuted?0:Number(wb("drone").value);
  const bend=(bends.get(last?.channel) || 0)*Number(wb("range").value);
  const key=[pitch,drone,last?.note].join("/");
  if(displayedPitch!==key) {
    displayedPitch=key;
    wb("note").textContent=last ? pcNote(pitch)+" · MIDI "+last.note : "—";
    wb("staff").innerHTML=last?miniStaff(pitch):"";
    wb("drone-display").textContent=drone?"Drone "+pitchNames(drone):"";
  }
  showSoundingPitch("warbl",pitch,drone || null);
  suggestions(last?.note,pitch);
  wb("pressure").value=strength;
  wb("strength").textContent=strength+" / 127";
  wb("bend").textContent="Bend "+Math.round(bend*100)+" cents";
  wb("level").textContent=wb("volume").value+"%";
  wb("mix-label").textContent=wb("mix").value+"%";
  wb("help").textContent=warblError || (speakerOn ? "Play your WARBL to hear "+(bank===8?"Traverso":soundNames[bank])+"." : "Turn on the computer speaker above, then play.");
  playPreview(speakerOn,bank,pitch,drone,Boolean(drone && last && strength),Number(wb("mix").value),bank===8,
    Number(wb("volume").value)/100 * strength/127,bend);
}
function warblMidi(event) {
  if (event.target.id!==inputId) return;
  const [code,key,value]=event.data, kind=code&240, channel=code&15;
  if(kind<128 || kind>=240) return;
  const type=["Off","On","Poly pressure","CC","Program","Pressure","Bend"][(kind-128)/16];
  wb("event").textContent="Channel "+(channel+1)+" · "+type+" "+key+" "+(value??"");
  const id=channel*128+key;
  if(kind===224) bends.set(channel,((value*128+key)-8192)/8192);
  else if(kind===176 && key===Number(wb("cc").value)) {
    if(value && !buttonDown.has(id)) droneMuted=!droneMuted;
    if(value) buttonDown.add(id); else buttonDown.delete(id);
  } else if (kind===144 && value) {
    heldNotes.delete(id);
    heldNotes.set(id,{channel,note:key,velocity:value});
  } else if (kind===128 || kind===144) {
    if(heldNotes.delete(id) && !heldNotes.size) delayRelease();
  }
  else if (kind===176 && [2,7,11].includes(key)) expressionByChannel.set(channel,value);
  else if (kind===208) expressionByChannel.set(channel,key);
  else if (kind===176 && key===121) { expressionByChannel.delete(channel); bends.delete(channel); }
  else if (kind===176 && (key===120 || key===123)) {
    cancelRelease();
    for (const [k,n] of heldNotes) if (n.channel===channel) heldNotes.delete(k);
  } else return;
  playWarbl();
}

function renderLive() {
  if (recorderActive || warblActive) {
    speaker.disabled = speakerStarting;
    speaker.setAttribute("aria-pressed", String(speakerOn));
    speaker.textContent = speakerOn ? tr("🔊 Speaker on") : tr("🔇 Speaker muted");
    if (warblActive) playWarbl(); else playRecorder();
    return;
  }
  const muted = (deviceState?.buttonFlags ?? 1) !== 1;
  const label = byId("drone-level-label");
  const caption = tr(muted ? "Drone muted" : "Drone level");
  if (label.textContent !== caption) label.textContent = caption;
  label.classList.toggle("muted", muted);
  if (muted && levelBeforeMute === undefined) {
    levelBeforeMute = droneLevel.value;
    droneLevel.value = "0";
  } else if (!muted && levelBeforeMute !== undefined) {
    droneLevel.value = levelBeforeMute;
    levelBeforeMute = undefined;
  }
  droneLevel.disabled = muted;
  const percent = muted ? "0%" : droneLevel.value + "%";
  if (droneLevelValue.textContent !== percent) droneLevelValue.textContent = percent;
  const tonic = soundingNote(soundState?.tonic ?? presetTonic(),window.localPlayer?.chanterShift?.() ?? 0);
  const played = liveNote === null ? null : soundingNote(liveNote, playbackShift());
  showSoundingPitch("live",played,soundState?.tonic===undefined ? null : currentDrone(tonic));
  byId("live-note").textContent = played === null ? "—" : noteLabel(played);
  renderStaff(played === null ? null : played - 12 * (Math.floor(tonic / 12) - 5));
  speaker.disabled = !soundState?.mask || speakerStarting;
  speaker.setAttribute("aria-pressed", String(speakerOn));
  speaker.textContent = speakerOn ? tr("🔊 Speaker on") : tr("🔇 Speaker muted");
  const usingBreath = Boolean(deviceState?.breathSupported && deviceState?.breathMode === 1) ||
    (deviceState?.variantId === 14 && deviceState?.breathMode === 1 &&
      (supportsAllBreathFingerings(deviceState) ||
        fingeringKey(names[deviceState.active]) === "GAITA GALEGA"));
  if (deviceState?.variantId === 15) {
    const master = Number(byId("op-master").value)/100;
    const level = usingBreath ? picoExpression ** 0.4 : 1;
    playPreview(speakerOn, soundState?.sound, played, currentDrone(tonic),
      usingBreath ? latestBreathOn : latestTouchOn, Number(droneLevel.value)*master,
      soundName(8)==="Traverso", master*level);
    return;
  }
  playPreview(speakerOn, soundState?.sound, played, currentDrone(tonic),
    usingBreath ? latestBreathOn : latestTouchOn,
    muted ? 0 : Number(droneLevel.value), soundName(8) === "Traverso",
    usingBreath && window.localPlayer?.coverage ? picoExpression ** 0.4 : 1);
}

function droneTonic() {
  return soundingNote(soundState.tonic,window.localPlayer?.chanterShift?.() ?? 0);
}
// Preserve the pitch class at the ends of the available drone range.
function fitDrone(note,limit=83) {
  while(note<24)note+=12;
  while(note>limit)note-=12;
  return note;
}
const currentDrone = tonic => soundState?.selectedDrone !== undefined && soundState.selectedDrone !== NONE
  ? soundState.selectedDrone : droneFor(tonic);

// Keep every alternative, including overlapping wildcards and duplicate columns.
function chartPatterns(table, version) {
  const legacyGaita = table.name === "GAITA GALEGA" && shortGaita(version);
  // Simulation data describes the latest source. Restore the former Bb6 on older boards.
  const rows = table.name==="GAITA GALEGA" && !revisedGaita(version)
    ? table.rows.map(row => row.note===84 ? {...row,patterns:row.patterns.filter(code=>code!==0x802000f0)}
      : row.note===94 ? {...row,patterns:[0x802000f0]} : row)
    : table.rows;
  return rows.filter(row => !legacyGaita || row.note <= 96)
    .flatMap(row => row.patterns.map(code => ({
      note: row.note, care: code & 0xffff, closed: (code >>> 16) & 0x7fff
    }))).sort((a,b) => a.note - b.note);
}
function chartMatches(patterns, mask) {
  return patterns.filter(p => (mask & p.care) === p.closed);
}
let chartTable, chartColumns = [], lastChartMask, chartShift;
function chartPitch(pattern) {
  return pcNote(soundingNote(pattern.note, chartShift));
}
function chartSensors(key) {
  if (key==="OH 4 C" || key==="OH 4 D") return ohmiSensors.slice(0,4);
  return key === "OHMI HIGHLAND" ? ohmiSensors :
    key === "OHMI HIGHLAND (7-HOLE)" ? ohmi7HoleSensors : legacySensors.filter(([name]) => name !== "T2");
}
// All exported charts share a 1400-unit viewBox with 15 columns per row.
// Each additional hole adds 36 units to a row, including the recorder bell.
function positionHighlight(node,index,count,holes) {
  const stride=176+36*holes;
  const height=165+stride*Math.ceil(count/15);
  node.style.left=(126+index%15*82)/14+"%";
  node.style.top=(120+Math.floor(index/15)*stride)*100/height+"%";
  node.style.width=78/14+"%";
  node.style.height=(stride-16)*100/height+"%";
}
function mountHighlights(grid,columns,holes) {
  grid.replaceChildren(...columns.map((pattern,i)=>{
    const node=document.createElement("span");
    node.className="chart-hit";
    positionHighlight(node,i,columns.length,holes);
    pattern.node=node;
    return node;
  }));
}
function clearLiveImage(img) {
  if(img.chartURL) URL.revokeObjectURL(img.chartURL);
  img.chartURL=img.chartKey=undefined;
  img.chartRequest=null;
}
async function setLiveImage(img,link,path,shift,columns,status,coverage) {
  const key=path+"@"+shift+(coverage?"@local":"");
  if(img.chartKey===key) return;
  clearLiveImage(img);
  img.chartKey=key;
  const request=img.chartRequest={};
  link.href=img.src=path;
  if(!shift && !coverage) return;
  try {
    const source=await chartSource(path);
    if(img.chartRequest!==request) return;
    const svg=shiftedChartSVG(source,columns.map(p=>p.note),shift,coverage);
    link.href=img.src=img.chartURL=URL.createObjectURL(new Blob([svg],{type:"image/svg+xml;charset=utf-8"}));
  } catch {
    if(img.chartRequest===request){
      status.hidden=false;
      status.textContent="Chart shown at original pitch. The live note follows transposition.";
    }
  }
}
function buildLiveChart(connected) {
  const activeName = connected && names[deviceState.active];
  const key = activeName && fingeringKey(activeName);
  const table = key && fingeringCharts[key] && liveTable(key);
  byId("live-chart").hidden = !table;
  const shift = table ? playbackShift() + (deviceState?.buttonShift || 0) : 0;
  if (chartTable === table) {
    if (table && shift !== chartShift) {
      // A held fingering may never send a new mask after a tuning change.
      chartShift = shift;
      updateMatchLabel(lastChartMask);
    }
    return;
  }
  chartShift = shift;
  chartTable = table;
  chartColumns = [];
  lastChartMask = undefined;
  const grid = byId("live-grid");
  grid.replaceChildren();
  if (!table) return;
  byId("live-preset").textContent = fingeringLabel(activeName);
  chartColumns=chartPatterns(table,deviceState.versionParts);
  mountHighlights(grid,chartColumns,chartSensors(key).length+(hasBell(key)?1:0));
  byId("live-match").textContent = "Waiting for sensors…";
}
function highlightChart(mask) {
  if (!chartTable || mask === lastChartMask) return;
  lastChartMask = mask;
  const matches = mask === undefined ? [] : chartMatches(chartColumns,mask);
  for (const pattern of chartColumns) {
    pattern.node.classList.toggle("matching",matches.includes(pattern));
  }
  updateMatchLabel(mask, matches);
}
function updateMatchLabel(mask, matches = mask === undefined ? [] : chartMatches(chartColumns,mask)) {
  byId("live-match").textContent = mask === undefined ? "Waiting for sensors…" :
    !matches.length ? "No match" : matches.map(p => chartPitch(p)).join("  ·  ");
}

function showTouches(mask) {
  highlightChart(mask);
  const key = fingeringKey(names[deviceState.active] ?? "");
  const sensors = hasBell(key) ? [...chartSensors(key),["T2 bell",10]] : key === "OHMI HIGHLAND" ? ohmiSensors :
    key === "OHMI HIGHLAND (7-HOLE)" ? ohmi7HoleSensors : legacySensors;
  const display = deviceState.active + ":" + mask;
  if (display !== displayedTouches) {
    touchMarkers.replaceChildren(...sensors.map(([name, bit]) => {
      const marker = document.createElement("li");
      const touched = Boolean(mask & (1 << bit));
      marker.textContent = name;
      marker.classList.toggle("thumb", name.startsWith("T"));
      marker.classList.toggle("touched", touched);
      marker.setAttribute("aria-label", tr(touched ? "{label} touched" : "{label} open", {label: name}));
      return marker;
    }));
    displayedTouches = display;
  }
  latestTouchOn = key!=="SINGLE HOLE RECORDER" && sensors === legacySensors && !["Cornemuse du Centre (16 pouces)", "Grande Cornemuse (20 pouces)"].some(name =>
    fingeringKey(name) === fingeringKey(names[deviceState.active])) ? Boolean(mask & (1 << 10)) : null;
  touchMarkers.hidden = false;
  byId("touch-status").textContent = "";
  renderLive();
}

// Optional chanter switch. A valid extended sensor reply confirms support.
const FN_APPLY=22, FN_SAVE=23;
const fnNames=["Disabled","Drone on/off","Next sound bank","MIDI Panic","Previous sound bank",
  "Next fingering","Previous fingering","Touch/Breath toggle","Transpose up 1 semitone",
  "Transpose down 1 semitone","MIDI CC","Recalibrate breath sensor"];
const dacActions=["DAC master volume down","DAC master volume up","DAC drone level down","DAC drone level up"];
function supportsIndicators(s){
  const [a,b,c]=s?.versionParts||[];
  return dualChanter(s) && (a>26 || b>3 || c>=25);
}
function showSwitchActivity(flags,count){
  for(let i=0;i<3;i++){
    const item=byId("fn-live-"+i);
    item.hidden=i>=count;
    const on=!!(flags&(1<<i));
    item.classList.toggle("pressed",on);
    const label="SW"+(i+1)+(on?" · Pressed":"");
    if(item.textContent!==label)item.textContent=label;
  }
}
function updateDacReadout(flags,master,drone){
  const level=(n,bit)=>n+"% "+(flags&bit ? "switch" : flags&64 ? "fixed" : "pot");
  const text=flags&8 ? "DAC master "+level(master,16)+" · Drone "+level(drone,32)
                     : "DAC unavailable. Volume actions affect onboard audio only.";
  const node=byId("fn-dac");
  if(node.textContent!==text)node.textContent=text;
}
const fnSlots=[0,1,2].map(i=>{
  const action=byId("fn-action-"+i), cc=byId("fn-cc-"+i);
  action.replaceChildren(...fnNames.map((label,id)=>new Option(label,String(id))));
  const refresh=()=>{byId("fn-label-"+i).hidden=action.value!=="10";};
  action.addEventListener("change",refresh);
  return {action,cc,refresh};
});
function supportsButton(state){
  const [major,minor,patch]=state?.versionParts || [];
  const minimum = isXiao(state?.variantId) ? 21 : state?.variantId===14 ? 19 : null;
  return minimum!==null && (major>26 || (major===26 && (minor>3 || (minor===3 && patch>=minimum))));
}
function setButtonFields(values){
  const names=supportsIndicators(deviceState)?fnNames.concat(dacActions):fnNames;
  fnSlots.forEach(({action,cc,refresh},i)=>{
    if(action.options.length!==names.length)
      action.replaceChildren(...names.map((label,id)=>new Option(label,String(id))));
    action.value=String(values[i]);cc.value=String(values[i+3]);refresh();
  });
}
function validButtonValues(v){
  return v.length===6 && v.every((n,i)=>Number.isInteger(n) && n>=0 &&
    (i<3 ? n<fnNames.length+(supportsIndicators(deviceState)?dacActions.length:0) : n<=119 && n!==2));
}
byId("fn-select").addEventListener("change",()=>{
  const s=deviceState;
  if(!s?.switchValues)return;
  s.switchIndex=Number(byId("fn-select").value);
  s.buttonValues=s.switchValues[s.switchIndex];
  setButtonFields(s.buttonValues);
  byId("fn-status").textContent="Apply or save before changing switches.";
});
async function writeButton(command){
  if(busy || !deviceState?.buttonValues || !output)return;
  const values=fnSlots.map(s=>Number(s.action.value));
  fnSlots.forEach(({cc},i)=>values.push(values[i]===10 ?
    (cc.value==="" ? NaN : Number(cc.value)) : deviceState.buttonValues[i+3]));
  const msg=byId("fn-status");
  if(!validButtonValues(values)){
    msg.textContent="Choose a whole CC number from 0 to 119, except CC2.";return;
  }
  const attempt=generation;
  busy=true;render();
  try{
    const index=deviceState.switchIndex||0;
    await request(command,index ? [index,...values] : values);
    if(attempt!==generation)return;
    deviceState.buttonValues=values;
    if(deviceState.switchValues)deviceState.switchValues[index]=values;
    setButtonFields(values);
    msg.textContent=command===FN_SAVE ? "Assignments saved on the chanter." : "Assignments applied until restart.";
  }catch(error){if(attempt===generation)msg.textContent=error.message;}
  finally{if(attempt===generation){busy=false;render();}}
}
byId("fn-apply").addEventListener("click",()=>writeButton(FN_APPLY));
byId("fn-save").addEventListener("click",()=>writeButton(FN_SAVE));
function readButtonState(data){
  const s=deviceState, sets=[Array.from(data.slice(17,23))];
  if(data.length===37)sets.push(Array.from(data.slice(27,33)));
  if(data.length===40 || data.length===43)sets.push(Array.from(data.slice(27,33)),Array.from(data.slice(33,39)));
  if(!sets.every(validButtonValues))return;
  const index=(s.switchIndex||0)<sets.length ? (s.switchIndex||0) : 0;
  const values=sets[index];
  if(!validButtonValues(values) || data[9]>=s.count || data[23]>3 ||
     (data[24]!==NONE && (data[24]<3 || data[24]>8)) ||
     data[25]>5 || data[26]<52 || data[26]>76)return;
  if([31,37,43].includes(data.length)){
    const [flags,master,drone]=data.slice(-4,-1);
    if(master>100 || drone>100)return;
    showSwitchActivity(flags,sets.length);
    updateDacReadout(flags,master,drone);
  }
  const first=!s.buttonValues || s.switchValues?.length!==sets.length;
  s.switchValues=sets;
  s.switchIndex=index;
  if(first){
    const select=byId("fn-select");
    select.replaceChildren(...sets.map((_,i)=>new Option("SW"+(i+1)+" · ELE"+(9+i),String(i))));
    select.value=String(index);
  }
  let changed=first;
  if(first){setButtonFields(values);byId("fn-status").textContent="Apply lasts until restart.";}
  s.buttonValues=values;
  const breath=Number(data[14]!==0);
  if(s.breathMode!==breath){
    s.breathMode=breath;
    byId("breath-choice").value=String(breath);
    changed=true;
  }
  if(data[9]!==s.active){
    s.active=data[9];updateFingeringChoices();
    if(soundState){
      soundState.selectedTonic=soundState.selectedDrone=NONE;
      soundState.tonic=presetTonic();
      updateTonicChoice(soundState.tonic);updateDroneChoice();
    }
    changed=true;
  }
  if(soundState){
    const delta=first ? 0 : data[25]-s.bankStep;
    const bank=soundState.browserOnly ? 3+(soundState.sound-3+delta+6)%6 : data[24];
    if(bank!==NONE && bank!==soundState.sound){
      soundState.sound=bank;updateSoundChoices();changed=true;
    }
  }
  s.bankStep=data[25];
  const shift=data[26]-64;
  if(s.buttonShift!==shift || s.buttonFlags!==data[23]){
    s.buttonShift=shift;s.buttonFlags=data[23];
    byId("fn-state").textContent=(data[23]&2 ? "Panic · " : "")+
      (data[23]&1 ? "Drone enabled" : "Drone muted")+" · Transpose "+(shift>0?"+":"")+shift;
    changed=true;
  }
  if(changed)render();
}

// Chanter calibration uses physical MPR121 indexes. Digital switches stay in Button Setup.
const PAD_GET=24, PAD_APPLY=25, PAD_SAVE=26, PAD_RECAL=27, PAD_DEFAULTS=28;
const padPanel=byId("op-pads"), padStatus=byId("op-pad-status"), padFields=byId("op-pad-fields");
let padSession="", padSeq=0, padPairs, padRows=[], padLast=0, padLayout;
function supportsPads(state){
  const [a,b,c]=state?.versionParts || [];
  return [1,3,14].includes(state?.variantId) && (a>26 || (a===26 && (b>3 || (b===3 && c>=28))));
}
function padMapping(key,sequential){
  const four=["OHMI HIGHLAND","OH 4 C","OH 4 D"].includes(key);
  const labels=["T1","1","2","3","4","5","6","7",key==="SINGLE HOLE RECORDER"?"T2 bell":"T2"];
  const pins=sequential ? [0,1,2,3,4,5,6,7,8] : four ? [9,4,2,1,5] : [9,10,6,7,4,2,1,0,5];
  const count=key==="OH 4 C" || key==="OH 4 D" ? 4 : four || key==="OHMI HIGHLAND (7-HOLE)" ? 5 : 9;
  return pins.slice(0,count).map((pin,i)=>({pin,label:labels[i]}));
}
function renderPads(connected){
  const enabled=connected && supportsPads(deviceState);
  padPanel.hidden=!enabled;
  if(!enabled)padPanel.open=false;
  const session=enabled ? [generation,inputId,deviceState.active].join("/") : "";
  if(session!==padSession){
    padSession=session;padPairs=undefined;padRows=[];padLast=0;padLayout=undefined;
    byId("op-pad-grid").replaceChildren();
    byId("op-pad-live").textContent="Waiting for readings…";
    padStatus.textContent="";
  }
  padFields.disabled=busy || !padPairs;
}
function pollPads(){
  if(!padSession || padPanel.hidden || !padPanel.open || busy || pending || document.hidden || !output)return;
  if(Date.now()-padLast>1000){
    byId("op-pad-live").textContent="Waiting for readings…";
    padFields.disabled=true;
  }
  padSeq=(padSeq+1)&127;
  try{output.send([...prefix,PAD_GET,padSeq,0,247]);}catch{padFields.disabled=true;}
}
padPanel.addEventListener("toggle",pollPads);
setInterval(pollPads,200);
function updatePads(data,refresh){
  const layout=data[12];
  if(!padPairs || layout!==padLayout){
    padLayout=layout;
    const grid=byId("op-pad-grid");
    grid.replaceChildren();
    padRows=padMapping(fingeringKey(names[deviceState.active]||""),layout).map(row=>{
      const name=document.createElement("span");
      name.textContent=row.label+" · E"+row.pin;
      grid.appendChild(name);
      const signal=document.createElement("span");
      row.meter=document.createElement("meter");row.meter.max=40;
      row.reading=document.createElement("output");
      signal.appendChild(row.meter);signal.appendChild(row.reading);grid.appendChild(signal);
      for(const field of ["Touch","Release"]){
        const input=document.createElement("input");
        input.type="number";input.min=1;input.max=127;input.step=1;input.required=true;
        input.setAttribute("aria-label",row.label+" "+field);
        grid.appendChild(input);row[field]=input;
      }
      return row;
    });
    refresh=true;
  }
  if(refresh){
    padPairs=Array.from(data.slice(13,37));
    for(const r of padRows){
      r.Touch.value=padPairs[2*r.pin];r.Release.value=padPairs[2*r.pin+1];
    }
  }
  if(data[6]===(PAD_GET|64)){
    padLast=Date.now();
    byId("op-pad-live").textContent=(layout?"Sequential":"Legacy")+" wiring · "+names[deviceState.active]+" · live counts";
    for(const r of padRows){
      const level=data[37+r.pin];
      r.meter.value=level;r.reading.textContent=String(level);
    }
    padFields.disabled=busy;
  }
}
function receivePads(data){
  if(data.length!==50 || data[49]!==247 || !prefix.every((b,i)=>data[i]===b) ||
      data[6]<88 || data[6]>92 || !padSession || data[12]>1)return false;
  if(data[6]===(PAD_GET|64)){
    if(!busy && data[7]===padSeq && data[9]===deviceState.active){
      if(data[8]){
        byId("op-pad-live").textContent="MPR121 read failed. Check the sensor connection.";
        padFields.disabled=true;
        for(const r of padRows){r.meter.value=0;r.reading.textContent="–";}
      }else updatePads(data,false);
    }
    return true;
  }
  if(pending && (pending.command|64)===data[6] && pending.id===data[7]){
    const done=pending;pending=undefined;clearTimeout(done.timer);
    if(data[8])done.reject(new Error(["","Invalid thresholds.","Save failed.","MPR121 write failed. Check the connection."][data[8]]||"Calibration failed."));
    else done.resolve(data);
  }
  return true;
}
async function writePads(cmd,trial=false){
  if(!padPairs || busy || pending || padFields.disabled || !output)return;
  const session=padSession;
  const values=padPairs.slice();
  if(cmd===PAD_APPLY || cmd===PAD_SAVE){
    for(const row of padRows){
      const touch=trial?5:Number(row.Touch.value), release=trial?3:Number(row.Release.value);
      if(!Number.isInteger(touch)||!Number.isInteger(release)||touch>127||release<1||release>touch){
        padStatus.textContent=row.label+" needs whole counts from 1 to 127. Release cannot exceed touch.";return;
      }
      values[row.pin*2]=touch;values[row.pin*2+1]=release;
    }
  }
  const attempt=generation;
  busy=true;render();
  try{
    const data=await request(cmd,cmd===PAD_APPLY || cmd===PAD_SAVE ? values : 0);
    if(session!==padSession)return;
    if(cmd!==PAD_RECAL)updatePads(data,true);
    padStatus.textContent=cmd===PAD_SAVE?"Saved on the chanter.":cmd===PAD_RECAL?"Baselines restarted. Thresholds unchanged.":
      cmd===PAD_DEFAULTS?"All pads restored to 1 / 1 until restart.":"Applied until restart.";
  }catch(error){if(session===padSession)padStatus.textContent=error.message;}
  finally{if(attempt===generation){busy=false;render();pollPads();}}
}
byId("op-pad-trial").addEventListener("click",()=>writePads(PAD_APPLY,true));
byId("op-pad-apply").addEventListener("click",()=>writePads(PAD_APPLY));
byId("op-pad-save").addEventListener("click",()=>writePads(PAD_SAVE));
byId("op-pad-reset").addEventListener("click",()=>writePads(PAD_RECAL));
byId("op-pad-defaults").addEventListener("click",()=>writePads(PAD_DEFAULTS));

function pollTouches() {
  if (!deviceState || !output || busy || document.hidden) return;
  touchSequence = (touchSequence + 1) % 128;
  try {
    output.send([...prefix, TOUCH_GET, touchSequence, supportsIndicators(deviceState) ? 4 : dualChanter(deviceState) ? 3 : supportsButton(deviceState) ? 2 : deviceState.sensorType ? 1 : 0, 0xf7]);
  } catch {
    return;
  }
  if (Date.now() - lastTouchReply > 900) {
    showSwitchActivity(0,deviceState.switchValues?.length||1);
    latestTouchOn = null;
    highlightChart(undefined);
    renderLive();
    touchMarkers.hidden = true;
    byId("touch-status").textContent = tr("Sensor display requires the current firmware.");
  }
}
setInterval(pollTouches, 100);
speaker.addEventListener("click", async () => {
  if (speakerOn) {
    speakerOn = false;
    if (recorderActive) pc("audio-status").textContent = "";
    latestTouchOn = null;
    renderLive();
    return;
  }
  const attempt = generation;
  warblError="";
  speakerStarting = true;
  renderLive();
  try {
    audioControlsBusy(true);
    const rate=selectedRate();
    try {
      await preview.start(rate);
    } catch (error) {
      if (!rate) throw error;
      previousRateChoice=sampleRateChoice.value="0";
      await preview.start(0);
      byId("engine-message").textContent="Requested rate unavailable. Using Auto.";
    }
    if (attempt === generation) speakerOn = true;
    if (attempt === generation && recorderActive) pc("audio-status").textContent = "";
    byId("speaker-status").textContent = "";
  } catch (error) {
    if (attempt === generation && warblActive) warblError=error.message;
    else if (attempt === generation) byId(recorderActive ? "pc-audio-status" : "speaker-status").textContent = error.message;
  } finally {
    audioControlsBusy(false);
    showRate();
    speakerStarting = false;
    render();
  }
});

function render() {
  const connected = Boolean(deviceState && output);
  renderPads(connected);
  connect.textContent = warblActive ? "WARBL connected" : recorderActive ? (retryRecorder?"Reconnecting MIDI…":"PicoRecorder connected") : connected ? tr("Chanter connected") : tr("Connect MIDI");
  if (recorderActive) {
    pc("model").textContent = recorderModel(output);
    const midiLabel = recorderTransport(output);
    pc("output").textContent = midiLabel;
  }
  if(byId("op-pico")) byId("op-pico").hidden=!(connected && deviceState.variantId===15);
  firmware.hidden = !connected;
  if (connected) {
    const id = deviceState.variantId;
    const version = deviceState.versionLabel.replace(/^[AM]/, "");
    byId("board-model").textContent = boardName(id);
    byId("firmware-version").textContent = tr("Firmware {version}", {version});
    const hardware = deviceState.audioStatus;
    const mode = (hardware === undefined ? hasAudio(id) : hardware === 2) ? tr("MIDI + audio") : "MIDI";
    const detail = hardware === 1 ? tr("No audio module detected") :
      hardware === 3 ? tr("Audio module detected, setup failed") : "";
    byId("midi-mode").textContent = id===15 && picoLink ? picoLink : detail ? `${mode} · ${detail}` : mode;
  }
  soundSection.hidden = !connected || !soundState?.mask;
  const canChooseSound = soundChoice.options.length > 1 ||
    (soundChoice.options.length === 1 && Number(soundChoice.value) !== soundState?.sound);
  byId("sample-controls").hidden = !canChooseSound;
  soundChoice.disabled = soundSection.hidden || !canChooseSound || busy;
  applySound.disabled = soundChoice.disabled || Number(soundChoice.value) === soundState?.sound;
  byId("sound-current").textContent = soundName(soundState?.sound) || "—";
  const tonicAvailable = !soundSection.hidden && soundState?.tonic !== undefined;
  byId("tonic-controls").hidden = !tonicAvailable;
  byId("tonic-unavailable").hidden = soundSection.hidden || tonicAvailable;
  byId("tonic-readouts").hidden = !tonicAvailable;
  tonicChoice.disabled = !tonicAvailable || busy;
  applyTonic.disabled = tonicChoice.disabled || Number(tonicChoice.value) === soundState?.selectedTonic;
  const droneAvailable = tonicAvailable && (soundState.browserOnly || soundState.selectedDrone !== undefined);

  byId("drone-controls").hidden = !droneAvailable;
  byId("lc-reset").hidden=byId("reset-tuning-help").hidden=!tonicAvailable;
  byId("drone-unavailable").hidden = !tonicAvailable || droneAvailable;
  setDroneLimit(soundState?.browserOnly || (deviceState?.variantId===3 && supportsButton(deviceState)) ? 83 : 71);
  droneChoice.disabled = !droneAvailable || busy;
  applyDrone.disabled = droneChoice.disabled || Number(droneChoice.value) === currentDrone(soundState.tonic);
  byId("reset-tonic").disabled = tonicChoice.disabled;
  if (tonicAvailable) {
    byId("tonic-current").textContent = noteLabel(soundState.tonic);
    const actualBass=currentDrone(soundingNote(soundState.tonic,window.localPlayer?.chanterShift?.() ?? 0));
    byId("drone-current").textContent = noteLabel(actualBass);
    if(window.localPlayer && actualBass!==window.localPlayer.lastBass){
      window.localPlayer.lastBass=actualBass;
      if(actualBass>=24 && actualBass<=83)droneChoice.value=String(actualBass);
    }
    if(window.localPlayer)applyDrone.disabled=droneChoice.disabled || Number(droneChoice.value)===actualBass;
  }
  renderLive();
  buildLiveChart(connected);
  renderChart(connected);
  const supportsLayout = connected && deviceState.layout !== undefined;
  layoutChoice.disabled = !supportsLayout || busy;
  saveLayout.disabled = layoutChoice.disabled || layoutChoice.value === "" ||
    (Number(layoutChoice.value) === deviceState.layout && deviceState.layoutSaved !== false);
  byId("layout-status").textContent = !connected ? tr("Connect your chanter first.") :
    !supportsLayout ? tr("Layout selection requires firmware 26.3.9 or later.") :
    deviceState.layout === NONE ? tr("Choose and save the layout that matches your chanter.") :
    deviceState.layoutSaved === false ? tr("Layout inferred from the current fingering; save it to lock the layout.") :
    tr("Layout saved on the chanter.");
  preset.disabled = !connected || busy;
  const breathAvailable = connected && deviceState.breathMode !== undefined &&
    (deviceState.breathSupported || (deviceState.variantId === 14 &&
      (supportsAllBreathFingerings(deviceState) || fingeringKey(names[deviceState.active]) === "GAITA GALEGA")));
  const hasButton=connected && !!deviceState.buttonValues;
  const multi=hasButton && deviceState.switchValues?.length>1;
  byId("fn-activity").hidden=byId("fn-dac").hidden=!(hasButton && supportsIndicators(deviceState));
  byId("fn-choose").hidden=!multi;
  byId("fn-select").disabled=busy || !multi;
  if(hasButton) byId("fn-help").textContent=dualChanter(deviceState) &&
    deviceState.versionParts[0]>=27
    ? (multi ? deviceState.switchValues.length+" buttons configured. Apply or save each before selecting another." : "SW1 configured. See Wiring.h for the selected wiring layout.")
    : multi
    ? "Not all three switches may be connected. Apply or save each switch before selecting another."
    : dualChanter(deviceState) && isXiao(deviceState.variantId)
    ? "Legacy electrodes. Use ELE11 for a split DAC or D10 for shared wiring."
    : isXiao(deviceState.variantId)
    ? "XIAO RP2040 · Connect a normally open momentary switch between D10 (GPIO3) and GND. Release it after startup."
    : "ESP32-S3 · Assign the function switch after startup.";
  byId("op-function").hidden=!hasButton;
  if(!hasButton)byId("op-function").open=false;
  byId("fn-apply").disabled=byId("fn-save").disabled=busy || !hasButton;
  for(const slot of fnSlots)slot.action.disabled=slot.cc.disabled=busy || !hasButton;
  const timingAvailable = connected && deviceState.latency !== undefined;
  byId("op-latency").hidden = !timingAvailable;
  byId("op-samples").disabled = byId("op-hold").disabled = !timingAvailable || busy;
  if (timingAvailable && !busy) {
    byId("op-samples").value = String(deviceState.latency);
    byId("op-hold").value = String(deviceState.hold);
  }
  byId("breath-controls").hidden = !breathAvailable;
  const rangeAvailable = breathAvailable && !!deviceState.sensorType;
  byId("op-range").hidden = !rangeAvailable;
  for (const key of ["op-low","op-high","op-range-apply","op-range-save","op-range-reset"])
    byId(key).disabled = busy || !rangeAvailable;
  byId("breath-choice").disabled = !breathAvailable || busy;
  byId("apply-breath").disabled = !breathAvailable || busy ||
    Number(byId("breath-choice").value) === deviceState.breathMode;
  const breathSaveAvailable = breathAvailable && deviceState.savedBreathMode !== undefined;
  byId("save-breath").hidden = !breathSaveAvailable;
  byId("save-breath").disabled = !breathSaveAvailable || busy ||
    Number(byId("breath-choice").value) !== deviceState.breathMode ||
    deviceState.breathMode === deviceState.savedBreathMode;
  byId("breath-save-hint").hidden = !breathSaveAvailable;
  byId("breath-legacy-hint").hidden = breathSaveAvailable;
  apply.disabled = !connected || busy || preset.value === "" || Number(preset.value) === deviceState?.active;
  save.disabled = !connected || busy || deviceState?.active === deviceState?.saved;
  byId("current").textContent = connected ? names[deviceState.active] : "—";
  byId("startup").textContent = !connected ? "—" :
    deviceState.saved === NONE ? tr("Firmware default") : names[deviceState.saved];
}

// PC9 is a separate SysEx reply type, never a chanter variant.
// Tables generated from V9. Original Teensycorder sketch © 2020 Michael Koopman, KOOP Instruments.
// GPL-3.0-or-later · https://www.koopinstruments.com/instrument-projects/teensycorder
const recorderCharts = [[[4095, 59], [2047, 60], [1023, 61], [1535, 61], [511, 62], [255, 63, 1536], [383, 63, 1536], [127, 64, 1536], [1983, 65], [447, 66], [31, 67, 1536], [111, 68, 1920], [15, 69, 1536], [55, 70, 1536], [7, 71, 1536], [11, 72, 1536], [8, 73, 1536], [9, 73, 1536], [3, 73, 1536], [504, 74, 1536], [125, 76, 1536], [445, 77, 1536], [93, 78, 1536], [29, 79, 1536], [45, 80, 1536], [13, 81, 1536], [493, 82, 1536], [109, 83, 1536], [101, 84, 1536], [1973, 85], [437, 86]], [[4095, 59], [2047, 60], [1023, 61], [511, 62], [255, 63, 1536], [127, 64, 1536], [1983, 65], [479, 66, 1536], [31, 67, 1536], [111, 68, 1920], [15, 69, 1536], [471, 70, 1536], [55, 70, 1536], [27, 71, 1536], [7, 71, 1536], [11, 72, 1536], [12, 73, 1536], [3, 73, 1536], [2044, 74], [8, 74, 1536], [508, 75], [504, 75, 1536], [125, 76, 1536], [445, 77, 1536], [93, 78, 1536], [29, 79, 1536], [45, 80, 1536], [13, 81, 1536], [461, 82, 1536], [109, 83, 1536], [101, 84, 1536], [2485, 85, 1536], [437, 86, 1536], [473, 87, 1536], [25, 87, 1536], [2521, 88, 1536], [2157, 89, 1536], [2165, 89, 1536], [117, 90, 1536], [37, 91, 1536]]];
// [closed pads, MIDI pitch, optional pads]. Keep in sync with singleTable.
// Hole 7 can support the little finger except where it distinguishes notes.
recorderCharts.push([
  [0xfff, 59, 0x000],
  [0x7ff, 60, 0x000],
  [0x9ff, 61, 0x000],
  [0x1ff, 62, 0x000],
  [0x87f, 63, 0x600],
  [0x07f, 64, 0x600],
  [0x7bf, 65, 0x000],
  [0x1df, 66, 0x600],
  [0x01f, 67, 0x600],
  [0x06f, 68, 0x780],
  [0x00f, 69, 0x600],
  [0x1d7, 70, 0x600],
  [0x017, 70, 0x660],
  [0x01b, 71, 0x600],
  [0x007, 71, 0x600],
  [0x00b, 72, 0x600],
  [0x003, 73, 0x600],
  [0x00c, 73, 0x600],
  [0x7fc, 74, 0x000],
  [0x008, 74, 0x600],
  [0x1f8, 75, 0x004],
  [0x07d, 76, 0x600],
  [0x1bd, 77, 0x600],
  [0x05d, 78, 0x780],
  [0x01d, 79, 0x600],
  [0x02d, 80, 0x600],
  [0x00d, 81, 0x600],
  [0x1cd, 82, 0x600],
  [0x06d, 83, 0x600],
  [0x065, 84, 0x600],
  [0x9b5, 85, 0x600],
  [0x1b5, 86, 0x600],
  [0x019, 87, 0x7c0],
  [0x9d9, 88, 0x600],
  [0x86d, 89, 0x600],
  [0x875, 89, 0x600],
  [0x075, 90, 0x600],
  [0x025, 91, 0x600],
]);
const profileNames=["Double Hole Recorder","Original Teensycorder","Single Hole Recorder"];
let recorderBell=false;
const optionalRecorderRows=recorderCharts[2].flatMap(([closed,note,either=0])=>{
  if(note===87)return [[0x019,87,0xf80],[0x059,87,0xe00],[0x1d9,87,0x600]];
  const reserved=recorderCharts[2].some(([other])=>other===(closed|0x800));
  return [[closed,note,reserved ? either : either|0x800]];
});
function recorderRows(profile){
  return profile===2 && recorderBell ? optionalRecorderRows : recorderCharts[profile];
}
function recorderKey(profile,mask) {
  if (profile===0 && mask!==4095 && (mask & ~0x600)!==0x803) return mask & 2047;
  if (profile===2) {
    if (mask & 0x180) mask |= 0x180;
    if (mask & 0x600) mask |= 0x600;
  }
  return mask;
}
function recorderMatch(profile,mask) {
  const key=recorderKey(profile,mask);
  return recorderRows(profile).find(([closed,,either=0])=>(key & ~either)===closed);
}

const recorderPorts = new Set();
const wifiRecorderPorts = new Map();
function recorderTransport(item) {
  return wifiRecorderPorts.get(item?.id)?.transport ||
    (/bluetooth|\bble\b/i.test(item?.name || "") ? "BLE MIDI" : /usb/i.test(item?.name || "") ? "USB MIDI" : "MIDI");
}
function recorderPortLabel(item) {
  const model = recorderModel(item);
  if (model !== "Pico 2w wifi" && model !== "Pico 2W Wireless") return model;
  const transport = recorderTransport(item);
  return transport === "MIDI" ? model : model + " · " + transport;
}
function recorderModel(item) {
  if (wifiRecorderPorts.get(item?.id)?.combined || /pico\s*2w\s+wireless/i.test(item?.name || ""))
    return "Pico 2W Wireless";
  return wifiRecorderPorts.has(item?.id) || /pico\s*2w\s+wifi/i.test(item?.name || "")
    ? "Pico 2w wifi" : item?.name || "PicoRecorder";
}
function markWifiRecorder(transport) {
  if (!output) return;
  wifiRecorderPorts.set(output.id,{transport,combined:combinedRadio});
  pc("output").textContent = transport;
  pc("model").textContent = recorderModel(output);
  renderPortOptions();
}
let recorderVersionSequence, oldDisplayFirmware = false;
let recorderActive = false, recorderPoll, recorderWrite, recorderLast, recorderMask, recorderProfile;
const pc = key => byId("pc-" + key);
// Pico 2 W recorder only. Wait for a capability reply before exposing controls.
const joy = key=>pc("joy-"+key);
const joyActions=["Disabled","Pitch bend down","Pitch bend up","Modulation (CC1)","Expression (CC11)","Volume (CC7)","Sustain","Portamento","Drone hold","Octave up","Octave down","Semitone up","Semitone down","MIDI CC","MIDI panic"];
const joyFlags=["enable","fx","fy","lock"];
const joyKeys=["dead","x","y","curve","filter","span","a0","a1","a2","a3","c0","c1","c2","c3"];
let joyConfig, joyRequest, joyLive, joySpan=2, joyMod=0, joyGain=127, joyExpr=127;
function joystickReset(){
  pc("joy").hidden=true;
  pc("joy").open=false;
  joyRequest=joyConfig=joyLive=undefined;
  joySpan=2; joyMod=0; joyGain=joyExpr=127;
  joy("status").textContent=joy("readout").textContent="";
  joystickBusy(false);
}
function joystickBusy(busy){
  for(const key of ["fields","enable","centre","apply","save"])joy(key).disabled=busy;
}
function joyField(i){
  joy("cfield"+i).hidden=joy("a"+i).value!=="13";
}
function joyOptions(key,names,values){
  joy(key).replaceChildren(...names.map((name,i)=>new Option(name,String(values?values[i]:i))));
}
for(let i=0;i<4;i++){
  joyOptions("a"+i,joyActions);
  joy("a"+i).addEventListener("change",()=>joyField(i));
}
joyOptions("curve",["Linear","Progressive","Soft"]);
joyOptions("filter",["Off","Low","Medium","High"]);
const joyRanges=[1,2,3,5,12];
joyOptions("span",joyRanges.map(n=>"±"+n+" semitones"),joyRanges);
// RF Plus optional extension. A matching GET reply is the capability check.
const sensor = key => pc("sensor-"+key);
let sensorProbe=false, sensorPending, sensorLive, sensorTurn=false;
function sensorReset(){
  sensorProbe=sensorTurn=false;
  sensorPending=sensorLive=undefined;
  pc("sensors").hidden=true;
  pc("sensors").open=false;
  sensor("fields").disabled=false;
  sensor("status").textContent=sensor("watch").textContent="";
  for(let i=0;i<12;i++){
    sensor("meter"+i).value=0;
    sensor("level"+i).textContent="–";
  }
}
function sensorSend(cmd){
  if(!output || !recorderActive || sensorPending || recorderWrite)return;
  const data=[];
  if(cmd===47 || cmd===48){
    for(let i=0;i<12;i++)data.push(Number(sensor("trim"+i).value)+20);
    data.push(+sensor("auto").checked,Number(sensor("gap").value),Number(sensor("release").value),
      Number(sensor("pad").value),sensor("enable").checked?Number(sensor("depth").value):0);
    if(sensor("fields").querySelector?.(":invalid") || data.some(v=>!Number.isInteger(v)||v<0||v>127)){
      sensor("status").textContent="Check the highlighted values and use whole numbers.";return;
    }
  }
  const id=sequence=(sequence+1)%128;
  const req=sensorPending={cmd,id};
  sensor("fields").disabled=true;
  sensor("status").textContent=cmd===50?"Keep all holes clear during calibration…":"Waiting for recorder…";
  const fail=()=>{
    if(sensorPending!==req)return;
    sensorPending=undefined;
    sensor("fields").disabled=false;
    sensor("status").textContent="No reply. Check the recorder connection.";
  };
  try{output.send([...prefix,cmd,id,83,...data,247]);}catch{fail();return;}
  setTimeout(fail,cmd===50?4500:2200);
}
function sensorReply(d){
  if(d[8]!==83 || d[d.length-1]!==247 || !prefix.every((v,i)=>d[i]===v))return false;
  if(d.length===35 && d[6]===113 && d[7]===sensorLive && !pc("sensors").hidden){
    sensorLive=undefined;
    sensor("watch").textContent=d[9]?"No pad readings. Check the MPR121.":"";
    for(let i=0;i<12;i++){
      const level=d[10+i], trigger=d[22+i];
      sensor("meter"+i).max=Math.max(trigger*2,level);
      sensor("meter"+i).value=d[9]?0:level;
      sensor("level"+i).textContent=d[9]?"–":level+" / "+trigger;
    }
    return true;
  }
  if(!sensorPending || d.length!==28 || d[6]!==64+sensorPending.cmd || d[7]!==sensorPending.id)return false;
  const {cmd}=sensorPending;
  sensorPending=undefined;
  sensor("fields").disabled=false;
  if(d[9]){
    sensor("status").textContent=["","Check the values.","Stop playing, mute the drone and release all pads.","Could not save to the recorder.","Check the MPR121."][d[9]]||"Sensor request failed.";
    return true;
  }
  if(cmd!==50){
    for(let i=0;i<12;i++)sensor("trim"+i).value=d[10+i]-20;
    sensor("auto").checked=!!d[22];
    sensor("gap").value=d[23];
    sensor("release").value=d[24];
    sensor("pad").value=d[25];
    sensor("enable").checked=!!d[26];
    sensor("depth").value=d[26]||15;
  }
  pc("sensors").hidden=false;
  sensor("status").textContent=({46:"",47:"Applied until restart.",48:"Sensor defaults saved.",50:"Pads recalibrated.",51:"Factory sensor settings restored and saved."})[cmd];
  return true;
}
for(const [key,cmd] of [["apply",47],["save",48],["calibrate",50],["restore",51]]){
  sensor(key).addEventListener("click",()=>{
    if(cmd!==51 || window.confirm("Replace saved sensor adjustments with factory settings? Other settings stay unchanged."))sensorSend(cmd);
  });
}
sensorReset();

// Motion capability is confirmed by a private sensor reply. The Wi-Fi
// credential panel and the joystick probe use independent transactions.
const mo=k=>pc("motion-"+k);
const motionFlags=["enable","ip","ir","it",null,"gestures"];
const motionKeys=["pitch","roll","turn","sensitivity","dead","smooth","range","toggle","centre","up","down","shake","threshold"];
let motionCfg, motionPending, motionLive, motionProbe=false, motionAlternate=false;
function sensorReport(d){
  const hex=v=>"0x"+v.toString(16).padStart(2,"0").toUpperCase();
  const seen=d[11], identified=d[12];
  const list=[0x28,0x29,0x68,0x69].map((addr,i)=>{
    const bit=1<<i;
    if(!(seen&bit))return hex(addr)+" no reply";
    if(!(identified&bit))return hex(addr)+" ID unreadable";
    const id=d[13+2*i]+128*d[14+2*i];
    if(i>=2 && id===0x98)return hex(addr)+" ID 0x98 (ICM-20689 · six-axis sensor)";
    return hex(addr)+" ID "+hex(id)+(id===(i<2?160:104)?" (initialisation failed)":" (unexpected ID)");
  });
  return list.join(" · ")+". Stop playing before rescanning. Check power, ground, D4/SDA and D5/SCL with power off.";
}
function motionMissing(report,canScan){
  motionCfg=undefined;
  pc("motion").hidden=false;
  mo("model").textContent="Sensor unavailable";
  mo("fields").hidden=mo("watch").hidden=true;
  mo("diagnostic").hidden=false;
  mo("scan").hidden=!canScan;
  mo("report").textContent=report;
  mo("status").textContent="";
}
mo("scan").addEventListener("click",()=>motionSend(40));
function motionReset(){
  mo("diagnostic").hidden=true;
  mo("watch").hidden=mo("fields").hidden=false;
  motionCfg=motionPending=motionLive=undefined;
  motionProbe=motionAlternate=false;
  pc("motion").hidden=true;pc("motion").open=false;
  mo("status").textContent=mo("read").textContent=mo("quality").textContent="";
  mo("bno").hidden=true;
  mo("fields").disabled=false;
}
function recorderSpan(){return motionCfg && (motionCfg[0]&1)?motionCfg[7]:joySpan;}
function motionOptions(k,names,values){
  mo(k).replaceChildren(...names.map((name,i)=>new Option(name,String(values?values[i]:i))));
}
const routes=["Off","Expression · CC11","Pitch bend","Vibrato · CC1","Volume · CC7"];
const routeValues=[0,1,2,3,4];
for(let i=0;i<120;i++)if(![1,2,7,11].includes(i)){routes.push("MIDI CC "+i);routeValues.push(5+i);}
for(const k of ["pitch","roll","turn"])motionOptions(k,routes,routeValues);
for(const k of ["toggle","centre"])motionOptions(k,["Unassigned","SW5","SW6","SW7","SW8"]);
for(const k of ["up","down","shake"])motionOptions(k,["Off","Octave up","Octave down","Grace note","Trill","Semitone up","Semitone down"]);
motionOptions("range",joyRanges.map(v=>"±"+v+" semitones"),joyRanges);
motionOptions("smooth",["Off","Low","Medium","High"]);
function motionSend(cmd){
  if(retryRecorder)return;
  if(!output||!recorderActive||recorderWrite||motionPending)return;
  const data=[];
  if(!mo("bno").hidden && motionCfg && cmd!==40){
    const mode=Number(mo("mode").value);
    if(cmd===45)data.push(mode);
    else if(mode!==Number(!!(motionCfg[0]&64))){
      mo("status").textContent="Select Set sensor mode first.";return;
    }
  }
  if(cmd===41||cmd===42){
    if(!motionCfg)return;
    const a=motionKeys.map(k=>mo(k).value===""?NaN:Number(mo(k).value));
    const selected=a.slice(0,3).filter(Boolean);
    if(!a.every(Number.isInteger)||a[3]<1||a[3]>100||a[4]<0||a[4]>30||a[12]<40||a[12]>125){
      mo("status").textContent="Check sensitivity (1–100), dead zone (0–30) and flick threshold (40–125).";return;
    }
    if(new Set(selected).size!==selected.length || (a[7] && a[7]===a[8])){
      mo("status").textContent="Use each motion action and switch only once.";return;
    }
    data.push(motionFlags.reduce((m,k,i)=>k&&mo(k).checked?m|(1<<i):m,0),...a);
  }
  const id=sequence=(sequence+1)%128;
  const req=motionPending={id,cmd};
  mo("fields").disabled=true;
  const fail=()=>{
    if(motionPending!==req)return;
    motionPending=undefined;mo("fields").disabled=false;
    mo("status").textContent="No reply. Check the recorder connection.";
  };
  try{output.send([...prefix,cmd,id,77,...data,247]);}catch{fail();return;}
  setTimeout(fail,2000);
}
function motionReply(d){
  if(d[8]!==77||d[d.length-1]!==247||!prefix.every((v,i)=>d[i]===v))return false;
  if((d.length===19 || d.length===21) && d[6]===108 && d[7]===motionLive && motionCfg){
    if(d[9]===4 && /nRF/i.test(output?.name||"")){
      motionMissing("Motion readings stopped. Stop playing and scan again.",true);return true;
    }
    const values=[10,12,14].map(i=>(d[i]+128*d[i+1]-8192)/10);
    const move=[""," · Flick up"," · Flick down"," · Shake"][d[17]]||"";
    const compass=!!(motionCfg[0]&64);
    if(!mo("bno").hidden && d.length===21){
      const sys=d[18]>>2, mag=d[19]&3;
      mo("quality").textContent=compass?"Compass "+mag+"/3 · System "+sys+"/3 · "+
        (mag>=2 && sys>0?"Ready":"Keep rotating slowly"):"Six-axis · magnetometer off";
    }
    mo("read").textContent=d[9]===4?"Sensor unavailable":d[9]?"Waiting for a reading":
      (d[16]?"Active":motionCfg[0]&1?"Paused":"Off")+" · Pitch "+values[0].toFixed(1)+"° · Roll "+values[1].toFixed(1)+"°"+(compass?" · Heading offset ":" · Turn ")+values[2].toFixed(1)+(compass?"°":"°/s")+move;
    mo("dot").style.left=(50+Math.max(-46,Math.min(46,values[1])))+"%";
    mo("dot").style.top=(50-Math.max(-46,Math.min(46,values[0])))+"%";
    return true;
  }
  if((d.length!==31 && d.length!==32)||!motionPending||d[6]!==64+motionPending.cmd||d[7]!==motionPending.id)return false;
  const cmd=motionPending.cmd;
  motionPending=undefined;mo("fields").disabled=false;
  if(d[9]===4 && cmd===40 && (d[10]===68 || /nRF/i.test(output?.name||""))){
    const detailed=d[10]===68;
    motionMissing(detailed?sensorReport(d):"Recorder reports no motion sensor. Check wiring and use v16.0 or later for chip diagnostics.",detailed);
    return true;
  }
  if(d[9]){
    mo("status").textContent=["","Check the motion settings.","Stop playing and release the switches and drone.","Could not save.","Motion sensor unavailable.","Hold still, wait for live readings and calibrate first."][d[9]]||"Motion error.";
    return true;
  }
  mo("diagnostic").hidden=true;
  mo("watch").hidden=mo("fields").hidden=false;
  const model=d.length===32?d[30]:0x68;
  const icm=model===0x38 || model===0x39;
  const address=icm?model+0x30:model;
  const bno=address===0x28 || address===0x29;
  motionCfg=Array.from(d.slice(10,30));
  mo("model").textContent=(bno?"BNO055":icm?"ICM-20689":"MPU6050")+" · 0x"+address.toString(16);
  mo("bno").hidden=!bno;
  mo("mode").value=motionCfg[0]&64?"1":"0";
  if(cmd===45){
    mo("enable").checked=!!(motionCfg[0]&1);
    mo("quality").textContent="";
    mo("status").textContent=motionCfg[0]&16?"Mode unchanged.":"Wait for readings, calibrate, enable and save.";
    return true;
  }
  if(cmd!==43){
    motionKeys.forEach((k,i)=>mo(k).value=String(motionCfg[1+i]));
    motionFlags.forEach((k,i)=>{if(k)mo(k).checked=!!(motionCfg[0]&(1<<i));});
  }
  pc("motion").hidden=false;
  mo("status").textContent=[motionCfg[0]&16?"Position calibrated.":"Calibrate before enabling motion.","Applied until restart.","Motion settings and position saved.","Position calibrated. Save to keep it after restart."][cmd-40];
  return true;
}
for(const [k,cmd] of [["apply",41],["save",42],["calibrate",43],["change",45]])mo(k).addEventListener("click",()=>motionSend(cmd));
pc("motion").addEventListener("input",()=>mo("status").textContent="Motion edits pending. Apply or save here.");

function joySend(cmd){
  if(retryRecorder)return;
  if(!recorderActive || !output || joyRequest || recorderWrite)return;
  const payload=[];
  if(cmd===36 || cmd===37){
    if(!joyConfig)return;
    const vals=joyKeys.map(k=>joy(k).value===""?NaN:Number(joy(k).value));
    if(!vals.every(v=>Number.isInteger(v)&&v>=0) || vals[0]>30 || vals[1]>100 || vals[2]>100 ||
       vals.slice(10).some((v,i)=>v>119 || (v===2 && vals[6+i]===13))){
      joy("status").textContent="Use whole numbers. Dead zone 0–30, sensitivity 0–100, CC 0–119 except 2.";
      return;
    }
    payload.push(joyFlags.reduce((m,k,i)=>m|(joy(k).checked?1<<i:0),0),...vals,...joyConfig.slice(15));
  }
  const id=sequence=(sequence+1)%128;
  const req=joyRequest={id,cmd};
  joystickBusy(true);
  const fail=()=>{
    if(joyRequest!==req)return;
    joyRequest=undefined;joystickBusy(false);
    if(cmd!==35)joy("status").textContent="No response. Release the controls and retry.";
  };
  try{output.send([...prefix,cmd,id,74,...payload,247]);}catch{fail();return;}
  setTimeout(fail,2000);
}
function joystickReply(d){
  if(d[8]!==74 || d[d.length-1]!==247 || !prefix.every((v,i)=>v===d[i]))return false;
  if(d.length===17 && d[6]===103 && d[7]===joyLive && joyConfig){
    const x=(d[9]+128*d[10]-1024)/1024, y=(d[11]+128*d[12]-1024)/1024;
    joy("dot").style.left=(50+46*x)+"%"; joy("dot").style.top=(50-46*y)+"%";
    const bend=(d[14]+128*d[15]-8192)*recorderSpan()/8192;
    joy("readout").textContent="Bend "+bend.toFixed(2)+" st · Mod "+d[13];
    return true;
  }
  if(d.length!==30 || !joyRequest || d[6]!==64+joyRequest.cmd || d[7]!==joyRequest.id)return false;
  const cmd=joyRequest.cmd;
  joyRequest=undefined;joystickBusy(false);
  if(d[9]){
    joy("status").textContent=["","Check centre and assignments.","Stop playing and release Drone Hold first.","Could not save joystick settings."][d[9]]||"Joystick error.";
    return true;
  }
  joyConfig=Array.from(d.slice(10,-1));
  joySpan=(joyConfig[0]&1)?joyConfig[6]:2;
  if(cmd!==38){
    joyFlags.forEach((k,i)=>joy(k).checked=!!(joyConfig[0]&(1<<i)));
    joyKeys.forEach((k,i)=>joy(k).value=String(joyConfig[i+1]));
    for(let i=0;i<4;i++)joyField(i);
  }
  pc("joy").hidden=false;
  joy("status").textContent=["","Applied until restart.","Joystick settings and centre saved.","Centre calibrated. Save joystick as default to keep it."][cmd-35];
  return true;
}
joy("centre").addEventListener("click",()=>joySend(38));
joy("apply").addEventListener("click",()=>joySend(36));
joy("save").addEventListener("click",()=>joySend(37));
pc("joy").addEventListener("input",()=>joy("status").textContent="Joystick edits pending. Apply or save here.");

const pcKeys = ["profile","touch","low","high","delay","hold","aux1","aux2"];
const pcActions = ["Disabled","Pitch bend up","Pitch bend down","Sustain","Modulation","Portamento","Drone hold","Next program","Previous program"];
pcActions.push("MIDI CC (momentary)", "MIDI Panic", "DAC volume +", "DAC volume −");
let picoDacKeys=false;
const switchNumbers = [7,8,5,6]; // Preserve Aux 1 and 2 in the legacy packet.
let extendedSwitches = false;
let confirmedAux = [0,0];
function showCC(i) {
  pc("ccfield"+i).hidden = !extendedSwitches || pc("aux"+i).value !== "9";
}
function configureSwitches(enabled) {
  extendedSwitches = enabled;
  pc("dac-help").hidden=!(enabled && picoDacKeys);
  for(let n=5;n<=8;n++)pc("b"+(n-1)).textContent="SW"+n;
  pc("cchelp").hidden = pc("switch3").hidden = pc("switch4").hidden = !enabled;
  if (!enabled) {
    pc("b4").textContent = "SW5 · Channel +";
    pc("b5").textContent = "SW6 · Channel −";
  }
  for (let i=1;i<=4;i++) {
    const select=pc("aux"+i);
    const value=select.value || "0";
    select.replaceChildren(...pcActions.slice(0,enabled ? (picoDacKeys ? 13 : 11) : 9).map((s,j)=>new Option(s,String(j))));
    select.value=enabled ? (value || "0") : "0";
    showCC(i);
  }
}
for (let i=1;i<=4;i++) pc("aux"+i).addEventListener("change",()=>showCC(i));
configureSwitches(false);
function monitorAssignments(d) {
  appliedExtra = [...d.slice(11,17)];
  if (!extendedSwitches) {
    const original=confirmedAux.slice();
    configureSwitches(true);
    for (let i=1;i<=4;i++) {
      if (i>2) pc("aux"+i).value=String(d[8+i]);
      else if (original[i-1]>8) pc("aux"+i).value=String(original[i-1]);
      pc("cc"+i).value=String(d[12+i]);
      showCC(i);
    }
  }
  switchNumbers.forEach(n=>{
    const override=motionCfg && (motionCfg[0]&1) &&
      (motionCfg[8]===n-4?"Pause motion":motionCfg[9]===n-4?"Calibrate motion":"");
    pc("b"+(n-1)).textContent="SW"+n+(override?" · "+override+" active":"");
  });
}
let monitorSequence, recorderShift, fingeredNote;
function updatePitches() {
  const localOffset=window.localPlayer?.offset ?? 0;
  const playing=liveNote===null?null:soundingNote(liveNote,localOffset);
  const shifted = n => recorderShift === undefined || n === undefined ? "—" :
    pcNote(Math.max(0,Math.min(127,n+recorderShift+localOffset)));
  pc("base").textContent = shifted(60);
  pc("pitch").textContent = recorderShift===undefined || fingeredNote===undefined ? "—" :
    pitchNames(soundingNote(fingeredNote,recorderShift+localOffset));
  if (pc("staff").pitch!==playing) {
    pc("staff").pitch=playing;
    pc("staff").innerHTML=playing===null?"":miniStaff(playing);
  }
  pc("playing").textContent = playing === null ? "—" : pcNote(playing)+" · "+playing;
}
// PC10 flags 2 and 3 report mode support and active touch mode.
// Keep the confirmed setting separate from an unsent edit during polling.
let recorderMode, appliedConfig, appliedPreset, appliedExtra;
function setRecorderMode(mode) {
  pc("mode-field").hidden = mode === undefined;
  if (mode === undefined) pc("mode-field").open = false;
  pc("active-mode").textContent = mode === undefined ? "" : mode === 1 ? " · Touch" : " · Breath";
  if (recorderMode === mode) return;
  pc("pressure").textContent = "";
  recorderMode = mode;
  if (mode!==undefined && recorderProfile!==undefined)
    renderRecorderChart(recorderProfile,recorderMask,chartPressure);
  pc("mode").value = String(mode ?? 0);
  pc("audio-status").textContent = "";
  if (mode === 1) {
    recorderPressureFault = false;
    pc("pressure-warning").hidden = true;
    pc("pressure").textContent = "Touch mode · Fixed velocity 100";
  }
}
// SH1106 v15.7 advertises its preset in the upper three monitor bits.
// Older recorders continue sending and accepting whole milliseconds.
const latencyMs=[1,1,2,3,6], latencyHold=[20,25,30,40,55];
let latencyPreset=-1, latencyDirty=false;
function setLatencyPreset(index) {
  latencyPreset=index;
  pc("ms-field").hidden=index>=0;
  pc("samples-field").hidden=index<0;
  if(index>=0) {
    pc("samples").value=String(index);
    pc("delay").value=String(latencyMs[index]);
  }
}
pc("samples").addEventListener("change",()=>{
  const index=Number(pc("samples").value);
  setLatencyPreset(index);
  pc("hold").value=String(latencyHold[index]);
  latencyDirty=true;
});
pc("hold").addEventListener("input",()=>{latencyDirty=true;});
function monitorButtons(d) {
  const preset=(d[17]>>4)-1;
  appliedPreset = preset>=0 && preset<5 ? preset : undefined;
  if(!latencyDirty && preset>=0 && preset<5) setLatencyPreset(preset);
  if (d[17] & 4) setRecorderMode((d[17] >> 3) & 1);
  const mask = d[11] | (d[12]<<7);
  const previousShift = recorderShift ?? 0;
  recorderShift = (d[13] | (d[14]<<7)) - 8192;
  if(previousShift!==recorderShift)window.localPlayer?.refreshPitch?.();
  const signed = n => n > 0 ? "+"+n : String(n);
  pc("shift").textContent = [
    "Octaves "+signed(Math.trunc(recorderShift/12)), "Semitones "+signed(recorderShift%12),
    "Channel "+d[15], "Program "+(d[16]+1),
    d[17]&1 ? "Portamento on" : "", d[17]&2 ? "Drone on" : ""
  ].filter(Boolean).join(" · ");
  pc("buttons").hidden = false;
  for(let i=0;i<9;i++) pc("b"+i).classList.toggle("pressed",Boolean(mask & (1<<i)));
  updatePitches();
  if (previousShift !== recorderShift && recorderProfile !== undefined)
    renderRecorderChart(recorderProfile, recorderMask, chartPressure);
}
let recorderPressureFault = false;
function updatePressure(pressure, onset, full) {
  if (recorderMode === 1) return;
  pc("pressure").textContent = "Breath "+pressure+" · Onset "+onset+" · Full "+full;
  const warning = pc("pressure-warning");
  const fault = pressure >= 4090 || pressure === 0;
  if (fault === recorderPressureFault) return;
  recorderPressureFault = fault;
  warning.hidden = !fault;
  warning.textContent = fault ? "Breath input at "+pressure+" of 4095. Browser muted. Check the pressure sensor and its wiring." : "";
  if (fault) {
    cancelRelease();
    liveNote = null;
    recorderBreath = 0;
    updatePitches();
    playRecorder();
  }
}
let recorderBreath = 0, recorderBend = 0;
// Browser-only mixer. Never send these settings to the instrument.
pc("bank").replaceChildren(new Option("Bressan Alto · A440","9"), ...sampleBanks.map(id=>new Option(sampleLabel(id),String(id))));
pc("bank").value="9";
pc("drone").replaceChildren(...seq(24,49).map(n=>new Option(pcNote(n),String(n))));
pc("drone").value="48";
function playRecorder() {
  const bank = Number(pc("bank").value);
  const traverso = bank === 8;
  const mix = Number(pc("mix").value);
  const droneOn = mix > 0 && liveNote !== null && recorderBreath > 0 && !recorderPressureFault;
  const volume = Number(pc("volume").value);
  // Pipe loops peak near full scale. Bressan and Traverso peak at 12000/32768.
  // Keep either melody below 0.60 peak before mixing in the drone.
  const level = recorderBreath / 127;
  const expression = recorderMode === 0 ? Math.pow(level, 0.4) : level;
  playPreview(speakerOn, bank, liveNote, droneOn ? Number(pc("drone").value) : 0,
    droneOn, mix, traverso, volume / 100 * expression * (joyGain*joyExpr/16129),
    recorderBend, (bank===9 || traverso) ? 1.62 : 0.59, sampleRateChoice?.value === "android", joyMod);
}
function recorderMixerLabels() {
  const muted = Number(pc("mix").value) === 0;
  pc("mix-label").textContent = tr(muted ? "Drone muted" : "Drone level");
  pc("mix-label").classList.toggle("muted",muted);
  pc("mix-level").textContent = pc("mix").value + "%";
  pc("level").textContent = pc("volume").value + "%";
}
for (const id of ["bank","drone","volume","mix"]) {
  pc(id).addEventListener(id==="volume" || id==="mix" ? "input" : "change", () => {
    recorderMixerLabels();
    if (recorderActive) playRecorder();
  });
}
function recorderMidi(event) {
  if (recorderPressureFault || event.target.id !== inputId || event.data.length !== 3) return;
  lastPerformance=Date.now();
  const [statusByte, key, value] = event.data;
  const kind = statusByte & 0xf0;
  if (kind === 0x90 && value) {
    liveNote = key;
    recorderBreath = value;
  } else if (kind === 0x80 || kind === 0x90) {
    if (liveNote !== key) return; // Legato sends the new note before the previous Note Off.
    delayRelease();
    liveNote = null;
  } else if (kind === 0xe0) {
    recorderBend = ((value << 7) + key - 8192) * recorderSpan() / 8192;
  } else if ((joyConfig||motionCfg) && kind===0xb0 && [1,7,11,121].includes(key)) {
    if(key===1)joyMod=value;
    if(key===7)joyGain=value;
    if(key===11)joyExpr=value;
    if(key===121){joyMod=0;joyGain=joyExpr=127;recorderBend=0;}
  } else if (kind === 0xb0 && key === 2) {
    recorderBreath = value;
    if (!value) liveNote = null;
  } else if (kind === 0xb0 && (key === 120 || key === 123)) {
    cancelRelease();
    recorderBend = 0;
    liveNote = null;
  } else return;
  updatePitches();
  playRecorder();
}
function recorderView(show) {
  window.localPlayer?.reset();
  window.localPlayer?.clearDrones();
  clearRecorderRetry();
  joystickReset();
  motionReset();
  sensorReset();
  clearRecorderImage();
  recorderActive = show;
  if (show) {
    pc("mix").value="0";
    recorderMixerLabels();
  }
  recorderBend = 0;
  appliedConfig = appliedPreset = appliedExtra = undefined;
  pc("pending").hidden = true;
  pc("mode-result").textContent = "";
  setRecorderBusy(false);
  recorderVersionSequence = undefined;
  radioRequest = undefined;
  combinedRadio = false;
  if (hasWirelessPanel) {
    pc("wireless").hidden=true;
    pc("wireless").open=pc("credentials").open=false;
    pc("key").textContent=pc("radio-result").textContent="";
  }
  pc("firmware").textContent = "Firmware version unavailable";
  latencyDirty=false;
  setLatencyPreset(-1);
  // Move the same controls so changing instruments retains browser audio settings.
  byId(show ? "pc-engine" : "op-engine").appendChild(byId("engine-controls"));
  pc("oct-reset").hidden=pc("semi-reset").hidden=true;
  pc("buttons-result").textContent="";
  picoDacKeys=false;
  configureSwitches(false);
  setRecorderMode(undefined);
  recorderPressureFault = false;
  pc("pressure-warning").hidden = true;
  recorderShift = fingeredNote = monitorSequence = undefined;
  window.localPlayer?.refreshPitch?.();
  pc("buttons").hidden = !show;
  pc("shift").textContent = "Physical buttons and transposition require Picocorder V10.";
  if (show) updatePitches();
  pc("connection").hidden = pc("panel").hidden = !show;
  pc("profile-result").textContent = "";
  pc("profile-warning").hidden = true;
  recorderBell=false;
  oldDisplayFirmware = false;
  byId("chanter-layout").hidden = show;
  recorderBreath = 0;
  pc("audio-status").textContent = "";
  byId("chanter-level").hidden = show;
  byId("chanter-guide").hidden = show;
  if (!show) {
    recorderPoll = recorderWrite = recorderMask = recorderProfile = undefined;
    pc("result").textContent = "Apply until restart or save all settings to the recorder.";
  }
}
function pcNote(n) {
  return ["C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B"][n%12]+(Math.floor(n/12)-1);
}
function holeSymbol(bits,closed,either) {
  return either & bits ? "⊖" : closed & bits ? "●" : "○";
}
// Show all physical contacts, including each half of a paired hole.
// Only the fingering lookup merges pads in the Single Hole profile.
const padGroups = [[0,1],[2],[3],[4],[5],[6],[7,8],[9,10],[11]];
function showRecorderPads(mask) {
  const labels = ["Thumb left","Thumb right","1","2","3","4","5","6 left","6 right","7 left","7 right","Bell"];
  const held = labels.filter((_,i)=>mask & (1<<i));
  const row = pc("pads");
  row.setAttribute("aria-label",held.length ? "Touched: "+held.join(", ") : "All pads open");
  row.innerHTML = padGroups.map(bits=>'<span>'+bits.map(i=>
    '<i title="'+labels[i]+'" class="'+(mask & (1<<i) ? "touched" : "open")+'"></i>').join("")+'</span>').join("");
}
function showRecorder(data, load) {
  appliedConfig = [...data.slice(12,22)];
  const pair = i => data[i]+128*data[i+1];
  const profile = data[12], mask = pair(22);
  updatePressure(pair(24),pair(14),pair(16));
  if(!load && latencyPreset>=0 && !latencyDirty) pc("hold").value=String(data[19]);
  if (load) {
    latencyDirty=false;
    const values = [profile,data[13],pair(14),pair(16),...data.slice(18,22)];
    pcKeys.forEach((k,i)=>pc(k).value=String(values[i]));
  }
  confirmedAux=[data[20],data[21]];

  renderRecorderChart(profile,mask,pair(24));
}

let chartPressure, chartOffset, chartURL, imageRequest = 0;
const chartSources = new Map();
function clearRecorderImage() {
  imageRequest++;
  if (chartURL) URL.revokeObjectURL(chartURL);
  chartURL = undefined;
  chartOffset = undefined;
}
function chartSource(path) {
    if (!chartSources.has(path)) chartSources.set(path,fetch(path).then(response=>{
      if (!response.ok) throw new Error("Chart unavailable");
      return response.text();
    }).catch(error=>{chartSources.delete(path);throw error;}));
    return chartSources.get(path);
}
function shiftedRecorderSVG(source, profile, offset) {
  return shiftedChartSVG(source,recorderRows(profile).map(row=>row[1]),offset,window.localPlayer?.coverage);
}
function shiftedChartSVG(source, rows, offset, coverage) {
  let index=0;
  // The editable charts contain one centred heading per fingering, including duplicates.
  const svg=source.replace(/(<text x="0" y="28"[^>]*>)[^<]+/g, (_, tag) => {
    const n=soundingNote(rows[index++],offset);
    const shifted=coverage && !coverage.native.has(n);
    const marker=shifted?'<rect x="-37" y="2" width="74" height="33" rx="7" fill="#ffc15e"/>':"";
    return marker+tag+pcNote(n);
  });
  if (index!==rows.length) throw new Error("Unexpected fingering chart layout");
  index=0;
  return svg.replace(/<svg x="-36"[^>]*class="mini-staff".*?<\/svg>/g,()=>chartStaff(soundingNote(rows[index++],offset)));
}
async function setRecorderImage(profile, offset) {
  clearRecorderImage();
  const request=imageRequest;
  const file=profile===2 && recorderBell ? "Teensycorder_optional_bell" : ["Picocorder_V8","Teensycorder_Original","Teensycorder_single"][profile];
  const path="fingering-charts/"+file+"_fingering.svg?v=26.2.39&gs4=1&support7=2";
  const img=pc("image"), link=pc("image-link"), hint=pc("image-hint");
  img.onerror=()=>{
    if (request!==imageRequest) return;
    link.hidden=true;
    hint.textContent="Chart image unavailable. Live pad indicators remain active.";
  };
  img.alt=profileNames[profile]+" fingering chart";
  hint.textContent="Select the image to open the full-size chart.";
  if(window.localPlayer?.coverage)hint.textContent+=" Amber labels indicate pitch-shifted samples.";
  if (!offset && !window.localPlayer?.coverage) {
    link.href=img.src=path;
    link.hidden=false;
    return;
  }
  link.hidden=true;
  try {
    const source=await chartSource(path);
    if (request!==imageRequest) return;
    const svg=shiftedRecorderSVG(source,profile,offset);
    chartURL=URL.createObjectURL(new Blob([svg],{type:"image/svg+xml;charset=utf-8"}));
    link.href=img.src=chartURL;
    link.hidden=false;
  } catch {
    if (request===imageRequest) {
      link.href=img.src=path;
      link.hidden=false;
      hint.textContent="Chart shown at original pitch. The live note above follows transposition.";
    }
  }
}
function renderRecorderChart(profile,mask,pressure) {
  chartPressure=pressure;
  const offset=(recorderShift ?? 0)+(window.localPlayer?.offset ?? 0);
  const pitch=n=>pcNote(soundingNote(n,offset));

  const rows = recorderRows(profile);
  const note = recorderMatch(profile,mask);
  fingeredNote = note?.[1];
  updatePitches();
  pc("live").textContent = (note ? pitch(note[1]) : mask ? "Unmatched" : "Open")+
    (recorderMode===1 ? " · Touch" : " · Breath "+pressure);
  if (mask!==recorderMask) showRecorderPads(mask);
  if (profile!==recorderProfile || offset!==chartOffset) {
    pc("pad-help").textContent=profile===2 ?
      "Live pairs show left above right. Either pad closes hole 6 or 7." :
      "Live pairs show left above right.";
    setRecorderImage(profile,offset);
    chartOffset=offset;
  } else if (mask===recorderMask) return;
  // Editable SVGs have 15 columns per row in a 1400-unit viewBox.
  const column = rows.indexOf(note);
  const highlight = pc("highlight");
  highlight.hidden = column < 0;
  if (column >= 0) positionHighlight(highlight,column,rows.length,9);
  recorderMask=mask;
  recorderProfile=profile;
  pc("caption").textContent = rows.length+" fingerings · "+pitch(rows[0][1])+" to "+pitch(rows[rows.length-1][1]);
  updateProfileActions();
}
function updateProfileActions() {
  pc("profile-apply").disabled = !!recorderWrite || Number(pc("profile").value)===recorderProfile;
  pc("profile-save").disabled = !!recorderWrite || oldDisplayFirmware;
  pc("profile-warning").hidden = !oldDisplayFirmware;
}
pc("profile").addEventListener("change",()=>{
  pc("profile-result").textContent="";
  updateProfileActions();
});
function writeProfile(cmd) {
  if (!recorderActive || !output || recorderWrite || !appliedConfig || (cmd===33 && oldDisplayFirmware)) return;
  const config = appliedConfig.slice();
  config[0] = Number(pc("profile").value);
  sendRecorder(cmd,config,appliedPreset,appliedExtra ?? [],"profile");
}
pc("profile-apply").addEventListener("click",()=>writeProfile(32));
pc("profile-save").addEventListener("click",()=>writeProfile(33));
// This capability is confirmed by a USB-only reply from the Wi-Fi test sketch.
// A cached pre-Wi-Fi page must still be able to connect to MIDI.
const hasWirelessPanel = ["wireless","credentials","key","radio","radio-now","radio-result","radio-save"]
  .every(id => pc(id));
let radioRequest, combinedRadio=false;
function requestRadio(save) {
  if(retryRecorder)return;
  if (!hasWirelessPanel || !recorderActive || !output || (save && pc("wireless").hidden)) return;
  const id=sequence=(sequence+1)%128;
  if(save && Number(pc("radio").value) > (combinedRadio ? 3 : 2))return;
  radioRequest={id,save};
  pc("radio-save").disabled=true;
  if(save) pc("radio-result").textContent="Saving…";
  try { output.send([...prefix,save?34:GET,id,save?Number(pc("radio").value):8,247]); }
  catch { radioRequest=undefined; pc("radio-save").disabled=false; pc("radio-result").textContent="Reconnect by USB."; return; }
  setTimeout(()=>{
    if(radioRequest?.id!==id)return;
    radioRequest=undefined;
    pc("radio-save").disabled=false;
    if(save)pc("radio-result").textContent="No response. Reconnect by USB to verify.";
  },2500);
}
if (hasWirelessPanel) pc("radio-save").addEventListener("click",()=>requestRadio(true));

function recorderReply(event) {
  const d=event.data;
  if(recorderActive && event.target.id===inputId && (sensorReply(d)||motionReply(d)||joystickReply(d)))return true;
  // Bluetooth identification carries no access point credentials.
  if(d.length===13 && prefix.every((b,i)=>b===d[i]) && d[6]===101 &&
     d[8]===80 && d[9]===67 && d[10]===15 && d[11]===87 && d[12]===247) {
    if(recorderActive && event.target.id===inputId && d[7]===radioRequest?.id && !radioRequest.save) {
      markWifiRecorder("BLE MIDI");
      radioRequest=undefined;
    }
    return true;
  }
  if(d.length===28 && prefix.every((b,i)=>b===d[i]) && d[6]===101 && d[8]===80 &&
     d[9]===67 && d[10]===14 && d[27]===247) {
    if(!recorderActive || event.target.id!==inputId || d[7]!==radioRequest?.id ||
       d[11]>(combinedRadio?3:2) || d[12]>(combinedRadio?3:2) || d[13]>1 || d[14]>2)return true;
    const key=String.fromCharCode(...d.slice(15,27));
    if(!/^[A-HJ-NP-Z2-9]{12}$/.test(key))return true;
    markWifiRecorder("USB MIDI");
    const all = pc("radio-all");
    if (all) all.disabled = all.hidden = !combinedRadio;
    pc("radio-now").textContent=["Off","Bluetooth MIDI",d[13]?"Wi-Fi":"Wi-Fi failed",
      d[13]?"All connections":"Bluetooth MIDI · Wi-Fi failed"][d[11]];
    pc("key").textContent=key;
    pc("radio").value=String(d[12]);
    pc("wireless").hidden=false;
    pc("radio-save").disabled=false;
    pc("radio-result").textContent=d[14]===2?"Stop playing and release the drone first.":
      d[14]?"Could not save wireless mode.":d[11]!==d[12]?"Saved. Power cycle to switch modes.":
      radioRequest.save?"Wireless mode saved.":"";
    radioRequest=undefined;
    return true;
  }
  if (d.length===14 && prefix.every((b,i)=>b===d[i]) && d[6]===100 &&
      d[8]===80 && d[9]===67 && d[10]===13 && d[13]===247) {
    if (recorderActive && event.target.id===inputId && d[7]===recorderVersionSequence &&
        d[11]>0 && d[11]<128 && d[12]<128) {
      pc("firmware").textContent = "Firmware v"+d[11]+"."+d[12];
      const supportsBell=d[11]>16 || (d[11]===16 && d[12]>=7);
      if(recorderBell!==supportsBell){
        recorderBell=supportsBell;
        chartOffset=undefined;
        if(recorderProfile===2 && recorderMask!==undefined)renderRecorderChart(2,recorderMask,chartPressure);
      }
      const atLeast15 = minor => d[11]>15 || (d[11]===15 && d[12]>=minor);
      const rfPlus=/nRF/i.test(output?.name||"");
      const s3Recorder=/PicoRecorder\s+S3\b/i.test(output?.name||"");
      picoDacKeys=!rfPlus && !s3Recorder && !/XIAO|2040/i.test(output?.name||"") &&
        (d[11]>16 || (d[11]===16 && d[12]>=3));
      const s3Sensors=s3Recorder && supportsBell;
      const pitchPairs=picoDacKeys || s3Sensors || (rfPlus && (d[11]>16 || (d[11]===16 && d[12]>=3)));
      pc("oct-reset").hidden=pc("semi-reset").hidden=!pitchPairs;
      if(picoDacKeys && extendedSwitches)configureSwitches(true);
      if (s3Recorder ? d[11]>=16 : atLeast15(17)) joySend(35);
      const pico2w=/pico[ _-]*2[ _-]*w/i.test(output?.name||"");
      sensorProbe=s3Sensors || (rfPlus && (d[11]>16 || (d[11]===16 && d[12]>=2))) ||
                  (pico2w && (d[11]>16 || (d[11]===16 && d[12]>=6)));
      motionProbe=s3Recorder ? d[11]>=16 :
        atLeast15(18) && (rfPlus || !/S3|XIAO/i.test(output?.name||""));
      combinedRadio = atLeast15(15);
      // Only the Pico 2 W has a Wi-Fi panel.
      if (!rfPlus && !s3Recorder && atLeast15(12)) requestRadio(false);
      oldDisplayFirmware = d[11]===15 && d[12]<11;
      updateProfileActions();
      recorderVersionSequence = undefined;
    }
    return true;
  }
  if (d.length===18 && prefix.every((b,i)=>b===d[i]) && d[6]===99 &&
      d[8]===80 && d[9]===67 && d[10]===12 && d[17]===247) {
    if (recorderActive && event.target.id===inputId && d[7]===monitorSequence &&
        recorderMode!==undefined && d[11]<=(picoDacKeys?12:10) && d[12]<=(picoDacKeys?12:10) && d.slice(13,17).every(v=>v<120))
      monitorAssignments(d);
    return true;
  }
  if (d.length===19 && prefix.every((b,i)=>b===d[i]) && d[6]===98 &&
      d[8]===80 && d[9]===67 && d[10]===10 && d[18]===247) {
    if (recorderActive && event.target.id===inputId && d[7]===monitorSequence) monitorButtons(d);
    return true;
  }
  if (d.length!==27 || !prefix.every((b,i)=>b===d[i]) || d[8]!==80 || d[9]!==67 ||
      d[10]!==9 || d[12]>2 || d[26]!==247) return false;
  if (d[6]===65 && !d[11] && identification && d[7]===identification.sequence) {
    recorderPorts.add(identification.id);
    finishIdentification(false);
    renderPortOptions();
  } else if (d[6]===65 && !d[11] && pending?.command===GET && pending.argument===5 && d[7]===pending.id && !inputId) {
    const job=pending;
    pending=undefined;
    clearTimeout(job.timer);
    inputId=event.target.id;
    job.resolve({recorder:d});
  } else if (recorderActive && event.target.id===inputId) {
    if (d[6]===65 && d[7]===recorderPoll && !d[11]) {
      recorderPoll=undefined;
      recorderAnswered();
      showRecorder(d,false);
    } else if (recorderWrite && d[6]===recorderWrite.cmd+64 && d[7]===recorderWrite.id) {
      if (!d[11] || d[11]===3) setRecorderMode(recorderWrite.mode);
      const {scope, preset, extra} = recorderWrite;
      if (!d[11] || d[11]===3) {
        appliedPreset = preset;
        if (extra.length) appliedExtra = extra;
      }
      recorderWrite=undefined;
      recorderAnswered();
      setRecorderBusy(false);
      pc(scope==="settings" ? "result" : scope+"-result").textContent = scope!=="mode" && d[11]===1 && pc("profile").value==="2" ? "Check settings and ensure the recorder firmware supports Single Hole Recorder." : d[11] ? ["","Check settings.","Stop playing, release Aux and turn off drone and portamento.","Applied, but flash save failed."][d[11]] || "Rejected." :
        scope==="profile" && d[6]===97 ? "Fingering and applied settings saved as defaults." :
        scope==="mode" && d[6]===97 ? "Mode and currently applied settings saved as defaults." :
        d[6]===97 ? "Saved to the recorder." : "Applied until restart.";
      showRecorder(d,scope==="settings" && !d[11]);
      updateProfileActions();
      refreshPending(scope==="settings" && d[11] ? pc("result").textContent : "");
    }
  }
  return true;
}
function pendingRecorderChanges() {
  if (!recorderActive || !appliedConfig) return [];
  const [profile,touch,lo,loHi,hi,hiHi,delay,hold,aux1,aux2] = appliedConfig;
  const differs = (key,value) => pc(key).value==="" || Number(pc(key).value)!==value;
  const edits = [];
  if (differs("profile",profile)) edits.push("fingering");
  if (recorderMode!==undefined && differs("mode",recorderMode)) edits.push("play mode");
  if (differs("touch",touch)) edits.push("touch threshold");
  if (differs("low",lo+128*loHi) || differs("high",hi+128*hiHi)) edits.push("breath range");
  if (differs("hold",hold) || (appliedPreset===undefined ? differs("delay",delay) :
      differs("samples",appliedPreset))) edits.push("latency");
  const actions = [aux1,aux2,...(appliedExtra?.slice(0,2) ?? [])];
  actions.forEach((action,i)=>{
    const index=i+1;
    if (differs("aux"+index,action) ||
        (appliedExtra && action===9 && differs("cc"+index,appliedExtra[i+2])))
      edits.push("SW"+switchNumbers[i]);
  });
  return edits;
}
function refreshPending(message) {
  const changes = pendingRecorderChanges();
  pc("pending").hidden = !changes.length;
  pc("apply-all").disabled = !!recorderWrite;
  pc("pending-text").textContent = message || "Not applied · "+changes.join(", ");
}
for (const area of ["panel","mode"]) {
  for (const event of ["input","change"]) pc(area).addEventListener(event,()=>refreshPending());
}
pc("apply-all").addEventListener("click",()=>{
  if (recorderWrite || !pendingRecorderChanges().length) return;
  writeRecorder(32);
  refreshPending(pc("result").textContent);
});
pc("dac-defaults").addEventListener("click",()=>{
  if(!picoDacKeys || !extendedSwitches || recorderWrite)return;
  pc("aux3").value="11";
  pc("aux4").value="12";
  showCC(3);showCC(4);
  pc("buttons-result").textContent="SW5 and SW6 selected. Apply or save to confirm.";
  refreshPending();
});
pc("buttons-apply").addEventListener("click",()=>writeRecorder(32,true));
pc("buttons-save").addEventListener("click",()=>writeRecorder(33,true));
function writeRecorder(cmd,buttonsOnly=false) {
  if (!recorderActive || recorderWrite || !output) return;
  const extra=[];
  if (extendedSwitches) {
    extra.push(Number(pc("aux3").value),Number(pc("aux4").value));
    for (let i=1;i<=4;i++) {
      const field=pc("cc"+i);
      const cc=Number(field.value);
      if (pc("aux"+i).value!=="9" && appliedExtra) {
        extra.push(appliedExtra[i+1]);
      } else if (field.value==="" || !Number.isInteger(cc) || cc<0 || cc>119) {
        if (pc("aux"+i).value==="9") {
          pc(buttonsOnly?"buttons-result":"result").textContent="Choose a CC number from 0 to 119 for SW"+switchNumbers[i-1]+".";
          return;
        }
        extra.push(15+i);
      } else extra.push(cc);
    }
  }
  const [p,t,a,b,s,h,x,y]=pcKeys.map(k=>Number(pc(k).value));
  if(buttonsOnly){
    if(!appliedConfig || !pc("aux1").value || !pc("aux2").value)return;
    const config=appliedConfig.slice();
    config[8]=x;config[9]=y;
    sendRecorder(cmd,config,appliedPreset,extra,"buttons");
    return;
  }
  if (pcKeys.some(k=>!pc(k).value || pc(k).checkValidity?.()===false) || a>=b || h<s+4) {
    pc("result").textContent="Check ranges. Full breath must exceed onset and hold must exceed delay by at least 4 ms.";
    return;
  }
  sendRecorder(cmd,[p,t,a&127,a>>7,b&127,b>>7,s,h,x,y],latencyPreset<0 ? undefined : latencyPreset,extra,"settings");
}
function setRecorderBusy(busy) {
  for (const key of [...pcKeys,"apply","save","buttons-apply","buttons-save","dac-defaults","mode","mode-apply","mode-save","profile-save","profile-apply",
      "samples","aux3","aux4","cc1","cc2","cc3","cc4"]) pc(key).disabled=busy;
}
function writeRecorderMode(cmd) {
  if (!recorderActive || recorderWrite || !output || recorderMode===undefined || !appliedConfig) return;
  // PC11/12 require a whole configuration. Never include pending form edits.
  sendRecorder(cmd,appliedConfig,appliedPreset,appliedExtra ?? [],"mode");
}
function sendRecorder(cmd,config,preset,extra,scope) {
  if(retryRecorder)return;
  const id=sequence=(sequence+1)%128;
  const mode = scope==="profile" || scope==="buttons" || recorderMode===undefined ? recorderMode : Number(pc("mode").value);
  const values = [...config];
  if (preset!==undefined) values[6]=64+preset;
  recorderWrite={cmd,id,mode,scope,preset,extra,started:Date.now()};
  recorderPoll=undefined;
  setRecorderBusy(true);
  pc("apply-all").disabled=true;
  pc("mode-result").textContent="";
  pc("profile-result").textContent="";
  pc(scope==="settings" ? "result" : scope+"-result").textContent="Waiting for recorder…";
  try { output.send([...prefix,cmd,id,80,67,extra.length ? 12 : mode===undefined ? 9 : 11,...values,...(mode===undefined ? [] : [mode]),...extra,247]); }
  catch { retryRecorderLink(Date.now()); }
}
pc("mode-apply").addEventListener("click",()=>writeRecorderMode(32));
pc("mode-save").addEventListener("click",()=>writeRecorderMode(33));
pc("apply").addEventListener("click",()=>writeRecorder(32));
pc("save").addEventListener("click",()=>writeRecorder(33));
// A missing settings reply isn't a physical disconnect. Keep the selected
// instrument, speaker preference and form edits until Web MIDI loses the port.
let retryRecorder=false, nextProbe=0, nextReopen=0, lastTick=0, lastPerformance=0;
let reopening, readMonitorTimer;
function clearRecorderRetry(){
  retryRecorder=false;
  nextProbe=nextReopen=lastTick=lastPerformance=0;
  if(reopening)reopening.source.onmidimessage=receive;
  reopening=undefined;
  clearTimeout(readMonitorTimer);
  pc("link").textContent="";
}
function recorderAnswered(){
  recorderLast=Date.now();
  if(!retryRecorder)return;
  retryRecorder=false;
  pc("link").textContent="";
  connect.textContent="PicoRecorder connected";
}
function retryRecorderLink(now){
  if(retryRecorder)return;
  retryRecorder=true;
  clearTimeout(readMonitorTimer);
  recorderPoll=monitorSequence=undefined;
  nextProbe=now;
  nextReopen=now+2000;
  connect.textContent="Reconnecting MIDI…";
  pc("link").textContent="Waiting for recorder status. Retrying automatically…";
  if(recorderWrite){
    const {scope}=recorderWrite;
    recorderWrite=undefined;
    setRecorderBusy(false);
    updateProfileActions();
    refreshPending();
    pc(scope==="settings"?"result":scope+"-result").textContent=
      "No confirmation received. Check the recorder before applying or saving again.";
  }
}
async function reopenRecorderPorts(){
  const source=midi.inputs.get(inputId), destination=output;
  if(!source || recorderTransport(destination)==="BLE MIDI" ||
     ![source,destination].every(p=>p.state==="connected" && p.close && p.open))return;
  const token=reopening={source,destination};
  // A stalled Web MIDI promise must not stop the read-only retry loop.
  const deadline=setTimeout(()=>{
    if(reopening!==token)return;
    reopening=undefined;
    source.onmidimessage=receive;
    nextProbe=0;
  },2500);
  try{
    source.onmidimessage=null;
    await Promise.all([source.close(),destination.close()]);
    if(reopening!==token)return;
    await Promise.all([source.open(),destination.open()]);
  }catch(error){
    console.warn("Recorder MIDI port recovery",error);
  }finally{
    clearTimeout(deadline);
    if(reopening===token){
      reopening=undefined;
      source.onmidimessage=receive;
      nextProbe=0;
    }
  }
}
function pollRecorder(){
  if(!recorderActive || !output || document.hidden)return;
  const now=Date.now();
  // Do not count time spent in a suspended Chrome window as missed replies.
  if(lastTick && now-lastTick>2000 && !retryRecorder){
    recorderLast=now;
    if(recorderWrite)recorderWrite.started=now;
    recorderPoll=undefined;
  }
  lastTick=now;
  if(reopening)return;
  if(!retryRecorder && (recorderWrite ? now-recorderWrite.started>3500 :
     recorderPoll!==undefined && now-recorderLast>3500))retryRecorderLink(now);
  if(retryRecorder){
    if(now<nextProbe)return;
    nextProbe=now+1000;
    if(now-lastPerformance>3500 && now>=nextReopen){
      nextReopen=now+15000;
      pc("link").textContent="Retrying MIDI. If the recorder stays silent, reconnect its USB cable.";
      if(liveNote!==null){
        liveNote=null;recorderBreath=recorderBend=joyMod=0;
        updatePitches();playRecorder();
      }
      reopenRecorderPorts();
      if(reopening)return;
    }
    // GET 5 produces one short status frame. Never replay a write.
    if(recorderPoll===undefined)recorderPoll=sequence=(sequence+1)%128;
    try{output.send([...prefix,GET,recorderPoll,5,247]);}catch{}
    return;
  }
  if(recorderWrite)return;
  if(sensorPending?.cmd===50)return;
  if(sensorProbe && !motionProbe && !motionPending && !joyRequest){
    sensorProbe=false;
    sensorSend(46);
    return;
  }
  if(motionProbe && (!joyRequest || joyRequest.cmd===35)){
    motionProbe=false;motionSend(40);return;
  }
  if(recorderPoll===undefined)recorderPoll=sequence=(sequence+1)%128;
  monitorSequence=recorderPoll;
  try{output.send([...prefix,GET,recorderPoll,6,247]);}
  catch{retryRecorderLink(now);return;}
  // Give the three status frames time to drain before requesting an extra
  // sensor frame. Ignore this optional read when the main reply is missing.
  clearTimeout(readMonitorTimer);
  const watchingPads=!pc("sensors").hidden && pc("sensors").open;
  if(watchingPads || (motionCfg && pc("motion").open)||(joyConfig && pc("joy").open)){
    const target=output;
    readMonitorTimer=setTimeout(()=>{
      if(document.hidden || !recorderActive || output!==target || recorderWrite ||
         recorderPoll!==undefined || retryRecorder || motionPending || joyRequest || sensorPending)return;
      if(watchingPads && pc("sensors").open &&
         (!(motionCfg && pc("motion").open || joyConfig && pc("joy").open) || (sensorTurn=!sensorTurn))){
        sensorLive=sequence=(sequence+1)%128;
        try{output.send([...prefix,49,sensorLive,83,247]);}catch{}
        return;
      }
      if(motionCfg && pc("motion").open && (!pc("joy").open || (motionAlternate=!motionAlternate))){
        motionLive=sequence=(sequence+1)%128;
        try{output.send([...prefix,44,motionLive,77,247]);}catch{}
      }else if(joyConfig && pc("joy").open){
        joyLive=sequence=(sequence+1)%128;
        try{output.send([...prefix,39,joyLive,74,247]);}catch{}
      }
    },55);
  }
}
setInterval(pollRecorder,125);

// OpenPipe Pico 2 W uses a dedicated command, separate from recorder settings.
let picoRadioId, picoExpression=0, picoLink="";
const picoPorts=new Map();
function sendPicoRadio(value) {
  if (!output || deviceState?.variantId!==15) return;
  const id=picoRadioId=sequence=(sequence+1)%128;
  byId("op-radio-save").disabled=true;
  const failed=()=>{
    if(picoRadioId!==id)return;
    picoRadioId=undefined;
    byId("op-radio-save").disabled=false;
    byId("op-health").textContent="Wireless settings unavailable. Reconnect by USB.";
  };
  try { output.send([...prefix,18,id,value,247]); }
  catch { failed(); return; }
  setTimeout(failed,2500);
}
byId("op-radio-save")?.addEventListener("click",()=>sendPicoRadio(Number(byId("op-radio").value)));
byId("op-master")?.addEventListener("input",()=>{
  byId("op-volume").textContent=byId("op-master").value+"%";
  renderLive();
});
function picoReply(event) {
  const d=event.data;
  if(deviceState?.variantId!==15 || !output || event.target.id!==inputId ||
     ![14,26].includes(d.length) || !prefix.every((b,i)=>b===d[i]) ||
     d[6]!==82 || d[7]!==picoRadioId || d[d.length-1]!==247 || d[8]>2 ||
     d[9]>3 || d[10]>3 || d[11]>1 || d[12]>2 || (d[12]===1)!==(d.length===26))return;
  picoRadioId=undefined;
  picoLink=["BLE MIDI","USB MIDI","Wi-Fi"][d[12]];
  picoPorts.set(output.id,picoLink);
  renderPortOptions();
  byId("midi-mode").textContent=picoLink;
  byId("op-radio-panel").hidden=d[12]===0;
  byId("op-credentials").hidden=d[12]!==1;
  byId("op-key").textContent=d[12]===1?String.fromCharCode(...d.slice(13,25)):"";
  byId("op-radio-now").textContent=["USB only","Bluetooth MIDI","Wi-Fi","All connections"][d[9]]+
    ((d[9]&2) && !d[11]?" · Wi-Fi failed":"");
  byId("op-radio").value=String(d[10]);
  byId("op-radio-save").disabled=false;
  byId("op-radio-result").textContent=d[8]===2?"Stop playing before saving.":d[8]?"Save failed.":
    d[9]!==d[10]?"Saved. Power cycle to switch.":"Current mode selected.";
}
// Only accept recorder replies. An OpenPipe response cannot activate controls.
function receive(event) {
  if (isWarbl(event.target) || recorderReply(event)) return;
  if (recorderActive) recorderMidi(event);
}
function request(command, value = 0) {
  return new Promise((resolve, reject) => {
    const id = sequence = (sequence + 1) % 128;
    const timer = setTimeout(() => {
      pending = undefined;
      reject(new Error(tr("No reply. Select the PicoRecorder MIDI port and check that the updated firmware is installed.")));
    }, 2000);
    pending = {command, id, argument: value, resolve, reject, timer};
    try {
      output.send([...prefix, command, id, ...[value].flat(), 0xf7]);
    } catch (error) {
      clearTimeout(timer);
      pending = undefined;
      reject(error);
    }
  });
}

async function selectDevice(id) {
  picoRadioId=undefined;
  picoExpression=0;
  picoLink="";
  if(byId("op-pico")){
    byId("op-radio-panel").hidden=byId("op-credentials").hidden=true;
    byId("op-credentials").open=byId("op-radio-panel").open=false;
    byId("op-key").textContent=byId("op-health").textContent="";
  }
  document.body?.classList.remove("lc-chanter");
  window.localPlayer?.chanterMode?.(false);
  recorderView(false);
  const attempt = ++generation;
  if (pending) {
    clearTimeout(pending.timer);
    pending.reject(new Error(tr("MIDI device changed.")));
    pending = undefined;
  }
  cancelRelease();
  wifiRecorderPorts.delete(id);
  output = midi.outputs.get(id);
  inputId = undefined;
  deviceState = undefined;
  soundState = undefined;
  liveNote = null;
  latestTouchOn = null;
  latestBreathOn = false;
  speakerOn = false;
  touchMarkers.hidden = true;
  displayedTouches = undefined;
  lastTouchReply = Date.now();
  byId("touch-status").textContent = output ? tr("Reading sensors…") : tr("Connect your chanter first.");
  names = [];
  busy = Boolean(output);
  preset.replaceChildren(new Option(output ? tr("Reading presets…") : tr("Connect your chanter first"), ""));
  render();
  status.textContent = output ? tr("Reading PicoRecorder settings…") : tr("Choose a PicoRecorder.");
  if (warblActive) { loadReferences(); status.textContent="WARBL connected · Playback only."; return; }
  if (!output) {
    identifyNextPort();
    return;
  }
  try {
    if (identification) await new Promise(resolve => identification.waiters.push(resolve));
    if (attempt !== generation) return;
    let state = await request(GET, 5);
    if (attempt !== generation) return;
    if (state.recorder) {
      recorderPorts.add(id);
      renderPortOptions();
      recorderLast=Date.now();
      recorderView(true);
      status.textContent="";
      showRecorder(state.recorder,true);
      // Older recorders ignore GET 7. Never block settings or live monitoring.
      recorderVersionSequence = sequence = (sequence+1)%128;
      try { output.send([...prefix,GET,recorderVersionSequence,7,247]); }
      catch { recorderVersionSequence = undefined; }
      return;
    }
    throw Error("Select a PicoRecorder MIDI port.");
  } catch (error) {
    if (attempt === generation) status.textContent = error.message;
  } finally {
    if (attempt === generation) { busy = false; render(); }
  }
}

function renderPortOptions() {
  const selected=port.value;
  const devices=playablePorts().filter(p=>recorderPorts.has(p.id));
  port.replaceChildren(new Option("Choose a PicoRecorder",""),
    ...devices.map(item=>new Option(recorderPortLabel(item),item.id)));
  if(devices.some(p=>p.id===selected))port.value=selected;
}
function finishIdentification(found) {
  const probe = identification;
  if (!probe) return;
  identification = undefined;
  clearTimeout(probe.timer);
  if (found && midi.outputs.get(probe.id)?.state === "connected") {
    identifiedPorts.add(probe.id);
    renderPortOptions();
  }
  for (const resolve of probe.waiters) resolve();
  identifyNextPort();
}

function identifyNextPort() {
  if (identification || !midi || output || warblActive) return;
  const item = [...midi.outputs.values()].find(candidate =>
    candidate.state === "connected" && !isWarbl(candidate) && !checkedPorts.has(candidate.id));
  if (!item) {
    const devices=playablePorts().filter(p=>recorderPorts.has(p.id));
    renderPortOptions();
    if(devices.length===1){
      port.value=devices[0].id;
      selectDevice(port.value);
    }else{
      status.textContent=devices.length ? "Choose a PicoRecorder." : "No PicoRecorder found. Check the connection and retry Connect MIDI.";
      connect.disabled=false;
    }
    return;
  }
  status.textContent="Looking for PicoRecorders…";
  checkedPorts.add(item.id);
  const id = item.id;
  const probeSequence = sequence = (sequence + 1) % 128;
  const timer = setTimeout(() => finishIdentification(false), 2000);
  identification = {id, sequence: probeSequence, timer, waiters: []};
  try {
    item.send([...prefix, GET, probeSequence, 3, 0xf7]);
  } catch (error) {
    console.warn("Could not identify MIDI output:", error);
    finishIdentification(false);
  }
}

function refreshPorts() {
  const selected = port.value;
  for (const input of midi.inputs.values()) if(input!==reopening?.source) input.onmidimessage = receive;
  const outputs = playablePorts();
  const connectedIds = new Set(outputs.map(item => item.id));
  for (const id of picoPorts.keys()) if(!connectedIds.has(id)) picoPorts.delete(id);
  for (const id of wifiRecorderPorts.keys()) if (!connectedIds.has(id)) wifiRecorderPorts.delete(id);
  for (const id of recorderPorts) if (!connectedIds.has(id)) recorderPorts.delete(id);
  if (recorderActive && midi.inputs.get(inputId)?.state === "disconnected") {
    port.value="";
    selectDevice("");
    return;
  }
  for (const id of identifiedPorts) if (!connectedIds.has(id)) identifiedPorts.delete(id);
  for (const id of checkedPorts) if (!connectedIds.has(id)) checkedPorts.delete(id);
  renderPortOptions();
  if (outputs.some(item => item.id === selected)) {
    port.value = selected;
  } else if (!selected && outputs.length === 1 && recorderPorts.has(outputs[0].id)) {
    port.value = outputs[0].id;
    selectDevice(port.value);
  } else {
    if (selected) selectDevice("");
    status.textContent = outputs.length ? tr("Choose a PicoRecorder.") : tr("Connect your PicoRecorder by USB or Bluetooth MIDI.");
  }
  identifyNextPort();
}

function updateTonicChoice(tonic) {
  const displayedNote = tonic >= 60 && tonic <= 83 ? tonic : 60 + tonic % 12;
  tonicChoice.value = String(displayedNote);
}

function updateDroneChoice() {
  const drone = currentDrone(soundingNote(soundState.tonic,window.localPlayer?.chanterShift?.() ?? 0));
  droneChoice.value = String(drone >= 24 && drone <= 83 ? drone : 24 + drone % 12);
}

async function updateTonicAfterFingering(previousPreset, attempt) {
  if (soundState?.browserOnly) {
    if (deviceState.active !== previousPreset) {
      soundState.selectedTonic = undefined;
      soundState.selectedDrone = undefined;
    }
    soundState.tonic = soundState.selectedTonic ?? presetTonic();
    updateTonicChoice(soundState.tonic);
    updateDroneChoice();
  } else if (soundState?.tonic !== undefined) {
    const reset = deviceState.active !== previousPreset &&
      (soundState.selectedTonic !== NONE || (soundState.selectedDrone !== undefined && soundState.selectedDrone !== NONE));
    try {
      const sounds = await request(reset ? TONIC_APPLY : SOUND_GET, reset ? NONE : 1);
      if (attempt !== generation) return;
      soundState = {...soundState, ...sounds};
      if (reset && soundState.selectedDrone !== undefined) soundState.selectedDrone = NONE;
      updateTonicChoice(sounds.tonic);
      updateDroneChoice();
    } catch (error) {
      throw new Error(tr("Fingering changed, but tonic could not be refreshed: {detail}", {detail: error.message}));
    }
  }
}

byId("op-samples").addEventListener("change", event => change(LATENCY, Number(event.target.value)));
byId("op-hold").addEventListener("change", event => {
  if (event.target.reportValidity()) change(HOLD_SET, Number(event.target.value));
});

async function change(command, override) {
  const attempt = generation;
  busy = true;
  render();
  try {
    const argument = override ?? (command === SOUND_APPLY ? Number(soundChoice.value) :
      command === TONIC_APPLY ? Number(tonicChoice.value) :
      command === DRONE_APPLY ? Number(droneChoice.value) :
      command === APPLY ? Number(preset.value) : 0);
    const resetTonic = command === TONIC_APPLY && argument === NONE;
    const followBass = command === TONIC_APPLY && !resetTonic &&
      soundState?.selectedDrone != null && soundState.selectedDrone !== NONE;
    const interval = followBass ? soundState.bassInterval ?? (soundState.selectedDrone - droneTonic()) : null;
    if (soundState?.browserOnly && (command === SOUND_APPLY || command === TONIC_APPLY || command === DRONE_APPLY)) {
      if (command === SOUND_APPLY) soundState.sound = argument;
      else if (command === DRONE_APPLY) {
        soundState.selectedDrone = argument;
        soundState.bassInterval = argument - droneTonic();
      }
      else {
        soundState.selectedTonic = resetTonic ? undefined : argument;
        soundState.tonic = resetTonic ? presetTonic() : argument;
        if (resetTonic) soundState.selectedDrone = undefined;
        if (followBass) {
          soundState.bassInterval = interval;
          soundState.selectedDrone = fitDrone(droneTonic()+interval);
        }
        updateTonicChoice(soundState.tonic);
      }
      updateDroneChoice();
      if(resetTonic)window.localPlayer?.clearDrones();
      status.textContent = resetTonic ? tr("Default tuning restored.") : tr("Computer playback settings applied.");
      return;
    }
    const previousPreset = deviceState?.active;
    const state = await request(command, argument);
    if (attempt !== generation) return;
    if (command === SOUND_APPLY || command === TONIC_APPLY || command === DRONE_APPLY) {
      soundState = {...soundState, ...state};
      soundChoice.value = String(state.sound);
      if (command === DRONE_APPLY) soundState.bassInterval = argument - droneTonic();
      if (command === TONIC_APPLY) {
        if (followBass) {
          const target = fitDrone(droneTonic()+interval,droneLimit);
          updateTonicChoice(state.tonic);
          try {
            const tuned = await request(DRONE_APPLY,target);
            if (attempt !== generation) return;
            soundState = {...soundState,...tuned,bassInterval:interval};
          } catch(error) {
            if (attempt !== generation) return;
            delete soundState.bassInterval;
            updateDroneChoice();
            throw new Error("Tonic applied, but bass drone did not follow. " + error.message);
          }
        }
        if (resetTonic && soundState.selectedDrone !== undefined) soundState.selectedDrone = NONE;
        updateTonicChoice(state.tonic);
      }
      updateDroneChoice();
      if(resetTonic)window.localPlayer?.clearDrones();
      status.textContent = resetTonic ? tr("Default tuning restored.") :
        command === TONIC_APPLY ? tr("Chanter tonic applied.") :
        command === DRONE_APPLY ? tr("Drone note applied.") : tr("Sample set applied.");
      return;
    }
    deviceState = {...deviceState, ...state};
    if (command===RANGE_APPLY || command===RANGE_SAVE) {
      setBreathFields(state.breathLow,state.breathHigh);
      status.textContent=tr(command===RANGE_SAVE ? "Breath settings saved." : "Breath settings applied until restart.");
      return;
    }
    if (command === LATENCY || command === HOLD_SET) {
      status.textContent = "Latency applied until restart.";
      return;
    }
    if (command === APPLY) latestTouchOn = null;
    if (command === APPLY) {
      if (supportsAllBreathFingerings(deviceState)) {
        const layoutState = await request(LAYOUT_GET);
        if (attempt !== generation) return;
        deviceState = {...deviceState, ...layoutState};
        layoutChoice.value = String(layoutState.layout);
        updateFingeringChoices();
      }
      await updateTonicAfterFingering(previousPreset, attempt);
      if (attempt !== generation) return;
    }
    status.textContent = command === BREATH_SAVE ? tr("Startup activation mode saved.") :
      command === BREATH_SET ? tr("Activation mode applied.") :
      command === APPLY ? tr("Fingering applied.") : tr("Startup fingering saved.");
  } catch (error) {
    if (attempt === generation) status.textContent = error.message;
  } finally {
    if (attempt === generation) { busy = false; render(); }
  }
}

connect.addEventListener("click", async () => {
  if (!navigator.requestMIDIAccess) {
    status.textContent = tr("Web MIDI is unavailable here. Open the HTTPS page in desktop Chrome or Edge.");
    return;
  }
  connect.disabled = true;
  try {
    checkedPorts.clear();
    midi = await navigator.requestMIDIAccess({sysex: true});
    if (!midi.sysexEnabled) throw new Error(tr("Allow SysEx MIDI access in the browser and try again."));
    midi.onstatechange = refreshPorts;
    ports.hidden = false;
    refreshPorts();
  } catch (error) {
    status.textContent = tr("Could not open MIDI. {detail}", {detail: error.message});
    connect.disabled = false;
  }
});
port.addEventListener("change", () => selectDevice(port.value));
layoutChoice.addEventListener("change", render);
saveLayout.addEventListener("click", async () => {
  if (saveLayout.disabled) return;
  const attempt = generation;
  busy = true;
  render();
  try {
    const previousPreset = deviceState?.active;
    const result = await request(LAYOUT_SET, Number(layoutChoice.value));
    if (attempt !== generation) return;
    deviceState = {...deviceState, ...result};
    latestTouchOn = null;
    updateFingeringChoices();
    await updateTonicAfterFingering(previousPreset, attempt);
    if (attempt !== generation) return;
    status.textContent = tr("Layout saved on the chanter.");
  } catch (error) {
    if (attempt === generation) status.textContent = error.message;
  } finally {
    if (attempt === generation) { busy = false; render(); }
  }
});
preset.addEventListener("change", render);
apply.addEventListener("click", () => change(APPLY));
byId("breath-choice").addEventListener("change", render);
function setBreathFields(low,high) {
  byId("op-low").value=String(low);
  byId("op-high").value=String(high);
}
function sendBreathRange(command) {
  if (busy || !deviceState?.sensorType) return;
  const low=Number(byId("op-low").value), high=Number(byId("op-high").value);
  if (!Number.isInteger(low) || !Number.isInteger(high) || low<5 || high<=low || high>2500) {
    status.textContent=tr("Use 5 to 2500 mV. Full breath must exceed onset.");
    return;
  }
  change(command,[low&127,low>>7,high&127,high>>7]);
}
byId("op-range-apply").addEventListener("click",()=>sendBreathRange(RANGE_APPLY));
byId("op-range-save").addEventListener("click",()=>sendBreathRange(RANGE_SAVE));
byId("op-range-reset").addEventListener("click",()=>{
  const xgz=deviceState?.sensorType===2;
  setBreathFields(xgz?44:25,xgz?889:500);
  status.textContent=tr("Defaults loaded. Apply or save to use them.");
});
byId("apply-breath").addEventListener("click", () => change(BREATH_SET, Number(byId("breath-choice").value)));
byId("save-breath").addEventListener("click", () => change(BREATH_SAVE));
save.addEventListener("click", () => change(SAVE));
soundChoice.addEventListener("change", render);
applySound.addEventListener("click", () => change(SOUND_APPLY));
tonicChoice.addEventListener("change", render);
applyTonic.addEventListener("click", () => change(TONIC_APPLY));
droneChoice.addEventListener("change", render);
applyDrone.addEventListener("click", () => change(DRONE_APPLY));
byId("reset-tonic").addEventListener("click", () => change(TONIC_APPLY, NONE));
