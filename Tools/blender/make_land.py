"""Builds the land, the bottom of the sea and the sea itself, and writes down how high the land is, so Tools/build_harbor.py can put things on it.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_land.py [map] [tile numbers] [sea]
With "map" it only draws maps of it, which takes seconds: Saved/Blender/Land/look/*.png
Output: Saved/Blender/Town/SM_Land<n>.fbx, SM_Sea.fbx and land.bin, see `write` below.
"""
import hashlib
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np

import liman_paint as paint
import town_land
import town_terrain as terrain
from liman_build import Build
from liman_paint import color, mix, step, unit

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "Land"))
TOWN = os.path.join(OUT, "..", "Town")
began = time.time()
words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
os.makedirs(os.path.join(OUT, "look"), exist_ok=True)
bpy.context.scene.unit_settings.scale_length = 0.01                   # one unit is a centimeter
world = terrain.World()
say = lambda text: print(f"LOOK {time.time() - began:5.1f} s  {text}", flush=True)
say("noise")


def slopes(x, y, z):
    """Which way the ground faces, from its own height a little further on."""
    dx, dy = np.gradient(z, x, axis=0), np.gradient(z, y, axis=1)
    return unit(np.stack((-dx, -dy, np.ones_like(z)), -1))


def chart(name, x0, x1, y0, y1, cell):
    """A map from above: north is up, inland to the right."""
    x, y = np.arange(x0, x1, cell, float), np.arange(y0, y1, cell, float)
    gx, gy = np.meshgrid(x, y, indexing="ij")
    z = terrain.height(world, gx, gy)
    n = slopes(x, y, z)
    wear = terrain.dress(world, gx, gy, z, n[..., 2])
    c = sum(wear[..., k:k + 1] * color(tint) for k, tint in enumerate(("#8fa050", "#4c5f34", "#e2cf9d")))
    c = c + np.clip(1 - wear[..., :3].sum(-1, keepdims=True), 0, 1) * color("#a58a62")
    c = mix(c, color("#a8a090"), step(0.80, 0.68, n[..., 2]))
    c = c * (0.35 + 0.9 * np.clip(n @ unit(np.array((-0.6, 0.35, 0.7))), 0, 1))[..., None]
    c = np.where((z < terrain.SEA)[..., None], mix(color("#58b8c0"), color("#1f5f86"), step(-100, -600, z)), c)
    line = np.abs(z / 200 - np.round(z / 200)) * 200 < np.maximum(np.hypot(n[..., 0], n[..., 1]) / n[..., 2] * cell * 0.4, 0.4)
    c = np.where((line & (z > terrain.SEA))[..., None], c * 0.72, c)
    for path, half, tint in ((world.road, terrain.layout.ROAD_HALF, "#3c3c42"), (world.tram, 90, "#b5342a"), (world.boards, 70, "#7a5230")):
        c = np.where((terrain.nearest(path, gx, gy)[0] < max(half, cell * 0.8))[..., None], color(tint), c)
    c = np.where(((gx > -1500) & (gx < 6000) & (gy > -6000) & (gy < 6000))[..., None], c * 0 + color("#c9a184"), c)
    c = np.where((np.hypot(gx - terrain.PEAK[0], gy - terrain.PEAK[1]) < 3300)[..., None], c * 0.6 + 0.3, c)
    paint.save(os.path.join(OUT, "look", f"{name}.png"), np.concatenate((np.swapaxes(c, 0, 1), np.ones(c.shape[1::-1] + (1,))), -1))
    say(f"{name}: {z.min():.0f} to {z.max():.0f}")


CUTS = ((-2600, 3000, 9000, 16000, 24000), (-28000, -19000, -13000, -6000, 1500, 9000, 17000, 24500, 44500))   # where the land is cut into tiles, in x and y


def hidden(x, y):
    """Whether a place lies well under the blocks of the old town."""
    return (((x > -1290) & (x < 2000)) | ((x > 2100) & (x < 5880))) & (y > -6130) & (y < 5880)


def in_a_tunnel(x, y):
    """The land would close the mouth of a tunnel: this is where it is left out, behind the front."""
    open_ = np.zeros(x.shape, bool)
    for line, first in zip(world.tunnels, (True, False)):
        far, _, _, past = terrain.nearest(line[:12] if first else line[-12:], x, y)
        open_ |= (far < 1130) & (past <= 0) if first else (far < 1130) & (past <= 0)
    return open_


def write(x, y, z, level, wear, trees):
    """land.bin: how many places in x and in y, those places, and then for each of them, y running fastest: the height, how level it is, how much
    sand there is and how thickly trees may stand. All 32-bit floats."""
    with open(os.path.join(TOWN, "land.bin"), "wb") as file:
        for part in (np.array((len(x), len(y))), x, y, z, level, wear[..., 2], trees):
            np.asarray(part, "<f4").tofile(file)


def save(b):
    """Writes a tile only if it is not the same as last time, because it takes Unreal seconds to bring one in."""
    mark = hashlib.sha1(b"cm" + b"".join(np.round(np.asarray(v, float), 3).tobytes() for part in b.parts for v in part[1:])).hexdigest()
    note, file = os.path.join(OUT, f"{b.name}.txt"), os.path.join(TOWN, f"{b.name}.fbx")
    if os.path.exists(file) and os.path.exists(note) and open(note, encoding="ascii").read() == mark:
        return
    b.save(TOWN)
    with open(note, "w", encoding="ascii") as kept:
        kept.write(mark)


def land(numbers=()):
    x, y = terrain.lines()
    gx, gy = np.meshgrid(x, y, indexing="ij")
    z = terrain.height(world, gx, gy)
    n = slopes(x, y, z)
    say(f"height of {len(x)} x {len(y)} places")
    wear = terrain.dress(world, gx, gy, z, n[..., 2])
    write(x, y, z, n[..., 2], wear, terrain.forest(world, gx, gy))
    say("what grows")
    p = np.stack((gx, gy, z), -1)
    ends = [np.concatenate(([0], np.searchsorted(line, cut), [len(line) - 1])) for line, cut in zip((x, y), CUTS)]
    made = -1
    for i0, i1 in zip(ends[0], ends[0][1:]):
        for j0, j1 in zip(ends[1], ends[1][1:]):
            made += 1
            if numbers and made not in numbers:
                continue
            s = np.s_[i0:i1 + 1, j0:j1 + 1]
            q, m, c = p[s], n[s], wear[s]
            rows, cols = q.shape[:2]
            faces = town_land.grid(np.arange(rows), np.arange(cols))
            middles = q.reshape(-1, 3)[faces].mean(1)
            faces = faces[~hidden(q[..., 0], q[..., 1]).ravel()[faces].all(1) & ~in_a_tunnel(middles[:, 0], middles[:, 1])]
            if not len(faces):
                continue
            b = Build(f"SM_Land{made:02}")
            middle = np.array((round((x[i0] + x[i1]) / 200) * 100, round((y[j0] + y[j1]) / 200) * 100, 0))
            b.add("Land", c.reshape(-1, 4), (q - middle).reshape(-1, 3), m.reshape(-1, 3), (q[..., :2] / 100).reshape(-1, 2), faces)
            # A rim that hangs down all round, so that no light comes through where two tiles meet from afar.
            around = np.concatenate((np.arange(cols), np.arange(1, rows) * cols + cols - 1, (rows - 1) * cols + np.arange(cols - 2, -1, -1), np.arange(rows - 2, -1, -1) * cols))
            top = (q - middle).reshape(-1, 3)[around]
            low = top - (0, 0, 80.0)
            k = np.arange(len(around) - 1)
            side = np.stack((k, k + 1, k + 1 + len(around), k + len(around)), -1)
            for turn in (side, side[:, ::-1]):
                b.add("Land", np.tile(c.reshape(-1, 4)[around], (2, 1)), np.concatenate((top, low)), np.tile(m.reshape(-1, 3)[around], (2, 1)), np.tile((q[..., :2] / 100).reshape(-1, 2)[around], (2, 1)), turn)
            save(b)
            PLACES.append((made, *middle))
    if not numbers:
        with open(os.path.join(TOWN, "land.txt"), "w", encoding="ascii", newline="\n") as file:
            file.writelines(f"{number:02} {mx:.0f} {my:.0f}\n" for number, mx, my, _ in PLACES)


def sea():
    """The surface of the sea and of the bay. Its corners stand 36 cm apart where the cat is, so the material can raise waves, and far apart at the
    horizon: liman_waves.swell counts on that. X and Y are measured from the quay."""
    out, side = town_land.spread(5000, 400000, 36, 1.075), town_land.spread(6600, 400000, 36, 1.075)
    onto = town_land.spread(900, 2200, 36, 1.12)
    x = np.concatenate((-out[::-1], onto[1:], np.arange(onto[-1] + 240, 20800, 240)))
    y = np.concatenate((-side[:0:-1], side))
    gx, gy = np.meshgrid(x - 1500, y, indexing="ij")
    ground = np.where(gx > -9000, 0.0, -1000.0)
    near = gx[:, 0] > -9000
    ground[near] = terrain.height(world, gx[near], gy[near])
    dry = (ground > terrain.SEA + 70) | ((gx > -1300) & (gy > -6200) & (gy < 5950)) | ((gx > 3200) & (gy > 26900) & (gy < 43000))
    faces = town_land.grid(x, y)
    faces = faces[~dry.ravel()[faces].all(1)]
    b = Build("SM_Sea")
    town_land.surface(b, "Sea", x, y, np.zeros((len(x), len(y))), faces=faces)
    b.save(TOWN)


PLACES = []
if "map" in words:
    chart("all", -14000, 34000, -42000, 66000, 140)
    chart("beach", -3500, 6500, -13500, -5500, 20)
    chart("south tunnel", 0, 12000, -39000, -27000, 40)
    chart("north tunnel", 6000, 20000, 48000, 62000, 40)
    chart("wood", 5500, 17500, -14000, 1500, 30)
else:
    if "sea" in words or not words:
        sea()
        say("the sea")
    if words != ["sea"]:
        land([int(w) for w in words if w.isdigit()])
        say("the land")
print("DONE")
