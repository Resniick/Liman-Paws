"""For painting leaves and flowers onto the square parts of a picture: stems, leaves of any outline, and blossoms, each with its bumps and its shadow."""
import numpy as np

from liman_paint import color, mix, step, unit
from liman_tile import Tile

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


def oval(wide):
    return lambda t: 1 / np.sqrt((np.cos(t / 1) ** 2) + (np.sin(t) / wide) ** 2) * (0.85 + 0.15 * np.cos(t))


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
