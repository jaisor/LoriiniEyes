#pragma once

#include <Arduino.h>

#define SOUND_RATE 48000
#define SOUND_BLOCK 480             // Samples a time: 10 ms
#define SOUND_WINDOW 3              // Blocks the direction is found from
#define SOUND_SPACING_MAX 300       // mm
#define SOUND_LAG_MAX (SOUND_SPACING_MAX * SOUND_RATE / 343000 + 2)   // Samples between the microphones

#define SOUND_THRESHOLD_DB 60.0f    // Quieter is never reacted to
#define SOUND_ABOVE_FLOOR_DB 10.0f  // Over the steady noise there is
#define SOUND_LOUD_DB 88.0f
#define SOUND_LOUD_ABOVE_DB 20.0f

// A sound that stands out from the noise
struct sound_t {
  bool located;      // side is known
  float side;        // Where it came from: -1 the device's right, 0 ahead or behind, 1 its left
  float level;       // dB
  bool loud;
};

// Finds sounds in what two microphones hear, and which side they come from, by when each microphone hears it.
// Levels are about dB SPL: the INMP441 is at full scale at 120 dB, and the microphones' sensitivity settings
// adjust that. Knows nothing of the hardware.
class CSoundAnalysis {

public:
  // Samples from -1 to 1. gain: 1 as it is. usable: that microphone gives a signal. true when there was a sound.
  bool process(const float *left, const float *right, const float gain[2], const bool usable[2], float spacingMm,
    sound_t &sound);

  float getLevel(uint8_t channel) const { return shown[channel]; }   // Left 0, right 1. Falls slowly.
  float getAverage(uint8_t channel) const { return average[channel]; }   // Over a second or so
  float getFloor(uint8_t channel) const { return floors[channel]; }  // The steady noise
  // Of the last block, when that stands out from the noise, and 0 when not. Also in the pause after a sound, and
  // when it's too quiet to react to.
  float getStandingOut() const { return standingOut; }

private:
  struct filter_t { float x1 = 0, x2 = 0, y1 = 0, y2 = 0, last = 0; };
  filter_t filters[2];
  float heard[2][SOUND_WINDOW * SOUND_BLOCK] = {};   // The last blocks, for the direction
  float shown[2] = {}, average[2] = {}, floors[2] = { 40, 40 };
  float standingOut = 0;
  uint32_t blocks = 0;
  uint32_t quietUntil = 0, loudQuietUntil = 0;       // In blocks: reactions need a pause between them
  uint8_t pending = 0;                               // Blocks until a sound is complete enough to locate
  float pendingLevel = 0;
  bool pendingLoud = false;

  float filter(uint8_t channel, const float *in, float gain, float *out);   // Level in dB
  void locate(float spacingMm, sound_t &sound) const;
};
