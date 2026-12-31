#include "EyeMotion.h"

#include <esp_random.h>

#define SMALL_MOVE_CHANCE 0.35f   // A small shift rather than a jump to somewhere else
#define SMALL_MOVE 3.0f           // Pixels
#define NEAR_CHANCE 0.3f          // Of a jump to something close by
#define NEAR_PIXELS 5.0f          // How far each eye turns towards the nose for something right in front
#define SLOW_BLINK_CHANCE 0.12f
#define WINK_CHANCE 0.06f
#define PUPIL_EASE_MS 800.0f      // Time constant
#define PUPIL_STARTLE_MS 150.0f
#define PUPIL_STEPS 256
#define PUPIL_ASLEEP 0.15f
#define SLOWER_DROWSY 2.0f        // How much longer looking around takes just before sleep: this many times more
#define BLINK_SLOWER_DROWSY 3.0f
#define WAKE_OPEN_MS 180           // A blink that is in the way when they are woken

static float random01() { return (esp_random() >> 8) / 16777216.0f; }
static float randomIn(float lo, float hi) { return lo + random01() * (hi - lo); }
static float ease(float t) { return t * t * (3 - 2 * t); }
static float together(float a, float b) { return a + (1 - a) * b; }   // Two things that close a lid
static float limit(float v, float lo, float hi) { return v > lo ? (v < hi ? v : hi) : lo; }   // lo for NaN

static bool isDue(uint32_t now, uint32_t when) { return (int32_t)(now - when) >= 0; }   // Also as millis() wraps

void CEyeMotion::begin(uint32_t now) {
  last = moveStart = now;
  nextMove = now + 800;
  nextBlink = now + 2500;
  for (blink_t &b : blinks) b.start = now;
  sleep.begin(now);
}

void CEyeMotion::setLimits(const eye_header_t &info) {
  gazeX = info.gazeX;
  gazeY = info.gazeY;
  lidsFollow = info.lidsFollow;
}

void CEyeMotion::hear(float db, const eye_habits_t &habits, uint32_t now) {
  const bool slept = sleep.isSleeping();
  sleep.hear(db, habits.sleep, now);
  if (slept && !sleep.isSleeping()) wakeWide(now);
}

// Woken, not by itself: with wide pupils, and nothing else to do for a moment
void CEyeMotion::wakeWide(uint32_t now) {
  pupilTarget = 0.9f;
  nextMove = now + 1200;
  for (blink_t &b : blinks) {
    const float closed = b.amount(now);
    if (closed <= 0) continue;
    const float t = 0.5f + sinf(asinf(limit(1 - 2 * closed, -1, 1)) / 3);   // Where 1 - ease(t) is that
    b = { now - (uint32_t)(t * WAKE_OPEN_MS), 0, 0, WAKE_OPEN_MS };
  }
}

void CEyeMotion::request(const eye_request_t &r, uint32_t now) {
  if (r.sound) {
    if (sleep.isSleeping()) return;
  } else if (r.action != EyeAction::SLEEP && r.action != EyeAction::WAKE) {
    if (sleep.isSleeping()) wakeWide(now);
    sleep.wake(true, now);
  }
  switch (r.action) {
    case EyeAction::LOOK:
      hold = Hold::ASKED;
      holdOpenEnded = !r.ms;
      holdUntil = now + r.ms;
      moveTo(r.x, r.y, r.near, now);
      break;
    case EyeAction::GLANCE:
    case EyeAction::STARTLE:
      if (hold != Hold::ASKED) {
        hold = Hold::REACTION;
        holdOpenEnded = false;
        holdUntil = now + r.ms;
        moveTo(r.x, r.y, r.near, now);
        pupilTarget = r.action == EyeAction::STARTLE ? 1 : 0.6f;
      }
      if (r.action == EyeAction::STARTLE) blink(true, true, 60, 30, 110, now);
      break;
    case EyeAction::IDLE:
      hold = Hold::NONE;
      nextMove = now;
      break;
    case EyeAction::BLINK:
      normalBlink(r.slow, now);
      break;
    case EyeAction::WINK_LEFT:
    case EyeAction::WINK_RIGHT:
      wink(r.action == EyeAction::WINK_LEFT, now);
      break;
    case EyeAction::SLEEP:
      hold = Hold::NONE;
      sleep.fallAsleep(true, now);
      break;
    case EyeAction::WAKE:
      sleep.wake(false, now);
      break;
  }
}

void CEyeMotion::update(const eye_habits_t &habits, uint32_t now) {
  if (hold != Hold::NONE && !holdOpenEnded && isDue(now, holdUntil)) {
    hold = Hold::NONE;
    nextMove = now;
  }
  sleep.update(habits.sleep, hold == Hold::ASKED, now);
  const SleepStage stage = sleep.getStage();
  const float drowsiness = sleep.getDrowsiness();
  if (stage == SleepStage::ASLEEP) nextMove = nextBlink = now + 1500;   // Nothing until some time after waking up

  // Pauses three times as long at 0, a third at 100
  if (hold == Hold::NONE && isDue(now, nextMove)) {
    lookAround(powf(3, (50 - habits.liveliness) / 50.0f) * (1 + SLOWER_DROWSY * drowsiness), now);
  }
  if (isDue(now, nextBlink) && stage != SleepStage::WAKING) {   // Waking up has blinks of its own
    if (habits.winks && stage == SleepStage::AWAKE && random01() < WINK_CHANCE) {
      wink(random01() < 0.5f, now);
    } else {
      normalBlink(stage == SleepStage::AWAKE && random01() < SLOW_BLINK_CHANCE, now);   // Drowsy ones are slow anyway
    }
    nextBlink = now + (uint32_t)(habits.blinkSec * randomIn(500, 1500));
  }

  const float t = ease(min(1.0f, (now - moveStart) / (float)moveMs));
  at.x = from.x + (to.x - from.x) * t;
  at.y = from.y + (to.y - from.y) * t;
  at.near = from.near + (to.near - from.near) * t;

  const float easeMs = pupilTarget >= 1 ? PUPIL_STARTLE_MS : PUPIL_EASE_MS;
  const float pupilNow = pupilTarget + (PUPIL_ASLEEP - pupilTarget) * drowsiness;
  pupil += (pupilNow - pupil) * (1 - expf(-(float)(now - last) / easeMs));
  last = now;

  // The eyes roll up as the lids get heavy
  const float lid = sleep.getLid(), roll = sleep.getRoll();
  const float x = at.x * (1 - 0.7f * roll), y = at.y + (-1 - at.y) * roll, near = at.near * (1 - roll);

  for (uint8_t i = 0; i < 2; i++) {
    eye_pose_t &pose = poses[i];
    // The left eye is on the viewer's right, so its nose side is to the viewer's left
    const float inward = near * NEAR_PIXELS * (i == 0 ? -1 : 1);
    pose.x = roundf(limit(x * gazeX + inward, -gazeX, gazeX));
    pose.y = roundf(y * gazeY);
    pose.pupil = roundf(pupil * PUPIL_STEPS) / PUPIL_STEPS;
    const float closing = blinks[i].amount(now);
    const float rest = max(0.0f, y) * lidsFollow;   // Looking down lowers the upper lid
    pose.upper = roundf(together(together(rest, lid), closing) * 256) / 256;
    pose.lower = roundf(together(lid * lid, closing) * 256) / 256;   // Hardly before the lids meet
  }
}

void CEyeMotion::moveTo(float x, float y, float near, uint32_t now) {
  from = at;   // Where it is, also if the last move didn't finish
  to.x = limit(x, -1, 1);
  to.y = limit(y, -1, 1);
  to.near = limit(near, 0, 1);
  moveStart = now;
  moveMs = (50 + 2.5f * hypotf((to.x - from.x) * gazeX, (to.y - from.y) * gazeY))
    * (1 + SLOWER_DROWSY * sleep.getDrowsiness());
}

void CEyeMotion::lookAround(float pause, uint32_t now) {
  const bool small = random01() < SMALL_MOVE_CHANCE;
  if (small) {
    moveTo(to.x + randomIn(-SMALL_MOVE, SMALL_MOVE) / max(gazeX, 1.0f),
      to.y + randomIn(-SMALL_MOVE, SMALL_MOVE) / max(gazeY, 1.0f), to.near, now);
  } else {
    const float angle = randomIn(0, TWO_PI), r = sqrtf(random01());   // Evenly over the ellipse
    moveTo(r * cosf(angle), r * sinf(angle), random01() < NEAR_CHANCE ? randomIn(0.3f, 1) : 0, now);
    pupilTarget = randomIn(0.15f, 0.75f);
  }
  nextMove = now + moveMs + (uint32_t)((small ? randomIn(200, 700) : randomIn(500, 2600)) * pause);
}

// An eye that is still at its last one finishes that first: starting over would open it at once
void CEyeMotion::blink(bool left, bool right, uint32_t closeMs, uint32_t holdMs, uint32_t openMs, uint32_t now) {
  const float slower = 1 + BLINK_SLOWER_DROWSY * sleep.getDrowsiness();
  closeMs *= slower;
  holdMs *= slower;
  openMs *= slower;
  for (uint8_t i = 0; i < 2; i++) {
    if ((i == 0 ? left : right) && blinks[i].isOver(now)) blinks[i] = { now, closeMs, holdMs, openMs };
  }
}

void CEyeMotion::normalBlink(bool slow, uint32_t now) {
  if (slow) {
    blink(true, true, 600, 250, 750, now);
  } else {
    blink(true, true, randomIn(80, 120), randomIn(40, 80), randomIn(120, 200), now);
  }
}

void CEyeMotion::wink(bool left, uint32_t now) {
  blink(left, !left, 110, 200, 190, now);
}

float CEyeMotion::blink_t::amount(uint32_t now) const {
  uint32_t t = now - start;
  if (t < closeMs) return ease(t / (float)closeMs);
  t -= closeMs;
  if (t < holdMs) return 1;
  t -= holdMs;
  return t < openMs ? 1 - ease(t / (float)openMs) : 0;
}
