// Packs an eye set's folder into the .eye file the device reads (docs/EYE_SETS.md, "The .eye file"):
//
//   node tools/pack_eye.mjs eyes/cat            writes eyes/cat.eye
//
// The checks and the lid edges are the preview's own (buildEye), so a set that works there works here.
import { readFileSync, writeFileSync } from "node:fs";
import { basename, dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { inflateSync, crc32 } from "node:zlib";
import { SIZE, buildEye } from "./eye-preview/eye.js";

const VERSION = 1;
const HEADER_BYTES = 160;   // eye_header_t in src/eyes/EyeSet.h

// A PNG as ImageData: 8 bits per channel RGB or RGBA, not interlaced, which is what drawing programs save
export function readPng(file) {
  const png = readFileSync(file);
  if (png.readUInt32BE(0) !== 0x89504e47) throw new Error(`${file} isn't a PNG`);
  const width = png.readUInt32BE(16), height = png.readUInt32BE(20);
  const channels = { 2: 3, 6: 4 }[png[25]];
  if (png[24] !== 8 || !channels || png[28]) {
    throw new Error(`${file}: save it as RGB or RGBA with 8 bits per channel, not interlaced`);
  }
  const parts = [];
  for (let at = 8; at < png.length; at += 12 + png.readUInt32BE(at)) {
    if (png.toString("latin1", at + 4, at + 8) === "IDAT") parts.push(png.subarray(at + 8, at + 8 + png.readUInt32BE(at)));
  }
  const raw = inflateSync(Buffer.concat(parts)), stride = width * channels;
  const data = new Uint8ClampedArray(width * height * 4).fill(255);
  let above = new Uint8Array(stride);
  for (let y = 0; y < height; y++) {
    const filter = raw[y * (stride + 1)], row = Uint8Array.from(raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1)));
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

export function readSet(folder) {
  const config = JSON.parse(readFileSync(join(folder, "eye.json"), "utf8"));
  const names = {
    open: config.lids.open, closed: config.lids.closed, eyeball: config.eyeball.image,
    highlight: config.highlight?.image, upper: config.lashes?.upper?.image, lower: config.lashes?.lower?.image,
  };
  const images = {};
  for (const [key, name] of Object.entries(names)) {
    if (name) images[key] = readPng(join(folder, name));
  }
  return buildEye(config, images);
}

function text(value, bytes) {
  const out = Buffer.alloc(bytes);   // Ends in a zero, and never within a character
  let used = 0;
  for (const c of value ?? "") {
    const part = Buffer.from(c);
    if (used + part.length >= bytes) break;
    used += part.copy(out, used);
  }
  return out;
}

export function packEye(eye) {
  const { config, eyeball, highlight, upper, lower } = eye;
  for (const strip of [upper, lower]) {
    if (strip && strip.w !== SIZE) throw new Error(`The lashes are ${strip.w} wide, they have to be ${SIZE}`);
  }
  const header = Buffer.alloc(HEADER_BYTES);
  let at = 16;   // After the magic, version, header size, file size and checksum, filled in last
  const u16 = (...values) => { for (const v of values) at = header.writeUInt16LE(Math.round(v), at); };
  const i16 = (...values) => { for (const v of values) at = header.writeInt16LE(Math.round(v), at); };
  const f32 = (...values) => { for (const v of values) at = header.writeFloatLE(v, at); };
  at += text(config.name, 32).copy(header, at);
  at += text(config.author, 32).copy(header, at);
  f32(config.eyeball.radius, ...config.pupil.width, ...config.pupil.height, config.pupil.taper,
    config.highlight?.x ?? 0, config.highlight?.y ?? 0, config.highlight?.follow ?? 0, config.lids.follow);
  u16(eyeball.w, eyeball.h, config.gaze.x, config.gaze.y, eye.pupilColor, config.lids.feather, config.lids.shadow,
    highlight?.w ?? 0, highlight?.h ?? 0, upper?.h ?? 0, lower?.h ?? 0);
  i16(upper?.root ?? 0, lower?.root ?? 0);
  if (at > HEADER_BYTES) throw new Error("The header doesn't fit");

  const layers = [highlight, upper, lower].filter(Boolean);
  const parts = [eye.upperOpen, eye.lowerOpen, eye.closedLine, eye.open, eye.closed, eyeball.color,
    ...layers.map((l) => l.color), ...layers.map((l) => l.alpha)];
  const file = Buffer.concat([header, ...parts.map((p) => Buffer.from(p.buffer, p.byteOffset, p.byteLength))]);
  file.write("LEYE", 0, "latin1");
  file.writeUInt16LE(VERSION, 4);
  file.writeUInt16LE(HEADER_BYTES, 6);
  file.writeUInt32LE(file.length, 8);
  file.writeUInt32LE(crc32(file.subarray(16)), 12);
  return file;
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const folder = process.argv[2] && resolve(process.argv[2]);
  if (!folder) {
    console.error("Usage: node tools/pack_eye.mjs <a set's folder>");
    process.exit(1);
  }
  const out = join(dirname(folder), `${basename(folder)}.eye`), file = packEye(readSet(folder));
  writeFileSync(out, file);
  console.log(`${out}: ${file.length} bytes`);
}
