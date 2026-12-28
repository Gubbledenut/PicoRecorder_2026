# PicoRP2040_Recorder v14.1

USB MIDI for the **standard Seeed Studio XIAO RP2040**. This separate port of Picocorder V11 keeps the Double Hole and Single Hole fingering tables and supports saved Original presets, breath CC2, pressure fault protection, flash settings and OpenPipe button monitor. It has no Bluetooth or onboard sample playback.

[Wiring, parts and first power-up](XIAORecorder-wiring.pdf) · [Arduino sketch](PicoRP2040_Recorder.ino)

## Arduino IDE

1. Use the Raspberry Pi Pico/RP2040/RP2350 package by Earle F. Philhower III. The pin definitions were checked against 6.5.0. Select **Seeed XIAO RP2040** and **USB Stack → Adafruit TinyUSB**.
2. Install Adafruit TinyUSB, Adafruit MPR121 and Adafruit BusIO. Wire and EEPROM come with the board package.
3. Follow sheet 3 before connecting the divider junction to D0. Use USB power only. Open the sketch in its matching folder and compile. No precompiled binary is supplied.
4. Keep all touch pads clear and the breath sensor at rest during startup. The reset key repeats calibration. If startup stalls, check the MPR121 at 0x5A on D4/D5 and use Serial Monitor at 115200.
5. In OpenPipe select the recorder MIDI port. This sketch deliberately keeps the Picocorder protocol so the panel may still say Pico 2 W. Ignore the Pico GP12/GP13 labels for auxiliary keys. On the XIAO they are SW7 (D8/D6) and SW8 (D8/D7) with the default wiring.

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


Use nine independent normally open switches. For each key connect **column → switch → unbanded diode end → banded end → row**. Use nine BAT85S or nine 1N4148 diodes. Remove any common ground link from an existing switch assembly before using this matrix.

| Row | D6 / GP0 | D7 / GP1 | D8 / GP2 |
| --- | --- | --- | --- |
| D1 / GP27 | SW1 octave up | SW2 octave down | SW3 semitone up |
| D2 / GP28 | SW4 semitone down | SW5 programmable | SW6 programmable |
| D3 / GP29 | SW7 programmable (Aux 1) | SW8 programmable (Aux 2) | SW9 reset |

D9 and D10 are spare. The software scans one low row at a time with 12 ms per-key debounce. Test the nine keys individually before testing chords. MIDI output uses channel 1.

## Credits

Based on [Teensycorder](https://www.koopinstruments.com/instrument-projects/teensycorder), © 2020 Michael Koopman, KOOP Instruments. GPL-3.0-or-later. See the [project licence](../LICENSE). OpenPipe 2026 by David Jacobs continues the work of Xulio Coira and OpenPipe Labs.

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
