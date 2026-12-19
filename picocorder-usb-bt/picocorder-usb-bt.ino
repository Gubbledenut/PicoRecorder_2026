/*
 * Picocorder USB + Bluetooth (BLE) MIDI
 * Raspberry Pi Pico W / Pico 2 W Port of KOOP Instruments Teensycorder
 *
 * Hardware:
 *   - 1x Raspberry Pi Pico W or Pico 2 W (Wireless model required for BLE MIDI)
 *   - 1x MPR121 12-Channel Capacitive Touch Sensor (I2C Address 0x5A)
 *   - 1x MPX5010GP Pressure Sensor (with 10k top / 15k bottom voltage divider -> 0.6x)
 *   - 9x Momentary Push Buttons (Common Ground)
 *
 * ============================================================================
 * ARDUINO IDE SETUP (REQUIRED BEFORE UPLOADING)
 * ============================================================================
 *   1. Board: Select "Raspberry Pi Pico 2 W" (or "Raspberry Pi Pico W")
 *   2. Tools -> USB Stack: Select "Adafruit TinyUSB"
 *   3. Tools -> IP/Bluetooth Stack: Select "IPv4 + Bluetooth"
 *   4. Libraries Required:
 *        - Adafruit MPR121 (via Library Manager)
 *        - Control Surface by Pieter P / tttapa (download ZIP from GitHub:
 *          https://github.com/tttapa/Control-Surface -> Sketch -> Include Library -> Add .ZIP)
 *
 * ============================================================================
 * COMPLETE PINOUT REFERENCE
 * ============================================================================
 *
 * 1. MPR121 CAPACITIVE TOUCH SENSOR -> RASPBERRY PI PICO 2 W
 *    ------------------------------------------------------
 *    MPR121 VCC / 3.3V  --->  Pico 3V3 (OUT)   [Physical Pin 36]
 *    MPR121 GND         --->  Pico GND         [Physical Pin 38]
 *    MPR121 SDA         --->  Pico GP4 (I2C0)  [Physical Pin 6]
 *    MPR121 SCL         --->  Pico GP5 (I2C0)  [Physical Pin 7]
 *    MPR121 ADDR        --->  Leave Unconnected (Defaults to 0x5A)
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
 * 2. MPX5010GP PRESSURE SENSOR -> RASPBERRY PI PICO 2 W
 *    ------------------------------------------------------
 *    (Facing sensor port, pins down, Pin 1 has the notch on the left)
 *    Pin 1 (Vout)  --->  [10k Resistor] ---> Pico GP26 (ADC0) [Physical Pin 31]
 *                                            + [15k Resistor] ---> Pico GND
 *    Pin 2 (GND)   --->  Pico GND         [Physical Pin 33]
 *    Pin 3 (Vs)    --->  Pico VBUS (5V)   [Physical Pin 40]
 *    Pins 4, 5, 6  --->  Leave Unconnected (Do NOT ground or tie to 5V)
 *
 * 3. MOMENTARY PUSH BUTTONS -> RASPBERRY PI PICO 2 W (All use INPUT_PULLUP)
 *    ------------------------------------------------------
 *    Common Ground Lug   --->  Pico GND   [Physical Pin 8]
 *    Upper Set - Top L   --->  Pico GP6   [Physical Pin 9]   (Octave +1)
 *    Upper Set - Top R   --->  Pico GP7   [Physical Pin 10]  (Octave -1)
 *    Upper Set - Bot L   --->  Pico GP8   [Physical Pin 11]  (Semitone +1)
 *    Upper Set - Bot R   --->  Pico GP9   [Physical Pin 12]  (Semitone -1)
 *    Lower Set - Top L   --->  Pico GP10  [Physical Pin 14]  (MIDI Ch +1)
 *    Lower Set - Top R   --->  Pico GP11  [Physical Pin 15]  (MIDI Ch -1)
 *    Lower Set - Bot L   --->  Pico GP12  [Physical Pin 16]  (Aux 1 - Configurable Below)
 *    Lower Set - Bot R   --->  Pico GP13  [Physical Pin 17]  (Aux 2 - Configurable Below)
 *    Meta Button         --->  Pico GP14  [Physical Pin 19]  (Reset / All Notes Off)
 * ============================================================================
 */

#include <Wire.h>
#include <Adafruit_MPR121.h>
#include <Control_Surface.h>
#include <MIDI_Interfaces/BluetoothMIDI_Interface.hpp>

// ============================================================================
// CUSTOM AUXILIARY BUTTON CONFIGURATION (GP12 & GP13)
// ============================================================================
// Available Action Modes (set AUX1_MODE and AUX2_MODE below):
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
const int AUX1_MODE = AUX_PITCH_BEND_DOWN; // Lower Set - Bottom Left  (GP12)
const int AUX2_MODE = AUX_MODULATION;      // Lower Set - Bottom Right (GP13)

// Tuning values for Aux actions:
const int PITCH_BEND_AMOUNT = 4096; // Range: 0 to 8191 (4096 = half of full bend wheel range)
const int MOD_WHEEL_AMOUNT  = 90;   // Range: 0 to 127 (CC 1 vibrato depth when held)
// ============================================================================

// --- Dual MIDI Interfaces (Simultaneous Wired USB MIDI + Wireless BLE MIDI) ---
USBMIDI_Interface midi_usb;
BluetoothMIDI_Interface midi_ble;

// --- MPR121 Setup ---
Adafruit_MPR121 cap = Adafruit_MPR121();
#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5

// --- Pressure Sensor Setup (MPX5010GP via 10k/15k Divider) ---
#define PRESSURE_PIN 26           // GP26 = ADC0
const int BREATH_THRESHOLD = 210; // ~0.17V after divider (just above ~149 zero-breath baseline)
const int BREATH_MAX       = 1050;// ~0.85V after divider (~2.6 kPa strong blow; adjust to taste)
const int SMOOTH_SAMPLES   = 8;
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
uint8_t midiChannel = 1;  // 1..16 (converted to 0-based Channel(ch - 1) when sending)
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

const int NUM_FINGERINGS = sizeof(fingeringTable) / sizeof(fingeringTable[0]);

// --- Helper Functions to Broadcast MIDI to Both USB and BLE Simultaneously ---
Channel getCSChannel() {
  return Channel(midiChannel - 1); // Control Surface uses 0-indexed channels (0..15)
}

void sendDualNoteOn(uint8_t note, uint8_t velocity) {
  MIDIAddress addr { note, getCSChannel() };
  midi_usb.sendNoteOn(addr, velocity);
  midi_ble.sendNoteOn(addr, velocity);
}

void sendDualNoteOff(uint8_t note) {
  MIDIAddress addr { note, getCSChannel() };
  midi_usb.sendNoteOff(addr, 0);
  midi_ble.sendNoteOff(addr, 0);
}

void sendDualCC(uint8_t controller, uint8_t value) {
  MIDIAddress addr { controller, getCSChannel() };
  midi_usb.sendControlChange(addr, value);
  midi_ble.sendControlChange(addr, value);
}

void sendDualPitchBend(int bendOffset) {
  // Control Surface Pitch Bend expects 14-bit unsigned value (0..16383, center = 8192)
  uint16_t bend14 = constrain(8192 + bendOffset, 0, 16383);
  midi_usb.sendPitchBend(getCSChannel(), bend14);
  midi_ble.sendPitchBend(getCSChannel(), bend14);
}

void sendDualProgramChange(uint8_t program) {
  MIDIAddress addr { program, getCSChannel() };
  midi_usb.sendProgramChange(addr);
  midi_ble.sendProgramChange(addr);
}

void setup() {
  // Configure 12-bit ADC for smooth MPX5010GP readings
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

  // Initialize MPR121 (Address 0x5A)
  // Touch threshold = 12, Release threshold = 6 (adjust if brass fasteners are overly/under sensitive)
  if (!cap.begin(0x5A, &Wire, 12, 6)) {
    while (1) {
      delay(100); // Halt if MPR121 is not detected
    }
  }
}

int getSmoothedPressure() {
  breathTotal -= breathReadings[readIndex];
  breathReadings[readIndex] = analogRead(PRESSURE_PIN);
  breathTotal += breathReadings[readIndex];
  readIndex = (readIndex + 1) % SMOOTH_SAMPLES;
  return breathTotal / SMOOTH_SAMPLES;
}

int lookupNote(uint16_t touchedMask) {
  // Mask out any bits above channel 11
  touchedMask &= 0x0FFF;

  for (int i = 0; i < NUM_FINGERINGS; i++) {
    if (fingeringTable[i].mask == touchedMask) {
      return baseNote + transpose + fingeringTable[i].semitone;
    }
  }
  return currentNote; // Hold last valid note during brief finger transitions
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

void handleButtons() {
  for (int i = 0; i < 9; i++) {
    bool reading = digitalRead(buttonPins[i]);

    // Detect press (HIGH -> LOW)
    if (reading == LOW && lastButtonState[i] == HIGH) {
      delay(15); // Simple debounce
      if (digitalRead(buttonPins[i]) == LOW) {
        switch (buttonPins[i]) {
          case BTN_UP_TL:  transpose += 12; break; // Octave Up
          case BTN_UP_TR:  transpose -= 12; break; // Octave Down
          case BTN_UP_BL:  transpose += 1;  break; // Semitone Up
          case BTN_UP_BR:  transpose -= 1;  break; // Semitone Down
          case BTN_LOW_TL: midiChannel = (midiChannel % 16) + 1; break;
          case BTN_LOW_TR: midiChannel = (midiChannel == 1) ? 16 : midiChannel - 1; break;
          case BTN_LOW_BL: triggerAuxAction(AUX1_MODE, true); break;
          case BTN_LOW_BR: triggerAuxAction(AUX2_MODE, true); break;
          case BTN_META:
            // All Notes Off / Reset transpose, pitch bend, sustain, and drone
            if (currentNote >= 0) {
              sendDualNoteOff(currentNote);
              currentNote = -1;
            }
            if (droneActive && droneNote >= 0) {
              sendDualNoteOff(droneNote);
              droneActive = false;
              droneNote = -1;
            }
            sendDualPitchBend(0);
            sendDualCC(64, 0);
            sendDualCC(1, 0);
            transpose = 0;
            break;
        }
      }
    }
    // Detect release (LOW -> HIGH) for momentary Aux actions (Pitch Bend, Sustain, Modulation)
    else if (reading == HIGH && lastButtonState[i] == LOW) {
      if (buttonPins[i] == BTN_LOW_BL) {
        triggerAuxAction(AUX1_MODE, false);
      } else if (buttonPins[i] == BTN_LOW_BR) {
        triggerAuxAction(AUX2_MODE, false);
      }
    }

    lastButtonState[i] = reading;
  }
}

void loop() {
  // Keep both USB MIDI and BLE MIDI stacks serviced
  MIDI_Interface::updateAll();

  handleButtons();

  int pressure = getSmoothedPressure();
  uint16_t touched = cap.touched();

  if (pressure > BREATH_THRESHOLD) {
    // Map divided MPX5010GP reading to MIDI CC2 (Breath) & Note Velocity
    int constrainedPressure = constrain(pressure, BREATH_THRESHOLD, BREATH_MAX);
    int breathCC = map(constrainedPressure, BREATH_THRESHOLD, BREATH_MAX, 1, 127);

    int targetNote = lookupNote(touched);
    if (targetNote < 0) targetNote = baseNote + transpose; // Default note if unmatched fingering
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
      if (abs(breathCC - lastCC2) >= 1) {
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

  delay(3); // ~333 Hz loop rate for responsive articulation
}
