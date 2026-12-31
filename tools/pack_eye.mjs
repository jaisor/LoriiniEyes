// Packs eye sets' folders into the .eye files the device reads (docs/EYE_SETS.md, "The .eye file"):
//
//   node tools/pack_eye.mjs eyes/peridot      writes eyes/peridot.eye, to upload
//   node tools/pack_eye.mjs --built-in        writes a .eyez for each folder of eyes/, for the firmware to embed, and
//                                             a .png of it, for the README
//
// The packing is in eye-preview/pack.js, which the device's Eyes page uses too. The checks and the lid edges are
// the preview's own (buildEye), so a set that works there works here.
import { readFileSync, readdirSync, writeFileSync } from "node:fs";
import { basename, dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { deflateRawSync } from "node:zlib";
import { HEADER_BYTES, packEye, readSet } from "./eye-preview/pack.js";
import { preview } from "./preview_png.mjs";

export const readFolder = (folder) => readSet((name) => readFileSync(join(folder, name)));

// The header stays readable, the rest is compressed: src/sets/BuiltIn.cpp
function compress(file) {
  return Buffer.concat([file.subarray(0, HEADER_BYTES), deflateRawSync(file.subarray(HEADER_BYTES), { level: 9 })]);
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2), builtIn = args[0] === "--built-in", folders = builtIn ? args.slice(1) : args;
  if (builtIn && !folders.length) {
    const eyes = join(dirname(fileURLToPath(import.meta.url)), "..", "eyes");
    folders.push(...readdirSync(eyes, { withFileTypes: true }).filter((e) => e.isDirectory()).map((e) => join(eyes, e.name)));
  }
  if (!folders.length) {
    console.error("Usage: node tools/pack_eye.mjs <a set's folder>..., or --built-in for those of the firmware");
    process.exit(1);
  }
  for (const folder of folders.map((f) => resolve(f))) {
    const set = await readFolder(folder), eye = packEye(set), file = builtIn ? compress(eye) : eye;
    const out = join(dirname(folder), basename(folder) + (builtIn ? ".eyez" : ".eye"));
    writeFileSync(out, file);
    if (builtIn) writeFileSync(join(dirname(folder), basename(folder) + ".png"), preview(set));
    console.log(`${out}: ${file.length} bytes`);
  }
}
