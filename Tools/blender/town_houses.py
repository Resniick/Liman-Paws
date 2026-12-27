"""The houses of the town, from the foot of field stones to the last curved tile. Houses face -X, towards the sea, and have shops at the back.

The ground plan, floors and roof are as large as in the first version of the game, so everything still fits where it was.
"""
import numpy as np

from liman_build import ACCENT, DYED, THIRD, WHITE, Build, dyed, paint
from liman_paint import unit

FLOOR = 300  # cm from one floor to the next
STONE, TRIM = "#c9bca3", "#e6dcc8"
GOLD, DARK = "#c79a3b", "#2d3336"
BARE = "#b08a62"


# ---- Letters, for the signs of the shops. Each is lines on a grid 4 wide and 6 high.

def _arc(x, y, rx, ry, a, b, n=7):
    t = np.radians(np.linspace(a, b, n))
    return [(x + rx * np.cos(v), y + ry * np.sin(v)) for v in t]


LETTERS = {
    "A": [[(0, 0), (2, 6), (4, 0)], [(0.8, 2.2), (3.2, 2.2)]], "B": [[(0, 0), (0, 6)], [(0, 6)] + _arc(2.2, 4.6, 1.5, 1.4, 90, -90) + [(0, 3.2)], [(0, 3.2)] + _arc(2.3, 1.6, 1.7, 1.6, 90, -90) + [(0, 0)]],
    "C": [_arc(2.2, 3, 2.1, 3, 50, 310, 12)], "D": [[(0, 0), (0, 6)] + _arc(1.2, 3, 2.8, 3, 90, -90, 10) + [(0, 0)]], "E": [[(3.6, 6), (0, 6), (0, 0), (3.6, 0)], [(0, 3.1), (2.8, 3.1)]],
    "F": [[(3.6, 6), (0, 6), (0, 0)], [(0, 3.1), (2.8, 3.1)]], "H": [[(0, 0), (0, 6)], [(4, 0), (4, 6)], [(0, 3.1), (4, 3.1)]], "I": [[(1, 0), (1, 6)]], "K": [[(0, 0), (0, 6)], [(3.7, 6), (0, 2.7)], [(1.3, 3.9), (4, 0)]],
    "L": [[(0, 6), (0, 0), (3.4, 0)]], "M": [[(0, 0), (0, 6), (2.3, 2), (4.6, 6), (4.6, 0)]], "N": [[(0, 0), (0, 6), (4, 0), (4, 6)]], "O": [_arc(2.2, 3, 2.2, 3, 0, 360, 17)],
    "P": [[(0, 0), (0, 6)] + _arc(2.2, 4.4, 1.7, 1.6, 90, -90) + [(0, 2.8)]], "R": [[(0, 0), (0, 6)] + _arc(2.2, 4.4, 1.7, 1.6, 90, -90) + [(0, 2.8)], [(1.7, 2.8), (3.9, 0)]],
    "S": [_arc(2, 4.5, 1.8, 1.5, 40, 270, 9) + _arc(2, 1.5, 1.8, 1.5, 90, -140, 9)], "T": [[(0, 6), (4, 6)], [(2, 6), (2, 0)]], "U": [[(0, 6), (0, 2)] + _arc(2, 2, 2, 2, 180, 360, 9) + [(4, 6)]],
    "V": [[(0, 6), (2, 0), (4, 6)]], "Y": [[(0, 6), (2, 3), (4, 6)], [(2, 3), (2, 0)]], "Z": [[(0, 6), (3.8, 6), (0, 0), (3.8, 0)]], " ": []}
for plain, accented in (("C", "Ç"), ("S", "Ş")):
    LETTERS[accented] = LETTERS[plain] + [[(2.1, -0.2), (2.4, -1.1), (1.6, -1.5)]]
LETTERS["İ"] = LETTERS["I"] + [[(1, 7.0), (1, 7.5)]]


def text(b, words, at, high, color, slot="Paint", yaw=0.0):
    """Painted letters standing out a little from a board that faces +X."""
    k = high / 6                                                  # someone who reads it has +Y to their left
    wide = lambda ch: (max((x for run in LETTERS[ch] for x, _ in run), default=2.0) + 1.5) * k
    y = -sum(map(wide, words)) / 2 + 0.7 * k
    made = Build("text")
    for ch in words:
        for run in LETTERS[ch]:
            for (x0, z0), (x1, z1) in zip(run, run[1:]):
                a, c = np.array((-y - x0 * k, z0 * k)), np.array((-y - x1 * k, z1 * k))
                d = unit(c - a); s = np.array((-d[1], d[0])) * 0.40 * k
                a, c = a - d * 0.3 * k, c + d * 0.3 * k
                q = [(0.6, *(a + s)), (0.6, *(c + s)), (0.6, *(c - s)), (0.6, *(a - s))]
                made.add(slot, color, q, [(1, 0, 0)] * 4, np.array(q)[:, 1:] / 100, [(0, 1, 2, 3)])
        y += wide(ch)
    b.put(made, at, yaw=yaw)


# ---- Windows and doors. All face +X, with the wall at X = 0.

def shutter(high, wide=50):
    b = Build(f"shutter{high}{wide}")
    b.box("Paint", DYED, (3.4, 5.5, high), (0, 2.75, 0)).box("Paint", DYED, (3.4, 5.5, high), (0, wide - 2.75, 0))
    middle = high * 0.45
    for z in (0, middle, high - 6):
        b.box("Paint", DYED, (3.0, wide - 11, 6), (0, wide / 2, z))
    for low, top in ((6, middle), (middle + 6, high - 6)):
        count = int((top - low) // 5.0)
        for i in range(count):
            b.box("Paint", dyed(b.dice.uniform(0.9, 1.05)), (0.7, wide - 11, 5.6), (0.3, wide / 2, low + (i + 0.1) * (top - low) / count), pitch=-33, edge=0.2)
    return b


def window(high=140, wide=100, pane=0, kind=0):
    """`kind`: 0 with a stone sill, 1 with iron bars, 2 with a sill of wood."""
    b = Build(f"window{high}{wide}{pane}{kind}")
    x = -11
    for y in (-wide / 2 + 3, wide / 2 - 3):
        b.box("Paint", TRIM, (7, 6, high), (x, y, 0))
    for z in (0, high - 6):
        b.box("Paint", TRIM, (7, wide - 12, 6), (x, 0, z))
    b.box("Paint", TRIM, (6, 6.5, high - 12), (x + 0.6, 0, 6))
    cross = high * 0.66
    b.box("Paint", TRIM, (5.6, wide - 12, 5), (x + 0.3, 0, cross))
    for s in (-1, 1):
        b.box("Paint", TRIM, (3.4, 2.6, cross - 6), (x, s * wide / 4, 6), edge=0.3).box("Paint", TRIM, (3.4, wide / 2 - 10, 2.6), (x, s * wide / 4, cross * 0.5), edge=0.3)
    y, z = wide / 2 - 5, high - 5
    b.add("Glass", WHITE, [(x - 1, -y, 5), (x - 1, y, 5), (x - 1, y, z), (x - 1, -y, z)], [(1, 0, 0)] * 4, [((pane + u) / 4, v) for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))], [(0, 1, 2, 3)])
    if kind == 2:
        b.box("Wood", BARE, (19, wide + 14, 5), (4, 0, -5), solid=True)
    else:
        b.box("Trim", STONE, (24, wide + 22, 7), (6, 0, -7), edge=1.0, solid=True)
        b.box("Trim", STONE, (15, wide + 14, 4), (3, 0, -11), edge=1.0)
    if kind == 1:
        for i in range(7):
            b.tube("Iron", DARK, [(3, -wide / 2 + 8 + i * (wide - 16) / 6, 1), (3, -wide / 2 + 8 + i * (wide - 16) / 6, high - 3)], 0.8, 6)
        for z in (12, high * 0.5, high - 14):
            b.box("Iron", DARK, (1.0, wide, 3), (3, 0, z), edge=0.2)
    return b


def flower_box(b, x, y, z, wide=92):
    """A box of geraniums under a window."""
    b.box("Paint", DYED, (2, wide, 17), (x + 8, y, z)).box("Paint", DYED, (2, wide, 17), (x - 8, y, z))
    b.solid((x - 9, y - wide / 2, z), (x + 9, y + wide / 2, z + 15))
    for s in (-1, 1):
        b.box("Paint", DYED, (14, 2, 17), (x, y + s * (wide / 2 - 1), z))
    b.box("Sand", "#4a3524", (15, wide - 4, 2), (x, y, z + 12), edge=0)
    geraniums(b, (x + 1, y, z + 13), (6, wide / 2 - 7), 7)


def geraniums(b, at, spread, count):
    """Leaves below, flowers above."""
    dice, at = b.dice, np.asarray(at, float)
    n = count * 9
    where = at + np.stack((dice.uniform(-1, 1, n) * spread[0], dice.uniform(-1, 1, n) * spread[1], dice.uniform(-2, 5, n)), 1)
    a = dice.uniform(0, 6.28, n)
    face = np.stack((np.cos(a), np.sin(a), dice.uniform(0.3, 1.2, n)), 1)
    b.cards("Leaf", where, face, (0, 0, 1), dice.uniform(15, 22, n), 4 + dice.integers(0, 2, n), (4, 4), (*dice.uniform(0.8, 1.1, 3), 1), at - (0, 0, 12))
    n = count * 3
    where = at + np.stack((dice.uniform(-1, 1, n) * (spread[0] + 3), dice.uniform(-1, 1, n) * spread[1], dice.uniform(5, 15, n)), 1)
    a = dice.uniform(-1.5, 1.5, n)
    b.cards("Leaf", where, np.stack((np.cos(a), np.sin(a), dice.uniform(0.2, 0.9, n)), 1), (0, 0, 1), dice.uniform(11, 15, n), 6 + (dice.random(n) < 0.35), (4, 4), WHITE, at - (0, 0, 10))


def door(color=THIRD, lamp=True):
    """A door of six panels in a stone frame, with a window over it, a step and a lamp."""
    b = Build("door")
    paint_ = paint(color)
    for s in (-1, 1):
        b.box("Trim", STONE, (20, 17, 236), (-2, s * 66, 0), edge=1.2)
    b.box("Trim", STONE, (22, 156, 20), (-1, 0, 236), edge=1.4, solid=True).box("Trim", STONE, (27, 166, 6), (1, 0, 256), edge=1.4, solid=True)
    b.box("Trim", STONE, (52, 176, 12), (22, 0, 0), edge=1.6)
    x = -14
    b.box("Paint", paint_, (5, 114, 196), (x, 0, 12), edge=0.2, grain="z")
    for s in (-1, 1):
        for z, h in ((26, 52), (86, 62), (156, 42)):
            b.box("Paint", paint_ * (0.9, 0.9, 0.9, 1), (2.4, 38, h), (x + 2.8, s * 26, z), edge=0.7, grain="z")
            b.box("Paint", paint_ * (1.08, 1.08, 1.08, 1), (2.6, 26, h - 12), (x + 4.4, s * 26, z + 6), edge=1.1, grain="z")
    b.box("Paint", paint_, (8, 114, 6), (x + 1, 0, 206), grain="y")
    b.add("Glass", WHITE, [(x, -56, 212), (x, 56, 212), (x, 56, 236), (x, -56, 236)], [(1, 0, 0)] * 4, [(0.55, 0.1), (0.7, 0.1), (0.7, 0.3), (0.55, 0.3)], [(0, 1, 2, 3)])
    for y in range(-48, 49, 12):
        b.tube("Iron", DARK, [(x + 3, y, 212), (x + 3, y, 236)], 0.8, 6)
    b.lathe("Brass", GOLD, [(0, 0), (2.2, 0), (2.2, 1), (1.1, 2), (1.1, 4), (2.6, 5), (2.9, 7), (2, 8.6), (0, 9)], (x + 5, 46, 104), pitch=-90, detail=14)
    b.lathe("Brass", GOLD, [(0, 0), (4, 0), (4, 0.8), (0, 1.4)], (x + 5, 0, 150), pitch=-90, detail=14)
    b.tube("Brass", GOLD, [(x + 7.5, 3.6 * np.sin(a), 147 - 3.6 * np.cos(a)) for a in np.linspace(-2.6, 2.6, 12)], 0.6, 6)
    b.solid((-4, -88, 0), (48, 88, 12))
    b.solid((-14, -58, 0), (-4, 58, 12))
    if lamp:
        b.box("Iron", DARK, (2, 9, 16), (1, 92, 196)).tube("Iron", DARK, [(1, 92, 206), (12, 92, 214), (18, 92, 210), (18, 92, 204)], 0.9, 6)
        b.lathe("Glow", "#ffdf9e", [(0, 0), (4, 0), (6, 14), (0, 14)], (18, 92, 186), detail=6, sharp=10)
        b.drum([(4.5, 0), (7.5, 15), (7, 19)], (18, 92, 186))
        b.lathe("Iron", DARK, [(6.6, 0), (7.6, 0), (7.2, 1.5), (2.5, 6), (1, 8), (0, 8)], (18, 92, 200), detail=6, sharp=10)
        b.lathe("Iron", DARK, [(0, -1.6), (4.6, -1.2), (4.6, 0), (0, 0)], (18, 92, 186), detail=6, sharp=10)
    return b


# ---- Roofs

TILE_WIDE, TILE_LONG = 21.0, 34.0
_X = np.array((-10.5, -8.2, -7.0, -4.6, -1.7, 1.7, 4.6, 7.0, 8.2, 10.5))
_H = np.array((0.0, 0.6, 1.6, 5.6, 7.6, 7.6, 5.6, 1.6, 0.6, 0.0))


def tiles(b, corner, along, up, wide, long, inset=(0.0, 0.0), tone=1.0):
    """Rows of curved tiles on a slope. `corner` is its lower left end, `inset` how far each side comes in for every cm up."""
    corner, along, up = np.asarray(corner, float), unit(np.asarray(along, float)), unit(np.asarray(up, float))
    out = np.cross(along, up)
    out = out * np.sign(out[2])
    dice = b.dice
    i, k = np.meshgrid(np.arange(int(np.ceil(wide / TILE_WIDE))), np.arange(int(np.ceil(long / TILE_LONG))), indexing="ij")
    i, k = i.ravel(), k.ravel()
    u, s = (i + 0.5) * wide / (i.max() + 1), k * long / (k.max() + 1)
    here = (u + 12 > inset[0] * s) & (u - 12 < wide - inset[1] * s)
    u, s = u[here], s[here]
    n = len(u)
    skew, lift, slide = dice.normal(0, 0.012, n), dice.normal(0.3, 0.45, n), dice.normal(0, 1.1, n)
    tint = np.clip(dice.normal(1.0, 0.13, n), 0.62, 1.35)[:, None] * (1 + dice.normal(0, 0.05, n)[:, None] * np.array((1, 0, -1)))
    odd = dice.random(n) < 0.05
    tint[odd] *= (1.25, 1.32, 1.35)
    rows = []
    for v, height, extra in ((0.0, 0.0, 0.0), (0.0, 2.1, 0.0), (long / (k.max() + 1) + 6.0, 0.0, -0.4)):   # lower edge, upper edge of its end, far end
        across = u[:, None] + _X[None] * (wide / (i.max() + 1) / TILE_WIDE) + skew[:, None] * v
        way = s[:, None] + slide[:, None] + v + 0 * across
        across = np.clip(across, inset[0] * way, np.maximum(wide - inset[1] * way, inset[0] * way))
        way = np.minimum(way, long)
        rows.append(corner + along * across[..., None] + up * way[..., None] + out * (_H[None] * (1 if v == 0 else 0.93) + height + extra + lift[:, None])[..., None])
    slope = np.gradient(_H, _X)
    face = unit(out[None] - along[None] * slope[:, None])
    m = len(_X)
    p = np.stack((rows[0], rows[1], rows[1], rows[2]), 1).reshape(-1, 3)                                  # the end has its own points: another way out
    nn = np.broadcast_to(np.stack((np.repeat(-up[None], m, 0), np.repeat(-up[None], m, 0), face, face)), (n, 4, m, 3)).reshape(-1, 3)
    uv = np.stack(((p @ along), (p @ up)), 1) / 100
    q = np.arange(m - 1)
    faces = np.concatenate([np.stack((a * m + q, a * m + q + 1, (a + 1) * m + q + 1, (a + 1) * m + q), 1) for a in (0, 2)])
    faces = (faces[None] + (np.arange(n) * 4 * m)[:, None, None]).reshape(-1, 4)
    c = np.concatenate((np.repeat(tint * tone, 4 * m, 0), np.ones((n * 4 * m, 1))), 1)
    b.add("Clay", c, p, nn, uv, faces)


def ridge(b, a, c, tone=1.0, radius=10.5):
    """Round tiles in mortar along a ridge."""
    a, c = np.asarray(a, float), np.asarray(c, float)
    long = np.linalg.norm(c - a)
    if long < 1:                                                  # the roof of a square house ends in a point
        return
    d = (c - a) / long
    side = unit(np.cross(d, (0, 0, 1))); up = np.cross(side, d)
    count = max(1, int(long // 34))
    t = np.linspace(-0.15, np.pi + 0.15, 9)
    for i in range(count):
        s = i * long / count
        shade = b.dice.normal(tone, 0.12)
        rows = []
        for v, r in ((0, radius + 1.2), (long / count + 5, radius - 1.4)):
            rows.append(a + d * (s + v) + side * (np.cos(t) * r)[:, None] + up * (np.sin(t) * r * 0.85 - 2 + b.dice.normal(0, 0.25))[:, None])
        b.sheet("Clay", (shade, shade * 0.98, shade * 0.95, 1), np.stack(rows), 2.0)
    b.tube("Plaster", "#d8cdb8", [a - up * 3, c - up * 3], 8.5, 6)


def hip_roof(b, depth, width, z, tone=1.0):
    """Four slopes with a wide overhang on rafters, as houses have here."""
    over, rise = 62, 0.44
    d, w = depth / 2 + over, width / 2 + over
    low, top = z + 6, z + 6 + d * rise
    r = w - d                                                    # half of the ridge
    long = d * np.hypot(1, rise)
    e, k = 1 / np.hypot(1, rise), d / long
    tiles(b, (-d, -w, low), (0, 1, 0), (e, 0, rise * e), 2 * w, long, (k, k), tone)
    tiles(b, (d, -w, low), (0, 1, 0), (-e, 0, rise * e), 2 * w, long, (k, k), tone)
    tiles(b, (-d, -w, low), (1, 0, 0), (0, e, rise * e), 2 * d, long, (k, k), tone)
    tiles(b, (-d, w, low), (1, 0, 0), (0, -e, rise * e), 2 * d, long, (k, k), tone)
    for x in (-1, 1):
        for y in (-1, 1):
            ridge(b, (x * (d - 4), y * (w - 4), low + 8), (0, y * r, top + 8), tone)
    ridge(b, (0, -r, top + 8), (0, r, top + 8), tone)
    # What is under the tiles: boards, their edge, and the ends of the rafters.
    b.add("Wood", BARE, [(-d, -w, z), (d, -w, z), (d, w, z), (-d, w, z)], [(0, 0, -1)] * 4, np.array(((0, 0), (0, 2 * d), (2 * w, 2 * d), (2 * w, 0))) / 100, [(0, 1, 2, 3)])
    under = [(-d, -w, low - 1), (d, -w, low - 1), (d, w, low - 1), (-d, w, low - 1), (0, -r, top - 1), (0, r, top - 1)]
    for f, n in (((0, 3, 5, 4), (-1, 0, 1)), ((1, 2, 5, 4), (1, 0, 1)), ((0, 1, 4, 4), (0, -1, 1)), ((2, 3, 5, 5), (0, 1, 1))):
        b.add("Clay", "#5c4030", [under[i] for i in f], [unit(np.array(n, float))] * 4, np.zeros((4, 2)), [(0, 1, 2, 3)])
    for s in (-1, 1):
        b.box("Wood", BARE, (3, 2 * w, 13), (s * (d - 1.5), 0, z - 5)).box("Wood", BARE, (2 * d - 6, 3, 13), (0, s * (w - 1.5), z - 5))
        for y in np.arange(-w + 20, w - 10, 52):
            b.box("Wood", BARE, (over + 2, 7, 10), (s * (depth / 2 + over / 2 - 1), y, z - 10))
        for x in np.arange(-d + 70, d - 60, 52):
            b.box("Wood", BARE, (7, over + 2, 10), (x, s * (width / 2 + over / 2 - 1), z - 10))
    b.hull([(x * d, y * w, z - 5) for x in (-1, 1) for y in (-1, 1)] + [(x * d, y * w, low + 6) for x in (-1, 1) for y in (-1, 1)] + [(0, -r, top + 14), (0, r, top + 14)])
    return top


def chimney(b, x, y, z, high=130):
    b.box("Plaster", DYED, (52, 64, high), (x, y, z - 60), edge=1.5, own=True)
    b.box("Trim", STONE, (62, 74, 7), (x, y, z - 60 + high), edge=1.2)
    for s in (-1, 1):
        b.box("Clay", "#e6d4ca", (44, 5, 24), (x, y + s * 18, z - 53 + high))
        b.box("Clay", "#f4e2d8", (50, 36, 3.4), (x, y + s * 11.5, z - 26 + high), roll=s * 32)
    b.solid((x - 30, y - 36, z - 60), (x + 30, y + 36, z - 53 + high))


def dish(b, x, y, z, yaw):
    """There is one on every roof."""
    b.tube("Iron", "#8d9294", [(x, y, z), (x, y, z + 62)], 1.8, 8)
    b.lathe("Enamel", "#d9d8d2", [(0, 0), (16, 2.2), (30, 7.5), (39, 13), (39, 13.8), (30, 8.6), (16, 3.2), (0, 1.0)], (x, y, z + 62), yaw=yaw, pitch=-55, detail=22)


def water_heater(b, x, y, z):
    """A tank and a sun panel, on every flat roof on this coast."""
    for s in (-1, 1):
        b.box("Iron", "#8d9294", (4, 4, 96), (x + 40, y + s * 60, z)).box("Iron", "#8d9294", (4, 4, 40), (x - 60, y + s * 60, z)).box("Iron", "#8d9294", (120, 4, 4), (x - 12, y + s * 60, z + 60), pitch=26)
    b.box("Enamel", "#1b2430", (118, 150, 7), (x - 18, y, z + 62), pitch=26, edge=0.8)
    b.box("Iron", "#b9bdbd", (122, 3, 9), (x - 18, y - 76, z + 61), pitch=26).box("Iron", "#b9bdbd", (122, 3, 9), (x - 18, y + 76, z + 61), pitch=26)
    b.lathe("Enamel", "#dcdbd4", [(0, -78), (18, -76), (24, -70), (24, 70), (18, 76), (0, 78)], (x + 44, y, z + 118), roll=90, detail=22)


def flat_roof(b, depth, width, z):
    for s in (-1, 1):
        for at, size in (((s * (depth / 2 - 11), 0, z), (22, width, 74)), ((0, s * (width / 2 - 11), z), (depth - 44, 22, 74))):
            b.box("Plaster", DYED, size, at, edge=1.5)
            b.box("Trim", STONE, (size[0] + (8 if size[0] < 30 else 0), size[1] + (8 if size[1] < 30 else 0), 7), (*at[:2], z + 74), edge=1.5)
            b.solid((at[0] - size[0] / 2, at[1] - size[1] / 2, z), (at[0] + size[0] / 2, at[1] + size[1] / 2, z + 81))
    h = z + 4
    d, w = depth / 2 - 20, width / 2 - 20
    b.add("Clay", (0.9, 0.85, 0.8, 1), [(-d, -w, h), (d, -w, h), (d, w, h), (-d, w, h)], [(0, 0, 1)] * 4, np.array(((-d, -w), (d, -w), (d, w), (-d, w))) / 100, [(0, 1, 2, 3)])
    b.solid((-depth / 2, -width / 2, z - 10), (depth / 2, width / 2, h))
    water_heater(b, depth * 0.2, width * 0.24, h)
    dish(b, depth * 0.3, -width * 0.36, h, 200)
    # A line with washing between two poles.
    for s in (-1, 1):
        b.tube("Wood", BARE, [(-60, s * width * 0.32, h), (-60, s * width * 0.32, h + 200)], 3.4, 8)
    b.rope("Cloth", "#e8e2d2", (-60, -width * 0.32, h + 192), (-60, width * 0.32, h + 192), 12, 0.5)
    y = -width * 0.27
    for color, wide, high in (("#e0658a", 118, 92), ("#e06a4e", 46, 62), ("#62c9d7", 46, 62), ("#e0c14e", 74, 48), ("#6c91e0", 52, 80), ("#9fd562", 96, 98)):
        if y + wide > width * 0.3:
            break
        laundry(b, (-60, y + wide / 2, h + 184 - 6 * (1 - (y / (width * 0.32)) ** 2)), wide, high, color)
        y += wide + 12


def laundry(b, at, wide, high, color):
    v, u = np.meshgrid(np.linspace(0, 1, 7), np.linspace(-0.5, 0.5, 9), indexing="ij")
    a = b.dice.uniform(0, 6, 2)
    x = (np.sin(u * 7 + a[0]) * 3 + np.sin(u * 13 + a[1]) * 1.4) * v + v * v * 7
    b.sheet("Cloth", color, np.stack((at[0] + x, at[1] + u * wide * (1 - 0.05 * v), at[2] - v * high), -1), 0.5)
    for s in (-1, 1):
        b.box("Wood", "#d8b483", (1.6, 1.2, 7), (at[0], at[1] + s * wide * 0.42, at[2] - 3), edge=0.2)


# ---- Shops. A room behind an opening in the wall that faces +X.

def awning(b, y, z, wide, out=135, x=0.0, rods=True, color=DYED):
    """Striped cloth on an iron frame, with a frill."""
    made = Build(f"awning{y}")
    stripes = max(4, int(round(wide / 32)))
    for i in range(stripes):
        stripe = paint("#e0d7c2") if i % 2 else color
        ys = np.linspace(-wide / 2 + i * wide / stripes, -wide / 2 + (i + 1) * wide / stripes, 5)
        t = np.linspace(0, 1, 7)[:, None]
        px = 3 + out * t
        pz = z - 42 * t - 7 * np.sin(t * np.pi) + 0 * ys[None]
        made.sheet("Cloth", stripe, np.stack(np.broadcast_arrays(px, ys[None], pz), -1), 0.6)
        if i == 0:
            made.covering([[(px[k, 0], q, pz[k, 0]) for q in (-wide / 2, wide / 2)] for k in range(7)], 3)  # A good place in the sun.
        h = np.linspace(0, 1, 4)[:, None]
        long = 11 + 7 * np.sqrt(np.clip(1 - ((ys - ys.mean()) / (wide / stripes / 2)) ** 2, 0, 1))
        made.sheet("Cloth", stripe, np.stack(np.broadcast_arrays(3 + out + 1.2 * np.sin(h * 3), ys[None], z - 42 - h * long[None]), -1), 0.6)
    made.tube("Iron", DARK, [(3 + out, -wide / 2, z - 42), (3 + out, wide / 2, z - 42)], 1.3, 8)
    for s in (-1, 1) if rods else ():
        made.tube("Iron", DARK, [(2, s * (wide / 2 - 1), z - 78), (3 + out, s * (wide / 2 - 1), z - 43)], 1.1, 8)
        made.tube("Iron", DARK, [(2, s * (wide / 2 - 1), z), (3 + out, s * (wide / 2 - 1), z - 43)], 0.9, 8)
    b.put(made, (x, y, 0))


def jar(b, color, at, radius, high, slot="Enamel"):
    shape = ((0, 0), (0.55, 0), (0.58, 0.03), (0.80, 0.16), (0.95, 0.31), (1, 0.45), (0.96, 0.60), (0.80, 0.74), (0.55, 0.84), (0.43, 0.89), (0.43, 0.94), (0.54, 1), (0.46, 1), (0.36, 0.975), (0, 0.965))
    b.lathe(slot, color, [(r * radius, z * high) for r, z in shape], at, detail=22 if high > 40 else 16)
    b.drum([(0.58 * radius, 0), (radius, 0.4 * high), (radius * 0.55, 0.84 * high), (0.54 * radius, high)], at, 8)


def shop(b, kind, y, wide, high, color, sign):
    """What stands in the room. The opening is `wide` by `high`, its floor 14 cm up, and the room 130 cm deep."""
    made, dice = Build(f"shop{kind}{y}"), b.dice
    deep, floor = 130, 14
    w = wide / 2 + 18
    made.add("Setts", (1.1, 1.0, 0.9, 1), [(-deep, -w, floor), (0, -w, floor), (0, w, floor), (-deep, w, floor)], [(0, 0, 1)] * 4, np.array(((-deep, -w), (0, -w), (0, w), (-deep, w))) / 100, [(0, 1, 2, 3)])
    top = high + 26
    inside = "#d9c8a4"
    made.wall("Plaster", inside, (-deep, -w, floor), (0, 1, 0), 2 * w, top)
    for s in (-1, 1):
        made.add("Plaster", inside, [(-deep, s * w, floor), (0, s * w, floor), (0, s * w, floor + top), (-deep, s * w, floor + top)], [(0, -s, 0)] * 4, np.array(((0, 0), (deep, 0), (deep, top), (0, top))) / 100, [(0, 1, 2, 3)])
    made.add("Wood", BARE, [(-deep, -w, floor + top), (0, -w, floor + top), (0, w, floor + top), (-deep, w, floor + top)], [(0, 0, -1)] * 4, np.array(((0, 0), (0, deep), (2 * w, deep), (2 * w, 0))) / 100, [(0, 1, 2, 3)])
    for s in (-1, 1):                                             # folded back doors
        for i in range(2):
            made.box("Paint", DYED, (4, 26, high - 4), (4 + i * 4.5, s * (wide / 2 + 14), floor), grain="z")
            for z in (floor + 14, floor + high * 0.52):
                made.box("Paint", dyed(0.86), (2, 17, high * 0.38), (10.6, s * (wide / 2 + 14), z), grain="z", edge=0.8)
    shelf = lambda z, d=26: made.box("Wood", BARE, (d, 2 * w - 8, 3), (-deep + d / 2, 0, z), solid=True)
    if kind in ("ceramics", "spices", "lamps"):
        for z in (72, 116, 160):
            shelf(floor + z)
    if kind == "ceramics":
        blues = ("#5883d2", "#5bbad7", "#dfdacc", "#4cb8ac", "#e06451", "#5e6ac8")
        for z in (72, 116, 160):
            for q in np.arange(-w + 18, w - 12, 25):
                if dice.random() < 0.6:
                    jar(made, blues[dice.integers(6)], (-deep + 13, q, floor + z + 3), dice.uniform(7, 10), dice.uniform(18, 32))
                else:
                    r = dice.uniform(10, 14)
                    made.lathe("Tiles", WHITE, [(0, 1), (r * 0.6, 1), (r, 3.4), (r, 4), (r * 0.6, 1.8), (0, 1.8)], (-deep + 9, q, floor + z + 3 + r), pitch=-76, detail=18)
        for i, q in enumerate(np.linspace(-w + 30, w - 30, 3)):
            jar(made, ("#5b84d5", "#e0c158", "#4bb8ad")[i], (-40, q, floor), 19, 50 + 6 * i)
    elif kind == "spices":
        colors = ("#e0644a", "#e0b243", "#b07340", "#d54a62", "#e0cc52", "#8fae4f", "#e0944e", "#c84881")
        for i in range(8):
            x, q = -30 - 44 * (i // 4), -w + 30 + (i % 4) * (2 * w - 60) / 3
            made.lathe("Cloth", "#cdb68c", [(0, 0), (17, 0), (20, 12), (19, 30), (21, 35), (19, 37), (16, 33)], (x, q, floor + 18 * (i // 4)), detail=14)
            made.lathe("Sand", colors[i], [(17.5, 32), (12, 37), (5, 43), (0, 45)], (x, q, floor + 18 * (i // 4)), detail=14)
            made.drum([(17, 0), (20.5, 12), (20.5, 35), (12, 38), (4, 44)], (x, q, floor + 18 * (i // 4)), 8)
        for z in (72, 116, 160):
            made.solid((-deep + 6, -w + 8, floor + z + 3), (-deep + 18, w - 8, floor + z + 24))   # jar beside jar
            for q in np.arange(-w + 14, w - 8, 17):
                made.lathe("Enamel", colors[dice.integers(8)], [(0, 0), (6, 0), (6.4, 2), (6.4, 15), (5, 18), (0, 18)], (-deep + 12, q, floor + z + 3), detail=12)
                made.lathe("Wood", BARE, [(5.2, 18), (5.2, 21), (0, 21.4)], (-deep + 12, q, floor + z + 3), detail=12)
    elif kind == "lamps":
        glass = ("#e05e50", "#e0ad4d", "#5cb9db", "#5fd5a0", "#b36be0", "#e0599a")
        for i in range(13):
            x, q, z, r = dice.uniform(-105, -12), -w + 18 + i * (2 * w - 36) / 12, dice.uniform(high - 95, high - 28), dice.uniform(9, 15)
            made.tube("Iron", GOLD, [(x, q, z + r), (x, q, floor + top)], 0.35, 5)
            made.lathe("Glow", glass[dice.integers(6)], [(0, -r), (r * 0.6, -r * 0.8), (r, 0), (r * 0.75, r * 0.7), (r * 0.4, r)], (x, q, z), detail=16)
            made.lathe("Brass", GOLD, [(r * 0.45, r * 0.95), (r * 0.5, r * 1.1), (r * 0.2, r * 1.35), (0, r * 1.4)], (x, q, z), detail=12)
            made.drum([(r * 0.6, -r * 0.8), (r, 0), (r * 0.5, r * 1.1)], (x, q, z), 8)
        for q in np.arange(-w + 20, w - 10, 30):
            jar(made, ("#a8702f", "#b9843a")[int(q) % 2], (-deep + 13, q, floor + 75), 9, 26, "Brass")
    elif kind == "rugs":
        for i in range(5):                                        # rolled up against the wall, and in a pile
            q = -w + 22 + i * 20
            made.lathe("Rugs", WHITE, [(0, 0), (9, 0), (9, 150), (0, 150)], (-deep + 20, q, floor), pitch=5, detail=14, solid=True)
        for i in range(9):
            made.box("Cloth", ("#d54b55", "#567cc8", "#e0a74d", "#48a073", "#db5494")[i % 5], (74 - i % 3 * 4, 100, 5), (-58, w - 66, floor + i * 5), yaw=dice.uniform(-3, 3), edge=1.8, solid=True)
        rug(made, (-deep + 4, 0.18 * w, floor + 60), 2)
    else:                                                         # bread and sweets behind a counter
        made.box("Paint", DYED, (46, 2 * w - 50, 84), (-54, 14, floor), edge=1.0, grain="z", solid=True).box("Trim", TRIM, (54, 2 * w - 42, 5), (-54, 14, floor + 84), edge=1.0, solid=True)
        for z in (92, 138, 184):
            shelf(floor + z)
            for q in np.arange(-w + 20, w - 14, 21):
                made.lathe("Sand", ("#c98a44", "#b87333", "#d9a35c")[dice.integers(3)], [(0, 0), (8, 0), (10, 4), (8, 8), (0, 10)], (-deep + 14, q, floor + z + 3), detail=12, squash=(1, dice.uniform(0.8, 1.15)), solid=True)
        for i in range(4):
            ring(made, "Sand", "#a8622b", (-54 + dice.uniform(-8, 8), -w + 70 + i * 32, floor + 90 + 2 * i), 9, 2.4)
    b.put(made, (0, y, 0))
    board = Build("board")
    board.box("Paint", color, (5, wide + 60, 40), (3, 0, 0), edge=0.8, grain="y")
    for z in (0, 37):
        board.box("Paint", GOLD, (7, wide + 62, 3), (4, 0, z), edge=0.5, grain="y")
    text(board, sign, (6, 0, 11), 19, GOLD)
    b.put(board, (0, y, floor + high + 8))


def ring(b, slot, color, at, radius, thick, detail=14):
    t = np.linspace(0, 2 * np.pi, detail + 1)
    b.tube(slot, color, np.stack((at[0] + radius * np.cos(t), at[1] + radius * np.sin(t), 0 * t + at[2]), 1), thick, 8, close=False)


def rug(b, at, which, wide=130, high=210, thick=1.2):
    """Hangs on a wall that faces +X, from `at`, the middle of its lower edge."""
    v, u = np.meshgrid(np.linspace(0, 1, 11), np.linspace(-0.5, 0.5, 9), indexing="ij")
    x = 1.2 + 1.0 * np.sin(u * 9 + which) * (1 - v) + 0.8 * np.sin(v * 5)
    uv = np.stack(((which + 0.5 + u) / 4, v), -1)
    b.sheet("Rugs", WHITE, np.stack((at[0] + x, at[1] + u * wide, at[2] + v * high), -1), thick, uv)
    for q in np.linspace(-0.49, 0.49, 40):
        b.tube("Cloth", "#dccfb4", [(at[0] + 1.5, at[1] + q * wide, at[2]), (at[0] + 1.5 + b.dice.uniform(-0.6, 0.8), at[1] + q * wide + b.dice.uniform(-0.8, 0.8), at[2] - 7)], 0.5, 4, close=False)


# ---- Whole houses

SHUT = {}


def _cut(f, *key):
    if (f, key) not in SHUT:
        SHUT[(f, key)] = f(*key)
    return SHUT[(f, key)]


def house(name, width, floors, roof="hip", bay=False, shops=(), depth=800, balcony=False):
    b, dice = Build(name), np.random.default_rng(len(name) * 7 + width)
    high, half, side = floors * FLOOR, depth / 2, width / 2
    count = int(width // 270)
    spots = [(i - (count - 1) / 2) * width / count for i in range(count)]
    middle = count // 2
    color = paint(ACCENT)
    holes = {-1: [], 1: []}
    fronts = Build("fronts")
    for out in (-1, 1):
        yaw = 0 if out > 0 else 180
        for floor in range(floors):
            for i, y in enumerate(spots):
                z = floor * FLOOR + 85
                at = lambda dz=0.0: (half * out, y, dz)
                if floor == 0 and i == middle:
                    holes[out].append((y - 58, y + 58, 12, 236, 18))
                    fronts.put(_cut(door), at(), yaw=yaw)
                elif floor == 0 and shops and out > 0:
                    kind, sign, board = shops[(i if i < middle else i - 1) % len(shops)]
                    holes[out].append((y - 95, y + 95, 14, 214, 22))
                    room = Build("room")
                    shop(room, kind, 0, 190, 200, board, sign)
                    fronts.put(room, (half, y, 0))
                    awning(fronts, y, 292, 236, x=half, color=paint(board, 1.6))
                elif bay and out < 0 and floor > 0 and i == middle:
                    continue
                elif balcony and floor > 0 and i == middle and out < 0:
                    holes[out].append((y - 52, y + 52, floor * FLOOR + 14, floor * FLOOR + 225, 14))
                    fronts.put(_cut(window, 211, 104, 1, 2), at(floor * FLOOR + 14), yaw=yaw)
                    _balcony(fronts, half, y, floor * FLOOR, yaw)
                else:
                    kind = 1 if floor == 0 and dice.random() < 0.55 else 0
                    holes[out].append((y - 50, y + 50, z, z + 140, 14))
                    fronts.put(_cut(window, 140, 100, int(dice.integers(4)), kind), at(z), yaw=yaw)
                    _lintel(fronts, half * out, y, z + 140, out)
                    leaf = _cut(shutter, 138, 50)
                    for s in (-1, 1):
                        open_ = 176 if dice.random() < 0.8 else dice.uniform(75, 150)
                        turn = (90 + open_ - 90) * s
                        hinge = np.array((2.5, s * 51, z + 1)) if out > 0 else np.array((-2.5, -s * 51, z + 1))
                        fronts.put(leaf, (half * out + hinge[0], y + hinge[1], hinge[2]), yaw=yaw + turn if s < 0 else yaw + turn + 180, color=color)
                    if floor == 1 and i % 2 == 0:
                        made = Build(f"box{y}{out}")
                        flower_box(made, 17, 0, 0)
                        fronts.put(made, (half * out, y, z - 24), yaw=yaw, color=color)
    b.put(fronts)
    b.wall("Plaster", DYED, (half, -side, 0), (0, 1, 0), width, high, [(h[0] + side, h[1] + side, *h[2:]) for h in holes[1]])
    b.wall("Plaster", DYED, (-half, side, 0), (0, -1, 0), width, high, [(side - h[1], side - h[0], *h[2:]) for h in holes[-1]])
    for s in (-1, 1):                                             # the sides have a few small windows
        small = [(half + x - 30, half + x + 30, f * FLOOR + 110, f * FLOOR + 200, 14) for f in range(1, floors) for x in ((-190, 170) if (f + (s > 0)) % 2 else (40,))]
        at = (-half, s * side, 0) if s < 0 else (half, s * side, 0)
        along = (1, 0, 0) if s < 0 else (-1, 0, 0)
        b.wall("Plaster", DYED, at, along, depth, high, small)
        for u0, u1, z0, _, _ in small:
            x = (at[0] + along[0] * (u0 + u1) / 2)
            b.put(_cut(window, 90, 60, int(dice.integers(4)), 0), (x, s * side, z0), yaw=90 * s)
    _foot(b, depth, width, holes)
    _corners(b, half, side, high)
    for floor in range(1, floors):                                # a band of stone around each floor
        z = floor * FLOOR - 7
        for s in (-1, 1):
            b.box("Trim", TRIM, (9, width + 18, 12), (s * (half + 4.5), 0, z), edge=1.5, own=False, solid=True).box("Trim", TRIM, (depth, 9, 12), (0, s * (side + 4.5), z), edge=1.5, own=False, solid=True)
            b.box("Trim", TRIM, (5, width + 10, 4), (s * (half + 2.5), 0, z - 4), edge=1.0, own=False)
    luck = np.random.default_rng(int(width))                      # its own, so that the rest of the house stays as it was
    for s in (-1, 1):                                             # glazed tiles under the band, a few of them lost
        for i in range(int(width // 24)):
            if luck.random() > 0.07:
                y = -width / 2 + 12 + (i + 0.5) * (width - 24) / int(width // 24)
                b.box("Tiles", paint((1, 1, 1, 1), luck.uniform(0.86, 1.1)), (3.2 + luck.uniform(0, 0.8), 23, 23), (s * (half + 0.8), y, FLOOR - 37 + luck.uniform(-0.4, 0.4)), edge=0.6, own=False, roll=luck.normal(0, 0.7))
    for x in (-half + 12, half - 12):                             # rain pipes
        b.tube("Iron", "#7d8283", [(x, side + 7, 14), (x, side + 7, high - 14)], 4.2, 8)
        for z in range(60, int(high), 130):
            b.box("Iron", "#6c7172", (11, 5, 3), (x, side + 4, z), edge=0.3)
    if bay:
        _cumba(b, spots[middle], half, floors, color)
    if roof == "hip":
        top = hip_roof(b, depth, width, high, dice.uniform(0.92, 1.05))
        chimney(b, 120, side * 0.45, high + 170)
        dish(b, 60, -side * 0.35, high + 150, 215)
    else:
        flat_roof(b, depth, width, high)
        for s in (-1, 1):
            b.box("Trim", TRIM, (14, width + 28, 12), (s * (half + 7), 0, high - 12), edge=2, own=False).box("Trim", TRIM, (depth, 14, 12), (0, s * (side + 7), high - 12), edge=2, own=False)
    # Solid: the walls with the shops left open, and the rooms above.
    door_ = spots[middle]
    _ground(b, (-half, -side), (half - 130 if shops else half, side), door_, (1, 0 if shops else 1))
    b.solid((-half, -side, FLOOR), (half, side, high))
    if shops:
        edges = [-side] + [v for i, y in enumerate(spots) if i != middle for v in (y - 95, y + 95)] + [side]
        for a, c in zip(edges[::2], edges[1::2]):
            _ground(b, (half - 130, a), (half, c), door_, (0, 1))
        for i, y in enumerate(spots):
            if i != middle:
                b.solid((half - 130, y - 95, 0), (half, y + 95, 14))
                b.solid((half - 130, y - 95, 230), (half, y + 95, FLOOR))
    return b


def _corners(b, half, side, high):
    """Hewn stones at the corners, long and short in turn. They stand out 2 cm, enough for a line of light and one of shade."""
    for sx in (-1, 1):
        for sy in (-1, 1):
            z, i = 62.0, 0
            while z < high - 26:
                tall = 27 + b.dice.uniform(-1.5, 1.5)
                if any(abs(z + tall / 2 - floor * FLOOR) < 24 for floor in range(1, 9)):  # the band of stone around the floor
                    z += 6
                    continue
                a, c = (44, 27) if i % 2 else (27, 44)
                b.box("Trim", paint(STONE, b.dice.uniform(0.92, 1.12)), (a, c, tall - 1.2), (sx * (half + 2 - a / 2), sy * (side + 2 - c / 2), z), edge=1.4, own=True, grain="x")
                z, i = z + tall, i + 1


def _lintel(b, x, y, z, out):
    """Three stones over a window, the middle one a little proud."""
    for dy, wide, tall, deep in ((-39, 42, 15, 3.0), (39, 42, 15, 3.0), (0, 35, 19, 4.6)):
        b.box("Trim", paint(STONE, b.dice.uniform(0.94, 1.10)), (deep * 2, wide, tall), (x, y + dy, z + 1), edge=1.1, own=True, grain="y")


def _ground(b, low, top, door_, open_):
    """The solid part of a ground floor, with a niche in front of the door at Y = `door_`. `open_`: whether it is on the -X and the +X side."""
    a, c, niche = door_ - 58, door_ + 58, 11
    if c < low[1] or a > top[1]:
        b.solid((*low, 0), (*top, FLOOR))
        return
    for y0, y1 in ((low[1], a), (c, top[1])):
        if y1 - y0 > 1:
            b.solid((low[0], y0, 0), (top[0], y1, FLOOR))
    b.solid((low[0] + niche * open_[0], a, 0), (top[0] - niche * open_[1], c, 236))
    b.solid((low[0], a, 236), (top[0], c, FLOOR))


def _balcony(b, half, y, z, yaw):
    made = Build("balcony")
    made.box("Trim", STONE, (80, 190, 12), (40, 0, 0), edge=1.5)
    for s in (-1, 1):
        made.plank("Trim", STONE, [(0, 0), (52, 0), (48, -9), (26, -16), (12, -32), (0, -44)], 14, (0, s * 66, 0))
    path = [(2, -92), (76, -92), (76, 92), (2, 92)]
    for h, r in ((100, 2.0), (22, 1.0)):
        made.tube("Iron", DARK, [(px, py, h) for px, py in path], r, 8)
    for (ax, ay), (cx, cy) in zip(path, path[1:]):
        n = int(np.hypot(cx - ax, cy - ay) // 11)
        for i in range(n + 1):
            px, py = ax + (cx - ax) * i / n, ay + (cy - ay) * i / n
            made.tube("Iron", DARK, [(px, py, 12), (px, py, 100)], 0.75, 6)
    for i, py in enumerate((-62, 62)):
        made.lathe("Clay", "#f4e2d8", [(0, 0), (9, 0), (13, 20), (14.5, 20), (14.5, 25), (12, 25), (11, 22), (0, 22)], (58, py, 12), detail=16)
        geraniums(made, (58, py, 36), (10, 10), 4)
    made.solid((0, -95, 0), (80, 95, 12))
    made.solid((74, -94, 12), (78, 94, 102))
    for s in (-1, 1):
        made.solid((0, 92 * s - 2, 12), (76, 92 * s + 2, 102))
        made.drum([(9, 0), (14.5, 21), (14.5, 25)], (58, 62 * s, 12))
    b.put(made, (half * (1 if yaw == 0 else -1), y, z), yaw=yaw)


def _foot(b, depth, width, holes):
    """Field stones at the foot of the walls, against the damp. Open where the doors are."""
    half, side = depth / 2, width / 2
    for out in (-1, 1):
        gaps = sorted((h[0] - 17, h[1] + 17) if h[2] < 13 else (h[0] - 30, h[1] + 30) for h in holes[out] if h[2] < 20)
        y = -side - 5
        for a, c in gaps + [(side + 5, None)]:
            if a - y > 4:
                high = 54
                b.box("Rubble", WHITE, (10, a - y, high), (out * (half + 1), (y + a) / 2, 0), edge=3.0, own=False)
                b.box("Trim", STONE, (13, a - y, 6), (out * (half + 1), (y + a) / 2, high), edge=1.6, own=False)
                b.solid((out * (half + 1) - 6.5, y, 0), (out * (half + 1) + 6.5, a, high + 6))
            y = c
    for s in (-1, 1):
        b.box("Rubble", WHITE, (depth + 2, 10, 54), (0, s * (side + 1), 0), edge=3.0, own=False)
        b.box("Trim", STONE, (depth + 5, 13, 6), (0, s * (side + 1), 54), edge=1.6, own=False)
        b.solid((-half - 2.5, s * (side + 1) - 6.5, 0), (half + 2.5, s * (side + 1) + 6.5, 60))


def _cumba(b, y, half, floors, color):
    """The closed wooden balcony of old Turkish houses, on brackets."""
    out, wide = 100, 230
    low, high = FLOOR + 4, (floors - 1) * FLOOR + 246
    x = -half - out / 2
    made = Build("cumba")
    body = color * (1.0, 1.0, 1.0, 1)
    made.box("Wood", BARE, (out + 6, wide + 10, 9), (0, 0, low), edge=1)
    boards = lambda z0, z1: [made.box("Paint", body * (*(np.ones(3) * made.dice.uniform(0.92, 1.05)), 1), size, at, edge=0.7) for z in np.arange(z0, z1 - 4, 13.2)
                             for size, at in (((3, wide - 8, 13), (-out / 2 + 1.5, 0, z)), ((out - 4, 3, 13), (2, -wide / 2 + 5.5, z)), ((out - 4, 3, 13), (2, wide / 2 - 5.5, z)))]
    for floor in range(1, floors):
        z = floor * FLOOR
        boards(max(z + 13, low + 9), z + 82)
        boards(z + 232, z + 246 if floor == floors - 1 else z + FLOOR + 13)
        made.box("Paint", TRIM, (9, wide + 8, 7), (-out / 2, 0, z + 80), edge=1).box("Paint", TRIM, (9, wide + 8, 7), (-out / 2, 0, z + 228), edge=1)
        for s in (-1, 1):
            made.box("Paint", TRIM, (out, 8, 7), (0, s * (wide / 2 - 2), z + 80), edge=1).box("Paint", TRIM, (out, 8, 7), (0, s * (wide / 2 - 2), z + 228), edge=1)
        for q in np.linspace(-1, 1, 4):
            made.box("Paint", TRIM, (8, 9, 142), (-out / 2 + 1, q * (wide / 2 - 5), z + 87), grain="z")
        pane = _cut(window, 141, 66, 1, 2)
        for i, q in enumerate((-1, 0, 1)):
            made.put(_only(pane, ("Paint", "Glass")), (-out / 2 + 7, q * (wide / 3 - 3), z + 87), yaw=180)
        for s in (-1, 1):
            made.put(_only(_cut(window, 141, 84, 2, 2), ("Paint", "Glass")), (2, s * (wide / 2 - 9), z + 87), yaw=90 * s)
        for i in range(12):                                       # lattice over the lower half, to look out without being seen
            q = -wide / 6 + 6 + i * (wide / 3 - 12) / 11
            made.box("Wood", BARE, (1.2, 1.8, 74), (-out / 2 - 1, q, z + 88), edge=0.2)
        for i in range(8):
            made.box("Wood", BARE, (1.2, wide / 3 - 10, 1.8), (-out / 2 - 1.6, 0, z + 90 + i * 10), edge=0.2)
    top = high
    made.box("Wood", BARE, (out + 26, wide + 34, 6), (-6, 0, top), edge=1)
    tiles(made, (-out / 2 - 20, -wide / 2 - 18, top + 7), (0, 1, 0), (1, 0, 0.32), wide + 36, out + 26)
    for s in (-1, 1):
        made.plank("Wood", BARE, [(out / 2, 0), (-out / 2 + 6, 0), (-out / 2 + 6, -8), (-8, -14), (18, -34), (34, -66), (out / 2, -84)], 12, (0, s * 84, low))
    made.solid((-out / 2, -wide / 2, low), (out / 2, wide / 2, top + 30))
    b.put(made, (x, y, 0))


def _only(build, slots):
    made = Build("part")
    made.parts = [part for part in build.parts if part[0] in slots]
    return made
