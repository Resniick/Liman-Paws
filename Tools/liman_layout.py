"""Where the long things run: the tram, and later the road and the coast. Blender and Unreal both read this, so it is plain Python.

All places are in cm, in the world: X inland, Y north along the shore, Z up.
"""
import math

TERRACE = 300


def smooth(corners, radius, step=150.0):
    """A line through corners, with every bend rounded. Points are about `step` apart. Corners may have a third number, which is blended along the way.
    `radius` is one number or one for each corner."""
    radii = [float(radius)] * len(corners) if isinstance(radius, (int, float)) else list(radius)
    flat = [tuple(map(float, c[:2])) for c in corners]
    line = [flat[0]]
    for i in range(1, len(flat) - 1):
        (ax, ay), (bx, by), (cx, cy) = flat[i - 1], flat[i], flat[i + 1]
        ux, uy, vx, vy = ax - bx, ay - by, cx - bx, cy - by
        lu, lv = math.hypot(ux, uy), math.hypot(vx, vy)
        ux, uy, vx, vy = ux / lu, uy / lu, vx / lv, vy / lv
        angle = math.acos(max(-1.0, min(1.0, ux * vx + uy * vy)))     # between the two arms
        turn = math.pi - angle
        if turn < 0.01:
            line.append((bx, by))
            continue
        cut = min(radii[i] * math.tan(turn / 2), lu * 0.499, lv * 0.499)
        r = cut / math.tan(turn / 2)
        side = 1.0 if ux * vy - uy * vx < 0 else -1.0                 # which way it bends
        start = (bx + ux * cut, by + uy * cut)
        ox, oy = start[0] + uy * side * r, start[1] - ux * side * r
        first = math.atan2(start[1] - oy, start[0] - ox)
        count = max(2, int(math.ceil(turn * r / step)), int(math.ceil(math.degrees(turn) / 8)))  # no more than 8 degrees at a time
        for k in range(count + 1):
            a = first + side * turn * k / count
            line.append((ox + r * math.cos(a), oy + r * math.sin(a)))
    line.append(flat[-1])
    made = [line[0]]
    for a, b in zip(line, line[1:]):
        long = math.hypot(b[0] - a[0], b[1] - a[1])
        if long < 1.0:
            continue
        count = max(1, int(round(long / step)))
        made += [(a[0] + (b[0] - a[0]) * k / count, a[1] + (b[1] - a[1]) * k / count) for k in range(1, count + 1)]
    return made


def nearest(line, x, y):
    """How far a place is from a line, and how far along it that is."""
    best, along, walked = 1e18, 0.0, 0.0
    for (x0, y0), (x1, y1) in zip(line, line[1:]):
        dx, dy = x1 - x0, y1 - y0
        long = math.hypot(dx, dy)
        t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / (long * long)))
        far = math.hypot(x - x0 - dx * t, y - y0 - dy * t)
        if far < best:
            best, along = far, walked + long * t
        walked += long
    return best, along


def index_at(line, x, y):
    """The point of a line that is nearest to a place."""
    return min(range(len(line)), key=lambda i: math.hypot(line[i][0] - x, line[i][1] - y))


# ---- The tram: from the beach over the river, past the tea garden to the square, and out of town through the gap in the houses.
TRAM_CORNERS = [(1950, -7700), (4200, -7700), (4200, -800), (4450, 720), (6190, 720), (6190, 2150)]
TRAM_RADII = [0, 800, 900, 700, 430, 0]
TRAM_STOPS = [("The beach", 2450, -7700), ("The square", 4950, 720), ("The upper town", 6190, 1650)]


def tram():
    """The points of the line, and which of them are stops."""
    line = smooth(TRAM_CORNERS, TRAM_RADII)
    return line, [index_at(line, x, y) for _, x, y in TRAM_STOPS]
