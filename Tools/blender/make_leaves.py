"""Draws the picture of leaves and flowers that all plants share, and the painted tiles. Output in Saved/Blender/Town:
  T_Leaves       color, and where there is something (alpha)
  T_LeavesShape  bumps (red, green), how much light shines through (blue), how much light reaches it (alpha)
The picture has 4 x 4 parts, counted from the lower left. A twig grows up from the middle of the lower side of its part:
  12 olive         13 a palm frond  14 a dry leaf    15 oleander
   8 bougainvillea  9 its flowers   10 grass         11 weeds in flower
   4 geranium       5 geranium       6 red flowers    7 pink flowers
   0 plane tree     1 plane tree     2 cypress        3 vine
Run with: Tools/run-blender.ps1 -Script Tools/blender/make_leaves.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import liman_paint as paint
from liman_paint import color, mix, step, unit
from liman_tile import Tile, each, line

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "Town"))
SIZE = 768                                                          # pixels of one part


class Part:
    def __init__(self, seed):
        g = (np.arange(SIZE, dtype=np.float32) + 0.5) / SIZE
        self.x, self.y = np.meshgrid(g - 0.5, g)
        self.c, self.a = np.zeros((SIZE, SIZE, 3), np.float32), np.zeros((SIZE, SIZE), np.float32)
        self.h, self.thin = np.zeros((SIZE, SIZE), np.float32), np.zeros((SIZE, SIZE), np.float32)
        self.light = np.ones((SIZE, SIZE), np.float32)
        self.dice = np.random.default_rng(seed)
        self.grain = Tile(100, pixels=SIZE).clouds(6, 4, seed)
        self.top = 0.0

    def window(self, at, reach):
        lo = np.clip(((np.asarray(at) + (0.5, 0) - reach) * SIZE).astype(int), 0, SIZE)
        hi = np.clip(((np.asarray(at) + (0.5, 0) + reach) * SIZE).astype(int) + 1, 0, SIZE)
        return np.s_[lo[1]:hi[1], lo[0]:hi[0]]

    def lay(self, w, inside, c, bump, thin=0.8):
        """Puts something on top. What lies below it gets its shadow."""
        self.top += 0.012
        self.light[w] = np.where(inside > 0.5, 1.0, self.light[w])
        self.c[w] = mix(self.c[w], np.clip(c, 0, 1), inside)
        self.h[w] = np.where(inside > 0.5, bump + self.top, self.h[w])
        self.thin[w] = np.where(inside > 0.5, thin, self.thin[w])
        self.a[w] = np.maximum(self.a[w], inside)

    def shadow(self, at, reach):
        w = self.window(at, reach * 1.3)
        d = np.hypot(self.x[w] - at[0] + reach * 0.12, self.y[w] - at[1] + reach * 0.18) / reach
        self.light[w] *= 1 - 0.42 * step(1.1, 0.35, d)

    def stem(self, a, b, wide, c, bend=0.0):
        a, b = np.asarray(a, float), np.asarray(b, float)
        t = np.linspace(0, 1, 40)[:, None]
        d = b - a
        p = a + d * t + np.array((-d[1], d[0])) * bend * (4 * t * (1 - t))
        for q0, q1, k in zip(p, p[1:], t[:, 0]):
            r = wide * (1 - 0.5 * k)
            w = self.window((q0 + q1) / 2, r * 1.5 + np.linalg.norm(q1 - q0))
            v = q1 - q0
            s = np.clip(((self.x[w] - q0[0]) * v[0] + (self.y[w] - q0[1]) * v[1]) / (v @ v + 1e-12), 0, 1)
            dist = np.hypot(self.x[w] - q0[0] - s * v[0], self.y[w] - q0[1] - s * v[1])
            self.lay(w, step(r, r - 1.5 / SIZE, dist), np.asarray(c) * (0.75 + 0.5 * step(r, 0, dist))[..., None], r * np.sqrt(np.clip(1 - (dist / r) ** 2, 0, 1)), 0.2)
        return p

    def leaf(self, at, way, long, outline, c, veins, tone=1.0, thin=0.85, cup=0.12):
        """`outline` gives the reach for each direction (0 is ahead); `veins` are directions with their length."""
        at = np.asarray(at, float)
        self.shadow(at, long * 0.7)
        w = self.window(at, long * 1.15)
        ahead = np.array((np.cos(way), np.sin(way)))
        u = ((self.x[w] - at[0]) * ahead[0] + (self.y[w] - at[1]) * ahead[1]) / long
        v = ((self.y[w] - at[1]) * ahead[0] - (self.x[w] - at[0]) * ahead[1]) / long
        r, t = np.hypot(u, v), np.arctan2(v, u)
        reach = outline(t)
        inside = step(0, 2.2 / (SIZE * long), reach - r)
        vein = np.zeros_like(r)
        for direction, far, wide in veins:
            du, dv = np.cos(direction), np.sin(direction)
            s = u * du + v * dv
            off = np.abs(v * du - u * dv)
            vein = np.maximum(vein, step(wide * (1.1 - s / far), wide * (1.1 - s / far) * 0.4, off) * (s > 0) * (s < far))
            for k in np.arange(0.16, far, 0.11):                     # side veins
                for sgn in (-1, 1):
                    d2 = direction + sgn * 0.75
                    e, g = np.cos(d2), np.sin(d2)
                    uu, vv = u - du * k, v - dv * k
                    s2 = uu * e + vv * g
                    vein = np.maximum(vein, 0.6 * step(wide * 0.6, wide * 0.2, np.abs(vv * e - uu * g)) * (s2 > 0) * (s2 < 0.32 * far * (1 - k / far) + 0.05))
        shade = tone * (0.80 + 0.40 * self.grain[w]) * (1 - 0.22 * step(0.35, 0.0, r)) * (1 + 0.16 * step(0.75, 1.0, r / np.maximum(reach, 1e-3)))
        col = np.asarray(c)[None, None] * shade[..., None]
        col = mix(col, col * 0.7 + np.array((0.10, 0.12, 0.04)), 0.55 * vein)
        self.lay(w, inside, col, long * (cup * r ** 2 - 0.020 * vein + 0.03 * np.sin(t * 5 + at[0] * 40) * r), thin)

    def finish(self):
        """Colors run out under the edge, so nothing dark shows around the leaves from afar."""
        edge = step(0.0, 0.035, np.minimum(np.minimum(0.5 - np.abs(self.x), 1 - self.y), 1))
        a = self.a * edge
        c, weight = self.c * (a > 0.5)[..., None], (a > 0.5).astype(np.float32)
        t = Tile(SIZE, pixels=SIZE)
        filled, have = c.copy(), weight.copy()
        for r in (2, 6, 18, 60, 200):
            low = np.stack([t.blur(c[..., i], r) for i in range(3)], -1) / np.maximum(t.blur(weight, r), 1e-4)[..., None]
            ok = (t.blur(weight, r) > 0.02) & (have < 0.5)
            filled[ok] = low[ok]; have[ok] = 1
        c = np.where((a > 0.5)[..., None], self.c, np.clip(filled, 0, 1))
        h = t.blur(self.h, 1.0) * SIZE
        dx, dy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2
        n = unit(np.stack((-np.clip(dx, -1, 1), np.clip(dy, -1, 1), np.ones_like(h)), -1))
        n[a < 0.5] = (0, 0, 1)
        return np.concatenate((c, a[..., None]), -1), np.concatenate((n[..., :2] * 0.5 + 0.5, self.thin[..., None], self.light[..., None]), -1)


def lobes(places, wide, low):
    """A leaf with fingers: each has a direction and a reach."""
    def outline(t):
        r = np.full_like(t, low)
        for a, far in places:
            d = np.abs((t - a + np.pi) % (2 * np.pi) - np.pi)
            r = np.maximum(r, far * np.clip(1 - (d / wide) ** 1.25, 0, 1))
        return r + 0.035 * np.abs((t * 17 / np.pi) % 1 - 0.5) * (r > low * 0.9)
    return outline


PLANE = [(0, 1.0), (0.95, 0.84), (-0.95, 0.84), (1.95, 0.56), (-1.95, 0.56)]
VINE = [(0, 1.0), (0.9, 0.86), (-0.9, 0.86), (1.9, 0.72), (-1.9, 0.72), (2.7, 0.5), (-2.7, 0.5)]


def heart(t):
    return 0.92 - 0.16 * np.abs(t / np.pi) + 0.045 * np.abs(np.sin(t * 6.5)) - 0.55 * step(2.75, 3.1, np.abs(t))


def oval(wide):
    return lambda t: 1 / np.sqrt((np.cos(t / 1) ** 2) + (np.sin(t) / wide) ** 2) * (0.85 + 0.15 * np.cos(t))


def plane(seed):
    p = Part(seed)
    p.stem((0, 0), (0.02, 0.86), 0.010, color("#6d5c3c"), 0.06)
    spots = [(-0.24, 0.70, 2.4), (0.25, 0.73, 0.7), (-0.27, 0.36, 2.9), (0.28, 0.40, 0.2), (0.0, 0.78, 1.55), (-0.04, 0.46, 1.9), (0.10, 0.22, 1.0)]
    for x, y, way in spots:
        x, y = x * 0.92 + p.dice.normal(0, 0.012), y * 0.97 + p.dice.normal(0, 0.012)
        way = way + p.dice.normal(0, 0.22)
        p.stem((0.01, y * 0.72), (x, y), 0.006, color("#8d9a4a"), 0.1)
        green = mix(color("#5f7f34"), color("#8a9a3c"), p.dice.uniform(0, 0.55))
        p.leaf((x, y), way, p.dice.uniform(0.21, 0.255), lobes(PLANE, 0.62, 0.34), green, [(a, 0.92 * f, 0.022) for a, f in PLANE], p.dice.uniform(0.82, 1.15))
    return p.finish()


def cypress():
    p = Part(33)
    def spray(at, way, long, depth):
        end = np.asarray(at) + np.array((np.cos(way), np.sin(way))) * long
        tone = p.dice.uniform(0.7, 1.2)
        p.stem(at, end, 0.0075 if depth else 0.0062, mix(color("#3f5a2c"), color("#64803a"), p.dice.uniform(0, 1)) * tone, p.dice.normal(0, 0.06))
        if depth:
            for t in np.linspace(0.18, 0.97, 9 if depth > 1 else 8):
                for s in (-1, 1):
                    spray(np.asarray(at) + (end - at) * t, way + s * p.dice.uniform(0.45, 0.72), long * (0.42 if depth > 1 else 0.30) * (1.12 - 0.6 * t), depth - 1)
    for a in (-0.32, 0.30, 0.0):
        spray((a * 0.1, 0.0), np.pi / 2 + a * 1.0, 0.86 if a == 0 else 0.72, 2)
    p.thin *= 1.5
    return p.finish()


def vine():
    p = Part(34)
    p.stem((0, 0), (0.0, 0.9), 0.009, color("#7a6a3c"), -0.05)
    for x, y, way in ((-0.22, 0.28, 3.4), (0.24, 0.34, -0.4), (-0.20, 0.70, 2.5), (0.22, 0.74, 0.6), (0.0, 0.52, 1.5)):
        p.leaf((x, y), way + p.dice.normal(0, 0.2), p.dice.uniform(0.23, 0.27), lobes(VINE, 0.66, 0.5), mix(color("#567a2e"), color("#8f9f3f"), p.dice.uniform(0, 0.5)), [(a, 0.85 * f, 0.022) for a, f in VINE], p.dice.uniform(0.85, 1.1))
    return p.finish()


def geranium(seed):
    p = Part(seed)
    for x, y, r in ((-0.24, 0.30, 0.19), (0.26, 0.34, 0.18), (-0.13, 0.66, 0.20), (0.20, 0.72, 0.18), (0.02, 0.44, 0.17), (-0.32, 0.55, 0.13)):
        x, y = x + p.dice.normal(0, 0.02), y + p.dice.normal(0, 0.02)
        p.stem((x * 0.15, 0), (x, y), 0.008, color("#7d9a4a"), p.dice.normal(0, 0.12))
        way = np.arctan2(y, x) + p.dice.normal(0, 0.3)
        p.leaf((x, y), way, r, heart, mix(color("#4f7a30"), color("#7c9c44"), p.dice.uniform(0, 0.8)), [(a, 0.8, 0.02) for a in (0, 0.7, -0.7, 1.5, -1.5, 2.2, -2.2)], p.dice.uniform(0.85, 1.12))
        w = p.window((x, y), r)                                    # the dark ring a geranium has
        d = np.hypot(p.x[w] - x, p.y[w] - y) / r
        p.c[w] = mix(p.c[w], p.c[w] * np.array((0.62, 0.58, 0.55)), 0.55 * step(0.12, 0.0, np.abs(d - 0.50)))
    return p.finish()


def blossom(p, at, size, c, petals=5, middle="#f0e2b0"):
    turn = p.dice.uniform(0, 6)
    p.shadow(at, size * 0.8)
    for i in range(petals):
        a = turn + i * 2 * np.pi / petals
        q = np.asarray(at) + np.array((np.cos(a), np.sin(a))) * size * 0.5
        p.leaf(q, a, size * 0.52, oval(0.80), np.asarray(c) * p.dice.uniform(0.82, 1.12), [(0, 0.8, 0.03)], 1.1, 0.7, 0.3)
    w = p.window(at, size * 0.2)
    d = np.hypot(p.x[w] - at[0], p.y[w] - at[1]) / (size * 0.15)
    p.lay(w, step(1, 0.8, d), np.broadcast_to(color(middle), d.shape + (3,)), 0 * d, 0.3)


def flower_head(seed, c):
    p = Part(seed)
    p.stem((0, 0), (0.0, 0.62), 0.013, color("#7d9a4a"), 0.05)
    spots = [(r * np.cos(a), 0.62 + r * np.sin(a) * 0.86) for r, n in ((0.29, 11), (0.19, 8), (0.09, 5), (0, 1)) for a in np.arange(n) * 2 * np.pi / n + r * 9]
    for x, y in spots:
        blossom(p, (x + p.dice.normal(0, 0.012), y + p.dice.normal(0, 0.012)), p.dice.uniform(0.098, 0.122), color(c) * p.dice.uniform(0.8, 1.15))
    return p.finish()


def bougainvillea(flowers):
    p = Part(38 + flowers)
    p.stem((0, 0), (0.03, 0.9), 0.009, color("#6d5c3c"), 0.08)
    dice = p.dice
    for i in range(18):
        t = dice.uniform(0.12, 0.92)
        s = 1 if i % 2 else -1
        at = np.array((s * dice.uniform(0.05, 0.30), t))
        p.leaf(at, np.arctan2(0.5, s) + dice.normal(0, 0.5), dice.uniform(0.10, 0.14), oval(0.58), mix(color("#4f7a30"), color("#7f9a40"), dice.uniform(0, 1)), [(0, 0.9, 0.03)], dice.uniform(0.8, 1.1))
    if flowers:
        for i in range(17):
            at = np.array((dice.uniform(-0.30, 0.30), dice.uniform(0.30, 0.86)))
            turn = dice.uniform(0, 6)
            for k in range(3):                                     # three papery leaves around a white dot
                a = turn + k * 2.09
                p.leaf(at + np.array((np.cos(a), np.sin(a))) * 0.052, a, 0.075, oval(0.78), color("#c22f7e") * dice.uniform(0.75, 1.25), [(0, 0.9, 0.05)], 1.1, 0.95, 0.35)
            w = p.window(at, 0.03)
            d = np.hypot(p.x[w] - at[0], p.y[w] - at[1]) / 0.014
            p.lay(w, step(1, 0.8, d), np.broadcast_to(color("#f3ecd6"), d.shape + (3,)), 0 * d, 0.3)
    return p.finish()


def grass(flowers):
    p = Part(40 + flowers)
    dice = p.dice
    for i in range(46):
        x = dice.normal(0, 0.10)
        lean = dice.normal(0, 0.20) + x
        c = mix(color("#6d8a3a"), color("#b3a45c"), dice.uniform(0, 1) ** 1.6) * dice.uniform(0.75, 1.15)
        p.stem((np.clip(x, -0.3, 0.3), 0), (np.clip(lean, -0.44, 0.44), dice.uniform(0.35, 0.92)), dice.uniform(0.006, 0.011), c, dice.normal(0, 0.12))
    if flowers:
        for i in range(9):
            at = (dice.uniform(-0.34, 0.34), dice.uniform(0.45, 0.88))
            p.stem((at[0] * 0.3, 0), at, 0.006, color("#7d9a4a"), dice.normal(0, 0.1))
            blossom(p, at, dice.uniform(0.07, 0.095), color("#e3b92f"), 8, "#b07a1c")
        for i in range(8):
            at = np.array((dice.uniform(-0.25, 0.25), dice.uniform(0.05, 0.3)))
            p.leaf(at, np.arctan2(1, at[0] * 6), 0.16, oval(0.36), color("#5f8034"), [(0, 0.9, 0.03)], dice.uniform(0.8, 1.1))
    return p.finish()


def dry():
    p = Part(44)
    p.stem((0.0, 0.05), (0, 0.48), 0.010, color("#8a6a3c"), 0.05)
    p.leaf((0, 0.46), np.pi / 2, 0.45, lobes(PLANE, 0.62, 0.34), color("#a5763a"), [(a, 0.92 * f, 0.022) for a, f in PLANE], 1.0, 0.5, 0.3)
    return p.finish()


def olive():
    """Narrow leaves in pairs, dark above and silver below, so some of them show their pale side."""
    p = Part(45)
    dice = p.dice
    for lean, high in ((-0.30, 0.80), (0.28, 0.84), (0.0, 0.95)):
        stem = p.stem((lean * 0.1, 0), (lean, high), 0.007, color("#8a7f63"), dice.normal(0, 0.05))
        for i, t in enumerate(np.linspace(0.14, 0.99, 13)):
            at = stem[int(t * (len(stem) - 1))]
            for s in (-1, 1):
                green = mix(color("#5c7340"), color("#a9b795"), step(0.35, 0.8, dice.uniform(0, 1)))
                p.leaf(at + np.array((s * 0.034, 0.03)), np.pi / 2 - s * dice.uniform(0.55, 1.0) - lean * 0.6, dice.uniform(0.075, 0.105), oval(0.24), green, [(0, 0.95, 0.05)], dice.uniform(0.8, 1.15), 0.7)
    return p.finish()


def palm():
    """One whole frond, from its foot below to its tip."""
    p = Part(46)
    dice = p.dice
    for s in (-1, 1):
        for t in np.linspace(0.10, 0.985, 58):
            long = 0.44 * np.sin(np.clip(t * 0.86 + 0.16, 0, 1) * np.pi) ** 0.55 * dice.uniform(0.90, 1.04)
            way = np.array((s * np.cos(0.42 + 0.75 * t), np.sin(0.42 + 0.75 * t)))
            green = mix(color("#4f7434"), color("#93a552"), dice.uniform(0, 1)) * dice.uniform(0.8, 1.12)
            end = np.array((0, t * 0.93)) + way * long
            end = np.clip(end, (-0.485, 0), (0.485, 0.985))
            p.stem((0, t * 0.93), end, 0.0092, green, s * dice.uniform(-0.05, 0.02))
    p.stem((0, 0), (0, 0.95), 0.013, color("#a3a55a"), 0.0)
    p.thin *= 3.6
    return p.finish()


def oleander():
    """Long leaves in threes with pale pink flowers at the end."""
    p = Part(48)
    dice = p.dice
    for lean, high in ((-0.24, 0.66), (0.25, 0.70), (0.02, 0.80)):
        stem = p.stem((lean * 0.1, 0), (lean, high), 0.009, color("#7b8050"), dice.normal(0, 0.05))
        for t in np.linspace(0.10, 0.95, 8):
            at = stem[int(t * (len(stem) - 1))]
            for turn in (-0.95, 0.9, 0.1):
                way = np.pi / 2 + turn * dice.uniform(0.8, 1.15) - lean * 0.5
                p.leaf(at + 0.075 * np.array((np.cos(way), np.sin(way))), way, dice.uniform(0.11, 0.145), oval(0.21), mix(color("#466f33"), color("#7c9a4a"), dice.uniform(0, 1)), [(0, 0.95, 0.045)], dice.uniform(0.8, 1.12), 0.75)
        for _ in range(6):
            blossom(p, np.array((lean, high)) + dice.normal(0, 0.062, 2) + (0, 0.05), dice.uniform(0.078, 0.10), color("#f0a3bd") * dice.uniform(0.85, 1.1), 5, "#f6e4a8")
    return p.finish()


def painted_tiles():
    """Wall tiles of 25 cm, white with tulips and stars in blue, turquoise and red, 1 m in all."""
    t = Tile(100)
    n = 4
    u, v = (t.x / 25) % 1, (t.y / 25) % 1
    who = (t.x // 25).astype(int) + (t.y // 25).astype(int) * n
    edge = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v)) * 25
    a, b = np.abs(u - 0.5) * 2, np.abs(v - 0.5) * 2                # the same in all four corners
    a, b = np.maximum(a, b), np.minimum(a, b)
    r, w = np.hypot(a, b), np.arctan2(b, a)
    s = 0.012
    ink = lambda d: step(s, -s, d)
    white = np.broadcast_to(color("#e9ebe4"), t.x.shape + (3,)).copy()
    blue, sea, red, green = color("#1b3f86"), color("#2b8f9c"), color("#b5382a"), color("#3a7a58")
    c = white
    star = r * (1 + 0.24 * np.cos(8 * w))
    c = mix(c, sea, ink(star - 0.36)); c = mix(c, white, ink(star - 0.29)); c = mix(c, blue, ink(star - 0.25)); c = mix(c, red, ink(r - 0.10)); c = mix(c, white, ink(r - 0.045))
    # Tulips on the axes
    tx, ty = a - 0.66, b
    petal = np.hypot(tx / 0.17, ty / (0.11 * np.clip(1 - tx * 2.2, 0.2, 2))) - 1
    c = mix(c, blue, ink((petal - 0.16) * 0.12)); c = mix(c, red, ink(petal * 0.12)); c = mix(c, white, ink(np.hypot((tx + 0.02) / 0.08, ty / 0.026) * 0.1 - 0.1))
    c = mix(c, green, ink(np.abs(b - 0.0) - 0.012) * (a > 0.40) * (a < 0.50))
    # Leaves on the diagonals, a quarter of a star in the corners
    p, q = (a + b) / 2 ** 0.5, (a - b) / 2 ** 0.5
    for off in (0.0, 0.12):
        leaf = np.hypot((p - 0.72 - off * 0.3) / 0.22, (q - off) / 0.045) - 1
        c = mix(c, green if off else sea, ink(leaf * 0.05))
    corner = np.hypot(1 - a, 1 - b)
    c = mix(c, blue, ink(corner - 0.27)); c = mix(c, white, ink(corner - 0.22)); c = mix(c, sea, ink(corner - 0.17)); c = mix(c, red, ink(corner - 0.08))
    c = mix(c, blue, ink(np.abs(np.maximum(a, b) - 0.965) - 0.010))
    c = c * (0.90 + 0.16 * t.clouds(6, 4, 201))[..., None] * each(who, 5, 0.90, 1.06)[..., None]
    _, fine, _ = t.cells(2.6, 21, 0.95)
    craze = line(fine, 0.03) * step(0.45, 0.65, t.clouds(20, 3, 202))
    c = mix(c, c * 0.72, 0.6 * craze)
    joint = step(0.16, 0.07, edge)
    chip = step(0.62, 0.7, t.clouds(3, 4, 203)) * step(1.3, 0.3, edge)
    c = mix(mix(c, color("#c09a78"), chip), color("#a89c86"), joint)
    height = 0.12 * step(0.0, 0.5, edge) - 0.06 * chip + (t.clouds(5, 3, 204) - 0.5) * 0.05 + each(who, 6, -0.03, 0.03)
    return t, c, mix(0.16 + 0.1 * t.clouds(9, 3, 205), 0.9, np.maximum(joint, chip)), height, joint, 1 - 0.4 * joint


os.makedirs(OUT, exist_ok=True)
parts = [plane(31), plane(32), cypress(), vine(), geranium(35), geranium(36), flower_head(37, "#c4231f"), flower_head(47, "#d95a8c"),
         bougainvillea(0), bougainvillea(1), grass(0), grass(1), olive(), palm(), dry(), oleander()]
for k, name in enumerate(("T_Leaves", "T_LeavesShape")):
    whole = np.concatenate([np.concatenate([part[k] for part in parts[row * 4:row * 4 + 4]], 1) for row in range(4)], 0)
    paint.save(os.path.join(OUT, f"{name}.png"), whole, screen=k == 0)
    if k == 0:
        shown = whole[..., :3] * whole[..., 3:] + np.array((0.25, 0.32, 0.45)) * (1 - whole[..., 3:])
        paint.save(os.path.join(OUT, "look-leaves.png"), shown[::2, ::2])
print("LOOK leaves", flush=True)
t, c, rough, height, mask, light = painted_tiles()
paint.save(os.path.join(OUT, "T_Tiles.png"), np.concatenate((c, rough[..., None]), -1))
paint.save(os.path.join(OUT, "T_TilesShape.png"), np.concatenate((t.normals(height), mask[..., None], light[..., None]), -1), screen=False)
print("DONE")
