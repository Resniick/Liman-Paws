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
    for (x0, y0, *_), (x1, y1, *_) in zip(line, line[1:]):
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


def lifted(line, corners):
    """Gives a smooth line heights: each corner has one as its third number, and between them the line climbs gently. Returns (x, y, z)."""
    walked = [0.0]
    for a, b in zip(line, line[1:]):
        walked.append(walked[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    known, last = [], 0
    for x, y, z in corners:                                           # where each corner is passed, always further along than the one before
        i = min(range(last, len(line)), key=lambda k: math.hypot(line[k][0] - x, line[k][1] - y))
        known.append((walked[i], float(z)))
        last = i
    slopes = []
    for i in range(len(known)):
        if i in (0, len(known) - 1):
            slopes.append(0.0)
            continue
        (s0, z0), (s1, z1), (s2, z2) = known[i - 1], known[i], known[i + 1]
        left, right = (z1 - z0) / (s1 - s0), (z2 - z1) / (s2 - s1)
        slopes.append(0.0 if left * right <= 0 else 2 * left * right / (left + right))
    made, k = [], 0
    for (x, y), s in zip(line, walked):
        while k < len(known) - 2 and s > known[k + 1][0]:
            k += 1
        (s0, z0), (s1, z1) = known[k], known[k + 1]
        long = s1 - s0
        t = max(0.0, min(1.0, (s - s0) / long))
        made.append((x, y, (2 * t ** 3 - 3 * t ** 2 + 1) * z0 + (t ** 3 - 2 * t ** 2 + t) * long * slopes[k] + (3 * t ** 2 - 2 * t ** 3) * z1 + (t ** 3 - t ** 2) * long * slopes[k + 1]))
    return made


def beside(line, aside):
    """A line that runs `aside` cm to the right of another. Lines may have heights."""
    made = []
    for i, p in enumerate(line):
        a, b = line[max(i - 1, 0)], line[min(i + 1, len(line) - 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        long = math.hypot(dx, dy)
        made.append((p[0] - dy / long * aside, p[1] + dx / long * aside, *p[2:]))   # Unreal's Y points right of its X
    return made


# ---- The tram: from the beach over the river, past the tea garden to the square, out of town through the gap in the houses, north to the bay,
# over it on a bridge of stone arches, and into the city.
SEA, QUAY, CITY_LEVEL = -90, 0, 180
TRAM_CORNERS = [(1950, -7700, 300), (4200, -7700, 300), (4200, -800, 300), (4450, 720, 300), (6190, 720, 300), (6190, 6600, 300), (7700, 10400, 420),
                (10300, 13600, 640), (10100, 20400, 640), (8300, 25000, 300), (7400, 28500, CITY_LEVEL), (7400, 36200, CITY_LEVEL)]
TRAM_RADII = [0, 800, 900, 700, 430, 3000, 3000, 3000, 3500, 3500, 3500, 0]
TRAM_STOPS = [("The beach", 2450, -7700), ("The square", 4950, 720), ("The upper town", 6190, 1650), ("The bay", 6900, 8380), ("The city", 7400, 33000)]
TRAM_FAST = 1100                                                      # cm/s outside the towns
TRAM_BRIDGE = (14300, 21300)                                          # over the bay, from which y to which


def tram():
    """The points of the line with their heights, and which of them are stops."""
    line = lifted(smooth(TRAM_CORNERS, TRAM_RADII), TRAM_CORNERS)
    return line, [index_at(line, x, y) for _, x, y in TRAM_STOPS]


def tram_limits(line):
    """How fast the tram may go at each point, in cm/s."""
    return [450.0 if y < 6300 or y > 29500 else float(TRAM_FAST) for _, y, _ in line]


# ---- The road: out of a tunnel above the sea, inland behind the wood and the mountain, over the end of the bay on a viaduct, through the city and into
# a tunnel again. Two lanes each way.
ROAD_CORNERS = [(3800, -31500, 900), (4500, -26500, 1000), (9500, -20500, 800), (16200, -15500, 450), (17300, -4000, 320), (17300, 6500, 420), (16300, 13000, 800),
                (13000, 20500, 720), (11200, 26600, CITY_LEVEL - 12), (11200, 43400, CITY_LEVEL - 12), (14000, 48500, 520), (14800, 53000, 640)]        # both ends are where a tunnel begins
ROAD_RADII = [0, 3500, 4500, 4500, 8000, 6000, 5000, 6000, 5000, 5000, 4500, 0]
ROAD_HALF = 860                                                       # cm from the middle to the edge of the asphalt
LANES = (250, 590)                                                    # cm from the middle of the road to the middle of each lane
VIADUCT = (14600, 22300)                                              # from which y to which


def road():
    return lifted(smooth(ROAD_CORNERS, ROAD_RADII, 200.0), ROAD_CORNERS)


# ---- The tunnels. Both are the same one: straight, round a long bend to the left, and straight again. Whoever is halfway through the one at the
# northern end goes on in the one at the southern end, which is just as dark and just as bent there, so nobody can tell.
TUNNEL_STRAIGHT, TUNNEL_RADIUS, TUNNEL_TURN = 2600.0, 2600.0, 120.0   # cm, cm, degrees


def tunnel(step=100.0):
    """Its middle line as (x, y, yaw), from (0, 0) along X. An odd number of points, so that one is exactly halfway."""
    arc = TUNNEL_RADIUS * math.radians(TUNNEL_TURN)
    total = 2 * TUNNEL_STRAIGHT + arc
    count = int(total / step / 2) * 2 + 1
    made = []
    for i in range(count):
        s = total * i / (count - 1)
        bent = max(0.0, min(arc, s - TUNNEL_STRAIGHT)) / TUNNEL_RADIUS
        x, y = min(s, TUNNEL_STRAIGHT) + TUNNEL_RADIUS * math.sin(bent), -TUNNEL_RADIUS * (1 - math.cos(bent))
        rest = max(0.0, s - TUNNEL_STRAIGHT - arc)
        made.append((x + rest * math.cos(bent), y - rest * math.sin(bent), -math.degrees(bent)))
    return made


def tunnel_places(line):
    """Where the two stand: x, y, z and yaw of the northern one, whose beginning is the end of the road, and of the southern one, whose end is its beginning."""
    def heading(a, b):
        return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
    north = (*line[-1], heading(line[-2], line[-1]))
    out, (ex, ey, eyaw) = heading(line[0], line[1]), tunnel()[-1]
    yaw = out - eyaw
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return north, (line[0][0] - ex * c + ey * s, line[0][1] - ex * s - ey * c, line[0][2], yaw)


def placed(points, place):
    """Points of a tunnel in the world."""
    x0, y0, z0, yaw = place
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return [(x0 + x * c - y * s, y0 + x * s + y * c, z0) for x, y, *_ in points]


def drive():
    """All of the road with both tunnels, and which of its points are halfway through them. From the first of those to the second is one round."""
    line, inside = road(), tunnel()
    north, south = tunnel_places(line)
    half = len(inside) // 2
    whole = placed(inside, south)[:-1] + line + placed(inside, north)[1:]
    return whole, half, len(whole) - 1 - half


# ---- The coast, from south to north, with the land on its right hand going north. Quays are straight; the rest is bent a little by the terrain.
COAST = [(-9000, -90000), (-4000, -60000), (-1800, -45000), (-300, -38000), (500, -33000), (900, -28000), (600, -23500), (-500, -19800), (-1300, -16500), (-1500, -13500),
         (-1500, -10500), (-1500, -8000), (-1500, -6500), (-1500, -3000), (-1500, 0), (-1500, 3000), (-1500, 6000), (-2700, 7300), (-3100, 8900), (-1900, 10500), (1200, 11800),
         (4500, 12900), (8000, 14100), (11500, 15200), (14800, 16300), (17400, 17600), (18100, 19100), (16700, 20300), (13500, 20900), (10000, 21400), (7000, 22700),
         (4600, 24400), (3000, 26300), (3000, 29000), (3000, 33000), (3000, 38000), (3000, 43200), (2200, 45500), (800, 48000), (-800, 51500), (-1500, 57000), (-3000, 66000), (-9000, 90000)]
CITY = (3000, 20000, 26300, 43200)                                    # level ground: from which x to which, and y
CITY_ROAD_X = 11200                                                   # the road runs straight through it, to the north
CITY_PAVED = [(2990, 10314, 26400, 43100), (12086, 15200, 26400, 30600), (12086, 15200, 31300, 39400), (12086, 15200, 40100, 43100), (16000, 19900, 26400, 43100)]
CITY_STREETS = [((15600, 26400), (15600, 43100)), ((12086, 30950), (15200, 30950)), ((12086, 39750), (15200, 39750))]    # 8 m and 7 m wide, a curb below the pavement
CITY_ZEBRAS = (30200, 33000, 38600)                                   # y, where one crosses the road


def coast(step=300.0):
    """The shore as a line of many points, round where the land is round."""
    made = []
    for i in range(len(COAST) - 1):
        p0, p1, p2, p3 = COAST[max(i - 1, 0)], COAST[i], COAST[i + 1], COAST[min(i + 2, len(COAST) - 1)]
        long = math.hypot(p2[0] - p1[0], p2[1] - p1[1])
        count = max(1, int(round(long / (step if long < 6000 else step * 6))))
        quay = p1[0] == p2[0] and p1[0] in (-1500, 3000)
        for k in range(count):
            t = k / count
            if quay:
                made.append((float(p1[0]), p1[1] + (p2[1] - p1[1]) * t))
                continue
            made.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(p0, p1, p2, p3)))
    made.append(tuple(map(float, COAST[-1])))
    return made


# ---- Boards laid through the dunes, from the tram's last stop to the sand.
BOARDWALK = [(2350, -8080, 300), (1650, -8450, 240), (800, -8050, 120), (-250, -8250, 24)]


# ---- Paths trodden through the wood. The first two lead past the pond, and the last one to the road.
PATHS = [[(6150, 720), (7000, -300), (7700, -1900), (8900, -3300), (9200, -5000), (9900, -5900)],
         [(8900, -3300), (10600, -2600), (12300, -2300), (13700, -3600), (13600, -5600), (12100, -6900), (11200, -7600)],
         [(4300, -7500), (5600, -8400), (7300, -8300), (8800, -7500), (9900, -7100)],
         [(8900, -3300), (9000, -1400), (9300, 300), (9500, 900)],
         [(13700, -3600), (14700, -3000), (15500, -1400), (16250, 100)]]

TOWELS = [(-150, -7500), (-260, -8150), (120, -9100), (-380, -9900)]   # where people lie on the beach


def boardwalk():
    return lifted(smooth(BOARDWALK, 500, 60.0), BOARDWALK)
