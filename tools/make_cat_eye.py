"""Draws the placeholder cat eye set, eyes/cat/*.png (needs numpy and Pillow).

Stand-in artwork for trying the eye design before there is real art. It is the eye on the viewer's
left, so the nose is to its right; the other eye is its mirror image.
"""
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

OUT = Path(__file__).resolve().parent.parent / "eyes" / "cat"
SIZE = 240
SS = 3   # Drawn this much larger, then scaled down
rng = np.random.default_rng(7)

CLOSED_LINE = json.loads((OUT / "eye.json").read_text())["lids"]["closedLine"]
UPPER_OPEN = [[24, 114], [45, 82], [80, 57], [120, 50], [160, 63], [195, 100], [216, 144]]
LOWER_OPEN = [[24, 114], [45, 144], [80, 174], [120, 186], [160, 181], [195, 163], [216, 144]]


def curve(points, xs):
    """Cubic Hermite through the points, as readClosedLine() in tools/eye-preview/eye.js"""
    p = np.array(points, float)
    m = np.gradient(p[:, 1], p[:, 0])
    i = np.clip(np.searchsorted(p[:, 0], xs, side="right") - 1, 0, len(p) - 2)
    h = p[i + 1, 0] - p[i, 0]
    t = np.clip((xs - p[i, 0]) / h, 0, 1)
    return ((2 * t**3 - 3 * t**2 + 1) * p[i, 1] + (t**3 - 2 * t**2 + t) * h * m[i]
            + (3 * t**2 - 2 * t**3) * p[i + 1, 1] + (t**3 - t**2) * h * m[i + 1])


def polyline(points):
    xs = np.linspace(points[0][0], points[-1][0], 200)
    return [(x * SS, y * SS) for x, y in zip(xs, curve(points, xs))]


def down(img, w=SIZE, h=SIZE):
    return img.resize((w, h), Image.LANCZOS)


def fur():
    """Tabby fur: many short strokes combed away from the eye, colored by a stripe pattern"""
    n = SIZE * SS
    img = Image.new("RGB", (n, n), (92, 70, 48))
    draw = ImageDraw.Draw(img)
    for _ in range(42000):
        x, y = rng.uniform(-10, SIZE + 10, 2)
        dx, dy = x - 128, y - 122
        angle = math.atan2(dy * 0.8 - 14, dx) + rng.normal(0, 0.16)
        length = rng.uniform(6, 15)
        r = math.hypot(dx, dy * 1.25)
        stripe = 0.5 + 0.5 * math.sin(math.atan2(dy, dx) * 7 + r * 0.045 + 0.6 * math.sin(r * 0.08))
        stripe = stripe**1.6 * min(1, max(0, (r - 70) / 40))
        light = np.array([176, 143, 104]) * (1 - stripe) + np.array([52, 38, 27]) * stripe
        c = np.clip(light * rng.uniform(0.68, 1.2), 0, 255).astype(int)
        end = (x + math.cos(angle) * length, y + math.sin(angle) * length)
        draw.line([x * SS, y * SS, end[0] * SS, end[1] * SS], fill=tuple(c), width=int(rng.integers(1, 4)))
    return img


def shade(img, mask, color, amount):
    return Image.composite(Image.new("RGB", img.size, color), img, mask.point(lambda v: int(v * amount)))


def lids():
    n = SIZE * SS
    base = fur()
    hole = Image.new("L", (n, n), 0)
    ImageDraw.Draw(hole).polygon(polyline(UPPER_OPEN) + polyline(LOWER_OPEN)[::-1], fill=255)

    # Open: dark rim and shaded skin around the opening, which is transparent
    around = hole.filter(ImageFilter.GaussianBlur(9 * SS)).point(lambda v: min(255, v * 2))
    opened = shade(base, around, (38, 27, 20), 0.55)
    rim = hole.filter(ImageFilter.GaussianBlur(2.2 * SS)).point(lambda v: min(255, v * 4))
    opened = shade(opened, rim, (18, 13, 11), 0.95)
    opened.putalpha(ImageChops.invert(hole))
    down(opened).save(OUT / "open.png")

    # Closed: the same fur across the opening, rounded over the eyeball, with a dark line where the lids meet
    bulge = Image.new("L", (n, n), 0)
    ImageDraw.Draw(bulge).ellipse([62 * SS, 66 * SS, 170 * SS, 132 * SS], fill=255)
    closed = shade(base, around, (38, 27, 20), 0.35)
    closed = shade(closed, bulge.filter(ImageFilter.GaussianBlur(18 * SS)), (205, 172, 130), 0.4)
    for width, amount in ((16, 0.5), (6, 0.95)):
        line = Image.new("L", (n, n), 0)
        ImageDraw.Draw(line).line(polyline(CLOSED_LINE), fill=255, width=width * SS, joint="curve")
        closed = shade(closed, line.filter(ImageFilter.GaussianBlur(width / 5 * SS)), (16, 11, 9), amount)
    down(closed).save(OUT / "closed.png")


def eyeball(w=360, h=280, iris=90):
    s = 2
    y, x = np.mgrid[0:h * s, 0:w * s]
    x = (x + 0.5) / s - w / 2
    y = (y + 0.5) / s - h / 2
    r, a = np.hypot(x, y), np.arctan2(y, x)

    # Iris fibers: noise that changes fast around the iris and slowly along its radius
    fibers = np.zeros_like(r)
    for count, amp in ((23, 0.25), (61, 0.35), (127, 0.4)):
        phase, wave = rng.uniform(0, 2 * np.pi, 2)
        fibers += amp * np.sin(a * count + phase + 1.6 * np.sin(a * 9 + wave) + r * 0.03)
    t = np.clip(r / iris, 0, 1)[..., None]
    amber, green, edge = np.array([214, 142, 34.]), np.array([128, 158, 52.]), np.array([56, 84, 34.])
    color = np.where(t < 0.55, amber + (green - amber) * (t / 0.55), green + (edge - green) * ((t - 0.55) / 0.45))
    color *= (1 + 0.24 * fibers * np.clip(t[..., 0] * 2, 0, 1))[..., None]
    color *= (1 - 0.8 * np.exp(-((r - iris) / 5) ** 2))[..., None]   # Dark ring at the edge
    white = np.array([148, 128, 104.]) * np.clip(1.15 - (r - iris) / 130, 0.35, 1)[..., None]
    k = np.clip((r - iris) / 3 + 0.5, 0, 1)[..., None]
    img = Image.fromarray(np.clip(color * (1 - k) + white * k, 0, 255).astype(np.uint8))
    down(img, w, h).save(OUT / "eyeball.png")


def highlight(size=48):
    n = size * SS
    a = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(a)
    d.ellipse([9 * SS, 5 * SS, 33 * SS, 27 * SS], fill=235)
    d.ellipse([32 * SS, 31 * SS, 41 * SS, 39 * SS], fill=120)
    img = Image.new("RGBA", (n, n), (250, 252, 255, 0))
    img.putalpha(a.filter(ImageFilter.GaussianBlur(1.6 * SS)))
    down(img, size, size).save(OUT / "highlight.png")


def lashes(name, height, root, count, length, direction):
    """Lashes on a straight lid edge at row `root`; the renderer bends the strip along the real edge"""
    img = Image.new("RGBA", (SIZE * SS, height * SS), (14, 10, 8, 0))
    d = ImageDraw.Draw(img)
    for x in np.linspace(34, 206, count) + rng.normal(0, 1.2, count):
        side = (x - 120) / 96
        reach = length * rng.uniform(0.6, 1) * (1 - 0.45 * side**2)
        for i in range(8):   # Curved and tapering
            t0, t1 = i / 8, (i + 1) / 8
            p = [((x + side * 9 * t**1.6) * SS, (root + direction * reach * t) * SS) for t in (t0, t1)]
            d.line(p, fill=(14, 10, 8, 235), width=max(1, round((1 - t0) * 1.5 * SS)))
    down(img, SIZE, height).save(OUT / name)


OUT.mkdir(parents=True, exist_ok=True)
lids()
eyeball()
highlight()
lashes("lashes_upper.png", 36, 8, 46, 20, 1)
lashes("lashes_lower.png", 20, 14, 30, 8, -1)
print("Wrote", OUT)
