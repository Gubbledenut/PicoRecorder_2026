// PicoDisplay - Raspberry Pi Pico 2 W. TLV320 setup adapted from OpenPipe 2026.
// Bressan Alto A440. See ATTRIBUTION.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_TLV320DAC3100.h>
#include <I2S.h>
#include <initializer_list>
#include <math.h>
#include "RecorderAudio.h"

namespace {
struct AudioSample { const int16_t *pcm; uint32_t frames; float rootHz; uint32_t loopStart; };
struct ChanterSample { AudioSample audio; uint8_t midiNote; };
#include "BressanSamples.h"

// Audio uses the RP2350 PIO peripheral and DMA. One 32-bit stereo frame per word.
constexpr float fs=44100.f;
constexpr unsigned frames=64;
I2S bus(OUTPUT,16,18);

bool running=false;
struct Tuning { const AudioSample *sample; uint32_t step; };
Tuning pitch[128];

Adafruit_TLV320DAC3100 codec;

float sampleRoot(const ChanterSample &entry) {
  return entry.audio.rootHz;
}

void tune() {
  for (int n=0; n<128; ++n) {
    auto best = &bressanNotes[0];
    for (const auto &s : bressanNotes)
      if (abs(n-int(s.midiNote)) < abs(n-int(best->midiNote))) best=&s;
    const auto &sample = best->audio;
    float root = sampleRoot(*best);
    float hz=440.f*powf(2.f,(n-69)/12.f);
    pitch[n]={&sample,uint32_t(65536.f*hz*44100.f/(fs*root)+0.5f)};
  }
}

// The first traversal includes the recorded attack. Subsequent passes
// wrap only the crossfaded sustain. Keep a separate outgoing voice.
struct Voice {
  int active=60, gain=0, requested=0;
  uint32_t phase=0;
  unsigned attack=0,release=0;
  int next(float ratio=1.f){
    if(!requested && !release)return 0;
    const auto &t=pitch[active];
    const auto &s=*t.sample;
    unsigned i=phase>>16;
    int a=s.pcm[i], b=s.pcm[i+1==s.frames?s.loopStart:i+1];
    int value=a+((b-a)*int((phase>>8)&255))/256;
    phase+=uint32_t(t.step*ratio);
    while(phase>=(s.frames<<16))phase-=(s.frames-s.loopStart)<<16;
    if(release)return (value*gain/32768)*int(release--)/529;
    gain+=(requested-gain)/64;
    if(attack<353)++attack;
    return (value*gain/32768)*int(attack)/353;
  }
};
Voice melody,tail;
void setMelody(int note,int level){
  if(note<0 || note>127)level=0;
  if(melody.requested && (!level || note!=melody.active)){
    tail=melody;
    tail.gain=tail.gain*int(tail.attack)/353;
    tail.requested=0;
    tail.release=529;
    melody=Voice{};
  }
  if(level){
    if(!melody.requested){melody.active=note;melody.gain=level;}
    melody.requested=level;
  }
}

float bendTarget=1,modTarget=0;
void fillBlock(uint32_t *dst) {
  static float phase=0,ratio=1;
  const float target=bendTarget*(1.f+modTarget*sinf(phase));
  phase+=6.2831853f*5.5f*frames/fs;
  if(phase>6.2831853f)phase-=6.2831853f;
  const float inc=(target-ratio)/frames;
  for (unsigned j=0;j<frames;j++) {
    ratio+=inc;
    const int mixed=melody.next(ratio)+tail.next(ratio);
    dst[j]=uint32_t(uint16_t(mixed))*0x10001u;
  }
}
}

const int16_t *recorderSample(unsigned index, uint32_t &count, int &midi, float &root) {
  if (index >= sizeof(bressanNotes)/sizeof(*bressanNotes)) return nullptr;
  const auto &entry = bressanNotes[index];
  count = entry.audio.frames-entry.audio.loopStart;
  midi = entry.midiNote;
  root = sampleRoot(entry);
  return entry.audio.pcm+entry.audio.loopStart;
}

void serviceRecorderAudio() {
  if (!running) return;
  static uint32_t block[frames];
  for (int i=0;i<4 && bus.availableForWrite()>=int(sizeof block);i++) {
    fillBlock(block);
    bus.write(reinterpret_cast<const uint8_t*>(block),sizeof block);
  }
}

void setRecorderAudio(int note,int breath,int master) {
  setMelody(note,(constrain(breath,0,127)*128*master+512)/1024);
}

static const char *dacStage="off";
const char *recorderAudioStatus() { return dacStage; }

bool beginRecorderAudio(bool speaker,int levelDb) {
  dacStage="I2C1 pins failed";
  pinMode(19,OUTPUT);
  digitalWrite(19,LOW);
  delay(5);
  digitalWrite(19,HIGH);
  delay(12);
  // Dedicated I2C1. Keep sensor traffic on Wire (GP4/GP5).
  if (!Wire1.setSDA(2) || !Wire1.setSCL(3)) return false;
  Wire1.begin();
  Wire1.setClock(100000);
  Wire1.setTimeout(15,true);
  // Retry only the address probe, before any audio resources are allocated.
  for (int attempt=0; attempt<3; ++attempt) {
    delay(20);
    const bool sda=gpio_get(2), scl=gpio_get(3);
    if (!sda || !scl) {
      dacStage=!sda && !scl ? "SDA+SCL low" : !sda ? "SDA GP2 low" : "SCL GP3 low";
    } else {
      Wire1.clearTimeoutFlag();
      Wire1.beginTransmission(0x18);
      const int result=Wire1.endTransmission();
      if (result==0) break;
      dacStage=Wire1.getTimeoutFlag() || result==5 ? "I2C1 timeout" :
               result==2 ? "0x18 no ACK" : "0x18 probe error";
    }
    if (attempt==2) return false;
  }
  dacStage="codec begin failed";
  if (!codec.begin(0x18,&Wire1)) return false;
  dacStage="I2S setup failed";
  tune();
  if (!bus.setBCLK(16) || !bus.setDOUT(18) || !bus.setBitsPerSample(16) || !bus.setBuffers(4,frames) || !bus.begin(44100)) return false;
  running=true;
  serviceRecorderAudio();
  delay(10);
  // BCK = 32 * Fs. PLL x64, then divide by 8 * 2 * 128 to obtain Fs.
  dacStage="codec reset failed";
  bool ok = codec.reset();
  if (ok) dacStage="clock setup failed";
  ok = ok
      && codec.setCodecInterface(TLV320DAC3100_FORMAT_I2S, TLV320DAC3100_DATA_LEN_16)
      && codec.setCodecClockInput(TLV320DAC3100_CODEC_CLKIN_PLL)
      && codec.setPLLClockInput(TLV320DAC3100_PLL_CLKIN_BCLK)
      && codec.setPLLValues(1, 2, 32, 0)
      && codec.setNDAC(true, 8) && codec.setMDAC(true, 2) && codec.setDOSR(128)
      && codec.powerPLL(true);
  if (ok) dacStage="routing failed";
  ok = ok
      && codec.setDACDataPath(true, true, TLV320_DAC_PATH_NORMAL,
                              TLV320_DAC_PATH_NORMAL, TLV320_VOLUME_STEP_1SAMPLE)
      && codec.configureAnalogInputs(TLV320_DAC_ROUTE_MIXER, TLV320_DAC_ROUTE_MIXER,
                                     false, false, false, false)
      && codec.setChannelVolume(false,levelDb) && codec.setChannelVolume(true,levelDb);
  if (ok && speaker) {
    dacStage="speaker failed";
    ok=codec.enableSpeaker(true) && codec.configureSPK_PGA(TLV320_SPK_GAIN_6DB,true)
        && codec.setSPKVolume(true,0);
  } else if (ok) {
    dacStage="headphones failed";
    ok=codec.enableSpeaker(false)
        && codec.configureHeadphoneDriver(true,true,TLV320_HP_COMMON_1_35V,false)
        && codec.configureHPL_PGA(0,true) && codec.configureHPR_PGA(0,true)
        && codec.setHPLVolume(true,0) && codec.setHPRVolume(true,0);
  }
  if (ok) {
    dacStage="unmute failed";
    if (codec.setDACVolumeControl(false,false,TLV320_VOL_INDEPENDENT)) {
      dacStage="ready";
      return true;
    }
  }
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
