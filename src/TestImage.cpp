#include "TestImage.h"

#include <stdlib.h>
#include "EyeDisplay.h"

#define RGB565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

#define LETTER_X      95
#define LETTER_Y      68
#define LETTER_SCALE  10

static const uint8_t LETTER_L[7] = { 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111 };
static const uint8_t LETTER_R[7] = { 0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001 };

static uint16_t stillPixel(int x, int y, const uint8_t *letter) {
  const uint16_t white = RGB565(255, 255, 255);

  // Ring, 3 pixels wide. Distances from the center in half pixels, as it lies between pixels.
  const int dx = 2 * x + 1 - EYE_SIZE, dy = 2 * y + 1 - EYE_SIZE;
  const int d2 = dx * dx + dy * dy;
  if (d2 <= EYE_SIZE * EYE_SIZE && d2 >= (EYE_SIZE - 6) * (EYE_SIZE - 6)) return white;

  // Arrow
  if (y >= 14 && y < 38 && abs(dx) <= 2 * (y - 13)) return white;
  if (y >= 38 && y < 58 && abs(dx) <= 14) return white;

  if (x >= LETTER_X && x < LETTER_X + 5 * LETTER_SCALE && y >= LETTER_Y && y < LETTER_Y + 7 * LETTER_SCALE) {
    const int column = (x - LETTER_X) / LETTER_SCALE;
    if (letter[(y - LETTER_Y) / LETTER_SCALE] & (0b10000 >> column)) return white;
  }

  if (y >= 150 && y < 178 && x >= 60 && x < 180) {
    const int patch = (x - 60) / 40;
    return patch == 0 ? RGB565(255, 0, 0) : patch == 1 ? RGB565(0, 255, 0) : RGB565(0, 0, 255);
  }

  if (y >= 186 && y < 204 && x >= 56 && x < 184) {
    const int gray = (x - 56) * 2;
    return RGB565(gray, gray, gray);
  }

  return 0;
}

void TEST_drawStill(uint16_t *out, int y, int rows, bool left) {
  const uint8_t *letter = left ? LETTER_L : LETTER_R;
  for (const int end = y + rows; y < end; y++) {
    for (int x = 0; x < EYE_SIZE; x++) {
      *out++ = stillPixel(x, y, letter);
    }
  }
}
