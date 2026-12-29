// Loriini Eyes, a gadget on Loriini Base: the base runs WiFi, the web UI, settings, MQTT and OTA. The
// displays, eye sets, microphones and what controls them are registered here as modules
// (Loriini.addModule()) before Loriini.begin().

#include <Arduino.h>
#include <Loriini.h>
#include <esp_heap_caps.h>

#include "control/Control.h"
#include "displays/Displays.h"
#include "sets/EyeSets.h"
#include "sound/Microphones.h"

// Memory asked for without saying which kind comes from PSRAM from this size on, 4KB by default. Internal
// memory is short, and the web server cuts pages off without it; what needs it, asks for it.
#define PSRAM_FROM_BYTES 1024

void setup() {
  heap_caps_malloc_extmem_enable(PSRAM_FROM_BYTES);
  CDisplays *displays = new CDisplays();
  CEyeSets *sets = new CEyeSets(*displays);
  CMicrophones *microphones = new CMicrophones();
  Loriini.addModule(displays);
  Loriini.addModule(sets);
  Loriini.addModule(microphones);
  Loriini.addModule(new CControl(*displays, *sets, *microphones));
  Loriini.begin();
}

void loop() {
  Loriini.loop();
}
