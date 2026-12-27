"""The land and the bottom of the sea, all of it, as one function of x and y. Nothing has to meet anything, so there are no gaps.

`height` gives the ground anywhere, `dress` what grows on it. `lines` are the places it is measured at: close together where the cat walks, and
further and further apart towards the horizon. Everything is in cm and in the world, as in Tools/liman_layout.py, which says where the coast,
the road and the tram run.
"""
import os
import sys

import numpy as np

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import liman_layout as layout
from liman_paint import mix, step
from town_land import Noise

SEA, QUAY, TERRACE, CITY_LEVEL = layout.SEA, layout.QUAY, layout.TERRACE, layout.CITY_LEVEL
RIVER = (-6750, -6250)
PEAK = (12500, 3500)
POND = (10700, -6420, 760)                                           # x, y and how wide it is from the middle
POND_LEVEL = TERRACE - 16
PORTAL = 1000.0                                                       # how high the front of a tunnel is
BEHIND = 150.0                                                        # cm from where a tunnel begins to where the mountain does, behind the stone front
BEACH = (-18800, -6900)                                              # from which y to which


class World:
    def __init__(self):
        near, far = Noise(48000, 1536), Noise(240000, 1024)
        self.near, self.far = near, far
        self.big, self.mid = near.tile.clouds(9000, 4, 901), near.tile.clouds(2600, 4, 902)
        self.fine, self.crag = near.tile.clouds(620, 3, 903), near.tile.ridges(4400, 6, 904)
        self.small = near.tile.clouds(230, 2, 906)
        self.range = far.tile.ridges(52000, 7, 905)
        self.coast = np.array(layout.coast())
        self.road, tram = np.array(layout.road()), layout.tram()[0]
        walked = np.concatenate(([0], np.cumsum(np.hypot(*np.diff(self.road[:, :2], axis=0).T))))
        self.road_long = np.column_stack((self.road[:, :2], walked))  # the same line, with how far along it each point lies in place of its height
        self.tunnels = [np.array(layout.placed(layout.tunnel(), place)) for place in layout.tunnel_places(layout.road())]
        self.tram = np.array(tram)
        self.boards = np.array(layout.boardwalk())
        self.paths = [np.array(layout.smooth(path, 700, 120.0)) for path in layout.PATHS]

    def n(self, name, x, y, k=1.0):
        """Noise from -1 to 1, 0 on average."""
        return (self.near.at(getattr(self, name), x * k, y * k) - 0.5) * 2


_KNOWN = {}


def nearest(line, x, y, chunk=512):
    """How far every place is from a line; how high the line is there; whether the place is on its left; and how far past its ends it lies.
    Places that follow each other should lie near each other: each group is only measured against the parts of the line that can be the nearest."""
    shape = np.shape(x)
    x, y = np.ravel(x).astype(np.float64), np.ravel(y).astype(np.float64)
    key = (id(line), len(x), x[0], x[-1], y[0], y[-1], float(x.sum()), float(y.sum()))
    if key in _KNOWN:
        return tuple(v.reshape(shape) for v in _KNOWN[key])
    a, b = line[:-1, :2], line[1:, :2]
    d = b - a
    long = np.hypot(d[:, 0], d[:, 1])
    middle = (a + b) / 2
    far, high, left, past = (np.empty(len(x)) for _ in range(4))
    for start in range(0, len(x), chunk):
        s = np.s_[start:start + chunk]
        low, top = np.array((x[s].min(), y[s].min())), np.array((x[s].max(), y[s].max()))
        reach = np.hypot(*(middle - (low + top) / 2).T)
        keep = np.flatnonzero(reach - long / 2 <= (reach + long / 2).min() + np.hypot(*(top - low)))
        px, py = x[s, None] - a[None, keep, 0], y[s, None] - a[None, keep, 1]
        raw = (px * d[keep, 0] + py * d[keep, 1]) / long[keep] ** 2
        t = np.clip(raw, 0, 1)
        away = (px - d[keep, 0] * t) ** 2 + (py - d[keep, 1] * t) ** 2
        k = away.argmin(1)
        i = np.arange(len(k))
        who = keep[k]
        far[s] = np.sqrt(away[i, k])
        if line.shape[1] > 2:
            high[s] = line[who, 2] + (line[who + 1, 2] - line[who, 2]) * t[i, k]
        left[s] = d[who, 0] * py[i, k] - d[who, 1] * px[i, k]
        past[s] = np.maximum(np.maximum(np.where(who == 0, -raw[i, k], 0), np.where(who == len(a) - 1, raw[i, k] - 1, 0)), 0) * long[who]
    if len(_KNOWN) > 24:
        _KNOWN.pop(next(iter(_KNOWN)))
    _KNOWN[key] = (far, high, left, past)
    return tuple(v.reshape(shape) for v in (far, high, left, past))


def shore(world, x, y):
    """How far inland a place is; below 0 at sea. The natural coast wanders a little."""
    quay = np.maximum(step(-19500, -18500, y) * step(6900, 6000, y) * step(2600, 1200, np.abs(x + 1500)), step(25600, 26800, y) * step(44400, 43300, y) * step(2600, 1200, np.abs(x - 3000)))
    free = 1 - quay
    wx = x + free * (420 * world.n("mid", x, y) + 90 * world.n("fine", x, y))
    wy = y + free * (420 * world.n("mid", x + 21000, y + 9000) + 90 * world.n("fine", x + 5000, y))
    far, _, left, _ = nearest(world.coast, wx, wy)
    return np.where(left < 0, far, -far)                              # the land is on the right of a line going north, where Unreal's Y points


def inside(x, y, x0, x1, y0, y1, soft):
    """1 in a rectangle, 0 more than `soft` outside of it."""
    away = np.hypot(np.maximum(np.maximum(x0 - x, x - x1), 0), np.maximum(np.maximum(y0 - y, y - y1), 0))
    return step(soft, 0, away)


DUNES = np.array([(-6000, -870), (-2900, -470), (-1500, -290), (-900, -196), (-600, -178), (0, -90), (350, -42), (700, 6), (900, 24), (1150, 6), (1450, 34), (1750, 92), (2150, 268), (2380, 205), (2750, 112), (3050, 190), (3500, 440), (3800, 368), (4350, 300), (9000, 296)], float)


def height(world, x, y):
    x, y = np.asarray(x, float), np.asarray(y, float)
    d = shore(world, x, y)
    big, mid, fine, crag = world.n("big", x, y), world.n("mid", x, y), world.n("fine", x, y), (world.n("crag", x, y) + 1) / 2

    # The country: gentle by the town, rolling further out, and closed in by ridges.
    flat = np.maximum.reduce([inside(x, y, -1500, 6150, -6900, 6200, 2200), inside(x, y, 6000, 9350, 1650, 6350, 1500), step(5200, 3400, np.hypot(x - PEAK[0], y - PEAK[1]))])
    city = inside(x, y, *layout.CITY, 2600)
    wild = (1 - flat) * (1 - city)
    base = TERRACE + wild * (330 * big + 150 * mid + 26 * fine)
    south = step(-20500, -26500, y)
    base = base + south * 620
    base = mix(base, CITY_LEVEL, city)
    cape = step(6050, 7300, y) * step(12500, 9500, y) * step(2600, -200, x)
    base = base + cape * (260 + 240 * crag)
    # On the quay's level the ground outside the town starts low.
    quay_side = step(2300, 1300, x) * step(8200, 6000, y) * step(5900, 6000, y)
    base = mix(base, QUAY - 3, quay_side)
    east = np.maximum(x - 19800 - 1300 * big - 900 * step(24000, 30000, y) * step(46000, 40000, y), 0)
    north = np.maximum(y - 50300 - 900 * big, 0) * step(-6000, 4000, x + 2500)
    southward = np.maximum(-29500 - y - 700 * big, 0) * step(-3500, 3500, x)
    wall = 1 - (1 - step(0, 9500, east)) * (1 - step(0, 10500, north)) * (1 - step(0, 9500, southward))
    base = base + wall * (4300 + 3600 * crag)
    beyond = np.maximum(np.maximum(x - 30000, y - 62000), -40000 - y)
    ranges = np.clip(beyond / 60000, 0, 1)
    base = base + ranges * 15000 * (world.far.at(world.range, x, y) ** 1.6)

    # From the shore up to it: at first as steep as the shore is. Cliffs stand in ledges.
    cliff = np.maximum.reduce([step(-20300, -23500, y), step(6100, 7000, y) * step(11800, 9800, y) * step(3500, 500, x), step(44200, 47000, y)])
    rise = np.maximum(base - SEA, 60)
    slope = mix(0.34, 1.55, cliff)
    up = SEA + rise * (1 - np.exp(-np.maximum(d, 0) * slope / rise))
    ledge = 150 + 30 * big
    k = up / ledge
    stepped = (np.floor(k) + step(0.45, 1.0, k - np.floor(k))) * ledge
    up = mix(up, stepped + 30 * fine, cliff * step(5200, 900, d) * step(-60, 60, up) * 0.8)
    deep = -476 - 330 * step(2500, 9000, -d) - 60 * mid * step(2600, 5200, -d) - 3000 * step(30000, 200000, -d)
    down = SEA - 10 - np.maximum(-d, 0) * mix(0.26, 1.1, cliff)
    quay = np.maximum(step(-6350, -6000, y) * step(6050, 5900, y) * step(2600, 1500, np.abs(x + 1500)), step(26300, 26900, y) * step(43400, 42900, y) * step(2600, 1500, np.abs(x - 3000)))
    down = np.maximum(mix(down, np.minimum(down, -205 - np.maximum(-d, 0) * 0.10), quay), deep)
    # Ledges of rock on the bottom, with sand in ripples between them.
    ledges = step(0.42, 0.66, crag) * step(-160, -420, down) * step(9000, 5000, -d)
    down = down + ledges * (30 + 60 * crag) + 2.5 * np.sin(x * 0.045 + 5 * mid) * (1 - ledges) * step(9000, 5000, -d)
    down = np.minimum(down, SEA - 10)
    z = np.where(d > 0, up, down)

    # The beach: a wet slope, a berm, two rows of dunes with hollows between them, and hummocks.
    beach = step(BEACH[0] - 1500, BEACH[0] + 800, y) * step(BEACH[1] + 60, BEACH[1] - 240, y) * step(6500, 5000, d)
    along = d + step(900, 2000, d) * (430 * world.n("mid", x * 0.5, y * 1.2) + 200 * big)
    sand = np.interp(along, DUNES[:, 0], DUNES[:, 1])
    dune = step(1300, 2100, d) * step(4600, 3400, d)
    sand = sand + dune * (120 * world.n("mid", x + 9000, y) + 52 * fine)
    lies = np.minimum.reduce([np.hypot(x - a, y - b) for a, b in layout.TOWELS])   # nobody lies down on a bump
    sand = sand + step(300, 900, d) * step(4600, 3800, d) * step(170, 340, lies) * (13 * world.n("small", x, y) + 24 * fine) + 24 * np.exp(-((d + 1050 + 200 * mid) / 330) ** 2)
    z = mix(z, sand, beach)
    z = mix(z, np.minimum(np.maximum(z, -3), 4), step(700, 250, np.hypot(x + 800, y + 7000)) * step(-1450, -1100, x))   # level where the footbridge lands
    z = mix(z, TERRACE - 4, step(700, 300, np.hypot(x - 3600, y + 6990)))

    # The river, and the pond it comes from.
    px, py, wide = POND
    ring = np.hypot(x - px, (y - py) * 1.15) + 130 * world.n("fine", x, y) + 60 * mid
    land_there = step(wide + 1300, wide + 250, ring)
    z = mix(z, POND_LEVEL + 22, land_there)
    z = np.where(ring < wide + 60, np.minimum(z, mix(POND_LEVEL - 135, POND_LEVEL + 22, step(wide * 0.35, wide + 60, ring))), z)
    upper = x >= 1850
    level = np.where(upper, TERRACE, QUAY) - 4.0
    middle = sum(RIVER) / 2 + np.where(upper, 60 * np.sin((x - 1800) * 0.0011) * step(1900, 3000, x) * step(4600, 5600, np.abs(x - 3600) + 3800), 0)
    off = np.abs(y - middle)
    runs = step(-3300, -1600, x) * step(px - 300, px - 700, x)
    z = mix(z, np.where(d > 0, level, z), step(1000, 420, off) * runs * (d > 0))
    bed = mix(np.where(upper, TERRACE - 38, -106), level, step(90, 262, off))
    z = np.where((off < 262) & (runs > 0) & (x < px - 300), np.minimum(z, mix(z, bed, step(0.0, 0.2, runs))), z)

    # Paths and lines: the ground is level under them.
    far, high, _, past = nearest(world.road, x, y)
    over = (y > layout.VIADUCT[0]) & (y < layout.VIADUCT[1]) & (np.abs(x - 14000) < 6000)
    gone = nearest(world.road_long, x, y)[1]
    gone = np.minimum(gone, world.road_long[-1, 2] - gone)            # cm from the nearer tunnel: before it the road lies in a cutting with steep sides
    w = step(mix(1650.0, layout.ROAD_HALF + 2300, step(600, 6000, gone)), layout.ROAD_HALF + 230, far) * (past <= BEHIND)
    before = z
    z = np.where(over, np.minimum(z, high - 260), mix(z, high - 9, w))
    # There is a mountain over the tunnels, whose shoulders reach out on both sides of the road.
    banks = np.where(past <= BEHIND, step(1500, 1750, far) * step(5200, 1900, far) * step(1800, 200, gone), 0)
    z = np.maximum(z, mix(z, np.maximum(before, high + PORTAL * 0.95), banks))
    for line in world.tunnels:
        deep, roof, _, _ = nearest(line, x, y)
        z = np.where(past > BEHIND, mix(z, np.maximum(z, roof + PORTAL * 0.95), step(5200, 1900, deep)), z)
    far, high, _, _ = nearest(world.tram, x, y)
    over = (y > layout.TRAM_BRIDGE[0]) & (y < layout.TRAM_BRIDGE[1]) & (x > 7000) & (x < 13000)
    out_of_town = np.maximum(step(6000, 6350, y), step(-6950, -7050, y)) * (1 - inside(x, y, 3000, 20000, 26900, 43000, 1))
    w = step(1250, 270, far) * out_of_town
    z = np.where(over, np.minimum(z, high - 170), mix(z, high - 7, w))
    far, high, _, _ = nearest(world.boards, x, y)
    z = mix(z, high - 9, step(520, 150, far))
    for path in world.paths:                                          # worn down a little
        far = nearest(path, x, y)[0]
        z = z - 9 * step(150, 40, far)

    # Under the old town and the city stand blocks and streets of their own.
    under = (x > -1500) & (x < 6000) & (y > -6250) & (y < 6000)
    z = np.where(under, np.where(x < -1300, -470, np.where(x < 2050, -60, 240)), z)
    x0, x1, y0, y1 = layout.CITY
    z = np.where((x > x0) & (x < x1 - 1000) & (y > y0 + 700) & (y < y1 - 200), CITY_LEVEL - 40, z)
    return z


def dress(world, x, y, z, up):
    """What the ground wears: grass, forest floor, sand, and bare earth for the rest. `up` is how level it is."""
    d = shore(world, x, y)
    fine, mid, big = world.n("fine", x, y), world.n("mid", x, y), world.n("big", x, y)
    beach = step(BEACH[0] - 1200, BEACH[0] + 900, y) * step(RIVER[0] + 40, RIVER[0] - 60, y)
    sand = np.maximum(beach * step(4150, 3000, d + 500 * mid + 260 * fine), step(24, -36, z + 22 * fine))
    trees = forest(world, x, y)
    road = nearest(world.road, x, y)[0]
    earth = step(layout.ROAD_HALF + 420, layout.ROAD_HALF + 120, road + 120 * fine) * 0.9
    for path in world.paths:
        earth = np.maximum(earth, step(150, 50, nearest(path, x, y)[0] + 45 * fine))
    tram = nearest(world.tram, x, y)[0]
    earth = np.maximum(earth, step(250, 150, tram + 40 * fine) * (np.abs(y) > 6000))
    earth = np.maximum(earth, 0.7 * step(0.55, 0.75, world.n("mid", x + 13000, y + 7000)))
    earth = earth * (1 - sand)
    floor = (1 - sand) * (1 - earth) * step(0.30, 0.62, trees + 0.18 * fine)
    return np.stack((np.clip(1 - sand - earth - floor, 0, 1), floor, sand, np.ones_like(sand)), -1)


def forest(world, x, y):
    """How thickly trees stand, from 0 to 1."""
    big, mid = world.n("big", x + 7000, y + 3000), world.n("mid", x + 2000, y)
    wood = np.maximum(inside(x, y, 6900, 15000, -13500, -900, 1500), inside(x, y, 5200, 12500, -16500, -8200, 1800))
    slopes = step(18500, 21500, x) * step(33000, 27000, np.abs(y - 13000)) + step(-15000, -19000, y) * step(3500, 6000, x)
    groves = step(0.05, 0.5, big + 0.4 * mid) * 0.8
    dense = np.maximum(np.maximum(wood * (0.86 + 0.25 * mid), np.clip(slopes, 0, 1) * (0.62 + 0.5 * mid)), groves * inside(x, y, 6400, 18500, 6900, 24500, 1500))
    clearing = np.minimum.reduce([np.hypot(x - cx, y - cy) / r for cx, cy, r in ((POND[0], POND[1], 1500), (8300, -2500, 800), (13100, -4600, 900), (6700, -9500, 900))])
    dense = dense * step(0.75, 1.25, clearing)
    roads = np.minimum(nearest(world.road, x, y)[0] - layout.ROAD_HALF, nearest(world.tram, x, y)[0] + 250)
    dense = dense * step(300, 900, roads)
    for path in world.paths:
        dense = dense * step(110, 420, nearest(path, x, y)[0])
    mountain = np.hypot(x - PEAK[0], y - PEAK[1])
    return np.clip(dense, 0, 1) * step(3300, 3700, mountain) * (1 - inside(x, y, -1500, 6200, -6900, 6300, 100)) * (1 - inside(x, y, 6000, 9350, 1500, 6600, 100))


def _run(*parts):
    """Lines from (from, to, how far apart) parts, one after the other."""
    made = [np.arange(a, b - s * 0.5, s) for a, b, s in parts]
    return np.concatenate(made + [[parts[-1][1]]]).astype(float)


def _out(start, far, cell, growth):
    made = [start]
    while abs(made[-1]) < abs(far):
        cell *= growth
        made.append(made[-1] + np.sign(far) * cell)
    return np.array(made[1:], float)


def lines():
    x = _run((-8000, -2600, 300), (-2600, 3000, 50), (3000, 16000, 100), (16000, 20800, 160), (20800, 32000, 400))
    y = _run((-40000, -32600, 400), (-32600, -30600, 100), (-30600, -28000, 200), (-28000, -19000, 200), (-19000, -13000, 75), (-13000, -6000, 50), (-6000, 6500, 100), (6500, 24500, 150), (24500, 44500, 400), (44500, 52000, 400), (52000, 54000, 100), (54000, 64000, 400))
    x = np.concatenate((_out(-8000, -300000, 500, 1.35)[::-1], x, _out(32000, 260000, 500, 1.16)))
    y = np.concatenate((_out(-40000, -260000, 350, 1.18)[::-1], y, _out(64000, 260000, 400, 1.18)))
    return x, y
