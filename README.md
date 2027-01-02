# Loriini Eyes

A pair of animated eyes on two round displays, with two microphones for ears. The eyes look around, blink and
wink, and come in different sets that can be downloaded to the device.

<p align="center">
  <img src="docs/images/loriini-cat.jpg" height="446" alt="A black 3D-printed cat with glowing green slit eyes, on a desk">
  <img src="docs/images/loriini-cat.gif" height="446" alt="The same cat looking around and blinking">
</p>

The first figure, a printed cat with the Peridot eyes behind clear lenses. It is a remix of someone else's model, so the
cat itself is not in this repository; the mounts inside it are ([Make your own figure](#make-your-own-figure)).

Loriini Eyes is a gadget of the Loriini family, built on [Loriini Base](https://github.com/jaisor/LoriiniBase), which runs
WiFi with a setup access point, the web UI and JSON API, settings, MQTT with Home Assistant discovery, and OTA
updates. This repository holds only what is specific to the eyes.

> **Status:** everything planned is in: the eyes look around, blink and wink, can be steered from the web page and
> Home Assistant, come in sets that can be uploaded or downloaded, turn towards sounds and fall asleep. Both displays
> work in the cat above. Not tried on hardware yet: the microphones, and falling asleep. [docs/PLAN.md](docs/PLAN.md) has what was decided and what is left.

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

### Circuit board

[hardware/](hardware) has a carrier board to use instead of the DevKitC-1 and loose wiring, as a KiCad project: a
[Seeed XIAO ESP32S3 Plus](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/) soldered flat on 37 x 28.5 mm, with a socket for
each eye and each microphone. The right display and RST are on other pins than above:
[its README](hardware/README.md#firmware) has them, the parts and how to order it.

<p align="center">
  <a href="hardware/board.png"><img src="hardware/board.png" width="480" alt="The board's front, rendered: the module's pads in the middle, an eye's socket on each side, the microphones' sockets below"></a>
</p>

A rendering, without the module: the board is designed and checked in KiCad, but not made or tried yet.

How the XIAO ESP32S3 Plus is wired on it, which also serves for wiring one by hand:

![Wiring diagram: the board from the front, with the XIAO ESP32S3 Plus in the middle, both displays at its sides and both microphones below](hardware/wiring.svg)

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

## Eye sets

These are built into the firmware, to pick from under ⚙️ → Eyes. Peridot is the default.

| [![Peridot](eyes/peridot.png)](eyes/peridot) | [![Amber](eyes/amber.png)](eyes/amber) | [![Blue Topaz](eyes/topaz.png)](eyes/topaz) | [![Amethyst](eyes/amethyst.png)](eyes/amethyst) | [![Demon](eyes/demon.png)](eyes/demon) | [![Stoner](eyes/stoner.png)](eyes/stoner) |
| :---: | :---: | :---: | :---: | :---: | :---: |
| [Peridot](eyes/peridot) | [Amber](eyes/amber) | [Blue Topaz](eyes/topaz) | [Amethyst](eyes/amethyst) | [Demon](eyes/demon) | [Stoner](eyes/stoner) |

A picture opens the set's artwork. The pictures are drawn by the desktop preview, which draws as the firmware does.

## Make your own eyes

An eye set is a folder with three to six pictures and an `eye.json`, and no code. An AI agent that can make pictures and run
commands can do all of it. [docs/EYE_SETS.md](docs/EYE_SETS.md) is written so that it can be followed without knowing the
rest of the project, and [eyes/peridot](eyes/peridot) is a complete example.

1. Clone this repository, open it with the agent, and give it this prompt, with your own idea in the first line:

   ```text
   Make a new eye set for this project: <for example: a dragon, amber iris with cracks like lava, dark red scaly lids>.

   Read docs/EYE_SETS.md first and follow it exactly. Use eyes/peridot as the example for the files, their sizes and
   eye.json, but don't copy its artwork.

   - Put it in eyes/<name>/: open.png, closed.png, eyeball.png, highlight.png and eye.json. Lashes only if they suit it.
   - Draw only the eye on the viewer's left, with the nose to its right. The other eye is its mirror image.
   - eyeball.png has no pupil, highlight or shadow: the firmware draws those or takes them from eye.json.
   - open.png and closed.png are the same skin, lined up pixel for pixel. The opening in open.png is really
     transparent, not white or a checkerboard, and has clean edges.
   - PNGs with 8 bits per channel, RGB or RGBA, not interlaced, in exactly the sizes the guide gives.
   - Set lids.closedLine from where the lids meet in closed.png.

   Then run "node tools/pack_eye.mjs eyes/<name>" and fix what it reports. Show it in the preview
   (docs/EYE_SETS.md, Try it) with the eyes open, half shut and closed, looking to every side, and with the pupil at its
   smallest and largest. Fix gaps, seams and edges that show. Tell me what you couldn't check.
   ```

2. Look at it in the preview yourself: `python -m http.server 8321 --bind 127.0.0.1`, then
   <http://localhost:8321/tools/eye-preview/?set=NAME>, with the folder's name for `NAME`.
3. On the device, open ⚙️ → Eyes → **Upload a set** and pick `eyes/<name>.eye`, or a zip of the folder.

With a chat that can't open the repository, attach `docs/EYE_SETS.md` and the files of `eyes/peridot` to the prompt, and do the
packing and the preview yourself. If it can only make pictures, `eye.json` can be a copy of Peridot's to start from.

To build a set into the firmware, see [Built-in sets](docs/EYE_SETS.md#built-in-sets). Only share artwork you have the
rights to.

## Make your own figure

The mounts for the lenses, displays, microphones, board and USB-C socket are ready-made solids. A new figure only needs a
shape around them, which an AI agent with a CAD program or Python can design.

| | |
|---|---|
| [LORIINI_EYES_FIT_GUIDE.md](enclosure/LORIINI_EYES_FIT_GUIDE.md) | What the agent has to follow: parts, sizes, steps, printing |
| [enclosure/step/](enclosure/step) | The mounts to add to and cut from the figure |
| [enclosure/stl/](enclosure/stl) | To print as they are: the clip, the USB mount and small test pieces |
| [enclosure/check_model.py](enclosure/check_model.py) | Checks that the eyes and microphones fit in a finished model |
| [enclosure/example/](enclosure/example) | A simple head, made step by step, that passes the check |

1. Buy the parts first and measure yours against [the guide's list](enclosure/LORIINI_EYES_FIT_GUIDE.md#1-the-parts): modules
   sold under the same name differ.
2. Clone this repository, open it with the agent, and give it this prompt, with your own idea in the first line:

   ```text
   Design a 3D-printable figure for this project: <for example: a sitting owl, about 130 mm wide, with a USB-C socket at
   the back>.

   Read enclosure/LORIINI_EYES_FIT_GUIDE.md first and follow it exactly. Start from the solids in enclosure/step/, and use
   enclosure/example/build_example.py to see how they are placed, added and cut.

   - The shape and style are yours. The seat, groove, clip and slots are not: don't change or redraw them. If something
     doesn't fit, move it or change the figure.
   - Before you start, ask me only what you can't decide, such as the size and where the board and the cable go.
   - The shape has to be your own, not a copy or remix of a model whose license doesn't allow it.
   - Run enclosure/check_model.py until it says ALL PASS, again after every change and on the final files. Check the
     board, the ESP32-S3 and the USB mount as the guide describes, as the script doesn't cover them.
   - Give me the STL files of all parts, how to print each one and how to put it together.

   Tell me what was only checked on the model. Don't say that something fits in print.
   ```

3. Print the test pieces in `enclosure/stl/` and try your parts in them before printing the whole figure.

Which mounts have been printed and which were only checked on the model is
[at the end of the guide](enclosure/LORIINI_EYES_FIT_GUIDE.md#8-what-has-been-proven).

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

The displays start with the Jaisor logo, half of it on each, for 2 seconds, then the eyes: they don't wait for WiFi.

With no network configured, or when the configured one can't be reached for about a minute, the device starts an
access point, `LoriiniEyes_<chip id>`, password `password123`. Join it, open <http://192.168.4.1>, go to ⚙️ →
**WiFi** and enter your network. The displays show the same for 15 seconds, and again every minute: the access
point's name, its password and the address. With a network configured and nobody joining the access point, the device
restarts after a minute to try that network again. Once it has joined, the displays show the network and the device's
address for 2 seconds, and the serial log has them too. The web UI, MQTT and factory reset are
described in the [base's README](https://github.com/jaisor/LoriiniBase#web-ui).

## Miscellaneous

### A smaller board

The DevKitC-1 is easy to wire and has pins to spare, but it is large. The small ESP32-S3 boards have the same processor at the
same speed; what most of them lack is memory. None of these has been tried with this firmware.

| Board | Flash / PSRAM | |
|---|---|---|
| ESP32-S3 Super Mini, Waveshare ESP32-S3-Zero | 4 / 2 MB | Too small as it is: the firmware takes 2.3 MB, and updates over WiFi need room for two |
| Waveshare ESP32-S3-Zero N8R8 | 8 / 8 MB | Should do with a smaller [partitions.csv](partitions.csv), which leaves about 1.9 MB for eye sets instead of 9.9 |
| [Seeed XIAO ESP32S3 Plus](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/) | 16 / 8 MB | The best match: the same memory as the DevKitC-1, in 21 x 17.8 mm |

There is a [circuit board](#circuit-board) for the XIAO ESP32S3 Plus, with sockets for the eyes and microphones.

For the XIAO ESP32S3 Plus:

- **Pins:** the microphones and the left display can stay on theirs. GPIO 14 to 18 aren't brought out, so the right display and
  RST have to move, on that board to 38 to 42. Change them in [include/Pins.h](include/Pins.h).
- **Battery:** Seeed lists GPIO 10, the left display's CS, as the battery's measurement, but in the module's schematic (V1.1)
  nothing connects the two, so it can stay.
- **Soldering:** only 11 of the pins are through holes. The others are small pads on the edge, and some are needed.
- **Antenna:** attach the one that comes with it, or WiFi will be weak.
- **Enclosure:** the board posts and the space for the board are made for the DevKitC-1.

### An eye glitches, mostly when connected to a PC

Stray lines or shifted, wrongly colored patches that go away within about 3 seconds are most likely noise on that display's
wires. It gets 40 million bits a second and can't tell when one is wrong; the firmware redraws everything about every 3 seconds.
A PC's USB port brings its own ground and noise, more than a charger usually does, and reading the serial log adds traffic. The
left display is the likelier one, as its pins are at the USB end of the board.

To find out, close the serial monitor, or run it from a charger and read the log at `/log` instead. If the glitches stop, try
these, the easiest first:

1. Shorter wires, SCK and MOSI above all, with a ground wire next to them and away from the USB cable.
2. A 100 nF and a 10 to 47 µF capacitor across the display's power pins.
3. A 33 to 100 Ω resistor in SCK and in MOSI, at the ESP32's end.
4. A slower display clock: `DISPLAY_CLOCK_HZ` in [src/displays/Displays.cpp](src/displays/Displays.cpp), for example 80 MHz / 3
   instead of 40 MHz. Large movements get a little less smooth.

A short freeze with a clean picture is something else: the left eye shares its processor core with the serial log.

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
| [hardware/](hardware) | A circuit board with a XIAO ESP32S3 Plus and sockets, as a KiCad project |
| [tools/eye-preview/](tools/eye-preview) | The desktop preview |
| [tools/pack_eye.mjs](tools/pack_eye.mjs) | Packs eye sets, for the device or to build in, with the pictures above |
| [tools/preview_png.mjs](tools/preview_png.mjs) | Draws those pictures |
| [tools/make_catalog.mjs](tools/make_catalog.mjs) | Makes an online catalog of eye sets |
| [docs/EYE_SETS.md](docs/EYE_SETS.md) | How an eye is made up, and the artwork's layout |
| [docs/PLAN.md](docs/PLAN.md) | Plan, milestones and open questions |
| [docs/images/](docs/images) | The pictures on this page |

## License

[Apache 2.0](LICENSE)
