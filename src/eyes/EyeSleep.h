#pragma once

#include <Arduino.h>

// Settings
struct sleep_habits_t {
  bool enabled = false;
  uint16_t minutes = 10;       // Awake for this long before falling asleep
  uint8_t quiet = 60;          // How quiet it has to be, in percent. 0: sounds don't matter.
  bool wakeBySound = true;
  uint8_t wakeDb = 75;         // From this level on

  // A sound this loud starts that time over, and stops it falling asleep: from 90 dB down to 40
  bool isTooLoud(float db) const { return quiet && db >= 90 - quiet / 2.0f; }
};

enum class SleepStage : uint8_t { AWAKE, DROWSY, ASLEEP, WAKING };

// Falling asleep and waking up: what the lids do, and how far the eyes have rolled up under them. The lids get
// heavy, are pulled up again a little less each time, nod off once, and shut. The preview's is
// tools/eye-preview/sleep.js, with the same tables: change them together. Used by one task only.
class CEyeSleep {

public:
  void begin(uint32_t now) { last = awakeSince = now; }
  // steered: the eyes look where they were asked to, which keeps them awake
  void update(const sleep_habits_t &habits, bool steered, uint32_t now);
  void hear(float db, const sleep_habits_t &habits, uint32_t now);   // A sound that stands out from the noise
  void fallAsleep(bool asked, uint32_t now);    // asked: told to, whatever the settings and sounds
  void wake(bool startled, uint32_t now);       // When awake, the time until it falls asleep starts over

  SleepStage getStage() const { return stage; }
  bool isSleeping() const { return stage == SleepStage::DROWSY || stage == SleepStage::ASLEEP; }
  float getLid() const { return lid; }                 // 0 open to 1 shut
  float getRoll() const { return roll; }               // How far the eyes have rolled up, 0 to 1
  float getDrowsiness() const { return drowsiness; }   // 0 awake to 1 asleep

private:
  // Where the lids go (percent shut), how long that takes and how long they stay
  struct step_t { uint8_t lid; uint16_t ms, stayMs; };
  static const step_t FALLING_STEPS[], STARTLED_STEPS[], GENTLE_STEPS[];

  SleepStage stage = SleepStage::AWAKE;
  float lid = 0, roll = 0, drowsiness = 0;
  bool asked = false;
  uint32_t awakeSince = 0, last = 0;

  const step_t *steps = nullptr;
  uint8_t count = 0, step = 0;
  float from = 0;
  uint32_t start = 0, ms = 1, stayMs = 0;

  void beginSteps(const step_t *steps, uint8_t count, uint32_t now);
  void go(uint8_t step, uint32_t now);
  void play(uint32_t now);
};
