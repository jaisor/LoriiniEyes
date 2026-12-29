#include "EyeSet.h"

#include <esp_heap_caps.h>
#include <esp_rom_crc.h>

#define HALF (DISPLAY_SIZE / 2)
#define EDGE_MAX (DISPLAY_SIZE * 16)

#define PIXELS (DISPLAY_SIZE * DISPLAY_SIZE)

static bool within(float v, float lo, float hi) {
  return v >= lo && v <= hi;   // false for NaN too
}

const char* CEyeSet::check(const uint8_t *file, size_t size) {
  eye_header_t h;
  if (size < sizeof(h)) return "too short";
  memcpy(&h, file, sizeof(h));
  if (memcmp(h.magic, "LEYE", 4) != 0) return "not an eye set";
  if (h.version > EYE_FORMAT) return "made for a newer firmware";
  if (h.version != EYE_FORMAT || h.headerSize != sizeof(h)) return "unknown version";

  if (!within(h.eyeballW, 16, EYEBALL_MAX) || !within(h.eyeballH, 16, EYEBALL_MAX)
    || (h.highlightW == 0) != (h.highlightH == 0) || h.highlightW > DISPLAY_SIZE || h.highlightH > DISPLAY_SIZE
    || h.upperH > DISPLAY_SIZE || h.lowerH > DISPLAY_SIZE) return "picture sizes out of range";
  const size_t layers = (size_t)h.highlightW * h.highlightH + (size_t)(h.upperH + h.lowerH) * DISPLAY_SIZE;
  const size_t expected = sizeof(h) + 3 * DISPLAY_SIZE * sizeof(int16_t)
    + (2 * PIXELS + (size_t)h.eyeballW * h.eyeballH) * sizeof(uint16_t) + layers * (sizeof(uint16_t) + 1);
  if (h.fileSize != expected || size != expected) return "wrong size";

  const size_t summed = offsetof(eye_header_t, checksum) + sizeof(h.checksum);
  if (esp_rom_crc32_le(0, file + summed, size - summed) != h.checksum) return "damaged";

  if (!within(h.eyeballRadius, 60, 10000) || h.gazeX > DISPLAY_SIZE || h.gazeY > DISPLAY_SIZE
    || !within(h.pupilWidth[0], 0, DISPLAY_SIZE) || !within(h.pupilWidth[1], 0, DISPLAY_SIZE)
    || !within(h.pupilHeight[0], 1, EYEBALL_MAX) || !within(h.pupilHeight[1], 1, EYEBALL_MAX)
    || !within(h.pupilTaper, 0.1f, 10) || !within(h.highlightX, -DISPLAY_SIZE, 2 * DISPLAY_SIZE)
    || !within(h.highlightY, -DISPLAY_SIZE, 2 * DISPLAY_SIZE) || !within(h.highlightFollow, -2, 2)
    || !within(h.lidsFollow, 0, 1) || h.feather > DISPLAY_SIZE || h.shadow > DISPLAY_SIZE
    || !within(h.upperRoot, -DISPLAY_SIZE, DISPLAY_SIZE) || !within(h.lowerRoot, -DISPLAY_SIZE, DISPLAY_SIZE)) {
    return "settings out of range";
  }

  const uint8_t * const end = file + size;
  for (const uint8_t *alpha = end - layers; alpha < end; alpha++) {
    if (*alpha > 32) return "alpha out of range";
  }
  // The renderer counts on the lids' edges being in order and on the display
  const int16_t *upperOpen = (const int16_t*)(file + sizeof(h));
  const int16_t *lowerOpen = upperOpen + DISPLAY_SIZE, *closedLine = lowerOpen + DISPLAY_SIZE;
  for (int x = 0; x < DISPLAY_SIZE; x++) {
    if (upperOpen[x] < 0 || upperOpen[x] > closedLine[x] || closedLine[x] > lowerOpen[x] || lowerOpen[x] > EDGE_MAX) {
      return "lid edges out of range";
    }
  }
  return nullptr;
}

const char* CEyeSet::load(const uint8_t *file, size_t size) {
  uint8_t *copy = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
  if (!copy) return "not enough memory";
  memcpy(copy, file, size);
  return adopt(copy, size);
}

const char* CEyeSet::adopt(uint8_t *file, size_t size) {
  clear();
  data = file;
  const char *problem = check(file, size);
  if (!problem && !makeBulge()) problem = "not enough memory";
  if (problem) {
    clear();
    return problem;
  }

  const eye_header_t &h = info();
  const uint8_t *at = data + sizeof(h);
  auto pixels = [&at](size_t count) { const uint16_t *p = (const uint16_t*)at; at += count * sizeof(uint16_t); return p; };
  upperOpen = (const int16_t*)pixels(DISPLAY_SIZE);
  lowerOpen = (const int16_t*)pixels(DISPLAY_SIZE);
  closedLine = (const int16_t*)pixels(DISPLAY_SIZE);
  open = pixels(PIXELS);
  closed = pixels(PIXELS);
  eyeball = pixels((size_t)h.eyeballW * h.eyeballH);
  highlight.w = h.highlightW;
  highlight.h = h.highlightH;
  upper.w = lower.w = DISPLAY_SIZE;
  upper.h = h.upperH;
  lower.h = h.lowerH;
  for (eye_layer_t *l : { &highlight, &upper, &lower }) l->color = pixels((size_t)l->w * l->h);
  for (eye_layer_t *l : { &highlight, &upper, &lower }) {
    l->alpha = at;
    at += (size_t)l->w * l->h;
  }
  return nullptr;
}

String CEyeSet::getName() const {
  return data ? String(info().name, strnlen(info().name, sizeof(info().name))) : String();
}

void CEyeSet::clear() {
  heap_caps_free(data);
  heap_caps_free(bulgeTable);
  data = bulgeTable = nullptr;
  bulge = nullptr;
  upperOpen = lowerOpen = closedLine = nullptr;
  open = closed = eyeball = nullptr;
  highlight = upper = lower = eye_layer_t();
}

bool CEyeSet::makeBulge() {
  bulgeTable = (uint8_t*)heap_caps_malloc(HALF * HALF, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!bulgeTable) return false;
  const float radius = info().eyeballRadius;
  for (int y = 0; y < HALF; y++) {
    for (int x = 0; x < HALF; x++) {
      const float px = x + 0.5f, d = hypotf(px, y + 0.5f);
      bulgeTable[y * HALF + x] = d >= radius ? 255
        : (uint8_t)fminf(254, floorf((asinf(d / radius) * radius / d - 1) * px + 0.5f));
    }
  }
  bulge = bulgeTable;
  return true;
}
