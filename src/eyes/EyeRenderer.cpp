// The arithmetic here runs for every pixel of every frame: optimized for speed, unlike the rest
#pragma GCC optimize("O3")

#include "EyeRenderer.h"

#include <esp_heap_caps.h>

#define HALF (DISPLAY_SIZE / 2)
#define Q 4                 // Lid edges and pupil widths are in 1/16 pixel
#define ONE (1 << Q)

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static inline int roundi(float v) { return (int)floorf(v + 0.5f); }

// a to b, weight 0..32
static inline uint32_t blend565(uint32_t a, uint32_t b, uint32_t w) {
  const uint32_t x = (a | (a << 16)) & 0x07E0F81F;
  const uint32_t y = (b | (b << 16)) & 0x07E0F81F;
  const uint32_t m = (uint32_t)((int32_t)((y - x) * w) >> 5) + x;
  const uint32_t masked = m & 0x07E0F81F;
  return (masked | (masked >> 16)) & 0xFFFF;
}

bool CEyeRenderer::begin(const CEyeSet &newSet) {
  if (!tables) tables = (tables_t*)heap_caps_malloc(sizeof(tables_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!tables) return false;
  set = &newSet;
  const int shadow = set->info().shadow;
  for (int i = 0; i < shadow; i++) {
    tables->shade[i] = (shadow - i) * 18 / shadow;
  }
  for (int y = 0; y < DISPLAY_SIZE; y++) {
    const float d = max(0.0f, fabsf(y + 0.5f - HALF) - 0.5f);   // The row's nearer edge to the center
    tables->hidden[y] = max(0, (int)(HALF - sqrtf(HALF * HALF - d * d)) - 1);   // A pixel to spare
  }

  findLashes(set->upper, tables->upper);
  findLashes(set->lower, tables->lower);

  // Opening is as far as anything goes: closing only moves the lids towards each other
  const eye_header_t &h = set->info();
  firstRow = DISPLAY_SIZE;
  endRow = 0;
  for (int x = 0; x < DISPLAY_SIZE; x++) {
    const int eu = set->upperOpen[x], el = set->lowerOpen[x], meet = set->closedLine[x], feather = h.feather * ONE;
    const int upperRow = ((eu + 8) >> Q) - h.upperRoot, lowerRow = ((el + 8) >> Q) - h.lowerRoot;
    const int upperMet = ((meet + 8) >> Q) - h.upperRoot, lowerMet = ((meet + 8) >> Q) - h.lowerRoot;
    firstRow = min(firstRow, min((eu - feather) >> Q, min(min(upperRow, upperMet), min(lowerRow, lowerMet))));
    endRow = max(endRow, max((el + feather + ONE - 1) >> Q,
      max(max(upperRow, upperMet) + h.upperH, max(lowerRow, lowerMet) + h.lowerH)));
  }
  firstRow = clampi(firstRow, 0, DISPLAY_SIZE);
  endRow = clampi(endRow, firstRow, DISPLAY_SIZE);

  pupilDrawn = -1;
  setPose(eye_pose_t());
  return true;
}

void CEyeRenderer::findLashes(const eye_layer_t &strip, lash_t &lash) {
  for (int x = 0; x < DISPLAY_SIZE; x++) {
    int from = 0, to = strip.h;
    while (from < to && !strip.alpha[from * DISPLAY_SIZE + x]) from++;
    while (to > from && !strip.alpha[(to - 1) * DISPLAY_SIZE + x]) to--;
    lash.from[x] = from;
    lash.to[x] = to;
  }
}

void CEyeRenderer::setPose(const eye_pose_t &pose) {
  const eye_header_t &h = set->info();
  const int gx = roundi(pose.x), gy = roundi(pose.y);
  gazeX = mirrored ? -gx : gx;
  gazeY = gy;
  highlightX = roundi(h.highlightX + gx * h.highlightFollow - h.highlightW / 2.0f);
  highlightY = roundi(h.highlightY + gy * h.highlightFollow - h.highlightH / 2.0f);

  const int closeU = roundi(clamp01(pose.upper) * 256), closeL = roundi(clamp01(pose.lower) * 256);
  const int feather = h.feather * ONE;
  const lash_t &upper = tables->upper, &lower = tables->lower;
  for (int x = 0; x < DISPLAY_SIZE; x++) {
    const int openU = set->upperOpen[x], openL = set->lowerOpen[x], meet = set->closedLine[x];
    const int eu = openU + (((meet - openU) * closeU) >> 8);
    const int el = openL + (((meet - openL) * closeL) >> 8);
    tables->upperEdge[x] = eu;
    tables->lowerEdge[x] = el;

    // Above and below what moves, eye, lids and lashes, there is only the open picture
    int first = eu >> Q, last = (el + ONE - 1) >> Q;
    int eyeFirst = ((eu + ONE - 1) >> Q) + h.shadow, eyeLast = el >> Q;
    if (eu > openU) first = min(first, ((openU - feather) >> Q) + 1);
    if (el < openL) last = max(last, (openL + feather - 1) >> Q);
    if (upper.from[x] < upper.to[x]) {
      const int row = ((eu + 8) >> Q) - h.upperRoot;
      first = min(first, row + upper.from[x]);
      last = max(last, row + upper.to[x]);
      eyeFirst = max(eyeFirst, row + upper.to[x]);
    }
    if (lower.from[x] < lower.to[x]) {
      const int row = ((el + 8) >> Q) - h.lowerRoot;
      first = min(first, row + lower.from[x]);
      last = max(last, row + lower.to[x]);
      eyeLast = min(eyeLast, row + lower.from[x]);
    }
    tables->top[x] = clampi(first, 0, DISPLAY_SIZE);
    tables->bottom[x] = clampi(last, 0, DISPLAY_SIZE);
    tables->eyeTop[x] = clampi(eyeFirst, 0, DISPLAY_SIZE);
    tables->eyeBottom[x] = clampi(eyeLast, 0, DISPLAY_SIZE);
  }

  const float pupil = clamp01(pose.pupil);
  if (pupil != pupilDrawn) {
    pupilDrawn = pupil;
    const float halfW = (h.pupilWidth[0] + (h.pupilWidth[1] - h.pupilWidth[0]) * pupil) / 2;
    const float halfH = (h.pupilHeight[0] + (h.pupilHeight[1] - h.pupilHeight[0]) * pupil) / 2;
    for (int v = 0; v < h.eyeballH; v++) {
      const float k = (v + 0.5f - h.eyeballH / 2.0f) / halfH;
      tables->pupil[v] = fabsf(k) < 1 ? roundi(halfW * powf(1 - k * k, h.pupilTaper) * ONE) : -ONE;
    }
  }
}

void IRAM_ATTR CEyeRenderer::drawRows(int y, int rows, uint16_t *out) const {
  const int16_t * const top = tables->top, * const bottom = tables->bottom;
  const int16_t * const eyeTop = tables->eyeTop, * const eyeBottom = tables->eyeBottom;
  uint16_t * const line = tables->line;

  for (const int end = y + rows; y < end; y++, out += DISPLAY_SIZE) {
    // The display is round: its corners don't show. As many at both ends, so mirroring makes no difference.
    const int from = tables->hidden[y], to = DISPLAY_SIZE - from;
    const uint16_t * const open = set->open + y * DISPLAY_SIZE;

    // In stretches of the same kind: the open picture, the eye, or anything else
    for (int x = from; x < to; ) {
      const int start = x;
      if (y < top[x] || y >= bottom[x]) {
        do {
          line[x] = open[x];
          x++;
        } while (x < to && (y < top[x] || y >= bottom[x]));
      } else if (y >= eyeTop[x] && y < eyeBottom[x]) {
        do x++; while (x < to && y >= eyeTop[x] && y < eyeBottom[x]);
        drawEyeball(start, x, y);
      } else {
        do x++; while (x < to && y >= top[x] && y < bottom[x] && !(y >= eyeTop[x] && y < eyeBottom[x]));
        drawMixed(start, x, y);
      }
    }

    if (brightness < 32) {
      for (int x = from; x < to; x++) {
        const uint32_t c = (line[x] | ((uint32_t)line[x] << 16)) & 0x07E0F81F;
        const uint32_t dimmed = ((c * brightness) >> 5) & 0x07E0F81F;
        line[x] = dimmed | (dimmed >> 16);
      }
    }

    std::fill_n(out, from, 0);
    std::fill_n(out + to, from, 0);
    if (mirrored) {
      uint16_t *pixel = out + to;
      for (int x = from; x < to; x++) *--pixel = DISPLAY_COLOR(line[x]);
    } else {
      for (int x = from; x < to; x++) out[x] = DISPLAY_COLOR(line[x]);
    }
  }
}

// The eyeball with the pupil on it, and the highlight
void IRAM_ATTR CEyeRenderer::drawEyeball(int x, int end, int y) const {
  const eye_header_t &h = set->info();
  const int start = x;
  uint16_t * const line = tables->line;
  {
    // The picture is the sphere rolled out, so a pixel near the rim looks further out in it
    const int qy = y < HALF ? HALF - 1 - y : y - HALF;
    const uint8_t * const bulgeRow = set->bulge + qy * HALF, * const bulgeColumn = set->bulge + qy;
    const uint16_t * const eyeball = set->eyeball;
    const int16_t * const pupil = tables->pupil;
    const int w = h.eyeballW, eyeballH = h.eyeballH, middle = w >> 1;
    const int offsetU = middle - HALF - gazeX, rowV = y + (eyeballH >> 1) - HALF - gazeY;
    const uint32_t pupilColor = h.pupilColor;
    const bool upperHalf = y < HALF;

    for (; x < end; x++) {
      const bool leftHalf = x < HALF;
      const int qx = leftHalf ? HALF - 1 - x : x - HALF;
      const int dx = bulgeRow[qx], dy = bulgeColumn[qx * HALF];
      uint32_t c = 0;
      if (dx < 255) {
        int u = (leftHalf ? x - dx : x + dx) + offsetU, v = upperHalf ? rowV - dy : rowV + dy;
        if ((unsigned)u >= (unsigned)w) u = clampi(u, 0, w - 1);
        if ((unsigned)v >= (unsigned)eyeballH) v = clampi(v, 0, eyeballH - 1);
        const int inPupil = pupil[v] - abs(((u - middle) << Q) + ONE / 2) + ONE / 2;
        if (inPupil >= ONE) {
          c = pupilColor;
        } else {
          c = eyeball[v * w + u];
          if (inPupil > 0) c = blend565(c, pupilColor, inPupil * 2);
        }
      }
      line[x] = c;
    }
  }

  const eye_layer_t &light = set->highlight;
  const int lightRow = y - highlightY;
  if (!glare || lightRow < 0 || lightRow >= light.h) return;
  const uint16_t *color = light.color + lightRow * light.w;
  const uint8_t *alpha = light.alpha + lightRow * light.w;
  for (int i = 0; i < light.w; i++) {   // It's placed on the display, so it isn't mirrored
    const int at = mirrored ? DISPLAY_SIZE - 1 - highlightX - i : highlightX + i;
    if (at >= start && at < end && alpha[i]) line[at] = blend565(line[at], color[i], (alpha[i] * glare) >> 8);
  }
}

// Lids, lashes and the lids' shadow, over the eye where it shows
void IRAM_ATTR CEyeRenderer::drawMixed(int x, int end, int y) const {
  const eye_header_t &h = set->info();
  uint16_t * const line = tables->line;
  const int16_t * const upperEdge = tables->upperEdge, * const lowerEdge = tables->lowerEdge;
  const int shadow = h.shadow, feather = h.feather * ONE;
  const int y16 = y << Q;

  // The eye first, wherever some of it shows
  const int start = x;
  int shown = end;
  for (; x <= end; x++) {
    const bool shows = x < end && clampi(upperEdge[x] - y16, 0, ONE) + clampi(y16 + ONE - lowerEdge[x], 0, ONE) < ONE;
    if (shows && shown == end) {
      shown = x;
    } else if (!shows && shown < end) {
      drawEyeball(shown, x, y);
      shown = end;
    }
  }

  // A lid's pixel. beyond: how far it is past the lid's open edge, away from the eye (1/16 pixel, negative =
  // over the eye). slid: how far the edge has moved from there. shift: rows to the same spot in the closed
  // picture.
  const uint16_t * const open = set->open + y * DISPLAY_SIZE, * const closed = set->closed;
  auto lidPixel = [=](int x, int beyond, int slid, int shift) __attribute__((always_inline)) -> uint32_t {
    if (slid <= 0 || beyond >= feather) return open[x];
    const uint32_t moved = closed[clampi(y + shift, 0, DISPLAY_SIZE - 1) * DISPLAY_SIZE + x];
    if (beyond <= 0) return moved;
    const int w = 32 - beyond * 32 / feather;
    return blend565(open[x], moved, w * min(slid, feather) / feather);
  };

  const int16_t * const upperOpen = set->upperOpen, * const lowerOpen = set->lowerOpen, * const closedLine = set->closedLine;
  const uint8_t * const shade = tables->shade;
  for (x = start; x < end; x++) {
    const int eu = upperEdge[x], el = lowerEdge[x];
    const int coverU = clampi(eu - y16, 0, ONE), coverL = clampi(y16 + ONE - el, 0, ONE);
    const bool eyeShows = coverU + coverL < ONE;
    uint32_t c = 0;
    if (eyeShows) {
      c = line[x];
      const int below = max(0, (y16 - eu) >> Q);   // Never less than a shadow of 0, which has no shade
      if (below < shadow) c = blend565(c, 0, shade[below]);
    }
    // Past the open edge is the open picture; what has slid over the eye comes from the closed one. Where the
    // lids meet inside a pixel, nothing of the eye may show between them.
    if (coverU) {
      const uint32_t skin = lidPixel(x, upperOpen[x] - y16, eu - upperOpen[x], (closedLine[x] - eu + 8) >> Q);
      c = eyeShows ? blend565(c, skin, coverU * 2) : skin;
    }
    if (coverL) {
      c = blend565(c, lidPixel(x, y16 + ONE - lowerOpen[x], lowerOpen[x] - el, (closedLine[x] - el + 8) >> Q), coverL * 2);
    }
    line[x] = c;
  }

  // Lashes: straight strips, bent along the edges
  auto lashes = [=](const eye_layer_t &strip, const lash_t &lash, const int16_t *edge, int root) __attribute__((always_inline)) {
    const uint8_t * const alpha = strip.alpha;
    const uint16_t * const color = strip.color;
    for (int x = start; x < end; x++) {
      const int row = y - ((edge[x] + 8) >> Q) + root;
      if (row < lash.from[x] || row >= lash.to[x]) continue;
      const int i = row * DISPLAY_SIZE + x;
      if (const uint32_t a = alpha[i]) line[x] = blend565(line[x], color[i], a);
    }
  };
  if (set->lower.h) lashes(set->lower, tables->lower, lowerEdge, h.lowerRoot);
  if (set->upper.h) lashes(set->upper, tables->upper, upperEdge, h.upperRoot);
}
