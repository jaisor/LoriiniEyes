#pragma once

// Every pin this gadget uses, on an ESP32-S3-DevKitC-1 N16R8. The README's wiring table follows this file.
//
// Left and right are the device's own, as on a face: its left eye is on the viewer's right.
//
// Not to be used: 0, 3, 45, 46 (boot strapping), 19, 20 (USB), 26 to 37 (flash and PSRAM), 43, 44 (serial).
// 8 and 9 are Loriini Base's I2C bus.

#define PIN_NONE -1

// Displays: an SPI bus each. The left one's are SPI2's direct pins, the right one's go through the GPIO matrix.
#define PIN_LCD_LEFT_SCK    12
#define PIN_LCD_LEFT_MOSI   11
#define PIN_LCD_LEFT_CS     10
#define PIN_LCD_LEFT_DC     13

#define PIN_LCD_RIGHT_SCK   18
#define PIN_LCD_RIGHT_MOSI  17
#define PIN_LCD_RIGHT_CS    16
#define PIN_LCD_RIGHT_DC    15

// Shared by both displays
#define PIN_LCD_RST         14
#define PIN_LCD_BL          21    // High = lit. Harmless if the modules have no backlight pin; PIN_NONE frees it

// Microphones: one I2S bus, L/R to GND on the left one and to 3.3V on the right one
#define PIN_MIC_SCK         4
#define PIN_MIC_WS          5
#define PIN_MIC_SD          6
