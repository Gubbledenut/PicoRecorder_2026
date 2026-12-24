# Pico2w_Recorder v15.11

Open [Pico2w_Recorder.ino](Pico2w_Recorder.ino) in Arduino IDE. Keep the entire folder together. See the [five-page wiring guide](PicoDisplay-DAC-Wiring.pdf) and [pin reference](Wiring.h).

## Build

1. Select Raspberry Pi Pico 2 W in the Arduino-Pico core.
2. Select Adafruit TinyUSB for USB Stack and IPv4 + Bluetooth for IP/Bluetooth Stack.
3. Install Adafruit MPR121, Control Surface, Adafruit SH110X, GFX, BusIO and the Adafruit TLV320 I2S library with its dependencies. The audio source builds even when local audio is disabled.
4. Choose the four options near the top of the sketch. Check the pressure sensor package against its own marking before wiring. The illustrated sensor is labelled XGZP6847A.
5. Compile and upload with the touch pads uncovered and the pressure sensor at rest.

| Option | Supplied value | Function |
| --- | --- | --- |
| PRESSURE_SENSOR | 2 | 1 for MPX5010GP, 2 for XGZP6847A |
| USE_DISPLAY | 1 | Seven-pin SH1106 SPI display, 0 to omit |
| USE_DAC | 0 | Set to 1 for local TLV320DAC3100 audio |
| USE_AUDIO_POTS | 0 | Set to 1 with DAC and both level controls fitted |

## Operation

Original Teensycorder is the factory fingering. In Configurator 26.2.34, use **Fingering Setup** to apply a profile or set the startup default. Hold SW7 and SW8 together for two seconds to open the display menu. USB and Bluetooth MIDI are available without the DAC.

Keep [ATTRIBUTION](ATTRIBUTION), [LICENSE](LICENSE) and the source credits with the sketch. Traverso sample credits are in [TraversoSamples.h](TraversoSamples.h).
