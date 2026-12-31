#include "BuiltIn.h"

#include <esp_heap_caps.h>
#include <miniz.h>   // The inflater in the chip's ROM

#define EMBEDDED(name) \
  extern const uint8_t name##_START[] asm("_binary_eyes_" #name "_eyez_start"); \
  extern const uint8_t name##_END[] asm("_binary_eyes_" #name "_eyez_end");
EMBEDDED(peridot)
EMBEDDED(amber)
EMBEDDED(topaz)
EMBEDDED(amethyst)
EMBEDDED(demon)
EMBEDDED(stoner)

const built_in_t BUILT_IN[] = {
  { EYE_SET_DEFAULT, peridot_START, peridot_END },
  { "amber", amber_START, amber_END },
  { "topaz", topaz_START, topaz_END },
  { "amethyst", amethyst_START, amethyst_END },
  { "demon", demon_START, demon_END },
  { "stoner", stoner_START, stoner_END },
};
const size_t BUILT_IN_COUNT = sizeof(BUILT_IN) / sizeof(BUILT_IN[0]);

const built_in_t* BUILT_IN_find(const char *id) {
  for (const built_in_t &b : BUILT_IN) {
    if (!strcmp(b.id, id)) return &b;
  }
  return nullptr;
}

eye_header_t built_in_t::header() const {
  eye_header_t h;
  memcpy(&h, start, sizeof(h));
  return h;
}

const char* built_in_t::load(CEyeSet &set) const {
  const size_t size = header().fileSize;
  if (size <= sizeof(eye_header_t) || size > EYE_FILE_MAX) return "wrong size";
  uint8_t *file = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
  // 11 KB, too much for a stack
  tinfl_decompressor *inflater = (tinfl_decompressor*)heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM);
  if (!file || !inflater) {
    heap_caps_free(file);
    heap_caps_free(inflater);
    return "not enough memory";
  }
  memcpy(file, start, sizeof(eye_header_t));
  uint8_t *out = file + sizeof(eye_header_t);
  size_t packed = end - start - sizeof(eye_header_t), unpacked = size - sizeof(eye_header_t);
  tinfl_init(inflater);
  const tinfl_status status = tinfl_decompress(inflater, start + sizeof(eye_header_t), &packed, out, out, &unpacked,
    TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  heap_caps_free(inflater);
  if (status != TINFL_STATUS_DONE || unpacked != size - sizeof(eye_header_t)) {
    heap_caps_free(file);
    return "damaged";
  }
  return set.adopt(file, size);   // Checks it
}
