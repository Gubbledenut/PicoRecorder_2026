# PicoRFplus_Recorder v15.17 • XIAO nRF52840 Plus

USB and Bluetooth MIDI recorder with three fingering profiles, touch or breath activation and nine switches. Use Configurator’s speaker button or an external MIDI instrument for sound. This build has no onboard playback.

[Schematic with optional joystick supplement and component list](PicoRecorder-nRF52840-Plus-wiring.pdf) · [Main sketch](PicoRFplus_Recorder.ino)

## Optional thumb joystick

Leave `USE_JOYSTICK 0` for existing wiring. The original four sheets and tables below describe that build. Joystick support needs two switch rows moved, for both matrix layouts. With power disconnected, move the entire row wires first. Keep the switch diodes in place.

[Core Electronics COM-09426](https://core-electronics.com.au/thumb-slide-joystick.html) customer pinout. Face the nub towards you with the pads underneath along the bottom edge pointing towards your chest. Count left to right. **Pin 4 is closest to the mounting holes.** The listing uses +5 V for an Arduino. Use **3.3 V on pin 2** here to keep the wipers within the recorder’s input range. Verify orientation with power disconnected. No joystick diodes.

| Original connection | Joystick build |
| --- | --- |
| Row on D2 (SW3/4 in 4×2) | D11 |
| Row on D3 (SW5/6 in 4×2) | D12 |
| 1 · X output | A2 / D2 |
| 2 · Supply | 3V3 |
| 3 · Y output | A3 / D3 |
| 4 · Ground | GND |

Never connect the wipers to 5 V or share them with the original rows. All nine switches, breath and MPR121 remain available. D11 and D12 refer to the Plus board pad labels.

1. With the stick disconnected, set `USE_JOYSTICK 1` and upload. Disconnect power before attaching the stick. Disconnect the stick before reverting to original firmware.
2. Connect to PicoRecorder nRF in Configurator 26.2.47. Open **Thumb joystick**, stop playing, release Drone Hold and select **Calibrate centre** with the stick released.
3. Verify movement, invert axes if needed, enable and apply. Left/right bend pitch, up adds modulation and down reduces expression. Match the external synth bend range (default ±2 semitones).
4. Select **Save joystick as default** to retain the calibration and assignments. Joystick output starts disabled on first use.

## Pressure sensor selection

Set `PRESSURE_SENSOR` near the top of the main sketch before compiling. Use one sensor and one divider. Check the pin 1 marking before connecting power.

| Selection | Sensor | +5 V | Ground | OUT | Rest / onset / full (ADC counts) |
| --- | --- | --- | --- | --- | --- |
| 2 (default) | XGZP6847A 5 V, 0–5 kPa, 0.5–4.5 V | 2 and 4 | 3 and 6 | 5 | 341 / 403 / 1467 |
| 1 | MPX5010GP | 3 | 2 | 1 | 137 / 193 / 963 |

Leave XGZP6847A pin 1 open. See sheet 4 for this module and sheet 1 for the MPX5010GP. Wire OUT through 10 kΩ to D0 and 15 kΩ from D0 to shared ground. Never connect OUT directly to D0.

Settings saved by earlier RF Plus firmware are treated as MPX5010GP settings. Changing sensor type resets the two pressure thresholds to the selected defaults but keeps the other settings. Save adjusted thresholds in Configurator to retain them for this sensor.

## Default wiring • two four-button banks and a separate reset

The [Wiring.h](Wiring.h) tab lists the connections. Sheet 2 of the wiring PDF shows the default `separateReset = true` layout.

| Bank | Row (striped diode ends) | D6 column | D7 column |
| --- | --- | --- | --- |
| Left | D1 | SW1 octave up | SW2 octave down |
| Left | D2 | SW3 semitone up | SW4 semitone down |
| Right | D3 | SW5 programmable | SW6 programmable |
| Right | D8 | SW7 programmable (Aux 1) | SW8 programmable (Aux 2) |

Each bank uses two row wires and the same two column lines. Wire each of SW1–SW8 from column → normally open switch → diode → row, with the stripe towards the row. Fit eight BAT85S or 1N4148 diodes. Keep these switches isolated from ground.

Connect **SW9 directly between D10 and GND**, normally open, without a diode. The internal pull-up is enabled. This sends MIDI Panic, resets pitch and recalibrates touch. Leave the board RST pad alone. Release the touch pads during recalibration.

## Legacy 3×3 switch wiring

Set `separateReset = false` before compiling for the original 3×3 switch wiring. D10 is unused in this layout.

### Original pin table

Use USB power for the selected sensor. Connect its ground to the board ground and use the divider below. Keep all GPIO signals within 3.3 V.

| Connection | XIAO pad |
| --- | --- |
| Sensor OUT via 10 kΩ, with 15 kΩ from ADC junction to GND | D0 / A0 |
| Matrix rows, diode cathodes (striped ends) | D1, D2, D3 |
| MPR121 at 0x5A | D4 SDA, D5 SCL |
| Matrix columns, internal pull-ups | D6, D7, D8 |
| Reserved output | D9 |
| Spare | D10 |
| Spare with original wiring | D11, D12, D13 |

For each key connect column → normally open switch → diode anode → striped cathode → row. Do not common the switch terminals to ground. Use one BAT85S per key or substitute 1N4148.

| Row | D6 | D7 | D8 |
| --- | --- | --- | --- |
| D1 | Octave up | Octave down | Semitone up |
| D2 | Semitone down | programmable | programmable |
| D3 | Aux 1 | Aux 2 | Reset / recalibrate |

## Arduino IDE

1. Keep the entire sketch folder together. Install **Seeed nRF52 Boards 1.1.13** and select **Seeed XIAO nRF52840 Plus**, SoftDevice **S140 7.3.0**. Use the non-mbed core.
2. Install Adafruit TinyUSB Library 3.8.1, Adafruit MPR121 1.2.1 and Adafruit BusIO 1.17.4. Bluefruit, Wire and InternalFileSystem come with the core.
3. Open PicoRFplus_Recorder.ino with its companion files in the same directory.
4. Upload via USB. Leave the touch pads clear and the breath sensor at rest for three seconds.
5. Select PicoRecorder nRF in Configurator. Enable Speaker for browser playback. USB configuration remains available without an MPR121.

## First test

With the original Teensycorder profile, cover ELE0–ELE10 and leave the bell open for C4. Blow gently. Check the idle reading against the sensor table above. A reading of 0 or a near-rail value inhibits new notes until a valid resting reading returns. If readings stay at 4095 unplug and inspect the divider and sensor ground.

## Latency and contact filtering

Choose 32, 48, 64, 128 or 256 sample equivalents at 44.1 kHz in Configurator. These set pitch settling time only. The factory setting is 64 (1.45 ms) with a 30 ms transition hold. Pad scanning, filtering, MIDI transport and audio playback add time.

Existing saved delays migrate to the same presets as Pico 2 W. A saved 4 ms setting maps to 128. Choose 64 and save as startup to use the factory timing. The filter rejects short contact losses, including on hole 2 alone in Touch mode. Breath release still closes the gate directly.

USB and BLE MIDI use channel 1. Saved settings use /rec.bin. If storage is unavailable, the recorder continues with USB MIDI only.

## Verification and credits

Test physical pad response, USB and Bluetooth playback on the assembled recorder.

Original [Teensycorder](https://www.koopinstruments.com/instrument-projects/teensycorder) © 2020 Michael Koopman, KOOP Instruments, GPL-3.0-or-later. See LICENSE. The BLE transport draws on David Jacobs’s OpenPipe 2026 and the work of Xulio Coira / OpenPipe Labs.

Designed & Developed by OpenPipe (www.openpipe.cc).

[Board pinout](https://wiki.seeedstudio.com/XIAO_BLE/)

## Play mode

In Configurator 26.2.34, use the play mode selector under **Connection**. Choose **Breath** for pressure-controlled playing (default) or **Touch** for a fixed velocity and CC2 of 100 without blowing. Release all pads to stop in Touch mode. Release the pads, stop blowing and turn off drone and portamento before changing settings. **Apply** lasts until restart. **Set as default** stores the mode with the other applied settings.

## Single Hole Recorder in v14

Use OpenPipe Configurator 26.2.34 or later. In **Fingering Setup**, select **Single Hole Recorder**. Choose **Apply** to try it or **Set as default** to retain it after power off.

For hole 6, either ELE7 or ELE8 or both count as closed. Hole 7 works the same way with ELE9 and ELE10. Thumb pads stay independent. The chart uses ● for closed, ○ for open and ⊖ for either. Leave hole 5 open for G♯5 and cover it for B5 with the other pads unchanged.

The 38 fingerings cover B3 through G6. The two previous profiles and their saved IDs are unchanged. Compile the current sketch for your board. Earlier prebuilt files do not contain this profile.

## Programmable switches in v13

SW1 and SW2 shift octave up and down. SW3 and SW4 shift semitones up and down. SW9 sends MIDI Panic, restores the C4 reference and recalibrates the touch pads. Leave the pads untouched for about 1.5 seconds. Saved settings are preserved.

Choose actions for SW5 to SW8 in the recorder settings. SW5 and SW6 start disabled. SW7 and SW8 retain the existing Aux 1 and Aux 2 assignments. MIDI CC sends 127 on press and 0 on release. Choose a controller from 0 to 119 and avoid CC2, which carries breath. MIDI Panic stops notes and resets controllers on channel 1. Release the panic button and stop blowing or lift all fingers in touch mode before playing again.

Apply lasts until restart. Save as startup stores the assignments, CC numbers and other settings.
