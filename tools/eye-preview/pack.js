// Turns an eye set's artwork into the .eye file the device reads (docs/EYE_SETS.md, "The .eye file"). Runs in Node.js,
// for tools/pack_eye.mjs, and in the browser: the device serves it with eye.js, and its Eyes page packs an uploaded
// zip with it. So nothing here may need either of the two. The device checks the result by itself.
import { SIZE, buildEye } from "./eye.js";

const VERSION = 1;
export const HEADER_BYTES = 160;   // eye_header_t in src/eyes/EyeSet.h

const view = (bytes) => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);

const CRC_TABLE = Uint32Array.from({ length: 256 }, (_, n) => {
  for (let k = 0; k < 8; k++) n = n & 1 ? (n >>> 1) ^ 0xedb88320 : n >>> 1;
  return n;
});
function crc32(bytes) {
  let crc = 0xffffffff;
  for (let i = 0; i < bytes.length; i++) crc = CRC_TABLE[(crc ^ bytes[i]) & 255] ^ (crc >>> 8);
  return ~crc >>> 0;
}

// format: "deflate" (zlib, as in a PNG) or "deflate-raw" (as in a zip)
async function inflate(parts, format) {
  if (typeof DecompressionStream === "undefined") throw new Error("this browser is too old to unpack it");
  const stream = new Blob(parts).stream().pipeThrough(new DecompressionStream(format));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}

// A PNG as ImageData: 8 bits per channel RGB or RGBA, not interlaced, which is what drawing programs save
async function readPng(png, name) {
  const at32 = view(png);
  if (png.length < 33 || at32.getUint32(0) !== 0x89504e47) throw new Error(`${name} isn't a PNG`);
  const width = at32.getUint32(16), height = at32.getUint32(20);
  const channels = { 2: 3, 6: 4 }[png[25]];
  if (png[24] !== 8 || !channels || png[28]) {
    throw new Error(`${name}: save it as RGB or RGBA with 8 bits per channel, not interlaced`);
  }
  const parts = [], damaged = () => new Error(`${name} is damaged`);
  for (let at = 8; at + 12 <= png.length; at += 12 + at32.getUint32(at)) {
    if (at32.getUint32(at + 4) === 0x49444154) parts.push(png.subarray(at + 8, at + 8 + at32.getUint32(at)));   // IDAT
  }
  const raw = await inflate(parts, "deflate").catch(() => { throw damaged(); }), stride = width * channels;
  if (raw.length < height * (stride + 1)) throw damaged();
  const data = new Uint8ClampedArray(width * height * 4).fill(255);
  let above = new Uint8Array(stride);
  for (let y = 0; y < height; y++) {
    const filter = raw[y * (stride + 1)], row = raw.slice(y * (stride + 1) + 1, (y + 1) * (stride + 1));
    for (let i = 0; i < stride; i++) {
      const a = i < channels ? 0 : row[i - channels], b = above[i], c = i < channels ? 0 : above[i - channels];
      const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
      row[i] += [0, a, b, (a + b) >> 1, pa <= pb && pa <= pc ? a : pb <= pc ? b : c][filter];
    }
    for (let x = 0; x < width; x++) {
      for (let k = 0; k < channels; k++) data[(y * width + x) * 4 + k] = row[x * channels + k];
    }
    above = row;
  }
  return { width, height, data };
}

function checkConfig(config) {
  for (const key of ["eyeball", "gaze", "pupil", "lids"]) {
    if (!config?.[key]) throw new Error(`eye.json has no "${key}"`);
  }
  if (!/^#[0-9a-f]{6}$/i.test(config.pupil.color)) throw new Error("eye.json: pupil.color has to be like #020305");
  for (const key of ["width", "height"]) {
    if (config.pupil[key]?.length !== 2) throw new Error(`eye.json: pupil.${key} needs the smallest and the largest`);
  }
  const line = config.lids.closedLine;
  if (!(line?.length >= 2) || line.some((p, i) => !p.every(Number.isFinite) || p.length !== 2 || (i && p[0] <= line[i - 1][0]))) {
    throw new Error("eye.json: lids.closedLine needs at least two points, left to right");
  }
}

// read(name) gives a file of the set as a Uint8Array
export async function readSet(read) {
  let config;
  const json = new TextDecoder().decode(await read("eye.json"));
  try {
    config = JSON.parse(json);
  } catch (e) {
    throw new Error(`eye.json: ${e.message}`);
  }
  checkConfig(config);
  const names = {
    open: config.lids.open, closed: config.lids.closed, eyeball: config.eyeball.image,
    highlight: config.highlight?.image, upper: config.lashes?.upper?.image, lower: config.lashes?.lower?.image,
  };
  const images = {};
  for (const [key, name] of Object.entries(names)) {
    if (name) images[key] = await readPng(await read(name), name);
  }
  return buildEye(config, images);
}

function text(value, bytes) {
  const out = new Uint8Array(bytes);   // Ends in a zero, and never within a character
  let used = 0;
  for (const c of value ?? "") {
    const part = new TextEncoder().encode(c);
    if (used + part.length >= bytes) break;
    out.set(part, used);
    used += part.length;
  }
  return out;
}

export function packEye(eye) {
  const { config, eyeball, highlight, upper, lower } = eye;
  for (const strip of [upper, lower]) {
    if (strip && strip.w !== SIZE) throw new Error(`The lashes are ${strip.w} wide, they have to be ${SIZE}`);
  }
  const layers = [highlight, upper, lower].filter(Boolean);
  const parts = [eye.upperOpen, eye.lowerOpen, eye.closedLine, eye.open, eye.closed, eyeball.color,
    ...layers.map((l) => l.color), ...layers.map((l) => l.alpha)];
  const file = new Uint8Array(parts.reduce((sum, p) => sum + p.byteLength, HEADER_BYTES)), header = view(file);

  let at = 16;   // After the magic, version, header size, file size and checksum, filled in last
  const whole = (v, lo, hi) => {
    if (!(Math.round(v) >= lo && Math.round(v) <= hi)) throw new Error(`eye.json: ${v} is missing or out of range`);
    return Math.round(v);
  };
  const u16 = (...values) => { for (const v of values) header.setUint16(at, whole(v, 0, 65535), true), at += 2; };
  const i16 = (...values) => { for (const v of values) header.setInt16(at, whole(v, -32768, 32767), true), at += 2; };
  const f32 = (...values) => { for (const v of values) header.setFloat32(at, v, true), at += 4; };
  for (const value of [config.name, config.author]) file.set(text(value, 32), at), at += 32;
  f32(config.eyeball.radius, ...config.pupil.width, ...config.pupil.height, config.pupil.taper,
    config.highlight?.x ?? 0, config.highlight?.y ?? 0, config.highlight?.follow ?? 0, config.lids.follow);
  u16(eyeball.w, eyeball.h, config.gaze.x, config.gaze.y, eye.pupilColor, config.lids.feather, config.lids.shadow,
    highlight?.w ?? 0, highlight?.h ?? 0, upper?.h ?? 0, lower?.h ?? 0);
  i16(upper?.root ?? 0, lower?.root ?? 0);
  if (at > HEADER_BYTES) throw new Error("The header doesn't fit");

  at = HEADER_BYTES;
  for (const p of parts) {
    file.set(new Uint8Array(p.buffer, p.byteOffset, p.byteLength), at);
    at += p.byteLength;
  }
  file.set(new TextEncoder().encode("LEYE"), 0);
  header.setUint16(4, VERSION, true);
  header.setUint16(6, HEADER_BYTES, true);
  header.setUint32(8, file.length, true);
  header.setUint32(12, crc32(file.subarray(16)), true);
  return file;
}

// A zip of a set's folder, as read() for readSet(). The files can be in a folder in it, or not.
export function openZip(zip) {
  const data = view(zip), files = new Map();
  let end = zip.length - 22;   // The directory's end record, with only a comment after it
  while (end >= 0 && data.getUint32(end, true) !== 0x06054b50) end--;
  if (end < 0) throw new Error("it isn't a zip file");
  let at = data.getUint32(end + 16, true);
  for (let left = data.getUint16(end + 10, true); left; left--) {
    if (at + 46 > zip.length || data.getUint32(at, true) !== 0x02014b50) throw new Error("the zip is damaged");
    const nameEnd = at + 46 + data.getUint16(at + 28, true);
    const name = new TextDecoder().decode(zip.subarray(at + 46, nameEnd)).replaceAll("\\", "/");
    files.set(name, {
      encrypted: data.getUint16(at + 8, true) & 1, method: data.getUint16(at + 10, true),
      crc: data.getUint32(at + 16, true), size: data.getUint32(at + 20, true), at: data.getUint32(at + 42, true),
    });
    at = nameEnd + data.getUint16(at + 30, true) + data.getUint16(at + 32, true);
  }

  // macOS adds a folder with files of the same names
  const found = [...files.keys()].filter((n) => /(^|\/)eye\.json$/.test(n) && !n.startsWith("__MACOSX/"));
  if (!found.length) throw new Error("it has no eye.json");
  if (found.length > 1) throw new Error("it has more than one set");
  const folder = found[0].slice(0, -"eye.json".length);

  return async (name) => {
    const file = files.get(folder + name);
    if (!file) throw new Error(`${name} isn't in the zip`);
    if (file.encrypted) throw new Error("the zip has a password");
    if (file.method !== 0 && file.method !== 8) throw new Error(`${name} is compressed in a way that isn't supported`);
    const damaged = () => new Error(`${name} is damaged`);
    if (file.at + 30 > zip.length || data.getUint32(file.at, true) !== 0x04034b50) throw damaged();
    const start = file.at + 30 + data.getUint16(file.at + 26, true) + data.getUint16(file.at + 28, true);
    let bytes = zip.subarray(start, start + file.size);
    if (file.method === 8) bytes = await inflate([bytes], "deflate-raw").catch(() => { throw damaged(); });
    if (crc32(bytes) !== file.crc) throw damaged();
    return bytes;
  };
}

// A zip of a set's folder (Uint8Array) as a .eye file
export async function zipToEye(zip) {
  return packEye(await readSet(openZip(zip)));
}
