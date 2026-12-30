// The preview page: loads a set, moves the eyes and shows them at 30 frames a second, the displays' target.
import { SIZE, buildEye, drawEye } from "./eye.js";

const FRAME_MS = 1000 / 30;
const $ = (id) => document.getElementById(id);
const sliders = ["x", "y", "upper", "lower", "pupil", "glare"];
const canvases = [$("viewerLeft"), $("viewerRight")].map((c) => {
  const ctx = c.getContext("2d");
  return { ctx, image: ctx.createImageData(SIZE, SIZE) };
});
const frame = new Uint16Array(SIZE * SIZE);
let eye = null;

// Loading ------------------------------------------------------------------------------------------

async function pixels(blob) {
  const bitmap = await createImageBitmap(blob, { premultiplyAlpha: "none", colorSpaceConversion: "none" });
  const ctx = new OffscreenCanvas(bitmap.width, bitmap.height).getContext("2d");
  ctx.drawImage(bitmap, 0, 0);
  return ctx.getImageData(0, 0, bitmap.width, bitmap.height);
}

// read(name) gives a file of the set as a Blob
async function loadSet(read) {
  try {
    const config = JSON.parse(await (await read("eye.json")).text());
    const names = {
      open: config.lids.open, closed: config.lids.closed, eyeball: config.eyeball.image,
      highlight: config.highlight?.image, upper: config.lashes?.upper?.image, lower: config.lashes?.lower?.image,
    };
    const images = {};
    for (const [key, name] of Object.entries(names)) {
      if (name) images[key] = await pixels(await read(name));
    }
    eye = buildEye(config, images);
    $("name").textContent = config.name;
    for (const axis of ["x", "y"]) {
      $(axis).min = -config.gaze[axis];
      $(axis).max = config.gaze[axis];
    }
    $("status").className = "";
  } catch (e) {
    eye = null;
    $("status").className = "error";
    $("status").textContent = `Can't load the set: ${e.message}`;
  }
}

const fromServer = (name) => async (file) => {
  const response = await fetch(new URL(`../../eyes/${name}/${file}`, location.href), { cache: "no-store" });
  if (!response.ok) throw new Error(`eyes/${name}/${file}: ${response.status}`);
  return response.blob();
};
const fromFolder = (files) => async (name) => {
  const file = [...files].find((f) => f.name === name);
  if (!file) throw new Error(`${name} isn't in the folder`);
  return file;
};

// Motion -------------------------------------------------------------------------------------------

const random = (lo, hi) => lo + Math.random() * (hi - lo);
const ease = (t) => t * t * (3 - 2 * t);
let clock = 0;                                    // Animation time, ms
const blinks = [null, null];                      // Per eye: { start, close, hold, open }
let move = { fromX: 0, fromY: 0, x: 0, y: 0, start: 0, ms: 1 };
let nextMove = 800, nextBlink = 2500, pupilTarget = 35;

function blink(which, slow) {
  const times = slow ? { close: 600, hold: 250, open: 750 } : { close: random(80, 120), hold: random(40, 80), open: random(120, 200) };
  for (const i of which) blinks[i] = { start: clock, ...times };
}

function blinkAmount(i) {
  const b = blinks[i];
  if (!b) return 0;
  const t = clock - b.start;
  if (t < b.close) return ease(t / b.close);
  if (t < b.close + b.hold) return 1;
  if (t < b.close + b.hold + b.open) return 1 - ease((t - b.close - b.hold) / b.open);
  blinks[i] = null;
  return 0;
}

function lookAround() {
  if (clock >= nextMove) {
    const { x: rx, y: ry } = eye.config.gaze;
    const small = Math.random() < 0.35;           // A small shift, or a jump to somewhere else
    const angle = random(0, 2 * Math.PI), r = Math.sqrt(Math.random());
    const x = small ? move.x + random(-3, 3) : rx * r * Math.cos(angle);
    const y = small ? move.y + random(-3, 3) : ry * r * Math.sin(angle);
    move = {
      fromX: +$("x").value, fromY: +$("y").value, start: clock,
      x: Math.max(-rx, Math.min(rx, x)), y: Math.max(-ry, Math.min(ry, y)),
    };
    move.ms = 50 + 2.5 * Math.hypot(move.x - move.fromX, move.y - move.fromY);
    nextMove = clock + move.ms + (small ? random(200, 700) : random(500, 2600));
    if (!small) pupilTarget = random(15, 75);
  }
  const t = ease(Math.min(1, (clock - move.start) / move.ms));
  $("x").value = move.fromX + (move.x - move.fromX) * t;
  $("y").value = move.fromY + (move.y - move.fromY) * t;
  pupil += (pupilTarget - pupil) * 0.04;
  $("pupil").value = pupil;
  if (clock >= nextBlink) {
    blink([0, 1], Math.random() < 0.12);
    nextBlink = clock + random(3000, 9000);
  }
}
let pupil = 35;

// Drawing ------------------------------------------------------------------------------------------

function show(target) {
  const d = target.image.data;
  for (let i = 0; i < frame.length; i++) {
    const c = frame[i], r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    d[i * 4] = (r << 3) | (r >> 2);
    d[i * 4 + 1] = (g << 2) | (g >> 4);
    d[i * 4 + 2] = (b << 3) | (b >> 2);
    d[i * 4 + 3] = 255;
  }
  target.ctx.putImageData(target.image, 0, 0);
}

function draw() {
  const v = Object.fromEntries(sliders.map((id) => [id, +$(id).value]));
  for (const id of sliders) $(id).nextElementSibling.textContent = v[id];
  let outside = 0;
  for (let i = 0; i < 2; i++) {
    const closing = blinkAmount(i);
    // Looking down lowers the upper lid
    const rest = v.upper / 100 + ($("follow").checked ? Math.max(0, v.y / eye.config.gaze.y) * eye.config.lids.follow : 0);
    let upper = rest + (1 - rest) * closing;
    let lower = v.lower / 100 + (1 - v.lower / 100) * closing;
    if ($("steps").checked) [upper, lower] = [upper, lower].map((a) => Math.round(a * 4) / 4);
    outside += drawEye(eye, { x: v.x, y: v.y, upper, lower, pupil: v.pupil / 100 }, i === 1, frame, { flat: $("flat").checked, glare: v.glare });
    show(canvases[i]);
  }
  const space = 0x9e0000;
  $("status").textContent = `Packed size: ${(eye.bytes / 1000).toFixed(0)} KB uncompressed, about ${Math.floor(space / eye.bytes)} sets fit on the device`
    + (outside ? `\nThe eyeball picture is too small: ${outside} pixels look past its edge at this gaze` : "");
}

let last = 0;
function tick(now) {
  requestAnimationFrame(tick);
  if (!eye || now - last < FRAME_MS - 2) return;
  clock += Math.min(100, now - last) * ($("slow").checked ? 0.25 : 1);
  last = now;
  if ($("alive").checked) lookAround();
  draw();
}

// Controls -----------------------------------------------------------------------------------------

$("blink").onclick = () => blink([0, 1], false);
$("slowBlink").onclick = () => blink([0, 1], true);
$("winkViewerLeft").onclick = () => blink([0], false);
$("winkViewerRight").onclick = () => blink([1], false);
for (const id of ["x", "y", "pupil"]) $(id).oninput = () => ($("alive").checked = false);
$("alive").onchange = () => {
  pupil = +$("pupil").value;
  move = { fromX: +$("x").value, fromY: +$("y").value, x: +$("x").value, y: +$("y").value, start: clock, ms: 1 };
  nextMove = clock + 300;
};
$("eyes").onpointerdown = (e) => { $("eyes").setPointerCapture(e.pointerId); point(e); };
$("eyes").onpointermove = (e) => { if (e.buttons) point(e); };
function point(e) {
  if (!eye) return;
  $("alive").checked = false;
  const box = $("eyes").getBoundingClientRect();
  $("x").value = ((e.clientX - box.left) / box.width * 2 - 1) * eye.config.gaze.x;
  $("y").value = ((e.clientY - box.top) / box.height * 2 - 1) * eye.config.gaze.y;
}
$("pick").onclick = () => $("folder").click();
$("folder").onchange = (e) => { if (e.target.files.length) loadSet(fromFolder(e.target.files)); };

await loadSet(fromServer(new URLSearchParams(location.search).get("set") ?? "peridot"));
requestAnimationFrame(tick);
