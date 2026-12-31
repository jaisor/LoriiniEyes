#include "Pictures.h"

#include <algorithm>
#include "Gc9a01.h"

// The Jaisor logo (https://jaisor.net), as the outlines in its SVG file, in hundredths of its units. In two
// parts, one for each display: in one piece, the gap between the eyes would go through the J.
#define END {-1, -1}   // Of an outline; the next one starts

static const int16_t EMBLEM[][2] = {
  {8888, 3035}, {7136, 0}, {3631, 0}, {1879, 3035}, {3631, 6070}, {7136, 6070}, END,
  {7837, 3035}, {6610, 911}, {4157, 911}, {2930, 3035}, {4157, 5160}, {6610, 5160}, END,
  {3982, 607}, {6786, 607}, {7048, 152}, {3719, 152}, END,
  {3982, 5463}, {6786, 5463}, {7048, 5918}, {3719, 5918}, END,
  {2059, 1196}, {1576, 359}, {0, 3089}, {1546, 5767}, {2060, 4876}, {997, 3035}, END,
  {10762, 3089}, {9185, 359}, {8702, 1196}, {9764, 3035}, {8702, 4876}, {9216, 5767}, END,
  {6786, 1633}, {6786, 1984}, {6435, 2334}, {6435, 3736}, {6786, 4086}, {6786, 4437}, {6435, 4437}, {6085, 4086},
    {4683, 4086}, {4332, 4437}, {3982, 4437}, {3982, 3035}, {4683, 3035}, {4683, 3736}, {6085, 3736}, {6085, 2334},
    {5384, 2334}, {5384, 1633}, END,
  {6523, 3648}, {6786, 3911}, {6786, 2159}, {6523, 2422}, END,
  {4726, 4174}, {4463, 4437}, {6260, 4437}, {5997, 4174}, END,
};

static const int16_t NAME[][2] = {
  {11380, 3149}, {12069, 3149}, {12069, 3752}, {13364, 3752}, {13364, 2483}, {12746, 2483}, {12746, 1794},
    {14049, 1794}, {14049, 4437}, {11380, 4437}, END,
  {16400, 3480}, {15105, 3480}, {15105, 4437}, {14416, 4437}, {14416, 3149}, {15771, 1794}, {17085, 1794},
    {17085, 4437}, {16400, 4437}, END,
  {16054, 2483}, {15745, 2792}, {16400, 2792}, {16400, 2483}, END,
  {17452, 1794}, {18140, 1794}, {18140, 4437}, {17452, 4437}, END,
  {18508, 3752}, {20496, 3752}, {20496, 3469}, {19219, 3469}, {18508, 2784}, {18508, 1794}, {20856, 1794},
    {20856, 2483}, {19196, 2483}, {19196, 2784}, {20473, 2784}, {21184, 3469}, {21184, 4437}, {18508, 4437}, END,
  {21552, 1794}, {24224, 1794}, {24224, 4437}, {21552, 4437}, END,
  {22240, 2483}, {22240, 3752}, {23535, 3752}, {23535, 2483}, END,
  {25669, 3480}, {25279, 3480}, {25279, 4437}, {24591, 4437}, {24591, 1794}, {27267, 1794}, {27267, 2784},
    {26600, 3428}, {26921, 3752}, {27266, 3752}, {27266, 4437}, {26615, 4437}, END,
  {25279, 2490}, {25279, 2792}, {26578, 2792}, {26578, 2490}, END,
};

#undef END

#define LOGO_MIDDLE 3035   // Of its height, on the displays' middle, so the two parts stay in line
#define LOGO_COLOR_R 245
#define LOGO_COLOR_G 158
#define LOGO_COLOR_B 11

#define PIXELS_PER_UNIT 0.012f   // The name is 191 pixels wide: the lens leaves a circle of about 212 to see
#define LINES_PER_ROW 4          // Looked at in each row of pixels, for smooth edges
#define CROSSINGS_MAX 32

void PICTURE_drawLogo(Arduino_GFX &gfx, bool emblem) {
  const int16_t (*points)[2] = emblem ? EMBLEM : NAME;
  const size_t count = emblem ? std::size(EMBLEM) : std::size(NAME);
  int16_t from = INT16_MAX, to = 0;
  for (size_t i = 0; i < count; i++) {
    if (points[i][0] < 0) continue;
    from = std::min(from, points[i][0]);
    to = std::max(to, points[i][0]);
  }
  const float middle = (from + to) / 2.0f;

  gfx.fillScreen(0);
  for (int16_t row = 0; row < DISPLAY_SIZE; row++) {
    float covered[DISPLAY_SIZE] = {};   // How much of each pixel, 0 to LINES_PER_ROW
    for (uint8_t line = 0; line < LINES_PER_ROW; line++) {
      const float y = (row + (line + 0.5f) / LINES_PER_ROW - DISPLAY_SIZE / 2) / PIXELS_PER_UNIT + LOGO_MIDDLE;
      float crossings[CROSSINGS_MAX];
      size_t n = 0;
      for (size_t i = 0, first = 0; i < count; i++) {
        if (points[i][0] < 0) {
          first = i + 1;
          continue;
        }
        const int16_t *a = points[i], *b = points[points[i + 1][0] < 0 ? first : i + 1];
        if ((a[1] <= y) == (b[1] <= y) || n == CROSSINGS_MAX) continue;
        const float x = a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
        crossings[n++] = (x - middle) * PIXELS_PER_UNIT + DISPLAY_SIZE / 2;
      }
      std::sort(crossings, crossings + n);
      // In and out by turns
      for (size_t i = 0; i + 1 < n; i += 2) {
        for (int16_t x = crossings[i]; x < crossings[i + 1]; x++) {
          covered[x] += std::min(crossings[i + 1], x + 1.0f) - std::max(crossings[i], (float)x);
        }
      }
    }
    for (int16_t x = 0; x < DISPLAY_SIZE; x++) {
      if (!covered[x]) continue;
      const float part = covered[x] / LINES_PER_ROW;
      gfx.drawPixel(x, row, gfx.color565(LOGO_COLOR_R * part, LOGO_COLOR_G * part, LOGO_COLOR_B * part));
    }
  }
}
