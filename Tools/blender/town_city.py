"""The business district at the northern end of the tram: its towers, and what stands in its squares.

Every tower stands on the pavement with its ground floor at Z = 0. Glass walls are flat here; the panes, the frames and the rooms
behind them are drawn by M_TownOffice, which counts them by the texture coordinates: one room is 3 m wide and one floor 3.6 m high.
"""
import os
import sys

import numpy as np

from liman_build import ACCENT, DYED, WHITE, Build, paint, turned
from liman_paint import unit
from town_houses import text

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import liman_layout as layout

FLOOR, LOBBY, ROOM = 360.0, 540.0, 300.0                              # cm
MIDDLE = (11000, 34700, layout.CITY_LEVEL)                             # where the ground is put
FRAME, PALE, DARK, STONE = "#3b4147", "#eceae4", "#2a2e33", "#cfc8ba"


# ---- Outlines: closed, seen from above, against the clock in (x, y). The last point is not the first one again.

def rounded(wide, deep, radius, corner=6, side=1):
    """A rectangle with round corners. `side` is how many parts its straight sides have."""
    made = []
    for k, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        t = np.radians(np.linspace(0, 90, corner + 1) + 90 * k)
        arc = np.stack((sx * (wide / 2 - radius) + radius * np.cos(t), sy * (deep / 2 - radius) + radius * np.sin(t)), 1)
        made += list(arc)
        (nx, ny) = ((-1, 1), (-1, -1), (1, -1), (1, 1))[k]
        after = np.array((nx * (wide / 2 - radius), ny * deep / 2) if k in (0, 2) else (nx * wide / 2, ny * (deep / 2 - radius)))
        made += [arc[-1] + (after - arc[-1]) * i / side for i in range(1, side)]
    return np.array(made)


def ring(radius, count, squash=(1, 1), first=0.0):
    t = first + np.arange(count) * 2 * np.pi / count
    return np.stack((radius * np.cos(t) * squash[0], radius * np.sin(t) * squash[1]), 1)


def rect(x0, x1, y0, y1):
    return np.array(((x1, y0), (x1, y1), (x0, y1), (x0, y0)), float)


def outward(q, sharp=False):
    """The way out at every point of an outline; long enough to move both sides of a corner by one."""
    a, b = unit(q - np.roll(q, 1, 0)), unit(np.roll(q, -1, 0) - q)
    na, nb = np.stack((a[:, 1], -a[:, 0]), 1), np.stack((b[:, 1], -b[:, 0]), 1)
    n = unit(na + nb)
    return n / np.maximum((n * na).sum(1), 0.4)[:, None]


def spun(q, angle):
    c, s = np.cos(np.radians(angle)), np.sin(np.radians(angle))
    return q @ np.array(((c, s), (-s, c)))


# ---- Walls, floors and roofs

def _strip(b, slot, color, grid, u, v, around=False):
    """A wall from rows of places, the lowest first. `around` joins its ends."""
    p = np.asarray(grid, float)
    wide = np.concatenate((p[:, -2:-1], p, p[:, 1:2]), 1) if around else p
    du = np.gradient(wide, axis=1)[:, 1:-1] if around else np.gradient(p, axis=1)
    n = unit(np.cross(du, np.gradient(p, axis=0)))
    rows, cols = p.shape[:2]
    i, k = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    faces = np.stack((i * cols + k, i * cols + k + 1, (i + 1) * cols + k + 1, (i + 1) * cols + k), -1).reshape(-1, 4)
    v = np.broadcast_to(np.asarray(v, float).reshape(rows, -1), (rows, cols))
    b.add(slot, color, p.reshape(-1, 3), n.reshape(-1, 3), np.stack((np.broadcast_to(u, (rows, cols)), v), -1).reshape(-1, 2), faces)


def skin(b, slot, color, rings, heights, sides=False, base=LOBBY, room=ROOM):
    """A wall all round a building from one outline for each height. A height may be one number or one for each point.
    `sides` are flat with sharp corners between them; otherwise the wall is smooth. Whole rooms fit on every side."""
    rings = np.array([np.concatenate((q, q[:1])) for q in rings], float)
    heights = np.array([np.append(np.broadcast_to(h, rings.shape[1] - 1), np.broadcast_to(h, rings.shape[1] - 1)[0]) for h in heights], float)
    p, v = np.concatenate((rings, heights[..., None]), 2), (heights - base) / 100
    long = np.linalg.norm(np.diff(rings[0], axis=0), axis=1)
    if sides:
        first = 0.0
        for k, w in enumerate(long):
            whole = max(1, round(w / room)) * room
            _strip(b, slot, color, p[:, k:k + 2], np.array((first, first + whole)) / 100, v[:, k:k + 2])
            first += whole + 7 * room
        return
    walked = np.concatenate(([0], np.cumsum(long)))
    _strip(b, slot, color, p, walked / walked[-1] * max(1, round(walked[-1] / room)) * room / 100, v, around=True)


def cap(b, slot, color, q, z, up=1):
    """A flat floor or ceiling over an outline that can be seen whole from its middle."""
    z = np.broadcast_to(z, len(q))
    p = np.concatenate((np.column_stack((q, z)), [(*q.mean(0), z.mean())]))
    n = len(q)
    b.add(slot, color, p, [(0, 0, up)] * (n + 1), p[:, :2] / 100, [(i, (i + 1) % n, n) for i in range(n)])


def ledge(b, slot, color, q, z, high, out, inner=0.0, sides=False, under=True):
    """A slab that sticks out all round, from `inner` to `out` cm outside of an outline. `out` may be one number for each point."""
    n = outward(q)
    a, c = q + n * inner, q + n * (np.broadcast_to(out, len(q))[:, None])
    close = lambda r: np.concatenate((r, r[:1]))
    a, c, m = close(a), close(c), len(q)
    walked = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(c, axis=0), axis=1)))) / 100
    if sides:
        for k in range(m):
            p = [(*c[k], z), (*c[k + 1], z), (*c[k + 1], z + high), (*c[k], z + high)]
            d = unit(c[k + 1] - c[k])
            b.add(slot, color, p, [(d[1], -d[0], 0)] * 4, [(walked[k], z / 100), (walked[k + 1], z / 100), (walked[k + 1], (z + high) / 100), (walked[k], (z + high) / 100)], [(0, 1, 2, 3)])
    else:
        _strip(b, slot, color, [np.column_stack((c, np.full(m + 1, zz))) for zz in (z, z + high)], walked, [z / 100, (z + high) / 100], around=True)
    for zz, up in ((z + high, 1), (z, -1)):
        if up > 0 or under:
            p = np.concatenate((np.column_stack((a, np.full(m + 1, zz))), np.column_stack((c, np.full(m + 1, zz)))))
            b.add(slot, color, p, [(0, 0, up)] * len(p), p[:, :2] / 100, [(i, i + 1, m + 2 + i, m + 1 + i) for i in range(m)])


def parapet(b, slot, color, q, z, high, thick=30, sides=False):
    """The low wall round a flat roof."""
    ledge(b, slot, color, q, z, high, 0.0, -thick, sides=sides, under=False)
    inside = q - outward(q) * thick
    p = np.concatenate((inside, inside[:1]))
    for k in range(len(q)):
        d = unit(p[k + 1] - p[k])
        b.add(slot, color, [(*p[k], z), (*p[k + 1], z), (*p[k + 1], z + high), (*p[k], z + high)], [(-d[1], d[0], 0)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)])


def roof(b, q, z, seed=0, sides=False, high=130):
    """A flat roof with what stands on it: machines, pipes and a mast."""
    dice = np.random.default_rng(seed)
    cap(b, "Trim", "#b7b2a8", q, z)
    parapet(b, "Enamel", PALE, q, z - 2, high, sides=sides)
    x, y = np.abs(q).max(0) * 0.5
    b.box("Enamel", "#a9adb0", (x * 0.9, y * 0.8, 300), (0, 0, z), edge=6, own=False)
    for _ in range(3):
        at = (dice.uniform(-x, x) * 0.9, dice.uniform(-y, y) * 0.9, z)
        b.box("Enamel", "#c3c6c8", (dice.uniform(180, 320), dice.uniform(160, 260), dice.uniform(140, 380)), at, edge=5, own=False)


def hulls(b, rings, heights):
    """What one bumps into, from one height to the next."""
    for (q, z), (r, w) in zip(zip(rings, heights), list(zip(rings, heights))[1:]):
        step = max(1, len(q) // 12)
        b.hull([(*p, z) for p in q[::step]] + [(*p, w) for p in r[::step]])


def lobby(b, q, color="#f7f4ec", sign=None, columns=None, inset=170, door=None, face="+x", sides=False, stone=STONE, high=LOBBY):
    """The ground floor: tall glass set back under the building, columns in front, and light from the ceiling. `face` is where the door is."""
    n = outward(q)
    inner = q - n * inset
    skin(b, "Shop", color, [inner, inner], [14, high], sides=sides, base=0, room=ROOM)
    ledge(b, "Trim", stone, inner, 0, 14, 10, -20, sides=sides, under=False)
    cap(b, "Enamel", "#f3f1ea", q, high, up=-1)
    b.hull([(*p, z) for p in (inner + n * 10)[::max(1, len(q) // 24)] for z in (0, high)])
    b.hull([(*p, z) for p in q[::max(1, len(q) // 24)] for z in (high, high + 60)])
    columns = columns if columns is not None else max(6, int(np.linalg.norm(np.diff(np.concatenate((q, q[:1])), axis=0), axis=1).sum() / 620))
    walk = np.concatenate((q - n * 42, (q - n * 42)[:1]))
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(walk, axis=0), axis=1))))
    spots = [np.array([np.interp(d, far, walk[:, i]) for i in (0, 1)]) for d in np.linspace(0, far[-1], columns, endpoint=False) + far[-1] / columns * 0.5]
    for x, y in spots:
        b.lathe("Trim", stone, [(30, 0), (30, 16), (22, 18), (22, high)], (x, y, 0), detail=16)
        b.drum([(30, 0), (30, 16)], (x, y, 0)); b.drum([(22, 16), (22, high)], (x, y, 0))
    middle = q.mean(0)
    for x, y in spots:                                                # lamps in the ceiling, between the columns and the glass
        a = middle + (np.array((x, y)) - middle) * 0.93
        b.lathe("Glow", "#fff0d2", [(0, -1), (13, -1), (13, 0.5)], (*a, high), detail=12)
    way = {"+x": 0, "+y": 90, "-x": 180, "-y": -90}[face]
    axes = turned(way)
    reach = (inner @ axes[0, :2]).max()                                # how far the glass is out on that side
    beside = middle @ axes[1, :2]
    at = lambda out, side, z=0.0: np.array((*(axes[0, :2] * (reach + out) + axes[1, :2] * (beside + side)), z))
    # The door: a dark frame, two leaves with long handles, and a thin roof over the way in.
    for s in (-1, 1):
        b.box("Brass", "#c8a86a", (9, 9, 262), at(8, s * 150), yaw=way, edge=1, own=False)
        b.tube("Brass", "#d9c089", [at(15, s * 14, 70), at(15, s * 14, 190)], 1.7, 8)
        b.box("Rubber", DARK, (4, 5, 256), at(9, s * 74), yaw=way, edge=0.5, own=False)
    b.box("Brass", "#c8a86a", (10, 309, 12), at(8, 0, 262), yaw=way, edge=1, own=False)
    b.box("Rubber", DARK, (4, 3, 256), at(9, 0), yaw=way, edge=0.5, own=False)
    b.hull([at(o, s * 155, z) for o in (0, 16) for s in (-1, 1) for z in (0, 274)])
    b.box("Enamel", FRAME, (inset + 190, 520, 16), at((inset + 190) / 2 - 4, 0, 330), yaw=way, edge=2, own=False, solid=True)
    b.box("Glow", "#fff0d2", (inset + 150, 460, 1), at((inset + 190) / 2 - 4, 0, 329), yaw=way, edge=0.2, own=False)
    if sign:
        tall = 46
        text(b, sign, at(inset + 187, 0, 352), tall, "#f5efe0", "Glow", yaw=way)
        b.box("Enamel", FRAME, (3, len(sign) * tall * 0.86 + 40, tall + 22), at(inset + 184, 0, 344), yaw=way, edge=1, own=False)


# ---- The towers

def twist():
    """A square tower that turns a little with every floor."""
    b = Build("SM_CityTwist")
    q, floors = rounded(2150, 2150, 420, 5, 6), 36
    shape = lambda k: spun(q * (1 - 0.0042 * k), 2.3 * k)
    lobby(b, q, sign="LİMAN BANK", face="-x")
    at = [LOBBY + FLOOR * k for k in range(floors + 1)]
    skin(b, "Curtain", "#7fb0c2", [shape(k) for k in range(floors + 1)], at)
    for k in range(floors + 1):
        ledge(b, "Enamel", "#f4f2ec", shape(k), at[k] - 26, 42, 34 if k else 60, -6)
    top = at[-1]
    for k in range(3):                                                # a crown of open hoops
        ledge(b, "Enamel", "#f4f2ec", shape(floors + k + 1), top + 170 * (k + 1), 26, 30, -26)
    for i in range(0, len(q), 4):
        b.tube("Enamel", "#f4f2ec", [(*shape(floors + k)[i], top + 170 * k) for k in range(4)], 9, 6)
    cap(b, "Trim", "#b7b2a8", shape(floors), top + 1)
    b.box("Enamel", "#a9adb0", (800, 800, 330), (0, 0, top), yaw=40, edge=8, own=False)
    b.tube("Enamel", "#e8e6e0", [(0, 0, top + 300), (0, 0, top + 1500)], [16, 3], 8)
    hulls(b, [shape(k) for k in range(0, floors + 1, 6)], at[::6])
    return b


def sail():
    """A tower like two sails, back to back, that catch the wind from the sea."""
    b = Build("SM_CitySail")
    t = np.linspace(-1, 1, 25)
    arc = lambda deep: np.stack((deep * (1 - t ** 2), t * 1500), 1)
    q = np.concatenate((arc(760)[:-1], (arc(-760)[::-1])[:-1]))
    floors = 33
    top = LOBBY + FLOOR * floors
    slope = lambda r: top + 900 * np.sin(np.clip((r[:, 1] + 1500) / 3000, 0, 1) * np.pi / 2) - 450
    lobby(b, q, sign="MARMARA", face="+x", columns=16, inset=130)
    count = 9
    rings = [q * (1 - 0.10 * (k / count) ** 2, 1 - 0.05 * k / count) for k in range(count + 1)]
    heights = [LOBBY + (slope(rings[-1]) - LOBBY) * k / count for k in range(count + 1)]
    skin(b, "Curtain", "#5f93b8", rings, heights)
    cap(b, "Enamel", PALE, rings[-1], heights[-1] - 60)
    for s, i in ((-1, 0), (1, len(t) - 1)):                             # the white masts at both edges
        path = [(r[i][0], r[i][1] + s * 26, h[i] + (260 if k == count else 0)) for k, (r, h) in enumerate(zip(rings, heights))]
        b.tube("Enamel", "#f6f4ee", [(path[0][0], path[0][1], 0)] + path, [44] + list(np.linspace(44, 22, count + 1)), 12)
        b.bar((path[0][0], path[0][1], 0), path[4], 42)
    for z in range(3, floors, 5):                                      # balconies all round, thin as battens
        k = (z / floors) * count
        lo = int(k)
        r = rings[lo] + (rings[min(lo + 1, count)] - rings[lo]) * (k - lo)
        ledge(b, "Enamel", "#f6f4ee", r, LOBBY + FLOOR * z - 12, 26, 46, -8)
    hulls(b, rings[::3], [LOBBY + (top - LOBBY) * k / count for k in range(0, count + 1, 3)])
    return b


def fins():
    """A dark tower behind rows of upright bronze blades."""
    b = Build("SM_CityFins")
    x, y, floors = 1050, 1500, 25
    q = rect(-x, x, -y, y)
    top = LOBBY + FLOOR * floors
    lobby(b, q, sign="ANADOLU", face="-x", columns=16, sides=True)
    skin(b, "Curtain", "#4f6b78", [q, q], [LOBBY, top], sides=True)
    for w, d, along in ((2 * y, x, 1), (2 * x, y, 0)):
        count = int(round(w / 150))
        for s in (-1, 1):
            for i in range(count + 1):
                side = -w / 2 + w * i / count
                place = (s * (d + 20), side) if along else (side, s * (d + 20))
                b.box("Brass", DYED, (44, 7, top + 260 - LOBBY + 40) if along else (7, 44, top + 260 - LOBBY + 40), (*place, LOBBY - 40), edge=1, own=False)
    for k in (0, 8, 16, 25):
        ledge(b, "Enamel", FRAME, q, LOBBY + FLOOR * k - 30, 60, 48, -6, sides=True)
    roof(b, q, top, 3, sides=True, high=220)
    hulls(b, [q * 1.03, q * 1.03], [LOBBY, top])
    return b


def terraces():
    """Offices in steps, with gardens on every step."""
    b = Build("SM_CityTerraces")
    steps = 6
    shape = lambda k: rounded(2300 - 250 * k, 3300 - 420 * k, 260, 5, 3) + (170 * -k * 0.5, 0)
    lobby(b, shape(0), sign="TERAS", face="-x", stone="#d9d2c4")
    for k in range(steps):
        q, low, high = shape(k), LOBBY + 2 * FLOOR * k, LOBBY + 2 * FLOOR * (k + 1)
        skin(b, "Ribbon", "#86b7b5", [q, q], [low, high])
        cap(b, "Trim", "#cbbf9f", q, high)
        ledge(b, "Enamel", "#f7f5ef", q, high - 40, 130, 70, -40)       # a trough all round, full of green
        hulls(b, [q, q], [low, high])
        n = outward(q)
        places, facing = [], []
        for i in np.linspace(0, len(q), 150 - 14 * k, endpoint=False):
            j, f = int(i), i - int(i)
            p = (q + n * 18)[j] * (1 - f) + (q + n * 18)[(j + 1) % len(q)] * f
            for _ in range(3):
                places.append((*(p + b.dice.uniform(-24, 24, 2)), high + 82 + b.dice.uniform(-16, 18)))
                facing.append((*(n[j] + b.dice.uniform(-0.8, 0.8, 2)), b.dice.uniform(0.2, 1.0)))
        cell = b.dice.integers(0, 4, len(places))
        b.cards("Leaf", places, facing, (0, 0, 1), b.dice.uniform(55, 100, len(places)), cell, (4, 4), color=paint("#9fc46a"))
    roof(b, shape(steps - 1) * 0.8, LOBBY + 2 * FLOOR * steps + 1, 5)
    return b


def twins():
    """Two towers that hold on to each other by a bridge."""
    b = Build("SM_CityTwins")
    for s, floors in ((-1, 27), (1, 22)):
        q = rounded(1900, 1500, 180, 4, 2) + (0, s * 1250)
        top = LOBBY + FLOOR * floors
        lobby(b, q, sign="KULE A" if s < 0 else "KULE B", face="-x", columns=10)
        skin(b, "Curtain", "#93b9c9" if s < 0 else "#a3b7bf", [q, q], [LOBBY, top])
        for k in range(0, floors + 1, 3):
            ledge(b, "Enamel", "#dfe2e2", q, LOBBY + FLOOR * k - 16, 32, 26, -6)
        local = q - (0, s * 1250)
        made = Build("roof"); roof(made, local, top, 7 + floors)
        b.put(made, (0, s * 1250, 0))
        hulls(b, [q, q], [LOBBY, top])
    low = LOBBY + FLOOR * 13
    span = rect(-420, 420, -620, 620)
    high = low + 2 * FLOOR
    skin(b, "Curtain", "#c9dde2", [span, span], [low, high], sides=True)
    cap(b, "Trim", "#b7b2a8", span, high + 1); cap(b, "Enamel", "#e9e7e1", span, low, up=-1)
    for z in (low - 30, high - 10):
        ledge(b, "Enamel", "#f4f2ec", span, z, 40, 16, -10, sides=True)
    for s in (-1, 1):                                                 # braces on both sides
        for i in range(4):
            b.tube("Enamel", "#f4f2ec", [(s * 436, -620 + 310 * i, high if i % 2 == 0 else low), (s * 436, -310 + 310 * i, low if i % 2 == 0 else high)], 11, 8)
    return b


def diagrid():
    """A round tower held by a net of slanting tubes, cut off at a slant."""
    b = Build("SM_CityDiagrid")
    radius, floors, count = 1180, 24, 10
    q = ring(radius, 60)
    top = LOBBY + FLOOR * floors
    slant = lambda p: top + p[:, 0] * 0.42
    lobby(b, q, sign="ODAK", face="-x", columns=20, inset=200)
    skin(b, "Curtain", "#6fa3a8", [q, q], [np.full(60, LOBBY), slant(q)])
    cap(b, "Enamel", PALE, q, slant(q) - 90)
    edge = q + outward(q) * 16
    b.tube("Enamel", "#f6f4ee", np.column_stack((np.concatenate((edge, edge[:1])), np.append(slant(edge), slant(edge)[0]) + 10)), 22, 10)
    b.tube("Enamel", "#f6f4ee", np.column_stack((np.concatenate((edge, edge[:1])), np.full(61, LOBBY - 10))), 24, 10)
    rise = FLOOR * 6                                                  # while a tube passes from one upright to the next
    for s in (-1, 1):
        for i in range(count):
            path = []
            for z in np.arange(LOBBY - 10, top + 700, 90):
                a = 2 * np.pi * (i + s * (z - LOBBY) / rise * 0.5) / count
                p = np.array((np.cos(a), np.sin(a))) * (radius + 16)
                if z > top + p[0] * 0.42 + 10:
                    break
                path.append((*p, z))
            b.tube("Enamel", "#f6f4ee", path, 15, 7, close=False)
    hulls(b, [q, q], [LOBBY, top - 480])
    return b


def grid():
    """Offices behind a grid of pale stone, over an arcade. Its stone can be of any color."""
    b = Build("SM_CityGrid")
    x, y, floors = 1050, 1500, 9
    q = rect(-x, x, -y, y)
    top = LOBBY + FLOOR * floors
    skin(b, "Punched", "#8fa9b0", [q, q], [LOBBY, top], sides=True)
    inner = rect(-x + 300, x - 40, -y + 40, y - 40)
    skin(b, "Shop", WHITE, [inner, inner], [14, LOBBY - 40], sides=True, base=0)
    ledge(b, "Trim", STONE, inner, 0, 14, 8, -20, sides=True, under=False)
    cap(b, "Enamel", "#f3f1ea", q, LOBBY - 60, up=-1)
    b.hull([(*p, z) for p in inner + outward(inner) * 8 for z in (0, LOBBY)])
    b.hull([(*p, z) for p in q for z in (LOBBY - 60, top)])
    ledge(b, "Trim", DYED, q, LOBBY - 60, 70, 14, -14, sides=True)
    ledge(b, "Trim", DYED, q, top - 10, 46, 60, -10, sides=True)
    for i in range(11):                                               # the arcade on the side of the street
        yy = -y + 45 + (2 * y - 90) * i / 10
        b.box("Trim", DYED, (72, 72, LOBBY - 60), (-x + 36, yy, 0), edge=4, own=False, solid=True)
    for i in range(10):
        yy = -y + 45 + (2 * y - 90) * (i + 0.5) / 10
        b.lathe("Glow", "#ffe2ac", [(0, -58), (10, -54), (14, -40), (9, -26), (2, -24)], (-x + 170, yy, LOBBY - 60), detail=12)
        b.tube("Rubber", DARK, [(-x + 170, yy, LOBBY - 86), (-x + 170, yy, LOBBY - 60)], 0.9, 5)
    for i, (words, dye) in enumerate((("KAHVE", "#7a3b2a"), ("KİTAP", "#2f5a4a"), ("BALIK", "#2f5573"), ("ÇİÇEK", "#8c3f63"))):
        yy = -y + 45 + (2 * y - 90) * (1 + 2.65 * i) / 10 + 100
        b.box("Paint", dye, (12, 470, 62), (-x + 292, yy, 330), edge=2, solid=True)
        text(b, words, (-x + 285, yy, 340), 40, "#f3ead2", "Enamel", yaw=180)
        b.box("Wood", "#6b4a34", (9, 128, 250), (-x + 296, yy + 60, 0), edge=1, solid=True)
        b.tube("Brass", "#d9c089", [(-x + 288, yy + 14, 90), (-x + 288, yy + 14, 150)], 1.6, 8)
    roof(b, q * 0.96, top + 30, 9, sides=True)
    return b


def hotel():
    """A hotel by the sea, with balconies like waves."""
    b = Build("SM_CityHotel")
    q, floors = rounded(1300, 3300, 560, 9, 14), 15
    top = LOBBY + FLOOR * floors
    lobby(b, q, sign="OTEL MAVİ", face="-x", columns=18, inset=210)
    core = q - outward(q) * 40
    skin(b, "Curtain", "#8fc0cf", [core, core], [LOBBY, top])
    angle = np.arctan2(q[:, 1] / 1650, q[:, 0] / 650)
    for k in range(floors + 1):
        z = LOBBY + FLOOR * k
        out = 105 + 62 * np.sin(angle * 5 + k * 0.62) * (k > 0)
        ledge(b, "Enamel", "#faf8f2", q, z - 22, 26, out, -60)
        if 0 < k < floors:
            edge = q + outward(q) * (out - 7)[:, None]
            ledge(b, "Enamel", "#cfe3e4", edge, z + 12, 74, 1.5, -1.5)
            loop = np.concatenate((edge, edge[:1]))
            b.tube("Brass", "#d9dde0", np.column_stack((loop, np.full(len(loop), z + 92))), 2.6, 5, close=False)
    made = Build("roof"); roof(made, q * 0.8, top + 4, 11)
    b.put(made)
    hulls(b, [q * 1.02, q * 1.02], [LOBBY, top])
    return b


# ---- What stands in the squares

def pavilion():
    """A café of glass under one thin roof."""
    b = Build("SM_CityCafe")
    x, y = 380, 640
    q = rect(-x, x, -y, y)
    b.box("Trim", STONE, (2 * x + 560, 2 * y + 460, 12), (-90, 0, 0), edge=1.5, own=False, solid=True)
    skin(b, "Shop", WHITE, [q, q], [12, 320], sides=True, base=0)
    b.hull([(*p, z) for p in q for z in (12, 330)])
    wing = rounded(2 * x + 520, 2 * y + 420, 240, 8, 1) + (-90, 0)
    ledge(b, "Enamel", "#faf8f2", wing, 326, 20, 0, -400)
    cap(b, "Enamel", "#faf8f2", wing, 346); cap(b, "Wood", "#c79a66", wing, 326, up=-1)
    b.hull([(*p, z) for p in wing for z in (326, 346)])
    for yy in np.linspace(-y - 120, y + 120, 6):
        b.lathe("Enamel", "#faf8f2", [(7, 0), (7, 316)], (-x - 260, yy, 12), detail=12)
        b.drum([(8, 0), (8, 316)], (-x - 260, yy, 12), 8)
    for yy in np.linspace(-y, y, 8):
        b.lathe("Glow", "#ffe7b8", [(0, -1), (9, -1), (9, 0.3)], (-x - 140, yy, 326), detail=12)
    text(b, "KAHVE", (-x - 352, 0, 352), 52, "#2f5a4a", "Enamel", yaw=180)
    b.box("Paint", "#2f5a4a", (3, 130, 250), (-x - 1, 180, 12), edge=1).box("Paint", "#2f5a4a", (3, 130, 250), (-x - 1, 48, 12), edge=1)
    b.hull([(-x - 4, yy, z) for yy in (-18, 246) for z in (12, 262)] + [(-x, yy, z) for yy in (-18, 246) for z in (12, 262)])
    return b


def statue():
    """The cat of polished steel in the middle of the square."""
    b = Build("SM_CityCat")
    steel = "#dfe3e6"
    b.lathe("Trim", "#8d8a84", [(250, 0), (250, 34), (243, 40), (0, 40)], detail=48)
    b.drum([(250, 0), (250, 40)], detail=20)
    # It sits: hind part, chest, head, ears, front legs, and a tail laid round.
    b.lathe("Brass", steel, [(0, 0), (128, 0), (158, 34), (166, 92), (150, 160), (118, 232), (86, 300), (70, 340), (0, 350)], (-26, 0, 40), detail=40, squash=(1.12, 0.92), sharp=80)
    b.lathe("Brass", steel, [(0, 0), (56, 8), (92, 44), (100, 92), (86, 140), (52, 172), (0, 184)], (34, 0, 352), detail=36, squash=(1.05, 1.08), sharp=80)
    b.lathe("Brass", steel, [(0, 0), (26, 6), (36, 26), (26, 48), (0, 54)], (132, 0, 396), detail=24, squash=(0.8, 1.0), sharp=80)
    for s in (-1, 1):
        b.lathe("Brass", steel, [(46, 0), (30, 52), (10, 98), (0, 106)], (22, s * 56, 494), roll=s * 14, pitch=-6, detail=20, squash=(0.42, 1.0), sharp=80)
        b.lathe("Brass", steel, [(0, 0), (40, 0), (44, 14), (34, 40), (32, 150), (36, 205), (27, 262), (10, 290), (0, 294)], (112, s * 46, 40), pitch=9, detail=20, sharp=80)
        b.lathe("Brass", steel, [(0, 0), (70, 0), (78, 40), (62, 90), (0, 118)], (6, s * 104, 40), detail=24, squash=(1.45, 0.72), sharp=80)
        b.lathe("Rubber", "#3f5a52", [(0, -3), (12, 0), (0, 3)], (125, s * 38, 452), pitch=80, detail=16, squash=(1.0, 0.6))
    t = np.linspace(0, 1, 26)
    a = np.radians(195 - 215 * t)
    b.tube("Brass", steel, np.stack((np.cos(a) * (196 - 12 * t) - 8, np.sin(a) * (176 - 8 * t), 66 + 6 * np.sin(t * 6)), 1), np.interp(t, (0, 0.8, 1), (30, 26, 12)), 14)
    b.drum([(185, 0), (170, 95), (95, 300), (75, 350)], (-20, 0, 40), 12)
    b.drum([(70, 0), (108, 60), (108, 110), (60, 175)], (40, 0, 352), 12)
    return b


def fountain():
    """Water on a disc of dark stone, with jets round it."""
    b = Build("SM_CityFountain")
    b.lathe("Trim", "#d8d2c6", [(420, 0), (420, 38), (412, 42), (372, 42), (366, 36), (366, 12)], detail=56)
    b.hoop(366, 420, 42, detail=24)
    b.lathe("Tiles", "#5fa6a8", [(366, 12), (0, 12)], detail=56)
    b.solid((-260, -260, 0), (260, 260, 12))
    b.drum([(366, 0), (366, 12)], detail=20)
    b.lathe("Water", WHITE, [(367, 30), (0, 30)], detail=56)
    b.lathe("Trim", "#4c5052", [(96, 12), (96, 58), (90, 62), (0, 62)], detail=36)
    b.drum([(96, 12), (96, 62)], detail=14)
    for i in range(13):
        t = np.linspace(0, 1, 12)
        a = 2 * np.pi * i / 12
        way = np.array((np.cos(a), np.sin(a))) if i < 12 else np.zeros(2)
        start, reach, high = (300, -190, 210) if i < 12 else (0, 0, 330)
        path = np.column_stack((way[0] * (start + reach * t), way[1] * (start + reach * t), 30 + high * 4 * t * (1 - t) if i < 12 else 62 + high * t * 0.8))
        b.tube("Fall", WHITE, path, np.linspace(2.4, 5.5, 12), 7, close=False)
        if i < 12:
            b.lathe("Brass", "#c9ced2", [(5, 0), (4, 20), (0, 21)], (*(way * 300), 12), detail=8)
    return b


def lamp():
    """A tall street lamp with a ring of light."""
    b = Build("SM_CityLamp")
    b.lathe("Enamel", FRAME, [(13, 0), (13, 26), (8, 34), (5.5, 300), (4.5, 610), (0, 612)], detail=14)
    b.drum([(14, 0), (14, 30)], detail=8); b.drum([(7, 30), (7, 420)], detail=8)
    t = np.linspace(0, 2 * np.pi, 33)
    b.tube("Enamel", FRAME, np.stack((62 + 58 * np.cos(t), 58 * np.sin(t), 600 + 0 * t), 1), 4.5, 8, close=False)
    b.tube("Glow", "#fff0d0", np.stack((62 + 58 * np.cos(t), 58 * np.sin(t), 595.5 + 0 * t), 1), 2.6, 6, close=False)
    b.tube("Enamel", FRAME, [(0, 0, 580), (8, 0, 600)], 4, 6)
    return b


def tub():
    """A round bed for a tree, with a bench of wood round it."""
    b = Build("SM_CityTub")
    b.lathe("Trim", "#e2ddd2", [(118, 0), (128, 10), (128, 44), (122, 48), (104, 48), (102, 38)], detail=36)
    b.lathe("Earth", "#8a7a66", [(103, 39), (0, 41)], detail=30)
    b.drum([(128, 0), (128, 40)], detail=16)
    b.hoop(102, 128, 48, detail=16)
    for i in range(40):
        a = np.pi * 2 * i / 40
        if 4 < i % 20 < 16:
            b.box("Wood", paint("#b98a5c", b.dice.uniform(0.85, 1.1)), (40, 17, 3.4), (np.cos(a) * 128, np.sin(a) * 128, 48.5), yaw=np.degrees(a), edge=0.6, grain="x")
    for s in (0, 1):
        for i in range(5, 16):
            a = np.pi * 2 * (i + 20 * s) / 40
            if i < 15:
                c = a + np.pi * 2 / 40
                b.hull([(r * np.cos(k), r * np.sin(k), z) for r in (108, 148) for k in (a - 0.07, c + 0.07) for z in (48.5, 51.9)])
    return b


def bench():
    """A long bench without a back."""
    b = Build("SM_CityBench")
    for y in np.linspace(-20, 20, 6):
        b.box("Wood", paint("#b98a5c", b.dice.uniform(0.86, 1.1)), (260, 7, 4), (0, y, 42), edge=0.7)
    b.solid((-130, -23.5, 42), (130, 23.5, 46))
    for x in (-92, 92):
        b.box("Trim", "#cfcac0", (34, 42, 42), (x, 0, 0), edge=2, own=False, solid=True)
    return b


def kiosk():
    """A stand for simit, tea and newspapers."""
    b = Build("SM_CityKiosk")
    q = ring(125, 8, first=np.pi / 8)
    ledge(b, "Trim", STONE, q, 0, 12, 12, -125, sides=True)
    skin(b, "Paint", DYED, [q, q], [12, 96], sides=True, base=0)
    ledge(b, "Wood", "#c79a66", q, 96, 6, 24, -20, sides=True)
    skin(b, "Shop", WHITE, [q * 0.94, q * 0.94], [102, 226], sides=True, base=0)
    ledge(b, "Paint", DYED, q, 226, 34, 6, -40, sides=True)
    top = [(178, 250), (150, 284), (84, 322), (22, 346), (0, 348)]
    b.lathe("Paint", DYED, top, detail=8, yaw=22.5, sharp=20)
    b.lathe("Enamel", "#f3ead2", [(178, 240), (180, 252), (170, 252)], detail=8, yaw=22.5, sharp=10)
    b.lathe("Brass", "#d9c089", [(6, 346), (9, 356), (3, 366), (2, 392), (0, 394)], detail=12)
    for profile in ([(137, 0), (137, 12)], [(125, 12), (125, 260)], [(149, 96), (149, 102)], [(178, 242), (178, 250), (150, 284), (84, 322), (22, 346)]):
        b.drum(profile, detail=8, yaw=22.5)
    text(b, "SİMİT", (130, 0, 230), 26, "#f3ead2", "Enamel")
    for i in range(6):                                                # rings of bread on a rod
        b.lathe("Fruit", "#b4702f", [(5, -1.6), (7.5, 0), (5, 1.6), (3.4, 0), (5, -1.6)], (112 + 26, -34 + i * 5.2, 112), roll=82, detail=14)
    return b


def flags():
    """Three poles with long banners."""
    b = Build("SM_CityFlags")
    for i, color in enumerate((DYED, ACCENT, DYED)):
        y = (i - 1) * 170
        b.lathe("Trim", STONE, [(20, 0), (20, 18), (0, 20)], (0, y, 0), detail=14)
        b.drum([(20, 0), (20, 20)], (0, y, 0), 8); b.drum([(5, 20), (5, 420)], (0, y, 0), 6)
        b.lathe("Enamel", "#eceff0", [(5, 18), (4, 700), (7, 704), (0, 712)], (0, y, 0), detail=12)
        s, t = np.meshgrid(np.linspace(0, 1, 9), np.linspace(0, 1, 15), indexing="ij")
        b.sheet("Cloth", color, np.stack((5 * np.sin(t * 5 + i) * s, y + 6 + 82 * s, 690 - 380 * t + 7 * s * np.sin(t * 3)), -1), 0.5)
    return b


def bollard():
    b = Build("SM_CityBollard")
    b.lathe("Brass", "#c9ced2", [(8, 0), (8, 70), (6, 76), (0, 77)], detail=16)
    b.lathe("Glow", "#fff0d0", [(8.3, 60), (8.3, 64)], detail=16)
    b.drum([(8, 0), (8, 76)], detail=8)
    return b


def ground():
    """What the city stands on: pavements with bands of small stones, streets, crossings, the quay and the steps down to the sea. In the world, around MIDDLE."""
    b = Build("SM_CityGround")
    mx, my, mz = MIDDLE
    top, low = 0.0, -12.0

    def flat(slot, color, x0, x1, y0, y1, z, across=None):
        p = [(x0 - mx, y0 - my, z), (x1 - mx, y0 - my, z), (x1 - mx, y1 - my, z), (x0 - mx, y1 - my, z)]
        uv = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
        if across == "x":
            uv = [(x - (x0 + x1) / 2, y) for x, y in uv]
        elif across == "y":
            uv = [(y - (y0 + y1) / 2, x) for x, y in uv]
        b.add(slot, color, p, [(0, 0, 1)] * 4, np.array(uv) / 100, [(0, 1, 2, 3)])
    for x0, x1, y0, y1 in layout.CITY_PAVED:
        xs = [x0 + 30] + [x for x in range(int(x0 // 900 + 1) * 900, int(x1), 900) if x0 + 200 < x < x1 - 200] + [x1 - 30]
        ys = [y0 + 30] + [y for y in range(int(y0 // 900 + 1) * 900, int(y1), 900) if y0 + 200 < y < y1 - 200] + [y1 - 30]
        band = 45
        for i, (xa, xb) in enumerate(zip(xs, xs[1:])):
            for k, (ya, yb) in enumerate(zip(ys, ys[1:])):
                l, r, f, t = xa + band * (i > 0), xb - band * (i < len(xs) - 2), ya + band * (k > 0), yb - band * (k < len(ys) - 2)
                flat("Ground", "#f3eee4" if (i + k) % 2 else "#e6e2da", l, r, f, t, top)
                if i:
                    flat("Setts", "#b9b4ac", xa - band, xa + band, ya, yb, top)
                if k:
                    flat("Setts", "#b9b4ac", l, r, ya - band, ya + band, top)
        for xa, xb, ya, yb in ((x0, x0 + 30, y0, y1), (x1 - 30, x1, y0, y1), (x0 + 30, x1 - 30, y0, y0 + 30), (x0 + 30, x1 - 30, y1 - 30, y1)):
            flat("Trim", "#d9d5cb", xa, xb, ya, yb, top)
        for (xa, ya), (xb, yb), n in (((x0, y0), (x1, y0), (0, -1, 0)), ((x1, y0), (x1, y1), (1, 0, 0)), ((x0, y1), (x1, y1), (0, 1, 0)), ((x0, y0), (x0, y1), (-1, 0, 0))):
            deep = 700 if n[0] < 0 and x0 < 3100 else 90
            w = abs(xb - xa) + abs(yb - ya)
            b.add("Trim" if deep < 100 else "Rubble", "#cfcabf", [(xa - mx, ya - my, top), (xb - mx, yb - my, top), (xb - mx, yb - my, -deep), (xa - mx, ya - my, -deep)], [n] * 4, np.array(((0, 0), (w, 0), (w, deep), (0, deep))) / 100, [(0, 1, 2, 3)])
    for (xa, ya), (xb, yb) in layout.CITY_STREETS:
        if xa == xb:
            flat("Street", WHITE, xa - 400, xa + 400, ya, yb, low, "x")
        else:
            flat("Street", WHITE, xa, xb, ya - 350, ya + 350, low, "y")
    for y in layout.CITY_ZEBRAS:                                      # stripes over the road and lowered curbs beside them
        for x in np.arange(-820, 821, 100):
            if abs(x) > 110:
                b.add("Rubber", "#e6e3da", [(layout.CITY_ROAD_X + x + i - mx, y + k - my, low + 0.7) for i, k in ((-26, -200), (26, -200), (26, 200), (-26, 200))], [(0, 0, 1)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)])
        for s in (-1, 1):
            x = layout.CITY_ROAD_X + s * 886 - mx
            b.add("Trim", "#d9d5cb", [(x, y - 220 - my, 0), (x, y + 220 - my, 0), (x - s * 34, y + 220 - my, low + 1.1), (x - s * 34, y - 220 - my, low + 1.1)], [(0, 0, 1)] * 4, [(0, 0), (4, 0), (4, 0.4), (0, 0.4)], [(0, 1, 2, 3)])
    # The edge of the quay, and broad steps that go on under the water.
    x, stairs = 2990 - mx, (32200 - my, 33800 - my)
    for ya, yb in ((26400 - my, stairs[0]), (stairs[1], 43100 - my)):
        for y in np.arange(ya, yb, 180):
            long = min(180, yb - y)
            b.box("Trim", paint("#d3cec3", b.dice.uniform(0.92, 1.05)), (64, long - 1.5, 26), (x + 12, y + long / 2, -8), edge=2.5, own=False)
    for i in range(26):
        z = -16.0 * (i + 1)
        b.box("Trim", paint("#d8d3c8", b.dice.uniform(0.95, 1.04)), (36, stairs[1] - stairs[0], 60), (x - 16 - 32 * i, (stairs[0] + stairs[1]) / 2, z - 44), edge=1.2, own=False)
    for y in stairs:
        for i in range(0, 26, 2):
            b.box("Trim", "#cbc6bb", (66, 60, 90), (x - 32 - 32 * i, y, -16 * (i + 1) - 62), edge=2, own=False)
    return b


def lawn():
    """Grass between stones to sit on."""
    b = Build("SM_CityLawn")
    q = rounded(1500, 820, 300, 10, 3)
    ledge(b, "Trim", "#e2ddd2", q, 0, 34, 0, -34)
    inside = q - outward(q) * 34
    rows = [np.column_stack((inside * k, np.full(len(q), 30 + 16 * (1 - k * k)))) for k in (1.0, 0.75, 0.5, 0.25, 0.02)]
    p = np.concatenate(rows)
    n = len(q)
    b.add("Land", (1.0, 0.0, 0.0, 1.0), p, [(0, 0, 1)] * len(p), p[:, :2] / 100, [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(4) for i in range(n)])
    _strip(b, "Trim", "#e2ddd2", [np.column_stack((np.concatenate((inside, inside[:1])), np.full(n + 1, z))) for z in (34, 28)], np.zeros(n + 1), [0, 0.1], around=True)
    for k in range(n):                                                 # the rim stands higher than the edge of the grass
        b.hull([(*a, z) for a in (q[k], q[(k + 1) % n], inside[k], inside[(k + 1) % n]) for z in (0, 34)])
    b.hull([tuple(a) for r in rows for a in r] + [(*a, 0) for a in inside])
    return b


PIECES = {"CityGround": ground, "CityLawn": lawn, "CityTwist": twist, "CitySail": sail, "CityFins": fins, "CityTerraces": terraces, "CityTwins": twins, "CityDiagrid": diagrid, "CityGrid": grid, "CityHotel": hotel,
          "CityCafe": pavilion, "CityCat": statue, "CityFountain": fountain, "CityLamp": lamp, "CityTub": tub, "CityBench": bench, "CityKiosk": kiosk, "CityFlags": flags, "CityBollard": bollard}
