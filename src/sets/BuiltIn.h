#pragma once

#include "eyes/EyeSet.h"

#define EYE_SET_DEFAULT "peridot"

// The eye sets in the firmware. To add one: a line in BuiltIn.cpp, one in platformio.ini, and
// node tools/pack_eye.mjs --built-in, which packs all of eyes/.
struct built_in_t {
  const char *id;               // As a file's name (CEyeSets), and its folder's in eyes/
  const uint8_t *start, *end;   // An .eye file: the header as it is, the rest compressed (raw deflate)

  eye_header_t header() const;
  const char* load(CEyeSet &set) const;   // What's wrong, or nullptr
};

extern const built_in_t BUILT_IN[];
extern const size_t BUILT_IN_COUNT;

const built_in_t* BUILT_IN_find(const char *id);   // nullptr: none of them
