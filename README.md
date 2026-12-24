# PicoRecorder_2026
A Pico W and Pico 2 W adaptation of the Teensycorder MIDI Baroque recorder.

## Credits and attribution

[Teensycorder](https://www.koopinstruments.com/instrument-projects/teensycorder) was developed by **Michael Koopman of KOOP Instruments**. The original Teensy 3.2 sketch is © 2020 Michael Koopman, licensed under the [GNU GPL version 3 or later](https://www.gnu.org/licenses/gpl-3.0.html). See the [licence text](LICENSE).

The Pico adaptation uses an MPR121 for touch sensing and adds USB and Bluetooth MIDI support on the Pico. V9 adds OpenPipe 2026 configuration and a choice between the original Teensycorder fingering table, remapped to Pico electrode order, and the Picocorder V8 table.

OpenPipe 2026 is maintained by David Jacobs and builds on OpenPipe by Xulio Coira and OpenPipe Labs. The browser configurator uses Traverso recordings by Itai Weissman of [Dgtal Revival](https://www.dgtalrevival.com/), used with permission.

## Firmware identification in v14.1

Configurator 26.2.33 and later show the firmware version above Notes. Recompile and upload the sketch for your board, then reconnect. Earlier firmware still connects but cannot report its version. The original sketch folder names are unchanged.

## Single Hole Recorder in v14

Use OpenPipe Configurator 26.2.31 or later. In **Fingering profile and recorder settings**, select **Single Hole Recorder**. Choose **Apply** to try it or **Save as startup** to retain it after power off.

For hole 6, either ELE7 or ELE8 or both count as closed. Hole 7 works the same way with ELE9 and ELE10. Thumb pads stay independent. The chart uses ● for closed, ○ for open and ⊖ for either. Leave hole 5 open for G♯5 and cover it for B5 with the other pads unchanged.

The 38 fingerings cover B3 through G6. The two previous profiles and their saved IDs are unchanged. Compile the current sketch for your board. Earlier prebuilt files do not contain this profile.

## Programmable switches in v13

SW1 and SW2 shift octave up and down. SW3 and SW4 shift semitones up and down. SW9 sends MIDI Panic, restores the C4 reference and recalibrates the touch pads. Leave the pads untouched for about 1.5 seconds. Saved settings are preserved. The wiring stays the same even where earlier diagrams show channel buttons.

Choose actions for SW5 to SW8 in the recorder settings. SW5 and SW6 start disabled. SW7 and SW8 retain the existing Aux 1 and Aux 2 assignments. MIDI CC sends 127 on press and 0 on release. Choose a controller from 0 to 119 and avoid CC2, which carries breath. MIDI Panic stops notes and resets controllers on channel 1. Release the panic button and stop blowing or lift all fingers in touch mode before playing again.

Apply lasts until restart. Save as startup stores the assignments, CC numbers and other settings.
