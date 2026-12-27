# Plan

What Loriini Eyes is meant to become, in the order it gets built. Each milestone ends with something that runs on
the device, and is designed in detail when it is started. Details marked *proposed* are starting points, not
decisions.

| # | Milestone | Status |
|---|---|---|
| 0 | [Foundation](#0-foundation) | Done; not yet run on a board |
| 1 | [Displays](#1-displays) | In progress: left display's still image written, not yet run on a board |
| 2 | [Drawing an eye](#2-drawing-an-eye) | Design agreed, tried in the desktop preview |
| 3 | [Looking, blinking, winking](#3-looking-blinking-winking) | Behavior and expressions tried in the desktop preview |
| 4 | [Control](#4-control) | |
| 5 | [Eye sets on the device](#5-eye-sets-on-the-device) | |
| 6 | [Eye sets from online](#6-eye-sets-from-online) | |
| 7 | [Microphones](#7-microphones) | |
| 8 | [Reacting to sound](#8-reacting-to-sound) | |

Milestones 1 to 6 build on each other. 7 only needs the foundation, so it can move earlier.

## Decisions so far

- **Two GC9A01 displays and two INMP441 microphones**, an eye per display.
- **A gadget on Loriini Base**, as a library pinned to a release. The base isn't copied or edited here.
- **ESP32-S3 N16R8, base in headless mode**. The displays and microphones take 13 pins,
  or 9 with one SPI bus and no backlight control; the Waveshare LCD board has 4 free, plus its I2C bus. The images
  need the PSRAM and the 16MB flash.
- **Flash layout now rather than later**: two 3MB app slots and 9.9MB for eye sets. OTA can't change it.
- **Displays through ESP-IDF's `esp_lcd`**, from this repository's own code. Loriini Base stays generic (WiFi, web UI,
  settings, MQTT, OTA): nothing about the eye displays goes there.
- **Ideas from other open source eyes**, with credit in the README: expressions and lid shapes from LCD-Eyes, motion
  from Adafruit's M4_Eyes. Neither draws eyes from layered pictures, so the drawing stays our own.
- **The microphones are for the eyes to follow sound.**
- **Free ElegantOTA**, so the build and CI need no access to a private repository. ElegantOTA Pro, as in Loriini
  Sensor, is a one-line change plus a deploy key secret.
- **Layered eyes with sliding lids**, designed in a desktop preview before the firmware: [EYE_SETS.md](EYE_SETS.md).

## Milestones

### 0. Foundation

Repository, build, CI, documentation, this plan. The firmware is the plain base: WiFi setup, web UI, MQTT, OTA.

**Left to do:** flash it on the board, join WiFi and open the web UI.

### 1. Displays

Both displays show something, fast enough to animate.

The design, from reading the drivers' source. The pin header, `CEyeDisplay` and the left display's still image are
written and build; nothing has run on a board yet.

**Driver: ESP-IDF's `esp_lcd`** (decided), which is in the Arduino core already. GFX Library for Arduino has a GC9A01 driver, but
its SPI classes wait for every transfer, the DMA one too: one task could neither draw while sending nor feed both
displays at once. `esp_lcd` queues a transfer and returns. It has no GC9A01 panel, so the start-up commands come from
GFX's table.

**One SPI bus per display**, as wired in the README. Time to send full frames, before any drawing:

| SPI clock | A bus each | One shared bus |
|---|---|---|
| 40MHz | 23.0ms, at most 43 fps | 46.1ms, at most 21 fps |
| 80MHz | 11.5ms, at most 86 fps | 23.0ms, at most 43 fps |

There is no step between 40 and 80MHz, and the one below 40, 26.7MHz, just misses 30 fps (34.6ms a frame), so the
wires have to be short enough for 40. With a bus each, the 30 fps goal doesn't depend on 80MHz working over jumper
wires: start at 40, then try 80. The left display is on SPI2's direct pins; the right one, on SPI3, goes through the
GPIO matrix, so it is the one to watch at 80.

**Drawing in strips from one task**, the shape milestone 2 needs:

- Strips of 240x16, two buffers per display, 31KB of internal DMA memory in all. One is drawn while the other is sent.
  Sending a strip first waits for the display's previous one, so nothing else has to synchronize them.
- Left strip, right strip, next row of strips. The window is set once per frame: the first strip goes out with command
  `0x2C`, the others with `0x3C` (continue).
- Pixels are drawn in the CPU's byte order and swapped as the strip is sent, as the display wants the high byte first.
- The task runs on core 1 at priority 2, above `loop()`, and sleeps at least a tick per frame so that `loop()` gets its
  turn. WiFi and MQTT are on core 0. AsyncTCP runs on either core at a higher priority:
  `-D CONFIG_ASYNC_TCP_RUNNING_CORE=0` keeps it off the drawing.

**Code:**

| File | |
|---|---|
| `include/pins.h` | All pins, microphones included; the backlight can be "none" |
| `src/EyeDisplay.h`, `.cpp` | `CEyeDisplay`: one panel, its bus, start-up, rotation, strip buffers |
| `src/EyesModule.h`, `.cpp` | `CEyesModule`, the `CModule`: starts both displays and the task, counts frames, reports |
| `src/TestImage.h`, `.cpp` | The test images; goes away in milestone 2 |

**Start-up:** backlight off, one reset pulse for both displays (they share the pin), start-up commands to each, a first
frame, then picture and backlight on. A display can't be read back, so a missing one goes unnoticed; a failed bus or allocation is
logged and leaves the web UI running.

**Test images:** for 5 seconds after boot a still one: "L" or "R", an arrow up, red, green and blue patches, a gray ramp
and a ring at the very edge. It shows swapped displays, rotation, mirroring, color order and inversion. Then a 360x280
picture in PSRAM, moved around like an eyeball under the gaze, which also gives a first idea of PSRAM speed for
milestone 2.

**Measured**, on the status page and in `/api`: frames per second, longest frame, and time drawing and waiting for SPI.

**Order of work:** left display with the still image at 40MHz; the right one; the task and moving image; the numbers
with the web UI in use; 80MHz; then the pins, clock and results go into this plan and the README.

**Known limits:** saving settings and OTA stop flash access, and the drawing with it, for a moment. The usual modules
don't bring out the display's sync signal, so a tear line in fast movement can't be ruled out: look for it here, as
milestone 2 promises none.

**Done when** both displays show a moving test image at 30 fps or more while the web UI is in use.

### 2. Drawing an eye

One eye set, built into the firmware, drawn properly at any gaze position and any eyelid opening.

- The layers and the artwork are worked out in the desktop preview: [EYE_SETS.md](EYE_SETS.md). Port
  `tools/eye-preview/eye.js` to C++, and measure it.
- Settle the packed `.eye` file, and write the converter from a set's folder to it.
- Draw in strips from PSRAM through a small buffer in internal RAM: two full frames are 230KB, a lot of the
  internal RAM beside WiFi.

**Done when** a set made by the converter shows on both displays, and gaze, lids and pupil move without tearing or
dropping below 30 fps.

### 3. Looking, blinking, winking

The Eyes mode comes alive by itself.

The behavior is worked out in the desktop preview: port `tools/eye-preview/motion.js` to C++.

- Gaze: quick jumps between points with pauses and tiny movements in between, both eyes together and slightly crossed.
- Blink: both eyes, at irregular intervals, now and then twice. Wink: one eye.
- Eyelids that follow the gaze up and down.
- Expressions: happy, sad, angry, startled, excited, tired, suspicious, curious, shy. A table of numbers that works for
  every eye set, fading from one to the next.
- An interface for everything that comes later: look at a point, blink, wink left or right, an expression, go back to
  idling. A
  request takes over from the idle behavior, then hands back.

**Done when** the eyes run for an hour looking natural, with each action also available as a call.

### 4. Control

Control from outside, through what the base offers.

The Eyes page (`/eyes`) is there already, with the displays' status and the brightness setting. It uses the base's web
pages for modules, new in its v1.2.0.

- On the Eyes page: a pad to steer the gaze, buttons for blink, wink and the expressions.
- JSON API for the same.
- MQTT commands and Home Assistant entities. The base only announces sensors (`homeassistant/sensor/...`) and only
  takes settings in, so buttons and commands probably need an addition to Loriini Base first.
- Settings, on the same page: how lively the eyes are, blink interval.

**Done when** the eyes can be steered from a phone and from Home Assistant.

### 5. Eye sets on the device

Several sets, switched without a new firmware.

- Store sets in the 9.9MB partition (LittleFS); the built-in one stays as the fallback.
- Upload, list, select and delete on the web UI; the selected set is a setting. An upload is a ZIP of the set's folder
  (decided); *proposed*: the upload page unpacks and packs it in the browser ([EYE_SETS.md](EYE_SETS.md#on-the-device)).
- Check a set before using it, and load it without the eyes freezing.

[TeensyEyes](https://github.com/chrismiller/TeensyEyes) and M4_Eyes come with textured eyes for 240x240 displays that
could be converted into sets, once the license of each one's artwork is clear.

The three sets so far are 479 to 509KB uncompressed, so about 20 fit. Compression can wait until that is too few.

**Done when** a set can be uploaded, selected and deleted from the browser, survives a reboot, and a broken file
leaves the eyes on the previous set.

### 6. Eye sets from online

Browse and download sets from the device's web UI.

- A catalog: a JSON index with name, author, license, preview, size and checksum per set, and the set files.
- Download over HTTPS with the certificate checked, to a temporary file, verified before it is installed.
- A version in the format, so older firmware can say that a set is too new for it.

The catalog has to be public for devices to read it without credentials, and this repository is private.
*Proposed*: a separate public repository for eye sets, served by GitHub Pages.

**Done when** a set published to the catalog can be found, previewed and installed on a device without a computer.

### 7. Microphones

Clean stereo sound from the two INMP441s.

- Capture on one I2S bus (left and right channels) in a task of its own. 16kHz is what the direction finding in
  milestone 8 recommends.
- Levels, noise floor and the difference between the microphones; a live view on the web UI.
- Check that WiFi and the displays' SPI don't add audible noise.

**Done when** both channels follow the right microphone, and capture runs next to the animation without dropped
samples or frames.

### 8. Reacting to sound

The eyes turn towards a sound, follow it when it moves, and startle at a loud one.

- Direction from the difference in arrival time. *Proposed*: Espressif's
  [esp-sr](https://github.com/espressif/esp-sr) has a function for two microphones, `esp_doa_process()`, that returns
  an angle from 0 to 180 degrees. It is in the ESP32 core's libraries already, without its header `esp_doa.h`; its
  license allows use on Espressif chips only. Not tried yet.
- **Microphones 6cm apart**, which is what it recommends, with 16kHz and 1024 samples at a time. The enclosure has to
  allow for that. The largest difference is then 0.17ms, not even 3 samples, so expect a coarse direction. Two
  microphones only tell left from right, not up from down or front from back.
- Following: a new sound is jumped to, one that moves is followed smoothly. `lookAt()` in `motion.js` does both.
- Reactions through milestone 3's interface: glance, stare, widen, blink.
- Sensitivity as a setting, and off.

**Done when** the eyes turn to the correct side for a clap or voice in a normal room, and stay calm in steady noise.

## Open questions

| Question | Needed for |
|---|---|
| Do the display modules have a voltage regulator (U3)? Then they get 5V, otherwise 3.3V. | 1 |
| Do the display modules have a backlight pin (BL)? Without one, the displays are always lit and brightness can only be done in the drawing. | 1 |
| Are the board and both displays at hand and wired as in the README? | 1 |
| Do the sliding lids suit the real artwork, or does it need poses in between? Amber Tabby and Azure look right in the preview; to be confirmed on the displays. | 2 |
| Which set is built into the firmware? | 2 |
| Where will the eye set catalog live? Who can add to it? | 6 |
| "Eyes mode" suggests more modes. Which? That decides when a mode setting is needed. | 4 |
| USB power only, or a battery? An enclosure, with 6cm between the microphones? | 8 |
