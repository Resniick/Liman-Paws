"""Makes the people of the harbor: skinned bodies with faces, hands and draped clothes, their textures, and their hair.
Output goes to Saved/Blender/People.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_people.py [names] [dress] [look] [draft] [unpainted]
Without names it makes all of them. Clothes are draped once and kept; "dress" drapes them again. "look" takes pictures.
"unpainted" keeps the textures there are, which is much faster when only the meshes change.
Several people can be made at the same time, each in a Blender of its own.
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmesh
import bpy
import numpy as np
from mathutils import bvhtree, kdtree

import liman_paint as paint
import liman_rig as rig
import liman_view as view
import person_clothes as wear
import person_hair as hair
import person_outfits as outfits
import person_paint as colors
import person_shape as shape
from liman_paint import step, unit
from liman_shape import Field, ball, limb
from person_looks import LOOKS
from person_shape import CHIN, bump

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "Saved", "Blender", "People"))
DRAFT = "draft" in sys.argv
TEXTURE, STEP = (1024, 0.16) if DRAFT else (2048, 0.12)
BONES = shape.bones()
ORDER = {name: i for i, (name, *_) in enumerate(BONES)}
SMALL = ("eye", "lid", "brow", "mouth", "index", "middle", "ring", "little", "thumb")
os.makedirs(OUT, exist_ok=True)
began = time.time()

# How many triangles a piece gets, and how finely it is painted compared with others.
PIECES = {"head": (18000, 1.0), "hand": (4600, 0.72), "top": (9000, 0.85), "legs": (8000, 1.15), "skirt": (8000, 1.0), "scarf": (6000, 1.1), "vest": (5000, 1.0),
          "apron": (2500, 1.0), "strap": (400, 0.8), "collar": (1500, 1.1), "roll": (1500, 0.8), "cap": (2600, 1.1), "fez": (1800, 1.2), "hat": (4000, 1.1), "glasses": (1500, 0.7),
          "buttons": (900, 1.0), "shoes": (3200, 1.5), "socks": (700, 0.9), "hair": (6000, 0.8)}
WOVEN = {"legs": 0.5, "skirt": 0.5, "scarf": 0.5, "vest": 0.5, "apron": 0.5, "strap": 0.5, "collar": 0.5, "cap": 0.5, "top": 0.5, "socks": 1.0}
KNITTED = ("Kemal", "Elif")
# What is worn over what, from the outside in. Pressed clothes stay in this order. Whatever is not here never gives way.
OVER = {"apron": 0, "strap": 0, "vest": 1, "scarf": 1, "top": 2, "collar": 2, "roll": 2, "buttons": 2, "legs": 3, "skirt": 3, "socks": 4, "shoes": 4}
SEWN = ("top", "legs", "skirt", "scarf", "vest", "apron")
NECKS = {"Ayse": 6.6, "Kemal": 6.7, "Elif": 8.0, "Osman": 6.6, "Zeynep": 6.0, "Deniz": 8.0, "Ihsan": 6.6, "Yusuf": 7.0}  # how wide the hole for the neck is


def note(text):
    print(f"LOOK {time.time() - began:5.1f} s  {text}", flush=True)


class Part:
    """A piece of a person: its mesh, and what is known at each of its points."""

    def __init__(self, kind, thing, **known):
        self.kind, self.thing, self.known, self.weights = kind, thing, known, None

    @property
    def points(self):
        return wear.points_of(self.thing.data)


def nearest(points, among, count):
    """Shares of the nearest points of another cloud: indices and weights, a row for each point."""
    tree = kdtree.KDTree(len(among))
    for i, p in enumerate(among):
        tree.insert(p, i)
    tree.balance()
    found = [tree.find_n(p, count) for p in points]
    index = np.array([[f[1] for f in row] for row in found])
    near = 1 / (np.array([[f[2] for f in row] for row in found]) ** 2 + 1e-4)
    return index, near / near.sum(1, keepdims=True)


def carry(values, index, share):
    return np.einsum("ij,ij...->i...", share, np.asarray(values)[index])


def normals_of(mesh):
    n = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertex_normals.foreach_get("vector", n)
    return n.reshape(-1, 3)


def lighten(part):
    """Fewer triangles. What was known at the old points is carried over to the new ones."""
    mesh = part.thing.data
    mesh.calc_loop_triangles()
    share = PIECES[part.kind][0] / len(mesh.loop_triangles) * (0.6 if DRAFT else 1.0)
    if share < 1:
        old = part.points
        wear.apply(part.thing, "DECIMATE", ratio=share)
        if part.known:
            index, w = nearest(part.points, old, 3)
            part.known = {k: carry(v, index, w) for k, v in part.known.items()}
    part.thing.data.shade_smooth()


# ---- Bones

def groups_to_table(thing):
    table = np.zeros((len(thing.data.vertices), len(BONES)))
    names = [ORDER[g.name] for g in thing.vertex_groups]
    for v in thing.data.vertices:
        for g in v.groups:
            table[v.index, names[g.group]] = g.weight
    return table


def bound(thing, skeleton, follow):
    """Weights as Blender finds them, among the bones that `follow(name)` picks."""
    for bone in skeleton.data.bones:
        bone.use_deform = bone.name != "root" and follow(bone.name)
    rig.bind(thing, skeleton)
    table = groups_to_table(thing)
    thing.vertex_groups.clear()
    thing.modifiers.clear()
    thing.parent = None
    return table


def flesh(look, skeleton):
    """A plain body, only there to find out which bones move which place. Clothes and head ask it."""
    f = Field((-18, -72, -1), (22, 72, 176), 1.15)
    shape.body(f, look)
    f.join(limb((-1.8, 0, 143), (-0.6, 0, CHIN + 6), 6.0 * look.neck, 5.8 * look.neck), 2.0)
    f.join(ball((-0.8, 0, CHIN + 11), (9.4, 7.6, 11.4)), 2.0)
    for s in (1, -1):
        f.join(limb(shape.WRIST * (1, s, 1), shape.from_hand((14, 0, 0)) * (1, s, 1), 3.0, 3.0), 1.0)
    made = f.to_mesh("Flesh")
    table = bound(made, skeleton, lambda n: not n.startswith(SMALL))
    points = wear.points_of(made.data)
    bpy.data.objects.remove(made)
    return points, table


def smooth(mesh, table, times):
    mean = wear._neighbors(mesh)
    for _ in range(times):
        table = 0.4 * table + 0.6 * mean(table)
    return table


def from_flesh(part, body, times=5):
    index, w = nearest(part.known["before"], body[0], 4)
    return smooth(part.thing.data, carry(body[1], index, w), times)


def from_below(part, below):
    """Moves exactly like the cloth it lies on, so neither comes through the other."""
    index, w = nearest(part.points, below.points, 3)
    return carry(below.weights, index, w)


def hanging(part):
    """A skirt or an apron follows both legs, more the further down."""
    x, y, z = part.known["before"].T
    table = np.zeros((len(z), len(BONES)))
    low, shin, left = step(98, 70, z), 0.75 * step(56, 26, z), step(-8, 8, y)
    table[:, ORDER["pelvis"]] = 1 - low
    for side, share in (("_l", left), ("_r", 1 - left)):
        table[:, ORDER["thigh" + side]] = low * share * (1 - shin)
        table[:, ORDER["shin" + side]] = low * share * shin
    return table


def walking(part):
    x, y, z = part.known["before"].T
    table = np.zeros((len(z), len(BONES)))
    toes, shin = step(9.0, 13.5, x), step(7.5, 13.0, z)
    for side, mine in (("_l", y > 0), ("_r", y <= 0)):
        table[:, ORDER["toes" + side]] = mine * toes * (1 - shin)
        table[:, ORDER["foot" + side]] = mine * (1 - toes) * (1 - shin)
        table[:, ORDER["shin" + side]] = mine * shin
    return table


def expressive(p, table, look):
    """Gives lids, brows and the corners of the mouth to bones of their own."""
    a, z, ahead = np.abs(p[:, 1]), p[:, 2] - CHIN, step(2.5, 5.0, p[:, 0])
    own = np.zeros_like(table)
    for side, s in (("_l", 1), ("_r", -1)):
        mine = p[:, 1] * s > 0
        far, out, up, front = colors.to_eye(p, s, look)
        edge = np.clip(1 - (out / 1.42) ** 2, 0, 1) ** 0.75
        over = up - look.eye_open * 0.50 * edge * (1 - 0.10 * out)
        lid = mine * step(-0.22, -0.10, over) * (up > -0.05) * step(1.05, 0.30, over) * np.clip(1.06 - (out / 1.62) ** 2, 0, 1) ** 0.5 * step(-0.1, 0.35, front) * step(2.4, 1.9, far)
        brow = mine * 0.95 * bump((a - 3.3) / 3.6, (z - 13.9) / 2.2) * ahead * (1 - lid) * step(0.35, 0.9, over)
        mouth = mine * 0.95 * bump((a - 2.55) / 2.9, (z - 5.0) / 2.6) * ahead * (1 - lid)
        for name, w in (("lid", lid), ("brow", brow), ("mouth", mouth)):
            own[:, ORDER[name + side]] = w
    total = own.sum(1, keepdims=True)
    own /= np.maximum(total, 1)
    return table * (1 - np.minimum(total, 1)) + own


def few(table, most=4):
    """No more than four bones for a point, together one."""
    drop = np.argsort(table, 1)[:, :-most]
    np.put_along_axis(table, drop, 0, 1)
    table[table < 0.004] = 0
    return table / table.sum(1, keepdims=True)


def give(thing, table, skeleton):
    for bone, name in enumerate(n for n, *_ in BONES):
        w = table[:, bone]
        if w.any():
            group = thing.vertex_groups.new(name=name)
            for i in np.flatnonzero(w):
                group.add([int(i)], float(w[i]), "REPLACE")
    thing.parent = skeleton
    thing.modifiers.new("Armature", "ARMATURE").object = skeleton


# ---- Pieces

def bare(look, name, skeleton, body):
    """Head and hands."""
    fields = {"head": shape.sculpt_head(look, STEP, CHIN - 16)}
    made = fields["head"].to_mesh("Head")
    wear.largest_piece(made, lambda p: (p[:, 2] > 147) | (np.hypot((p[:, 0] + 2.2) / 1.05, p[:, 1]) < NECKS[name] + 1.6) & (p[:, 2] > CHIN - 15.5))
    head = Part("head", made)
    lighten(head)
    head.known["before"] = head.points
    head.weights = expressive(head.points, from_flesh(head, body, 2), look)
    arm = {"Zeynep": -26.0, "Deniz": -40.0}.get(name, -8.0)
    fields["hand"] = shape.sculpt_hand(look, STEP * 0.95, arm)
    made = fields["hand"].to_mesh("Hand")
    wear.largest_piece(made, lambda p: p[:, 0] > arm + 0.3)
    hand = Part("hand", made)
    lighten(hand)
    q = hand.points
    made.data.flip_normals()  # A hand's own directions are mirrored. Without this the left hand would be inside out, and the right one too.
    parts = [head]
    for s, side in ((1, "_l"), (-1, "_r")):
        thing = made if s > 0 else made.copy()
        if s < 0:
            thing.data = made.data.copy()
            bpy.context.collection.objects.link(thing)
            thing.data.flip_normals()
        wear.move_to(thing.data, (shape.WRIST + q @ shape.hand_frame()) * (1, s, 1))
        part = Part("hand", thing, before=(shape.WRIST + q @ shape.hand_frame()) * (1, s, 1))
        part.weights = bound(thing, skeleton, lambda n: n.endswith(side) and n.startswith(SMALL[4:] + ("hand", "forearm", "upperarm")))
        parts.append(part)
    return parts, fields


def fabric(kind, before):
    """Where a place is on its cloth, in cm: around, and along. Also how far around it goes before it starts over."""
    x, y, z = before.T
    t, _ = wear.along_arm(before)
    arm = wear.on_arm(before) & (kind in ("top",))
    around, period = np.arctan2(y, x + 1.0) * 14, np.full(len(x), 28 * np.pi)
    along = z.copy()
    if kind in ("legs", "socks", "shoes"):
        around, period = np.arctan2(np.abs(y) - 9.8, x) * 8, np.full(len(x), 16 * np.pi)
    if kind == "hair":
        around = np.where(x < -12, y * 1.2, np.arctan2(y, np.abs(z - CHIN - 14) + 2) * 8)
        along = np.where(x < -12, z, x)
    if arm.any():
        q = (before * (1, 1, 1) - 0) * np.stack((np.ones(len(x)), np.sign(y), np.ones(len(x))), 1)
        q = (q - shape.WRIST) @ shape.hand_frame().T
        around = np.where(arm, np.arctan2(q[:, 1], q[:, 2]) * 6, around)
        along = np.where(arm, -t * 28, along)
        period = np.where(arm, 12 * np.pi, period)
    return np.stack((around, along), 1), period, arm, t


def clothes(name, look, body, head):
    path = os.path.join(OUT, f"{name}-clothes.npz")
    if "dress" in sys.argv or not os.path.exists(path):
        coarse = shape.sculpt_body(look, 0.9).to_mesh("Body")
        skull = shape.sculpt_head(look, 0.25).to_mesh("Skull")
        pieces = outfits.dress(name, look, coarse, skull)
        wear.keep_pieces(path, pieces)
        for piece in pieces + [outfits.Piece("", coarse, None), outfits.Piece("", skull, None)]:
            bpy.data.objects.remove(piece.thing)
        note("draped")
    pieces = wear.saved_pieces(path)
    legs = shape.sculpt_body(look, 0.7)
    top = {"Ayse": 42, "Zeynep": 26, "Kemal": 14}.get(name, 20)
    made = legs.to_mesh("Socks")
    wear.largest_piece(made, lambda p: (p[:, 2] < top) & (p[:, 2] > 3.6) & (p[:, 0] < 4.5) & (p[:, 1] > 0))
    other = made.copy(); other.data = made.data.copy()
    bpy.context.collection.objects.link(other)
    wear.move_to(other.data, wear.points_of(made.data) * (1, -1, 1))
    other.data.flip_normals()
    pieces += [("socks", made, wear.points_of(made.data)), ("socks", other, wear.points_of(other.data))]
    long = hair.mass(name, look, None if name == "Elif" else head.thing.data, hair.Skull(look))
    if long:
        pieces.append(("hair", long, wear.points_of(long.data)))
    parts = []
    for kind, thing, before in pieces:
        mesh = thing.data
        lying = wear.points_of(mesh)
        wear.move_to(mesh, before)
        facing = normals_of(mesh).copy()
        wear.move_to(mesh, lying)
        fold = np.zeros(len(lying))
        if kind in SEWN and len(wear.open_edges(mesh)):
            fold = wear.folds(mesh)
        part = Part(kind, thing, before=before, facing=facing, fold=fold)
        lighten(part)
        if kind == "skirt":
            part.weights = hanging(part)
        elif kind == "shoes":
            part.weights = walking(part)
        elif kind in ("hat", "cap", "glasses", "hair"):
            part.weights = np.eye(len(BONES))[np.full(len(part.points), ORDER["head"])]
        elif kind in ("vest", "apron", "buttons", "strap"):
            part.weights = from_below(part, [p for p in parts if p.kind in ("top", "vest")][-1])
            if kind == "apron":
                low = step(88, 74, part.known["before"][:, 2])[:, None]   # below the shirt
                part.weights = part.weights * (1 - low) + hanging(part) * low
        else:
            part.weights = from_flesh(part, body)
            if kind == "top":                                          # Over the hips it goes with what is under it, or thighs come through the hem.
                low = (step(108, 99, part.points[:, 2]) * (1 - wear.on_arm(part.known["before"])))[:, None]
                part.weights = part.weights * (1 - low) + from_below(part, [p for p in parts if p.kind in ("legs", "skirt")][-1]) * low
        parts.append(part)
    for part in parts:
        part.known["tucked"] = tucked(part, parts)
    for part in parts:
        part.known["covered"] = covered(part, parts)
    return parts


def tucked(part, parts, room=0.9):
    """Where the points of a piece go to stay inside the trousers: boots are wider than some legs. `room` is in cm."""
    p = part.points.astype(np.float64)
    legs = [other for other in parts if other.kind == "legs"]
    if part.kind not in ("shoes", "socks") or not legs:
        return p
    mesh = legs[0].thing.data
    mesh.calc_loop_triangles()
    tree = bvhtree.BVHTree.FromPolygons(legs[0].points.tolist(), [tuple(t.vertices) for t in mesh.loop_triangles])
    hem = legs[0].points[:, 2].min()
    for i in np.flatnonzero(p[:, 2] > hem):
        firm = min((p[i, 2] - hem) / 2, 1)                         # Below the hem a shoe is as wide as it likes.
        for _ in range(3):
            at, out, _, _ = tree.find_nearest(p[i].tolist())
            away, out = p[i] - at, np.array(out)
            deep = away @ out
            if np.linalg.norm(away - deep * out) > 0.3:            # The nearest is the hem: this is in front of it, not under it.
                break
            p[i] -= out * max(deep + room, 0) * firm
    return p


def covered(part, parts):
    """How many garments hang over each point of a piece: whole numbers, and running out near the edge of what covers it."""
    count = np.zeros(len(part.points))
    if part.kind not in ("vest", "top", "legs", "skirt", "socks", "shoes"):
        return count
    out = normals_of(part.thing.data)
    for other in parts:
        if other.kind in SEWN and OVER[other.kind] < OVER[part.kind]:
            mesh = other.thing.data
            mesh.calc_loop_triangles()
            tree = bvhtree.BVHTree.FromPolygons(other.points.tolist(), [tuple(t.vertices) for t in mesh.loop_triangles])
            hit = np.array([tree.ray_cast((p - 0.3 * n).tolist(), n.tolist(), 8)[0] is not None for p, n in zip(part.known["tucked"], out)], float)
            near = 2 * smooth(part.thing.data, hit[:, None], 8)[:, 0]
            # Trousers, and shirts at the hips, go on being thin a few cm below a hem: when someone crouches, that part swings up under it.
            beyond = 1 if part.kind in ("legs", "skirt") else step(112, 100, part.points[:, 2]) if part.kind == "top" else 0
            count += np.clip(near - 1 + beyond, 0, 1)
    rim = np.unique(wear.open_edges(part.thing.data))
    count[rim[count[rim] < 0.3]] = 0                               # These edges are folded, and a fold goes where its cloth goes.
    return np.minimum(count, 2)


def out_of_sight(part, room=6):
    """Which points are so far in under other cloth that nobody ever sees them. `room` is in cm, for looking up under a hem."""
    under = part.known["covered"] > 0.99
    if part.kind not in ("top", "legs", "skirt") or under.all() or not under.any():
        return np.zeros(len(under), bool)
    p = part.known["tucked"]                                       # The pieces are one mesh by now, so ask what was noted.
    # A few points on the rim of a waistband look past what covers them. Only those among others like them count.
    around, _ = nearest(p[~under], p, 8)
    seen = p[~under][(~under)[around].mean(1) > 0.5]
    if not len(seen):
        return under
    index, _ = nearest(p, seen, 1)
    return under & (np.linalg.norm(p - seen[np.asarray(index).reshape(len(p), -1)[:, 0]], axis=1) > room)


def leave_out(mesh, hidden):
    """Takes away the faces between hidden points. When someone crouches, what is over them crumples, and they would come through."""
    made = bmesh.new()
    made.from_mesh(mesh)
    made.verts.ensure_lookup_table()
    gone = [f for f in made.faces if all(hidden[v.index] for v in f.verts)]
    bmesh.ops.delete(made, geom=gone, context="FACES")
    made.to_mesh(mesh)
    made.free()
    return len(gone)


def unwrap(part):
    """Flattens a piece, to its real size in cm times how finely it is painted."""
    thing, mesh = part.thing, part.thing.data
    bpy.ops.object.select_all(action="DESELECT")
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing
    while mesh.uv_layers:
        mesh.uv_layers.remove(mesh.uv_layers[0])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=1.2, island_margin=0.0, area_weight=0.6)
    bpy.ops.object.mode_set(mode="OBJECT")
    p, _, uv = paint.triangles(mesh)
    real = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1).sum()
    a, b = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    flat = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum()
    return uv * np.sqrt(real / flat) * PIECES[part.kind][1]


def together(name, parts):
    """One mesh out of many pieces, with its texture coordinates laid out side by side. Also which piece each point is from."""
    points, faces, flat, whose, tables, first, offset = [], [], [], [], [], 0, 0.0
    for i, part in enumerate(parts):
        uv = unwrap(part)
        mesh = part.thing.data
        corners = np.empty(len(mesh.loop_triangles) * 3, np.int32)
        mesh.loop_triangles.foreach_get("vertices", corners)
        points.append(part.points)
        faces.append(corners.reshape(-1, 3) + first)
        flat.append(uv - uv.min((0, 1)) + (offset, 0))
        offset += np.ptp(uv[..., 0]) + 1
        whose.append(np.full(len(part.points), i))
        tables.append(part.weights)
        first += len(part.points)
        bpy.data.objects.remove(part.thing)
    points, faces, flat = np.concatenate(points), np.concatenate(faces), np.concatenate(flat)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(), [], faces.tolist())
    layer = mesh.uv_layers.new(name="Painted")
    layer.uv.foreach_set("vector", (flat / offset).astype(np.float32).ravel())
    made = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(made)
    bpy.ops.object.select_all(action="DESELECT")
    made.select_set(True)
    bpy.context.view_layer.objects.active = made
    bpy.context.scene.tool_settings.use_uv_select_sync = True
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, shape_method="CONVEX", margin_method="FRACTION", margin=0.0022 if not DRAFT else 0.004)
    bpy.ops.object.mode_set(mode="OBJECT")
    note("laid out")
    mesh.shade_smooth()
    return made, np.concatenate(whose), few(np.concatenate(tables))


class Bumps:
    """Turns surfaces with fine detail into a normal map for a coarser mesh, green down as Unreal wants it."""

    def __init__(self, mesh, texels):
        self.t = texels
        mesh.calc_tangents(uvmap=mesh.uv_layers[0].name)
        n = len(mesh.loop_triangles)
        loops = np.empty(n * 3, np.int32)
        mesh.loop_triangles.foreach_get("loops", loops)
        way, sign = np.empty(len(mesh.loops) * 3, np.float32), np.empty(len(mesh.loops), np.float32)
        mesh.loops.foreach_get("tangent", way)
        mesh.loops.foreach_get("bitangent_sign", sign)
        self.n = unit(texels.corner_values(texels.m))
        self.u = texels.corner_values(way.reshape(-1, 3)[loops].reshape(n, 3, 3))
        self.v = np.cross(self.n, self.u) * texels.corner_values(sign[loops].reshape(n, 3))[:, None]
        p, _, uv = paint.triangles(mesh)
        a, b = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
        self.dense = texels.size * np.sqrt(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum() / np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1).sum())

    def map(self, true, height, deep):
        """`true` is how the surface really faces, `height` what is added to it, `deep` cm for each unit of height."""
        flat = np.stack([(true * axis).sum(1) for axis in (self.u, self.v, self.n)], 1)
        flat[:, 2] = np.maximum(flat[:, 2], 0.25)
        h = self.t.picture(height)
        slope = np.stack([(np.roll(h, -1, axis) - np.roll(h, 1, axis))[self.t.used] for axis in (1, 0)], 1) * deep * self.dense / 2
        flat = unit(flat / flat[:, 2:])
        flat[:, :2] -= np.clip(slope, -0.8, 0.8) * flat[:, 2:]
        flat = unit(flat)
        return np.stack((flat[:, 0], -flat[:, 1]), 1) * 0.5 + 0.5


def slope_of(field, p, e):
    return unit(np.stack([field.at(p + d) - field.at(p - d) for d in np.eye(3, dtype=np.float32) * e], 1))


def painted(name, atlas, t, color, rough, shape_, third, open_):
    """Two pictures: color and roughness, then bumps, a mask and shade."""
    first = t.picture(np.concatenate((color, rough[:, None]), 1))
    first[~t.used, :3] = color.mean(0)
    paint.save(os.path.join(OUT, f"T_{name}{atlas}.png"), first)
    second = t.picture(np.concatenate((shape_, third[:, None], open_[:, None]), 1))
    second[~t.used] = (0.5, 0.5, 0, 1)
    paint.save(os.path.join(OUT, f"T_{name}{atlas}Shape.png"), second, screen=False)


def paint_skin(name, look, made, whose, parts, fields):
    mesh = made.data
    t = paint.Texels(mesh, TEXTURE)
    p, n = t.corner_values(t.p), unit(t.corner_values(t.m))
    piece = whose[t.corners[:, 0]][t.tri[t.used]]
    count = len(p)
    c, rough, height, open_, true = np.zeros((count, 3)), np.zeros(count), np.zeros(count), np.ones(count), n.copy()
    mask = np.ones(count)
    for i, part in enumerate(parts):
        mine = np.flatnonzero(piece == i)
        q, m = p[mine], n[mine]
        if part.kind == "head":
            f = fields["head"]
            true[mine] = slope_of(f, q, STEP)
            open_[mine] = f.openness(q, m)
            grown = hair.scalp(name, q) if name != "Ayse" else np.zeros(len(q))
            if name in ("Elif", "Zeynep"):
                grown = grown * (0.45 + 0.55 * grown)  # Roots shine through where the hair is thin.
            c[mine], rough[mine], height[mine] = colors.face(q, m, look, open_[mine], grown)
            mask[mine] = 1 - 0.8 * np.maximum(grown, colors.brows(q, look))
        else:
            s = 1 if q[:, 1].mean() > 0 else -1
            h, w = shape.to_hand(q * (1, s, 1)), (m * (1, s, 1)) @ shape.hand_frame().T
            f = fields["hand"]
            true[mine] = (slope_of(f, h, STEP) @ shape.hand_frame()) * (1, s, 1)
            open_[mine] = f.openness(h, w, (0.3, 0.8))
            c[mine], rough[mine], height[mine] = colors.hand(h, look, open_[mine])
    bumps = Bumps(mesh, t)
    painted(name, "Skin", t, c, rough, bumps.map(true, height, 0.012), mask, open_)
    note(f"skin painted, {bumps.dense:.0f} texels per cm")


def paint_cloth(name, look, made, whose, parts):
    mesh = made.data
    corners = np.empty(len(mesh.loops), np.int32)
    mesh.loops.foreach_get("vertex_index", corners)
    corners = corners.reshape(-1, 3)
    if "unpainted" not in sys.argv:
        paint_threads(name, look, mesh, whose, parts)

    # A second set of coordinates runs with the threads, for the weave that the game lays over the cloth. One unit is 10 cm.
    at, around = np.zeros((len(whose), 2)), np.ones(len(whose))
    for i, part in enumerate(parts):
        at[whose == i], around[whose == i], _, _ = fabric(part.kind, part.known["before"])
    flat = at[corners]
    turn = np.round((flat[:, :, 0] - flat[:, :1, 0]) / around[corners[:, 0]][:, None])
    flat[:, :, 0] -= turn * around[corners[:, 0]][:, None]
    layer = mesh.uv_layers.new(name="Threads")
    layer.uv.foreach_set("vector", (flat / 10).astype(np.float32).ravel())

    # A third set says which layer this is, from the outside in, and whether it gives way: 0 if not, otherwise 1 and how many cover it.
    worn = sorted({OVER[part.kind] for part in parts if part.kind in OVER})
    order = np.concatenate([np.stack((np.full(len(part.known["covered"]), worn.index(OVER[part.kind])), 1 + part.known["covered"]), 1) if part.kind in OVER
                            else np.zeros((len(part.known["covered"]), 2)) for part in parts]).astype(np.float32)
    layer = mesh.uv_layers.new(name="Order")
    layer.uv.foreach_set("vector", order[corners].ravel())
    mesh.uv_layers.active_index = 0


def paint_threads(name, look, mesh, whose, parts):
    t = paint.Texels(mesh, TEXTURE)
    known = {k: np.concatenate([part.known[k] for part in parts]) for k in ("before", "facing", "fold")}
    before, facing, fold = (t.point_values(known[k]) for k in ("before", "facing", "fold"))
    n = unit(t.corner_values(t.m))
    piece = whose[t.corners[:, 0]][t.tri[t.used]]
    count = len(n)
    c, rough, height, woven = np.zeros((count, 3)), np.zeros(count), np.zeros(count), np.zeros(count)
    for i, part in enumerate(parts):
        mine = np.flatnonzero(piece == i)
        at, _, arm, down = fabric(part.kind, before[mine])

        def strew(size, seed, petals):
            places = colors.scatter(part.known["before"], part.known["facing"], size * 0.92, seed)
            return colors.flowers(before[mine], places, size, seed, petals)
        c[mine], rough[mine], height[mine] = colors.cloth(name, part.kind, before[mine], at, fold[mine], arm, down, strew)
        woven[mine] = 1.0 if part.kind == "top" and name in KNITTED else WOVEN.get(part.kind, 0.0)
    bumps = Bumps(mesh, t)
    painted(name, "Cloth", t, c, rough, bumps.map(n, height, 0.03), woven, np.clip(1 - 0.5 * np.clip(fold, 0, 1), 0, 1))
    note(f"clothes painted, {bumps.dense:.0f} texels per cm")


def eyes(look):
    """Two balls. Their texture coordinates are seen from the front, so the material can draw the iris in the middle."""
    made = []
    for s, side in ((1, "_l"), (-1, "_r")):
        bpy.ops.mesh.primitive_uv_sphere_add(radius=shape.EYE_RADIUS, segments=32, ring_count=20)
        ball_ = bpy.context.object
        ball_.name = "Eye" + side
        layer = ball_.data.uv_layers.active
        for loop in ball_.data.loops:
            v = ball_.data.vertices[loop.vertex_index].co / shape.EYE_RADIUS
            wide = np.arccos(np.clip(v.x, -1, 1)) / np.pi
            r = max((v.y ** 2 + v.z ** 2) ** 0.5, 1e-6)
            layer.data[loop.index].uv = (0.5 - v.y / r * wide * 0.5, 0.5 + v.z / r * wide * 0.5)
        ball_.data.transform(__import__("mathutils").Matrix.Translation(shape.eye_place(s, look)))
        ball_.data.shade_smooth()
        ball_.data.uv_layers.new(name="Threads")
        ball_.data.uv_layers.new(name="Order")
        ball_.data.uv_layers[0].name = "Painted"
        made.append((ball_, "eye" + side))
    return made


def dress_up(name, look, skin, cloth, balls, lines, other):
    """Materials for pictures taken here. The game has its own."""
    def material(label, atlas=None, **values):
        m = bpy.data.materials.new(label)
        m.use_nodes = True
        nodes, links = m.node_tree.nodes, m.node_tree.links
        shader = nodes["Principled BSDF"]
        for key, value in values.items():
            shader.inputs[key.replace("_", " ")].default_value = value
        if atlas:
            first, second = nodes.new("ShaderNodeTexImage"), nodes.new("ShaderNodeTexImage")
            for node, end in ((first, ""), (second, "Shape")):
                node.image = bpy.data.images.load(os.path.join(OUT, f"T_{name}{atlas}{end}.png"))
                node.image.alpha_mode = "CHANNEL_PACKED"
            second.image.colorspace_settings.name = "Non-Color"
            links.new(first.outputs["Color"], shader.inputs["Base Color"])
            links.new(first.outputs["Alpha"], shader.inputs["Roughness"])
            split, whole, up, bump_ = (nodes.new(k) for k in ("ShaderNodeSeparateColor", "ShaderNodeCombineColor", "ShaderNodeMath", "ShaderNodeNormalMap"))
            up.operation = "SUBTRACT"; up.inputs[0].default_value = 1
            links.new(second.outputs["Color"], split.inputs[0])
            links.new(split.outputs[0], whole.inputs[0])
            links.new(split.outputs[1], up.inputs[1]); links.new(up.outputs[0], whole.inputs[1])
            whole.inputs[2].default_value = 1
            links.new(whole.outputs[0], bump_.inputs["Color"])
            bump_.uv_map = "Painted"
            links.new(bump_.outputs[0], shader.inputs["Normal"])
        return m
    skin.data.materials.clear(); cloth.data.materials.clear()
    skin.data.materials.append(material("s", "Skin", Subsurface_Weight=0.12, Subsurface_Scale=0.6))
    cloth.data.materials.append(material("c", "Cloth"))
    eye = material("e", Roughness=0.05)
    size = 256
    v, u = (np.mgrid[0:size, 0:size] + 0.5) / size * 2 - 1
    r = np.hypot(u, v)
    iris = paint.color(look.eyes) * (0.8 + 0.4 * np.sin(np.arctan2(v, u) * 40))[..., None] * 1.6
    white = np.array((0.62, 0.56, 0.52)) * np.ones_like(iris)
    pixels = paint.mix(white, iris, step(0.175, 0.16, r)) * step(0.055, 0.07, r)[..., None] * (1 - 0.6 * step(0.05, 0.0, np.abs(r - 0.17)))[..., None]
    image = bpy.data.images.new("Iris", size, size, float_buffer=True)
    image.pixels.foreach_set(np.concatenate((pixels, np.ones((size, size, 1))), -1).astype(np.float32).ravel())
    node = eye.node_tree.nodes.new("ShaderNodeTexImage"); node.image = image
    eye.node_tree.links.new(node.outputs["Color"], eye.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    for ball_, _ in balls:
        ball_.data.materials.clear(); ball_.data.materials.append(eye)
    data = bpy.data.hair_curves.new("Hair")
    data.add_curves([lines.shape[1]] * len(lines))
    data.position_data.foreach_set("vector", lines.ravel())
    data.attributes.new("radius", "FLOAT", "POINT").data.foreach_set("value", np.tile(np.linspace(0.018, 0.006, lines.shape[1]), len(lines)).astype(np.float32))
    tint = paint.mix(paint.color(look.hair), paint.color(look.grey or look.hair), other) * np.random.default_rng(1).uniform(0.7, 1.4, (len(lines), 1))
    data.attributes.new("tint", "FLOAT_COLOR", "CURVE").data.foreach_set("color", np.concatenate((tint, np.ones((len(tint), 1))), 1).astype(np.float32).ravel())
    strand = material("h", Roughness=0.4)
    node = strand.node_tree.nodes.new("ShaderNodeAttribute"); node.attribute_name = "tint"
    strand.node_tree.links.new(node.outputs["Color"], strand.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    data.materials.append(strand)
    bpy.context.collection.objects.link(bpy.data.objects.new("Hair", data))


def make(name):
    look = LOOKS[name]
    view.clear()
    skeleton = rig.skeleton("PersonRig", BONES)
    body = flesh(look, skeleton)
    note(f"{name}: bones")
    naked, fields = bare(look, name, skeleton, body)
    note("head and hands")
    dressed = clothes(name, look, body, naked[0])
    note("clothes")
    lines, other = hair.strands(name, look, naked[0].thing.data, hair.Skull(look))
    with open(os.path.join(OUT, f"{name}Hair.bin"), "wb") as file:
        np.array(lines.shape[:2], np.int32).tofile(file)
        root = np.stack((other, np.full(len(other), 0.5)), 1)
        np.concatenate((root, np.ones((len(lines), 1)), lines.reshape(len(lines), -1)), 1).astype(np.float32).tofile(file)
    note(f"{len(lines)} hairs of {lines.shape[1]} points")
    skin, whose, table = together("Skin", naked)
    if "unpainted" not in sys.argv:
        paint_skin(name, look, skin, whose, naked, fields)
    skin.data.uv_layers.new(name="Threads")
    skin.data.uv_layers.new(name="Order").uv.foreach_set("vector", np.zeros(2 * len(skin.data.loops), np.float32))
    give(skin, table, skeleton)
    cloth, whose, table = together("Cloth", dressed)
    paint_cloth(name, look, cloth, whose, dressed)
    wear.move_to(cloth.data, np.concatenate([part.known["tucked"] for part in dressed]))
    # Nobody sees an edge under something else, and a fold there would come out through it.
    sewn = np.concatenate([(part.known["covered"] < 0.3) & (part.kind in SEWN) for part in dressed])
    whence = wear.hem(cloth, sewn)
    give(cloth, table[whence], skeleton)
    note(f"{leave_out(cloth.data, np.concatenate([out_of_sight(part) for part in dressed])[whence])} triangles left out under other cloth")
    balls = eyes(look)
    for ball_, bone in balls:
        rig.bind_whole(ball_, skeleton, bone)
    for thing, label in [(skin, "Skin"), (cloth, "Cloth")] + [(b, "Eye") for b, _ in balls]:
        thing.data.materials.clear()
        thing.data.materials.append(bpy.data.materials.get(label) or bpy.data.materials.new(label))
        thing.data.uv_layers.active_index = 0
    for bone in skeleton.data.bones:
        bone.use_deform = bone.name != "root"
    rig.export(os.path.join(OUT, f"SK_{name}.fbx"), skeleton, [skin, cloth] + [b for b, _ in balls])
    note(f"exported: {len(skin.data.polygons)} triangles of skin, {len(cloth.data.polygons)} of cloth")
    if "look" in sys.argv:
        dress_up(name, look, skin, cloth, balls, lines, other)
        view.light(0.7, 3.4)
        h = (0, 0, CHIN + 9)
        files = view.sheet(OUT, name, (0, 0, 88), [("1", 12, 2, h, 78), ("2", 48, 4, h, 78), ("3", 160, 8, h, 90), ("4", 20, 2), ("5", 200, 4)], 330, size=(520, 640), lens=60, samples=32)
        view.montage(files, os.path.join(OUT, f"{name}.png"), 5)
        note("pictures")


for person in [n for n in LOOKS if n in sys.argv] or list(LOOKS):
    make(person)
header = os.path.join(HERE, "..", "..", "Source", "LimanPaws", "NPC", "HumanSkeleton.inl")
rig.write_header(header, "make_people.py", BONES)
print("DONE")
