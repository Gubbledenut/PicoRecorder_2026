// Original OpenPipe by Xulio Coira / OpenPipe Labs; see project README for credits.
// Browser playback uses the firmware's PCM loops; see the project README for credits.
class ChanterPreview {
  async loadSamples() {
    const load = path => fetch(new URL(path, document.baseURI))
      .then(response => {
        if (!response.ok) throw new Error(tr("Could not load the sample banks."));
        return response.json();
      });
    this.loading ??= Promise.all([
      load("preview-samples.json"), load("traverso-1740.json"), load("bressan-a440.json"),
    ]).then(([samples, traverso, bressan]) => {
      this.samples = samples;
      this.fingerings = [];
      this.traverso = {
        notes: traverso.notes.map(({note, pcm, rootHz}) => {
          // These specific recordings contain 16 and 32 cycles, not the tagged eight.
          if (note === 58 && pcm.length === 1493) rootHz = 16 * samples.sampleRate / pcm.length;
          if (note === 60 && pcm.length === 1329) rootHz = 32 * samples.sampleRate / pcm.length;
          return [note, pcm, rootHz];
        }),
        drone: traverso.drone.pcm,
        droneRootHz: traverso.drone.rootHz,
      };
      // The Bressan bank contains melody loops only. Share the optional Traverso drone.
      this.bressan = {...this.traverso, notes:bressan.notes};
    }).catch(error => {
      this.loading = undefined;
      throw error;
    });
    await this.loading;
  }

  async start(rate = 0) {
    if (this.context && this.requestedRate === rate) {
      await Promise.all([this.context.resume(), this.loadSamples()]);
    } else {
      // A context's rendering rate is fixed at creation. Keep the current
      // player intact until the browser accepts and starts the replacement.
      const next = rate ? new AudioContext({sampleRate:rate}) : new AudioContext();
      try {
        await Promise.all([next.resume(), this.loadSamples()]);
      } catch (error) {
        next.close?.().catch(()=>{});
        throw error;
      }
      const old = this.context;
      if (old) {
        this.stopVoice(this.chanter);
        this.stopVoice(this.drone);
        if (this.processor) {
          this.processor.onprocessorerror = null;
          this.processor.port.postMessage(null);
        }
        setTimeout(()=>old.close().catch(()=>{}), 40);
      }
      this.context = next;
      this.requestedRate = rate;
      this.moduleReady = this.processor = this.lastFrame = null;
      this.chanter = this.drone = this.noteKey = this.droneBank = null;
    }
    if (this.wantEnhanced) await this.chooseEngine(true);
  }

  // Build periodic padding and normalized windowed-sinc kernels once, off
  // the audio thread. Each successive filter covers another quarter octave.
  prepareLoops() {
    if (this.loopData) return this.loopData;
    const taps = 24, phases = 128, loops = [];
    this.loopIds = new Map();
    const add = pcm => {
      if (this.loopIds.has(pcm)) return;
      this.loopIds.set(pcm,loops.length);
      const size = pcm.length;
      loops.push(Float32Array.from({length:size+taps}, (_,i) =>
        pcm[((i - taps/2 + 1) % size + size) % size] / 32768));
    };
    for (const bank of [...this.samples.banks,this.traverso,this.bressan]) {
      for (const [,pcm] of bank.notes) add(pcm);
      add(bank.drone);
    }
    const filters = Array.from({length:17}, (_,index) => {
      const cutoff = 2 ** (-index / 4);
      const table = new Float32Array((phases+1)*taps);
      for (let phase=0; phase<=phases; ++phase) {
        const base = phase*taps;
        let total = 0;
        for (let j=0; j<taps; ++j) {
          const x = j - taps/2 + 1 - phase/phases;
          const angle = Math.PI*x;
          const window = .5 + .5*Math.cos(2*angle/taps);
          const weight = window * (x===0 ? cutoff : Math.sin(cutoff*angle)/angle);
          table[base+j] = weight;
          total += weight;
        }
        for (let j=0; j<taps; ++j) table[base+j] /= total;
      }
      return table;
    });
    return this.loopData = {loops, filters, taps, phases};
  }

  async chooseEngine(enhanced) {
    this.wantEnhanced = enhanced;
    if (!enhanced) {
      const old = this.processor;
      this.processor = null;
      if (old) {
        old.port.onmessage = () => { old.disconnect(); old.port.close(); };
        old.port.postMessage(null);
      }
      return;
    }
    if (!this.context || !this.samples || this.processor) return;
    try {
      this.moduleReady ??= this.context.audioWorklet.addModule(
        new URL("loop-engine.js?v=1.15.5",document.baseURI));
      await this.moduleReady;
      if (!this.wantEnhanced || this.processor) return;
      const node = new AudioWorkletNode(this.context,"openpipe-loops",{
        numberOfInputs:0, numberOfOutputs:1, outputChannelCount:[1],
        processorOptions:this.prepareLoops()
      });
      node.onprocessorerror = () => {
        node.disconnect();
        if (node === this.processor) {
          this.processor = null;
          this.wantEnhanced = false;
          this.onFallback?.();
        }
      };
      node.connect(this.context.destination);
      this.stopVoice(this.chanter);
      this.stopVoice(this.drone);
      this.chanter = this.drone = this.noteKey = this.droneBank = null;
      this.lastFrame = undefined;
      this.processor = node;
    } catch (error) {
      console.warn("Enhanced audio unavailable",error);
      this.moduleReady = null;
      this.wantEnhanced = false;
      this.onFallback?.();
    }
  }

  loopVoice(key, pcm, root, note, gain) {
    const frequency = 440 * 2 ** ((note-69)/12);
    const rate = frequency * (root ? this.samples.sampleRate/root : pcm.length) / this.context.sampleRate;
    const filter = Math.min(16, Math.max(0, Math.ceil(4*Math.log2(rate))));
    return {key, id:this.loopIds.get(pcm), gain, rate, filter};
  }

  nearest(bank,note) {
    return bank.notes.reduce((nearest, sample) =>
      Math.abs(sample[0] - note) < Math.abs(nearest[0] - note) ? sample : nearest);
  }

  stopVoice(voice) {
    if (!voice) return;
    const time = this.context.currentTime;
    if(voice.lfo)voice.lfo.stop(time+.020);
    if (voice.smooth) {
      const param = voice.gain.gain;
      if (param.cancelAndHoldAtTime) param.cancelAndHoldAtTime(time);
      else {
        const level = param.value;
        param.cancelScheduledValues(time);
        param.setValueAtTime(level, time);
      }
      param.linearRampToValueAtTime(0, time + 0.012);
    } else voice.gain.gain.setTargetAtTime(0, time, 0.003);
    voice.source.stop(time + 0.018);
  }

  tuneVoice(source, note, rootHz) {
    const frequency = 440 * 2 ** ((note - 69) / 12);
    source.playbackRate.setValueAtTime(rootHz ? frequency / rootHz : frequency * source.buffer.duration,
      this.context.currentTime);
  }

  playVoice(pcm, note, gain, rootHz, smooth = false) {
    const context = this.context;
    if (smooth && !this.buffers) this.buffers = new WeakMap();
    let buffer = smooth && this.buffers.get(pcm);
    if (!buffer) {
      buffer = context.createBuffer(1, pcm.length, this.samples.sampleRate);
      buffer.copyToChannel(Float32Array.from(pcm, value => value / 32768), 0);
      if (smooth) this.buffers.set(pcm, buffer);
    }
    const source = context.createBufferSource();
    source.buffer = buffer;
    source.loop = true;
    this.tuneVoice(source, note, rootHz);
    const volume = context.createGain();
    volume.gain.setValueAtTime(0, context.currentTime);
    volume.gain.linearRampToValueAtTime(gain, context.currentTime + (smooth ? 0.012 : 0.008));
    source.connect(volume).connect(context.destination);
    source.start();
    return {source, gain: volume, rootHz, smooth};
  }

  update(enabled, bankId, note, droneNote, touchOn, droneLevel = 35, useTraverso = false, expression = 1, bend = 0, melodyLevel = 0.27, smooth = false, mod = 0) {
    const bank = bankId === 9 ? this.bressan : bankId === 8 && useTraverso ? this.traverso : this.samples?.banks[bankId - 3];
    const bankKey = bankId === 8 && useTraverso ? "traverso" : bankId;
    const playing = enabled && bank && note !== null;
    const noteKey = playing ? bankKey + ":" + note : "";
    const dronePlaying = enabled && bank && (touchOn ?? playing);
    const droneBank = dronePlaying ? bankKey : null;
    const droneGain = 0.085 * droneLevel / 35;
    const melodyGain = melodyLevel * expression * (smooth ? 10 ** (-6 / 20) : 1);
    if (this.processor) {
      const state = [noteKey,droneBank,droneNote,droneGain,melodyGain,bend,smooth,mod];
      if (this.lastFrame && state.every((v,i)=>v===this.lastFrame[i])) return;
      this.lastFrame = state;
      let melody = null, drone = null;
      if (playing) {
        const [,pcm,root] = this.nearest(bank,note);
        melody = this.loopVoice(noteKey,pcm,root,note+bend,melodyGain);
        melody.mod=mod;
      }
      if (dronePlaying) drone = this.loopVoice(droneBank,bank.drone,bank.droneRootHz,droneNote,droneGain);
      this.processor.port.postMessage({melody,drone,smooth});
      return;
    }
    if (noteKey !== this.noteKey) {
      this.stopVoice(this.chanter);
      this.chanter = null;
      if (playing) {
        const [, pcm, rootHz] = this.nearest(bank,note);
        this.chanter = this.playVoice(pcm, note, melodyGain, rootHz, smooth);
      }
      this.noteKey = noteKey;
    }
    if (this.chanter && mod && !this.chanter.lfo) {
      const v=this.chanter;
      v.lfo=this.context.createOscillator();v.lfo.frequency.value=5.5;
      v.depth=this.context.createGain();v.depth.gain.value=0;
      v.lfo.connect(v.depth).connect(v.source.detune);v.lfo.start();
    }
    if (this.chanter?.depth && this.chanter.mod!==mod) {
      this.chanter.depth.gain.setTargetAtTime(25*mod/127,this.context.currentTime,.012);
      this.chanter.mod=mod;
    }
    if (this.chanter) this.chanter.smooth = smooth;
    if (this.chanter && (this.chanter.bend ?? 0) !== bend) {
      this.tuneVoice(this.chanter.source, note + bend, this.chanter.rootHz);
      this.chanter.bend = bend;
    }
    if (this.chanter && this.chanter.level !== melodyGain) {
      if (this.chanter.level !== undefined)
        this.chanter.gain.gain.setTargetAtTime(melodyGain, this.context.currentTime, 0.006);
      this.chanter.level = melodyGain;
    }
    if (droneBank !== this.droneBank) {
      this.stopVoice(this.drone);
      this.drone = dronePlaying ? this.playVoice(bank.drone, droneNote, droneGain, bank.droneRootHz) : null;
      this.droneBank = droneBank;
    } else if (this.drone) {
      if (droneNote !== this.droneNote) this.tuneVoice(this.drone.source, droneNote, this.drone.rootHz);
      if (droneGain !== this.droneGain) {
        this.drone.gain.gain.setTargetAtTime(droneGain, this.context.currentTime, 0.008);
      }
    }
    this.droneNote = droneNote;
    this.droneGain = droneGain;
  }
}
