# PicoRecorder firmware history

[Recorder guide](README.md) · [Shared Configurator history](https://github.com/Gubbledenut/openpipe-chanter-2026/blob/main/docs/CHANGELOG.md) · [Full recorder history](https://github.com/Gubbledenut/PicoRecorder_2026/commits/main/)

Versions vary by board. Check the [board table](README.md#boards-and-wiring) before choosing a sketch.

## 16.7 · ESP32-S3-Zero

USB and BLE MIDI only. Removes the DAC, local samples, audio pots and audio library dependency. Adds saved electrode trims, live sensor readings, noise correction, thumb release, flattement, paired pitch resets and Single Hole bell fallback. The optional joystick uses GPIO1 and GPIO2 independently of motion.

## 16.6 · Pico 2 W

Adds live electrode levels, individual sensitivity trims, noise correction, thumb release controls, flattement and remote calibration in both MIDI Configurators. Sensor defaults save separately. The DAC stays on GP2 and GP3.

## 16.5.1 · Pico 2 W

Check DAC bus levels and try the address up to three times at startup. Serial Monitor identifies the failed setup stage. The two-field MIDI version stays at 16.5. Wiring is unchanged from 16.5.

## 16.5 · Pico 2 W

Move DAC SDA and SCL to GP2 and GP3 (physical pins 4 and 5) for dedicated I²C1 control at 100 kHz. Keep the touch and motion sensors on GP4 and GP5. Power, reset and I²S connections stay unchanged.

## 16.4 · Pico 2 W

The MPR121 starts at 100 kHz and retries automatically after failed setup or repeated scan errors. Calibration runs in steps to keep MIDI responsive. Serial Monitor at 115200 baud reports touch, DAC and motion status. Optional DAC audio remains enabled by default.

## 16.3 · Pico 2 W and RF Plus

Both boards support SW1 + SW2 to reset octave and SW3 + SW4 to reset semitone independently. RF Plus otherwise retains its existing controls and MIDI-only output.

Pico 2 W adds 32 Bressan Alto A440 samples for the optional DAC and Wi-Fi player, with C4 as the starting pitch. SW5 and SW6 default to headphone volume. Motion defaults to SW7 and SW8. Saved assignments take priority. Use Configurator 26.2.68 or the recorder Wi-Fi page to change them.

## 16.2 · RF Plus only

Added per-pad noise calibration, adjustable triggers, thumb release controls and optional MIDI flattement. Configurator 26.2.61 can monitor and save these separately.

## 16.1 · Pico 2 W, RF Plus and ESP32-S3-Zero / 14.2 · XIAO RP2040

Use Configurator 26.2.59 for matching charts.

Double Hole Recorder replaces the V8 display name. Single Hole, Double Hole and saved Original fingerings allow the little finger to rest on hole 7 where pitch permits. Original remains available to instruments with that preset saved, but is hidden from the menus.

## 16.0 · Pico 2 W, RF Plus and ESP32-S3-Zero

- ESP32-S3-Zero gains an optional thumb joystick on GPIO1/2 in place of the two pots. Use Configurator 26.2.54 for joystick setup. The option defaults off.
- Pico 2 W adds ICM-20689 detection to MPU6050 and BNO055. ESP32-S3-Zero gains all three motion options. Both use the RF Plus diagnostics, calibration, switch overrides and optional gestures over USB and BLE MIDI.
- RF Plus retains its 15.20 motion behaviour. Use Configurator 26.2.53 or later for v16 discovery. Motion is optional. XIAO RP2040 remains on 14.1.

## XIAO nRF52840 Plus

- **15.20** added ICM-20689 recognition, including modules reporting chip ID 0x98. Motion diagnostics show detected addresses and IDs.
- Earlier RF Plus updates added MPU6050 and BNO055 motion control, optional thumb joystick, latency adjustments and selectable pressure calibration. XGZP6847A became the default with MPX5010GP still selectable.

## Raspberry Pi Pico 2 W

- **15.18** supports optional MPU6050 and BNO055 motion control alongside the thumb joystick. The wireless and recorder builds now share one sketch.
- **15.16** improved held-note filtering for T1, T12 and hole 2 and reported failed MPR121 scans.
- **15.15** added simultaneous USB MIDI, BLE MIDI and Wi-Fi. Earlier wireless work added onboard Traverso playback and offline BLE support.
- **15.12** introduced the Wi-Fi test sketch, local controls and USB mode selection. The SH1106 build was retired.

## Waveshare ESP32-S3-Zero

- **15.16** introduced the recorder port with USB and BLE MIDI, RF Plus switch layout and optional TLV320DAC3100 headphone audio.

## Shared recorder milestones

- **14.1** updated the XIAO RP2040 sketch. The Original and V8 charts and playback were corrected so either half of hole 6 may be open or closed for G♯4.
- **14** added Single Hole Recorder on Pico and both XIAOs. Configurator 26.2.34 supports the new profile. Existing profile IDs were retained.
- **13** fixed MIDI output to channel 1 and added programmable SW5–8, momentary CC and MIDI Panic. SW9 gained panic on reset and releases held CCs. Earlier firmware retains its original controls.
- **9** added OpenPipe configuration and selection between the original Teensycorder and Picocorder V8 tables.
