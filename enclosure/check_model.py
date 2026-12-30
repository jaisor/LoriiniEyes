"""Check that a new model takes the LoriiniEyes parts.

    pip install build123d trimesh manifold3d rtree
    python check_model.py <half with the sockets .stl|.step> <placements.json> [other half .stl|.step]

placements.json, in the model's own coordinates, mm. Both halves in the closed position:
{"eyes": [{"name": "left", "origin": [x,y,z], "forward": [x,y,z], "up": [x,y,z]}, ...],
 "mics": [{"name": "left", "origin": [x,y,z], "into": [x,y,z], "out": [x,y,z]}, ...]}
origin/forward/up are the eye frame's origin, Z and X; origin/into/out are the mic frame's origin, X and Z.
Mics may be left out."""
import sys, json, itertools
from pathlib import Path
import numpy as np, trimesh
from manifold3d import Manifold, Mesh
sys.path.insert(0, str(Path(__file__).parent))
import build_compat_parts as K
from build123d import import_step
ok = True


def say(good, text):
    global ok; ok &= bool(good); print('PASS' if good else 'FAIL', text)


def solid(p, tol=.01):
    """build123d shape -> manifold, every solid united"""
    out = Manifold()
    for s in p.solids():
        v, f = s.tessellate(tol, .05); m = trimesh.Trimesh([tuple(q) for q in v], f, process=True); m.merge_vertices(digits_vertex=6)
        q = Manifold(Mesh(np.asarray(m.vertices, np.float32), np.asarray(m.faces, np.uint32))); assert q.status().name == 'NoError', q.status()
        out = out + q
    return out


def load(path):
    if str(path).lower().endswith(('.step', '.stp')): return solid(import_step(str(path)))
    m = trimesh.load(path, force='mesh')
    for d in (6, 4, 3):          # some programs round shared corners differently
        m.merge_vertices(digits_vertex=d); m.update_faces(m.nondegenerate_faces())
        if m.is_watertight: break
    assert m.is_watertight, f'{path} is not watertight'
    return Manifold(Mesh(np.asarray(m.vertices, np.float32), np.asarray(m.faces, np.uint32)))


def tri(m):
    g = m.to_mesh(); return trimesh.Trimesh(np.asarray(g.vert_properties)[:, :3], np.asarray(g.tri_verts), process=False)


def frame(o, z, x):
    z = np.array(z, float) / np.linalg.norm(z); x = np.array(x, float); x -= z * (x @ z); x /= np.linalg.norm(x)
    T = np.eye(4); T[:3, :3] = np.c_[x, np.cross(z, x), z]; T[:3, 3] = o; return T


def through(m, start, d):
    """from each start point along d: distance to the first surface, and the thickest piece of material met"""
    l, i, _ = m.ray.intersects_location(start, np.tile(d, (len(start), 1)) if np.ndim(d) == 1 else d); near = np.full(len(start), np.inf); thick = np.zeros(len(start))
    if not len(i): return near, thick
    for k in range(len(start)):
        t = np.unique(np.linalg.norm(l[i == k] - start[k], axis=1).round(4))
        if len(t): near[k] = t[0]
        if len(t) > 1: thick[k] = np.diff(t)[::2].max()
    return near, thick


def main(half, place, other=None):
    M = load(half); J = json.load(open(place)); N = load(other) if other else None; put = {}
    lens, disp, clip = solid(K.lens()), solid(K.display()), solid(K.CLIP_IN_EYE * K.one(K.clip())); path = solid(K.insertion_path())
    say(len(M.decompose()) == 1, f'the half with the sockets is one piece ({len(M.decompose())})')
    for e in J['eyes']:
        n = e['name'] + ' eye:'; T = frame(e['origin'], e['forward'], e['up']); L = M.transform(np.linalg.inv(T)[:3]); mesh = tri(L)
        for q, m in (('lens', lens), ('display', disp)):
            say((v := (L ^ m).volume()) < .1, f'{n} {q} sits without touching anything it should not ({v:.3f} mm3)'); put[f"{e['name']} {q}"] = m.transform(T[:3])
        put[f"{e['name']} clip"] = clip.transform(T[:3])
        say((v := (L ^ path).volume()) < .1, f'{n} free path from behind for lens, display and clip ({v:.3f} mm3 in the way)')
        say((L ^ lens.translate([0, 0, .3])).volume() > .5, f'{n} the seat stops the lens')
        say((L ^ clip.translate([0, 0, -.3])).volume() > 5 and (L ^ clip).volume() < 4, f'{n} the groove holds the clip')
        g = np.array([(x, y, 5.6) for x in np.arange(-14, 14.1, .7) for y in np.arange(-14, 14.1, .7) if x * x + y * y < 196])
        v = 100 * np.mean(np.isfinite(through(mesh, g, [0, 0, 1.])[0])); say(v < 5, f'{n} opening in front of the lens is {v:.1f} % covered (up to 5)')
        a = np.radians(np.arange(0, 360, 4)); t = through(mesh, np.c_[16.2 * np.cos(a), 16.2 * np.sin(a), 0 * a + 3.2], [0, 0, 1.])[1]
        say(t.min() >= 1.2, f'{n} rim in front of the lens edge at least {t.min():.2f} mm thick all round (needs 1.2)')
        a = np.radians(np.r_[-135:136:3]); d = np.c_[np.cos(a), np.sin(a), 0 * a]        # leaves out the side where the pins go
        t = through(mesh, d * 20.2 + [0, 0, -4.], d)[1]; say(t.min() >= 1.2, f'{n} wall outside the clip groove at least {t.min():.2f} mm (needs 1.2)')
        g = np.array([(x, y, -.5) for x in np.arange(-26.4, -20, 1.) for y in np.arange(-11, 11.1, 2.)]); t = through(mesh, g, [0, 0, 1.])[1]
        say(t.min() >= 1.2, f'{n} skin in front of the board with the pins at least {t.min():.2f} mm (needs 1.2)')
        if N is not None:
            O = N.transform(np.linalg.inv(T)[:3]); wires = Manifold.cube([6, 20, 14]).translate([-28, -10, -24.5])
            say((O ^ (disp + clip + lens)).volume() < .1, f'{n} other half clears the display and clip'); say((v := ((O + L) ^ wires).volume()) < 1, f'{n} 14 mm behind the pins free for plugs ({v:.1f} mm3 in the way)')
    board = solid(K.mic()).translate([0, 0, -.02])     # just off the wall it rests on
    for e in J.get('mics', []):
        n = e['name'] + ' mic:'; T = frame(e['origin'], e['out'], e['into']); L = M.transform(np.linalg.inv(T)[:3]); mesh = tri(L); put[f"{e['name']} mic"] = board.transform(T[:3])
        v = (L ^ board); say(.02 < v.volume() < 2 and v.bounding_box()[5] < -.8, f'{n} board is held only by the ribs ({v.volume():.2f} mm3 of squeeze)')
        w = max((L ^ board.translate([-s, 0, 0])).volume() for s in np.arange(1, 22, 1.)); say(w < 3, f'{n} board slides in from the parting face (largest overlap {w:.2f} mm3)')
        say((L ^ board.translate([.6, 0, 0])).volume() > .3, f'{n} the end of the slot stops the board')
        say((v := (L ^ Manifold.cylinder(60, 1.15, 1.15, 32).translate([K.S, 0, .02])).volume()) < .05, f'{n} sound hole open to the outside ({v:.3f} mm3 in the way)')
        g = np.array([(x, y, .6) for x in np.arange(.5, 12, 1.) for y in (-4.5, -3.5, 3.5, 4.5)]); t = through(mesh, g, [0, 0, 1.])[1]
        say(t.min() >= 1.2, f'{n} wall outside the solder channels at least {t.min():.2f} mm (needs 1.2)')
        q = (L ^ Manifold.cylinder(30, .2, .2, 16).translate([K.S, 1.7, .05])).decompose(); h = min(p.bounding_box()[5] for p in q) if q else 0; say(1.5 < h < 9.5, f'{n} sound hole {h:.1f} mm long (1.5 to 9.5, better under 7)')
        if N is not None:
            O = N.transform(np.linalg.inv(T)[:3]); say((O ^ board).volume() < .05, f'{n} other half clears the board'); say((O ^ board.translate([-1.5, 0, 0])).volume() > .3, f'{n} other half closes the slot')
    for (a, x), (b, y) in itertools.combinations(put.items(), 2):
        if a.split()[0] == b.split()[0] and not ('mic' in a or 'mic' in b): continue
        if (v := (x ^ y).volume()) > 0: say(False, f'{a} runs into {b} ({v:.1f} mm3)')
    if len(J.get('mics', [])) == 2: print(f"  set 'Distance between the microphones' to {np.linalg.norm(np.subtract(J['mics'][0]['origin'], J['mics'][1]['origin'])):.0f} mm in the web page (Sound)")
    print('ALL PASS' if ok else 'SOMETHING FAILED'); return ok


if __name__ == '__main__': sys.exit(0 if main(*sys.argv[1:4]) else 1)
