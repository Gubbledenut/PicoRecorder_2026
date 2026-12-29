#pragma once
/*
 * Pico2w_Recorder | Wiring reference only
 * Edit build options in Pico2w_Recorder.ino. P numbers are physical Pico pins.
 * Power off before wiring. GPIO is 3.3 V only. Use common ground.
 *
 * OPTIONAL MPU6050, ICM-20689 OR BNO055 | Motion control, auto-detect on boot, initially off
 * Disconnect power. Use a 3.3 V compatible breakout with 3.3 V pull-ups.
 * Fit one 3.3 V compatible breakout. VCC/VIN -> 3V3 OUT P36, GND -> P38.
 * ICM-20689: same AD0 options as MPU6050. Use I2C mode (CS high). ID 0x98.
 * MPU6050: AD0 -> GND (0x68) or 3V3 (0x69). INT, XDA and XCL unused.
 * BNO055: use I2C mode. ADR low (0x28) or high (0x29). Leave its
 * factory straps if set for I2C. Keep reset inactive per breakout guide.
 * SDA -> GP4 P6, SCL -> GP5 P7 in parallel with the MPR121.
 * Never apply 5 V to the I2C lines.
 * Mount +X toward the bell, +Z out through the front finger holes.
 * Configurator 26.2.68 > Motion control > calibrate still, enable, apply,
 * then save. SW7 pauses, SW8 re-centres while enabled by default.
 * See README.md and wiring PDF page 6 for defaults and quick gestures.
 *
 * THUMB JOYSTICK | USE_JOYSTICK 1
 * Core Electronics COM-09426. Nub facing you, pads along bottom towards
 * your chest. Read left to right. Pin 4 is nearest the mounting holes.
 * No joystick diodes. Use 3.3 V on pin 2 even though the listing says +5 V.
 * 1 X -> P32 GP27 ADC1    2 supply -> P36 3V3 OUT
 * 3 Y -> P34 GP28 ADC2    4 ground -> P33 AGND
 * Never use 5 V. Leave GP26 for breath. SW1-SW9 unchanged.
 * Calibrate centre, enable and save in Configurator > Thumb joystick.
 * Set USE_JOYSTICK 0 if omitted. Do not fit potentiometers.
 *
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
 *    Keep SDA and SCL apart. For runs over 10 cm route SDA, 3V3, GND, SCL
 *    in that order (NXP UM10204). Check Sensor diagnostics on the Wi-Fi page.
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
 * 2. PRESSURE SENSOR -> RASPBERRY PI PICO 2 W
 *    XGZP6847A 5 V module: leave 1 open, 2+4 to VBUS, 3+6 to AGND.
 *    Pin 5 OUT via 10k to GP26, with 15k from GP26 to AGND.
 *    MPX5010GP only:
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
 *    Lower Set - Top L   --->  Pico GP10  [Physical Pin 14]  (SW5 DAC volume +)
 *    Lower Set - Top R   --->  Pico GP11  [Physical Pin 15]  (SW6 DAC volume -)
 *    Lower Set - Bot L   --->  Pico GP12  [Physical Pin 16]  (SW7 programmable)
 *    Lower Set - Bot R   --->  Pico GP13  [Physical Pin 17]  (SW8 programmable)
 *    Meta Button         --->  Pico GP14  [Physical Pin 19]  (SW9 panic / reset / recalibrate)
 * ============================================================================

 * 4. ADAFRUIT TLV320DAC3100   |   Headphone output
 *    VIN   GND   SDA   SCL   BCK    WSEL   DIN    RST
 *    P40   P23   P4    P5    P21    P22    P24    P25
 *    VBUS  GND   GP2   GP3   GP16   GP17   GP18   GP19
 *    Dedicated I2C1 (Wire1). Keep sensors on GP4/GP5. MCK and speaker terminals open.
 *
 * 5. USE_DAC 1 enables Bressan Alto A440 on headphones. No pots.
 *    SW5 + SW6 mute/restore when assigned to volume. Hold to repeat.
 *    SW1 + SW2 reset octave. SW3 + SW4 reset semitone. Base C4.
 *    Saved switch and motion assignments override factory defaults.
 *
 * 6. BYPASS AND BREATH INPUT
 *    For long leads or missing local bypass, add 100 nF ceramic from
 *    supply to ground at the pressure sensor module.
 *    Both 5 V sensors use OUT -> 10k -> GP26 with 15k from GP26 to
 *    AGND. XGZP6847A module connections above are for its DIP header.
 *    Refer to the illustrated ../Pico2w_Recorder/Pico2w-Wiring.pdf for orientation.
 */
