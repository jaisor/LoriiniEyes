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

static float random01() { return (esp_random() >> 8) / 16777216.0f; }
static float randomIn(float lo, float hi) { return lo + random01() * (hi - lo); }
static float ease(float t) { return t * t * (3 - 2 * t); }
static float limit(float v, float lo, float hi) { return v > lo ? (v < hi ? v : hi) : lo; }   // lo for NaN

static bool isDue(uint32_t now, uint32_t when) { return (int32_t)(now - when) >= 0; }   // Also as millis() wraps

void CEyeMotion::begin(uint32_t now) {
  last = moveStart = now;
  nextMove = now + 800;
  nextBlink = now + 2500;
  for (blink_t &b : blinks) b.start = now;
}

void CEyeMotion::setLimits(const eye_header_t &info) {
  gazeX = info.gazeX;
  gazeY = info.gazeY;
  lidsFollow = info.lidsFollow;
}

void CEyeMotion::request(const eye_request_t &r, uint32_t now) {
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
  }
}

void CEyeMotion::update(const eye_habits_t &habits, uint32_t now) {
  if (hold != Hold::NONE && !holdOpenEnded && isDue(now, holdUntil)) {
    hold = Hold::NONE;
    nextMove = now;
  }
  // Pauses three times as long at 0, a third at 100
  if (hold == Hold::NONE && isDue(now, nextMove)) lookAround(powf(3, (50 - habits.liveliness) / 50.0f), now);
  if (isDue(now, nextBlink)) {
    if (habits.winks && random01() < WINK_CHANCE) {
      wink(random01() < 0.5f, now);
    } else {
      normalBlink(random01() < SLOW_BLINK_CHANCE, now);
    }
    nextBlink = now + (uint32_t)(habits.blinkSec * randomIn(500, 1500));
  }

  const float t = ease(min(1.0f, (now - moveStart) / (float)moveMs));
  at.x = from.x + (to.x - from.x) * t;
  at.y = from.y + (to.y - from.y) * t;
  at.near = from.near + (to.near - from.near) * t;

  const float easeMs = pupilTarget >= 1 ? PUPIL_STARTLE_MS : PUPIL_EASE_MS;
  pupil += (pupilTarget - pupil) * (1 - expf(-(float)(now - last) / easeMs));
  last = now;

  for (uint8_t i = 0; i < 2; i++) {
    eye_pose_t &pose = poses[i];
    // The left eye is on the viewer's right, so its nose side is to the viewer's left
    const float inward = at.near * NEAR_PIXELS * (i == 0 ? -1 : 1);
    pose.x = roundf(limit(at.x * gazeX + inward, -gazeX, gazeX));
    pose.y = roundf(at.y * gazeY);
    pose.pupil = roundf(pupil * PUPIL_STEPS) / PUPIL_STEPS;
    const float closing = blinks[i].amount(now);
    const float rest = max(0.0f, at.y) * lidsFollow;   // Looking down lowers the upper lid
    pose.upper = roundf((rest + (1 - rest) * closing) * 256) / 256;
    pose.lower = closing;
  }
}

void CEyeMotion::moveTo(float x, float y, float near, uint32_t now) {
  from = at;   // Where it is, also if the last move didn't finish
  to.x = limit(x, -1, 1);
  to.y = limit(y, -1, 1);
  to.near = limit(near, 0, 1);
  moveStart = now;
  moveMs = 50 + 2.5f * hypotf((to.x - from.x) * gazeX, (to.y - from.y) * gazeY);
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
