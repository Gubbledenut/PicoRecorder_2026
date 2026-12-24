/*
 * Pico2w_Recorder v15.11 - USB/BLE + Jaycar XC3728 SPI and TLV320DAC3100 (v14 base - Breath input protection, button monitor, OpenPipe configuration, Fast scan, Baroque fingerings with bell override and transition filtering)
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

// 1. BREATH SENSOR | Choose the fitted 5 V sensor, even in touch mode.
// 1 = MPX5010GP, 0-10 kPa. Initial onset 210, full blow 1050.
// 2 = XGZP6847A, 0-5 kPa, 0.5-4.5 V out. Initial onset 440, full blow 1600.
// Changing type ignores old breath calibration. Adjust and save again.
// Choose Touch or Breath in Configurator or the screen menu.
#define PRESSURE_SENSOR 2

// 2. OLED SCREEN | SPI displays cannot be detected automatically.
// 1 = Jaycar XC3728 SH1106 fitted. Hold SW7 + SW8 for 2 seconds for menu.
// 0 = No display. No screen task, menu chord or menu delay. Use Configurator.
#define USE_DISPLAY 1

// 3. LOCAL HEADPHONE AUDIO | Adafruit TLV320DAC3100, Traverso samples.
// 1 = Fit DAC. Without a screen, MIDI and DAC both run. With a screen,
//     choose Output in the menu. If DAC initialisation fails, MIDI remains.
// 0 = Skip the DAC. Play via USB or Bluetooth MIDI. Both pots are ignored.
#define USE_DAC 0

// 4. AUDIO CONTROLS | Set 0 unless BOTH 10k linear pots are wired.
// 1 = Master scales both voices. Drone pot scales only Drone Hold.
// 0 = No pot readings. Full master and half drone, subject to menu volume.
// Start at low volume. Assign Drone Hold to a programmable switch to use it.
#define USE_AUDIO_POTS 0

// Examples                      USE_DISPLAY   USE_DAC   USE_AUDIO_POTS
// MIDI only, no accessories           0           0             0
// MIDI with screen                    1           0             0
// DAC and MIDI, no screen or pots     0           1             0
// DAC and MIDI, pots only             0           1             1
// Screen and DAC without pots         1           1             0
// Screen, DAC and both pots           1           1             1
// ======================================================================

#if (USE_DISPLAY != 0 && USE_DISPLAY != 1) || (USE_DAC != 0 && USE_DAC != 1) || (USE_AUDIO_POTS != 0 && USE_AUDIO_POTS != 1)
#error "Accessory options must be 0 or 1"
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
 *        - Adafruit SH110X, GFX and BusIO for the display build
 */

// Ensure Control Surface recognizes Pico W / Pico 2 W CYW43 BTstack when IPv4 + Bluetooth is enabled
#if defined(ENABLE_BLUETOOTH) && !defined(ARDUINO_RASPBERRY_PI_PICO_W)
  #define ARDUINO_RASPBERRY_PI_PICO_W 1
#endif

#include "RecorderAudio.h"
#include <Wire.h>
#if USE_DISPLAY
#include <SPI.h>
#include <Adafruit_SH110X.h>
Adafruit_SH1106G oled(128,64,&SPI,21,20,22,8000000UL);
#include <atomic>
#include <pico/mutex.h>
bool core1_separate_stack = true;
static std::atomic<bool> screenReady{false};
static mutex_t frameLock;
struct ScreenFrame {
  int brightness, rotated, inMenu, editing, item, notice, dacOK, page, padsOK, touchOnly, outputMode, labels, currentNote, profile, droneActive, droneNote, lastCC2, activePads, baseNote, transpose, currentProgram, volumePct, breathArmed, lastPressure, BREATH_THRESHOLD, BREATH_MAX;
  int value;
  bool asleep;
};
static ScreenFrame pendingFrame;
static bool framePending=false;


#else
constexpr bool screenReady=false;
#endif
bool dacOK=false, padsOK=false, inMenu=false;
uint8_t page=0, volumePct=65, brightness=7, rotated=0, timeoutSeconds=60, labels=2;
// 0 both, 1 MIDI only, 2 local Traverso only. On DAC failure MIDI stays available.
uint8_t outputMode=0;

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
int AUX1_MODE = AUX_PITCH_BEND_DOWN; // Lower Set - Bottom Left  (GP12)
int AUX2_MODE = AUX_MODULATION;      // Lower Set - Bottom Right (GP13)

// Tuning values for Aux actions:
const int PITCH_BEND_AMOUNT = 4096; // Range: 0 to 8191 (4096 = half of full bend wheel range)
const int MOD_WHEEL_AMOUNT  = 90;   // Range: 0 to 127 (CC 1 vibrato depth when held)
// ============================================================================

// --- Dual MIDI Interfaces (Simultaneous Wired USB MIDI + Wireless BLE MIDI) ---
USBMIDI_Interface midi_usb;
BluetoothMIDI_Interface midi_ble;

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

// EEPROM 19..23 are between recorder data and screen preferences.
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
  {0x3CD, 22},
  {0x1CD, 22},
  {0x06D, 23},
  {0x065, 24},
  {0xBB5, 25},
  {0x9B5, 25},
  {0x3B5, 26},
  {0x1B5, 26},
  {0x3D9, 27},
  {0x1D9, 27},
  {0x019, 27},
  {0xBD9, 28},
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
const SingleFingering singleTable[] = {
  {0xFFF, 0x000, -1}, // B3
  {0x7FF, 0x000,  0}, // C4
  {0x9FF, 0x000,  1}, // C#4
  {0x1FF, 0x000,  2}, // D4
  {0x87F, 0x000,  3}, // D#4
  {0x07F, 0x000,  4}, // E4
  {0x7BF, 0x000,  5}, // F4
  {0x1DF, 0x600,  6}, // F#4
  {0x01F, 0x000,  7}, // G4
  {0x06F, 0x180,  8}, // G#4
  {0x00F, 0x000,  9}, // A4
  {0x1D7, 0x000, 10}, // A#4
  {0x017, 0x060, 10}, // A#4
  {0x01B, 0x000, 11}, // B4
  {0x007, 0x000, 11}, // B4
  {0x00B, 0x000, 12}, // C5
  {0x003, 0x000, 13}, // C#5
  {0x00C, 0x000, 13}, // C#5
  {0x7FC, 0x000, 14}, // D5
  {0x008, 0x000, 14}, // D5
  {0x1F8, 0x004, 15}, // D#5
  {0x07D, 0x000, 16}, // E5
  {0x1BD, 0x600, 17}, // F5
  {0x05D, 0x780, 18}, // F#5
  {0x01D, 0x000, 19}, // G5
  {0x02D, 0x000, 20}, // G#5
  {0x00D, 0x000, 21}, // A5
  {0x1CD, 0x000, 22}, // A#5
  {0x06D, 0x000, 23}, // B5
  {0x065, 0x000, 24}, // C6
  {0x9B5, 0x000, 25}, // C#6
  {0x1B5, 0x000, 26}, // D6
  {0x019, 0x1C0, 27}, // D#6
  {0x9D9, 0x000, 28}, // E6
  {0x86D, 0x000, 29}, // F6
  {0x875, 0x000, 29}, // F6
  {0x075, 0x000, 30}, // F#6
  {0x025, 0x000, 31}, // G6
};

const int NUM_FINGERINGS = sizeof(fingeringTable) / sizeof(fingeringTable[0]);

// --- Helper Functions to Broadcast MIDI to Both USB and BLE Simultaneously ---
Channel getCSChannel() {
  return Channel(midiChannel - 1); // Control Surface uses 0-indexed channels (0..15)
}

void sendDualNoteOn(uint8_t note, uint8_t velocity) {
  if (outputMode==2 && dacOK) return;
  MIDIAddress addr { note, getCSChannel() };
  midi_usb.sendNoteOn(addr, velocity);
  midi_ble.sendNoteOn(addr, velocity);
}

void sendDualNoteOff(uint8_t note) {
  if (outputMode==2 && dacOK) return;
  MIDIAddress addr { note, getCSChannel() };
  midi_usb.sendNoteOff(addr, 0);
  midi_ble.sendNoteOff(addr, 0);
}

void sendDualCC(uint8_t controller, uint8_t value) {
  if (outputMode==2 && dacOK) return;
  MIDIAddress addr { controller, getCSChannel() };
  midi_usb.sendControlChange(addr, value);
  midi_ble.sendControlChange(addr, value);
}

void sendDualPitchBend(int bendOffset) {
  if (outputMode==2 && dacOK) return;
  // Control Surface Pitch Bend expects 14-bit unsigned value (0..16383, center = 8192)
  uint16_t bend14 = constrain(8192 + bendOffset, 0, 16383);
  midi_usb.sendPitchBend(getCSChannel(), bend14);
  midi_ble.sendPitchBend(getCSChannel(), bend14);
}

void sendDualProgramChange(uint8_t program) {
  if (outputMode==2 && dacOK) return;
  MIDIAddress addr { program, getCSChannel() };
  midi_usb.sendProgramChange(addr);
  midi_ble.sendProgramChange(addr);
}

// Keep hands clear while the MPR121 establishes its baseline.
bool touchOnly = false;  // PC9 and factory defaults use breath.
// The default is independent of the saved profile in pre-existing recorder settings.
constexpr uint8_t STARTUP_PROFILE=1; // Original Teensycorder. All twelve electrodes remain active.
// Fingering time equivalents at 44.1 kHz. I2S buffers remain independent.
constexpr int sampleCounts[]={32,48,64,128,256};
constexpr int holdDefaults[]={20,25,30,40,55};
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

// Filter each electrode separately, before looking up a fingering.
// No blocking delay. A firm attack is accepted on its first scan.
struct TouchFilter {
  uint8_t count[12] = {};
  uint32_t lowSince[12] = {};
  uint32_t lastGood = 0;
  bool valid = false;

  uint16_t update(uint16_t mask, const int *signal, int threshold, uint32_t now) {
    lastGood=now;
    valid=true;
    // In Touch mode loss of the last contact bypasses the note filter.
    // Dropping one of T + 1 can also create a valid neighbouring note.
    // Time these lifts from the first low scan, independent of I2C speed.
    const bool sparse = touchOnly && isBlowing && mask && !(mask & ~0x000f);
    for(int i=0;i<12;i++){
      const uint16_t bit=1u<<i;
      const int level=signal[i];
      if(mask & bit){
        // A clean lift takes two low scans. Allow marginal contacts
        // more recovery time, but always release on sustained low input.
        if(level>threshold-2) count[i]=0;
        else {
          if (!count[i]) lowSince[i]=now;
          if (count[i]<4) ++count[i];
          const bool clean = level<=threshold-4 || level<=0;
          const uint32_t guardUs = sparse ? (clean ? 7000u : 11000u) : 0u;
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
    Wire.setClock(100000); // Fall back for longer wiring.
    activePads=padFilter.failed(activePads,micros());
    return activePads;
  }
  for (int i = 0; i < 12; ++i) {
    int value = filtered[2*i] | (filtered[2*i+1] << 8);
    drops[i] = (baseline[i] << 2) - value - rest[i];
  }
  activePads=padFilter.update(activePads,drops,touchLevel,micros());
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
  breathArmed = false;
  restSamples = 0;
  padsOK=false;
  padFilter=TouchFilter{};
  activePads=0;
  if (!cap.begin(0x5A, &Wire, 5, 3)) {
    if (Serial) Serial.println("MPR121 missing at 0x5A. Check GP4 SDA and GP5 SCL.");
    return;
  }
  padsOK=true;
  Wire.setClock(400000);
  delay(1200);
  int sums[12] = {};
  for (int sample = 0; sample < 32; ++sample) {
    for (int i = 0; i < 12; ++i) sums[i] += padSignal(i);
    delay(10);
  }
  for (int i = 0; i < 12; ++i)
    rest[i] = (sums[i] + (sums[i] < 0 ? -16 : 16)) / 32;
  activePads = 0;
  isBlowing = false;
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
    unpack14(p+2)<unpack14(p+4) && unpack14(p+4)<=4095 &&
    (p[6]<=30 || (p[6]>=64 && p[6]<=68)) && p[7]>=(p[6]<=30?p[6]:legacyMs[p[6]-64])+4 && p[7]<=120 && p[8]<=(extended?10:8) && p[9]<=(extended?10:8);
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

struct RecorderCallbacks : MIDI_Callbacks {
  void onSysExMessage(MIDI_Interface &port, SysExMessage msg) override {
    const uint8_t *d=msg.data;
    const uint8_t header[]={0xf0,0x7d,0x4f,0x50,0x26,1};
    if (msg.length<10 || memcmp(d,header,6) || d[msg.length-1]!=0xf7) return;
    uint8_t cmd=d[6], result=0;
    // GET 7 returns only the firmware version. PC9 settings stay unchanged.
    if (cmd==1 && msg.length==10 && d[8]==7) {
      const uint8_t info[]={0xf0,0x7d,0x4f,0x50,0x26,1,100,d[7],'P','C',13,15,11,0xf7};
      if (&port==&midi_usb) midi_usb.sendSysEx(info);
      else midi_ble.sendSysEx(info);
      return;
    }
    if (cmd==1 && msg.length==10 && (d[8]==3 || d[8]==5 || d[8]==6)) {
      // Read only.
    } else if ((cmd==32 || cmd==33) && d[8]=='P' && d[9]=='C' &&
               ((msg.length==22 && d[10]==9) || (msg.length==23 && d[10]==11) || (msg.length==29 && d[10]==12))) {
      if (!validConfig(d+11,d[10]==12) || (d[10]>=11 && d[21]>1) || (d[10]==12 && !validExtra(d+22))) result=1;
      else if (inMenu || panicHeld || isBlowing || droneActive || portamentoOn || !digitalRead(BTN_LOW_TL) || !digitalRead(BTN_LOW_TR) || !digitalRead(BTN_LOW_BL) || !digitalRead(BTN_LOW_BR)) result=2;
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
          uint8_t storage[19]={'P',12};
          memcpy(storage+2,d+11,10);
          storage[12]=touchOnly;
          memcpy(storage+13,auxExtra,6);
          EEPROM.put(0,storage);
          tagCalibration(storage);
          if (!EEPROM.commit()) result=3;
        }
      }
    } else return;
    uint8_t reply[27]={0xf0,0x7d,0x4f,0x50,0x26,1,uint8_t(cmd|64),d[7],'P','C',9,result};
    int values[]={profile,touchLevel,BREATH_THRESHOLD&127,BREATH_THRESHOLD>>7,
      BREATH_MAX&127,BREATH_MAX>>7,legacyMs[responseIndex],graceMs,AUX1_MODE,AUX2_MODE,
      activePads&127,activePads>>7,lastPressure&127,lastPressure>>7};
    for(int i=0;i<14;i++) reply[i+12]=values[i];
    reply[26]=0xf7;
    if (&port==&midi_usb) midi_usb.sendSysEx(reply);
    else midi_ble.sendSysEx(reply);

    // Supplement only live polls. Legacy configurators ignore this separate frame.
    if (cmd == 1 && d[8] == 6) {
      const uint16_t buttons = visibleButtons();
      const int offset = constrain(transpose, -8192, 8191) + 8192;
      const uint8_t state[] = {0xf0,0x7d,0x4f,0x50,0x26,1,98,reply[7],'P','C',10,
        uint8_t(buttons & 127), uint8_t(buttons >> 7),
        uint8_t(offset & 127), uint8_t(offset >> 7), midiChannel, currentProgram,
        uint8_t(portamentoOn | (droneActive << 1) | 4 | (touchOnly ? 8 : 0) | ((responseIndex+1)<<4)), 0xf7};
      if (&port==&midi_usb) midi_usb.sendSysEx(state);
      else midi_ble.sendSysEx(state);
      const uint8_t extra[]={0xf0,0x7d,0x4f,0x50,0x26,1,99,reply[7],'P','C',12,
        auxExtra[0],auxExtra[1],auxExtra[2],auxExtra[3],auxExtra[4],auxExtra[5],0xf7};
      if (&port==&midi_usb) midi_usb.sendSysEx(extra);
      else midi_ble.sendSysEx(extra);
    }
  }
} recorderCallbacks;


#if USE_DISPLAY
// Core 1 alone owns the display, including SPI setup.
void setup1(){
  mutex_init(&frameLock);
  SPI.setRX(0); // unused, leave GP0 open
  SPI.setSCK(2);
  SPI.setTX(3);
  bool ok=oled.begin(0x3c,true); // address ignored for SPI
  if(ok){
    oled.setTextColor(1);
    oled.setTextWrap(false);
    oled.clearDisplay();
    oled.display();
  }
  screenReady.store(ok);
}
#endif
void setup() {
  EEPROM.begin(64);
  uint8_t prefs[8];
  EEPROM.get(24,prefs);
  if(prefs[0]==0xD5 && prefs[1]<4 && prefs[2]<=100 && prefs[3]>=1 && prefs[3]<=10 &&
     prefs[4]<2 && prefs[5]<=240 && prefs[6]<3 && prefs[7]<3) {
    page=prefs[1]; volumePct=prefs[2]; brightness=prefs[3]; rotated=prefs[4];
    timeoutSeconds=prefs[5]; labels=prefs[6]; outputMode=prefs[7];
  }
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
  midi_ble.setCallbacks(recorderCallbacks);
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

  // Set BLE device name and initialize both USB MIDI and BLE MIDI interfaces
  midi_ble.setName("Picocorder BLE MIDI");
  MIDI_Interface::beginAll();

  // Short delay so power and hand movement settle before calibrating MPR121
  delay(600);

  Serial.begin(115200);
  calibrateTouchPads();
  if(USE_DAC) dacOK=beginRecorderAudio(false,-24);
  if(!dacOK && outputMode==2) outputMode=0;
  if(dacOK && !USE_DISPLAY) outputMode=0; // Keep both outputs available without a menu.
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
    for (const auto &entry : singleTable)
      if ((touchedMask & ~entry.either) == entry.closed)
        return baseNote + transpose + entry.semitone;
    return -1;
  }
  // G#4 accepts either half of hole 6, open or closed, in Original and V8.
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
bool panicMuted = false;
uint8_t activeCCButtons = 0;

void midiPanic() {
  if(USE_DAC) setRecorderAudio(-1,0);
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

// Local SH1106 menu and pages.
constexpr int MENU_COUNT=15;
int item=0, draft=0;
bool editing=false;
uint8_t notice=0;
uint32_t noticeAt=0, activity=0;
int setting(int i) {
  switch(i){
    case 0:return profile; case 1:return touchOnly; case 2:return BREATH_THRESHOLD;
    case 3:return BREATH_MAX; case 4:return touchLevel; case 5:return responseIndex;
    case 6:return graceMs; case 7:return volumePct; case 8:return outputMode;
    case 9:return page; case 10:return brightness; case 11:return rotated;
    case 12:return timeoutSeconds; case 13:return labels;
    default:return 0;
  }
}
void adjust(int delta) {
  int lo[]={0,0,1,BREATH_THRESHOLD+1,3,0,legacyMs[responseIndex]+4,0,0,0,1,0,0,0,0};
  int hi[]={2,1,BREATH_MAX-1,4095,40,4,120,100,2,3,10,1,240,2,0};
  int step=item==2?5:item==3?25:item==12?15:item==7?5:1;
  draft=constrain(draft+delta*step,lo[item],hi[item]);
}
void acceptSetting(){
  switch(item){
    case 0:profile=draft; break; case 1:touchOnly=draft; break;
    case 2:BREATH_THRESHOLD=draft;break; case 3:BREATH_MAX=draft;break;
    case 4:touchLevel=draft;break; case 5:if(responseIndex!=draft){responseIndex=draft;graceMs=holdDefaults[draft];}break;
    case 6:graceMs=draft;break; case 7:volumePct=draft;break;
    case 8:outputMode=(draft==2 && !dacOK)?0:draft;break; case 9:page=draft;break;
    case 10:brightness=draft;break; case 11:rotated=draft;break;
    case 12:timeoutSeconds=draft;break; case 13:labels=draft;break;
  }
  breathArmed=false; restSamples=0;
}
bool saveLocal() {
  uint8_t data[19]={'P',12,uint8_t(profile),uint8_t(touchLevel),uint8_t(BREATH_THRESHOLD&127),
    uint8_t(BREATH_THRESHOLD>>7),uint8_t(BREATH_MAX&127),uint8_t(BREATH_MAX>>7),
    uint8_t(64+responseIndex),uint8_t(graceMs),uint8_t(AUX1_MODE),uint8_t(AUX2_MODE),uint8_t(touchOnly)};
  memcpy(data+13,auxExtra,6);
  uint8_t prefs[]={0xD5,page,volumePct,brightness,rotated,timeoutSeconds,labels,uint8_t(outputMode)};
  EEPROM.put(0,data); tagCalibration(data); EEPROM.put(24,prefs);
  return EEPROM.commit();
}
void menuPress(int i) {
  if(i==7) { if(editing)editing=false; else inMenu=false; return; }
  if(i==6) {
    if(item==14) {notice=saveLocal()?1:2; noticeAt=millis(); return;}
    if(editing) {acceptSetting();editing=false;} else {draft=setting(item);editing=true;}
  } else if(i<2 && editing) adjust(i==0?1:-1);
  else if(!editing && i>=2 && i<=5)
    item=(item+MENU_COUNT+(i==2 || i==5 ? 1:-1))%MENU_COUNT;
}
void normalButton(int i,bool down) {
  if(i<4) {
    const int offsets[4]={12,-12,1,-1};
    if(down) transpose=constrain(transpose+offsets[i],-60,67);
  } else if(i<6 && screenReady && auxExtra[i-4]==AUX_DISABLED) {
    if(down) page=(page+(i==4?3:1))%4;
  } else if(i<8) handleAux((i-2)%4,down);
}
void handleButtons() {
  static uint32_t changed[9]={},firstAt=0,chordAt=0;
  static bool raw[9]={},locked=false,chord=false;
  static int pending=-1;
  static uint16_t sent=0;
  const uint32_t now=millis();
  for(int i=0;i<9;i++) {
    bool down=digitalRead(buttonPins[i])==LOW;
    if(down!=raw[i]) {raw[i]=down;changed[i]=now;}
    if(now-changed[i]<12 || down==(lastButtonState[i]==LOW))continue;
    lastButtonState[i]=!down;
    const uint16_t bit=1u<<i;
    activity=now;
    if(down)recordedButtonPress(i);
    if(i==8 && down) {
      midiPanic(); panicHeld=0; transpose=0; sent=0; pending=-1;
      inMenu=editing=chord=false; locked=true; calibrateTouchPads();
      recordedButtonPress(i); return;
    }
    if(i==8) continue;
    if(!down && (sent&bit)){normalButton(i,false); sent&=~bit;}
    if(locked || chord)continue;
    if(inMenu){if(down)menuPress(i);continue;}
    if(screenReady && i>=6) {
      if(down && pending>=0 && pending!=i && now-firstAt<=100 && !sent) {
        pending=-1; chord=true; chordAt=now;continue;
      }
      if(down && pending<0 && !sent) {pending=i;firstAt=now;continue;}
      if(!down && pending==i){normalButton(i,true);normalButton(i,false);pending=-1;}
    }
    if(down){normalButton(i,true);sent|=bit;}
  }
  if(pending>=0 && now-firstAt>100) {
    normalButton(pending,true);sent|=1u<<pending;pending=-1;
  }
  if(chord) {
    if(lastButtonState[6] || lastButtonState[7]){chord=false;locked=true;}
    else if(now-chordAt>=2000){
      midiPanic(); inMenu=true; item=0; editing=false; chord=false;locked=true;
    }
  }
  if(locked && lastButtonState[6] && lastButtonState[7] && lastButtonState[8])locked=false;
}

#if USE_DISPLAY
void sendView(){
  static uint32_t last=0;
  static uint16_t previous=0;
  uint32_t now=millis();
  if(!screenReady || now-last<50)return;
  last=now;
  if(isBlowing || inMenu || previous!=activePads)activity=now;
  previous=activePads;
  bool sleep=timeoutSeconds && now-activity>uint32_t(timeoutSeconds)*1000;
  if(now-noticeAt>1300)notice=0;
  // Never wait for the screen while scanning or servicing the DAC.
  if(!mutex_try_enter(&frameLock,nullptr))return;
  pendingFrame=ScreenFrame{
    brightness, rotated, inMenu, editing, item, notice,
    dacOK, page, padsOK, touchOnly, outputMode, labels,
    currentNote, profile, droneActive, droneNote, lastCC2, activePads,
    baseNote, transpose, currentProgram, volumePct, breathArmed, lastPressure,
    BREATH_THRESHOLD, BREATH_MAX,
    editing?draft:setting(item), sleep
  };
  framePending=true;
  mutex_exit(&frameLock);
}

void loop1(){
  static int contrast=-1;
  static bool blank=true;
  sleep_ms(1);
  if(!screenReady.load())return;
  ScreenFrame f;
  mutex_enter_blocking(&frameLock);
  bool fresh=framePending;
  if(fresh){f=pendingFrame;framePending=false;}
  mutex_exit(&frameLock);
  if(!fresh || (blank && f.asleep))return;
  bool waking=blank;
  blank=f.asleep;
  oled.clearDisplay();
  if(blank){oled.display();return;}
  if(contrast!=f.brightness){contrast=f.brightness;oled.setContrast(f.brightness*23);}
  oled.setRotation(f.rotated?2:0);
  auto at=[](int x,int y,int size=1){oled.setTextSize(size);oled.setCursor(x,y);};
  auto pitch=[](int n,bool sol){
    const char *abc[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    const char *names[]={"Do","Do#","Re","Re#","Mi","Fa","Fa#","Sol","Sol#","La","La#","Ti"};
    if(n<0||n>127){oled.print("--");return;}
    oled.print(sol?names[n%12]:abc[n%12]);oled.print(n/12-1);
  };
  auto bar=[](int v,int maxval){
    oled.drawRect(0,55,128,9,1);
    int w=constrain(v,0,maxval)*124/maxval;
    if(w)oled.fillRect(2,57,w,5,1);
  };
  const char *profiles[]={"Original","Baroque V8","Single"};
  const char *pages[]={"Playing","Holes","Settings","Pressure"};
  const char *outputs[]={"MIDI + DAC","MIDI only","DAC only"};
  const char *styles[]={"ABC","Do Re Mi","Both"};
  at(0,0);
  if(f.inMenu){
    const char *titles[]={"Fingering","Activation","Onset","Full blow","Touch","Latency","Hold ms","Volume","Output","Start page","Brightness","Rotate","Timeout s","Note names","Save prefs"};
    int v=f.value;
    oled.print(f.editing?"EDIT  ":"MENU  ");oled.print(f.item+1);oled.print("/15");
    at(0,13,2);oled.print(titles[f.item]);at(0,33,2);
    if(f.notice)oled.print(f.notice==1?"Saved":"Save error");
    else switch(f.item){
      case 0:oled.print(profiles[v]);break;
      case 1:oled.print(v?"Touch":"Breath");break;
      case 5:
        at(0,30);oled.print(sampleCounts[v]);oled.print(" samples");
        at(0,41);oled.print(responseUs(v)/1000.0,3);oled.print(" ms");break;
      case 8:oled.print(f.dacOK?outputs[v]:"No DAC");break;
      case 9:oled.print(pages[v]);break;
      case 11:oled.print(v?"180 deg":"Normal");break;
      case 13:oled.print(styles[v]);break;
      case 14:oled.print("7 to save");break;
      default:oled.print(v);
    }
    at(0,56);oled.print(f.editing?"1+ 2-  7 OK  8 Cancel":"3> 4<  7 OK  8 Exit");
  }else if(f.page==0){
    oled.print(!f.padsOK?"No MPR121":f.touchOnly?"Touch":"Breath");
    at(66,0);oled.print(f.dacOK?outputs[f.outputMode]:"MIDI only");
    at(0,14,f.labels==1?3:4);pitch(f.currentNote,f.labels==1);
    at(0,45);if(f.labels==2)pitch(f.currentNote,true);else oled.print(profiles[f.profile]);
    if(f.droneActive){at(66,45);oled.print("Drone ");pitch(f.droneNote,false);}
    bar(f.currentNote<0?0:f.lastCC2,127);
  }else if(f.page==1){
    pitch(f.currentNote,f.labels==1);at(71,0);oled.print("Bell");
    auto pad=[&f](int x,int y,int mask){
      if(f.activePads&mask)oled.fillCircle(x,y,4,1);else oled.drawCircle(x,y,4,1);
    };
    pad(115,4,2048);
    for(int j=0;j<8;j++){
      int x=j<4?3:70,y=17+13*(j%4);
      at(x,y-3);oled.print(j?char('0'+j):'T');
      if(!j){pad(x+19,y,1);pad(x+35,y,2);}
      else if(j<6)pad(x+19,y,1<<(j+1));
      else {int bit=j==6?128:512;pad(x+19,y,f.profile==2?3*bit:bit);if(f.profile!=2)pad(x+35,y,2*bit);}
    }
  }else if(f.page==2){
    oled.print(profiles[f.profile]);at(75,0);pitch(f.baseNote+f.transpose,false);
    at(0,14);oled.print("Oct ");oled.print(f.transpose/12);oled.print("  Semi ");oled.print(f.transpose%12);
    at(0,28);oled.print("Program ");oled.print(f.currentProgram+1);
    at(0,42);oled.print("Volume limit ");oled.print(f.volumePct);oled.print('%');
    at(0,55);oled.print("Drone ");pitch(f.droneActive?f.droneNote:-1,false);
  }else{
    oled.print("Pressure   ");oled.print(f.touchOnly?"Touch":f.breathArmed?"Ready":"Rest/check");
    at(0,14,2);oled.print(f.lastPressure);
    at(0,40);oled.print("Min ");oled.print(f.BREATH_THRESHOLD);oled.print("  Max ");oled.print(f.BREATH_MAX);
    bar(f.lastPressure,4095);
  }
  // Avoid a full SPI transfer when only invisible sensor values changed.
  static uint8_t sent[1024];
  const auto *pixels=oled.getBuffer();
  if(waking || memcmp(sent,pixels,sizeof sent)){
    oled.display();
    memcpy(sent,pixels,sizeof sent);
  }
}
#endif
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

  int pressure = lastPressure = getSmoothedPressure();
  uint16_t touched = padsOK ? readPads() : 0;
  if (inMenu) return;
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
    int targetNote = matched;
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

// Two linear 10k pots between 3V3 and AGND. Set false for a build
// without pots (menu controls level and the drone defaults to half).

constexpr int MASTER_PIN = 27, DRONE_PIN = 28;
static int masterLevel = 1024, droneLevel = 512;

static int readLevel(int pin, int previous, bool first) {
  analogRead(pin); // discard first conversion after switching ADC inputs
  const int raw = analogRead(pin);
  const int filtered = first ? raw : (previous * 12 + raw + 2) / 4;
  if (filtered <= 24) return 0;
  if (filtered >= 4070) return 1024;
  return (filtered + 2) / 4;
}

static void updateAudioPots() {
  static uint32_t stamp = 0;
  static bool first = true;
  if (!USE_AUDIO_POTS || !dacOK) return;
  const uint32_t now = millis();
  if (!first && now - stamp < 5) return;
  stamp = now;
  masterLevel = readLevel(MASTER_PIN, masterLevel, first);
  droneLevel = readLevel(DRONE_PIN, droneLevel, first);
  analogRead(PRESSURE_PIN); // restore ADC0 before the next breath scan
  first = false;
}

void loop() {
  if(USE_DAC) serviceRecorderAudio();
  scanRecorder();
#if USE_DAC
  updateAudioPots();
  const bool audible = dacOK && outputMode!=1 && !inMenu && !panicMuted;
  const int master = audible ? (masterLevel * volumePct + 50) / 100 : 0;
  setRecorderAudio(isBlowing ? currentNote : -1, lastCC2,
                   droneActive ? droneNote : -1, droneLevel, master);
  serviceRecorderAudio();
#endif
#if USE_DISPLAY
  sendView();
#endif
}
