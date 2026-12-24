"""Brings in what Tools/blender made for the town: surfaces, leaves and every piece, and makes the materials they wear.

Run with: Tools/run-editor-script.ps1 -Script Tools/import_town.py
Words in the environment variable LIMAN_ONLY limit it: "materials", "textures", "pieces", or names of pieces such as "Boat Stall".
"""
import glob
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path += [HERE, os.path.join(HERE, "blender")]
import liman_assets
import liman_import
import liman_material
from liman_material import OUT, link, new_material, node, number, output, picture, shader
from town_surfaces import CUT_OUT, PICTURES, PLAIN

FROM = os.path.normpath(os.path.join(HERE, "..", "Saved", "Blender", "Town"))
MATERIALS, TOWN = "/Game/Materials", "/Game/Town"
F1, F2, F3, F4 = (getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{i}") for i in (1, 2, 3, 4))
WORLD = dict(sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
CLEAR = ("ClearGlass", "Water", "Fall")                             # Light goes through these, which Nanite cannot draw.
SEEN_THROUGH = ("TeaGlass", "TeaGlassPieces", "Fountain")           # The pieces that have such parts.

# How each surface is worn: how much of its own color gives way to the tint, its brightness then, bumps, and whether it gets wet by the sea.
WORN = {"Trim": dict(Gray=0.85, Gain=1.75, Wet=1), "Rubble": dict(Gain=1.25, Wet=1), "Setts": dict(Gain=1.2), "Clay": dict(Gray=0.2, Gain=1.12), "Iron": dict(Gray=0.5, Gain=9.0), "Bark": dict(Gain=1.1),
        "Rock": dict(Gain=1.2, Wet=1), "Sand": dict(Gray=0.9, Gain=2.0), "Scrub": dict(Gain=1.0, Bump=1.3), "Cloth": dict(Gain=1.15, Bump=0.7), "Wool": dict(Gain=1.1, Bump=1.0),
        "Rugs": dict(Gain=1.15), "Tiles": dict(Gain=1.1), "Wood": dict(Gray=0.62, Gain=3.6, Wet=1)}


def finish(m, path):
    """Without this mark Unreal quietly draws a much simpler stand-in for the piece."""
    if m.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_TRANSLUCENT and not path.endswith("M_Sea"):
        m.set_editor_property("used_with_nanite", True)
    liman_material.finish(m, path)


def value(m, name, default, x=-1700, y=0, **more):
    kind = unreal.MaterialExpressionVectorParameter if isinstance(default, unreal.LinearColor) else unreal.MaterialExpressionScalarParameter
    return node(m, kind, x, y, parameter_name=name, default_value=default, **more)


def tint(m):
    """The color painted on the piece, times the color chosen where it stands if it is meant to be dyed."""
    paint = node(m, unreal.MaterialExpressionVertexColor, -1700, -500)
    dye = value(m, "Dye", unreal.LinearColor(1, 1, 1, 1), y=-300, use_custom_primitive_data=True, primitive_data_index=0)
    return shader(m, -1400, -400, "return 2 * Paint * Paint * lerp(Dye.rgb, 1, step(0.5, Keep));", F3, {"Paint": (paint, ""), "Keep": (paint, "A"), "Dye": dye})


def meters(m, wide, high, shift=None):
    """Texture coordinates for a picture of this size in cm. The pieces have theirs in meters."""
    at = node(m, unreal.MaterialExpressionTextureCoordinate, -1700, 100)
    size = value(m, "Size", unreal.LinearColor(wide, high, 0, 0), y=250)
    inputs = {"At": at, "Size": size}
    if shift:
        inputs["Shift"] = shift
    return shader(m, -1400, 100, f"return (At{' + Shift' if shift else ''}) * 100 / Size.xy;", F2, inputs)


def own_shift(m):
    """Two houses of the same kind do not get the same cracks."""
    where = node(m, unreal.MaterialExpressionActorPositionWS, -1700, 450)
    return shader(m, -1400, 450, "return frac(floor(Where.xy / 10) * float2(0.0731, 0.0517)) * 9;", F2, {"Where": where})


def sample(m, name, texture, at, y, raw=False, x=-1050):
    made = picture(m, name, texture, x, y, raw=raw, **WORLD)
    link(at, "", made, "Coordinates")
    return made


BUMPS = """
    float2 p = (Shape.xy * 2 - 1) * Strength;
    return normalize(float3(p, sqrt(saturate(1 - dot(p, p))) + 0.001));"""

# The sea stands at -90 cm. Things are dark and wet just above it, and green where it always reaches.
WET = """
    float line_ = Where.z + (Noise - 0.5) * 26;
    float wet = saturate((-34 - line_) / 22) * Wet, green = saturate((-52 - line_) / 20) * Wet;"""


def surface(pictures):
    """Stone, cloth, bark and so on: a picture, tinted."""
    m = new_material(f"{MATERIALS}/M_Town")
    at, color = meters(m, 100, 100), tint(m)
    look, shape = sample(m, "Look", pictures["T_Stone"], at, 0), sample(m, "Shape", pictures["T_StoneShape"], at, 300, raw=True)
    where = node(m, unreal.MaterialExpressionWorldPosition, -1050, 600)
    dry = dict(Where=where, Noise=(look, "G"), Wet=value(m, "Wet", 0.0, -1050, 750))
    output(shader(m, -500, 0, WET + """
        float3 c = lerp(Look, dot(Look, float3(0.3, 0.6, 0.1)), Gray) * Gain * Tint;
        c *= lerp(1, 0.52, wet);
        return saturate(lerp(c, float3(0.035, 0.050, 0.014) * (0.5 + Noise * 2), green * 0.75));""", F3,
                  {"Look": (look, "RGB"), "Tint": color, "Gray": value(m, "Gray", 0.0, -1050, 900), "Gain": value(m, "Gain", 1.0, -1050, 1000), **dry}), "", OUT.MP_BASE_COLOR)
    output(shader(m, -500, 250, WET + "return lerp(Rough, 0.28, wet);", F1, {"Rough": (look, "A"), **dry}), "", OUT.MP_ROUGHNESS)
    output(shader(m, -500, 450, BUMPS, F3, {"Shape": (shape, "RGB"), "Strength": value(m, "Bump", 1.0, -1050, 1100)}), "", OUT.MP_NORMAL)
    output(shape, "A", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.4), "", OUT.MP_SPECULAR)
    finish(m, f"{MATERIALS}/M_Town")
    return m


def paint(pictures):
    """Oil paint on boards. It wears off, first where the picture of the wood says."""
    m = new_material(f"{MATERIALS}/M_TownPaint")
    at, color = meters(m, 60, 240), tint(m)
    look, shape = sample(m, "Look", pictures["T_Wood"], at, 0), sample(m, "Shape", pictures["T_WoodShape"], at, 300, raw=True)
    worn = shader(m, -700, 600, "return smoothstep(Left, Left + 0.025, Wear);", F1, {"Wear": (shape, "B"), "Left": value(m, "Left", 0.665, -1050, 600)})
    output(shader(m, -400, 0, """
        float light = dot(Look, float3(0.3, 0.6, 0.1));
        float3 coat = Tint * (0.86 + 0.9 * light) * lerp(1, 1.12, saturate(Wear * 1.5 - 0.5));
        coat *= 1 - 0.35 * smoothstep(Left - 0.03, Left, Wear) * (1 - Worn);          // dirt gathers at the edge
        return saturate(lerp(coat, Look * 1.15, Worn));""", F3,
                  {"Look": (look, "RGB"), "Tint": color, "Worn": worn, "Wear": (shape, "B"), "Left": value(m, "Left", 0.665, -1050, 600)}), "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 250, "return lerp(0.42 + 0.25 * Rough, Rough, Worn);", F1, {"Rough": (look, "A"), "Worn": worn}), "", OUT.MP_ROUGHNESS)
    output(shader(m, -400, 450, BUMPS.replace("Strength;", "lerp(0.65, 1.2, Worn);", 1), F3, {"Shape": (shape, "RGB"), "Worn": worn}), "", OUT.MP_NORMAL)
    output(shape, "A", OUT.MP_AMBIENT_OCCLUSION)
    finish(m, f"{MATERIALS}/M_TownPaint")
    return m


def plaster(pictures):
    """Lime plaster in the color of the house. It has fallen off in places, most near the ground, and field stones show."""
    m = new_material(f"{MATERIALS}/M_TownPlaster")
    shift, color = own_shift(m), tint(m)
    at = meters(m, 400, 400, shift)
    stones = shader(m, -1400, 700, "return At * 4 / 3;", F2, {"At": at})
    look, shape = sample(m, "Look", pictures["T_Plaster"], at, 0), sample(m, "Shape", pictures["T_PlasterShape"], at, 250, raw=True)
    under, under_shape = sample(m, "Under", pictures["T_Rubble"], stones, 500), sample(m, "UnderShape", pictures["T_RubbleShape"], stones, 750, raw=True)
    where, stand = node(m, unreal.MaterialExpressionWorldPosition, -1050, 1000), node(m, unreal.MaterialExpressionActorPositionWS, -1050, 1150)
    left = shader(m, -750, 1000, """
        float up = (Where.z - Stand.z) / 100;
        float age = frac(dot(floor(Stand.xy / 10), float2(0.137, 0.071)));
        return Left + 0.10 * (age - 0.5) - 0.13 * saturate(1 - up / 1.7);""", F1, {"Where": where, "Stand": stand, "Left": value(m, "Left", 0.72, -1050, 1300)})
    gone = shader(m, -750, 800, "return smoothstep(Left, Left + 0.012, Falls);", F1, {"Falls": (shape, "B"), "Left": left})
    places = {"Falls": (shape, "B"), "Left": left, "Gone": gone}
    output(shader(m, -400, 0, """
        float up = (Where.z - Stand.z) / 100;
        float3 coat = Look * Tint * 1.12;
        float damp = saturate(1 - (up - Falls * 0.9 + 0.2) / 0.8);
        coat *= lerp(1, float3(0.60, 0.53, 0.44), 0.75 * damp * damp);                              // splashes of a hundred winters
        coat = lerp(coat, float3(0.62, 0.58, 0.50), 0.8 * smoothstep(Left - 0.018, Left - 0.004, Falls));  // the bare edge of the plaster
        float3 wall = Under * 1.15 * lerp(0.38, 1, smoothstep(Left + 0.010, Left + 0.045, Falls));  // stones lie deeper, in its shadow
        return saturate(lerp(coat, wall, Gone));""", F3, {"Look": (look, "RGB"), "Under": (under, "RGB"), "Tint": color, "Where": where, "Stand": stand, **places}), "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 250, BUMPS.replace("(Shape.xy * 2 - 1) * Strength", "lerp(Shape.xy, Below.xy, Gone) * 2 - 1"), F3,
                  {"Shape": (shape, "RGB"), "Below": (under_shape, "RGB"), "Gone": gone}), "", OUT.MP_NORMAL)
    output(shader(m, -400, 450, "return lerp(Coat, Wall, Gone);", F1, {"Coat": (look, "A"), "Wall": (under, "A"), "Gone": gone}), "", OUT.MP_ROUGHNESS)
    output(shader(m, -400, 600, "return lerp(Coat, Wall, Gone);", F1, {"Coat": (shape, "A"), "Wall": (under_shape, "A"), "Gone": gone}), "", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.3), "", OUT.MP_SPECULAR)
    finish(m, f"{MATERIALS}/M_TownPlaster")
    return m


def ground(pictures):
    """Paving laid by the place in the world, so neighboring pieces fit. The sides of the ground are walls of field stones."""
    m = new_material(f"{MATERIALS}/M_TownGround")
    where, color = node(m, unreal.MaterialExpressionWorldPosition, -1700, 300), tint(m)
    up = node(m, unreal.MaterialExpressionVertexNormalWS, -1700, 600)
    size = value(m, "Size", unreal.LinearColor(320, 320, 0, 0), y=750)
    top = shader(m, -1400, 100, "return Where.xy / Size.xy;", F2, {"Where": where, "Size": size})
    side = shader(m, -1400, 300, "return (abs(Up.x) > abs(Up.y) ? Where.yz * float2(1, -1) : Where.xz * float2(1, -1)) / 300;", F2, {"Where": where, "Up": up})
    far = shader(m, -1400, 500, "return Where.yx / 1730;", F2, {"Where": where})
    look, shape = sample(m, "Look", pictures["T_Slabs"], top, 0), sample(m, "Shape", pictures["T_SlabsShape"], top, 250, raw=True)
    wall, wall_shape = sample(m, "Wall", pictures["T_Rubble"], side, 500), sample(m, "WallShape", pictures["T_RubbleShape"], side, 750, raw=True)
    big = sample(m, "Big", pictures["T_PlasterShape"], far, 1000, raw=True)
    flat = shader(m, -750, 600, "return saturate(Up.z * 4 - 2);", F1, {"Up": up})
    output(shader(m, -400, 0, """
        float3 paving = lerp(Look, dot(Look, 0.333) * float3(1.04, 1, 0.93), 0.35) * Tint * lerp(0.74, 1.16, saturate(Big * 1.6 - 0.25));
        paving = lerp(paving, float3(0.42, 0.33, 0.21) * (0.6 + 0.6 * Look.g), 0.35 * smoothstep(0.56, 0.80, Big) * (1 - Open * 0.6));  // blown sand
        return saturate(lerp(Wall * 1.2, paving, Flat));""", F3,
                  {"Look": (look, "RGB"), "Wall": (wall, "RGB"), "Tint": color, "Big": (big, "B"), "Open": (shape, "A"), "Flat": flat}), "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 250, "return lerp(Wall, saturate(Look + 0.10 * (Big - 0.5)), Flat);", F1, {"Look": (look, "A"), "Wall": (wall, "A"), "Big": (big, "B"), "Flat": flat}), "", OUT.MP_ROUGHNESS)
    m.set_editor_property("tangent_space_normal", False)
    output(shader(m, -400, 450, """
        float2 p = Shape.xy * 2 - 1, q = WallShape.xy * 2 - 1;
        float3 top = float3(p.x, p.y, sqrt(saturate(1 - dot(p, p))));
        float3 along = abs(Up.x) > abs(Up.y) ? float3(0, 1, 0) : float3(1, 0, 0);
        float3 front = along * q.x + float3(0, 0, -1) * q.y + Up * sqrt(saturate(1 - dot(q, q)));
        return normalize(lerp(front, top, Flat));""", F3, {"Shape": (shape, "RGB"), "WallShape": (wall_shape, "RGB"), "Up": up, "Flat": flat}), "", OUT.MP_NORMAL)
    output(shader(m, -400, 650, "return lerp(Wall, Look, Flat);", F1, {"Look": (shape, "A"), "Wall": (wall_shape, "A"), "Flat": flat}), "", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.4), "", OUT.MP_SPECULAR)
    finish(m, f"{MATERIALS}/M_TownGround")
    return m


def plain():
    m = new_material(f"{MATERIALS}/M_TownPlain")
    color = tint(m)
    output(color, "", OUT.MP_BASE_COLOR)
    output(value(m, "Rough", 0.5, -600, 200), "", OUT.MP_ROUGHNESS)
    output(value(m, "Metal", 0.0, -600, 350), "", OUT.MP_METALLIC)
    output(shader(m, -300, 500, "return Color * Glow;", F3, {"Color": color, "Glow": value(m, "Glow", 0.0, -600, 500)}), "", OUT.MP_EMISSIVE_COLOR)
    finish(m, f"{MATERIALS}/M_TownPlain")
    return m


def glass():
    """Windows. Curtains hang a little behind the glass, in four ways, and the room behind them is dark."""
    m = new_material(f"{MATERIALS}/M_TownGlass")
    at = node(m, unreal.MaterialExpressionTextureCoordinate, -1300, 0)
    seen = node(m, unreal.MaterialExpressionCameraVectorWS, -1300, 200)
    turned = node(m, unreal.MaterialExpressionTransform, -1050, 200, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    link(seen, "", turned, "")
    output(shader(m, -600, 0, """
        float kind = floor(At.x * 4);
        float2 p = float2(frac(At.x * 4), 1 - At.y);                                 // from the lower left of the window
        float2 lean = Eye.xy / max(Eye.z, 0.25);
        float2 q = p - float2(lean.x, -lean.y) * 0.045;                              // on the curtain, 6 cm behind the glass
        float2 r = p - float2(lean.x, -lean.y) * 0.8;                                // in the room
        float side = kind == 0 ? min(q.x, 1 - q.x) - 0.20 - 0.07 * sin(q.y * 3.1)    // drawn apart
                   : kind == 1 ? q.y - 0.56                                          // across the lower half
                   : kind == 2 ? q.x - 0.46 - 0.10 * sin(q.y * 2.6 + 0.4)            // only one
                   : -1;                                                             // closed
        float folds = 0.62 + 0.24 * sin(q.x * 58 + sin(q.y * 4) * 1.4) + 0.14 * sin(q.x * 131 + 1.7);
        float3 cloth = (kind == 2 ? float3(0.42, 0.20, 0.13) : float3(0.66, 0.62, 0.53)) * folds;
        if (kind == 1 || kind == 3) cloth *= 0.82 + 0.18 * step(0.35, frac(q.x * 24) * frac(q.y * 33));   // lace
        float3 room = float3(0.030, 0.024, 0.018) * (1 + 2.5 * saturate(1 - length(r - float2(0.6, 0.75)) * 1.6));
        float shadow = saturate(q.y * 6) * saturate((1 - q.y) * 9) * saturate(q.x * 9) * saturate((1 - q.x) * 9);
        return lerp(room, cloth * (0.35 + 0.65 * shadow), smoothstep(0.012, -0.004, side)) * 0.85;""", F3, {"At": at, "Eye": turned}), "", OUT.MP_BASE_COLOR)
    output(number(m, 0.06), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.75), "", OUT.MP_SPECULAR)
    finish(m, f"{MATERIALS}/M_TownGlass")
    return m


def sway(m, amount):
    """Wind from the sea, in cm."""
    where, time = node(m, unreal.MaterialExpressionWorldPosition, -1050, 1300), node(m, unreal.MaterialExpressionTime, -1050, 1450)
    return shader(m, -700, 1300, """
        float gust = 0.55 + 0.45 * sin(Seconds * 0.6 + Where.x * 0.0021 + Where.y * 0.0013);
        float3 p = Where * 0.031;
        float3 move = float3(sin(Seconds * 2.3 + p.y + p.z), sin(Seconds * 1.9 + p.x * 1.3 + p.z), 0.6 * sin(Seconds * 2.9 + p.x + p.y));
        return (move + float3(0.5, 0.3, 0)) * gust * Amount;""", F3, {"Where": where, "Seconds": time, "Amount": value(m, "Wind", amount, -1050, 1600)})


def leaves(pictures):
    m = new_material(f"{MATERIALS}/M_TownLeaf")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("opacity_mask_clip_value", 0.38)
    at, color = node(m, unreal.MaterialExpressionTextureCoordinate, -1400, 100), tint(m)
    look, shape = sample(m, "Look", pictures["T_Leaves"], at, 0), sample(m, "Shape", pictures["T_LeavesShape"], at, 300, raw=True)
    green = shader(m, -600, 0, "return saturate(lerp(Look, dot(Look, 0.333), 0.12) * Tint * 0.95);", F3, {"Look": (look, "RGB"), "Tint": color})
    output(green, "", OUT.MP_BASE_COLOR)
    output(look, "A", OUT.MP_OPACITY_MASK)
    output(shader(m, -600, 200, "return saturate(Color * float3(0.80, 0.85, 0.36) * Thin);", F3, {"Color": green, "Thin": (shape, "B")}), "", OUT.MP_SUBSURFACE_COLOR)
    output(shader(m, -600, 400, BUMPS.replace("Strength", "0.8", 1), F3, {"Shape": (shape, "RGB")}), "", OUT.MP_NORMAL)
    output(shape, "A", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.62), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.25), "", OUT.MP_SPECULAR)
    output(sway(m, 1.4), "", OUT.MP_WORLD_POSITION_OFFSET)
    finish(m, f"{MATERIALS}/M_TownLeaf")
    return m


def net(pictures):
    m = new_material(f"{MATERIALS}/M_TownNet")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    at, color = meters(m, 48, 48), tint(m)
    look, shape = sample(m, "Look", pictures["T_Net"], at, 0), sample(m, "Shape", pictures["T_NetShape"], at, 300, raw=True)
    output(shader(m, -600, 0, "return saturate(Look * Tint * 1.3);", F3, {"Look": (look, "RGB"), "Tint": color}), "", OUT.MP_BASE_COLOR)
    output(shape, "B", OUT.MP_OPACITY_MASK)
    output(shader(m, -600, 400, BUMPS.replace("Strength", "1", 1), F3, {"Shape": (shape, "RGB")}), "", OUT.MP_NORMAL)
    output(number(m, 0.85), "", OUT.MP_ROUGHNESS)
    finish(m, f"{MATERIALS}/M_TownNet")
    return m


def clear(pictures):
    """Tea glasses, and the water of the fountain."""
    m = new_material(f"{MATERIALS}/M_TownClear")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    where, time = node(m, unreal.MaterialExpressionWorldPosition, -1400, 200), node(m, unreal.MaterialExpressionTime, -1400, 350)
    at = [shader(m, -1200, 200 + i * 150, f"return Where.xy / {size} + Seconds * float2({way});", F2, {"Where": where, "Seconds": time}) for i, (size, way) in enumerate(((150, "0.05, 0.03"), (97, "-0.03, 0.06")))]
    one, two = sample(m, "Shape", pictures["T_WavesShape"], at[0], 200, raw=True), sample(m, "Shape", pictures["T_WavesShape"], at[1], 450, raw=True)
    rim = node(m, unreal.MaterialExpressionFresnel, -900, 700, exponent=3.0, base_reflect_fraction=0.04)
    hue = value(m, "Hue", unreal.LinearColor(0.7, 0.8, 0.8, 1), -900, -100)
    output(hue, "", OUT.MP_BASE_COLOR)
    output(shader(m, -500, 300, "float2 p = (One.xy + Two.xy - 1) * Ripples; return normalize(float3(p, 1));", F3, {"One": (one, "RGB"), "Two": (two, "RGB"), "Ripples": value(m, "Ripples", 0.0, -900, 900)}), "", OUT.MP_NORMAL)
    output(shader(m, -500, 600, "return saturate(lerp(Solid, 0.85, Rim));", F1, {"Rim": rim, "Solid": value(m, "Solid", 0.1, -900, 1000)}), "", OUT.MP_OPACITY)
    output(number(m, 0.04), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.6), "", OUT.MP_SPECULAR)
    finish(m, f"{MATERIALS}/M_TownClear")
    return m


def bottom(pictures):
    """The sea floor, and nothing else."""
    m = new_material(f"{MATERIALS}/M_SeaFloor")
    where = node(m, unreal.MaterialExpressionWorldPosition, -1400, 200)
    at = shader(m, -1200, 100, "return Where.xy / 400;", F2, {"Where": where})
    far = shader(m, -1200, 300, "return Where.xy / 2900;", F2, {"Where": where})
    look, weed = sample(m, "Look", pictures["T_Sand"], at, 0), sample(m, "Weed", pictures["T_PlasterShape"], far, 300, raw=True)
    output(shader(m, -600, 0, "return lerp(Look * 1.1, float3(0.05, 0.075, 0.03) * (0.5 + Look.g), smoothstep(0.50, 0.60, Weed + (Look.g - 0.4) * 0.2));", F3, {"Look": (look, "RGB"), "Weed": (weed, "B")}), "", OUT.MP_BASE_COLOR)
    output(number(m, 0.95), "", OUT.MP_ROUGHNESS)
    finish(m, f"{MATERIALS}/M_SeaFloor")


def sea(pictures):
    """Unreal's water in one layer: the bottom shows where it is shallow, and light turns green and then blue on its way down."""
    m = new_material(f"{MATERIALS}/M_Sea")
    where, time, far = node(m, unreal.MaterialExpressionWorldPosition, -1700, 200), node(m, unreal.MaterialExpressionTime, -1700, 350), node(m, unreal.MaterialExpressionPixelDepth, -1700, 500)
    layers = []
    for i, (size, way) in enumerate(((1200, "0.020, 0.012"), (430, "-0.022, 0.050"), (5300, "0.006, -0.004"))):
        at = shader(m, -1400, 200 + i * 150, f"return Where.xy / {size} + Seconds * float2({way});", F2, {"Where": where, "Seconds": time})
        layers.append(sample(m, "Waves", pictures["T_WavesShape"], at, 200 + i * 250, raw=True))
    names = {"One": (layers[0], "RGB"), "Two": (layers[1], "RGB"), "Three": (layers[2], "RGB")}
    output(shader(m, -500, 300, """
        float calm = saturate(9000 / (Far + 1500)) * 0.85 + 0.15;                      // far away the waves are smaller than a pixel
        float2 p = ((One.xy * 2 - 1) * 0.9 + (Two.xy * 2 - 1) * 0.55) * calm + (Three.xy * 2 - 1) * 0.6;
        return normalize(float3(p * 1.25, 1));""", F3, {**names, "Far": far}), "", OUT.MP_NORMAL)
    deep = node(m, unreal.MaterialExpressionSceneDepthWithoutWater, -1050, 1100, fallback_depth=100000.0)
    foam = shader(m, -700, 1000, """
        float below = (Floor - Far);
        float swash = 0.5 + 0.5 * sin(Seconds * 0.9 + Where.y * 0.004);
        float edge = saturate(1 - below / lerp(22, 48, swash));
        return saturate(edge * edge * 1.1 * (0.25 + One.z * 1.3) + smoothstep(0.80, 0.98, One.z * Three.z * 1.6) * 0.0);""", F1, {"Floor": deep, "Far": far, "Seconds": time, "Where": where, **names})
    output(shader(m, -400, 0, "return 0.75 * Foam;", F3, {"Foam": foam}), "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 600, "return lerp(0.045 + 0.10 * saturate(Far / 30000), 0.8, Foam);", F1, {"Foam": foam, "Far": far}), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.3), "", OUT.MP_SPECULAR)
    output(foam, "", OUT.MP_OPACITY)
    water = node(m, unreal.MaterialExpressionSingleLayerWaterMaterialOutput, -100, 800)
    link(shader(m, -400, 800, "return float3(0.00015, 0.00058, 0.00066) * (1 + 14 * Foam);", F3, {"Foam": foam}), "", water, "ScatteringCoefficients")
    link(node(m, unreal.MaterialExpressionConstant3Vector, -400, 1000, constant=unreal.LinearColor(0.0060, 0.0013, 0.00092, 1)), "", water, "AbsorptionCoefficients")
    link(number(m, 0.1, -400, 1150), "", water, "PhaseG")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)  # last, as it needs all of the above
    finish(m, f"{MATERIALS}/M_Sea")


def textures():
    made = {}
    for file in sorted(glob.glob(os.path.join(FROM, "T_*.png"))):
        name = os.path.splitext(os.path.basename(file))[0]
        if name == "T_Waves":
            continue                                                  # The sea only needs their shape.
        more = dict(never_stream=True)                                # Unreal cannot tell how large the materials draw them, and would bring blurry ones.
        if name == "T_Leaves":                                        # Leaves far away keep covering as much as they do close by.
            more.update(do_scale_mips_for_alpha_coverage=True, alpha_coverage_thresholds=unreal.Vector4(0, 0, 0, 0.38))
        if name == "T_NetShape":
            more.update(do_scale_mips_for_alpha_coverage=True, alpha_coverage_thresholds=unreal.Vector4(0, 0, 0.33, 0))
        made[name] = liman_import.texture(file, f"{MATERIALS}/{name}", not name.endswith("Shape"), **more)
    return made


def materials(pictures):
    parents = dict(surface=surface(pictures), paint=paint(pictures), plaster=plaster(pictures), ground=ground(pictures), plain=plain(), glass=glass(), leaf=leaves(pictures), net=net(pictures), clear=clear(pictures))
    bottom(pictures)
    sea(pictures)
    variant = lambda name, parent, **more: liman_import.variant(f"{MATERIALS}/MI_{name}", parents[parent], **more)
    for slot, (name, wide, high) in PICTURES.items():
        both, size = dict(Look=pictures[f"T_{name}"], Shape=pictures[f"T_{name}Shape"]), dict(Size=unreal.LinearColor(wide, high, 0, 0))
        if slot in WORN:
            variant(slot, "surface", textures=both, colors=size, numbers=WORN[slot])
        elif slot not in ("Ground",):
            variant(slot, {"Plaster": "plaster", "Paint": "paint", "Leaf": "leaf", "Net": "net"}[slot])
    for slot, name, size in (("Ground", "Slabs", 320), ("GroundSetts", "Setts", 240)):
        variant(slot, "ground", textures=dict(Look=pictures[f"T_{name}"], Shape=pictures[f"T_{name}Shape"]), colors=dict(Size=unreal.LinearColor(size, size, 0, 0)))
    for slot, (rough, metal) in PLAIN.items():
        if slot in CLEAR:
            solid, ripples, hue = {"ClearGlass": (0.10, 0.0, (0.85, 0.9, 0.9)), "Water": (0.22, 1.0, (0.10, 0.30, 0.30)), "Fall": (0.30, 0.6, (0.75, 0.85, 0.88))}[slot]
            variant(slot, "clear", numbers=dict(Solid=solid, Ripples=ripples), colors=dict(Hue=unreal.LinearColor(*hue, 1)))
        elif slot == "Glass":
            variant(slot, "glass")
        else:
            variant(slot, "plain", numbers=dict(Rough=rough, Metal=metal, Glow={"Glow": 3.0, "Tea": 0.35}.get(slot, 0.0)))


def piece(name):
    solid = name[3:] not in SEEN_THROUGH
    options = unreal.FbxImportUI()
    for key, setting in dict(import_mesh=True, import_animations=False, import_materials=False, import_textures=False, import_as_skeletal=False,
                             automated_import_should_detect_type=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
        options.set_editor_property(key, setting)
    data = options.get_editor_property("static_mesh_import_data")
    for key, setting in dict(auto_generate_collision=True, combine_meshes=True, one_convex_hull_per_ucx=True, build_nanite=solid, generate_lightmap_u_vs=False,
                             normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, vertex_color_import_option=unreal.VertexColorImportOption.REPLACE,
                             remove_degenerates=True, transform_vertex_to_absolute=True).items():
        data.set_editor_property(key, setting)
    path = f"{TOWN}/{name}"
    mesh = liman_import.bring(os.path.join(FROM, f"{name}.fbx"), path, options)
    slots = [str(slot.get_editor_property("material_slot_name")) for slot in mesh.get_editor_property("static_materials")]
    for i, slot in enumerate(slots):
        material = unreal.load_asset(f"{MATERIALS}/MI_{slot}")
        if not material:
            raise RuntimeError(f"{name} has a part of {slot}, and there is no MI_{slot}")
        mesh.set_material(i, material)
    if solid == any(slot in CLEAR for slot in slots):
        raise RuntimeError(f"Is {name} seen through? Correct SEEN_THROUGH")
    settings = mesh.get_editor_property("nanite_settings")
    if settings.get_editor_property("enabled") != solid:
        raise RuntimeError(f"{name}: Nanite is not as asked for")
    if solid:
        # What graphics cards without Nanite draw instead, the photo for the map, and what the cat puts its paws on. Unreal's own
        # choice leaves holes in the roofs. Half of the triangles does for a house, but takes the corners off a simple stone.
        settings.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
        settings.set_editor_property("fallback_percent_triangles", 0.5 if name.startswith("SM_House") else 1.0)
        if "Leaf" in slots:
            settings.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
        mesh.set_editor_property("nanite_settings", settings)
    # The importer only reads the shapes to bump into if it may also make one itself. Leaves and flags are to have none.
    body = mesh.get_editor_property("body_setup")
    with open(os.path.join(FROM, f"{name}.fbx"), "rb") as file:
        own = file.read().count(b"UCX_") > 0
    if not own:
        body.set_editor_property("agg_geom", unreal.KAggregateGeom())
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AND_COMPLEX)
    liman_assets.save(mesh, path)
    unreal.log(f"made {path}: {mesh.get_num_triangles(0)} triangles, {len(body.get_editor_property('agg_geom').get_editor_property('convex_elems'))} hulls, {'Nanite' if solid else 'plain'}, {' '.join(slots)}")


only = os.environ.get("LIMAN_ONLY", "").split()
kinds = {"materials", "textures", "pieces"}
names = [os.path.splitext(os.path.basename(f))[0] for f in sorted(glob.glob(os.path.join(FROM, "SM_*.fbx")))]
if not only or "textures" in only:
    textures()
if not only or "materials" in only:
    materials({os.path.splitext(os.path.basename(f))[0]: unreal.load_asset(f"{MATERIALS}/{os.path.splitext(os.path.basename(f))[0]}") for f in glob.glob(os.path.join(FROM, "T_*.png")) if not f.endswith("T_Waves.png")})
for name in names:
    if not only or "pieces" in only or name[3:] in only:
        piece(name)
unreal.log("import_town done")
