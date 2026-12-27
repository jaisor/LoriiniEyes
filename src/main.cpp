// Loriini Eyes, a gadget on Loriini Base: the base runs WiFi, the web UI, settings, MQTT and OTA. The
// eyes and microphones are registered here as modules (Loriini.addModule()) before Loriini.begin();
// docs/PLAN.md has the order they come in.

#include <Arduino.h>
#include <Loriini.h>

#include "EyesModule.h"

void setup() {
  Loriini.addModule(new CEyesModule());
  Loriini.begin();
}

void loop() {
  Loriini.loop();
}
