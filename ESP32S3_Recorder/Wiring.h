#pragma once
/*
 * PicoRecorder ESP32-S3-Zero v16.1 | Wiring reference only.
 * Use GPIO numbers printed on the Waveshare board, NOT Arduino D aliases.
 * Power off before wiring. All grounds common. No 5 V on ESP32 GPIO.
 *
 * Optional motion: fit one 3.3 V I2C breakout with 3.3 V pull-ups.
 * 3V3 to supply, GND to GND, GPIO8 SDA and GPIO9 SCL shared with MPR121.
 * MPU6050 or ICM-20689: AD0 low 0x68 or high 0x69. ICM CS high for I2C.
 * BNO055: I2C mode, ADR low 0x28 or high 0x29. No interrupt pin needed.
 * +X towards bell, +Z towards front holes. Calibrate in Configurator 26.2.53.
 *
 * RF Plus harness -> ESP32-S3-Zero (normal 4 x 2 + SW9 wiring)
 * D0 -> 10   divided breath signal     D4 -> 8    SDA
 * D1 ->  4   row 1                    D5 -> 9    SCL
 * D2 ->  5   row 2                    D6 -> 11   column A
 * D3 ->  6   row 3                    D7 -> 12   column B
 * D8 ->  7   row 4                   D10 -> 13   SW9 to ground
 * D9 unused. Do not connect SW9 to the ESP32 EN or BOOT pad.
 *
 *           A (11)          B (12)
 * row 4     SW1 octave +    SW2 octave -
 * row 5     SW3 semitone +  SW4 semitone -
 * row 6     SW5 assignable  SW6 assignable
 * row 7     SW7 assignable  SW8 assignable
 * Each path: column -> normally open switch -> diode -> row.
 * BAT85S or 1N4148, one per switch, band toward row. No ground on SW1-8.
 * SW9 is a separate normally open switch to GND, no diode.
 *
 * MPR121: 3V3, GND, SDA 8, SCL 9. ADDR low (0x5A), IRQ open.
 * E0/E1 rear thumb left/right. E2-E6 front holes 1-5 in order.
 * E7/E8 hole 6 L/R. E9/E10 hole 7 L/R. E11 bell.
 * Keep all electrodes for both double and single-hole playing.
 *
 * PRESSURE_SENSOR 2: XGZP6847A 5 V 0-5 kPa, CFSensor v2.8 only.
 * 4 VIN (+5 V), 5 OUT, 6 GND. Leave pins 1, 2 and 3 open.
 * Use only on the verified module with pin 6 internally tied to ground.
 * PRESSURE_SENSOR 1: MPX5010GP 1 OUT, 2 GND, 3 +5V, leave 4-6 open.
 * Both: OUT -- 10k --+-- GPIO10 (ADC1)
 *                    +-- 15k -- GND
 * Use one divider only. Fit the 15k on the board for a removable sensor.
 *
 * Optional Adafruit TLV320DAC3100: VIN 5V, GND, SDA 8, SCL 9,
 * BCK 14, WSEL 15, DIN 16, RST 17 (small expansion pads).
 * Leave MCK and speaker terminals open. Use the headphone jack.
 * OPTIONAL THUMB JOYSTICK | COM-09426 passive analogue stick
 * Disconnect power. Nub facing you, contacts along the bottom towards
 * your chest. Read left to right. No diodes. Do not use 5 V.
 * 1 X -> GPIO1     2 supply -> 3V3     3 Y -> GPIO2     4 GND -> GND
 * USE_JOYSTICK 1, USE_AUDIO_POTS 0. Disconnect both pots first.
 * Leave GPIO10 for breath. No changes to switches or motion wiring.
 * With no joystick, leave USE_JOYSTICK 0.
 *
 * Two optional B10K pots: CW 3V3, CCW ground on each. Master wiper 1,
 * Drone Hold wiper 2. Leave USE_AUDIO_POTS at 0 without both pots.
 * GPIO3 unused. Leave USB 19/20 and onboard LED 21 alone.
 */
