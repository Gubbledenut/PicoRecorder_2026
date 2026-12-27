# Pico2w_Recorder v15.17

Open [Pico2w_Recorder.ino](Pico2w_Recorder.ino) in Arduino IDE. Keep the entire folder together. See the [wiring guide with joystick pinout](Pico2w-Wiring.pdf) and [pin reference](Wiring.h).

## Right-thumb joystick

[Core Electronics COM-09426](https://core-electronics.com.au/thumb-slide-joystick.html) customer pinout. Face the nub towards you with the pads underneath along the bottom edge pointing towards your chest. Count left to right. **Pin 4 is closest to the mounting holes.** The listing uses +5 V for an Arduino. Use **3.3 V on pin 2** here to keep the wipers within the recorder’s input range. Verify orientation with power disconnected. No joystick diodes.

| Joystick pad | Pico 2 W | Physical pin |
| --- | --- | --- |
| 1 · X output | GP27 / ADC1 | 32 |
| 2 · Supply | 3V3 OUT | 36 |
| 3 · Y output | GP28 / ADC2 | 34 |
| 4 · Ground | AGND | 33 |

GP26 stays on breath. SW1–SW9 stay connected. Leave USE_JOYSTICK at 1 and USE_AUDIO_POTS at 0. For two audio pots instead, set USE_JOYSTICK to 0, USE_DAC and USE_AUDIO_POTS to 1. Never wire pots and joystick to the same pins.

1. Connect by USB MIDI to Configurator 26.2.47 or later. Expand **Thumb joystick**. Output starts disabled.
2. Stop playing, turn off Drone Hold, release the stick and choose **Calibrate centre**.
3. Check the monitor. Left and right bend pitch, up adds modulation and down reduces expression. Adjust direction assignments, inversion and dead zone as needed. Match the external synth bend range to the selected range (default ±2 semitones).
4. Tick **Enable joystick** and click **Apply joystick** to test. Release the stick to centre and play. Use **Save joystick as default** to retain settings and calibration after power off.

## Connecting

1. Upload this sketch to a Pico 2 W. With no saved mode the recorder starts USB MIDI, Bluetooth MIDI and a password-protected access point named **Pico2w WIFI**. A previously saved wireless selection takes priority.
2. Connect the recorder by USB MIDI to OpenPipe Configurator **26.2.40** or later. Open **Wireless → Show Wi-Fi password**. The recorder generates a device-specific password and saves it in EEPROM. It is only reported via USB. Erasing EEPROM changes it.
3. On the phone or tablet join **Pico2w WIFI**. Stay connected if the device reports no internet. Open **http://192.168.4.1/** in a browser. Bookmark it. No router, app or Web MIDI permission is required on the phone.
4. Check the note, pressure, switch and pad indicators. Release the pads and switches, stop blowing and turn off drone and glide before changing settings. **Apply** lasts until restart. **Save as default** stores the form. **Reload** discards local edits and rereads the device.

5. Tap **Speaker muted** to enable Traverso on your phone. The browser loads six samples from the recorder and plays note, breath, bend and drone changes received over a local WebSocket on port 81. No DAC or internet connection is required. Keep the tab visible. Tap again after a disconnect or switching apps.
6. Master volume controls playback in this browser only. The drone follows master volume at a fixed mix. Assign Drone Hold to a switch to start and stop the drone. Mute other MIDI players to avoid doubling. Wireless latency depends on the phone and network.

Configurator identifies this sketch as **Pico 2W Wireless**. USB MIDI and the optional wired DAC remain available. Close the page or select Off for minimum network traffic. Any client with the password can change settings, so keep it private.

### Changing modes

Choose **Wireless** over USB in Configurator 26.2.40 or **Wireless at startup** on the recorder page. Save and power cycle once after changing modes. A saved mode from the previous Wi-Fi sketch is retained. To enable both radios on an existing recorder, select **All connections** and save.

| Startup choice | USB MIDI | Bluetooth MIDI | Wi-Fi page |
| --- | --- | --- | --- |
| All connections (factory default) | Yes | Yes | Yes |
| USB + Wi-Fi | Yes | No | Yes |
| USB + Bluetooth MIDI | Yes | Yes | No |
| USB MIDI only | Yes | No | No |

In All connections mode you can switch between players without restarting. Enable only one browser speaker at a time. Two players may double notes. If playing becomes uneven, compare with a single radio enabled. Wi-Fi and Bluetooth share the onboard radio hardware. Real-world timing needs testing. Use USB for recovery if the access point fails.

## Bluetooth MIDI and offline Traverso

1. While online, open [OpenPipe Configurator](https://gubbledenut.github.io/openpipe-chanter-2026/) version **26.2.40** or later in Chrome on the Mac. Wait for **Offline ready**. Choose **Install app** if offered, or bookmark the page. Reopen in the same browser profile. Clearing site data removes the offline copy.
2. Over USB, select **All connections** or **Bluetooth MIDI**, save and power cycle if needed. You can also save this mode on the local Wi-Fi page. USB MIDI stays active. The access point remains available in All connections.
3. In macOS Audio MIDI Setup open MIDI Studio, open Bluetooth Configuration and connect **Pico 2W Wireless BLE MIDI**. In Configurator allow MIDI and SysEx access, choose the BLE MIDI port and turn on the speaker. Use only one player to avoid doubled notes.
4. Test with the internet disconnected. The browser plays its saved Traverso loops from MIDI notes, breath and pitch bend. Fingering charts and settings remain available. The MIDI port must be visible to the operating system and browser. No direct Web Bluetooth connection is needed.
5. Use USB to change wireless modes or read the Wi-Fi password. For updates, open Configurator online, close all its windows when prompted and reopen.

Version 15.15 sends pending Bluetooth notes at the end of a scan. Actual latency depends on the Bluetooth connection and audio device. Use built-in speakers or wired headphones for comparisons.

## Build

1. Select Raspberry Pi Pico 2 W in the Arduino-Pico core.
2. Select Adafruit TinyUSB for USB Stack and IPv4 + Bluetooth for IP/Bluetooth Stack.
3. Install **WebSockets by Markus Sattler** (tested with 2.7.2) in Library Manager. Install Adafruit MPR121, Control Surface, BusIO and the Adafruit TLV320 I2S library with its dependencies. The audio source builds even when local audio is disabled.
4. Choose the three options near the top of the sketch. Check the pressure sensor package against its own marking before wiring. The illustrated sensor is labelled XGZP6847A.
5. Compile and upload with the touch pads uncovered and the pressure sensor at rest.

| Option | Supplied value | Function |
| --- | --- | --- |
| PRESSURE_SENSOR | 2 | 1 for MPX5010GP, 2 for XGZP6847A |
| USE_DAC | 0 | Set to 1 for local TLV320DAC3100 audio |
| USE_JOYSTICK | 1 | Set to 0 for audio pots |
| USE_AUDIO_POTS | 0 | Set to 1 with DAC and both level controls fitted |

## Parts list

Every build below assumes breath hardware is fitted, even if playing in Touch mode.

| Quantity | Common parts |
| --- | --- |
| 1 | Raspberry Pi Pico 2 W with a Micro-USB data cable and suitable USB power |
| 1 | MPR121 breakout with 12 touch electrodes and leads |
| 1 | XGZP6847A 5 V, 0–5 kPa, 0.5–4.5 V module (default) or MPX5010GP 5 V, 0–10 kPa |
| 1 each | 10 kΩ series resistor and 15 kΩ to AGND for the pressure signal on GP26 |
| 1 | Breath tube to suit the fitted sensor and mouthpiece |
| 9 | Normally open momentary switches with common ground |
| As required | Wiring, headers, mounting hardware and sensor bypass as described in Wiring.h |

| Headphone option | USE_DAC | USE_AUDIO_POTS | Additional parts |
| --- | --- | --- | --- |
| Browser or MIDI only | 0 | 0 | None |
| Headphones with fixed levels | 1 | 0 | Adafruit TLV320DAC3100 breakout and headphones |
| Headphones with two controls | 1 | 1 | Same breakout and headphones plus two 10 kΩ linear pots |

The master wiper goes to GP27 and the Drone Hold wiper to GP28. Wire the outer legs between 3V3 and AGND. These controls affect local DAC playback only. The recorder page has a single master slider. See Wiring.h for all connections. Wireless data still requires power. With standalone battery power, provide the 5 V supply needed by the sensor and optional DAC.

## Operation

Original Teensycorder is the factory fingering. In Configurator 26.2.40, use **Fingering Setup** to apply a profile or set the startup default. SW5 through SW8 are programmable in Configurator. USB MIDI is always available. The DAC option works independently of the wireless mode.

Keep [ATTRIBUTION](ATTRIBUTION), [LICENSE](LICENSE) and the source credits with the sketch. Traverso sample credits are in [TraversoSamples.h](TraversoSamples.h).

### Checking noisy notes in v15.16

In Touch mode, held T1, T12 and hole 2 alone require two scans to confirm an added contact. Clean releases use 10 ms (previously 7 ms), marginal releases 16 ms (previously 11 ms). The existing final-contact hold for hole 2 still applies. First attacks and Breath mode are unchanged. Set `FILTER_HIGH_NOTES` to 0 and recompile to compare with v15.15 timing.

On the recorder Wi-Fi page open **Sensor diagnostics**. Watch the failed I²C scan count while playing. A failed block read switches the bus from 400 kHz to 100 kHz. The count resets at power-up. Zero means no failed scan transfers were detected. It cannot rule out electrode noise or audio glitches.
