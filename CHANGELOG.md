# PicoRecorder firmware history

[Recorder guide](README.md) · [Shared Configurator history](https://github.com/Gubbledenut/openpipe-chanter-2026/blob/main/docs/CHANGELOG.md) · [Full recorder history](https://github.com/Gubbledenut/PicoRecorder_2026/commits/main/)

Versions vary by board. Check the [board table](README.md#boards-and-wiring) before choosing a sketch.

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

- **14.1** is the current XIAO RP2040 sketch. The Original and V8 charts and playback were corrected so either half of hole 6 may be open or closed for G♯4.
- **14** added Single Hole Recorder on Pico and both XIAOs. Configurator 26.2.34 supports the new profile. Existing profile IDs were retained.
- **13** fixed MIDI output to channel 1 and added programmable SW5–8, momentary CC and MIDI Panic. SW9 gained panic on reset and releases held CCs. Earlier firmware retains its original controls.
- **9** added OpenPipe configuration and selection between the original Teensycorder and Picocorder V8 tables.
