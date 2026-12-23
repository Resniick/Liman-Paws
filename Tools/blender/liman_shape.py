"""Solid shapes as distance fields, for sculpting by numbers. Sizes in cm.

A field is a grid of numbers: below zero is inside. Shapes melt together with `join`, so a leg grows out of a body
without a seam. `to_mesh` turns the result into a mesh.
"""
import bpy
import numpy as np
import openvdb


class Field:
    def __init__(self, low, high, step):
        self.low, self.step = np.array(low, np.float32), step
        self.count = np.ceil((np.array(high) - self.low) / step).astype(int) + 1
        self.value = np.full(self.count, 9.0, np.float32)

    def _part(self, low, high):
        """The piece of the grid around a shape, and the x, y and z of its points."""
        a = np.clip(((np.array(low) - self.low) / self.step).astype(int), 0, self.count - 1)
        b = np.clip(((np.array(high) - self.low) / self.step).astype(int) + 2, 1, self.count)
        axes = [self.low[i] + self.step * np.arange(a[i], b[i], dtype=np.float32) for i in range(3)]
        return tuple(slice(a[i], b[i]) for i in range(3)), np.meshgrid(*axes, indexing="ij", sparse=True)

    def join(self, shape, melt=1.0):
        """Adds a shape. `melt` is how far, in cm, the two flow into each other."""
        distance, low, high = shape
        where, (x, y, z) = self._part(np.array(low) - melt - 1, np.array(high) + melt + 1)
        old, new = self.value[where], distance(x, y, z).astype(np.float32)
        if melt <= 0:
            self.value[where] = np.minimum(old, new)
            return
        h = np.clip(0.5 + 0.5 * (old - new) / melt, 0, 1)
        self.value[where] = old + (new - old) * h - melt * h * (1 - h)

    def cut(self, shape, melt=0.2):
        distance, low, high = shape
        where, (x, y, z) = self._part(np.array(low) - melt - 1, np.array(high) + melt + 1)
        old, new = self.value[where], -distance(x, y, z).astype(np.float32)
        h = np.clip(0.5 - 0.5 * (old - new) / max(melt, 1e-3), 0, 1)
        self.value[where] = old + (new - old) * h + melt * h * (1 - h)

    def at(self, p):
        """The distance at any places, a row of x, y and z for each."""
        q = np.clip((np.asarray(p, np.float32) - self.low) / self.step, 0, self.count - 1.001)
        i = q.astype(int)
        t = q - i
        out = 0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    w = (t[:, 0] if dx else 1 - t[:, 0]) * (t[:, 1] if dy else 1 - t[:, 1]) * (t[:, 2] if dz else 1 - t[:, 2])
                    out = out + w * self.value[i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz]
        return out

    def openness(self, p, n, reach=(0.4, 1.0, 2.2)):
        """How much light reaches places on the surface: 1 in the open, less in hollows."""
        return np.mean([np.clip(self.at(p + n * h) / h, 0, 1) for h in reach], 0)

    def to_mesh(self, name, detail=0.0):
        """`detail` from 0 to 1: how much flat areas may be simplified."""
        grid = openvdb.FloatGrid(9.0)
        grid.copyFromArray(np.clip(self.value, -9, 9).astype(np.float32))
        points, triangles, quads = grid.convertToPolygons(0.0, detail)
        points = points * self.step + self.low
        faces = quads.tolist() + triangles.tolist()
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(points.tolist(), [], faces)
        mesh.validate()
        made = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(made)
        mesh.shade_smooth()
        corner = points[np.array([f[:3] for f in faces])]
        if np.einsum("ij,ij->i", corner[:, 0], np.cross(corner[:, 1], corner[:, 2])).sum() < 0:
            mesh.flip_normals()  # Otherwise the surface faces inwards.
        return made


def _frame(x, y, z, middle, turn):
    """Points as seen from a shape that sits at `middle` and is turned by a 3 x 3 matrix with its axes as rows."""
    dx, dy, dz = x - middle[0], y - middle[1], z - middle[2]
    if turn is None:
        return dx, dy, dz
    return tuple(turn[i][0] * dx + turn[i][1] * dy + turn[i][2] * dz for i in range(3))


def axes(forward, up=(0, 0, 1)):
    """A turn from two directions: rows are forward, left and up."""
    f = np.array(forward, float); f /= np.linalg.norm(f)
    left = np.cross(up, f); left /= np.linalg.norm(left)
    return np.array([f, left, np.cross(f, left)])


def ball(middle, radii, turn=None):
    """An egg shape. `radii` is one number, or one for each axis."""
    r = np.broadcast_to(np.array(radii, float), (3,))
    def distance(x, y, z):
        a, b, c = _frame(x, y, z, middle, turn)
        k = np.sqrt((a / r[0]) ** 2 + (b / r[1]) ** 2 + (c / r[2]) ** 2)
        g = np.sqrt((a / r[0] ** 2) ** 2 + (b / r[1] ** 2) ** 2 + (c / r[2] ** 2) ** 2)
        return k * (k - 1) / np.maximum(g, 1e-4)
    big = r.max()
    return distance, np.array(middle) - big, np.array(middle) + big


def limb(a, b, ra, rb, flat=1.0, side=(0, 1, 0)):
    """A bone with flesh: round ends of radius ra and rb. `flat` below 1 makes it thinner towards `side`."""
    a, b, side = (np.array(v, float) for v in (a, b, side))
    along = b - a
    length2 = float(along @ along)
    def distance(x, y, z):
        p = [x - a[0], y - a[1], z - a[2]]
        t = np.clip((p[0] * along[0] + p[1] * along[1] + p[2] * along[2]) / length2, 0, 1)
        d = [p[i] - along[i] * t for i in range(3)]
        if flat != 1.0:
            s = d[0] * side[0] + d[1] * side[1] + d[2] * side[2]
            d = [d[i] + side[i] * s * (1 / flat - 1) for i in range(3)]
        return np.sqrt(d[0] ** 2 + d[1] ** 2 + d[2] ** 2) - (ra + (rb - ra) * t)
    r = max(ra, rb)
    return distance, np.minimum(a, b) - r, np.maximum(a, b) + r


def chain(points, radii, **more):
    """Limbs one after another, for tails and fingers."""
    return [limb(points[i], points[i + 1], radii[i], radii[i + 1], **more) for i in range(len(points) - 1)]


def smooth_curve(at, places, values):
    """Values between known places, without corners."""
    places, values = np.array(places, float), np.array(values, float)
    slopes = np.gradient(values, places)
    i = np.clip(np.searchsorted(places, at) - 1, 0, len(places) - 2)
    w = places[i + 1] - places[i]
    t = np.clip((at - places[i]) / w, 0, 1)
    return ((1 + 2 * t) * (1 - t) ** 2 * values[i] + t * (1 - t) ** 2 * w * slopes[i]
            + t * t * (3 - 2 * t) * values[i + 1] + t * t * (t - 1) * w * slopes[i + 1])


def trunk(stations):
    """A body along x. Each station: x, height of the middle, half width, half height above, half height below."""
    s = np.array(stations, float)
    s = s[np.argsort(s[:, 0])]
    def distance(x, y, z):
        middle, wide, above, below = (smooth_curve(x, s[:, 0], s[:, i]) for i in (1, 2, 3, 4))
        up = z - middle
        tall = np.where(up > 0, above, below)
        round_ = (np.sqrt((y / wide) ** 2 + (up / tall) ** 2) - 1) * np.minimum(wide, tall)
        past = np.maximum(np.maximum(s[0, 0] - x, x - s[-1, 0]), 0)
        return np.where(past > 0, np.sqrt(past ** 2 + np.maximum(round_, 0) ** 2), round_)
    big = max(s[:, 2:].max(), 1)
    return distance, (s[0, 0], -big, (s[:, 1] - big).min()), (s[-1, 0], big, (s[:, 1] + big).max())
