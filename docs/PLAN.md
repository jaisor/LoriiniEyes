# Plan

What Loriini Eyes is meant to become, in the order it gets built. Each milestone ends with something that runs on
the device, and is designed in detail when it is started. Details marked *proposed* are starting points, not
decisions.

| # | Milestone | Status |
|---|---|---|
| 0 | [Foundation](#0-foundation) | Done; not yet run on a board |
| 1 | [Displays](#1-displays) | |
| 2 | [Drawing an eye](#2-drawing-an-eye) | |
| 3 | [Looking, blinking, winking](#3-looking-blinking-winking) | |
| 4 | [Control](#4-control) | |
| 5 | [Eye sets on the device](#5-eye-sets-on-the-device) | |
| 6 | [Eye sets from online](#6-eye-sets-from-online) | |
| 7 | [Microphones](#7-microphones) | |
| 8 | [Reacting to sound](#8-reacting-to-sound) | |

Milestones 1 to 6 build on each other. 7 only needs the foundation, so it can move earlier.

## Decisions so far

- **Two GC9A01 displays and two INMP441 microphones**, an eye per display.
- **A gadget on Loriini Base**, as a library pinned to a release. The base isn't copied or edited here.
- **ESP32-S3 N16R8, base in headless mode** (*assumed, please confirm*). The displays and microphones take 13 pins,
  or 9 with one SPI bus and no backlight control; the Waveshare LCD board has 4 free, plus its I2C bus. The images
  need the PSRAM and the 16MB flash.
- **Flash layout now rather than later**: two 3MB app slots and 9.9MB for eye sets. OTA can't change it.
- **Free ElegantOTA**, so the build and CI need no access to a private repository. ElegantOTA Pro, as in Loriini
  Sensor, is a one-line change plus a deploy key secret.

## Milestones

### 0. Foundation

Repository, build, CI, documentation, this plan. The firmware is the plain base: WiFi setup, web UI, MQTT, OTA.

**Left to do:** flash it on the board, join WiFi and open the web UI.

### 1. Displays

Both displays show something, fast enough to animate.

- Settle the pins, and put them in a header.
- Bring up both GC9A01s: test pattern, orientation, colors, backlight if there is one.
- Measure the frame rate. One full 240x240 frame at 16 bits is 921,600 bits: 23ms at 40MHz, 11.5ms at 80MHz.
  Both displays on one bus take twice that, about 21 fps at 40MHz, which is why the *proposed* wiring gives each its
  own bus. Sending only the area that changed helps too.
- Pick the driver from those measurements: GFX Library for Arduino (already there with the base) or ESP-IDF's
  `esp_lcd`, and whether drawing gets a task of its own.

**Done when** both displays show a moving test image at 30 fps or more while the web UI is in use.

### 2. Drawing an eye

One eye set, built into the firmware, drawn properly at any gaze position and any eyelid opening.

- Choose how an eye is made up. *Proposed*: layers, rather than one picture per pose: an eyeball image larger than
  the display that shifts with the gaze, iris and pupil, and upper and lower eyelids over it. A few images then
  give every pose, and the pupil can change size.
- Define the eye set format around that: images, sizes, how far the eye can move, separate left and right eyes or
  one mirrored.
- Draw in strips from PSRAM through a small buffer in internal RAM: two full frames are 230KB, a lot of the
  internal RAM beside WiFi.
- A script that turns ordinary images into an eye set.

**Done when** a set made by the script shows on both displays, and gaze, lids and pupil move without tearing or
dropping below 30 fps.

### 3. Looking, blinking, winking

The Eyes mode comes alive by itself.

- Gaze: quick jumps between points with pauses in between, both eyes together, and a little convergence for things
  close by.
- Blink: both eyes, at irregular intervals. Wink: one eye.
- Eyelids that follow the gaze up and down.
- An interface for everything that comes later: look at a point, blink, wink left or right, go back to idling. A
  request takes over from the idle behavior, then hands back.

**Done when** the eyes run for an hour looking natural, with each action also available as a call.

### 4. Control

Control from outside, through what the base offers.

- Web dashboard: a pad to steer the gaze, buttons for blink and wink.
- JSON API for the same.
- MQTT commands and Home Assistant entities. The base only announces sensors (`homeassistant/sensor/...`) and only
  takes settings in, so buttons and commands probably need an addition to Loriini Base first.
- Settings: brightness, how lively the eyes are, blink interval.

**Done when** the eyes can be steered from a phone and from Home Assistant.

### 5. Eye sets on the device

Several sets, switched without a new firmware.

- Store sets in the 9.9MB partition (LittleFS); the built-in one stays as the fallback.
- Upload, list, select and delete on the web UI; the selected set is a setting.
- Check a set before using it, and load it without the eyes freezing.

A full-screen 16-bit image is 115KB, so the partition holds almost 90 uncompressed ones. Compression is worth
deciding on in milestone 2, with the format.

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

- Capture on one I2S bus (left and right channels) in a task of its own.
- Levels, noise floor and the difference between the microphones; a live view on the web UI.
- Check that WiFi and the displays' SPI don't add audible noise.

**Done when** both channels follow the right microphone, and capture runs next to the animation without dropped
samples or frames.

### 8. Reacting to sound

*Assumed purpose of the microphones, please confirm.* The eyes turn towards a sound, and startle at a loud one.

- Direction from the difference in arrival time. At a spacing of 10cm that is at most 0.29ms, 14 samples at 48kHz,
  so the spacing in the enclosure matters. Two microphones only tell left from right, not up from down or front
  from back.
- Reactions through milestone 3's interface: glance, stare, widen, blink.
- Sensitivity as a setting, and off.

**Done when** the eyes turn to the correct side for a clap or voice in a normal room, and stay calm in steady noise.

## Open questions

| Question | Needed for |
|---|---|
| Is the ESP32-S3 N16R8 the board to use, or is there another one at hand? A Seeed XIAO ESP32S3 has just enough pins with one SPI bus, and half the flash. | 1 |
| Do the display modules have a backlight pin? | 1 |
| What style of eyes: realistic, cartoon, both? Is there artwork to start from? | 2 |
| Where will the eye set catalog live? Who can add to it? | 6 |
| What are the microphones for, beyond looking towards a sound? | 7, 8 |
| "Eyes mode" suggests more modes. Which? That decides when a mode setting is needed. | 4 |
| USB power only, or a battery? An enclosure? | 8 |
