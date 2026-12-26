# Pico2w_WIFI v15.14

Open [Pico2w_WIFI.ino](Pico2w_WIFI.ino) in Arduino IDE. Keep the entire folder together. See the [four-page wiring guide](../Pico2w_Recorder/Pico2w-Wiring.pdf) and [pin reference](Wiring.h).

## Wi-Fi test build

1. Upload this sketch to a Pico 2 W. The first boot starts a password-protected access point named **Pico2w WIFI**. A previously saved wireless selection takes priority.
2. Connect the recorder by USB MIDI to OpenPipe Configurator **26.2.38** or later. Open **Wireless → Show Wi-Fi password**. The recorder generates a device-specific password and saves it in EEPROM. It is only reported via USB. Erasing EEPROM changes it.
3. On the phone or tablet join **Pico2w WIFI**. Stay connected if the device reports no internet. Open **http://192.168.4.1/** in a browser. Bookmark it. No router, app or Web MIDI permission is required on the phone.
4. Check the note, pressure, switch and pad indicators. Release the pads and switches, stop blowing and turn off drone and glide before changing settings. **Apply** lasts until restart. **Save as default** stores the form. **Reload** discards local edits and rereads the device.

5. Tap **Speaker muted** to enable Traverso on your phone. The browser loads six samples from the recorder and plays note, breath, bend and drone changes received over a local WebSocket on port 81. No DAC or internet connection is required. Keep the tab visible. Tap again after a disconnect or switching apps.
6. Master volume controls playback in this browser only. The drone follows master volume at a fixed mix. Assign Drone Hold to a switch to start and stop the drone. Mute other MIDI players to avoid doubling. Wireless latency depends on the phone and network.

Configurator identifies this sketch as **Pico 2w wifi**. USB MIDI and the optional wired DAC remain available. Close the page or select Off for minimum network traffic. Any client with the password can change settings, so keep it private.

### Changing modes

Select Wi-Fi, Bluetooth MIDI or Off in the USB Configurator or on the local page, then save and power cycle. USB MIDI remains on in all three modes. The BLE MIDI interface is only started in Bluetooth mode. The access point is only started in Wi-Fi mode. Use the USB connection to recover from Off or a failed Wi-Fi connection. To return to standard firmware upload Pico2w_Recorder. Both sketches share the instrument settings. The test sketch reserves EEPROM bytes 32–46 for the radio selection and password.

## Bluetooth MIDI and offline Traverso

1. While online, open [OpenPipe Configurator](https://gubbledenut.github.io/openpipe-chanter-2026/) version **26.2.39** or later in Chrome on the Mac. Wait for **Offline ready**. Choose **Install app** if offered, or bookmark the page. Reopen in the same browser profile. Clearing site data removes the offline copy.
2. Over USB, select **Wireless → Bluetooth MIDI**, save and power cycle. You can also save this mode on the local Wi-Fi page. USB MIDI stays active. The recorder access point stops in Bluetooth mode.
3. In macOS Audio MIDI Setup open MIDI Studio, open Bluetooth Configuration and connect **Pico 2w wifi BLE MIDI**. In Configurator allow MIDI and SysEx access, choose the BLE MIDI port and turn on the speaker. Use only one player to avoid doubled notes.
4. Test with the internet disconnected. The browser plays its saved Traverso loops from MIDI notes, breath and pitch bend. Fingering charts and settings remain available. The MIDI port must be visible to the operating system and browser. No direct Web Bluetooth connection is needed.
5. Use USB to change wireless modes or read the Wi-Fi password. For updates, open Configurator online, close all its windows when prompted and reopen.

Version 15.14 sends pending Bluetooth notes at the end of a scan. Actual latency depends on the Bluetooth connection and audio device. Use built-in speakers or wired headphones for comparisons.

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
| USE_AUDIO_POTS | 0 | Set to 1 with DAC and both level controls fitted |

## Operation

Original Teensycorder is the factory fingering. In Configurator 26.2.34, use **Fingering Setup** to apply a profile or set the startup default. SW5 through SW8 are programmable in Configurator. USB MIDI is always available. Bluetooth MIDI is available in Bluetooth mode only.

Keep [ATTRIBUTION](ATTRIBUTION), [LICENSE](LICENSE) and the source credits with the sketch. Traverso sample credits are in [TraversoSamples.h](TraversoSamples.h).
