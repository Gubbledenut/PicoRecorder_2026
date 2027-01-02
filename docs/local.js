// Local Configurator — predecode one bank at a time. Never read files on note attack.
window.localPlayer=(()=>{
  const el=id=>document.getElementById("lc-"+id);
  const bank=el("bank"), folder=el("folder"), status=el("status"), shift=el("shift");
  let library, ready, epoch=0, voice, decoder;
  const turns=new Map();
  const tuning=el("tuning"), custom=el("custom");
  let hz=440;
  function retune(){
    const manual=tuning.value==="custom";
    el("custom-box").hidden=!manual;
    const next=manual?custom.valueAsNumber:Number(tuning.value);
    if(!Number.isFinite(next) || next<300 || next>600){
      el("tuning-help").textContent="Enter 300–600 Hz. Playing at "+hz+" Hz.";
      return;
    }
    el("tuning-help").textContent="300–600 Hz";
    hz=next;
    try{localStorage.setItem("prc-a4",JSON.stringify([tuning.value,custom.value]));}catch{}
    for(const v of [voice]){
      if(v && v.ctx.state!=="closed")v.src.playbackRate.setTargetAtTime(v.baseRate*hz/440,v.ctx.currentTime,.005);
    }
    if(speakerOn && (recorderActive || deviceState))renderLive();
  }
  try{
    const [choice,value]=JSON.parse(localStorage.getItem("prc-a4")||"[]");
    if(["440","442","415","392","custom"].includes(choice))tuning.value=choice;
    if(Number(value)>=300 && Number(value)<=600)custom.value=value;
  }catch{}
  tuning.onchange=retune;
  custom.oninput=retune;
  retune();
  function stop(v,fast=false,at){
    if(!v || v.ctx.state==="closed")return;
    const t=at ?? v.ctx.currentTime, tail=fast ? (v.recorder ? .012 : .018):Math.min(.22,Math.max(.012,v.release));
    // Anchor the release at the actual attack level, even on a very short note.
    {
      const level=Math.min(1,Math.max(0,(t-v.start)/v.rise));
      v.envelope.gain.cancelScheduledValues(t);
      v.envelope.gain.linearRampToValueAtTime(level,t);
    }
    v.envelope.gain.linearRampToValueAtTime(0,t+tail);
    v.src.stop(t+tail+.005);
  }
  function reset(){
    stop(voice,true);voice=null;
    turns.clear();el("pitch").textContent="";
  }
  // Measure the strongest 100 ms window of each channel once at load time.
  // This excludes silence and quiet tails from the bank-level estimate.
  function measureBuffer(buf){
    const size=Math.round(buf.sampleRate*.1);
    let peak=0, rms=0;
    for(let c=0;c<buf.numberOfChannels;c++){
      const samples=buf.getChannelData(c);
      for(let start=0;start<samples.length;start+=size){
        const end=Math.min(start+size,samples.length);
        let power=0;
        for(let i=start;i<end;i++){
          peak=Math.max(peak,Math.abs(samples[i]));
          power+=samples[i]*samples[i];
        }
        rms=Math.max(rms,Math.sqrt(power/size));
      }
    }
    return {peak,rms};
  }
  const originalGain=db=>.36*10**(Math.min(12,db)/20);
  function matchBank(rows,meters){
    const levels=rows.map(r=>meters.get(r[0]).rms*originalGain(r[5]))
      .filter(x=>x>.0001).sort((a,b)=>a-b);
    if(!levels.length)return 1;
    const mid=Math.floor(levels.length/2);
    const median=(levels[mid]+levels[levels.length-1-mid])/2;
    // Built-in melody banks measure about -16 dBFS RMS at full expression.
    return Math.min(32,.16/median);
  }
  function matchedGain(db,trim,peak){
    return Math.min(originalGain(db)*trim,.68/Math.max(peak,.00001));
  }
  function sound(ctx,n,expr,bend,mod,t=ctx.currentTime){
    // MIDI already carries the physical switches. Apply the local base just once.
    const pitch=recorderActive ? soundingNote(n,offset) : n;
    const rows=ready.rows;
    const dist=r=>Math.max(0,r[2]-pitch,pitch-r[3]);
    const best=rows.reduce((d,r)=>Math.min(d,dist(r)),128);
    const candidates=rows.filter(r=>dist(r)===best);
    const dice=Math.random();
    const options=candidates.filter(r=>r[8]<0 || (dice>=r[8] && dice<r[9]));
    const list=options.length?options:candidates;
    const turn=turns.get(pitch)||0;
    const [id,key,lo,hi,sampleStart,db,attack,release]=list[turn%list.length];
    turns.set(pitch,turn+1);
    const src=ctx.createBufferSource(),g=ctx.createGain(), envelope=ctx.createGain();
    src.buffer=ready.buffers.get(id);
    const baseRate=2**((pitch-key)/12);
    src.playbackRate.value=baseRate*hz/440;
    src.detune.value=100*bend;
    const gain=matchedGain(db,ready.trim,ready.meters.get(id).peak);
    // Keep the attack and release independent of expression updates.
    const recorder=recorderActive;
    g.gain.value=gain*expr;
    envelope.gain.value=0;
    envelope.gain.setValueAtTime(0,t);
    const rise=Math.max(recorder ? .008 : .001,attack);
    envelope.gain.linearRampToValueAtTime(1,t+rise);
    src.connect(envelope).connect(g).connect(ctx.destination);
    const lfo=ctx.createOscillator(), depth=ctx.createGain();
    lfo.frequency.value=5.5;depth.gain.value=25*mod/127;
    lfo.connect(depth).connect(src.detune);lfo.start();
    src.onended=()=>{lfo.stop();envelope.disconnect();g.disconnect();src.disconnect();};
    src.start(t,sampleStart/ready.buffers.get(id).sampleRate);
    el("pitch").textContent=pcNote(pitch)+(pitch!==key?" · shifted from "+pcNote(key):"");
    return {src,g,envelope,recorder,start:t,rise,ctx,n,release,gain,depth,baseRate};
  }
  function chanterShift(){
    if(!deviceState || recorderActive || warblActive || !coverage)return 0;

    const applied=soundState?.selectedTonic;
    return (applied==null || applied===NONE ? coverage.low-presetTonic() : 0)+Number(shift.value);
  }
  // Two computer-only loops share the selected bass timbre and chanter gate.
  const drones=[1,2,3].map(i=>{
    const slider=i===1?droneLevel:el("level"+i);
    const mute=el("mute"+i), choice=el("note"+i), apply=el("apply"+i);
    const d={i,slider,mute,choice,apply,note:null,previous:i===1?35:25};
    if(i>1){
      choice.replaceChildren(new Option("No note",""),...Array.from({length:60},(_,j)=>new Option(noteLabel(j+24),j+24)));
      choice.onchange=()=>{apply.disabled=choice.value===String(d.note??"");};
      apply.onclick=()=>{
        d.note=choice.value===""?null:Number(choice.value);
        d.interval=d.note===null ? null : d.note-droneTonic();
        if(d.note===null)slider.value="0";
        apply.disabled=true;
        renderLive();
      };
      slider.oninput=()=>renderLive();
    }
    mute.onclick=()=>{
      if(Number(slider.value)>0){d.previous=Number(slider.value);slider.value="0";}
      else slider.value=String(d.previous);
      renderLive();
    };
    return d;
  });
  function releaseDrone(d){
    if(d.loop && d.ctx.state!=="closed"){
      const t=d.ctx.currentTime;
      d.loop.gain.gain.cancelAndHoldAtTime(t);
      d.loop.gain.gain.linearRampToValueAtTime(0,t+.014);
      d.loop.source.stop(t+.018);
    }
    d.loop=null;
  }
  function clearDrones(){
    for(const d of drones.slice(1)){
      releaseDrone(d);
      d.note=null;d.choice.value="";d.slider.value="0";d.previous=25;
      d.apply.disabled=true;
    }
    if(window.localPlayer)window.localPlayer.lastBass=undefined;
  }
  function renderDrones(chanter,enabled,b,gate,traverso){
    const master=deviceState?.variantId===15 ? Number(byId("op-master").value)/100 : 1;
    const muted=(deviceState?.buttonFlags??1)!==1;
    const bankData=b===8 && traverso?preview.traverso:preview.samples?.banks[b-3];
    for(const d of drones){
      if(d.i>1 && d.note!==null && soundState?.tonic!=null){
        const next=fitDrone(droneTonic()+d.interval);
        if(next!==d.note){
          if(d.apply.disabled)d.choice.value=String(next);
          d.note=next;
          d.apply.disabled=d.choice.value===String(next);
        }
      }
      const off=d.i>1 && d.note===null;
      const level=muted?0:Number(d.slider.value);
      d.mute.disabled=off || muted;
      d.mute.textContent=level?"Mute":off || muted?"Muted":"Unmute";
      d.mute.setAttribute("aria-label",d.mute.textContent+" "+(d.i===1?"bass drone":"drone "+d.i));
      if(d.i===1)continue;
      d.slider.disabled=off || muted;
      el("value"+d.i).textContent=level+"%";
      const ctx=preview.context;
      if(!chanter || !enabled || !gate || !level || off || !ctx || !bankData?.drone){
        releaseDrone(d);continue;
      }
      const pitch=d.note+12*Math.log2(hz/440);
      const gain=.085*level/35*master;
      if(!d.loop || d.ctx!==ctx || d.pcm!==bankData.drone){
        releaseDrone(d);
        d.loop=preview.playVoice(bankData.drone,pitch,gain,bankData.droneRootHz,true);
        d.ctx=ctx;d.pcm=bankData.drone;
      }else{
        if(d.pitch!==pitch)preview.tuneVoice(d.loop.source,pitch,d.loop.rootHz);
        if(d.gain!==gain)d.loop.gain.gain.setTargetAtTime(gain,ctx.currentTime,.008);
      }
      d.pitch=pitch;d.gain=gain;
    }
  }
  function update(enabled,b,n,drone,gate,level,...args){
    const chanter=!!deviceState && !recorderActive && !warblActive;
    renderDrones(chanter,enabled,b,gate??(n!==null),args[0]);
    if((!recorderActive && !chanter) || bank.value==="builtin"){
      if(voice)reset();
      if(recorderActive && n!==null)n=soundingNote(n,offset);
      // Both playback engines
      // already track changes to bend (semitones) and drone pitch.
      if((recorderActive || chanter) && hz!==440){
        const offset=12*Math.log2(hz/440);
        args[2]=(args[2]??0)+offset;
        if(gate)drone+=offset;
      }
      return preview.update(enabled,b,n,drone,gate,level,...args);
    }
    if(chanter){
      // Keep the existing drone, including its on/off gate and volume.
      preview.update(enabled,b,null,drone+12*Math.log2(hz/440),!!gate,level,args[0]);
    }
    const ctx=preview.context;
    if(!enabled || n===null || !ctx || !ready){
      if(voice){stop(voice,!enabled);voice=null;el("pitch").textContent="";}
      return;
    }
    let [,expr=1,bend=0,,smooth,mod=0]=args;
    if(chanter)expr*=Number(el("melody").value)/100;
    if(!voice || voice.n!==n || voice.ctx!==ctx){
      const t=ctx.currentTime;
      stop(voice,true,voice?.ctx===ctx ? t : undefined);
      voice=sound(ctx,n,expr,bend,mod,t);
    }else{
      voice.g.gain.setTargetAtTime(voice.gain*expr,ctx.currentTime,.008);
      voice.src.detune.setTargetAtTime(100*bend,ctx.currentTime,.004);
      voice.depth.gain.setTargetAtTime(25*mod/127,ctx.currentTime,.012);
    }
  }
  // Only the local audio and its displays move. MIDI 60 is the low C fingering.
  let offset=5, coverage=null, restorePitch=null;
  let basePitch=65, chanter=false, recorderDelta=0, chanterDelta=0;
  function chanterMode(active){
    if(chanter===active)return;
    chanter=active;
    if(!library)return;
    restorePitch=chanter?chanterDelta:recorderDelta;
    syncPitch(false);
  }
  function originNote(){return chanter ? coverage?.low??60 : basePitch;}
  function bankCoverage(rows){
    const mapped=new Set(), native=new Set();
    let low=127, high=0;
    for(const [,root,lo,hi] of rows){
      if(root>=lo && root<=hi)native.add(root);
      for(let n=Math.max(0,lo);n<=Math.min(127,hi);n++){
        mapped.add(n);
        low=Math.min(low,n);
        high=Math.max(high,n);
      }
    }
    return {low,high,native,mapped,gaps:high-low+1-mapped.size};
  }
  function hardwarePitch(){
    return recorderActive ? (recorderShift ?? 0) : 0;
  }
  // Keep option values relative to the bank. Only their displayed pitch follows the recorder.
  function refreshPitch(){
    if(!library)return;
    const hardware=hardwarePitch(), low=originNote();
    const signed=n=>n>0?"+"+n:n<0?"−"+Math.abs(n):"0";
    for(const option of shift.options){
      const local=Number(option.value), total=local+hardware;
      const label=local===0 && !hardware ? "Auto" : signed(total);
      option.textContent=label+" "+pcNote(soundingNote(low,total));
    }
    const detail=el("hardware");
    detail.hidden=!hardware;
    detail.textContent=hardware ? "Recorder "+signed(hardware)+" · Local "+(Number(shift.value)?signed(Number(shift.value)):"Auto") : "";
    for(const btn of el("presets").querySelectorAll("[data-base]")){
      btn.setAttribute("aria-pressed",String(Number(btn.dataset.base)===basePitch));
    }
  }
  function syncPitch(redraw=true){
    const selected=bank.value==="" ? null : library.banks[Number(bank.value)];
    coverage=selected?bankCoverage(selected.rows):null;
    const low=originNote();
    const range=el("range");
    range.hidden=!coverage;
    if(coverage){
      const {low,high,native,mapped,gaps}=coverage;
      range.textContent=selected.label+" · "+pcNote(low)+"–"+pcNote(high)+" · "+
        mapped.size+" mapped notes · "+native.size+" recorded pitches"+
        (gaps?" · "+gaps+" unmapped inside range":"");
    }
    if(redraw && deviceState && !recorderActive && !warblActive){
      clearLiveImage(chartImage);
      render();
    }
    chartOffset=undefined;
    const delta=restorePitch ?? Number(shift.value);
    restorePitch=null;
    const choices=[];
    for(let i=24;i>=-24;i--){
      if(low+i<0 || low+i>127)continue;
      choices.push(new Option("",String(i)));
    }
    shift.replaceChildren(...choices);
    shift.value=String(delta);
    if(!shift.value)shift.value="0";
    if(chanter)chanterDelta=Number(shift.value);
    else recorderDelta=Number(shift.value);
    offset=chanter?0:basePitch-60+recorderDelta;
    shift.disabled=chanter && bank.value==="builtin";
    refreshPitch();
    if(recorderActive){
      if(recorderProfile!==undefined)renderRecorderChart(recorderProfile,recorderMask,chartPressure);
      else updatePitches();
    }
  }
  function remember(){
    localStorage.setItem("prc-choice",JSON.stringify([library.folders[folder.value],bank.selectedOptions[0]?.textContent,shift.value,chanter?"relative-pitch":"preset-"+basePitch]));
  }
  async function load(){
    reset();cancelRelease();const token=++epoch;ready=null;
    if((recorderActive || deviceState) && preview.context)preview.update(false,8,null,0,false,0,true);
    el("presets").disabled=false;
    const builtin=bank.value==="builtin";
    document.querySelector('label[for="pc-bank"]').textContent=builtin?"Sample set":"Built-in set (inactive)";
    el("level").hidden=builtin;
    pc("bank").disabled=!builtin;
    pc("mix").disabled=pc("drone").disabled=!builtin;
    syncPitch();
    remember();
    if(builtin){status.textContent="Bressan Alto · A440 is the default. Connect your recorder and turn on Speaker to play.";if(recorderActive)playRecorder();return;}
    const selected=bank.value==="" ? null : library.banks[Number(bank.value)];
    if(!selected){status.textContent="No playable banks here. Choose another folder.";return;}
    const source=library.list[selected.folder];
    const {rows}=selected;
    const ids=[...new Set(rows.map(r=>r[0]))];
    const buffers=new Map(), meters=new Map();
    decoder??=new OfflineAudioContext(2,1,48000);
    let count=0;
    async function worker(){
      while(ids.length && token===epoch){
        const id=ids.pop(),buf=await decoder.decodeAudioData(await MobileBanks.audio(id));
        if(token!==epoch)return;
        meters.set(id,measureBuffer(buf));
        buffers.set(id,buf);
        status.textContent="Loading "+buffers.size+" of "+count+" recordings…";
      }
    }
    count=ids.length;
    status.textContent="Loading recordings…";
    try{
      if(source.dir && await source.dir.queryPermission({mode:"read"})!=="granted")
        throw Error("Permission required");
      await Promise.all(Array.from({length:2},worker));
      if(token!==epoch)return;
      const trim=matchBank(rows,meters);
      ready={rows,buffers,trim,meters};
      const db=(trim>=1?"+":"")+(20*Math.log10(trim)).toFixed(1);

      status.textContent=count+" recordings ready · Bank gain "+db+" dB. Amber note names use pitch-shifted samples.";
      if(speakerOn && (recorderActive || deviceState))renderLive();
    }catch{
      if(token===epoch){++epoch;status.textContent=source.dir?"Check the folder and audio format, then choose Reconnect / rescan.":"Could not decode this bank. Check file format and folder access.";}
    }
  }
  function choose(label){
    bank.replaceChildren();
    const i=Number(folder.value);
    const linked=!!library.list[i]?.dir;
    el("rescan").hidden=!linked;
    el("remove").textContent=linked?"Unlink folder":"Remove bank";
    el("remove").disabled=i<0;
    if(i<0)bank.add(new Option("Built-in sets","builtin"));
    library.banks.forEach((b,j)=>{if(b.folder===i)bank.add(new Option(b.label,j));});
    const pick=[...bank.options].find(o=>o.textContent===label);
    if(pick)bank.value=pick.value;
    load();
  }
  async function refresh(action,files){
    el("manage").disabled=true;
    el("message").textContent="Reading device library…";
    let target;
    try{
      if(action==="add" || action==="session")target=await MobileBanks.add(files,{session:action==="session"});
      if(action==="link" || action==="rescan")target=await MobileBanks.link(action==="rescan"?library.list[folder.value]:null);
      if(target===false){el("message").textContent="";return}
      if(action==="remove" && !await MobileBanks.remove(library.list[folder.value])){el("message").textContent="";return}
      library=await MobileBanks.catalog();
      const [path,label,s,mode]=JSON.parse(localStorage.getItem("prc-choice")||"[]");
      folder.replaceChildren(new Option("Configurator sounds",-1));
      library.folders.forEach((p,i)=>folder.add(new Option(p,i)));
      const index=library.folders.indexOf(path);
      folder.value=target?library.list.findIndex(item=>item.id===target):index;
      if(action==="library" && mode==="relative-pitch" && index>=0)chanterDelta=Number(s)||0;
      restorePitch=action==="rescan"?Number(shift.value):chanter ? chanterDelta : action==="library" && mode==="preset-65" && index>=0 ? Number(s) : 0;
      el("message").textContent=library.warnings.join(" · ");
      choose(action==="add"?"Alto · Sustain":label||"Alto · Sustain");
    }catch(e){
      el("message").textContent=e.name==="AbortError"?"":"Library: "+e.message;
      if(action==="link" && ["NotSupportedError","SecurityError","DataCloneError"].includes(e.name))sessionPicker();
      if(!library){library={folders:[],banks:[],list:[]};folder.replaceChildren(new Option("Configurator sounds",-1));choose()}
    }finally{el("manage").disabled=false}
  }
  folder.onchange=()=>{shift.value="0";choose("Alto · Sustain");};
  bank.onchange=()=>{shift.value="0";load();};
  shift.onchange=()=>{reset();syncPitch();remember();if(recorderActive)playRecorder();};
  const sessionInput=document.getElementById("pick-session");
  function sessionPicker(){
    const folderOK="webkitdirectory" in sessionInput;
    if(folderOK)sessionInput.webkitdirectory=true;
    el("link").textContent=folderOK?"Use folder for session":"Use files for session";
    el("access").textContent="Read originals without saving audio copies. Select again when you reopen the app.";
    el("link").onclick=()=>sessionInput.click();
    sessionInput.onchange=()=>{
      const files=Array.from(sessionInput.files);sessionInput.value="";
      if(files.length)refresh("session",files);
    };
  }
  el("link").hidden=false;
  el("rescan").onclick=()=>refresh("rescan");
  if(typeof window.showDirectoryPicker==="function"){
    el("access").textContent="Link a folder to play its originals without copying audio. Reconnect or rescan after editing files.";
    el("link").onclick=()=>refresh("link");
  }else sessionPicker();
  for(const [btn,id] of [["add","pick-files"],["scan","pick-folder"]]){
    const picker=document.getElementById(id);
    if(btn==="scan" && !("webkitdirectory" in picker))el(btn).hidden=true;
    el(btn).onclick=()=>picker.click();
    picker.onchange=()=>{const f=Array.from(picker.files);picker.value="";if(f.length)refresh("add",f)};
  }
  el("remove").onclick=()=>refresh("remove");
  for(const btn of el("presets").querySelectorAll("[data-base]")){
    btn.onclick=()=>{
      if(chanter || !library)return;
      basePitch=Number(btn.dataset.base);
      shift.value="0";
      shift.onchange();
    };
  }
  el("melody").oninput=()=>{
    el("percent").textContent=el("melody").value+"%";
    if(deviceState && !recorderActive)renderLive();
  };
  refresh("library");
  return {update,reset,clearDrones,chanterShift,chanterMode,refreshPitch,get offset(){return offset;},get coverage(){return coverage;}};
})();
