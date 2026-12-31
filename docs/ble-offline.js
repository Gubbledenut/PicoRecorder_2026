// Direct BLE MIDI for the published Configurator. The instrument-hosted Wi-Fi
// page and the system Web MIDI connection do not depend on this adapter.
"use strict";
const BleMidi = (() => {
  const service="03b80e5a-ede8-4b33-a751-6ce34ec4c700";
  const characteristic="7772e5db-3868-4112-a1a9-f2669d106bf3";

  // Use the minimum ATT payload size. SysEx continuation packets start
  // with the timestamp high byte only. F7 always needs a low timestamp.
  function packets(bytes,ms) {
    if(bytes[0]!==240 || bytes[bytes.length-1]!==247 ||
       bytes.length>128 || bytes.slice(1,-1).some(x=>x<0 || x>127))
      throw new Error("Invalid configuration frame");
    const high=128|((ms>>7)&63), low=128|(ms&127);
    const result=[];
    let part=[high,low,240];
    for(const value of bytes.slice(1,-1)){
      if(part.length===20){result.push(Uint8Array.from(part));part=[high];}
      part.push(value);
    }
    if(part.length>18){result.push(Uint8Array.from(part));part=[high];}
    result.push(Uint8Array.from([...part,low,247]));
    return result;
  }

  function decoder(deliver) {
    let sysex=null;
    return view=>{
      const b=new Uint8Array(view.buffer,view.byteOffset,view.byteLength);
      if(b.length<2 || (b[0]&192)!==128)return;
      let running=0, i=1;
      while(i<b.length){
        if(sysex && b[i]<128){
          if(sysex.length>=127){sysex=null;return;}
          sysex.push(b[i++]);
          continue;
        }
        // A timestamp precedes each explicit status. Repeated channel
        // messages may omit both timestamp and status.
        if(b[i]>=128){
          i++;
          if(i===b.length)return;
          if(b[i]>=128){
            const status=b[i++];
            if(status>=248)continue;
            if(status===247){
              if(sysex){sysex.push(status);deliver(Uint8Array.from(sysex));}
              sysex=null;
              running=0;
              continue;
            }
            sysex=null;
            if(status===240){sysex=[240];running=0;continue;}
            if(status>=240)return;
            running=status;
          }
        }
        if(!running)return;
        const count=(running&224)===192?1:2;
        if(i+count>b.length || b[i]>=128 || (count===2 && b[i+1]>=128))return;
        deliver(Uint8Array.of(running,...b.subarray(i,i+count)));
        i+=count;
      }
    };
  }

  async function open(onLost) {
    const device=await navigator.bluetooth.requestDevice({filters:[{services:[service]}]});
    let pipe,closed=false,queue=Promise.resolve();
    const input={id:"direct-ble",name:device.name||"Bluetooth MIDI",state:"connected"};
    const parse=decoder(data=>input.onmidimessage?.({target:input,data}));
    const incoming=event=>parse(event.target.value);
    function stop(reason){
      if(closed)return;
      closed=true;
      input.state="disconnected";
      device.removeEventListener("gattserverdisconnected",lost);
      pipe?.removeEventListener("characteristicvaluechanged",incoming);
      if(device.gatt.connected)device.gatt.disconnect();
      onLost(reason);
    }
    function lost(){stop("Bluetooth disconnected. Select Connect Bluetooth to reconnect.");}
    device.addEventListener("gattserverdisconnected",lost);
    try {
      const server=await device.gatt.connect();
      const midiService=await server.getPrimaryService(service);
      pipe=await midiService.getCharacteristic(characteristic);
      pipe.addEventListener("characteristicvaluechanged",incoming);
      await pipe.startNotifications();
      if(closed || !device.gatt.connected)throw new Error("Bluetooth disconnected during setup.");
    }catch(error){stop();throw error;}
    const output={...input,send(bytes){
      if(closed)throw new Error("Bluetooth disconnected");
      const frames=packets(bytes,Math.floor(performance.now()));
      queue=queue.then(async()=>{
        for(const frame of frames){
          if(closed)return;
          if(pipe.properties.writeWithoutResponse)await pipe.writeValueWithoutResponse(frame);
          else await pipe.writeValueWithResponse(frame);
        }
      }).catch(()=>stop("Bluetooth write failed. Disconnect other MIDI apps and reconnect."));
    }};
    return {close:()=>stop(),inputs:new Map([[input.id,input]]),outputs:new Map([[output.id,output]])};
  }
  return {open,decoder,packets};
})();

if(typeof module!=="undefined" && module.exports)module.exports=BleMidi;
else (() => {
  const button=document.getElementById("connect-bluetooth");
  if(!button || !window.isSecureContext || !navigator.bluetooth?.requestDevice)return;
  button.hidden=false;
  let direct=null,previous=null;
  function detach(access){
    if(!access)return;
    access.onstatechange=null;
    for(const input of access.inputs.values())input.onmidimessage=null;
  }
  function switchTo(access){
    detach(midi);
    midi=access;
    port.value="";
    if(identification){
      clearTimeout(identification.timer);
      for(const resolve of identification.waiters)resolve();
      identification=undefined;
    }
    identifiedPorts.delete("direct-ble");
    checkedPorts.delete("direct-ble");
    picoPorts.delete("direct-ble");
    wifiRecorderPorts.delete("direct-ble");
    recorderPorts.delete("direct-ble");
    if(midi && midi.outputs.size===1 && playablePorts().length===1){
      midi.onstatechange=refreshPorts;
      ports.hidden=false;
      refreshPorts();
    }else{
      // Clear the old selection even when the system has zero or several ports.
      midi={inputs:new Map(),outputs:new Map()};
      selectDevice("");
      midi=access;
      ports.hidden=!access;
      if(access){access.onstatechange=refreshPorts;refreshPorts();}
    }
  }
  function disconnect(reason){
    if(!direct)return;
    direct=null;
    connect.hidden=false;
    connect.disabled=Boolean(previous);
    button.textContent="Connect Bluetooth";
    switchTo(previous);
    previous=null;
    if(!midi)status.textContent=reason||"Bluetooth disconnected.";
  }
  button.addEventListener("click",async()=>{
    if(direct){direct.close();return;}
    const wasDisabled=connect.disabled;
    connect.disabled=button.disabled=true;
    try{
      const access=await BleMidi.open(disconnect);
      previous=midi?.sysexEnabled?midi:null;
      direct=access;
      connect.hidden=true;
      button.textContent="Disconnect Bluetooth";
      switchTo(direct);
    }catch(error){
      connect.disabled=wasDisabled;
      if(error.name!=="NotFoundError")status.textContent="Could not connect. Allow Bluetooth access, disconnect other MIDI apps and retry. "+error.message;
    }finally{button.disabled=false;}
  });
  window.addEventListener("pagehide",()=>direct?.close());
})();
