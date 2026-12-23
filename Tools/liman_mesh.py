"""Helpers for building painted meshes from a script. Used by the other scripts in this folder.

Shapes are painted with vertex colors, so every mesh in the game can share one material and no textures are needed.
All sizes are in cm.
"""
import unreal

import liman_assets

_SHAPES = unreal.GeometryScript_Primitives
_COLORS = unreal.GeometryScript_VertexColors
_LISTS = unreal.GeometryScript_List

PAINTED = "/Game/Materials/M_Painted"
COBBLES = "/Game/Materials/M_Cobbles"
WATER = "/Game/Materials/M_Water"


def rgb(hex_code):
    """A color as written in a paint program, for example '#c8553d'."""
    parts = [int(hex_code[i:i + 2], 16) / 255.0 for i in (1, 3, 5)]
    linear = [p / 12.92 if p <= 0.04045 else ((p + 0.055) / 1.055) ** 2.4 for p in parts]
    return unreal.LinearColor(*linear, 1.0)


def dyed(shade=1.0):
    """A part whose color is chosen per object, such as a shirt. See make_materials.py."""
    return unreal.LinearColor(shade, shade, shade, 0.0)


def painted_material():
    material = unreal.load_asset(PAINTED)
    if not material:
        raise RuntimeError("Run make_materials.py first")
    return material


def place(at=(0, 0, 0), pitch=0.0, yaw=0.0, roll=0.0, scale=(1, 1, 1)):
    return unreal.Transform(unreal.Vector(*at), unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw), unreal.Vector(*scale))


class Model:
    """A mesh under construction. Each shape is painted as it is added."""

    def __init__(self, name):
        self.name = name
        self.mesh = unreal.DynamicMesh()
        self._options = unreal.GeometryScriptPrimitiveOptions()

    def ball(self, color, radius, where, detail=16):
        return self._add(color, lambda m: _SHAPES.append_sphere_lat_long(
            m, self._options, where, radius, detail, detail + 4))

    def capsule(self, color, radius, length, where, detail=14, segments=0):
        """Stands on its base. length is the straight part between the round ends."""
        return self._add(color, lambda m: _SHAPES.append_capsule(
            m, self._options, where, radius, length, detail // 2, detail, segments))

    def cone(self, color, bottom, top, height, where, detail=12):
        return self._add(color, lambda m: _SHAPES.append_cone(
            m, self._options, where, bottom, top, height, detail, 2, True))

    def cylinder(self, color, radius, height, where, detail=16):
        return self._add(color, lambda m: _SHAPES.append_cylinder(
            m, self._options, where, radius, height, detail, 0, True))

    def box(self, color, size, where):
        """Stands on its base."""
        return self._add(color, lambda m: _SHAPES.append_box(m, self._options, where, *size))

    def bowl(self, color, radius, where, detail=20):
        """The lower half of a ball, closed with a flat top. where.scale stretches it, for boat hulls."""
        def shape(m):
            _SHAPES.append_sphere_lat_long(m, self._options, unreal.Transform(), radius, detail, detail + 4)
            unreal.GeometryScript_MeshBooleans.apply_mesh_plane_cut(
                m, unreal.Transform(), unreal.GeometryScriptMeshPlaneCutOptions())
            unreal.GeometryScript_MeshTransforms.transform_mesh(m, where)
        return self._add(color, shape)

    def save(self, folder, smooth=True, solid=None):
        """
        smooth rounds the shading; turn it off for buildings and crates.
        solid is "exact" for things to walk on and bump into, "simple" for things that can be knocked over, or None.
        """
        if smooth:
            unreal.GeometryScript_Normals.set_per_vertex_normals(self.mesh)
        path = f"{folder}/{self.name}"
        liman_assets.clear_for(path)
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        made = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(self.mesh, path, options)
        asset, outcome = made
        if outcome != unreal.GeometryScriptOutcomePins.SUCCESS:
            raise RuntimeError(f"Could not make {path}")
        asset.set_material(0, painted_material())
        if solid == "exact":
            asset.get_editor_property("body_setup").set_editor_property(
                "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        elif solid == "simple":
            shapes = unreal.GeometryScriptCollisionFromMeshOptions()
            shapes.set_editor_property("method", unreal.GeometryScriptCollisionGenerationMethod.CONVEX_HULLS)
            shapes.set_editor_property("max_convex_hulls_per_mesh", 1)
            unreal.GeometryScript_Collision.set_static_mesh_collision_from_mesh(self.mesh, asset, shapes)
        liman_assets.save(asset, path)
        return asset

    def _add(self, color, shape):
        """color is one color, or a function from a point (x, y, z) to a color."""
        part = unreal.DynamicMesh()
        shape(part)
        flags = unreal.GeometryScriptColorFlags()
        if callable(color):
            _COLORS.set_mesh_constant_vertex_color(part, unreal.LinearColor(1, 1, 1, 1), flags, True)
            positions = unreal.GeometryScript_MeshQueries.get_all_vertex_positions(part, False)
            positions = next(p for p in (positions if isinstance(positions, tuple) else (positions,))
                             if isinstance(p, unreal.GeometryScriptVectorList))
            colors = [color(p.x, p.y, p.z) for p in _LISTS.convert_vector_list_to_array(positions)]
            _COLORS.set_mesh_per_vertex_colors(part, _LISTS.convert_array_to_color_list(colors))
        else:
            _COLORS.set_mesh_constant_vertex_color(part, color, flags, True)
        unreal.GeometryScript_MeshEdits.append_mesh(self.mesh, part, unreal.Transform())
        return self
