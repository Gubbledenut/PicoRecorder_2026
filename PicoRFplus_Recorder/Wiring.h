#pragma once
/*
 * PicoRFplus_Recorder v16.3 | Wiring reference only
 * SW1 + SW2 reset octave. SW3 + SW4 reset semitone. No wiring changes.
 * Set options in PicoRFplus_Recorder.ino. Use USB power and common ground.
 * D0 breath via 10k / 15k divider. D4/D5 I2C for MPR121.
 *
 * OPTIONAL MOTION | Fit one 3.3 V compatible breakout before startup.
 * VCC/VIN -> 3V3, GND -> GND. Use only 3.3 V I2C pull-ups.
 * SDA -> D4 and SCL -> D5 in parallel with MPR121 at 0x5A.
 * MPU6050 / ICM-20689: AD0 low 0x68, high 0x69. Leave INT, XDA and XCL open.
 * BNO055: I2C mode, ADR low 0x28 or high 0x29. Check module straps.
 * Rigid mounting: +X towards bell, +Z out through front finger holes.
 * No joystick or switch rewiring required for motion. Starts disabled.
 * Configurator 26.2.53 > Motion control > calibrate still, enable, save.
 * With motion enabled, SW5 pauses and SW6 recalibrates by default.
 * See README.md and wiring sheet 6 for modes and gesture controls.
 *
 * D9 reserved output. USB and BLE MIDI only.
 * USE_JOYSTICK 0 (default) uses the original tables below.
 * USE_JOYSTICK 1 overrides BOTH matrix layouts. Move the D2 row to D11
 * and D3 row to D12, keeping the switch diodes. Flash before attaching
 * the joystick. Disconnect power for wiring. Verify the pad order first.
 * Core Electronics COM-09426. Nub facing you, pads along bottom towards
 * your chest. Read left to right. Pin 4 is nearest the mounting holes.
 * No joystick diodes. Use 3.3 V on pin 2 even though the listing says +5 V.
 * 1 X -> D2/A2      2 supply -> 3V3
 * 3 Y -> D3/A3      4 ground -> GND
 * Never share with row wires. Disconnect stick before reverting firmware.
 * Calibrate, enable and save in Configurator > Thumb joystick.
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
