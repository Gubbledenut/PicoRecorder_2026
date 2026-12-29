# PicoRFplus_Recorder v16.3 • XIAO nRF52840 Plus

Press SW1 + SW2 together to reset only the octave or SW3 + SW4 to reset only the semitone offset. Press within 55 ms to avoid a temporary step. SW9 resets both. The wiring is unchanged.

USB and Bluetooth MIDI recorder with three fingering profiles, touch or breath activation and nine switches. Use Configurator’s speaker button or an external MIDI instrument for sound. This build has no onboard playback.

[Wiring PDF with joystick on sheet 5 and motion on sheet 6](PicoRecorder-nRF52840-Plus-wiring.pdf) · [Main sketch](PicoRFplus_Recorder.ino)

## RF Plus touch calibration

Leave all pads clear at startup or during SW9 calibration. Each pad measures its resting level over 32 samples. A peak four or more counts above rest raises that pad’s trigger by one or two counts until recalibration. Configurator still displays the global Touch setting.

Open Sensor calibration in Configurator 26.2.61 or later. Hold A4, B4 and D5 and compare the thumb and first two fingers. Lower a trim by one for weak contacts or raise it by one for false touches. Effective triggers stay within 3–40. Thumb release defaults to a 3 ms minimum alongside the existing guards. For the previous behaviour use zero trims, automatic noise correction off, release 0 ms, hysteresis 2 and flattement off.

Stop playing before applying. Apply lasts until restart. Save as default persists these controls separately. Restore sensor defaults also saves them and leaves global Touch and other settings alone. Recalibrate with all pads clear. The earlier local 16.2 test build requires a fresh upload to show the panel.

For flattement try 15 cents and a receiver set to ±2 semitones. Hold A4 and approach hole 4 without touching. Full contact still changes the fingering. Hover response depends on electrode sensitivity. No additional wiring is needed.

## Optional motion control · MPU6050, ICM-20689 or BNO055

PicoRFplus_Recorder 16.3 works with or without the sensor. No extra library, build flag or extra analogue input is required. Motion and gestures start off. Fit one sensor before powering up. Startup checks 0x28 and 0x29 for a BNO055 first, then 0x68 and 0x69 for an MPU6050 or ICM-20689. The first recognised sensor is used. Swapping sensor families keeps the saved mappings but clears the active reference and disables motion until recalibrated. A missing sensor leaves the normal switches, joystick and fingering available. The wiring PDF has a motion sheet on page 6.

### Connect and mount

Disconnect USB and any battery. Use a breakout that supports a 3.3 V supply and 3.3 V logic. Check the actual module labels. Some boards have an input regulator. Verify its supply requirements and the I²C pull-up voltage before connecting. Never pull SDA or SCL up to 5 V.

| Motion sensor | XIAO nRF52840 Plus |
| --- | --- |
| VCC or VIN (check module) | 3V3 |
| GND | GND |
| SDA | D4 / SDA, shared with MPR121 |
| SCL | D5 / SCL, shared with MPR121 |
| MPU6050 / ICM-20689 AD0 | GND for 0x68 or 3V3 for 0x69 |
| BNO055 ADR / COM3 | Low for 0x28 or high for 0x29, usually set by the board |

Keep the existing D0 breath divider and switch wiring. The motion sensor needs neither the joystick nor its row changes. Keep `USE_JOYSTICK 0` for the original switch matrix. If your joystick is already wired with the D11/D12 rows, continue using `USE_JOYSTICK 1`.

**MPU6050 / ICM-20689** — Leave INT, XDA and XCL disconnected. AD0 high selects 0x69.

**BNO055** — Use a breakout set to I²C (PS0 and PS1 low). Keep the board’s default address strap or use its ADR jumper for 0x29. Leave reset inactive according to the module instructions. No interrupt wire is needed. Confirm that VIN accepts 3.3 V. Do not feed the output of a breakout regulator. Avoid magnets, speakers and steel fixings near the sensor when using compass mode.

Join SDA to SDA and SCL to SCL in parallel. Keep the branch short. The touch board stays at 0x5A. Check for existing pull-ups on both boards before adding resistors. Mount the sensor rigidly inside the recorder with its **+X arrow towards the bell** and **+Z out through the front finger holes**. The board plane runs along the body. Use the axis markings because pin rows vary. Keep the board dry and insulate the solder pads. If +X is sideways, remount it. Invert reverses direction only.

### Set up and play

1. Upload the 16.1 sketch with the same pressure sensor and joystick build choices you use now. Reconnect in OpenPipe Configurator 26.2.53 over USB MIDI or Bluetooth MIDI. Select **PicoRecorder nRF**. The RF Plus stores motion calibration and assignments separately from joystick and breath settings.
2. Expand **Motion control** and check the displayed model and address. The dot and readings work with output off. If the panel is missing, confirm the two versions, 3.3 V supply, common ground, SDA/SCL and the address strap. Power cycle after correcting wiring.
3. In playing position, stop blowing, release the switches, stop Drone Hold and release playing contacts in Touch mode. Hold the instrument still, wait for readings and press **Calibrate position**. This sets neutral pitch and roll and measures the resting turn rate. Calibrate again if the playing angle changes.
4. Tick **Enable motion control** and choose **Apply motion**. Hold one note. Slowly raise the bell, roll the body and sweep it sideways in turn. Use **Invert** if an axis runs backwards. With the stick centred, use modest movements first.
5. Choose **Save motion as default** to keep the settings and reference position through power loss. Apply and switch calibration alone are temporary. To remove the effect, untick Enable and save again.

### RF Plus motion diagnostics

Firmware 16.1 retries missed probes at 100 kHz. Open **Motion control → Sensor unavailable** in Configurator 26.2.53, stop playing and choose **Scan again**. The firmware checks the two BNO055 addresses and both MPU6050 addresses. The MPU6050 normally returns chip ID 0x68 at address 0x68 or 0x69. ID 0x98 identifies an ICM-20689-compatible device. It uses the same four signal and power connections and supports six-axis mode. Recalibrate after changing sensors. An unexpected ID is reported without writing configuration registers to that device. If neither address responds, switch off before checking the four module connections and AD0. Reconnect power after wiring changes.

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
| SW5 | Pause / resume | Temporarily removes the motion contribution. Your joystick stays active. |
| SW6 | Recalibrate | Hold still in playing position and press once. Save in Configurator to retain it. |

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
