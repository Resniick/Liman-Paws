"""Builds the trinket: a nazar, the blue glass eye that hangs by doors all over Turkey. Same on both sides.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_trinket.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
import liman_material
from liman_material import OUT, new_material, node, number, output, shader
from liman_mesh import Model, place, rgb

FOLDER = "/Game/NPC"
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3


def glass():
    """Polished glass with a light inside that swells and fades every three seconds, so it shows from across the street."""
    path = f"{FOLDER}/M_Nazar"
    m = new_material(path)
    paint, time, edge = (node(m, kind, -700, i * 150) for i, kind in enumerate((unreal.MaterialExpressionVertexColor, unreal.MaterialExpressionTime, unreal.MaterialExpressionFresnel)))
    output(paint, "", OUT.MP_BASE_COLOR)
    output(number(m, 0.06), "", OUT.MP_ROUGHNESS)
    output(shader(m, -350, 200, """
        float swell = 0.65 + 0.35 * sin(Seconds * 2.1);
        return Paint * swell * 1.6 + float3(0.25, 0.65, 1.0) * Edge * swell * 2.2;""", F3, {"Paint": (paint, ""), "Seconds": time, "Edge": edge}), "", OUT.MP_EMISSIVE_COLOR)
    liman_material.finish(m, path)
    return m


shine = glass()
nazar = Model("SM_Nazar")
for radius, half, color in ((7.0, 1.2, "#1b46a8"), (4.7, 1.5, "#f4f3ee"), (3.3, 1.7, "#63b7e0"), (1.6, 1.9, "#101014")):
    nazar.cylinder(rgb(color), radius, half * 2, place(at=(half, 0, 0), pitch=90), detail=28)
nazar.cylinder(rgb("#c79a3b"), 1.5, 1.2, place(at=(0.6, 0, 7.8), pitch=90), detail=14)
made = nazar.save(FOLDER)
made.set_material(0, shine)
liman_assets.save(made, f"{FOLDER}/SM_Nazar")
liman_assets.blueprint(f"{FOLDER}/BP_Trinket", unreal.TrinketPickup, {
    unreal.StaticMeshComponent: {"static_mesh": unreal.load_asset(f"{FOLDER}/SM_Nazar")}})
unreal.log("make_trinket done")
