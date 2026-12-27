# Eye sets

How to draw an eye set, and how it will get onto the device.

The first part, up to [Try it](#try-it), is written so that it can be handed on its own to whoever draws a set, a person
or an LLM. It describes what [tools/eye-preview/eye.js](../tools/eye-preview/eye.js) does, so the two change together.

The design is agreed and works in the desktop preview, with three sets. Nothing of it runs on the device yet, so sizes
and rules can still change in milestone 2, once it is measured there.

## What a set is

A pair of eyes on two round displays of 240x240 pixels, one eye on each. A set is a folder with five to seven PNG
pictures and an `eye.json`. The device animates the pictures: the eye looks around, the pupil opens and narrows, the
lids blink. So nothing that moves is drawn into another picture, and there are no animation frames to draw.

Only **one eye** is drawn: the one on the **viewer's left**, so the nose is to the **right** of the picture. The other
eye is its mirror image. Only the circle inside each 240x240 picture is visible, not the corners.

Back to front:

1. **Eyeball** - a picture larger than the display, which moves with the gaze. It is rounded like a sphere when drawn, so
   the iris narrows towards the sides. Draw it flat, without that distortion.
2. **Pupil** - drawn by the device in the middle of the eyeball picture, from a slit to a circle.
3. **Highlight** - follows the gaze only a little. It isn't mirrored: the light comes from the same side in both eyes.
4. **Lids** - one picture with the eye open and one with it closed. The lids' edges slide between the two, and the closed
   picture's skin moves with them. Any opening is possible, so no half-closed pictures are needed.
5. **Lashes** - straight strips, bent along the moving edges.

**Expressions** (happy, sad, angry, startled, excited, tired, suspicious, curious, shy) come from the device too, and
work with every set: they move the lids and the pupil. The upper lid's edge can slant, and the lower lid can be pushed
up until it is level or an arch. For a set this means:

- Draw `open` as **wide open** as the eye ever gets, and with a neutral look. The lids only ever close from there.
- Leave angry or sad brows and slanted lids out of the pictures, unless the character always looks like that.

## The pictures

All are PNGs. The device shows 16-bit color (5 bits red, 6 green, 5 blue), so very soft gradients show bands; a little
texture hides them.

| Picture | Size | |
|---|---|---|
| `open` | exactly 240x240 | Skin around the open eye, with the opening transparent |
| `closed` | exactly 240x240 | The same skin with the eye closed, opaque everywhere |
| `eyeball` | larger than the display, [see below](#size-of-the-eyeball) | Iris exactly in the middle and the white around it, opaque |
| `highlight` | about 48x48 | Optional. The reflection, transparent around it |
| `lashes_upper`, `lashes_lower` | exactly 240 wide, up to about 40 high | Optional. Lashes on a level lid edge, transparent around them |

**`open`**

- The opening is one single hole: from top to bottom, each column goes from skin to transparent to skin once. It may
  reach the display's edge, as in a round eye without visible skin.
- The hole's outline is where the open lids end. The edge may be smooth (antialiased, about a pixel), but not blurred:
  the lid ends where the picture is half transparent.
- No lashes, and nothing of the eye, in it.

**`closed`**

- Lined up with `open`: further from the opening than `lids.feather`, the two look the same.
- Across the opening it shows the closed lids: the upper lid's skin down to the line where the lids meet, the lower
  lid's below it. Shade them as if over a ball, and draw the line itself as a dark crease.
- The line lies inside the opening of `open` and ends in its corners. Usually it is in the lower half, as the upper lid
  moves more. `lids.closedLine` describes it.
- Skin has to go on well below the line, as a smile pushes it up over the eye.

**`eyeball`**

- No pupil, no highlight, no shadow from the lids and no shading towards the edge of the ball. The iris goes on under the
  pupil, up to its middle.
- The largest pupil has to fit in the iris.

**`lashes_upper`, `lashes_lower`**

- Drawn along a straight, level edge at the row `root`, over the full width: column 0 of the strip is column 0 of the
  display. Transparent where there is no opening below or above them.
- They may point up or down. Upper lashes over the skin have the `root` near the bottom of the strip, ones that hang over
  the eye near the top.

### Size of the eyeball

It has to reach past the display's edge at any gaze. With `R` as `eyeball.radius` and an opening that reaches the
display's edge, the smallest size is

- width: 2 x (R x asin(120 / R) + `gaze.x`)
- height: 2 x (R x asin(120 / R) + `gaze.y`)

with asin in radians:

| `eyeball.radius` | R x asin(120 / R) | Smallest with a gaze of 40, 20 |
|---|---|---|
| 125 | 161 | 402x362 |
| 135 | 148 | 376x336 |
| 150 | 140 | 360x320 |
| 175 | 133 | 346x306 |
| 200 | 129 | 338x298 |

With a smaller, almond-shaped opening the parts further out are never seen, and 360x280 is enough at a radius of 125 to
135. Larger than needed only costs memory.

## eye.json

Complete, for a cat's eye:

```json
{
  "name": "Amber Tabby",
  "author": "Who drew it",
  "eyeball": { "image": "eyeball.png", "radius": 135 },
  "gaze": { "x": 40, "y": 20 },
  "pupil": { "color": "#060403", "width": [6, 75], "height": [138, 158], "taper": 0.88 },
  "highlight": { "image": "highlight.png", "x": 82, "y": 83, "follow": 0.15 },
  "lids": {
    "open": "open.png",
    "closed": "closed.png",
    "closedLine": [[16, 113], [64, 139], [112, 153], [160, 154], [224, 135]],
    "feather": 12,
    "shadow": 14,
    "follow": 0.32
  },
  "lashes": {
    "upper": { "image": "lashes_upper.png", "root": 32 },
    "lower": { "image": "lashes_lower.png", "root": 3 }
  }
}
```

Everything is required except `author`, `highlight` and `lashes`. For a set with only upper or only lower lashes, leave
out the other one. Distances are in pixels, and positions count from the top left corner of the display.

| Key | |
|---|---|
| `name` | Shown to the user |
| `eyeball.radius` | Of the sphere. More than 120, or the display's edge stays black. 125 is strongly rounded, 200 almost flat |
| `gaze.x`, `gaze.y` | How far the eye turns to each side, and up and down. 40 and 20 suit most |
| `pupil.color` | `#rrggbb` |
| `pupil.width`, `pupil.height` | `[smallest, largest]`. The same numbers in both make a round pupil |
| `pupil.taper` | How pointed the upper and lower ends are: 0.5 is a circle or ellipse, 1 a pointed slit |
| `highlight.x`, `.y` | Where the middle of its picture is on the display, when looking straight ahead |
| `highlight.follow` | How much of the gaze it follows, 0 to 1 |
| `lids.closedLine` | Points `[x, y]` on the line where the lids meet in `closed`, from left to right, corner to corner. At least two; a smooth curve goes through them |
| `lids.feather` | Pixels over which `open` and `closed` fade into each other past the open edge. About 10 |
| `lids.shadow` | Height of the upper lid's shadow on the eye, 0 for none |
| `lids.follow` | How far the upper lid closes when looking all the way down, 0 to 1. 0 for a round eye without skin |
| `lashes.*.root` | The row of the strip that sits on the lid's edge, counted from 0 at its top |

## The finished set

- The folder's name is short, in lowercase letters, digits and hyphens: `amber-tabby`.
- Sets are handed over as a ZIP with that one folder in it (`amber-tabby/eye.json`, `amber-tabby/open.png`, ...), and
  nothing but the pictures and `eye.json`.

Before handing it over, check:

- [ ] `open` and `closed` are 240x240, the lash strips 240 wide.
- [ ] `open` has one hole, with nothing left standing in it. `closed` and `eyeball` have no transparent pixels.
- [ ] `open` and `closed`, laid over each other, only differ visibly in the opening and just around it.
- [ ] `closedLine` lies on the drawn crease, and its ends in the corners of the opening.
- [ ] The iris is in the exact middle of `eyeball`, without pupil and highlight, and the picture is large enough.
- [ ] The nose is to the right.
- [ ] Every file named in `eye.json` is there, spelled the same.

## Try it

```bash
python -m http.server 8321 --bind 127.0.0.1
```

in the repository, then open <http://localhost:8321/tools/eye-preview/>. `?set=<name>` shows another folder of `eyes/`,
and **Open a set's folder** loads one from anywhere, unzipped. Look at a slow blink, all the expressions, and the gaze in
every corner. The preview says so when a picture is missing, has the wrong size, or the eyeball is too small.

| Set | |
|---|---|
| [`amber-tabby`](../eyes/amber-tabby) | Cat with an almond-shaped opening, fur and lashes that point away from the eye |
| [`azure`](../eyes/azure) | Round eye that fills the display: smooth lids, no lashes, no shadow |
| [`cat`](../eyes/cat) | Placeholder drawn by [tools/make_cat_eye.py](../tools/make_cat_eye.py), lashes that hang over the eye |

[tools/eye-preview/eye.js](../tools/eye-preview/eye.js) draws like the firmware is meant to: 16-bit color, integer
math, lookup tables. [tools/eye-preview/motion.js](../tools/eye-preview/motion.js) moves the eyes: where they look, when
they blink, and their expressions. What the preview can't tell is how fast that is on an ESP32-S3.

## On the device

For milestones 2 and 5. Decided: sets are uploaded as the ZIP described above. *Proposed*:

- The ZIP is packed into one `.eye` file: version, settings, pictures as RGB565 with separate alpha, lid edges as a
  table, checksum. One file is one download, so there are no half-installed sets, and the device has no PNGs to decode.
- The packing is done by the browser, on the upload page, with the same code as the preview. The set built into the
  firmware is packed by a converter on the computer.
- It is loaded from LittleFS into PSRAM when selected. The built-in set is the same kind of file inside the firmware, so
  there is one loader.
- The three sets come to 479 to 509KB each uncompressed, so about 20 fit.
- When and where to look, when to blink, and the expressions stay in the firmware. A set only sets limits, and never
  contains code.
- Drawing goes strip by strip into internal RAM, one strip being sent while the next is drawn, without full framebuffers.
