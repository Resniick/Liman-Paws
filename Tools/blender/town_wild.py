"""What grows and lies about outside the towns: pines, oaks, ferns, grasses and wild flowers, boulders and fallen trunks.

The numbers of the leaves are their parts in the picture that make_wild.py paints.
"""
import numpy as np

from liman_build import DYED, WHITE, Build, paint
from liman_paint import unit
from town_things import boulder, branch

PINE, OAK, FERN, BEACH, TALL, POPPY, DAISY, LAVENDER, CLOVER, NEEDLES, RIBBONS, BRACKEN, CORNFLOWER, REED = (0, 1), (2, 3), 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15


def _trunk(b, color, path, radii, roots=0.0, detail=16, solid=True):
    """A trunk along a path, with ridges, wider at its foot. Its bark runs along it."""
    p, r = np.asarray(path, float), np.asarray(radii, float)
    a = np.linspace(0, 2 * np.pi, detail + 1)
    high = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))))
    wave = 1 + 0.07 * np.cos(5 * a[None] + high[:, None] * 0.011) + roots * np.exp(-high / 45)[:, None] * (0.55 + 0.45 * np.cos(4 * a[None] + 0.8))
    ring = p[:, None] + np.stack((np.cos(a)[None] * r[:, None] * wave, np.sin(a)[None] * r[:, None] * wave, np.zeros((len(p), detail + 1))), -1)
    n = unit(np.stack((np.repeat(np.cos(a)[None], len(p), 0), np.repeat(np.sin(a)[None], len(p), 0), np.zeros((len(p), detail + 1))), -1))
    i, k = np.meshgrid(np.arange(len(p) - 1), np.arange(detail), indexing="ij")
    w = detail + 1
    uv = np.stack((np.repeat(a[None], len(p), 0) * 0.25, np.repeat(high[:, None] / 100, w, 1)), -1)
    b.add("Bark", color, ring.reshape(-1, 3), n.reshape(-1, 3), uv.reshape(-1, 2), np.stack((i * w + k, i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k), -1).reshape(-1, 4))
    if solid:
        for m in range(2 if roots else 0, len(p) - 1, 2):
            b.hull(ring[m:m + 3, :-1].reshape(-1, 3))
        for k in range(4 if roots else 0):                             # its foot: each root by itself, or the hollows between them would be filled
            off = (a[:-1] - (2 * np.pi * k - 0.8) / 4 + np.pi) % (2 * np.pi) - np.pi
            for m in (0, 1):
                b.hull(np.concatenate((ring[m:m + 2, :-1][:, np.abs(off) < np.pi / 4 + 2 * np.pi / detail].reshape(-1, 3), p[m:m + 2])))


def _leaves(b, places, middle, cells, low, high, up=(0, 0, 0.7), inner=0.42, tint=(1, 1, 1)):
    """Twigs around a middle: dark inside the crown and light at its outside, all lit as one round shape."""
    n = len(places)
    out = places - middle
    far = np.linalg.norm(out, axis=1)
    deep = np.clip(far / np.percentile(far, 92), 0.25, 1.05)
    tone = (inner + (1.06 - inner) * deep ** 1.4) * b.dice.uniform(0.80, 1.16, n)
    color = np.stack((tone * b.dice.uniform(0.92, 1.14, n) * tint[0], tone * tint[1], tone * 0.95 * tint[2], np.ones(n)), 1)
    b.cards("Wild", places, unit(out) * 0.6 + b.dice.normal(0, 0.5, (n, 3)) + (0, 0, 0.35), unit(b.dice.normal(size=(n, 3)) * 0.8 + unit(out) * 0.7 + up), b.dice.uniform(low, high, n), b.dice.choice(np.atleast_1d(cells), n), (4, 4), color, middle)


def _clump(dice, middle, radius, count, flat=0.7):
    d = unit(dice.normal(size=(count, 3)) + (0, 0, 0.35))
    return np.asarray(middle) + d * radius * dice.uniform(0.45, 1.0, (count, 1)) ** 0.6 * (1, 1, flat)


def stone_pine():
    """The pine of these coasts: a tall bare trunk and a crown like an umbrella. 9 m high."""
    b = Build("SM_StonePine")
    t = np.linspace(0, 1, 11)
    path = np.stack((46 * np.sin(t * 2.2), 20 * np.sin(t * 3.4), t * 640 - 12), 1)
    _trunk(b, "#c98f68", path, 27 - 12 * t + 14 * np.exp(-t * 14), 0.35)
    top, places = path[-1], []
    for i in range(24):
        a, r = i * 2.39996, 330 * np.sqrt((i + 0.5) / 24)
        spot = top + (r * np.cos(a), r * np.sin(a), 175 + 78 * np.sqrt(max(0.0, 1 - (r / 360) ** 2)) + b.dice.uniform(-14, 14))
        low = top - (0, 0, b.dice.uniform(0, 90) * (i % 3 > 0))
        way = np.linspace(0, 1, 6)[:, None]
        b.tube("Bark", "#a97a5c", low + (spot - low) * way * (1, 1, 1) + (0, 0, 1) * (np.sin(way * np.pi) * -26), np.linspace(9.5 - 0.15 * i, 2.5, 6), 6, close=False)
        places.append(_clump(b.dice, spot, 100, 58, 0.46))
    _leaves(b, np.concatenate(places), top + (0, 0, 70), PINE, 58, 88, up=(0, 0, 1.1), inner=0.35)
    return b


def red_pine():
    """Straight and pointed, with loose branches in rings. 12 m high."""
    b = Build("SM_RedPine")
    t = np.linspace(0, 1, 13)
    path = np.stack((14 * np.sin(t * 5), 11 * np.sin(t * 4 + 1), t * 1130 - 12), 1)
    _trunk(b, "#b7825f", path, 25 * (1 - t) ** 0.8 + 2.5 + 12 * np.exp(-t * 20), 0.35)
    places, middles = [], []
    for i in range(46):
        k = i / 46
        z = 250 + 870 * k
        a, long = i * 2.39996 + b.dice.uniform(-0.2, 0.2), (250 * (1 - k) ** 0.75 + 26) * b.dice.uniform(0.78, 1.12)
        foot = np.array((np.interp(z, path[:, 2], path[:, 0]), np.interp(z, path[:, 2], path[:, 1]), z))
        tip = foot + (np.cos(a) * long, np.sin(a) * long, long * (0.10 + 0.45 * k))
        way = np.linspace(0, 1, 5)[:, None]
        b.tube("Bark", "#8f6a52", foot + (tip - foot) * way - (0, 0, 1) * np.sin(way * np.pi) * long * 0.07, np.linspace(5.5 - 3 * k, 1.4, 5), 5, close=False)
        for part in (0.55, 0.92):
            places.append(_clump(b.dice, foot + (tip - foot) * part, 34 + long * 0.17, 17, 0.55))
    places.append(_clump(b.dice, path[-1] + (0, 0, 10), 34, 22, 1.4))
    where = np.concatenate(places)
    axis = np.stack((0 * where[:, 0], 0 * where[:, 0], where[:, 2] - 60), 1)
    n = len(where)
    out = where - axis
    far = np.linalg.norm(out[:, :2], axis=1) / (250 * (1 - np.clip((where[:, 2] - 250) / 900, 0, 0.97)) ** 0.75 + 30)
    tone = (0.42 + 0.62 * np.clip(far, 0, 1.05)) * b.dice.uniform(0.80, 1.15, n)
    b.cards("Wild", where, unit(out) * 0.6 + b.dice.normal(0, 0.5, (n, 3)) + (0, 0, 0.35), unit(b.dice.normal(size=(n, 3)) * 0.7 + unit(out) + (0, 0, 0.7)), b.dice.uniform(56, 86, n), b.dice.choice(PINE, n), (4, 4),
            np.stack((tone * 0.92, tone * 0.98, tone * 0.98, np.ones(n)), 1), axis.repeat(4, 0))
    return b


def oak():
    """A broad old oak. 9 m high."""
    b = Build("SM_Oak")
    t = np.linspace(0, 1, 9)
    path = np.stack((16 * np.sin(t * 2.6), -12 * np.sin(t * 2), t * 250 - 12), 1)
    _trunk(b, "#9a866c", path, 40 - 11 * t + 26 * np.exp(-t * 7), 0.4, 20)
    knob = [(28, -6), (24, 8), (10, 16), (0, 17)]
    b.lathe("Bark", "#9a866c", knob, path[-1], detail=16)
    b.drum(knob, path[-1])
    tips = []
    for i in range(7):
        a = i * 2 * np.pi / 7 + b.dice.uniform(-0.25, 0.25)
        branch(b, path[-1] + (10 * np.cos(a), 10 * np.sin(a), -b.dice.uniform(5, 40)), (np.cos(a), np.sin(a), b.dice.uniform(0.45, 1.3)), b.dice.uniform(180, 240), 14, 2, tips, color="#9a866c")
    at = np.array([q for q, _ in tips])
    places = [at[b.dice.integers(0, len(at), 700)] + b.dice.normal(0, 26, (700, 3))]
    for i in range(34):
        a, r = i * 2.39996, 335 * np.sqrt((i + 0.5) / 34)
        middle = (r * np.cos(a), r * np.sin(a), 470 + 270 * np.sqrt(max(0.0, 1 - (r / 380) ** 2)) - 40 + b.dice.uniform(-40, 40))
        places.append(_clump(b.dice, middle, b.dice.uniform(78, 118), 54, 0.75))
    _leaves(b, np.concatenate(places), np.array((0, 0, 430.0)), OAK, 60, 92, inner=0.36)
    return b


def young_oak():
    """A bush, or a tree that is still one. 2 m high."""
    b = Build("SM_OakBush")
    places = []
    for i in range(8):
        a, r = i * 2.39996, 62 * np.sqrt((i + 0.5) / 8)
        spot = np.array((r * np.cos(a), r * np.sin(a), b.dice.uniform(80, 150)))
        b.tube("Bark", "#8f7a5e", [(r * 0.15 * np.cos(a), r * 0.15 * np.sin(a), -4), spot * (0.6, 0.6, 0.5), spot], [3.6, 2.6, 1.3], 5, close=False)
        places.append(_clump(b.dice, spot, 52, 26, 0.8))
    where = np.concatenate(places)
    where[:, 2] = np.maximum(where[:, 2], 8)
    _leaves(b, where, np.array((0, 0, 62.0)), OAK, 42, 62, inner=0.42)
    return b


def fern():
    """Its fronds bow outward from the middle. 60 cm high."""
    b = Build("SM_Fern")
    for i in range(13):
        way, lift = i * 2.39996, 1.25 - 0.55 * (i / 13) + b.dice.uniform(-0.1, 0.1)
        long, wide = b.dice.uniform(62, 88), 0.40
        t = np.linspace(0, 1, 7)
        rise = lift - 1.55 * t ** 1.2
        steps = np.stack((np.cos(way) * np.cos(rise), np.sin(way) * np.cos(rise), np.sin(rise)), -1) * long / 6
        spine = np.array((np.cos(way) * 3, np.sin(way) * 3, -2)) + np.concatenate((np.zeros((1, 3)), np.cumsum(steps[:-1], 0)))
        side = np.array((-np.sin(way), np.cos(way), 0))
        over = unit(np.cross(side, unit(np.gradient(spine, axis=0))))
        over *= np.sign(over[:, 2:] + 1e-6)
        cell = BRACKEN if i % 13 == 11 else FERN
        base, tone = np.array((cell % 4, cell // 4)) / 4, b.dice.uniform(0.75, 1.15)
        for s in (-1, 1):
            rows = np.stack((spine, spine + (side * s * 0.96 + over * 0.20) * long * wide), 1)
            uv = np.stack((np.stack((np.full(7, 0.5), t), -1), np.stack((np.full(7, 0.5 + 0.5 * s), t), -1)), 1) / 4 * 0.985 + base + 0.002
            b.parts.append(("Wild", rows.reshape(-1, 3), np.repeat(unit(over - side * s * 0.2 + (0, 0, 0.4)), 2, 0), uv.reshape(-1, 2), np.broadcast_to((tone, tone, tone, 1.0), (14, 4)).copy(),
                            np.array([f for k in range(6) for f in ((2 * k, 2 * k + 1, 2 * k + 3), (2 * k, 2 * k + 3, 2 * k + 2))])))
    return b


def _tussock(name, cells, count, spread, low, high, lean=0.25, tint=(1, 1, 1)):
    """A clump of blades that stand up from the ground."""
    b = Build(name)
    a = np.arange(count) * 2.39996 + b.dice.uniform(-0.3, 0.3, count)
    r = spread * np.sqrt((np.arange(count) + 0.5) / count)
    where = np.stack((r * np.cos(a), r * np.sin(a), np.full(count, -2.0)), 1)
    tone = b.dice.uniform(0.80, 1.18, count)
    face = a + np.pi / 2 + b.dice.normal(0, 0.7, count)
    up = np.stack((np.cos(a) * lean * r / spread + b.dice.normal(0, 0.12, count), np.sin(a) * lean * r / spread + b.dice.normal(0, 0.12, count), np.ones(count)), 1)
    b.cards("Wild", where, np.stack((np.cos(face), np.sin(face), np.full(count, 0.15)), 1), unit(up), b.dice.uniform(low, high, count), np.asarray(cells)[np.arange(count) % len(cells)], (4, 4),
            np.stack((tone * tint[0], tone * tint[1], tone * tint[2], np.ones(count)), 1), (0, 0, -90))
    return b


def beach_grass():
    return _tussock("SM_BeachGrass", (BEACH,), 15, 26, 58, 92, 0.45)


def tall_grass():
    return _tussock("SM_TallGrass", (TALL, TALL, TALL, CLOVER), 14, 24, 42, 70, 0.35)


def meadow():
    """Grass and small flowers, low enough to walk through."""
    return _tussock("SM_Meadow", (CLOVER, TALL, CLOVER, DAISY, TALL), 14, 34, 24, 38, 0.3)


def poppies():
    return _tussock("SM_Poppies", (POPPY, TALL, POPPY), 9, 26, 40, 58, 0.25)


def daisies():
    return _tussock("SM_Daisies", (DAISY, CORNFLOWER, DAISY), 9, 24, 34, 50, 0.25)


def lavender():
    return _tussock("SM_Lavender", (LAVENDER,), 16, 24, 44, 60, 0.55)


def reeds():
    return _tussock("SM_Reeds", (REED,), 14, 36, 130, 185, 0.15)


def sea_grass():
    """Meadows of it stand on the bottom of the Aegean."""
    return _tussock("SM_SeaGrass", (RIBBONS,), 15, 38, 45, 80, 0.3)


def starfish():
    b = Build("SM_Starfish")
    a = np.linspace(0, 2 * np.pi, 61)
    for k, (share, high) in enumerate(((1.0, 0.0), (0.72, 1.5), (0.36, 2.3))):
        r = (4.2 + 7.0 * np.abs(np.cos(a * 2.5)) ** 1.6) * share
        ring = np.stack((np.cos(a) * r, np.sin(a) * r, np.full(61, high)), 1)
        if k:
            p = np.concatenate((last, ring))
            b.add("Horn", "#d9552e", p, unit(p * (0.6, 0.6, 0) + (0, 0, 4)), p[:, :2] / 10, [(i, i + 1, i + 62, i + 61) for i in range(60)])
        last = ring
    p = np.concatenate((last, [(0, 0, 2.7)]))
    b.add("Horn", "#e8743f", p, [(0, 0, 1)] * 62, p[:, :2] / 10, [(i, i + 1, 61) for i in range(60)])
    return b


def crag():
    """A group of rocks to climb about on, up to 1.7 m high."""
    b = Build("SM_Crag")
    for x, y, r, h in ((0, 0, 150, 1.05), (165, 70, 95, 0.8), (-120, 120, 80, 0.75), (60, -150, 70, 0.7)):
        boulder(b, (x, y, r * h * 0.55), (r * b.dice.uniform(1.0, 1.25), r, r * h), detail=26, color="#d9cfba", solid=True)
    return b


def stone():
    b = Build("SM_Stone")
    boulder(b, (0, 0, 14), (46, 38, 30), detail=18, color="#d9cfba", solid=True)
    return b


def log():
    """A fallen pine, half sunk in, with ferns' work begun on it: moss above and shelves of fungus at its side."""
    b = Build("SM_Log")
    t = np.linspace(0, 1, 9)
    a = np.linspace(0, 2 * np.pi, 19)
    r = 34 - 9 * t
    ring = np.stack((np.repeat((t * 430 - 215)[:, None], 19, 1), r[:, None] * np.cos(a)[None] * (1 + 0.05 * np.cos(5 * a))[None] + 8 * np.sin(t * 3)[:, None], r[:, None] * np.sin(a)[None] + 22), -1)
    n = unit(np.stack((np.zeros((9, 19)), np.repeat(np.cos(a)[None], 9, 0), np.repeat(np.sin(a)[None], 9, 0)), -1))
    i, k = np.meshgrid(np.arange(8), np.arange(18), indexing="ij")
    faces = np.stack((i * 19 + k, i * 19 + k + 1, (i + 1) * 19 + k + 1, (i + 1) * 19 + k), -1).reshape(-1, 4)
    moss = np.clip((np.sin(a)[None] - 0.35) * 2.2, 0, 1) * np.clip(0.5 + 0.8 * np.sin(t * 9)[:, None], 0.15, 1)
    color = paint("#a98468")[None, None] * (1 - moss[..., None]) + paint("#7f9c46")[None, None] * moss[..., None]
    color[..., 3] = 1
    b.add("Bark", color.reshape(-1, 4), ring.reshape(-1, 3), n.reshape(-1, 3), np.stack((np.repeat(a[None], 9, 0) * 0.3, np.repeat(t[:, None], 19, 1) * 4.3), -1).reshape(-1, 2), faces)
    for m in range(0, 8, 2):
        b.hull(ring[m:m + 3, :-1].reshape(-1, 3))
    for end, s in ((0, -1), (-1, 1)):
        p = np.concatenate((ring[end], ring[end].mean(0)[None]))
        b.add("Wood", "#c49a6a", p, [(s, 0, 0)] * 20, p[:, 1:] / 100, [(m, m + 1, 19) for m in range(18)])
    for x, z, w in ((-60, 24, 11), (-40, 32, 8), (30, 22, 12), (52, 30, 9)):
        b.lathe("Horn", "#d9a56a", [(0, -1.5), (w, 0), (w * 0.9, 2.2), (0, 3)], (x, -29 + (x + 215) * 0.02, z), detail=14, squash=(1.0, 0.7))
        b.drum([(w, -1), (w * 0.9, 2.6)], (x, -29 + (x + 215) * 0.02, z), squash=(1.0, 0.7))
    b.tube("Bark", "#a98468", [(110, 10, 34), (130, 34, 70), (138, 40, 96)], [7, 5, 2.5], 7)
    b.bar((110, 10, 34), (130, 34, 70), 6)
    return b


def mushrooms():
    b = Build("SM_Mushrooms")
    for x, y, s in ((0, 0, 1.0), (11, 5, 0.7), (-8, 9, 0.8), (4, -11, 0.55), (-12, -5, 0.45)):
        b.lathe("Horn", "#efe6d2", [(2.0 * s, -1), (1.5 * s, 4 * s), (1.6 * s, 9 * s)], (x, y, 0), detail=9)
        b.lathe("Fruit", "#b5432e" if s > 0.6 else "#c4683a", [(1.5 * s, 8 * s), (6.2 * s, 8.4 * s), (5.6 * s, 10.6 * s), (3.4 * s, 12.6 * s), (0, 13.4 * s)], (x, y, 0), detail=16, sharp=60)
    return b


def driftwood():
    """A bough that the sea has washed white."""
    b = Build("SM_Driftwood")
    grey = "#e2d6c0"
    t = np.linspace(0, 1, 9)
    main = np.stack((t * 230 - 115, 16 * np.sin(t * 4), 9 + 13 * np.sin(t * 2.6)), 1)
    b.tube("Wood", grey, main, np.linspace(11, 4, 9), 9)
    for m in range(0, 8, 2):
        b.bar(main[m], main[m + 2], 9)
    for k, way, long in ((3, (0.5, 0.8, 0.5), 62), (5, (0.4, -0.7, 0.65), 78), (6, (0.7, 0.5, 0.35), 44)):
        side = main[k] + np.linspace(0, 1, 5)[:, None] * long * unit(np.array(way)) + np.array((0, 0, 1)) * (np.linspace(0, 1, 5)[:, None] ** 2) * 10
        b.tube("Wood", grey, side, np.linspace(4.6, 1.1, 5), 6)
    for y in (-7, 0, 8):                                              # what is left of its roots
        b.tube("Wood", grey, [(-108, y * 0.5, 9), (-126, y * 1.6, 13 + y), (-138, y * 2.6, 12 + y * 2)], [5, 3, 1.1], 6)
    return b


def shells():
    """A few shells and pebbles."""
    b = Build("SM_Shells")
    for x, y, r, color, turn in ((0, 0, 3.4, "#f0d9c4", 20), (9, 5, 2.6, "#e8b8a0", 130), (-8, 7, 2.9, "#f6efe2", 250), (4, -9, 2.2, "#d9c9b4", 310), (-6, -7, 1.9, "#efc9b0", 80)):
        a = np.linspace(-1.25, 1.25, 11)
        rim = np.stack((np.cos(a) * r, np.sin(a) * r, 0.2 + 0 * a), 1)
        crest = rim * 0.62 + np.array((0, 0, r * 0.36)) + np.stack((0 * a, 0 * a, 0.16 * np.cos(np.arange(11) * np.pi)), 1)
        spin = np.radians(turn)
        turned = np.array(((np.cos(spin), np.sin(spin), 0), (-np.sin(spin), np.cos(spin), 0), (0, 0, 1)))
        p = np.concatenate((rim, crest, [(-r * 0.15, 0, r * 0.12)])) @ turned + (x, y, 0)
        n = unit(p - np.array((x, y, -r)))
        b.add("Horn", color, p, n, p[:, :2] / 10, [f for k in range(10) for f in ((k, k + 1, k + 12, k + 11), (k + 11, k + 12, 22, 22))])
    for x, y, r in ((13, -4, 1.8), (-13, 0, 2.2), (2, 12, 1.5)):
        boulder(b, (x, y, 0.3), (r * 1.3, r, r * 0.7), detail=8, color="#cfc4b2")
    return b


def sandcastle():
    b = Build("SM_Sandcastle")
    sand = "#f2dfba"
    b.lathe("Sand", sand, [(62, -4), (56, 5), (44, 9), (0, 9)], detail=22, sharp=70, solid=True)
    for i in range(4):
        x, y = 25 * (1 if i % 3 else -1), 25 * (1 if i < 2 else -1)
        b.lathe("Sand", sand, [(10.5, 7), (8.4, 28), (9.6, 29), (9.6, 32), (0, 32)], (x, y, 0), detail=14, sharp=50, solid=True)
        for k in range(6):
            a = k * np.pi / 3
            b.box("Sand", sand, (3.4, 3.4, 4), (x + 7.4 * np.cos(a), y + 7.4 * np.sin(a), 31.5), yaw=np.degrees(a), edge=0.5)
    for i in range(4):
        a = i * 90
        b.box("Sand", sand, (5, 42, 15), (25 * np.cos(np.radians(a)), 25 * np.sin(np.radians(a)), 7), yaw=a, edge=1.0, solid=True)
    b.lathe("Sand", sand, [(13, 7), (10.6, 40), (12, 41.5), (12, 45), (1, 62), (0, 62)], detail=16, sharp=45)
    b.drum([(13, 7), (12, 45), (1, 62)])
    b.tube("Wood", "#a98455", [(0, 0, 58), (0.6, 0, 82)], [0.5, 0.45], 6)
    b.box("Cloth", "#e05463", (10, 0.3, 6.5), (5.6, 0, 74.5), edge=0.05)
    b.lathe("Paint", "#3f9fc4", [(5.5, 0), (7.6, 13), (7.9, 13.4), (7.2, 13.4), (5.2, 0.8), (0, 0.8)], (72, 18, 0), detail=18, solid=True)
    return b


def paw_print():
    """What a paw leaves in sand: five dents with a low rim round them. The rim runs out into the sand around it, which looks the same: both wear the land's material."""
    b = Build("SM_PawPrint")
    at = np.linspace(-5.2, 5.2, 41)
    x, y = np.meshgrid(at, at, indexing="ij")
    dents = [(-0.9, 0.0, 1.75, 1.95), (1.3, -1.9, 0.85, 0.72), (2.35, -0.72, 0.95, 0.72), (2.35, 0.72, 0.95, 0.72), (1.3, 1.9, 0.85, 0.72)]
    away = np.min([np.hypot((x - a) / c, (y - d) / e) for a, d, c, e in dents], 0)
    deep = np.clip(1.25 - away, 0, 1) ** 0.6
    whole = np.hypot((x - 0.5) / 1.0, y)
    fade = np.clip((5.1 - whole) / 2.2, 0, 1)
    z = fade * (0.62 * np.exp(-((away - 1.75) / 0.6) ** 2) + 0.30) - 0.34 * deep - 0.22 * (1 - fade)
    p = np.stack((x, y, z), -1)
    n = unit(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
    i, k = np.meshgrid(np.arange(40), np.arange(40), indexing="ij")
    faces = np.stack((i * 41 + k, i * 41 + k + 1, (i + 1) * 41 + k + 1, (i + 1) * 41 + k), -1).reshape(-1, 4)
    faces = faces[whole.reshape(-1)[faces].min(1) < 5.1]
    color = np.stack((0 * x, 0 * x, np.ones_like(x), 1 - 0.85 * deep), -1)
    b.add("Land", color.reshape(-1, 4), p.reshape(-1, 3), n.reshape(-1, 3), p[..., :2].reshape(-1, 2) / 100, faces)
    return b


PIECES = {"StonePine": stone_pine, "RedPine": red_pine, "Oak": oak, "OakBush": young_oak, "Fern": fern, "BeachGrass": beach_grass, "TallGrass": tall_grass, "Meadow": meadow, "Poppies": poppies,
          "Daisies": daisies, "Lavender": lavender, "Reeds": reeds, "Crag": crag, "Stone": stone, "Log": log, "Mushrooms": mushrooms, "Driftwood": driftwood, "Shells": shells, "Sandcastle": sandcastle, "PawPrint": paw_print, "SeaGrass": sea_grass, "Starfish": starfish}
