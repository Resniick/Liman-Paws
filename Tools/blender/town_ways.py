"""What runs through the land: the road with its viaduct and tunnels, the tram's rails with their bridge and stops, and the boards through the dunes.
All of it follows the lines in Tools/liman_layout.py. Long things are cut into pieces, whose places are written to ways.txt."""
import os
import sys

import numpy as np

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import liman_layout as layout
from liman_build import ACCENT, DYED, WHITE, Build, paint
from liman_paint import unit
from town_houses import text
from town_more import _egg

CONCRETE, STEEL, DARK = "#cfc8ba", "#8d9298", "#2c3a3c"
HALF = layout.ROAD_HALF
MEDIAN = 64                                                          # cm from the middle to the curb of the green strip
LANE_MIDDLE = sum(layout.LANES) / 2
PLACES = {}                                                          # name of a piece: where its middle is


class Way:
    """A line to build along: where it is, and which way right and up are."""

    def __init__(self, points):
        self.p = np.asarray(points, float)[:, :3]
        ahead = np.gradient(self.p, axis=0)
        flat = unit(ahead * (1, 1, 0))
        self.ahead = unit(ahead)
        self.right = np.stack((-flat[:, 1], flat[:, 0], np.zeros(len(flat))), 1)
        self.up = np.cross(self.ahead, self.right)
        self.up *= np.sign(self.up[:, 2:])
        self.long = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(self.p, axis=0), axis=1))))

    def at(self, k, aside, high):
        return self.p[k] + self.right[k] * aside + np.array((0, 0, high))

    def place(self, s, aside=0.0, high=0.0):
        """Somewhere so many cm along it, and which way it runs there, in degrees."""
        p = np.array([np.interp(s, self.long, self.p[:, k]) for k in range(3)])
        k = int(np.clip(np.searchsorted(self.long, s) - 1, 0, len(self.p) - 2))
        r = self.right[k]
        return p + r * aside + np.array((0, 0, high)), np.degrees(np.arctan2(-r[0], r[1]))


def sweep(b, slot, color, way, profile, middle=(0, 0, 0), start=0.0, across=None, keep=None):
    """A profile of (to the right, up) drawn along a way. Each straight part of it faces left of where it is going, seen from behind. The texture
    runs along in meters, and across too, or from the middle of the road if `across` is "road"."""
    q = np.asarray(profile, float)
    walked = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))))
    rows = len(way.p)
    k = np.arange(rows - 1)
    if keep is not None:
        k = k[keep]
    for i in range(len(q) - 1):
        (u0, z0), (u1, z1) = q[i], q[i + 1]
        long = np.hypot(u1 - u0, z1 - z0)
        if long < 1e-6:
            continue
        n = (way.right * -(z1 - z0) + way.up * (u1 - u0)) / long
        a, c = (way.p + way.right * u + np.array((0, 0, 1.0)) * z - middle for u, z in ((u0, z0), (u1, z1)))
        t = (start + way.long) / 100
        ua, uc = (u0 / 100, u1 / 100) if across == "road" else (walked[i] / 100, walked[i + 1] / 100)
        b.add(slot, color, np.concatenate((a, c)), np.concatenate((n, n)), np.concatenate((np.stack((np.full(rows, ua), t), 1), np.stack((np.full(rows, uc), t), 1))),
              np.stack((k, k + rows, k + rows + 1, k + 1), 1))


def parts(line, name, long, build):
    """Cuts a line into pieces of so many points and builds each round its own middle."""
    line = [tuple(p) for p in line]
    count = max(1, round((len(line) - 1) / long))
    cuts = np.linspace(0, len(line) - 1, count + 1).round().astype(int)
    whole = Way(line)
    for i, (a, c) in enumerate(zip(cuts, cuts[1:])):
        middle = np.round(whole.p[a + (c + 1 - a) // 2] / 100) * 100
        PLACES[f"{name}{i:02}"] = (*middle, 0.0)

        def make(i=i, a=a, c=c, middle=middle):
            way = Way(line[a:c + 1])
            for field in ("right", "up", "ahead"):                     # at the ends they must be those of the whole line, or pieces would not meet
                setattr(way, field, getattr(whole, field)[a:c + 1])
            b = Build(f"SM_{name}{i:02}")
            build(b, way, middle, whole.long[a])
            return b
        yield f"{name}{i:02}", make


# ---- The road

def _road(b, way, middle, start):
    for s in (-1, 1):
        sides = [(-HALF, 0), (-MEDIAN, 0)] if s < 0 else [(MEDIAN, 0), (HALF, 0)]
        sweep(b, "Road", WHITE, way, sides, middle, start, across="road")
    sweep(b, "Trim", CONCRETE, way, [(-HALF - 26, -60), (-HALF - 26, 1), (-HALF, 1), (-HALF, -2)], middle, start)     # where the asphalt ends
    sweep(b, "Trim", CONCRETE, way, [(HALF, -2), (HALF, 1), (HALF + 26, 1), (HALF + 26, -60)], middle, start)
    sweep(b, "Trim", CONCRETE, way, [(-MEDIAN, -2), (-MEDIAN, 15), (-MEDIAN + 2, 17), (-MEDIAN + 15, 17), (-MEDIAN + 15, 12)], middle, start)
    sweep(b, "Trim", CONCRETE, way, [(MEDIAN - 15, 12), (MEDIAN - 15, 17), (MEDIAN - 2, 17), (MEDIAN, 15), (MEDIAN, -2)], middle, start)
    sweep(b, "Land", (1.0, 0.0, 0.0, 1.0), way, [(-MEDIAN + 15, 12), (0, 15), (MEDIAN - 15, 12)], middle, start)


def _viaduct(b, way, middle, start):
    """Seven slender supports, and a hollow beam with wide wings on them."""
    deep = 190
    sweep(b, "Trim", CONCRETE, way, [(HALF + 26, -4), (HALF + 60, -4), (HALF + 60, -34), (HALF - 40, -44), (430, -78), (330, -deep), (-330, -deep), (-430, -78), (-HALF + 40, -44), (-HALF - 60, -34), (-HALF - 60, -4), (-HALF - 26, -4)], middle, start)
    for s in (-1, 1):
        a, c = HALF + 26, HALF + 58
        wall = [(a, -4), (a, 10), (a + 9, 34), (a + 12, 78), (c - 6, 78), (c, -4)]
        sweep(b, "Trim", CONCRETE, way, wall if s > 0 else [(-u, z) for u, z in wall[::-1]], middle, start)
        rail = way.p + way.right * s * (a + 19) + np.array((0, 0, 100.0)) - middle
        b.tube("Enamel", STEEL, rail, 3.4, 8, close=False)
        for d in np.arange(100, way.long[-1], 200):
            p, yaw = way.place(d, s * (a + 19), 76)
            b.box("Enamel", STEEL, (5, 3, 25), p - middle, yaw=yaw, edge=0.4)
    first = np.ceil((start + 600) / 2300) * 2300 - start
    for d in np.arange(first, way.long[-1] - 200, 2300):
        p, yaw = way.place(d, 0, -deep + 2)
        p = p - middle
        low = -560 - middle[2] - p[2]
        rows = []
        for t in np.linspace(0, 1, 9):                                 # narrow at the waist, wide where it carries the beam
            z, wide, thick = low * (1 - t), 175 + 150 * t ** 5 + 60 * (1 - t) ** 3, 62 + 26 * t ** 5 + 20 * (1 - t) ** 3
            rows.append([(x * thick, y * wide, z) for x, y in ((-1, -0.72), (-0.45, -1), (0.45, -1), (1, -0.72), (1, 0.72), (0.45, 1), (-0.45, 1), (-1, 0.72))])
        rows = np.array(rows)
        for k in range(8):
            q = rows[:, [k, (k + 1) % 8]]
            n = unit(np.cross(q[4, 1] - q[4, 0], q[5, 0] - q[4, 0])); n *= np.sign(n @ (q[4].mean(0) * (1, 1, 0)))
            made = Build("face")
            grid = np.stack((np.arange(8) * 2, np.arange(8) * 2 + 1, np.arange(8) * 2 + 3, np.arange(8) * 2 + 2), 1)
            made.add("Trim", CONCRETE, q.reshape(-1, 3), np.repeat(n[None], 18, 0), np.stack((np.tile((0, np.linalg.norm(q[4, 1] - q[4, 0])), 9), np.repeat(rows[:, 0, 2], 2)), 1) / 100, grid)
            b.put(made, p, yaw=yaw)


# ---- The tunnel

TUBE = [(-985, 0), (-985, 24), (-985, 250)] + [(-985 * np.cos(a), 250 + 470 * np.sin(a)) for a in np.linspace(0, np.pi, 25)[1:-1]] + [(985, 250), (985, 24), (985, 0)]


def tunnel():
    """Round the bend, with a walkway on both sides, tiles up to where one can reach, and lamps in two rows. It starts at its front, along X."""
    b = Build("SM_Tunnel")
    line = [(x, y, 0) for x, y, _ in layout.tunnel()]
    way = Way(line)
    for s in (-1, 1):
        sweep(b, "Road", WHITE, way, [(-HALF, 0), (-MEDIAN, 0)] if s < 0 else [(MEDIAN, 0), (HALF, 0)], across="road")
    sweep(b, "Trim", CONCRETE, way, [(-990, 25), (-HALF, 25), (-HALF, -2)])
    sweep(b, "Trim", CONCRETE, way, [(HALF, -2), (HALF, 25), (990, 25)])
    sweep(b, "Trim", CONCRETE, way, [(-MEDIAN, -2), (-MEDIAN, 17), (MEDIAN, 17), (MEDIAN, -2)])
    for k, out in ((0, -1), (len(way.p) - 1, 1)):                      # the ends of the walkways and the strip, seen from outside
        for left, right, high in ((-990, -HALF, 25), (HALF, 990, 25), (-MEDIAN, MEDIAN, 17)):
            q = [way.at(k, left, -2), way.at(k, right, -2), way.at(k, right, high), way.at(k, left, high)]
            b.add("Trim", CONCRETE, q, [way.ahead[k] * out] * 4, np.array([(left, -2), (right, -2), (right, high), (left, high)]) / 100, [(0, 1, 2, 3)])
    inner = [(-u, z) for u, z in TUBE]                                 # drawn the other way round, so that it faces in
    sweep(b, "Enamel", "#e9e2cf", way, [(984, 25), (984, 215)])
    sweep(b, "Enamel", "#e9e2cf", way, [(-984, 215), (-984, 25)])
    for s in (-1, 1):
        stripe = [(s * 983, 222), (s * 983, 214)] if s < 0 else [(983, 214), (983, 222)]
        sweep(b, "Enamel", "#2f7f93", way, stripe)
    shell = [q for q in inner if q[1] >= 215]
    sweep(b, "Trim", "#a59d8e", way, [(985, 215)] + shell + [(-985, 215)])
    for d in np.arange(300, way.long[-1], 700):
        for s in (-1, 1):
            p, yaw = way.place(d, s * 400, 655)
            b.box("Iron", DARK, (190, 30, 10), p + (0, 0, 6), yaw=yaw, edge=1)
            b.box("Glow", "#ffd9a0", (170, 20, 4), p + (0, 0, 2), yaw=yaw, edge=0.5)
    for d in np.arange(900, way.long[-1], 1800):                       # signs that show the way out
        for s in (-1, 1):
            p, yaw = way.place(d, s * 981, 150)
            b.box("Glow", "#3fae6a", (60, 4, 28), p, yaw=yaw, edge=0.5)
    return b


def tunnel_front():
    """A front of field stones with a ring of cut ones round the mouth. The road goes in along X."""
    b = Build("SM_TunnelFront")
    x, wide, high = -70.0, 1900.0, 1130.0
    mouth = np.array([(u, z) for u, z in TUBE if z != 24])
    outer = []
    for u, z in mouth:                                                 # straight out from the mouth to the edge of the wall
        a = np.arctan2(z - 200, u)
        if z <= 250:
            outer.append((np.sign(u) * wide, z if z else -120.0))
        else:
            k = min(wide / max(abs(np.cos(a)), 1e-6), (high - 200) / max(np.sin(a), 1e-6))
            outer.append((k * np.cos(a), 200 + k * np.sin(a)))
    outer = np.array(outer)
    corners = []
    for i in range(len(mouth)):
        corners.append((mouth[i], outer[i]))
    for (m0, o0), (m1, o1) in zip(corners, corners[1:]):
        ring = [(m0, o0), (m1, o1)]
        q = [(x, *m0), (x, *o0), (x, *o1), (x, *m1)]
        b.add("Rubble", "#d9cdb4", q, [(-1, 0, 0)] * 4, np.array(q)[:, 1:] / 130, [(0, 1, 2, 3)])
        if abs(o0[0]) == wide and o1[1] == high or abs(o1[0]) == wide and o0[1] == high:   # round the corner of the wall
            q = [(x, *o0), (x, np.sign(o0[0] or o1[0]) * wide, high), (x, *o1)]
            b.add("Rubble", "#d9cdb4", q, [(-1, 0, 0)] * 3, np.array(q)[:, 1:] / 130, [(0, 1, 2)])
    # The ring of stones.
    inner, rim = mouth, []
    middle = np.array((0, 250.0))
    for i in range(len(mouth) - 1):
        a, c = mouth[i], mouth[i + 1]
        cuts = max(1, int(round(np.linalg.norm(c - a) / 75)))
        for k in range(cuts):
            p, r = a + (c - a) * (k + 0.06) / cuts, a + (c - a) * (k + 0.94) / cuts
            out = unit(np.array(((p + r)[0] / 2 / 985 ** 2, max((p + r)[1] / 2 - 250, 0) / 470 ** 2)))
            big = 100 if (i + k) % 2 else 82
            stone = [p, r, r + out * big, p + out * big]
            shade = b.dice.uniform(0.86, 1.06)
            tint = paint("#e2d8c2", shade)
            front = x - 9
            b.add("Trim", tint, [(front, *v) for v in stone], [(-1, 0, 0)] * 4, np.array(stone) / 100, [(0, 1, 2, 3)])
            for v, w in zip(stone, stone[1:] + stone[:1]):
                n = unit(np.array((w[1] - v[1], v[0] - w[0])))
                n *= np.sign(n @ ((v + w) / 2 - np.mean(stone, 0)))
                b.add("Trim", tint, [(front, *v), (front, *w), (x + 4, *w), (x + 4, *v)], [(0, *n)] * 4, [(0, 0), (np.linalg.norm(w - v) / 100, 0), (np.linalg.norm(w - v) / 100, 0.13), (0, 0.13)], [(0, 1, 2, 3)])
    for a, c in zip(mouth, mouth[1:]):                                 # the inside of the mouth
        n = unit(np.array((c[1] - a[1], a[0] - c[0]))); n *= -np.sign(n @ ((a + c) / 2 - middle) or 1)
        b.add("Trim", CONCRETE, [(x - 9, *a), (x - 9, *c), (60, *c), (60, *a)], [(0, *n)] * 4, [(0, 0), (np.linalg.norm(c - a) / 100, 0), (np.linalg.norm(c - a) / 100, 1.4), (0, 1.4)], [(0, 1, 2, 3)])
    b.box("Trim", "#e2d8c2", (90, 2 * wide + 60, 46), (x + 20, 0, high), edge=4, own=False)
    b.box("Rubble", "#d9cdb4", (60, 2 * wide, 70), (x + 30, 0, high + 46), edge=2, own=False)
    b.box("Trim", "#e2d8c2", (84, 2 * wide + 40, 20), (x + 26, 0, high + 116), edge=4, own=False)
    for s in (-1, 1):
        for q, n in (([(x, s * wide, -120), (x + 420, s * wide, -120), (x + 420, s * wide, high), (x, s * wide, high)], (0, s, 0)),):
            b.add("Rubble", "#d9cdb4", q, [n] * 4, np.array([(p[0], p[2]) for p in q]) / 130, [(0, 1, 2, 3)])
        b.box("Trim", "#e2d8c2", (120, 130, high + 190), (x - 10, s * (wide - 40), -60), edge=5, own=False)
        b.box("Trim", "#d6cab2", (150, 160, 30), (x - 10, s * (wide - 40), high + 130), edge=6, own=False)
        _egg(b, "Trim", "#e2d8c2", (x - 10, s * (wide - 40), high + 195), (42, 42, 42), 18, 12)
    b.box("Trim", "#f0e8d6", (12, 620, 120), (x - 10, 0, 885), edge=3, own=False)
    text(b, "LİMAN", (x - 16.5, 0, 915), 66, "#2f5f74", slot="Enamel", yaw=180)
    return b


def gantry(name, words, color):
    """Signs over the two lanes on the right hand. One drives along X under them."""
    b = Build(f"SM_{name}")
    y0, top = HALF + 90, 640
    b.tube("Enamel", STEEL, [(0, y0, -40), (0, y0, top + 40)], 15, 14)
    b.lathe("Trim", CONCRETE, [(48, -30), (48, 30), (0, 34)], (0, y0, 0), detail=14)
    for z in (top - 50, top + 30):
        b.tube("Enamel", STEEL, [(0, y0, z), (0, 90, z)], 8, 10)
    for y in np.arange(100, y0 - 90, 85):
        b.tube("Enamel", STEEL, [(0, y, top - 50), (0, y + 42, top + 30), (0, y + 85, top - 50)], 3.5, 6)
    for word, y in words:
        wide = 360
        b.box("Enamel", "#f2f0ea", (6, wide + 12, 162), (-14, y, top - 100), edge=1, own=False)
        b.box("Enamel", color, (6, wide, 150), (-16, y, top - 94), edge=1, own=False)
        text(b, word, (-19.6, y, top - 22), min(62, 64 * 5 / max(len(word), 5)), "#f6f4ee", slot="Enamel", yaw=180)
        for s in (-1, 1):                                              # an arrow down to the lane
            q = np.array([(0, 0), (s * 20, 24), (s * 20, 34), (s * 5, 18), (s * 5, 44), (0, 44)], float)
            b.add("Enamel", "#f6f4ee", [(-19.8, y + u, top - 88 + z) for u, z in q], [(-1, 0, 0)] * 6, q / 100, [(0, 1, 2), (0, 2, 3), (0, 3, 4), (0, 4, 5)])
    b.drum([(48, -30), (48, 30), (15, 33)], (0, y0, 0), 14)
    b.bar((0, y0, 0), (0, y0, top + 40), 15)
    return b


def road_lamp():
    """Stands on the green strip and lights both sides."""
    b = Build("SM_RoadLamp")
    b.lathe("Enamel", STEEL, [(20, 0), (20, 6), (11, 10), (9, 60), (6, 860), (0, 866)], detail=14)
    for s in (-1, 1):
        t = np.linspace(0, 1, 9)
        path = np.stack((0 * t, s * 230 * t, 800 + 110 * np.sin(t * np.pi / 2)), 1)
        b.tube("Enamel", STEEL, path, np.linspace(5, 3.4, 9), 10)
        b.box("Enamel", STEEL, (26, 84, 9), (0, s * 262, 906), edge=3, own=False)
        b.box("Glow", "#ffe6b8", (18, 60, 2.5), (0, s * 262, 904), edge=0.6, own=False)
    b.drum([(20, 0), (20, 6), (11, 10)]); b.drum([(10, 10), (6.5, 860)])
    return b


# ---- The tram's line

def _rails(b, way, middle, start):
    out = (way.p[:, 1] < -6900) | ((way.p[:, 1] > 6400) & (way.p[:, 1] < 26500))
    keep = out[:-1] | out[1:]
    for s in (-45, 45):
        sweep(b, "Enamel", "#6d6964", way, [(s - 3.4, -7), (s - 3.4, 2.1), (s - 2.7, 2.7), (s + 2.7, 2.7), (s + 3.4, 2.1), (s + 3.4, -7)], middle, start)
    if keep.any():
        sweep(b, "Earth", "#d8d4cc", way, [(-150, -16), (-112, -3.5), (112, -3.5), (150, -16)], middle, start, keep=keep)
        for d in np.arange(30, way.long[-1], 72):
            k = int(np.clip(np.searchsorted(way.long, d) - 1, 0, len(way.p) - 2))
            if keep[k]:
                p, yaw = way.place(d, 0, -8)
                b.box("Wood", paint("#8a6f55", b.dice.uniform(0.8, 1.15)), (22, 176, 6.5), p - middle, yaw=yaw + b.dice.uniform(-1, 1), edge=0.8, grain="y")


def _tram_bridge(b, way, middle, start):
    """Round arches of field stone, as old as the town."""
    half, span, pillar = 178.0, 1180.0, 250.0
    whole = span + pillar
    edges = [m * whole + e + d - start for m in range(int(start // whole), int((start + way.long[-1]) // whole) + 1) for e in (pillar / 2, whole - pillar / 2) for d in (-0.4, 0.4)]
    s = np.unique(np.concatenate([np.arange(0, way.long[-1], 45.0), [way.long[-1]], [e for e in edges if 0 < e < way.long[-1]]]))
    off = (s + start) % whole
    inside = np.abs(off - whole / 2) < span / 2 - 0.01
    line = np.array([way.place(v)[0] for v in s])
    right = np.array([np.interp(s, way.long, way.right[:, k]) for k in range(3)]).T
    crown = line[:, 2] - 95
    round_ = np.sqrt(np.clip(1 - ((off - whole / 2) / (span / 2)) ** 2, 0, 1)) * span / 2
    low = np.where(inside, crown - span / 2 + round_, -560.0)
    low = np.minimum(low, crown)
    top = line[:, 2] - 9
    k = np.arange(len(s) - 1)
    for side in (-1, 1):
        a = line + right * side * half
        p = np.concatenate((np.column_stack((a[:, :2], low)), np.column_stack((a[:, :2], top)))) - middle
        uv = np.concatenate((np.stack((s + start, low), 1), np.stack((s + start, top), 1))) / 100
        faces = np.stack((k, k + 1, k + 1 + len(s), k + len(s)), 1)
        same = np.abs(np.diff(low)) < 400                              # where an arch meets its pillar, the pillar goes straight down
        b.add("Rubble", "#e3d6bc", p, np.tile(right * side, (2, 1)), uv, faces[same])
        for j in k[~same]:
            q = np.array([(*a[j, :2], max(low[j], low[j + 1])), (*a[j + 1, :2], max(low[j], low[j + 1])), (*a[j + 1, :2], top[j + 1]), (*a[j, :2], top[j])])
            b.add("Rubble", "#e3d6bc", q - middle, [right[j] * side] * 4, np.stack(((s[[j, j + 1, j + 1, j]] + start), q[:, 2]), 1) / 100, [(0, 1, 2, 3)])
        # Stones round the arch, a band along the top, and a low wall.
        for j in k[inside[:-1] & inside[1:]]:
            c0, c1 = np.array((*a[j, :2], low[j])), np.array((*a[j + 1, :2], low[j + 1]))
            along = c1 - c0
            up = unit(np.cross(right[j], along)); up *= np.sign(up[2]) or 1
            q = [c0 + along * 0.05, c0 + along * 0.95, c0 + along * 0.95 + up * 52, c0 + along * 0.05 + up * 52]
            out = right[j] * side
            tint = paint("#eadfc9", b.dice.uniform(0.84, 1.08))
            b.add("Trim", tint, np.array(q) + out * 5 - middle, [out] * 4, [(0, 0), (0.45, 0), (0.45, 0.52), (0, 0.52)], [(0, 1, 2, 3)])
            for v, w in zip(q, q[1:] + q[:1]):
                n = unit(np.cross(w - v, out)); n *= np.sign(n @ ((v + w) / 2 - np.mean(q, 0))) or 1
                b.add("Trim", tint, np.array([v + out * 5, w + out * 5, w - out * 2, v - out * 2]) - middle, [n] * 4, [(0, 0), (0.4, 0), (0.4, 0.07), (0, 0.07)], [(0, 1, 2, 3)])
        u = side * half
        band = [(u + side * 14, -34), (u + side * 14, -12), (u, -12)] if side < 0 else [(u, -12), (u + 14, -12), (u + 14, -34)]
        sweep(b, "Trim", "#eadfc9", way, band, middle, start)
        i, o = side * (half - 26), side * (half + 6)
        wall = [(o, -14), (o, 44), (i, 44), (i, -14)] if side < 0 else [(i, -14), (i, 44), (o, 44), (o, -14)]
        sweep(b, "Rubble", "#e3d6bc", way, wall, middle, start)
        i, o = side * (half - 31), side * (half + 11)
        cap = [(o, 43), (o, 52), (i, 52), (i, 43)] if side < 0 else [(i, 43), (i, 52), (o, 52), (o, 43)]
        sweep(b, "Trim", "#eadfc9", way, cap, middle, start)
    # The undersides of the arches and the sides of the pillars.
    a, c = line - right * half, line + right * half
    p = np.concatenate((np.column_stack((a[:, :2], low)), np.column_stack((c[:, :2], low)))) - middle
    slope = np.gradient(low, s)
    n = unit(np.stack((np.gradient(line[:, 0], s) * slope, np.gradient(line[:, 1], s) * slope, -np.ones(len(s))), 1))
    keep = inside[:-1] & inside[1:]
    b.add("Rubble", "#d6c9ae", p, np.concatenate((n, n)), np.concatenate((np.stack((s * 0, s), 1), np.stack((s * 0 + 2 * half, s), 1))) / 100, np.stack((k, k + 1, k + 1 + len(s), k + len(s)), 1)[keep])
    for j in k[inside[:-1] != inside[1:]]:
        i = j if inside[j] else j + 1                                  # the side of a pillar looks at the arch
        n = unit((line[j + 1] - line[j]) * (1, 1, 0)) * (-1 if inside[j] else 1)
        q = [(*a[i, :2], -560), (*c[i, :2], -560), (*c[i, :2], low[i] + 60), (*a[i, :2], low[i] + 60)]
        b.add("Rubble", "#d6c9ae", np.array(q) - middle, [n] * 4, [(0, -5.6), (2 * half / 100, -5.6), (2 * half / 100, low[i] / 100), (0, low[i] / 100)], [(0, 1, 2, 3)])
    sweep(b, "Earth", "#d8d4cc", way, [(-half + 26, -10), (half - 26, -10)], middle, start)


def tram_stop(name, word, tint):
    """Where the tram stops: a platform as high as its floor, to the right of a line along X, with ramps for paws, a roof like a wing, a bench out of the
    wind, a clock, and the name of the place."""
    b = Build(f"SM_{name}")
    floor, near, far, half, ramp = 34.0, 112.0, 332.0, 400.0, 170.0
    green, wood, cream = "#1f4a46", "#a9764a", "#f2ead8"
    b.box("Trim", "#d9cfba", (2 * half, far - near - 18, floor), (0, (near + far + 18) / 2, 0), edge=0.6, own=False)
    b.box("Trim", "#efe7d6", (2 * half, 18, floor + 0.3), (0, near + 9, 0), edge=1.4, own=False)
    b.solid((-half, near, -20), (half, far, floor))
    for x in np.arange(-half + 10, half, 20):                          # knobs along the edge, to feel under one's paws
        b.box("Enamel", "#e0b23c", (18.6, 18, 0.7), (x, near + 32, floor - 0.1), edge=0.3, own=False)
    for s in (-1, 1):
        x0, x1 = s * half, s * (half + ramp)
        q = [(x0, near, floor), (x0, far, floor), (x1, far, 0), (x1, near, 0)]
        n = unit(np.array((s * floor, 0, ramp)))
        b.add("Trim", "#d9cfba", q, [n] * 4, [(0, 0), (2.2, 0), (2.2, 1.7), (0, 1.7)], [(0, 1, 2, 3)])
        for y, side in ((near, -1), (far, 1)):
            b.add("Trim", "#cfc4ae", [(x0, y, floor), (x1, y, 0), (x0, y, -20)], [(0, side, 0)] * 3, [(0, 0.34), (1.7, 0), (0, 0)], [(0, 1, 2)])
        b.hull([(x0, near, floor), (x0, far, floor), (x1, near, 0), (x1, far, 0), (x0, near, -20), (x0, far, -20)])
    # The roof: five ribs that grow out of the back and bend over the platform, with a skin of enamel over boards.
    t = np.linspace(0, 1, 15)
    curve = np.stack((far - 14 - 190 * t ** 1.9, floor + 258 * np.sin(np.clip(t * 1.25, 0, 1) * np.pi / 2) ** 0.62 + 16 * t ** 3), 1)
    ribs = np.linspace(-270, 270, 5)
    for x in ribs:
        b.tube("Enamel", green, [(x, y, z) for y, z in curve], np.linspace(5.0, 2.6, 15), 10)
        b.lathe("Enamel", green, [(9, 0), (9, 2), (5.5, 5)], (x, far - 14, floor), detail=12)
        b.bar((x, far - 14, floor), (x, far - 16, floor + 150), 5)
    over = curve[6:]
    rows = lambda up, wide: np.array([[(x, y, z + up) for y, z in over] for x in np.linspace(-wide, wide, 9)])
    b.sheet("Enamel", ACCENT, rows(7.5, 312), 2.4)
    b.sheet("Wood", wood, rows(3.6, 304), 1.4)
    b.covering(np.swapaxes(rows(8.7, 312)[::8], 0, 1)[::2], 8)
    lip = over[-1]
    b.box("Enamel", green, (628, 5, 9), (0, lip[0] - 1, lip[1] + 1), edge=1.5, own=False)
    b.box("Glow", "#ffe2ae", (560, 5, 1.8), (0, lip[0] + 26, lip[1] - 1.5), edge=0.4, own=False)
    # Glass against the wind, with a band so that nobody walks into it.
    for x0, x1 in zip(ribs, ribs[1:]):
        g = [(x0 + 7, far - 12, floor + 22), (x1 - 7, far - 12, floor + 22), (x1 - 7, far - 13, floor + 165), (x0 + 7, far - 13, floor + 165)]
        for s in (-1, 1):
            b.add("ClearGlass", "#dfeeee", np.array(g) + (0, s * 0.6, 0), [(0, s, 0)] * 4, [(0, 0), (1.3, 0), (1.3, 1.4), (0, 1.4)], [(0, 1, 2, 3)])
        b.box("Enamel", cream, (x1 - x0 - 15, 1.8, 5), ((x0 + x1) / 2, far - 12.6, floor + 92), edge=0.3, own=False)
        for z in (20, 165):
            b.box("Enamel", green, (x1 - x0 - 8, 3.4, 3.4), ((x0 + x1) / 2, far - 12.6, floor + z), edge=0.6, own=False)
    b.solid((-272, far - 15, floor), (272, far - 11, floor + 168))
    for i in range(4):                                                 # the bench
        b.box("Wood", wood, (330, 9.4, 3.6), (-60, far - 74 + i * 11, floor + 42), edge=0.9, grain="x")
    for i in range(3):
        b.box("Wood", wood, (330, 3, 9), (-60, far - 30 + i * 2.6, floor + 52 + i * 12), roll=12, edge=0.9, grain="x")
    for x in (-205, -60, 85):
        b.tube("Enamel", green, [(x, far - 76, floor + 40), (x, far - 36, floor + 40), (x, far - 22, floor + 84)], 2.4, 8)
        b.tube("Enamel", green, [(x, far - 56, floor), (x, far - 56, floor + 40)], 2.8, 8)
        b.bar((x, far - 56, floor), (x, far - 56, floor + 40), 3)
    b.solid((-225, far - 80, floor + 41), (105, far - 36, floor + 45.6)); b.hull([(x, y + d, z) for x in (-225, 105) for y, z in ((far - 31, floor + 51), (far - 23, floor + 85)) for d in (0, 4)])
    # The name of the place over the edge of the roof, both ways, and on a board at the end.
    for s in (-1, 1):
        b.tube("Enamel", green, [(s * 120, lip[0] + 2, lip[1] + 4), (s * 120, lip[0] + 2, lip[1] + 24)], 2, 8)
    b.box("Enamel", cream, (296, 5, 46), (0, lip[0] + 2, lip[1] + 14), edge=1.2, own=False)
    b.box("Enamel", tint, (286, 6.4, 37), (0, lip[0] + 2, lip[1] + 18.5), edge=1.0, own=False)
    for yaw, d in ((-90, -3.4), (90, 3.4)):
        text(b, word, (0, lip[0] + 2 + d, lip[1] + 25), 23, "#fbf6ea", slot="Enamel", yaw=yaw)
    x = half - 44
    b.box("Enamel", green, (12, 74, 8), (x, far - 46, floor), edge=1.5, own=False)
    b.box("Enamel", tint, (8, 66, 200), (x, far - 46, floor + 8), edge=2, own=False)
    b.solid((x - 5, far - 80, floor), (x + 5, far - 12, floor + 208))
    for s, yaw in ((1, 0), (-1, 180)):
        b.box("Enamel", cream, (1.2, 56, 44), (x + s * 4.2, far - 46, floor + 152), edge=0.4, own=False)
        text(b, "T", (x + s * 4.9, far - 46, floor + 159), 30, tint, slot="Enamel", yaw=yaw)
        for k, (stop, *_) in enumerate(layout.TRAM_STOPS):             # the line with its five stops, this one large
            here = STOPS[k][0] == name
            z = floor + 132 - k * 21
            if k:
                b.box("Enamel", cream, (1.0, 2.2, 22), (x + s * 4.2, far - 66 + (0 if s > 0 else 40), z), edge=0.2, own=False)
            b.lathe("Enamel", "#e0b23c" if here else cream, [(5.4 if here else 3.6, -0.8), (5.4 if here else 3.6, 0.9), (0, 0.9)], (x + s * 4.2, far - 66 + (0 if s > 0 else 40), z), pitch=-90 * s, detail=16)
            text(b, STOPS[k][1], (x + s * 4.8, far - 40 - (0 if s > 0 else 12), z - 4), 8, "#fbf6ea", slot="Enamel", yaw=yaw)
    # A clock on a post.
    x, y = -half + 46, far - 40
    b.lathe("Enamel", green, [(13, 0), (13, 4), (6, 9), (4.4, 40), (3.6, 236), (0, 240)], (x, y, floor), detail=16)
    b.drum([(13, 0), (6, 9)], (x, y, floor)); b.drum([(5, 9), (4, 240)], (x, y, floor))
    top = floor + 262
    b.lathe("Enamel", green, [(27, -7), (28.5, -3), (28.5, 3), (27, 7)], (x, y, top), pitch=90, detail=28, solid=True)
    for s, yaw in ((1, 0), (-1, 180)):
        b.lathe("Enamel", "#fbf6ea", [(26, 0), (0, 0.4)], (x + s * 6.4, y, top), pitch=-90 * s, detail=28)
        for h in range(12):
            a = h * np.pi / 6
            b.box("Enamel", DARK, (0.8, 1.6 if h % 3 else 2.6, 4 if h % 3 else 6), (x + s * 7.0, y + 21 * np.sin(a), top + 21 * np.cos(a) - 2.5), roll=-np.degrees(a), edge=0, own=False)
        for long, wide, a in ((13, 2.4, 5.55), (19.5, 1.7, 1.15)):
            c = np.array((0, np.sin(a), np.cos(a))) * long / 2
            b.tube("Enamel", DARK, [(x + s * 7.4, y, top), (x + s * 7.4, y + s * c[1] * 2, top + c[2] * 2)], wide / 2, 6)
        b.lathe("Brass", "#c79a3a", [(2.4, 0), (0, 1.4)], (x + s * 7.2, y, top), pitch=-90 * s, detail=12)
    # Flowers in a tub.
    x, y = 215, far - 58
    b.lathe("Clay", "#c98a62", [(22, 0), (27, 30), (30, 32), (30, 37), (25, 37), (24, 31)], (x, y, floor), detail=22)
    b.lathe("Earth", "#8a6f55", [(25, 32), (0, 33)], (x, y, floor), detail=16)
    b.drum([(22, 0), (30, 37)], (x, y, floor))
    n = 120
    place = np.array((x, y, floor + 50)) + unit(b.dice.normal(size=(n, 3)) + (0, 0, 0.5)) * b.dice.uniform(8, 27, (n, 1))
    tone = b.dice.uniform(0.75, 1.15, n)
    b.cards("Leaf", place, unit(place - (x, y, floor + 34)) + b.dice.normal(0, 0.3, (n, 3)), unit(b.dice.normal(size=(n, 3)) + (0, 0, 1.2)), b.dice.uniform(15, 24, n), b.dice.choice((4, 5, 6, 7, 7), n), (4, 4), np.stack((tone, tone, tone, np.ones(n)), 1), (x, y, floor + 30))
    return b


STOPS = [("TramStopBeach", "SAHİL", "#c8862f"), ("TramStopSquare", "MEYDAN", "#a83a30"), ("TramStopUpper", "YUKARI", "#7d4f86"), ("TramStopBay", "KOY", "#24707f"), ("TramStopCity", "ŞEHİR", "#2f5a8c")]


def boardwalk():
    """Boards through the dunes, with a rope on posts."""
    b = Build("SM_Boardwalk")
    way = Way(layout.boardwalk())
    middle, wide = np.array(PLACES["Boardwalk"][:3]), 78
    for d in np.arange(6, way.long[-1] - 4, 15.5):
        p, yaw = way.place(d)
        k = int(np.clip(np.searchsorted(way.long, d) - 1, 0, len(way.p) - 2))
        pitch = np.degrees(np.arcsin(way.ahead[k][2]))
        b.box("Wood", paint("#b39a7a", b.dice.uniform(0.80, 1.12)), (14.2, 2 * wide + b.dice.uniform(-5, 5), 3.4), p - middle + (0, 0, b.dice.uniform(-0.3, 0.3)), yaw=yaw + b.dice.uniform(-0.8, 0.8), pitch=pitch, edge=0.6, grain="y")
    for s in (-1, 1):
        sweep(b, "Wood", "#8f7657", way, [(s * 56 - 5, -14), (s * 56 - 5, 0.5), (s * 56 + 5, 0.5), (s * 56 + 5, -14)], middle)
        tops = []
        for d in np.arange(20, way.long[-1], 235):
            p, yaw = way.place(d, s * (wide + 3), 0)
            p = p - middle
            b.lathe("Wood", "#97805f", [(5.2, -45), (5.0, 78), (3.8, 82), (0, 83)], p, detail=10)
            tops.append(p + (0, 0, 70))
        for a, c in zip(tops, tops[1:]):
            b.rope("Cloth", "#c9b48c", a, c, 9, 1.7)
    return b


def write_places(folder):
    """For Tools/build_harbor.py: the name, x, y, z and yaw of every piece that belongs in one place."""
    with open(os.path.join(folder, "ways.txt"), "w", encoding="ascii", newline="\n") as file:
        for name, (x, y, z, yaw) in PLACES.items():
            file.write(f"{name} {x:.1f} {y:.1f} {z:.1f} {yaw:.3f}\n")


def _between(line, low, high):
    return [p for p in line if low <= p[1] <= high]


ROAD, TRAM, BOARDS = layout.road(), layout.tram()[0], layout.boardwalk()
PLACES["Boardwalk"] = (*(round(v / 100) * 100.0 for v in BOARDS[len(BOARDS) // 2]), 0.0)
PIECES = {**dict(parts(ROAD, "Road", 40, _road)), **dict(parts(_between(ROAD, *layout.VIADUCT), "Viaduct", 22, _viaduct)), **dict(parts(TRAM, "Rails", 40, _rails)),
          **dict(parts(_between(TRAM, *layout.TRAM_BRIDGE), "TramBridge", 20, _tram_bridge)), "Tunnel": tunnel, "TunnelFront": tunnel_front, "RoadLamp": road_lamp,
          "SignCity": lambda: gantry("SignCity", (("ŞEHİR", LANE_MIDDLE - 185), ("KOY", LANE_MIDDLE + 185)), "#2b5fa3"), "SignTown": lambda: gantry("SignTown", (("LİMAN", LANE_MIDDLE - 185), ("SAHİL", LANE_MIDDLE + 185)), "#2b5fa3"),
          **{name: (lambda name=name, word=word, tint=tint: tram_stop(name, word, tint)) for name, word, tint in STOPS}, "Boardwalk": boardwalk}
