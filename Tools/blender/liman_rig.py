"""Skeletons: building them, binding bodies to them, and handing both to Unreal."""
import bpy
import numpy as np
from mathutils import Vector


def skeleton(name, bones):
    data = bpy.data.armatures.new(name)
    made = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(made)
    bpy.context.view_layer.objects.active = made
    bpy.ops.object.mode_set(mode="EDIT")
    for bone, parent, start, end in bones:
        b = data.edit_bones.new(bone)
        b.head, b.tail = Vector(start), Vector(end)
        if parent:
            b.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    data.bones[bones[0][0]].use_deform = False
    return made


def _only(things, active):
    bpy.ops.object.select_all(action="DESELECT")
    for thing in things:
        thing.select_set(True)
    bpy.context.view_layer.objects.active = active


def bind(body, bones, most=4):
    """Each point follows the bones near it."""
    _only([body, bones], bones)
    bpy.ops.object.parent_set(type="ARMATURE_AUTO")
    _only([body], body)
    if loose_points(body):
        _bind_by_distance(body, bones)
    bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=most)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)


def loose_points(body):
    return sum(1 for v in body.data.vertices if sum(g.weight for g in v.groups) < 0.01)


def _bind_by_distance(body, bones):
    """For points the first method left out: the nearest bone."""
    deform = [b for b in bones.data.bones if b.use_deform]
    a, b = (np.array([getattr(x, k) for x in deform]) for k in ("head_local", "tail_local"))
    for v in body.data.vertices:
        if sum(g.weight for g in v.groups) < 0.01:
            p, d = np.array(v.co), b - a
            t = np.clip(((p - a) * d).sum(1) / (d * d).sum(1), 0, 1)
            near = deform[int(np.argmin(np.linalg.norm(a + d * t[:, None] - p, axis=1)))].name
            (body.vertex_groups.get(near) or body.vertex_groups.new(name=near)).add([v.index], 1.0, "REPLACE")


def bind_whole(thing, bones, bone):
    """The whole thing follows one bone."""
    thing.vertex_groups.new(name=bone).add(range(len(thing.data.vertices)), 1.0, "REPLACE")
    thing.parent = bones
    thing.modifiers.new("Armature", "ARMATURE").object = bones


def export(path, bones, things):
    _only(things + [bones], bones)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False,
                             bake_anim=False, mesh_smooth_type="FACE", use_tspace=False, armature_nodetype="NULL",
                             primary_bone_axis="Y", secondary_bone_axis="X", axis_forward="-Z", axis_up="Y",
                             apply_unit_scale=True, use_armature_deform_only=False)


def export_solid(path, things):
    """Things without bones."""
    _only(things, things[0])
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                             use_tspace=False, axis_forward="-Z", axis_up="Y", apply_unit_scale=True)


def write_header(path, script, bones):
    """The same bones for the C++ side, which computes poses. Unreal's Y points right, so it is turned around here."""
    order = {name: i for i, (name, *_) in enumerate(bones)}
    lines = [f"// Written by Tools/blender/{script}. Do not edit.", "// Name, parent, joint and end in cm. X is forward, Y is right."]
    for name, parent, a, b in bones:
        numbers = ", ".join(f"{v:.2f}f" for v in (a[0], -a[1] + 0.0, a[2], b[0], -b[1] + 0.0, b[2]))
        lines.append(f'LIMAN_BONE({name}, {order[parent] if parent else -1}, {numbers.replace("-0.00f", "0.00f")})')
    with open(path, "w", encoding="utf-8", newline="\n") as file:
        file.write("\n".join(lines) + "\n")
