# XIAORecorder v11

USB MIDI for the **standard Seeed Studio XIAO RP2040**. This separate port of Picocorder V11 keeps the Teensycorder and V8 fingering tables, breath CC2, pressure fault protection, flash settings and OpenPipe button monitor. It has no Bluetooth or onboard sample playback.

[Wiring, parts and first power-up](XIAORecorder-wiring.pdf) · [Arduino sketch](xiaorecorder-v11.ino)

## Arduino IDE

1. Use the Raspberry Pi Pico/RP2040/RP2350 package by Earle F. Philhower III. The pin definitions were checked against 6.5.0. Select **Seeed XIAO RP2040** and **USB Stack → Adafruit TinyUSB**.
2. Install Adafruit TinyUSB, Adafruit MPR121 and Adafruit BusIO. Wire and EEPROM come with the board package.
3. Follow sheet 3 before connecting the divider junction to D0. Use USB power only. Open the sketch in its matching folder and compile. No precompiled binary is supplied.
4. Keep all touch pads clear and the breath sensor at rest during startup. The reset key repeats calibration. If startup stalls, check the MPR121 at 0x5A on D4/D5 and use Serial Monitor at 115200.
5. In OpenPipe select the recorder MIDI port. This sketch deliberately keeps the Picocorder protocol so the panel may still say Pico 2 W. Ignore the Pico GP12/GP13 labels for auxiliary keys. On the XIAO they are SW7 (D3/D6) and SW8 (D3/D7).

## Matrix

Use nine independent normally open switches. For each key connect **column → switch → unbanded diode end → banded end → row**. Use nine BAT85S or nine 1N4148 diodes. Remove any common ground link from an existing switch assembly before using this matrix.

| Row | D6 / GP0 | D7 / GP1 | D8 / GP2 |
| --- | --- | --- | --- |
| D1 / GP27 | SW1 octave up | SW2 octave down | SW3 semitone up |
| D2 / GP28 | SW4 semitone down | SW5 channel up | SW6 channel down |
| D3 / GP29 | SW7 Aux 1 | SW8 Aux 2 | SW9 reset |

D9 and D10 are spare. The software scans one low row at a time with 12 ms per-key debounce. Test the nine keys individually before testing chords. Change MIDI channels between notes.

## Credits

Based on [Teensycorder](https://www.koopinstruments.com/instrument-projects/teensycorder), © 2020 Michael Koopman, KOOP Instruments. GPL-3.0-or-later. See the [project licence](../LICENSE). OpenPipe 2026 by David Jacobs continues the work of Xulio Coira and OpenPipe Labs.

## Play mode

In the configurator, expand **Fingering profile and recorder settings**. Choose **Breath** for pressure-controlled playing (default) or **Touch** for a fixed velocity and CC2 of 100 without blowing. Release all pads to stop in Touch mode. Release the pads, stop blowing and turn off drone and portamento before changing settings. **Apply** lasts until restart. **Save as startup** stores the mode with the other settings.
