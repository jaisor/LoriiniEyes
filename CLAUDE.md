# CLAUDE.md

Loriini Eyes: animated eyes on two GC9A01 round displays (240x240, SPI) with two INMP441 I2S microphones, on an ESP32-S3 N16R8. The Eyes mode shows eyes that look around, blink and wink; eye sets are swappable and downloadable. It is a gadget on **[Loriini Base](https://github.com/jaisor/LoriiniBase)** (a PlatformIO library, sibling checkout `../LoriiniBase`), which runs WiFi with the setup access point, the web UI and JSON API, settings (NVS), MQTT with Home Assistant discovery, and OTA. Read the base's CLAUDE.md for those and for the module API; this repository only holds what is specific to the eyes.

**Status:** foundation only. `src/main.cpp` starts the base with nothing added. [docs/PLAN.md](docs/PLAN.md) has the milestones, the decisions made and the open questions: read it before starting a milestone, settle that milestone's open questions with the user first, and update it (status, decisions) as part of the work.

## Build / flash

```bash
pio run                      # env esp32s3_n16r8, the only one
pio run -t upload
pio device monitor           # native USB CDC
```

`pio` may not be on the PATH: on Windows it is `~/.platformio/penv/Scripts/pio.exe`. There are no unit tests; verification means building and testing on hardware. Say which of the two was done.

`lib_deps` pins the base to a release tag, and CI builds against that. A change that needs the base is made in `../LoriiniBase` (its own repository, CI and releases): build against it locally with `symlink://../LoriiniBase`, and commit only the tag line, moved to the new release. Something every gadget would want belongs there, not here.

## How it fits the base

- **Headless build** (`-D LORIINI_HEADLESS`): the base's touch screen UI (`CDisplay`, pages, Help) is off, as are its buttons, buzzer and battery. The two eye displays are this gadget's own hardware and don't go through `CDisplay`.
- Features are `CModule`s registered in `main.cpp` with `Loriini.addModule()` before `Loriini.begin()`: `addSettings()`, `begin()`, `loop()`, plus the web and MQTT hooks. `../LoriiniBase/examples/Gadget` shows each hook, and `../LoriiniSensor` is a complete gadget.
- [include/loriini_config.h](include/loriini_config.h) is read by the base too. `LORIINI_DEVICE_NAME` is also the Home Assistant node id and the setup AP name, and `LORIINI_SETTINGS_NAMESPACE` is where the settings live: changing either loses something for devices in use.
- [partitions.csv](partitions.csv): two 3MB app slots and a 9.9MB LittleFS partition for eye sets (labelled `spiffs`, which `LittleFS.begin()` looks for). OTA can't change the table.

## Conventions and gotchas

- **Left and right are the device's own**, as on a face, in code, settings, API and docs. Its left eye is on the viewer's right.
- Pins are in the README's wiring table (a proposal until milestone 1 has tried it). GPIO 8 / 9 are the base's I2C bus; 26-37 are the flash and octal PSRAM; 0, 3, 45, 46 are strapping pins; 19 / 20 are USB. When the code gets a pin header, that becomes the reference and the README follows it.
- Web handlers run on the AsyncTCP task and MQTT hooks in the MQTT task (core 0), not in `loop()`. Don't drive the displays or change animation state from them directly: hand a request to the task that draws.
- `Loriini.loop()` ends with a 5ms delay and shares its time with WiFi and web work, so nothing timing-critical can depend on it.
- Settings go through the base's registry in `addSettings()`, never persisted by hand. Keys are JSON and NVS names (first 15 characters unique) and must stay stable.
- HTML templates are `printf` formats (`%%` for a literal `%`). Escape anything user-set or downloaded with `HTML_escape()`.
- Downloaded eye sets are untrusted input: check sizes and dimensions before allocating or drawing.
- Style: classes prefixed with `C`, 2-space indent, `#pragma once`, `<Loriini.h>` for the base. Logging uses ArduinoLog (`Log.infoln`, ...).
