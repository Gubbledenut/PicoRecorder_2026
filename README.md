# PicoRecorder 2026

MIDI Baroque recorder firmware for Raspberry Pi Pico 2 W, Seeed Studio XIAO and Waveshare ESP32-S3-Zero. All four builds use the MPR121 touch controller.

[PicoRecorder Configurator](https://gubbledenut.github.io/PicoRecorder_2026/) · [Recorder app guide](docs/README.md) · [Shared OpenPipe Configurator](https://gubbledenut.github.io/openpipe-chanter-2026/) · [Connection and audio guide](https://github.com/Gubbledenut/openpipe-chanter-2026/blob/main/docs/README.md) · [Recorder changelog](CHANGELOG.md)

## Boards and wiring

| Board | Sketch | Version | Wiring |
| --- | --- | --- | --- |
| Raspberry Pi Pico 2 W · USB, BLE and Wi-Fi | [Pico2w_Recorder](Pico2w_Recorder/Pico2w_Recorder.ino) | 16.6 | [Motion, joystick and wiring](Pico2w_Recorder/README.md) |
| XIAO nRF52840 Plus · USB and BLE | [PicoRFplus_Recorder](PicoRFplus_Recorder/PicoRFplus_Recorder.ino) | 16.7 | [Wiring and motion](PicoRFplus_Recorder/PicoRecorder-nRF52840-Plus-wiring.pdf) |
| XIAO RP2040 · USB | [PicoRP2040_Recorder](PicoRP2040_Recorder/PicoRP2040_Recorder.ino) | 14.2 | [Wiring](PicoRP2040_Recorder/XIAORecorder-wiring.pdf) |
| Waveshare ESP32-S3-Zero · USB and BLE | [ESP32S3_Recorder](ESP32S3_Recorder/ESP32S3_Recorder.ino) | 16.7 | [Illustrated pinout](ESP32S3_Recorder/ESP32S3-Recorder-Pinout.pdf) |

Keep each sketch and its companion files together. Open Wiring.h in the Arduino IDE tab list for the pinout. See the [Pico 2 W](Pico2w_Recorder/README.md), [XIAO nRF52840 Plus](PicoRFplus_Recorder/README.md), [XIAO RP2040](PicoRP2040_Recorder/README.md) or [ESP32-S3-Zero](ESP32S3_Recorder/README.md) build notes before compiling.

The ESP32-S3-Zero runs USB and BLE MIDI together. Use the Pico 2 W for optional TLV320DAC3100 headphone audio. Wi-Fi is off. Follow its board guide for the USB settings and first upload.

## PicoRecorder Configurator

The recorder-only app opens with **Bressan Alto · A440** and offers **1740 Traverso** under Sample set. It also imports personal sample banks for browser playback. See the [app guide](docs/README.md) for offline use and hosting. Configurator 26.x references below refer to the shared OpenPipe app. PicoRecorder Configurator 1.15.5 shares its version number with Local Configurator 1.15.5-L.

1. Connect the recorder by USB data cable. Open Configurator, choose **Connect MIDI**, allow MIDI and SysEx access and select your recorder.
2. Choose **Touch** or **Breath** and apply the change. In Breath mode, blow while covering a fingering. In Touch mode, use the pads alone.
3. Turn on the speaker to hear Bressan Alto at A440. Check **Playing** and expand **Fingering Chart** to see which pads are active.
4. Try the controls below. The recorder sends MIDI on channel 1.

**Apply all changes** appears when recorder edits are pending. It sends them together for the current session. Use **Save as startup** to keep them after power-off.

## Firmware identification

Configurator 26.2.33 and later show the firmware version above Notes. Earlier firmware still connects but cannot report its version.

## Fingering profiles

In **Fingering Setup**, **Apply** changes the profile until restart. **Set as default** saves it together with the recorder’s currently applied settings. To see the live chart, expand **Fingering Chart**. In the contact strip, the upper dot of a pair is the left pad and the lower dot is the right pad. The chart highlights the matched fingering.

Choose **Double Hole Recorder** (formerly V8, the factory default) or **Single Hole Recorder**. Saved Original Teensycorder settings still work. That profile is hidden from the menu, so you cannot reselect it there after switching.

Where the chart shows ⊖ on hole 7, rest the right little finger on either or both pads or lift it. Follow the exact open and closed markings elsewhere. Double Hole keeps independent left and right contacts for chromatic fingerings.

| Profile | Editable chart | Printable chart |
| --- | --- | --- |
| Double Hole Recorder | [SVG](https://gubbledenut.github.io/openpipe-chanter-2026/fingering-charts/Picocorder_V8_fingering.svg) | [PDF](https://gubbledenut.github.io/openpipe-chanter-2026/fingering-charts/Picocorder_V8_fingering.pdf) |
| Original Teensycorder | [SVG](https://gubbledenut.github.io/openpipe-chanter-2026/fingering-charts/Teensycorder_Original_fingering.svg) | [PDF](https://gubbledenut.github.io/openpipe-chanter-2026/fingering-charts/Teensycorder_Original_fingering.pdf) |
| Single Hole Recorder | [SVG](https://gubbledenut.github.io/openpipe-chanter-2026/fingering-charts/Teensycorder_single_fingering.svg) | [PDF](https://gubbledenut.github.io/openpipe-chanter-2026/fingering-charts/Teensycorder_single_fingering.pdf) |

## Single Hole Recorder in v14

Use OpenPipe Configurator 26.2.34 or later. In **Fingering Setup**, select **Single Hole Recorder**. Choose **Apply** to try it or **Set as default** to retain it after power off.

For hole 6, either ELE7 or ELE8 or both count as closed. Hole 7 works the same way with ELE9 and ELE10. Thumb pads stay independent. The chart uses ● for closed, ○ for open and ⊖ for either. Leave hole 5 open for G♯5 and cover it for B5 with the other pads unchanged.

You can rest the right little finger on either or both pads of hole 7 wherever the chart shows ⊖. Of the 38 fingerings, 31 allow this. Leave both pads open for C♯4, D4 and D♯5. Cover at least one for B3, C4, F4 and the all-front-holes D5. The other D5 (hole 2 alone) allows either position.

The 38 fingerings cover B3 through G6. The two previous profiles and their saved IDs are unchanged. Compile the current sketch for your board. Earlier prebuilt files do not contain this profile.

## Programmable switches

SW1 and SW2 shift octave up and down. SW3 and SW4 shift semitones up and down. SW9 sends MIDI Panic, restores the C4 reference and recalibrates the touch pads. Leave the pads untouched for about 1.5 seconds. Saved settings are preserved.

Choose actions for SW5 to SW8 in the recorder settings. On Pico 2 W v16.6 SW5 and SW6 default to DAC volume up and down. Other boards retain their previous defaults. MIDI CC sends 127 on press and 0 on release. Choose a controller from 0 to 119 and avoid CC2, which carries breath. MIDI Panic stops notes and resets controllers on channel 1. Release the panic button and stop blowing or lift all fingers in touch mode before playing again.

## Joystick and motion

On supported Pico 2 W, RF Plus and [ESP32-S3-Zero](ESP32S3_Recorder/README.md#optional-thumb-joystick) builds (Configurator 26.2.54 or later), open **Thumb joystick**, release the stick, calibrate, enable and choose **Save joystick as default**. Check the board wiring guide before enabling a joystick.

Motion starts disabled. Hold the recorder still in your usual playing position, calibrate, enable and apply. Save motion as default to keep the reference and assignments. The default motion keys are SW7 and SW8 on Pico 2 W v16.6 and SW5 and SW6 on RF Plus and ESP32-S3. Quick gestures have a separate checkbox.

With Configurator **26.2.53** and firmware **16.0** or later, fit one MPU6050, ICM-20689 or BNO055 on the MPR121 bus. Use GP4/GP5 on Pico 2 W, D4/D5 on RF Plus or GPIO8/GPIO9 on ESP32-S3-Zero (SDA/SCL). Stop playing and choose **Scan again** to check addresses and chip IDs. See each board’s Wiring.h for details.

For optional nine-axis compass heading with BNO055, choose **Set sensor mode**, wait for **Ready**, then recalibrate and save.

## Pico 2 W wireless playback

**Pico 2W Wireless** (Pico2w_Recorder v16.6) — Connect by USB MIDI and expand **Wireless** to reveal the device password or select a startup mode. Save the mode and power cycle to switch. Choose **All connections** for simultaneous USB MIDI, Bluetooth MIDI and Wi-Fi. Existing saved modes are preserved. For Wi-Fi, join **Pico2w WIFI** and open **http://192.168.4.1/** on the connected phone. Tap **Speaker muted** on the local page to play Traverso through the browser. USB MIDI stays available in every mode.

## Android audio

For PicoRecorder, try **Android · 48 kHz** with either engine. It requests 48 kHz and reduces recorder gain by 6 dB. Standard uses 12 ms crossfades and reuses sample buffers. Enhanced uses a 4 ms gain smoothing time constant. Repeated updates of a held note preserve its position. Choose Auto to return to normal playback. This setting applies to Configurator only.

## Credits and attribution

[Teensycorder](https://www.koopinstruments.com/instrument-projects/teensycorder) was developed by **Michael Koopman of KOOP Instruments**. The original Teensy 3.2 sketch is © 2020 Michael Koopman, licensed under the [GNU GPL version 3 or later](https://www.gnu.org/licenses/gpl-3.0.html). See the [licence text](LICENSE).

The Pico adaptation uses an MPR121 for touch sensing and adds USB and Bluetooth MIDI support on the Pico.

OpenPipe 2026 is maintained by David Jacobs and builds on OpenPipe by Xulio Coira and OpenPipe Labs. The Bressan Alto samples come from [The Bate Collection, University of Oxford](https://www.bate.ox.ac.uk/soundfonts). The browser configurator uses Traverso recordings by Itai Weissman of [Dgtal Revival](https://www.dgtalrevival.com/), used with permission.
