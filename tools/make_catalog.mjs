// Makes an online catalog of eye sets, as the device reads it (docs/EYE_SETS.md, "The catalog"):
//
//   node tools/make_catalog.mjs <folder to write> <a set's folder>...
//
// Writes catalog.json and, for each set, the .eye file and a preview. Publish the folder as it is. The sets'
// eye.json have to say who made them and under which license, as this gives them to everyone.
import { createHash } from "node:crypto";
import { mkdirSync, writeFileSync } from "node:fs";
import { basename, join, resolve } from "node:path";
import { packEye } from "./eye-preview/pack.js";
import { readFolder } from "./pack_eye.mjs";
import { preview } from "./preview_png.mjs";

const VERSION = 1;          // Of the catalog; CATALOG_VERSION in src/sets/EyeSets.cpp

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
