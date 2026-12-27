"""Builds things from parts, in Unreal's directions: X forward, Y right, Z up, in cm.

Every part names what it is made of ("Wood", "Plaster"); the materials in Tools/import_town.py go by those names. Texture
coordinates are in meters. A part's color tints its material; DYED parts take the color chosen where the thing is placed.
"""
import os
import zlib

import bpy
import numpy as np

from liman_paint import color as linear
from liman_paint import unit

DYED = (1.0, 1.0, 1.0, 0.0)
ACCENT, THIRD = (1.0, 1.0, 1.0, 0.55), (1.0, 1.0, 1.0, 0.8)  # a second and a third color chosen where the thing is placed
WHITE = (1.0, 1.0, 1.0, 1.0)
GRAINED = ("Wood", "Paint")  # Boards: the grain runs along them, and each is cut from another place.


def dyed(shade):
    return (shade, shade, shade, 0.0)


def paint(color, shade=1.0):
    """A color from '#a08060' or from numbers, as red, green, blue and 1."""
    c = np.array((*linear(color), 1.0) if isinstance(color, str) else color, float)
    if c.ndim == 1:
        c = c * (shade, shade, shade, 1)
    return c


def turned(yaw=0.0, pitch=0.0, roll=0.0):
    """Where X, Y and Z point after a turn, as rows. Pitch raises X, yaw turns X to Y, roll lowers Y, as in Unreal."""
    (cp, sp), (cy, sy), (cr, sr) = ((np.cos(a), np.sin(a)) for a in np.radians((pitch, yaw, roll)))
    return np.array(((cp * cy, cp * sy, sp), (sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp), (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp)))


class Build:
    def __init__(self, name):
        self.name, self.parts, self.hulls = name, [], []
        self.dice = np.random.default_rng(zlib.crc32(name.encode()))

    # ---- Any shape

    def add(self, slot, color, p, n, uv, faces, at=(0, 0, 0), axes=None):
        """`faces` have three or four corners. Which way round does not matter: `n` says which side is out."""
        p, n, uv, faces = np.asarray(p, float), np.asarray(n, float), np.asarray(uv, float), np.asarray(faces, int)
        if faces.shape[1] == 4:
            faces = np.concatenate((faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]))
        if axes is not None:
            p, n = p @ axes, n @ axes
        p = p + np.asarray(at, float)
        a, b, c = p[faces[:, 0]], p[faces[:, 1]], p[faces[:, 2]]
        out = np.cross(b - a, c - a)
        size = np.linalg.norm(out, axis=1)
        wrong = (out * n[faces].sum(1)).sum(1) < 0
        faces[wrong] = faces[wrong][:, ::-1]
        faces = faces[size > 1e-7]
        color = paint(color)
        self.parts.append((slot, p, n, uv, np.broadcast_to(color, (len(p), 4)), faces))
        return self

    def put(self, other, at=(0, 0, 0), yaw=0.0, pitch=0.0, roll=0.0, scale=1.0, tint=None, color=None, solid=True):
        """Adds a copy of another build. `color` replaces its colors where they are DYED."""
        axes, at = turned(yaw, pitch, roll), np.asarray(at, float)
        for slot, p, n, uv, c, faces in other.parts:
            if color is not None:
                c = np.where(c[:, 3:] < 0.5, paint(color) * (*c[0, :3], 1), c)
            if tint is not None:
                c = c * np.array((*np.broadcast_to(tint, 3), 1))
            self.parts.append((slot, (p * scale) @ axes + at, n @ axes, uv, c, faces))
        if solid:
            self.hulls += [(h * scale) @ axes + at for h in other.hulls]
        return self

    def hull(self, points):
        """Something to walk on and bump into: the space around these points."""
        self.hulls.append(np.asarray(points, float))

    def solid(self, low, high):
        self.hull([(x, y, z) for x in (low[0], high[0]) for y in (low[1], high[1]) for z in (low[2], high[2])])

    def bar(self, a, b, radius):
        """Something solid and thin from one place to another."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        along = (b - a) / np.linalg.norm(b - a)
        side = np.cross(along, (0, 0, 1) if abs(along[2]) < 0.9 else (1, 0, 0)); side /= np.linalg.norm(side)
        up = np.cross(side, along)
        self.hull([end + (side * np.cos(t) + up * np.sin(t)) * radius for end in (a, b) for t in np.arange(8) * np.pi / 4 + np.pi / 8])

    def drum(self, profile, at=(0, 0, 0), detail=10, squash=(1, 1), yaw=0.0):
        """Something solid turned on a lathe: from each (radius, height) to the next."""
        t = np.arange(detail) * 2 * np.pi / detail + np.radians(yaw)
        ring = lambda r, z: [(at[0] + r * np.cos(k) * squash[0], at[1] + r * np.sin(k) * squash[1], at[2] + z) for k in t]
        for low, top in zip(profile, profile[1:]):
            self.hull(ring(*low) + ring(*top))

    def hoop(self, inner, outer, high, at=(0, 0, 0), detail=8):
        """Something solid lying round an open middle, such as a coil of rope."""
        t = np.arange(detail + 1) * 2 * np.pi / detail
        for a, b in zip(t, t[1:]):
            self.hull([(at[0] + r * np.cos(k), at[1] + r * np.sin(k), at[2] + z) for r in (inner, outer) for k in (a, b) for z in (0, high)])

    def covering(self, points, thick=4.0):
        """Something thin and solid, such as an awning, from rows of places on top of it."""
        points = np.asarray(points, float)
        for a, b in zip(points, points[1:]):
            self.hull([(*q[:2], q[2] - low) for row in (a, b) for q in row for low in (0, thick)])

    # ---- Shapes

    def box(self, slot, color, size, at=(0, 0, 0), yaw=0.0, pitch=0.0, roll=0.0, edge=0.5, grain=None, solid=False, own=None, taper=(1, 1)):
        """Stands on its base, with worn edges. `grain` is the axis the grain runs along, else the longest. `taper` narrows the top."""
        size = np.asarray(size, float)
        half = size / 2
        edge = min(edge, *(size * 0.3))
        axes = turned(yaw, pitch, roll)
        own = slot in GRAINED if own is None else own
        g = "xyz".index(grain) if grain else int(np.argmax(size))
        p, n, uv = [], [], []
        off = self.dice.uniform(0, 7, 2) if own else (0, 0)
        index = {}
        for axis in range(3):
            a, b = (axis + 1) % 3, (axis + 2) % 3
            if axis == 1:
                a, b = b, a
            for s in (-1, 1):
                for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    q = np.zeros(3)
                    q[axis], q[a], q[b] = s * half[axis], sa * (half[a] - edge), sb * (half[b] - edge)
                    index[(axis, s, *(np.sign(np.array([(s if k == axis else sa if k == a else sb) for k in range(3)])).astype(int)))] = len(p)
                    if q[2] > 0:
                        q[:2] *= taper
                    m = np.zeros(3); m[axis] = s
                    where = q if own else q @ axes + np.asarray(at) + (0, 0, half[2])
                    if own:
                        along, across = (g, a if b == g else b) if axis != g else (b, a)
                        t = np.array((where[across], where[along] * (1 if axis != g else 0.15)))
                    else:
                        t = np.array((where[a], where[b]))
                    p.append(q + (0, 0, half[2])); n.append(m); uv.append(t / 100 + off)
        faces = [(i, i + 1, i + 2, i + 3) for i in range(0, 24, 4)]
        if edge > 0:
            for axis in range(3):                                      # the twelve edges run along `axis`
                a, b = (axis + 1) % 3, (axis + 2) % 3
                for sa in (-1, 1):
                    for sb in (-1, 1):
                        def corner(face, end):
                            key = [0, 0, 0]; key[axis], key[a], key[b] = end, sa, sb
                            return index[(face, key[face], *key)]
                        faces.append((corner(a, -1), corner(a, 1), corner(b, 1), corner(b, -1)))
            tips = [(index[(0, x, x, y, z)], index[(1, y, x, y, z)], index[(2, z, x, y, z)], index[(2, z, x, y, z)]) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
            faces += tips
        self.add(slot, color, p, n, uv, faces, at, axes)
        if solid:
            self.hull([np.array((x * half[0], y * half[1], z)) @ axes + np.asarray(at) for x in (-1, 1) for y in (-1, 1) for z in (0, size[2])])
        return self

    def lathe(self, slot, color, profile, at=(0, 0, 0), yaw=0.0, pitch=0.0, roll=0.0, detail=20, sharp=35.0, squash=(1, 1), solid=False):
        """A shape turned around Z. `profile` is a line of (radius, height) from the bottom up the outside."""
        q = np.asarray(profile, float)
        d = np.diff(q, axis=0)
        keep = np.linalg.norm(d, axis=1) > 1e-6
        q, d = np.concatenate((q[:1], q[1:][keep])), d[keep]
        out = unit(np.stack((d[:, 1], -d[:, 0]), 1))
        angle = np.linspace(0, 2 * np.pi, detail + 1)
        cos, sin, wide = np.cos(angle), np.sin(angle), max(q[:, 0].max(), 0.1) * 2 * np.pi / 100
        walked = np.concatenate(([0], np.cumsum(np.linalg.norm(d, axis=1)))) / 100
        p, n, uv, faces = [], [], [], []
        off = self.dice.uniform(0, 5, 2)
        for i in range(len(d)):
            ends = []
            for k, other in ((i, i - 1), (i + 1, i + 1)):
                m = out[i]
                if 0 <= other < len(d) and out[i] @ out[other] > np.cos(np.radians(sharp)):
                    m = unit(out[i] + out[other])
                ends.append(len(p) * (detail + 1))
                p.append(np.stack((q[k, 0] * cos * squash[0], q[k, 0] * sin * squash[1], 0 * cos + q[k, 1]), 1))
                n.append(np.stack((m[0] * cos / squash[0], m[0] * sin / squash[1], 0 * cos + m[1]), 1))
                uv.append(np.stack((angle / (2 * np.pi) * wide, 0 * angle + walked[k]), 1) + off)
            a, b = ends
            r = np.arange(detail)
            faces.append(np.stack((a + r, a + r + 1, b + r + 1, b + r), 1))
        n = unit(np.concatenate(n))
        self.add(slot, color, np.concatenate(p), n, np.concatenate(uv), np.concatenate(faces), at, turned(yaw, pitch, roll))
        if solid:
            r, axes = q[:, 0].max(), turned(yaw, pitch, roll)
            ring = np.linspace(0, 2 * np.pi, 11)[:-1]
            self.hull([np.array((r * np.cos(t) * squash[0], r * np.sin(t) * squash[1], z)) @ axes + np.asarray(at) for t in ring for z in (q[:, 1].min(), q[:, 1].max())])
        return self

    def tube(self, slot, color, path, radius, detail=8, close=True):
        """A rope, a pipe or a branch along a path. `radius` is one number, or one for each place."""
        p = np.asarray(path, float)
        r = np.broadcast_to(np.asarray(radius, float), len(p))
        ahead = np.gradient(p, axis=0) if len(p) > 2 else np.repeat((p[1] - p[0])[None], 2, 0)
        ahead = unit(ahead)
        side = np.cross(ahead[0], (0, 0, 1) if abs(ahead[0][2]) < 0.9 else (1, 0, 0))
        sides = []
        for t in ahead:
            side = unit(side - t * (side @ t))
            sides.append(side)
        sides = np.array(sides); ups = np.cross(sides, ahead)
        a = np.linspace(0, 2 * np.pi, detail + 1)
        out = sides[:, None] * np.cos(a)[None, :, None] + ups[:, None] * np.sin(a)[None, :, None]
        points = p[:, None] + out * r[:, None, None]
        along = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1)))) / 100
        uv = np.stack(np.broadcast_arrays(a[None] / (2 * np.pi) * r.max() * 2 * np.pi / 100, along[:, None]), -1) + self.dice.uniform(0, 5, 2)
        i, k = np.meshgrid(np.arange(len(p) - 1), np.arange(detail), indexing="ij")
        w = detail + 1
        faces = np.stack((i * w + k, i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k), -1).reshape(-1, 4)
        self.add(slot, color, points.reshape(-1, 3), out.reshape(-1, 3), uv.reshape(-1, 2), faces)
        if close:
            for end, s in ((0, -1), (-1, 1)):
                ring = np.concatenate((points[end], p[end][None]))
                flat = np.concatenate((np.stack((np.cos(a), np.sin(a)), 1), ((0, 0),))) * r[end] / 100
                self.add(slot, color, ring, np.repeat(ahead[end][None] * s, len(ring), 0), flat, [(m, m + 1, detail + 1) for m in range(detail)])
        return self

    def rope(self, slot, color, a, b, sag, radius, count=12, detail=6):
        t = np.linspace(0, 1, count)[:, None]
        path = np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t
        path[:, 2] -= sag * 4 * (t * (1 - t))[:, 0]
        return self.tube(slot, color, path, radius, detail, close=False)

    def sheet(self, slot, color, points, thick=0.4, uv=None):
        """Cloth or a curved panel from a grid of points. It has two sides, `thick` cm apart."""
        p = np.asarray(points, float)
        rows, cols = p.shape[:2]
        n = unit(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
        if uv is None:
            u = np.concatenate((np.zeros((rows, 1)), np.cumsum(np.linalg.norm(np.diff(p, axis=1), axis=2), 1)), 1)
            v = np.concatenate((np.zeros((1, cols)), np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=2), 0)), 0)
            uv = np.stack((u, v), -1) / 100 + self.dice.uniform(0, 5, 2)
        i, k = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
        faces = np.stack((i * cols + k, i * cols + k + 1, (i + 1) * cols + k + 1, (i + 1) * cols + k), -1).reshape(-1, 4)
        color = paint(color)
        color = color.reshape(-1, 4) if color.ndim == 3 else color
        uv = np.asarray(uv, float).reshape(-1, 2)
        for s in (1, -1) if thick else (1,):
            self.add(slot, color, (p + n * s * thick / 2).reshape(-1, 3), (n * s).reshape(-1, 3), uv, faces)
        if thick:
            rim = np.concatenate([np.arange(cols), np.arange(1, rows) * cols + cols - 1, np.arange(cols - 2, -1, -1) + (rows - 1) * cols, np.arange(rows - 2, -1, -1) * cols])
            q, m = p.reshape(-1, 3)[rim], n.reshape(-1, 3)[rim]
            out = unit(np.cross(np.gradient(q, axis=0), m))
            out *= np.sign((out * (q - q.mean(0))).sum())
            k = len(rim)
            c = color[np.concatenate((rim, rim))] if color.ndim == 2 else color
            self.add(slot, c, np.concatenate((q + m * thick / 2, q - m * thick / 2)), np.concatenate((out, out)), np.concatenate((uv[rim], uv[rim])),
                     [(a, a + 1, k + a + 1, k + a) for a in range(k - 1)])
        return self

    def plank(self, slot, color, outline, thick, at=(0, 0, 0), yaw=0.0, pitch=0.0, roll=0.0):
        """A board of any outline in the XZ plane, seen from the side: brackets, gables, letters. Outlines may not cross themselves."""
        q = np.asarray(outline, float)
        axes = turned(yaw, pitch, roll)
        off = self.dice.uniform(0, 7, 2) if slot in GRAINED else 0
        faces = _ears(q)
        flat = q / 100 + off
        for s in (-1, 1):
            p = np.stack((q[:, 0], np.full(len(q), s * thick / 2), q[:, 1]), 1)
            self.add(slot, color, p, np.repeat([(0, s, 0)], len(q), 0), flat, faces, at, axes)
        turn = 1 if _area(q) > 0 else -1
        for i in range(len(q)):
            a, b = q[i], q[(i + 1) % len(q)]
            m = unit(np.array((b[1] - a[1], 0, a[0] - b[0]))) * turn
            p = [(a[0], -thick / 2, a[1]), (b[0], -thick / 2, b[1]), (b[0], thick / 2, b[1]), (a[0], thick / 2, a[1])]
            w = np.linalg.norm(b - a)
            self.add(slot, color, p, [m] * 4, np.array(((0, 0), (0, w), (thick, w), (thick, 0))) / 100 + off, [(0, 1, 2, 3)], at, axes)
        return self

    def wall(self, slot, color, at, along, wide, high, holes=()):
        """An upright wall from a corner, `along` a direction, facing right of it. Holes are (from, to, bottom, top, depth), with sides."""
        at, along = np.asarray(at, float), unit(np.asarray(along, float))
        out = np.cross(along, (0, 0, 1))
        us = sorted({0.0, float(wide), *(float(v) for h in holes for v in h[:2])})
        zs = sorted({0.0, float(high), *(float(v) for h in holes for v in h[2:4])})
        p, uv, faces = [], [], []

        def flat(corners, normal, coordinates):
            self.add(slot, color, corners, [normal] * 4, np.asarray(coordinates) / 100, [(0, 1, 2, 3)])
        for u0, u1 in zip(us, us[1:]):
            for z0, z1 in zip(zs, zs[1:]):
                if not any(h[0] <= u0 and u1 <= h[1] and h[2] <= z0 and z1 <= h[3] for h in holes):
                    faces.append(np.arange(4) + len(p))
                    p += [at + along * u + (0, 0, z) for u, z in ((u0, z0), (u1, z0), (u1, z1), (u0, z1))]
                    uv += [(u, z) for u, z in ((u0, z0), (u1, z0), (u1, z1), (u0, z1))]
        world = np.array(uv) + ((at @ along), at[2])
        self.add(slot, color, p, [out] * len(p), world / 100, faces)
        for u0, u1, z0, z1, deep in holes:
            for (ua, za), (ub, zb), normal in (((u0, z0), (u0, z1), along), ((u1, z0), (u1, z1), -along), ((u0, z0), (u1, z0), (0, 0, 1)), ((u0, z1), (u1, z1), (0, 0, -1))):
                a, b = at + along * ua + (0, 0, za), at + along * ub + (0, 0, zb)
                long = np.linalg.norm(b - a)
                flat([a, b, b - out * deep, a - out * deep], np.asarray(normal, float), ((0, 0), (0, long), (deep, long), (deep, 0)) if za != zb else ((0, 0), (long, 0), (long, deep), (0, deep)))
        return self

    def cards(self, slot, places, facing, up, size, cell, cells, color=WHITE, round_from=None):
        """Flat pictures of leaves, one of `cells` (columns, rows) each. `round_from` lights them as one round crown."""
        places, facing = np.asarray(places, float), unit(np.asarray(facing, float))
        size = np.broadcast_to(np.asarray(size, float), len(places))[:, None]
        side = unit(np.cross(np.broadcast_to(np.asarray(up, float), facing.shape), facing))
        top = np.cross(facing, side)
        cell = np.broadcast_to(np.asarray(cell), len(places))
        corner = np.array(((-0.5, 0), (0.5, 0), (0.5, 1), (-0.5, 1)))
        p = (places[:, None] + side[:, None] * corner[None, :, :1] * size[:, None] + top[:, None] * corner[None, :, 1:] * size[:, None]).reshape(-1, 3)
        base = np.stack((cell % cells[0], cell // cells[0]), 1)
        uv = ((base[:, None] + corner[None] + (0.5, 0)) / cells).reshape(-1, 2)
        n = np.repeat(facing, 4, 0) if round_from is None else unit(p - np.asarray(round_from, float))
        c = paint(color)
        c = np.repeat(np.broadcast_to(c, (len(places), 4)), 4, 0)
        faces = np.arange(len(p)).reshape(-1, 4)
        faces = np.concatenate((faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]))
        self.parts.append((slot, p, n, uv, c, faces))  # Seen from both sides, so it does not matter which way they turn.
        return self

    def inside_out(self):
        """Turns the last shape around, to be seen from inside."""
        slot, p, n, uv, c, faces = self.parts[-1]
        self.parts[-1] = (slot, p, -n, uv, c, faces[:, ::-1])
        return self

    # ---- Out

    def triangles(self):
        return sum(len(part[5]) for part in self.parts)

    def bounds(self):
        p = np.concatenate([part[1] for part in self.parts])
        return p.min(0), p.max(0)

    def to_blender(self):
        """One object, turned from Unreal's left-handed directions to Blender's right-handed ones, and its hulls."""
        slots = list(dict.fromkeys(part[0] for part in self.parts))
        start = np.cumsum([0] + [len(part[1]) for part in self.parts])
        p, n, uv, c = (np.concatenate([part[k] for part in self.parts]) for k in (1, 2, 3, 4))
        faces = np.concatenate([part[5] + s for part, s in zip(self.parts, start)])[:, ::-1]
        slot = np.concatenate([np.full(len(part[5]), slots.index(part[0])) for part in self.parts])
        flip = np.array((1, -1, 1))
        mesh = bpy.data.meshes.new(self.name)
        mesh.vertices.add(len(p)); mesh.loops.add(faces.size); mesh.polygons.add(len(faces))
        mesh.vertices.foreach_set("co", (p * flip).astype(np.float32).ravel())
        mesh.loops.foreach_set("vertex_index", faces.ravel().astype(np.int32))
        mesh.polygons.foreach_set("loop_start", np.arange(0, faces.size, 3, dtype=np.int32))
        mesh.polygons.foreach_set("material_index", slot.astype(np.int32))
        mesh.uv_layers.new(name="Map").uv.foreach_set("vector", uv[faces.ravel()].astype(np.float32).ravel())
        mesh.color_attributes.new("Color", "FLOAT_COLOR", "CORNER").data.foreach_set("color", c[faces.ravel()].astype(np.float32).ravel())
        for name in slots:
            mesh.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
        mesh.update()
        mesh.validate(clean_customdata=False)
        mesh.normals_split_custom_set_from_vertices(unit(n * flip).tolist())
        made = [bpy.data.objects.new(self.name, mesh)]
        for i, points in enumerate(self.hulls):
            made.append(_hull(f"UCX_{self.name}_{i:02}", points * flip))
        for thing in made:
            bpy.context.scene.collection.objects.link(thing)
        return made

    def save(self, folder):
        """Writes SM_<name>.fbx."""
        made = self.to_blender()
        bpy.context.view_layer.update()
        for thing in bpy.context.view_layer.objects:
            thing.select_set(thing in made)
        if not all(thing.select_get() for thing in made):
            raise RuntimeError(f"{self.name} would be saved without all its parts")
        bpy.context.view_layer.objects.active = made[0]
        os.makedirs(folder, exist_ok=True)
        # Unreal keeps 8 bits of each color. As roots of half the value, dark ones stay true and up to 2 fits. The materials undo it.
        layer = made[0].data.color_attributes["Color"]
        true = np.empty(len(layer.data) * 4, np.float32); layer.data.foreach_get("color", true)
        packed = true.reshape(-1, 4).copy(); packed[:, :3] = np.sqrt(np.clip(packed[:, :3] / 2, 0, 1))
        layer.data.foreach_set("color", packed.ravel())
        bpy.ops.export_scene.fbx(filepath=os.path.join(folder, f"{self.name}.fbx"), use_selection=True, object_types={"MESH"}, mesh_smooth_type="OFF",
                                 colors_type="LINEAR", bake_anim=False, use_tspace=False, axis_forward="-Z", axis_up="Y", apply_unit_scale=True)
        layer.data.foreach_set("color", true)
        for thing in made[1:]:
            bpy.data.objects.remove(thing)
        print(f"LOOK {self.name}: {self.triangles()} triangles, {len(self.hulls)} hulls", flush=True)
        return made[0]


def _hull(name, points):
    import bmesh
    b = bmesh.new()
    for v in np.unique(points.round(3), axis=0):
        b.verts.new(v)
    bmesh.ops.convex_hull(b, input=b.verts)
    mesh = bpy.data.meshes.new(name)
    b.to_mesh(mesh)
    b.free()
    return bpy.data.objects.new(name, mesh)


def _area(q):
    x, y = q[:, 0], q[:, 1]
    return 0.5 * np.sum(x * np.roll(y, -1) - np.roll(x, -1) * y)


def _ears(q):
    """Cuts an outline into triangles."""
    left, faces = list(range(len(q))), []
    if _area(q) < 0:
        left.reverse()

    def cross(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    guard = 0
    while len(left) > 3 and guard < 4000:
        for i in range(len(left)):
            a, b, c = left[i - 1], left[i], left[(i + 1) % len(left)]
            if cross(q[a], q[b], q[c]) <= 1e-9:
                continue
            if any(cross(q[a], q[b], q[k]) >= 0 and cross(q[b], q[c], q[k]) >= 0 and cross(q[c], q[a], q[k]) >= 0 for k in left if k not in (a, b, c)):
                continue
            faces.append((a, b, c)); left.pop(i)
            break
        else:
            break
        guard += 1
    faces.append(tuple(left[:3]))
    return faces
