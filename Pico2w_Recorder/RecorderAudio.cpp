// PicoDisplay - Raspberry Pi Pico 2 W. TLV320 setup adapted from OpenPipe 2026.
// Traverso recordings by Itai Weissman, Dgtal Revival, used with permission.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_TLV320DAC3100.h>
#include <I2S.h>
#include <initializer_list>
#include <math.h>
#include "RecorderAudio.h"

namespace {
struct AudioSample { const int16_t *pcm; uint32_t frames; float rootHz; };
struct ChanterSample { AudioSample audio; uint8_t midiNote; };
struct AudioBank { const ChanterSample *chanter; size_t chanterCount; const AudioSample *drone; };
#include "TraversoSamples.h"

// Audio uses the RP2350 PIO peripheral and DMA. One 32-bit stereo frame per word.
constexpr float fs=44100.f;
constexpr unsigned frames=64;
I2S bus(OUTPUT,16,18);

bool running=false;
struct Tuning { const AudioSample *sample; uint32_t step; };
Tuning pitch[128];

Adafruit_TLV320DAC3100 codec;

float sampleRoot(const ChanterSample &entry) {
  // The two lowest recordings contain 16 and 32 complete cycles.
  if (entry.midiNote==58) return 16*fs/entry.audio.frames;
  if (entry.midiNote==60) return 32*fs/entry.audio.frames;
  return entry.audio.rootHz;
}

void tune() {
  for (int n=0; n<128; ++n) {
    auto best = &traversoNotes[0];
    for (const auto &s : traversoNotes)
      if (abs(n-int(s.midiNote)) < abs(n-int(best->midiNote))) best=&s;
    const auto &sample = best->audio;
    float root = sampleRoot(*best);
    float hz=440.f*powf(2.f,(n-69)/12.f);
    pitch[n]={&sample,uint32_t(65536.f*hz*44100.f/(fs*root)+0.5f)};
  }
}

// Each voice has its own phase and gain envelope. Reserve half the
// signed output range for each voice so even unison cannot clip.
struct Voice {
  int active=60, gain=0, requested=0, last=0;
  uint32_t phase=0;

  void set(int note, int level) {
    requested = note>=0 && note<128 ? level : 0;
    if (requested && active!=note) {
      active=note;
      phase=0;
    }
  }

  int next(float ratio=1.f) {
    if (!requested && !gain) return 0;
    const auto &t=pitch[active];
    const auto &s=*t.sample;
    int delta=requested-gain;
    gain+=abs(delta)<64 ? delta : delta/64;
    const unsigned i=phase>>16;
    int a=s.pcm[i], b=s.pcm[i+1==s.frames?0:i+1];
    int value=a+((b-a)*int((phase>>8)&255))/256;
    phase+=uint32_t(t.step*ratio);
    const uint32_t end=s.frames<<16;
    while(phase>=end) phase-=end;
    int out=(value*gain)/32768;
    last+=(out-last)*3/4;
    if (!gain) last=0;
    return last;
  }
};
Voice melody, held;

float bendTarget=1,modTarget=0;
void fillBlock(uint32_t *dst) {
  static float phase=0,ratio=1;
  const float target=bendTarget*(1.f+modTarget*sinf(phase));
  phase+=6.2831853f*5.5f*frames/fs;
  if(phase>6.2831853f)phase-=6.2831853f;
  const float inc=(target-ratio)/frames;
  for (unsigned j=0;j<frames;j++) {
    ratio+=inc;
    const int mixed=melody.next(ratio)+held.next();
    dst[j]=uint32_t(uint16_t(mixed))*0x10001u;
  }
}
}

const int16_t *recorderSample(unsigned index, uint32_t &count, int &midi, float &root) {
  if (index >= traverso.chanterCount) return nullptr;
  const auto &entry = traversoNotes[index];
  count = entry.audio.frames;
  midi = entry.midiNote;
  root = sampleRoot(entry);
  return entry.audio.pcm;
}

void serviceRecorderAudio() {
  if (!running) return;
  static uint32_t block[frames];
  for (int i=0;i<4 && bus.availableForWrite()>=int(sizeof block);i++) {
    fillBlock(block);
    bus.write(reinterpret_cast<const uint8_t*>(block),sizeof block);
  }
}

void setRecorderAudio(int note, int breath, int heldNote, int droneLevel, int master) {
  // Both pot values are 0..1024. The held voice survives breath release.
  melody.set(note,(constrain(breath,0,127)*128*master+512)/1024);
  held.set(heldNote,(droneLevel*16*master+512)/1024);
}

bool beginRecorderAudio(bool speaker,int levelDb) {
  pinMode(19,OUTPUT);
  digitalWrite(19,LOW);
  delay(5);
  digitalWrite(19,HIGH);
  delay(12);
  Wire.beginTransmission(0x18);
  if (Wire.endTransmission()!=0 || !codec.begin()) return false;
  tune();
  if (!bus.setBCLK(16) || !bus.setDOUT(18) || !bus.setBitsPerSample(16) || !bus.setBuffers(4,frames) || !bus.begin(44100)) return false;
  running=true;
  serviceRecorderAudio();
  delay(10);
  // BCK = 32 * Fs. PLL x64, then divide by 8 * 2 * 128 to obtain Fs.
  bool ok = codec.reset()
      && codec.setCodecInterface(TLV320DAC3100_FORMAT_I2S, TLV320DAC3100_DATA_LEN_16)
      && codec.setCodecClockInput(TLV320DAC3100_CODEC_CLKIN_PLL)
      && codec.setPLLClockInput(TLV320DAC3100_PLL_CLKIN_BCLK)
      && codec.setPLLValues(1, 2, 32, 0)
      && codec.setNDAC(true, 8) && codec.setMDAC(true, 2) && codec.setDOSR(128)
      && codec.powerPLL(true)
      && codec.setDACDataPath(true, true, TLV320_DAC_PATH_NORMAL,
                              TLV320_DAC_PATH_NORMAL, TLV320_VOLUME_STEP_1SAMPLE)
      && codec.configureAnalogInputs(TLV320_DAC_ROUTE_MIXER, TLV320_DAC_ROUTE_MIXER,
                                     false, false, false, false)
      && codec.setChannelVolume(false,levelDb) && codec.setChannelVolume(true,levelDb);
  if (ok && speaker) {
    ok=codec.enableSpeaker(true) && codec.configureSPK_PGA(TLV320_SPK_GAIN_6DB,true)
        && codec.setSPKVolume(true,0);
  } else if (ok) {
    ok=codec.enableSpeaker(false)
        && codec.configureHeadphoneDriver(true,true,TLV320_HP_COMMON_1_35V,false)
        && codec.configureHPL_PGA(0,true) && codec.configureHPR_PGA(0,true)
        && codec.setHPLVolume(true,0) && codec.setHPRVolume(true,0);
  }
  if(ok && codec.setDACVolumeControl(false,false,TLV320_VOL_INDEPENDENT)) return true;
  digitalWrite(19,LOW);
  running=false;
  bus.end();
  return false;
}

void setRecorderEffects(int bend,int span,int mod){
  static int last=0;
  if(last!=bend*span){
    last=bend*span;
    bendTarget=exp2f(last/(8192.f*12));
  }
  modTarget=mod*(.01444f/127);
}
