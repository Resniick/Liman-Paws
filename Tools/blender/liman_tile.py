"""Pictures that repeat without a seam, drawn by formulas. x goes right and y goes up; all sizes are in cm."""
import numpy as np

from liman_paint import step, unit


class Tile:
    """A piece of surface, `wide` by `high` cm, that continues on its other side."""

    def __init__(self, wide, high=None, pixels=2048):
        self.wide, self.high = wide, high or wide
        self.cols, self.rows = pixels, int(round(pixels * self.high / wide))
        self.cm = wide / pixels
        self.x, self.y = np.meshgrid((np.arange(self.cols, dtype=np.float32) + 0.5) * self.cm, (np.arange(self.rows, dtype=np.float32) + 0.5) * self.cm)

    def _cells(self, grain):
        grain = np.broadcast_to(np.asarray(grain, float), 2)
        return max(1, int(round(self.wide / grain[0]))), max(1, int(round(self.high / grain[1])))

    def noise(self, grain, seed=1):
        """Soft bumps about `grain` cm wide, or (wide, high) for long ones. 0 to 1, 0.5 on average."""
        nx, ny = self._cells(grain)
        a = np.random.default_rng(seed).uniform(0, 2 * np.pi, (ny, nx))
        gx, gy = np.cos(a).astype(np.float32), np.sin(a).astype(np.float32)
        u, v = self.x[0] / self.wide * nx, self.y[:, 0] / self.high * ny
        i, j = u.astype(int), v.astype(int)
        fx, fy = (u - i).astype(np.float32), (v - j).astype(np.float32)[:, None]
        sx, sy = fx ** 3 * (fx * (fx * 6 - 15) + 10), fy ** 3 * (fy * (fy * 6 - 15) + 10)

        def corner(dx, dy):
            at = np.ix_((j + dy) % ny, (i + dx) % nx)
            return gx[at] * (fx - dx) + gy[at] * (fy - dy)
        low = corner(0, 0) * (1 - sx) + corner(1, 0) * sx
        high = corner(0, 1) * (1 - sx) + corner(1, 1) * sx
        return (low * (1 - sy) + high * sy) * 0.75 + 0.5

    def clouds(self, grain, octaves=4, seed=1, rough=0.5):
        grain, total, weight = np.broadcast_to(np.asarray(grain, float), 2), 0, 0
        for o in range(octaves):
            if grain.min() / 2 ** o < self.cm * 1.5:
                break
            total = total + (self.noise(grain / 2 ** o, seed * 31 + o) - 0.5) * rough ** o
            weight += rough ** (2 * o)
        return np.clip(total / weight ** 0.5 * 1.1 + 0.5, 0, 1)

    def ridges(self, grain, octaves=5, seed=1):
        """Sharp crests with round valleys, as on rock."""
        grain, total, share = np.broadcast_to(np.asarray(grain, float), 2), 0, 1.0
        for o in range(octaves):
            r = 1 - np.abs(self.noise(grain / 2 ** o, seed * 37 + o) - 0.5) * 2.6
            total, share = total + r * share, share * 0.5
        return np.clip(total / 2, 0, 1)

    def bend(self, field, dx, dy):
        """The field as seen from places moved by dx and dy cm."""
        u, v = (self.x + dx) / self.cm - 0.5, (self.y + dy) / self.cm - 0.5
        i, j = np.floor(u).astype(int), np.floor(v).astype(int)
        fx, fy = (u - i), (v - j)
        if field.ndim == 3:
            fx, fy = fx[..., None], fy[..., None]
        i0, i1, j0, j1 = i % self.cols, (i + 1) % self.cols, j % self.rows, (j + 1) % self.rows
        return (field[j0, i0] * (1 - fx) + field[j0, i1] * fx) * (1 - fy) + (field[j1, i0] * (1 - fx) + field[j1, i1] * fx) * fy

    def blur(self, field, radius):
        fx, fy = np.fft.rfftfreq(self.cols, self.cm), np.fft.fftfreq(self.rows, self.cm)[:, None]
        return np.fft.irfft2(np.fft.rfft2(field) * np.exp(-2 * (np.pi * radius) ** 2 * (fx ** 2 + fy ** 2)), field.shape).astype(np.float32)

    def normals(self, height):
        """Red and green of a normal map, green down. Height is in cm, so slopes are true."""
        dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / (2 * self.cm)
        dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / (2 * self.cm)
        n = unit(np.stack((-dx, dy, np.ones_like(height)), -1))
        return n[..., :2] * 0.5 + 0.5

    def shade(self, height, *reach):
        """How much light reaches each place: 1 in the open, less in joints and holes."""
        open_ = 1.0
        for r in reach:
            open_ = open_ * np.clip(1 - np.maximum(self.blur(height, r) - height, 0) / r * 1.1, 0.12, 1)
        return open_

    def cells(self, grain, seed=1, loose=0.8):
        """Irregular stones. Gives each place the number of its stone, how far inside it is, and where it is from the middle."""
        nx, ny = self._cells(grain)
        dice = np.random.default_rng(seed)
        px, py = dice.uniform(0.5 - loose / 2, 0.5 + loose / 2, (2, ny, nx)).astype(np.float32)
        w, h = self.wide / nx, self.high / ny
        i, j = (self.x / w).astype(int), (self.y / h).astype(int)
        best, mx, my, who = np.full(self.x.shape, 1e9, np.float32), 0, 0, 0
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                ii, jj = (i + a) % nx, (j + b) % ny
                dx, dy = (i + a + px[jj, ii]) * w - self.x, (j + b + py[jj, ii]) * h - self.y
                d = (dx * nx / self.wide) ** 2 + (dy * ny / self.high) ** 2
                near = d < best
                best, mx, my = np.where(near, d, best), np.where(near, dx, mx), np.where(near, dy, my)
                who = np.where(near, jj * nx + ii, who)
        edge = np.full(self.x.shape, 1e9, np.float32)
        for a in (-2, -1, 0, 1, 2):
            for b in (-2, -1, 0, 1, 2):
                ii, jj = (i + a) % nx, (j + b) % ny
                dx, dy = (i + a + px[jj, ii]) * w - self.x, (j + b + py[jj, ii]) * h - self.y
                ax, ay = (dx - mx), (dy - my)
                long = np.hypot(ax, ay)
                away = np.where(long > 1e-3, ((dx + mx) * ax + (dy + my) * ay) / 2 / np.maximum(long, 1e-3), 1e9)
                edge = np.minimum(edge, away)
        return who, edge, (-mx, -my)

    def courses(self, heights, lengths, seed=1, corner=2.0, wobble=0.0):
        """Stones laid in rows. `heights` and `lengths` are ranges in cm. Gives the same as `cells`."""
        dice = np.random.default_rng(seed)

        def split(total, low, high):
            parts = dice.uniform(low, high, int(round(total / ((low + high) / 2))))
            return np.concatenate(([0], np.cumsum(parts / parts.sum() * total)))
        x, y = self.x, self.y
        if wobble:
            x, y = x + (self.clouds(18, 3, seed + 5) - 0.5) * wobble * 2, y + (self.clouds(18, 3, seed + 6) - 0.5) * wobble * 2
        rows = split(self.high, *heights)
        y = y % self.high
        row = np.clip(np.searchsorted(rows, y, "right") - 1, 0, len(rows) - 2)
        who, edge, ox, oy = (np.zeros(self.x.shape, t) for t in (int, np.float32, np.float32, np.float32))
        for r in range(len(rows) - 1):
            here = row == r
            cuts, off = split(self.wide, *lengths), dice.uniform(0, self.wide)
            u = (x[here] + off) % self.wide
            k = np.clip(np.searchsorted(cuts, u, "right") - 1, 0, len(cuts) - 2)
            halfx, halfy = (cuts[k + 1] - cuts[k]) / 2, (rows[r + 1] - rows[r]) / 2
            dx, dy = u - (cuts[k] + cuts[k + 1]) / 2, y[here] - (rows[r] + rows[r + 1]) / 2
            qx, qy = np.abs(dx) - halfx + corner, np.abs(dy) - halfy + corner
            edge[here] = corner - np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) - np.minimum(np.maximum(qx, qy), 0)
            who[here], ox[here], oy[here] = r * 64 + k, dx, dy
        return who, edge, (ox, oy)


def each(who, seed, low=0.0, high=1.0):
    """A number of its own for every stone."""
    return np.random.default_rng(seed).uniform(low, high, int(who.max()) + 1).astype(np.float32)[who]


def line(x, wide):
    """1 on a line, 0 beside it."""
    return step(wide, wide * 0.4, np.abs(x))
