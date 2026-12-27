"""Pieces for the chess table and the ice cream seller."""
import numpy as np

from liman_build import WHITE, Build, dyed, paint

SQUARE = 6.0          # cm, of the chess board. AChessTable counts with the same numbers.
BOARD_TOP = 73.2      # cm above the ground


def chess_table():
    """A small old table with a board of weathered wood laid into its top. The white side faces -X, where the cat sits."""
    b = Build("SM_ChessTable")
    b.box("Wood", paint("#3a2a1d"), (64, 64, 3), (0, 0, 69), edge=1.0, grain="y")
    for s in (-1, 1):                                                        # the planks round the board
        b.box("Wood", paint("#55402c"), (5.8, 63.8, 0.7), (s * 29, 0, 72), edge=0.25, grain="y")
        b.box("Wood", paint("#4c3826"), (52, 5.8, 0.7), (0, s * 29, 72), edge=0.25, grain="x")
        for t in (-1, 1):
            b.lathe("Iron", paint("#57504a"), [(0.9, 0), (0.7, 0.35), (0, 0.5)], (s * 29, t * 29, 72.7), detail=10)
    b.box("Wood", paint("#24180f"), (52, 52, 0.8), (0, 0, 72), edge=0.2)
    for rank in range(8):
        for file in range(8):
            light = (rank + file) % 2 == 1
            b.box("Wood", paint("#8c745a" if light else "#4e3829"), (SQUARE - 0.08, SQUARE - 0.08, 0.4),
                  (-21 + rank * SQUARE, -21 + file * SQUARE, BOARD_TOP - 0.4), edge=0.06, grain="y" if light else "x")
    b.lathe("Wood", paint("#3f2c1c"), [(15, 0), (16, 2), (6, 5), (3.6, 12), (4.4, 30), (3.0, 48), (4.6, 62), (9, 69), (0, 69)], detail=16)
    b.solid((-32, -32, 66), (32, 32, BOARD_TOP))
    b.drum([(16, 0), (7, 5), (5, 69)])
    return b


def _foot(b, wide, high):
    """What every chessman stands on."""
    b.lathe("Horn", dyed(1.0), [(0, 0), (wide, 0), (wide, 0.6), (wide * 0.8, 1.0), (wide * 0.8, 1.3), (wide * 0.55, 1.8), (wide * 0.4, high), (0, high)], detail=20)


# Each must be known at a glance: by how tall it is, and by what is on top.
def chess_pawn():
    """Small and plain, with a round head."""
    b = Build("SM_ChessPawn")
    _foot(b, 1.8, 2.8)
    b.lathe("Horn", dyed(1.0), [(0, 2.5), (1.3, 2.7), (1.3, 3.1), (0.55, 3.4), (0.55, 3.7), (1.05, 4.0), (1.3, 4.7), (1.05, 5.4), (0.55, 5.8), (0, 5.9)], detail=18)
    return b


def chess_rook():
    """A tower: straight and broad, with four big teeth."""
    b = Build("SM_ChessRook")
    _foot(b, 2.4, 2.4)
    b.lathe("Horn", dyed(1.0), [(0, 2.0), (1.75, 2.2), (1.6, 6.0), (2.3, 6.5), (2.3, 7.4), (0, 7.4)], detail=20, sharp=30)
    for i in range(4):
        a = i * np.pi / 2 + np.pi / 4
        b.box("Horn", dyed(1.0), (1.2, 2.0, 1.6), (1.65 * np.cos(a), 1.65 * np.sin(a), 7.3), yaw=np.degrees(a), edge=0.15)
    return b


def chess_knight():
    """A horse's head, cut from one piece and set sideways on the board, so that the player sees its profile."""
    b = Build("SM_ChessKnight")
    _foot(b, 2.3, 2.4)
    head = [(-1.7, 2.2), (1.5, 2.2), (1.2, 3.8), (0.3, 5.3), (1.0, 5.7), (2.7, 4.9), (3.2, 6.0), (1.8, 7.6), (0.8, 8.5),
            (0.6, 10.2), (-0.3, 9.0), (-1.0, 9.9), (-1.5, 8.4), (-2.4, 6.6), (-2.3, 4.2)]
    b.plank("Horn", dyed(1.0), head, 1.9)
    for s in (-1, 1):
        b.lathe("Horn", dyed(0.15), [(0, 0), (0.45, 0.25), (0, 0.5)], (0.7, s * 0.95, 7.5), detail=8)
    return b


def chess_bishop():
    """Tall and slim, a pointed hat with a slash in it and a knob on top."""
    b = Build("SM_ChessBishop")
    _foot(b, 2.2, 3.2)
    b.lathe("Horn", dyed(1.0), [(0, 2.8), (1.6, 3.0), (1.6, 3.5), (0.65, 4.0), (0.6, 4.6), (1.5, 5.6), (1.7, 6.8), (1.2, 8.2), (0.35, 9.4), (0.35, 9.6), (0.75, 10.0), (0.75, 10.4), (0, 10.8)], detail=20)
    b.box("Horn", dyed(0.2), (3.4, 3.0, 0.4), (0.7, 0, 7.2), pitch=45, edge=0.05)
    return b


def chess_queen():
    """Tall, with a wide crown of points that each end in a ball."""
    b = Build("SM_ChessQueen")
    _foot(b, 2.6, 3.8)
    b.lathe("Horn", dyed(1.0), [(0, 3.4), (1.7, 3.6), (1.7, 4.1), (0.85, 4.6), (0.9, 7.8), (1.5, 8.3), (1.1, 8.7), (2.0, 10.6), (0.9, 10.3), (0.5, 11.0), (0.75, 11.5), (0, 12.0)], detail=20)
    for i in range(6):
        a = i * np.pi / 3
        b.lathe("Horn", dyed(1.0), [(0, 0), (0.55, 0.3), (0.55, 0.8), (0, 1.1)], (2.0 * np.cos(a), 2.0 * np.sin(a), 10.3), detail=8)
    return b


def chess_king():
    """The tallest, with a large cross."""
    b = Build("SM_ChessKing")
    _foot(b, 2.7, 4.0)
    b.lathe("Horn", dyed(1.0), [(0, 3.6), (1.8, 3.8), (1.8, 4.3), (0.95, 4.8), (1.0, 8.2), (1.6, 8.7), (1.2, 9.1), (1.8, 10.8), (0.7, 11.3), (0, 11.4)], detail=20)
    b.box("Horn", dyed(1.0), (0.9, 0.9, 3.6), (0, 0, 11.1), edge=0.15)
    b.box("Horn", dyed(1.0), (0.9, 3.2, 0.9), (0, 0, 12.7), edge=0.15)
    return b


def board_mark():
    """A thin ring that lies on a square: the one that is chosen, and where it may go."""
    b = Build("SM_BoardMark")
    for s in (-1, 1):
        b.box("Glow", dyed(1.0), (SQUARE - 0.3, 0.5, 0.15), (0, s * (SQUARE / 2 - 0.4), 0), edge=0.02)
        b.box("Glow", dyed(1.0), (0.5, SQUARE - 1.3, 0.15), (s * (SQUARE / 2 - 0.4), 0, 0), edge=0.02)
    return b


def ice_paddle():
    """The long steel paddle of a dondurma seller. Its hand is at the origin, its end along +X."""
    b = Build("SM_IcePaddle")
    b.tube("Iron", "#d9d9d4", [(-12, 0, 0), (78, 0, 0)], 0.9, 8)
    b.tube("Wood", paint("#7a4a2a"), [(-14, 0, 0), (4, 0, 0)], 1.8, 12)
    b.box("Brass", "#d2d2cc", (12, 5, 0.5), (83, 0, -0.25), edge=0.2)
    return b


def ice_cone():
    """A cone with a scoop on it. Its tip is at the origin."""
    b = Build("SM_IceCone")
    b.lathe("Sand", "#c98f4e", [(0, 0), (3.4, 11), (3.0, 11), (0, 1.6)], detail=14)
    b.lathe("Fruit", "#f4ead2", [(0, 9), (3.6, 11), (4.0, 13), (3.0, 16), (1.6, 17.8), (0, 18.2)], detail=16)
    return b


def sea_bream():
    """A sea bream, 22 cm long, facing +X, with the middle of it at the origin."""
    b = Build("SM_SeaBream")
    body = [(0, -8), (1.2, -7), (2.6, -4), (4.0, 0), (3.8, 3), (2.8, 6), (1.4, 8), (0, 9)]
    b.lathe("Enamel", paint("#c3d0d8"), body, pitch=-90, detail=16, squash=(1, 0.38))
    b.plank("Enamel", "#46545e", [(-7, 0), (-12.5, 3.6), (-11, 0), (-12.5, -3.6)], 0.35)     # tail
    b.plank("Enamel", "#46545e", [(-4, 3.2), (1, 5.8), (3.5, 3.4)], 0.3)                      # back fin
    for s in (-1, 1):
        b.lathe("Enamel", "#14181c", [(0, 0), (0.55, 0.3), (0, 0.7)], (5.6, s * 0.95, 0.5), detail=8)   # eye
        b.lathe("Enamel", "#2a3238", [(0, 0), (0.9, 0.2), (0, 0.4)], (2.6, s * 1.4, 1.0), detail=8)     # the dark spot behind the gill
    return b


# The lighthouse on the island. A cat goes in at the door, which faces +X, and up the stair to the gallery.
FLOOR = 720.0             # cm, the gallery floor
STEP, TURN = 12.0, 9.0    # cm and degrees from one step to the next
INSIDE, OUTSIDE = 230.0, 260.0


def _ring(b, slot, color, radius, angle, thick, z0, z1, wide, edge=0.3):
    """One part of a round wall, at an angle."""
    a = np.radians(angle)
    b.box(slot, color, (thick, wide, z1 - z0), (radius * np.cos(a), radius * np.sin(a), z0), yaw=angle, edge=edge, solid=True)


def lighthouse_tower():
    b = Build("SM_LighthouseTower")
    white, red, stone = paint("#eee6d6"), paint("#b5473a"), paint("#9c8f7e")
    wide = 2 * OUTSIDE * np.tan(np.radians(9)) + 0.5
    for i in range(20):
        angle = i * 18.0
        openings = [(0, 190)] if i == 0 else [(250, 340)] if i == 5 else [(470, 560)] if i == 13 else []
        low = 0.0
        for band in range(5):
            high = (band + 1) * FLOOR / 5 - (1.0 if band == 4 else 0.0)   # just under the gallery floor
            z = band * FLOOR / 5
            color = white if band % 2 == 0 else red
            for open_low, open_high in openings:
                if open_low < high and open_high > z:
                    if open_low > z:
                        _ring(b, "Trim", color, (INSIDE + OUTSIDE) / 2, angle, OUTSIDE - INSIDE, z, open_low, wide)
                    z = max(z, open_high)
            if z < high:
                _ring(b, "Trim", color, (INSIDE + OUTSIDE) / 2, angle, OUTSIDE - INSIDE, z, high, wide)
    # The floor inside, and the stair round a column.
    b.lathe("Rubble", stone, [(0, 0.6), (INSIDE, 0.6)], detail=40)
    b.lathe("Trim", white, [(55, 0), (55, FLOOR - 16), (0, FLOOR - 16)], detail=20)
    b.drum([(55, 0), (55, FLOOR - 16)], detail=12)
    count = int(FLOOR / STEP)
    for i in range(count):
        a = 30.0 + i * TURN
        top = (i + 1) * STEP
        r = np.radians(a)
        b.box("Wood", paint("#8a6a45"), (178, 38, 14), (141 * np.cos(r), 141 * np.sin(r), top - 14), yaw=a, edge=0.4, solid=True)
    landing = 30.0 + count * TURN                                   # 210 degrees
    r = np.radians(landing + 2)
    b.box("Wood", paint("#8a6a45"), (178, 46, 14), (141 * np.cos(r), 141 * np.sin(r), FLOOR - 14), yaw=landing + 2, edge=0.4, solid=True)
    # The gallery: a floor with a gap where the stair comes up.
    for i in range(20):
        angle = i * 18.0
        if 130 < angle < 205:
            continue
        _ring(b, "Rubble", stone, 185, angle, 260, FLOOR - 16 - 0.2 * (i % 2), FLOOR - 0.2 * (i % 2), 2 * 315 * np.tan(np.radians(9)))
    for i in range(24):
        a = np.radians(i * 15.0)
        b.box("Iron", paint("#33383d"), (3, 3, 45), (308 * np.cos(a), 308 * np.sin(a), FLOOR), edge=0.3)
        _ring(b, "Iron", paint("#33383d"), 308, i * 15.0 + 7.5, 4, FLOOR + 45, FLOOR + 49, 2 * 308 * np.tan(np.radians(7.5)) + 1)
    # The lamp room: posts, the lamp and a roof.
    for i in range(6):
        a = np.radians(i * 60.0 + 30)
        b.box("Iron", paint("#33383d"), (8, 8, 230), (105 * np.cos(a), 105 * np.sin(a), FLOOR), edge=0.5, solid=True)
    b.lathe("Iron", paint("#33383d"), [(36, FLOOR), (30, FLOOR + 70), (0, FLOOR + 70)], detail=16)
    b.drum([(36, FLOOR), (30, FLOOR + 70)], detail=10)
    b.lathe("Glow", paint("#ffe2a0"), [(0, FLOOR + 70), (26, FLOOR + 80), (30, FLOOR + 130), (18, FLOOR + 160), (0, FLOOR + 165)], detail=20)
    b.lathe("Trim", red, [(150, FLOOR + 228), (140, FLOOR + 240), (60, FLOOR + 320), (8, FLOOR + 350), (0, FLOOR + 370)], detail=28)
    b.drum([(140, FLOOR + 228), (60, FLOOR + 320)], detail=12)
    return b


def island():
    """Rock with a flat top, and a shore that a swimming cat can walk up. The origin is on the water."""
    b = Build("SM_Island")
    shape = [(1230, -380), (1150, -60), (1050, -8), (940, 50), (500, 57), (0, 58)]
    b.lathe("Rubble", paint("#b7a180"), shape, detail=36, sharp=50)
    b.drum(shape[:5] + [(10, 58)], detail=24)
    return b


# The mountain behind the town. A ledge winds twice round it up to the flat top; between the turns it is too steep to
# climb. A hole at its foot is the way into the tunnel. The origin is in the middle, at the level of the ground around it.
TOP = 2400.0                     # cm
TUNNEL = 135.0                   # degrees: which side the hidden way in is on
LEDGE = 210.0                    # cm, half the width of the path


def path_at(s):
    """Where the middle of the path is, a share s of the way up: angle in radians, radius and height."""
    return np.pi + 4 * np.pi * s, 2800.0 - 2300.0 * s, TOP * s


def mountain_height(x, y):
    r, angle = np.hypot(x, y), np.arctan2(y, x)
    first = ((angle - np.pi) % (2 * np.pi)) / (4 * np.pi)
    (_, r0, h0), (_, r1, h1) = path_at(first), path_at(first + 0.5)
    inner = r1 - LEDGE
    radii = [0.0, max(inner - (TOP - h1) / 1.7, 1.0), inner, r1 + LEDGE, r0 - LEDGE, r0 + LEDGE, r0 + LEDGE + h0 / 1.7 + 1.0]
    heights = [TOP, TOP, h1, h1, h0, h0, -3.0]
    radii = np.maximum.accumulate(radii)
    return float(np.interp(r, radii, heights))


def mountain():
    b = Build("SM_Mountain")
    step = 50.0
    at = np.arange(-3900.0, 3901.0, step)
    gx, gy = np.meshgrid(at, at, indexing="ij")
    z = np.vectorize(mountain_height)(gx, gy)
    # Rock that is broken up everywhere but on the path and on top, which stay level.
    r, angle = np.hypot(gx, gy), np.arctan2(gy, gx)
    first = ((angle - np.pi) % (2 * np.pi)) / (4 * np.pi)
    off = np.full_like(r, np.inf)
    for turn in (0.0, 0.5):
        off = np.minimum(off, np.abs(r - path_at(first + turn)[1]) - LEDGE)
    rough = np.clip((off - 40.0) / 160.0, 0.0, 1.0) * np.clip(z / 150.0, 0.0, 1.0) * np.clip((TOP - z) / 150.0, 0.0, 1.0)
    crags = (np.sin(gx * 0.011 + 2.0 * np.sin(gy * 0.007)) * np.sin(gy * 0.013 + 2.0 * np.sin(gx * 0.005))
             + 0.5 * np.sin(gx * 0.029 + gy * 0.021) * np.sin(gy * 0.034 - gx * 0.017))
    z += 95.0 * rough * crags
    p = np.stack((gx, gy, z), -1)
    n = np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    index = np.arange(z.size).reshape(z.shape)
    faces = np.stack((index[:-1, :-1], index[1:, :-1], index[1:, 1:], index[:-1, 1:]), -1).reshape(-1, 4)
    flat = p.reshape(-1, 3)[faces]
    keep = flat[:, :, 2].max(1) > -2.0
    # The way in.
    t = np.radians(TUNNEL)
    middle = flat.mean(1)
    along = middle[:, 0] * np.cos(t) + middle[:, 1] * np.sin(t)
    across = np.abs(-middle[:, 0] * np.sin(t) + middle[:, 1] * np.cos(t))
    keep &= ~((along > 600) & (across < 160) & (flat[:, :, 2].min(1) < 325))
    faces = faces[keep]
    steep = n.reshape(-1, 3)[:, 2] < 0.75
    color = np.where(steep[:, None], paint("#8b877e"), paint("#b8ac94"))
    color = np.where((p.reshape(-1, 3)[:, 2] > TOP - 20)[:, None], paint("#8a9a54"), color)
    uv = np.stack((p[..., 0] + p[..., 2], p[..., 1] + p[..., 2]), -1).reshape(-1, 2) / 100
    b.add("Rubble", color, p.reshape(-1, 3), n.reshape(-1, 3), uv, faces)
    # The tunnel from the hole to the middle.
    stone = paint("#6f6254")
    for side, size, up in ((-135, (2000, 50, 300), 0), (135, (2000, 50, 300), 0), (0, (2000, 320, 40), 300)):
        here = (1650 * np.cos(t) - side * np.sin(t), 1650 * np.sin(t) + side * np.cos(t), up)
        b.box("Rubble", stone, size, here, yaw=TUNNEL, edge=1.0, solid=True)
    return b


def footbridge():
    """Over the river, along Y, in steps a cat can take."""
    b = Build("SM_Footbridge")
    wood, dark = paint("#9a7448"), paint("#5d452c")
    count, long = 14, 50.0
    for i in range(count):
        y = (i - (count - 1) / 2) * long
        top = 8.0 * min(i + 1, count - i)
        b.box("Wood", wood, (190, long + 1, 9), (0, y, top - 9), edge=0.6, grain="x", solid=True)
        for x in (-90, 90):
            b.box("Wood", dark, (8, 8, 55), (x, y, top - 4), edge=0.8)
            b.box("Wood", dark, (7, long + 2, 6), (x, y, top + 50), edge=0.8)
            b.solid((x - 4, y - long / 2, top - 4), (x + 4, y + long / 2, top + 56))
    for x in (-70, 70):
        for y in (-260, 0, 260):
            b.box("Wood", dark, (16, 16, 150), (x, y, -100), edge=1.5, solid=True)
    return b


# The same numbers as in Tools/build_harbor.py: where the old town ends, to the south and inland, and where the river runs.
EDGE, SOUTH, FAR, RIVER = 6000.0, 11200.0, 15900.0, (-6750.0, -6250.0)


def _cover(b, slot, color, x0, x1, y0, y1, height, lift):
    """A sheet over a piece of ground, with a texture that is as large everywhere."""
    x = np.linspace(x0, x1, int((x1 - x0) / 100) + 2)
    y = np.linspace(y0, y1, int((y1 - y0) / 100) + 2)
    gx, gy = np.meshgrid(x, y, indexing="ij")
    p = np.stack((gx, gy, height(gx, gy) + lift), -1)
    n = np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    index = np.arange(gx.size).reshape(gx.shape)
    faces = np.stack((index[:-1, :-1], index[1:, :-1], index[1:, 1:], index[:-1, 1:]), -1).reshape(-1, 4)
    shade = 1.0 + 0.16 * np.sin(gx * 0.0047 + np.sin(gy * 0.0031) * 2) * np.sin(gy * 0.0053 + np.sin(gx * 0.0029) * 2)
    colors = paint(color) * np.stack((shade, shade, shade, np.ones_like(shade)), -1)
    b.add(slot, colors.reshape(-1, 4), p.reshape(-1, 3), n.reshape(-1, 3), (p[..., :2] / 100).reshape(-1, 2), faces)


def beach():
    """Sand from behind the beach down into the sea. In world places."""
    b = Build("SM_Beach")
    _cover(b, "Sand", "#d8c9a4", -2100.0, -800.0, -SOUTH, RIVER[0], lambda x, y: (x + 800.0) * 170.0 / 1300.0, 1.5)
    _cover(b, "Sand", "#d8c9a4", -800.0, 1800.0, -SOUTH, RIVER[0], lambda x, y: x * 0.0, 1.5)
    return b


def meadow():
    """Dry grass over the land behind the town, at the height of the terrace. In world places, with z from the terrace."""
    b = Build("SM_Meadow")
    low, high = RIVER
    for x0, x1, y0, y1 in ((1800.0, FAR, -SOUTH, low), (EDGE, FAR, high, EDGE), (9500.0, FAR, EDGE, 7300.0), (9500.0, FAR, low, high), (FAR, HIGHWAY + 800, -SOUTH, 24000.0)):
        _cover(b, "Scrub", "#c7c585", x0, x1, y0, y1, lambda x, y: x * 0.0, 1.5)
    return b


def _triangle(b, slot, color, a, c, d):
    """A thin sheet with three corners, seen from both sides."""
    p = np.array((a, c, d), float)
    n = np.cross(p[1] - p[0], p[2] - p[0])
    n /= np.linalg.norm(n)
    for side in (1.0, -1.0):
        b.add(slot, color, p + n * side * 0.15, np.tile(n * side, (3, 1)), p[:, :2] / 100, [[0, 1, 2]])


def _tube(b, slot, color, a, c, thick):
    """A square rod from one point to another."""
    a, c = np.array(a, float), np.array(c, float)
    along = (c - a) / np.linalg.norm(c - a)
    u = np.cross(along, (0.0, 0.0, 1.0) if abs(along[2]) < 0.9 else (1.0, 0.0, 0.0))
    u /= np.linalg.norm(u)
    v = np.cross(along, u)
    ring = [(u + v), (v - u), (-u - v), (u - v)]
    for i in range(4):
        j = (i + 1) % 4
        p = np.array((a + ring[i] * thick / 2, a + ring[j] * thick / 2, c + ring[j] * thick / 2, c + ring[i] * thick / 2))
        n = ring[i] + ring[j]
        b.add(slot, color, p, np.tile(n / np.linalg.norm(n), (4, 1)), p[:, :2] / 100, [[0, 1, 2, 3]])


def hang_glider():
    """A bright delta wing on a frame. The origin is where the one who hangs under it is."""
    b = Build("SM_HangGlider")
    cloth = ("#e8504a", "#f2a33c", "#f4dc5a", "#3fa9a0")
    lead = lambda y: np.array((110.0 - abs(y) * 0.77, y, 82.0 - abs(y) * 0.04))
    trail = lambda y: np.array((-55.0 - abs(y) * 0.14, y, 74.0 - abs(y) * 0.02))
    ys = np.linspace(-260.0, 260.0, 9)
    for i, (y0, y1) in enumerate(zip(ys[:-1], ys[1:])):
        color = paint(cloth[min(i, 7 - i)])
        _triangle(b, "Cloth", color, lead(y0), lead(y1), trail(y1))
        _triangle(b, "Cloth", color, lead(y0), trail(y1), trail(y0))
    metal = paint("#9aa0a6")
    for tip in (-260.0, 260.0):
        _tube(b, "Iron", metal, lead(0.0), lead(tip), 5.0)
    _tube(b, "Iron", metal, (112.0, 0.0, 82.0), (-62.0, 0.0, 74.0), 5.0)
    top = (15.0, 0.0, 77.0)
    for y in (-48.0, 48.0):
        _tube(b, "Iron", metal, top, (40.0, y, -36.0), 4.0)
    _tube(b, "Iron", metal, (40.0, -52.0, -36.0), (40.0, 52.0, -36.0), 4.5)
    for y in (-9.0, 9.0):                                                # the straps one hangs in
        _tube(b, "Iron", paint("#3a3a3a"), top, (-15.0, y, 8.0), 1.6)
    return b


def feather():
    """A long white and gold feather, standing on its quill."""
    b = Build("SM_Feather")
    steps = 12
    z = np.linspace(-34.0, 36.0, steps + 1)
    bend = lambda h: 7.0 * ((h + 34.0) / 70.0) ** 2
    wide = lambda h: 14.0 * max(np.sin(np.pi * np.clip((h + 22.0) / 58.0, 0.0, 1.0)), 0.0) ** 0.6
    for i in range(steps):
        a, c = (bend(z[i]), 0.0, z[i]), (bend(z[i + 1]), 0.0, z[i + 1])
        color = paint("#fff6dc") if z[i] < 14.0 else paint("#f0b43c")
        for side in (-1.0, 1.0):
            out0 = (bend(z[i]), side * wide(z[i]), z[i] + 4.0)
            out1 = (bend(z[i + 1]), side * wide(z[i + 1]), z[i + 1] + 4.0)
            if wide(z[i]) > 0.1 or wide(z[i + 1]) > 0.1:
                _triangle(b, "Tea", color, a, c, out1)
                _triangle(b, "Tea", color, a, out1, out0)
        _tube(b, "Tea", paint("#b98a4a"), a, c, 1.6)
    return b


def _egg(b, slot, color, middle, radii, around=14, rows=8):
    """A rounded body."""
    theta, phi = np.meshgrid(np.linspace(0.02, np.pi - 0.02, rows), np.linspace(0.0, 2 * np.pi, around), indexing="ij")
    n = np.stack((np.cos(theta), np.sin(theta) * np.cos(phi), np.sin(theta) * np.sin(phi)), -1).reshape(-1, 3)
    p = n * np.array(radii) + np.array(middle)
    index = np.arange(rows * around).reshape(rows, around)
    faces = np.stack((index[:-1, :-1], index[1:, :-1], index[1:, 1:], index[:-1, 1:]), -1).reshape(-1, 4)
    normals = n / np.array(radii)
    b.add(slot, color, p, normals / np.linalg.norm(normals, axis=1, keepdims=True), p[:, :2] / 100, faces)


def gull():
    """A herring gull without its wings, looking along +X. It stands on its feet at the origin."""
    b = Build("SM_Gull")
    white, grey = paint("#f4f2ec"), paint("#9aa3ad")
    for y in (-2.6, 2.6):
        _tube(b, "Tea", paint("#e8a23c"), (0.0, y, 0.0), (0.0, y, 7.0), 1.1)
        _triangle(b, "Tea", paint("#e8a23c"), (-1.0, y, 0.4), (4.0, y - 2.0, 0.4), (4.0, y + 2.0, 0.4))
    _egg(b, "Tea", white, (-1.0, 0.0, 11.0), (11.0, 5.6, 5.6))
    _tube(b, "Tea", white, (6.0, 0.0, 13.0), (10.0, 0.0, 18.0), 4.4)
    b.box("Tea", white, (6.5, 5.6, 5.4), (11.5, 0.0, 16.0), edge=2.2)
    _tube(b, "Tea", paint("#f0b23c"), (14.4, 0.0, 18.6), (20.0, 0.0, 17.4), 1.7)
    for y in (-2.9, 2.9):
        b.box("Tea", paint("#20201c"), (1.1, 0.5, 1.1), (12.8, y, 19.4), edge=0.2)
    _triangle(b, "Tea", grey, (-10.0, -3.5, 13.0), (-10.0, 3.5, 13.0), (-19.0, 0.0, 14.0))
    return b


def gull_wing():
    """The left wing, spread towards -Y from the shoulder, which is the origin."""
    b = Build("SM_GullWing")
    grey, black = paint("#9aa3ad"), paint("#2a2a2e")
    root_front, root_back = (6.0, 0.0, 0.0), (-6.0, 0.0, 0.0)
    elbow_front, elbow_back = (7.0, -18.0, 0.0), (-6.0, -18.0, 0.0)
    tip_front, tip_back, point = (1.0, -34.0, 0.0), (-6.0, -32.0, 0.0), (-6.0, -44.0, 0.0)
    for a, c, d, color in ((root_front, elbow_front, elbow_back, grey), (root_front, elbow_back, root_back, grey), (elbow_front, tip_front, tip_back, grey),
                           (elbow_front, tip_back, elbow_back, grey), (tip_front, point, tip_back, black)):
        _triangle(b, "Tea", color, a, c, d)
    return b


def towel():
    """A striped towel on the sand, long along X."""
    b = Build("SM_Towel")
    for i in range(7):
        color = paint("#f3efe4" if i % 2 else "#d9564a")
        b.box("Cloth", color, (210.0 / 7, 92.0, 1.6), (-90.0 + i * 30.0, 0.0, 0.0), edge=0.3)
    return b


def tram():
    """A small open tram, red below and cream above. Long along X; the origin is on the ground under its middle."""
    b = Build("SM_Tram")
    red, cream, wood, iron = paint("#c0392e"), paint("#f1e6c8"), paint("#8a5c34"), paint("#3a3a3e")
    for x in (-130, 130):
        for y in (-62, 62):
            _egg(b, "Iron", iron, (x, y, 17.0), (17.0, 5.0, 17.0))
        b.box("Iron", iron, (14, 130, 7), (x, 0, 14), edge=1.0)
    b.box("Wood", wood, (400, 164, 10), (0, 0, 28), edge=1.5, grain="x")
    for y in (-80, 80):                                                   # low sides, with a way in in the middle of each
        for x in (-128, 128):
            b.box("Wood", red, (144, 6, 46), (x, y, 38), edge=1.5, own=True)
            b.box("Wood", cream, (148, 9, 5), (x, y, 84), edge=1.0)
    for x in (-199, 199):                                                 # the ends
        b.box("Wood", red, (6, 160, 62), (x, 0, 38), edge=1.5, own=True)
        b.box("Wood", cream, (9, 164, 5), (x, 0, 100), edge=1.0)
        _egg(b, "Tea", paint("#ffe9a0"), (x * 1.02, 0.0, 74.0), (4.0, 9.0, 9.0))
    for x in (-194, -58, 58, 194):
        for y in (-77, 77):
            b.box("Iron", iron, (6, 6, 168), (x, y, 38), edge=0.8)
    b.box("Wood", cream, (424, 186, 12), (0, 0, 206), edge=4.0)
    b.box("Wood", red, (300, 130, 14), (0, 0, 218), edge=6.0)
    for x in (-130, -20, 110):                                            # benches
        b.box("Wood", wood, (34, 130, 6), (x, 0, 62), edge=1.0)
        b.box("Wood", wood, (6, 130, 34), (x - 17, 0, 68), edge=1.0)
        for y in (-55, 55):
            b.box("Iron", iron, (26, 6, 26), (x, y, 36), edge=0.6)
    _tube(b, "Iron", iron, (-60.0, 0.0, 232.0), (10.0, 0.0, 290.0), 3.0)  # the pole to the wire
    return b


def open_house():
    """A one-room house one can get into: a window in the front stands open. The front is towards -Y, the origin in the
    middle of the floor. The sill is 92 cm up, a jump from the crate outside and from the bed inside."""
    b = Build("SM_OpenHouse")
    wall, inside, wood, tile = paint("#e8d3ae"), paint("#efe6d2"), paint("#8a5c34"), paint("#b8553a")
    green, iron = paint("#3f7f6f"), paint("#3a3a3e")

    def block(slot, color, x0, x1, y0, y1, z0, z1, solid=True, edge=0.8):
        b.box(slot, color, (x1 - x0, y1 - y0, z1 - z0), ((x0 + x1) / 2, (y0 + y1) / 2, z0), edge=edge, solid=solid, own=False)

    block("Wood", wood, -290, 290, -240, 240, 0, 2)                                    # the floor
    block("Plaster", wall, -300, 300, 230, 250, 0, 300)                                # the back
    for x0, x1 in ((-300, -280), (280, 300)):
        block("Plaster", wall, x0, x1, -230, 230, 0, 300)
    for x0, x1, z0, z1 in ((-300, -55, 0, 300), (55, 300, 0, 300), (-55, 55, 0, 86), (-55, 55, 200, 300)):
        block("Plaster", wall, x0, x1, -250, -230, z0, z1)                             # the front, round the window
    block("Wood", wood, -62, 62, -274, -212, 86, 92)                                   # the sill, wide enough to stand on
    for x in (-58, 58):
        block("Wood", green, x - 3, x + 3, -253, -227, 92, 200, solid=False)
    block("Wood", green, -61, 61, -253, -227, 200, 207, solid=False)
    for x0, x1 in ((-118, -62), (62, 118)):                                            # the shutters, folded back
        block("Wood", green, x0, x1, -256, -251, 92, 200)
        for z in range(102, 195, 13):
            block("Wood", green, x0 + 6, x1 - 6, -259, -256, z, z + 6, solid=False, edge=0.3)
    block("Wood", green, 150, 240, -255, -250, 0, 205)                                 # the door, shut
    block("Iron", iron, 222, 230, -261, -255, 98, 106, solid=False)
    block("Wood", wood, -310, 310, -260, 260, 300, 312)                                # the ceiling
    eaves = [(-330.0, -280.0, 312.0), (330.0, -280.0, 312.0), (330.0, 280.0, 312.0), (-330.0, 280.0, 312.0)]
    ridge = [(-120.0, 0.0, 430.0), (120.0, 0.0, 430.0)]
    b.hull(eaves + ridge)
    for corners in ((eaves[0], eaves[1], ridge[1], ridge[0]), (eaves[2], eaves[3], ridge[0], ridge[1])):
        _triangle(b, "Clay", tile, corners[0], corners[1], corners[2])
        _triangle(b, "Clay", tile, corners[0], corners[2], corners[3])
    _triangle(b, "Clay", tile, eaves[1], eaves[2], ridge[1])
    _triangle(b, "Clay", tile, eaves[3], eaves[0], ridge[0])

    # The room: a bed under the back wall, a table with two cups, a rug and a shelf.
    block("Wood", wood, -270, -40, 80, 225, 2, 28)
    block("Cloth", paint("#f2efe6"), -268, -42, 82, 223, 28, 46, edge=5)
    block("Cloth", paint("#c9584c"), -200, -40, 80, 225, 40, 50, solid=False, edge=4)
    block("Cloth", paint("#fbf8f0"), -262, -212, 105, 200, 44, 58, edge=6)
    for x in (105, 195):
        for y in (80, 160):
            block("Wood", wood, x - 4, x + 4, y - 4, y + 4, 2, 62, solid=False)
    block("Wood", wood, 95, 205, 70, 170, 62, 68)
    for x, y, color in ((125, 100, "#3f7fae"), (170, 135, "#d9a23c")):
        block("Enamel", paint(color), x - 5, x + 5, y - 5, y + 5, 68, 80, solid=False, edge=2)
    for i, color in enumerate(("#8c3b32", "#d8b36a", "#35605a", "#d8b36a", "#8c3b32")):
        inset = i * 14
        block("Cloth", paint(color), -140 + inset, 140 - inset, -150 + inset * 0.6, 50 - inset * 0.6, 2, 2.6 + i * 0.3, solid=False, edge=0.2)
    block("Wood", wood, 274, 280, -60, 120, 170, 176, solid=False)
    for i, color in enumerate(("#a8382c", "#2f6d8c", "#dcae4e", "#4c7a5a")):
        block("Cloth", paint(color), 262, 276, -40 + i * 16, -28 + i * 16, 176, 204 + (i % 2) * 6, solid=False, edge=0.8)
    return b


def club_room():
    """A round room inside the mountain: a floor of colored squares, the decks and two towers of loudspeakers. The way in
    is at 135 degrees. The origin is in the middle of the floor."""
    b = Build("SM_ClubRoom")
    dark, black, chrome = paint("#2a2033"), paint("#17151c"), paint("#c9cdd6")
    squares = [paint(c) for c in ("#5a1f57", "#1f3f6e", "#1f5e52", "#6e4a1f")]
    b.box("Wood", black, (1360, 1360, 8), (0, 0, -7), edge=1.0, solid=False, own=False)
    for i in range(-5, 5):
        for j in range(-5, 5):
            x, y = (i + 0.5) * 100, (j + 0.5) * 100
            if np.hypot(x, y) < 520:
                b.box("Enamel", squares[(i * 3 + j) % 4], (94, 94, 2), (x, y, 0.2), edge=0.4, own=False)
    for k in range(24):
        angle = 7.5 + 15.0 * k
        t = np.radians(angle)
        here = (668 * np.cos(t), 668 * np.sin(t))
        way = abs((angle - TUNNEL + 180) % 360 - 180) < 15
        low = 330 if way else 0                                            # over the way in, only the top of the wall
        b.box("Plaster", dark, (40, 178, 430 - low), (*here, low), yaw=angle, edge=1.0, solid=True, own=False)
    b.box("Plaster", black, (1360, 1360, 20), (0, 0, 430), edge=1.0, solid=True, own=False)

    def out(far, aside, up=0.0):
        """Across the floor from the way in."""
        t = np.radians(TUNNEL + 180)
        return (far * np.cos(t) - aside * np.sin(t), far * np.sin(t) + aside * np.cos(t), up)

    turn = TUNNEL + 180
    b.box("Wood", paint("#4a2a4e"), (90, 250, 62), out(400, 0), yaw=turn, edge=2.0, solid=True, own=False)
    b.box("Enamel", paint("#d83a8a"), (4, 240, 10), out(353, 0, 40), yaw=turn, edge=0.6, own=False)
    for aside in (-62, 62):
        b.box("Iron", black, (56, 76, 6), out(400, aside, 62), yaw=turn, edge=0.6, own=False)
        _egg(b, "Iron", chrome, out(400, aside, 69), (24.0, 24.0, 1.2), 18, 5)
    b.box("Iron", black, (40, 34, 8), out(400, 0, 62), yaw=turn, edge=0.6, own=False)
    b.box("Wood", black, (90, 130, 54), out(465, 0), yaw=turn, edge=2.0, solid=True, own=False)   # where the disc jockey sits
    for aside in (-250, 250):
        for i, size in enumerate((110, 90, 70)):
            up = sum((110, 90, 70)[:i])
            b.box("Wood", black, (80, size, size), out(420, aside, up), yaw=turn, edge=3.0, solid=True, own=False)
            _egg(b, "Iron", chrome, out(379, aside, up + size / 2), (2.0, size * 0.32, size * 0.32), 16, 6)
    _egg(b, "Iron", chrome, (0.0, 0.0, 368.0), (34.0, 34.0, 34.0), 18, 12)      # the mirror ball
    _tube(b, "Iron", black, (0.0, 0.0, 400.0), (0.0, 0.0, 430.0), 3.0)
    return b


def car():
    """A small open car, turquoise and cream, looking along +X. The origin is on the road under its middle."""
    b = Build("SM_Car")
    body, cream, black, chrome, red = paint("#2fa6a0"), paint("#f1e6c8"), paint("#1c1b1e"), paint("#cfd3da"), paint("#b8423a")
    for x in (-82, 82):
        for y in (-62, 62):
            _egg(b, "Iron", black, (x, y, 27.0), (27.0, 10.0, 27.0))
            _egg(b, "Iron", chrome, (x, y * 1.14, 27.0), (11.0, 3.0, 11.0))
    b.box("Wood", body, (236, 112, 20), (0, 0, 22), edge=6.0, own=False)
    b.box("Wood", body, (74, 120, 30), (84, 0, 38), edge=12.0, own=False)            # the bonnet
    b.box("Wood", body, (54, 120, 28), (-94, 0, 38), edge=12.0, own=False)           # the boot
    for y in (-55, 55):
        b.box("Wood", body, (122, 11, 26), (-7, y, 40), edge=4.0, own=False)
        b.box("Wood", cream, (240, 8, 5), (0, y * 1.09, 44), edge=1.5, own=False)
    for x in (-32, 24):                                                             # two rows of seats
        b.box("Cloth", red, (32, 92, 9), (x, 0, 40), edge=3.0, own=False)
        b.box("Cloth", red, (10, 92, 30), (x - 19, 0, 46), edge=4.0, own=False)
    _tube(b, "Iron", chrome, (52.0, -50.0, 66.0), (38.0, -50.0, 96.0), 3.5)
    _tube(b, "Iron", chrome, (52.0, 50.0, 66.0), (38.0, 50.0, 96.0), 3.5)
    _tube(b, "Iron", chrome, (38.0, -52.0, 96.0), (38.0, 52.0, 96.0), 3.5)          # the frame of the windscreen
    _tube(b, "Iron", black, (50.0, -26.0, 62.0), (40.0, -26.0, 76.0), 3.0)
    _egg(b, "Iron", black, (39.0, -26.0, 77.0), (3.0, 13.0, 13.0))                  # the wheel one steers with
    for y in (-42, 42):
        _egg(b, "Tea", paint("#fff0b0"), (121.0, y, 54.0), (5.0, 10.0, 10.0))
        _egg(b, "Tea", paint("#e0483a"), (-121.0, y, 52.0), (4.0, 7.0, 7.0))
    for x in (-124, 124):
        b.box("Iron", chrome, (9, 122, 9), (x, 0, 24), edge=3.0, own=False)
    return b


HIGHWAY = 16500.0                  # cm inland: the middle of the road, as in Tools/build_harbor.py


def highway():
    """The road to the city, in world places with z from the terrace."""
    b = Build("SM_Highway")
    _cover(b, "Rock", "#55545a", HIGHWAY - 520, HIGHWAY + 520, -SOUTH, 33000.0, lambda x, y: x * 0.0, 1.8)
    white, yellow = paint("#f0eee4"), paint("#e8c04a")
    for x in (-495.0, 495.0):
        b.box("Paint", white, (14, 33000 + SOUTH, 0.6), (HIGHWAY + x, (33000 - SOUTH) / 2, 1.8), edge=0.1, own=False)
    for y in np.arange(-SOUTH + 200, 32800, 700):
        b.box("Paint", yellow, (16, 300, 0.6), (HIGHWAY, y, 1.8), edge=0.1, own=False)
    return b


def _block(name, wide, deep, floors, wall, glass, roof):
    """A house of many floors, seen from the road: bands of windows round a box. The origin is in the middle of its foot."""
    b = Build(name)
    tall = floors * 300.0
    b.box("Plaster", paint(wall), (wide, deep, tall), (0, 0, 0), edge=3.0, solid=True, own=False)
    for floor in range(floors):
        z = floor * 300.0 + 100.0
        for i in range(int(wide // 260)):
            x = -wide / 2 + (i + 0.5) * wide / int(wide // 260)
            for y in (-deep / 2 - 1, deep / 2 + 1):
                b.box("Enamel", paint(glass), (130, 4, 150), (x, y, z), edge=0.3, own=False)
        for i in range(int(deep // 260)):
            y = -deep / 2 + (i + 0.5) * deep / int(deep // 260)
            for x in (-wide / 2 - 1, wide / 2 + 1):
                b.box("Enamel", paint(glass), (4, 130, 150), (x, y, z), edge=0.3, own=False)
    b.box("Plaster", paint(roof), (wide + 60, deep + 60, 40), (0, 0, tall), edge=4.0, solid=True, own=False)
    b.box("Plaster", paint(wall), (wide * 0.3, deep * 0.3, 160), (wide * 0.15, 0, tall + 40), edge=4.0, solid=True, own=False)
    return b


def city_low():
    return _block("SM_CityLow", 900, 800, 4, "#e7c9a0", "#3d6f8f", "#b8553a")


def city_mid():
    return _block("SM_CityMid", 800, 800, 7, "#d9dde2", "#2f5f86", "#8a8f98")


def city_tall():
    return _block("SM_CityTall", 700, 700, 12, "#f0e8da", "#2b7d92", "#c9a24a")


PIECES = {"ChessTable": chess_table, "ChessPawn": chess_pawn, "ChessKnight": chess_knight, "ChessBishop": chess_bishop, "ChessRook": chess_rook,
          "ChessQueen": chess_queen, "ChessKing": chess_king, "BoardMark": board_mark, "IcePaddle": ice_paddle, "IceCone": ice_cone, "SeaBream": sea_bream,
          "LighthouseTower": lighthouse_tower, "Island": island,
          "Mountain": mountain, "Footbridge": footbridge,
          "Beach": beach, "Meadow": meadow,
          "HangGlider": hang_glider, "Feather": feather,
          "Gull": gull, "GullWing": gull_wing, "Towel": towel,
          "Tram": tram,
          "OpenHouse": open_house,
          "ClubRoom": club_room,
          "Car": car, "Highway": highway, "CityLow": city_low, "CityMid": city_mid, "CityTall": city_tall}
