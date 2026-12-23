"""Builds the materials the painted meshes use. Run this before the scripts that make meshes.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_materials.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
from liman_mesh import COBBLES, PAINTED, WATER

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
        names = [str(n) for n in LIB.get_material_expression_input_names(target)]
        raise RuntimeError(f"{target.get_name()} has no input '{target_pin}' for {source.get_name()}, only {names}")


def output(source, pin, which):
    if not LIB.connect_material_property(source, pin, which):
        raise RuntimeError(f"Could not connect {source.get_name()}.{pin} to {which}")


def finish(material, path):
    LIB.recompile_material(material)
    liman_assets.save(material, path)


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


def shader(m, x, y, code, result, inputs):
    """A few lines of shader code. inputs is {name: node}."""
    made = node(m, unreal.MaterialExpressionCustom, x, y, code=code, output_type=result)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    made.set_editor_property("inputs", pins)
    for name, source in inputs.items():
        link(source, "", made, name)
    return made


def painted():
    m = new_material(PAINTED)
    output(paint_color(m), "", OUT.MP_BASE_COLOR)
    output(node(m, unreal.MaterialExpressionConstant, -300, 350, r=0.85), "", OUT.MP_ROUGHNESS)
    finish(m, PAINTED)


def cobbles():
    """Paving stones about 28 cm wide, laid by the position in the world so neighbouring pieces line up."""
    m = new_material(COBBLES)
    where = node(m, unreal.MaterialExpressionWorldPosition, -900, 700)
    stones = node(m, unreal.MaterialExpressionNoise, -650, 700, scale=0.036, quality=1, levels=1, turbulence=False,
                  noise_function=unreal.NoiseFunction.NOISEFUNCTION_VORONOI_ALU, output_min=0.0, output_max=1.0)
    patches = node(m, unreal.MaterialExpressionNoise, -650, 950, scale=0.004, quality=1, levels=2, turbulence=False,
                   noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_ALU, output_min=0.0, output_max=1.0)
    link(where, "", stones, "World Position")
    link(where, "", patches, "World Position")
    # The noise is 0 in the middle of a stone and grows towards its edge.
    shade = shader(m, -350, 700, "return (1.0 - 0.5 * smoothstep(0.42, 0.75, Stone)) * lerp(0.82, 1.08, Patch);",
                   unreal.CustomMaterialOutputType.CMOT_FLOAT1, {"Stone": stones, "Patch": patches})
    color = node(m, unreal.MaterialExpressionMultiply, -100, 300)
    link(paint_color(m), "", color, "A")
    link(shade, "", color, "B")
    output(color, "", OUT.MP_BASE_COLOR)
    output(node(m, unreal.MaterialExpressionConstant, -300, 500, r=0.9), "", OUT.MP_ROUGHNESS)
    finish(m, COBBLES)


def water():
    """Turquoise by the quay, deep blue further out, with small waves that calm down in the distance."""
    m = new_material(WATER)
    where = node(m, unreal.MaterialExpressionWorldPosition, -900, 0)
    time = node(m, unreal.MaterialExpressionTime, -900, 200)
    depth = node(m, unreal.MaterialExpressionPixelDepth, -900, 350)
    waves = shader(m, -500, 100, """
        const float2 way[4] = { float2(0.8, 0.6), float2(-0.5, 0.87), float2(0.95, -0.3), float2(-0.2, -0.98) };
        const float size[4] = { 0.021, 0.034, 0.057, 0.09 };
        const float speed[4] = { 1.1, 1.5, 2.1, 2.7 };
        float2 tilt = 0;
        for (int i = 0; i < 4; i++)
        {
            tilt += way[i] * cos(dot(Where.xy, way[i]) * size[i] + Seconds * speed[i]) * 0.045;
        }
        tilt *= saturate(1.0 - Distance / 14000.0) * 0.9 + 0.1;
        return normalize(float3(tilt, 1));""", unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                   {"Where": where, "Seconds": time, "Distance": depth})
    color = shader(m, -500, -150, """
        float out_at_sea = pow(saturate((-1500.0 - Where.x) / 7000.0), 0.6);
        return lerp(float3(0.03, 0.42, 0.38), float3(0.006, 0.085, 0.17), out_at_sea);""",
                   unreal.CustomMaterialOutputType.CMOT_FLOAT3, {"Where": where})
    output(color, "", OUT.MP_BASE_COLOR)
    output(waves, "", OUT.MP_NORMAL)
    output(node(m, unreal.MaterialExpressionConstant, -300, 350, r=0.12), "", OUT.MP_ROUGHNESS)
    finish(m, WATER)


painted()
cobbles()
water()
unreal.log("make_materials done")
