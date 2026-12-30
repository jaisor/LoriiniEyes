#pragma once

#include <Arduino.h>
#include "displays/Gc9a01.h"

#define EYEBALL_MAX 600   // Pixels either way
#define EYE_FORMAT 1      // The newest version of the file this firmware reads
#define EYE_FILE_MAX (2 * 1024 * 1024)   // More than the largest pictures take

// The .eye file, version 1 (docs/EYE_SETS.md; written by tools/pack_eye.mjs): this header, then
//   lid edges      upper open, lower open, closed line: int16 per column each, in 1/16 pixel
//   open, closed   DISPLAY_SIZE squared
//   eyeball
//   highlight, upper and lower lashes, each only if it has a size
//   the alpha of these three in the same order, a byte per pixel, 0-32
// Pictures are RGB565. Everything is little-endian, as the ESP32 is.
struct eye_header_t {
  char magic[4];              // "LEYE"
  uint16_t version;
  uint16_t headerSize;
  uint32_t fileSize;
  uint32_t checksum;          // CRC32 of everything after it
  char name[32];
  char author[32];
  float eyeballRadius;
  float pupilWidth[2];        // Smallest, largest
  float pupilHeight[2];
  float pupilTaper;
  float highlightX, highlightY, highlightFollow;
  float lidsFollow;
  uint16_t eyeballW, eyeballH;
  uint16_t gazeX, gazeY;
  uint16_t pupilColor;
  uint16_t feather, shadow;
  uint16_t highlightW, highlightH;
  uint16_t upperH, lowerH;    // Lashes, as wide as the display
  int16_t upperRoot, lowerRoot;
  uint8_t reserved[14];
};
static_assert(sizeof(eye_header_t) == 160, "tools/pack_eye.mjs writes 160 bytes");

struct eye_layer_t {
  uint16_t w = 0, h = 0;      // 0: the set doesn't have it
  const uint16_t *color = nullptr;
  const uint8_t *alpha = nullptr;
};

// An eye set, ready to draw. A file may come from anywhere, so everything in it is checked before use.
class CEyeSet {

public:
  ~CEyeSet() { clear(); }

  // What's wrong with a file in RAM, or nullptr when this firmware can use it
  static const char* check(const uint8_t *file, size_t size);
  // Takes over a file in RAM (heap_caps_malloc), also when it can't be used. What's wrong, or nullptr.
  const char* adopt(uint8_t *file, size_t size);
  const char* load(const uint8_t *file, size_t size);   // The same with a copy, in PSRAM
  void clear();

  const eye_header_t& info() const { return *(const eye_header_t*)data; }
  String getName() const;   // As in the file: HTML_escape() it

  const int16_t *upperOpen = nullptr, *lowerOpen = nullptr, *closedLine = nullptr;
  const uint16_t *open = nullptr, *closed = nullptr, *eyeball = nullptr;
  eye_layer_t highlight, upper, lower;
  // How much further out a pixel looks on the sphere: x offsets of one quadrant, 255 = past its rim
  const uint8_t *bulge = nullptr;

private:
  uint8_t *data = nullptr;
  uint8_t *bulgeTable = nullptr;

  bool makeBulge();
};

// The built-in set, eyes/peridot.eye (platformio.ini)
extern const uint8_t EYE_BUILT_IN_START[] asm("_binary_eyes_peridot_eye_start");
extern const uint8_t EYE_BUILT_IN_END[] asm("_binary_eyes_peridot_eye_end");
