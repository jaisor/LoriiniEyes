// Makes an online catalog of eye sets, as the device reads it (docs/EYE_SETS.md, "The catalog"):
//
//   node tools/make_catalog.mjs <folder to write> <a set's folder>...
//
// Writes catalog.json and, for each set, the .eye file and a preview. Publish the folder as it is. The sets'
// eye.json have to say who made them and under which license, as this gives them to everyone.
import { createHash } from "node:crypto";
import { mkdirSync, writeFileSync } from "node:fs";
import { basename, join, resolve } from "node:path";
import { crc32, deflateSync } from "node:zlib";
import { SIZE, drawEye } from "./eye-preview/eye.js";
import { packEye } from "./eye-preview/pack.js";
import { readFolder } from "./pack_eye.mjs";

const VERSION = 1;          // Of the catalog; CATALOG_VERSION in src/sets/EyeSets.cpp
const PREVIEW = SIZE / 2;

function png(width, height, rgba) {
  const raw = Buffer.alloc(height * (width * 4 + 1));
  for (let y = 0; y < height; y++) rgba.copy(raw, y * (width * 4 + 1) + 1, y * width * 4, (y + 1) * width * 4);
  const chunk = (type, data) => {
    const body = Buffer.concat([Buffer.from(type, "latin1"), data]), out = Buffer.alloc(body.length + 8);
    out.writeUInt32BE(data.length, 0);
    body.copy(out, 4);
    out.writeUInt32BE(crc32(body), body.length + 4);
    return out;
  };
  const header = Buffer.alloc(13);
  header.writeUInt32BE(width, 0);
  header.writeUInt32BE(height, 4);
  header.set([8, 6], 8);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", header),
    chunk("IDAT", deflateSync(raw, { level: 9 })), chunk("IEND", Buffer.alloc(0))]);
}

// The eye at half the size, looking a little to the side, round
function preview(eye) {
  const frame = new Uint16Array(SIZE * SIZE), out = Buffer.alloc(PREVIEW * PREVIEW * 4);
  drawEye(eye, { x: eye.config.gaze.x * 0.2, y: 0, upper: 0, lower: 0, pupil: 0.4 }, false, frame);
  for (let y = 0; y < PREVIEW; y++) {
    for (let x = 0; x < PREVIEW; x++) {
      const sum = [0, 0, 0];
      let inside = 0;
      for (const [dx, dy] of [[0, 0], [1, 0], [0, 1], [1, 1]]) {
        const c = frame[(y * 2 + dy) * SIZE + x * 2 + dx];
        [(c >> 11) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31].forEach((v, i) => (sum[i] += v / 4));
        if (Math.hypot(x * 2 + dx + 0.5 - SIZE / 2, y * 2 + dy + 0.5 - SIZE / 2) <= SIZE / 2) inside++;
      }
      out.set([...sum.map(Math.round), inside * 255 / 4], (y * PREVIEW + x) * 4);
    }
  }
  return png(PREVIEW, PREVIEW, out);
}

const [folder, ...sets] = process.argv.slice(2);
if (!sets.length) {
  console.error("Usage: node tools/make_catalog.mjs <folder to write> <a set's folder>...");
  process.exit(1);
}
const catalog = { version: VERSION, sets: [] };
const files = [];
for (const set of sets) {
  const id = basename(resolve(set)), eye = await readFolder(set), { name, author, license } = eye.config;
  if (!/^[a-z0-9_-]{1,31}$/.test(id) || id === "built-in") throw new Error(`"${id}": a set's folder is named with a-z, 0-9, - and _`);
  if (!name || !author || !license) throw new Error(`${id}: eye.json needs a name, an author and a license to be published`);
  const file = Buffer.from(packEye(eye));
  files.push([`${id}.eye`, file], [`${id}.png`, preview(eye)]);
  catalog.sets.push({
    id, name, author, license, format: file.readUInt16LE(4), size: file.length,
    sha256: createHash("sha256").update(file).digest("hex"), file: `${id}.eye`, preview: `${id}.png`,
  });
}
mkdirSync(folder, { recursive: true });
for (const [name, data] of files) writeFileSync(join(folder, name), data);
writeFileSync(join(folder, "catalog.json"), JSON.stringify(catalog, null, 2) + "\n");
console.log(`${join(folder, "catalog.json")}: ${catalog.sets.length} sets`);
