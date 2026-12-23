"""Paints the map in the book from photographs of the harbor from straight above, in ink and watercolor on old paper.

First: Tools/run-tests.ps1 -Filter LimanVisual.Map -Render (writes the photographs to Saved/Map)
Then: Tools/run-blender.ps1 Tools/blender/paint_map.py, and Tools/make_map.py brings the pictures into the game.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import liman_paint as paint
from liman_paint import clouds, color, mix, noise, step

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
FROM, TO = os.path.join(ROOT, "Saved", "Map"), os.path.join(ROOT, "Saved", "Blender", "Map")
SEA = -80  # cm: what is lower is water
INK = color("#2a2320")


def read(name):
    import OpenImageIO as oiio
    picture = oiio.ImageBuf(os.path.join(FROM, name))
    if picture.has_error:
        raise RuntimeError(f"{name} is missing. Run Tools/run-tests.ps1 -Filter LimanVisual.Map -Render first.")
    return np.asarray(picture.get_pixels(oiio.UINT8))[..., :3].astype(np.float32)


def blur(a, r):
    """The average over a square of 2r + 1."""
    for axis in (0, 1):
        pad = [(0, 0)] * a.ndim
        pad[axis] = (r + 1, r)
        s = np.cumsum(np.pad(a, pad, mode="edge"), axis=axis, dtype=np.float64)
        n = a.shape[axis]
        s = np.take(s, range(2 * r + 1, n + 2 * r + 1), axis) - np.take(s, range(n), axis)
        a = (s / (2 * r + 1)).astype(np.float32)
    return a


def widest(a, pick):
    """The highest or lowest value among each pixel and its eight neighbors."""
    for axis in (0, 1):
        a = pick(a, pick(np.roll(a, 1, axis), np.roll(a, -1, axis)))
    return a


def distance(mask, most):
    """How many pixels it is to the mask, up to `most`."""
    out = np.full(mask.shape, float(most), np.float32)
    near = mask.copy()
    out[near] = 0
    for i in range(1, most):
        wider = near.copy()
        for axis in (0, 1):
            for by in (1, -1):
                wider |= np.roll(wider if i % 2 else near, by, axis)
        out[wider & ~near] = i
        near = wider
    return out


def wobble(a, x, y):
    """A hand is not a ruler: looks up every pixel a little beside where it is."""
    n = a.shape[0]
    p = np.stack((x, y, x * 0), -1)
    dx, dy = (clouds(p, 70, 3, 5) - 0.5) * 9, (clouds(p, 70, 3, 6) - 0.5) * 9
    return a[np.clip(np.rint(y + dy).astype(int), 0, n - 1), np.clip(np.rint(x + dx).astype(int), 0, n - 1)]


def paint_harbor():
    light = read("Colors.png") / 255
    light = np.where(light <= 0.04045, light / 12.92, ((light + 0.055) / 1.055) ** 2.4)
    raw = read("Heights.png")
    high = (raw[..., 0] * 256 + raw[..., 1]) / 10 - 2000
    n = high.shape[0]
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    p = np.stack((x, y, x * 0), -1)

    nothing = high < -900  # Where the level ends.
    high = np.where(nothing, 0, high)
    high, nothing = wobble(high, x, y), wobble(nothing, x, y)
    light = wobble(blur(light, 2), x, y)
    sea = (high < SEA) & ~nothing
    land = ~sea & ~nothing

    paper = mix(color("#e9d5ad"), color("#d8bd8c"), clouds(p, 420, 5, 1))
    paper = paper * (1 - 0.10 * step(0.62, 0.8, clouds(p, 60, 4, 2))[..., None]) * (0.97 + 0.06 * noise(p, (3, 3, 1), 3))[..., None]

    # The colors of things, thinned with paper. Bare ground is washed out most.
    vivid = light.max(-1) - light.min(-1)
    gray = light.mean(-1)
    strong = np.clip(light + (light - gray[..., None]) * 0.05, 0, 1)
    ashore = blur(land.astype(np.float32), 90) > 0.5  # Not the pier: its boards keep their color.
    ground = land & ashore & ((np.abs(high) < 6) | (np.abs(high - 300) < 6))
    wash = mix(color("#e3c793"), color("#cfae78"), clouds(p, 260, 4, 9))
    wash = mix(wash, color("#e9cf9c"), (high > 290) * 0.55)
    picture = mix(mix(paper, wash, 0.85), mix(paper, strong * 1.2, 0.80), np.where(ground, 0.12 + 0.5 * step(0.35, 0.6, vivid), 1.0))

    # Sun from the upper left: roofs turn lighter and darker, and everything throws a soft shadow.
    slope = np.roll(high, -3, 1) - np.roll(high, 3, 1) + np.roll(high, -3, 0) - np.roll(high, 3, 0)
    picture = picture * (1 + 0.30 * np.clip(blur(np.clip(slope, -60, 60), 2) / 45, -1, 1) * land)[..., None]
    shade = np.zeros((n, n), bool)
    for i in range(1, 44):
        shade |= np.roll(high, (i, i), (0, 1)) > high + 8 + i * 13
    picture = picture * (1 - 0.36 * blur((shade & ~nothing).astype(np.float32), 2))[..., None]

    # Water, lighter near land, with the lines map makers draw along a coast.
    away = distance(land | nothing, 160)
    water = mix(color("#86c2b4"), color("#3f8f9b"), step(0, 150, away + 60 * clouds(p, 200, 4, 12) - 30))
    water = mix(water, color("#2f7788"), 0.6 * step(1500, 2100, y))
    water = water * (0.93 + 0.14 * clouds(p, 90, 4, 14))[..., None]
    ripple = 0
    for at, width, dark in ((13, 1.6, 0.55), (28, 1.4, 0.38), (48, 1.2, 0.24)):
        ripple = np.maximum(ripple, dark * step(width + 1, width - 0.6, np.abs(away - at - 5 * noise(p, 60, 15))))
    # Small waves here and there: two bows side by side.
    cell_x, cell_y = 170, 105
    row = np.floor(y / cell_y)
    shifted = x + (row % 2) * cell_x / 2
    column = np.floor(shifted / cell_x)
    pick = noise(np.stack((column, row, np.zeros_like(row)), -1), 1, 21)
    u, v = shifted - column * cell_x - 60 - 50 * pick, y - row * cell_y - 40 - 30 * ((pick * 7) % 1)
    bow = -7 * np.abs(np.sin(np.clip(u, -26, 26) / 26 * np.pi))
    ripple = np.maximum(ripple, 0.55 * step(2.6, 1.0, np.abs(v - bow)) * (np.abs(u) < 26) * (pick > 0.35) * (away > 75))
    water = mix(water, INK, ripple)
    picture = np.where(sea[..., None], mix(paper, water, 0.93), picture)

    # Ink where one thing ends and another begins, thicker for bigger steps.
    rise = widest(high, np.maximum) - widest(high, np.minimum)
    line = step(14, 40, rise) * 0.55 + step(90, 220, rise) * 0.45
    line = np.maximum(line, blur(step(200, 320, rise), 1))
    line = blur(line, 1) * 1.35 * (0.72 + 0.45 * clouds(p, 45, 3, 31))
    picture = mix(picture, INK, np.clip(line * ~nothing, 0, 0.92))

    # The paint stops short of the edge of the sheet, unevenly.
    edge = np.minimum(np.minimum(x, n - 1 - x), np.minimum(y, n - 1 - y)) + 46 * (clouds(p, 120, 4, 41) - 0.5)
    out = distance(nothing, 60)
    painted = step(34, 44, edge) * step(1, 9, out + 14 * (clouds(p, 50, 3, 42) - 0.5))
    rim = step(30, 40, edge) * step(62, 44, edge)
    picture = picture * (1 - 0.12 * rim * painted)[..., None]
    picture = mix(paper, picture, painted)

    picture = compass(picture, x, y, (n * 0.885, n * 0.875), 105)
    frame = np.minimum(np.minimum(x, n - 1 - x), np.minimum(y, n - 1 - y))
    picture = mix(picture, INK, np.maximum(step(3.2, 1.6, np.abs(frame - 9)), step(2.0, 0.8, np.abs(frame - 18))) * 0.8)
    paint.save(os.path.join(TO, "HarborMap.png"), picture[::-1])


def compass(picture, x, y, at, size):
    """Only a decoration, so it carries no letters."""
    dx, dy = (x - at[0]) / size, (y - at[1]) / size
    r, turn = np.hypot(dx, dy), np.arctan2(dy, dx)
    paper = color("#ead8b3")
    for points, reach, offset in ((4, 0.72, np.pi / 4), (4, 1.0, 0)):
        t = (turn + offset) % (2 * np.pi / points)
        t = np.minimum(t, 2 * np.pi / points - t)
        a, b = r * np.cos(t), r * np.sin(t)
        inside = b * reach + a * 0.19 - 0.19 * reach  # Below 0 inside the ray.
        side = ((turn + offset) / (2 * np.pi / points)) % 1 < 0.5
        picture = mix(picture, np.where(side[..., None], INK, paper), step(0.012, -0.004, inside))
        picture = mix(picture, INK, step(0.022, 0.008, np.abs(inside)))
    return mix(picture, INK, 0.85 * step(0.02, 0.008, np.abs(r - 0.56)) * (r > 0.3))


def paint_cat():
    """The marker for the cat: a dark coin with a beak that points where it looks, and the cat from above on it."""
    n = 256
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    x, y = (x + 0.5) / n * 2 - 1, 1 - (y + 0.5) / n * 2 + 0.10

    def round_shape(cx, cy, rx, ry):
        return (np.hypot((x - cx) / rx, (y - cy) / ry) - 1) * min(rx, ry)

    def row(at, radius, count=30):
        """Circles along a line: at(t) and radius(t) for t from 0 to 1."""
        return np.min([np.hypot(x - at(t)[0], y - at(t)[1]) - radius(t) for t in np.linspace(0, 1, count)], 0)

    coin = np.minimum(np.hypot(x, y) - 0.74, row(lambda t: (0, 0.66 + 0.34 * t), lambda t: 0.30 * (1 - t) + 0.02))
    cat = np.minimum(round_shape(0, -0.14, 0.25, 0.34), round_shape(0, 0.28, 0.24, 0.20))
    for side in (-1, 1):
        cat = np.minimum(cat, row(lambda t: (side * (0.14 + 0.06 * t), 0.36 + 0.18 * t), lambda t: 0.10 * (1 - t) + 0.015))
    cat = np.minimum(cat, row(lambda t: (0.34 * np.sin(t * 3.0), -0.42 - 0.16 * t), lambda t: 0.07 - 0.015 * t))
    soft = 0.012
    # A brown tabby, like the one you play: bands across the back and tail, and lines between the ears.
    bands = np.abs((y * 6.4 + 5 * x * x + 0.1) % 1 - 0.5) * 2 / 6.4 - 0.062
    lines = np.where(y > 0.24, np.maximum(np.abs(np.abs(x) % 0.1 - 0.05) - 0.017, 0.3 - y), bands)
    ridge = np.maximum(np.abs(x) - 0.035, np.abs(y + 0.16) - 0.26)
    fur = mix(color("#b9946a"), color("#3a2a20"), step(soft, -soft, np.minimum(lines, ridge)))
    picture = mix(color("#1c3a4e"), color("#fff3dc"), step(0.036 + soft, 0.036 - soft, cat))
    picture = mix(picture, fur, step(soft, -soft, cat))
    picture = mix(picture, color("#fff3dc"), step(-0.075, -0.05, coin))
    picture = mix(picture, INK, step(-0.022, -0.006, coin))
    paint.save(os.path.join(TO, "MapCat.png"), np.concatenate((picture, step(0.014, -0.006, coin)[..., None]), -1)[::-1])


def paint_paper():
    """The sheet the book is written on, darker and worn towards its edges, with a thin double line around it."""
    w, h = 1536, 984
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    p = np.stack((x, y, x * 0), -1)
    picture = mix(color("#ecd9b2"), color("#dfc696"), clouds(p, 420, 5, 51))
    picture = picture * (0.975 + 0.05 * noise(p, (3, 3, 1), 53))[..., None]
    picture = picture * (1 - 0.09 * step(0.60, 0.78, clouds(p, 75, 4, 52)))[..., None]
    out = np.hypot(np.maximum(np.abs(x - w / 2) - (w / 2 - 26), 0), np.maximum(np.abs(y - h / 2) - (h / 2 - 26), 0))
    corner = np.minimum(np.minimum(x, w - 1 - x), np.minimum(y, h - 1 - y))
    edge = np.where((corner < 26) & (out > 0), 26 - out, corner) - 9 * clouds(p, 26, 4, 54)
    picture = mix(picture, picture * color("#b98a50") * 1.5, 0.75 * step(70, 0, edge + 40 * (clouds(p, 90, 4, 55) - 0.5)))
    picture = mix(picture, color("#4a2f1a"), 0.8 * step(5, 1, edge))
    paint.save(os.path.join(TO, "BookPaper.png"), np.concatenate((picture, step(-1, 1, edge)[..., None]), -1)[::-1])


os.makedirs(TO, exist_ok=True)
paint_cat()
paint_paper()
paint_harbor()
print("LOOK painted the map, the cat on it and the paper of the book")
print("DONE")
