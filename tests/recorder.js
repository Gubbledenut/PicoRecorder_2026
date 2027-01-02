// Original OpenPipe by Xulio Coira / OpenPipe Labs; see project README for credits.
// Run with JavaScriptCore's jsc or Node.js from the repository root.
const source = typeof readFile === "function"
  ? readFile("docs/configurator.js")
  : require("fs").readFileSync("docs/configurator.js", "utf8");
const recorderImages = ["Picocorder_V8","Teensycorder_Original","Teensycorder_single"].map(name=>{
  const path="docs/fingering-charts/"+name+"_fingering.svg";
  return typeof readFile==="function" ? readFile(path) : require("fs").readFileSync(path,"utf8");
});
const setup = `
const elements = new Map();
function element(id) {
  if (!elements.has(id)) elements.set(id, {
    value: "", hidden: false, disabled: false, open: false, options: [],
    parentElement: {}, style: {}, classList: {toggle() {}},
    listeners: {}, attributes: {},
    addEventListener(type, fn) { this.listeners[type] = fn; },
    setAttribute(name, value) { this.attributes[name] = String(value); },
    getAttribute(name) { return this[name] ?? null; },
    removeAttribute(name) { delete this[name]; },
    appendChild(child) { this.options.push(child); },
    replaceChildren(...children) { this.options = children; this.value = children[0]?.value || ""; },
  });
  return elements.get(id);
}
const document = {getElementById: element, createElement: () => ({style:{},
  children: [], appendChild(child) { this.children.push(child); },
  classList: {
    values: new Set(),
    toggle(name, enabled) { if (enabled) this.values.add(name); else this.values.delete(name); },
  },
  setAttribute() {},
}), hidden: false};
const window = {};
const tr = text => text;
class Option { constructor(text, value) { this.text = text; this.value = value; } }
class ChanterPreview { update(...args) { this.lastUpdate = args; } }
let timerId = 0;
const timers = new Map();
function setTimeout(fn,ms) { const id = ++timerId; timers.set(id, fn); timeoutMs.set(id,ms); return id; }
const timeoutMs = new Map();
function clearTimeout(id) { timers.delete(id); }
function setInterval() {}
`;
const recorderTests = `
return (async () => {
  function check(ok, reason) { if (!ok) throw new Error(reason); }
  const sent=[];
  const out={id:"rec",state:"connected",name:"Pico",send:d=>sent.push(d)};
  const input={id:"in",state:"connected"};
  midi={outputs:new Map([["rec",out]]),inputs:new Map([["in",input]])};
  const replyPC=(id="in",profile=1)=>{
    const msg=sent[sent.length-1];
    receive({target:{id},data:Uint8Array.from([...prefix,msg[6]|64,msg[7],80,67,9,0,
      profile,5,82,1,26,8,4,30,2,4,8,0,22,1,247])});
  };
  port.value="rec";
  pc("mix").value="66";
  const selection=selectDevice("rec");
  check(pc("panel").hidden && sent[0][6]===GET,"No recorder controls before identification");
  replyPC();
  await selection;
  check(recorderActive && !pc("panel").hidden && !deviceState,"Separate recorder mode");
  pc("panel").listeners.input();
  check(pc("pending").hidden,"No changes on connect");
  pc("touch").value="8";
  pc("panel").listeners.input();
  check(!pc("pending").hidden && pc("pending-text").textContent.includes("touch threshold"),"Edit exposes Apply all");
  pc("touch").value="5";
  pc("panel").listeners.input();
  check(pc("pending").hidden,"Reverting hides Apply all");
  const query=sent[sent.length-1];
  check(query[6]===GET && query[8]===7,"Read version once on recorder connection");
  const versionFrame=(id,seq)=>receive({target:{id},data:Uint8Array.from([...prefix,100,seq,80,67,13,15,11,247])});
  versionFrame("other",query[7]);
  versionFrame("in",(query[7]+1)%128);
  check(pc("firmware").textContent==="Firmware version unavailable","Legacy or unrelated version reply");
  versionFrame("in",query[7]);
  check(pc("firmware").textContent==="Firmware v15.11" && !pc("connection").hidden,"Show recorder identity and controls");
  check(pc("wireless").hidden,"Older firmware hides wireless settings");
  const previousCount=sent.length;
  out.name="PicoRecorder S3 USB";
  recorderVersionSequence=59;
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,59,80,67,13,15,16,247])});
  check(pc("firmware").textContent==="Firmware v15.16" && sent.length===previousCount &&
    pc("wireless").hidden && recorderModel(out)===out.name,"ESP32 recorder skips Wi-Fi probe");
  out.name="Pico";
  out.name="Pico 2W Wireless";
  recorderVersionSequence=58;
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,58,80,67,13,15,17,247])});
  const jq=sent.find(d=>d[6]===35 && d[8]===74);
  check(jq && pc("joy").hidden,"Require joystick capability");
  const jc=[0,10,100,100,0,1,2,1,2,3,4,16,17,18,19,0,16,0,16];
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,99,jq[7],74,0,...jc,247])});
  check(!pc("joy").hidden && !joy("enable").checked,"Joystick initially disabled");
  joy("enable").checked=true;
  joy("save").listeners.click();
  const jsave=sent.at(-1);
  check(jsave[6]===37 && jsave.length===29 && jsave[9]===1,"Joystick save");
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,101,jsave[7],74,0,...jsave.slice(9,-1),247])});
  check(!motionProbe && pc("motion").hidden,"v15.17 keeps motion hidden");
  const sendMotion=(cmd,id,bytes,status=0)=>receive({target:{id:"in"},data:Uint8Array.from([...prefix,64+cmd,id,77,status,...bytes,247])});
  const imu=[0,1,2,3,50,5,1,2,1,2,1,2,4,120,0,64,0,64,0,64];
  recorderVersionSequence=57;
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,57,80,67,13,15,18,247])});
  check(motionProbe,"Pico 15.18 requests MPU capability");
  const jp=joyRequest.id;
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,99,jp,74,0,...jc,247])});
  pollRecorder();
  const mp=sent.at(-1);
  check(mp[6]===40 && mp[8]===77,"Separate motion request");
  sendMotion(40,mp[7],imu,4);
  check(pc("motion").hidden && !pc("joy").hidden,"Missing IMU leaves joystick available");
  motionSend(40);
  sendMotion(40,sent.at(-1)[7],imu);
  check(!pc("motion").hidden && !mo("enable").checked && mo("pitch").value==="1","Motion off by default");
  mo("calibrate").listeners.click();
  imu[0]=16;
  sendMotion(43,sent.at(-1)[7],imu);
  mo("enable").checked=true;
  mo("save").listeners.click();
  const saveMotion=sent.at(-1);
  check(saveMotion.length===24 && saveMotion[6]===42 && saveMotion[9]===1,"Save motion without overwriting device calibration");
  imu[0]=17;
  sendMotion(42,saveMotion[7],imu);
  check(motionCfg[0]===17 && mo("status").textContent.includes("saved"),"Save acknowledged");
  const previousMotionCount=sent.length;
  mo("turn").value="2";mo("apply").listeners.click();
  check(sent.length===previousMotionCount,"Duplicate routes blocked");
  motionLive=46;sendMotion(44,46,[0,64,100,64,0,64,1,0]);
  check(mo("read").textContent.includes("Roll 10.0"),"Live calibrated roll");
  motionSend(40);
  sendMotion(40,sent.at(-1)[7],[...imu,0x29]);
  check(!mo("bno").hidden && mo("model").textContent.includes("BNO055"),"Identify BNO055 at alternate address");
  mo("mode").value="1";
  mo("change").listeners.click();
  check(sent.at(-1)[6]===45 && sent.at(-1)[9]===1,"NDOF selection");
  sendMotion(45,sent.at(-1)[7],[64,...imu.slice(1),0x29]);
  check(!mo("enable").checked,"Mode switch requires recalibration");
  motionLive=47;sendMotion(44,47,[0,64,0,64,100,64,0,0,15,15]);
  check(mo("read").textContent.includes("Heading offset 10.0°") && mo("quality").textContent.includes("Ready"),"Compass status and heading");
  motionReset();
  joystickReset();
  for(const [name,minor,supported] of [["Pico 2W",5,false],["Pico 2W",6,true],
      ["Pico 2W Wireless BLE MIDI",6,true],["PicoRecorder S3",6,false],["PicoRecorder S3",7,true],["PicoRecorder S3 USB",7,true]]){
    out.name=name;
    recorderVersionSequence=55;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,55,80,67,13,16,minor,247])});
    if(name.includes("S3"))check(!picoDacKeys && pc("oct-reset").hidden===!supported && pc("semi-reset").hidden===!supported,"S3 paired resets without DAC");
    check(sensorProbe===supported && pc("sensors").hidden,"Pico pad support gated until sensor reply "+name);
    motionReset();joystickReset();sensorReset();
  }
  out.name="PicoRecorder nRF";
  for(const minor of [1,2]){
    recorderVersionSequence=55;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,55,80,67,13,16,minor,247])});
    check(sensorProbe===(minor===2) && pc("sensors").hidden,"RF Plus sensor probe gated by version");
    motionReset();joystickReset();
  }
  recorderPoll=undefined;
  pollRecorder();
  check(sent.at(-1)[6]===46 && pc("sensors").hidden,"Require explicit support");
  const sensorFrame=(cmd,id,bytes)=>receive({target:{id:"in"},data:Uint8Array.from([...prefix,64+cmd,id,83,0,...bytes,247])});
  const settingsBytes=[...Array(12).fill(20),1,2,3,5,0];
  sensorFrame(46,sent.at(-1)[7],settingsBytes);
  check(!pc("sensors").hidden && !pc("sensors").open && sensor("release").value==3,"Sensor settings start collapsed");
  sensor("trim2").value=-1;
  sensorSend(48);
  check(sent.at(-1)[6]===48 && sent.at(-1)[11]===19 && sent.at(-1).length===27,"Save biased trim");
  sensorFrame(48,sent.at(-1)[7],settingsBytes);
  sensorLive=45;
  sensorFrame(49,45,[...Array(12).fill(9),...Array(12).fill(5)]);
  check(sensor("level2").textContent==="9 / 5","Live pad levels");
  sensorSend(50);
  check(sent.at(-1)[6]===50 && sensor("fields").disabled,"Wait for recalibration");
  sensorFrame(50,sent.at(-1)[7],settingsBytes);
  check(!sensor("fields").disabled && sensor("status").textContent==="Pads recalibrated.","Calibration completed");
  sensorReset();
  check(pc("sensors").hidden,"Hide on reset");
  out.name="Pico";
  for(const [name,addr] of [["PicoRecorder nRF",0x38],["PicoRecorder nRF",0x39],["PicoRecorder nRF",0x68],["PicoRecorder nRF BLE MIDI",0x28]]){
    out.name=name;
    recorderVersionSequence=56;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,56,80,67,13,15,18,247])});
    check(motionProbe && sent.at(-1)[6]===35 && pc("wireless").hidden,"RF Plus joystick probe without Wi-Fi");
    pollRecorder();
    check(sent.at(-1)[6]===40 && pc("motion").hidden,"Probe motion independently of absent joystick");
    sendMotion(40,sent.at(-1)[7],[68,4,4,0,0,0,0,112,0,...Array(12).fill(0)],4);
    check(!mo("diagnostic").hidden && mo("fields").hidden && mo("report").textContent.includes("0x68 ID 0x70"),"Report wrong RF Plus chip ID");
    mo("scan").listeners.click();
    sendMotion(40,sent.at(-1)[7],[...imu,addr]);
    check(mo("diagnostic").hidden && !mo("fields").hidden,"Rescan restores controls");
    if(addr===0x38 || addr===0x39)check(mo("model").textContent==="ICM-20689 · 0x"+(addr+48).toString(16),"ICM sensor and actual address");
    check(!pc("motion").hidden && mo("bno").hidden===(addr!==0x28),"RF Plus motion sensor display");
    motionReset();joystickReset();
  }
  for(const name of ["Pico 2W Wireless","PicoRecorder nRF"]){
    out.name=name;
    recorderVersionSequence=55;
    const start=sent.length;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,55,80,67,13,16,0,247])});
    check(pc("firmware").textContent==="Firmware v16.0" && motionProbe && sent[start][6]===35,"v16 motion and joystick");
    check(sent.slice(start).some(d=>d[8]===8)===name.startsWith("Pico "),"v16 Wi-Fi only on Pico");
    motionReset();joystickReset();
  }
  for(const [name,addr] of [["PicoRecorder S3 USB",0x68],["PicoRecorder S3",0x39],["PicoRecorder S3",0x28]]){
    out.name=name;
    recorderVersionSequence=57;
    const before=sent.length;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,57,80,67,13,16,0,247])});
    check(motionProbe && sent.length===before+1 && sent[before][6]===35 && pc("joy").hidden,"S3 16.0 probes joystick and skips Wi-Fi");
    if(addr!==0x68){
      receive({target:{id:"in"},data:Uint8Array.from([...prefix,99,sent[before][7],74,0,...jc,247])});
      check(!pc("joy").hidden && !joy("enable").checked,"S3 joystick appears on capability reply");
    }
    pollRecorder();
    check(sent.at(-1)[6]===40,"S3 probes motion");
    sendMotion(40,sent.at(-1)[7],[...imu,addr]);
    check(!pc("motion").hidden && mo("bno").hidden===(addr!==0x28),"S3 motion and compass controls");
    check(pc("joy").hidden===(addr===0x68),"S3 motion independent of joystick");
    motionReset();joystickReset();
  }
  out.name="Pico";
  recorderVersionSequence=60;
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,60,80,67,13,15,12,247])});
  check(sent.at(-1)[8]===8 && pc("wireless").hidden,"Probe before exposing Wi-Fi");
  const radioFrame=(id,next,current=2,ap=1)=>receive({target:{id},data:Uint8Array.from([...prefix,101,sent.at(-1)[7],80,67,14,current,next,ap,0,...Array(12).fill(65),247])});
  radioFrame("other",2);
  check(pc("wireless").hidden,"Ignore wireless replies from a different input");
  check(pc("model").textContent!=="Pico 2w wifi","Keep ordinary recorder name");
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,101,sent.at(-1)[7],80,67,15,87,247])});
  check(pc("model").textContent==="Pico 2w wifi" && pc("wireless").hidden,"BLE identity without credentials");
  check(recorderPortLabel(output)==="Pico 2w wifi · BLE MIDI","BLE port label");
  wifiRecorderPorts.clear();
  pc("model").textContent="";
  requestRadio(false);
  radioFrame("in",2);
  check(pc("model").textContent==="Pico 2w wifi","USB Wi-Fi identity");
  check(!pc("wireless").hidden && pc("radio").value==="2","Wi-Fi over USB");
  check(recorderPortLabel(output)==="Pico 2w wifi · USB MIDI","USB port label");
  pc("radio").value="1";
  pc("radio-save").listeners.click();
  check(sent.at(-1)[6]===34 && sent.at(-1)[8]===1,"Save Bluetooth for next boot");
  radioFrame("in",1);
  check(pc("radio-result").textContent.includes("Power cycle"),"Report pending mode");
  check(pc("radio-all").disabled && pc("radio-all").hidden,"Legacy recorder has three modes");
  const newIdentity=()=>{
    recorderVersionSequence=63;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,63,80,67,13,15,15,247])});
  };
  newIdentity();
  radioFrame("in",2);
  check(!pc("radio-all").hidden && !pc("radio-all").disabled,"Combined option enabled");
  pc("radio").value="3";
  pc("radio-save").listeners.click();
  check(sent.at(-1)[6]===34 && sent.at(-1)[8]===3,"Save all connections");
  radioFrame("in",3);
  check(pc("radio-result").textContent.includes("Power cycle"),"Pending combined mode");
  newIdentity();
  radioFrame("in",3,3);
  check(pc("radio-now").textContent==="All connections" && pc("radio").value==="3","Combined startup");
  check(recorderPortLabel(output)==="Pico 2W Wireless · USB MIDI","Combined USB identity");
  newIdentity();
  radioFrame("in",3,3,0);
  check(pc("radio-now").textContent.includes("Wi-Fi failed"),"Report failed AP separately");
  newIdentity();
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,101,sent.at(-1)[7],80,67,15,87,247])});
  check(recorderPortLabel(output)==="Pico 2W Wireless · BLE MIDI","Combined BLE identity");
  for(const [name,count] of [["Pico 2W Wireless",13],["PicoRecorder nRF",11],["PicoRecorder S3",11]]){
    out.name=name;
    recorderVersionSequence=58;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,58,80,67,13,16,3,247])});
    configureSwitches(true);
    check(pc("aux3").options.length===count,"DAC assignments for "+name);
  }
  configureSwitches(false);
  out.name="Pico 2W Wireless";
  recorderVersionSequence=61;
  receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,61,80,67,13,15,10,247])});
  check(pc("profile-save").disabled && !pc("profile-warning").hidden,"Old SH1106 cannot store a profile");
  recorderVersionSequence=62;
  versionFrame("in",62);
  check(!pc("profile-save").disabled && pc("profile-warning").hidden,"SH1106 profile save restored");
  check(pc("image").src.includes("Teensycorder_Original") && !pc("highlight").hidden,"Original fingering image");
  pc("volume").value="75";
  preview.start=async()=>{};
  await speaker.listeners.click();
  const play=(data,id="in")=>receive({target:{id},data});
  play([0x90,64,127]);
  check(pc("playing").textContent==="E4 · 64" && !pc("buttons").hidden,"V9 still displays MIDI notes");
  check(preview.lastUpdate.join(",")==="true,9,64,0,false,0,false,0.75,0,1.62,false,0","Bressan with no drone");
  check(pc("bank").options.length===7 && pc("mix").value==="0" && pc("mix-label").textContent==="Drone muted","Seven banks, muted on connect");
  pc("mix").value="32";pc("mix").listeners.input();
  check(preview.lastUpdate[3]===48 && preview.lastUpdate[4] && preview.lastUpdate[5]===32,"Optional C3 drone");
  pc("drone").value="50";pc("drone").listeners.change();
  for(const id of [3,4,5,6,7,8,9]){
    pc("bank").value=String(id);pc("bank").listeners.change();
    const args=preview.lastUpdate;
    check(args[1]===id && args[2]===64 && args[3]===50 && args[4] && args[6]===(id===8) &&
      args[9]===(id>=8?1.62:0.59),"Bank change retains held melody and D3 drone");
  }
  play([0x80,64,0]);
  check(!preview.lastUpdate[4],"Recorder note off stops drone");
  const offTimer=releaseTimer;
  play([0xb0,2,0]);
  check(releaseTimer===offTimer && preview.lastUpdate[2]===64 && preview.lastUpdate[7]===0.75,"Recorder CC2 after Note Off preserves release");
  timers.get(offTimer)();
  check(preview.lastUpdate[2]===null && !timers.has(offTimer),"Recorder release expires");
  play([0x90,64,127]);play([0x80,64,0]);play([0xb0,120,0]);
  check(!releaseTimer && preview.lastUpdate[2]===null,"Recorder panic releases immediately");
  play([0x90,64,127]);
  pc("mix").value="0";pc("mix").listeners.input();
  check(!preview.lastUpdate[4] && preview.lastUpdate[2]===64,"Mute drone while holding note");
  sampleRateChoice.value="android";
  playRecorder();
  check(selectedRate()===48000 && preview.lastUpdate[10]===true,"Android recorder preset");
  sampleRateChoice.value="0";
  playRecorder();
  check(selectedRate()===0 && preview.lastUpdate[10]===false,"Auto restores regular playback");
  play([0xe0,0,96]);
  check(preview.lastUpdate[8]===1,"Recorder MIDI bend reaches the browser");
  play([0xe0,0,64]);
  check(preview.lastUpdate[8]===0,"Recorder MIDI bend returns to centre");
  updatePressure(4095,218,1050);
  play([0x90,64,127]);
  check(preview.lastUpdate[2]===null && !pc("pressure-warning").hidden,"Saturated pressure silences notes");
  updatePressure(149,218,1050);
  check(pc("pressure-warning").hidden,"Resting pressure clears warning");
  play([0x91,67,100]);
  play([0x81,64,0]);
  play([0x90,70,120],"wrong");
  play([0xb1,2,40]);
  check(pc("staff").innerHTML.includes(miniStaff(67)) && pc("playing").textContent==="G4 · 67","Playing shows a single staff and MIDI number");
  check(preview.lastUpdate[9]===1.62,"PicoRecorder uses the higher melody level");
  check(preview.lastUpdate[2]===67 && preview.lastUpdate[7]===30/127,"Legato, input isolation and breath");
  play([0xb1,2,0]);
  check(preview.lastUpdate[2]===null,"Zero breath stops playback");
  await speaker.listeners.click();
  check(!preview.lastUpdate[0],"Mute recorder");
  check(pc("live").textContent.includes("D5") && pc("caption").textContent.includes("40"),"Original chart");
  pollRecorder();
  replyPC("wrong",0);
  check(recorderProfile===1,"Ignore unrelated MIDI input");
  replyPC();
  const buttons=(offset,id="in",flags=0)=>receive({target:{id},data:Uint8Array.from(
    [...prefix,98,monitorSequence,80,67,10,1,2,(8192+offset)&127,(8192+offset)>>7,2,0,flags,247])});
  buttons(12,"other");
  check(recorderShift===undefined,"Ignore other ports");
  for (const [profile,svg] of recorderImages.entries()) {
    check(shiftedRecorderSVG(svg,profile,0)===svg,"Original chart labels match the fingering table");
    const shifted=shiftedRecorderSVG(svg,profile,12);
    check(svg.includes(chartStaff(59)) && shifted.includes(chartStaff(71)) && !shifted.includes(chartStaff(59)), "Staff follows recorder transpose");
    check(shifted.includes(">C5</text>") && !shifted.includes(">C4</text>"),"Full-size chart shifts by an octave");
  }
  for (const profile of [0,1,2]) {
    renderRecorderChart(profile,3,0);
    check(pc("live").textContent.includes("C♯5") && !pc("highlight").hidden,"Both thumb pads alone give C sharp 5");
    renderRecorderChart(profile,0x803,0);
    check(pc("highlight").hidden,"Thumb-only alternate requires bell open");
  }
  for (let i=0;i<12;i++) {
    renderRecorderChart(2,1<<i,0);
    check((pc("pads").innerHTML.match(/class="touched"/g)||[]).length===1,"Physical pads remain separate");
  }
  renderRecorderChart(1,0x800,0);
  check(pc("pads").attributes["aria-label"]==="Touched: Bell" && pc("highlight").hidden,"Unmatched contact still shown");
  for(const profile of [0,1,2]) for(let mask=0;mask<4096;mask++) {
    const key=recorderKey(profile,mask);
    const count=recorderCharts[profile].filter(([closed,,either=0])=>(key & ~either)===closed).length;
    check(count<=1,"Duplicate recorder fingering");
  }
  for (const profile of [0,1]) for (const hole6 of [0,128,256,384])
    check(recorderMatch(profile,111|hole6)?.[1]===68,"G sharp 4 accepts all hole 6 states");
  for(const [profile,total] of [[0,212],[1,151]]) {
    let playable=0;
    for(let raw=0;raw<4096;raw++) if(recorderMatch(profile,raw)) playable++;
    check(playable===total,"Double and legacy pad combinations");
    for(const pads of [0,512,1024,1536]){
      check(!recorderMatch(profile,0x803|pads),"C sharp thumb fingering requires open bell");
      check(recorderMatch(profile,7|pads)[1]===71,"Rest little finger on B4");
    }
  }
  check(recorderMatch(0,0x7bf)[1]===65 && recorderMatch(0,0x1bf)[1]===66 &&
    recorderMatch(0,0x7b5)[1]===85 && recorderMatch(0,0x1b5)[1]===86,"Double Hole pitch exceptions");
  check(recorderMatch(1,0x7fc)[1]===74 && recorderMatch(1,0x1fc)[1]===75,"Original D5 and D sharp");
  const single=recorderCharts[2];
  check(single.filter(row=>(row[2]&1536)===1536).length===31,"31 optional hole 7 fingerings");
  for(const pads of [512,1024,1536]){
    for(const [open,high,low] of [[0x9ff,61,59],[0x1ff,62,60],[0x1fc,75,74]]){
      check(recorderMatch(2,open)[1]===high && recorderMatch(2,open|pads)[1]===low,"Hole 7 separates existing notes");
    }
    check(recorderMatch(2,8|pads)[1]===74 && recorderMatch(2,7|pads)[1]===71,"D5 and B4 with little finger resting");
  }
  check(single.length===38 && new Set(single.map(row=>row[1])).size===33,"Single Hole Recorder note range");
  let matches=0;
  for(let raw=0;raw<4096;raw++) {
    const key=(raw&0x87f) | (raw&384?384:0) | (raw&1536?1536:0);
    const hits=single.filter(([closed,,optional])=>(key & ~optional)===closed);
    check(hits.length<=1 && recorderMatch(2,raw)===hits[0],"Ambiguous or incorrect single-hole mask "+raw);
    matches+=hits.length;
  }
  check(matches===292 && recorderMatch(2,45)[1]===80 && recorderMatch(2,109)[1]===83,"Hole 5 separates G sharp and B");
  for(const six of [128,256,384]) for(const seven of [512,1024,1536]) {
    renderRecorderChart(2,127|six|seven,0);
    check(pc("live").textContent.includes("C4") && !pc("highlight").hidden,"Either pad on 6 and 7");
  }
  renderRecorderChart(2,93|256|512,0);
  check(pc("live").textContent.includes("F♯5") && !pc("highlight").hidden,"Wildcard chart highlight");
  renderRecorderChart(1,8,150);
  const marker=pc("highlight").style.left;
  buttons(12);
  check(pc("live").textContent.includes("D6") && !pc("highlight").hidden &&
    pc("highlight").style.left===marker,"Held fingering transposes without moving the marker");
  check(!pc("buttons").hidden && pc("base").textContent==="C5" && pc("pitch").textContent==="D6 · Re6","Octave up without breath");
  buttons(-1);
  check(pc("base").textContent==="B3" && pc("pitch").textContent==="C♯5 · Do♯5","Semitone down");
  pc("profile").value="0";
  writeRecorder(32);
  check(sent.at(-1).length===22 && sent.at(-1)[11]===0,"Apply profile");
  replyPC("in",0);
  check(pc("live").textContent.includes("C5") && pc("caption").textContent.includes("31"),"V8 chart");
  buttons(0);
  check(pc("image").src.includes("Picocorder_V8") && pc("live").textContent.includes("C♯5") &&
    pc("base").textContent==="C4","SW9 restores unshifted V8 labels and C4");
  writeRecorder(33);
  check(sent.at(-1)[6]===33,"Save only on explicit request");
  replyPC("in",0);
  pc("profile").value="2";
  writeRecorder(33);
  check(sent.at(-1)[11]===2,"Single Hole Recorder save");
  replyPC("in",2);
  check(recorderProfile===2 && pc("image").src.includes("Teensycorder_single") && pc("caption").textContent.includes("38"),"Single-hole reply and chart");
  pc("profile").value="0";
  writeRecorder(32);
  replyPC("in",0);
  check(pc("mode-field").hidden && !pc("active-mode").textContent,"Legacy mode unavailable");
  buttons(0,"in",4);
  check(!pc("mode-field").hidden && pc("mode").value==="0","Breath default");
  check(pc("active-mode").textContent===" · Breath" && !pc("mode-field").open,"Collapsed Breath status");
  play([0x90,60,16]);
  check(preview.lastUpdate[7]>0.3,"Gentle breath lifts the attack");
  let previousLevel=0;
  for (let cc=1;cc<=127;cc++) {
    play([0xb0,2,cc]);
    const level=preview.lastUpdate[7];
    check(level>previousLevel && level<=0.75,"Breath rises smoothly within slider range");
    previousLevel=level;
  }
  check(previousLevel===0.75,"Full breath retains its original level");
  play([0xb0,2,0]);
  check(preview.lastUpdate[7]===0 && liveNote===null,"Breath release is silent");
  pc("mode").value="1";
  buttons(0,"in",4);
  check(pc("active-mode").textContent===" · Breath","Pending Touch is not active");
  writeRecorder(33);
  const frame=sent.at(-1);
  check(frame.length===23 && frame[10]===11 && frame[21]===1 && frame[6]===33,"Save Touch after poll");
  replyPC("in",0);
  check(pc("active-mode").textContent===" · Touch","Confirmed Touch status");
  updatePressure(0,218,1050);
  play([0x90,60,100]);
  check(preview.lastUpdate[7]===0.75*(100/127),"Touch retains its original level");
  check(liveNote===60 && !recorderPressureFault,"Touch ignores disconnected pressure sensor");
  play([0x80,60,0]);
  pc("mode").value="0";
  writeRecorder(32);
  check(sent.at(-1)[21]===0 && sent.at(-1)[6]===32,"Apply Breath");
  replyPC("in",0);
  updatePressure(4095,218,1050);
  check(recorderPressureFault,"Breath protection restored");
  const assignments=(id="in")=>receive({target:{id},data:Uint8Array.from(
    [...prefix,99,monitorSequence,80,67,12,9,10,16,17,18,19,247])});
  assignments("wrong");
  check(pc("switch3").hidden,"Ignore assignments from another port");
  assignments();
  check(!pc("switch3").hidden && pc("aux3").value==="9" && pc("cc3").value==="18" &&
    pc("aux4").value==="10","Map SW5 and SW6");
  {
    const oldName=out.name;
    out.name="Pico 2W Wireless";
    recorderVersionSequence=58;
    receive({target:{id:"in"},data:Uint8Array.from([...prefix,100,58,80,67,13,16,3,247])});
    check(!pc("oct-reset").hidden && !pc("semi-reset").hidden && !pc("dac-help").hidden,"Pico paired controls");
    const before=sent.length;
    pc("dac-defaults").listeners.click();
    check(sent.length===before && pc("aux3").value==="11" && pc("aux4").value==="12","Preview DAC defaults");
    pc("profile").value="2";pc("mode").value="1";
    pc("buttons-apply").listeners.click();
    const frame=sent.at(-1);
    check(frame[6]===32 && frame[11]===0 && frame[21]===0 && frame[22]===11 && frame[23]===12,"Buttons only");
    replyPC("in",0);
    check(pc("profile").value==="2" && pc("mode").value==="1","Retain drafts");
    pc("aux3").value="9";pc("aux4").value="10";
    pc("buttons-save").listeners.click();
    check(sent.at(-1)[6]===33 && sent.at(-1)[22]===9,"Save buttons");
    replyPC("in",0);
    out.name=oldName;
  }
  buttons(0,"in",4 | (2<<4));
  pc("profile").value="2";
  pc("mode").value="1";
  pc("cc3").value="120";
  writeRecorderMode(32);
  const modeFrame=sent.at(-1);
  check(modeFrame[6]===32 && modeFrame[11]===0 && modeFrame[17]===65 && modeFrame[21]===1 &&
    modeFrame.slice(22).join(",")==="9,10,16,17,18,19,247","Mode Apply preserves applied profile, latency and switches");
  replyPC("in",0);
  check(pc("profile").value==="2" && pc("cc3").value==="120","Keep unrelated edits");
  pc("mode").value="0";
  writeRecorderMode(33);
  check(sent.at(-1)[6]===33 && sent.at(-1)[21]===0,"Set Breath as default");
  replyPC("in",0);
  pc("profile").value="0";
  const beforeInvalid=sent.length;
  writeRecorder(33);
  check(sent.length===beforeInvalid,"Reject channel mode CC");
  pc("cc3").value="0";
  pc("aux1").value="10";
  pc("aux2").value="9";
  assignments();
  writeRecorder(33);
  const packet=sent.at(-1);
  check(packet.length===29 && packet[10]===12 && packet.slice(19).join(",")==="10,9,0,9,10,16,17,0,19,247","Preserve edits and save all four switches");
  replyPC("in",0);
  pc("profile").value="2";
  pc("mode").value="1";
  pc("touch").value="20";
  pc("profile").listeners.change();
  check(!pc("profile-apply").disabled && !pc("profile-save").disabled,"Profile buttons available");
  pc("profile-apply").listeners.click();
  check(sent.at(-1)[6]===32 && sent.at(-1)[11]===2 && sent.at(-1)[12]===5 && sent.at(-1)[21]===0,"Profile only, no draft edits");
  replyPC("in",2);
  check(pc("touch").value==="20" && pc("mode").value==="1","Keep pending edits");
  pc("profile-save").listeners.click();
  check(sent.at(-1)[6]===33 && sent.at(-1)[11]===2,"Save profile as default");
  replyPC("in",2);
  check(!pc("pending").hidden && pc("pending-text").textContent.includes("play mode") &&
    pc("pending-text").textContent.includes("touch threshold"),"Partial save keeps pending changes");
  pc("apply-all").listeners.click();
  const all=sent.at(-1);
  check(all[6]===32 && all[11]===2 && all[12]===20 && all[21]===1 && all.length===29 &&
    pc("apply-all").disabled,"Apply everything in one temporary write");
  const answerAll=result=>receive({target:{id:"in"},data:Uint8Array.from([...prefix,96,sent.at(-1)[7],80,67,9,result,
    2,result?5:20,82,1,26,8,1,30,2,4,8,0,22,1,247])});
  answerAll(2);
  check(!pc("pending").hidden && !pc("apply-all").disabled &&
    pc("pending-text").textContent.includes("Stop playing"),"Rejected write can be retried");
  pc("apply-all").listeners.click();
  answerAll(0);
  check(pc("pending").hidden,"Confirmed changes clear pending bar");
  // Simulate Chrome suspending the app with a read outstanding.
  pollRecorder();
  recorderLast=lastTick=Date.now()-30000;
  pollRecorder();
  check(!retryRecorder && recorderActive && sent.at(-1)[8]===6,"Resume with a fresh polling window");
  replyPC();
  speakerOn=true;
  pc("touch").value="12";
  pollRecorder();
  recorderLast=Date.now()-4000;
  pollRecorder();
  check(retryRecorder && recorderActive && speakerOn && sent.at(-1)[8]===5 &&
    !pc("panel").hidden,"Missing reply uses short read and keeps speaker");
  const stalledCount=sent.length;
  pollRecorder();
  check(sent.length===stalledCount,"Retry is throttled");
  replyPC("wrong");
  check(retryRecorder,"Unrelated MIDI cannot end recovery");
  replyPC();
  check(!retryRecorder && speakerOn && pc("touch").value==="12" && !pc("link").textContent,
    "Recovery preserves pending edits and audio");
  const writeStart=sent.length;
  writeRecorder(33);
  recorderWrite.started=Date.now()-4000;
  pollRecorder();
  check(!recorderWrite && !pc("save").disabled && pc("result").textContent.includes("No confirmation"),
    "Unconfirmed save unlocks controls");
  writeRecorder(33);
  check(sent.slice(writeStart).filter(m=>m[6]===33).length===1,"No automatic save replay");
  let closes=0,opens=0;
  for(const p of [input,out]){
    p.close=async()=>{closes++;refreshPorts();};
    p.open=async()=>{opens++;refreshPorts();};
  }
  nextProbe=nextReopen=lastPerformance=0;pollRecorder();
  check(!closes,"Do not reopen Bluetooth MIDI ports");
  wifiRecorderPorts.clear();out.name="Pico 2W USB";
  lastPerformance=Date.now();nextProbe=nextReopen=0;
  pollRecorder();
  check(!closes,"Live MIDI protects active ports");
  lastPerformance=nextProbe=nextReopen=0;
  pollRecorder();
  for(let i=0;i<8;i++)await Promise.resolve();
  check(closes===2 && opens===2 && input.onmidimessage===receive && recorderActive,"Reopen selected pair only");
  pollRecorder();replyPC();
  check(!retryRecorder && speakerOn,"Reconnect after soft reopen");
  const normalSend=out.send;
  out.send=()=>{throw new Error("transport busy")};
  pollRecorder();
  check(recorderActive && retryRecorder,"Transient output failure retains recorder selection");
  out.send=normalSend;
  out.state="disconnected";
  refreshPorts();
  const count=sent.length;
  pollRecorder();
  writeRecorder(33);
  check(pc("panel").hidden && !byId("chanter-layout").hidden && sent.length===count,"Disconnect clears recorder controls");
})();
`;
new Function("recorderImages","fetch",setup+source+"\n"+recorderTests)(recorderImages, async path=>({ok:true,text:async()=>recorderImages[path.includes("single")?2:path.includes("Original")?1:0]})).then(()=>console.log("Recorder MIDI tests passed"));
