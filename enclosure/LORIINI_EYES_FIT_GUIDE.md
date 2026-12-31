# LoriiniEyes fit guide

Instructions for an agent that designs a new 3D-printed figure (an animal, a robot, anything with two eyes) that takes the LoriiniEyes electronics.

**The lenses, the displays, the microphones, the strip board and the USB socket must fit exactly as described here. Everything else is free:** the shape, the style, where the board and the USB socket go and how the figure is closed.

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
| Strip board, one snapped-off quarter of an 88.9 × 96.5 board, 19 rows of holes (optional) | 1 | 44.45 × 48.26, 1.6 thick |
| Knurled M2 brass inserts, 3.5 outside, 3 to 5 long, and M2 × 8 screws (for the strip board) | 4 | hole 3.2 |
| USB-C panel socket, snap-in, on a 150 mm cable with 4 wires (optional) | 1 | face 16 × 9, 15 deep; body behind the face 11.5 × 5.5, 15.4 wide over its two push tabs |

How an eye goes together, all from behind: lens (dome first), display (glass against the lens), clip. The clip springs into a groove and presses the display and the lens against a 45° seat. No glue or screws.

## 2. The files

All in millimetres. The files for the eye share one frame, and so do those for the microphone, the USB socket and the strip board. One placement per eye, per microphone, for the USB socket and for the board positions everything.

| File in `step/` | What to do with it |
|---|---|
| `eye_socket_add` | **Add.** Block round the eye. Too long at the front on purpose: trim it to the figure's outer shape first |
| `eye_socket_cut` | **Cut**, after all additions. Seat, groove, pin pocket, and the opening in front |
| `eye_insertion_path` | Must stay empty: the way in from behind, 45 mm long |
| `mic_slot_add` | **Add**, trimmed to the outer shape like the eye block |
| `mic_slot_cut` | **Cut**, after all additions. Slot, sound hole, opening for the chip and wires |
| `mic_slot_stop_add` | **Add to the other half**, trimmed the same way. Closes the slot |
| `usb_exit_add` | **Add**, without trimming. Pad with a flat face for the USB mount, at the back of the head |
| `usb_exit_cut` | **Cut**, after all additions. Square exit, the pocket behind its ledge, and room for the mount's lip |
| `usb_mount` | Printed on its own (`stl/usb_mount.stl`). Snaps into the exit, and the USB-C socket snaps into it |
| `board_posts_add` | **Add**, trimmed to the outer shape. Four posts for the strip board, too long at the back on purpose |
| `board_posts_cut` | **Cut**, after all additions. Holes for M2 inserts in the posts |
| `ref_lens`, `ref_display`, `ref_mic`, `ref_strip_board` | The real parts, in their seated position. For checks and pictures only |
| `eye_spring_clip` | The clip, as it is printed. Do not change it |
| `eye_assembly`, `mic_assembly` | Everything in place, to look at |
| `eye_socket_test`, `mic_slot_test`, `usb_exit_test`, `board_posts_test` | Small test prints (also in `stl/`) |

Also here: `check_model.py` (the fit check), `build_compat_parts.py` (source of the STEP files, with every dimension), and `example/` (a complete worked example that passes the check).

## 3. The four frames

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

**USB frame**
- Origin: in the middle of the square exit, on the inner face of its ledge. The flat outer face is at Z = 5.
- **Z**: out of the head, the direction the cable leaves.
- **Y**: up. **X** = Y × Z: the wide side of the USB socket lies along X.

**Board frame**
- Origin: in the middle of the four posts, on their ends, where the back of the strip board rests.
- **Z**: from the posts to the board, so the ESP32-S3 is on the +Z side.
- **X**: along the ESP32-S3 (posts 44.2 mm apart). **Y** = Z × X (posts 39.2 mm apart).

All four frames are right-handed. Use rotation and translation only: **never scale or mirror these solids.** If the figure is resized, resize it first and place the mounts afterwards. For the second eye, make a second placement instead of a mirror copy.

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
- The antenna is at the short edge opposite the USB connectors: keep metal away from it.
- Power comes in one of two ways. Either a cable plugged into the board: leave a way out at the edge with the connectors, with about 20 mm for the plug. Or the USB-C panel socket, wired to the board's 5V and GND pins: see below.

**Strip board under the ESP32-S3: four posts**
- Use `board_posts_add` and `board_posts_cut`. Posts: **44.2 × 39.2 mm** between centres. This spacing comes from the real board, where the far edges of its 2.2 mm holes are 46.4 and 41.4 mm apart. An older version of this guide gave 48.3 × 39.5 mm, which is wrong.
- The posts are cones that get wider towards the wall, for knurled M2 inserts. Do not make them slimmer: straight 5 mm posts with a bare 1.7 mm screw hole snapped very easily.

  | Distance behind the board (mm) | Post diameter (mm) |
  |---|---|
  | 0 | 6.8 |
  | 2.5 | 7.8 |
  | 5.7 and more | 14.0 |

- Hole for the insert: **3.2 mm**, 7 mm deep, for inserts of 3.5 mm outside and up to 5 mm long. Inserts differ, so ask the user for the outside diameter, or let them try the four holes in `board_posts_test` (3.0, 3.1, 3.2 and 3.3 mm). Then change `insert_hole()`.
- Each post covers one hole of the strip board, the last one in its second row. Leave that hole empty. Solder joints near the posts must stand out less than 2.5 mm.
- Put the ends of the posts at least 5 mm in front of the wall everywhere under the board, for wires and pin ends. The taper is made for a wall 5 to 8 mm behind the board. Longer posts bend and break more easily, so stay close to that.
- Every post must reach the wall. If one ends in the air or over the USB exit, move the board.
- The board has 19 rows of holes and the ESP32-S3 has 22 rows of pins, so three rows hang over its ends. Put **one row over the antenna end and two over the USB end**:

  | Row, from the antenna | Pins | Where |
  |---|---|---|
  | 1 | 3V3, GND | over the edge |
  | 2 to 20 | the second 3V3 and every GPIO the firmware uses | on the board |
  | 21, 22 | 5V and GND, GND and GND | over the edge, with a header for the USB cable |

- **No GND pin is on the board this way.** Run a jumper from an overhanging GND pin to one power rail. The other rail gets 3.3V, from the 3V3 pin in row 2 or a jumper from row 1. The displays and the microphones all take their power from these two rails.
- Do not put row 1 on the board instead: GPIO 14, the reset of both displays, would then hang over the USB end.
- Leave room for the plugs on the overhanging pins: a jumper plug needs about 17 mm along the pin.

**USB-C socket: the cutout in the back of the head**

The socket does not go into the head directly. The head has a square exit with a ledge, `usb_mount` snaps into the exit from outside, and the socket snaps into the mount. A socket of another size then needs a new mount only, not a new head.

- Use `usb_exit_add` (not trimmed) and `usb_exit_cut`. Choose a spot low on the back of the head or in the base, away from the parting face and the posts.
- On a curved surface, put the origin **5 mm** under the surface, with Z square to it. The middle of the pad is then level with the surface and its edges stand out a little. That is intended, because the mount's lip needs a flat face.
- What the cut makes, if you model it yourself:

  | Part | Size (mm) | Z (mm) |
  |---|---|---|
  | Square exit | 23.0 × 23.0, corner radius 5.5 | 0 to 5 |
  | Pocket behind the ledge | 31.0 × 31.0, corner radius 5.5 | -14 to 0 |
  | Flat face for the lip | at least 28 × 28 | 5 |

- The ledge is exactly **5.0 mm** thick between the pocket and the flat face. The mount's arms catch behind it, so a thicker or thinner one does not lock.
- The pocket must open into the hollow head. The mount fills it to Z = -13. Keep Z -13 to -30 free for the wires.
- The mount goes in with its "this side up" notch towards +Y. The notch is at the inner end.
- For an exit that faces upwards or sideways, turn the frame round Z as you like: the exit is square.

**USB-C socket: the mount**
- `usb_mount` fits a socket with the sizes in section 1. Its opening is **14.0 × 5.8 mm** in a panel **1.5 mm** thick, with a channel 18.6 wide and 6.2 mm high behind it, which keeps the socket from tilting. The push tabs squeeze in 0.7 mm a side and then press against the back edge of the opening.
- Sockets of this kind differ. Ask the user to measure theirs behind the face: thickness, width without the tabs, and width over the tabs. If they differ from section 1, change `usb_mount()` in `build_compat_parts.py`: opening 0.3 mm higher than the body and 1.4 mm narrower than the width over the tabs, channel 0.7 mm higher than the body.
- Do not lengthen the arms. They end **0.65 mm** short of the ledge because supports leave it rough, and they are thicker at the base (1.7 mm, down to 1.0 mm at the tip) so that they do not snap off.

**Heat vents (optional)**

Slots low and high in the back half, so that warm air leaves at the top and cool air comes in underneath. There is no STEP file for them, because they follow the figure's own surface: model them from this table. The sizes are those of the cat.

| | Size (mm) |
|---|---|
| Slot | 2.8 wide with round ends, 10 to 12.5 long, the long side running front to back |
| Wall at the slot, at right angles to the surface | 5 |
| Sideways lean of the slot through that wall | 3.6 |
| Between the middles of two slots | 5.6 to 6 |
| Plastic left between two slots | at least 1.6 |
| From the parting face | at least 2.5 |
| From the holes of the alignment pins | at least 1.5 |

- **The lean hides the inside.** It has to be larger than the slot is wide, or there is a straight view in. In a thinner wall the same lean is a flatter angle (36° in 5 mm, 50° in 3 mm), which leaves less plastic between the slots, so use narrower slots or space them wider there. Measure the lean at right angles to the surface, not straight up, or a sloped back lets you see in.
- **Where the wall is thicker than 5 mm, hollow it from the inside** behind the slots, with 45° roofs. A long narrow slot lets hardly any air through. Hollows of neighbouring slots may join. Leave at least 3 mm of wall in front of them everywhere.
- Use a row at the top and a row at the bottom with about the same open area, as far apart in height as possible. The cat has 6 and 6 slots, 159 and 134 mm². If a neck or body covers the middle of the bottom, put the slots on both sides of it.
- Keep slots and hollows away from the board posts (the cat has 8.2 mm from their axes), the USB exit, the eye sockets and the microphone slots. A vent next to a microphone would let it hear the inside of the head.
- **Do not promise much cooling.** For the cat, a rough calculation gives 0.5 litres of air a minute and 0.15 W carried out when the inside is 15 °C warmer than the room. Most of the heat still leaves through the walls. A small fan helps far more than larger slots.
- Check on the final mesh: still one piece, exactly one new opening per slot, and no straight line into the head from above, below or behind. From the side a thin strip may show: in the cat from about 6°, at most 2.3 mm wide.

## 5. Steps

1. **Ask the user** only what you cannot decide: what the figure is, its rough size, and where the board and the USB cable or socket should go. A head of about 125 mm wide fits comfortably; under about 100 mm is hard.
2. **Make the outer shape as a full solid** and keep a copy: it trims the blocks in step 5.
3. **Hollow it** (walls about 3 mm) and **split it** into two halves behind the eyes.
4. **Choose the placements:** an origin and two directions for each eye and microphone, for the USB exit and for the strip board. Write those of the eyes and microphones to a JSON file as `check_model.py` describes.
5. **Add:** for each eye, `eye_socket_add` ∩ outer shape, joined to the half with the sockets. The same for `mic_slot_add`, and for `mic_slot_stop_add` on the other half. For the back: `usb_exit_add` as it is, and `board_posts_add` ∩ outer shape.
6. **Cut:** `eye_socket_cut`, `mic_slot_cut`, `usb_exit_cut` and `board_posts_cut`. All cuts come after all additions, or one eye's block fills the other's socket. Heat vents, if wanted, come last.
7. **Add the rest:** cable ways, pins or screws to hold the halves together.
8. **Run the check** and fix the placements until it says `ALL PASS`:

   ```
   pip install build123d trimesh manifold3d rtree
   python check_model.py face.stl placements.json back.stl
   ```
   It reads STL and STEP, with both halves in their closed position. It checks the eyes and the microphones only. For the rest, place `usb_mount`, `ref_strip_board` and a 28 × 70 × 15 mm box for the ESP32-S3, and check that they overlap neither the figure nor each other. The middle of that box is 1.27 mm from the board's middle, towards the USB end. Run it again after every change, and on the final files.
9. **Export** the parts, plus `stl/eye_spring_clip.stl` (two needed) and `stl/usb_mount.stl` (one).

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

- **Print the test pieces first** when the printer, material or settings are new: `stl/eye_socket_test.stl` with one clip, `stl/mic_slot_test.stl`, `stl/usb_exit_test.stl` with `stl/usb_mount.stl`, and `stl/board_posts_test.stl`. Try the real parts in them before printing the head.
- **Clip:** flat, as saved, with the three pads up. PETG rather than PLA, which slowly loses its spring. 4 or more walls, no supports.
- **Halves:** supports inside the sockets and pin pockets, removed completely from the seat and the groove.
- **Board posts:** at least 4 walls, so that the posts come out nearly solid. Press the inserts in with a soldering iron, level with the end of the post, and let them cool before the board goes on.
- **Heat vents:** with the parting face on the bed the slots need no supports, so block supports inside them. They are hard to remove from a leaning slot.
- **USB mount:** as saved, with the inner end on the bed and supports under the lip only. PETG, as its arms bend. Clean the underside of the ledge in the head before it goes in.
- **USB socket:** feed its wires through the exit and the mount, snap the mount into the head, then the socket into the mount, and solder or plug the wires in last.
- **Eye:** lens in with the dome first, display with its pins at the bottom, then the clip with its gap over the pins and its pads towards the display. Squeeze the clip with pliers in its two holes and let go in the groove.
- **Microphone:** solder the wires from the chip side, trim the solder on the flat side to under 1 mm, and slide the board in from the parting face with the chip facing inwards.
- **Alignment pins** between halves, if used: 0.1 mm smaller than the hole across the flats, both measured on the model. In print, no gap was too tight, 0.2 mm too loose and 0.1 mm right.

**Wiring** is in the [README](../README.md#wiring). Left and right are the figure's own there too.

The firmware expects the display pins at the bottom. If a design needs them elsewhere, turn the eye frame round Z and change `LEFT_ROTATION` and `RIGHT_ROTATION` in [Displays.cpp](../src/displays/Displays.cpp).

## 8. What has been proven

- **Printed and confirmed in the first figure, a cat that is not in this repository:** lens, left display, spring clip and the alignment pins with a 0.1 mm gap fit.
- **Checked on the model only, not yet confirmed in print:** the right eye, the microphone slots, the microphone stop on the other half, the board posts, the USB exit, the USB mount with its 14.0 × 5.8 mm opening, and the heat vents. The cooling is calculated, not measured.
- **Printed or measured and found wrong, corrected above:** posts 48.3 × 39.5 mm apart did not match the board, straight 5 mm posts snapped, a 14.5 × 7.5 mm USB opening left the socket loose, and spring arms that ended close to their ledge caught on what the supports left behind and did not lock.
- **The example head** passes the check, and the USB mount, the socket, the board and the ESP32-S3 fit in it without touching. It has not been printed.

Do not tell the user that something fits in print unless they have confirmed it. When a print shows a problem, correct `build_compat_parts.py`, rebuild the STEP files and update this list.

**Licence:** the cat is a remix of someone else's model. The original may not be shared or sold, and neither may remixes of it. Do not take any of its shape into a new figure. The mounts in this folder were designed separately.
