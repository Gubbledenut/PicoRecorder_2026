#pragma once
// Local assets only. The phone needs no internet service or Web MIDI.
static const char localPage[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Pico 2W Wireless</title>
<style>
*{box-sizing:border-box}body{margin:auto;max-width:650px;padding:18px;background:#101918;color:#eff9f4;font:16px system-ui}
header,.row{display:flex;align-items:center;gap:10px;flex-wrap:wrap;justify-content:space-between}
h1{font-size:24px;margin:6px 0} small,label,summary{color:#b8d4ca}section,details{background:#1c2b29;padding:16px;border-radius:14px;margin:12px 0}
strong,output,#status{color:#88e9bc}#note{font-size:46px}progress{width:100%;accent-color:#84e9bb}summary{cursor:pointer;font-weight:bold}
#pads,#keys{display:flex;justify-content:space-between;gap:3px;margin:10px 0}i{font:12px system-ui;border-radius:50%;border:1px solid #82a59b;display:grid;place-items:center;width:8%;aspect-ratio:1}
i.on,button{background:#88e9bc;color:#122d26}button,input,select{border:1px solid #638579;border-radius:8px;font:inherit;padding:10px;min-width:0}
input,select{width:100%;background:#122421;color:white;margin-top:5px}button{cursor:pointer;font-weight:bold}
.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px;margin-top:14px}
footer{background:#101918;position:sticky;bottom:0;padding:10px 0}p{line-height:1.4}#result{display:block;margin:8px 0}
input[type=range]{width:100%;accent-color:#88e9bc;padding:0}</style></head><body>
<header><h1>Pico 2W Wireless</h1><small>Recorder · v16.3</small></header>
<div id="status" role="status">Connecting…</div>
<section><div class="row"><strong id="note">—</strong><span id="pressure"></span></div>
<progress id="meter" max="4095" value="0"></progress>
<p>Touch pads</p><div id="pads"></div><small>T = thumb · L/R = left/right · B = bell</small>
<p>Switches</p><div id="keys"></div></section>
<details open><summary>Bressan Alto audio</summary>
<p class="row"><button type="button" id="speaker" aria-pressed="false">🔇 Speaker muted</button><small id="soundInfo">Tap to play on this device.</small></p>
<label>Master volume <output id="masterPct"></output><input id="master" type="range" value="70"></label>
<small>Bressan Alto A440 · The Bate Collection, University of Oxford</small></details>
<details><summary>Sensor diagnostics</summary><small id="scans"></small></details>
<form id="editor"><details open><summary>Playing settings</summary><div class="grid" id="play"></div></details>
<details><summary>Programmable switches</summary><div class="grid" id="switches"></div></details>
<details><summary>Wireless at startup</summary><p>USB MIDI stays on. Save and power cycle to switch wireless mode.</p><p>All connections keeps Bluetooth MIDI and this Wi-Fi page available together. Use one speaker at a time. Pair Pico 2W Wireless BLE MIDI in your MIDI settings, then select it in Configurator and enable the speaker. Bluetooth-only mode closes this page on restart.</p>
<select id="radio" aria-label="Wireless mode"><option value="3">All connections</option><option value="2">USB + Wi-Fi</option><option value="1">USB + Bluetooth MIDI</option><option value="0">USB MIDI only</option></select>
<p><button type="button" id="saveRadio">Save wireless mode</button></p></details>
<footer><output id="result" role="status"></output><div class="row"><button type="submit">Apply</button><button id="save" type="submit">Save as default</button><button type="button" id="reload">Reload</button></div></footer></form>
<script>
const el=id=>document.getElementById(id), fields=[];
function field(i,name,choices,min,max){
 const label=document.createElement("label"),f=document.createElement(choices?"select":"input");
 label.textContent=name;
 if(choices)choices.forEach((v,n)=>f.add(new Option(v,n)));
 else{f.type="number";f.min=min;f.max=max;f.required=true}
 label.append(f);el(i<7?"play":"switches").append(label);fields[i]=f;
}
field(0,"Fingering",["Double Hole Recorder","Saved legacy profile","Single Hole Recorder"]);
fields[0].options[1].hidden=true;
field(6,"Activation",["Breath","Touch"]);
field(2,"Breath onset",null,1,4094);field(3,"Full breath",null,2,4095);
field(1,"Touch threshold",null,3,40);field(4,"Latency · 44.1 kHz",["32 · 0.73 ms","48 · 1.09 ms","64 · 1.45 ms","128 · 2.90 ms","256 · 5.80 ms"]);
field(5,"Hold (ms)",null,4,120);
fields[4].onchange=()=>fields[5].value=[20,25,30,40,55][fields[4].value];
for(let n=0;n<4;n++){
 field(7+n,"SW"+(5+n),["Disabled","Bend up","Bend down","Sustain","Modulation","Glide","Drone hold","Next program","Previous program","MIDI CC","Panic","DAC volume +","DAC volume -"]);
 field(11+n,"CC number",null,0,119);
 fields[7+n].onchange=()=>fields[11+n].disabled=fields[7+n].value!=="9";
}
function dots(id,labels){return labels.map(t=>{const x=document.createElement("i");x.textContent=t;el(id).append(x);return x})}
const pads=dots("pads","TL TR 1 2 3 4 5 6L 6R 7L 7R B".split(" ")),keys=dots("keys","123456789".split(""));
function paint(list,mask){list.forEach((x,i)=>x.classList.toggle("on",!!(mask&(1<<i))))}
const speaker=el("speaker"),info=el("soundInfo");
let ctx,bank,link,frame,watch,run=0,voices=[];
function voice(i,n,g,bend,mod=0){
  const old=voices[i],t=ctx.currentTime;
  if(old && old.n!==n){
    old.vol.gain.setTargetAtTime(0,t,.003);
    if(old.lfo)old.lfo.stop(t+.024);
    old.src.stop(t+.024);
    voices[i]=null;
  }
  if(n>127)return;
  if(!voices[i]){
    const sample=bank.reduce((a,b)=>Math.abs(a.note-n)<=Math.abs(b.note-n)?a:b);
    const src=ctx.createBufferSource(),vol=ctx.createGain();
    src.buffer=sample.buf;src.loop=true;vol.gain.value=0;
    src.connect(vol).connect(ctx.destination);
    src.playbackRate.value=440*2**((n+bend-69)/12)/sample.hz;
    src.start();
    voices[i]={n,src,vol,hz:sample.hz};
  }
  const v=voices[i];
  if(mod && !v.lfo && ctx.createOscillator){
    v.lfo=ctx.createOscillator();v.lfo.frequency.value=5.5;
    v.depth=ctx.createGain();v.depth.gain.value=0;
    v.lfo.connect(v.depth).connect(v.src.detune);v.lfo.start();
  }
  if(v.depth)v.depth.gain.setTargetAtTime(25*mod/127,t,.012);
  v.vol.gain.setTargetAtTime(g,t,.004);
  v.src.playbackRate.setTargetAtTime(440*2**((n+bend-69)/12)/v.hz,t,.003);
}
function mix(){
  if(!frame)return;
  const [note,cc,drone,touch,lo,hi,mod=0,span=2,volume=127,expr=127]=frame,m=el("master").value/100;
  voice(0,note,1.62*m*(volume/127)*(expr/127)*(cc/127)**(touch?1:.4),((hi<<7)+lo-8192)*span/8192,mod);
  voice(1,drone,.7*m*.35,0);
}
el("master").oninput=()=>{
  el("masterPct").textContent=el("master").value+"%";
  mix();
};
el("master").oninput();
function mute(reason){
  ++run;clearTimeout(watch);
  const ws=link;link=frame=null;
  if(ws)ws.close();
  if(ctx)for(let i=0;i<2;i++)voice(i,255);
  speaker.textContent="🔇 Speaker muted";
  speaker.setAttribute("aria-pressed","false");
  info.textContent=reason;
}
async function samples(){
  const list=[];
  for(let i=0;i<32;i++){
    const r=await fetch("/sample?id="+i,{signal:AbortSignal.timeout(8000)});
    if(!r.ok)throw Error();
    const hz=Number(r.headers.get("X-Root-Hz")),note=Number(r.headers.get("X-Note"));
    const pcm=new DataView(await r.arrayBuffer());
    if(!(hz>0 && note>0 && pcm.byteLength && !(pcm.byteLength%2)))throw Error();
    const buf=ctx.createBuffer(1,pcm.byteLength/2,44100),data=buf.getChannelData(0);
    for(let j=0;j<data.length;j++)data[j]=pcm.getInt16(2*j,true)/32768;
    list.push({hz,note,buf});
  }
  return list;
}
speaker.onclick=async()=>{
  if(speaker.getAttribute("aria-pressed")==="true")return mute("Tap to play again.");
  const id=++run;
  speaker.setAttribute("aria-pressed","true");
  speaker.textContent="Cancel";
  info.textContent="Loading Bressan Alto…";
  try{
    ctx ||= new (window.AudioContext||window.webkitAudioContext)({latencyHint:"interactive"});
    await ctx.resume();
    const loaded=bank||await samples();
    if(id!==run)return;
    bank=loaded;
    const ws=link=new WebSocket("ws://"+location.hostname+":81/","arduino");
    ws.binaryType="arraybuffer";
    const lost=()=>{if(link===ws)mute("Connection lost. Tap to retry.")};
    ws.onerror=ws.onclose=lost;
    watch=setTimeout(lost,4000);
    ws.onmessage=e=>{
      if(link!==ws||![6,10].includes(e.data.byteLength))return;
      if(!frame){speaker.textContent="🔊 Speaker on";info.textContent="Keep this page open while playing."}
      frame=new Uint8Array(e.data);mix();
      clearTimeout(watch);watch=setTimeout(lost,750);
    };
  }catch{if(id===run)mute("Audio unavailable. Check Wi-Fi and tap again.")}
};
document.addEventListener("visibilitychange",()=>{if(document.hidden)mute("Tap to restart audio.")});
window.addEventListener("pagehide",()=>mute("Tap to restart audio."));
let load=true,sending=false;
el("editor").hidden=true;
async function refresh(){
 if(!sending&&!document.hidden)try{
  const r=await fetch("/state",{cache:"no-store"});if(!r.ok)throw Error();
  const s=await r.json(),n=s.note;
  el("scans").textContent=s.ready?"MPR121 · Failed I²C scans since boot: "+s.failedScans:"MPR121 missing";
  el("status").textContent=s.ready?"Connected · USB MIDI + Wi-Fi":"Connected · MPR121 missing";
  el("note").textContent=n<0?"—":"C C♯ D D♯ E F F♯ G G♯ A A♯ B".split(" ")[n%12]+(Math.floor(n/12)-1);
  el("pressure").textContent="Breath "+s.pressure;el("meter").value=s.pressure;
  paint(pads,s.pads);paint(keys,s.buttons);
  if(load){fields.forEach((f,i)=>f.value=s.settings[i]);for(let i=7;i<=10;i++)fields[i].onchange();el("radio").value=s.next;load=false;el("editor").hidden=false}
 }catch{el("status").textContent="Disconnected · rejoin Pico2w WIFI"}
 setTimeout(refresh,160);
}
async function write(body){
 if(sending)return;sending=true;
 try{const r=await fetch("/settings",{method:"POST",headers:{"X-Pico-Local":"1"},body});el("result").textContent=await r.text()}
 catch{el("result").textContent="No reply. Reconnect and reload."}finally{sending=false}
}
el("editor").onsubmit=e=>{e.preventDefault();const b=new URLSearchParams();fields.forEach((f,i)=>b.set(i,f.value));b.set("save",e.submitter===el("save")?"1":"0");write(b)};
el("saveRadio").onclick=()=>write(new URLSearchParams({radio:el("radio").value}));
el("reload").onclick=()=>{load=true;el("result").textContent=""};refresh();
</script></body></html>)PAGE";
