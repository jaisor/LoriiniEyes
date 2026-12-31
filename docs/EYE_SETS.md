# Eye sets

How an eye is made up, how its artwork is laid out, and how it is packed for the device. The device and the desktop
preview draw the same picture.

## Try it

```bash
python -m http.server 8321 --bind 127.0.0.1
```

in the repository, then open <http://localhost:8321/tools/eye-preview/>. `?set=<name>` shows another folder of
`eyes/`, and **Open a set's folder** loads one from anywhere.

[tools/eye-preview/eye.js](../tools/eye-preview/eye.js) draws like the firmware does: 16-bit color, integer math,
lookup tables. [src/eyes/EyeRenderer.cpp](../src/eyes/EyeRenderer.cpp) is the same in C++, pixel for pixel.

## Layers

Back to front:

1. **Eyeball** - a picture larger than the display, which moves with the gaze. A lookup table rounds it, so the iris
   narrows towards the sides as on a sphere.
2. **Pupil** - drawn by the code on the eyeball, from a slit to a circle.
3. **Highlight** - follows the gaze only a little, and is on the same side in both eyes. How strong it is, down to
   none, is a setting on the device (**Glare on the eyes**), as a lens in front of the displays has its own glare.
4. **Lids** - one picture with the eye open and one with it closed. The edge slides between the two, and the closed
   picture's skin moves with it. Any opening is possible, not only the drawn ones.
5. **Lashes** - straight strips, bent along the moving edges.

## A set's folder

The art is the eye on the viewer's left, with the nose to its right. The other eye is its mirror image. Gaze is as
the viewer sees it, so both pupils go the same way. [eyes/peridot](../eyes/peridot) is an example, without
lashes.

| Picture | Size | |
|---|---|---|
| `open` | 240x240 | Skin around the open eye. The opening is transparent, and its outline is where the open lids end, so no lashes in it. |
| `closed` | 240x240 | The same skin with the eye closed, lined up with `open`, nothing transparent |
| `eyeball` | about 360x280 | Iris in the middle and the white around it, without pupil, highlight or shadow |
| `highlight` | about 48x48 | Optional, transparent around it |
| `lashes_upper`, `lashes_lower` | 240 wide | Optional. Lashes on a level lid edge, transparent around them |

`eye.json`:

| Key | |
|---|---|
| `eyeball.radius` | Of the sphere, in pixels: larger is flatter |
| `gaze.x`, `gaze.y` | How far the eye can turn, in pixels |
| `pupil.width`, `pupil.height` | Smallest and largest, in pixels |
| `pupil.taper` | How pointed the ends are: 0.5 is an ellipse, 1 a pointed slit |
| `highlight.x`, `.y`, `.follow` | Its center on the display, and how much of the gaze it follows (0 to 1) |
| `lids.closedLine` | Points along the line where the closed lids meet in `closed`, left to right, corner to corner |
| `lids.feather` | Pixels over which `open` and `closed` fade into each other past the open edge |
| `lids.shadow` | Height of the upper lid's shadow on the eye, in pixels |
| `lids.follow` | How far the upper lid closes when looking all the way down (0 to 1) |
| `lashes.*.root` | The row of the strip that sits on the lid's edge |

The preview says so when the eyeball picture is too small for the gaze range.

## The .eye file

```bash
node tools/pack_eye.mjs eyes/peridot
```

checks a set's folder and packs it into one file, `eyes/peridot.eye` here: settings, pictures as RGB565 with separate
alpha, the lid edges as a table, and a checksum. The layout is at the top of
[src/eyes/EyeSet.h](../src/eyes/EyeSet.h). This one comes to 518KB, so about 19 such sets fit on the device. Upload it on
the Eyes page, where it gets the file's name.

The packing is in [tools/eye-preview/pack.js](../tools/eye-preview/pack.js), which the device serves to its Eyes page too.

## A zip for the custom set

The Eyes page also takes a zip of a set's folder: `eye.json` and the pictures it names, in a folder or not. The browser
packs it, so the device only ever gets a `.eye` file, and it becomes the set `custom`, in place of the one before.
Pictures have to be PNGs as RGB or RGBA with 8 bits per channel, not interlaced. The browser has to be from 2023 or later.

## Built-in sets

The sets in `eyes/` are in the firmware, compressed to 55 to 170KB each:

```bash
node tools/pack_eye.mjs --built-in
```

writes `eyes/<name>.eyez`: the header as it is, the rest as raw deflate. It also draws `eyes/<name>.png`, for the README. These are in the repository, so building doesn't
need Node.js: pack them again after changing the art or `eye.json`. To build in another set, put its folder in `eyes/`, pack them,
and add it to `board_build.embed_files` (platformio.ini), to [src/sets/BuiltIn.cpp](../src/sets/BuiltIn.cpp) and to the
table in the [README](../README.md#eye-sets).

## On the device

- Sets are files in LittleFS, `/sets/<id>.eye`, and the built-in ones are in the firmware. The id is the file's name:
  `a-z`, `0-9`, `-` and `_`, up to 31 characters.
- A file with a built-in set's id takes its place, and deleting it brings the built-in one back. The id `built-in`, from
  when there was only one, stands for peridot.
- A file is checked whole in PSRAM before it is saved or shown. The set that shows stays until the next one is ready,
  and when there is something wrong with that, the Eyes page says what.
- Saving one takes a few seconds, in which the eyes can stutter a little: writing to flash holds up everything else.
- Drawing goes strip by strip into internal RAM, one strip being sent while the next is drawn, without full
  framebuffers. Each eye has a task on a core of its own.
- 33 frames a second. When nothing moves, nothing is drawn, and otherwise only the rows that can change are sent.
- When and where to look, and when to blink, is in the firmware
  ([src/eyes/EyeMotion.cpp](../src/eyes/EyeMotion.cpp)), as is falling asleep
  ([src/eyes/EyeSleep.cpp](../src/eyes/EyeSleep.cpp)). A set only sets limits, and never contains code.

## The catalog

**Get more eye sets** on the Eyes page reads `catalog.json` from the **Catalog address** setting. Files are next to it,
so any static web server with HTTPS does. The device checks the server's certificate, but not whether it has
expired: the TLS library that comes with Arduino leaves dates out.

```bash
node tools/make_catalog.mjs <folder to publish> eyes/peridot eyes/amber
```

writes it, with a `.eye` file and a preview for each set. A set needs an `author` and a `license` in its `eye.json` for
that, as publishing gives it to everyone.

```json
{ "version": 1, "sets": [ { "id": "peridot", "name": "Peridot", "author": "...", "license": "...", "format": 1,
  "size": 509248, "sha256": "...", "file": "peridot.eye", "preview": "peridot.png" } ] }
```

`format` is the version of the `.eye` file: a device that doesn't know it says that the set needs a newer firmware. A
download is only installed when its size and checksum are the catalog's and the file is a valid set.
