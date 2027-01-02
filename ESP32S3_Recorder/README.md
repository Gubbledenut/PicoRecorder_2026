# PicoRecorder for Waveshare ESP32-S3-Zero · v16.7

USB and Bluetooth MIDI run together on channel 1. Use PicoRecorder Configurator or an external MIDI instrument for sound. Wi-Fi is off. The Pico 2 W is the recorder with onboard DAC support.

[Illustrated pinout](ESP32S3-Recorder-Pinout.pdf) · [RF Plus wiring cross-reference](Wiring.h) · [Sketch](ESP32S3_Recorder.ino)

## Optional thumb joystick

Leave `USE_JOYSTICK 0` without a joystick. For the passive COM-09426, disconnect power and remove any old potentiometer wiring from GPIO1 and GPIO2. All nine switches, breath and motion keep their wiring.

Hold the nub facing you with the contacts along the bottom towards your chest. Read left to right.

| Pin | Function | ESP32-S3-Zero |
| --- | --- | --- |
| 1 | X | GPIO1 |
| 2 | Supply | 3V3 |
| 3 | Y | GPIO2 |
| 4 | Ground | GND |

Use 3.3 V only. No diodes are needed.

1. Set `USE_JOYSTICK 1` in the main sketch and upload.
2. Connect by USB or BLE MIDI in Configurator **26.2.54** or later. Open **Thumb joystick**. The panel appears only when the sketch reports joystick support.
3. Release the stick and all switches, stop playing and calibrate the centre. Enable the joystick and choose **Save joystick as default**. Calibration and assignments are stored separately from breath and motion settings.
4. Hold a note. Left and right bend pitch, up adds modulation and down reduces expression. Invert an axis if needed. The browser or an external MIDI instrument handles bend and modulation.

## Optional motion control

Fit one MPU6050, ICM-20689 or BNO055. The recorder auto-detects it and works without it. No build flag or additional library is needed. The original PDF shows the base wiring. Use [Wiring.h](Wiring.h) for this addition.

| Motion breakout | ESP32-S3-Zero |
| --- | --- |
| 3.3 V supply input | 3V3 |
| GND | GND |
| SDA | GPIO8 shared with MPR121 |
| SCL | GPIO9 shared with MPR121 |

1. Disconnect power. Use a 3.3 V I²C module with 3.3 V pull-ups. For MPU6050 or ICM-20689 use address 0x68 or 0x69. Keep ICM CS high for I²C. For BNO055 use 0x28 or 0x29. Mount +X towards the bell and +Z towards the front holes.
2. Connect via USB or BLE MIDI in Configurator 26.2.53 or later. Open **Motion control**. If missing, stop playing and choose **Scan again**. Chip ID 0x98 at 0x68 or 0x69 indicates ICM-20689.
3. Hold still in playing position, choose **Calibrate position**, enable motion and apply. Choose **Save motion as default** to retain it. Recalibrate after changing sensor type.
4. Pitch controls expression, roll bends pitch and turn sends modulation. BNO055 also supports compass heading. While enabled, SW5 pauses and SW6 recentres by default. These assignments override the regular switch actions. Quick gestures are separately enabled.

Motion sends MIDI controls. The onboard headphone player does not interpret continuous bend or modulation.

## First upload

1. Install **esp32 by Espressif Systems 4.0.0**, **Adafruit MPR121** and **Adafruit BusIO**. Use the complete v16.7 sketch folder so Arduino does not compile obsolete audio files from an older installation.
2. Open ESP32S3_Recorder.ino with all companion files in the same folder. Select **Waveshare ESP32-S3-Zero**. Set USB Mode to **USB-OTG (TinyUSB)**. Disable **USB CDC On Boot**, **USB Firmware MSC On Boot** and **USB DFU On Boot**. Leave the standard 4 MB board partition scheme. The sketch registers USB MIDI and a serial port together before starting USB.
3. Close Serial Monitor. With USB unplugged hold the board's **BOOT** button, connect the USB-C data cable, then release BOOT. Alternatively hold BOOT, tap RESET and release BOOT. Select the programming port and upload. If still in download mode, tap RESET with no switches held.
4. Keep fingers off the pads for about three seconds at startup. Test the bare board first if desired. MIDI discovery runs even without the MPR121. Power off before attaching the sensor, then restart.

## Later uploads without opening the collar

With this sketch already running, unplug USB and remove any other power. Hold **SW9** while connecting USB. Keep it down for three seconds, then release. Select the new programming port and upload. If independently powered, hold SW9 through a board reset instead. This startup shortcut requests the ESP32 ROM bootloader. It needs working firmware and is untested on hardware. Keep access to BOOT and RESET for initial flashing and recovery. During normal playing SW9 still sends MIDI panic, resets transposition and recalibrates the pads. Take fingers off before tapping it.

## Breath wiring for this build

Use only pins **4 VIN (+5 V), 5 OUT and 6 GND** on the 5 V XGZP6847A with internally linked supply and ground pairs. Leave pins 1–3 open. Verify the pin 1 mark and that pin 6 is ground on your revision before applying power. Feed pin 5 through 10 kΩ to GPIO10 with 15 kΩ from GPIO10 to GND. Do not add another divider if already fitted. See the pinout for the MPX alternative.

## Play and save

1. Open [PicoRecorder Configurator](https://gubbledenut.github.io/PicoRecorder_2026/). Select **Connect MIDI**, allow SysEx and select **PicoRecorder S3 USB**. For BLE select **PicoRecorder S3** using Connect Bluetooth on supported browsers or connect in macOS Audio MIDI Setup, then use Connect MIDI. Choose one route for playback.
2. Turn the speaker on at low volume. Double Hole Recorder and Touch are the initial settings. All 12 electrodes remain fitted for the saved Original profile, Double Hole and Single Hole. The latter combines each lower pair in software. Test T1, T12 and 2 alone. The v15.16 contact guards are active.
3. Check the nine switches in the monitor. SW1/2 shift octaves and SW3/4 shift semitones. Press SW1 and SW2 together to reset only octaves, or SW3 and SW4 together to reset only semitones. SW5/6 start disabled, SW7 bends down and SW8 adds modulation. Assign SW5–8 as needed, including MIDI CC or Panic. Release all controls, drone and glide before applying or saving. Apply changes the session. Save as default keeps the setting after power-off.
4. For breath, choose the correct sensor in the sketch before compiling. Verify the divider before attaching GPIO10. With the sensor at rest select Breath, apply, then blow gently. Set onset just above the resting reading and full scale at a comfortable pressure. The ESP32 converts measured millivolts to the 0–4095 recorder scale. Save when satisfied.

## Build options in the main sketch

| Option | Initial value | Other choice |
|---|---|---|
| START_IN_TOUCH | 1 for Touch | 0 for Breath. Saved settings take priority |
| PRESSURE_SENSOR | 2 for 5 V XGZP6847A | 1 for MPX5010GP |
| FILTER_HIGH_NOTES | 1 for extra filtering on sparse fingerings | 0 for lighter filtering |
| USE_JOYSTICK | 0 without joystick | 1 with joystick on GPIO1 and GPIO2 |

## Sensor calibration

Open Sensor Calibration in PicoRecorder Configurator. Watch the twelve electrodes, adjust individual sensitivity and thumb release, then apply. Leave every pad clear to recalibrate. Save sensor defaults separately to keep them after power-off. Automatic noise correction starts on. Flattement starts off and uses MIDI pitch bend with a two-semitone receiver range.

Single Hole Recorder gives assigned bell notes priority. Other fingerings retain their open-bell pitch when you touch the bell.

## References and credits

[Board and pinout](https://docs.waveshare.com/ESP32-S3-Zero) · [XGZP6847A v2.8, page 3](https://cfsensor.com/wp-content/uploads/2026/09/XGZP6847A-Pressure-Sensor-V2.8.pdf) · [MPX5010](https://www.nxp.com/docs/en/data-sheet/MPX5010.pdf)

Based on Michael Koopman's [Teensycorder](https://www.koopinstruments.com/instrument-projects/teensycorder) and the PicoRecorder project. BLE transport adapted from OpenPipe 2026 ESP32-S3, original OpenPipe by Xulio Coira / OpenPipe Labs. See LICENSE and ATTRIBUTION.
