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


def rgb(hex_code):
    """A color as written in a paint program, for example '#c8553d'."""
    parts = [int(hex_code[i:i + 2], 16) / 255.0 for i in (1, 3, 5)]
    linear = [p / 12.92 if p <= 0.04045 else ((p + 0.055) / 1.055) ** 2.4 for p in parts]
    return unreal.LinearColor(*linear, 1.0)


def painted_material():
    """The shared material: whatever color the mesh was painted, with a matte finish."""
    if unreal.EditorAssetLibrary.does_asset_exist(PAINTED):
        return unreal.load_asset(PAINTED)
    folder, name = PAINTED.rsplit("/", 1)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())
    lib = unreal.MaterialEditingLibrary
    paint = lib.create_material_expression(material, unreal.MaterialExpressionVertexColor, -400, 0)
    rough = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 250)
    rough.set_editor_property("r", 0.85)
    if not (lib.connect_material_property(paint, "", unreal.MaterialProperty.MP_BASE_COLOR)
            and lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)):
        raise RuntimeError("Could not connect the painted material")
    lib.recompile_material(material)
    liman_assets.save(material, PAINTED)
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

    def save(self, folder, smooth=True):
        """smooth rounds the shading. Turn it off for buildings and crates."""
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
