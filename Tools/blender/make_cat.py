"""Makes the cat: a skinned body, painted coat, eyes, whiskers and fur. Output goes to Saved/Blender/Cat.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_cat.py
With "kaptan" added it makes only what the old cat on the quay has of his own: another coat, and a scarf. With "pasha",
only the coat of the tom in the square.
"look" takes pictures as well. "face" makes nothing but pictures of the head, in a few seconds.
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
from mathutils import Matrix, Vector

import cat_coat as coat
import cat_shape as shape
import liman_paint as paint
import liman_rig as rig
import liman_view as view

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "Saved", "Blender", "Cat"))
DRAFT, FACE = "draft" in sys.argv, "face" in sys.argv
TRIANGLES, TEXTURE, HAIRS = (30000, 1024, 60000) if DRAFT else (62000, 2048, 150000)
if FACE:
    TEXTURE, OUT = 1024, os.path.join(OUT, "Face")
os.makedirs(OUT, exist_ok=True)
began = time.time()


def note(text):
    print(f"LOOK {time.time() - began:5.1f} s  {text}")


def body():
    made = shape.sculpt(0.16 if DRAFT else 0.095, FACE).to_mesh("Body")
    bpy.context.view_layer.objects.active = made
    made.select_set(True)
    made.data.calc_loop_triangles()
    # Lips, lids and nostrils are finer than anything on the body, so the front of the face keeps every triangle.
    p = np.empty(len(made.data.vertices) * 3, np.float32)
    made.data.vertices.foreach_get("co", p)
    p = p.reshape(-1, 3)
    group = made.vertex_groups.new(name="Plain")
    group.add(np.flatnonzero(np.linalg.norm(p - shape.HEAD - (3.2, 0, -0.4), axis=1) > 3.1).tolist(), 1.0, "REPLACE")
    less = made.modifiers.new("Less", "DECIMATE")
    less.ratio = (42000 if FACE else TRIANGLES) / len(made.data.loop_triangles)
    less.vertex_group, less.vertex_group_factor = "Plain", 0.00001
    bpy.ops.object.modifier_apply(modifier="Less")
    made.vertex_groups.clear()
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=1.25, island_margin=0.004, area_weight=0.6)
    bpy.ops.object.mode_set(mode="OBJECT")
    _enlarge_face(made)
    made.data.shade_smooth()
    return made


def _enlarge_face(made, times=2.2):
    """Gives the head more of the texture than its size asks for: that is where people look."""
    mesh = made.data
    middle = np.empty(len(mesh.polygons) * 3, np.float32)
    mesh.polygons.foreach_get("center", middle)
    on_face = np.linalg.norm(middle.reshape(-1, 3) - shape.HEAD - (1.5, 0, 0.5), axis=1) < 5.8
    loops = np.repeat(on_face, [f.loop_total for f in mesh.polygons])
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers.active.uv.foreach_get("vector", uv)
    uv = uv.reshape(-1, 2)
    corners = np.empty(len(mesh.loops), np.int32)
    mesh.loops.foreach_get("vertex_index", corners)
    # Pieces of the texture hang together where corners of the model share a place on it.
    _, same = np.unique(np.round(np.column_stack((corners, uv * 1e5))).astype(np.int64), axis=0, return_inverse=True)
    same, face_of = same.ravel(), np.repeat(np.arange(len(mesh.polygons)), [f.loop_total for f in mesh.polygons])
    piece = np.arange(len(mesh.polygons))
    while True:
        lowest = np.full(same.max() + 1, len(piece))
        np.minimum.at(lowest, same, piece[face_of])
        better = piece.copy()
        np.minimum.at(better, face_of, lowest[same])
        if (better == piece).all():
            break
        piece = better
    share = np.bincount(piece, on_face, len(piece)) / np.maximum(np.bincount(piece, minlength=len(piece)), 1)
    grow = share[piece[face_of]] > 0.5
    uv[grow] *= times
    mesh.uv_layers.active.uv.foreach_set("vector", uv.ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=False, scale=True, margin=0.003)
    bpy.ops.object.mode_set(mode="OBJECT")


def streaks(p, n, along):
    """Fine lines along the fur: noise, smeared in the direction the hair lies."""
    out = 0
    for i in range(9):
        q = p + along * (i - 4) * 0.085
        out = out + paint.noise(q, 0.075, 3) + 0.6 * paint.noise(q, 0.16, 4)
    out = out / 9 / 1.6
    return np.clip((out - 0.5) * 3.2 + 0.5, 0, 1)


def textures(mesh, look=coat.STRAY, name="T_CatCoat", bumps=True):
    where, facing, used = paint.fill(mesh, TEXTURE)
    p, n = where[used], facing[used]
    c, fur = coat.paint(p, n, look)
    lines = streaks(p, n, coat.flow(p, n))
    c = c * (1 + ((lines - 0.5) * 0.75 * fur)[:, None])
    image = np.zeros((TEXTURE, TEXTURE, 4), np.float32)
    image[..., :3] = look.ground
    image[used] = np.concatenate((c, fur[:, None]), 1)
    paint.save(os.path.join(OUT, f"{name}.png"), image)
    if not bumps:
        return
    height = np.full((TEXTURE, TEXTURE), 0.5, np.float32)
    height[used] = 0.5 + (lines - 0.5) * fur
    paint.save(os.path.join(OUT, "T_CatCoatNormal.png"), paint.normals_from_height(height, 1.1), screen=False)


def fur(mesh, count, look=coat.STRAY, name="CatFur"):
    """Hairs as a flat file: number of hairs, points per hair, then place on the texture, thickness and points of each.

    An old cat's fur is longer and wilder. None of it grows under his scarf, and some of it over his shut eye.
    """
    dice = np.random.default_rng(7)
    p, m, uv = paint.triangles(mesh)
    area = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1)
    middle = p.mean(1)
    short = coat.length(middle, paint.unit(m.mean(1)))
    face = paint.step(6.5, 4.5, np.linalg.norm(middle - shape.HEAD - (1.5, 0, 0), axis=1))
    chance = area * np.clip(1.25 / np.maximum(short, 0.3), 0.7, 2.6) * (1 + 1.6 * face)  # finer and closer together on the head
    pick = dice.choice(len(p), count, p=chance / chance.sum())
    a, b = dice.random(count), dice.random(count)
    over = a + b > 1
    a[over], b[over] = 1 - a[over], 1 - b[over]
    w = np.stack((1 - a - b, a, b), 1)[:, :, None]
    root, n = (p[pick] * w).sum(1), paint.unit((m[pick] * w).sum(1))
    at = (uv[pick] * w).sum(1)
    c, furry = coat.paint(root, n, look)
    keep = furry > 0.55
    if look.old:
        keep &= ~under_scarf(root)
    root, n, c, at = root[keep], n[keep], c[keep], at[keep]
    along, long = coat.flow(root, n), coat.length(root, n) * dice.normal(1, 0.16, keep.sum()).clip(0.55, 1.5)
    root, n, c, at, along, long, lying = ear_tufts(dice, (p, m, uv, area), look, root, n, c, at, along, long)
    if look.old:
        long *= 1.15
        more = shut_eye(dice, 7000)
        eye = np.linalg.norm(root - shape.EYE, axis=1)
        near = dice.choice(np.flatnonzero((eye > 1.5) & (eye < 2.1)), len(more[0]))  # They take the color of the fur around it.
        root, n, along = np.concatenate((root, more[0])), np.concatenate((n, more[1])), np.concatenate((along, more[2]))
        long, c, at = np.concatenate((long, dice.uniform(0.2, 0.34, len(near)))), np.concatenate((c, c[near])), np.concatenate((at, at[near]))
        lying = np.concatenate((lying, np.zeros(len(near))))
    clump = np.stack([paint.noise(root, 0.42, 51 + i) - 0.5 for i in range(3)], -1)
    stray = dice.normal(0, 0.13 if look.old else 0.09, (len(root), 3))
    points = [root - n * 0.02]
    here = root - n * 0.02
    for i in range(1, 6):  # Stands up at the root, then lies down.
        t = i / 5
        up = (0.60 - 0.56 * t) * (1 - 0.8 * lying)
        d = paint.unit(n * up[:, None] + along * (0.85 + 0.2 * t) + clump * 0.45 * t + stray + np.array((0, 0, -0.10 * t)))
        here = here + d * (long / 5)[:, None]
        points.append(here)
    points = np.stack(points, 1).astype(np.float32)
    face = paint.step(6.5, 4.5, np.linalg.norm(root - shape.HEAD - (1.5, 0, 0), axis=1))
    thick = 1 - 0.42 * face * (1 - lying)
    with open(os.path.join(OUT, f"{name}.bin"), "wb") as file:
        np.array(points.shape[:2], np.int32).tofile(file)
        np.concatenate((at, thick[:, None], points.reshape(len(root), -1)), 1).astype(np.float32).tofile(file)
    return points, c.astype(np.float32), thick.astype(np.float32)


def ear_tufts(dice, skin, look, root, n, c, at, along, long):
    """Adds the long pale hairs that lie across the inside of the ears. The last value returned tells them from the rest."""
    p, m, uv, area = skin
    middle, facing = p.mean(1), paint.unit(m.mean(1))
    chance = area * coat.tufts(middle, facing)[0]
    if chance.sum() <= 0:
        return root, n, c, at, along, long, np.zeros(len(root))
    count = 1500
    pick = dice.choice(len(p), count, p=chance / chance.sum())
    a, b = dice.random(count), dice.random(count)
    over = a + b > 1
    a[over], b[over] = 1 - a[over], 1 - b[over]
    w = np.stack((1 - a - b, a, b), 1)[:, :, None]
    more, normal = (p[pick] * w).sum(1), paint.unit((m[pick] * w).sum(1))
    _, way, room = coat.tufts(more, normal)  # They are shorter where the ear is narrow.
    return (np.concatenate((root, more)), np.concatenate((n, normal)), np.concatenate((c, coat.paint(more, normal, look)[0])),
            np.concatenate((at, (uv[pick] * w).sum(1))), np.concatenate((along, way)),
            np.concatenate((long, dice.uniform(0.8, 1.9, count) * room)), np.concatenate((np.zeros(len(root)), np.ones(count))))


def shut_eye(dice, count):
    """Places on the left eyeball where fur grows, as M_CatEye draws it shut: above and below the line where the lids meet."""
    ahead = np.array(shape.eye_direction(1), float); ahead /= np.linalg.norm(ahead)
    left = np.cross((0, 0, 1), ahead); left /= np.linalg.norm(left)
    up = np.cross(ahead, left)
    a, b = dice.uniform(-0.44, 0.44, count), dice.uniform(-0.44, 0.44, count)
    off = b + 0.06 - 1.2 * a * a
    keep = (np.hypot(a, b) < 0.44) & (np.abs(off) > 0.012)
    a, b, off = a[keep], b[keep], off[keep]
    angle, r = np.hypot(a, b) * np.pi, np.hypot(a, b) + 1e-6
    n = np.cos(angle)[:, None] * ahead + (np.sin(angle) * a / r)[:, None] * left + (np.sin(angle) * b / r)[:, None] * up
    d = 0.8 * left + np.sign(off)[:, None] * 0.75 * up
    return shape.EYE + n * shape.EYE_RADIUS, n, paint.unit(d - n * np.sum(d * n, -1, keepdims=True))


def bind_lids(cat):
    """The rims of the eyes go along with the lids, and the skin around them gives."""
    p = np.array([v.co for v in cat.data.vertices])
    for lid, shares in zip(shape.LIDS, shape.lid_shares(p)):
        groups = {side: cat.vertex_groups.new(name=lid + side) for side in ("_l", "_r")}
        for i in np.flatnonzero(shares > 0.004):
            for g in cat.data.vertices[i].groups:
                g.weight *= 1 - shares[i]
            groups["_l" if p[i, 1] > 0 else "_r"].add([int(i)], float(shares[i]), "REPLACE")
        note(f"{lid} moves {np.count_nonzero(shares > 0.004)} points")


def eyes():
    made = []
    for s in (1, -1):
        bpy.ops.mesh.primitive_uv_sphere_add(radius=shape.EYE_RADIUS, segments=40, ring_count=20)
        eye = bpy.context.object
        eye.name = "Eye"
        # Flat texture coordinates seen from the front, so the material can draw the iris in the middle.
        look = Vector(shape.eye_direction(s))
        eye.rotation_mode = "QUATERNION"
        eye.rotation_quaternion = look.to_track_quat("X", "Z")
        layer = eye.data.uv_layers.active
        for loop in eye.data.loops:
            v = eye.data.vertices[loop.vertex_index].co / shape.EYE_RADIUS
            wide = np.arccos(np.clip(v.x, -1, 1)) / np.pi
            r = max((v.y ** 2 + v.z ** 2) ** 0.5, 1e-6)
            layer.data[loop.index].uv = (0.5 - v.y / r * wide * 0.5, 0.5 + v.z / r * wide * 0.5)
        for v in eye.data.vertices:  # The clear front of an eye bulges a little.
            v.co *= 1 + 0.075 * float(paint.step(0.62, 0.98, v.co.x / shape.EYE_RADIUS))
        eye.location = Vector(shape.EYE * (1, s, 1))
        bpy.ops.object.shade_smooth()
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        made.append(eye)
    return made


def whiskers():
    """They leave the lips sideways and bend down under their own weight. No two are alike."""
    dice = np.random.default_rng(3)
    verts, faces = [], []
    def hair(start, d, long, thick, droop):
        d = d / np.linalg.norm(d)
        first, joints = len(verts), 14
        for i in range(joints):
            t = i / (joints - 1)
            at = start + d * long * t + np.array((-0.75, 0, -1)) * droop * long * t * t
            ahead = paint.unit(d + np.array((-0.75, 0, -1)) * droop * 2 * t)
            side = np.cross(ahead, (0, 0, 1)); side /= np.linalg.norm(side)
            up = np.cross(side, ahead)
            r = thick * (1 - t) ** 0.7 + 0.002
            for k in range(4):
                angle = k * np.pi / 2
                verts.append(at + (side * np.cos(angle) + up * np.sin(angle)) * r)
            if i:
                for k in range(4):
                    new, old = first + i * 4, first + (i - 1) * 4
                    faces.append((old + k, old + (k + 1) % 4, new + (k + 1) % 4, new + k))
    h = shape.HEAD
    for s in (1, -1):
        for row in range(3):
            for i in range(4):
                if (row, i) == (0, 0):
                    continue
                start = h + np.array(coat.whisker_root(row, i)) * (1, s, 1) - (0.05, 0.05 * s, 0)
                out = np.array((0.30 - i * 0.20, 1.0 * s, 0.26 - row * 0.34)) + dice.normal(0, 0.07, 3)
                hair(start, out, (3.2 + i * 0.85 - row * 0.35) * dice.uniform(0.88, 1.12), 0.021 + 0.002 * i, dice.uniform(0.16, 0.30))
        for i in range(4):  # over the eyes
            hair(h + (2.75 - i * 0.22, (1.42 + i * 0.26) * s, 2.0), np.array((0.75, (0.25 + i * 0.22) * s, 1.0)) + dice.normal(0, 0.06, 3), 2.6 - i * 0.3, 0.013, dice.uniform(0.18, 0.3))
    mesh = bpy.data.meshes.new("Whiskers")
    mesh.from_pydata([tuple(v) for v in verts], [], faces)
    made = bpy.data.objects.new("Whiskers", mesh)
    bpy.context.collection.objects.link(made)
    mesh.uv_layers.new()
    mesh.shade_smooth()
    return made


NECK = np.array((6.1, 0, 5.4)) / np.hypot(6.1, 5.4)  # The way it points, and the middle of the scarf.
KNOT = np.array((13.0, 0, 22.6))


def around_neck(x, y, z):
    """How far along the neck a place is, in cm, at what angle from the throat, and how far down the scarf hangs there."""
    t = (x - KNOT[0]) * NECK[0] + (z - KNOT[2]) * NECK[2]
    around = np.arctan2(y, (x - KNOT[0]) * NECK[2] - (z - KNOT[2]) * NECK[0])
    return t, around, 1.0 + 6.6 * np.clip(1 - np.abs(around) / 1.15, 0, 1)


def under_scarf(p):
    t, around, low = around_neck(p[:, 0], p[:, 1], p[:, 2])
    reach = 0.8 + 1.1 * np.clip(1.4 - np.abs(around), 0, 1)  # The bib is long, and would grow out through the cloth.
    return (t < reach) & (t > 0.5 - low) & (p[:, 0] > 9) & (np.abs(p[:, 1]) < 7.2)


def scarf():
    """A sailor's scarf, laid over the fur of the neck, with a point hanging down in front."""
    f = shape.sculpt(0.15)
    x, y, z = (f.low[i] + f.step * np.arange(f.count[i], dtype=np.float32) for i in range(3))
    x, y, z = np.meshgrid(x, y, z, indexing="ij", sparse=True)
    t, around, low = around_neck(x, y, z)
    folds = 0.13 * np.sin(around * 8 + t * 1.3) + 0.07 * np.sin(around * 15 - t)
    sheet = np.abs(f.value - 0.62 - folds) - 0.24
    inside = np.maximum(np.maximum(-low - t, t - 1.1), np.maximum(9.0 - x, np.abs(y) - 7.2))
    f.value = np.maximum(sheet, inside * 0.7).astype(np.float32)
    made = f.to_mesh("Scarf")
    made.select_set(True)
    bpy.context.view_layer.objects.active = made
    for kind, values in (("SMOOTH", {"iterations": 9, "factor": 0.5}), ("DECIMATE", {"ratio": 0.2})):
        step = made.modifiers.new(kind, kind)
        for key, value in values.items():
            setattr(step, key, value)
        bpy.ops.object.modifier_apply(modifier=step.name)
    layer = made.data.uv_layers.new()
    for loop in made.data.loops:  # Unrolled around the neck, for the dots.
        t, around, _ = around_neck(*made.data.vertices[loop.vertex_index].co)
        layer.data[loop.index].uv = (around * 5.2 / 10, t / 10)
    joint = np.array(next(a for name, _, a, _ in shape.bones() if name == "neck1"))
    made.data.transform(Matrix.Translation(-Vector(joint)))
    made.data.shade_smooth()
    return made, joint


view.clear()
cat = body()
note(f"body {len(cat.data.polygons)} faces")
if "pasha" in sys.argv:  # He wears the stray's hairs, which take their color from his coat.
    textures(cat.data, coat.PASHA, "T_PashaCoat", bumps=False)
    note("Pasha's coat painted")
    print("DONE")
    sys.exit(0)
if "kaptan" in sys.argv:
    textures(cat.data, coat.KAPTAN, "T_KaptanCoat", bumps=False)
    note("Kaptan's coat painted")
    made, joint = scarf()
    made.data.materials.append(bpy.data.materials.new("Scarf"))
    rig.export_solid(os.path.join(OUT, "SM_KaptanScarf.fbx"), [made])
    note(f"scarf {len(made.data.polygons)} faces")
    hairs, hair_color, hair_thick = fur(cat.data, HAIRS, coat.KAPTAN, "KaptanFur")
    note(f"{len(hairs)} hairs")
    if "look" in sys.argv:
        import look_materials
        balls, long_hairs = eyes(), whiskers()
        for thing, name in [(cat, "Coat"), (balls[0], "Eye"), (balls[1], "Eye"), (long_hairs, "Whisker")]:
            thing.data.materials.clear()
            thing.data.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
        look_materials.dress(cat, balls, long_hairs, hairs, hair_color, hair_thick, OUT, "T_KaptanCoat")
        look_materials._shader(made.data.materials[0], Base_Color=(0.02, 0.06, 0.16, 1), Roughness=0.9)
        made.location = Vector(joint)
        view.light()
        h = tuple(shape.HEAD)
        view.montage(view.sheet(OUT, "kaptan", (-6, 0, 16), [("1side", 90, 6, (-9, 0, 16), 118), ("2front", 25, 10), ("3face", 0, 2, h, 46), ("4face34", 38, 8, h, 46)],
                                100, size=(960, 700), samples=48), os.path.join(OUT, "kaptan.png"), 2)
        note("pictures")
    print("DONE")
    sys.exit(0)
textures(cat.data)
note("coat painted")
hairs, hair_color, hair_thick = fur(cat.data, 60000 if FACE else HAIRS)
note(f"{len(hairs)} hairs")
balls, long_hairs = eyes(), whiskers()
for thing, name in [(cat, "Coat"), (balls[0], "Eye"), (balls[1], "Eye"), (long_hairs, "Whisker")]:
    thing.data.materials.clear()
    thing.data.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
if FACE:
    import look_materials
    look_materials.dress(cat, balls, long_hairs, hairs, hair_color, hair_thick, OUT)
    view.light()
    h = tuple(shape.HEAD + (0, 0, 1.4))
    view.montage(view.sheet(OUT, "face", h, [("1front", 0, 6), ("2side", 38, 6), ("3profile", 88, 4), ("4high", 20, 30)], 30, size=(860, 860), samples=32),
                 os.path.join(OUT, "face.png"), 2)
    note("pictures")
    print("DONE")
    sys.exit(0)
skeleton = rig.skeleton("CatRig", shape.bones())
for bone in skeleton.data.bones:
    if bone.name.startswith(shape.LIDS):
        bone.use_deform = False  # They only move the skin around the eyes, which bind_lids gives them.
rig.bind(cat, skeleton)
bind_lids(cat)
for thing in balls + [long_hairs]:
    rig.bind_whole(thing, skeleton, "head")
note(f"bound to {len(skeleton.data.bones)} bones, {rig.loose_points(cat)} points without a bone")
whole = rig.export(os.path.join(OUT, "SK_Cat.fbx"), skeleton, [cat] + balls + [long_hairs])
rig.write_header(os.path.join(HERE, "..", "..", "Source", "LimanPaws", "Cat", "CatSkeleton.inl"), "make_cat.py", shape.bones())
note("exported")

if "look" in sys.argv:
    import look_materials
    look_materials.dress(cat, balls, long_hairs, hairs, hair_color, hair_thick, OUT)
    view.light()
    h = tuple(shape.HEAD)
    files = view.sheet(OUT, "cat", (-6, 0, 16), [
        ("1side", 90, 6, (-9, 0, 16), 118), ("2front", 25, 10), ("3face", 0, 2, h, 40), ("4face34", 38, 8, h, 40)], 100, size=(960, 700), samples=48)
    view.montage(files, os.path.join(OUT, "cat.png"), 2)
    note("pictures")
print("DONE")
