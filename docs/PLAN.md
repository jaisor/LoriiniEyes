# Plan

What Loriini Eyes is meant to become, in the order it gets built. Each milestone ends with something that runs on
the device, and is designed in detail when it is started. Details marked *proposed* are starting points, not
decisions.

| # | Milestone | Status |
|---|---|---|
| 0 | [Foundation](#0-foundation) | Done |
| 1 | [Displays](#1-displays) | Done; both displays work in the first figure |
| 2 | [Drawing an eye](#2-drawing-an-eye) | Done; the six sets in `eyes/` are built in |
| 3 | [Looking, blinking, winking](#3-looking-blinking-winking) | Done; the hour's run to do |
| 4 | [Control](#4-control) | Done |
| 5 | [Eye sets on the device](#5-eye-sets-on-the-device) | Done |
| 6 | [Eye sets from online](#6-eye-sets-from-online) | Done on the device; the catalog isn't published yet |
| 7 | [Microphones](#7-microphones) | Written; not tried with microphones, as they aren't wired yet |
| 8 | [Reacting to sound](#8-reacting-to-sound) | Written; tried with made-up sounds only |
| 9 | [Falling asleep](#9-falling-asleep) | Written; tried in the preview only |

Milestones 1 to 6 build on each other. 7 only needs the foundation, so it can move earlier.

## Decisions so far

- **Two GC9A01 displays and two INMP441 microphones**, an eye per display.
- **A gadget on Loriini Base**, as a library pinned to a release. The base isn't copied or edited here.
- **ESP32-S3 N16R8, base in headless mode**. The displays and microphones take 12 pins,
  or 9 with one SPI bus; the Waveshare LCD board has 4 free, plus its I2C bus. The images
  need the PSRAM and the 16MB flash.
- **No backlight control**: the display modules have no backlight pin, so any dimming is done in the picture.
- **ESP-IDF's `esp_lcd` drives the displays**. It sends in the background while the next strip is drawn; GFX Library
  for Arduino's SPI buses hold the CPU while they send. That library still draws the text, into a picture in PSRAM.
- **A task and a core per eye.** One core can't draw both at 30 fps. Each SPI bus has its interrupts on its task's
  core: across cores, the SPI driver sometimes waited forever.
- **33 frames a second, and none when nothing moves.** Drawing nonstop left the web server and updates almost no time.
- **40 MHz for the displays**: enough for that, and less picky about the wires than 80.
- **Flash layout now rather than later**: two 3MB app slots and 9.9MB for eye sets. OTA can't change it.
- **ElegantOTA Pro**, from our private fork, as in Loriini Sensor. Building needs access to the fork, and CI a deploy
  key secret; the free ElegantOTA is a one-line change away, and what CI builds with when it has no key.
- **The eyes' settings are on a page of their own**, `/eyes`, which is where later ones go too.
- **Requests to the eyes**: everything that controls them hands `CDisplays::ask()` a request. What someone asked for goes
  before a reaction to sound, and that before what the eyes do by themselves.
- **Eye sets are checked in memory before anything is written**, and one task does all the reading, writing and
  downloading, one after the other.
- **The browser turns a zip of artwork into an eye set**, not the device: no PNG decoder in the firmware, and the same
  code as the tools, so the same result. The device checks what it gets, as with any set.
- **The catalog is a JSON file with the sets next to it**, on any HTTPS server. Proposed address:
  `https://jaisor.github.io/LoriiniEyeSets/catalog.json`, a setting.
- **A sensitivity slider for each microphone**, which calibrates them against each other and sets how easily the eyes
  react. There is no third one for both.
- **Sound is measured, never kept**: no recording, and nothing of it on MQTT.
- **Figures of any shape, with the same mounts**: the sockets, clips and microphone slots in [enclosure/](../enclosure) stay as
  they are, and the figure is designed round them. The microphones face left and right; where the board goes is free.
- **Layered eyes with sliding lids**, designed in a desktop preview before the firmware: [EYE_SETS.md](EYE_SETS.md).

## Milestones

### 0. Foundation

Repository, build, CI, documentation, this plan. The firmware is the plain base: WiFi setup, web UI, MQTT, OTA.

### 1. Displays

Both displays show something, fast enough to animate.

- Pins in a header: `include/Pins.h`.
- Both GC9A01s brought up with a test picture: which display it is, which way is up, red, green and blue, and a dot
  running around the rim.
- At boot, the Jaisor logo across both, the emblem on one and the name on the other, for 2 seconds, then the eyes
  without waiting for WiFi (a configured network that isn't there took up to a minute, and in setup mode the base restarts
  every minute or so to try it again, so waiting on WiFi meant logo and setup screen in turn, and never the eyes). Once
  WiFi is up, the network and the device's address for 2 seconds; in setup mode the access point, its password and the
  address, for 15 seconds every minute.
- Open: a display now and then stays dark (backlight on) after a power-on, while the other one works; a reboot after it
  (the displays stay powered) brings it back every time. Not enough: driving both displays' pins, chip select high,
  before the shared reset; a software reset of each right before its settings; waiting until 2 seconds after power-on
  before the first reset. Being tried: after a power-on, both are sent their settings again 1 second into the logo
  (`CONFIGURE_AGAIN_MS`), as a reboot does. Until then the Reboot button on the Device page is the workaround.
- Frame rate, both displays with full frames of the test picture: 40 fps, and 35 with about 30 web requests a second. One full 240x240
  frame at 16 bits is 921,600 bits: 23ms at 40MHz, 11.5ms at 80MHz. Both displays on one bus take twice that, about
  21 fps at 40MHz, which is why each has its own bus. Sending only the area that changed helps too.

**Done when** both displays show a moving test image at 30 fps or more while the web UI is in use.

### 2. Drawing an eye

One eye set, built into the firmware, drawn properly at any gaze position and any eyelid opening.

- `tools/pack_eye.mjs` packs a set's folder into a `.eye` file; the firmware has all of `eyes/`.
- `src/eyes/` has the loader and the renderer, a port of `tools/eye-preview/eye.js`. 40 poses drawn on the board were
  the same as the preview's, to the pixel.
- 33 fps, with some seconds at 25 to 32 when single frames take up to 45 ms. With 35 web pages a second, far more than
  normal use, 30 on average and 21 at worst (azure, a set since removed): eyes that fill the display, as peridot does
  too, are more to draw than the placeholder was (30 at worst).
- The highlight's strength is a setting, for a lens in front of the displays.

**Done when** a set made by the converter shows on both displays, and gaze, lids and pupil move without tearing or
dropping below 30 fps.

### 3. Looking, blinking, winking

The eyes come alive by themselves.

- As in the desktop preview: quick jumps between points with pauses in between; blinks at irregular intervals, now and
  then a slow one; the upper lids follow the gaze down; pupils widen and narrow. Now and then a wink, and the eyes
  converge a little for things close by.
- `CEyeMotion` takes requests: look at a point, blink, wink left or right, glance, startle, go back to idling.

**Left to do:** let them run for an hour and watch.

### 4. Control

- Home page: a pad to steer the gaze, buttons for blink and wink. The same as a JSON API, `/api/eyes/...`.
- MQTT commands and Home Assistant entities: blink, wink, look, eye set, brightness, react to sound. Loriini Base 1.3.0
  adds what this needed: `<base>/command/<name>` and discovery for more than sensors.
- Settings: brightness, liveliness, time between blinks, winks.

**Left to do:** look at the entities in Home Assistant itself; only the MQTT messages were checked.

### 5. Eye sets on the device

- Sets in LittleFS; peridot, built in, stays as the fallback. Upload, list, select and delete on the Eyes page.
- Six sets are built in, compressed: together they take 600KB, little more than one did before.
- A zip of a set's artwork can be uploaded as the custom set. The browser packs it, with the code of the tools.
- Tried on the board: a set survives a restart; one that is cut short, damaged, too large or badly named is refused and
  the eyes stay as they were. 30 fps while one is saved.

### 6. Eye sets from online

- `tools/make_catalog.mjs` makes the catalog. The device shows it with previews, downloads over HTTPS with the
  certificate checked, and installs only what has the catalog's size and checksum.
- Tried with a catalog on a computer in the same network (plain HTTP, in a test build), and HTTPS against public
  servers: certificates of another host or an unknown authority are refused. An expired one isn't: the TLS library
  that comes with Arduino leaves dates out.

**Left to do:** decide where the catalog lives, and publish it. The sets need an author and a license first.

### 7. Microphones

- Capture on one I2S bus at 48 kHz, in a task of its own. Levels, noise and the difference between the two on the Sound
  page, live, next to a sensitivity slider for each.
- 40 ms of buffers. No sound was lost with 40 web requests a second; saving an eye set can lose a moment of it.
- A switch on the Device page turns them off: no task, no Sound page or menu entry, no sound settings on the Eyes page and
  no **React to sound** in Home Assistant. It restarts the device, as the base makes its menu once, when the web server
  starts.

**Left to do:** wire them; check that left is left, how much noise WiFi and the displays add, and calibrate.

### 8. Reacting to sound

- A sound counts from 60 dB on, when it's 10 dB over the steady noise, which is learned within about 5 seconds. The eyes
  glance towards it; from 88 dB they are startled.
- The side comes from the difference in arrival time, by correlation; from which microphone is louder when that isn't
  clear; and with neither, the eyes look ahead. Two microphones only tell left from right.
- With made-up noise and tones fed to the code on the board the side was right to 0.01, also with one microphone set
  twice as sensitive. A room with echoes will be worse. It takes 6% of a core.

**Left to do:** try it with claps and voices in a room, and adjust the thresholds in `src/sound/SoundAnalysis.h`.

### 9. Falling asleep

- A setting, off at first, with the minutes until then. Over about a minute the lids sag and are pulled up again a
  little less each time, the eyes roll up under them, blinks get slower, looking around rarer and the pupils narrower.
  They nod off once, catch themselves, and shut.
- The time counts from the last thing asked of them, and with **Only when it's quiet** also from the last sound that
  stands out from the noise: steady noise doesn't keep them awake. That is a slider for how quiet it has to be, from 90
  dB down to 40, and off all the way to the left. They don't fall asleep while steered.
- A sound from a set level on wakes them with a start, and they look towards it. That uses the level of every 10 ms,
  as a sound can get loud after it began. **Wake up** and turning the setting off wake them slowly.
- After 5 minutes asleep the displays are drawn black and turned off (the panel only: the backlight has no pin), and
  come back with the first frame of waking up. Brightness and the other settings aren't touched.
- `CEyeSleep` is the firmware's, `tools/eye-preview/sleep.js` the preview's. The two gave the same lids in 11 million
  simulated frames, with the same random numbers.

**Left to do:** watch it on the displays, also them going dark and coming back, and find a good default for how loud a
sound has to be.

### 10. A board of its own

- [hardware/](../hardware) is a KiCad project: a XIAO ESP32S3 Plus soldered flat, and a 1.25 mm socket for each eye and
  microphone, all on the front. 37 x 28.5 mm, with four M2 holes 32.5 x 24 mm apart. The back has
  a pad for a wire for each of the sockets' pins.
- The left display and the microphones keep their pins. The right display and RST move to GPIO 38 to 42, as the XIAO has no
  14 to 18.
- USB is the module's own socket, with a fully wired USB-C extension lead to the outside of the figure. No pads for USB wires.
- A battery is possible: two slots, BAT+ and BAT- on the back, to solder its wires to the module's battery pads. The module
  charges it. No socket or switch on the board for now, and its level isn't measured.
- Checked in KiCad only: ERC, DRC and the nets against `Pins.h`.

**Left to do:** the firmware's pins for it, next to the DevKitC-1's; then have it made and try it. The enclosure needs
posts for it: it doesn't fit the strip board's.

## Open questions

| Question | Needed for |
|---|---|
| Do the sliding lids suit the real artwork, or does it need poses in between? The placeholder looks right. | 2 |
| Where will the eye set catalog live, and under which license are the sets? *Proposed*: a public repository, LoriiniEyeSets, on GitHub Pages. | 6 |
| Is looking towards a sound and being startled what the microphones are for, or more? | 8 |
| "Eyes mode" suggests more modes. Which? | later |
| Does a figure get a battery? Then which cell, and where do its switch and the USB-C lead's socket go? | 8 |
