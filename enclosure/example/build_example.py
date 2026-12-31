"""Worked example: a plain capsule-shaped head that takes the lenses, displays, clips, microphones, USB-C socket and strip board.
Run it, then:  python ../check_model.py example_front.step example_placements.json example_back.step
Head axes: X = front, Y = up, Z = the viewer's left. The parting face is X = 0."""
import json
from math import cos, sin, radians, sqrt
from pathlib import Path
import numpy as np
from build123d import *

HERE = Path(__file__).parent
kit = lambda n: (lambda s: s[0] if len(s) == 1 else s[0] + s[1:])(import_step(str(HERE.parent / 'step' / f'{n}.step')).solids())

R, HALF, WALL = 62, 14, 3.2                      # radius, half the length of the straight part, wall
capsule = lambda r: Cylinder(r, 2 * HALF) + Pos(0, 0, HALF) * Sphere(r) + Pos(0, 0, -HALF) * Sphere(r)
outer = capsule(R)                               # the figure as a full solid: needed to trim the added blocks
front_side = Pos(100, 0, 0) * Box(200, 400, 400)
front, back = (outer - capsule(R - WALL)) & front_side, (outer - capsule(R - WALL)) - front_side


def place(origin, z, x):
    z = np.array(z, float) / np.linalg.norm(z); x = np.array(x, float); x -= z * (x @ z)
    return Plane(origin=tuple(origin), x_dir=tuple(x), z_dir=tuple(z)).location


places, cuts = dict(eyes=[], mics=[]), []
for side, name in ((-1, 'left'), (1, 'right')):  # the figure's own left and right
    a = radians(15)                              # each eye looks 15 degrees outwards
    fwd = np.array([cos(a), 0, side * sin(a)]); o = np.array([0, 4, side * HALF]) + fwd * (R - 12)
    places['eyes'].append(dict(name=name, origin=o.tolist(), forward=fwd.tolist(), up=[0, 1, 0]))
    L = place(o, fwd, (0, 1, 0))
    front = front + ((L * kit('eye_socket_add')) & outer); cuts.append(L * kit('eye_socket_cut'))

    skin = HALF + sqrt(R * R - 12 ** 2 - 14 ** 2)   # the skin beside the slot's far end
    o = np.array([0, -12, side * (skin - 4.6)]); out = [0, 0, side]
    places['mics'].append(dict(name=name, origin=o.tolist(), into=[1, 0, 0], out=out))
    L = place(o, out, (1, 0, 0))
    front = front + ((L * kit('mic_slot_add')) & outer); cuts.append(L * kit('mic_slot_cut'))
    back = back + ((L * kit('mic_slot_stop_add')) & outer)
for c in cuts: front = front - c                 # all cuts after all additions

a = radians(30)                                  # USB socket: low on the back, facing 30 degrees down, the pad's face level with the surface
out = np.array([-cos(a), -sin(a), 0]); USB = place(out * (R - 5), out, (0, 0, 1))
BOARD = place((-30, 22, 0), (1, 0, 0), (0, 0, 1))   # strip board: above it, parts towards the face
back = back + USB * kit('usb_exit_add') + ((BOARD * kit('board_posts_add')) & outer)
back = back - USB * kit('usb_exit_cut') - BOARD * kit('board_posts_cut')

assert len(front.solids()) == len(back.solids()) == 1 and front.is_valid and back.is_valid
(HERE / 'example_placements.json').write_text(json.dumps(places, indent=1))
export_step(front, str(HERE / 'example_front.step')); export_step(back, str(HERE / 'example_back.step'))
