"""Build the STEP files of the LoriiniEyes mounting kit.   pip install build123d ;  python build_compat_parts.py

Eye frame: origin on the eye's axis, Z = towards the viewer, X = up, Y = Z x X (sideways). Z = 0 is the ledge in front of the display board.
USB frame: middle of the exit, on the inner face of its ledge, Z = outwards, Y = up. The head's outer face is at Z = 5.
Board frame: middle of the four posts, on their ends, where the back of the strip board rests. Z = from the posts to the board, X = along the board (44.2 mm).
Mic frame: X = from the parting face into the slot, Z = outwards through the wall, Y = Z x X. Z = 0 is the flat (sound hole) side of the board.
All sizes in mm. The numbers are those of the cat, where the lens, display and clip were printed and fit."""
from math import cos, sin, tan, radians, sqrt, asin
from pathlib import Path
from build123d import *

OUT = Path(__file__).parent / 'step'
LENS_BACK = 1.02           # the lens' flat back when seated, so the display glass presses here
DISPLAY = LENS_BACK - 1.6  # front of the display board when seated (-0.58)
CLIP_Z = -5.1              # back of the groove, where the clip's lugs sit


def lathe(pts):
    with BuildPart() as b:
        with BuildSketch(Plane.XZ):
            with BuildLine(): Polyline(*pts, close=True)
            make_face()
        revolve(axis=Axis.Z)
    return b.part


def box(x0, x1, y0, y1, z0, z1): return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)
def cyl(r, z0, z1, x=0., y=0.): return Pos(x, y, (z0 + z1) / 2) * Cylinder(r, z1 - z0)


# ---------- eye ----------
def socket_add(front=12.0):
    """Material round the lens, the display and its pin tab. Too long at the front on purpose: trim it to the model's outer shape."""
    return cyl(22.4, -7.7, front) + box(-28.8, -10, -14.6, 14.6, -7.7, front)

def socket_bore():
    """Groove, board, glass and lens seat, exactly as in the cat (ends at Z = 5.5, radius 14.3)."""
    c = lathe([(0, -8.2), (21, -8.2), (19.5, -6.7), (19.5, -5.1), (20.7, -5.1), (20.7, -3.2), (19.5, -2.0), (19.5, 0),
               (18.4, 0), (18.4, 1.7), (16.85, 1.7), (16.85, 2.95), (14.3, 5.5), (0, 5.5)])
    return c + box(-27.2, -10, -13, 13, -13.7, 1.7) + box(-27.2, -20, -13, 13, -13.7, 3.2)

def socket_cut(front=25.0):
    """The bore plus the opening in front of it: straight to Z = 7, then a 30 degree flare."""
    return socket_bore() + lathe([(0, 5.4), (14.3, 5.4), (14.3, 7), (14.3 + (front - 7) * tan(radians(30)), front), (0, front)])

def insertion_path(depth=45.0):
    """Must be empty while the lens, display and clip go in from behind."""
    return cyl(19.35, -depth, -5.0) + box(-26.6, -10, -12, 12, -depth, -5.0)

def socket_test():
    t = cyl(22.4, -7.7, 5.5) + box(-28.8, -10, -14.6, 14.6, -7.7, 5.5)
    return t - socket_bore()

def sector(r0, r1, a0, a1, z0, z1):
    p = lambda r, a: (r * cos(radians(a)), r * sin(radians(a)))
    m = (a0 + a1) / 2
    with BuildPart() as b:
        with BuildSketch(Plane.XY.offset(z0)):
            with BuildLine():
                ThreePointArc(p(r1, a0), p(r1, m), p(r1, a1)); Line(p(r1, a1), p(r0, a1))
                ThreePointArc(p(r0, a1), p(r0, m), p(r0, a0)); Line(p(r0, a0), p(r1, a0))
            make_face()
        extrude(amount=z1 - z0)
    return b.part

def clip():
    """As it lies on the print bed: lugs down (Z = 0), pads up, gap towards -Y."""
    c = sector(15.8, 19.1, -47, 227, 0, 2.2)
    for a in (-47, 209): c = c + sector(11.6, 19.1, a, a + 18, 0, 2.2)            # ears
    for a, b in ((-44, -32), (41.33, 53.33), (126.67, 138.67), (212, 224)): c = c + sector(18.5, 20.8, a, b, 0, 1.2)   # lugs in the groove
    for a in (-.33, 85, 170.33): c = c + sector(16.9, 18.7, a, a + 10, 2.1, 3.3)   # pads that press on the display board
    for a in (-38, 218): c = c - cyl(.9, -1, 4, 14 * cos(radians(a)), 14 * sin(radians(a)))   # holes for pliers
    return c

def lens():
    s, r = 5.7, 14.75; R = (r * r + s * s) / (2 * s); a = asin(r / R) / 2
    with BuildPart() as b:
        with BuildSketch(Plane.XZ):
            with BuildLine():
                Polyline((0, 8), (0, 0), (16.5, 0), (16.5, 2.3), (r, 2.3))
                ThreePointArc((r, 2.3), (R * sin(a), 8 - R + R * cos(a)), (0, 8))
            make_face()
        revolve(axis=Axis.Z)
    return Pos(0, 0, LENS_BACK) * b.part

def display():
    """1.28 inch GC9A01 module, simplified from its STEP model. Pins point back, along the lower edge."""
    tab = box(-26.45, -10, -11.5, 11.5, -1.6, 0); tab = fillet(tab.edges().filter_by(Axis.Z).group_by(Axis.X)[0], 1.4)
    d = cyl(19.05, -1.6, 0) + tab
    for y in (-9.43, 9.43): d = d - cyl(1.0, -3, 1, -21.67, y)
    g = cyl(17.8, 0, 1.6) + box(-20.47, -10, -6.57, 6.57, 0, 1.6)
    h = box(-26.2, -23.8, -8.89, 8.89, -3.9, -1.6)
    pins = [box(-25.32, -24.68, y - .32, y + .32, -9.9, 1.16) for y in [2.54 * i for i in range(-3, 4)]]
    parts = [d + h, g] + pins
    for p, n in zip(parts, ['board', 'glass'] + [f'pin{i}' for i in range(1, 8)]): p.label = n
    return Pos(0, 0, DISPLAY) * Compound(label='display', children=parts)


# ---------- microphone ----------
S, SLOT, END, H = 7.4, 7.2, 7.35, 1.25          # sound hole to parting face, slot radius, slot end, slot height

def mic_add(out=9.0):
    """Material round the slot. Too long outwards on purpose: trim it to the model's outer shape."""
    return box(0, S + END + 1.4, -8.6, 8.6, -2.75, out)

def mic_stop_add():
    """Goes on the other half, against the parting face: closes the slot so the board cannot slide out."""
    return box(-4, 0, -7, 7, -1.2, 4)

def rib(y):
    """A low wedge along the slot, 0.35 mm high in the middle, that presses the board against the sound hole."""
    b = [(3, y + .45, -H - .1), (9.5, y + .45, -H - .1), (9.5, y - .45, -H - .1), (3, y - .45, -H - .1)]
    t = [(3, y, -H), (5.5, y, -H + .35), (8.5, y, -H + .35), (9.5, y, -H)]
    loops = [b, [b[0], b[3], t[0]], [b[1], b[2], t[3]]]
    for p, q in ((b[0], b[1]), (b[3], b[2])): loops += [[p, t[0], t[1]], [p, q, t[2], t[1]], [q, t[3], t[2]]]
    return Solid(Shell([Face(Wire.make_polygon(l, close=True)) for l in loops]))

def mic_cut(out=20.0, inward=20.0):
    slot = lambda r, z0, z1: box(-1, S, -r, r, z0, z1) + cyl(r, z0, z1, S)
    c = slot(SLOT, -H, 0) + box(S, S + END, -2.3, 2.3, -H, 0)
    for y in (-5.0, 2.7): c = c + box(-1, 12.2, y, y + 2.3, -.05, 1.2)            # room for solder joints
    c = c + slot(5.9, -inward, -H + .01) + cyl(1.25, -.05, out, S)                # opening for chip and wires, sound hole
    for y in (-6.55, 6.55):                                                       # ribs that press the board against the sound hole
        c = c - rib(y)
    return c

def mic_test(): return box(0, S + END + 1.4, -8.6, 8.6, -2.75, 3.0) - mic_cut()

def mic():
    """INMP441 module without header pins, seated."""
    b = cyl(6.88, -1, 0) + box(-7.12, 7.12, -1.98, 1.98, -1, 0) - cyl(.4, -2, 1)
    for x in (-2.54, 0, 2.54):
        for y in (-3.81, 3.81): b = b - cyl(.5, -2, 1, x, y)
    chip = box(-1.0, 3.79, -1.89, 1.89, -1.7, -1.0)
    b.label, chip.label = 'board', 'chip'
    return Pos(S, 0, 0) * Compound(label='mic', children=[b, chip])


# ---------- USB-C socket in the back of the head ----------
EXIT, FACE, DEEP = 11.5, 5.0, -13.0             # half the square exit, outer face above the ledge, inner end of the mount

def rrect(hx, hy, r, z0, z1): return extrude(Plane.XY.offset(z0) * RectangleRounded(2 * hx, 2 * hy, r), z1 - z0)

def prism(pts, hx):
    """An outline in (Y, Z), hx either side of X = 0."""
    return extrude(Plane.YZ * make_face(Polyline(*pts, close=True)), hx, both=True)

def usb_exit_add():
    """Pad with a flat outer face and the walls of the pocket behind it. Not trimmed to the outer shape: it may stand out a little."""
    return rrect(18.5, 18.5, 9.0, -12, FACE)

def usb_exit_cut(out=25.0):
    """The square exit, the pocket behind its ledge, and room for the mount's lip where the head is higher than the pad."""
    return rrect(EXIT, EXIT, 5.5, -.01, FACE + .01) + rrect(15.5, 15.5, 5.5, -14, 0) + rrect(15.0, 15.0, 8.5, FACE, out)

def usb_mount():
    """Goes in from outside: its lip rests on the pad and two arms spring out behind the ledge. The socket snaps into its opening."""
    b, y0, z0 = EXIT - .15, 6.6, DEEP
    lip = rrect(EXIT + 1.9, EXIT + 1.9, 7.4, FACE + .08, FACE + 1.2)
    m = rrect(b, b, 5.35, z0, FACE + 1.2) + chamfer(lip.edges().group_by(Axis.Z)[-1], .5)
    base = [(y0 + 1.2 + (EXIT + 1 - y0 - 1.2) * k * 6 / (-.65 - .9 - z0) + .5 * (1 - k) ** 2, z0 + 6 * k) for k in [i / 8 for i in range(9)]]
    tip = EXIT + 1                                # reaches 1 mm behind the ledge, ends 0.65 mm below it
    arm = [(y0 - .5, z0), *base, (tip, -1.55), (tip, -.65), (tip - 1.1, -.65), (y0, z0 + 1.6), (y0 - .5, z0 + 1.6)]
    room = [(y0, -30), (30, -30), (30, 1.4), (b, 1.4), (y0, 1.4 - (b - y0))]
    for s in (1, -1): m = m - prism([(s * y, z) for y, z in room], 20)
    for s in (1, -1): m = m + prism([(s * y, z) for y, z in arm], 6)
    m = m - rrect(8.5, 5, 4.99, 4.2, 20) - rrect(7, 2.9, .3, 2.6, 5)                       # recess for the socket's face, 14 x 5.8 opening in 1.5 mm
    m = m - loft([Plane.XY.offset(.4) * RectangleRounded(18.6, 6.2, 1), Plane.XY.offset(2.7) * RectangleRounded(14, 5.8, .3)]) - rrect(9.3, 3.1, 1, -30, .4)
    return m - box(-.8, .8, 2.6, y0 - .5, z0 - 1, z0 + .8)                                 # notch: this side up

def usb_exit_test(): return Rot(180, 0, 0) * (usb_exit_add() - usb_exit_cut())              # flat face on the print bed


# ---------- strip board under the ESP32-S3 ----------
POSTS = [(x, y) for x in (-22.1, 22.1) for y in (-19.6, 19.6)]   # measured on the real board: 44.2 x 39.2 mm

def post(length):
    """A cone that gets wider towards the wall: straight 5 mm posts with a bare screw hole snapped."""
    return lathe([(0, 0), (3.4, 0), (3.9, -2.5), (7, -5.7), (7, -length), (0, -length)])

def insert_hole(d=3.2):
    """For a knurled M2 insert of 3.5 mm, up to 5 mm long, with room for the end of an M2 x 8 screw."""
    r = d / 2; return lathe([(0, .1), (r + .4, .1), (r, -.3), (r, -7), (0, -7)])

def posts_add(length=30.0):
    """Four posts. Too long at the back on purpose: trim them to the model's outer shape."""
    p = [Pos(*q, 0) * post(length) for q in POSTS]; return p[0] + p[1:]

def posts_cut():
    p = [Pos(*q, 0) * insert_hole() for q in POSTS]; return p[0] + p[1:]

def posts_test():
    """The four posts on a frame, each with another hole to try the inserts in: 3.0, 3.1, 3.2 and 3.3 mm, as marked."""
    f = box(-29.6, 29.6, -27.1, 27.1, -7.9, -5.5) - box(-14.6, 14.6, -12.1, 12.1, -9, 0) + posts_add(7.9)
    for (x, y), d in zip(POSTS, (3.0, 3.1, 3.2, 3.3)):
        f = f - Pos(x, y, 0) * insert_hole(d) - extrude(Pos(x * .45, y, -6.1) * Text(f'{d:.1f}', 4.5), 2)
    return f

def strip_board():
    b = box(-24.13, 24.13, -22.225, 22.225, 0, 1.6)
    for q in POSTS: b = b - cyl(1.1, -1, 3, *q)
    return b


CLIP_IN_EYE = Location(Plane(origin=(0, 0, CLIP_Z), x_dir=(0, -1, 0), z_dir=(0, 0, 1)))   # the clip's gap goes down, over the pins
PARTS = dict(eye_socket_add=socket_add, eye_socket_cut=socket_cut, eye_insertion_path=insertion_path, eye_socket_test=socket_test,
             eye_spring_clip=clip, mic_slot_add=mic_add, mic_slot_cut=mic_cut, mic_slot_stop_add=mic_stop_add, mic_slot_test=mic_test,
             usb_exit_add=usb_exit_add, usb_exit_cut=usb_exit_cut, usb_mount=usb_mount, usb_exit_test=usb_exit_test,
             board_posts_add=posts_add, board_posts_cut=posts_cut, board_posts_test=posts_test, ref_strip_board=strip_board,
             ref_lens=lens, ref_display=display, ref_mic=mic)

def one(p):
    s = p.solids()
    return s[0] if len(s) == 1 else p

if __name__ == '__main__':
    OUT.mkdir(exist_ok=True); made = {}
    for n, f in PARTS.items():
        p = f(); p = p if isinstance(p, Compound) and p.children else one(p); p.label = n; made[n] = p
        export_step(p, str(OUT / f'{n}.step')); b = p.bounding_box()
        print(f'{n:20s} solids {len(p.solids())}  valid {p.is_valid}  volume {p.volume:9.1f}  x {b.min.X:.2f}..{b.max.X:.2f}  y {b.min.Y:.2f}..{b.max.Y:.2f}  z {b.min.Z:.2f}..{b.max.Z:.2f}')
    c = CLIP_IN_EYE * one(clip()); c.label = 'clip'; t = one(socket_test()); t.label = 'socket'
    a = Compound(label='eye_assembly', children=[t, lens(), display(), c]); export_step(a, str(OUT / 'eye_assembly.step'))
    m = one(mic_test()); m.label = 'slot'; a = Compound(label='mic_assembly', children=[m, mic()]); export_step(a, str(OUT / 'mic_assembly.step'))
