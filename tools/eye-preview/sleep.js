// Falling asleep and waking up: what the lids do, and how far the eyes have rolled up under them. The firmware's
// is src/eyes/EyeSleep.cpp, with the same tables: change them together. Runs in browsers and Node.js.

// Where the lids go (0 open to 100 shut), how long that takes and how long they stay, in ms
const FALLING = [
  [30, 7000, 500], [8, 500, 1500],      // Heavy, and pulled up again, each time a little less
  [42, 6500, 800], [14, 450, 1200],
  [56, 6500, 700], [20, 400, 1000],
  [74, 6000, 900], [26, 350, 700],
  [100, 5000, 1400], [32, 260, 1100],   // Nods off, and catches itself
  [88, 4500, 1300], [52, 700, 500],
  [100, 6500, 0],                       // Shut for good
];
const STARTLED = [[0, 180, 600], [100, 90, 50], [6, 150, 260], [100, 90, 40], [0, 180, 0]];
const GENTLE = [[50, 1100, 600], [100, 600, 300], [30, 900, 800], [100, 400, 130], [10, 600, 700], [100, 160, 60], [0, 350, 0]];

const ease = (t) => t * t * (3 - 2 * t);
const limit = (v) => Math.max(0, Math.min(1, v));

// A sound this loud starts the time until they fall asleep over, and stops them: from 90 dB down to 40
const isTooLoud = (habits, db) => habits.quiet > 0 && db >= 90 - habits.quiet / 2;

export class EyeSleep {
  stage = "awake";      // awake, drowsy, asleep, waking
  lid = 0;              // 0 open to 1 shut
  roll = 0;             // How far the eyes have rolled up, 0 to 1
  drowsiness = 0;       // 0 awake to 1 asleep
  asked = false;        // Told to sleep, rather than by itself
  awakeSince = 0;
  #last = 0;
  #steps = null; #step = 0; #from = 0; #start = 0; #ms = 1; #stay = 0;

  constructor(random = Math.random) { this.random = random; }

  // habits: { enabled, minutes, quiet, wakeBySound, wakeDb }. quiet: how quiet it has to be, in percent, 0
  // when sounds don't matter. steered: they look where they were asked to.
  update(habits, steered, now) {
    const gap = now - this.#last > 1000;          // Something else was showing
    this.#last = now;
    if (this.stage === "awake") {
      if (!habits.enabled || steered || gap) this.awakeSince = now;
      else if (now - this.awakeSince >= habits.minutes * 60000) this.fallAsleep(false, now);
    } else if (this.isSleeping() && !this.asked && !habits.enabled) {
      this.wake(false, now);
    }
    if (this.stage === "drowsy" || this.stage === "waking") this.#play(now);
  }

  // A sound that stands out from the noise
  hear(db, habits, now) {
    if (!this.isSleeping()) {
      if (isTooLoud(habits, db)) this.awakeSince = now;
    } else if ((habits.wakeBySound && db >= habits.wakeDb)
      || (this.stage === "drowsy" && isTooLoud(habits, db) && !this.asked)) {
      this.wake(true, now);
    }
  }

  isSleeping() { return this.stage === "drowsy" || this.stage === "asleep"; }

  fallAsleep(asked, now) {
    this.asked = asked;
    if (this.isSleeping()) return;
    this.stage = "drowsy";
    this.#begin(FALLING, now);
  }

  wake(startled, now) {
    this.awakeSince = now;
    if (!this.isSleeping()) return;
    this.stage = "waking";
    this.drowsiness = 0;
    this.#begin(startled ? STARTLED : GENTLE, now);
  }

  #begin(steps, now) {
    this.#steps = steps;
    this.#go(0, now);
  }

  #go(step, now) {
    const [, ms, stay] = this.#steps[step];
    const pace = this.stage === "drowsy" ? 0.8 + 0.45 * this.random() : 1;   // Never twice the same
    this.#step = step;
    this.#from = this.lid;
    this.#start = now;
    this.#ms = ms * pace;
    this.#stay = stay * pace;
  }

  #play(now) {
    const falling = this.stage === "drowsy", count = this.#steps.length;
    if (now - this.#start >= this.#ms + this.#stay) {
      this.lid = this.#steps[this.#step][0] / 100;
      if (this.#step + 1 < count) {
        this.#go(this.#step + 1, now);
      } else {
        this.stage = falling ? "asleep" : "awake";
        this.awakeSince = now;
        this.drowsiness = this.roll = falling ? 1 : 0;
        return;
      }
    }
    const t = Math.min(1, (now - this.#start) / this.#ms);
    this.lid = this.#from + (this.#steps[this.#step][0] / 100 - this.#from) * ease(t);
    if (falling) this.drowsiness = (this.#step + t) / count;
    // Not up again in the blinks of waking up
    const roll = ease(limit((this.lid - 0.2) / 0.6));
    this.roll = falling ? roll : Math.min(this.roll, roll);
  }
}
