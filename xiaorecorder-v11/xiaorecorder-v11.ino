/*
 * XIAORecorder v14.1 | Seeed Studio XIAO RP2040 | USB MIDI only
 * Adapted from Picocorder v11. OpenPipe PC9 settings, PC10 monitor and PC11 play mode.
 * Original Teensycorder © 2020 Michael Koopman, KOOP Instruments
 * https://www.koopinstruments.com/instrument-projects/teensycorder
 * Original sketch licensed under the GNU GPL, version 3 or any later version.
 * SPDX-License-Identifier: GPL-3.0-or-later
 * See LICENSE for terms and disclaimer of warranty.
 *

 * Earle Philhower Arduino-Pico core 6.5.0, Seeed XIAO RP2040, Adafruit TinyUSB.
 * Libraries: Adafruit TinyUSB, Adafruit MPR121, Adafruit BusIO.
 * USB powered. See XIAORecorder-wiring.pdf for schematic and component values.
 * D0 / GP26 = MPX5010GP via 10k series, 15k to ground.
 * D4 / GP6 = SDA, D5 / GP7 = SCL on Wire, 3.3 V MPR121 at 0x5A.
 * Default rows D1/D2 (left), D3/D8 (right). Shared columns D6/D7.
 * Reset/recalibrate: normally open switch from D10 to GND, no diode.
 * Each column -> NO switch -> diode anode -> striped cathode -> row.
 * Never connect a matrix switch to a common ground.
 *
 *    MPR121 ELECTRODE CHANNELS -> BRASS TOUCH FASTENERS (Top-to-Bottom Order)
 *    ------------------------------------------------------------------------
 *    ELE0  --->  Thumb Left (Rear Thumb - Left/Half-Hole)
 *    ELE1  --->  Thumb Right (Rear Thumb - Right/Main Hole)
 *    ELE2  --->  Finger 1 (Left Index)
 *    ELE3  --->  Finger 2 (Left Middle)
 *    ELE4  --->  Finger 3 (Left Ring)
 *    ELE5  --->  Finger 4 (Right Index)
 *    ELE6  --->  Finger 5 (Right Middle)
 *    ELE7  --->  Finger 6 Left (Right Ring - Left Hole)
 *    ELE8  --->  Finger 6 Right (Right Ring - Right Hole)
 *    ELE9  --->  Finger 7 Left (Right Pinky - Left Hole)
 *    ELE10 --->  Finger 7 Right (Right Pinky - Right Hole)
 *    ELE11 --->  Finger 8 Bell (Bell Hole Key)
 *
 */
#if !defined(ARDUINO_SEEED_XIAO_RP2040)
#error "Select Seeed XIAO RP2040 in the Earle Philhower RP2040 core."
#endif
#if !defined(USE_TINYUSB)
#error "Select Adafruit TinyUSB under Tools > USB Stack."
#endif

#include <Wire.h>
#include <EEPROM.h>
#include <Adafruit_MPR121.h>
#include <Adafruit_TinyUSB.h>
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

// --- MPR121 Software Self-Calibrating Touch Setup ---
Adafruit_MPR121 cap = Adafruit_MPR121();
#define I2C_SDA_PIN 6
#define I2C_SCL_PIN 7

// --- Pressure Sensor Setup (MPX5010GP via 10k/15k Divider) ---
#define PRESSURE_PIN 26           // GP26 = ADC0
int BREATH_THRESHOLD = 210; // ~0.17V after divider (just above ~149 zero-breath baseline)
int BREATH_MAX       = 1050;// ~0.85V after divider (~2.6 kPa strong blow; adjust to taste)
const int SMOOTH_SAMPLES   = 3;
int breathReadings[SMOOTH_SAMPLES];
int readIndex = 0;
long breathTotal = 0;

// Set false for the original 3x3 wiring in the PDF. See README for both layouts.
constexpr char firmwareVersion[] = "XIAO RP2040 recorder v14.1";
constexpr bool separateReset = true;
// Row-major switch IDs also define the bit order in the OpenPipe monitor.
enum ButtonId {
  BTN_UP_TL, BTN_UP_TR, BTN_UP_BL,
  BTN_UP_BR, BTN_LOW_TL, BTN_LOW_TR,
  BTN_LOW_BL, BTN_LOW_BR, BTN_META
};
constexpr uint8_t rowPins[] = {D1, D2, D3, D8};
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

// --- USB MIDI helpers ---
void sendMessage(uint8_t type, uint8_t a, uint8_t b) {
  const uint8_t status = type | (midiChannel - 1);
  uint8_t packet[4] = {uint8_t(type >> 4), status, a, b};
  if (TinyUSBDevice.mounted()) usbMidi.writePacket(packet);
}
void sendUsbNoteOn(uint8_t n,uint8_t v) { sendMessage(0x90,n,v); }
void sendUsbNoteOff(uint8_t n) { sendMessage(0x80,n,0); }
void sendUsbCC(uint8_t cc,uint8_t v) { sendMessage(0xb0,cc,v); }
void sendUsbProgramChange(uint8_t p) { sendMessage(0xc0,p,0); }
void sendUsbPitchBend(int offset) {
  int v=constrain(8192+offset,0,16383);
  sendMessage(0xe0,v&127,v>>7);
}

void replyFrame(const uint8_t *d,size_t n) {
  while (n) {
    uint8_t packet[4]={uint8_t(n>3 ? 4 : 4+n),0,0,0};
    size_t count=n>3 ? 3 : n;
    memcpy(packet+1,d,count);
    if (!usbMidi.writePacket(packet)) return;
    d+=count;
    n-=count;
  }
}

// Keep hands clear while the MPR121 establishes its baseline.
bool touchOnly = false;  // PC9 and factory defaults use breath.
int touchLevel=5, settleMs=4, graceMs=30, profile=1;
int rest[12], drops[12];
uint16_t activePads = 0;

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
    activePads = 0;
    return 0;
  }
  for (int i = 0; i < 12; ++i) {
    int value = filtered[2*i] | (filtered[2*i+1] << 8);
    drops[i] = (baseline[i] << 2) - value - rest[i];
    if (drops[i] >= touchLevel) activePads |= (1u << i);
    else if (drops[i] <= touchLevel - 2) activePads &= ~(1u << i);
  }
  return activePads;
}

// Arm only after a valid resting pressure. A railed ADC must never play a note.
// Keep saved thresholds absolute, including when the XIAO is powered on mid-breath.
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
  while (!cap.begin(0x5A, &Wire, 5, 3)) {
    if (Serial) Serial.println("MPR121 missing at 0x5A. Check D4 SDA and D5 SCL.");
    delay(1000);
  }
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
    p[6]<=30 && p[7]>=p[6]+4 && p[7]<=120 && p[8]<=(extended?10:8) && p[9]<=(extended?10:8);
}
void applyConfig(const uint8_t *p) {
  profile=p[0]; touchLevel=p[1]; BREATH_THRESHOLD=unpack14(p+2);
  BREATH_MAX=unpack14(p+4); settleMs=p[6]; graceMs=p[7];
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

void processFrame(const uint8_t *d, size_t length) {
  const uint8_t header[]={0xf0,0x7d,0x4f,0x50,0x26,1};
  if (length<10 || memcmp(d,header,6) || d[length-1]!=0xf7) return;
  uint8_t cmd=d[6], result=0;
  // GET 7 returns only the firmware version. PC9 settings stay unchanged.
  if (cmd==1 && length==10 && d[8]==7) {
    const uint8_t info[]={0xf0,0x7d,0x4f,0x50,0x26,1,100,d[7],'P','C',13,14,1,0xf7};
    replyFrame(info,sizeof(info));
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
        uint8_t storage[19]={'P',12};
        memcpy(storage+2,d+11,10);
        storage[12]=touchOnly;
        memcpy(storage+13,auxExtra,6);
        EEPROM.put(0,storage);
        if (!EEPROM.commit()) result=3;
      }
    }
  } else return;
  uint8_t reply[27]={0xf0,0x7d,0x4f,0x50,0x26,1,uint8_t(cmd|64),d[7],'P','C',9,result};
  int values[]={profile,touchLevel,BREATH_THRESHOLD&127,BREATH_THRESHOLD>>7,
    BREATH_MAX&127,BREATH_MAX>>7,settleMs,graceMs,AUX1_MODE,AUX2_MODE,
    activePads&127,activePads>>7,lastPressure&127,lastPressure>>7};
  for(int i=0;i<14;i++) reply[i+12]=values[i];
  reply[26]=0xf7;
  replyFrame(reply,sizeof(reply));

  // Supplement only live polls. Legacy configurators ignore this separate frame.
  if (cmd == 1 && d[8] == 6) {
    const uint16_t buttons = visibleButtons();
    const int offset = constrain(transpose, -8192, 8191) + 8192;
    const uint8_t state[] = {0xf0,0x7d,0x4f,0x50,0x26,1,98,reply[7],'P','C',10,
      uint8_t(buttons & 127), uint8_t(buttons >> 7),
      uint8_t(offset & 127), uint8_t(offset >> 7), midiChannel, currentProgram,
      uint8_t(portamentoOn | (droneActive << 1) | 4 | (touchOnly ? 8 : 0)), 0xf7};
    replyFrame(state,sizeof(state));
      const uint8_t extra[]={0xf0,0x7d,0x4f,0x50,0x26,1,99,reply[7],'P','C',12,
        auxExtra[0],auxExtra[1],auxExtra[2],auxExtra[3],auxExtra[4],auxExtra[5],0xf7};
      replyFrame(extra,sizeof(extra));
  }
}

void serviceMidi() {
  static uint8_t buf[64];
  static size_t used=0;
  uint8_t packet[4];
  for (int i=0;i<16 && usbMidi.readPacket(packet);i++) {
    uint8_t cin=packet[0]&15;
    if (cin<4 || cin>7) continue;
    if (packet[1]==0xf0) used=0;
    const size_t n=cin==4 ? 3 : cin-4;
    if (used+n>sizeof(buf)) {used=0;continue;}
    memcpy(buf+used,packet+1,n);
    used+=n;
    if(cin!=4){processFrame(buf,used);used=0;}
  }
}

void setup() {
  EEPROM.begin(64);
  uint8_t saved[19]={};
  EEPROM.get(0, saved);
  if (saved[0]=='P' && (saved[1]==9 || saved[1]==11 ||
      (saved[1]==12 && saved[12]<=1 && validExtra(saved+13))) && validConfig(saved+2,saved[1]==12)) {
    touchOnly = saved[1]==12 ? saved[12]!=0 : saved[1]==11;
    if (saved[1]==12) memcpy(auxExtra,saved+13,6);
    applyConfig(saved+2);
  }

  // Configure 12-bit ADC for smooth MPX5010GP readings
  analogReadResolution(12);

  // Initialize smoothing buffer
  for (int i = 0; i < SMOOTH_SAMPLES; i++) {
    breathReadings[i] = 0;
  }

  // D8 is a row in 4x2 and a column in 3x3. Only initialise active lines.
  for (int i=0; i<matrixRows; ++i) pinMode(rowPins[i], INPUT);
  for (int i=0; i<matrixCols; ++i) pinMode(colPins[i], INPUT_PULLUP);
  if (separateReset) pinMode(D10, INPUT_PULLUP);

  // The XIAO board variant maps Wire to GP6 / GP7.
  Wire.setSDA(I2C_SDA_PIN);
  Wire.setSCL(I2C_SCL_PIN);
  Wire.begin();

  // Initialize USB MIDI.
  TinyUSBDevice.detach();
  TinyUSBDevice.setProductDescriptor("XIAORecorder RP2040");
  usbMidi.setStringDescriptor("XIAORecorder RP2040");
  usbMidi.begin();
  delay(50);
  TinyUSBDevice.attach();

  // Short delay so power and hand movement settle before calibrating MPR121
  delay(600);

  Serial.begin(115200);
  calibrateTouchPads();
  if (Serial) Serial.println(firmwareVersion);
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
      sendUsbPitchBend(pressed ? PITCH_BEND_AMOUNT : 0);
      break;

    case AUX_PITCH_BEND_DOWN:
      sendUsbPitchBend(pressed ? -PITCH_BEND_AMOUNT : 0);
      break;

    case AUX_SUSTAIN:
      sendUsbCC(64, pressed ? 127 : 0);
      break;

    case AUX_MODULATION:
      sendUsbCC(1, pressed ? MOD_WHEEL_AMOUNT : 0);
      break;

    case AUX_PORTAMENTO:
      if (pressed) {
        portamentoOn = !portamentoOn;
        sendUsbCC(65, portamentoOn ? 127 : 0);
      }
      break;

    case AUX_DRONE_HOLD:
      if (pressed) {
        if (!droneActive && currentNote >= 0) {
          droneActive = true;
          droneNote = currentNote;
          sendUsbNoteOn(droneNote, 90);
        } else if (droneActive) {
          sendUsbNoteOff(droneNote);
          droneActive = false;
          droneNote = -1;
        }
      }
      break;

    case AUX_PROGRAM_NEXT:
      if (pressed) {
        currentProgram = (currentProgram + 1) % 128;
        sendUsbProgramChange(currentProgram);
      }
      break;

    case AUX_PROGRAM_PREV:
      if (pressed) {
        currentProgram = (currentProgram == 0) ? 127 : currentProgram - 1;
        sendUsbProgramChange(currentProgram);
      }
      break;
  }
}

constexpr uint8_t AUX_PANIC = 10;
bool panicMuted = false;
uint8_t activeCCButtons = 0;

void midiPanic() {
  panicMuted = true;
  // Release only controllers actually held, including user-assigned CCs.
  for (uint8_t i=0; i<4; ++i) {
    if (activeCCButtons & (1u << i)) sendUsbCC(auxExtra[i+2], 0);
  }
  activeCCButtons = 0;
  if (currentNote>=0) sendUsbNoteOff(currentNote);
  if (droneActive && droneNote>=0) sendUsbNoteOff(droneNote);
  currentNote = droneNote = -1;
  isBlowing = droneActive = portamentoOn = false;
  sendUsbCC(120,0); // All Sound Off
  sendUsbCC(64,0);
  sendUsbCC(65,0);
  sendUsbCC(123,0); // All Notes Off
  sendUsbCC(121,0); // Reset All Controllers
  sendUsbPitchBend(0);
  sendUsbCC(1,0);
  sendUsbCC(2,0);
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
    sendUsbCC(auxExtra[index+2], pressed ? 127 : 0);
  } else triggerAuxAction(mode,pressed);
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
    if (level == LOW) {
      recordedButtonPress(i);
      switch (i) {
        case BTN_UP_TL:  transpose += 12; break; // Octave Up
        case BTN_UP_TR:  transpose -= 12; break; // Octave Down
        case BTN_UP_BL:  transpose += 1;  break; // Semitone Up
        case BTN_UP_BR:  transpose -= 1;  break; // Semitone Down
        case BTN_LOW_TL: handleAux(2,true); break;
        case BTN_LOW_TR: handleAux(3,true); break;
        case BTN_LOW_BL: handleAux(0,true); break;
        case BTN_LOW_BR: handleAux(1,true); break;
        case BTN_META:
          midiPanic();
          transpose = 0;
          calibrateTouchPads();
          recordedButtonPress(i); // Show reset after the blocking calibration.
          break;
      }
    } else if (i>=4 && i<=7) {
      handleAux((i-2)%4,false);
    }
  }
  previous = raw;
}

// Require a new pitch to settle briefly. Breath release bypasses this filter.
int settledNote(int note, unsigned long now) {
  static int candidate = -1;
  static unsigned long since = 0;
  if (candidate != note) {
    candidate = note;
    since = now;
  }
  return now - since >= settleMs ? candidate : -1;
}

constexpr bool ENABLE_PAD_LOG = false;

void loop() {
  // Service USB MIDI.
  serviceMidi();

  static unsigned long scanStart = 0;
  if (micros() - scanStart < 1200) return;
  scanStart = micros();
  handleButtons();

  int pressure = lastPressure = getSmoothedPressure();
  uint16_t touched = readPads();
  int matched = settledNote(lookupNote(touched), millis());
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

  const bool gateOpen = touchOnly ? touched != 0 : breathGate(pressure);
  if (panicMuted) {
    if (!panicHeld && !gateOpen) panicMuted = false;
    return;
  }
  if (gateOpen) {
    // Map divided MPX5010GP reading to MIDI CC2 (Breath) & Note Velocity
    int constrainedPressure = constrain(pressure, BREATH_THRESHOLD, BREATH_MAX);
    int breathCC = touchOnly ? 100 : map(constrainedPressure, BREATH_THRESHOLD, BREATH_MAX, 1, 127);

    // Allow brief transitions, then silence an invalid fingering.
    static unsigned long lastMatch = 0;
    if (matched < 0) {
      if (currentNote >= 0 && millis() - lastMatch >= graceMs) {
        sendUsbNoteOff(currentNote);
        currentNote = -1;
        isBlowing = false;
        sendUsbCC(2, 0);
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
      sendUsbCC(2, breathCC);
      sendUsbNoteOn(currentNote, breathCC);
      lastCC2 = breathCC;
    } else {
      // Legato note change while blowing
      if (targetNote != currentNote) {
        sendUsbNoteOn(targetNote, breathCC);
        sendUsbNoteOff(currentNote);
        currentNote = targetNote;
      }
      // Continuous breath expression (MIDI CC 2)
      static unsigned long lastExpression = 0;
      if (breathCC != lastCC2 && millis() - lastExpression >= 6) {
        lastExpression = millis();
        sendUsbCC(2, breathCC);
        lastCC2 = breathCC;
      }
    }
  } else if (isBlowing) {
    // Breath stopped -> Note Off
    isBlowing = false;
    if (currentNote >= 0) {
      sendUsbNoteOff(currentNote);
      currentNote = -1;
    }
    sendUsbCC(2, 0);
    lastCC2 = 0;
  }


}
