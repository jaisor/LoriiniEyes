// Decides where the eyes look, when they blink and which expression they have. Like eye.js it knows nothing
// of the page, so it can be ported to the firmware. Times are in ms, gaze is as in eye.js.
//
// With thanks to two MIT licensed projects (README, Credits):
// - LCD-Eyes by MEUWI: expressions as a table that fades from one to the next, slanted lids, double blinks,
//   the breathing pupil, looking back to the middle, and following a target smoothly at any frame rate.
// - M4_Eyes by Phillip Burgess for Adafruit: the length of jumps, tiny movements between them, and eyes that
//   are slightly crossed.

const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
const ease = (t) => t * t * (3 - 2 * t);

// What an expression changes; anything it leaves out is as here
const NEUTRAL = {
  upper: 0, lower: 0,     // How far the lids are closed, 0..1
  smile: 0,               // The lower lid pushed up from below, 0..1
  tilt: 0,                // The upper lid's slant: positive is lower at the nose
  pupil: null,            // 0..1; null leaves it to the idle behavior
  x: 0, y: 0, range: 1,   // Where it looks around, and how far from there; parts of the set's gaze range
  speed: 1, pause: 1,     // Of the jumps, and of the pauses between them
  blinks: 1,              // Time between blinks; 0 is no blinking
  jitter: 0,              // Pixels
  droop: 0,               // The upper lid sinks and rises by this
  uneven: 0,              // One eye's upper lid is closed further by this
  sweep: false,           // Looks slowly from side to side
};

export const EXPRESSIONS = {
  happy: { smile: 0.5, pupil: 0.5, y: -0.2 },
  sad: { upper: 0.3, tilt: -0.65, pupil: 0.7, y: 0.5, range: 0.5, speed: 0.4, pause: 2.2 },
  angry: { upper: 0.35, lower: 0.25, tilt: 0.45, pupil: 0.1, speed: 1.6, pause: 0.5 },
  startled: { pupil: 1, jitter: 1.5, range: 0.6, speed: 2, pause: 0.3, blinks: 0 },
  excited: { smile: 0.15, pupil: 0.9, jitter: 0.6, speed: 2.6, pause: 0.22, blinks: 0.35 },
  tired: { upper: 0.4, lower: 0.2, pupil: 0.4, y: 0.4, range: 0.4, speed: 0.3, pause: 2.5, droop: 0.3 },
  suspicious: { upper: 0.4, smile: 0.3, tilt: 0.15, pupil: 0.15, sweep: true },
  curious: { pupil: 0.75, y: -0.5, speed: 1.3, uneven: 0.4 },
  shy: { upper: 0.25, smile: 0.15, pupil: 0.65, x: -0.6, y: 0.6, range: 0.3, speed: 0.6, pause: 1.6 },
};

const FADED = ["upper", "lower", "smile", "tilt", "jitter", "droop", "uneven"];
const FADE = 350;
const SWAY = 2600;                          // One sweep there and back, or one droop
const JUMP = [83, 166], JUMP_PAUSE = [400, 3000], TO_MIDDLE = 0.25;
const TINY = [7, 25], TINY_PAUSE = [35, 1000], TINY_SIZE = 0.09;
const JUMP_AT = 0.35;                       // A target further away than this is jumped to, not followed
const FOLLOW = 0.3;                         // Part of the way to the target covered in 33 ms
const BLINK_PAUSE = [2000, 6000], DOUBLE_BLINK = 0.15, SLOW_BLINK = 0.1;
const BREATH = 0.03, BREATH_TIME = 3500;
const CROSSED = 2;                          // Pixels each eye looks towards the nose
const MOOD_PAUSE = [6000, 15000], MOOD_TIME = [2000, 4000];

export class Motion {
  moods = false;                            // Picks an expression now and then by itself

  // gaze: the set's { x, y } range
  constructor(gaze, random = Math.random) {
    this.gaze = gaze;
    this.random = random;
    this.time = 0;
    this.x = this.y = 0;
    this.move = null;                       // The jump under way
    this.target = null;                     // Something to look at, instead of around
    this.nextJump = 800;
    this.nextTiny = 400;
    this.blinks = [null, null];             // Of the eye on the viewer's left, and the other one
    this.nextBlink = 2500;
    this.idlePupil = this.idlePupilGoal = 0.35;
    this.name = null;                       // Of the expression, null for none
    this.expression = NEUTRAL;
    this.until = Infinity;
    this.from = { ...NEUTRAL, pupil: 0.35, pupilShare: 0 };
    this.to = this.from;
    this.fadeStart = -FADE;
    this.nextMood = this.between(MOOD_PAUSE);
  }

  between([lo, hi]) { return lo + this.random() * (hi - lo); }

  // Requests ---------------------------------------------------------------------------------------

  // Looks there for a while, then around again. Call it again to have the eyes follow something that moves.
  lookAt(x, y, ms) {
    this.target = { x: clamp(x, -this.gaze.x, this.gaze.x), y: clamp(y, -this.gaze.y, this.gaze.y), until: this.time + ms };
  }

  // eyes: 0 is the one on the viewer's left, 1 the other
  blink(eyes, slow = false) {
    const times = slow ? { close: 600, hold: 250, open: 750 }
      : { close: this.between([80, 120]), hold: this.between([40, 80]), open: this.between([120, 200]) };
    for (const i of eyes) this.blinks[i] = { start: this.time, ...times };
    return times.close + times.hold + times.open;
  }

  // name: of EXPRESSIONS, or null for none
  express(name, ms = Infinity) {
    this.from = this.faded();
    this.name = name;
    this.expression = { ...NEUTRAL, ...(name ? EXPRESSIONS[name] : {}) };
    this.until = name ? this.time + ms : Infinity;
    const { pupil } = this.expression;
    this.to = { ...this.expression, pupil: pupil ?? this.from.pupil, pupilShare: pupil === null ? 0 : 1 };
    if (!this.from.pupilShare) this.from.pupil = this.to.pupil;
    this.fadeStart = this.time;
    this.nextJump = this.time;
    this.nextBlink = this.time + FADE + this.between(BLINK_PAUSE) * (this.expression.blinks || 1);
    this.nextMood = this.time + this.between(MOOD_PAUSE);
  }

  // Every frame ------------------------------------------------------------------------------------

  // Moves on by dt. Returns the pose both eyes share, and how far each is closed by a blink.
  step(dt) {
    this.time += dt;
    if (this.time >= this.until) this.express(null);
    if (this.moods && this.time >= this.nextMood) {
      const names = Object.keys(EXPRESSIONS);
      this.express(names[Math.floor(this.random() * names.length)], this.between(MOOD_TIME));
    }
    this.look(dt);
    this.maybeBlink();

    const e = this.faded(), { x: rx, y: ry } = this.gaze;
    const sway = 0.5 + 0.5 * Math.sin((this.time * 2 * Math.PI) / SWAY);
    this.idlePupil += (this.idlePupilGoal - this.idlePupil) * (1 - 0.96 ** (dt / 33));
    const breath = BREATH * Math.sin((this.time * 2 * Math.PI) / BREATH_TIME);
    const shake = () => (this.random() * 2 - 1) * e.jitter;
    return {
      x: clamp(this.x + shake(), -rx, rx),
      y: clamp(this.y + shake(), -ry, ry),
      upper: e.upper + e.droop * sway, lower: e.lower, smile: e.smile, tilt: e.tilt, uneven: e.uneven,
      pupil: clamp(this.idlePupil + (e.pupil - this.idlePupil) * e.pupilShare + breath, 0, 1),
      closing: this.closing(),
    };
  }

  faded() {
    const t = ease(clamp((this.time - this.fadeStart) / FADE, 0, 1)), out = {};
    for (const key of [...FADED, "pupil", "pupilShare"]) out[key] = this.from[key] + (this.to[key] - this.from[key]) * t;
    return out;
  }

  look(dt) {
    const e = this.expression, { x: rx, y: ry } = this.gaze;
    if (this.target && this.time >= this.target.until) {
      this.target = null;
      this.nextJump = this.time + this.between([200, 600]);
    }
    if (this.move) {
      const m = this.move, t = Math.min(1, (this.time - m.start) / m.ms), s = ease(t);
      this.x = m.fromX + (m.x - m.fromX) * s;
      this.y = m.fromY + (m.y - m.fromY) * s;
      if (t === 1) this.move = null;
    } else if (this.target) {
      this.follow(this.target.x, this.target.y, 1, dt);
    } else if (e.sweep) {
      this.follow(rx * 0.9 * Math.sin((this.time * 2 * Math.PI) / SWAY), 0, e.speed, dt);
    } else if (this.time >= this.nextJump) {
      // Evenly over the ellipse the gaze can reach, or back to the middle
      const angle = this.random() * 2 * Math.PI, r = this.random() < TO_MIDDLE ? 0 : Math.sqrt(this.random()) * e.range;
      this.jump(rx * (e.x + r * Math.cos(angle)), ry * (e.y + r * Math.sin(angle)), e.speed);
      this.nextJump = this.time + this.move.ms + this.between(JUMP_PAUSE) * e.pause;
      this.idlePupilGoal = this.between([0.15, 0.75]);
    } else if (this.time >= this.nextTiny) {
      const angle = this.random() * 2 * Math.PI, r = this.random() * TINY_SIZE;
      this.start(this.x + rx * r * Math.cos(angle), this.y + ry * r * Math.sin(angle), this.between(TINY));
      this.nextTiny = this.time + this.between(TINY_PAUSE);
    }
  }

  distance(x, y) { return Math.hypot((x - this.x) / (this.gaze.x || 1), (y - this.y) / (this.gaze.y || 1)); }

  start(x, y, ms) {
    const { x: rx, y: ry } = this.gaze;
    this.move = { fromX: this.x, fromY: this.y, x: clamp(x, -rx, rx), y: clamp(y, -ry, ry), start: this.time, ms };
  }

  // The further, the longer
  jump(x, y, speed) {
    this.start(x, y, (JUMP[0] + (JUMP[1] - JUMP[0]) * Math.min(1, this.distance(x, y) / 2)) / speed);
  }

  follow(x, y, speed, dt) {
    if (this.distance(x, y) > JUMP_AT) return this.jump(x, y, speed);
    const k = 1 - (1 - Math.min(0.95, FOLLOW * speed)) ** (dt / 33);
    this.x += (x - this.x) * k;
    this.y += (y - this.y) * k;
  }

  maybeBlink() {
    if (this.time < this.nextBlink) return;
    const { blinks } = this.expression;
    let took = 0;
    if (blinks) took = this.blink([0, 1], !this.again && this.random() < SLOW_BLINK);
    this.again = blinks && !this.again && this.random() < DOUBLE_BLINK;
    this.nextBlink = this.time + took + (this.again ? 120 : this.between(BLINK_PAUSE) * (blinks || 1));
  }

  closing() {
    return this.blinks.map((b, i) => {
      if (!b) return 0;
      const t = this.time - b.start;
      if (t < b.close) return ease(t / b.close);
      if (t < b.close + b.hold) return 1;
      if (t < b.close + b.hold + b.open) return 1 - ease((t - b.close - b.hold) / b.open);
      this.blinks[i] = null;
      return 0;
    });
  }
}

// What drawEye() takes for one eye, from the pose both share. eye: as in blink(); config: the set's
export function poseFor(eye, pose, config, lidFollows = true) {
  const { gaze, lids } = config;
  // Looking down lowers the upper lid
  let upper = pose.upper + (lidFollows ? Math.max(0, pose.y / (gaze.y || 1)) * lids.follow * (1 - pose.upper) : 0);
  if (eye === 1) upper += pose.uneven;
  upper = clamp(upper, 0, 0.95);
  const lower = clamp(pose.lower, 0, 0.95), closing = pose.closing[eye];
  return {
    x: clamp(pose.x + (eye ? -CROSSED : CROSSED), -gaze.x, gaze.x), y: pose.y, pupil: pose.pupil,
    upper: upper + (1 - upper) * closing, lower: lower + (1 - lower) * closing,
    smile: pose.smile, tilt: pose.tilt,
  };
}
