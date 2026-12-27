"""Makes the animals of the wood: rabbit, squirrel, hedgehog, tortoise, fox and deer, and the wings of butterflies.

Run with: Tools/run-blender.ps1 Tools/blender/make_animals.py [Rabbit Fox ...] [look]
Then: Tools/run-editor-script.ps1 -Script Tools/import_animals.py

Writes SM_<Animal><Part>.fbx to Saved/Blender/Animals, and places.txt: where the head, the legs and the tail sit on each. Sizes in cm, X forward.
A body stands with the ground at 0. Every other part is made around the place it turns about, as in Source/LimanPaws/Animals/WildAnimal.cpp.
"""
import os
import sys

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import liman_view
from liman_paint import color as linear
from liman_shape import Field, ball, chain, limb
from liman_view import clear

ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "Saved", "Blender", "Animals")
words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
LOOK = "look" in words
WANTED = [w for w in words if w != "look"]
SHOWN, PLACES = {}, []


def c(text):
    return np.array(linear(text)[:3])


def blend(base, other, amount):
    return base + (other - base) * np.clip(amount, 0, 1)[:, None]


def plain(p, tone):
    return np.tile(c(tone), (len(p), 1))


def spot(colors, p, at, radius, tone, sharp=4.0):
    return blend(colors, c(tone), (radius - np.linalg.norm(p - np.array(at), axis=1)) * sharp)


def finish(made, name, colors, rough=0.05):
    mesh = made.data
    p = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", p)
    p = p.reshape(-1, 3)
    fur = 1 + rough * np.sin(p @ (3.9, 4.3, 2.4)) * np.sin(p @ (-2.1, 1.7, 4.9))
    rgba = np.column_stack((np.clip(colors(p) * fur[:, None], 0, 1), np.ones(len(p))))
    mesh.color_attributes.new("Color", "FLOAT_COLOR", "POINT").data.foreach_set("color", rgba.astype(np.float32).ravel())
    mesh.materials.append(bpy.data.materials.new(name))
    SHOWN[name] = made
    bpy.context.view_layer.update()
    for thing in bpy.context.view_layer.objects:
        thing.select_set(thing is made)
    bpy.context.view_layer.objects.active = made
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, f"{name}.fbx"), use_selection=True, object_types={"MESH"}, mesh_smooth_type="FACE",
                             colors_type="LINEAR", bake_anim=False, use_tspace=False, axis_forward="-Z", axis_up="Y", apply_unit_scale=True)
    print(f"LOOK {name}: {len(mesh.polygons)} faces", flush=True)


def shift(shape, by):
    distance, low, high = shape
    return (lambda x, y, z: distance(x - by[0], y - by[1], z - by[2])), np.array(low) + by, np.array(high) + by


def sculpt(name, shapes, colors, melt=1.0, step=0.4, detail=0.08, extra=None):
    """The shapes melt together. `extra` is points and faces that are added as they are, such as spikes."""
    low = np.min([s[1] for s in shapes], 0) - melt - 2 * step
    high = np.max([s[2] for s in shapes], 0) + melt + 2 * step
    field = Field(low, high, step)
    for i, shape in enumerate(shapes):
        field.join(shape, 0.0 if i == 0 else melt)
    made = field.to_mesh(name, detail=detail)
    if extra:
        more = bpy.data.meshes.new(name + "More")
        more.from_pydata(extra[0], [], extra[1])
        more.validate()
        more.shade_smooth()
        add = bpy.data.objects.new(name + "More", more)
        bpy.context.collection.objects.link(add)
        bpy.context.view_layer.update()
        for thing in bpy.context.view_layer.objects:
            thing.select_set(thing in (made, add))
        bpy.context.view_layer.objects.active = made
        bpy.ops.object.join()
    finish(made, name, colors)


def animal(name, head, front, hind, tail=None):
    """Where the parts sit: the head and the tail in the middle, the legs on both sides."""
    PLACES.append(f"{name} " + " ".join(f"{v:g}" for part in (head, front, hind, tail or (0, 0, 0)) for v in part))


def eyes(shapes, at, radius):
    return shapes + [ball((at[0], s * at[1], at[2]), radius) for s in (-1, 1)]


# ---- A wild rabbit, 26 cm long

def rabbit():
    brown, pale, dark = "#8b7355", "#d9ccb4", "#3b2f24"
    def coat(p):
        k = blend(plain(p, brown), c(pale), (5.0 - p[:, 2]) / 2)
        k = blend(k, c("#6d583f"), (p[:, 2] - 11.5) / 3)
        return spot(k, p, (-13.6, 0, 7.4), 3.0, "#f4efe6", 2)
    sculpt("SM_RabbitBody", [ball((-5, 0, 8), (8.6, 6.4, 7.4)), limb((-4, 0, 9), (6, 0, 9.2), 6.2, 4.6), ball((-6, 4, 6.2), (5.4, 2.8, 4.8)), ball((-6, -4, 6.2), (5.4, 2.8, 4.8)), ball((-13.4, 0, 7.4), 2.4)], coat, 2.0, 0.35)
    def face(p):
        k = blend(plain(p, brown), c(pale), (0.2 - p[:, 2]) / 1.2)
        for s in (-1, 1):
            k = blend(k, c("#caa08a"), np.minimum((p[:, 2] - 5) / 2, (s * p[:, 1] - 2.2 + (p[:, 0] + 0.6) * 1.6) * 0.8) * 0.7)
            k = spot(k, p, (4.3, s * 2.55, 2.6), 1.25, "#120d0a", 8)
            k = spot(k, p, (4.9, s * 2.75, 3.1), 0.32, "#ffffff", 12)
        return spot(k, p, (7.3, 0, 1.0), 0.75, "#8d5f55", 5)
    ears = [limb((0.4, s * 1.4, 4), (-2.4, s * 2.5, 10.8), 1.05, 0.85, flat=0.45, side=(0.72, 0.64 * s, 0.25)) for s in (-1, 1)]
    ears += [limb((-0.6, s * 1.7, 6), (-1.7, s * 2.2, 9), 1.5, 1.45, flat=0.36, side=(0.72, 0.64 * s, 0.25)) for s in (-1, 1)]
    sculpt("SM_RabbitHead", eyes([ball((2.4, 0, 1.6), (4.4, 3.1, 3.4)), ball((5.2, 0, 0.8), (2.3, 2.0, 1.9)), ball((-1, 0, -0.4), 3.0)] + ears, (4.1, 2.35, 2.6), 0.95), face, 0.7, 0.2, 0.0)
    leg = lambda p: blend(plain(p, brown), c(pale), (-3.4 - p[:, 2]) / 1.5)
    sculpt("SM_RabbitFrontLeg", chain([(0, 0, 0), (0.6, 0, -3.4), (0.9, 0, -6.4)], [1.7, 1.15, 1.0]) + [ball((1.7, 0, -6.9), (1.7, 1.0, 0.75))], leg, 0.6, 0.25)
    sculpt("SM_RabbitHindLeg", [ball((0, 0, -0.4), (3.4, 1.9, 3.2)), limb((-1.2, 0, -2), (-2.4, 0, -4.3), 1.5, 1.0), limb((-2.4, 0, -5.0), (3.8, 0, -5.3), 1.05, 0.95)], leg, 0.8, 0.25)
    animal("Rabbit", (7.6, 0, 11.2), (5.6, 2.7, 7.6), (-6.0, 4.6, 6.2))


# ---- A red squirrel

def squirrel():
    red, pale = "#a4532a", "#f0e2cc"
    def coat(p):
        return blend(plain(p, red), c(pale), np.minimum((6.6 - p[:, 2] + 0.35 * p[:, 0]) / 1.4, 1))
    sculpt("SM_SquirrelBody", [ball((-3.5, 0, 5.2), (5, 3.4, 4.2)), limb((-3, 0, 6), (4, 0, 8), 3.4, 2.5)], coat, 1.6, 0.28)
    def face(p):
        k = blend(plain(p, red), c(pale), (0.0 - p[:, 2]) / 0.8)
        for s in (-1, 1):
            k = spot(k, p, (2.6, s * 1.75, 1.7), 0.85, "#120d0a", 9)
            k = spot(k, p, (3.0, s * 1.95, 2.05), 0.22, "#ffffff", 14)
        return spot(k, p, (4.7, 0, 0.7), 0.5, "#2b1a14", 6)
    ears = [limb((0.1, s * 1.3, 3), (-0.7, s * 1.9, 5.6), 0.75, 0.3, flat=0.5, side=(1, 0, 0)) for s in (-1, 1)]
    sculpt("SM_SquirrelHead", eyes([ball((1.4, 0, 1.0), (2.7, 2.1, 2.2)), ball((3.4, 0, 0.5), (1.5, 1.2, 1.1)), ball((-0.8, 0, -0.4), 2.0)] + ears, (2.5, 1.6, 1.7), 0.62), face, 0.5, 0.16, 0.0)
    leg = lambda p: plain(p, "#96491f")
    sculpt("SM_SquirrelFrontLeg", chain([(0, 0, 0), (0.7, 0, -2.6), (1.2, 0, -5.2)], [1.2, 0.8, 0.65]) + [ball((1.7, 0, -5.7), (1.1, 0.7, 0.5))], leg, 0.4, 0.2)
    sculpt("SM_SquirrelHindLeg", [ball((0, 0, 0), (2.4, 1.4, 2.3)), limb((-0.8, 0, -1.5), (-1.4, 0, -3.4), 1.1, 0.75), limb((-1.4, 0, -3.8), (1.8, 0, -4.0), 0.7, 0.6)], leg, 0.5, 0.2)
    tail = chain([(0, 0, 0), (-3.4, 0, 2.2), (-5.0, 0, 6.8), (-4.4, 0, 11.6), (-6.2, 0, 15.2)], [1.5, 2.7, 3.2, 2.9, 1.0], flat=0.72)
    sculpt("SM_SquirrelTail", tail, lambda p: blend(plain(p, "#b0602f"), c("#d99a62"), (np.abs(p[:, 1]) - 1.3) / 1.2), 1.2, 0.3)
    animal("Squirrel", (5.0, 0, 9.4), (3.6, 1.9, 6.4), (-3.6, 2.6, 4.6), (-7.4, 0, 4.6))


# ---- A hedgehog, and how it looks rolled up

def spikes(places, ways, long, wide):
    points, faces = [], []
    for at, way in zip(places, ways):
        side = np.cross(way, (0.3, 0.2, 0.93)); side /= np.linalg.norm(side)
        up = np.cross(way, side)
        k = len(points)
        points += [tuple(at + wide * (np.cos(a) * side + np.sin(a) * up)) for a in (0, 2.1, 4.2)] + [tuple(at + way * long)]
        faces += [(k, k + 1, k + 3), (k + 1, k + 2, k + 3), (k + 2, k, k + 3)]
    return points, faces


def round_ways(count, low):
    i = np.arange(count) + 0.5
    z = 1 - i / count * (1 - low)
    a = i * 2.39996
    return np.column_stack((np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z))


def hedgehog():
    quill, tip, skin = "#4a3a2c", "#d8c7a4", "#9a7b5e"
    ways = round_ways(420, 0.06)
    ways = ways[(ways[:, 0] < 0.66)]
    radii, middle = np.array((9.4, 6.6, 6.4)), np.array((-1.5, 0, 5.4))
    lean = ways * (1, 1, 1) + (-0.75, 0, 0.15)
    lean /= np.linalg.norm(lean, axis=1)[:, None]
    def coat(p):
        out = np.linalg.norm((p - middle) / radii, axis=1)
        k = blend(plain(p, skin), c(quill), np.minimum((p[:, 2] - 4.4) * 1.2, (5.5 - p[:, 0]) * 0.8))
        return blend(k, c(tip), (out - 1.12) * 5)
    sculpt("SM_HedgehogBody", [ball(middle, radii * 0.97), ball((-1, 0, 4), (8.6, 5.6, 3.4))], coat, 1.0, 0.35, extra=spikes(middle + ways * radii * 0.93, lean, 2.9, 0.42))
    def face(p):
        k = blend(plain(p, "#b5946f"), c("#e2cfae"), (-0.4 - p[:, 2]) / 0.8)
        for s in (-1, 1):
            k = spot(k, p, (2.9, s * 1.45, 1.4), 0.62, "#0f0b09", 9)
            k = spot(k, p, (3.2, s * 1.6, 1.65), 0.17, "#ffffff", 16)
        return spot(k, p, (6.6, 0, 0.6), 0.85, "#17110e", 5)
    ears = [ball((-0.2, s * 2.2, 2.2), (0.6, 0.9, 1.0)) for s in (-1, 1)]
    sculpt("SM_HedgehogHead", eyes([ball((0.4, 0, 0.4), (3.2, 2.7, 2.6)), limb((1.5, 0, 0.2), (6.2, 0, 0.5), 1.9, 0.6)] + ears, (2.8, 1.35, 1.4), 0.45), face, 0.6, 0.16, 0.0)
    leg = lambda p: plain(p, "#8a6b50")
    for name in ("FrontLeg", "HindLeg"):
        sculpt(f"SM_Hedgehog{name}", chain([(0, 0, 0), (0.3, 0, -2.0)], [1.1, 0.8]) + [ball((0.9, 0, -2.4), (1.3, 0.8, 0.5))], leg, 0.4, 0.2)
    round_ = round_ways(560, -0.55)
    def rolled(p):
        return blend(plain(p, quill), c(tip), (np.linalg.norm(p - (0, 0, 6.4), axis=1) - 7.6) * 0.7)
    sculpt("SM_HedgehogCurled", [ball((0, 0, 6.4), (6.9, 6.5, 6.4))], rolled, 0.5, 0.4, extra=spikes(np.array((0, 0, 6.4)) + round_ * 6.2, round_, 3.2, 0.42))
    animal("Hedgehog", (7.0, 0, 4.2), (4.2, 3.2, 2.8), (-5.4, 3.4, 2.8))


# ---- A tortoise, 26 cm long

def tortoise():
    def shell(p):
        # Plates: five along the back and four on each side, each paler in its middle.
        k = plain(p, "#8f7a3c")
        near = np.full(len(p), 9.0)
        for at in [(x, 0, 12) for x in (9, 4.6, 0, -4.6, -9)] + [(x, s * 6.6, 8.6) for x in (7, 2.3, -2.3, -7) for s in (-1, 1)]:
            near = np.minimum(near, np.linalg.norm((p - np.array(at)) * (1, 1, 0.8), axis=1))
        k = blend(k, c("#cdb35c"), (1.7 - near) / 0.8)
        k = blend(k, c("#2f2515"), (near - 2.35) * 2.2)
        k = blend(k, c("#8f7a3c"), (4.6 - p[:, 2]) * 2 * (np.sin(np.arctan2(p[:, 1], p[:, 0]) * 22) > -0.5))
        return blend(k, c("#b9a262"), (3.2 - p[:, 2]) * 2)
    sculpt("SM_TortoiseBody", [ball((0, 0, 4.2), (13, 9.6, 8.4)), ball((0, 0, 4.0), (13.8, 10.4, 1.9)), ball((0, 0, 3.4), (12, 8.6, 1.9))], shell, 0.7, 0.3)
    skin = lambda p: blend(plain(p, "#7d7248"), c("#4f472c"), np.sin(p @ (3.1, 2.2, 3.7)) * 0.8)
    def face(p):
        k = skin(p)
        for s in (-1, 1):
            k = spot(k, p, (6.0, s * 1.55, 2.0), 0.6, "#0d0b08", 9)
            k = spot(k, p, (6.2, s * 1.75, 2.25), 0.16, "#ffffff", 16)
        return k
    sculpt("SM_TortoiseHead", eyes([limb((-3, 0, -0.6), (3.4, 0, 0.8), 1.5, 1.6), ball((5.2, 0, 1.4), (2.4, 1.9, 1.8))], (5.9, 1.4, 2.0), 0.42), face, 0.6, 0.18, 0.0)
    for name, way in (("FrontLeg", 1), ("HindLeg", -1)):
        sculpt(f"SM_Tortoise{name}", chain([(0, 0, 0), (1.6 * way, 0, -2.8)], [1.9, 1.6]) + [ball((2.2 * way, 0, -3.3), (1.9, 1.7, 0.8))], skin, 0.5, 0.25)
    animal("Tortoise", (11.4, 0, 4.4), (7.4, 7.2, 3.9), (-7.6, 7.2, 3.9))


# ---- A fox, 62 cm long without its tail

def fox():
    red, white, black = "#b5602a", "#efe6d6", "#1d1512"
    def coat(p):
        k = blend(plain(p, red), c(white), np.minimum((20 - p[:, 2]) / 2.5, (p[:, 0] + 14) / 8))
        return blend(k, c("#8f4319"), (p[:, 2] - 30) / 5)
    sculpt("SM_FoxBody", [ball((11, 0, 26), (10, 6.8, 8.6)), limb((10, 0, 27), (-13, 0, 27.6), 7.2, 6.2), ball((-14, 0, 27), (8, 6.6, 7.4)), limb((15, 0, 28), (21, 0, 33), 6.0, 5.0)], coat, 3.0, 0.5)
    def face(p):
        k = blend(plain(p, red), c(white), np.minimum((3.2 - p[:, 2]) / 1.2, (p[:, 0] - 3) / 3))
        k = blend(k, c(black), np.minimum((p[:, 2] - 11.4) / 1.4, (1.2 - p[:, 0]) * 1.5))
        for s in (-1, 1):
            k = blend(k, c(white), np.minimum((2.2 - np.linalg.norm(p - (7.5, s * 3.6, 2.2), axis=1)) / 0.8, 1))
            k = spot(k, p, (8.6, s * 2.9, 5.2), 1.15, "#c98a2c", 8)
            k = spot(k, p, (8.9, s * 3.05, 5.3), 0.72, "#0c0806", 9)
        return spot(k, p, (16.8, 0, 2.9), 1.15, "#0f0b0a", 4)
    ears = [limb((2.0, s * 3.4, 8.2), (0.9, s * 4.9, 14.8), 2.3, 0.45, flat=0.42, side=(0.9, 0.3 * s, 0.1)) for s in (-1, 1)]
    sculpt("SM_FoxHead", eyes([ball((4, 0, 4.4), (6, 5.4, 5.0)), limb((7, 0, 3.4), (15.8, 0, 2.5), 3.3, 1.35), ball((16.4, 0, 2.7), 1.05), ball((-2, 0, 0), 5.0)] + ears, (8.4, 2.6, 5.2), 0.9), face, 1.0, 0.3, 0.0)
    leg = lambda p: blend(plain(p, red), c(black), (-8 - p[:, 2]) / 4)
    sculpt("SM_FoxFrontLeg", chain([(0, 0, 0), (-0.5, 0, -11), (0.6, 0, -22)], [3.4, 2.0, 1.5]) + [ball((1.7, 0, -23.4), (2.7, 1.7, 1.2))], leg, 1.0, 0.4)
    sculpt("SM_FoxHindLeg", chain([(0, 0, 0), (3.2, 0, -8), (-3.6, 0, -15), (-2.2, 0, -22.4)], [4.8, 2.9, 1.7, 1.4]) + [ball((-1, 0, -23.8), (2.7, 1.7, 1.2))], leg, 1.0, 0.4)
    tail = chain([(0, 0, 0), (-8, 0, -3.4), (-18, 0, -5.4), (-28, 0, -3.6), (-35, 0, -1.0)], [2.2, 4.2, 5.2, 4.2, 1.2])
    sculpt("SM_FoxTail", tail, lambda p: blend(blend(plain(p, red), c("#7d3a17"), (-1 - p[:, 0]) / 18 * 0.6), c(white), (-27 - p[:, 0]) / 2), 2.0, 0.5)
    animal("Fox", (22.5, 0, 34.5), (13, 4.0, 24.6), (-14, 4.2, 25.2), (-20.6, 0, 29.6))


# ---- Fallow deer, 90 cm at the shoulder. The buck has antlers.

def deer():
    tan, white, dark = "#a9703f", "#f1e6d2", "#3a2618"
    def coat(p):
        k = blend(plain(p, tan), c(white), (66 - p[:, 2]) / 6)
        k = blend(k, c(dark), np.minimum((p[:, 2] - 92.5) / 2, (2.0 - np.abs(p[:, 1])) / 1.2) * 0.8)
        k = blend(k, c(white), np.minimum((-45 - p[:, 0]) / 3, (8 - np.abs(p[:, 1])) / 2))
        rows, dice = np.full(len(p), 9.0), np.random.default_rng(5)  # white spots, roughly in rows
        for side in (-1, 1):
            for z, x0 in ((89, 0), (84.5, 5), (79.5, 1.5), (74.5, 6)):
                for i in range(9):
                    at = (-40 + x0 + i * 8.6 + dice.uniform(-2, 2), side * 13.0, z + dice.uniform(-1.5, 1.5))
                    rows = np.minimum(rows, np.linalg.norm((p - at) * (1, 0.35, 1.15), axis=1) + dice.uniform(-0.3, 0.7))
        return blend(k, c("#e6d3b4"), (1.9 - rows) * 1.1)
    sculpt("SM_DeerBody", [ball((20, 0, 80), (19, 12, 17)), limb((18, 0, 82), (-24, 0, 82), 14, 13), ball((-32, 0, 82), (17, 13, 15)), limb((28, 0, 86), (37, 0, 97), 12, 9.5)], coat, 5.0, 0.8, 0.0)
    lower = np.array((-3.0, 0.0, -8.0))                               # its neck is shorter than it was first drawn
    def face(p):
        p = p - lower
        k = blend(plain(p, tan), c(white), np.minimum((-3 + 0.75 * p[:, 0] - p[:, 2]) / 4, (22 - p[:, 0]) / 6) * 0.9)
        k = blend(k, c(white), (2.6 - np.abs(p[:, 0] - 38)) / 2 * (p[:, 2] < 32))
        for s in (-1, 1):
            k = spot(k, p, (25.6, s * 5.4, 36.4), 2.2, "#0d0807", 5)
            k = spot(k, p, (26.3, s * 6.3, 37.3), 0.55, "#ffffff", 8)
            k = blend(k, c("#e6c9a8"), (2.5 - np.linalg.norm((p - (15.8, s * 12, 41.5)) * (1.6, 0.7, 0.9), axis=1)) * 0.9)
        k = blend(k, c("#7a5a3a"), np.minimum((p[:, 2] - 42) / 1.5, (6.5 - np.abs(p[:, 1] - 0)) * 9))
        return spot(k, p, (44, 0, 29.6), 3.0, "#120c0a", 2)
    ears = [limb((18.5, s * 5.4, 39.5), (13.8, s * 16.0, 43.2), 3.3, 0.8, flat=0.42, side=(0.9, 0.35 * s, -0.2)) for s in (-1, 1)]
    skull = eyes([limb((1, 0, 6), (15, 0, 31), 10.5, 6.4), ball((21, 0, 35), (9, 6.4, 7)), limb((25, 0, 34), (41, 0, 29.8), 5.0, 3.0)], (25.2, 4.9, 36.4), 1.9) + ears
    skull = [shift(part, lower) for part in skull]
    sculpt("SM_DeerHead", skull, face, 2.2, 0.55, 0.0)
    antlers = []
    for s in (-1, 1):
        antlers += chain([(18, s * 3, 41), (13, s * 9, 49), (10, s * 15, 59), (13, s * 18, 69)], [1.6, 1.4, 1.3, 1.5])
        antlers += chain([(15.4, s * 6, 45), (25, s * 9, 51)], [1.1, 0.4]) + chain([(10.6, s * 14, 57), (20, s * 16, 62)], [1.1, 0.4])
        antlers += [limb((12, s * 17.5, 67), (6, s * 20, 80), 3.0, 1.8, flat=0.35)] + [limb((8, s * 19, 74), (-3, s * 21, 76 + k * 5), 1.2, 0.35) for k in range(3)]
    sculpt("SM_BuckHead", skull + [shift(part, lower) for part in antlers], face, 1.6, 0.55, 0.0)
    leg = lambda p: blend(blend(plain(p, tan), c("#dcc39c"), (-20 - p[:, 2]) / 20 * 0.6), c("#1a1310"), (-68.5 - p[:, 2]))
    sculpt("SM_DeerFrontLeg", chain([(0, 0, 0), (-2, 0, -26), (0.4, 0, -32), (0, 0, -62), (2.4, 0, -68)], [7.0, 3.4, 3.1, 2.1, 2.2]) + [ball((3.6, 0, -70.4), (3.4, 2.4, 2.4))], leg, 1.6, 0.6)
    sculpt("SM_DeerHindLeg", chain([(0, 0, 0), (6, 0, -20), (-9, 0, -38), (-6, 0, -64), (-3.6, 0, -70)], [10.0, 5.4, 3.0, 2.1, 2.2]) + [ball((-2.4, 0, -72.2), (3.4, 2.4, 2.4))], leg, 1.6, 0.6)
    sculpt("SM_DeerTail", [limb((0, 0, 0), (-4, 0, -12), 2.4, 1.4)], lambda p: blend(plain(p, white), c(dark), (-0.6 - p[:, 0] - p[:, 2] * 0.33 - 1.6) * 1.2), 0.5, 0.4)
    animal("Deer", (37, 0, 97), (22, 6.4, 72.8), (-32, 7.0, 74.6), (-48, 0, 88))


def butterflies():
    for name, main, edge in (("Orange", "#e8872c", "#2a1a12"), ("White", "#f4f0de", "#6d6a58"), ("Blue", "#5f8fe0", "#e9eefc")):
        rim = [(0, 0), (1.5, 0.6), (3.2, 3.0), (3.0, 4.4), (1.2, 4.2), (0.1, 2.6), (-1.2, 3.4), (-2.5, 2.6), (-2.2, 0.9)]
        points = [(x, y, 0.0) for x, y in rim] + [(0.3 * x + 0.2, 0.55 * y, 0.02) for x, y in rim[1:]]
        points = [(0.0, 0.0, 0.0)] + [(x * k, y * k, 0) for k in (0.35, 0.72, 0.86, 1.0) for x, y in rim[1:]]
        n = len(rim) - 1
        faces = [(0, 1 + i, 2 + i) for i in range(n - 1)] + [(1 + r * n + i, 1 + (r + 1) * n + i, 2 + (r + 1) * n + i, 2 + r * n + i) for r in range(3) for i in range(n - 1)]
        faces += [f[::-1] for f in faces]
        k = len(points)
        points += points
        faces = faces[:len(faces) // 2] + [tuple(v + k for v in f) for f in faces[len(faces) // 2:]]
        body = [(x, y, z) for x in (-1.6, 1.4) for y, z in ((0.18, 0), (0, 0.22), (-0.18, 0), (0, -0.22))]
        b = len(points)
        points += body
        faces += [(b + i, b + (i + 1) % 4, b + 4 + (i + 1) % 4, b + 4 + i) for i in range(4)]
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(points, [], faces)
        made = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(made)
        out = np.array(rim[1:])
        def wing(p, main=main, edge=edge):
            a = np.array([min(np.linalg.norm(q[:2] - o) for o in out) for q in p])
            return blend(blend(plain(p, main), c(edge), (0.45 - a) * 4), c("#1c1512"), (0.24 - np.abs(p[:, 1])) * 8)
        finish(made, f"SM_Butterfly{name}", wing, 0.0)


ALL = {"Rabbit": rabbit, "Squirrel": squirrel, "Hedgehog": hedgehog, "Tortoise": tortoise, "Fox": fox, "Deer": deer, "Butterfly": butterflies}
clear()
os.makedirs(OUT, exist_ok=True)
for key, make in ALL.items():
    if not WANTED or key in WANTED:
        make()
if not WANTED:
    with open(os.path.join(OUT, "places.txt"), "w", encoding="ascii", newline="\n") as file:
        file.write("\n".join(PLACES) + "\n")
if LOOK:
    # Put together as in the game, one after another in a row, and a picture of each.
    liman_view.light()
    skin = bpy.data.materials.new("Skin")
    skin.use_nodes = True
    reads = skin.node_tree.nodes.new("ShaderNodeAttribute")
    reads.attribute_name = "Color"
    face = skin.node_tree.nodes["Principled BSDF"]
    face.inputs["Roughness"].default_value = 0.85
    skin.node_tree.links.new(reads.outputs["Color"], face.inputs["Base Color"])
    for made in SHOWN.values():
        made.hide_render = True
        made.data.materials[0] = skin
    def stand(name, at):
        copy = bpy.data.objects.new(name, SHOWN[name].data)
        copy.location = at
        bpy.context.collection.objects.link(copy)
    views = []
    for k, line in enumerate(PLACES):
        name, *v = line.split()
        v = np.array(v, float).reshape(4, 3)
        parts = [("Body", (0, 0, 0)), ("Head", v[0]), *(("FrontLeg", v[1] * (1, s, 1)) for s in (-1, 1)), *(("HindLeg", v[2] * (1, s, 1)) for s in (-1, 1)), ("Tail", v[3])]
        for part, at in parts:
            if f"SM_{name}{part}" in SHOWN:
                stand(f"SM_{name}{part}", np.array(at) + (0, k * 300, 0))
        size = {"Deer": 330, "Fox": 170, "Squirrel": 60}.get(name, 75)
        views += [(f"{name}{a}", a, 14, (0, k * 300, size * 0.17), size) for a in (-35, -100)]
    others = [n for n in SHOWN if "Curled" in n or "Buck" in n or "Butterfly" in n]
    for k, name in enumerate(others):
        big = "Buck" in name
        stand(name, (0, -300 - k * 300, 6 if not big else 0))
        views.append((name, -35, 40 if "Butterfly" in name else 12, (0, -300 - k * 300, 30 if big else 6), 250 if big else 26 if "Butterfly" in name else 75))
    liman_view.montage(liman_view.sheet(OUT, "look", (0, 0, 10), views, 100, size=(400, 320), lens=50), os.path.join(OUT, "look.png"), 5)
print("DONE")
