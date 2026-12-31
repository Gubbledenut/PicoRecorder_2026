// One mono render stream. The UI supplies precomputed band-limited interpolation
// tables, PCM loops and rate changes. Never allocate buffers in process().
class OpenPipeLoops extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const {loops, filters, taps, phases} = options.processorOptions;
    this.loops = loops;
    this.filters = filters;
    this.taps = taps;
    this.phases = phases;
    this.glide = 1 - Math.exp(-1 / (sampleRate * .002));
    this.softFade = 1 - Math.exp(-1 / (sampleRate * .004));
    this.vibratoStep=2*Math.PI*5.5/sampleRate;
    this.voices = Array.from({length:8}, () => ({
      vibrato:0,depth:0,mod:0,key:null, gain:0, target:0, offset:0, rate:0, speed:0, filter:0, wave:null
    }));
    this.port.onmessage = ({data}) => {
      if (data === null) this.closing = true;
      this.smooth = data?.smooth;
      this.setVoice(0, data?.melody);
      this.setVoice(4, data?.drone);
    };
  }

  setVoice(first, next) {
    // Each part has a current voice and three slots for fading tails.
    let slot = this.voices[first];
    for (let i=first; i<first+4; ++i) {
      const v = this.voices[i];
      if (next && v.key === next.key) slot = v;
      else {
        v.target = 0;
        v.key = null;
        if (slot.key !== next?.key && v.gain < slot.gain) slot = v;
      }
    }
    if (!next) return;
    if (slot.key !== next.key) {
      slot.key = next.key;
      slot.offset = 0;
      slot.gain = 0;
      slot.rate = next.rate;
      slot.wave = this.loops[next.id];
    }
    slot.mod=(next.mod||0)*.01444/127;
    slot.speed = next.rate;
    slot.filter = next.filter;
    slot.target = next.gain;
  }

  process(inputs, outputs) {
    const out = outputs[0][0];
    out.fill(0);
    let active = false;
    const taps = this.taps, phases = this.phases;
    for (let k=0; k<this.voices.length; k++) {
      const v = this.voices[k];
      if (!v.target && v.gain < 1e-6) { v.gain = 0; continue; }
      active = true;
      const fade = this.smooth && k < 4 ? this.softFade : this.glide;
      const pcm = v.wave, span = pcm.length - taps;
      const table = this.filters[v.filter];
      let x = v.offset, rate = v.rate, gain = v.gain;
      for (let i=0; i<out.length; ++i) {
        const pos = Math.floor(x);
        const base = Math.floor((x - pos) * phases + .5) * taps;
        let sample = 0;
        for (let j=0; j<taps; ++j) sample += pcm[pos+j] * table[base+j];
        gain += fade * (v.target - gain);
        rate += this.glide * (v.speed - rate);
        out[i] += gain * sample;
        if(v.mod || v.depth>1e-6){
          v.depth+=this.glide*(v.mod-v.depth);
          x+=rate*(1+v.depth*Math.sin(v.vibrato));
          v.vibrato=(v.vibrato+this.vibratoStep)%(2*Math.PI);
        }else x += rate;
        if (x >= span) x %= span;
      }
      v.rate = rate;
      v.offset = x;
      v.gain = gain;
    }
    if (this.closing && !active) {
      this.port.postMessage("stopped");
      return false;
    }
    return true;
  }
}
registerProcessor("openpipe-loops", OpenPipeLoops);
