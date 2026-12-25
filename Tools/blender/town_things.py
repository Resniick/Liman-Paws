"""Everything in the town that is not a house. Sizes are those of the first version of the game, so all of it fits where it was."""
import numpy as np

from liman_build import ACCENT, DYED, THIRD, WHITE, Build, dyed, paint
from liman_paint import unit
from town_houses import BARE, DARK, GOLD, STONE, TRIM, awning, geraniums, jar, laundry, ring, rug, text

GREY_WOOD = "#8f8577"


def wood(b, base=BARE, low=0.8, high=1.12):
    """A board of its own tone."""
    return paint(base, b.dice.uniform(low, high))


# ---- Ground

def block():
    b = Build("SM_Block")
    b.box("Ground", DYED, (100, 100, 100), (0, 0, -100), edge=0)
    b.solid((-50, -50, -100), (50, 50, 0))
    return b


def edge_stones():
    """The rim of the quay: long blocks worn round by ropes, 4 m of it, with the wall under them down into the water."""
    b = Build("SM_QuayEdge")
    y = -200
    while y < 199:
        wide = min(b.dice.uniform(62, 96), 200 - y)
        if 200 - y - wide < 40:
            wide = 200 - y
        # Painted white and coral in turn, as harbors do so that nobody drives into the water. Ropes and shoes have worn it.
        coat = paint(("#ff5238", "#fff6e6")[int((y + 200) // 100) % 2], b.dice.uniform(0.80, 1.05)) if b.dice.random() < 0.88 else paint("#c9bba0", b.dice.uniform(0.82, 1.08))
        b.box("Trim", coat, (72 + b.dice.uniform(-2, 2), wide - 1.2, 30), (-24, y + wide / 2, -28.5 + b.dice.uniform(-0.6, 0.3)), edge=2.6, own=True)
        y += wide
    b.add("Rubble", WHITE, [(-54, -200, -520), (-54, 200, -520), (-54, 200, -24), (-54, -200, -24)], [(-1, 0, 0)] * 4, np.array(((0, -520), (400, -520), (400, -24), (0, -24))) / 100, [(0, 1, 2, 3)])
    b.solid((-60, -200, -520), (12, 200, 1))
    return b


RAINBOW = ("#ff2d3f", "#ff5a1f", "#ff8c00", "#ffc400", "#ffe61f", "#a8e010", "#1fc85a", "#00c8b0", "#00b4f0", "#1f6cff", "#6a3cff", "#b82cf0", "#ff2fa8")


def stairs(steps=24, rise=12.5, run=35):
    """Painted in the colors of the rainbow, as a neighborhood in Istanbul once did with its stairs."""
    b = Build("SM_Stairs")
    for i in range(steps):
        y = -300
        while y < 299:                                            # each step is laid of three or four stones
            wide = min(b.dice.uniform(130, 210), 300 - y)
            if 300 - y - wide < 70:
                wide = 300 - y
            here = i * (len(RAINBOW) - 1) / (steps - 1)
            shade = paint(RAINBOW[int(here)]) * (1 - here % 1) + paint(RAINBOW[min(int(here) + 1, len(RAINBOW) - 1)]) * (here % 1)
            b.box("Trim", shade * (*(np.ones(3) * b.dice.uniform(0.86, 1.06) + b.dice.uniform(-0.04, 0.04, 3)), 1), (run + 9, wide - 0.8, rise + 3), (run * i + run / 2 + 2, y + wide / 2, i * rise - 3), edge=1.7, own=True, grain="y")
            y += wide
    long, high = steps * run, steps * rise
    for s in (-1, 1):
        b.plank("Rubble", WHITE, [(0, 0), (long, 0), (long, high + 32), (0, 32)], 40, (0, s * 320, 0))
        for i in range(8):
            a = long / 8 * (i + 0.5)
            b.box("Trim", paint("#c9bca3", b.dice.uniform(0.86, 1.05)), (long / 8 * np.hypot(1, rise / run) - 1, 50, 11), (a, s * 320, a * rise / run + 31), pitch=np.degrees(np.arctan2(rise, run)), edge=2.0, own=True)
        b.hull([(x, s * 320 + y, z) for y in (-25, 25) for x, z in ((0, 0), (long, 0), (long, high + 43), (0, 43))])
    for i in range(steps):
        b.solid((run * i, -300, i * rise - (12 if i else 0)), (long + 6, 300, (i + 1) * rise))
    return b


def parapet():
    b = Build("SM_Parapet")
    b.box("Rubble", WHITE, (34, 400, 54), (0, 0, 0), edge=2.0)
    y = -200
    while y < 199:
        wide = min(b.dice.uniform(74, 110), 200 - y)
        if 200 - y - wide < 50:
            wide = 200 - y
        b.box("Trim", paint(STONE, b.dice.uniform(0.86, 1.06)), (46, wide - 1, 12), (0, y + wide / 2, 52), edge=2.2, own=True)
        y += wide
    b.solid((-23, -200, 0), (23, 200, 64))
    return b


def pier():
    b = Build("SM_PierPiece")
    for i in range(16):
        b.box("Wood", wood(b, GREY_WOOD, 0.82, 1.15), (23.2, 402 + (i * 5) % 3 * 3 + b.dice.uniform(-1, 1), 8), (-187.5 + i * 25, b.dice.uniform(-2, 2), -8.2 + b.dice.uniform(-0.35, 0.1)), yaw=b.dice.uniform(-0.35, 0.35), edge=0.9, grain="y")
        for y in (-168, -162, 162, 168):
            b.lathe("Iron", "#5a4436", [(1.1, -0.2), (1.0, 0.35), (0, 0.5)], (-187.5 + i * 25 + b.dice.uniform(-6, 6), y, -0.2), detail=6)
    for s in (-1, 1):
        b.box("Wood", wood(b, "#6b5a48"), (400, 18, 24), (0, 165 * s, -33), edge=1.2)
        x = 0
        b.lathe("Wood", "#66584a", [(15.5, -520), (14.5, -200), (14, 30), (13, 35), (0, 37)], (x, 180 * s, 0), detail=16, solid=True)
        b.lathe("Wood", "#3b4a2e", [(16.2, -520), (15.4, -112), (14.9, -84), (14.3, -80)], (x, 180 * s, 0), detail=16)
        for z in (12, 15.4, 18.8):
            ring(b, "Cloth", "#c8b48a", (x, 180 * s, z), 15.0, 1.9, 16)
        b.lathe("Iron", DARK, [(13.7, 35), (12, 38), (0, 39)], (x, 180 * s, 0), detail=16)
    b.box("Wood", "#5f5142", (16, 330, 20), (0, 0, -50), edge=1)
    b.solid((-200, -203, -9), (200, 203, 0))
    return b


def rocks():
    """Limestone boulders at the foot of the quay."""
    b = Build("SM_Rocks")
    for i in range(9):
        r = b.dice.uniform(38, 92)
        x, y = b.dice.uniform(-90, 40), -260 + i * 65 + b.dice.uniform(-20, 20)
        boulder(b, (x, y, b.dice.uniform(-30, 5) - (90 - r) * 0.3), (r * b.dice.uniform(0.9, 1.3), r, r * b.dice.uniform(0.6, 0.85)), solid=True)
    return b


def boulder(b, at, size, slot="Rock", detail=22, color=WHITE, solid=False):
    v, u = np.meshgrid(np.linspace(0, np.pi, detail // 2 + 1), np.linspace(0, 2 * np.pi, detail + 1), indexing="ij")
    d = np.stack((np.sin(v) * np.cos(u), np.sin(v) * np.sin(u), np.cos(v)), -1)
    r = np.ones(u.shape)
    for _ in range(9):                                            # cut flat on many sides, as limestone breaks
        n = unit(b.dice.normal(size=3))
        r = np.minimum(r, b.dice.uniform(0.70, 0.93) / np.maximum(d @ n, 0.05))
    p = d * r[..., None] * np.asarray(size)
    n = np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0)); n[np.linalg.norm(n, axis=-1) < 1e-6] = (0, 0, 1)
    n = unit(n); n *= np.sign((n * d).sum(-1, keepdims=True)) + 1e-9
    rows, cols = u.shape
    i, k = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    faces = np.stack((i * cols + k, i * cols + k + 1, (i + 1) * cols + k + 1, (i + 1) * cols + k), -1).reshape(-1, 4)
    wide = max(size) * 3 / 100
    if solid:
        b.hull(np.concatenate((p[1:-1, :-1].reshape(-1, 3), p[[0, -1], 0])) + np.asarray(at))
    b.add(slot, color, p.reshape(-1, 3), unit(n).reshape(-1, 3), (np.stack((u / 6.28 * wide * 2, v / 3.14 * wide), -1) + b.dice.uniform(0, 4, 2)).reshape(-1, 2), faces, at)


# ---- The waterfront

def bollard():
    b = Build("SM_Bollard")
    b.lathe("Iron", "#3a3f41", [(19, 0), (19, 3), (15, 5), (12.5, 12), (12, 30), (15, 36), (20, 40), (20.5, 44), (17, 49), (9, 51.5), (0, 52)], detail=26, sharp=50, solid=True)
    for i, z in enumerate((8, 12.4, 16.8)):
        ring(b, "Cloth", "#b9a478", (0.4 * i, 0.3, z), 15.0 - 0.3 * i, 2.3, 22)
    t = np.linspace(0, 1, 16)
    b.tube("Cloth", "#b9a478", np.stack((-13 - 62 * t, 9 + 22 * np.sin(t * 5), 8 - 6 * np.minimum(t * 5, 1)), 1), 2.2, 8)
    return b


def bench():
    b = Build("SM_Bench")
    for i in range(4):
        b.box("Paint", (ACCENT if i % 2 else dyed(b.dice.uniform(0.9, 1.05))), (10.5, 190, 4), (-18 + i * 12.5, 0, 43), edge=0.9)
    for i in range(3):
        b.box("Paint", (ACCENT if i % 2 else dyed(b.dice.uniform(0.9, 1.05))), (3.4, 190, 11), (29 + i * 3.2, 0, 55 + i * 13.5), pitch=-13, edge=0.9)
    for s in (-1, 1):
        y = s * 78
        b.tube("Iron", DARK, [(-22, y, 2), (-20, y, 14), (-23, y, 30), (-22, y, 42), (6, y, 42), (26, y, 42), (31, y, 60), (38, y, 96)], 2.2, 8)
        b.tube("Iron", DARK, [(34, y, 2), (28, y, 16), (24, y, 30), (24, y, 42)], 2.2, 8)
        t = np.linspace(0, 5.5, 18)
        b.tube("Iron", DARK, np.stack((2 + (11 - 1.6 * t) * np.cos(t), 0 * t + y, 26 + (11 - 1.6 * t) * np.sin(t)), 1), 1.1, 6)
        b.tube("Iron", DARK, [(-20, y, 43), (-24, y, 58), (-18, y, 65), (6, y, 65), (30, y, 62)], 1.8, 8)
        for x in (-22, 34):
            b.lathe("Iron", DARK, [(5, 0), (5, 1.4), (2.4, 3), (0, 3)], (x, y, 0), detail=10)
    for s in (-1, 1):                                             # A cat can walk below it.
        y = s * 78
        b.bar((-21.5, y, 0), (-22, y, 43), 3); b.bar((34, y, 0), (24, y, 43), 3)
        b.bar((-22, y, 65), (30, y, 63), 2); b.bar((-20, y, 43), (-23, y, 65), 2)
    b.solid((-23.5, -95, 43), (25, 95, 47))
    b.hull([(x + dx, y, z) for x, z in ((28.5, 54.5), (37.5, 93.5)) for dx in (-1.8, 1.8) for y in (-95, 95)])
    return b


def lamp():
    b = Build("SM_Lamp")
    b.lathe("Iron", DARK, [(17, 0), (17, 7), (13, 9), (12, 24), (13, 27), (8, 32), (6.5, 48), (7.5, 51), (5.2, 55), (4.6, 190), (6.4, 193), (6.4, 198), (4.2, 202), (3.4, 312), (5.5, 316), (8, 324), (3, 328), (0, 328)], detail=18, sharp=30)
    for s in (-1, 1):
        b.tube("Iron", DARK, [(0, 0, 300), (0, s * 14, 302), (0, s * 17, 308), (0, s * 13, 311)], 1.0, 6)
    b.lathe("Glow", "#ffe2a6", [(0, 0), (9.5, 0), (15.5, 38), (0, 38)], (0, 0, 330), detail=6, sharp=10)
    for i in range(6):
        a = i * np.pi / 3
        c, s = np.cos(a), np.sin(a)
        b.tube("Iron", DARK, [(9.8 * c, 9.8 * s, 330), (16 * c, 16 * s, 368)], 0.9, 6)
    b.lathe("Iron", DARK, [(0, 328), (11, 328), (11, 331), (0, 331)], detail=6, sharp=10)
    b.lathe("Iron", DARK, [(18, 367), (19.5, 368), (18.5, 371), (8, 383), (5, 386), (5, 389), (2, 392), (2.6, 396), (0, 401)], detail=6, sharp=10)
    b.drum([(17.4, 0), (17.4, 7.5)]); b.drum([(13.4, 7), (13, 27)]); b.drum([(12, 27), (7, 34)]); b.drum([(7.4, 33), (7, 55)]); b.drum([(5.4, 55), (4.4, 330)]); b.drum([(11, 328), (18.6, 370), (5, 386)])
    return b


def crate():
    b = Build("SM_Crate")
    for x in (-1, 1):
        for y in (-1, 1):
            b.box("Wood", wood(b), (5, 5, 54), (x * 24, y * 24, 2))
    for i in range(4):
        for s in (-1, 1):
            b.box("Wood", wood(b), (59 + b.dice.uniform(-0.8, 0.8), 2.4, 12.8), (0, 28.3 * s, 1 + i * 14.8), roll=b.dice.uniform(-0.8, 0.8), edge=0.5)
            b.box("Wood", wood(b), (2.4, 54, 12.8), (28.3 * s, 0, 1 + i * 14.8), edge=0.5)
        b.box("Wood", wood(b), (13.6, 60, 2.6), (-22.5 + i * 15, 0, 57.3), edge=0.5)
        b.box("Wood", wood(b), (13.6, 56, 2.4), (-22.5 + i * 15, 0, 2), edge=0.4)
    for s in (-1, 1):
        for y in (-22, 22):
            for i in range(4):
                b.lathe("Iron", "#6a5142", [(0.9, 0), (0.7, 0.4), (0, 0.5)], (s * 29.5, y, 7.4 + i * 14.8), pitch=-90 * s, detail=6)
                b.lathe("Iron", "#6a5142", [(0.9, 0), (0.7, 0.4), (0, 0.5)], (y, s * 29.5, 7.4 + i * 14.8), roll=90 * s, detail=6)
    b.solid((-30, -30, 0), (30, 30, 60))
    return b


def fish_crate(name="SM_FishCrate"):
    """A flat open box from the boats, with a net in it."""
    b = Build(name)
    for s in (-1, 1):
        for i in range(2):
            b.box("Paint", paint("#3f7f8f", b.dice.uniform(0.85, 1.1)), (70, 2, 10), (0, 22 * s, 1 + i * 11), edge=0.4)
            b.box("Paint", paint("#3f7f8f", b.dice.uniform(0.85, 1.1)), (2, 42, 10), (34 * s, 0, 1 + i * 11), edge=0.4)
    b.box("Wood", BARE, (68, 42, 2), (0, 0, 0))
    heap(b, (0, 0, 2), (32, 20, 26))
    b.solid((-35, -23, 0), (35, 23, 2))
    for s in (-1, 1):
        b.solid((-35, 22 * s - 1.2, 0), (35, 22 * s + 1.2, 22)); b.solid((34 * s - 1.2, -23, 0), (34 * s + 1.2, 23, 22))
    return b


def heap(b, at, size, floats=5):
    """A pile of fishing net with its cork floats."""
    v, u = np.meshgrid(np.linspace(0, np.pi / 2, 9), np.linspace(0, 2 * np.pi, 25), indexing="ij")
    a = b.dice.uniform(0, 6, 4)
    r = 1 + 0.10 * np.sin(5 * u + a[0]) * np.sin(v) + 0.07 * np.sin(9 * u + a[1] + 3 * v)
    for k in (1.0, 0.86):
        p = np.stack((np.sin(v) * np.cos(u) * r * size[0] * k, np.sin(v) * np.sin(u) * r * size[1] * k, np.cos(v) ** 0.8 * size[2] * k * (1 + 0.12 * np.sin(4 * u + a[2]) * np.sin(v))), -1) + at
        b.sheet("Net", WHITE if k == 1 else (0.45, 0.45, 0.45, 1), p, 0)
        for i in range(0, 24, 2) if k == 1 else ():               # solid lump by lump
            b.hull(np.concatenate((p[:, i:i + 3].reshape(-1, 3), [at, np.asarray(at) + (0, 0, size[2])])))
    b.lathe("Net", (0.25, 0.25, 0.25, 1), [(size[0] * 0.8, 0), (size[0] * 0.62, size[2] * 0.5), (0, size[2] * 0.8)], at, detail=14, squash=(1, size[1] / size[0]))
    for i in range(floats):
        t = b.dice.uniform(0, 6.28); w = b.dice.uniform(0.5, 1.2)
        b.lathe("Enamel", ("#d98a2b", "#c9483a", "#e6ddc8")[i % 3], [(0, -4), (2.6, -3.4), (3.4, 0), (2.6, 3.4), (0, 4)], np.asarray(at) + (np.sin(w) * np.cos(t) * size[0], np.sin(w) * np.sin(t) * size[1], np.cos(w) ** 0.8 * size[2] + 1), yaw=b.dice.uniform(0, 180), pitch=80, detail=10)


def net_pile():
    b = Build("SM_NetPile")
    heap(b, (0, 0, 0), (62, 48, 34), 12)
    t = np.linspace(0, 1, 40)
    b.tube("Cloth", "#c8b48a", np.stack((58 + 26 * np.cos(t * 25) * (1 - 0.3 * t), 40 + 26 * np.sin(t * 25) * (1 - 0.3 * t), 1.6 + 6 * t), 1), 1.5, 7)
    b.hoop(16, 27, 6, (58, 40, 0))
    return b


def barrel():
    b = Build("SM_Barrel")
    t = np.linspace(0, 1, 9)
    r = 24 + 6.4 * np.sin(t * np.pi)
    for i in range(16):                                           # staves
        a = np.linspace(i, i + 1, 4) * np.pi / 8
        a = a[0] + 0.012 + (a - a[0]) * 0.94
        b.sheet("Wood", wood(b, "#7d5c3e"), np.stack(np.broadcast_arrays(np.cos(a)[None] * r[:, None], np.sin(a)[None] * r[:, None], (t * 84)[:, None]), -1), 1.6)
    b.lathe("Wood", wood(b), [(24.0, 80), (0, 80)], detail=20)
    for z in (7, 20, 60, 73):
        w = 25.3 + 6.4 * np.sin((z + 2.5) / 84 * np.pi)
        b.lathe("Iron", "#4a4340", [(w, z), (w + 0.9, z + 0.4), (w + 0.9, z + 4.6), (w, z + 5)], detail=24, sharp=20)
    ring_ = np.linspace(0, 2 * np.pi, 11)[:-1]
    b.hull([(w * np.cos(a), w * np.sin(a), z) for a in ring_ for w, z in ((24, 0), (30.5, 42), (24.5, 82))])
    return b


def boat_stand():
    """Trestles under a boat hauled out of the water, 24 cm high in the middle, with what is needed to paint it. SM_Boat stands on them."""
    b = Build("SM_BoatStand")
    for x in (-150, 130):
        b.box("Wood", wood(b, GREY_WOOD), (22, 250, 24), (x, 0, 0), edge=1.2, grain="y")
        for s in (-1, 1):
            b.box("Wood", wood(b, GREY_WOOD), (11, 11, 84), (x, s * 114, 24), edge=0.8, grain="z")
            b.solid((x - 5.5, s * 114 - 5.5, 24), (x + 5.5, s * 114 + 5.5, 108))
            b.tube("Wood", BARE, [(x, s * 121, 88), (x, s * 160, 1)], 4, 8).bar((x, s * 121, 88), (x, s * 160, 1), 4)
            b.box("Wood", wood(b), (18, 26, 10), (x, s * 52, 24), edge=0.8, grain="y", solid=True)
        b.hull([(x + dx, dy, z) for dx in (-11, 11) for dy in (-125, 125) for z in (0, 24)])
    for x, y, color, high in ((-40, 176, "#8c3226", 21), (-8, 192, "#f1ece0", 17), (30, 170, "#2f6d8c", 21)):
        b.lathe("Iron", "#8d9294", [(0, 0), (9.5, 0), (10, 1), (10, high), (10.6, high + 0.6), (9.4, high + 0.6), (9.2, high - 3)], (x, y, 0), detail=20)
        b.lathe("Enamel", color, [(9.3, high - 4), (0, high - 4)], (x, y, 0), detail=20)
        b.drum([(10.4, 0), (10.4, high - 2)], (x, y, 0))
        b.lathe("Enamel", color, [(10.15, high * 0.45), (10.15, high * 0.8)], (x, y, 0), detail=20)     # the label
    b.box("Wood", BARE, (3, 24, 1.6), (-8, 189, 17.8), yaw=24, edge=0.4)                                  # a brush across the can
    b.box("Cloth", "#d9c9a0", (3.4, 7, 2.4), (-14.2, 203, 17.4), yaw=24, edge=0.5)
    b.sheet("Cloth", "#cbbf9f", [[(x, y, 1.2 + 1.1 * np.sin(x * 0.13 + y * 0.09) ** 2) for y in np.linspace(140, 226, 12)] for x in np.linspace(-74, 66, 16)], 0.4)
    for x, y, yaw in ((210, -150, 12), (222, -132, 5)):
        b.box("Wood", wood(b), (160, 18, 3), (x, y, 0), yaw=yaw, edge=0.5)
    return b


def boat():
    """A fishing boat with a small cabin, 6.4 m long, as they lie in every harbor here. The waterline is at 38."""
    b = Build("SM_Boat")
    t = np.linspace(-1, 1, 33)                                    # stern to bow
    beam = 108 * (1 - np.abs(t) ** 2.7 * np.where(t > 0, 1.0, 0.62)) ** 0.62
    sheer = 66 + 46 * np.clip(t, 0, 1) ** 2.1 + 16 * np.clip(-t, 0, 1) ** 2
    keel = 2 + 34 * np.clip(t, 0, 1) ** 5 + 14 * np.clip(-t, 0, 1) ** 6
    x = 318 * t + 24 * np.clip(t, 0, 1) ** 6
    s = np.linspace(0, 1, 13)
    out = np.sin(s * np.pi / 2) ** 0.72
    up = s ** 1.7
    for side in (-1, 1):
        p = np.stack((np.repeat(x[:, None], 13, 1), side * beam[:, None] * out[None], keel[:, None] + (sheer - keel)[:, None] * up[None]), -1)
        color = np.ones((33, 13, 4))
        low = p[..., 2] < 40
        color[...] = paint("#fdf6e4"); color[low] = paint("#ff3b2a"); color[:, -5:-3] = ACCENT; color[:, -3:] = DYED
        b.sheet("Paint", color, p, 0)
        inner = p.copy(); inner[..., 1] *= 0.955; inner[..., 2] += 1
        n = len(b.parts); b.sheet("Paint", "#cfd9d2", inner, 0)
        slot, q, m, uv, c, f = b.parts[n]
        for k in (n - 1, n):                                      # the skin outside looks out, the one inside looks in
            slot, q, m, uv, c, f = b.parts[k]
            want = 1 if k == n - 1 else -1
            good = np.sign((m[:, 1] * side).sum()) == want
            m = m if good else -m
            f = f.copy()
            o = np.cross(q[f[:, 1]] - q[f[:, 0]], q[f[:, 2]] - q[f[:, 0]])
            wrong = (o * m[f].sum(1)).sum(1) < 0
            f[wrong] = f[wrong][:, ::-1]
            b.parts[k] = (slot, q, m, uv, c, f)
        rail = np.stack((x, side * beam * 0.985, sheer + 1), 1)
        b.tube("Wood", BARE, rail, 4.2, 8)
        b.tube("Paint", DYED, rail - np.stack((0 * x, -side * (beam * 0 + 1.6), 0 * x + 16), 1), 2.4, 6)
        for i in (8, 14, 20):                                     # old tires as fenders
            ring_at = rail[i] + (0, side * 7, -26)
            a = np.linspace(0, 2 * np.pi, 15)
            b.tube("Iron", "#26282a", np.stack((ring_at[0] + 15 * np.cos(a), 0 * a + ring_at[1], ring_at[2] + 15 * np.sin(a)), 1), 5, 8, close=False)
            b.tube("Cloth", "#c8b48a", [rail[i] + (0, 0, 2), ring_at + (0, 0, 15)], 1.1, 6)
            b.hull([ring_at + (19.5 * np.cos(q), w, 19.5 * np.sin(q)) for q in np.arange(12) * np.pi / 6 for w in (-4.5, 4.5)])
    deck = 44
    inside = np.stack((x[2:-2], beam[2:-2] * 0.86), 1)
    for y in np.arange(-88, 89, 16):
        ok = inside[:, 1] > abs(y) + 4
        if ok.sum() > 1:
            a, c = inside[ok][0, 0], inside[ok][-1, 0]
            b.box("Wood", wood(b, GREY_WOOD), (c - a, 15.2, 3), ((a + c) / 2, y, deck - 3), edge=0.5)
    # Below the boards, up to the sides, so that no gap is left at either end.
    height = np.clip((deck - keel) / (sheer - keel), 0, 1) ** (1 / 1.7)
    wide = beam * 0.955 * np.sin(height * np.pi / 2) ** 0.72
    b.add("Wood", paint(GREY_WOOD, 0.7), [(x[i], s_ * wide[i], deck - 0.7) for i in range(33) for s_ in (-1, 1)], [(0, 0, 1)] * 66, [(x[i] / 100, s_ * wide[i] / 100) for i in range(33) for s_ in (-1, 1)], [(2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1) for i in range(32)])
    level = np.unique(np.concatenate((keel[0] + (sheer[0] - keel[0]) * up, (40, sheer[0] - 9))))
    half = beam[0] * np.interp(level, keel[0] + (sheer[0] - keel[0]) * up, out)
    for off, way in ((0, -1), (2.5, 1)):                          # The stern is cut off straight, and painted like the sides.
        for (z0, z1), (y0, y1) in zip(zip(level, level[1:]), zip(half, half[1:])):
            color = paint("#cfd9d2") if way > 0 else paint("#ff3b2a") if z1 <= 40 else DYED if z0 >= sheer[0] - 9 else paint("#f1ece0")
            q = [(-y0, z0), (y0, z0), (y1, z1), (-y1, z1)]
            b.add("Paint", color, [(x[0] + off, y, z) for y, z in q], [(way, 0, 0)] * 4, [(y / 100, z / 100) for y, z in q], [(0, 1, 2, 3)])
    b.tube("Wood", BARE, [(x[0], -beam[0] * 0.985, sheer[0] + 1), (x[0], beam[0] * 0.985, sheer[0] + 1)], 4.2, 8)
    b.solid((x[0] - 4, -beam[0], deck - 5), (x[0] + 4, beam[0], sheer[0] + 5))
    b.box("Paint", "#f1ece0", (60, 150, 4), (232, 0, 78), edge=1, taper=(1, 1), solid=True)
    for i, px in enumerate((60, 150)):
        w = np.interp(px, x, beam) * 1.86
        b.box("Wood", wood(b), (24, w, 4), (px, 0, 60), edge=0.8, solid=True)
    # Cabin
    cx = -120
    b.box("Paint", "#f1ece0", (118, 116, 58), (cx, 0, deck), edge=1.5, grain="x")
    for px in (-56, 0, 56):
        for s_ in (-1, 1):
            b.box("Paint", "#f1ece0", (6, 5, 52), (cx + px, s_ * 55, deck + 57), edge=0.6)
    for s_ in (-1, 1):
        b.box("Paint", "#f1ece0", (6, 5, 52), (cx + 56, s_ * 16, deck + 57), edge=0.6).box("Paint", "#f1ece0", (6, 5, 52), (cx - 56, s_ * 16, deck + 57), edge=0.6)
        b.add("Glass", WHITE, [(cx - 55, s_ * 54, deck + 58), (cx + 55, s_ * 54, deck + 58), (cx + 55, s_ * 54, deck + 108), (cx - 55, s_ * 54, deck + 108)], [(0, s_, 0)] * 4, [(0.8, 0), (1, 0), (1, 1), (0.8, 1)], [(0, 1, 2, 3)])
        b.add("Glass", WHITE, [(cx + s_ * 55, -54, deck + 58), (cx + s_ * 55, 54, deck + 58), (cx + s_ * 55, 54, deck + 108), (cx + s_ * 55, -54, deck + 108)], [(s_, 0, 0)] * 4, [(0.8, 0), (1, 0), (1, 1), (0.8, 1)], [(0, 1, 2, 3)])
    b.box("Paint", ACCENT, (146, 138, 7), (cx + 4, 0, deck + 108), edge=2.5, grain="x")
    b.box("Paint", "#f1ece0", (150, 142, 3), (cx + 4, 0, deck + 106), edge=1.0, grain="x")
    b.tube("Wood", BARE, [(cx + 40, 0, deck + 112), (cx + 40, 0, deck + 262)], 3.4, 8).bar((cx + 40, 0, deck + 112), (cx + 40, 0, deck + 262), 3.4)
    b.tube("Iron", "#8d9294", [(cx + 40, -34, deck + 214), (cx + 40, 34, deck + 214)], 1.2, 6)
    for a, c in (((318, 0, 112), (cx + 40, 0, deck + 256)), ((-300, 0, 84), (cx + 40, 0, deck + 256))):
        b.rope("Iron", "#6d7274", a, c, 5, 0.6)
    for i in range(6):                                            # small flags
        q = np.array((318, 0, 112)) * (1 - i / 6 - 0.1) + np.array((cx + 40, 0, deck + 256)) * (i / 6 + 0.1)
        b.sheet("Cloth", ("#ff2f45", "#ffc81a", "#00bfe6")[i % 3], [[q + (-9, 0, -4), q + (9, 0, 5)], [q + (-1, 2, -21), q + (1, 2, -21)]], 0.4)
    a = np.linspace(0, 2 * np.pi, 21)
    b.tube("Enamel", "#e2622f", np.stack((cx + 24 * np.cos(a), 0 * a - 60.5, deck + 30 + 24 * np.sin(a)), 1), 5.5, 10, close=False)
    b.hull([(cx + 29 * np.cos(q), w, deck + 30 + 29 * np.sin(q)) for q in np.arange(12) * np.pi / 6 for w in (-65, -57)])
    heap(b, (205, 0, deck), (62, 44, 34), 9)
    b.box("Paint", "#3f7f8f", (62, 44, 20), (105, -36, deck), edge=0.8, solid=True)
    coil(b, (20, 38, deck), 20)
    b.tube("Wood", BARE, [(-40, 78, 72), (240, 40, 98)], 2.6, 8).bar((-40, 78, 72), (240, 40, 98), 2.6)
    b.tube("Wood", BARE, [(-316, 0, 40), (-316, 0, 96)], 4, 8).bar((-316, 0, 40), (-316, 0, 96), 4)
    b.hull([(x[i], s_ * w, z) for i in range(0, 33, 2) for s_ in (-1, 1) for w, z in ((0.35 * beam[i], keel[i] + 2), (wide[i], deck - 6), (wide[i], deck))])
    side = np.stack((x, beam * 0.985), 1)
    aside = unit(np.stack((-np.gradient(side[:, 1]), np.gradient(side[:, 0])), 1))
    for i in range(32):                                           # the sides, with a rail on top that is wide enough for paws
        for s_ in (-1, 1):
            top = [(*(side[k] + aside[k] * w), sheer[k] + 5) for k in (i, i + 1) for w in (-4, 4)]
            low = [(*((x[k], wide[k]) + aside[k] * w), deck - 5) for k in (i, i + 1) for w in (-1, 4)]
            b.hull([(px, s_ * max(y, 0), z) for px, y, z in top + low])
    b.solid((cx - 60, -58, deck), (cx + 60, 58, deck + 108)); b.solid((cx - 68, -69, deck + 106), (cx + 77, 69, deck + 115))
    return b


def coil(b, at, radius, color="#c8b48a", thick=2.2):
    t = np.linspace(0, 1, 170)
    a, layer = t * 2 * np.pi * 9, np.floor(t * 3)
    r = radius - (t * 9 % 3) * thick * 1.9
    b.hoop(radius - thick * 5.7, radius + thick, thick * 5.2, at)
    b.tube("Cloth", color, np.stack((at[0] + r * np.cos(a), at[1] + r * np.sin(a), at[2] + thick + layer * thick * 1.7), 1), thick, 7)


def rope_coil():
    b = Build("SM_RopeCoil")
    coil(b, (0, 0, 0), 27)
    return b


# ---- The bazaar

def fruit(b, kind, at, r):
    dice = b.dice
    if kind == "orange":
        c = paint("#ff7a08", dice.uniform(0.85, 1.15)); b.lathe("Fruit", c, [(0, -r), (r * 0.7, -r * 0.72), (r, 0), (r * 0.72, r * 0.70), (r * 0.12, r * 0.95), (0, r * 0.90)], at, yaw=dice.uniform(0, 360), pitch=dice.uniform(-60, 60), detail=10, sharp=80)
    elif kind == "lemon":
        c = paint("#ffde14", dice.uniform(0.85, 1.1)); b.lathe("Fruit", c, [(0, -r * 1.35), (r * 0.3, -r * 1.1), (r * 0.8, -r * 0.55), (r * 0.9, 0), (r * 0.8, r * 0.55), (r * 0.3, r * 1.1), (0, r * 1.35)], at, yaw=dice.uniform(0, 360), pitch=dice.uniform(60, 110), detail=10, sharp=80)
    elif kind == "tomato":
        c = paint("#ff2410", dice.uniform(0.8, 1.15)); b.lathe("Fruit", c, [(0, -r * 0.8), (r * 0.8, -r * 0.6), (r, 0), (r * 0.7, r * 0.66), (r * 0.2, r * 0.72), (0, r * 0.62)], at, pitch=dice.uniform(-35, 35), roll=dice.uniform(-35, 35), detail=10, sharp=80)
        b.lathe("Fruit", "#4a6b2a", [(r * 0.45, r * 0.74), (0, r * 0.76)], at, detail=5)
    elif kind == "melon":
        c = paint("#4cb01c", dice.uniform(0.8, 1.1)); b.lathe("Fruit", c, [(0, -r), (r * 0.7, -r * 0.72), (r, 0), (r * 0.72, r * 0.70), (0, r)], at, yaw=dice.uniform(0, 360), pitch=dice.uniform(-80, 80), detail=14, sharp=80)
    else:                                                         # aubergine
        c = paint("#5c1478", dice.uniform(0.8, 1.5)); yaw = dice.uniform(-20, 20)
        b.lathe("Fruit", c, [(0, -r * 2.2), (r * 0.8, -r * 1.7), (r, -r * 0.7), (r * 0.7, r * 0.8), (r * 0.4, r * 1.7), (0, r * 1.8)], at, yaw=yaw, pitch=84, detail=10, sharp=80)
        b.lathe("Fruit", "#4a6b2a", [(r * 0.5, r * 1.5), (r * 0.2, r * 2.0), (r * 0.15, r * 2.6), (0, r * 2.6)], at, yaw=yaw, pitch=84, detail=8)


def stall():
    """2.6 m wide. The seller stands on the +X side."""
    b = Build("SM_Stall")
    for i in range(7):
        b.box("Wood", wood(b), (13.8, 250, 4), (-42 + i * 14, 0, 80), edge=0.6)
    for x in (-44, 44):
        for y in (-118, 118):
            b.box("Wood", wood(b, "#6f5238"), (8, 8, 232 if x > 0 else 206), (x, y, 0), edge=0.9)
        b.box("Wood", wood(b), (6, 236, 8), (x, 0, 72))
    for y in (-118, 118):
        b.box("Wood", wood(b), (90, 5, 8), (0, y, 72)).box("Wood", wood(b), (90, 5, 7), (0, y, 20))
    b.box("Wood", wood(b), (96, 240, 3), (0, 0, 26))
    for i in range(6):                                            # boards in front, painted
        b.box("Paint", dyed(b.dice.uniform(0.75, 0.95)), (2.4, 232, 9.4), (-47, 0, 14 + i * 9.8), edge=0.5)
    kinds = (("orange", 5.2, 7), ("tomato", 4.6, 8), ("lemon", 4.2, 8), ("melon", 9.5, 4), ("aubergine", 4.2, 6))
    for i, (kind, r, across) in enumerate(kinds):
        y = -98 + i * 49
        slope = 14
        tray = Build("tray" + kind)
        tray.box("Wood", wood(b), (76, 45, 2), (0, 0, 0), edge=0.3)
        for s in (-1, 1):
            tray.box("Wood", wood(b), (76, 1.6, 13), (0, 22 * s, 0), edge=0.4).box("Wood", wood(b), (1.6, 45, 13), (37.5 * s, 0, 0), edge=0.4)
        step = 2 * r * (1.0 if kind != "aubergine" else 1.0)
        long = r * 4.3 if kind == "aubergine" else step
        lies = [[], []]
        for layer in range(2):
            for px in np.arange(-35 + long / 2 + layer * long / 2, 36 - long / 2, long):
                for py in np.arange(-20 + r + layer * r, 21 - r, step):
                    lies[layer].append(np.array((px + b.dice.uniform(-0.5, 0.5), py + b.dice.uniform(-0.5, 0.5), 3 + r * (0.8 if kind == "tomato" else 0.95) + layer * r * 1.45)))
                    fruit(tray, kind, tuple(lies[layer][-1]), r)
        sign = Build("price")
        sign.box("Paint", "#23302b", (0.8, 15, 10), (0, 0, 12), edge=0.3).box("Wood", BARE, (0.8, 1, 13), (0.4, 0, 0), edge=0.1)
        tray.put(sign, (-30, 6, 10), pitch=12)
        tray.solid((-38, -22.5, 0), (38, 22.5, 3))
        for s in (-1, 1):
            tray.solid((-38, 22 * s - 1, 0), (38, 22 * s + 1, 13)); tray.solid((37.5 * s - 1, -22.5, 0), (37.5 * s + 1, 22.5, 13))
        ball = np.array([(np.sin(v) * np.cos(u), np.sin(v) * np.sin(u), np.cos(v)) for v in (0.05, 0.8, 1.6) for u in np.arange(6) * np.pi / 3]) * r
        for layer in lies if r < 6 else [[q] for layer in lies for q in layer]:  # Small fruit lies close enough to walk on. Melons do not.
            if layer:
                tray.hull([q + p for q in layer for p in (ball if len(layer) == 1 else ball[::2])])
        b.put(tray, (-8, y, 93), pitch=slope)
    for i in range(3):                                            # more below
        b.box("Wood", wood(b), (50, 60, 26), (6, -76 + i * 74, 29), edge=0.6, solid=True)
    for y in (-60, 60):
        b.tube("Iron", DARK, [(20, y, 224), (20, y, 196)], 0.4, 5)
        b.lathe("Glow", "#ffdf9e", [(0, -6), (3.4, -4), (4.4, 0), (2, 5), (1.6, 8)], (20, y, 188), detail=12)
        b.lathe("Iron", DARK, [(11, 4), (3, 10), (2, 13), (0, 13)], (20, y, 186), detail=16).drum([(11, 4), (3, 10)], (20, y, 186))
    # Hanging bunches: garlic, peppers, dried aubergines
    for i in range(7):
        y, c = -96 + i * 32, ("#ff2412", "#fff0d8", "#7a1f8a")[i % 3]
        b.tube("Cloth", "#cdb68c", [(44, y, 226), (44, y, 160)], 0.4, 4)
        for k in range(8):
            a = k * 2.4
            b.lathe("Fruit", paint(c, b.dice.uniform(0.8, 1.2)), [(0, -6.5), (1.5, -4), (2.6, 0), (1.6, 2.5), (0, 3)], (44 + 2.4 * np.cos(a), y + 2.4 * np.sin(a), 164 + k * 5), roll=20 * np.sin(a), pitch=20 * np.cos(a), detail=8, sharp=80)
    cover = Build("cover")
    awning(cover, 0, 0, 262, 156, rods=False)
    b.put(cover, (66, 0, 238), yaw=180)
    for x, z in ((44, 232), (-44, 206)):
        b.box("Wood", wood(b), (6, 250, 6), (x, 0, z - 10))
    # The shelf below is open towards the seller: a good place to hide.
    b.solid((-49, -125, 72), (49, 125, 84)); b.solid((-48, -120, 20), (48, 120, 29)); b.solid((-49, -118, 14), (-45.5, 118, 73))
    for x in (-44, 44):
        for y in (-118, 118):
            b.solid((x - 4, y - 4, 0), (x + 4, y + 4, 232 if x > 0 else 206))
    return b


def sacks():
    """Sacks of spice and nuts, open at the top."""
    b = Build("SM_Sacks")
    for i, (x, y, r, high, c) in enumerate(((0, 0, 21, 44, "#b5391f"), (6, 46, 19, 40, "#d9a12c"), (-4, -44, 20, 42, "#8a6a3a"), (38, 22, 18, 36, "#5e6b34"), (40, -22, 19, 40, "#c9b08a"))):
        a = np.linspace(0, 2 * np.pi, 23)
        t = np.linspace(0, 1, 10)
        prof = r * (0.86 + 0.18 * np.sin(t * 2.7)) * (1 - 0.1 * t)
        wob = 1 + 0.05 * np.sin(a[None] * 5 + i + t[:, None] * 4)
        p = np.stack((x + prof[:, None] * np.cos(a)[None] * wob, y + prof[:, None] * np.sin(a)[None] * wob, np.repeat((t * high)[:, None], 23, 1)), -1)
        b.sheet("Cloth", paint("#c4a878", b.dice.uniform(0.85, 1.1)), p, 1.2)
        at = p[-1].mean(0)
        t2 = np.linspace(0, 2 * np.pi, 19)
        b.tube("Cloth", "#c4a878", np.stack((x + r * 0.93 * np.cos(t2), y + r * 0.93 * np.sin(t2), 0 * t2 + high + 0.5), 1), 2.6, 8, close=False)
        b.lathe("Sand", c, [(r * 0.92, high - 3), (r * 0.6, high + 2), (r * 0.25, high + 6), (0, high + 7)], (x, y, 0), detail=16)
        b.hull([(x + r * np.cos(k), y + r * np.sin(k), z) for k in np.linspace(0, 6, 8) for z in (0, high + 3)])
    return b


def hanging_rug():
    """Hangs on a wall facing -X, on a rod. Four patterns: SM_Rug, SM_Rug2 and so on."""
    made = []
    for which in range(4):
        b, inner = Build("SM_Rug" + (str(which + 1) if which else "")), Build("rug")
        inner.tube("Wood", "#5f4128", [(4, -76, 213), (4, 76, 213)], 2, 8)
        rug(inner, (2.4, 0, 0), which)
        b.put(inner, yaw=180)
        made.append(b)
    return made


def garland():
    """Pennants across a street, 8 m."""
    b = Build("SM_Garland")
    y = lambda t: np.stack((0 * t, -400 + 800 * t, -70 * 4 * t * (1 - t)), -1)
    b.tube("Cloth", "#d8ccb0", y(np.linspace(0, 1, 40)), 0.7, 5, close=False)
    for i in range(24):
        t = (i + 0.5) / 24
        q, c = y(np.array(t)), ("#ff2f45", "#ffc81a", "#00bfe6", "#ff4fb0", "#35d84a", "#ff7a14", "#8a45ff")[i % 7]
        tilt = b.dice.uniform(-7, 7)
        v, u = np.meshgrid(np.linspace(0, 1, 5), np.linspace(-1, 1, 5), indexing="ij")
        wide = 13 * (1 - v)
        b.sheet("Cloth", c, np.stack((q[0] + tilt * v + 1.6 * np.sin(u * 2.5 + i) * v, q[1] + u * wide, q[2] + 280 * (t - 0.5) * 2 * u * wide / 800 - v * 32), -1), 0.4)
    return b


def umbrella():
    """Hangs over the bazaar and keeps off the sun, which shines through it. Open, 120 cm wide. Its top is at 0."""
    b = Build("SM_Umbrella")
    ribs = 8
    fall = lambda t: -34 * t ** 1.9 - 2 * t
    for i in range(ribs):
        a0, a1 = i * 2 * np.pi / ribs, (i + 1) * 2 * np.pi / ribs
        t, u = np.meshgrid(np.linspace(0.02, 1, 7), np.linspace(0, 1, 5), indexing="ij")
        a, pull = a0 + (a1 - a0) * u, 1 - 0.10 * np.sin(u * np.pi) * t
        r = 60 * t * pull
        b.sheet("Cloth", dyed(b.dice.uniform(0.9, 1.05)) if i % 2 else ACCENT, np.stack((r * np.cos(a), r * np.sin(a), fall(t) + 3.0 * np.sin(u * np.pi) * t), -1), 0.25)
        k = np.linspace(0, 1, 7)
        b.tube("Iron", DARK, np.stack((60 * k * np.cos(a0), 60 * k * np.sin(a0), fall(k) - 0.8), 1), 0.35, 4)
        b.tube("Iron", DARK, [(0, 0, -30), (30 * np.cos(a0), 30 * np.sin(a0), fall(0.5) - 1)], 0.3, 4)
    b.tube("Iron", DARK, [(0, 0, 5), (0, 0, -62)], 0.7, 6)
    k = np.linspace(0, np.pi, 9)
    b.tube("Wood", BARE, np.stack((5 - 5 * np.cos(k), 0 * k, -62 - 5 * np.sin(k)), 1), 1.4, 7)
    return b


SAG = lambda t: -110 * t * (1 - t)                                    # cm: how far a wire hangs down, from 0 at one end to 1 at the other


def wires(long=1285):
    """Two wires over the bazaar, 82 cm apart, from the houses to a post on the terrace. Umbrellas and lamps hang from them. Runs along +X from 0."""
    b = Build("SM_Wires")
    t = np.linspace(0, 1, 25)
    for y in (0, 82):
        b.tube("Iron", DARK, np.stack((long * t, 0 * t + y, SAG(t)), 1), 0.45, 5)
        b.tube("Brass", GOLD, [(0, y, 0), (5, y, 0)], 1.8, 8)
    b.tube("Paint", DYED, [(long, 41, -235), (long, 41, 6)], 3.4, 12).lathe("Paint", ACCENT, [(0, 6), (5.5, 9), (6.5, 13), (4.5, 18), (0, 20)], (long, 41, 0), detail=14)
    b.tube("Paint", DYED, [(long, -4, -1), (long, 86, -1)], 2.0, 8)
    b.bar((long, 41, -235), (long, 41, 20), 4)
    b.bar((long, -4, -1), (long, 86, -1), 2.2)
    return b


def mosaic_lamps():
    """Lamps of colored glass from the bazaar, seven on chains of different lengths under a bar of 2.4 m. The bar is at 0."""
    b = Build("SM_MosaicLamps")
    b.tube("Iron", DARK, [(0, -120, 0), (0, 120, 0)], 1.6, 8)
    for s in (-1, 1):                                             # cords to the wires above
        b.tube("Iron", DARK, [(0, s * 41, 0), (0, s * 41, 96)], 0.5, 5)
    colors = ("#ff2a2a", "#ff9a10", "#ffe030", "#20e070", "#10c8ff", "#3060ff", "#c040ff", "#ff40a0")
    for i in range(7):
        y, long, r = -102 + i * 34, 24 + 26 * (i % 3) + b.dice.uniform(-6, 6), b.dice.uniform(8.5, 12.5)
        b.tube("Brass", GOLD, [(0, y, 0), (0, y, -long)], 0.35, 5)
        at = np.array((0, y, -long - r))
        b.lathe("Brass", GOLD, [(0, r + 2.5), (1.2, r + 2), (2.4, r * 0.94), (r * 0.46, r * 0.86), (r * 0.40, r * 0.94)], at, detail=14)
        b.lathe("Brass", GOLD, [(0, -r - 2.2), (1.0, -r - 1.2), (r * 0.30, -r * 0.94), (0, -r * 0.9)], at, detail=12)
        rows, around = 6, 10
        first = int(b.dice.integers(len(colors)))
        for k in range(rows):                                     # pieces of glass with dark lead between them
            v0, v1 = np.pi * (0.15 + 0.70 * k / rows), np.pi * (0.15 + 0.70 * (k + 1) / rows)
            for j in range(around):
                u0, u1 = (j + 0.5 * (k % 2)) * 2 * np.pi / around, (j + 1 + 0.5 * (k % 2)) * 2 * np.pi / around
                c = paint("#fff2c8") if k in (0, rows - 1) else paint(colors[(first + (0 if (j + k) % 2 else 3) + (k == 2)) % len(colors)])
                corners = [np.array((np.sin(v) * np.cos(u), np.sin(v) * np.sin(u), np.cos(v))) for v, u in ((v0 + 0.03, u0 + 0.05), (v0 + 0.03, u1 - 0.05), (v1 - 0.03, u1 - 0.05), (v1 - 0.03, u0 + 0.05))]
                b.add("Glow", c * (*(np.ones(3) * b.dice.uniform(0.16, 0.30)), 1), [at + q * r for q in corners], corners, np.zeros((4, 2)), [(0, 1, 2, 3)])
        b.lathe("Iron", "#17181a", [(r * 0.96 * np.sin(v), -r * 0.96 * np.cos(v)) for v in np.linspace(0.3, np.pi - 0.3, 9)], at, detail=14)
    return b


def lights():
    """Bulbs on a wire, 8 m, over the tea garden."""
    b = Build("SM_Lights")
    y = lambda t: np.stack((0 * t, -400 + 800 * t, -60 * 4 * t * (1 - t)), -1)
    b.tube("Iron", "#26282a", y(np.linspace(0, 1, 40)), 0.6, 5, close=False)
    for i in range(14):
        q = y(np.array((i + 0.5) / 14))
        b.lathe("Iron", "#26282a", [(1.6, -5), (1.6, 0), (0, 0.5)], q, detail=8)
        b.lathe("Glow", ("#ffd98c", "#ff6a4a", "#ffd98c", "#4ad8ff", "#ffd98c", "#ff5ab8", "#ffd98c", "#7aff6a")[i % 8], [(0, -13), (2.6, -11.5), (3.4, -8.6), (1.6, -5)], q, detail=10)
    return b


# ---- The square

def table():
    b = Build("SM_Table")
    b.lathe("Tiles", (1, 1, 1, 1), [(0, 69), (36.5, 69), (36.5, 70), (0, 70)], detail=30, sharp=20)
    k = len(b.parts) - 1
    slot, p, n, uv, c, f = b.parts[k]
    b.parts[k] = (slot, p, n, p[:, :2] / 73 + 0.5, c, f)          # the pattern lies flat on it
    b.lathe("Brass", GOLD, [(36.4, 66), (38, 66.4), (38.4, 69), (38, 70.4), (36.6, 70.4)], detail=30)
    b.lathe("Iron", DARK, [(0, 66), (36, 66)], detail=30)
    b.lathe("Iron", DARK, [(21, 0), (22, 1.4), (12, 4), (5, 9), (3.4, 16), (3.2, 40), (5, 44), (3.2, 48), (3.2, 60), (9, 66)], detail=18)
    a = np.linspace(0, 2 * np.pi, 13)[:-1]
    b.hull([(38 * np.cos(t), 38 * np.sin(t), z) for t in a for z in (65, 70.4)])
    b.hull([(9 * np.cos(t), 9 * np.sin(t), z) for t in a[::2] for z in (4, 66)]); b.hull([(21 * np.cos(t), 21 * np.sin(t), z) for t in a[::2] for z in (0, 4)])
    return b


def stool():
    b = Build("SM_Stool")
    for x in (-1, 1):
        for y in (-1, 1):
            b.box("Wood", wood(b, "#7a5636"), (4, 4, 39), (x * 14.5, y * 14.5, 0), pitch=x * 3, roll=y * 3, edge=0.6)
    for z in (12, 30):
        for s in (-1, 1):
            b.box("Wood", wood(b, "#7a5636"), (27, 2.4, 3.4), (0, s * 14.4, z), edge=0.4).box("Wood", wood(b, "#7a5636"), (2.4, 27, 3.4), (s * 14.4, 0, z + 3), edge=0.4)
    for i in range(11):                                           # a seat woven of straw rope
        for k in range(11):
            up = (i + k) % 2
            b.box("Cloth", paint("#c9a566", b.dice.uniform(0.82, 1.1)), (3.1, 3.1, 2), (-15.5 + i * 3.1, -15.5 + k * 3.1, 37.4 + up * 0.35), edge=0.6)
    for s in (-1, 1):
        b.tube("Cloth", "#b8935a", [(-17.4, s * 17.4, 38.4), (17.4, s * 17.4, 38.4)], 1.7, 8).tube("Cloth", "#b8935a", [(s * 17.4, -17.4, 38.4), (s * 17.4, 17.4, 38.4)], 1.7, 8)
    b.box("Wool", "#a8382c", (31, 31, 5), (0, 0, 39.2), edge=2.2)
    for x in (-1, 1):
        for y in (-1, 1):
            b.lathe("Wool", "#dfc27a", [(0, 0), (1.8, 0.6), (1.4, 2.4), (0, 3)], (x * 15.4, y * 15.4, 41), detail=8)
    b.solid((-17, -17, 0), (17, 17, 44))
    return b


def tea_glass():
    """A tulip-shaped glass of tea on its saucer, very much in reach of a paw."""
    b = Build("SM_TeaGlass")
    b.lathe("Tiles", WHITE, [(0, 0), (3.4, 0), (5.8, 1.0), (5.9, 1.25), (3.4, 0.45), (0, 0.45)], detail=22)
    outline = [(0, 0.5), (1.9, 0.5), (2.35, 0.9), (2.5, 2.0), (2.05, 4.1), (1.95, 5.0), (2.3, 6.8), (2.85, 8.4), (2.9, 8.5)]
    b.lathe("Tea", "#8f2a0c", [(0, 0.8), (1.8, 0.8), (2.2, 1.1), (2.35, 2.0), (1.92, 4.1), (1.82, 5.0), (2.12, 6.6), (2.3, 7.3), (0, 7.3)], detail=20, sharp=50)
    b.lathe("ClearGlass", WHITE, outline, detail=22, sharp=60)
    b.lathe("Brass", GOLD, [(2.82, 8.2), (2.95, 8.5), (2.75, 8.6)], detail=22)
    b.box("Enamel", "#f4f1e8", (1.5, 1.1, 0.9), (4.2, -1.4, 0.75), yaw=20, edge=0.15).box("Enamel", "#f4f1e8", (1.5, 1.1, 0.9), (3.9, 1.0, 0.7), yaw=-35, edge=0.15)
    b.tube("Brass", "#c9c9c4", [(-4.6, 2.6, 1.3), (-1.0, 4.4, 1.1), (2.4, 4.6, 1.4)], (0.28, 0.18, 0.3), 6)
    ring_ = np.linspace(0, 2 * np.pi, 11)[:-1]
    b.hull([(5.8 * np.cos(a), 5.8 * np.sin(a), z) for a in ring_ for z in (0, 1.2)]); b.hull([(2.8 * np.cos(a), 2.8 * np.sin(a), z) for a in ring_[::2] for z in (0.5, 8.6)])
    return b


def pot(b, z=0.0, broken=False):
    b.lathe("Clay", "#f4e2d8", [(0, 0), (8.2, 0), (8.6, 0.6), (11.4, 16.6), (13.2, 16.8), (13.6, 18), (13.6, 21), (12.6, 21.4), (11.4, 20.6), (11.0, 18.4), (0, 18.4)], (0, 0, z), detail=26, sharp=45)
    b.lathe("Sand", "#4a3524", [(11.2, 18.6), (6, 19.4), (0, 19.8)], (0, 0, z), detail=16)


def flower_pot():
    b = Build("SM_FlowerPot")
    pot(b)
    geraniums(b, (0, 0, 20), (8, 8), 6)
    ring_ = np.linspace(0, 2 * np.pi, 11)[:-1]
    b.hull([(r * np.cos(a), r * np.sin(a), z) for a in ring_ for r, z in ((8.4, 0), (13.6, 21), (10, 36))])
    return b


def shards(b, slot, color, count, size, spread, curve):
    """Bent pieces of something round, lying as they fell."""
    for i in range(count):
        a, r = b.dice.uniform(0, 6.28), spread * b.dice.uniform(0.1, 1) ** 0.7
        s = size * b.dice.uniform(0.45, 1.1)
        corners = np.linspace(0, 2 * np.pi, b.dice.integers(4, 7) + 1)[:-1] + b.dice.uniform(0, 0.6)
        flat = np.stack((np.cos(corners), np.sin(corners)), 1) * s * b.dice.uniform(0.6, 1.1, (len(corners), 1))
        z = curve * (1 - (flat[:, 0] / size) ** 2)
        thick = max(0.12, size * 0.13)
        piece = Build("shard")
        top = np.concatenate((flat, z[:, None] + thick), 1); low = np.concatenate((flat, z[:, None]), 1)
        fan = [(0, k, k + 1) for k in range(1, len(flat) - 1)]
        piece.add(slot, color, top, [(0, 0, 1)] * len(top), flat / 100, fan).add(slot, color, low, [(0, 0, -1)] * len(top), flat / 100, fan)
        m = len(flat)
        for k in range(m):
            o = unit(np.append(flat[k] + flat[(k + 1) % m], 0))
            piece.add(slot, color, [low[k], low[(k + 1) % m], top[(k + 1) % m], top[k]], [o] * 4, np.zeros((4, 2)), [(0, 1, 2, 3)])
        b.put(piece, (np.cos(a) * r, np.sin(a) * r, 0.15), yaw=b.dice.uniform(0, 360), pitch=b.dice.uniform(-14, 14), roll=b.dice.uniform(-10, 10) + (180 if b.dice.random() < 0.4 else 0))


def tea_pieces():
    b = Build("SM_TeaGlassPieces")
    shards(b, "ClearGlass", WHITE, 20, 2.0, 13, 0.5)
    a = np.linspace(0, 2 * np.pi, 40)                             # a puddle with an edge of its own
    r = 8.5 + 1.6 * np.sin(3 * a + 1) + 1.1 * np.sin(5 * a) + 0.5 * np.sin(9 * a + 2)
    rim = np.stack((3 + r * np.cos(a) * 1.1, 1 + r * np.sin(a) * 0.8, 0 * a + 0.04), 1)
    b.add("Tea", "#8f3a12", np.concatenate(([(3, 1, 0.22)], rim[:-1] * (1, 1, 0) + ((rim[:-1] - (3, 1, 0.04)) * -0.07) * (1, 1, 0) + (0, 0, 0.2), rim[:-1])), np.concatenate(([(0, 0, 1)] * 40, unit((rim[:-1] - (3, 1, 0.04)) + (0, 0, 4)))), np.zeros((79, 2)),
          [(0, 1 + k, 1 + (k + 1) % 39) for k in range(39)] + [(1 + k, 1 + (k + 1) % 39, 40 + (k + 1) % 39) for k in range(39)] + [(1 + k, 40 + (k + 1) % 39, 40 + k) for k in range(39)])
    b.lathe("Tiles", WHITE, [(0, 0), (3.4, 0), (5.8, 1.0), (5.9, 1.25), (3.4, 0.45), (0, 0.45)], (-7, 6, 0.1), pitch=6, detail=22)
    for x, y, yaw in ((-3, -5, 10), (7, 7, 50)):
        b.box("Enamel", "#efe7d8", (1.5, 1.1, 0.9), (x, y, 0.1), yaw=yaw, edge=0.15)
    b.tube("Brass", "#c9c9c4", [(-3, -9, 0.4), (1, -8, 0.3), (5, -8.6, 0.5)], (0.28, 0.18, 0.3), 6)
    return b


def pot_pieces():
    b = Build("SM_FlowerPotPieces")
    shards(b, "Clay", "#f4e2d8", 17, 6.4, 22, 2.0)
    b.lathe("Sand", "#4a3524", [(14, 0), (11, 2.2), (5, 4.2), (0, 4.6)], detail=16, squash=(1, 0.86))
    for i in range(24):
        a, r = b.dice.uniform(0, 6.28), b.dice.uniform(8, 24)
        boulder(b, (r * np.cos(a), r * np.sin(a), 0.4), np.full(3, b.dice.uniform(0.6, 1.6)), "Sand", 6, "#4a3524")
    made = Build("plant")
    geraniums(made, (0, 0, 0), (6, 6), 5)
    b.put(made, (5, -2, 5), pitch=-68, yaw=-20, scale=0.9)
    return b


def cushion():
    """74 cm wide, for lying on."""
    b = Build("SM_Cushion")
    a, r = np.linspace(0, 2 * np.pi, 49), np.linspace(0, 1, 13)
    fold = 1 + 0.025 * np.cos(a[None] * 12) * r[:, None]
    top = 4.3 * np.sqrt(np.clip(1 - r ** 4, 0, 1)) - 1.5 * np.exp(-(r / 0.16) ** 2)
    for s in (1, -1):
        z = 3.4 + top[:, None] * (1 if s > 0 else 0.7) * s * (1 - 0.10 * np.cos(a[None] * 12) * r[:, None] ** 0.5)
        p = np.stack((36 * r[:, None] * np.cos(a)[None] * fold, 36 * r[:, None] * np.sin(a)[None] * fold, z), -1)
        n = unit(np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0)) + (0, 0, 1e-6)) * 1.0
        n *= np.sign((n[..., 2:]).sum()) * s
        rows, cols = p.shape[:2]
        i, k = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
        b.add("Wool", DYED, p.reshape(-1, 3), n.reshape(-1, 3), p.reshape(-1, 3)[:, :2] / 100, np.stack((i * cols + k, i * cols + k + 1, (i + 1) * cols + k + 1, (i + 1) * cols + k), -1).reshape(-1, 4))
    b.tube("Wool", dyed(0.6), np.stack((36.4 * np.cos(a), 36.4 * np.sin(a), 0 * a + 3.4), 1), 0.9, 8, close=False)
    b.lathe("Wool", "#efe3c8", [(2.6, 0), (2.4, 0.8), (0, 1.4)], (0, 0, 5.7), detail=12)
    b.hull([(w * np.cos(t), w * np.sin(t), z) for t in a[::4] for w, z in ((34, 0), (36, 3.4), (28, 6.8), (12, 7.4))])
    return b


def cat_house():
    """Two doors towards the sea, a room behind each, and a roof with real tiles."""
    b = Build("SM_CatHouse")
    b.box("Trim", STONE, (16, 16, 9), (-46, -66, 0), edge=1.4)
    for x, y in ((46, -66), (-46, 66), (46, 66)):
        b.box("Trim", paint(STONE, b.dice.uniform(0.85, 1.05)), (16, 16, 9), (x, y, 0), edge=1.4)
    for i in range(8):
        b.box("Wood", wood(b), (136, 18, 4), (-12, -64.4 + i * 18.4, 9), edge=0.6)
    blue = "#3b7f9c"
    skin = lambda size, at: b.box("Paint", paint(blue, b.dice.uniform(0.88, 1.08)), size, at, edge=0.6)
    for i in range(6):                                            # boards, 10 cm high. The doors are 36 wide and 40 high.
        z = 13 + i * 10
        skin((2.6, 144, 9.7), (50, 0, z))
        for s in (-1, 1):
            skin((100, 2.6, 9.7), (0, 72 * s, z))
        if i < 4:
            for y, wide in ((-65, 14), (0, 40), (65, 14)):
                skin((2.6, wide, 9.7), (-50, y, z))
        else:
            skin((2.6, 144, 9.7), (-50, 0, z))
    for x in (-50, 50):
        for y in (-72, 72):
            b.box("Paint", TRIM, (6, 6, 61), (x, y, 12.5), edge=0.8)
    b.box("Wood", wood(b), (96, 2, 60), (0, 0, 13), edge=0.3)
    b.solid((48, -74, 9), (53, 74, 73))
    for s in (-1, 1):
        b.solid((-52, s * 72 - 3, 9), (52, s * 72 + 3, 73)); y = 38 * s
        for edge in (-19.5, 19.5):
            b.box("Paint", TRIM, (6, 4, 43), (-51, y + edge, 13), edge=0.7)
        b.box("Paint", TRIM, (6.6, 47, 5), (-51, y, 54), edge=0.7)
        seat = Build("seat")
        seat.put(cushion(), scale=0.72, color="#c9583f" if s < 0 else "#e0b04a", solid=False)
        seat.drum([(26, 0), (25, 5.6)])
        b.put(seat, (6, y, 13), yaw=15 * s)
        v, u = np.meshgrid(np.linspace(0, 1, 12), np.linspace(-1, 1, 9), indexing="ij")   # a blanket over it, hanging out of the door
        x = 14 - 74 * v
        z = np.interp(x, (-60, -55, -50, -30, 14), (6, 12.4, 14.4, 17.8, 19.2)) + 0.5 * np.sin(u * 8 + 6 * v)
        b.sheet("Wool", "#dccfb4" if s < 0 else "#7f9a8a", np.stack((x, y + u * (15 + 2 * np.sin(v * 6)), z), -1), 0.7)
        b.covering(np.stack((x, y + u * 16, z), -1)[3:11:2, ::8], 3)
        for i in range(4):                                        # the gable
            skin((92 - i * 26, 2.6, 9.7), (0, 72 * s, 73 + i * 10))
        for k in (-1, 1):
            b.box("Paint", TRIM, (98, 3, 8), (k * 36.5, 85.5 * s, 86.5), pitch=-36 * k, edge=0.6)
    b.solid((-52, -3, 9), (52, 3, 73))
    for y0, y1 in ((-72, -57), (-20, 20), (57, 72)):
        b.solid((-52, y0, 9), (-48, y1, 73))
    b.solid((-52, -72, 53), (-48, 72, 73))
    b.solid((-80, -74, 9), (56, 74, 13))
    for s in (-1, 1):
        b.hull([(x * s, y, z) for y in (-87, 87) for x, z in ((79, 70), (0, 127.5), (77, 64), (0, 116))])
    b.drum([(10.5, 0), (10.5, 4.5)], (-70, 0, 13))
    k = np.tan(np.radians(36))
    for s in (-1, 1):
        n = Build("tiles")
        tiles_small(n, 87 * 2, 76 / np.cos(np.radians(36)))
        b.put(n, (s * -76, 0, 66), yaw=0 if s > 0 else 180, pitch=36)
        b.box("Wood", BARE, (96, 172, 2), (s * 36.5, 0, 66 + 38 * k - 1.5), pitch=-36 * s, edge=0.3)
    for i in range(9):
        a, y = np.linspace(-0.2, np.pi + 0.2, 8), -87 + i * 19.3
        b.sheet("Clay", (*(np.ones(3) * b.dice.uniform(0.85, 1.12)), 1), np.stack([np.stack((7.5 * r * np.cos(a), 0 * a + yy, 119 + 6 * r * np.sin(a)), -1) for yy, r in ((y, 1.08), (y + 21, 0.94))]), 1.2)
    sign = Build("sign")                                          # A paw over the doors.
    sign.lathe("Paint", "#efe3c8", [(0, 0), (9.6, 0), (9.6, 1.6), (8.8, 2.2), (0, 2.2)], detail=24)
    sign.lathe("Paint", "#573820", [(3.9, 2.2), (3.4, 2.9), (0, 3.0)], (-1.6, 0, 0), detail=14, squash=(0.8, 1.1))
    for y, x in ((-4.8, 1.6), (-1.8, 4.6), (1.8, 4.6), (4.8, 1.6)):
        sign.lathe("Paint", "#573820", [(1.7, 2.2), (1.4, 2.8), (0, 2.9)], (x, y, 0), detail=10, squash=(1.25, 1))
    b.put(sign, (-51.5, 0, 65), pitch=90)
    b.lathe("Enamel", "#4f86a0", [(0, 0), (9, 0), (10.5, 4.4), (10.5, 5), (9.6, 4.6), (8.4, 1.4), (0, 1.2)], (-70, 0, 13), detail=22)
    b.lathe("Still", "#8fb4bd", [(9.2, 3.4), (0, 3.4)], (-70, 0, 13), detail=22)
    return b


def tiles_small(b, wide, long):
    """Curved tiles of a size for cats: laid along Y, going up along X."""
    count, rows = 13, 6
    w, h = wide / count, long / rows
    a = np.linspace(-1, 1, 8)
    for i in range(count):
        for k in range(rows):
            tone = (*(np.ones(3) * b.dice.uniform(0.78, 1.18)), 1)
            q = [np.stack((0 * a + xx + b.dice.uniform(-0.4, 0.4), -wide / 2 + (i + 0.5) * w + a * w * 0.54 * r, zz + 4.2 * r * np.cos(a * 1.5)), -1) for xx, zz, r in ((k * h - 1.5, 2.2, 1.0), ((k + 1) * h + 2, 0.4, 0.92))]
            b.sheet("Clay", tone, np.stack(q), 1.0)


def fountain():
    """Eight sides of marble with carved panels, a bowl, and water that runs."""
    b = Build("SM_Fountain")
    for i in range(8):
        a = np.degrees(np.pi / 4) * (i + 0.5)
        side = Build("side" + str(i))
        wide = 2 * 150 * np.tan(np.pi / 8)
        side.box("Trim", STONE, (22, wide - 1, 48), (139, 0, 4), edge=1.4, own=True).box("Trim", paint(STONE, 1.05), (32, wide + 9, 8), (139, 0, 50), edge=2.2, own=True)
        side.box("Trim", paint(STONE, 0.92), (30, wide + 8, 7), (139, 0, 0), edge=1.8, own=True)
        side.box("Tiles", WHITE, (3, wide - 34, 26), (150, 0, 16), edge=0.4)
        for y in (-1, 1):
            side.box("Trim", TRIM, (5, 4, 34), (150.5, y * (wide / 2 - 14), 12), edge=0.8)
        for z in (11, 43):
            side.box("Trim", TRIM, (5, wide - 24, 4), (150.5, 0, z), edge=0.8)
        side.solid((124, -wide / 2, 0), (155, wide / 2, 58))
        b.put(side, yaw=a)
    b.lathe("Tiles", (0.6, 0.85, 0.9, 1), [(0, 39.5), (130, 39.5), (130, 50)], detail=8, sharp=10)
    b.inside_out()
    b.lathe("Water", WHITE, [(130, 46), (100, 46), (70, 46), (45, 46), (20, 46)], detail=32)
    b.lathe("Trim", STONE, [(34, 10), (34, 20), (26, 26), (20, 40), (17, 70), (19, 92), (25, 98), (17, 103), (30, 112), (58, 122), (66, 130), (66.5, 134), (63, 135), (50, 127), (24, 122), (0, 121)], detail=32, sharp=40)
    b.lathe("Water", WHITE, [(62, 132.5), (30, 132.6), (0, 132.8)], detail=32)
    b.lathe("Trim", STONE, [(12, 121), (9, 128), (6, 142), (9, 148), (12, 152), (9, 158), (4, 163), (0, 164)], detail=20)
    b.lathe("Brass", GOLD, [(5, 163), (3, 166), (4.5, 170), (3, 174), (0, 178)], detail=14)
    for i in range(8):                                            # thin streams from the bowl
        a = i * np.pi / 4 + np.pi / 8
        t = np.linspace(0, 1, 12)
        r = 66 + 26 * t
        b.tube("Fall", WHITE, np.stack((r * np.cos(a), r * np.sin(a), 135 - 89 * t ** 2), 1), 1.0 + 0.5 * t, 7)
    a = np.linspace(0, 2 * np.pi, 9)[:-1] + np.pi / 8
    b.hull([(136 * np.cos(t), 136 * np.sin(t), z) for t in a for z in (0, 40)])  # A cat that goes in gets wet paws, and no more than that.
    b.drum([(20, 40), (17, 60), (17, 103), (30, 112), (58, 122), (67.5, 132), (67.5, 135)], detail=16); b.drum([(12, 134), (10, 158), (2, 177)])
    return b


def ice_cream_cart():
    b = Build("SM_IceCreamCart")
    b.box("Paint", TRIM, (80, 150, 62), (0, 0, 34), edge=2.0, grain="y")
    for s in (-1, 1):
        for y in (-48, 0, 48):
            b.box("Paint", "#ff4f96", (2, 38, 40), (s * 40.6, y, 44), edge=0.8, grain="y").box("Paint", "#f6eedd", (2, 30, 32), (s * 41.6, y, 48), edge=0.8, grain="y")
    b.box("Trim", "#efe9dd", (92, 162, 5), (0, 0, 96), edge=1.6)
    for i, c in enumerate(("#f2e6d2", "#6b3f2a", "#e58aa0", "#9cc48a")):
        y = -51 + i * 34
        b.lathe("Brass", "#c9c9c4", [(14, 101), (15, 101), (15, 103), (13.5, 103), (13.5, 97)], (0, y, 0), detail=22)
        v, u = np.meshgrid(np.linspace(0, np.pi / 2, 8), np.linspace(0, 2 * np.pi, 21), indexing="ij")
        r = 13 * (1 + 0.10 * np.sin(u * 3 + i) * np.sin(v) + 0.05 * np.sin(u * 8 + 4 * v))
        p = np.stack((np.sin(v) * np.cos(u) * r, y + np.sin(v) * np.sin(u) * r, 100 + np.cos(v) * r * 0.75), -1)
        b.drum([(14, 0), (10, 6.5), (5, 9.5)], (0, y, 100))
        n = len(b.parts); b.sheet("Fruit", c, p, 0)
        slot, q, m, uv, col, f = b.parts[n]
        if m[0, 2] < 0 or m[len(m) // 2, 2] < 0:
            b.parts[n] = (slot, q, -m, uv, col, f[:, ::-1])
    for i in range(5):                                            # cones in a rack
        b.lathe("Sand", "#c98f4e", [(0, 0), (3.6, 13), (3.2, 13), (0, 2)], (28, -40 + i * 9, 101), detail=12)
    text_board = Build("board")
    text_board.box("Paint", "#2f7f93", (3, 132, 25), (0, 0, 0), edge=0.8)
    text(text_board, "DONDURMA", (1.7, 0, 5), 15, TRIM)
    b.put(text_board, (-43, 0, 65), yaw=180); b.put(text_board, (43, 0, 65))
    for s in (-1, 1):                                             # wheels with spokes
        a = np.linspace(0, 2 * np.pi, 25)
        y = 82 * s
        b.tube("Iron", "#26282a", np.stack((-20 + 26 * np.cos(a), 0 * a + y, 28 + 26 * np.sin(a)), 1), 2.2, 8, close=False)
        b.tube("Paint", "#ff8a10", np.stack((-20 + 23 * np.cos(a), 0 * a + y, 28 + 23 * np.sin(a)), 1), 1.8, 6, close=False)
        for i in range(10):
            t = i * np.pi / 5
            b.tube("Paint", "#c9583f", [(-20, y, 28), (-20 + 23 * np.cos(t), y, 28 + 23 * np.sin(t))], 0.9, 6)
        b.lathe("Brass", GOLD, [(0, -5), (4, -5), (4, 5), (0, 5)], (-20, y, 28), roll=90, detail=14)
        b.box("Wood", BARE, (5, 5, 34), (32, 66 * s, 0), edge=0.8)
    b.tube("Iron", "#8d9294", [(30, 0, 96), (30, 0, 292)], 2.0, 10).bar((30, 0, 96), (30, 0, 292), 2)
    colors, n = ("#ff4a3a", "#ffe94a"), 8
    for i in range(n):                                            # umbrella
        a0, a1 = i * 2 * np.pi / n, (i + 1) * 2 * np.pi / n
        u, r = np.meshgrid(np.linspace(0, 1, 7), np.linspace(0.02, 1, 9), indexing="ij")
        a = a0 + (a1 - a0) * u
        sag = 1 - 0.07 * np.sin(u * np.pi) * r
        z = 290 - 46 * r ** 1.4 - 5 * np.sin(u * np.pi) * r
        shade = np.stack((30 + 112 * r * sag * np.cos(a), 112 * r * sag * np.sin(a), z), -1)
        b.sheet("Cloth", colors[i % 2], shade, 0.4)
        b.covering(shade[::2, [0, 3, 6, 8]], 3)
        e = np.linspace(0, 1, 7)
        rim = np.stack((30 + 112 * (1 - 0.07 * np.sin(e * np.pi)) * np.cos(a0 + (a1 - a0) * e), 112 * (1 - 0.07 * np.sin(e * np.pi)) * np.sin(a0 + (a1 - a0) * e), 244 - 5 * np.sin(e * np.pi)), 1)
        b.sheet("Cloth", colors[(i + 1) % 2], np.stack((rim, rim - (0, 0, 14) - np.stack((0 * e, 0 * e, 3 * np.sin(e * np.pi)), 1))), 0.4)
        b.tube("Iron", "#8d9294", [(30, 0, 288), (30 + 60 * np.cos(a0), 60 * np.sin(a0), 268), (30 + 111 * np.cos(a0), 111 * np.sin(a0), 243)], 0.6, 5)
    b.lathe("Brass", GOLD, [(2.4, 290), (3, 293), (1, 296), (2, 299), (0, 302)], (30, 0, 0), detail=12)
    b.solid((-46, -84, 0), (46, 84, 101))
    return b


def planter():
    """A long stone trough of flowers against a wall."""
    b = Build("SM_Planter")
    for s in (-1, 1):
        b.box("Trim", STONE, (7, 160, 40), (s * 19, 0, 0), edge=1.6, own=True).box("Trim", STONE, (31, 7, 40), (0, s * 76.5, 0), edge=1.6, own=True)
    b.box("Sand", "#4a3524", (31, 146, 30), (0, 0, 4), edge=0)
    geraniums(b, (0, 0, 35), (12, 66), 26)
    b.solid((-23, -80, 0), (23, 80, 38))
    return b


# ---- Plants. The cells of the picture of leaves are in make_leaves.py.

def branch(b, a, direction, long, radius, depth, tips, slot="Bark", droop=0.0, color=WHITE, climb=12):
    """A bough that divides. Collects the places where leaves grow. Wood thicker than `climb` is solid."""
    count = 7
    p, d = [np.asarray(a, float)], unit(np.asarray(direction, float))
    for i in range(count):
        d = unit(d + b.dice.normal(0, 0.13, 3) + (0, 0, droop))
        p.append(p[-1] + d * long / count)
    p = np.array(p)
    b.tube(slot, color, p, np.linspace(radius, radius * 0.62, len(p)), max(5, min(14, int(radius * 0.6) + 4)), close=False)
    for q, w in zip(p, p[1:]) if radius > climb else ():          # thick enough to climb on
        b.bar(q, w, radius * 0.9)
    if depth == 0:
        tips += [(q, d) for q in p[2:]]
        return
    for i in range(3 if depth > 1 else 4):
        k = b.dice.integers(3, count + 1) if i else count
        away = unit(b.dice.normal(size=3) * (1, 1, 0.55))
        branch(b, p[k], unit(d * 0.9 + away * 0.75 + (0, 0, 0.12)), long * b.dice.uniform(0.55, 0.78), radius * 0.58 * (1 if i == 0 else 0.8), depth - 1, tips, slot, droop, color, climb)


def plane_tree():
    """The big old tree every Turkish square has."""
    b = Build("SM_PlaneTree")
    t, a = np.linspace(0, 1, 14), np.linspace(0, 2 * np.pi, 29)
    r = 47 - 17 * t ** 0.6 + 40 * np.exp(-t * 11)
    wave = 1 + (0.10 + 0.22 * np.exp(-t * 7))[:, None] * np.cos(5 * a + 0.5)[None] * 0.7 + 0.05 * np.sin(3 * a[None] + t[:, None] * 5)
    p = np.stack((r[:, None] * np.cos(a)[None] * wave + 14 * np.sin(t * 2)[:, None], r[:, None] * np.sin(a)[None] * wave, np.repeat((t * 400 - 8)[:, None], 29, 1)), -1)
    n = unit(np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0)))
    n *= np.sign((n[..., :2] * p[..., :2]).sum())
    i, k = np.meshgrid(np.arange(13), np.arange(28), indexing="ij")
    b.add("Bark", WHITE, p.reshape(-1, 3), n.reshape(-1, 3), np.stack((np.repeat(a[None], 14, 0) * 0.5, np.repeat(t[:, None], 29, 1) * 4), -1).reshape(-1, 2), np.stack((i * 29 + k, i * 29 + k + 1, (i + 1) * 29 + k + 1, (i + 1) * 29 + k), -1).reshape(-1, 4))
    for i in range(2, 13, 2):                                     # the trunk, and the hollows between its roots
        b.hull(p[i:i + 3, :-1].reshape(-1, 3))
    for i in range(0, 28, 2):
        b.hull(np.concatenate((p[:3, i:i + 3].reshape(-1, 3), [(0, 0, p[0, 0, 2]), (0, 0, p[2, 0, 2])])))
    tips = []
    for i in range(7):
        a = i * 2 * np.pi / 7 + b.dice.uniform(-0.2, 0.2)
        up = b.dice.uniform(0.55, 1.1) if i else 2.5
        branch(b, (14 + 10 * np.cos(a), 10 * np.sin(a), 370 + b.dice.uniform(-25, 15)), (np.cos(a), np.sin(a), up), b.dice.uniform(250, 320), 20, 2, tips)
    at, way = np.array([q for q, _ in tips]), np.array([d for _, d in tips])
    # Leaves grow on the twigs, and fill the crown in round clumps as an old tree has them.
    places = [at[b.dice.integers(0, len(at), 2600)] + b.dice.normal(0, 34, (2600, 3)) * (1, 1, 0.7)]
    for i in range(46):
        a, r = i * 2.39996, 455 * np.sqrt((i + 0.5) / 46)
        clump = np.array((r * np.cos(a), r * np.sin(a), 640 + 250 * np.sqrt(max(0, 1 - (r / 500) ** 2)) - 70 + b.dice.uniform(-45, 45)))
        d = unit(b.dice.normal(size=(105, 3)) + (0, 0, 0.45) + 0.5 * np.array((np.cos(a), np.sin(a), 0)))
        places.append(clump + d * (b.dice.uniform(85, 135), b.dice.uniform(85, 135), b.dice.uniform(60, 90)) * b.dice.uniform(0.75, 1.05, (105, 1)))
    where = np.concatenate(places)
    n = len(where)
    middle = np.array((0, 0, 560))
    face = unit(where - middle) * 0.55 + b.dice.normal(0, 0.5, (n, 3)) + (0, 0, 0.35)
    deep = np.clip(np.linalg.norm((where - middle) / (430, 430, 300), axis=1), 0.35, 1.05)
    tone = (0.42 + 0.62 * deep) * b.dice.uniform(0.82, 1.15, n)
    color = np.stack((tone * b.dice.uniform(0.92, 1.18, n), tone, tone * 0.9, np.ones(n)), 1)
    b.cards("Leaf", where, face, unit(b.dice.normal(size=(n, 3)) + (0, 0, -0.6)), b.dice.uniform(48, 74, n), b.dice.integers(0, 2, n), (4, 4), color, middle)
    # A bench of stone around it.
    for i in range(10):
        a = i * 36
        side = Build("seat")
        side.box("Trim", paint(STONE, b.dice.uniform(0.85, 1.05)), (40, 74, 9), (118, 0, 33), edge=1.8, own=True).box("Rubble", WHITE, (26, 72, 34), (120, 0, 0), edge=1)
        side.solid((98, -37, 0), (138, 37, 42))
        b.put(side, yaw=a)
    b.lathe("Sand", "#6b5640", [(108, 26), (60, 30), (30, 33)], detail=20)
    b.drum([(108, 10), (108, 26), (60, 30), (30, 33)], detail=20)
    return b


def cypress():
    b = Build("SM_Cypress")
    b.lathe("Bark", "#8a7358", [(19, -4), (14, 14), (12, 90), (8, 400), (2, 780)], detail=12)
    n = 2600
    t = b.dice.uniform(0, 1, n) ** 1.25
    r = (88 * np.sin(np.clip(t * 1.05 + 0.13, 0, 1) ** 0.62 * np.pi) ** 0.8 + 5) * b.dice.uniform(0.62, 1.04, n) ** 0.7
    a = b.dice.uniform(0, 2 * np.pi, n)
    where = np.stack((r * np.cos(a), r * np.sin(a), 55 + 800 * t), 1)
    face = np.stack((np.cos(a) + b.dice.normal(0, 0.45, n), np.sin(a) + b.dice.normal(0, 0.45, n), b.dice.uniform(-0.1, 0.5, n)), 1)
    tone = b.dice.uniform(0.6, 1.15, n) * (0.55 + 0.5 * np.clip(r / 80, 0, 1))
    b.cards("Leaf", where, face, np.stack((np.cos(a) * 0.25, np.sin(a) * 0.25, np.ones(n)), 1), b.dice.uniform(46, 70, n), 2, (4, 4), np.stack((tone, tone, tone, np.ones(n)), 1), np.stack((0 * a, 0 * a, where[:, 2] - 60), 1).repeat(4, 0))
    return b


def climber(name, cells, flowers):
    """Grows up a wall that faces -X: bougainvillea or vine. 3 m wide, 5 m high."""
    b = Build(name)
    tips = []
    for i in range(6):
        p, d = [np.array((-4.0, b.dice.uniform(-14, 14), 0.0))], np.array((0.0, b.dice.uniform(-0.5, 0.5), 1.0))
        for k in range(22):
            d = unit(d * (0, 1, 1) + (0, b.dice.normal(0, 0.24), 0.12))
            p.append(p[-1] + d * 24 * (0.8 + i * 0.04))
            p[-1][0] = -5 - 2.5 * np.sin(k)
        p = np.array(p)
        b.tube("Bark", "#8a7358", p, np.linspace(3.2, 0.8, len(p)), 6, close=False)
        tips.append(p[5:])
    at = np.concatenate(tips)
    n = 900
    where = at[b.dice.integers(0, len(at), n)] + b.dice.normal(0, 1, (n, 3)) * (0, 30, 24)
    where[:, 0] = -6 - np.abs(b.dice.normal(0, 13, n))
    face = np.stack((-np.ones(n), b.dice.normal(0, 0.6, n), b.dice.normal(0.35, 0.5, n)), 1)
    tone = b.dice.uniform(0.7, 1.12, n) * np.clip(0.6 + where[:, 0] / -34, 0.55, 1.1)
    which = np.where(b.dice.random(n) < flowers, cells[1], cells[0])
    b.cards("Leaf", where, face, unit(np.stack((np.zeros(n), b.dice.normal(0, 0.6, n), np.full(n, -1 if flowers < 0.1 else 1)), 1)), b.dice.uniform(26, 40, n), which, (4, 4), np.stack((tone, tone, tone, np.ones(n)), 1), np.stack((np.full(n, 40.0), where[:, 1], where[:, 2] - 14), 1).repeat(4, 0))
    return b


def weeds():
    """Grass and small flowers that come up along a wall. 1.6 m long."""
    b = Build("SM_Weeds")
    n = 46
    where = np.stack((b.dice.normal(0, 5, n), b.dice.uniform(-80, 80, n), np.full(n, -1.0)), 1)
    a = b.dice.uniform(0, 6.28, n)
    tone = b.dice.uniform(0.7, 1.15, n)
    b.cards("Leaf", where, np.stack((np.cos(a), np.sin(a), np.full(n, 0.15)), 1), (0, 0, 1), b.dice.uniform(12, 27, n), np.where(b.dice.random(n) < 0.7, 10, 11), (4, 4), np.stack((tone, tone, tone, np.ones(n)), 1), (0, 0, -60))
    return b


def fallen():
    """Dry leaves on the paving."""
    b = Build("SM_FallenLeaves")
    n = 60
    r, a = 150 * np.sqrt(b.dice.uniform(0, 1, n)), b.dice.uniform(0, 6.28, n)
    where = np.stack((r * np.cos(a), r * np.sin(a), b.dice.uniform(0.4, 1.0, n)), 1)
    b.cards("Leaf", where, np.stack((b.dice.normal(0, 0.12, n), b.dice.normal(0, 0.12, n), np.ones(n)), 1), unit(b.dice.normal(size=(n, 3)) * (1, 1, 0)), b.dice.uniform(9, 15, n), 14, (4, 4), np.concatenate((b.dice.uniform(0.6, 1.2, (n, 1)) * b.dice.uniform(0.9, 1.1, (n, 3)), np.ones((n, 1))), 1))
    return b


# ---- Far away

def lighthouse():
    b = Build("SM_Lighthouse")
    for i in range(6):
        b.lathe("Paint", "#c8402f" if i % 2 else "#efe3c8", [(210 - i * 18, i * 230), (192 - i * 18, i * 230 + 230)], detail=32)
    b.lathe("Trim", STONE, [(104, 1370), (138, 1380), (138, 1400), (0, 1400)], detail=32)
    for i in range(24):
        a = i * np.pi / 12
        b.tube("Iron", DARK, [(132 * np.cos(a), 132 * np.sin(a), 1400), (132 * np.cos(a), 132 * np.sin(a), 1490)], 2, 5)
    ring(b, "Iron", DARK, (0, 0, 1490), 132, 3, 32)
    b.lathe("Glow", "#ffe6ae", [(72, 1400), (72, 1530)], detail=12, sharp=10)
    b.lathe("Paint", "#c8402f", [(94, 1528), (90, 1536), (50, 1590), (12, 1624), (8, 1650), (0, 1690)], detail=24)
    for i in range(4):
        b.put(_only_window(), ((205 - i * 27) * -1, 0, 260 + i * 300), yaw=180)
    for i in range(16):
        a, r = b.dice.uniform(0, 6.28), b.dice.uniform(150, 620)
        s = b.dice.uniform(150, 300)
        boulder(b, (r * np.cos(a) * 1.3, r * np.sin(a), -120 - r * 0.1), (s * 1.3, s, s * 0.9), detail=26)
    return b


def _only_window():
    b = Build("w")
    b.box("Trim", STONE, (12, 60, 90), (0, 0, 0), edge=2).box("Enamel", "#1e2b33", (13, 38, 66), (0, 0, 12), edge=1)
    return b


def hill():
    """A range of hills by the sea, 50 m long, made ten times as large where it stands."""
    b = Build("SM_Hill")
    rows, cols = 81, 141
    x, y = np.meshgrid(np.linspace(-1500, 1500, rows), np.linspace(-3600, 3600, cols), indexing="ij")
    from liman_tile import Tile
    t = Tile(7200, 7200, 288)
    f, g = t.clouds(2300, 6, 901, 0.5), t.ridges(1500, 6, 902)
    pick = lambda q: q[np.clip(((x + 1500) / 7200 * 288).astype(int), 0, 287), np.clip(((y + 3600) / 7200 * 288).astype(int), 0, 287)]
    away = np.clip(1 - np.abs(x / 1500) ** 2.0, 0, 1) ** 0.8 * np.clip(1 - np.abs(y / 3600) ** 2.6, 0, 1) ** 0.8
    z = away * (260 + 560 * pick(f) + 330 * pick(g)) - 60
    p = np.stack((x, y, z), -1)
    n = unit(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
    i, k = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    # Woods in the folds, meadows higher up, fields of flowers here and there, and warm stone where it is steep.
    tint = lambda c, share, over: over * (1 - share[..., None]) + paint(c) * share[..., None]
    c = np.ones((rows, cols, 1)) * paint("#a8e04a")
    c = tint("#3fae5a", np.clip((0.52 - pick(g)) * 7, 0, 1), c)
    c = tint("#ffd84a", np.clip((pick(f) - 0.56) * 9, 0, 1), c)
    c = tint("#ff8ad0", np.clip((pick(t.clouds(700, 4, 903)) - 0.60) * 14, 0, 1), c)
    c = tint("#ff9a5c", np.clip((0.80 - n[..., 2]) * 8, 0, 1), c)
    b.add("Scrub", c.reshape(-1, 4), p.reshape(-1, 3), n.reshape(-1, 3), (p[..., :2] / 100).reshape(-1, 2), np.stack((i * cols + k, i * cols + k + 1, (i + 1) * cols + k + 1, (i + 1) * cols + k), -1).reshape(-1, 4))
    return b
