"""Builds the materials the painted meshes use. Run this before the scripts that make meshes.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_materials.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
from liman_mesh import PAINTED

LIB = unreal.MaterialEditingLibrary
OUT = unreal.MaterialProperty


def new_material(path):
    liman_assets.clear_for(path)
    folder, name = path.rsplit("/", 1)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())


def node(material, kind, x, y, **settings):
    made = LIB.create_material_expression(material, kind, x, y)
    for key, value in settings.items():
        made.set_editor_property(key, value)
    return made


def link(source, pin, target, target_pin):
    if not LIB.connect_material_expressions(source, pin, target, target_pin):
        raise RuntimeError(f"Could not connect {source.get_name()}.{pin} to {target.get_name()}.{target_pin}")


def output(source, pin, which):
    if not LIB.connect_material_property(source, pin, which):
        raise RuntimeError(f"Could not connect {source.get_name()}.{pin} to {which}")


def finish(material, path):
    LIB.recompile_material(material)
    liman_assets.save(material, path)


def painted():
    """The color the mesh was painted. Where the paint's alpha is 0, it is dyed with a color chosen per object."""
    m = new_material(PAINTED)
    paint = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    dye = node(m, unreal.MaterialExpressionVectorParameter, -900, 250, parameter_name="Dye",
               default_value=unreal.LinearColor(1, 1, 1, 1), use_custom_primitive_data=True, primitive_data_index=0)
    white = node(m, unreal.MaterialExpressionConstant3Vector, -900, 500, constant=unreal.LinearColor(1, 1, 1, 1))
    choice = node(m, unreal.MaterialExpressionLinearInterpolate, -550, 250)
    link(dye, "", choice, "A")
    link(white, "", choice, "B")
    link(paint, "A", choice, "Alpha")
    color = node(m, unreal.MaterialExpressionMultiply, -300, 100)
    link(paint, "", color, "A")
    link(choice, "", color, "B")
    output(color, "", OUT.MP_BASE_COLOR)
    output(node(m, unreal.MaterialExpressionConstant, -300, 350, r=0.85), "", OUT.MP_ROUGHNESS)
    finish(m, PAINTED)


painted()
unreal.log("make_materials done")
