#include "EyeSleep.h"

#include <esp_random.h>

#define GAP_MS 1000   // Without an update: something else was showing

const CEyeSleep::step_t CEyeSleep::FALLING_STEPS[] = {
  { 30, 7000, 500 }, { 8, 500, 1500 },      // Heavy, and pulled up again, each time a little less
  { 42, 6500, 800 }, { 14, 450, 1200 },
  { 56, 6500, 700 }, { 20, 400, 1000 },
  { 74, 6000, 900 }, { 26, 350, 700 },
  { 100, 5000, 1400 }, { 32, 260, 1100 },   // Nods off, and catches itself
  { 88, 4500, 1300 }, { 52, 700, 500 },
  { 100, 6500, 0 },                         // Shut for good
};
const CEyeSleep::step_t CEyeSleep::STARTLED_STEPS[] = {
  { 0, 180, 600 }, { 100, 90, 50 }, { 6, 150, 260 }, { 100, 90, 40 }, { 0, 180, 0 },
};
const CEyeSleep::step_t CEyeSleep::GENTLE_STEPS[] = {
  { 50, 1100, 600 }, { 100, 600, 300 }, { 30, 900, 800 }, { 100, 400, 130 }, { 10, 600, 700 }, { 100, 160, 60 },
  { 0, 350, 0 },
};
#define COUNT(steps) (sizeof(steps) / sizeof(steps[0]))

static float ease(float t) { return t * t * (3 - 2 * t); }

void CEyeSleep::update(const sleep_habits_t &habits, bool steered, uint32_t now) {
  const bool gap = now - last > GAP_MS;
  last = now;
  if (stage == SleepStage::AWAKE) {
    if (!habits.enabled || steered || gap) {
      awakeSince = now;
    } else if (now - awakeSince >= habits.minutes * 60000UL) {
      fallAsleep(false, now);
    }
  } else if (isSleeping() && !asked && !habits.enabled) {
    wake(false, now);
  }
  if (stage == SleepStage::DROWSY || stage == SleepStage::WAKING) play(now);
}

void CEyeSleep::hear(float db, const sleep_habits_t &habits, uint32_t now) {
  if (!isSleeping()) {
    if (habits.isTooLoud(db)) awakeSince = now;
  } else if ((habits.wakeBySound && db >= habits.wakeDb)
    || (stage == SleepStage::DROWSY && habits.isTooLoud(db) && !asked)) {
    wake(true, now);
  }
}

void CEyeSleep::fallAsleep(bool asked, uint32_t now) {
  this->asked = asked;
  if (isSleeping()) return;
  stage = SleepStage::DROWSY;
  beginSteps(FALLING_STEPS, COUNT(FALLING_STEPS), now);
}

void CEyeSleep::wake(bool startled, uint32_t now) {
  awakeSince = now;
  if (!isSleeping()) return;
  stage = SleepStage::WAKING;
  drowsiness = 0;
  if (startled) {
    beginSteps(STARTLED_STEPS, COUNT(STARTLED_STEPS), now);
  } else {
    beginSteps(GENTLE_STEPS, COUNT(GENTLE_STEPS), now);
  }
}

void CEyeSleep::beginSteps(const step_t *steps, uint8_t count, uint32_t now) {
  this->steps = steps;
  this->count = count;
  go(0, now);
}

void CEyeSleep::go(uint8_t step, uint32_t now) {
  // Never twice the same
  const float pace = stage == SleepStage::DROWSY ? 0.8f + 0.45f * ((esp_random() >> 8) / 16777216.0f) : 1;
  this->step = step;
  from = lid;
  start = now;
  ms = steps[step].ms * pace;
  stayMs = steps[step].stayMs * pace;
}

void CEyeSleep::play(uint32_t now) {
  const bool falling = stage == SleepStage::DROWSY;
  if (now - start >= ms + stayMs) {
    lid = steps[step].lid / 100.0f;
    if (step + 1 < count) {
      go(step + 1, now);
    } else {
      stage = falling ? SleepStage::ASLEEP : SleepStage::AWAKE;
      awakeSince = now;
      drowsiness = roll = falling ? 1 : 0;
      return;
    }
  }
  const float t = min(1.0f, (now - start) / (float)ms);
  lid = from + (steps[step].lid / 100.0f - from) * ease(t);
  if (falling) drowsiness = (step + t) / count;
  // Not up again in the blinks of waking up
  const float rolled = ease(constrain((lid - 0.2f) / 0.6f, 0.0f, 1.0f));
  roll = falling ? rolled : min(roll, rolled);
}
