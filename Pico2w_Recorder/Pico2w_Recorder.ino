/*
 * Pico2w_Recorder v16.7 - USB MIDI + Wi-Fi and BLE + optional TLV320DAC3100 (v14 base - Breath input protection, button monitor, OpenPipe configuration, Fast scan, Baroque fingerings with bell override and transition filtering)
 * Raspberry Pi Pico W / Pico 2 W Port of KOOP Instruments Teensycorder
 *
 * Original Teensycorder © 2020 Michael Koopman, KOOP Instruments
 * https://www.koopinstruments.com/instrument-projects/teensycorder
 * Original sketch licensed under the GNU GPL, version 3 or any later version.
 * SPDX-License-Identifier: GPL-3.0-or-later
 * See LICENSE for terms and disclaimer of warranty.
 *
 */

// ===================== BUILD OPTIONS | START HERE =====================
// Edit the number on each #define line. Save, verify and upload to Pico 2 W.
// Open Wiring.h in the Arduino tab list for connections. No settings there.

// Optional MPU6050, ICM-20689 or BNO055 shares GP4/GP5. No build flag needed.
// Calibrate and enable in Configurator > Motion control. See Wiring.h.
// USB MIDI always runs. Default: Wi-Fi + BLE MIDI. Saved modes take priority.
// Select this recorder over USB in Configurator for its password and
// next boot mode. In Wi-Fi mode open http://192.168.4.1 on that network.
// Select All connections to use both radios. Save and power cycle once.
// Use the saved HTTPS Configurator for offline playback. Off leaves only USB MIDI.
// 1. BREATH SENSOR | Choose the fitted 5 V sensor, even in touch mode.
// 1 = MPX5010GP, 0-10 kPa. Initial onset 210, full blow 1050.
// 2 = XGZP6847A, 0-5 kPa, 0.5-4.5 V out. Initial onset 440, full blow 1600.
// Changing type ignores old breath calibration. Adjust and save again.
// Choose Touch or Breath in Configurator.
#define PRESSURE_SENSOR 2

// 1 = extra Touch-mode filtering on held T1, T12 and 2 alone.
// 0 = use v15.15 timing for comparison. First attacks are unchanged.
#define FILTER_HIGH_NOTES 1

// 2. LOCAL HEADPHONE AUDIO | Adafruit TLV320DAC3100, Bressan Alto A440.
// DAC only: I2C1 SDA GP2 (pin 4), SCL GP3 (pin 5). Keep sensors on GP4/GP5.
// 1 = Run DAC alongside MIDI. MIDI continues if DAC detection fails.
// 0 = Skip the DAC. Play via USB, Bluetooth MIDI or Wi-Fi.
#define USE_DAC 1

// 3. THUMB JOYSTICK | Option 1 adds X GP27 / Y GP28 and keeps all 9 switches.
// 1 = available in Configurator. Calibrate, enable and save there before use.
// 0 = no joystick.
#define USE_JOYSTICK 1
#if (USE_JOYSTICK != 0 && USE_JOYSTICK != 1)
#error "Choose USE_JOYSTICK 0 or 1"
#endif

// 4. DAC volume: SW5/SW6 by default, 5% steps. No pots.
// SW1+2 reset octave, SW3+4 reset semitones. Both zero = tenor C4.
// Existing saved switch and motion assignments take priority.
#if USE_DAC != 0 && USE_DAC != 1
#error "Choose USE_DAC 0 or 1"
#endif

/*
 * ARDUINO IDE SETUP (REQUIRED BEFORE UPLOADING)
 * ============================================================================
 *   1. Tools -> Board -> Raspberry Pi Pico/RP2040/RP2350 -> "Raspberry Pi Pico 2 W"
 *   2. Tools -> USB Stack: Select "Adafruit TinyUSB"
 *   3. Tools -> IP/Bluetooth Stack: Select "IPv4 + Bluetooth"
 *   4. Libraries Required:
 *        - Adafruit MPR121 (via Library Manager)
 *        - Control Surface by Pieter P / tttapa (download ZIP from GitHub:
 *          https://github.com/tttapa/Control-Surface -> Sketch -> Include Library -> Add .ZIP)
 *
 * ============================================================================
 *        - Adafruit TLV320 I2S and dependencies
 */

// Ensure Control Surface recognizes Pico W / Pico 2 W CYW43 BTstack when IPv4 + Bluetooth is enabled
#if defined(ENABLE_BLUETOOTH) && !defined(ARDUINO_RASPBERRY_PI_PICO_W)
  #define ARDUINO_RASPBERRY_PI_PICO_W 1
#endif

#include "RecorderAudio.h"
#include <Wire.h>
uint32_t touchClock=100000;
bool dacOK=false, padsOK=false;
uint8_t volumePct=65;

#include <EEPROM.h>
#include <Adafruit_MPR121.h>
#include <Control_Surface.h>
#include <MIDI_Interfaces/BluetoothMIDI_Interface.hpp>

// ============================================================================
// CUSTOM AUXILIARY BUTTON CONFIGURATION (GP12 & GP13)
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

// >>> SELECT YOUR DESIRED ACTIONS FOR GP12 (AUX 1) AND GP13 (AUX 2) HERE <<<
int AUX1_MODE = AUX_DISABLED; // Lower Set - Bottom Left  (GP12)
int AUX2_MODE = AUX_DISABLED;      // Lower Set - Bottom Right (GP13)

// Tuning values for Aux actions:
const int PITCH_BEND_AMOUNT = 4096; // Range: 0 to 8191 (4096 = half of full bend wheel range)
const int MOD_WHEEL_AMOUNT  = 90;   // Range: 0 to 127 (CC 1 vibrato depth when held)
// ============================================================================

// --- Dual MIDI Interfaces (Simultaneous Wired USB MIDI + Wireless BLE MIDI) ---
USBMIDI_Interface midi_usb;
BluetoothMIDI_Interface *midi_ble = nullptr;
bool bleNotePending = false;
static bool bleReady() { return midi_ble && midi_ble->isConnected(); }

// --- MPR121 Software Self-Calibrating Touch Setup ---
Adafruit_MPR121 cap = Adafruit_MPR121();
#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5

// Pressure input GP26 = ADC0. Both options use the 10k / 15k divider.
#define PRESSURE_PIN 26
#if PRESSURE_SENSOR == 1
constexpr int defaultOnset = 210, defaultFull = 1050;
#elif PRESSURE_SENSOR == 2
constexpr int defaultOnset = 440, defaultFull = 1600;
#else
#error "Choose PRESSURE_SENSOR 1 (MPX5010GP) or 2 (XGZP6847A)"
#endif
int BREATH_THRESHOLD = defaultOnset;
int BREATH_MAX = defaultFull;

// EEPROM 19..23 are reserved for calibration.
// Mirror the thresholds to detect later writes by untagged firmware.
constexpr int sensorSlot = 19;
void tagCalibration(const uint8_t *record) {
  EEPROM.write(sensorSlot,0xA0 + PRESSURE_SENSOR);
  for(int i=0;i<4;i++) EEPROM.write(sensorSlot+1+i,record[4+i]);
}
bool sameCalibration(const uint8_t *record) {
  if(EEPROM.read(sensorSlot)!=0xA0 + PRESSURE_SENSOR)return false;
  for(int i=0;i<4;i++) if(EEPROM.read(sensorSlot+1+i)!=record[4+i])return false;
  return true;
}
const int SMOOTH_SAMPLES   = 3;
int breathReadings[SMOOTH_SAMPLES];
int readIndex = 0;
long breathTotal = 0;

// --- Push Button Pins ---
const int BTN_UP_TL  = 6;
const int BTN_UP_TR  = 7;
const int BTN_UP_BL  = 8;
const int BTN_UP_BR  = 9;
const int BTN_LOW_TL = 10;
const int BTN_LOW_TR = 11;
const int BTN_LOW_BL = 12; // Aux 1
const int BTN_LOW_BR = 13; // Aux 2
const int BTN_META   = 14;

const int buttonPins[9] = {
  BTN_UP_TL, BTN_UP_TR, BTN_UP_BL, BTN_UP_BR,
  BTN_LOW_TL, BTN_LOW_TR, BTN_LOW_BL, BTN_LOW_BR,
  BTN_META
};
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

// --- Helper Functions to Broadcast MIDI to Both USB and BLE Simultaneously ---
Channel getCSChannel() {
  return Channel(midiChannel - 1); // Control Surface uses 0-indexed channels (0..15)
}

void sendDualNoteOn(uint8_t note, uint8_t velocity) {
  MIDIAddress addr { note, getCSChannel() };
  midi_usb.sendNoteOn(addr, velocity);
  if (bleReady()) { midi_ble->sendNoteOn(addr, velocity); bleNotePending = true; }
}

void sendDualNoteOff(uint8_t note) {
  MIDIAddress addr { note, getCSChannel() };
  midi_usb.sendNoteOff(addr, 0);
  if (bleReady()) { midi_ble->sendNoteOff(addr, 0); bleNotePending = true; }
}

uint8_t modWheel=0,joyExpression=127,joyVolume=127;
// Mix manual and motion sources so releasing one restores the other.
int manualBend=0,motionBend=0,flutterBend=0;
uint8_t manualCC[128]={};
int motionCC[128]={};
void sendDualCC(uint8_t controller, uint8_t value) {
  manualCC[controller]=value;
  if(controller==7||controller==11)value=(int(value)*(127+motionCC[controller])+63)/127;
  else if(motionCC[controller]>value)value=motionCC[controller];
  if(controller==1)modWheel=value;
  if(controller==11)joyExpression=value;
  if(controller==7)joyVolume=value;
  MIDIAddress addr { controller, getCSChannel() };
  midi_usb.sendControlChange(addr, value);
  if (bleReady()) midi_ble->sendControlChange(addr, value);
}

int wifiBend = 0;
void sendDualPitchBend(int bendOffset) {
  manualBend=bendOffset;
  bendOffset=constrain(bendOffset+motionBend+flutterBend,-8192,8191);
  wifiBend = bendOffset;
  // Control Surface Pitch Bend expects 14-bit unsigned value (0..16383, center = 8192)
  uint16_t bend14 = constrain(8192 + bendOffset, 0, 16383);
  midi_usb.sendPitchBend(getCSChannel(), bend14);
  if (bleReady()) midi_ble->sendPitchBend(getCSChannel(), bend14);
}

void sendDualProgramChange(uint8_t program) {
  MIDIAddress addr { program, getCSChannel() };
  midi_usb.sendProgramChange(addr);
  if (bleReady()) midi_ble->sendProgramChange(addr);
}

// Keep hands clear while the MPR121 establishes its baseline.
bool touchOnly = false;  // PC9 and factory defaults use breath.
// The default is independent of the saved profile in pre-existing recorder settings.
constexpr uint8_t STARTUP_PROFILE=0; // Double Hole Recorder. All twelve electrodes remain active.
// Fingering time equivalents at 44.1 kHz. I2S buffers remain independent.
constexpr int sampleCounts[]={32,48,64,128,256};
constexpr int legacyMs[]={1,1,2,3,6};
constexpr uint32_t responseUs(int i){return (sampleCounts[i]*1000000u+22050u)/44100u;}
int responseIndex=2;
// Tags 64..68 distinguish presets from legacy 0..30 ms values.
int decodeResponse(int v){
  if(v>=64 && v<=68)return v-64;
  return v==0?0:v==1?1:v==2?2:v<=4?3:4;
}
int touchLevel=5, graceMs=30, profile=STARTUP_PROFILE;
int rest[12], drops[12];
uint16_t activePads = 0;
uint32_t padReadErrors = 0;

// Filter each electrode separately, before looking up a fingering.
// No blocking delay. A firm attack is accepted on its first scan.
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
    const bool guarded = FILTER_HIGH_NOTES && sparse &&
      (mask == (THUMB_BOTH|F1) || mask == (THUMB_BOTH|F1|F2) || mask == F2);
    for(int i=0;i<12;i++){
      const uint16_t bit=1u<<i;
      const int level=signal[i];
      const int threshold=padTrigger(i);
      const int gap=i<2?Sensors::cfg[13]:2;
      const int release=threshold>gap?threshold-gap:0;
      if(mask & bit){
        // A clean lift takes two low scans. Allow marginal contacts
        // more recovery time, but always release on sustained low input.
        if(level>release) count[i]=0;
        else {
          if (!count[i]) lowSince[i]=now;
          if (count[i]<4) ++count[i];
          const bool clean = level<=release-2 || level<=0;
          uint32_t guardUs = guarded ? (clean ? 10000u : 16000u) :
                                   sparse ? (clean ? 7000u : 11000u) : 0u;
          if(i<2 && guardUs<Sensors::cfg[14]*1000u) guardUs=Sensors::cfg[14]*1000u;
          if (count[i] >= (clean ? 2 : 4) && uint32_t(now-lowSince[i]) >= guardUs) {
            mask &= ~bit;
            count[i]=0;
          }
        }
      }else if(level<threshold) count[i]=0;
      // Confirm additions to a guarded note on a second scan.
      else if((!guarded && level>=threshold+3) || ++count[i]>=2){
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

bool readBlock(uint8_t reg, uint8_t *data, uint8_t count) {
  Wire.beginTransmission(0x5A);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)0x5A, count) != count) return false;
  for (int i = 0; i < count; ++i) data[i] = Wire.read();
  return true;
}

const char *touchStatus="waiting";
uint32_t nextTouchCheck=0, healthCheck=0;
uint8_t calibrationCount=0, scanFailures=0;
int calibrationSum[12], calibrationPeak[12];
bool calibrating=false;

void restartTouch(const char *reason, uint32_t waitMs) {
  touchStatus=reason;
  padsOK=calibrating=false;
  activePads=0;
  padFilter=TouchFilter{};
  scanFailures=0;
  nextTouchCheck=millis()+waitMs;
}

bool readElectrodes() {
  uint8_t filtered[24], baseline[12];
  if (!readBlock(MPR121_FILTDATA_0L, filtered, 24) ||
      !readBlock(MPR121_BASELINE_0, baseline, 12)) return false;
  for (int i=0;i<12;++i)
    drops[i]=(baseline[i]<<2)-(filtered[2*i] | (filtered[2*i+1]<<8));
  return true;
}

bool electrodesRunning() {
  uint8_t ecr;
  return readBlock(MPR121_ECR,&ecr,1) && (ecr & 15)==12;
}

uint16_t readPads() {
  bool healthy=true;
  if (int32_t(millis()-healthCheck)>=0) {
    healthCheck=millis()+1000;
    healthy=electrodesRunning();
    if (!healthy) healthCheck=millis();
  }
  if (!healthy || !readElectrodes()) {
    ++padReadErrors;
    touchClock=100000; Wire.setClock(touchClock); // Fall back for longer wiring.
    activePads=padFilter.failed(activePads,micros());
    if (++scanFailures>=4) restartTouch("scan lost",1000);
    return activePads;
  }
  scanFailures=0;
  for (int i=0;i<12;++i) drops[i]-=rest[i];
  activePads=padFilter.update(activePads,drops,micros());
  return activePads;
}

// Arm only after a valid resting pressure. A railed ADC must never play a note.
// Keep saved thresholds absolute, including when the Pico is powered on mid-breath.
bool breathArmed = false;
int restSamples = 0;
bool breathGate(int pressure) {
  if (pressure >= 4090 || pressure <= 0) {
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
  breathArmed=false;
  restSamples=0;
  restartTouch("starting",0);
}

// One calibration sample per pass so USB, BLE and audio keep running.
void serviceTouchStartup() {
  if (padsOK || int32_t(millis()-nextTouchCheck)<0) return;
  if (!calibrating) {
    touchClock=100000;
    Wire.setClock(touchClock);
    Wire.clearTimeoutFlag();
    Wire.beginTransmission(0x5A);
    if (Wire.endTransmission()!=0) {
      restartTouch(Wire.getTimeoutFlag() ? "bus timeout" : "no ACK",2000);
      return;
    }
    if (!cap.begin(0x5A,&Wire,5,3) || !electrodesRunning() || Wire.getTimeoutFlag()) {
      restartTouch("init failed",2000);
      return;
    }
    memset(calibrationSum,0,sizeof calibrationSum);
    calibrationCount=0;
    calibrating=true;
    touchStatus="release pads";
    nextTouchCheck=millis()+1200;
    return;
  }
  if (!readElectrodes()) {
    ++padReadErrors;
    restartTouch("cal read failed",2000);
    return;
  }
  for (int i=0;i<12;++i) {
    calibrationSum[i]+=drops[i];
    if (!calibrationCount || drops[i]>calibrationPeak[i]) calibrationPeak[i]=drops[i];
  }
  nextTouchCheck=millis()+10;
  if (++calibrationCount<32) return;
  for (int i=0;i<12;++i) {
    int sum=calibrationSum[i];
    rest[i]=(sum+(sum<0?-16:16))/32;
    noiseTrim[i]=constrain(calibrationPeak[i]-rest[i]-3,0,2);
  }
  calibrating=false;
  padsOK=true;
  healthCheck=millis();
  touchStatus="ready";
  if (!padReadErrors) {
    touchClock=400000;
    Wire.setClock(touchClock);
  }
}

int lastPressure = 0;
int unpack14(const uint8_t *p) { return p[0] + 128*p[1]; }
// PC12 adds two actions and four controller numbers after the PC11 mode.
uint8_t panicHeld = 0;
constexpr uint8_t AUX_CC = 9;
uint8_t auxExtra[6] = {11,12,16,17,18,19};
bool validExtra(const uint8_t *p) {
  return p[0]<=12 && p[1]<=12 && p[2]<120 && p[3]<120 && p[4]<120 && p[5]<120;
}
bool validConfig(const uint8_t *p, bool extended) {
  return p[0]<=2 && p[1]>=3 && p[1]<=40 && unpack14(p+2)>=1 &&
    unpack14(p+2)<unpack14(p+4) && unpack14(p+4)<=4095 &&
    (p[6]<=30 || (p[6]>=64 && p[6]<=68)) && p[7]>=(p[6]<=30?p[6]:legacyMs[p[6]-64])+4 && p[7]<=120 && p[8]<=(extended?12:8) && p[9]<=(extended?12:8);
}
void applyConfig(const uint8_t *p) {
  profile=p[0]; touchLevel=p[1]; BREATH_THRESHOLD=unpack14(p+2);
  BREATH_MAX=unpack14(p+4); responseIndex=decodeResponse(p[6]); graceMs=p[7]; if(graceMs<legacyMs[responseIndex]+4) graceMs=legacyMs[responseIndex]+4;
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

// Both USB and the local web form use the same validation and EEPROM layout.
uint8_t writeSettings(uint8_t cmd,uint8_t format,const uint8_t *data) {
  uint8_t result=0;
  if (!validConfig(data,format==12) || (format>=11 && data[10]>1) || (format==12 && !validExtra(data+11))) result=1;
  else if (panicHeld || isBlowing || droneActive || portamentoOn || !digitalRead(BTN_LOW_TL) || !digitalRead(BTN_LOW_TR) || !digitalRead(BTN_LOW_BL) || !digitalRead(BTN_LOW_BR)) result=2;
  else {
    // Legacy PC9 writes leave the current mode alone.
    if (format>=11 && touchOnly != (data[10]!=0)) {
      touchOnly = data[10]!=0;
      breathArmed = false;
      restSamples = 0;
    }
    applyConfig(data);
    if (format==12) memcpy(auxExtra,data+11,6);
    if (cmd==33) {
      uint8_t storage[19]={'P',12};
      memcpy(storage+2,data,10);
      storage[12]=touchOnly;
      memcpy(storage+13,auxExtra,6);
      EEPROM.put(0,storage);
      tagCalibration(storage);
      if (!EEPROM.commit()) result=3;
    }
  }
  return result;
}

bool panicMuted = false;
void midiPanic();
void triggerAuxAction(int mode,bool pressed);
#if USE_JOYSTICK
#include "ThumbJoystick.h"
#endif
#include "Motion.h"
uint8_t bendSpan(){
  if(Motion::found && (Motion::cfg[0]&1))return Motion::cfg[7];
#if USE_JOYSTICK
  if(Thumb::cfg[0]&1)return Thumb::cfg[6];
#endif
  return 2;
}
#include "Wireless.h"

// Reply on the requesting transport only once calibration has finished.
bool sensorWaiting=false, sensorBLE=false;
uint8_t sensorSequence=0;
uint32_t sensorStarted=0;
void sendSensorFrame(bool ble,uint8_t *frame,uint8_t n){
  if(!ble)midi_usb.sendSysEx(frame,n);
  else if(bleReady())midi_ble->sendSysEx(frame,n);
}
void finishSensorCalibration(){
  if(!sensorWaiting)return;
  if(!padsOK && calibrating && millis()-sensorStarted<3500)return;
  uint8_t frame[11+Sensors::N]={240,125,79,80,38,1,114,sensorSequence,'S',uint8_t(padsOK?0:4)};
  memcpy(frame+10,Sensors::cfg,Sensors::N);
  frame[10+Sensors::N]=247;
  sensorWaiting=false;
  sendSensorFrame(sensorBLE,frame,sizeof(frame));
}

struct RecorderCallbacks : MIDI_Callbacks {
  void onSysExMessage(MIDI_Interface &port, SysExMessage msg) override {
    const uint8_t *d=msg.data;
    const uint8_t header[]={0xf0,0x7d,0x4f,0x50,0x26,1};
    if (msg.length<10 || memcmp(d,header,6) || d[msg.length-1]!=0xf7) return;
    uint8_t cmd=d[6], result=0;
    // Optional sensor extension. No unsolicited messages or changes to PC9..13.
    if(cmd>=46 && cmd<=51 && d[8]=='S'){
      const bool ble=&port!=&midi_usb;
      const bool write=cmd==47 || cmd==48;
      if(msg.length!=(write?10+Sensors::N:10))return;
      uint8_t frame[35]={240,125,79,80,38,1,uint8_t(cmd|64),d[7],'S',0};
      if(cmd==49){
        if(!padsOK || !padFilter.valid) frame[9]=4;
        for(int i=0;i<12;i++){
          frame[10+i]=constrain(drops[i],0,127);
          frame[22+i]=padTrigger(i);
        }
        frame[34]=247;
        sendSensorFrame(ble,frame,sizeof(frame));
        return;
      }
      if(cmd!=46){
        const uint8_t *next=write?d+9:Sensors::defaults;
        if(sensorWaiting || isBlowing || droneActive || panicHeld || (cmd==50 && activePads))result=2;
        else if(cmd==50){
          sensorWaiting=true;
          sensorSequence=d[7];
          sensorBLE=ble;
          sensorStarted=millis();
          calibrateTouchPads();
          return;
        }else if(!Sensors::valid(next))result=1;
        else if((cmd==48 || cmd==51) && !Sensors::save(next))result=3;
        else memcpy(Sensors::cfg,next,Sensors::N);
      }
      frame[9]=result;
      memcpy(frame+10,Sensors::cfg,Sensors::N);
      frame[10+Sensors::N]=247;
      sendSensorFrame(ble,frame,11+Sensors::N);
      return;
    }
    if(cmd>=40 && cmd<=45 && d[8]=='M'){
      if(msg.length!=((cmd==41||cmd==42)?24:cmd==45?11:10))return;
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
        if(cmd==40 && !Motion::found && !isBlowing && !droneActive)Motion::begin();
        frame[9]=!Motion::found?4:cmd==40?0:Motion::edit(cmd,d+9);
        memcpy(frame+10,Motion::cfg,Motion::N);
        frame[30]=Motion::modelCode();
        if(!Motion::found && cmd==40)Motion::diagnostics(frame+10);
      }
      frame[n-1]=247;
      if(&port==&midi_usb)midi_usb.sendSysEx(frame,n);
      else if(midi_ble)midi_ble->sendSysEx(frame,n);
      return;
    }
#if USE_JOYSTICK
    // Private joystick commands do not change PC9..PC15 or Wi-Fi discovery.
    if(cmd>=35 && cmd<=39 && d[8]=='J'){
      const bool write=cmd==36||cmd==37;
      if(msg.length!=(write?10+Thumb::N:10))return;
      if(cmd==39){
        int x=Thumb::axis[0]+1024,y=Thumb::axis[1]+1024;
        uint8_t live[]={240,125,79,80,38,1,103,d[7],'J',uint8_t(x&127),uint8_t(x>>7),
          uint8_t(y&127),uint8_t(y>>7),modWheel,uint8_t((wifiBend+8192)&127),
          uint8_t((wifiBend+8192)>>7),247};
        if(&port==&midi_usb)midi_usb.sendSysEx(live);
        else if(midi_ble)midi_ble->sendSysEx(live);
      }else{
        uint8_t frame[11+Thumb::N]={240,125,79,80,38,1,uint8_t(cmd|64),d[7],'J',0};
        if(cmd!=35)frame[9]=Thumb::edit(cmd,d+9);
        memcpy(frame+10,Thumb::cfg,Thumb::N);frame[10+Thumb::N]=247;
        if(&port==&midi_usb)midi_usb.sendSysEx(frame);
        else if(midi_ble)midi_ble->sendSysEx(frame);
      }
      return;
    }
#endif
    // Identify this model on BLE without disclosing the USB-only Wi-Fi credentials.
    if (&port!=&midi_usb && midi_ble && msg.length==10 && cmd==1 && d[8]==8) {
      const uint8_t model[]={0xf0,0x7d,0x4f,0x50,0x26,1,101,d[7],'P','C',15,'W',0xf7};
      midi_ble->sendSysEx(model);
      return;
    }
    // Wireless control is USB only. Never send the key over BLE.
    if (&port==&midi_usb && msg.length==10 && ((cmd==1 && d[8]==8) || cmd==34)) {
      radioReply(d[7],cmd==34 ? d[8] : 127);
      return;
    }
    // GET 7 returns only the firmware version. PC9 settings stay unchanged.
    if (cmd==1 && msg.length==10 && d[8]==7) {
      const uint8_t info[]={0xf0,0x7d,0x4f,0x50,0x26,1,100,d[7],'P','C',13,16,7,0xf7};
      if (&port==&midi_usb) midi_usb.sendSysEx(info);
      else if (midi_ble) midi_ble->sendSysEx(info);
      return;
    }
    if (cmd==1 && msg.length==10 && (d[8]==3 || d[8]==5 || d[8]==6)) {
      // Read only.
    } else if ((cmd==32 || cmd==33) && d[8]=='P' && d[9]=='C' &&
               ((msg.length==22 && d[10]==9) || (msg.length==23 && d[10]==11) || (msg.length==29 && d[10]==12))) {
      result=writeSettings(cmd,d[10],d+11);
    } else return;
    uint8_t reply[27]={0xf0,0x7d,0x4f,0x50,0x26,1,uint8_t(cmd|64),d[7],'P','C',9,result};
    int values[]={profile,touchLevel,BREATH_THRESHOLD&127,BREATH_THRESHOLD>>7,
      BREATH_MAX&127,BREATH_MAX>>7,legacyMs[responseIndex],graceMs,AUX1_MODE,AUX2_MODE,
      activePads&127,activePads>>7,lastPressure&127,lastPressure>>7};
    for(int i=0;i<14;i++) reply[i+12]=values[i];
    reply[26]=0xf7;
    if (&port==&midi_usb) midi_usb.sendSysEx(reply);
    else if (midi_ble) midi_ble->sendSysEx(reply);

    // Supplement only live polls. Legacy configurators ignore this separate frame.
    if (cmd == 1 && d[8] == 6) {
      const uint16_t buttons = visibleButtons();
      const int offset = constrain(transpose, -8192, 8191) + 8192;
      const uint8_t state[] = {0xf0,0x7d,0x4f,0x50,0x26,1,98,reply[7],'P','C',10,
        uint8_t(buttons & 127), uint8_t(buttons >> 7),
        uint8_t(offset & 127), uint8_t(offset >> 7), midiChannel, currentProgram,
        uint8_t(portamentoOn | (droneActive << 1) | 4 | (touchOnly ? 8 : 0) | ((responseIndex+1)<<4)), 0xf7};
      if (&port==&midi_usb) midi_usb.sendSysEx(state);
      else if (midi_ble) midi_ble->sendSysEx(state);
      const uint8_t extra[]={0xf0,0x7d,0x4f,0x50,0x26,1,99,reply[7],'P','C',12,
        auxExtra[0],auxExtra[1],auxExtra[2],auxExtra[3],auxExtra[4],auxExtra[5],0xf7};
      if (&port==&midi_usb) midi_usb.sendSysEx(extra);
      else if (midi_ble) midi_ble->sendSysEx(extra);
    }
  }
} recorderCallbacks;


void setup() {
  TinyUSBDevice.setProductDescriptor("Pico 2W Wireless");
  EEPROM.begin(Sensors::storageSize);
  Sensors::load();
#if USE_JOYSTICK
  Thumb::begin();
#endif
  // Preserve the previous DAC volume limit on existing instruments.
  if (EEPROM.read(24)==0xD5 && EEPROM.read(26)<=100) volumePct=EEPROM.read(26);
  uint8_t saved[19]={};
  EEPROM.get(0, saved);
  if (saved[0]=='P' && (saved[1]==9 || saved[1]==11 ||
      (saved[1]==12 && saved[12]<=1 && validExtra(saved+13))) && validConfig(saved+2,saved[1]==12)) {
    touchOnly = saved[1]==12 ? saved[12]!=0 : saved[1]==11;
    if (saved[1]==12) memcpy(auxExtra,saved+13,6);
    applyConfig(saved+2);
    if(!sameCalibration(saved)){
      BREATH_THRESHOLD=defaultOnset;
      BREATH_MAX=defaultFull;
    }
  }
  midi_usb.setCallbacks(recorderCallbacks);
  loadRadio();
  if (radioMode & radioBLE) {
    static BluetoothMIDI_Interface bluetooth;
    midi_ble = &bluetooth;
    midi_ble->setCallbacks(recorderCallbacks);
    midi_ble->setName("Pico 2W Wireless BLE MIDI");
  }
  // Configure 12-bit ADC for smooth pressure readings
  analogReadResolution(12);

  // Initialize smoothing buffer
  for (int i = 0; i < SMOOTH_SAMPLES; i++) {
    breathReadings[i] = 0;
  }

  // Initialize push buttons
  for (int i = 0; i < 9; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
  }

  // Initialize I2C0 on GP4 (SDA) and GP5 (SCL)
  Wire.setSDA(I2C_SDA_PIN);
  Wire.setSCL(I2C_SCL_PIN);
  Wire.begin();
  Wire.setClock(100000);
  Wire.setTimeout(15,true);
  manualCC[7]=manualCC[11]=127;

  MIDI_Interface::beginAll();

  // Short delay so power and hand movement settle before calibrating MPR121
  delay(700); // Allow BNO055 cold boot before reading chip ID.
  Motion::begin();

  Serial.begin(115200);
  calibrateTouchPads();
  serviceTouchStartup();
  if (radioMode & radioAP) startAccessPoint();
  if(USE_DAC) dacOK=beginRecorderAudio(false,-24);
}

int getSmoothedPressure() {
  breathTotal -= breathReadings[readIndex];
  breathReadings[readIndex] = analogRead(PRESSURE_PIN);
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
      sendDualPitchBend(pressed ? PITCH_BEND_AMOUNT : 0);
      break;

    case AUX_PITCH_BEND_DOWN:
      sendDualPitchBend(pressed ? -PITCH_BEND_AMOUNT : 0);
      break;

    case AUX_SUSTAIN:
      sendDualCC(64, pressed ? 127 : 0);
      break;

    case AUX_MODULATION:
      sendDualCC(1, pressed ? MOD_WHEEL_AMOUNT : 0);
      break;

    case AUX_PORTAMENTO:
      if (pressed) {
        portamentoOn = !portamentoOn;
        sendDualCC(65, portamentoOn ? 127 : 0);
      }
      break;

    case AUX_DRONE_HOLD:
      if (pressed) {
        if (!droneActive && currentNote >= 0) {
          droneActive = true;
          droneNote = currentNote;
          sendDualNoteOn(droneNote, 90);
        } else if (droneActive) {
          sendDualNoteOff(droneNote);
          droneActive = false;
          droneNote = -1;
        }
      }
      break;

    case AUX_PROGRAM_NEXT:
      if (pressed) {
        currentProgram = (currentProgram + 1) % 128;
        sendDualProgramChange(currentProgram);
      }
      break;

    case AUX_PROGRAM_PREV:
      if (pressed) {
        currentProgram = (currentProgram == 0) ? 127 : currentProgram - 1;
        sendDualProgramChange(currentProgram);
      }
      break;
  }
}

constexpr uint8_t AUX_PANIC = 10;

uint8_t activeCCButtons = 0;

void midiPanic() {
  flutterBend=0;
  Motion::clear();
#if USE_JOYSTICK
  Thumb::release();
#endif
  if(USE_DAC) setRecorderAudio(-1,0,0);
  panicMuted = true;
  // Release only controllers actually held, including user-assigned CCs.
  for (uint8_t i=0; i<4; ++i) {
    if (activeCCButtons & (1u << i)) sendDualCC(auxExtra[i+2], 0);
  }
  activeCCButtons = 0;
  if (currentNote>=0) sendDualNoteOff(currentNote);
  if (droneActive && droneNote>=0) sendDualNoteOff(droneNote);
  currentNote = droneNote = -1;
  isBlowing = droneActive = portamentoOn = false;
  sendDualCC(120,0); // All Sound Off
  sendDualCC(64,0);
  sendDualCC(65,0);
  sendDualCC(123,0); // All Notes Off
  manualCC[7]=manualCC[11]=joyExpression=joyVolume=127;
  sendDualCC(121,0); // Reset All Controllers
  sendDualPitchBend(0);
  sendDualCC(1,0);
  sendDualCC(2,0);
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
    sendDualCC(auxExtra[index+2], pressed ? 127 : 0);
  } else triggerAuxAction(mode,pressed);
}

// Hold the first press briefly to distinguish pairs from single presses.
// Only switch actions wait. MIDI, breath and fingering scanning continue.
int octaveShift=0, fineShift=0;
bool dacMuted=false;
uint16_t pendingKeys=0, volumeKeys=0, volumeUpKeys=0, blockedKeys=0;
uint32_t due[8]={};
void stepKey(int i) {
  int direction=(i&1)?-1:1;
  if(i<2)octaveShift=constrain(octaveShift+direction,-3,2);
  else if(i<4)fineShift=constrain(fineShift+direction,-11,11);
  else {
    volumePct=constrain(int(volumePct)+((volumeUpKeys&(1u<<i))?5:-5),0,100);
    dacMuted=false;
  }
  transpose=12*octaveShift+fineShift;
}
void normalButton(int i,bool down) {
  const uint16_t bit=1u<<i;
  if(!down){
    if(pendingKeys&bit)stepKey(i);
    pendingKeys&=~bit;
    if(i>=4 && !(volumeKeys&bit) && !Motion::button(i-3,false))handleAux((i-2)%4,false);
    volumeKeys&=~bit;
    volumeUpKeys&=~bit;
    blockedKeys&=~bit;
    return;
  }
  uint16_t pair=0;
  if(i<4)pair=lastButtonState[i^1]==LOW ? (1u<<(i^1)) : 0;
  else {
    if(Motion::button(i-3,true))return;
    const int index=(i-2)%4;
    const int mode=index==0?AUX1_MODE:index==1?AUX2_MODE:auxExtra[index-2];
    if(mode!=11 && mode!=12){handleAux(index,true);return;}
    pair=volumeKeys & (mode==11 ? ~volumeUpKeys : volumeUpKeys);
    volumeKeys|=bit;
    if(mode==11)volumeUpKeys|=bit;
  }
  if(pair){
    if(!(blockedKeys&pair)){
      if(i<2)octaveShift=0;
      else if(i<4)fineShift=0;
      else dacMuted=!dacMuted;
      transpose=12*octaveShift+fineShift;
    }
    blockedKeys|=pair|bit;
    pendingKeys&=~(pair|bit);
  }else{
    pendingKeys|=bit;
    due[i]=millis()+55;
  }
}
void handleButtons() {
  static uint32_t changed[9]={};
  static bool raw[9]={},locked=false;
  static uint16_t sent=0;
  const uint32_t now=millis();
  for(int i=0;i<9;i++) {
    bool down=digitalRead(buttonPins[i])==LOW;
    if(down!=raw[i]) {raw[i]=down;changed[i]=now;}
    if(now-changed[i]<12 || down==(lastButtonState[i]==LOW))continue;
    lastButtonState[i]=!down;
    const uint16_t bit=1u<<i;
    if(down)recordedButtonPress(i);
    if(i==8 && down) {
      midiPanic(); panicHeld=0; transpose=octaveShift=fineShift=0; sent=0;
      pendingKeys=volumeKeys=volumeUpKeys=blockedKeys=0;
      locked=true; calibrateTouchPads();
      recordedButtonPress(i); return;
    }
    if(i==8) continue;
    if(!down && (sent&bit)){normalButton(i,false); sent&=~bit;}
    if(locked)continue;
    if(down){normalButton(i,true);sent|=bit;}
  }
  for(int i=0;i<8;i++){
    const uint16_t bit=1u<<i;
    if(!((pendingKeys|volumeKeys)&bit) || (blockedKeys&bit) || int32_t(now-due[i])<0)continue;
    stepKey(i);
    due[i]=now+((pendingKeys&bit)?400:120);
    pendingKeys&=~bit;
  }
  if(locked && lastButtonState[6] && lastButtonState[7] && lastButtonState[8])locked=false;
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

constexpr bool ENABLE_PAD_LOG = false;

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
  // Keep both USB MIDI and BLE MIDI stacks serviced
  MIDI_Interface::updateAll();

  static unsigned long scanStart = 0;
  if (micros() - scanStart < 1000) return;
  scanStart = micros();
  handleButtons();
  serviceTouchStartup();
  finishSensorCalibration();
  static uint32_t nextReport=0;
  static bool reportDevices=false;
  if (Serial && int32_t(millis()-nextReport)>=0 && Serial.availableForWrite()>=60) {
    nextReport=millis()+(reportDevices?1900:100);
    reportDevices=!reportDevices;
    if (reportDevices) Serial.printf("v16.7 MPR121 0x5A %s errors=%lu\n",touchStatus,(unsigned long)padReadErrors);
    else
      Serial.printf("DAC %s | Motion %s 0x%02X\n",recorderAudioStatus(),
        !Motion::found?"absent/init failed":Motion::bno?"BNO055":Motion::icm?"ICM20689":"MPU6050",
        Motion::found?Motion::addr:0);
  }

  int pressure = lastPressure = getSmoothedPressure();
  uint16_t touched = padsOK ? readPads() : 0;
  int matched = settledNote(lookupNote(touched), micros());
  static unsigned long lastReport = 0;
  if (ENABLE_PAD_LOG && Serial && millis() - lastReport >= 250) {
    lastReport = millis();
    Serial.print("Failed pad scans "); Serial.print(padReadErrors); Serial.print(" ELE ");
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
      Serial.print(' ');
    }
    Serial.println();
  }

  static LastContact contact;
  const bool touchGate = contact.open(touched, isBlowing, touchOnly && padFilter.valid, micros());
  const bool gateOpen = padsOK && (touchOnly ? touchGate : breathGate(pressure));
  if (panicMuted) {
    if (!panicHeld && !gateOpen) panicMuted = false;
    return;
  }
  if (gateOpen) {
    // Map divided pressure reading to MIDI CC2 (Breath) & Note Velocity
    int constrainedPressure = constrain(pressure, BREATH_THRESHOLD, BREATH_MAX);
    int breathCC = touchOnly ? 100 : map(constrainedPressure, BREATH_THRESHOLD, BREATH_MAX, 1, 127);

    // Allow brief transitions, then silence an invalid fingering.
    static unsigned long lastMatch = 0;
    if (matched < 0) {
      if (currentNote >= 0 && millis() - lastMatch >= graceMs) {
        sendDualNoteOff(currentNote);
        currentNote = -1;
        isBlowing = false;
        sendDualCC(2, 0);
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
      sendDualCC(2, breathCC);
      sendDualNoteOn(currentNote, breathCC);
      lastCC2 = breathCC;
    } else {
      // Legato note change while blowing
      if (targetNote != currentNote) {
        sendDualNoteOn(targetNote, breathCC);
        sendDualNoteOff(currentNote);
        currentNote = targetNote;
      }
      // Continuous breath expression (MIDI CC 2)
      static unsigned long lastExpression = 0;
      if (breathCC != lastCC2 && millis() - lastExpression >= 6) {
        lastExpression = millis();
        sendDualCC(2, breathCC);
        lastCC2 = breathCC;
      }
    }
  } else if (isBlowing) {
    // Breath stopped -> Note Off
    isBlowing = false;
    if (currentNote >= 0) {
      sendDualNoteOff(currentNote);
      currentNote = -1;
    }
    sendDualCC(2, 0);
    lastCC2 = 0;
  }


}

void loop() {
  if(USE_DAC) serviceRecorderAudio();
  scanRecorder();
  const int flutterPad=Sensors::cfg[15], flutterCents=Sensors::cfg[16];
  if(flutterCents || flutterBend){
    static uint32_t lastChange=0;
    const int span=padTrigger(flutterPad)-2;
    const int amount=constrain(drops[flutterPad]-1,0,span);
    const bool open=isBlowing && padsOK && padFilter.valid && !(activePads & (1u<<flutterPad));
    const int bend=open ? -(amount*flutterCents*8192L)/(100*int(bendSpan() ? bendSpan() : 2)*span) : 0;
    if(bend!=flutterBend && (!bend || millis()-lastChange>=8)){
      flutterBend=bend;
      lastChange=millis();
      sendDualPitchBend(manualBend);
    }
  }
  Motion::tick();
#if USE_JOYSTICK
  Thumb::tick();
#endif
  // Keep the note-off, new expression and note-on in one BLE packet when possible.
  // Flush after scanning instead of waiting for the MIDI sender timeout.
  if (bleNotePending) {
    bleNotePending = false;
    if (bleReady()) midi_ble->sendNow();
  }
#if USE_DAC
  const bool audible = dacOK && !panicMuted && !dacMuted;
  const int master = audible ? (1024 * volumePct + 50) / 100 : 0;
  setRecorderEffects(wifiBend,bendSpan(),modWheel);
  setRecorderAudio(isBlowing ? currentNote : -1, int32_t(lastCC2)*joyVolume*joyExpression/(127*127),
                   master);
  serviceRecorderAudio();
#endif
  // Service the playing inputs and optional DAC before network clients.
  if (apReady) {
    streamPerformance();
    web.handleClient();
  }
}
