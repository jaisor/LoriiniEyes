#pragma once

// This gadget's compile-time options. The Loriini Base library reads this file too, so the library
// and the gadget agree on them. The other options and their defaults are in the library's
// src/loriini/Configuration.h.

// Name on the web pages (until it's changed on the Device page), the setup access point's name with the
// chip id appended, and the Home Assistant node id: changing it makes new Home Assistant devices.
#define LORIINI_DEVICE_NAME "LoriiniEyes"

// Where the settings are stored (NVS namespace, at most 15 characters)
#define LORIINI_SETTINGS_NAMESPACE "leyes"

// Web pages' title and header, and Home Assistant's support link
#define LORIINI_PRODUCT_NAME "Loriini Eyes"
#define LORIINI_PROJECT_URL "https://github.com/jaisor/LoriiniEyes"

// Default MQTT base topic (the device id is appended)
#define LORIINI_MQTT_TOPIC "loriini_eyes"

// The eyes are always on, so there is nothing to sleep between
#define LORIINI_NO_DEEP_SLEEP
