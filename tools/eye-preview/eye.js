// Draws one eye, the way the firmware is meant to: RGB565, integer math and lookup tables per pixel, one
// row after the other, nearest-neighbor sampling. Knows nothing of the page, so it can be ported to C++ line by line.
//
// Layers, back to front: eyeball (with the pupil), highlight, lid shadow, lids, lashes.
// The art is the eye on the viewer's left. The other one is drawn mirrored, except for the highlight, as
// the light comes from one side. Gaze is as the viewer sees it: +x right, +y down, in pixels.

export const SIZE = 240;
const HALF = SIZE / 2;
const Q = 4;               // Lid edges and pupil widths are in 1/16 pixel
const ONE = 1 << Q;

const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
export const rgb565 = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);

// a to b, weight 0..32
function blend565(a, b, w) {
  const x = (a | (a << 16)) & 0x07e0f81f;
  const y = (b | (b << 16)) & 0x07e0f81f;
  const m = ((Math.imul(y - x, w) >> 5) + x) & 0x07e0f81f;
  return (m | (m >>> 16)) & 0xffff;
}

function toRgb565(img) {
  const out = new Uint16Array(img.width * img.height);
  for (let i = 0; i < out.length; i++) out[i] = rgb565(img.data[i * 4], img.data[i * 4 + 1], img.data[i * 4 + 2]);
  return out;
}

function toAlpha32(img) {
  const out = new Uint8Array(img.width * img.height);
  for (let i = 0; i < out.length; i++) out[i] = Math.round((img.data[i * 4 + 3] * 32) / 255);
  return out;
}

const layer = (img) => img && { w: img.width, h: img.height, color: toRgb565(img), alpha: toAlpha32(img) };

// The y of the line where the closed lids meet, per column: a cubic Hermite through the points
function readClosedLine(points) {
  const n = points.length;
  const slope = points.map((_, i) => {
    if (i === 0 || i === n - 1) {
      const [a, b] = i === 0 ? [points[0], points[1]] : [points[n - 2], points[n - 1]];
      return (b[1] - a[1]) / (b[0] - a[0]);
    }
    const h0 = points[i][0] - points[i - 1][0], h1 = points[i + 1][0] - points[i][0];
    const s0 = (points[i][1] - points[i - 1][1]) / h0, s1 = (points[i + 1][1] - points[i][1]) / h1;
    return (s0 * h1 + s1 * h0) / (h0 + h1);
  });
  return (x) => {
    x = clamp(x, points[0][0], points[n - 1][0]);
    let i = 0;
    while (i < n - 2 && x > points[i + 1][0]) i++;
    const h = points[i + 1][0] - points[i][0], t = (x - points[i][0]) / h, t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * points[i][1] + (t3 - 2 * t2 + t) * h * slope[i]
      + (3 * t2 - 2 * t3) * points[i + 1][1] + (t3 - t2) * h * slope[i + 1];
  };
}

// What the converter will do: check the art, and turn it into what the renderer reads.
// images: { open, closed, eyeball, highlight, upper, lower } as ImageData ({ width, height, data })
export function buildEye(config, images) {
  for (const name of ["open", "closed", "eyeball"]) {
    if (!images[name]) throw new Error(`The set has no "${name}" image`);
  }
  for (const name of ["open", "closed"]) {
    if (images[name].width !== SIZE || images[name].height !== SIZE) {
      throw new Error(`"${name}" is ${images[name].width}x${images[name].height}, it has to be ${SIZE}x${SIZE}`);
    }
  }

  for (const name of ["upper", "lower"]) {
    if (images[name] && images[name].width !== SIZE) {
      throw new Error(`The ${name} lashes are ${images[name].width} wide, they have to be ${SIZE}`);
    }
  }

  // The open lids' edges are where the opening in the open picture starts and ends in each column
  const upperOpen = new Int16Array(SIZE), lowerOpen = new Int16Array(SIZE), closedLine = new Int16Array(SIZE);
  const alpha = (x, y) => images.open.data[(y * SIZE + x) * 4 + 3];
  const meet = readClosedLine(config.lids.closedLine);
  let columns = 0;
  for (let x = 0; x < SIZE; x++) {
    let top = 0, bottom = SIZE - 1;
    while (top < SIZE && alpha(x, top) >= 128) top++;
    while (bottom >= 0 && alpha(x, bottom) >= 128) bottom--;
    if (top > bottom) {   // No opening here
      upperOpen[x] = lowerOpen[x] = closedLine[x] = Math.round(meet(x + 0.5) * ONE);
      continue;
    }
    columns++;
    const above = top > 0 ? alpha(x, top - 1) : 255, below = bottom < SIZE - 1 ? alpha(x, bottom + 1) : 255;
    // The edge pixels' alpha says how much of them is lid
    upperOpen[x] = Math.round((top - (255 - above) / 255 + alpha(x, top) / 255) * ONE);
    lowerOpen[x] = Math.round((bottom + 1 + (255 - below) / 255 - alpha(x, bottom) / 255) * ONE);
    closedLine[x] = clamp(Math.round(meet(x + 0.5) * ONE), upperOpen[x], lowerOpen[x]);
  }
  if (!columns) throw new Error('The "open" image has no transparent opening');

  // How far to look past a pixel on the sphere: one quadrant, x offsets; y is the same table, transposed
  const radius = config.eyeball.radius;
  const bulge = new Uint8Array(HALF * HALF);
  for (let y = 0; y < HALF; y++) {
    for (let x = 0; x < HALF; x++) {
      const px = x + 0.5, d = Math.hypot(px, y + 0.5);
      bulge[y * HALF + x] = d >= radius ? 255 : Math.min(254, Math.round(((Math.asin(d / radius) * radius) / d - 1) * px));
    }
  }

  const lash = (name) => images[name] && { ...layer(images[name]), root: config.lashes[name].root };
  const hex = parseInt(config.pupil.color.slice(1), 16);
  const eye = {
    config, upperOpen, lowerOpen, closedLine, bulge,
    open: toRgb565(images.open), closed: toRgb565(images.closed),
    eyeball: { w: images.eyeball.width, h: images.eyeball.height, color: toRgb565(images.eyeball) },
    pupilColor: rgb565(hex >> 16, (hex >> 8) & 255, hex & 255),
    highlight: layer(images.highlight), upper: lash("upper"), lower: lash("lower"),
  };
  // Packed size: RGB565, a byte of alpha where there is any, the three edges at 2 bytes a column
  const pixels = (l) => (l ? l.w * l.h : 0);
  eye.bytes = 2 * 2 * SIZE * SIZE + 2 * pixels(eye.eyeball) + 3 * SIZE * 2
    + 3 * (pixels(eye.highlight) + pixels(eye.upper) + pixels(eye.lower));
  return eye;
}

const upperEdge = new Int16Array(SIZE), lowerEdge = new Int16Array(SIZE);   // This frame's lid edges

// pose: { x, y, upper, lower, pupil, tilt, smile }: gaze in pixels, how far each lid is closed and the pupil
// open, 0..1. tilt slants the upper lid, -1..1: positive is lower at the nose (angry), negative at the outer
// corner (sad). smile pushes the lower lid up, 0..1: halfway is a level edge, more an arch. Both give way as
// the lids close, so closed lids always meet.
// options: { flat } moves the eyeball without rounding it, for comparison
// out: SIZE * SIZE RGB565. Returns how many pixels looked outside the eyeball picture (should be 0).
export function drawEye(eye, pose, mirrored, out, options = {}) {
  const { config, eyeball, highlight, upper, lower, bulge, open, closed } = eye;
  const gx = Math.round(pose.x), gy = Math.round(pose.y);
  const artGx = mirrored ? -gx : gx;

  const closeU = Math.round(clamp(pose.upper, 0, 1) * 256), closeL = Math.round(clamp(pose.lower, 0, 1) * 256);
  const slant = (Math.round(clamp(pose.tilt ?? 0, -1, 1) * 256) * (256 - closeU)) >> 8;
  const push = (Math.round(clamp(pose.smile ?? 0, 0, 1) * 256) * (256 - closeL)) >> 8;
  for (let x = 0; x < SIZE; x++) {
    const closeHere = clamp(closeU + ((slant * (2 * x + 1 - SIZE) / SIZE) | 0), 0, 256);
    upperEdge[x] = eye.upperOpen[x] + (((eye.closedLine[x] - eye.upperOpen[x]) * closeHere) >> 8);
    lowerEdge[x] = Math.max(upperEdge[x], eye.lowerOpen[x] + (((eye.closedLine[x] - eye.lowerOpen[x]) * closeL) >> 8)
      - (((eye.lowerOpen[x] - eye.upperOpen[x]) * push) >> 8));
  }

  // Half the pupil's width at each row of the eyeball picture
  const mix = ([a, b]) => a + (b - a) * clamp(pose.pupil, 0, 1);
  const halfW = mix(config.pupil.width) / 2, halfH = mix(config.pupil.height) / 2;
  const pupil = new Int16Array(eyeball.h).fill(-ONE);
  for (let v = 0; v < eyeball.h; v++) {
    const k = (v + 0.5 - eyeball.h / 2) / halfH;
    if (Math.abs(k) < 1) pupil[v] = Math.round(halfW * (1 - k * k) ** config.pupil.taper * ONE);
  }

  const { feather, shadow } = config.lids;
  const hx = highlight ? Math.round(config.highlight.x + gx * config.highlight.follow - highlight.w / 2) : 0;
  const hy = highlight ? Math.round(config.highlight.y + gy * config.highlight.follow - highlight.h / 2) : 0;
  let outside = 0;

  for (let y = 0; y < SIZE; y++) {
    const y16 = y << Q;
    const qy = y < HALF ? HALF - 1 - y : y - HALF, signY = y < HALF ? -1 : 1;
    for (let sx = 0; sx < SIZE; sx++) {
      const x = mirrored ? SIZE - 1 - sx : sx;
      const eu = upperEdge[x], el = lowerEdge[x];
      const coverU = clamp(eu - y16, 0, ONE), coverL = clamp(y16 + ONE - el, 0, ONE);
      let c = 0;

      if (coverU + coverL < ONE) {
        // Eyeball: the picture is the sphere rolled out, so a pixel near the rim looks further out in it
        const qx = x < HALF ? HALF - 1 - x : x - HALF;
        let dx = 0, dy = 0;
        if (!options.flat) {
          dx = bulge[qy * HALF + qx];
          dy = bulge[qx * HALF + qy];
        }
        if (dx < 255) {
          let u = x + (x < HALF ? -dx : dx) - HALF - artGx + (eyeball.w >> 1);
          let v = y + signY * dy - HALF - gy + (eyeball.h >> 1);
          if (u < 0 || v < 0 || u >= eyeball.w || v >= eyeball.h) {
            outside++;
            u = clamp(u, 0, eyeball.w - 1);
            v = clamp(v, 0, eyeball.h - 1);
          }
          c = eyeball.color[v * eyeball.w + u];
          const inPupil = clamp(pupil[v] - Math.abs(((u - (eyeball.w >> 1)) << Q) + ONE / 2) + ONE / 2, 0, ONE);
          if (inPupil) c = blend565(c, eye.pupilColor, inPupil * 2);
        }
        if (highlight && y >= hy && y < hy + highlight.h && sx >= hx && sx < hx + highlight.w) {
          const i = (y - hy) * highlight.w + sx - hx;
          c = blend565(c, highlight.color[i], highlight.alpha[i]);
        }
        const below = (y16 - eu) >> Q;
        if (shadow && below < shadow) c = blend565(c, 0, (((shadow - Math.max(0, below)) * 18) / shadow) | 0);
      }

      // Lids: past the open edge is the open picture; what has slid over the eye comes from the closed one,
      // held at the moving edge. They fade into each other over `feather` pixels.
      // Where the two meet inside a pixel, nothing of the eye may show between them.
      if (coverU) {
        const skin = lid(eye, x, y, eye.upperOpen[x] - y16, eu - eye.upperOpen[x], (eye.closedLine[x] - eu + 8) >> Q, feather);
        c = coverU + coverL < ONE ? blend565(c, skin, coverU * 2) : skin;
      }
      if (coverL) c = blend565(c, lid(eye, x, y, y16 + ONE - eye.lowerOpen[x], eye.lowerOpen[x] - el, (eye.closedLine[x] - el + 8) >> Q, feather), coverL * 2);

      // Lashes: straight strips, bent along the edges
      for (let i = 0; i < 2; i++) {
        const strip = i ? upper : lower;
        if (!strip) continue;
        const row = y - (((i ? eu : el) + 8) >> Q) + strip.root;
        if (row < 0 || row >= strip.h) continue;
        const a = strip.alpha[row * strip.w + x];
        if (a) c = blend565(c, strip.color[row * strip.w + x], a);
      }
      out[y * SIZE + sx] = c;
    }
  }
  return outside;
}

// A lid's pixel. `beyond`: how far it is past the lid's open edge, away from the eye (1/16 px, negative = over
// the eye); `slid`: how far the edge has moved from there; `shift`: rows to the same spot in the closed picture
function lid(eye, x, y, beyond, slid, shift, feather) {
  const i = y * SIZE + x;
  if (slid <= 0 || beyond >= feather * ONE) return eye.open[i];
  // A lower lid pushed far up needs more skin than there is below: mirror what's there
  const row = y + shift < SIZE ? Math.max(0, y + shift) : 2 * SIZE - 1 - y - shift;
  const moved = eye.closed[row * SIZE + x];
  if (beyond <= 0) return moved;
  const w = 32 - ((beyond * 32) / (feather * ONE) | 0);
  return blend565(eye.open[i], moved, (w * Math.min(slid, feather * ONE) / (feather * ONE)) | 0);
}
