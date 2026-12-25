"""The land and the sea around the town, bent out of shape by noise, and what grows there. Everything is repeatable: same script, same shape."""
import numpy as np

from liman_build import DYED, WHITE, Build, paint
from liman_paint import mix, step, unit
from liman_tile import Tile
from town_houses import BARE, DARK, GOLD
from town_things import boulder, branch

SHORE, EDGE = -1500, 6000                                            # as in build_harbor.py


def grid(x, y):
    """Faces between points in rows and columns."""
    rows, cols = len(x), len(y)
    i, k = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    return np.stack((i * cols + k, i * cols + k + 1, (i + 1) * cols + k + 1, (i + 1) * cols + k), -1).reshape(-1, 4)


class Noise:
    """A field to ask for its value anywhere, in cm. It repeats after `wide`."""

    def __init__(self, wide, pixels=1024):
        self.tile = Tile(wide, wide, pixels)

    def at(self, field, x, y):
        t = self.tile
        u, v = np.asarray(x) / t.cm - 0.5, np.asarray(y) / t.cm - 0.5
        i, j = np.floor(u).astype(int), np.floor(v).astype(int)
        fx, fy = u - i, v - j
        pick = lambda a, b: field[(j + b) % t.rows, (i + a) % t.cols]
        return (pick(0, 0) * (1 - fx) + pick(1, 0) * fx) * (1 - fy) + (pick(0, 1) * (1 - fx) + pick(1, 1) * fx) * fy


def surface(b, slot, x, y, z, color=WHITE, faces=None):
    p = np.stack((*np.meshgrid(x, y, indexing="ij"), z), -1)
    n = unit(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
    n *= np.sign(n[..., 2:])
    b.add(slot, color, p.reshape(-1, 3), n.reshape(-1, 3), (p[..., :2] / 100).reshape(-1, 2), grid(x, y) if faces is None else faces)
    return p, n


def spread(near, far, cell, growth):
    """Places from 0 outward: every `cell` cm up to `near`, then ever further apart up to `far`."""
    at = list(np.arange(0, near + 1, cell))
    while at[-1] < far:
        cell *= growth
        at.append(at[-1] + cell)
    return np.array(at)


# ---- The sea

def sea():
    """The surface of the sea. Its corners stand 36 cm apart where the cat is, so the material can raise waves, and far apart at the horizon."""
    b = Build("SM_Sea")
    out = spread(5000, 400000, 36, 1.075)
    side = spread(6600, 400000, 36, 1.075)
    x, y = -out[::-1], np.concatenate((-side[:0:-1], side))
    surface(b, "Sea", x, y, np.zeros((len(x), len(y))))
    return b


def sea_bed():
    """The bottom by the quay: a shelf that falls away, ripples of sand, and ledges of rock with weed between them."""
    b = Build("SM_SeaBed")
    x, y = np.arange(-7600, 1, 55.0), np.arange(-7600, 7601, 55.0)
    gx, gy = np.meshgrid(x, y, indexing="ij")
    f = Noise(9000)
    big, rock, fine = f.tile.clouds(2400, 5, 701), f.tile.ridges(900, 6, 702), f.tile.clouds(260, 4, 703)
    out = -gx
    shelf = -175 - 205 * step(300, 3600, out + 900 * (f.at(big, gx, gy) - 0.5))
    ledge = step(0.50, 0.62, f.at(rock, gx, gy) + 0.25 * (f.at(big, gx + 3100, gy) - 0.5))
    z = shelf + 46 * (f.at(big, gx, gy) - 0.5) + 16 * (f.at(fine, gx, gy) - 0.5)
    z = z + ledge * (34 + 42 * f.at(rock, gx + 700, gy + 300))
    z = z + 3.0 * np.sin(gx * 0.045 + 5 * f.at(big, gx, gy)) * (1 - ledge)
    away = step(7600, 5200, np.maximum(out, np.abs(gy)))                # it ends level with the flat bottom further out
    z = mix(np.full_like(z, -392.0), z, away)
    surface(b, "SeaFloor", x, y, np.maximum(z, -392.0))
    dice = b.dice
    for _ in range(70):
        px, py = -dice.uniform(30, 4200) ** 1.0, dice.uniform(-6400, 6400)
        r = dice.uniform(24, 85)
        ground = z[np.argmin(np.abs(x - px)), np.argmin(np.abs(y - py))]
        boulder(b, (px, py, min(ground + r * 0.12, -80 - r)), (r * dice.uniform(0.9, 1.5), r, r * dice.uniform(0.5, 0.8)), "Rock", 14)
    return b


# ---- The land

def paving(name, x0, x1, seed):
    """Paving that has sunk and risen in a hundred years, by up to 1.8 cm, and is level where it meets walls and rims.
    What one sees is also what one walks on, so paws stay on the stones."""
    b = Build(name)
    x, y = np.linspace(x0, x1, int((x1 - x0) / 42) + 1), np.linspace(-EDGE, EDGE, 286)
    gx, gy = np.meshgrid(x, y, indexing="ij")
    f = Noise(6000)
    slow, quick = f.tile.clouds(620, 3, seed), f.tile.clouds(170, 3, seed + 1)
    z = 1.8 * np.clip(0.5 + 1.0 * (f.at(slow, gx, gy) - 0.5) + 0.55 * (f.at(quick, gx, gy) - 0.5), 0, 1)
    edge = np.minimum(np.minimum(gx - x0, x1 - gx), np.minimum(gy + EDGE, EDGE - gy))
    surface(b, "Setts" if name != "SM_PavingQuay" else "Ground", x, y, 0.05 + z * step(0, 140, edge), DYED)
    return b


def headland():
    """Where the town ends: a cape of limestone with ledges, steep towards the sea and the town, with dry grass on its shelves.
    X as in the world, from the sea to inland; Y from the end of the town outward."""
    b = Build("SM_Headland")
    x, y = np.arange(-4600, 9001, 68.0), np.arange(-120, 6001, 68.0)
    gx, gy = np.meshgrid(x, y, indexing="ij")
    f = Noise(16000)
    big, crag, fine = f.tile.clouds(3600, 6, 801, 0.55), f.tile.ridges(1300, 6, 802), f.tile.clouds(330, 4, 803)
    wander = 900 * (f.at(big, gx, gy + 5000) - 0.5) + 260 * (f.at(crag, gx + 900, gy) - 0.4)
    from_sea = step(-3300, -900, gx + wander)                         # 0 in the sea, 1 on land
    from_town = step(-40, 620, gy + 0.30 * wander * step(0, 500, gy))
    from_far = step(6000, 4200, gy + 0.4 * wander)
    high = from_sea * from_far * (0.25 + 0.75 * from_town)
    z = high * (520 + 760 * f.at(big, gx, gy) + 300 * step(1500, 6500, gx)) + 260 * (f.at(crag, gx, gy) - 0.4) * high
    shelf = 118 + 40 * f.at(big, gx + 4000, gy)                       # ledges: steep, then nearly level, then steep again
    k = z / shelf
    z = mix(z, (np.floor(k) + step(0.52, 1.0, k - np.floor(k))) * shelf, 0.72)
    z = z + 26 * (f.at(fine, gx, gy) - 0.5) * step(0, 60, z) - 470 * (1 - step(0.0, 0.12, high))
    z[:, 0] = -470                                                    # towards the town it stands up like a wall
    p = np.stack((gx, gy, z), -1)
    # The rock also leans out and in, which a height alone cannot do.
    lean = np.gradient(z, axis=0) / 68, np.gradient(z, axis=1) / 68
    push = 70 * (f.at(crag, gx + z * 2, gy + z * 3) - 0.45)
    p[..., 0] -= push * np.clip(lean[0], -1, 1)
    p[1:-1, 2:, 1] -= (push * np.clip(lean[1], -1, 1))[1:-1, 2:]
    n = unit(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
    faces = grid(x, y)
    level = n.reshape(-1, 3)[faces][:, :, 2].mean(1) > 0.80
    level &= p.reshape(-1, 3)[faces][:, :, 2].mean(1) > 40
    # The picture of rock is laid on from the side, the front or above, whichever each face looks at most.
    flat = p.reshape(-1, 3)
    side = np.abs(np.cross(flat[faces[:, 1]] - flat[faces[:, 0]], flat[faces[:, 3]] - flat[faces[:, 0]])).argmax(1)
    # The sea laid it down in layers, and rust and shells gave each its color.
    layers = np.stack([paint(c) for c in ("#ff9a6a", "#ffd9a0", "#ff7f6e", "#fff0d2", "#ffb45a", "#f79ac0", "#ffe6b8", "#e88ad0", "#ffc27a", "#ff8a5c")])
    at = (p[..., 2] + 130 * (f.at(big, gx * 1.7, gy * 1.7) - 0.5) + 60 * (f.at(crag, gx, gy) - 0.4) + 500) / 78
    low, part = np.floor(at).astype(int), step(0.62, 1.0, at - np.floor(at))[..., None]
    tint = layers[low % 10] * (1 - part) + layers[(low + 1) % 10] * part
    tint[..., :3] *= (0.82 + 0.36 * f.at(fine, gx, gy))[..., None]
    for axis, across in enumerate(((1, 2), (0, 2), (0, 1))):
        b.add("Rock", tint.reshape(-1, 4), flat, n.reshape(-1, 3), flat[:, across] / 270, faces[~level & (side == axis)])
    b.add("Scrub", "#ccff9a", p.reshape(-1, 3), n.reshape(-1, 3), (p[..., :2] / 100).reshape(-1, 2), faces[level])
    dice = b.dice
    for _ in range(46):                                               # fallen blocks at its foot
        i = dice.integers(4, len(x) - 60); j = dice.integers(2, len(y) - 20)
        if -160 < p[i, j, 2] < 60:
            r = dice.uniform(60, 190)
            boulder(b, p[i, j] + (0, 0, r * 0.1), (r * dice.uniform(0.9, 1.4), r, r * dice.uniform(0.6, 0.9)), "Rock", 16)
    return b


# ---- What grows there. The cells of the picture of leaves are in make_leaves.py.

def crown(b, places, middle, cell, low, high, up=(0, 0, 0.5), warm=0.0):
    """Leaves around a middle, dark inside and light outside."""
    n = len(places)
    out = places - middle
    deep = np.clip(np.linalg.norm(out, axis=1) / np.percentile(np.linalg.norm(out, axis=1), 92), 0.3, 1.05)
    tone = (0.45 + 0.60 * deep) * b.dice.uniform(0.82, 1.15, n)
    color = np.stack((tone * b.dice.uniform(0.95 + warm, 1.12 + warm, n), tone, tone * 0.95, np.ones(n)), 1)
    b.cards("Leaf", places, unit(out) * 0.6 + b.dice.normal(0, 0.5, (n, 3)) + (0, 0, 0.3), unit(b.dice.normal(size=(n, 3)) + up), b.dice.uniform(low, high, n), cell, (4, 4), color, middle)


def olive_tree():
    """An old olive: a short twisted trunk and a silver crown. 4 m high."""
    b = Build("SM_OliveTree")
    t, a = np.linspace(0, 1, 12), np.linspace(0, 2 * np.pi, 21)
    r = 21 - 6 * t + 15 * np.exp(-t * 7)
    wave = 1 + 0.24 * np.cos(3 * a[None] + t[:, None] * 4.4) + 0.10 * np.cos(7 * a[None] - t[:, None] * 6)
    p = np.stack((r[:, None] * np.cos(a)[None] * wave + 16 * np.sin(t * 2.6)[:, None], r[:, None] * np.sin(a)[None] * wave + 9 * np.sin(t * 4)[:, None], np.repeat((t * 125 - 6)[:, None], 21, 1)), -1)
    n = unit(np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0)))
    n *= np.sign((n[..., :2] * (p - p.mean(1, keepdims=True))[..., :2]).sum())
    b.add("Bark", "#b3a58e", p.reshape(-1, 3), n.reshape(-1, 3), np.stack((np.repeat(a[None], 12, 0) * 0.25, np.repeat(t[:, None], 21, 1) * 1.3), -1).reshape(-1, 2), grid(t, a))
    for i in range(0, 11, 2):
        b.hull(p[i:i + 3, :-1].reshape(-1, 3))
    end, knob = p[-1, :-1].mean(0), [(15, -3), (12, 4), (6, 8), (0, 9)]  # where the limbs meet
    b.lathe("Bark", "#b3a58e", knob, end, detail=14)
    b.drum(knob, end)
    tips = []
    for i in range(5):
        a = i * 2 * np.pi / 5 + b.dice.uniform(-0.3, 0.3)
        branch(b, (15 + 6 * np.cos(a), 5 + 6 * np.sin(a), 112), (np.cos(a), np.sin(a), b.dice.uniform(0.7, 1.3)), b.dice.uniform(105, 140), 9, 2, tips, color="#b3a58e", climb=8)
    at = np.array([q for q, _ in tips])
    places = [at[b.dice.integers(0, len(at), 620)] + b.dice.normal(0, 17, (620, 3))]
    for i in range(15):
        a, r = i * 2.39996, 142 * np.sqrt((i + 0.5) / 15)
        middle = np.array((15 + r * np.cos(a), 5 + r * np.sin(a), 262 + 66 * np.sqrt(max(0, 1 - (r / 165) ** 2)) + b.dice.uniform(-18, 18)))
        places.append(middle + unit(b.dice.normal(size=(52, 3)) + (0, 0, 0.3)) * b.dice.uniform(26, 58, (52, 1)) * (1, 1, 0.8))
    crown(b, np.concatenate(places), np.array((15, 5, 240)), 12, 34, 52)
    return b


def palm():
    """A date palm on the quay. 7 m to the crown."""
    b = Build("SM_Palm")
    z = np.arange(0, 640, 11.0)
    r = 17 + 9 * np.exp(-z / 45) + 2.2 * (np.arange(len(z)) % 2)       # the stumps of old fronds, ring on ring
    bend = lambda h: np.stack((26 * (h / 640) ** 2, 9 * np.sin(h / 260), h), -1)
    a = np.linspace(0, 2 * np.pi, 19)
    p = bend(z)[:, None] + np.stack((r[:, None] * np.cos(a)[None], r[:, None] * np.sin(a)[None], 3.5 * np.cos(9 * a[None] + np.arange(len(z))[:, None] * np.pi) * (z[:, None] > 0)), -1)
    n = unit(np.stack((np.repeat(np.cos(a)[None], len(z), 0), np.repeat(np.sin(a)[None], len(z), 0), 0.55 * np.where(np.arange(len(z)) % 2, 1, -1)[:, None] * np.ones(19)), -1))
    b.add("Bark", "#8f7a5e", p.reshape(-1, 3), n.reshape(-1, 3), np.stack((np.repeat(a[None], len(z), 0) * 0.2, np.repeat(z[:, None], 19, 1) / 100), -1).reshape(-1, 2), grid(z, a))
    for low in range(0, 640, 80):
        b.bar(bend(np.array(float(low))), bend(np.array(low + 80.0)), 19)
    top = bend(np.array(640.0))
    cell = np.array((13 % 4, 13 // 4)) / 4
    for i in range(46):
        way, lift = i * 2.39996, 1.25 - 1.75 * (i / 46) + b.dice.uniform(-0.08, 0.08)
        long = b.dice.uniform(215, 275)
        t = np.linspace(0, 1, 8)
        rise = lift - 1.9 * t ** 1.3 * (0.6 + 0.4 * (i / 46))           # each frond bows under its own weight
        ds = np.stack((np.cos(way) * np.cos(rise), np.sin(way) * np.cos(rise), np.sin(rise)), -1) * long / 7
        spine = top + np.concatenate((np.zeros((1, 3)), np.cumsum(ds[:-1], 0)))
        side = np.array((-np.sin(way), np.cos(way), 0))
        over = unit(np.cross(side, unit(np.gradient(spine, axis=0))))
        over *= np.sign(over[:, 2:] + 1e-6)
        tone = b.dice.uniform(0.72, 1.1) * (1 - 0.25 * (i / 46))
        for s in (-1, 1):                                             # its two halves stand up in a V
            rows = np.stack((spine, spine + (side * s * 0.92 + over * 0.34) * long * 0.21), 1)
            uv = np.stack((np.stack((np.full(8, 0.5), t), -1), np.stack((np.full(8, 0.5 + 0.5 * s), t), -1)), 1) / 4 * (0.985, 0.985) + cell + 0.002
            nn = unit(over - side * s * 0.34)
            b.parts.append(("Leaf", rows.reshape(-1, 3), np.repeat(unit(nn + (0, 0, 0.5)), 2, 0), uv.reshape(-1, 2), np.broadcast_to((tone, tone, tone * 0.92, 1.0), (16, 4)).copy(), np.array([f for k in range(7) for f in ((2 * k, 2 * k + 1, 2 * k + 3), (2 * k, 2 * k + 3, 2 * k + 2))])))
    for i in range(5):                                                # dates
        a = i * 1.3
        end = top + np.array((np.cos(a) * 46, np.sin(a) * 46, -42))
        b.tube("Bark", "#c78a35", [top + (0, 0, 4), top + (np.cos(a) * 34, np.sin(a) * 34, 6), end], 1.3, 5)
        for _ in range(16):
            b.lathe("Fruit", paint("#b0621e", b.dice.uniform(0.7, 1.2)), [(0, -2.6), (1.7, -1), (1.7, 1), (0, 2.6)], end + b.dice.normal(0, 5.5, 3), detail=6, sharp=80)
    return b


def shrub():
    """An oleander, 1.2 m high, for the cape, the hills and between the houses."""
    b = Build("SM_Shrub")
    places = []
    for i in range(9):
        a, r = i * 2.39996, 40 * np.sqrt((i + 0.5) / 9)
        places.append(np.array((r * np.cos(a), r * np.sin(a), 48 + b.dice.uniform(-12, 18))) + unit(b.dice.normal(size=(24, 3)) + (0, 0, 0.35)) * b.dice.uniform(14, 34, (24, 1)))
        b.tube("Bark", "#7f6d52", [(r * 0.2 * np.cos(a), r * 0.2 * np.sin(a), -4), (r * 0.7 * np.cos(a), r * 0.7 * np.sin(a), 44)], 1.5, 5, close=False)
    where = np.concatenate(places)
    where[:, 2] = np.maximum(where[:, 2], 6)
    crown(b, where, np.array((0, 0, 34.0)), 15, 32, 50, up=(0, 0, 1.4))
    return b


def tuft():
    """A clump of dry grass, 35 cm high."""
    b = Build("SM_Tuft")
    n = 13
    a = b.dice.uniform(0, 6.28, n)
    where = np.stack((b.dice.normal(0, 6, n), b.dice.normal(0, 6, n), np.full(n, -1.5)), 1)
    tone = b.dice.uniform(0.75, 1.2, n)
    b.cards("Leaf", where, np.stack((np.cos(a), np.sin(a), np.full(n, 0.2)), 1), unit(np.stack((b.dice.normal(0, 0.25, n), b.dice.normal(0, 0.25, n), np.ones(n)), 1)), b.dice.uniform(22, 38, n), np.where(b.dice.random(n) < 0.8, 10, 11), (4, 4), np.stack((tone * 1.08, tone, tone * 0.8, np.ones(n)), 1), (0, 0, -60))
    return b


def cascade():
    """Bougainvillea that hangs over a rail or the edge of a wall, towards -X. 1.7 m wide."""
    b = Build("SM_Cascade")
    n = 330
    t = b.dice.uniform(0, 1, n) ** 0.8
    y = b.dice.normal(0, 38, n) * (1 - 0.35 * t)
    fall = 118 * t * (0.65 + 0.35 * np.cos(y / 24 + 1.1))
    where = np.stack((-6 - 26 * np.sin(np.clip(t * 1.5 + 0.2, 0, 1.6)) - np.abs(b.dice.normal(0, 7, n)), y, 12 + 14 * np.cos(t * 1.5) - fall), 1)
    face = np.stack((-np.ones(n), b.dice.normal(0, 0.6, n), b.dice.normal(0.45, 0.5, n)), 1)
    tone = b.dice.uniform(0.75, 1.15, n) * (0.72 + 0.28 * np.clip(-where[:, 0] / 34, 0, 1))
    b.cards("Leaf", where, face, unit(np.stack((np.full(n, -0.4), b.dice.normal(0, 0.6, n), np.full(n, -0.7)), 1)), b.dice.uniform(22, 34, n), np.where(b.dice.random(n) < 0.78, 9, 8), (4, 4), np.stack((tone, tone, tone, np.ones(n)), 1), np.stack((np.full(n, 30.0), where[:, 1], where[:, 2] - 14), 1).repeat(4, 0))
    return b


def parasol():
    """Shade for a table in the tea garden: cloth over eight ribs, thin enough for the sun to shine through."""
    b = Build("SM_Parasol")
    b.lathe("Trim", "#cfc3ab", [(26, 0), (26, 7), (23, 9), (6, 10)], detail=20).lathe("Wood", BARE, [(2.6, 9), (2.5, 120), (2.3, 252), (0, 253)], detail=12)
    b.lathe("Brass", GOLD, [(0, 252), (3.4, 254), (4.2, 258), (2.2, 263), (0, 266)], detail=12).lathe("Brass", GOLD, [(4.4, 168), (4.4, 176), (2.6, 178)], detail=12)
    ribs = 8
    for i in range(ribs):
        a0, a1 = i * 2 * np.pi / ribs, (i + 1) * 2 * np.pi / ribs
        u, t = np.linspace(0, 1, 7)[None], np.linspace(0, 1, 8)[:, None]
        a, sag = a0 + (a1 - a0) * u, np.sin(u * np.pi)
        r = (5 + 143 * t) * (1 - 0.055 * sag * t)
        z = 250 - 46 * t ** 1.25 - 4.5 * sag * t
        cloth = DYED if i % 2 == 0 else paint("#f3ead6")
        top = np.stack(np.broadcast_arrays(r * np.cos(a), r * np.sin(a), z), -1)
        b.sheet("Cloth", cloth, top, 0.5)
        for half in ((0, 2, 3), (3, 4, 6)):
            b.covering(top[[0, 2, 4, 7]][:, half], 3)
        h = np.linspace(0, 1, 3)[:, None]
        rim, drop = 148 * (1 - 0.055 * np.sin(u * np.pi)), 9 + 5 * np.sin(u * np.pi)
        b.sheet("Cloth", cloth, np.stack(np.broadcast_arrays(rim * np.cos(a), rim * np.sin(a), 204 - 4.5 * np.sin(u * np.pi) - h * drop), -1), 0.5)
        b.tube("Wood", BARE, [(4 * np.cos(a0), 4 * np.sin(a0), 247), (76 * np.cos(a0), 76 * np.sin(a0), 224.5), (146 * np.cos(a0), 146 * np.sin(a0), 202.5)], 0.9, 6)
        b.tube("Wood", BARE, [(4 * np.cos(a0), 4 * np.sin(a0), 172), (76 * np.cos(a0), 76 * np.sin(a0), 223.5)], 0.7, 6)
    b.drum([(26, 0), (26, 8)], detail=10)
    b.drum([(2.6, 8), (2.6, 200)], detail=6)
    return b
