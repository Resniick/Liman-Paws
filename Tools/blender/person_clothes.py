"""Clothes: cut from the shape of the body, made a little too large, and left to fall into folds by Blender's cloth solver."""
import bmesh
import bpy
import numpy as np

import person_shape as shape
from person_shape import curve
from liman_paint import step
from liman_shape import Field, ball, limb, smooth_curve

METER = 0.01  # The solver expects meters.


def points_of(mesh):
    p = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", p)
    return p.reshape(-1, 3)


def move_to(mesh, p):
    mesh.vertices.foreach_set("co", np.asarray(p, np.float32).ravel())
    mesh.update()


def apply(thing, kind, **values):
    bpy.context.view_layer.objects.active = thing
    step = thing.modifiers.new(kind, kind)
    for key, value in values.items():
        setattr(step, key, value)
    bpy.ops.object.modifier_apply(modifier=step.name)


def along_arm(p):
    """How far down an arm a place is, 0 at the shoulder, 1 at the elbow, 2 at the wrist, and how far it is from the bone."""
    q = np.array(p, float); q[:, 1] = np.abs(q[:, 1])
    out = []
    for a, b in ((shape.SHOULDER, shape.ELBOW), (shape.ELBOW, shape.WRIST)):
        d = b - a
        t = (q - a) @ d / (d @ d)
        out.append((t, np.linalg.norm(q - a - np.clip(t, 0, 1)[:, None] * d, axis=1)))
    (t0, d0), (t1, d1) = out
    return np.where(d0 <= d1, np.minimum(t0, 1), 1 + np.maximum(t1, 0)), np.minimum(d0, d1)


def on_arm(p):
    t, far = along_arm(p)
    return (far < 11) & (t > 0.12) & (np.abs(p[:, 1]) > 17)


def neckline(p, wide=8.0, front=0.0, vee=0.0):
    """Whether a place is outside the hole for the head. `front` lowers it in front, `vee` cuts a point downwards."""
    r = np.hypot((p[:, 0] + 2.2) / 1.05, p[:, 1])
    low = 146.5 - np.where(p[:, 0] > -1, front, 0)
    hole = (r < wide) & (p[:, 2] > low - 4)
    if vee:
        hole |= (p[:, 0] > 2) & (p[:, 2] > 145 - vee) & (np.abs(p[:, 1]) < (p[:, 2] - 145 + vee) * 0.42)
    return ~hole


def open_edges(mesh):
    """The edges with cloth on one side only, as pairs of points."""
    loops = np.empty(len(mesh.loops), np.int64)
    mesh.loops.foreach_get("edge_index", loops)
    count = np.bincount(loops, minlength=len(mesh.edges))
    e = np.empty(len(mesh.edges) * 2, np.int64)
    mesh.edges.foreach_get("vertices", e)
    return e.reshape(-1, 2)[count == 1]


def even_edges(mesh, times=14):
    """Hems are cut along the grid, in steps. This draws them straight."""
    e, p = open_edges(mesh), points_of(mesh)
    count = np.bincount(e.ravel(), minlength=len(p))[:, None]
    on = count[:, 0] > 0
    for _ in range(times):
        total = np.zeros_like(p, np.float64)
        np.add.at(total, e[:, 0], p[e[:, 1]])
        np.add.at(total, e[:, 1], p[e[:, 0]])
        p[on] = 0.4 * p[on] + 0.6 * (total[on] / count[on])
    move_to(mesh, p)


def largest_piece(made, keep=None):
    """Removes points that `keep` leaves out, and then every crumb that hangs loose."""
    p = points_of(made.data)
    good = np.ones(len(p), bool) if keep is None else keep(p)
    e = np.empty(len(made.data.edges) * 2, np.int64)
    made.data.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    e = e[good[e].all(1)]
    name = np.arange(len(p))
    while True:  # Every point takes the lowest number among its neighbors until nothing changes.
        new = name.copy()
        np.minimum.at(new, e[:, 0], name[e[:, 1]])
        np.minimum.at(new, e[:, 1], name[e[:, 0]])
        new = new[new]
        if (new == name).all():
            break
        name = new
    names, sizes = np.unique(name[good], return_counts=True)
    good &= name == names[np.argmax(sizes)]
    b = bmesh.new()
    b.from_mesh(made.data)
    b.verts.ensure_lookup_table()
    bmesh.ops.delete(b, geom=[b.verts[i] for i in np.flatnonzero(~good)], context="VERTS")
    b.to_mesh(made.data)
    b.free()


def cut(name, look, loose, keep, step=0.95, field=None, smooth=3):
    """The surface at a distance from the skin, `loose(x, y, z)`, where `keep(points)` says there is cloth."""
    f = field or shape.sculpt_body(look, step)
    grid = np.meshgrid(*(f.low[i] + f.step * np.arange(f.count[i], dtype=np.float32) for i in range(3)), indexing="ij", sparse=True)
    f.value = (f.value - loose(*grid)).astype(np.float32)
    made = f.to_mesh(name)
    largest_piece(made, keep)
    apply(made, "SMOOTH", iterations=smooth, factor=0.5)
    even_edges(made.data)
    made.data.shade_smooth()
    return made


def hem(made, which=None, deep=1.0, thick=0.34):
    """Folds open edges inwards, so cloth has a thickness where one can see into it. The fold is painted like the cloth next to it.

    `which` says for each point whether its edges get a hem. Returns which point each new one came from. The mesh must be triangles.
    """
    mesh = made.data
    p = points_of(mesh).astype(np.float64)
    n = np.empty(len(p) * 3, np.float32)
    mesh.vertex_normals.foreach_get("vector", n)
    n = n.reshape(-1, 3).astype(np.float64)
    corners = np.empty(len(mesh.loops), np.int32)
    mesh.loops.foreach_get("vertex_index", corners)
    faces = corners.reshape(-1, 3)
    count = {}
    for f in faces.tolist():
        for a, b in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            count[(min(a, b), max(a, b))] = count.get((min(a, b), max(a, b)), 0) + 1
    open_, sides = [], []                                               # each open edge as its triangle has it, and where it is in there
    for i, f in enumerate(faces.tolist()):
        for k in range(3):
            a, b = f[k], f[(k + 1) % 3]
            if count[(min(a, b), max(a, b))] == 1 and (which is None or which[a]):
                open_.append((a, b))
                sides.append((i, k))
    if not open_:
        return np.arange(len(p))
    e, sides = np.array(open_), np.array(sides)
    edge = np.unique(e)
    third = p[faces[sides[:, 0], (sides[:, 1] + 2) % 3]] - (p[e[:, 0]] + p[e[:, 1]]) / 2
    along = p[e[:, 1]] - p[e[:, 0]]
    along /= np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-6)
    third -= along * (third * along).sum(1, keepdims=True)
    tall = np.maximum(np.linalg.norm(third, axis=1), 1e-6)[:, None]
    third /= np.maximum(np.linalg.norm(third, axis=1, keepdims=True), 1e-6)
    into = np.zeros_like(p)                                             # from the edge towards the rest of the cloth
    np.add.at(into, e[:, 0], third)
    np.add.at(into, e[:, 1], third)
    for _ in range(3):                                                  # the same way as its neighbors along the edge
        total = into.copy()
        np.add.at(total, e[:, 0], into[e[:, 1]])
        np.add.at(total, e[:, 1], into[e[:, 0]])
        into = total / np.maximum(np.linalg.norm(total, axis=1, keepdims=True), 1e-6)
    into -= n * (into * n).sum(1, keepdims=True)
    number = np.full(len(p), -1)
    number[edge] = np.arange(len(edge))
    first, second = len(p), len(p) + len(edge)
    new = np.concatenate((p, p[edge] - n[edge] * thick, p[edge] - n[edge] * thick * 1.25 + into[edge] * deep))
    i, k = number[e[:, 0]], number[e[:, 1]]
    a, b = e[:, 0], e[:, 1]
    quads = np.concatenate((np.stack((b, a, first + i, first + k), 1), np.stack((first + k, first + i, second + i, second + k), 1)))
    layers = []
    for layer in mesh.uv_layers:
        uv = np.empty(len(mesh.loops) * 2, np.float32)
        layer.uv.foreach_get("vector", uv)
        uv = uv.reshape(-1, 3, 2)
        ua, ub, uc = (uv[sides[:, 0], (sides[:, 1] + k) % 3] for k in range(3))
        # Never beyond the triangle that is folded: next to it in the picture may be another garment.
        one, two = np.minimum(thick / tall, 0.3), np.minimum((thick + deep) / tall, 0.9)
        layers.append((layer.name, np.concatenate((uv.reshape(-1, 2), np.stack((ub, ua, ua + (uc - ua) * one, ub + (uc - ub) * one), 1).reshape(-1, 2),
                                                   np.stack((ub + (uc - ub) * one, ua + (uc - ua) * one, ua + (uc - ua) * two, ub + (uc - ub) * two), 1).reshape(-1, 2)))))
    mesh.clear_geometry()
    mesh.from_pydata(new.tolist(), [], faces.tolist() + quads.tolist())
    for name, uv in layers:
        layer = mesh.uv_layers.get(name) or mesh.uv_layers.new(name=name)
        layer.uv.foreach_set("vector", uv.astype(np.float32).ravel())
    mesh.shade_smooth()
    return np.concatenate((np.arange(len(p)), edge, edge))


def drape(cloth, bodies, pinned, grow=0.06, frames=34, stiff=1.0, heavy=0.3):
    """Lets the cloth fall over the bodies. `pinned` is how firmly each point stays, from 0 to 1. `grow` is how much too large the cloth is."""
    scene = bpy.context.scene
    scene.gravity = (0, 0, -9.81)
    everything = [cloth] + bodies
    for thing in everything:
        move_to(thing.data, points_of(thing.data) * METER)
    for thing in bodies:
        hit = thing.modifiers.new("Collision", "COLLISION")
        thing.collision.thickness_outer, thing.collision.thickness_inner = 0.003, 0.02
        thing.collision.cloth_friction = 8
    group = cloth.vertex_groups.new(name="Pinned")
    for i in np.flatnonzero(pinned > 0.01):
        group.add([int(i)], float(pinned[i]), "REPLACE")
    solver = cloth.modifiers.new("Cloth", "CLOTH")
    s = solver.settings
    s.quality, s.mass, s.air_damping = 7, heavy, 2.0
    s.tension_stiffness = s.compression_stiffness = 14 * stiff
    s.shear_stiffness, s.bending_stiffness = 6 * stiff, 0.35 * stiff
    s.tension_damping = s.compression_damping = s.shear_damping = 6
    s.vertex_group_mass, s.pin_stiffness = "Pinned", 1.0
    s.shrink_min = -grow
    c = solver.collision_settings
    c.collision_quality, c.distance_min = 3, 0.004
    c.use_self_collision = False
    solver.point_cache.frame_start, solver.point_cache.frame_end = 1, frames
    for frame in range(1, frames + 1):
        scene.frame_set(frame)
    now = cloth.evaluated_get(bpy.context.evaluated_depsgraph_get())
    p = points_of(now.data).copy()
    cloth.modifiers.remove(solver)
    for thing in bodies:
        thing.modifiers.clear()
        move_to(thing.data, points_of(thing.data) / METER)
    scene.frame_set(1)
    move_to(cloth.data, p / METER)


def folds(mesh, wide=6):
    """How deep in a fold each point lies: below zero on the ridges, above in the valleys, about -1 to 1."""
    p = points_of(mesh).astype(np.float64)
    n = np.empty(len(p) * 3, np.float32)
    mesh.vertex_normals.foreach_get("vector", n)
    e = np.empty(len(mesh.edges) * 2, np.int64)
    mesh.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    count = np.maximum(np.bincount(e.ravel(), minlength=len(p)), 1)[:, None]
    q = p.copy()
    for _ in range(wide):
        total = np.zeros_like(q)
        np.add.at(total, e[:, 0], q[e[:, 1]])
        np.add.at(total, e[:, 1], q[e[:, 0]])
        q = total / count
    return np.clip(((q - p) * n.reshape(-1, 3)).sum(1) / 0.45, -1, 1)


# ---- The wardrobe. Every piece returns the draped mesh and where each of its points was before it fell, for patterns and bones.

def _neighbors(mesh):
    e = np.empty(len(mesh.edges) * 2, np.int64)
    mesh.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    count = np.maximum(np.bincount(e.ravel(), minlength=len(mesh.vertices)), 1)[:, None]

    def mean(q):
        total = np.zeros_like(q, np.float64)
        np.add.at(total, e[:, 0], q[e[:, 1]])
        np.add.at(total, e[:, 1], q[e[:, 0]])
        return total / count
    return mean


def _put_on(made, bodies, pinned, soft=1, **more):
    """`soft` irons out the smallest creases, which the cloth is too coarse for."""
    before = points_of(made.data).copy()
    uneven = np.random.default_rng(5).normal(0, 0.05, before.shape)  # Otherwise the left and right side fold alike.
    move_to(made.data, before + uneven)
    drape(made, bodies, pinned, **more)
    mean = _neighbors(made.data)
    edge = np.zeros((len(before), 1))
    edge[np.unique(open_edges(made.data))] = 1
    for _ in range(5):
        edge = np.maximum(edge, mean(edge) * 1.25).clip(0, 1)
    p = points_of(made.data).astype(np.float64)
    for i in range(14):
        p += (mean(p) - p) * np.maximum(edge, 1.0 if i < soft else 0.0) * 0.55
    move_to(made.data, p)
    even_edges(made.data, 6)
    return made, before


def trousers(look, bodies, ease=1.0, hem_at=5.5, leg=7.6, **more):
    """`leg` is how wide the legs are from the knee down, where they hang free of the calf."""
    f = shape.sculpt_body(look, 0.95)
    for s in (1, -1):
        f.join(limb((0.5, 9.8 * s, 56), (-0.4, 10.3 * s, hem_at - 4), leg - ease, leg + 0.3 - ease), 5.0)

    def keep(p):
        tube = np.hypot(p[:, 0] + 0.3, np.abs(p[:, 1]) - 10.2) < leg + 2.2
        return (p[:, 2] < 103) & (p[:, 2] > hem_at) & (tube | (p[:, 2] > 20)) & (np.abs(p[:, 1]) < 27) & ~on_arm(p)
    made = cut("Legs", look, lambda x, y, z: ease, keep, field=f)
    z = points_of(made.data)[:, 2]
    return _put_on(made, bodies, np.clip((z - 96) / 3, 0, 1), **{"grow": 0.03, "stiff": 2.5, "soft": 2, **more})


def top(look, bodies, sleeve=1.93, hem_at=88.0, ease=1.5, waist=0.9, neck=8.0, front=0.0, vee=0.0, **more):
    def loose(x, y, z):
        return ease + waist * np.clip((118 - z) / 22, 0, 1)

    def keep(p):
        t, _ = along_arm(p)
        return np.where(on_arm(p), t < sleeve, p[:, 2] > hem_at) & neckline(p, neck, front, vee)
    made = cut("Top", look, loose, keep)
    p = points_of(made.data)
    t, _ = along_arm(p)
    r = np.hypot((p[:, 0] + 2.2) / 1.05, p[:, 1])
    pinned = np.where((r < neck + 2.2) & (p[:, 2] > 138), 1.0, 0.0)
    pinned = np.maximum(pinned, np.where(on_arm(p) & (t > sleeve - 0.07), 0.9 if sleeve > 1.5 else 0.15, 0))
    made, before = _put_on(made, bodies, pinned, **{"grow": 0.09, **more})
    if sleeve > 1.5:
        _cuffs(made, sleeve, 3.15 * look.hands + 0.4)
    return made, before


def _cuffs(made, sleeve, radius):
    """Gathers long sleeves around the wrists."""
    p = points_of(made.data).astype(np.float64)
    t, _ = along_arm(p)
    mine = np.flatnonzero(on_arm(p) & (t > sleeve - 0.4))
    side = np.where(p[mine, 1] < 0, -1.0, 1.0)
    q = p[mine].copy(); q[:, 1] *= side
    down = shape.WRIST - shape.ELBOW
    far = np.minimum(t[mine], sleeve) - 1
    away = q - (shape.ELBOW + (t[mine] - 1)[:, None] * down)
    r = np.linalg.norm(away, axis=1)
    w = step(sleeve - 0.27, sleeve - 0.09, t[mine])
    q = shape.ELBOW + far[:, None] * down + away * ((r * (1 - w) + np.minimum(r, radius) * w) / np.maximum(r, 1e-6))[:, None]
    q[:, 1] *= side
    p[mine] = q
    move_to(made.data, p)


def vest(look, bodies, hem_at=90.0, vee=24.0, ease=3.1):
    def keep(p):
        t, far = along_arm(p)
        return (p[:, 2] > hem_at - np.where((p[:, 0] > 0), 3.0 * np.clip(1 - np.abs(p[:, 1]) / 9, 0, 1), 0)) & ((np.abs(p[:, 1]) < 15.2) | (p[:, 2] < 125) & ~on_arm(p)) & neckline(p, 9.2, 0, vee)
    made = cut("Vest", look, lambda x, y, z: ease + 0.3 * np.clip((112 - z) / 20, 0, 1), keep)
    p = points_of(made.data)
    return _put_on(made, bodies, np.where(p[:, 2] > 143, 1.0, 0.0), soft=6, grow=0.01, stiff=3.0, heavy=0.4)


def apron(look, bodies, hem_at=52.0):
    def keep(p):
        wide = curve(p[:, 2], (99, 17.5), (108, 10.6), (128, 8.2))
        return (p[:, 0] > np.where(p[:, 2] > 104, 1.0, -2.0)) & (np.abs(p[:, 1]) < wide) & (p[:, 2] < 128) & (p[:, 2] > hem_at) & ~on_arm(p)

    def loose(x, y, z):
        return 2.9 + 0.8 * np.clip((100 - z) / 20, 0, 1)
    f = shape.sculpt_body(look, 0.95)
    f.join(limb((2.0, 0, 86), (3.0, 0, 48), 9.5, 9.5), 14.0)  # So it spans from one leg to the other.
    made = cut("Apron", look, loose, keep, field=f)
    p = points_of(made.data)
    pinned = np.where((p[:, 2] > 126) | (np.abs(p[:, 2] - 102.5) < 2.0) & (np.abs(p[:, 1]) > 11), 1.0, 0)
    return _put_on(made, bodies, pinned, soft=3, grow=0.03, stiff=2.0, heavy=0.35)


def skirt(look, bodies, hem_at=24.0, pleats=15):
    """Gathered at the waist, wider towards the ground."""
    b = look.build
    f = Field((-32, -36, 14), (34, 36, 108), 1.0)
    wide = shape.column([(z, a * b, -c * b, d * b, 0) for z, a, c, d in (
        (12, 23, 25, 29), (30, 21, 23, 27), (55, 18.5, 20, 24.5), (75, 15.5, 17.5, 22.0), (88, 13.0, 15.6, 20.2), (97, 12.0 + 3.0 * look.belly, 12.6, 17.4), (104, 11.2 + 4.0 * look.belly, 10.4, 15.4), (110, 11.2 + 3.4 * look.belly, 10.4, 15.2))], 2.1)
    distance, low, high = wide

    def folded(x, y, z):
        around = np.arctan2(y, x)
        deep = 1.5 * np.clip((100 - z) / 45, 0, 1)
        return distance(x, y, z) + deep * np.cos(around * pleats + 1.3 * np.sin(around * 3) + z * 0.012)
    f.join((folded, low, high), 0)
    made = cut("Skirt", look, lambda x, y, z: 0, lambda p: (p[:, 2] < 105) & (p[:, 2] > hem_at), field=f, smooth=2)
    z = points_of(made.data)[:, 2]
    return _put_on(made, bodies, np.clip((z - 98) / 4, 0, 1), grow=0.02, stiff=1.5, heavy=0.35)


def headscarf(look, bodies):
    """Laid over the hair and tied under the chin. It falls over the shoulders, with a corner down the back."""
    top_of = shape.CHIN
    f = Field((-22, -24, 112), (15, 24, 178), 0.62)
    shape.body(f, look)
    f.value -= 2.6                                                                 # over the blouse
    g = Field((-22, -24, 112), (15, 24, 178), 0.62)
    shape.head(g, look)
    g.join(ball((-3.8, 0, top_of + 14.4), (9.2, 8.3, 9.0)), 2.0)                   # the hair under it
    g.join(ball((-9.0, 0, top_of + 10.5), (4.2, 5.0, 4.2)), 3.0)
    g.join(limb((-6.0, 0, top_of + 8.0), (-6.0, 0, top_of - 6.0), 5.8, 6.4), 4.0)
    g.join(limb((2.4, 0, top_of - 0.5), (1.0, 0, 144.0), 5.4, 7.0), 4.0)
    h = np.clip(0.5 + 0.5 * (f.value - g.value) / 5.0, 0, 1)                        # both in one, melted together
    f.value = (f.value + (g.value - f.value) * h - 5.0 * h * (1 - h)).astype(np.float32)

    def face(p):
        z = p[:, 2] - top_of
        return np.sqrt((p[:, 1] / 6.4) ** 2 + ((z - 8.0) / np.where(z > 8.0, 10.6, 8.6)) ** 2)

    def keep(p):
        y = np.abs(p[:, 1])
        low = np.where(p[:, 0] > -2, 139.5 + 0.12 * y, 123.0 + 1.05 * y)
        low = low + (139.0 - low) * np.clip((p[:, 0] + 6) / 4, 0, 1) * (p[:, 0] <= -2)
        return ~((p[:, 0] > 0.5) & (face(p) < 1)) & (p[:, 2] > low) & (y < 17.5)
    made = cut("Scarf", look, lambda x, y, z: 0.7, keep, field=f)
    p = points_of(made.data)
    pinned = np.where((p[:, 0] > 0.5) & (face(p) < 1.13) | (p[:, 2] > top_of + 22.0), 1.0, 0.0)
    return _put_on(made, bodies, pinned, soft=2, grow=0.09, stiff=0.7, heavy=0.2)


def knot(look):
    """Where the scarf is tied, with its two ends."""
    f = Field((2, -7, 132), (15, 7, 153), 0.25)
    at = np.array((9.3 + 1.4 * look.belly, 0, 146.0))
    f.join(ball(at, (1.35, 1.75, 1.35)), 0)
    f.join(limb(at + (0.5, -1.0, 0.9), at + (0.7, 1.0, -0.9), 0.6, 0.6), 0.3)
    for s in (1, -1):
        turn = np.array([(1, 0.25 * s, 0.1), (-0.25 * s, 1, 0.3 * s), (0, -0.3 * s, 1)])
        turn = np.linalg.qr(turn.T)[0].T
        f.join(ball(at + (0.7, 2.0 * s, -4.4), (0.42, 1.75, 4.6), turn), 0.7)
    made = f.to_mesh("Knot")
    apply(made, "SMOOTH", iterations=3, factor=0.5)
    apply(made, "DECIMATE", ratio=0.35)
    made.data.shade_smooth()
    return made, points_of(made.data).copy()


def collar(look, high=3.4, roll=False):
    """A band around the neck: the folded collar of a shirt, open in front, or the rolled neck of a sweater. Not draped."""
    f = Field((-14, -13, 138), (12, 13, 160), 0.4)
    shape.head(f, look)
    across = 13
    around = np.linspace(0, 2 * np.pi, 73) if roll else np.linspace(0.13, 2 * np.pi - 0.13, 70)
    rows = []
    for t in around:
        front = np.cos(t)                                                          # 1 in front, -1 at the back
        side = np.array((np.cos(t), np.sin(t)))
        base = 146.9 - 1.9 * front

        def neck(z):
            """How far it is from the middle of the neck to the skin."""
            r = np.linspace(2, 11, 60)
            p = np.stack((-2.2 + r * side[0], r * side[1], np.full(60, z)), 1)
            i = np.clip(((p - f.low) / f.step).round().astype(int), 0, f.count - 1)
            inside = f.value[i[:, 0], i[:, 1], i[:, 2]] < 0
            return r[np.flatnonzero(inside)[-1]] if inside.any() else 5.0
        row = []
        for k in range(across):
            v = k / (across - 1)
            if roll:                                                                 # up along the skin, over, and down again
                h = high * np.sin(np.clip(v / 0.55, 0, 1) * np.pi / 2) if v < 0.55 else high * (1 - 0.75 * ((v - 0.55) / 0.45) ** 1.2)
                out = 0.45 + (0.0 if v < 0.45 else 1.0 * np.sin(np.clip((v - 0.45) / 0.4, 0, 1) * np.pi / 2))
                z = base - 1.9 + h * (high + 1.4) / high
                r = neck(base + h * 0.6) + out + 2.4 * np.clip(1 - v / 0.25, 0, 1) ** 1.5
            else:
                stand, point = high * (0.80 - 0.12 * front), 2.6 * np.exp(-((min(t, 2 * np.pi - t) - 0.32) / 0.34) ** 2)
                if v < 0.45:
                    z, r = base + stand * v / 0.45, neck(base + stand * 0.5) + 0.45 + 0.5 * (1 - v / 0.45)
                else:
                    w = (v - 0.45) / 0.55
                    z = base + stand - (stand + 0.7 + 0.8 * (1 - front) + point) * w ** 1.15
                    r = neck(base + stand * 0.5) + 0.55 + 0.45 * np.sin(np.clip(w * 3, 0, 1) * np.pi / 2) + (1.9 + 0.35 * point) * w ** 1.7
            row.append((-2.2 + r * side[0], r * side[1], z))
        rows.append(row)
    p = np.array(rows)
    for _ in range(5):                                                               # evens out what the grid of the neck left
        q = p.copy()
        q[1:-1] = (p[:-2] + 2 * p[1:-1] + p[2:]) / 4
        if roll:
            q[0] = q[-1] = (p[-2] + 2 * p[0] + p[1]) / 4
        p = q
    n, m = p.shape[:2]
    faces = [(i * m + k, (i + 1) * m + k, (i + 1) * m + k + 1, i * m + k + 1) for i in range(n - 1) for k in range(m - 1)]
    mesh = bpy.data.meshes.new("Collar")
    mesh.from_pydata([tuple(map(float, v)) for v in p.reshape(-1, 3)], [], faces)
    made = bpy.data.objects.new("Collar", mesh)
    bpy.context.collection.objects.link(made)
    apply(made, "SOLIDIFY", thickness=0.22, offset=0.0)
    mesh = made.data
    mesh.shade_smooth()
    return made, points_of(made.data).copy()


def strap(cloths, path, wide=1.6):
    """A band laid on top of other clothes along a rough path."""
    p = np.concatenate([points_of(c.data) for c in cloths])
    normals = []
    for c in cloths:
        n = np.empty(len(c.data.vertices) * 3, np.float32)
        c.data.vertex_normals.foreach_get("vector", n)
        normals.append(n.reshape(-1, 3))
    normals = np.concatenate(normals)
    path = np.array(path, float)
    steps = np.linspace(0, len(path) - 1, 46)
    rough = np.stack([smooth_curve(steps, np.arange(len(path)), path[:, i]) for i in range(3)], 1)
    line, up = [], []
    for at in rough:
        near = np.argsort(np.linalg.norm(p - at, axis=1))[:10]
        up.append(normals[near].mean(0))
        line.append(p[near].mean(0))
    line, up = np.array(line), np.array(up)
    for _ in range(6):
        line[1:-1] = (line[:-2] + 2 * line[1:-1] + line[2:]) / 4
        up[1:-1] = (up[:-2] + 2 * up[1:-1] + up[2:]) / 4
    up /= np.linalg.norm(up, axis=1, keepdims=True)
    along = np.gradient(line, axis=0)
    side = np.cross(up, along); side /= np.linalg.norm(side, axis=1, keepdims=True)
    verts = np.stack([line + side * wide * k + up * h for k, h in ((-0.5, 0.0), (-0.5, 0.62), (0, 0.70), (0.5, 0.62), (0.5, 0.0))], 1)
    faces = [(i * 5 + k, i * 5 + k + 1, (i + 1) * 5 + k + 1, (i + 1) * 5 + k) for i in range(len(line) - 1) for k in range(4)]
    mesh = bpy.data.meshes.new("Strap")
    mesh.from_pydata([tuple(map(float, v)) for v in verts.reshape(-1, 3)], [], faces)
    made = bpy.data.objects.new("Strap", mesh)
    bpy.context.collection.objects.link(made)
    mesh.shade_smooth()
    return made, points_of(mesh).copy()


def shoes(kind):
    """Both shoes. Kinds: sneaker, boot, loafer, sandal-like flat."""
    pieces = []
    for s in (1, -1):
        f = Field((-10, -7.5, -0.4), (21.5, 7.5, 18), 0.28)
        sole = [(-6.5, 3.1), (-3.0, 3.6), (3.0, 3.5), (9.0, 4.5), (13.0, 4.7), (16.5, 3.9)]
        thick = {"sneaker": 1.3, "boot": 1.5, "loafer": 0.6, "flat": 0.5}[kind]
        for (a, ra), (b, rb) in zip(sole, sole[1:]):
            f.join(_slab(a, b, ra + 0.25, rb + 0.25, thick), 0.4)
        f.join(limb((-3.4, 0, 3.6), (5.0, 0, 3.4), 3.5, 3.6), 1.5)
        f.join(limb((4.0, 0, 3.0), (13.2, 0.2 * s, 2.1), 3.9, 3.5, flat=1.0), 2.5)
        f.join(ball((12.6, 0, 1.9), (5.6, 4.55, 2.9 if kind != "loafer" else 2.4)), 1.8)
        high = {"sneaker": 8.5, "boot": 16.0, "loafer": 6.0, "flat": 5.4}[kind]
        f.join(limb((-1.8, 0, 3.5), (-1.7, 0, high), 4.3, 4.5 if kind != "boot" else 5.4), 1.6)
        if kind in ("sneaker", "boot"):
            f.join(limb((1.5, 0, 7.6 if kind == "sneaker" else 9.0), (8.4, 0, 5.4), 1.9, 1.6), 1.4)  # the tongue
            for i in range(5):
                at = np.array((2.6 + i * 1.35, 0, 8.2 - i * 0.62 if kind == "sneaker" else 9.6 - i * 0.85))
                f.join(limb(at + (0.35, -1.7, -0.75), at + (-0.1, 0, 0.55), 0.22, 0.22), 0.1)
                f.join(limb(at + (-0.1, 0, 0.55), at + (0.35, 1.7, -0.75), 0.22, 0.22), 0.1)
        if kind == "loafer":
            f.join(limb((6.6, -3.2, 4.2), (6.6, 3.2, 4.2), 0.55, 0.55), 0.6)
        x, y, z = np.meshgrid(*(f.low[i] + f.step * np.arange(f.count[i], dtype=np.float32) for i in range(3)), indexing="ij", sparse=True)
        f.value = np.maximum(f.value, 0.02 - z)
        f.value = np.maximum(f.value, z - high)
        inside = np.maximum(np.hypot((x + 1.7) / 3.5, y / 3.4) - 1, (high - 5 - z) / 4) * 3
        f.value = np.maximum(f.value, -inside).astype(np.float32)  # hollow, where the leg goes in
        made = f.to_mesh("Shoe")
        apply(made, "DECIMATE", ratio=0.16)
        p = points_of(made.data)
        turn = np.radians(4.5) * s
        c, n = np.cos(turn), np.sin(turn)
        local = p.copy()
        p = np.stack((p[:, 0] * c - p[:, 1] * n, p[:, 0] * n + p[:, 1] * c + 9.8 * s, p[:, 2]), 1)
        move_to(made.data, p)
        made.data.shade_smooth()
        pieces.append((made, p.copy(), local))
    return pieces


def _slab(a, b, ra, rb, thick):
    """A piece of a sole: a flat, rounded board."""
    def distance(x, y, z):
        t = np.clip((x - a) / (b - a), 0, 1)
        flat = np.hypot(x - (a + (b - a) * t), y) - (ra + (rb - ra) * t)
        tall = np.abs(z - thick / 2) - thick / 2
        return np.where((flat > 0) & (tall > 0), np.hypot(np.maximum(flat, 0), np.maximum(tall, 0)), np.maximum(flat, tall))
    r = max(ra, rb)
    return distance, np.array((a - r, -r, 0)), np.array((b + r, r, thick))


def flat_cap(look):
    """Wool, pulled down over the forehead, with a short stiff peak."""
    top_of = shape.CHIN
    f = shape.sculpt_head(look, 0.3)
    f.value = f.value - 0.55
    x, y, z = np.meshgrid(*(f.low[i] + f.step * np.arange(f.count[i], dtype=np.float32) for i in range(3)), indexing="ij", sparse=True)
    up = (z - top_of) - 14.9 + 0.13 * (x - 6)
    f.value = np.maximum(f.value, -up).astype(np.float32)
    turn = np.array([(0.985, 0, -0.17), (0, 1, 0), (0.17, 0, 0.985)])
    f.join(ball((-0.6, 0, top_of + 18.9), (12.2, 10.0, 4.0), turn), 2.2)
    f.join(ball((9.6, 0, top_of + 15.6), (5.0, 6.6, 0.55), np.array([(0.93, 0, -0.36), (0, 1, 0), (0.36, 0, 0.93)])), 0.7)
    around = np.arctan2(y, x)
    f.value = (f.value - 0.10 * np.sin(around * 9 + z) * np.clip(up / 3, 0, 1)).astype(np.float32)
    made = f.to_mesh("Cap")
    apply(made, "SMOOTH", iterations=5, factor=0.5)
    apply(made, "DECIMATE", ratio=0.14)
    made.data.shade_smooth()
    return made, points_of(made.data).copy()


def fez(look):
    """A felt cylinder, a little narrower at the top, with a black tassel over one side."""
    top_of = shape.CHIN
    f = Field((-14, -13, top_of + 14), (13, 13, top_of + 33), 0.3)
    f.join(limb((-1.8, 0, top_of + 17.6), (-2.6, 0, top_of + 27.0), 8.6, 7.4), 0.0)
    x, y, z = np.meshgrid(*(f.low[i] + f.step * np.arange(f.count[i], dtype=np.float32) for i in range(3)), indexing="ij", sparse=True)
    flat = (z - (top_of + 27.6) + 0.08 * (x + 2))
    below = (top_of + 16.4) - z - 0.10 * (x + 2)
    f.value = np.maximum(f.value, np.maximum(flat, below)).astype(np.float32)
    for a, b in zip(((-2.6, 0, top_of + 27.8), (-2.6, 4.0, top_of + 28.3), (-2.6, 7.9, top_of + 27.2), (-2.8, 9.0, top_of + 23.5)),
                    ((-2.6, 4.0, top_of + 28.3), (-2.6, 7.9, top_of + 27.2), (-2.8, 9.0, top_of + 23.5), (-3.0, 9.3, top_of + 20.5))):
        f.join(limb(a, b, 0.35, 0.35), 0.2)
    f.join(limb((-3.0, 9.3, top_of + 20.8), (-3.1, 9.5, top_of + 17.8), 0.6, 1.3), 0.3)
    made = f.to_mesh("Fez")
    apply(made, "SMOOTH", iterations=2, factor=0.5)
    apply(made, "DECIMATE", ratio=0.16)
    made.data.shade_smooth()
    return made, points_of(made.data).copy()


def straw_hat(look):
    f = Field((-24, -24, shape.CHIN + 11), (24, 24, shape.CHIN + 29), 0.36)
    c = shape.CHIN + 17.2

    def distance(x, y, z):
        x = x + 0.6
        z = z - c + 0.05 * x
        r, around = np.hypot(x, y * 1.05), np.arctan2(y, x)
        rings = 0.07 * np.sin(r * 5.2)
        bend = 0.0045 * np.maximum(r - 11, 0) ** 2 * np.cos(2 * around) + 0.25 * np.sin(around * 3 + 1) * np.clip((r - 12) / 8, 0, 1)
        brim = np.maximum(np.abs(z - bend) - 0.28 - rings * 0.6, np.maximum(r - 20.5, 9.9 - r))
        side = np.maximum(np.abs(r - 10.4 + 0.10 * z) - 0.35 - 0.07 * np.sin(z * 5.2), np.maximum(-z - 0.2, z - 7.2))
        dent = 7.4 - 1.1 * np.clip(1 - (y / 3.5) ** 2, 0, 1)
        lid = np.maximum(np.abs(z - dent) - 0.35 - rings, r - 9.9)
        return np.minimum(np.minimum(brim, side), lid) * 0.8
    f.join((distance, (-24, -24, c - 6), (24, 24, c + 10)), 0)
    made = f.to_mesh("Hat")
    apply(made, "SMOOTH", iterations=2, factor=0.5)
    apply(made, "DECIMATE", ratio=0.12)
    made.data.shade_smooth()
    return made, points_of(made.data).copy()


def glasses(look):
    """Round wire frames on the bridge of the nose, with arms to the ears."""
    f = Field((-3.5, -9, shape.CHIN + 7), (11.5, 9, shape.CHIN + 15), 0.13)
    z0 = shape.CHIN + 10.9
    for s in (1, -1):
        middle = np.array((8.9, 3.25 * s, z0))
        ring = [middle + np.array((-0.10 * np.cos(t), 2.45 * np.cos(t) * s, 2.3 * np.sin(t))) for t in np.linspace(0, 2 * np.pi, 33)]
        for a, b in zip(ring, ring[1:]):
            f.join(limb(a, b, 0.12, 0.12), 0.05)
        points = [middle + (-0.2, 2.45 * s, 0.5), (7.0, 6.9 * s * look.face_width, z0 + 0.6), (1.0, 7.75 * s * look.face_width, z0 + 0.6), (-1.6, 7.6 * s * look.face_width, z0 + 0.2)]
        for a, b in zip(points, points[1:]):
            f.join(limb(a, b, 0.11, 0.11), 0.1)
    bridge = [np.array((8.9, 0.85, z0 + 0.5)), np.array((9.35, 0.35, z0 + 0.85)), np.array((9.35, -0.35, z0 + 0.85)), np.array((8.9, -0.85, z0 + 0.5))]
    for a, b in zip(bridge, bridge[1:]):
        f.join(limb(a, b, 0.12, 0.12), 0.1)
    made = f.to_mesh("Glasses")
    apply(made, "DECIMATE", ratio=0.25)
    made.data.shade_smooth()
    return made, points_of(made.data).copy()


def buttons(cloth, heights, radius=0.55, color_y=0.0):
    """Small round buttons down the front, laid on the draped cloth."""
    p = points_of(cloth.data)
    n = np.empty(len(p) * 3, np.float32)
    cloth.data.vertex_normals.foreach_get("vector", n)
    n = n.reshape(-1, 3)
    verts, faces = [], []
    for z in heights:
        near = np.argsort(np.abs(p[:, 1] - color_y) + np.abs(p[:, 2] - z) - 0.3 * np.minimum(p[:, 0], 12))[:4]
        at, up = p[near].mean(0), n[near].mean(0)
        up /= np.linalg.norm(up)
        side = np.cross(up, (0, 0, 1)); side /= np.linalg.norm(side)
        other = np.cross(up, side)
        first = len(verts)
        for r, h in ((1.0, 0.0), (1.0, 0.16), (0.72, 0.24), (0.6, 0.18)):
            for k in range(14):
                t = k * 2 * np.pi / 14
                verts.append(at + (side * np.cos(t) + other * np.sin(t)) * r * radius + up * (h + 0.02))
        for ring in range(3):
            for k in range(14):
                a, b = first + ring * 14 + k, first + ring * 14 + (k + 1) % 14
                faces.append((a, b, b + 14, a + 14))
        faces.append(tuple(first + 42 + k for k in range(14)))
    mesh = bpy.data.meshes.new("Buttons")
    mesh.from_pydata([tuple(map(float, v)) for v in verts], [], faces)
    mesh.validate()
    made = bpy.data.objects.new("Buttons", mesh)
    bpy.context.collection.objects.link(made)
    mesh.shade_smooth()
    return made, points_of(mesh).copy()


def keep_pieces(path, pieces):
    """Draping takes a while, so the result is saved for the steps that follow."""
    data = {"kinds": np.array([p.kind for p in pieces])}
    for i, piece in enumerate(pieces):
        mesh = piece.thing.data
        loops = np.empty(len(mesh.loops), np.int32)
        mesh.loops.foreach_get("vertex_index", loops)
        sizes = np.empty(len(mesh.polygons), np.int32)
        mesh.polygons.foreach_get("loop_total", sizes)
        data.update({f"p{i}": points_of(mesh), f"loops{i}": loops, f"sizes{i}": sizes, f"before{i}": piece.before.astype(np.float32)})
    np.savez_compressed(path, **data)


def saved_pieces(path):
    """(kind, object, before) for each piece."""
    data, out = np.load(path), []
    for i, kind in enumerate(data["kinds"]):
        loops, sizes = data[f"loops{i}"], data[f"sizes{i}"]
        ends = np.cumsum(sizes)
        mesh = bpy.data.meshes.new(str(kind))
        mesh.from_pydata(data[f"p{i}"].tolist(), [], [loops[e - n:e].tolist() for e, n in zip(ends, sizes)])
        made = bpy.data.objects.new(str(kind), mesh)
        bpy.context.collection.objects.link(made)
        mesh.shade_smooth()
        out.append((str(kind), made, data[f"before{i}"]))
    return out
