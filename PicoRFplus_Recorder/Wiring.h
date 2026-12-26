#pragma once
/*
 * PicoRFplus_Recorder v15.11 | Wiring reference only
 * Set options in PicoRFplus_Recorder.ino. Use USB power and common ground.
 * D0 breath via 10k / 15k divider. D4/D5 I2C for MPR121.
 * D9 and D11-D13 unused. USB and BLE MIDI only.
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
 * Select PRESSURE_SENSOR in the main sketch. Use only one sensor.
 * 2 (default) XGZP6847A 5 V module, 0-5 kPa: pin 1 open, 2 and 4 USB 5 V,
 *   3 and 6 GND, pin 5 OUT. Verify the pin 1 mark on the module.
 * 1 MPX5010GP: pin 3 to USB 5 V, pin 2 to GND, pin 1 OUT.
 * Either sensor: OUT -> 10 kOhm -> D0. Fit 15 kOhm from D0 to GND.
 * Never apply 5 V to GPIO. Use 3.3 V for MPR121 power and I2C.
 *
 * Default separateReset = true. Use one BAT85S or 1N4148 per matrix switch.
 * Row     D6                   D7
 * D1      SW1 octave up        SW2 octave down
 * D2      SW3 semitone up      SW4 semitone down
 * D3      SW5 programmable     SW6 programmable
 * D8      SW7 programmable     SW8 programmable
 * SW9 sends MIDI Panic, resets pitch and recalibrates touch.
 *
 * Legacy separateReset = false: rows D1/D2/D3, columns D6/D7/D8.
 * SW1 to SW9 in row order, nine diodes. Leave D10 open. See README.md.
 */
