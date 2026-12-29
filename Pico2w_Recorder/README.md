# Pico2w_Recorder v16.6

Open [Pico2w_Recorder.ino](Pico2w_Recorder.ino) in Arduino IDE. Keep the entire folder together. See the [wiring guide with joystick and motion pinouts](Pico2w-Wiring.pdf) and [pin reference](Wiring.h).

## Sensor calibration

Connect over USB or BLE MIDI using Configurator 26.2.70 or Local Configurator 1.4.8-L or later. Expand **Sensor calibration**. The panel appears after a compatible recorder replies. The built-in Wi-Fi page is unchanged.

1. Stop blowing, mute the drone and release all holes. Choose **Recalibrate pads** and keep fingers clear for two seconds. Unlike SW9 this leaves transposition alone.
2. Hold T + 1 2 3. Add fingers 4, 5, 6 and 7 in turn. Each meter shows signal / trigger. Watch for a held pad dipping below its trigger or an open pad crossing it. Check both halves of 6 and 7.
3. Reduce a weak pad’s trim by one count, or raise the trim for a false touch. Stop playing and choose **Apply** to try it. Use **Save as default** after testing. **Restore sensor defaults** saves the factory sensor values without changing global touch, breath, switches or motion.
4. Noise correction starts on and raises a noisy electrode’s trigger by up to two counts. Thumb hysteresis starts at two counts and the minimum release delay at 3 ms. Other filters can extend this delay.
5. Optional flattement starts off. Approach the selected open pad to bend a sounding note down. Start with 15 cents and a two-semitone receiver bend range. Match any different joystick or motion bend range to the receiver.

## Touch recovery and diagnostics

Leave all pads uncovered during startup or reconnection. Open Arduino Serial Monitor at 115200 baud on the Pico USB port. A status pair repeats every two seconds. MIDI remains available during calibration.

| MPR121 message | Meaning |
| --- | --- |
| no ACK | No response at 0x5A. Check power, ground, address, GP4 SDA and GP5 SCL. |
| bus timeout | The shared bus timed out. Check the other connected modules too. |
| init failed | The address responded but reset or configuration verification failed. |
| release pads | Keep fingers clear for about two seconds while the resting levels settle. |
| cal read failed / scan lost | Calibration reads failed or repeated scans failed. The recorder retries automatically. |
| ready | All 12 electrodes were enabled and calibration completed. The error count is cumulative since power-up. |

Initialisation runs at 100 kHz. Normal scans use 400 kHz until a read error causes fallback to 100 kHz. Four consecutive scan failures stop the playing note and trigger recovery after one second. Failed setup retries every two seconds. SW9 still sends MIDI panic, resets pitch and starts a fresh calibration.

Serial Monitor and Configurator show v16.6. The DAC result is captured at startup and repeated. Restart after wiring changes. A low line identifies GP2 (SDA) or GP3 (SCL). A missing acknowledgement at 0x18 means neither the audio clock nor headphone setup has started. Later failures identify the setup stage.

DAC and motion messages report setup results. DAC off means the build skips the codec. The DAC has its own I²C controller. Motion absent/init failed with 0x00 means there is no active motion device. Neither optional module is required to play via MIDI.

## Optional motion control · MPU6050, ICM-20689 or BNO055

Pico2w_Recorder 16.6 works with or without the sensor. No library, build flag or extra analogue input is required. Motion and gestures start off. Fit one sensor before powering up. Startup checks 0x28 and 0x29 for a BNO055 first, then 0x68 and 0x69 for an MPU6050 or ICM-20689. The first recognised sensor is used. Swapping sensor families keeps the saved mappings but clears the active reference and disables motion until recalibrated. A missing sensor leaves the normal switches, joystick and fingering available. The wiring PDF has a motion sheet on page 6.

### Connect and mount

Disconnect USB and any battery. Use a breakout that supports a 3.3 V supply and 3.3 V logic. Check the actual module labels. Some boards have an input regulator. Verify its supply requirements and the I²C pull-up voltage before connecting. Never pull SDA or SCL up to 5 V.

| Motion breakout | Pico 2 W | Physical pin |
| --- | --- | --- |
| VCC or VIN (check breakout) | 3V3 OUT | 36 |
| GND | GND | 38 |
| SDA | GP4, shared with MPR121 SDA | 6 |
| SCL | GP5, shared with MPR121 SCL | 7 |
| MPU6050 / ICM-20689 · AD0 | GND for 0x68 | 38 |
| BNO055 only · ADR / COM3 | Low for 0x28, typically the default strap | GND if required |

**ICM-20689** — Use I²C mode with CS high if exposed. Chip ID 0x98 distinguishes it from MPU6050 (0x68). If detection fails, stop playing and choose **Scan again** to see chip IDs.

**MPU6050** — Leave INT, XDA and XCL disconnected. AD0 high selects 0x69.

**BNO055** — Use a breakout set to I²C (PS0 and PS1 low). Keep the board’s default address strap or use its ADR jumper for 0x29. Leave reset inactive according to the module instructions. No interrupt wire is needed. Confirm that VIN accepts 3.3 V. Do not feed the output of a breakout regulator. Avoid magnets, speakers and steel fixings near the sensor when using compass mode.

Join SDA to SDA and SCL to SCL in parallel. Keep the branch short. The touch board stays at 0x5A. Check for existing pull-ups on both boards before adding resistors. Mount the sensor rigidly inside the recorder with its **+X arrow towards the bell** and **+Z out through the front finger holes**. The board plane runs along the body. Use the axis markings because pin rows vary. Keep the board dry and insulate the solder pads. If +X is sideways, remount it. Invert reverses direction only.

### Set up and play

1. Upload the 16.6 sketch with the same pressure sensor, audio and joystick build choices you use now. Reconnect in OpenPipe Configurator 26.2.68 over USB MIDI or Bluetooth MIDI. Use the full Configurator to edit motion. The Pico’s own Wi-Fi player follows the saved settings.
2. Expand **Motion control** and check the displayed model and address. The dot and readings work with output off. If the panel is missing, confirm the two versions, 3.3 V supply, common ground, SDA/SCL and the address strap. Power cycle after correcting wiring.
3. In playing position, stop blowing, release the switches, stop Drone Hold and release playing contacts in Touch mode. Hold the instrument still, wait for readings and press **Calibrate position**. This sets neutral pitch and roll and measures the resting turn rate. Calibrate again if the playing angle changes.
4. Tick **Enable motion control** and choose **Apply motion**. Hold one note. Slowly raise the bell, roll the body and sweep it sideways in turn. Use **Invert** if an axis runs backwards. With the stick centred, use modest movements first.
5. Choose **Save motion as default** to keep the settings and reference position through power loss. Apply and switch calibration alone are temporary. To remove the effect, untick Enable and save again.

### BNO055 mode selection

The **six-axis** default uses the BNO055’s fused gravity vector for pitch and roll. Turn responds to angular speed, just as it does on the MPU6050. Start here for playing near speakers or metalwork.

For a held sideways effect, choose **Nine-axis · compass heading**, then **Set sensor mode**. Stop playing before changing modes. This clears the current reference and disables motion. Slowly rotate the unit through several orientations until Configurator shows **Ready**. The firmware waits for system calibration above 0 and magnetometer calibration of at least 2 out of 3. If compass readiness drops, it releases the motion contribution until readings recover.

Hold your normal playing direction, choose **Calibrate position**, enable motion and save. The Turn control now uses the shortest signed angle from that compass reference. For example, turn 20° and hold to sustain modulation, then face the original direction to release it. Assign Turn to pitch bend for a sustained directional bend and reassign Roll to avoid duplicate actions. Heading uses the same angle sensitivity as pitch and roll. Changing back to six-axis also needs a new reference.

The recorder saves your playing reference and selected mode with **Save motion as default**. The BNO055 may need its own compass calibration again after power cycling. If the neutral direction changes, recalibrate the playing position. See the [Bosch BNO055 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bno055-ds000.pdf) for sensor modes. The BNO055 uses clock stretching. If the shared bus causes missed touches, disconnect power and test the MPR121 alone before checking the wiring and pull-ups.

### Default assignments

| Control | Default | What you hear |
| --- | --- | --- |
| Pitch | Expression CC11 | Raise the bell for more level, lower it to fade. Centre is 96 of 127 to leave headroom. Breath still controls note onset. |
| Roll | Pitch bend ±2 semitones | Roll left or right to bend. Return to neutral to restore pitch. Gently rocking the body gives manual vibrato. |
| Turn | Modulation CC1 | Faster sideways turns in either direction add vibrato. Holding a new heading returns modulation to zero. In BNO055 compass mode, holding a heading offset sustains the effect. |
| SW7 | Pause / resume | Temporarily removes the motion contribution. Your joystick stays active. |
| SW8 | Recalibrate | Hold still in playing position and press once. Save in Configurator to retain it. |

The motion switch selectors can use SW5–SW8 or **Unassigned**. With motion enabled they take priority over the usual switch actions, including when paused. Existing assignments return when motion is disabled. SW9 keeps panic and resets transposition.

Each axis can be off, expression, volume (CC7), bend, vibrato or a custom CC from 0–119. CC2 stays reserved for breath. Use each active destination once. Custom CC needs a receiving instrument mapped to it. Vibrato and custom CC respond to magnitude, so reversing direction makes no audible difference for those assignments.

Start with **50% sensitivity, 5° dead zone and Low smoothing**. At these settings pitch and roll reach full output at 35° from neutral. Speed-based Turn uses four times those numbers in degrees per second. Increase the dead zone for unwanted movement, raise sensitivity for less travel, or increase smoothing for a steadier but slower response. Near vertical, roll is less reliable because gravity is nearly parallel to the body.

Motion and joystick bends add up to the shared limit. The motion bend range takes priority while enabled. Match your external synth to that range. Modulation and custom CC take the larger value. Expression and volume scale the manual level. Pausing motion removes its contribution.

### Optional quick gestures

Tick **Enable flicks and shakes** separately. Apply, test, then save if wanted. Leave it off for normal movement until the continuous controls feel comfortable.

| Gesture | Preset | Effect |
| --- | --- | --- |
| Flick bell up | Octave up | Raises transposition by 12 semitones. |
| Flick bell down | Octave down | Lowers transposition by 12 semitones. |
| Shake | Trill | On a sounding note, alternates with a note two semitones higher for about 320 ms. |

Each gesture also offers Off, semitone steps or a short grace note one semitone above the sounding note. Flicks use rotation about the sensor Y axis. Default threshold is 120°/s. Lower it for easier triggering. Shake detects a sudden change in total acceleration. Let the instrument settle for at least 0.55 s between gestures. Transposition persists until changed or reset with SW9. Grace notes and trills need a sounding note.

If repeated reads fail, motion releases its outputs. Power off before checking wiring and restart to detect the sensor again. Register reference [TDK InvenSense MPU-6000/6050](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map.pdf).

## Right-thumb joystick

[Core Electronics COM-09426](https://core-electronics.com.au/thumb-slide-joystick.html) customer pinout. Face the nub towards you with the pads underneath along the bottom edge pointing towards your chest. Count left to right. **Pin 4 is closest to the mounting holes.** The listing uses +5 V for an Arduino. Use **3.3 V on pin 2** here to keep the wipers within the recorder’s input range. Verify orientation with power disconnected. No joystick diodes.

| Joystick pad | Pico 2 W | Physical pin |
| --- | --- | --- |
| 1 · X output | GP27 / ADC1 | 32 |
| 2 · Supply | 3V3 OUT | 36 |
| 3 · Y output | GP28 / ADC2 | 34 |
| 4 · Ground | AGND | 33 |

GP26 stays on breath. Connect the optional joystick to GP27 and GP28. Leave these pins open if absent.

1. Connect by USB MIDI to Configurator 26.2.68 or later. Expand **Thumb joystick**. Output starts disabled.
2. Stop playing, turn off Drone Hold, release the stick and choose **Calibrate centre**.
3. Check the monitor. Left and right bend pitch, up adds modulation and down reduces expression. Adjust direction assignments, inversion and dead zone as needed. Match the external synth bend range to the selected range (default ±2 semitones).
4. Tick **Enable joystick** and click **Apply joystick** to test. Release the stick to centre and play. Use **Save joystick as default** to retain settings and calibration after power off.

## Connecting

1. Upload this sketch to a Pico 2 W. With no saved mode the recorder starts USB MIDI, Bluetooth MIDI and a password-protected access point named **Pico2w WIFI**. A previously saved wireless selection takes priority.
2. Connect the recorder by USB MIDI to OpenPipe Configurator **26.2.40** or later. Open **Wireless → Show Wi-Fi password**. The recorder generates a device-specific password and saves it in EEPROM. It is only reported via USB. Erasing EEPROM changes it.
3. On the phone or tablet join **Pico2w WIFI**. Stay connected if the device reports no internet. Open **http://192.168.4.1/** in a browser. Bookmark it. No router, app or Web MIDI permission is required on the phone.
4. Check the note, pressure, switch and pad indicators. Release the pads and switches, stop blowing and turn off drone and glide before changing settings. **Apply** lasts until restart. **Save as default** stores the form. **Reload** discards local edits and rereads the device.

5. Tap **Speaker muted** to enable Bressan Alto on your phone. The browser loads 32 sustain loops from the recorder and plays note, breath, bend and drone changes received over a local WebSocket on port 81. No DAC or internet connection is required. Keep the tab visible. Tap again after a disconnect or switching apps.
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

## Bluetooth MIDI and offline Bressan Alto

1. While online, open [OpenPipe Configurator](https://gubbledenut.github.io/openpipe-chanter-2026/) version **26.2.40** or later in Chrome on the Mac. Wait for **Offline ready**. Choose **Install app** if offered, or bookmark the page. Reopen in the same browser profile. Clearing site data removes the offline copy.
2. Over USB, select **All connections** or **Bluetooth MIDI**, save and power cycle if needed. You can also save this mode on the local Wi-Fi page. USB MIDI stays active. The access point remains available in All connections.
3. In macOS Audio MIDI Setup open MIDI Studio, open Bluetooth Configuration and connect **Pico 2W Wireless BLE MIDI**. In Configurator allow MIDI and SysEx access, choose the BLE MIDI port and turn on the speaker. Use only one player to avoid doubled notes.
4. Test with the internet disconnected. The browser plays its saved Bressan Alto loops from MIDI notes, breath and pitch bend. Fingering charts and settings remain available. The MIDI port must be visible to the operating system and browser. No direct Web Bluetooth connection is needed.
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
| USE_DAC | 1 | Set to 0 to skip TLV320DAC3100 headphones. MIDI works if the DAC is absent. |
| USE_JOYSTICK | 1 | Set to 0 when omitted. Calibrate and enable in Configurator when fitted. |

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

## Headphone output and playing controls

**Upgrading from before 16.5** — Disconnect power. Move only DAC SDA from GP4 to GP2 (physical pin 4) and DAC SCL from GP5 to GP3 (physical pin 5). Keep MPR121 and motion on GP4/GP5 (pins 6/7). Leave power, ground, I²S and reset unchanged. The DAC uses Wire1 at 100 kHz.

Connect the optional Adafruit TLV320DAC3100 as shown on [sheet 2](Pico2w-Wiring.pdf). Use USB power and the headphone jack. No volume pots are needed. The 32 Bressan Alto A440 recordings use 16-bit mono at 44.1 kHz, with a recorded attack and a crossfaded sustain loop. The DAC plays one melody. Drone Hold remains available over MIDI. The wireless page uses just the sustain sections.

The seven-finger note starts at tenor C4, MIDI 60. For alto F4 press SW3 five times. The bank covers F4–C7. Notes outside it use the nearest recording at a different speed.

| Switches | Factory behaviour |
| --- | --- |
| SW1 / SW2 | Octave up / down (−3 to +2). Together reset octave only. |
| SW3 / SW4 | Semitone up / down (−11 to +11). Together reset semitones only. |
| SW5 / SW6 | DAC volume up / down in 5% steps. Hold to repeat. Together mute or restore the previous level. |
| SW7 / SW8 | Motion pause / centre when enabled. Otherwise disabled until assigned. |
| SW9 | MIDI panic, reset pitch and recalibrate touch. |

Press pairs within 55 ms. Volume follows its assigned switches and affects only the headphone jack. Volume and transpose changes are temporary. Start quietly.

**Upgrading** retains existing assignments. For the new defaults select DAC volume + and − for SW5 and SW6 in Configurator 26.2.68 or the recorder Wi-Fi page and save. Move any existing motion overrides to SW7 and SW8 in Motion and save separately. No motion build option is needed.

## Operation

Double Hole Recorder is the factory fingering. In Configurator, use **Fingering Setup** to apply a profile or set the startup default. SW5 through SW8 are programmable in Configurator. USB MIDI is always available. The DAC option works independently of the wireless mode.

Keep [ATTRIBUTION](ATTRIBUTION), [LICENSE](LICENSE) and the source credits with the sketch. Bressan Alto sample credits are in ATTRIBUTION.

### Checking noisy notes in v15.16

In Touch mode, held T1, T12 and hole 2 alone require two scans to confirm an added contact. Clean releases use 10 ms (previously 7 ms), marginal releases 16 ms (previously 11 ms). The existing final-contact hold for hole 2 still applies. First attacks and Breath mode are unchanged. Set `FILTER_HIGH_NOTES` to 0 and recompile to compare with v15.15 timing.

On the recorder Wi-Fi page open **Sensor diagnostics**. Watch the failed I²C scan count while playing. A failed block read switches the bus from 400 kHz to 100 kHz. The count resets at power-up. Zero means no failed scan transfers were detected. It cannot rule out electrode noise or audio glitches.
