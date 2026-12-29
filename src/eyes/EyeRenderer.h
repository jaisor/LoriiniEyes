#pragma once

#include "EyeSet.h"

// Where an eye looks and how far it's open. Gaze is as the viewer sees it, in pixels: +x right, +y down.
struct eye_pose_t {
  float x = 0, y = 0;
  float upper = 0, lower = 0;   // How far each lid is closed, 0-1
  float pupil = 0.35f;          // 0 smallest, 1 largest

  bool operator==(const eye_pose_t &p) const {
    return x == p.x && y == p.y && upper == p.upper && lower == p.lower && pupil == p.pupil;
  }
};

// Draws one eye, a few rows at a time: tools/eye-preview/eye.js in C++, which explains the layers. The two
// draw the same picture (pupil edges can differ by a shade), so change them together.
class CEyeRenderer {

public:
  // mirrored: the eye on the viewer's right, which is the device's left
  explicit CEyeRenderer(bool mirrored) : mirrored(mirrored) {}

  // The set has to stay loaded while it's drawn
  bool begin(const CEyeSet &set);
  void setPose(const eye_pose_t &pose);
  // How strong the highlight is, 0 (none) to 100 (as in the art)
  void setGlare(uint8_t percent) { glare = min<int>(percent, 100) * 256 / 100; }
  // Of the whole picture, in percent. The displays have no backlight control.
  void setBrightness(uint8_t percent) { brightness = max(1, min<int>(percent, 100) * 32 / 100); }
  // Full rows from y, in the display's byte order, black where a round display has no pixels. Same pose for a
  // whole picture.
  void drawRows(int y, int rows, uint16_t *out) const;
  // The rows that differ between poses. The others are the open picture, whatever the pose.
  int getFirstRow() const { return firstRow; }
  int getEndRow() const { return endRow; }

private:
  const bool mirrored;
  const CEyeSet *set = nullptr;

  // Read for every pixel, so in internal RAM: a large object may be put into the slower PSRAM
  struct lash_t {
    uint8_t from[DISPLAY_SIZE], to[DISPLAY_SIZE];   // Rows of the strip that have any lash, per column
  };
  struct tables_t {
    // This pose, per column of the art
    int16_t upperEdge[DISPLAY_SIZE], lowerEdge[DISPLAY_SIZE];   // Lid edges, in 1/16 pixel
    int16_t top[DISPLAY_SIZE], bottom[DISPLAY_SIZE];            // Rows outside these are just the open picture,
    int16_t eyeTop[DISPLAY_SIZE], eyeBottom[DISPLAY_SIZE];      // and within these just the eye: no lid, lash or shadow
    int16_t pupil[EYEBALL_MAX];         // Half the pupil's width per row of the eyeball, in 1/16 pixel
    // The set's
    lash_t upper, lower;
    uint8_t shade[DISPLAY_SIZE];        // The upper lid's shadow by distance from it
    uint8_t hidden[DISPLAY_SIZE];       // Pixels of each row that a round display doesn't show, at either end
    uint16_t line[DISPLAY_SIZE];        // The row being drawn, as in the art
  };
  tables_t *tables = nullptr;
  int firstRow = 0, endRow = DISPLAY_SIZE;
  int gazeX = 0, gazeY = 0;             // Gaze on the art
  int highlightX = 0, highlightY = 0;
  int glare = 256;                      // The highlight's strength, of 256
  int brightness = 32;                  // Of 32, the steps blending has
  float pupilDrawn = -1;                // The pupil the table is for

  // Parts of a row, columns from x to end. Functions of their own, as the compiler runs out of registers for
  // everything in one loop, which takes twice as long.
  void drawEyeball(int x, int end, int y) const;
  void drawMixed(int x, int end, int y) const;
  static void findLashes(const eye_layer_t &strip, lash_t &lash);
};
