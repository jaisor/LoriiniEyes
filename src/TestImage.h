#pragma once

#include <stdint.h>

// A still picture that shows what can be wrong with a display: "L" or "R" (swapped, mirrored), an arrow
// pointing up (rotation), red, green and blue from left to right (color order), black to white from left
// to right on a black background (inversion), and a ring at the very edge (offset).
// Draws `rows` rows from row y on, EYE_SIZE wide, RGB565.
void TEST_drawStill(uint16_t *out, int y, int rows, bool left);
