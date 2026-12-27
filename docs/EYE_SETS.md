# Eye sets

How an eye is made up, how its artwork is laid out, and how it will be bundled for the device. The design is
agreed and works in the desktop preview. Nothing of it runs on the device yet, so sizes and rules can still change
in milestone 2, once it is measured there and tried with real artwork.

## Try it

```bash
python -m http.server 8321 --bind 127.0.0.1
```

in the repository, then open <http://localhost:8321/tools/eye-preview/>. `?set=<name>` shows another folder of
`eyes/`, and **Open a set's folder** loads one from anywhere.

[tools/eye-preview/eye.js](../tools/eye-preview/eye.js) draws like the firmware is meant to: 16-bit color, integer
math, lookup tables. What it can't tell is how fast that is on an ESP32-S3.

## Layers

Back to front:

1. **Eyeball** - a picture larger than the display, which moves with the gaze. A lookup table rounds it, so the iris
   narrows towards the sides as on a sphere.
2. **Pupil** - drawn by the code on the eyeball, from a slit to a circle.
3. **Highlight** - follows the gaze only a little, and is on the same side in both eyes.
4. **Lids** - one picture with the eye open and one with it closed. The edge slides between the two, and the closed
   picture's skin moves with it. Any opening is possible, not only the drawn ones.
5. **Lashes** - straight strips, bent along the moving edges.

## A set's folder

The art is the eye on the viewer's left, with the nose to its right. The other eye is its mirror image. Gaze is as
the viewer sees it, so both pupils go the same way. [eyes/cat](../eyes/cat) is a complete example; its art is a
placeholder drawn by [tools/make_cat_eye.py](../tools/make_cat_eye.py).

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

## On the device

*Proposed*, for milestones 2 and 5:

- A converter packs the folder into one `.eye` file: version, settings, pictures as RGB565 with separate alpha, lid
  edges as a table, checksum. One file is one download, so there are no half-installed sets.
- It is loaded from LittleFS into PSRAM when selected. The built-in set is the same kind of file inside the
  firmware, so there is one loader.
- The placeholder comes to 481KB uncompressed, so about 21 such sets fit.
- When and where to look, and when to blink, stays in the firmware. A set only sets limits, and never contains code.
- Drawing goes strip by strip into internal RAM, one strip being sent while the next is drawn, without full
  framebuffers.
