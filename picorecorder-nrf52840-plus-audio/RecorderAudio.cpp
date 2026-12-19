// PicoRecorder nRF52840 Plus. TLV320 setup adapted from OpenPipe 2026.
// Traverso recordings by Itai Weissman, Dgtal Revival, used with permission.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_TLV320DAC3100.h>
#include <atomic>
#include <initializer_list>
#include <math.h>
#include "RecorderAudio.h"

namespace {
struct AudioSample { const int16_t *pcm; uint32_t frames; float rootHz; };
struct ChanterSample { AudioSample audio; uint8_t midiNote; };
struct AudioBank { const ChanterSample *chanter; size_t chanterCount; const AudioSample *drone; };
#include "TraversoSamples.h"

// Use an exact integer hardware divisor, resampling the 44.1 kHz loops.
constexpr float fs = 32000000.0f / 8 / 96;
constexpr unsigned frames = 96;
uint32_t dma[2][frames] = {};
uint8_t nextBlock = 1;
struct Tuning { const AudioSample *sample; uint32_t step; };
Tuning pitch[128];
std::atomic<uint32_t> target{0};
Adafruit_TLV320DAC3100 codec;

void tune() {
  for (int n=0; n<128; ++n) {
    auto best = &traversoNotes[0];
    for (const auto &s : traversoNotes)
      if (abs(n-int(s.midiNote)) < abs(n-int(best->midiNote))) best=&s;
    const auto &sample = best->audio;
    // These recordings contain 16 and 32 cycles respectively.
    float root = sample.rootHz;
    if (best->midiNote==58) root=16*44100.f/sample.frames;
    if (best->midiNote==60) root=32*44100.f/sample.frames;
    float hz=440.f*powf(2.f,(n-69)/12.f);
    pitch[n]={&sample,uint32_t(65536.f*hz*44100.f/(fs*root)+0.5f)};
  }
}

// No floating point, allocation, MIDI, filesystem or I2C work inside the ISR.
void fillBlock(uint32_t *dst) {
  static uint32_t phase=0;
  static int gain=0, last=0;
  static uint8_t active=60;
  const uint32_t cmd=target.load(std::memory_order_relaxed);
  const int requested=cmd>>8;
  const uint8_t note=cmd&127;
  if (requested && note!=active) {
    active=note;
    phase=0;
  }
  const Tuning &t=pitch[active];
  const AudioSample &s=*t.sample;
  const uint32_t end=s.frames<<16;
  for (unsigned j=0;j<frames;j++) {
    int delta=requested-gain;
    gain+=abs(delta)<64 ? delta : delta/64;
    const unsigned i=phase>>16;
    int a=s.pcm[i], b=s.pcm[i+1==s.frames?0:i+1];
    int value=a+((b-a)*int((phase>>8)&255))/256;
    phase+=t.step;
    if(phase>=end) phase-=end;
    int out=(value*gain)/32768;
    // Smooth discontinuities at a change of sample.
    last+=(out-last)*3/4;
    if (!gain) last=0;
    dst[j]=uint32_t(uint16_t(last))*0x10001u;
  }
}
void startClock() {
  for (uint8_t pin : {D11,D12,D13}) pinMode(pin,OUTPUT);
  NRF_I2S->PSEL.SDOUT=digitalPinToPinName(D11);
  NRF_I2S->PSEL.SCK=digitalPinToPinName(D12);
  NRF_I2S->PSEL.LRCK=digitalPinToPinName(D13);
  NRF_I2S->PSEL.MCK=0xffffffff;
  NRF_I2S->PSEL.SDIN=0xffffffff;
  NRF_I2S->CONFIG.MODE=I2S_CONFIG_MODE_MODE_Master;
  NRF_I2S->CONFIG.FORMAT=I2S_CONFIG_FORMAT_FORMAT_I2S;
  NRF_I2S->CONFIG.ALIGN=I2S_CONFIG_ALIGN_ALIGN_Left;
  NRF_I2S->CONFIG.SWIDTH=I2S_CONFIG_SWIDTH_SWIDTH_16Bit;
  NRF_I2S->CONFIG.CHANNELS=I2S_CONFIG_CHANNELS_CHANNELS_Stereo;
  NRF_I2S->CONFIG.MCKEN=1;
  NRF_I2S->CONFIG.MCKFREQ=I2S_CONFIG_MCKFREQ_MCKFREQ_32MDIV8;
  NRF_I2S->CONFIG.RATIO=I2S_CONFIG_RATIO_RATIO_96X;
  NRF_I2S->CONFIG.RXEN=0;
  NRF_I2S->CONFIG.TXEN=1;
  NRF_I2S->RXTXD.MAXCNT=frames;
  NRF_I2S->TXD.PTR=uint32_t(dma[0]);
  NRF_I2S->EVENTS_TXPTRUPD=0;
  NRF_I2S->INTENSET=I2S_INTENSET_TXPTRUPD_Msk;
  NVIC_ClearPendingIRQ(I2S_IRQn);
  NVIC_SetPriority(I2S_IRQn,6);
  NVIC_EnableIRQ(I2S_IRQn);
  NRF_I2S->ENABLE=1;
  NRF_I2S->TASKS_START=1;
}
}

extern "C" void I2S_IRQHandler(void) {
  if (!NRF_I2S->EVENTS_TXPTRUPD) return;
  NRF_I2S->EVENTS_TXPTRUPD=0;
  uint32_t *next=dma[nextBlock];
  nextBlock^=1;
  fillBlock(next);
  __DMB();
  NRF_I2S->TXD.PTR=uint32_t(next);
}

void setRecorderAudio(int note,int breath) {
  uint32_t cmd=0;
  if(note>=0 && note<128 && breath>0)
    cmd=(uint32_t(min(breath,127)*200)<<8)|uint32_t(note);
  target.store(cmd,std::memory_order_relaxed);
}

bool beginRecorderAudio(bool speaker,int levelDb) {
  digitalWrite(D9,HIGH);
  delay(12);
  Wire.beginTransmission(0x18);
  if (Wire.endTransmission()!=0 || !codec.begin()) return false;
  tune();
  startClock();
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
  digitalWrite(D9,LOW);
  NRF_I2S->INTENCLR=I2S_INTENSET_TXPTRUPD_Msk;
  NVIC_DisableIRQ(I2S_IRQn);
  NRF_I2S->TASKS_STOP=1;
  return false;
}
