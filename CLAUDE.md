# CLAUDE.md

Loriini Eyes: animated eyes on two GC9A01 round displays (240x240, SPI) with two INMP441 I2S microphones, on an ESP32-S3 N16R8. The Eyes mode shows eyes that look around, blink and wink; eye sets are swappable and downloadable. It is a gadget on **[Loriini Base](https://github.com/jaisor/LoriiniBase)** (a PlatformIO library, sibling checkout `../LoriiniBase`), which runs WiFi with the setup access point, the web UI and JSON API, settings (NVS), MQTT with Home Assistant discovery, and OTA. Read the base's CLAUDE.md for those and for the module API; this repository only holds what is specific to the eyes.

**Status:** all planned features are written. Both displays work in the first figure, a cat; the microphones and falling asleep haven't been tried. [docs/PLAN.md](docs/PLAN.md) has what is done, the decisions made, what is left per milestone and the open questions: update it as part of the work.

## Build / flash

```bash
pio run                      # env esp32s3_n16r8, the only one
pio run -t upload
pio device monitor           # native USB CDC
```

`pio` may not be on the PATH: on Windows it is `~/.platformio/penv/Scripts/pio.exe`. There are no unit tests; verification means building and testing on hardware. Say which of the two was done.

`lib_deps` pins the base to a release tag, and CI builds against that. A change that needs the base is made in `../LoriiniBase` (its own repository, CI and releases): build against it locally with `symlink://../LoriiniBase`, and commit only the tag line, moved to the new release. The gadget's own version is `custom_version` in `platformio.ini`, on the web pages' footer and in Home Assistant. Something every gadget would want belongs there, not here.

## Eyes and the preview

[docs/EYE_SETS.md](docs/EYE_SETS.md) has the layers, the artwork's layout and `eye.json`. [tools/eye-preview/eye.js](tools/eye-preview/eye.js) is the reference renderer and [src/eyes/EyeRenderer.cpp](src/eyes/EyeRenderer.cpp) its C++ port, the same to the pixel: change them together. Keep it free of page code, with integer math and tables per pixel. All sets in `eyes/` are built in. After changing or adding one, run `node tools/pack_eye.mjs --built-in`: the firmware embeds the `.eyez` files, listed in `platformio.ini` and [src/sets/BuiltIn.cpp](src/sets/BuiltIn.cpp), and the README's table shows the `.png` it draws next to them. `eye.js` and [pack.js](tools/eye-preview/pack.js) are embedded too: the Eyes page packs an uploaded zip with them, so they have to run in browsers and Node.js alike. `app.js` is the page and its stand-in for the idle behavior; [sleep.js](tools/eye-preview/sleep.js) is falling asleep and waking up, with the same steps as [src/eyes/EyeSleep.cpp](src/eyes/EyeSleep.cpp): change them together. Run it with the `eye-preview` launch configuration, at `/tools/eye-preview/`. Gaze is in viewer coordinates; the art is the eye on the viewer's left.

## How it fits the base

- **Headless build** (`-D LORIINI_HEADLESS`): the base's touch screen UI (`CDisplay`, pages, Help) is off, as are its buttons, buzzer and battery. The two eye displays are this gadget's own hardware and don't go through `CDisplay`.
- Features are `CModule`s registered in `main.cpp` with `Loriini.addModule()` before `Loriini.begin()`: `addSettings()`, `begin()`, `loop()`, plus the web and MQTT hooks. `../LoriiniBase/examples/Gadget` shows each hook, and `../LoriiniSensor` is a complete gadget.
- [include/loriini_config.h](include/loriini_config.h) is read by the base too. `LORIINI_DEVICE_NAME` is also the Home Assistant node id and the setup AP name, and `LORIINI_SETTINGS_NAMESPACE` is where the settings live: changing either loses something for devices in use.
- [partitions.csv](partitions.csv): two 3MB app slots and a 9.9MB LittleFS partition for eye sets (labelled `spiffs`, which `LittleFS.begin()` looks for). OTA can't change the table.

## Enclosure

[enclosure/LORIINI_EYES_FIT_GUIDE.md](enclosure/LORIINI_EYES_FIT_GUIDE.md) is what to follow for a new printed figure. The dimensions are in [build_compat_parts.py](enclosure/build_compat_parts.py), which makes the files in `enclosure/step/`: change them there and rebuild, then update the outlines in the guide and the `stl/` files. `check_model.py` must pass for `enclosure/example/`. Say what was printed and what was only checked on the model.

## Conventions and gotchas

- Who does what: [src/control/](src/control) (web, MQTT, sounds) only hands over requests, with `CDisplays::ask()` and `CEyeSets`. `CEyeMotion` belongs to the displays' task, `CEyeSets`' files and downloads to its own low priority task, `CSoundAnalysis` to the microphones'.
- Entities and commands need Loriini Base 1.3.0 (`mqttCommand()`, `publishDiscovery(component, ...)`). List every entity in `CControl::mqttEntities()` too, or the base removes it.
- **Left and right are the device's own**, as on a face, in code, settings, API and docs. Its left eye is on the viewer's right.
- Pins are in [include/Pins.h](include/Pins.h), the reference: the README's wiring table and `docs/wiring.svg` follow it, change them together. GPIO 8 / 9 are the base's I2C bus; 26-37 are the flash and octal PSRAM; 0, 3, 45, 46 are strapping pins; 19 / 20 are USB.
- [src/displays/](src/displays): `CDisplays` owns the displays and the only tasks that draw on them, one per eye and core; the left one leads. `CGc9a01` sends strips by DMA; a strip's buffer is in use until the next `sendStrip()` returns, which has to be called on the core given to `begin()` (across cores the SPI driver hung). Pixels are RGB565 high byte first (`DISPLAY_COLOR()`).
- Drawing has a budget: the tasks outrank AsyncTCP and the loop, so what they use, the web UI and OTA lose. Test changes to it under web load, and check that the frame rate in `/api` still changes: a frozen one means a stuck task. The displays can't be read back; ask the user to look.
- The renderer reads its tables for every pixel: keep them in internal RAM (objects over 4KB from `new` land in PSRAM), and its loops small.
- Web handlers run on the AsyncTCP task and MQTT hooks in the MQTT task (core 0), not in `loop()`. Don't drive the displays or change animation state from them directly: hand a request to the task that draws.
- Internal memory is short: under web load the base's server cut pages off until allocations from 1KB on went to PSRAM (`main.cpp`). Look at `heap_free` in `/api` under load after adding a task or buffer.
- Don't run several PlatformIO builds at once: they reinstall `esptool` under each other.
- `Loriini.loop()` ends with a 5ms delay and shares its time with WiFi and web work, so nothing timing-critical can depend on it.
- Settings go through the base's registry in `addSettings()`, never persisted by hand. The eyes' are on `/eyes` (`settings.page("eyes")`, `webPages()`). Labels and group names are plain text, escaped by the base: emoji as UTF-8, not HTML entities. Keys are JSON and NVS names (first 15 characters unique) and must stay stable.
- HTML templates are `printf` formats (`%%` for a literal `%`). Escape anything user-set or downloaded with `HTML_escape()`.
- Eye sets and the catalog are untrusted input: `CEyeSet::check()` sees every file whole before it's drawn or saved, so a new field in the format needs its check there. Names out of them only go into pages as text (`textContent`, `HTML_escape()`).
- Style: classes prefixed with `C`, 2-space indent, `#pragma once`, `<Loriini.h>` for the base. Logging uses ArduinoLog (`Log.infoln`, ...).
