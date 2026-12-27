"""Everything on wheels, and what hangs on the boat. All look along +X, with the origin on the ground under their middle."""
import numpy as np

from liman_build import ACCENT, DYED, THIRD, Build, paint
from town_more import _egg, _tube

CHROME, BLACK, RUBBER, GLASS = "#cfd3da", "#0f0f11", "#121214", "#2c3a42"


def _loft(b, slot, color, stations, around=28, power=3.2, cap=True, solid=False):
    """A rounded body from cross-sections (x, half width, bottom, top). Solid ones are exactly as solid as they look."""
    stations = np.asarray(stations, float)
    t = np.linspace(0, 2 * np.pi, around + 1)
    c, s = np.cos(t), np.sin(t)
    ry, rz = np.sign(c) * np.abs(c) ** (2 / power), np.sign(s) * np.abs(s) ** (2 / power)
    rows = []
    for x, half, z0, z1 in stations:
        rows.append(np.stack((np.full_like(t, x), ry * half, (z0 + z1) / 2 + rz * (z1 - z0) / 2), -1))
    p = np.array(rows)
    n = np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1))
    middle = np.stack((stations[:, 0], 0 * stations[:, 0], (stations[:, 2] + stations[:, 3]) / 2), -1)[:, None]
    n *= np.sign((n * (p - middle)).sum(-1, keepdims=True))
    n[:, -1] = n[:, 0] = n[:, 0] + n[:, -1]
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)
    index = np.arange(p.shape[0] * p.shape[1]).reshape(p.shape[:2])
    faces = np.stack((index[:-1, :-1], index[1:, :-1], index[1:, 1:], index[:-1, 1:]), -1).reshape(-1, 4)
    b.add(slot, color, p.reshape(-1, 3), n.reshape(-1, 3), (p[..., [0, 2]] / 100).reshape(-1, 2), faces)
    if solid:
        for a, c in zip(p, p[1:]):
            b.hull(np.concatenate((a[:-1:2], c[:-1:2])))
    if cap:
        for row, way in ((0, -1), (-1, 1)):
            ring = p[row][:-1]
            q = np.concatenate((ring, ring.mean(0)[None]))
            k = len(ring)
            b.add(slot, color, q, np.tile((way, 0.0, 0.0), (k + 1, 1)), q[:, 1:] / 100, [(i, (i + 1) % k, k) for i in range(k)])


def _wheel(b, x, y, radius, wide, rim=CHROME, side=None):
    """A tire with a hub, its axle along Y."""
    side = side if side is not None else (1 if y >= 0 else -1)
    b.hull([(x + radius * np.cos(a), y + s * wide * 0.5, radius + radius * np.sin(a)) for a in np.arange(12) * np.pi / 6 for s in (-1, 1)])
    r, w = radius, wide / 2
    b.lathe("Rubber", RUBBER, [(r * 0.60, -w), (r * 0.90, -w), (r, -w * 0.6), (r, w * 0.6), (r * 0.90, w), (r * 0.60, w)], (x, y, r), roll=90, detail=22)
    for s in (-1, 1):
        b.lathe("Rubber" if s != side else "Brass", BLACK if s != side else rim, [(r * 0.66, 0), (r * 0.60, wide * 0.10), (r * 0.40, wide * 0.02), (r * 0.17, wide * 0.10), (0, wide * 0.16)], (x, y + s * w * 0.78, r), roll=-90 * s, detail=18)


def car_wheel():
    b = Build("SM_CarWheel")
    r, w = 29.0, 7.5
    b.lathe("Rubber", RUBBER, [(17.5, -w), (26, -w), (r, -4.5), (r, 4.5), (26, w), (17.5, w)], roll=90, detail=26)
    for s in (-1, 1):
        b.lathe("Enamel", "#f1e6c8", [(23.5, 0), (18.5, 0.5)], (0, s * w * 1.02, 0), roll=-90 * s, detail=26)         # white walls
        b.lathe("Brass", CHROME, [(18.5, 0), (17.5, 1.4), (12, -0.5), (6, 1.8), (0, 3.2)], (0, s * w * 0.92, 0), roll=-90 * s, detail=22)
        for k in range(5):                                             # small slots, so that one sees it turn
            a = k * 2 * np.pi / 5
            _egg(b, "Rubber", BLACK, (14.2 * np.cos(a), s * (w * 0.92 + 0.6), 14.2 * np.sin(a)), (2.2, 0.8, 2.2), 8, 5)
    return b


def car_helm():
    b = Build("SM_CarHelm")
    a = np.linspace(0, 2 * np.pi, 29)
    b.tube("Enamel", "#f1e6c8", np.stack((0 * a, 15 * np.cos(a), 15 * np.sin(a)), 1), 1.3, 8, close=False)
    for k in (90, 210, 330):
        t = np.radians(k)
        _tube(b, "Brass", CHROME, (0, 0, 0), (0, 15 * np.cos(t), 15 * np.sin(t)), 1.4)
    b.lathe("Enamel", "#b8423a", [(4.2, -1.5), (4.2, 0.6), (2.5, 1.8), (0, 2.2)], pitch=-90, detail=16)
    _tube(b, "Iron", BLACK, (0, 0, 0), (26, 0, 0), 2.4)
    return b


def car():
    """A small open car, turquoise and cream. Its wheels and its steering wheel are pieces of their own."""
    b = Build("SM_Car")
    body, cream, red = "#1f958f", "#f1e6c8", "#a83a30"
    # The lower body, higher at both ends than where one sits.
    _loft(b, "Enamel", body, [(-164, 44, 34, 58), (-158, 58, 28, 68), (-140, 66, 24, 75), (-105, 69, 22, 78), (-78, 69, 22, 76), (-72, 69, 22, 60), (30, 69, 22, 60), (38, 69, 22, 77), (70, 69, 22, 79), (110, 67, 22, 76), (142, 62, 24, 70), (158, 52, 28, 62), (164, 40, 34, 54)], power=4.2)
    for y in (-1, 1):
        b.box("Enamel", body, (112, 7, 22), (-21, y * 63, 54), edge=3.0, own=False)                             # doors
        b.box("Brass", CHROME, (128, 1.6, 2.6), (0, y * 69.2, 50), edge=0.6, own=False)
        b.box("Enamel", cream, (128, 1.4, 13), (0, y * 69.0, 30), edge=0.6, own=False)
        b.box("Brass", CHROME, (11, 2, 2), (-52, y * 70, 66), edge=0.6, own=False)
        for x in (-105, 105):                                                                                  # arches over the wheels
            t = np.linspace(-0.12, np.pi + 0.12, 15)
            for inner, outer, yy, tint in ((33, 40, y * 70, body), (0, 34, y * 69.4, BLACK)):
                p = np.array([[(x + r * np.cos(a), yy, 29 + r * np.sin(a)) for r in (inner, outer)] for a in t])
                b.sheet("Rubber" if tint == BLACK else "Enamel", tint, p, 2.5)
    b.box("Wood", "#3a2f28", (108, 112, 3), (-20, 0, 36), edge=1, own=False)                                    # its floor
    for x, wide in ((-52, 104),):
        b.box("Cloth", red, (40, wide, 13), (x, 0, 44), edge=5, own=False)
        b.box("Cloth", red, (13, wide, 34), (x - 22, 0, 50), edge=5, pitch=9, own=False)
        for y in np.linspace(-42, 42, 7):
            b.box("Cloth", "#8d2f27", (30, 0.8, 1.2), (x + 2, y, 56.4), edge=0.3, own=False)
    b.box("Enamel", cream, (9, 122, 17), (33, 0, 58), edge=3, own=False)                                        # the dashboard, with its radio
    b.box("Brass", CHROME, (1.5, 26, 8), (28.4, 0, 63), edge=0.5, own=False).box("Tea", "#ffd98a", (1.2, 15, 3.4), (27.6, 0, 66), edge=0.3, own=False)
    b.lathe("Iron", BLACK, [(6, 0), (6, 1), (0, 1.4)], (28.4, -30, 68), pitch=-90, detail=16)
    top, foot = 112.0, 78.0
    for y in (-1, 1):
        b.tube("Brass", CHROME, [(50, y * 60, foot - 2), (36, y * 54, top)], 1.8, 8)
    b.tube("Brass", CHROME, [(36, -54, top), (37.5, -30, top + 2), (38, 0, top + 2.6), (37.5, 30, top + 2), (36, 54, top)], 1.8, 8)
    b.add("ClearGlass", "#dfeef0", [(50, -59, foot), (50, 59, foot), (36.5, 53, top), (36.5, -53, top)], [(0.92, 0, 0.38)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)])
    b.tube("Brass", CHROME, [(42, 0, top - 8), (33, 0, top - 9)], 0.8, 6).box("Brass", CHROME, (1.6, 18, 5), (32.5, 0, top - 12), edge=0.6, own=False)
    _loft(b, "Enamel", body, [(40, 24, 72, 79), (70, 30, 70, 84.5), (110, 26, 66, 81), (150, 14, 56, 68)], power=2.6)   # a ridge along the bonnet
    b.tube("Cloth", cream, [(-82, -58, 74), (-96, -56, 82), (-98, 0, 85), (-96, 56, 82), (-82, 58, 74)], 6.5, 10)       # the folded roof
    for y in (-1, 1):
        b.lathe("Brass", CHROME, [(12.5, -5), (13, 0), (11, 2)], (156, y * 44, 58), pitch=90, detail=20)
        _egg(b, "Tea", "#fff3c4", (157, y * 44, 58), (4.5, 10.5, 10.5))
        _egg(b, "Tea", "#d8362c", (-159, y * 46, 56), (4.5, 7.5, 5.0))
        _egg(b, "Tea", "#f29a2e", (160, y * 47, 42), (3.0, 4.5, 3.0))
    for z in np.linspace(40, 54, 5):
        b.box("Brass", CHROME, (3, 50 - abs(z - 47), 1.4), (164, 0, z), edge=0.3, own=False)                     # its grille smiles
    for x in (-1, 1):
        p = [(x * (166 - 10 * (abs(y) / 62) ** 3), y, 32) for y in np.linspace(-62, 62, 13)]
        b.tube("Brass", CHROME, p, 4.2, 10)
        b.box("Enamel", "#f4f1e8", (1.4, 30, 8), (x * 170, 0, 28), edge=0.3, own=False)
    b.tube("Brass", CHROME, [(-140, 40, 26), (-172, 40, 25)], 2.4, 8)
    return b


def tram():
    """A small open tram, red below and cream above, with a way in on both sides. Its floor is 34 cm up."""
    b = Build("SM_Tram")
    red, cream, wood, iron, gold = "#b5342a", "#f1e6c8", "#8a5c34", "#34343a", "#c79a3a"
    half, wide, floor = 372.0, 100.0, 34.0
    for x in (-250, 250):                                                      # two trucks of four wheels
        b.box("Iron", iron, (150, 118, 10), (x, 0, 13), edge=2)
        for dx in (-46, 46):
            for y in (-45, 45):
                _wheel(b, x + dx, y, 15, 9, "#6c6a68")
    b.box("Iron", iron, (260, 120, 12), (0, 0, 10), edge=2)
    b.box("Wood", wood, (2 * half, 2 * wide, 9), (0, 0, floor - 9), edge=1.2, grain="x")
    b.solid((-half, -wide, floor - 10), (half, wide, floor))
    for y in np.arange(-92, 93, 11.5):                                         # its boards
        b.box("Wood", "#7d5230" if int(round(y / 11.5)) % 2 else "#93643a", (2 * half - 8, 11, 0.8), (0, y, floor - 0.7), edge=0.3, grain="x")
    for y in (-1, 1):                                                          # its sides, open for a door in the middle
        b.box("Iron", gold, (150, 3, 1.4), (0, y * (wide - 2), floor), edge=0.3)
        for x in (-1, 1):
            a, c = 78.0, half
            middle, long = x * (a + c) / 2, c - a
            b.box("Paint", red, (long, 6, 58), (middle, y * (wide - 3), floor - 10), edge=1.5, solid=True, own=False)
            b.box("Paint", cream, (long, 7, 14), (middle, y * (wide - 3), floor + 48), edge=1.2, solid=True, own=False)
            b.box("Wood", wood, (long + 2, 10, 4), (middle, y * (wide - 3), floor + 62), edge=1.4, solid=True, grain="x")
            b.box("Paint", gold, (long - 24, 0.8, 1.6), (middle, y * (wide + 0.4), floor + 40), edge=0.2, own=False)
            b.box("Paint", gold, (long - 24, 0.8, 1.6), (middle, y * (wide + 0.4), floor + 4), edge=0.2, own=False)
    for x in (-1, 1):                                                          # its rounded ends
        t = np.linspace(-np.pi / 2, np.pi / 2, 15)
        curve = np.stack((x * (half - 6 + 34 * np.cos(t) ** 0.8), (wide - 3) * np.sin(t)), 1)
        for z0, z1, tint in ((floor - 12, floor + 48, red), (floor + 48, floor + 66, cream)):
            b.sheet("Paint", tint, [[(cx, cy, z) for cx, cy in curve] for z in (z0, z1)], 4)
        b.add("Wood", wood, [(*q, floor - 0.1) for q in curve], [(0, 0, 1)] * len(curve), curve / 100, [(0, i, i + 1) for i in range(1, len(curve) - 1)])
        b.hull([(cx, cy, z) for cx, cy in curve for z in (floor - 10, floor)])
        for i in range(0, 14, 2):
            b.hull([(cx * k, cy * k, z) for cx, cy in curve[i:i + 3] for k in (0.985, 1.0) for z in (floor, floor + 66)])
        b.tube("Wood", wood, [(*q, floor + 67) for q in curve], 3.2, 8, close=False)
        b.lathe("Iron", gold, [(13, -4), (13.5, 0), (11, 2.5)], (x * (half + 27), 0, floor + 24), pitch=90 * x, detail=20)
        _egg(b, "Tea", "#fff0bc", (x * (half + 28), 0, floor + 24), (4, 10.5, 10.5))
        for y in (-1, 1):
            _egg(b, "Tea", "#d8362c", (x * (half + 11), y * 70, floor + 10), (4, 5, 5))
        b.box("Iron", iron, (16, 60, 9), (x * (half + 22), 0, 15), edge=3)     # the fender
        # Where the driver would stand: a brass handle and a bell.
        b.lathe("Iron", iron, [(9, 0), (9, 50), (12, 53), (12, 60), (0, 62)], (x * (half - 8), 22, floor), detail=16)
        b.drum([(10, 0), (12, 62)], (x * (half - 8), 22, floor))
        b.tube("Brass", gold, [(x * (half - 8), 22, floor + 64), (x * (half - 22), 34, floor + 64), (x * (half - 22), 34, floor + 71)], 1.4, 8)
        b.lathe("Brass", gold, [(8, 0), (7.5, 4), (3, 8), (0, 9)], (x * (half - 4), -26, floor + 178), detail=16)
    posts = [(x, y) for x in (-half + 4, -222, -80, 80, 222, half - 4) for y in (-wide + 4, wide - 4)]
    for x, y in posts:
        b.lathe("Brass" if abs(x) == 80 else "Wood", gold if abs(x) == 80 else cream, [(2.6, 0), (2.6, 168)], (x, y, floor), detail=12)
        b.bar((x, y, floor), (x, y, floor + 168), 2.8)
    for x in (-1, 1):                                                          # benches across it, a way through in the middle
        for bx in (118, 190, 262, 326):
            for y in (-1, 1):
                b.box("Wood", wood, (38, 60, 4), (x * bx, y * 62, floor + 26), edge=1.2, grain="y", solid=True)
                back = x * bx + x * 17
                b.box("Wood", wood, (4, 60, 30), (back, y * 62, floor + 32), edge=1.2, grain="y", solid=True)
                b.tube("Brass", gold, [(back, y * 33, floor + 62), (back, y * 91, floor + 62)], 1.5, 8)
                for yy in (36, 88):
                    b.box("Iron", iron, (30, 4, 26), (x * bx, y * yy, floor), edge=0.8)
    for y in (-1, 1):                                                          # a rail with straps to hold on to
        b.tube("Brass", gold, [(-half + 20, y * 30, floor + 158), (half - 20, y * 30, floor + 158)], 1.3, 8)
        for x in np.arange(-300, 301, 60):
            b.tube("Cloth", "#6a4a30", [(x, y * 30, floor + 158), (x, y * 30, floor + 142)], 0.7, 5)
            a = np.linspace(0, 2 * np.pi, 13)
            b.tube("Wood", cream, np.stack((x + 4.6 * np.cos(a), 0 * a + y * 30, floor + 137.5 + 4.6 * np.sin(a)), 1), 0.8, 6, close=False)
    # The roof: a low curve with a lantern along it, and a board that says where it goes.
    top = floor + 168
    y = np.linspace(-wide - 10, wide + 10, 15)
    ends = np.array([-half - 40, -half - 20, -half, half, half + 20, half + 40.0])
    drop = np.array([8, 2.5, 0, 0, 2.5, 8.0])
    b.sheet("Paint", cream, [[(x, yy * (1 - 0.0022 * d * d), top + 16 - 15 * (yy / (wide + 10)) ** 2 - d) for yy in y] for x, d in zip(ends, drop)], 3)
    rise = lambda yy: top + 17.5 - 15 * (yy / (wide + 10)) ** 2
    for y0, y1 in zip(y[::2], y[2::2]):                                        # as solid as it is curved
        b.hull([(x, yy, rise(yy) - low) for x in (-half - 12, half + 12) for yy in (y0, (y0 + y1) / 2, y1) for low in (0, 5)])
        for x in (-1, 1):
            b.hull([(x * far, yy * (1 - 0.0022 * d * d), rise(yy) - d - low) for far, d in ((half + 12, 1.5), (half + 40, 8.0)) for yy in (y0, y1) for low in (0, 5)])
    b.sheet("Wood", wood, [[(x, yy, top + 12 - 15 * (yy / (wide + 10)) ** 2) for yy in y] for x in (-half - 20, half + 20)], 1)
    b.box("Paint", cream, (520, 84, 20), (0, 0, top + 10), edge=2, own=False, solid=True)
    b.box("Paint", red, (548, 104, 5), (0, 0, top + 30), edge=2.4, own=False, solid=True)
    for side in (-1, 1):
        for x in np.arange(-234, 235, 39):
            b.add("Glass", "#ffffff", [(x - 15, side * 42.3, top + 16), (x + 15, side * 42.3, top + 16), (x + 15, side * 42.3, top + 28), (x - 15, side * 42.3, top + 28)], [(0, side, 0)] * 4, [(0.8, 0), (1, 0), (1, 1), (0.8, 1)], [(0, 1, 2, 3)])
        b.box("Paint", red, (2 * half + 40, 2.4, 9), (0, side * (wide + 9), top - 6), edge=0.8, own=False)
        b.box("Paint", gold, (2 * half + 40, 0.8, 1.2), (0, side * (wide + 10.6), top - 3), edge=0.2, own=False)
        for x in (-150, 0, 150):
            _egg(b, "Tea", "#ffe7a8", (x, side * 18, top + 4), (7, 7, 5))
    for a, c in (((-60, 0, top + 36), (-10, 0, top + 80)), ((-10, 0, top + 80), (-50, 0, top + 122))):
        for yy in (-16, 16):
            _tube(b, "Iron", iron, (a[0], yy, a[2]), (c[0], yy * 0.8, c[2]), 2.4)
    _tube(b, "Iron", iron, (-50, -48, top + 122), (-50, 48, top + 122), 3.0)   # its bow against the wire
    return b


def outboard():
    """A small outboard motor. The origin is where it hangs on the stern; the propeller is under it."""
    b = Build("SM_Outboard")
    _loft(b, "Enamel", "#e8e4da", [(-30, 7, 14, 30), (-26, 11, 9, 37), (-10, 13, 6, 41), (6, 12, 7, 38), (12, 8, 12, 30)], power=3.0)
    b.box("Enamel", "#b8423a", (34, 26.4, 3), (-9, 0, 17), edge=0.8, own=False)
    b.box("Iron", "#4a4d52", (13, 9, 62), (-12, 0, -52), edge=2.5)
    b.box("Iron", "#4a4d52", (30, 14, 2), (-14, 0, -34), edge=0.6)
    _egg(b, "Iron", "#4a4d52", (-12, 0, -52), (17, 5, 5))
    for k in range(3):
        a = k * 2 * np.pi / 3
        _egg(b, "Iron", "#8d9294", (-29, 7 * np.cos(a), -52 + 7 * np.sin(a)), (1.6, 3 + 4 * abs(np.cos(a)), 3 + 4 * abs(np.sin(a))), 10, 6)
    b.box("Iron", "#33363a", (10, 18, 22), (2, 0, -14), edge=1.5)
    b.tube("Iron", "#33363a", [(6, 0, 16), (28, 0, 20), (52, 0, 23)], 1.8, 8).tube("Iron", BLACK, [(42, 0, 21.8), (54, 0, 23.2)], 2.7, 10)
    return b


# ---- The others on the road. Their paint is dyed, so that no two need to look the same.

def _lights(b, front, back, y, z, size=9.0):
    for s in (-1, 1):
        if front is not None:
            _egg(b, "Tea", "#fff3c4", (front, s * y, z), (4, size, size * 0.7))
        _egg(b, "Tea", "#d8362c", (back, s * y, z + 3), (3, size * 0.8, size * 0.6))


def _saloon(name, long, wide, high, roof, waist=62.0, wheel=30.0, back=None):
    """A car with a roof. `roof` holds x from the front of the windscreen to the end of the back window: foot, top, top, foot."""
    b = Build(name)
    h, w = long / 2, wide / 2
    _loft(b, "Enamel", DYED, [(-h, w * 0.72, 32, waist - 8), (-h + 7, w * 0.9, 24, waist - 1), (-h + 35, w, 20, waist + 2), (0, w, 19, waist + 2), (h - 60, w, 19, waist), (h - 22, w * 0.94, 21, waist - 7), (h - 5, w * 0.84, 26, waist - 14), (h, w * 0.66, 32, waist - 20)], power=4.6, solid=True)
    f0, f1, r1, r0 = roof
    # The cabin: glass all round, with the roof on posts.
    _loft(b, "Tea", GLASS, [(r0, w * 0.80, waist - 6, waist + 2), (r1, w * 0.74, waist - 6, high - 5), (f1, w * 0.74, waist - 6, high - 5), (f0, w * 0.82, waist - 6, waist + 2)], power=5.5, cap=False, solid=True)
    _loft(b, "Enamel", DYED, [(r1 - 14, w * 0.66, high - 12, high - 8), (r1 + 6, w * 0.76, high - 9, high - 1), ((r1 + f1) / 2, w * 0.77, high - 8, high + 1), (f1 - 4, w * 0.76, high - 9, high - 1), (f1 + 12, w * 0.68, high - 12, high - 8)], power=4, solid=True)
    for s in (-1, 1):
        for a, c in (((f0, w * 0.83, waist), (f1, w * 0.745, high - 5)), ((r0, w * 0.81, waist), (r1, w * 0.745, high - 5)), (((f1 + r1) / 2, w * 0.86, waist), ((f1 + r1) / 2, w * 0.76, high - 5))):
            _tube(b, "Enamel", DYED, (a[0], s * a[1], a[2]), (c[0], s * c[1], c[2]), 7)
        b.box("Brass", CHROME, (long * 0.74, 1.4, 1.8), (0, s * w * 1.0, waist - 15), edge=0.4, own=False)
        for x in ((f1 + r1) / 2 + 20, (f1 + r1) / 2 - 52):
            b.box("Brass", CHROME, (12, 2, 2), (x, s * (w + 0.4), waist - 8), edge=0.5, own=False)
        _egg(b, "Enamel", DYED, (f0 - 8, s * (w + 7), waist + 8), (5, 8, 6))
        for x in (-h + long * 0.2, h - long * 0.19):
            t = np.linspace(0, np.pi, 11)
            b.sheet("Rubber", BLACK, [[(x + r * np.cos(a), s * (w - 0.4), min(wheel + r * np.sin(a), waist - 13)) for r in (0, wheel + 5)] for a in t], 1.5)
            _wheel(b, x, s * (w - 6), wheel, 17)
    for x in (-1, 1):
        b.box("Rubber", "#50535a", (10, wide * 0.94, 10), (x * (h - 3), 0, 26), edge=3, own=False, solid=True)
        b.box("Enamel", "#f4f1e8", (1.4, 34, 8), (x * (h + 2.4), 0, 27), edge=0.3, own=False)
    b.box("Rubber", BLACK, (3, wide * 0.42, 9), (h - 1.5, 0, waist - 26), edge=1, own=False)
    _lights(b, h - 3.5, -h + 1, w * 0.62, waist - 19)
    return b


def traffic_car():
    return _saloon("SM_TrafficCar", 410, 170, 142, (78, 34, -88, -140))


def traffic_hatch():
    return _saloon("SM_TrafficHatch", 350, 162, 146, (74, 32, -128, -164), waist=66)


def traffic_taxi():
    b = _saloon("SM_TrafficTaxi", 420, 172, 143, (80, 36, -90, -142))
    b.box("Tea", "#fff0b0", (14, 44, 11), (-20, 0, 144), edge=2, own=False, solid=True)
    for s in (-1, 1):                                                   # a chequered band
        for i in range(24):
            for k in range(2):
                if (i + k) % 2:
                    b.box("Enamel", BLACK, (7, 0.8, 5), (-84 + i * 7, s * 86.6, 51 + k * 5), edge=0.1, own=False)
    return b


def traffic_van():
    """A delivery van."""
    b = Build("SM_TrafficVan")
    _loft(b, "Enamel", DYED, [(-240, 84, 34, 208), (-234, 92, 26, 216), (-200, 94, 24, 219), (90, 94, 24, 219), (128, 91, 24, 205), (182, 88, 24, 128), (226, 82, 26, 108), (238, 70, 32, 92)], power=6, solid=True)
    b.add("Tea", GLASS, [(134, -76, 200), (134, 76, 200), (184, 78, 132), (184, -78, 132)], [(0.8, 0, 0.6)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)], at=(2.0, 0, 1.4))
    for s in (-1, 1):
        b.add("Tea", GLASS, [(70, s * 95.4, 130), (150, s * 94, 130), (122, s * 95, 192), (70, s * 95.4, 192)], [(0, s, 0)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)])
        b.box("Enamel", ACCENT, (300, 1.2, 22), (-74, s * 94.6, 88), edge=0.3, own=False)
        for x in (56, -84):
            b.box("Rubber", "#50535a", (1.2, 1.4, 150), (x, s * 94.6, 46), edge=0.2, own=False)
        _egg(b, "Rubber", BLACK, (150, s * 106, 140), (5, 9, 13))
        for x in (-150, 150):
            t = np.linspace(0, np.pi, 11)
            b.sheet("Rubber", BLACK, [[(x + r * np.cos(a), s * 94.4, 35 + r * np.sin(a)) for r in (0, 41)] for a in t], 1.5)
            _wheel(b, x, s * 86, 35, 20)
    b.box("Rubber", "#50535a", (12, 176, 14), (234, 0, 30), edge=3, own=False, solid=True).box("Iron", "#50535a", (10, 180, 12), (-240, 0, 30), edge=3, own=False, solid=True)
    _lights(b, 233, -238, 62, 78, 11)
    return b


def _cab(b, front, back, wide, high):
    """The cab of a lorry, flat in front."""
    w = wide / 2
    _loft(b, "Enamel", DYED, [(back, w * 0.96, 52, high), (back + 8, w, 48, high + 3), (front - 34, w, 46, high + 1), (front - 12, w * 0.98, 46, high - 14), (front, w * 0.93, 48, high * 0.56)], power=7, solid=True)
    b.add("Tea", GLASS, [(front - 1, -w * 0.84, high * 0.60), (front - 1, w * 0.84, high * 0.60), (front - 15, w * 0.82, high - 24), (front - 15, -w * 0.82, high - 24)], [(0.97, 0, 0.2)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)], at=(3.4, 0, 0))
    b.box("Rubber", BLACK, (4, wide * 0.7, 30), (front, 0, 78), edge=1.5, own=False)
    b.box("Brass", CHROME, (10, wide, 22), (front + 1, 0, 40), edge=4, own=False)
    b.box("Enamel", DYED, (30, wide * 0.94, 9), (front - 14, 0, high - 6), edge=3, own=False, solid=True)
    for s in (-1, 1):
        b.add("Tea", GLASS, [(back + 26, s * (w + 0.9), high * 0.60), (front - 18, s * (w + 0.9), high * 0.60), (front - 28, s * (w + 0.9), high - 26), (back + 26, s * (w + 0.9), high - 26)], [(0, s, 0)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)])
        b.box("Rubber", BLACK, (6, 16, 34), (front - 8, s * (w + 15), high * 0.62), edge=2, own=False)
        _egg(b, "Tea", "#fff3c4", (front + 6, s * w * 0.74, 62), (4, 14, 8))
        _egg(b, "Tea", "#f29a2e", (front - 12, s * w * 0.6, high + 5), (4, 6, 3))


def traffic_truck():
    """A lorry with a canvas load."""
    b = Build("SM_TrafficTruck")
    _cab(b, 390, 220, 236, 262)
    b.box("Rubber", BLACK, (640, 96, 20), (-60, 0, 62), edge=2, own=False, solid=True)
    b.box("Wood", "#7d5a3a", (580, 244, 12), (-92, 0, 84), edge=2, grain="x", solid=True)
    x = np.linspace(-380, 196, 25)
    t = np.linspace(0, 1, 25)
    outline = [(-122, 96), (-123, 200), (-122, 296), (-108, 322), (-60, 338), (0, 343), (60, 338), (108, 322), (122, 296), (123, 200), (122, 96)]
    b.sheet("Cloth", ACCENT, [[(xx, yy * (1 - 0.012 * np.cos(np.pi * 2 * k * 6) ** 2 * (zz > 96)), zz - 3.0 * np.cos(np.pi * 2 * k * 6) ** 2 * (zz > 310)) for yy, zz in outline] for xx, k in zip(x, t)], 1.5)
    for xx, way in ((-379, -1), (195, 1)):
        b.add("Cloth", ACCENT, [(xx, yy, zz) for yy, zz in outline], [(way, 0, 0)] * 11, np.array(outline) / 100, [(0, i, i + 1) for i in range(1, 10)])
    for s in (-1, 1):
        for xx in np.arange(-370, 200, 48):
            b.tube("Cloth", "#d8cba8", [(xx, s * 123.6, 118), (xx + 24, s * 123.6, 98)], 0.9, 5)
        for xx in (270, -170, -280):
            _wheel(b, xx, s * 98, 47, 34, "#a8abb0")
        b.box("Iron", "#8d9294", (120, 4, 34), (60, s * 116, 44), edge=1, own=False)
    _lights(b, None, -384, 96, 84, 9)
    b.hull([(xx, yy, zz) for xx in (-380, 196) for yy, zz in outline])
    return b


def traffic_tanker():
    """A lorry with a tank of milk."""
    b = Build("SM_TrafficTanker")
    _cab(b, 390, 226, 236, 250)
    b.box("Rubber", BLACK, (640, 96, 22), (-60, 0, 62), edge=2, own=False, solid=True)
    _loft(b, "Brass", "#d6dade", [(-392, 78, 122, 262), (-384, 100, 102, 284), (-366, 112, 92, 294), (180, 112, 92, 294), (198, 100, 102, 284), (206, 78, 122, 262)], power=2.3, solid=True)
    for x in (-250, -90, 70):
        _loft(b, "Enamel", ACCENT, [(x - 9, 113.4, 90.6, 295.4), (x + 9, 113.4, 90.6, 295.4)], power=2.3, cap=False, solid=True)
        b.lathe("Iron", "#9aa0a6", [(24, 0), (24, 7), (18, 10), (0, 11)], (x + 60, 0, 292), detail=16)
        b.drum([(24, 0), (24, 7), (16, 11)], (x + 60, 0, 292))
    for s in (-1, 1):
        for xx in (270, -170, -280):
            _wheel(b, xx, s * 98, 47, 34, "#a8abb0")
        b.box("Iron", "#8d9294", (120, 4, 34), (60, s * 104, 44), edge=1, own=False)
    _lights(b, None, -382, 40, 72, 9)
    return b


def traffic_bus():
    """A coach."""
    b = Build("SM_TrafficBus")
    _loft(b, "Enamel", DYED, [(-450, 108, 42, 282), (-442, 120, 34, 298), (-400, 124, 32, 304), (380, 124, 32, 304), (436, 122, 32, 299), (450, 115, 35, 284)], power=8, solid=True)
    b.add("Tea", GLASS, [(452, -104, 128), (452, 104, 128), (450, 104, 250), (450, -104, 250)], [(1, 0, 0.02)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)])
    for s in (-1, 1):
        for x in np.arange(-410, 400, 104):
            b.add("Tea", GLASS, [(x, s * 125.6, 150), (x + 96, s * 125.6, 150), (x + 96, s * 125.4, 262), (x, s * 125.4, 262)], [(0, s, 0)] * 4, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2, 3)])
        b.box("Enamel", ACCENT, (850, 1.4, 34), (-10, s * 124.6, 92), edge=0.4, own=False)
        _egg(b, "Rubber", BLACK, (452, s * 128, 226), (6, 10, 22))
        for x in (-260, 290):
            t = np.linspace(0, np.pi, 11)
            b.sheet("Rubber", BLACK, [[(x + r * np.cos(a), s * 124.6, 46 + r * np.sin(a)) for r in (0, 55)] for a in t], 1.5)
            _wheel(b, x, s * 112, 46, 30, "#a8abb0")
    for x in (-1, 1):
        b.box("Rubber", "#50535a", (12, 236, 20), (x * 447, 0, 34), edge=4, own=False)
    _lights(b, 449, -449, 88, 74, 12)
    return b


def _rider(b, x, z, jacket, helmet):
    """Someone who sits on a moped, simple but with both hands on the bars."""
    skin, dark = "#d9a27c", "#33405a"
    _egg(b, "Cloth", jacket, (x - 2, 0, z + 28), (13, 19, 29))
    _egg(b, "Cloth", dark, (x, 0, z + 3), (17, 18, 11))
    _egg(b, "Enamel", helmet, (x + 5, 0, z + 72), (15, 13.5, 15))
    _egg(b, "Tea", GLASS, (x + 11, 0, z + 70), (10, 11, 7))
    b.tube("Cloth", skin, [(x + 1, 0, z + 50), (x + 3, 0, z + 62)], 5, 8)
    for s in (-1, 1):
        b.tube("Cloth", jacket, [(x + 1, s * 17, z + 46), (x + 16, s * 25, z + 30), (x + 37, s * 26, z + 31)], [6, 5.4, 4.2], 8)
        _egg(b, "Cloth", skin, (x + 40, s * 26, z + 31.5), (5, 4, 4))
        b.tube("Cloth", dark, [(x + 1, s * 10, z + 2), (x + 32, s * 13, z - 2), (x + 27, s * 12, z - 38)], [8.5, 7.4, 5.4], 8)
        _egg(b, "Cloth", "#241f1c", (x + 32, s * 12, z - 42), (12, 5, 5))


def traffic_moped():
    b = Build("SM_TrafficMoped")
    for x in (-62, 62):
        _wheel(b, x, 0, 23, 9, CHROME, side=1)
    _loft(b, "Enamel", DYED, [(-88, 8, 46, 56), (-76, 14, 34, 66), (-50, 18, 28, 70), (-22, 17, 26, 68), (-10, 12, 24, 40)], power=2.8)
    b.box("Enamel", DYED, (50, 30, 6), (12, 0, 22), edge=2.5, own=False)
    b.sheet("Enamel", DYED, [[(34 + 13 * k + 6 * (1 - (y / 20) ** 2), y * (1 - 0.25 * k), 24 + 62 * k) for y in np.linspace(-20, 20, 9)] for k in np.linspace(0, 1, 6)], 3)
    _loft(b, "Enamel", DYED, [(38, 5, 36, 44), (52, 8, 40, 53), (66, 9, 42, 53), (82, 6, 36, 42)], power=2.4)
    b.box("Cloth", "#3a2a24", (62, 25, 8), (-46, 0, 69), edge=3.5, own=False)
    b.tube("Brass", CHROME, [(62, 0, 24), (44, 0, 88), (41, 0, 102)], 2.4, 8)
    b.tube("Brass", CHROME, [(34, -31, 106), (43, -12, 102), (43, 12, 102), (34, 31, 106)], 1.6, 8)
    _egg(b, "Tea", "#fff3c4", (51, 0, 92), (5, 7.5, 7.5)); _egg(b, "Tea", "#d8362c", (-88, 0, 58), (3, 6, 4))
    for s in (-1, 1):
        b.tube("Brass", CHROME, [(41, s * 20, 104), (39, s * 27, 122)], 0.7, 6)
        _egg(b, "Brass", CHROME, (39, s * 28, 125), (1.6, 6.5, 5))
    b.box("Enamel", ACCENT, (34, 38, 32), (-88, 0, 72), edge=3, own=False)          # the box on the back: someone's dinner
    b.tube("Iron", "#6c6f74", [(-30, 13, 26), (-92, 15, 30)], 3.4, 10)
    _rider(b, -34, 78, THIRD, ACCENT)
    b.solid((-92, -20, 5), (84, 20, 110))
    return b


PIECES = {"Car": car, "CarWheel": car_wheel, "CarHelm": car_helm, "Tram": tram, "Outboard": outboard,
          "TrafficCar": traffic_car, "TrafficHatch": traffic_hatch, "TrafficTaxi": traffic_taxi, "TrafficVan": traffic_van,
          "TrafficTruck": traffic_truck, "TrafficTanker": traffic_tanker, "TrafficBus": traffic_bus, "TrafficMoped": traffic_moped}
