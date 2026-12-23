"""Makes the cat: a skinned body, painted coat, eyes, whiskers and fur. Output goes to Saved/Blender/Cat.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_cat.py
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
from mathutils import Vector

import cat_coat as coat
import cat_shape as shape
import liman_paint as paint
import liman_rig as rig
import liman_view as view

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "Saved", "Blender", "Cat"))
DRAFT = "draft" in sys.argv
TRIANGLES, TEXTURE, HAIRS = (30000, 1024, 60000) if DRAFT else (44000, 2048, 120000)
os.makedirs(OUT, exist_ok=True)
began = time.time()


def note(text):
    print(f"LOOK {time.time() - began:5.1f} s  {text}")


def body():
    made = shape.sculpt(0.16 if DRAFT else 0.12).to_mesh("Body")
    bpy.context.view_layer.objects.active = made
    made.select_set(True)
    made.data.calc_loop_triangles()
    less = made.modifiers.new("Less", "DECIMATE")
    less.ratio = TRIANGLES / len(made.data.loop_triangles)
    bpy.ops.object.modifier_apply(modifier="Less")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=1.25, island_margin=0.004, area_weight=0.6)
    bpy.ops.object.mode_set(mode="OBJECT")
    made.data.shade_smooth()
    return made


def streaks(p, n, along):
    """Fine lines along the fur: noise, smeared in the direction the hair lies."""
    out = 0
    for i in range(9):
        q = p + along * (i - 4) * 0.085
        out = out + paint.noise(q, 0.075, 3) + 0.6 * paint.noise(q, 0.16, 4)
    out = out / 9 / 1.6
    return np.clip((out - 0.5) * 3.2 + 0.5, 0, 1)


def textures(mesh):
    where, facing, used = paint.fill(mesh, TEXTURE)
    p, n = where[used], facing[used]
    c, fur = coat.paint(p, n)
    lines = streaks(p, n, coat.flow(p, n))
    c = c * (1 + ((lines - 0.5) * 0.75 * fur)[:, None])
    image = np.zeros((TEXTURE, TEXTURE, 4), np.float32)
    image[..., :3] = coat.GROUND
    image[used] = np.concatenate((c, fur[:, None]), 1)
    paint.save(os.path.join(OUT, "T_CatCoat.png"), image)
    height = np.full((TEXTURE, TEXTURE), 0.5, np.float32)
    height[used] = 0.5 + (lines - 0.5) * fur
    paint.save(os.path.join(OUT, "T_CatCoatNormal.png"), paint.normals_from_height(height, 1.1), screen=False)


def fur(mesh, count):
    """Hairs as a flat file: number of hairs, points per hair, then place on the texture and points of each."""
    dice = np.random.default_rng(7)
    p, m, uv = paint.triangles(mesh)
    area = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1)
    middle = p.mean(1)
    short = coat.length(middle, paint.unit(m.mean(1)))
    chance = area * np.clip(1.25 / np.maximum(short, 0.3), 0.7, 2.6)
    pick = dice.choice(len(p), count, p=chance / chance.sum())
    a, b = dice.random(count), dice.random(count)
    over = a + b > 1
    a[over], b[over] = 1 - a[over], 1 - b[over]
    w = np.stack((1 - a - b, a, b), 1)[:, :, None]
    root, n = (p[pick] * w).sum(1), paint.unit((m[pick] * w).sum(1))
    at = (uv[pick] * w).sum(1)
    c, furry = coat.paint(root, n)
    keep = furry > 0.55
    root, n, c, at = root[keep], n[keep], c[keep], at[keep]
    along, long = coat.flow(root, n), coat.length(root, n) * dice.normal(1, 0.16, keep.sum()).clip(0.55, 1.5)
    clump = np.stack([paint.noise(root, 0.42, 51 + i) - 0.5 for i in range(3)], -1)
    stray = dice.normal(0, 0.09, (len(root), 3))
    points = [root - n * 0.02]
    here = root - n * 0.02
    for i in range(1, 6):  # Stands up at the root, then lies down.
        t = i / 5
        d = paint.unit(n * (0.60 - 0.56 * t) + along * (0.85 + 0.2 * t) + clump * 0.45 * t + stray + np.array((0, 0, -0.10 * t)))
        here = here + d * (long / 5)[:, None]
        points.append(here)
    points = np.stack(points, 1).astype(np.float32)
    with open(os.path.join(OUT, "CatFur.bin"), "wb") as file:
        np.array(points.shape[:2], np.int32).tofile(file)
        np.concatenate((at, points.reshape(len(root), -1)), 1).astype(np.float32).tofile(file)
    return points, c.astype(np.float32)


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
        eye.location = Vector(shape.EYE * (1, s, 1))
        bpy.ops.object.shade_smooth()
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        made.append(eye)
    return made


def whiskers():
    dice = np.random.default_rng(3)
    verts, faces = [], []
    def hair(start, d, long, thick, droop):
        d = d / np.linalg.norm(d)
        first = len(verts)
        side = np.cross(d, (0, 0, 1)); side /= np.linalg.norm(side)
        up = np.cross(side, d)
        for i in range(9):
            t = i / 8
            at = start + d * long * t + np.array((-0.9, 0, -1)) * droop * long * t * t
            r = thick * (1 - 0.88 * t)
            for k in range(3):
                angle = k * 2 * np.pi / 3
                verts.append(at + (side * np.cos(angle) + up * np.sin(angle)) * r)
            if i:
                for k in range(3):
                    n, o = first + i * 3, first + (i - 1) * 3
                    faces.append((o + k, o + (k + 1) % 3, n + (k + 1) % 3, n + k))
    h = shape.HEAD
    for s in (1, -1):
        for row in range(3):
            for i in range(4):
                start = h + (4.3 - i * 0.42, (1.25 + i * 0.22) * s, -1.0 - row * 0.32)
                out = np.array((0.42 - i * 0.3, 1.0 * s, 0.30 - row * 0.26 + dice.normal(0, 0.05)))
                hair(start, out, 5.6 - abs(i - 1.5) * 0.7 - row * 0.4, 0.026, 0.10)
        for i in range(3):
            hair(h + (2.9 - i * 0.3, (1.5 + i * 0.35) * s, 1.75), np.array((0.55, 0.45 * s + i * 0.12 * s, 0.9)), 3.0 - i * 0.4, 0.018, 0.12)
    mesh = bpy.data.meshes.new("Whiskers")
    mesh.from_pydata([tuple(v) for v in verts], [], faces)
    made = bpy.data.objects.new("Whiskers", mesh)
    bpy.context.collection.objects.link(made)
    mesh.uv_layers.new()
    mesh.shade_smooth()
    return made


view.clear()
cat = body()
note(f"body {len(cat.data.polygons)} faces")
textures(cat.data)
note("coat painted")
hairs, hair_color = fur(cat.data, HAIRS)
note(f"{len(hairs)} hairs")
balls, long_hairs = eyes(), whiskers()
for thing, name in [(cat, "Coat"), (balls[0], "Eye"), (balls[1], "Eye"), (long_hairs, "Whisker")]:
    thing.data.materials.clear()
    thing.data.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
skeleton = rig.skeleton("CatRig", shape.bones())
rig.bind(cat, skeleton)
for thing in balls + [long_hairs]:
    rig.bind_whole(thing, skeleton, "head")
note(f"bound to {len(skeleton.data.bones)} bones, {rig.loose_points(cat)} points without a bone")
whole = rig.export(os.path.join(OUT, "SK_Cat.fbx"), skeleton, [cat] + balls + [long_hairs])
rig.write_header(os.path.join(HERE, "..", "..", "Source", "LimanPaws", "Cat", "CatSkeleton.inl"), "make_cat.py", shape.bones())
note("exported")

if "look" in sys.argv:
    import look_materials
    look_materials.dress(cat, balls, long_hairs, hairs, hair_color, OUT)
    view.light()
    h = tuple(shape.HEAD)
    files = view.sheet(OUT, "cat", (-6, 0, 16), [
        ("1side", 90, 6, (-9, 0, 16), 118), ("2front", 25, 10), ("3face", 0, 2, h, 40), ("4face34", 38, 8, h, 40)], 100, size=(960, 700), samples=48)
    view.montage(files, os.path.join(OUT, "cat.png"), 2)
    note("pictures")
print("DONE")
