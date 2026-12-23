"""Builds the material of pieces painted with vertex colors. Run this before make_trinket.py.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_materials.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from liman_material import OUT, finish, link, new_material, node, output
from liman_mesh import PAINTED


def paint_color(m):
    """The color the mesh was painted. Where the paint's alpha is 0, it is dyed with a color chosen per object."""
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
    return color


def painted():
    m = new_material(PAINTED)
    output(paint_color(m), "", OUT.MP_BASE_COLOR)
    output(node(m, unreal.MaterialExpressionConstant, -300, 350, r=0.85), "", OUT.MP_ROUGHNESS)
    finish(m, PAINTED)


painted()
unreal.log("make_materials done")
