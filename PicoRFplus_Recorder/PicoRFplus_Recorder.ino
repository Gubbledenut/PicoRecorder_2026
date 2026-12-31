/*
 * PicoRFplus_Recorder v16.7 | Seeed XIAO nRF52840 Plus | USB MIDI + BLE MIDI
 * Adapted from Picocorder v11. OpenPipe PC9 settings, PC10 monitor and PC11 play mode.
 * Original Teensycorder © 2020 Michael Koopman, KOOP Instruments
 * https://www.koopinstruments.com/instrument-projects/teensycorder
 * Original sketch licensed under the GNU GPL, version 3 or any later version.
 * SPDX-License-Identifier: GPL-3.0-or-later
 * See LICENSE for terms and disclaimer of warranty.
 *

 * Seeed nRF52 Boards 1.1.13, S140 7.3.0. See README.md for libraries.
 * Open Wiring.h in the Arduino tab list for wiring and switch assignments.
 */
// Optional MPU6050, ICM-20689 or BNO055 shares D4/D5 with the MPR121. Auto-detected.
// Calibrate and enable in Configurator 26.2.53. No joystick required.
// Select before compiling. Both sensors require the divider in Wiring.h.
// 2 = XGZP6847A, 5 V, 0-5 kPa, 0.5-4.5 V output (default).
// 1 = MPX5010GP, 5 V, 0-10 kPa. Use Touch in Configurator if no sensor.
#define PRESSURE_SENSOR 2

// 0 = original switch wiring, no joystick (default).
// 1 = move D2 row to D11 and D3 row to D12 BEFORE attaching stick.
// X to A2, Y to A3. Use 3V3 and GND. See Wiring.h.
// Calibrate and enable in Configurator 26.2.53 or later.
#define USE_JOYSTICK 0
#if USE_JOYSTICK != 0 && USE_JOYSTICK != 1
#error "Choose 0 or 1 for USE_JOYSTICK"
#endif
#include <Arduino.h>
#if !defined(ARDUINO_Seeed_XIAO_nRF52840_Plus)
#error "Select Seeed XIAO nRF52840 Plus in Seeed nRF52 Boards."
#endif
#include <Wire.h>
#include <Adafruit_MPR121.h>
#include <Adafruit_TinyUSB.h>
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>
#include "BleMidi.h"



// ============================================================================
// CUSTOM AUXILIARY BUTTON CONFIGURATION (SW7 & SW8)
// ============================================================================
// SW5 to SW8 are programmable on channel 1. Modes 9 and 10 are momentary CC and MIDI Panic.
//   0 = AUX_DISABLED        (Button does nothing)
//   1 = AUX_PITCH_BEND_UP   (Momentary Pitch Bend Up while held; returns to 0 on release)
//   2 = AUX_PITCH_BEND_DOWN (Momentary Pitch Bend Down while held; returns to 0 on release)
//   3 = AUX_SUSTAIN         (Momentary Sustain Pedal CC 64 while held)
//   4 = AUX_MODULATION      (Momentary Modulation Wheel / Vibrato CC 1 while held)
//   5 = AUX_PORTAMENTO      (Toggle Portamento / Glide On-Off CC 65 on each press)
//   6 = AUX_DRONE_HOLD      (Toggle Drone Hold: freezes current note playing until pressed again)
//   7 = AUX_PROGRAM_NEXT    (Step to Next MIDI Program / Instrument Patch +1)
//   8 = AUX_PROGRAM_PREV    (Step to Previous MIDI Program / Instrument Patch -1)

#define AUX_DISABLED        0
#define AUX_PITCH_BEND_UP   1
#define AUX_PITCH_BEND_DOWN 2
#define AUX_SUSTAIN         3
#define AUX_MODULATION      4
#define AUX_PORTAMENTO      5
#define AUX_DRONE_HOLD      6
#define AUX_PROGRAM_NEXT    7
#define AUX_PROGRAM_PREV    8

// >>> SELECT YOUR DESIRED ACTIONS FOR SW7 (AUX 1) AND SW8 (AUX 2) HERE <<<
int AUX1_MODE = AUX_PITCH_BEND_DOWN; // Lower Set - Bottom Left  (SW7)
int AUX2_MODE = AUX_MODULATION;      // Lower Set - Bottom Right (SW8)

// Tuning values for Aux actions:
const int PITCH_BEND_AMOUNT = 4096; // Range: 0 to 8191 (4096 = half of full bend wheel range)
const int MOD_WHEEL_AMOUNT  = 90;   // Range: 0 to 127 (CC 1 vibrato depth when held)
// ============================================================================

// --- USB MIDI ---
Adafruit_USBD_MIDI usbMidi;
bool usbMidiReady = false;
bool padsReady = false;

// --- MPR121 Software Self-Calibrating Touch Setup ---
// Sensor calibration in Configurator overrides the defaults in SensorSettings.h.
constexpr bool ENABLE_PAD_LOG=false; // Serial Monitor, 115200
Adafruit_MPR121 cap = Adafruit_MPR121();
#define I2C_SDA_PIN D4
#define I2C_SCL_PIN D5

// 12-bit ADC with a 3.6 V reference. Pico 2 W thresholds scaled by 3.3/3.6.
#define PRESSURE_PIN A0
#if PRESSURE_SENSOR == 2
constexpr int defaultOnset = 403, defaultFull = 1467;
#elif PRESSURE_SENSOR == 1
constexpr int defaultOnset = 193, defaultFull = 963;
#else
#error "Choose PRESSURE_SENSOR 1 (MPX5010GP) or 2 (XGZP6847A)"
#endif
int BREATH_THRESHOLD = defaultOnset;
int BREATH_MAX = defaultFull;
const int SMOOTH_SAMPLES   = 3;
int breathReadings[SMOOTH_SAMPLES];
int readIndex = 0;
long breathTotal = 0;

// Set separateReset to false for legacy 3x3 wiring. See Wiring.h.
constexpr char firmwareVersion[] = "XIAO nRF52840 Plus recorder v16.7";
constexpr bool separateReset = true;
// Row-major switch IDs also define the bit order in the OpenPipe monitor.
enum ButtonId {
  BTN_UP_TL, BTN_UP_TR, BTN_UP_BL,
  BTN_UP_BR, BTN_LOW_TL, BTN_LOW_TR,
  BTN_LOW_BL, BTN_LOW_BR, BTN_META
};
constexpr uint8_t rowPins[] = {D1, USE_JOYSTICK ? D11 : D2, USE_JOYSTICK ? D12 : D3, D8};
constexpr uint8_t colPins[] = {D6, D7, D8};
constexpr int matrixRows = separateReset ? 4 : 3;
constexpr int matrixCols = separateReset ? 2 : 3;
static_assert(matrixRows * matrixCols + separateReset == 9, "Check switch count");
static_assert(D0 == PRESSURE_PIN && D4 == I2C_SDA_PIN && D5 == I2C_SCL_PIN,
              "Unexpected XIAO pin map");
uint16_t scanButtons() {
  uint16_t mask = 0;
  for (int row = 0; row < matrixRows; ++row) {
    // Keep inactive rows high impedance. Only sink current through the selected row.
    digitalWrite(rowPins[row], LOW);
    pinMode(rowPins[row], OUTPUT);
    delayMicroseconds(20);
    for (int col = 0; col < matrixCols; ++col)
      if (digitalRead(colPins[col]) == LOW) mask |= 1u << (matrixCols*row + col);
    pinMode(rowPins[row], INPUT);
  }
  if (separateReset && digitalRead(D10) == LOW) mask |= 1u << BTN_META;
  return mask;
}

bool lastButtonState[9] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};

// --- MIDI & Instrument State ---
constexpr uint8_t midiChannel = 1;
int baseNote        = 60; // C4 (Tenor/Soprano transposition via octave buttons)
int transpose       = 0;
int currentNote     = -1;
bool isBlowing      = false;
int lastCC2         = -1;
uint8_t currentProgram = 0;
bool portamentoOn   = false;
bool droneActive    = false;
int droneNote       = -1;

// Bitmask helpers for MPR121 channels (0..11)
// Bit 0:ThumbL, 1:ThumbR, 2:F1, 3:F2, 4:F3, 5:F4, 6:F5, 7:F6L, 8:F6R, 9:F7L, 10:F7R, 11:Bell
#define THUMBL (1 << 0)
#define THUMBR (1 << 1)
#define F1     (1 << 2)
#define F2     (1 << 3)
#define F3     (1 << 4)
#define F4     (1 << 5)
#define F5     (1 << 6)
#define F6L    (1 << 7)
#define F6R    (1 << 8)
#define F7L    (1 << 9)
#define F7R    (1 << 10)
#define BELL   (1 << 11)

#define F6_BOTH (F6L | F6R)
#define F7_BOTH (F7L | F7R)
#define THUMB_BOTH (THUMBL | THUMBR)

// Baroque Recorder Fingering Lookup Table (Semitone offset from baseNote C)
struct Fingering {
  uint16_t mask;
  int8_t semitone;
};

const Fingering fingeringTable[] = {
  // Low Register (Both Thumbs Covered)
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5 | F6_BOTH | F7_BOTH | BELL, -1 }, // B3 (Bell key)
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5 | F6_BOTH | F7_BOTH,         0 }, // C4
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5 | F6_BOTH | F7L,             1 }, // C#4
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5 | F6_BOTH | F7R,             1 }, // C#4 (alt)
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5 | F6_BOTH,                   2 }, // D4
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5 | F6L,                       3 }, // D#4
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5 | F6R,                       3 }, // D#4 (alt)
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F5,                             4 }, // E4
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F6_BOTH | F7_BOTH,              5 }, // F4 (Baroque)
  { THUMB_BOTH | F1 | F2 | F3 | F4 | F6_BOTH,                        6 }, // F#4
  { THUMB_BOTH | F1 | F2 | F3,                                       7 }, // G4
  { THUMB_BOTH | F1 | F2 | F4 | F5 | F6L,                            8 }, // G#4
  { THUMB_BOTH | F1 | F2,                                            9 }, // A4
  { THUMB_BOTH | F1 | F3 | F4,                                      10 }, // A#4
  { THUMB_BOTH | F1,                                                11 }, // B4
  { THUMB_BOTH | F2,                                                12 }, // C5
  { F2,                                                             13 }, // C#5 (Thumb open)
  { THUMBL | F2,                                                    13 }, // C#5 (Half-thumb)
  { THUMB_BOTH, 13 }, // C#5 alternative: only ELE0 and ELE1 covered
  { F2 | F3 | F4 | F5 | F6_BOTH,                                    14 }, // D5 (Thumb open)

  // Upper Register (Half-Thumb: THUMBL covered, THUMBR open)
  { THUMBL | F1 | F2 | F3 | F4 | F5,                                16 }, // E5
  { THUMBL | F1 | F2 | F3 | F4 | F6_BOTH,                           17 }, // F5
  { THUMBL | F1 | F2 | F3 | F5,                                     18 }, // F#5
  { THUMBL | F1 | F2 | F3,                                          19 }, // G5
  { THUMBL | F1 | F2 | F4,                                          20 }, // G#5
  { THUMBL | F1 | F2,                                               21 }, // A5
  { THUMBL | F1 | F2 | F4 | F5 | F6_BOTH,                           22 }, // A#5
  { THUMBL | F1 | F2 | F4 | F5,                                     23 }, // B5
  { THUMBL | F1 | F4 | F5,                                          24 }, // C6
  { THUMBL | F1 | F3 | F4 | F6_BOTH | F7_BOTH,                      25 }, // C#6
  { THUMBL | F1 | F3 | F4 | F6_BOTH,                                26 }, // D6
};

// Michael Koopman, Teensycorder (2020), GPLv3. Reversed for ELE0-first wiring.
const Fingering teensyTable[] = {
  {0xFFF, -1},
  {0x7FF, 0},
  {0x3FF, 1},
  {0x1FF, 2},
  {0x0FF, 3},
  {0x07F, 4},
  {0x7BF, 5},
  {0x1DF, 6},
  {0x01F, 7},
  {0x0EF, 8},
  {0x00F, 9},
  {0x1D7, 10},
  {0x037, 10},
  {0x01B, 11},
  {0x007, 11},
  {0x00B, 12},
  {0x00C, 13},
  {THUMB_BOTH, 13}, // C#5 alternative: only ELE0 and ELE1 covered
  {0x7FC, 14},
  {0x008, 14},
  {0x1FC, 15},
  {0x1F8, 15},
  {0x07D, 16},
  {0x1BD, 17},
  {0x05D, 18},
  {0x01D, 19},
  {0x02D, 20},
  {0x00D, 21},
  {0x1CD, 22},
  {0x06D, 23},
  {0x065, 24},
  {0x9B5, 25},
  {0x1B5, 26},
  {0x1D9, 27},
  {0x019, 27},
  {0x9D9, 28},
  {0x86D, 29},
  {0x875, 29},
  {0x075, 30},
  {0x025, 31},
};

// Single Hole Recorder, adapted from Michael Koopman's Teensycorder.
// Holes 6 and 7 each accept either pad or both. Thumb pads remain independent.
// Hole 5 distinguishes G#5 (open) from B5 (closed).
struct SingleFingering { uint16_t closed, either; int8_t semitone; };
// Hole 7 can support the little finger except where it distinguishes notes.
const SingleFingering singleTable[] = {
  {0xFFF, 0x000, -1}, // B3
  {0x7FF, 0x000,  0}, // C4
  {0x9FF, 0x000,  1}, // C#4
  {0x1FF, 0x000,  2}, // D4
  {0x87F, 0x600,  3}, // D#4
  {0x07F, 0x600,  4}, // E4
  {0x7BF, 0x000,  5}, // F4
  {0x1DF, 0x600,  6}, // F#4
  {0x01F, 0x600,  7}, // G4
  {0x06F, 0x780,  8}, // G#4
  {0x00F, 0x600,  9}, // A4
  {0x1D7, 0x600, 10}, // A#4
  {0x017, 0x660, 10}, // A#4
  {0x01B, 0x600, 11}, // B4
  {0x007, 0x600, 11}, // B4
  {0x00B, 0x600, 12}, // C5
  {0x003, 0x600, 13}, // C#5
  {0x00C, 0x600, 13}, // C#5
  {0x7FC, 0x000, 14}, // D5
  {0x008, 0x600, 14}, // D5
  {0x1F8, 0x004, 15}, // D#5
  {0x07D, 0x600, 16}, // E5
  {0x1BD, 0x600, 17}, // F5
  {0x05D, 0x780, 18}, // F#5
  {0x01D, 0x600, 19}, // G5
  {0x02D, 0x600, 20}, // G#5
  {0x00D, 0x600, 21}, // A5
  {0x1CD, 0x600, 22}, // A#5
  {0x06D, 0x600, 23}, // B5
  {0x065, 0x600, 24}, // C6
  {0x9B5, 0x600, 25}, // C#6
  {0x1B5, 0x600, 26}, // D6
  {0x019, 0x7C0, 27}, // D#6
  {0x9D9, 0x600, 28}, // E6
  {0x86D, 0x600, 29}, // F6
  {0x875, 0x600, 29}, // F6
  {0x075, 0x600, 30}, // F#6
  {0x025, 0x600, 31}, // G6
};

const int NUM_FINGERINGS = sizeof(fingeringTable) / sizeof(fingeringTable[0]);

// --- USB MIDI helpers ---
void sendMessage(uint8_t type, uint8_t a, uint8_t b) {
  const uint8_t status = type | (midiChannel - 1);
  uint8_t packet[4] = {uint8_t(type >> 4), status, a, b};
  if (usbMidiReady && TinyUSBDevice.mounted()) usbMidi.writePacket(packet);
  if (bleMidiSubscribed()) sendBleMidi(status,a,b);
}
void sendRecorderNoteOn(uint8_t n,uint8_t v) { sendMessage(0x90,n,v); }
void sendRecorderNoteOff(uint8_t n) { sendMessage(0x80,n,0); }
uint8_t modWheel=0;
int flutterBend=0;
int currentBend=0,manualBend=0,motionBend=0;
uint8_t manualCC[128]={};
int motionCC[128]={};
void sendRecorderCC(uint8_t cc,uint8_t v) {
  manualCC[cc]=v;
  if(cc==7||cc==11)v=(int(v)*(127+motionCC[cc])+63)/127;
  else if(motionCC[cc]>v)v=motionCC[cc];
  if(cc==1)modWheel=v;
  sendMessage(0xb0,cc,v); }
void sendRecorderProgramChange(uint8_t p) { sendMessage(0xc0,p,0); }
void sendRecorderPitchBend(int offset) {
  manualBend=offset;
  int v=constrain(8192+offset+motionBend+flutterBend,0,16383);
  currentBend=v-8192;
  sendMessage(0xe0,v&127,v>>7);
}

void replyFrame(bool ble,const uint8_t *d,size_t n) {
  if (ble) { sendBleMidiSysEx(d,n); return; }
  if (!usbMidiReady) return;
  while (n) {
    uint8_t packet[4]={uint8_t(n>3 ? 4 : 4+n),0,0,0};
    size_t count=n>3 ? 3 : n;
    memcpy(packet+1,d,count);
    if (!usbMidi.writePacket(packet)) return;
    d+=count;
    n-=count;
  }
}

// Separate settings record. Never format a nonblank filesystem on mount failure.
bool storageReady=false;
using namespace Adafruit_LittleFS_Namespace;
bool mountStorage() {
  if (InternalFS.Adafruit_LittleFS::begin()) return true;
  // Seeed nRF52 1.1.13 S140 internal LittleFS region.
  auto flash=reinterpret_cast<const volatile uint32_t *>(0xED000);
  for(size_t i=0;i<7*4096/4;i++) if(flash[i]!=UINT32_MAX) return false;
  return InternalFS.format() && InternalFS.Adafruit_LittleFS::begin();
}
// Only the local file gains a sensor byte. Legacy files were MPX5010GP.
constexpr size_t recordSize = 20;
bool readRecord(const char *path,uint8_t *bytes) {
  if(!storageReady) return false;
  File f(InternalFS);
  if(!f.open(path,FILE_O_READ)) return false;
  const size_t n=f.size();
  bytes[19] = 1;
  bool ok = (n==12 || n==19 || n==recordSize) && f.read(bytes,n)==n &&
            (bytes[1]==12 ? n>=19 : n==12);
  f.close();
  return ok;
}
bool saveRecord(const uint8_t *data) {
  if(!storageReady) return false;
  File f(InternalFS);
  if(!f.open("/rec.tmp",FILE_O_WRITE)) return false;
  bool ok=f.truncate(0) && f.seek(0) && f.write(data,recordSize)==recordSize;
  f.flush(); f.close();
  uint8_t check[recordSize]={};
  return ok && readRecord("/rec.tmp",check) && !memcmp(data,check,recordSize)
    && InternalFS.rename("/rec.tmp","/rec.bin");
}

// Keep hands clear while the MPR121 establishes its baseline.
bool touchOnly = false;  // PC9 and factory defaults use breath.
// Fingering time equivalents at 44.1 kHz. These are timing presets, not audio buffers.
constexpr int sampleCounts[]={32,48,64,128,256};
constexpr int legacyMs[]={1,1,2,3,6};
constexpr uint32_t responseUs(int i){return (sampleCounts[i]*1000000u+22050u)/44100u;}
int responseIndex=2;
// Tags 64..68 distinguish presets from legacy 0..30 ms values.
int decodeResponse(int v){
  if(v>=64 && v<=68)return v-64;
  return v==0?0:v==1?1:v==2?2:v<=4?3:4;
}
int touchLevel=5, graceMs=30, profile=0;
int rest[12], drops[12];
uint16_t activePads = 0;

#include "SensorSettings.h"
int noiseTrim[12]={};
int padTrigger(int i){
  return constrain(touchLevel+(Sensors::cfg[i]-20)+(Sensors::cfg[12]?noiseTrim[i]:0),3,40);
}
struct TouchFilter {
  uint8_t count[12] = {};
  uint32_t lowSince[12] = {};
  uint32_t lastGood = 0;
  bool valid = false;

  uint16_t update(uint16_t mask, const int *signal, uint32_t now) {
    lastGood=now;
    valid=true;
    // In Touch mode loss of the last contact bypasses the note filter.
    // Dropping one of T + 1 can also create a valid neighbouring note.
    // Time these lifts from the first low scan, independent of I2C speed.
    const bool sparse = touchOnly && isBlowing && mask && !(mask & ~0x000f);
    for(int i=0;i<12;i++){
      const uint16_t bit=1u<<i;
      const int level=signal[i];
      const int threshold=padTrigger(i);
      const int release=max(0,threshold-(i<2?Sensors::cfg[13]:2));
      if(mask & bit){
        // A clean lift takes two low scans. Allow marginal contacts
        // more recovery time, but always release on sustained low input.
        if(level>release) count[i]=0;
        else {
          if (!count[i]) lowSince[i]=now;
          if (count[i]<4) ++count[i];
          const bool clean = level<=release-2 || level<=0;
          uint32_t guardUs = sparse ? (clean ? 7000u : 11000u) : 0u;
          if(i<2 && guardUs<Sensors::cfg[14]*1000u) guardUs=Sensors::cfg[14]*1000u;
          if (count[i] >= (clean ? 2 : 4) && uint32_t(now-lowSince[i]) >= guardUs) {
            mask &= ~bit;
            count[i]=0;
          }
        }
      }else if(level<threshold) count[i]=0;
      else if(level>=threshold+3 || ++count[i]>=2){
        mask |= bit;
        count[i]=0;
      }
    }
    return mask;
  }

  uint16_t failed(uint16_t mask,uint32_t now){
    if(valid && uint32_t(now-lastGood)<6000u) return mask;
    *this=TouchFilter{};
    return 0;
  }
};
TouchFilter padFilter;

int padSignal(uint8_t i) {
  return (int)cap.baselineData(i) - (int)cap.filteredData(i);
}

uint32_t touchClock=100000;
bool readBlock(uint8_t reg, uint8_t *data, uint8_t count) {
  Wire.beginTransmission(0x5A);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)0x5A, count) != count) return false;
  for (int i = 0; i < count; ++i) data[i] = Wire.read();
  return true;
}

uint16_t readPads() {
  uint8_t filtered[24], baseline[12];
  if (!readBlock(MPR121_FILTDATA_0L, filtered, 24) ||
      !readBlock(MPR121_BASELINE_0, baseline, 12)) {
    touchClock=100000; Wire.setClock(touchClock); // Fall back for longer wiring.
    activePads=padFilter.failed(activePads,micros());
    return activePads;
  }
  for (int i = 0; i < 12; ++i) {
    int value = filtered[2*i] | (filtered[2*i+1] << 8);
    drops[i] = (baseline[i] << 2) - value - rest[i];
  }
  activePads=padFilter.update(activePads,drops,micros());
  return activePads;
}

// Arm only after a valid resting pressure. A railed ADC must never play a note.
// Keep saved thresholds absolute, including when the XIAO is powered on mid-breath.
bool breathArmed = false;
int restSamples = 0;
bool breathGate(int pressure) {
  if (pressure >= 3740 || pressure <= 0) {
    breathArmed = false;
    restSamples = 0;
    return false;
  }
  if (!breathArmed) {
    restSamples = pressure <= BREATH_THRESHOLD ? restSamples + 1 : 0;
    if (restSamples >= 12) breathArmed = true;
    return false;
  }
  return pressure > BREATH_THRESHOLD;
}

void calibrateTouchPads() {
  breathArmed = false;
  restSamples = 0;
  padsReady = false;
  padFilter = TouchFilter{};
  activePads = 0;
  isBlowing = false;
  if (!cap.begin(0x5A, &Wire, 5, 3)) return;
  touchClock=400000; Wire.setClock(touchClock);
  delay(1200);
  int sums[12] = {}, peak[12] = {};
  for (int sample = 0; sample < 32; ++sample) {
    for (int i = 0; i < 12; ++i) {
      const int v=padSignal(i);
      sums[i]+=v;
      if(!sample || v>peak[i]) peak[i]=v;
    }
    delay(10);
  }
  for (int i = 0; i < 12; ++i)
    rest[i] = (sums[i] + (sums[i] < 0 ? -16 : 16)) / 32;
  // Raise a noisy pad by at most two counts, independent of the saved global level.
  for(int i=0;i<12;i++) noiseTrim[i]=constrain(peak[i]-rest[i]-3,0,2);
  padsReady = true;
}

int lastPressure = 0;
int unpack14(const uint8_t *p) { return p[0] + 128*p[1]; }
// PC12 adds two actions and four controller numbers after the PC11 mode.
uint8_t panicHeld = 0;
constexpr uint8_t AUX_CC = 9;
uint8_t auxExtra[6] = {0,0,16,17,18,19};
bool validExtra(const uint8_t *p) {
  return p[0]<=10 && p[1]<=10 && p[2]<120 && p[3]<120 && p[4]<120 && p[5]<120;
}
bool validConfig(const uint8_t *p, bool extended) {
  return p[0]<=2 && p[1]>=3 && p[1]<=40 && unpack14(p+2)>=1 &&
    unpack14(p+2)<unpack14(p+4) && unpack14(p+4)<=3739 &&
    (p[6]<=30 || (p[6]>=64 && p[6]<=68)) && p[7]>=(p[6]<=30?p[6]:legacyMs[p[6]-64])+4 && p[7]<=120 && p[8]<=(extended?10:8) && p[9]<=(extended?10:8);
}
void applyConfig(const uint8_t *p) {
  profile=p[0]; touchLevel=p[1]; BREATH_THRESHOLD=unpack14(p+2);
  BREATH_MAX=unpack14(p+4); responseIndex=decodeResponse(p[6]);
  graceMs=max(int(p[7]),legacyMs[responseIndex]+4);
  AUX1_MODE=p[8]; AUX2_MODE=p[9];
}

// OpenPipe GET discovery. Private PC9 writes cannot be mistaken for chanter commands.
// Keep short taps visible between 125 ms polls, without changing the V9 packet.
uint32_t pressedAt[9] = {};
uint16_t recentButtons = 0;
void recordedButtonPress(int i) {
  pressedAt[i] = millis();
  recentButtons |= 1u << i;
}
uint16_t visibleButtons() {
  const uint32_t now = millis();
  for (int i=0; i<9; ++i) {
    if (lastButtonState[i] == HIGH && now - pressedAt[i] >= 350)
      recentButtons &= ~(1u << i);
  }
  return recentButtons;
}

bool panicMuted = false;
void midiPanic();
void triggerAuxAction(int mode,bool pressed);
#if USE_JOYSTICK
#include "ThumbJoystick.h"
#endif
#include "Motion.h"
void processFrame(const uint8_t *d, size_t length, bool ble) {
    const uint8_t header[]={0xf0,0x7d,0x4f,0x50,0x26,1};
    if (length<10 || memcmp(d,header,6) || d[length-1]!=0xf7) return;
    uint8_t cmd=d[6], result=0;
    // Optional sensor extension. No unsolicited messages or changes to PC9..13.
    if(cmd>=46 && cmd<=51 && d[8]=='S'){
      const bool write=cmd==47 || cmd==48;
      if(length!=(write?10+Sensors::N:10))return;
      uint8_t frame[35]={240,125,79,80,38,1,uint8_t(cmd|64),d[7],'S',0};
      if(cmd==49){
        if(!padsReady || !padFilter.valid) frame[9]=4;
        for(int i=0;i<12;i++){
          frame[10+i]=constrain(drops[i],0,127);
          frame[22+i]=padTrigger(i);
        }
        frame[34]=247;
        replyFrame(ble,frame,sizeof(frame));
        return;
      }
      if(cmd!=46){
        const uint8_t *next=write?d+9:Sensors::defaults;
        if(isBlowing || droneActive || panicHeld || (cmd==50 && activePads))result=2;
        else if(cmd==50){
          calibrateTouchPads();
          if(!padsReady)result=4;
        }else if(!Sensors::valid(next))result=1;
        else if((cmd==48 || cmd==51) && !Sensors::save(next))result=3;
        else memcpy(Sensors::cfg,next,Sensors::N);
      }
      frame[9]=result;
      memcpy(frame+10,Sensors::cfg,Sensors::N);
      frame[10+Sensors::N]=247;
      replyFrame(ble,frame,11+Sensors::N);
      return;
    }
    if(cmd>=40 && cmd<=45 && d[8]=='M'){
      if(length!=((cmd==41||cmd==42)?24:cmd==45?11:10))return;
      uint8_t frame[12+Motion::N]={240,125,79,80,38,1,uint8_t(cmd|64),d[7],'M',0};
      int n=sizeof(frame);
      if(cmd==44){
        Motion::watch=millis();Motion::watching=true;
        frame[9]=!Motion::found?4:!Motion::ready?5:0;
        for(int i=0;i<3;i++)Motion::pack(frame+10+2*i,lroundf(Motion::filtered[i]*10));
        frame[16]=Motion::active();frame[17]=millis()-Motion::gestureTime<500?Motion::gesture:0;
        frame[18]=Motion::calStatus>>4;frame[19]=Motion::calStatus&15;
        n=21;
      }else{
        // GET 40 also lets Configurator retry after a failed or late startup.
        if(cmd==40 && !Motion::found && !isBlowing && !droneActive)Motion::begin();
        frame[9]=!Motion::found?4:cmd==40?0:Motion::edit(cmd,d+9);
        memcpy(frame+10,Motion::cfg,Motion::N);
        frame[30]=Motion::modelCode();
        if(!Motion::found && cmd==40)Motion::diagnostics(frame+10);
      }
      frame[n-1]=247;
      replyFrame(ble,frame,n);
      return;
    }
#if USE_JOYSTICK
    // Private joystick commands do not change PC9..PC15 or Wi-Fi discovery.
    if(cmd>=35 && cmd<=39 && d[8]=='J'){
      const bool write=cmd==36||cmd==37;
      if(length!=(write?10+Thumb::N:10))return;
      if(cmd==39){
        int x=Thumb::axis[0]+1024,y=Thumb::axis[1]+1024;
        uint8_t live[]={240,125,79,80,38,1,103,d[7],'J',uint8_t(x&127),uint8_t(x>>7),
          uint8_t(y&127),uint8_t(y>>7),modWheel,uint8_t((currentBend+8192)&127),
          uint8_t((currentBend+8192)>>7),247};
        replyFrame(ble,live,sizeof(live));
      }else{
        uint8_t frame[11+Thumb::N]={240,125,79,80,38,1,uint8_t(cmd|64),d[7],'J',0};
        if(cmd!=35)frame[9]=Thumb::edit(cmd,d+9);
        memcpy(frame+10,Thumb::cfg,Thumb::N);frame[10+Thumb::N]=247;
        replyFrame(ble,frame,sizeof(frame));
      }
      return;
    }
#endif
    // GET 7 returns only the firmware version. PC9 settings stay unchanged.
    if (cmd==1 && length==10 && d[8]==7) {
      const uint8_t info[]={0xf0,0x7d,0x4f,0x50,0x26,1,100,d[7],'P','C',13,16,7,0xf7};
      replyFrame(ble,info,sizeof(info));
      return;
    }
    if (cmd==1 && length==10 && (d[8]==3 || d[8]==5 || d[8]==6)) {
      // Read only.
    } else if ((cmd==32 || cmd==33) && d[8]=='P' && d[9]=='C' &&
               ((length==22 && d[10]==9) || (length==23 && d[10]==11) || (length==29 && d[10]==12))) {
      if (!validConfig(d+11,d[10]==12) || (d[10]>=11 && d[21]>1) || (d[10]==12 && !validExtra(d+22))) result=1;
      else if (panicHeld || isBlowing || droneActive || portamentoOn || !lastButtonState[BTN_LOW_TL] || !lastButtonState[BTN_LOW_TR] || !lastButtonState[BTN_LOW_BL] || !lastButtonState[BTN_LOW_BR] || (scanButtons() & 0xF0)) result=2;
      else {
        // Legacy PC9 writes leave the current mode alone.
        if (d[10]>=11 && touchOnly != (d[21]!=0)) {
          touchOnly = d[21]!=0;
          breathArmed = false;
          restSamples = 0;
        }
        applyConfig(d+11);
        if (d[10]==12) memcpy(auxExtra,d+22,6);
        if (cmd==33) {
          uint8_t storage[recordSize]={'P',12};
          storage[19]=PRESSURE_SENSOR;
          memcpy(storage+2,d+11,10);
          storage[12]=touchOnly;
          memcpy(storage+13,auxExtra,6);
          if (!saveRecord(storage)) result=3;
        }
      }
    } else return;
    uint8_t reply[27]={0xf0,0x7d,0x4f,0x50,0x26,1,uint8_t(cmd|64),d[7],'P','C',9,result};
    int values[]={profile,touchLevel,BREATH_THRESHOLD&127,BREATH_THRESHOLD>>7,
      BREATH_MAX&127,BREATH_MAX>>7,legacyMs[responseIndex],graceMs,AUX1_MODE,AUX2_MODE,
      activePads&127,activePads>>7,lastPressure&127,lastPressure>>7};
    for(int i=0;i<14;i++) reply[i+12]=values[i];
    reply[26]=0xf7;
    replyFrame(ble,reply,sizeof(reply));

    // Supplement only live polls. Legacy configurators ignore this separate frame.
    if (cmd == 1 && d[8] == 6) {
      const uint16_t buttons = visibleButtons();
      const int offset = constrain(transpose, -8192, 8191) + 8192;
      const uint8_t state[] = {0xf0,0x7d,0x4f,0x50,0x26,1,98,reply[7],'P','C',10,
        uint8_t(buttons & 127), uint8_t(buttons >> 7),
        uint8_t(offset & 127), uint8_t(offset >> 7), midiChannel, currentProgram,
        uint8_t(portamentoOn | (droneActive << 1) | 4 | (touchOnly ? 8 : 0) | ((responseIndex+1)<<4)), 0xf7};
      replyFrame(ble,state,sizeof(state));
      const uint8_t extra[]={0xf0,0x7d,0x4f,0x50,0x26,1,99,reply[7],'P','C',12,
        auxExtra[0],auxExtra[1],auxExtra[2],auxExtra[3],auxExtra[4],auxExtra[5],0xf7};
      replyFrame(ble,extra,sizeof(extra));
    }
  }

void serviceMidi() {
  static uint8_t buf[64];
  static size_t used=0;
  uint8_t packet[4];
  for (int i=0;i<16 && usbMidiReady && usbMidi.readPacket(packet);i++) {
    uint8_t cin=packet[0]&15;
    if (cin<4 || cin>7) continue;
    if (packet[1]==0xf0) used=0;
    const size_t n=cin==4 ? 3 : cin-4;
    if (used+n>sizeof(buf)) {used=0;continue;}
    memcpy(buf+used,packet+1,n);
    used+=n;
    if(cin!=4){processFrame(buf,used,false);used=0;}
  }
  uint8_t frame[64];
  size_t len;
  if (readBleMidiSysEx(frame,sizeof(frame),len)) processFrame(frame,len,true);
  reportBleMidiErrors();
}

void setup() {
  pinMode(D9,OUTPUT);
  digitalWrite(D9,LOW);
  Serial.begin(115200);
  TinyUSBDevice.detach();
  TinyUSBDevice.setProductDescriptor("PicoRecorder nRF");
  // Seeed 1.1.13 can include the older inline setStringDescriptor()
  // which overwrites the MIDI cable count in Adafruit TinyUSB 3.8.x.
  // Keep the product name above and use the library's cable setter.
  usbMidi.setCables(1);
  usbMidiReady = usbMidi.begin();
  delay(500);
  TinyUSBDevice.attach();
  storageReady=mountStorage();
  Sensors::load();
  uint8_t saved[recordSize]={};
  if(readRecord("/rec.bin",saved) && saved[0]=='P' && (saved[1]==9 || saved[1]==11 ||
      (saved[1]==12 && saved[12]<=1 && validExtra(saved+13))) && validConfig(saved+2,saved[1]==12)) {
    touchOnly = saved[1]==12 ? saved[12]!=0 : saved[1]==11;
    if (saved[1]==12) memcpy(auxExtra,saved+13,6);
    applyConfig(saved+2);
    // Retain the profile, controls and latency when changing sensors.
    if (saved[19] != PRESSURE_SENSOR) {
      BREATH_THRESHOLD = defaultOnset;
      BREATH_MAX = defaultFull;
    }
  }
  if(storageReady) startBleMidi();
  else Serial.println("Storage unavailable: MIDI via USB only");
  analogReference(AR_INTERNAL); // 0..3.6 V conversion range, GPIO limit still 3.3 V.
  analogReadResolution(12);
#if USE_JOYSTICK
  Thumb::begin();
#endif

  // Initialize smoothing buffer
  for (int i = 0; i < SMOOTH_SAMPLES; i++) {
    breathReadings[i] = 0;
  }

  // D8 is a row in 4x2 and a column in 3x3. Only initialise active lines.
  for (int i=0; i<matrixRows; ++i) pinMode(rowPins[i], INPUT);
  for (int i=0; i<matrixCols; ++i) pinMode(colPins[i], INPUT_PULLUP);
  if (separateReset) pinMode(D10, INPUT_PULLUP);

  manualCC[7]=manualCC[11]=127;
  Wire.begin();
  calibrateTouchPads();
  // Touch calibration normally exceeds the BNO055 cold-start time.
  while(millis()<700)delay(1);
  Motion::begin();
  if (Serial) Serial.println(firmwareVersion);
}

int getSmoothedPressure() {
  breathTotal -= breathReadings[readIndex];
  int raw = analogRead(PRESSURE_PIN);
  breathReadings[readIndex] = raw >= 3740 ? 4095 : raw; // Report rail faults to the browser.
  breathTotal += breathReadings[readIndex];
  readIndex = (readIndex + 1) % SMOOTH_SAMPLES;
  return breathTotal / SMOOTH_SAMPLES;
}

int lookupNote(uint16_t touchedMask) {
  touchedMask &= 0x0FFF;
  if (profile == 2) {
    if (touchedMask & F6_BOTH) touchedMask |= F6_BOTH;
    if (touchedMask & F7_BOTH) touchedMask |= F7_BOTH;
    // Match the actual bell first. Fall back to the open note only if unassigned.
    for (const auto &entry : singleTable)
      if ((touchedMask & ~entry.either) == entry.closed)
        return baseNote + transpose + entry.semitone;
    if (touchedMask & BELL) {
      touchedMask &= ~BELL;
      for (const auto &entry : singleTable)
        if ((touchedMask & ~entry.either) == entry.closed)
          return baseNote + transpose + entry.semitone;
    }
    return -1;
  }
  // Ignore resting little-finger contacts except on pitch-sensitive families.
  // Original uses the bell. Double Hole normally ignores it (see below).
  const uint16_t without7 = touchedMask & ~F7_BOTH;
  const uint16_t family = without7 & ~BELL;
  if (profile == 1) {
    // C4/D4, B3, F4 and the all-front D5 alternative require exact pads.
    if (family != 0x1FF && without7 != 0x1BF && without7 != 0x1FC)
      touchedMask = without7;
  } else if (family != 0x1FF && family != 0x1BF && family != 0x1B5) {
    // Preserve the low register, F4/F#4 and C#6/D6.
    touchedMask = without7;
  }
  // G#4 accepts all four combinations of the hole 6 pads.
  if (profile == 1 && (touchedMask & ~F6_BOTH) == 0x06F) touchedMask = 0x0EF;
  if (profile == 0 && (touchedMask & ~(F6_BOTH | BELL)) == (THUMB_BOTH | F1 | F2 | F4 | F5)) touchedMask = THUMB_BOTH | F1 | F2 | F4 | F5 | F6L;
  if (profile == 1) {
    for (const auto &entry : teensyTable)
      if (entry.mask == touchedMask) return baseNote + transpose + entry.semitone;
    return -1;
  }
  // Only the fully closed instrument uses the bell (low B).
  if (touchedMask == (THUMB_BOTH | BELL)) return -1; // Thumb-only C#5 requires an open bell.
  if (touchedMask != 0x0FFF) touchedMask &= ~BELL;

  for (int i = 0; i < NUM_FINGERINGS; i++) {
    if (fingeringTable[i].mask == touchedMask) {
      return baseNote + transpose + fingeringTable[i].semitone;
    }
  }
  return -1;
}

void triggerAuxAction(int mode, bool pressed) {
  switch (mode) {
    case AUX_DISABLED:
      break;

    case AUX_PITCH_BEND_UP:
      sendRecorderPitchBend(pressed ? PITCH_BEND_AMOUNT : 0);
      break;

    case AUX_PITCH_BEND_DOWN:
      sendRecorderPitchBend(pressed ? -PITCH_BEND_AMOUNT : 0);
      break;

    case AUX_SUSTAIN:
      sendRecorderCC(64, pressed ? 127 : 0);
      break;

    case AUX_MODULATION:
      sendRecorderCC(1, pressed ? MOD_WHEEL_AMOUNT : 0);
      break;

    case AUX_PORTAMENTO:
      if (pressed) {
        portamentoOn = !portamentoOn;
        sendRecorderCC(65, portamentoOn ? 127 : 0);
      }
      break;

    case AUX_DRONE_HOLD:
      if (pressed) {
        if (!droneActive && currentNote >= 0) {
          droneActive = true;
          droneNote = currentNote;
          sendRecorderNoteOn(droneNote, 90);
        } else if (droneActive) {
          sendRecorderNoteOff(droneNote);
          droneActive = false;
          droneNote = -1;
        }
      }
      break;

    case AUX_PROGRAM_NEXT:
      if (pressed) {
        currentProgram = (currentProgram + 1) % 128;
        sendRecorderProgramChange(currentProgram);
      }
      break;

    case AUX_PROGRAM_PREV:
      if (pressed) {
        currentProgram = (currentProgram == 0) ? 127 : currentProgram - 1;
        sendRecorderProgramChange(currentProgram);
      }
      break;
  }
}

constexpr uint8_t AUX_PANIC = 10;

uint8_t activeCCButtons = 0;

void midiPanic() {
  Motion::clear();
  panicMuted = true;
#if USE_JOYSTICK
  Thumb::release();
#endif
  // Release only controllers actually held, including user-assigned CCs.
  for (uint8_t i=0; i<4; ++i) {
    if (activeCCButtons & (1u << i)) sendRecorderCC(auxExtra[i+2], 0);
  }
  activeCCButtons = 0;
  if (currentNote>=0) sendRecorderNoteOff(currentNote);
  if (droneActive && droneNote>=0) sendRecorderNoteOff(droneNote);
  currentNote = droneNote = -1;
  isBlowing = droneActive = portamentoOn = false;
  sendRecorderCC(120,0); // All Sound Off
  sendRecorderCC(64,0);
  sendRecorderCC(65,0);
  sendRecorderCC(123,0); // All Notes Off
  manualCC[7]=manualCC[11]=127;
  sendRecorderCC(121,0); // Reset All Controllers
  flutterBend=0;
  sendRecorderPitchBend(0);
  sendRecorderCC(1,0);
  sendRecorderCC(2,0);
}

void handleAux(uint8_t index, bool pressed) {
  const int mode = index==0 ? AUX1_MODE : index==1 ? AUX2_MODE : auxExtra[index-2];
  if (mode==AUX_PANIC) {
    if (pressed) {
      panicHeld |= 1u << index;
      midiPanic();
    } else panicHeld &= ~(1u << index);
    return;
  }
  if (panicHeld && pressed) return;
  if (mode==AUX_CC) {
    const uint8_t bit = 1u << index;
    if (pressed) activeCCButtons |= bit;
    else if (activeCCButtons & bit) activeCCButtons &= ~bit;
    else return; // Panic already released this controller.
    sendRecorderCC(auxExtra[index+2], pressed ? 127 : 0);
  } else triggerAuxAction(mode,pressed);
}

// Defer single presses briefly so a pair can reset one offset without
// first playing a step. The normal MIDI/touch scan never waits.
int octaveSteps=0, semitoneSteps=0;
uint8_t pendingPitch=0;
uint32_t pitchTime[4]={};
void applyPitchStep(int i) {
  if(i<2)octaveSteps+=i==0?1:-1;
  else semitoneSteps+=i==2?1:-1;
  transpose=12*octaveSteps+semitoneSteps;
  pendingPitch&=~(1u<<i);
}
void handleButtons() {
  static uint16_t previous = 0;
  static uint32_t changed[9] = {};
  const uint16_t raw = scanButtons();
  const uint32_t now = millis();
  for (int i = 0; i < 9; ++i) {
    const uint16_t bit = 1u << i;
    if ((raw ^ previous) & bit) changed[i] = now;
    const bool level = (raw & bit) ? LOW : HIGH;
    if (now - changed[i] < 12 || level == lastButtonState[i]) continue;
    lastButtonState[i] = level;
    if(i<4){
      if(level==LOW){
        recordedButtonPress(i);
        if(lastButtonState[i^1]==LOW){
          pendingPitch&=~(3u<<(i&2));
          if(i<2)octaveSteps=0;
          else semitoneSteps=0;
          transpose=12*octaveSteps+semitoneSteps;
        }else{
          pendingPitch|=bit;
          pitchTime[i]=now;
        }
      }else if(pendingPitch&bit)applyPitchStep(i);
      continue;
    }
    if (level == LOW) {
      recordedButtonPress(i);
      if(i>=4 && i<=7 && Motion::button(i-3,true))continue;
      switch (i) {
        case BTN_LOW_TL: handleAux(2,true); break;
        case BTN_LOW_TR: handleAux(3,true); break;
        case BTN_LOW_BL: handleAux(0,true); break;
        case BTN_LOW_BR: handleAux(1,true); break;
        case BTN_META:
          midiPanic();
          pendingPitch=0; octaveSteps=semitoneSteps=transpose=0;
          calibrateTouchPads();
          recordedButtonPress(i); // Show reset after the blocking calibration.
          break;
      }
    } else if (i>=4 && i<=7) {
      if(!Motion::button(i-3,false))handleAux((i-2)%4,false);
    }
  }
  for(int i=0;i<4;i++)
    if((pendingPitch&(1u<<i)) && now-pitchTime[i]>=55)applyPitchStep(i);
  previous = raw;
}

// Require a new pitch to settle briefly. Breath release bypasses this filter.
int settledNote(int note, uint32_t now) {
  static int candidate = -1;
  static uint32_t since = 0;
  if (candidate != note) {
    candidate = note;
    since = now;
  }
  // Recovery of the sounding note is not a new attack. Refresh its
  // hold timer immediately even if a neighbouring pad keeps bouncing.
  if (note >= 0 && note == currentNote && isBlowing) return note;
  return uint32_t(now - since) >= responseUs(responseIndex) ? candidate : -1;
}



// Only bridge all-open dropouts after a sounding hole-2-only note.
// Keep the reported pad mask real and let a new fingering through immediately.
struct LastContact {
  bool armed = false;
  uint32_t lastSeen = 0;
  bool open(uint16_t pads, bool sounding, bool valid, uint32_t now) {
    if (!valid || !sounding) armed = false;
    if (pads) {
      armed = valid && pads == F2;
      lastSeen = now;
      return true;
    }
    if (armed && uint32_t(now - lastSeen) < 15000u) return true;
    armed = false;
    return false;
  }
};

void scanRecorder() {
  serviceMidi();
#if USE_JOYSTICK
  Thumb::tick();
#endif
  if (!usbMidiReady && Serial) {
    static uint32_t lastWarning = 0;
    if (millis() - lastWarning >= 3000) {
      lastWarning = millis();
      Serial.println("USB MIDI registration failed. Check TinyUSB installation.");
    }
  }

  static unsigned long scanStart = 0;
  if (micros() - scanStart < 1000) return;
  scanStart = micros();
  handleButtons();

  // Keep SysEx discovery, settings and SW9 working on a bare board.
  // Never use floating pressure or an empty pad mask to start a note.
  if (!padsReady) {
    lastPressure = 0;
    static uint32_t lastProbe = 0;
    if (millis() - lastProbe >= 1000) {
      lastProbe = millis();
      Wire.beginTransmission(0x5A);
      if (Wire.endTransmission() == 0) calibrateTouchPads();
      if (Serial && !padsReady) Serial.println("Configuration only: MPR121 missing at 0x5A.");
    }
    return;
  }
  int pressure = lastPressure = getSmoothedPressure();
  uint16_t touched = readPads();
  int matched = settledNote(lookupNote(touched), micros());
  static unsigned long lastReport = 0;
  if (ENABLE_PAD_LOG && Serial && millis() - lastReport >= 250) {
    lastReport = millis();
    Serial.print("ELE ");
    for (int i = 0; i < 12; ++i) {
      if (touched & (1u << i)) {
        Serial.print(i);
        Serial.print(' ');
      }
    }
    if (!touched) Serial.print("none ");
    Serial.print("MIDI ");
    if (matched < 0) Serial.print("unmatched");
    else Serial.print(constrain(matched, 0, 127));
    Serial.print(" drops ELE0-11 ");
    for (int i = 0; i < 12; ++i) {
      Serial.print(drops[i]);
      Serial.print('/');
      Serial.print(padTrigger(i));
      Serial.print(' ');
    }
    Serial.println();
  }

  static LastContact contact;
  const bool touchGate = contact.open(touched, isBlowing, touchOnly && padFilter.valid, micros());
  const bool gateOpen = touchOnly ? touchGate : breathGate(pressure);
  if (panicMuted) {
    if (!panicHeld && !gateOpen) panicMuted = false;
    return;
  }
  if (gateOpen) {
    // Map divided sensor reading to MIDI CC2 (Breath) & Note Velocity
    int constrainedPressure = constrain(pressure, BREATH_THRESHOLD, BREATH_MAX);
    int breathCC = touchOnly ? 100 : map(constrainedPressure, BREATH_THRESHOLD, BREATH_MAX, 1, 127);

    // Allow brief transitions, then silence an invalid fingering.
    static unsigned long lastMatch = 0;
    if (matched < 0) {
      if (currentNote >= 0 && millis() - lastMatch >= graceMs) {
        sendRecorderNoteOff(currentNote);
        currentNote = -1;
        isBlowing = false;
        sendRecorderCC(2, 0);
      }

      return;
    }
    lastMatch = millis();
    int targetNote = matched + Motion::noteOffset();
    targetNote = constrain(targetNote, 0, 127);

    if (!isBlowing) {
      // Breath attack -> Note On
      isBlowing = true;
      currentNote = targetNote;
      sendRecorderCC(2, breathCC);
      sendRecorderNoteOn(currentNote, breathCC);
      lastCC2 = breathCC;
    } else {
      // Legato note change while blowing
      if (targetNote != currentNote) {
        sendRecorderNoteOn(targetNote, breathCC);
        sendRecorderNoteOff(currentNote);
        currentNote = targetNote;
      }
      // Continuous breath expression (MIDI CC 2)
      static unsigned long lastExpression = 0;
      if (breathCC != lastCC2 && millis() - lastExpression >= 6) {
        lastExpression = millis();
        sendRecorderCC(2, breathCC);
        lastCC2 = breathCC;
      }
    }
  } else if (isBlowing) {
    // Breath stopped -> Note Off
    isBlowing = false;
    if (currentNote >= 0) {
      sendRecorderNoteOff(currentNote);
      currentNote = -1;
    }
    sendRecorderCC(2, 0);
    lastCC2 = 0;
  }


}

void loop() {
  scanRecorder();
  const int flutterPad=Sensors::cfg[15], flutterCents=Sensors::cfg[16];
  if(flutterCents || flutterBend){
    static uint32_t lastChange=0;
    const int span=padTrigger(flutterPad)-2;
    const int amount=constrain(drops[flutterPad]-1,0,span);
    const bool open=isBlowing && padsReady && padFilter.valid && !(activePads & (1u<<flutterPad));
    const int bend=open ? -(amount*flutterCents*8192L)/(200*span) : 0;
    if(bend!=flutterBend && (!bend || millis()-lastChange>=8)){
      flutterBend=bend;
      lastChange=millis();
      sendRecorderPitchBend(manualBend);
    }
  }
  Motion::tick();
}
