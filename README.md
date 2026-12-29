# Loriini Eyes

A pair of animated eyes on two round displays, with two microphones for ears. The eyes look around, blink and
wink, and come in different sets that can be downloaded to the device.

It is a gadget of the Loriini family, built on [Loriini Base](https://github.com/jaisor/LoriiniBase), which runs
WiFi with a setup access point, the web UI and JSON API, settings, MQTT with Home Assistant discovery, and OTA
updates. This repository holds only what is specific to the eyes.

> **Status: foundation.** The firmware builds and is the plain base so far: no eyes on the displays yet, and it
> hasn't been run on hardware. [docs/PLAN.md](docs/PLAN.md) has the milestones and what is still to be decided.

## Hardware

| Part | |
|---|---|
| ESP32-S3 board, N16R8 (16MB flash, 8MB octal PSRAM) | ESP32-S3-DevKitC-1 or compatible |
| 2x GC9A01 display | 1.28" round, 240x240, SPI |
| 2x INMP441 microphone | I2S, sharing one bus as its left and right channels |

The Waveshare touch screen boards Loriini Base also supports don't have enough free pins for two displays and the
microphones.

### Wiring

A proposal until milestone 1 has tried it. Left and right are the device's own, as on a face: its left eye is on
the right when you look at it.

![Wiring diagram: both microphones and both displays connected to the ESP32-S3 board](docs/wiring.svg)

The board is drawn with the ESP32-S3-DevKitC-1's pin order; on another board, go by the GPIO numbers.

| Signal | Left display | Right display |
|---|---|---|
| SCK (often marked SCL) | 12 | 18 |
| MOSI (often marked SDA) | 11 | 17 |
| CS | 10 | 16 |
| DC | 13 | 15 |
| RST | 14, shared | 14, shared |
| BL, if the module has it | 21, shared | 21, shared |

| Signal | Left microphone | Right microphone |
|---|---|---|
| SCK | 4, shared | 4, shared |
| WS | 5, shared | 5, shared |
| SD | 6, shared | 6, shared |
| L/R | GND | 3.3V |

Everything runs on 3.3V. Each display has an SPI bus of its own so both can be sent a frame at the same time.
GPIO 8 and 9 stay free: they are Loriini Base's I2C bus. Also not to be used on this board: 0, 3, 45, 46 (boot
strapping), 19, 20 (USB), 26 to 37 (flash and PSRAM), 43, 44 (serial).

## Build and flash

With [PlatformIO](https://platformio.org):

```bash
pio run                      # build
pio run -t upload            # flash over USB
pio device monitor           # serial log, on the port marked "USB"
```

If the board doesn't show up as a serial port, hold **BOOT**, press **RST**, release BOOT, and upload again.

PlatformIO downloads Loriini Base at the release named in [platformio.ini](platformio.ini). To work on the base at
the same time, clone it next to this repository and use `symlink://../LoriiniBase` instead; put the release tag
back before committing.

## Eye preview

The eyes can be tried on a computer, without a board: [docs/EYE_SETS.md](docs/EYE_SETS.md) has how, and how the
artwork is made up.

## First boot

With no network configured the device starts an access point, `LoriiniEyes_<chip id>`, password `password123`. Join
it, open <http://192.168.4.1>, go to ⚙️ → **WiFi** and enter your network. The device then restarts and joins it;
the serial log shows its address. The web UI, MQTT and factory reset are described in the
[base's README](https://github.com/jaisor/LoriiniBase#web-ui).

## Layout

| | |
|---|---|
| [src/main.cpp](src/main.cpp) | Registers the gadget's modules with `Loriini`, then starts it |
| [include/loriini_config.h](include/loriini_config.h) | Compile-time options, read by the base too |
| [partitions.csv](partitions.csv) | Flash layout: two 3MB app slots, 9.9MB for eye sets |
| [eyes/](eyes) | Eye sets: artwork and settings, one folder each |
| [tools/eye-preview/](tools/eye-preview) | The desktop preview |
| [docs/EYE_SETS.md](docs/EYE_SETS.md) | How an eye is made up, and the artwork's layout |
| [docs/PLAN.md](docs/PLAN.md) | Plan, milestones and open questions |

## License

[Apache 2.0](LICENSE)
