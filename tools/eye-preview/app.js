// The preview page: loads a set, moves the eyes and shows them at 30 frames a second, the displays' target.
import { SIZE, buildEye, drawEye } from "./eye.js";
import { EXPRESSIONS, Motion, poseFor } from "./motion.js";

const FRAME_MS = 1000 / 30;
const $ = (id) => document.getElementById(id);
const sliders = ["x", "y", "upper", "lower", "tilt", "smile", "pupil"];
const scale = (id) => (id === "x" || id === "y" ? 1 : 100);   // Gaze is in pixels, the others in percent
const canvases = [$("viewerLeft"), $("viewerRight")].map((c) => {
  const ctx = c.getContext("2d");
  return { ctx, image: ctx.createImageData(SIZE, SIZE) };
});
const frame = new Uint16Array(SIZE * SIZE);
let eye = null, motion = null;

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
    motion = new Motion(config.gaze);
    motion.moods = $("moods").checked;
    showExpression(null);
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

const alive = () => $("alive").checked;

// The pose both eyes share: from the motion, shown on the sliders, or from the sliders
function currentPose(dt) {
  const pose = motion.step(dt);
  if (alive()) {
    for (const id of sliders) $(id).value = pose[id] * scale(id);
    return pose;
  }
  return { ...Object.fromEntries(sliders.map((id) => [id, $(id).value / scale(id)])), uneven: 0, closing: pose.closing };
}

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

function draw(pose) {
  for (const id of sliders) $(id).nextElementSibling.textContent = $(id).value;
  let outside = 0;
  for (let i = 0; i < 2; i++) {
    const p = poseFor(i, pose, eye.config, $("follow").checked);
    if ($("steps").checked) for (const lid of ["upper", "lower"]) p[lid] = Math.round(p[lid] * 4) / 4;
    outside += drawEye(eye, p, i === 1, frame, { flat: $("flat").checked });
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
  const dt = Math.min(100, now - last) * ($("slow").checked ? 0.25 : 1);
  last = now;
  draw(currentPose(dt));
  if (motion.name !== shown) showExpression(motion.name);
}

// Controls -----------------------------------------------------------------------------------------

$("blink").onclick = () => motion?.blink([0, 1]);
$("slowBlink").onclick = () => motion?.blink([0, 1], true);
$("winkViewerLeft").onclick = () => motion?.blink([0]);
$("winkViewerRight").onclick = () => motion?.blink([1]);
$("moods").onchange = () => { if (motion) motion.moods = $("moods").checked; };
for (const id of sliders) $(id).oninput = () => ($("alive").checked = false);

let shown = null;
const expressionButtons = [null, ...Object.keys(EXPRESSIONS)].map((name) => {
  const button = document.createElement("button");
  button.textContent = name ?? "none";
  button.onclick = () => {
    $("alive").checked = true;
    motion?.express(name);
  };
  $("expressions").append(button);
  return [name, button];
});
function showExpression(name) {
  shown = name;
  for (const [of, button] of expressionButtons) button.setAttribute("aria-pressed", of === name);
}

// Dragging gives the eyes something to look at, as a sound will. Let go, and they soon look around again.
$("eyes").onpointerdown = (e) => { $("eyes").setPointerCapture(e.pointerId); point(e, Infinity); };
$("eyes").onpointermove = (e) => { if (e.buttons) point(e, Infinity); };
$("eyes").onpointerup = (e) => point(e, 1000);
$("eyes").onpointercancel = (e) => point(e, 0);
function point(e, ms) {
  if (!eye) return;
  const box = $("eyes").getBoundingClientRect();
  const x = ((e.clientX - box.left) / box.width * 2 - 1) * eye.config.gaze.x;
  const y = ((e.clientY - box.top) / box.height * 2 - 1) * eye.config.gaze.y;
  if (alive()) return motion.lookAt(x, y, ms);
  $("x").value = x;
  $("y").value = y;
}
$("pick").onclick = () => $("folder").click();
$("folder").onchange = (e) => { if (e.target.files.length) loadSet(fromFolder(e.target.files)); };

await loadSet(fromServer(new URLSearchParams(location.search).get("set") ?? "cat"));
requestAnimationFrame(tick);
