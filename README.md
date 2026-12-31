# Loriini Eyes

A pair of animated eyes on two round displays, with two microphones for ears. The eyes look around, blink and
wink, and come in different sets that can be downloaded to the device.

It is a gadget of the Loriini family, built on [Loriini Base](https://github.com/jaisor/LoriiniBase), which runs
WiFi with a setup access point, the web UI and JSON API, settings, MQTT with Home Assistant discovery, and OTA
updates. This repository holds only what is specific to the eyes.

> **Status:** everything planned is in: the eyes look around, blink and wink, can be steered from the web page and
> Home Assistant, come in sets that can be uploaded or downloaded, and turn towards sounds. Not tried on hardware yet:
> the right display and the microphones. [docs/PLAN.md](docs/PLAN.md) has what was decided and what is left.

## Hardware

| Part | |
|---|---|
| ESP32-S3 board, N16R8 (16MB flash, 8MB octal PSRAM) | ESP32-S3-DevKitC-1 or compatible |
| 2x GC9A01 display | 1.28" round, 240x240, SPI |
| 2x INMP441 microphone | I2S, sharing one bus as its left and right channels |

The Waveshare touch screen boards Loriini Base also supports don't have enough free pins for two displays and the
microphones.

### Wiring

The pins are set in [include/Pins.h](include/Pins.h). Left and right are the device's own, as on a face: its left
eye is on the right when you look at it.

![Wiring diagram: both microphones and both displays connected to the ESP32-S3 board](docs/wiring.svg)

The board is drawn with the ESP32-S3-DevKitC-1's pin order; on another board, go by the GPIO numbers.

| Signal | Left display | Right display |
|---|---|---|
| SCK (often marked SCL) | 12 | 18 |
| MOSI (often marked SDA) | 11 | 17 |
| CS | 10 | 16 |
| DC | 13 | 15 |
| RST | 14, shared | 14, shared |

| Signal | Left microphone | Right microphone |
|---|---|---|
| SCK | 4, shared | 4, shared |
| WS | 5, shared | 5, shared |
| SD | 6, shared | 6, shared |
| L/R | GND | 3.3V |

Everything runs on 3.3V. The displays have no backlight pin: the backlight is on whenever they have power. Each
display has an SPI bus of its own so both can be sent a frame at the same time. GPIO 8 and 9 stay free: they are
Loriini Base's I2C bus. Also not to be used on this board: 0, 3, 45, 46 (boot strapping), 19, 20 (USB), 26 to 37
(flash and PSRAM), 43, 44 (serial).

### Enclosure

[enclosure/](enclosure) has printable mounts for the displays, their lenses, the microphones, the ESP32-S3's strip board and
a USB-C socket, to put into a figure of any shape: STEP files, a script that checks a finished model, and a
[guide](enclosure/LORIINI_EYES_FIT_GUIDE.md) written for an AI agent that designs one. The lens, the left display and
its clip were printed and fit; the microphone slots, the board posts and the USB mount are
only checked on the model.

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

## Using it

Left and right are always the device's own, as on a face: its left eye is on your right.

- **Home page** - point at the drawn eyes to steer the real ones, and buttons to blink, wink, fall asleep and
  wake up. After a few seconds the eyes go back to looking around.
- **⚙️ → Eyes** (`/eyes`) - the eye sets: pick one, upload or delete one, or get more from an online catalog
  ([docs/EYE_SETS.md](docs/EYE_SETS.md)). Peridot (the default), Amber, Blue Topaz, Amethyst, Demon and
  Stoner are built in. **Upload a set** takes a zip of a set's folder, artwork and `eye.json`, as the **custom** set;
  the next zip takes its place. It also takes packed `.eye` files, which are added under their own names. The settings
  below them:

  | | |
  |---|---|
  | **Glare on the eyes** | The white reflection. Turn it off when there is a lens in front of the displays. |
  | **Brightness** | Of the picture: the displays have no backlight control |
  | **Liveliness**, **Time between blinks**, **Wink now and then** | What the eyes do by themselves |
  | **Fall asleep**, **After** | Off at first. After this many minutes awake the lids get heavy, are pulled up again a little less each time, nod off and shut; that takes about a minute. After 5 minutes asleep the displays go dark, until the eyes wake up. Steering the eyes, or having them blink or wink, starts the time over. |
  | **Only when it's quiet** | How quiet it has to be. All the way to the left is off: sounds don't keep them awake. Further right, quieter sounds start the time over and stop them falling asleep: from 90 dB at the left down to 40 dB. Steady noise doesn't count. |
  | **Wake up from a sound**, **How loud it has to be** | From 60 to 110 dB, as the Sound page shows it. Quieter ones they sleep through. |
  | **Test picture** | To check the wiring: which display it is, which way is up, and the colors |
  | **Catalog address** | Where to get more eye sets |

- **⚙️ → Sound** (`/sound`) - what the microphones hear, and a **sensitivity slider for each**. To calibrate them, play
  something steady straight in front of the eyes and move the sliders until the difference shown is about 0. Then turn
  both up to react to quieter sounds, or both down for only louder ones. **React to sound** turns reactions off; sounds
  still keep the eyes awake and wake them, which the Eyes page has settings for. Sound
  is only measured on the device, never recorded or sent anywhere.
- **⚙️ → Device** (`/device`) - among the base's settings, **Microphones** turns them off, for eyes without any or when
  they shouldn't listen. The Sound page, the Eyes page's settings about sound and Home Assistant's **React to sound**
  are then gone. Changing it restarts the device.

All other changes work right away, without a restart.

### API

Parameters go in the address or as a form. An error answers 400 with the reason.

| | |
|---|---|
| `POST /api/eyes/look?x=&y=` | Look at a point, -1 to 1 as the viewer sees it: +x right, +y down. `ms`: for how long (5000; 0 is until told otherwise). `near`: 0 to 1, how close it is. |
| `POST /api/eyes/idle` | Look around again |
| `POST /api/eyes/sleep`, `.../wake` | Fall asleep now, also with **Fall asleep** off, and wake up slowly. Anything else asked of them wakes them at once. `sleep` in `/api` says how far they are. |
| `POST /api/eyes/blink`, `.../wink?eye=left`, `.../startle` | `blink?slow=1` for a slow one |
| `GET /api/eyes/sets` | The eye sets, which one shows, and how the last change went |
| `POST /api/eyes/sets?id=<name>` | Add a set: the `.eye` file is the body, as `application/octet-stream`. Zips are packed by the Eyes page, not the device: use `tools/pack_eye.mjs`. |
| `POST /api/eyes/sets/select?id=`, `.../delete?id=` | |
| `POST /api/eyes/catalog`, `GET /api/eyes/catalog` | Fetch the online catalog, then read it |
| `POST /api/eyes/catalog/install?id=` | Download a set from it |
| `GET /api/sound` | Levels in dB, and the last sound with its side: -1 the device's right, 1 its left. Only `enabled: false` when the microphones are turned off. |

### MQTT and Home Assistant

With an MQTT server set (⚙️ → MQTT), Home Assistant finds buttons to blink and wink, **Look**, **Sleep**,
**Eye set**, **Brightness** and **React to sound**. Under `loriini_eyes/<device id>/`:

| Topic | |
|---|---|
| `eyes` | State: `look`, `sleep`, `eye_set`, `brightness`, `react_to_sound` |
| `command/blink` | `slow` for a slow one |
| `command/wink` | `left` or `right` |
| `command/sleep` | `ON` to fall asleep, `OFF` to wake up |
| `command/look` | `Around`, `Ahead`, `Left`, `Right`, `Up`, `Down`, or `{"x": 0.5, "y": 0, "ms": 3000}` |
| `config` | Any setting, e.g. `{"eyeBright": 60, "eyeSet": "amber"}` |

## First boot

The displays start with the Jaisor logo, half of it on each, until WiFi is up or the device has turned to setup mode.
If the configured network can't be reached, that takes up to a minute.

With no network configured the device starts an access point, `LoriiniEyes_<chip id>`, password `password123`. Join
it, open <http://192.168.4.1>, go to ⚙️ → **WiFi** and enter your network. The displays show the same: the access
point's name, its password and the address. The device then restarts and joins it; the displays show the network
and the device's address for 2 seconds, and the serial log has them too. The web UI, MQTT and factory reset are
described in the [base's README](https://github.com/jaisor/LoriiniBase#web-ui).

## Layout

| | |
|---|---|
| [src/main.cpp](src/main.cpp) | Registers the gadget's modules with `Loriini`, then starts it |
| [src/displays/](src/displays) | The displays: driver, drawing tasks, logo, WiFi and test pictures |
| [src/eyes/](src/eyes) | The eyes: loading a set, drawing it, how they move and sleep |
| [src/sets/](src/sets) | Eye sets: built in, in the file system and from the online catalog |
| [src/sound/](src/sound) | The microphones, and where a sound comes from |
| [src/control/](src/control) | The home and Eyes pages, `/api/eyes`, MQTT, and reactions to sound |
| [include/Pins.h](include/Pins.h) | Which pin goes where |
| [include/loriini_config.h](include/loriini_config.h) | Compile-time options, read by the base too |
| [partitions.csv](partitions.csv) | Flash layout: two 3MB app slots, 9.9MB for eye sets |
| [eyes/](eyes) | Eye sets: artwork and settings, one folder each |
| [enclosure/](enclosure) | Mounts for a printed figure, and the guide to use them |
| [tools/eye-preview/](tools/eye-preview) | The desktop preview |
| [tools/pack_eye.mjs](tools/pack_eye.mjs) | Packs eye sets, for the device or to build in |
| [tools/make_catalog.mjs](tools/make_catalog.mjs) | Makes an online catalog of eye sets |
| [docs/EYE_SETS.md](docs/EYE_SETS.md) | How an eye is made up, and the artwork's layout |
| [docs/PLAN.md](docs/PLAN.md) | Plan, milestones and open questions |

## License

[Apache 2.0](LICENSE)
