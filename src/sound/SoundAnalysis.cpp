#pragma GCC optimize("O3")

#include "SoundAnalysis.h"

#define FULL_SCALE_DB 120.0f
#define SETTLE_BLOCKS 100          // The microphones start with a thump
#define FLOOR_RISE_DB 0.05f        // Per block: 5 dB a second, so steady noise is soon ignored
#define FLOOR_FALL 0.1f            // Of the difference, per block: a pause between words is enough
#define SHOWN_FALL_DB 0.4f         // Per block
#define PAUSE_BLOCKS 120           // Between reactions
#define LOUD_PAUSE_BLOCKS 150
#define SURE 0.45f                 // Correlation from which the arrival times count
#define LOUDER_DB 4.0f             // Difference that tells the side when they don't

// High pass at 250 Hz (Butterworth, 48 kHz): no rumble, no offset
#define B0 0.977125f
#define B1 -1.954250f
#define A1 -1.953727f
#define A2 0.954773f

float CSoundAnalysis::filter(uint8_t channel, const float *in, float gain, float *out) {
  filter_t f = filters[channel];
  float energy = 0;
  for (int i = 0; i < SOUND_BLOCK; i++) {
    const float x = in[i] * gain;
    const float y = B0 * (x + f.x2) + B1 * f.x1 - A1 * f.y1 - A2 * f.y2;
    f.x2 = f.x1;
    f.x1 = x;
    f.y2 = f.y1;
    f.y1 = y;
    energy += y * y;
    out[i] = y - 0.9f * f.last;   // More weight to high tones, whose arrival is clearer
    f.last = y;
  }
  filters[channel] = f;
  return max(0.0f, FULL_SCALE_DB + 10 * log10f(energy / SOUND_BLOCK + 1e-13f));
}

bool CSoundAnalysis::process(const float *left, const float *right, const float gain[2], const bool usable[2],
    float spacingMm, sound_t &sound) {
  const float * const in[2] = { left, right };
  float level[2];
  for (uint8_t c = 0; c < 2; c++) {
    memmove(heard[c], heard[c] + SOUND_BLOCK, (SOUND_WINDOW - 1) * SOUND_BLOCK * sizeof(float));
    level[c] = filter(c, in[c], gain[c], heard[c] + (SOUND_WINDOW - 1) * SOUND_BLOCK);
  }
  if (++blocks <= SETTLE_BLOCKS) return false;

  float above = 0, loudest = 0;
  for (uint8_t c = 0; c < 2; c++) {
    shown[c] = max(level[c], shown[c] - SHOWN_FALL_DB);
    average[c] += (level[c] - average[c]) * 0.01f;
    if (usable[c]) {
      above = max(above, level[c] - floors[c]);
      loudest = max(loudest, level[c]);
    }
    floors[c] += level[c] < floors[c] ? (level[c] - floors[c]) * FLOOR_FALL : FLOOR_RISE_DB;
  }

  standingOut = above >= SOUND_ABOVE_FLOOR_DB ? loudest : 0;
  const bool standsOut = standingOut >= SOUND_THRESHOLD_DB;

  if (pending) {
    pendingLevel = max(pendingLevel, loudest);
    pendingLoud = pendingLoud || (loudest >= SOUND_LOUD_DB && above >= SOUND_LOUD_ABOVE_DB);
    if (--pending) return false;
    sound = { false, 0, pendingLevel, pendingLoud };
    if (usable[0] && usable[1]) locate(spacingMm, sound);
    quietUntil = blocks + PAUSE_BLOCKS;
    if (pendingLoud) loudQuietUntil = blocks + LOUD_PAUSE_BLOCKS;
    return true;
  }

  const bool loud = loudest >= SOUND_LOUD_DB && above >= SOUND_LOUD_ABOVE_DB && blocks >= loudQuietUntil;
  if (loud || (standsOut && blocks >= quietUntil)) {
    pending = 1;   // The window is then the block before, this one and the next
    pendingLevel = loudest;
    pendingLoud = loud;
  }
  return false;
}

// The shift at which both microphones heard the same. The microphone on the sound's side hears it first.
void CSoundAnalysis::locate(float spacingMm, sound_t &sound) const {
  const float farthest = spacingMm * SOUND_RATE / 343000;   // Straight from the side
  const int lags = min((int)ceilf(farthest) + 1, SOUND_LAG_MAX), n = SOUND_WINDOW * SOUND_BLOCK;
  float energy[2] = {};
  for (uint8_t c = 0; c < 2; c++) {
    for (int i = lags; i < n - lags; i++) energy[c] += heard[c][i] * heard[c][i];
  }
  const float scale = sqrtf(energy[0] * energy[1]);
  if (scale <= 0) return;

  float match[2 * SOUND_LAG_MAX + 1];
  int best = 0;
  for (int k = 0; k <= 2 * lags; k++) {
    const float *left = heard[0], *right = heard[1] + k - lags;
    float sum = 0;
    for (int i = lags; i < n - lags; i++) sum += left[i] * right[i];
    match[k] = sum / scale;
    if (match[k] > match[best]) best = k;
  }

  const float louder = 10 * log10f(energy[0] / energy[1]);
  if (match[best] >= SURE) {
    float lag = best - lags;
    if (best > 0 && best < 2 * lags) {   // Between samples: the top of a parabola through the three
      const float a = match[best - 1], b = match[best], c = match[best + 1];
      if (a - 2 * b + c < 0) lag += 0.5f * (a - c) / (a - 2 * b + c);
    }
    sound.located = true;
    sound.side = constrain(lag / farthest, -1.0f, 1.0f);
  } else if (fabsf(louder) >= LOUDER_DB) {
    sound.located = true;
    sound.side = louder > 0 ? 0.6f : -0.6f;
  }
}
