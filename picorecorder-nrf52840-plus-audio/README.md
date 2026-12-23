# PicoRecorder Audio v14 • XIAO nRF52840 Plus

A standalone MIDI Baroque recorder derived from Picocorder V11. The two fingering tables, pressure gate and nine controls are from the recorder. No chanter firmware, sample player board, keypad expander, SD card or computer is needed for local sound.

[Four-sheet schematic and component list](PicoRecorder-nRF52840-Plus-wiring.pdf) · [Main sketch](picorecorder-nrf52840-plus-audio.ino)

## Default wiring • two four-button banks and a separate reset

Sheet 2 of the wiring PDF shows the default `separateReset = true` layout.

| Bank | Row (striped diode ends) | D6 column | D7 column |
| --- | --- | --- | --- |
| Left | D1 | SW1 octave up | SW2 octave down |
| Left | D2 | SW3 semitone up | SW4 semitone down |
| Right | D3 | SW5 programmable | SW6 programmable |
| Right | D8 | SW7 Aux 1 | SW8 Aux 2 |

Each bank uses two row wires and the same two column lines. Wire each of SW1–SW8 from column → normally open switch → diode → row, with the stripe towards the row. Fit eight BAT85S or 1N4148 diodes. Keep these switches isolated from ground.

Connect **SW9 directly between D10 and GND**, normally open, without a diode. The internal pull-up is enabled. This triggers the existing software reset and touch recalibration. Leave the board RST pad alone. Release the touch pads during recalibration.

## Legacy 3×3 switch wiring

Set `separateReset = false` before compiling for the original 3×3 switch wiring. D10 is unused in this layout.

### Original pin table

Use the **Seeed XIAO nRF52840 Plus** with the extra D11–D13 pads. Use USB power for this design. The MPX5010GP and DAC VIN use USB 5 V. Do not put 5 V on a GPIO. The pressure divider and a shared ground are essential. A battery alone does not provide this design’s 5 V rail.

| Connection | XIAO pad |
| --- | --- |
| MPX5010GP pin 1 via 10 kΩ, with 15 kΩ from ADC junction to GND | D0 / A0 |
| Matrix rows, diode cathodes (striped ends) | D1, D2, D3 |
| MPR121 at 0x5A and TLV320DAC3100 at 0x18 | D4 SDA, D5 SCL |
| Matrix columns, internal pull-ups | D6, D7, D8 |
| DAC reset | D9 |
| Spare | D10 |
| DAC DIN, BCK, WSEL respectively | D11, D12, D13 |

For each key connect column → normally open switch → diode anode → striped cathode → row. Do not common the switch terminals to ground. Use one BAT85S per key or substitute 1N4148.

| Row | D6 | D7 | D8 |
| --- | --- | --- | --- |
| D1 | Octave up | Octave down | Semitone up |
| D2 | Semitone down | programmable | programmable |
| D3 | Aux 1 | Aux 2 | Reset / recalibrate |

## Arduino IDE

1. Keep the entire sketch folder together. Install **Seeed nRF52 Boards 1.1.13** and select **Seeed XIAO nRF52840 Plus**, SoftDevice **S140 7.3.0**. Use the non-mbed core.
2. Install Adafruit TinyUSB Library 3.8.1, Adafruit MPR121 1.2.1, Adafruit BusIO 1.17.4 and Adafruit TLV320 I2S 1.0.1. Bluefruit, Wire and InternalFileSystem come with the core. No external OpenPipe library is required.
3. Open the .ino. The default is headphones with the speaker amplifier off. Start with headphones off your ears. The DAC digital level is set to −24 dB. Change DAC_LEVEL_DB in the sketch to adjust it.
4. For a speaker, set SPEAKER_OUTPUT to true before compiling. Connect an 8 Ω, 3 W speaker between SPK+ and SPK− only, with adequate 5 V supply current. Never connect a speaker output to ground. Use one output mode at a time.
5. Upload via USB. Keep fingers clear and pressure at rest for three seconds. The firmware waits for the MPR121. If the DAC is absent or fails setup, MIDI remains available. Serial diagnostics use 115200 baud. If a port disappears, double-tap reset for the bootloader.

## First test

With the original Teensycorder profile, cover ELE0–ELE10 and leave the bell open for C4. Blow gently. The default onset is 193 and full breath is 963 on this board’s 12-bit scale with 3.6 V ADC reference. An idle value near 137 is nominal. A reading of 0 or a near-rail value inhibits new notes until a valid resting reading returns. If readings stay at 4095 unplug and inspect the divider and sensor ground.

Local audio is a single breath-controlled Traverso voice. The audio engine resamples the 44.1 kHz recordings to the nRF I²S clock (4 MHz / 96), including pitch corrections for the B-flat and C loops. There is no local drone. Aux pitch bend, modulation, sustain, portamento, program and drone messages are for MIDI receivers. MIDI output uses channel 1. The reset button resets transposition and recalibrates touch.

USB and BLE MIDI advertise PicoRecorder nRF. The recorder preserves the PC9 settings and PC10 button-monitor packets for the OpenPipe browser configurator. The existing interface may identify the device as Picocorder or Pico 2 W and show the older GP12/GP13 labels. Use the matrix on sheet 2. Browser volume affects browser playback only. Leave the browser speaker muted to hear just the hardware DAC. Saved values use a dedicated /rec.bin record. If the internal filesystem cannot be safely mounted, USB and local audio remain available but BLE and save are disabled.

## Verification and credits

Built and linked for the board above. Software checks covered both fingering tables, BLE SysEx encoding, tuning and audio release. Physical I²S output, BLE, USB, flash persistence, levels and button operation still need a bench test. No UF2 included.

Original [Teensycorder](https://www.koopinstruments.com/instrument-projects/teensycorder) © 2020 Michael Koopman, KOOP Instruments, GPL-3.0-or-later. See LICENSE. The BLE transport and DAC setup draw on David Jacobs’s OpenPipe 2026 and the work of Xulio Coira / OpenPipe Labs.

Designed & Developed by OpenPipe (www.openpipe.cc).

Traverso (ca. 1740) recordings by Itai Weissman, [Dgtal Revival](https://www.dgtalrevival.com/), from the supplied OpenPipe project. Preserve the original credit and check recording permissions before redistribution.

[Board pinout](https://wiki.seeedstudio.com/XIAO_BLE/) · [Adafruit DAC](https://learn.adafruit.com/adafruit-tlv320dac3100-i2s-dac/pinouts)

## Play mode

In the configurator, expand **Fingering profile and recorder settings**. Choose **Breath** for pressure-controlled playing (default) or **Touch** for a fixed velocity and CC2 of 100 without blowing. Release all pads to stop in Touch mode. Release the pads, stop blowing and turn off drone and portamento before changing settings. **Apply** lasts until restart. **Save as startup** stores the mode with the other settings.


## Single Hole Recorder in v14

Use OpenPipe Configurator 26.2.31 or later. In **Fingering profile and recorder settings**, select **Single Hole Recorder**. Choose **Apply** to try it or **Save as startup** to retain it after power off.

For hole 6, either ELE7 or ELE8 or both count as closed. Hole 7 works the same way with ELE9 and ELE10. Thumb pads stay independent. The chart uses ● for closed, ○ for open and ⊖ for either. Leave hole 5 open for G♯5 and cover it for B5 with the other pads unchanged.

The 38 fingerings cover B3 through G6. The two previous profiles and their saved IDs are unchanged. Compile the current sketch for your board. Earlier prebuilt files do not contain this profile.

## Programmable switches in v13

SW1 and SW2 shift octave up and down. SW3 and SW4 shift semitones up and down. SW9 sends MIDI Panic, restores the C4 reference and recalibrates the touch pads. Leave the pads untouched for about 1.5 seconds. Saved settings are preserved. The wiring stays the same even where earlier diagrams show channel buttons.

Choose actions for SW5 to SW8 in the recorder settings. SW5 and SW6 start disabled. SW7 and SW8 retain the existing Aux 1 and Aux 2 assignments. MIDI CC sends 127 on press and 0 on release. Choose a controller from 0 to 119 and avoid CC2, which carries breath. MIDI Panic stops notes and resets controllers on channel 1. Release the panic button and stop blowing or lift all fingers in touch mode before playing again.

Apply lasts until restart. Save as startup stores the assignments, CC numbers and other settings.
