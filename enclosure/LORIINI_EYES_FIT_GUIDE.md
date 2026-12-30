# LoriiniEyes fit guide

Instructions for an agent that designs a new 3D-printed figure (an animal, a robot, anything with two eyes) that takes the LoriiniEyes electronics.

**The lenses, the displays and the microphones must fit exactly as described here. Everything else is free:** the shape, the style, where the ESP32-S3 goes and how the figure is closed.

You do not need to redesign the mounts. They are solids in `step/`: place them, add some, cut others, then run `check_model.py`.

![The eye cut in half, and the example head from behind](overview.png)

## 1. The parts

| Part | Per figure | Size (mm) |
|---|---|---|
| Lens: PATIKIL flat convex, clear | 2 | 33 diameter, 8 high, rim 2.3 thick |
| Display: Teyleten Robot 1.28" round GC9A01, 240 × 240, 7-pin header | 2 | board 38.1 diameter with a tab to 26.45 from the centre, 1.6 thick; glass 35.6 diameter, 1.6 thick; pins reach 9.9 behind the front of the board |
| Spring clip: printed, `stl/eye_spring_clip.stl` | 2 | fits the groove in the socket |
| Microphone: INMP441 module, round, **without header pins** (wires soldered on) | 2 | 14.2 × 13.8, board 1.0 thick, 1.7 with the chip |
| ESP32-S3 DevKitC-1 (N16R8), 2 × 22 pins | 1 | allow 28 × 70, and 8 high if soldered or 15 in sockets |

How an eye goes together, all from behind: lens (dome first), display (glass against the lens), clip. The clip springs into a groove and presses the display and the lens against a 45° seat. No glue or screws.

## 2. The files

All in millimetres. Every eye file shares one frame and every microphone file shares another, so one placement per eye and one per microphone positions everything.

| File in `step/` | What to do with it |
|---|---|
| `eye_socket_add` | **Add.** Block round the eye. Too long at the front on purpose: trim it to the figure's outer shape first |
| `eye_socket_cut` | **Cut**, after all additions. Seat, groove, pin pocket, and the opening in front |
| `eye_insertion_path` | Must stay empty: the way in from behind, 45 mm long |
| `mic_slot_add` | **Add**, trimmed to the outer shape like the eye block |
| `mic_slot_cut` | **Cut**, after all additions. Slot, sound hole, opening for the chip and wires |
| `mic_slot_stop_add` | **Add to the other half**, trimmed the same way. Closes the slot |
| `ref_lens`, `ref_display`, `ref_mic` | The real parts, in their seated position. For checks and pictures only |
| `eye_spring_clip` | The clip, as it is printed. Do not change it |
| `eye_assembly`, `mic_assembly` | Everything in place, to look at |
| `eye_socket_test`, `mic_slot_test` | Small test prints (also in `stl/`) |

Also here: `check_model.py` (the fit check), `build_compat_parts.py` (source of the STEP files, with every dimension), and `example/` (a complete worked example that passes the check).

## 3. The two frames

**Eye frame**
- Origin: on the eye's axis, at the ledge in front of the display board.
- **Z**: out of the face, along the direction the eye looks.
- **X**: up. The display's pins are on the -X side, so they end up at the bottom.
- **Y** = Z × X.

**Microphone frame**
- Origin: on the parting face, in the middle of the slot.
- **X**: from the parting face into the half that has the slot.
- **Z**: out through the wall, the direction the microphone listens.
- **Y** = Z × X.

Both frames are right-handed. Use rotation and translation only: **never scale or mirror these solids.** If the figure is resized, resize it first and place the mounts afterwards. For the second eye, make a second placement instead of a mirror copy.

"Left" and "right" are the figure's own sides. Its left eye is on the viewer's right.

## 4. Rules for placing them

**Eyes**
- Both sockets are in the same half of the head, whole, and open to the back. The parting face is behind them.
- Distance between the two origins: at least **43 mm** if the eyes look parallel. If they turn outwards, the backs come closer together, so allow more. The cat has 46.7 mm with 37° between the eyes; the example has 53.9 mm with 30°.
- The outer surface must be far enough forward, measured along Z from the origin:
  - at least **5.5 mm** everywhere within 17 mm of the axis, or the lens seat has gaps
  - at least **4.7 mm** in front of the pin tab (X from -27.2 to -20, Y ±13), or the pocket breaks through
- On a curved face the edges fall away, so the origin has to go deeper. The example's radius is 62 mm and its origins are 12 mm under the surface. If the face is too small or too curved, build up a ring, eyelids or a brow round the eye rather than changing the socket.
- The lens dome reaches Z = 9.0. The opening is 28.6 mm wide and flares from Z = 7. Eyelids may cover up to about 5 % of it.
- The socket reaches back to Z = -7.7, the pin tips to -10.5, and plugs need about 14 mm more. Keep that space free in the other half as well.

**Microphones**
- One on each side of the head, facing **left and right** in opposite directions, at the same height. This is what lets the figure hear where a sound comes from.
- The slot opens at the parting face and runs 14.75 mm into the half. The other half closes it, so the board cannot slide out.
- Put the origin **2 to 7 mm** under the outer surface, measured at the sound hole (X = 7.4). That is the length of the sound hole; shorter is better.
- Nothing may cover the 2.5 mm sound hole: no fur texture, ear or arm against it.
- Distance between them: 20 to 300 mm. **Tell the user the real distance**, because it has to be entered in the web page under Sound, "Distance between the microphones". The check prints it.

**ESP32-S3 (free)**
- Anywhere in the head, body or base: 28 × 70 mm, and 8 mm high (wires soldered) or 15 mm (in sockets).
- Leave at least 3 mm under the board for wires and solder, and a way for wires from the eyes and microphones: a hole of about 12 mm if the board is in another part.
- Leave a way out for the USB cable at the short edge with the connectors, with about 20 mm for the plug. The antenna is at the other short edge: keep metal away from it.
- Mounting on the strip board used in the cat (44.45 × 60.96 × 1.6 mm): four posts, 39.5 × 48.3 mm apart, 5 mm diameter, with 1.7 mm holes 8 mm deep for M2 × 8 screws. This spacing was measured from photos: check it on the real board.

## 5. Steps

1. **Ask the user** only what you cannot decide: what the figure is, its rough size, and where the board and the USB cable should go. A head of about 125 mm wide fits comfortably; under about 100 mm is hard.
2. **Make the outer shape as a full solid** and keep a copy: it trims the blocks in step 5.
3. **Hollow it** (walls about 3 mm) and **split it** into two halves behind the eyes.
4. **Choose the placements:** an origin and two directions for each eye and microphone. Write them to a JSON file as `check_model.py` describes.
5. **Add:** for each eye, `eye_socket_add` ∩ outer shape, joined to the half with the sockets. The same for `mic_slot_add`, and for `mic_slot_stop_add` on the other half.
6. **Cut:** `eye_socket_cut` and `mic_slot_cut`. All cuts come after all additions, or one eye's block fills the other's socket.
7. **Add the rest:** board mount, cable ways, pins or screws to hold the halves together.
8. **Run the check** and fix the placements until it says `ALL PASS`:

   ```
   pip install build123d trimesh manifold3d rtree
   python check_model.py face.stl placements.json back.stl
   ```
   It reads STL and STEP, with both halves in their closed position. Run it again after every change, and on the final files.
9. **Export** the parts, plus `stl/eye_spring_clip.stl` (two needed).

If a check fails, move the eye or change the figure. Do not change the seat, groove, clip or slot: those sizes are the ones that were printed.

**In SolidCraft:** `file.insert_step` with `link: false` and `matrix` (row by row: the frame's X, Y and Z directions as columns, then the origin) places a solid. `solid.combine` with `operation: "intersect"`, `"join"` and `"cut"` does the rest. For an eye that looks along world +X with Z up, at (61, 0, 35), the matrix is `[0,0,1,61, 0,-1,0,0, 1,0,0,35]`. This recipe was tried there and gave the same volume as the example's method. When the figure is a mesh, do these steps on the mesh, for example with `manifold3d`.

**In Python:** `example/build_example.py` shows every step in about 50 lines.

## 6. If you cannot use the STEP files

Turn these outlines round the Z axis. Each point is (radius, Z) in the eye frame.

- **Socket cut:** (0, -8.2) (21, -8.2) (19.5, -6.7) (19.5, -5.1) (20.7, -5.1) (20.7, -3.2) (19.5, -2) (19.5, 0) (18.4, 0) (18.4, 1.7) (16.85, 1.7) (16.85, 2.95) (14.3, 5.5) (14.3, 7), then a 30° flare to the front.
  Plus two boxes for the pins: X -27.2 to -10, Y ±13, Z -13.7 to 1.7; and X -27.2 to -20, Y ±13, Z -13.7 to 3.2.
- **Socket block:** radius 22.4 from Z = -7.7 to the outer surface, plus a box X -28.8 to -10, Y ±14.6.
- **Seated position:** flat back of the lens at Z = 1.02, front of the display board at Z = -0.58, back of the clip's groove at Z = -5.1.

Microphone frame:

- **Slot:** 14.4 wide, Z -1.25 to 0, straight from the parting face to X = 7.4 and then a half circle of radius 7.2. A 4.6 wide extension to X = 14.75.
- **Opening for the chip and wires:** the same shape 11.8 wide, from the slot inwards.
- **Channels for solder:** Y 2.7 to 5 and -5 to -2.7, up to X = 12.2, 1.2 deep on the outer side.
- **Sound hole:** 2.5 diameter at X = 7.4, Y = 0.
- **Two ribs** on the inner side of the slot at Y ±6.55, 0.35 high from X = 5.5 to 8.5 with ramps, which press the board outwards.

## 7. Printing and assembly

- **Print the test pieces first** when the printer, material or settings are new: `stl/eye_socket_test.stl` with one clip, and `stl/mic_slot_test.stl`. Try the real parts in them before printing the head.
- **Clip:** flat, as saved, with the three pads up. PETG rather than PLA, which slowly loses its spring. 4 or more walls, no supports.
- **Halves:** supports inside the sockets and pin pockets, removed completely from the seat and the groove.
- **Eye:** lens in with the dome first, display with its pins at the bottom, then the clip with its gap over the pins and its pads towards the display. Squeeze the clip with pliers in its two holes and let go in the groove.
- **Microphone:** solder the wires from the chip side, trim the solder on the flat side to under 1 mm, and slide the board in from the parting face with the chip facing inwards.
- **Alignment pins** between halves, if used: 0.1 mm smaller than the hole across the flats, both measured on the model. In print, no gap was too tight, 0.2 mm too loose and 0.1 mm right.

**Wiring** is in the [README](../README.md#wiring). Left and right are the figure's own there too.

The firmware expects the display pins at the bottom. If a design needs them elsewhere, turn the eye frame round Z and change `LEFT_ROTATION` and `RIGHT_ROTATION` in [Displays.cpp](../src/displays/Displays.cpp).

## 8. What has been proven

- **Printed and confirmed in the first figure, a cat that is not in this repository:** lens, left display, spring clip and the alignment pins with a 0.1 mm gap fit.
- **Checked on the model only, not yet confirmed in print:** the right eye, the microphone slots, the microphone stop on the other half and the board posts.
- **The example head** passes the check but has not been printed.

Do not tell the user that something fits in print unless they have confirmed it. When a print shows a problem, correct `build_compat_parts.py`, rebuild the STEP files and update this list.

**Licence:** the cat is a remix of someone else's model. The original may not be shared or sold, and neither may remixes of it. Do not take any of its shape into a new figure. The mounts in this folder were designed separately.
