#pragma once

// The gadget's wiring, for the ESP32-S3-DevKitC-1 N16R8 (README, Wiring; docs/wiring.svg draws it).
// Left and right are the device's own, as on a face.
// Taken: 8, 9 (Loriini Base's I2C bus), 19, 20 (USB), 26-37 (flash, PSRAM), 43, 44 (serial), and
// 0, 3, 45, 46 (boot strapping).

// Displays: an SPI bus each, so both can be sent a picture at the same time. The left one's are the pins
// SPI2 reaches without going through the GPIO matrix.
#define PIN_LEFT_SCK    12
#define PIN_LEFT_MOSI   11
#define PIN_LEFT_CS     10
#define PIN_LEFT_DC     13

#define PIN_RIGHT_SCK   18
#define PIN_RIGHT_MOSI  17
#define PIN_RIGHT_CS    16
#define PIN_RIGHT_DC    15

#define PIN_DISPLAY_RST 14   // Both displays

// Microphones: one I2S bus, the L/R pin of each picks its channel (not used by the firmware yet)
#define PIN_MIC_SCK     4
#define PIN_MIC_WS      5
#define PIN_MIC_SD      6
