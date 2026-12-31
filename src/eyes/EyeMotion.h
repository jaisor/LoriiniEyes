#pragma once

#include "EyeRenderer.h"
#include "EyeSleep.h"

// Something for the eyes to do. It takes over from what they do by themselves, then hands back.
enum class EyeAction : uint8_t {
  LOOK,         // At a point, for a time
  IDLE,         // Stop looking there
  BLINK,
  WINK_LEFT,    // The device's own left, as on a face
  WINK_RIGHT,
  GLANCE,       // As LOOK, but doesn't interrupt one: a reaction
  STARTLE,      // As GLANCE, with a blink and wide pupils
  SLEEP,        // Fall asleep
  WAKE          // Slowly. Anything else asked for wakes them too, at once.
};

struct eye_request_t {
  EyeAction action;
  float x = 0, y = 0;      // -1 to 1, of how far the eyes turn, as the viewer sees it: +x right, +y down
  float near = 0;          // How close the point is: 0 far away, 1 right in front, where the eyes converge
  uint32_t ms = 0;         // How long to look. LOOK: 0 is until told otherwise
  bool slow = false;       // BLINK
  bool sound = false;      // A reaction to a sound, not something asked for: doesn't wake them (hear() does)
};

// Settings
struct eye_habits_t {
  uint8_t liveliness = 50;   // Percent: how often they look somewhere else
  uint8_t blinkSec = 6;      // Between blinks, on average
  bool winks = true;         // A wink instead of a blink, now and then
  sleep_habits_t sleep;
};

// What the eyes do: look around in quick jumps with pauses in between, blink at irregular intervals, let the
// pupils widen and narrow, fall asleep, and what they are asked to. The numbers are the desktop preview's
// (tools/eye-preview/app.js). Used by one task only.
class CEyeMotion {

public:
  void begin(uint32_t now);
  void setLimits(const eye_header_t &info);   // The gaze's and lids', from the set
  void request(const eye_request_t &r, uint32_t now);
  void hear(float db, const eye_habits_t &habits, uint32_t now);   // A sound that stands out from the noise
  void update(const eye_habits_t &habits, uint32_t now);
  // The device's left or right eye. In the steps the renderer draws, so a pose that equals the last one looks
  // the same.
  const eye_pose_t& pose(bool left) const { return poses[left ? 0 : 1]; }
  bool isSteered() const { return hold == Hold::ASKED; }   // Looking where it was asked to
  SleepStage getSleepStage() const { return sleep.getStage(); }

private:
  enum class Hold : uint8_t { NONE, REACTION, ASKED };
  struct blink_t {
    uint32_t start = 0, closeMs = 0, holdMs = 0, openMs = 0;
    bool isOver(uint32_t now) const { return now - start >= closeMs + holdMs + openMs; }
    float amount(uint32_t now) const;   // 0 open to 1 closed
  };

  float gazeX = 0, gazeY = 0, lidsFollow = 0;
  eye_pose_t poses[2];                  // Left, right
  float pupil = 0.35f, pupilTarget = 0.35f;
  uint32_t last = 0;

  // A movement of the gaze, in the units of a request, and when the next one starts
  struct point_t { float x = 0, y = 0, near = 0; } from, to, at;
  uint32_t moveStart = 0, moveMs = 1, nextMove = 0;

  Hold hold = Hold::NONE;
  bool holdOpenEnded = false;
  uint32_t holdUntil = 0;

  blink_t blinks[2];                    // In progress, or the last one
  uint32_t nextBlink = 0;

  CEyeSleep sleep;

  void wakeWide(uint32_t now);
  void moveTo(float x, float y, float near, uint32_t now);
  void lookAround(float pause, uint32_t now);
  void blink(bool left, bool right, uint32_t closeMs, uint32_t holdMs, uint32_t openMs, uint32_t now);
  void normalBlink(bool slow, uint32_t now);
  void wink(bool left, uint32_t now);
};
