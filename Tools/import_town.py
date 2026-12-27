"""Brings in what Tools/blender made for the town: surfaces, leaves and every piece, and makes the materials they wear.

Run with: Tools/run-editor-script.ps1 -Script Tools/import_town.py
Words in the environment variable LIMAN_ONLY limit it: "materials", "textures", "pieces", or names such as "Boat Stall T_Leaves".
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
from liman_waves import slopes, swell
from town_surfaces import CUT_OUT, PICTURES, PLAIN

FROM = os.path.normpath(os.path.join(HERE, "..", "Saved", "Blender", "Town"))
MATERIALS, TOWN = "/Game/Materials", "/Game/Town"
F1, F2, F3, F4 = (getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{i}") for i in (1, 2, 3, 4))
WORLD = dict(sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
CLEAR = ("ClearGlass", "Water", "Fall", "Sea")                      # Light goes through these, which Nanite cannot draw.
SEEN_THROUGH = ("TeaGlass", "TeaGlassPieces", "Fountain", "Sea", "Car")    # The pieces that have such parts.

# How each surface is worn: how much of its own color gives way to the tint, its brightness then, bumps, and whether it gets wet by the sea.
WORN = {"Trim": dict(Gray=0.85, Gain=1.9, Wet=1), "Rubble": dict(Gain=1.35, Wet=1), "Setts": dict(Gain=1.35), "Clay": dict(Gray=0.15, Gain=1.25), "Iron": dict(Gray=0.5, Gain=9.0), "Bark": dict(Gain=1.1),
        "Rock": dict(Gain=1.2, Wet=1), "Sand": dict(Gray=0.9, Gain=2.0), "Scrub": dict(Gain=1.0, Bump=1.3), "Cloth": dict(Gain=1.15, Bump=0.7), "Wool": dict(Gain=1.1, Bump=1.0),
        "Rugs": dict(Gain=1.15), "Tiles": dict(Gain=1.1), "Wood": dict(Gray=0.62, Gain=3.6, Wet=1)}

# How smooth: the roughness that the picture's own values are stretched to, as (smoothest, roughest, picture's smoothest, picture's roughest).
# These are the numbers in VISUAL_STYLE.md. Smooth surfaces mirror the sun, the sky and the walls across the street.
SHINE = {"Trim": (0.42, 0.72, 0.74, 0.90), "Iron": (0.32, 0.80, 0.50, 0.92), "Clay": (0.09, 0.20, 0.0, 1.0), "Wood": (0.42, 0.62, 0.80, 0.92), "Tiles": (0.08, 0.70, 0.16, 0.90),
         "Rock": (0.62, 0.85, 0.80, 1.0), "Setts": (0.30, 0.86, 0.46, 0.95)}


def finish(m, path):
    """Without these marks Unreal quietly draws a much simpler stand-in for the piece, or grey plants."""
    if m.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_TRANSLUCENT and not path.endswith("M_Sea"):
        m.set_editor_property("used_with_nanite", True)
        if path.endswith(("M_Town", "M_TownLeaf", "M_TownPlain")):  # plain: the chessmen and board marks
            m.set_editor_property("used_with_instanced_static_meshes", True)
    liman_material.finish(m, path)


def value(m, name, default, x=-1700, y=0, **more):
    kind = unreal.MaterialExpressionVectorParameter if isinstance(default, unreal.LinearColor) else unreal.MaterialExpressionScalarParameter
    return node(m, kind, x, y, parameter_name=name, default_value=default, **more)


def chosen(m, name, index, y):
    """A color chosen where the piece stands. Its fourth number is 1 if there is one."""
    made = value(m, name, unreal.LinearColor(1, 1, 1, 0), x=-2000, y=y, use_custom_primitive_data=True, primitive_data_index=index)
    return shader(m, -1850, y, "return float4(Rgb, Set);", unreal.CustomMaterialOutputType.CMOT_FLOAT4, {"Rgb": (made, "RGB"), "Set": (made, "A")})


def tint(m):
    """The color painted on the piece, times the colors chosen where it stands. How solid the paint is says which: 0 the first, 0.55 the second, 0.8 the third,
    1 none."""
    paint = node(m, unreal.MaterialExpressionVertexColor, -1700, -500)
    return shader(m, -1400, -400, """
        float4 own = Keep < 0.3 ? Dye : Keep < 0.7 ? Accent : Keep < 0.9 ? Third : 0;
        return 2 * Paint * Paint * (own.a > 0.5 ? own.rgb : 1);""", F3, {"Paint": (paint, ""), "Keep": (paint, "A"), "Dye": chosen(m, "Dye", 0, -300), "Accent": chosen(m, "Accent", 4, -150), "Third": chosen(m, "Third", 8, -50)})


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

# The sea stands at -90 cm. Things are dark and wet just above it, and green where it always reaches. Spray leaves pools on
# whatever lies out over the water: planks, boulders and the rim of the quay.
WET = """
    float line_ = Where.z + (Noise - 0.5) * 26;
    float wet = saturate((-34 - line_) / 22) * Wet, green = saturate((-52 - line_) / 20) * Wet;
    float2 q = Where.xy * 0.0085;
    float pool = sin(q.x * 1.7 + 2.1 * sin(q.y * 0.9)) * sin(q.y * 1.3 + 1.7 * sin(q.x * 1.1 + 2)) + (Noise - 0.5) * 0.6;
    float spray = saturate((-1490 - Where.x) / 60) * saturate((60 - Where.z) / 40) * smoothstep(0.16, 0.34, pool);
    wet = max(wet, spray * Wet * 0.9);"""
WET_ROUGH = "lerp(0.10, 0.25, saturate(Noise * 1.4))"                # slick

SLEEK = "lerp(Shine.x, Shine.y, saturate((Rough - Shine.z) / max(Roughest - Shine.z, 0.01)))"

# Each plant that is drawn as one of many leans a little to yellow or blue, and is a little lighter or darker. Zero for all others.
OWN = "Tint * (1 + float3(0.55, 0.10, -0.60) * Lean) * (1 + Light)"


def surface(pictures, thin=False):
    """Stone, bark and so on: a picture, tinted. Cloth is thin: the sun shines through it, and shows on the side in the shade."""
    path = f"{MATERIALS}/M_TownCloth" if thin else f"{MATERIALS}/M_Town"
    m = new_material(path)
    if thin:
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    at, color = meters(m, 100, 100), tint(m)
    look, shape = sample(m, "Look", pictures["T_Stone"], at, 0), sample(m, "Shape", pictures["T_StoneShape"], at, 300, raw=True)
    where = node(m, unreal.MaterialExpressionWorldPosition, -1050, 600)
    dry = dict(Where=where, Noise=(look, "G"), Wet=value(m, "Wet", 0.0, -1050, 750))
    skin = shader(m, -500, 0, WET + """
        float3 c = lerp(Look, dot(Look, float3(0.3, 0.6, 0.1)), Gray) * Gain * Tint;
        c *= lerp(1, 0.52, wet);
        return saturate(lerp(c, float3(0.035, 0.050, 0.014) * (0.5 + Noise * 2), green * 0.75));""", F3,
                  {"Look": (look, "RGB"), "Tint": color, "Gray": value(m, "Gray", 0.0, -1050, 900), "Gain": value(m, "Gain", 1.0, -1050, 1000), **dry})
    output(skin, "", OUT.MP_BASE_COLOR)
    if thin:
        output(shader(m, -300, 100, "return saturate(Skin * float3(1.0, 0.86, 0.66) * 0.75);", F3, {"Skin": skin}), "", OUT.MP_SUBSURFACE_COLOR)
    # The mask of the roof tiles is where lichen has eaten the glaze.
    shine = value(m, "Shine", unreal.LinearColor(0, 1, 0, 1), -1050, 1250)
    output(shader(m, -500, 250, WET + f"""
        float r = {SLEEK};
        r = lerp(r, 0.72, smoothstep(0.2, 0.7, Mask) * Eaten);
        return lerp(r, {WET_ROUGH}, wet);""", F1,
                  {"Rough": (look, "A"), "Mask": (shape, "B"), "Shine": shine, "Roughest": (shine, "A"), "Eaten": value(m, "Eaten", 0.0, -1050, 1400), **dry}), "", OUT.MP_ROUGHNESS)
    output(shader(m, -500, 450, BUMPS, F3, {"Shape": (shape, "RGB"), "Strength": value(m, "Bump", 1.0, -1050, 1100)}), "", OUT.MP_NORMAL)
    output(shape, "A", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.25 if thin else 0.5), "", OUT.MP_SPECULAR)
    finish(m, path)
    return m


def paint(pictures):
    """Oil paint on boards. It wears off, first where the picture of the wood says."""
    m = new_material(f"{MATERIALS}/M_TownPaint")
    at, color = meters(m, 60, 240), tint(m)
    look, shape = sample(m, "Look", pictures["T_Wood"], at, 0), sample(m, "Shape", pictures["T_WoodShape"], at, 300, raw=True)
    worn = shader(m, -700, 600, "return smoothstep(Left, Left + 0.025, Wear);", F1, {"Wear": (shape, "B"), "Left": value(m, "Left", 0.665, -1050, 600)})
    where = node(m, unreal.MaterialExpressionWorldPosition, -1050, 900)
    coat = shader(m, -400, 0, """
        float light = dot(Look, float3(0.3, 0.6, 0.1));
        // Painted by hand, in many summers: no two boards have quite the same color.
        float old = 0.5 + 0.5 * sin(Where.x * 0.021 + 2.1 * sin(Where.z * 0.017)) * sin(Where.y * 0.019 + 1.7 * sin(Where.z * 0.023 + 1));
        float3 coat = Tint * (0.90 + 0.9 * light) * lerp(1, 1.12, saturate(Wear * 1.5 - 0.5)) * lerp(float3(0.90, 0.88, 0.92), float3(1.08, 1.05, 1.0), old);
        coat *= 1 - 0.35 * smoothstep(Left - 0.03, Left, Wear) * (1 - Worn);          // dirt gathers at the edge
        return saturate(lerp(coat, Look * 1.15, Worn));""", F3,
                  {"Look": (look, "RGB"), "Tint": color, "Worn": worn, "Where": where, "Wear": (shape, "B"), "Left": value(m, "Left", 0.665, -1050, 600)})
    output(coat, "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 250, "return lerp(0.30 + 0.20 * saturate((Rough - 0.80) / 0.12), Rough, Worn);", F1, {"Rough": (look, "A"), "Worn": worn}), "", OUT.MP_ROUGHNESS)
    output(shader(m, -400, 450, BUMPS.replace("Strength;", "lerp(0.65, 1.2, Worn);", 1), F3, {"Shape": (shape, "RGB"), "Worn": worn}), "", OUT.MP_NORMAL)
    output(shape, "A", OUT.MP_AMBIENT_OCCLUSION)
    finish(m, f"{MATERIALS}/M_TownPaint")
    return m


def plaster(pictures):
    """Lime plaster in the color of the house, on many with a darker foot. It has fallen off in places, most near the ground, and field stones show."""
    m = new_material(f"{MATERIALS}/M_TownPlaster")
    shift, color = own_shift(m), tint(m)
    at, raw = meters(m, 400, 400, shift), node(m, unreal.MaterialExpressionTextureCoordinate, -1700, 1500)
    stones = shader(m, -1400, 700, "return At * 4 / 3;", F2, {"At": at})
    look, shape = sample(m, "Look", pictures["T_Plaster"], at, 0), sample(m, "Shape", pictures["T_PlasterShape"], at, 250, raw=True)
    under, under_shape = sample(m, "Under", pictures["T_Rubble"], stones, 500), sample(m, "UnderShape", pictures["T_RubbleShape"], stones, 750, raw=True)
    where, stand = node(m, unreal.MaterialExpressionWorldPosition, -1050, 1000), node(m, unreal.MaterialExpressionActorPositionWS, -1050, 1150)
    runs = shader(m, -1400, 1700, "return float2(Raw.x / 1.7, (Where.z - Stand.z) / 2600) + frac(floor(Stand.xy / 10) * 0.0371);", F2, {"Raw": raw, "Where": where, "Stand": stand})
    streaks = sample(m, "Streaks", pictures["T_PlasterShape"], runs, 1700, raw=True)
    left = shader(m, -750, 1000, """
        float up = (Where.z - Stand.z) / 100;
        float age = frac(dot(floor(Stand.xy / 10), float2(0.137, 0.071)));
        return Left + 0.10 * (age - 0.5) - 0.13 * saturate(1 - up / 1.7);""", F1, {"Where": where, "Stand": stand, "Left": value(m, "Left", 0.735, -1050, 1300)})
    gone = shader(m, -750, 800, "return smoothstep(Left, Left + 0.012, Falls);", F1, {"Falls": (shape, "B"), "Left": left})
    places = {"Falls": (shape, "B"), "Left": left, "Gone": gone}
    skin = shader(m, -400, 0, """
        float up = (Where.z - Stand.z) / 100, along = Raw.x;                                         // both in meters
        float own = frac(dot(floor(Stand.xy / 10), float2(0.137, 0.071)));
        float hand = (Falls - 0.5) * 0.14 + 0.010 * sin(along * 9 + own * 20);                       // nobody paints a straight line
        float3 wash = Tint;
        if (Accent.a > 0.5)
        {
            float rim = 1.10 + hand * 0.35;                                                         // many have a darker foot, that hides the dirt of the street
            wash = lerp(wash * lerp(1, float3(0.70, 0.62, 0.56), step(0.45, own)), wash, smoothstep(rim - 0.006, rim + 0.006, up));
        }
        // The sun, the brush and later repairs: one wall is never one color.
        float2 cell = floor(float2(along / 1.9 + own * 5, up / 1.3 + own * 3)), in_ = frac(float2(along / 1.9 + own * 5, up / 1.3 + own * 3));
        float mend = step(0.88, frac(sin(dot(cell + floor(own * 90), float2(12.9898, 78.233))) * 43758.5)) * smoothstep(0.06, 0.12, min(min(in_.x, 1 - in_.x), min(in_.y, 1 - in_.y)) + hand * 0.5);
        wash *= lerp(float3(0.84, 0.80, 0.90), float3(1.12, 1.10, 1.02), saturate(Streaks.r * 0.5 + Falls * 0.6)) * (1 + 0.17 * mend);
        float3 coat = lerp(Look, 1, 0.35) * wash * 1.12;
        float damp = saturate(1 - (up - Falls * 0.9 + 0.2) / 0.8);
        coat *= lerp(1, float3(0.74, 0.66, 0.60), 0.55 * damp * damp);                              // splashes of a hundred winters
        coat *= lerp(1, float3(0.70, 0.66, 0.66), 0.55 * smoothstep(0.56, 0.72, Streaks.b) * smoothstep(0.3, 0.6, Falls + 0.2));  // where rain runs down
        coat = lerp(coat, float3(0.66, 0.60, 0.50), 0.8 * smoothstep(Left - 0.018, Left - 0.004, Falls));  // the bare edge of the plaster
        float3 wall = Under * 1.15 * lerp(0.38, 1, smoothstep(Left + 0.010, Left + 0.045, Falls));  // stones lie deeper, in its shadow
        return saturate(lerp(min(coat, 0.93), wall, Gone));""", F3, {"Look": (look, "RGB"), "Under": (under, "RGB"), "Tint": color, "Where": where, "Stand": stand, "Raw": raw, "Accent": chosen(m, "Accent", 4, 1600),
                                                                    "Streaks": (streaks, "RGB"), **places})
    output(skin, "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 250, BUMPS.replace("(Shape.xy * 2 - 1) * Strength", "(lerp(Shape.xy, Below.xy, Gone) * 2 - 1) * lerp(1.35, 1, Gone)"), F3,
                  {"Shape": (shape, "RGB"), "Below": (under_shape, "RGB"), "Gone": gone}), "", OUT.MP_NORMAL)
    output(shader(m, -400, 450, "return lerp(lerp(0.75, 0.88, saturate((Coat - 0.87) / 0.06)), Wall, Gone);", F1, {"Coat": (look, "A"), "Wall": (under, "A"), "Gone": gone}), "", OUT.MP_ROUGHNESS)
    output(shader(m, -400, 600, "return lerp(Coat, Wall, Gone);", F1, {"Coat": (shape, "A"), "Wall": (under_shape, "A"), "Gone": gone}), "", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.3), "", OUT.MP_SPECULAR)
    finish(m, f"{MATERIALS}/M_TownPlaster")
    return m


# What is laid in the street, stone by stone: `At` is the middle of a stone, in the world, and `own` its number. All is stone from the hills behind the
# town. The terrace (Kind 2) has rings of dark and pale stone around the fountain, and one around the plane tree.
MOSAIC = """
    struct Street
    {
        float3 pick(float n)                                                                     // sand, cream, warm grey, grey, honey, brown
        {
            n = frac(n) * 6;
            return n < 1 ? float3(0.50, 0.42, 0.31) : n < 2 ? float3(0.58, 0.51, 0.41) : n < 3 ? float3(0.41, 0.37, 0.31) : n < 4 ? float3(0.36, 0.355, 0.33) : n < 5 ? float3(0.50, 0.385, 0.27) : float3(0.41, 0.32, 0.26);
        }
        float3 laid(float2 At, float own, float Kind)
        {
            float3 dark = float3(0.24, 0.23, 0.22), pale = float3(0.66, 0.60, 0.50);
            if (Kind > 1.5)
            {
                float e = length(At - float2(3100, 1700)), s = length(At - float2(3350, -150));
                if (e > 300 && e < 900) return e < 380 || e > 820 ? dark : e < 620 && e > 540 ? dark : pale;
                if (s > 780 && s < 860) return dark;
            }
            return pick(own * 91.7);
        }
    };
    Street street;"""


def ground(pictures):
    """Paving laid by the place in the world, so neighboring pieces fit. The sides of the ground are walls of field stones. Every stone has its own
    color, tilt, shine and cracks."""
    m = new_material(f"{MATERIALS}/M_TownGround")
    where, color = node(m, unreal.MaterialExpressionWorldPosition, -1700, 300), tint(m)
    up, distance = node(m, unreal.MaterialExpressionVertexNormalWS, -1700, 600), node(m, unreal.MaterialExpressionPixelDepth, -1700, 900)
    size = value(m, "Size", unreal.LinearColor(320, 320, 0, 0), y=750)
    top = shader(m, -1400, 100, "return Where.xy / Size.xy;", F2, {"Where": where, "Size": size})
    side = shader(m, -1400, 300, "return (abs(Up.x) > abs(Up.y) ? Where.yz * float2(1, -1) : Where.xz * float2(1, -1)) / 300;", F2, {"Where": where, "Up": up})
    far = shader(m, -1400, 500, "return Where.yx / 1730;", F2, {"Where": where})
    look, shape = sample(m, "Look", pictures["T_Slabs"], top, 0), sample(m, "Shape", pictures["T_SlabsShape"], top, 250, raw=True)
    who = sample(m, "Who", pictures["T_SlabsWho"], top, 1500, raw=True)
    wall, wall_shape = sample(m, "Wall", pictures["T_Rubble"], side, 500), sample(m, "WallShape", pictures["T_RubbleShape"], side, 750, raw=True)
    big = sample(m, "Big", pictures["T_PlasterShape"], far, 1000, raw=True)
    # The middle of this stone in the world (the picture's Y runs the other way), and a number of its own. Far away stones melt together.
    stone = shader(m, -750, 1500, """
        float2 middle = Where.xy + (Who.xy - 0.5) * float2(-96, 96), tile = floor(middle / Size.xy);
        float own = frac(sin(dot(tile, float2(12.9898, 78.233)) + floor(Who.z * 255 + 0.5) * 3.713) * 43758.5453);
        return float3(middle, own);""", F3, {"Where": where, "Who": (who, "RGB"), "Size": size})
    # Each stone gets its own part of the picture of wear, turned its own way.
    worn_at = shader(m, -1400, 1700, """
        float2 p = (Where.xy - Stone.xy) / 260, turn = float2(cos(floor(Stone.z * 7) * 1.7), sin(floor(Stone.z * 7) * 1.7));
        return float2(dot(p, turn), dot(p, float2(-turn.y, turn.x))) + frac(Stone.z * float2(17.3, 41.9));""", F2, {"Where": where, "Stone": stone})
    wear, wear_shape = sample(m, "Wear", pictures["T_Wear"], worn_at, 1700), sample(m, "WearShape", pictures["T_WearShape"], worn_at, 1950, raw=True)
    flat = shader(m, -750, 600, "return saturate(Up.z * 4 - 2);", F1, {"Up": up})
    # Wet stone: spray along the rim of the quay, and where shopkeepers have washed the street. Joints hold water longest.
    wet = shader(m, -750, 800, """
        float2 q = Where.xy * 0.0031;
        float field = 0.5 + 0.28 * sin(q.x * 1.3 + 1.9 * sin(q.y * 0.7 + 1)) * sin(q.y * 1.1 + 1.6 * sin(q.x * 0.8)) + 0.7 * (Big - 0.4) + 0.22 * (0.75 - Open);
        float rim = saturate((-1235 - Where.x) / 200);
        return smoothstep(0.70, 0.78, field + 0.24 * rim + Washed) * Flat;""", F1, {"Where": where, "Big": (big, "B"), "Open": (shape, "A"), "Flat": flat, "Washed": value(m, "Washed", 0.0, -1050, 1250)})
    # How much of the stone's own color shows: one in four is plain limestone, and all are worn in the middle of the street.
    kept = shader(m, -750, 1750, """
        float own = frac(Stone.z * 13.71), near = saturate(1.6 - Far / 5000);
        float left = 1 - near * step(own, 0.28);
        left *= 1 - 0.75 * smoothstep(0.35, 0.95, Wear.b * (0.65 + 0.7 * frac(Stone.z * 5.3))) * lerp(0.6, 1, near);
        left *= 1 - 0.8 * saturate(Wear.r + 0.6 * Wear.g);
        return saturate(left * lerp(1, 0.62, smoothstep(0.50, 0.75, Big))) * smoothstep(0.45, 0.75, Open);""", F1, {"Stone": stone, "Far": distance, "Wear": (wear, "RGB"), "Big": (big, "B"), "Open": (shape, "A")})
    skin = shader(m, -400, 0, MOSAIC + """
        float own = Stone.z, near = saturate(1.6 - Far / 5000);
        float grain = dot(Look, float3(0.3, 0.6, 0.1));
        float3 bare = lerp(Look, grain * float3(1.10, 1.0, 0.80), 0.25) * Tint * lerp(0.92, 1.30, saturate(Big * 1.6 - 0.25));
        bare *= 1 + near * 0.45 * (frac(own * 7.7) - 0.5);
        bare = lerp(bare, float3(0.46, 0.39, 0.29) * (0.6 + 0.6 * Look.g), 0.18 * smoothstep(0.56, 0.80, Big) * (1 - Open * 0.6));  // blown sand
        bare *= 1 - 0.45 * saturate(Wear.r + 0.7 * Wear.g);
        float3 color = street.laid(Stone.xy, own, Kind);
        if (frac(own * 29.3) < 0.05 * near) color *= 0.62;                                          // mended with a darker stone
        color *= (1 + near * (0.55 * (frac(own * 3.3) - 0.5) + 0.07 * float3(frac(own * 5.1) - 0.5, frac(own * 8.9) - 0.5, frac(own * 11.7) - 0.5))) * (0.55 + 0.95 * saturate(grain * 2.0));
        float3 paving = lerp(bare, color, Kept * 0.72);
        // Oil, wine and old rain have left dark stains, and moss grows in the joints where few people walk.
        paving *= 1 - 0.30 * smoothstep(0.52, 0.70, Wear.b) * step(0.62, frac(own * 2.9)) * near;
        paving = lerp(paving, float3(0.085, 0.105, 0.035) * (0.5 + Look.g), 0.75 * (1 - Open) * smoothstep(0.44, 0.62, Big));
        paving *= lerp(1, 0.55, Wet);
        return saturate(lerp(Wall * 1.3, min(paving, 0.90), Flat));""", F3,
                  {"Look": (look, "RGB"), "Wall": (wall, "RGB"), "Tint": color, "Big": (big, "B"), "Open": (shape, "A"), "Flat": flat, "Wet": wet, "Stone": stone, "Far": distance, "Kept": kept, "Wear": (wear, "RGB"),
                   "Kind": value(m, "Kind", 0.0, -1050, 2200)})
    output(skin, "", OUT.MP_BASE_COLOR)
    # Stones are polished by shoes, joints are not.
    output(shader(m, -400, 250, """
        float dry = lerp(0.34, 0.92, saturate((Look - 0.46) / 0.49)) + 0.10 * (Big - 0.5) + 0.22 * (frac(Stone.z * 4.7) - 0.5);
        return lerp(Wall, lerp(clamp(dry, 0.12, 0.95), lerp(0.10, 0.25, saturate(Look * 1.4 - 0.5)), Wet), Flat);""", F1,
                  {"Look": (look, "A"), "Wall": (wall, "A"), "Big": (big, "B"), "Flat": flat, "Wet": wet, "Stone": stone, "Kept": kept}), "", OUT.MP_ROUGHNESS)
    m.set_editor_property("tangent_space_normal", False)
    output(shader(m, -400, 450, """
        float near = saturate(1.6 - Far / 3500);
        float2 lean = (float2(frac(Stone.z * 23.1), frac(Stone.z * 31.7)) - 0.5) * 0.13 * near;      // no stone lies quite level
        float2 p = (Shape.xy * 2 - 1 + (Wear.xy * 2 - 1) * 0.9 * near + lean) * lerp(1, 0.45, Wet), q = WallShape.xy * 2 - 1;         // water fills the pits
        float3 top = normalize(float3(p.x + Up.x, p.y + Up.y, sqrt(saturate(1 - dot(p, p)))));       // and the ground itself is not level
        float3 along = abs(Up.x) > abs(Up.y) ? float3(0, 1, 0) : float3(1, 0, 0);
        float3 front = along * q.x + float3(0, 0, -1) * q.y + Up * sqrt(saturate(1 - dot(q, q)));
        return normalize(lerp(front, top, Flat));""", F3, {"Shape": (shape, "RGB"), "WallShape": (wall_shape, "RGB"), "Wear": (wear_shape, "RGB"), "Stone": stone, "Far": distance, "Up": up, "Flat": flat, "Wet": wet}), "", OUT.MP_NORMAL)
    output(shader(m, -400, 650, "return lerp(Wall, Look, Flat);", F1, {"Look": (shape, "A"), "Wall": (wall_shape, "A"), "Flat": flat}), "", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.5), "", OUT.MP_SPECULAR)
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


def sun(m, x, y):
    """The way to the sun."""
    return node(m, unreal.MaterialExpressionSkyAtmosphereLightDirection, x, y)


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
    # The low sun flashes in panes that happen to stand right, and some rooms have a lamp on.
    output(shader(m, -600, 500, """
        float own = frac(sin(dot(floor(Stand.xy / 90) + floor(Stand.z / 150) * 7, float2(12.9, 78.2))) * 43758.5);
        float3 flat_ = normalize(Up + (float3(own, frac(own * 7.3), frac(own * 3.1)) - 0.5) * 0.035);   // old panes are never quite even
        float flash = pow(saturate(dot(reflect(-Eye, flat_), Sun)), 220) * step(Sun.z, 0.98);
        float2 p = float2(frac(At.x * 4), 1 - At.y);
        float lamp = step(0.72, own) * saturate(1 - length(p - float2(0.55, 0.6)) * 1.5);
        return float3(1.0, 0.80, 0.52) * (flash * 16 + lamp * 0.35);""", F3,
                  {"At": at, "Eye": seen, "Up": node(m, unreal.MaterialExpressionVertexNormalWS, -1050, 650), "Stand": node(m, unreal.MaterialExpressionWorldPosition, -1050, 750), "Sun": sun(m, -1050, 850)}), "", OUT.MP_EMISSIVE_COLOR)
    output(number(m, 0.05), "", OUT.MP_ROUGHNESS)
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
    own = {name: node(m, unreal.MaterialExpressionPerInstanceCustomData, -1050, 1750 + i * 120, data_index=i, const_default_value=0.0) for i, name in enumerate(("Lean", "Light"))}
    # Petals take the color chosen for the plant, if there is one.
    green = shader(m, -600, 0, f"""
        float petal = smoothstep(0.02, 0.12, max(Look.r, Look.b) - Look.g);
        float3 look = lerp(Look * float3(0.94, 1.06, 0.86), Petals.a > 0.5 ? Petals.rgb * (0.25 + 0.95 * max(Look.r, Look.b)) : Look * float3(1.25, 0.95, 1.10), petal);
        return saturate(look * {OWN} * 1.06);""", F3, {"Look": (look, "RGB"), "Tint": color, "Petals": chosen(m, "Petals", 0, 2100), **own})
    output(green, "", OUT.MP_BASE_COLOR)
    output(look, "A", OUT.MP_OPACITY_MASK)
    # Light that has gone through a green leaf is yellow-green. Petals keep their own color and let more through.
    output(shader(m, -600, 200, """
        float petal = smoothstep(0.02, 0.12, max(Color.r, Color.b) - Color.g);
        return saturate(Color * lerp(float3(1.05, 1.15, 0.40), float3(1.55, 1.05, 1.25), petal) * Thin * 1.15);""", F3, {"Color": green, "Thin": (shape, "B")}), "", OUT.MP_SUBSURFACE_COLOR)
    output(shader(m, -600, 400, BUMPS.replace("Strength", "0.8", 1), F3, {"Shape": (shape, "RGB")}), "", OUT.MP_NORMAL)
    output(shape, "A", OUT.MP_AMBIENT_OCCLUSION)
    output(number(m, 0.48), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.32), "", OUT.MP_SPECULAR)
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
    output(number(m, 0.05), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.6), "", OUT.MP_SPECULAR)
    finish(m, f"{MATERIALS}/M_TownClear")
    return m


def bottom(pictures):
    """The sea floor: sand, weed, and the net of light that waves draw on it."""
    m = new_material(f"{MATERIALS}/M_SeaFloor")
    where, time = node(m, unreal.MaterialExpressionWorldPosition, -1400, 200), node(m, unreal.MaterialExpressionTime, -1400, 350)
    up = node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 500)
    at = shader(m, -1200, 100, "return Where.xy / 400;", F2, {"Where": where})
    far = shader(m, -1200, 300, "return Where.xy / 2900;", F2, {"Where": where})
    look, weed = sample(m, "Look", pictures["T_Sand"], at, 0), sample(m, "Weed", pictures["T_PlasterShape"], far, 300, raw=True)
    nets = []
    for i, (size, way) in enumerate(((430, "0.025, 0.015"), (330, "-0.020, 0.028"))):
        drift = shader(m, -1200, 700 + i * 150, f"return (Where.xy + Where.z * float2(1.4, 1.35)) / {size} + Seconds * float2({way});", F2, {"Where": where, "Seconds": time})
        nets.append(sample(m, "Waves", pictures["T_WavesShape"], drift, 700 + i * 250, raw=True))
    output(shader(m, -600, 0, """
        float3 c = lerp(Look * 1.10, float3(0.05, 0.085, 0.035) * (0.5 + Look.g), smoothstep(0.50, 0.60, Weed + (Look.g - 0.4) * 0.2 + (1 - Up.z) * 0.5));
        // Waves gather the light into a net of thin lines. Two nets slide over each other, brightest where they cross.
        float net = One.z * One.z * 0.55 + Two.z * Two.z * 0.45 + One.z * Two.z * 0.9;
        return saturate(c * (0.80 + 1.3 * net * saturate(Up.z)));""", F3, {"Look": (look, "RGB"), "Weed": (weed, "B"), "Up": up, "One": (nets[0], "RGB"), "Two": (nets[1], "RGB")}), "", OUT.MP_BASE_COLOR)
    output(number(m, 0.95), "", OUT.MP_ROUGHNESS)
    finish(m, f"{MATERIALS}/M_SeaFloor")
    return m


def sea(pictures):
    """Unreal's water in one layer: the bottom shows where it is shallow, and light turns green and then blue on its way down.
    On top of that a swell that really moves, ripples in four directions, sparks of sunlight, and foam around whatever stands in it."""
    m = new_material(f"{MATERIALS}/M_Sea")
    onward = number(m, 0.25, -400, 1150)
    water = node(m, unreal.MaterialExpressionSingleLayerWaterMaterialOutput, -100, 800)
    link(onward, "", water, "PhaseG")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)  # needs that node, and what looks down to the bottom needs this
    m.set_editor_property("tangent_space_normal", False)  # the ripples are worked out in the world's directions
    still = node(m, unreal.MaterialExpressionWorldPosition, -1900, 200, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    where, time, far = node(m, unreal.MaterialExpressionWorldPosition, -1900, 50), node(m, unreal.MaterialExpressionTime, -1900, 350), node(m, unreal.MaterialExpressionPixelDepth, -1900, 500)
    eye, light = node(m, unreal.MaterialExpressionCameraVectorWS, -1900, 650), sun(m, -1900, 800)
    move = swell(m, still, time, -1000, -900)
    output(move, "", OUT.MP_WORLD_POSITION_OFFSET)
    # Turquoise by the quay, cobalt further out.
    link(shader(m, -400, 1000, "return lerp(float3(0.0080, 0.00075, 0.00050), float3(0.0085, 0.0026, 0.00060), smoothstep(-2200, -9500, Where.x));", F3, {"Where": still}), "", water, "AbsorptionCoefficients")
    wave = slopes(m, still, time, far, -1000, -600)
    layers = []
    for i, (size, way) in enumerate(((1200, "0.020, 0.012"), (430, "-0.022, 0.050"), (5300, "0.006, -0.004"), (150, "0.11, -0.07"))):
        at = shader(m, -1600, 200 + i * 150, f"return Where.xy / {size} + Seconds * float2({way});", F2, {"Where": still, "Seconds": time})
        layers.append(sample(m, "Waves", pictures["T_WavesShape"], at, 200 + i * 250, raw=True, x=-1250))
    names = {name: (layer, "RGB") for name, layer in zip(("One", "Two", "Three", "Four"), layers)}
    ripple = shader(m, -700, 300, """
        float calm = saturate(9000 / (Far + 1500)) * 0.85 + 0.15;                      // far away the ripples are smaller than a pixel
        // Gusts: here the wind ruffles the water, there it leaves it smooth. The wide layer says where, so no two places are alike.
        float gust = 0.55 + 0.9 * smoothstep(0.35, 0.65, Three.x * 0.6 + One.y * 0.4);
        float2 p = ((One.xy * 2 - 1) * 0.95 + (Two.xy * 2 - 1) * 0.70 + (Four.xy * 2 - 1) * 0.48 * saturate(2400 / Far)) * calm * gust + (Three.xy * 2 - 1) * 0.6;
        float3 up = normalize(float3(p * Ripple - Wave.xy, 1 - Wave.z * 0.5));
        // A steep ripple would mirror what lies under the water, or nothing but the horizon. Tilt it back towards what flat water mirrors.
        float3 seen = reflect(-Eye, up);
        seen.z = max(seen.z, 0.03 + 0.55 * Eye.z);
        return Eye.z > 0 ? normalize(normalize(seen) + Eye) : up;""", F3, {**names, "Far": far, "Eye": eye, "Wave": wave, "Ripple": value(m, "Ripple", 0.72, -1000, 100)})
    output(ripple, "", OUT.MP_NORMAL)

    # Foam: where the water is shallow, and around anything solid nearby, in bands that come and go. A little on the sharpest crests.
    deep = node(m, unreal.MaterialExpressionSceneDepthWithoutWater, -1250, 1300, fallback_depth=100000.0)
    near = node(m, unreal.MaterialExpressionDistanceToNearestSurface, -1250, 1450)
    link(where, "", near, "World Position")
    # A net of bubbles, pulled along by the ripples. Red is the net, green its bubbles, blue where there is much of it.
    foam_at = shader(m, -1600, 1950, "return (Where.xy + (One.xy - 0.5) * 60) / 420 + Seconds * float2(0.012, 0.007);", F2, {"Where": where, "Seconds": time, "One": names["One"]})
    lace = sample(m, "Lace", pictures["T_Foam"], foam_at, 1950, raw=False, x=-1250)
    foam = shader(m, -700, 1200, """
        float below = max(Floor - Far, 0) * abs(Eye.z);                                // straight down
        float lace = saturate(0.10 + Lace.r * 1.15) * (0.45 + 0.75 * Lace.b);
        float tail = saturate(Wave.z * 1.6 + 0.35);                                    // foam stays behind on the backs of waves
        float swash = 0.5 + 0.5 * sin(Seconds * 1.1 + Where.y * 0.006 + Where.x * 0.004);
        float shore = saturate(1 - below / lerp(24, 62, swash));
        float touch = saturate(1 - Near / lerp(26, 95, swash)) * saturate(1 - Far / 14000);
        float band = smoothstep(0.45, 0.95, sin(Near * 0.055 - Seconds * 1.5 + Three.z * 5)) * saturate(1 - Near / 190) * 0.8 * saturate(1 - Far / 6000);
        float edge = max(shore * shore, touch * touch);
        float crest = smoothstep(0.24, 0.50, Wave.z + (Lace.b - 0.5) * 0.30) * lerp(0.75, 1, saturate((-2600 - Where.x) / 4000));
        float torn = crest * smoothstep(0.25, 0.75, Lace.r + Lace.g * 0.4) + 0.30 * tail * smoothstep(0.55, 0.9, Lace.r) * smoothstep(0.55, 0.75, Lace.b);
        return saturate(edge * 1.5 * lace + edge * edge * 0.35 * Lace.g + band * lace + torn) * Foam;""", F1,
                  {"Floor": deep, "Far": far, "Near": near, "Eye": eye, "Seconds": time, "Where": where, "Wave": wave, "Foam": value(m, "Foam", 1.0, -1000, 1500), "Lace": (lace, "RGB"), **names})
    output(shader(m, -400, 0, "return float3(0.92, 0.95, 0.95) * Foam;", F3, {"Foam": foam}), "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 600, "return lerp(lerp(0.02, 0.08, saturate(Far / 30000)), 0.75, Foam);", F1, {"Foam": foam, "Far": far}), "", OUT.MP_ROUGHNESS)
    # Water seen at a slant mirrors nearly everything, and by the horizon that is pale haze. Here it keeps more of its own color.
    # Under 0.25 Unreal mirrors less at a slant as well: four times this number.
    output(shader(m, -400, 700, "return lerp(0.36, 0.105, smoothstep(0.35, 0.95, 1 - saturate(dot(Eye, Up))));", F1, {"Eye": eye, "Up": ripple}), "", OUT.MP_SPECULAR)
    output(foam, "", OUT.MP_OPACITY)
    # The road of light under the sun. Every ripple that happens to stand right is a small mirror, so it is made of single sparks. They sit in
    # a net that gets wider with the distance, and longer the flatter one looks, so each stays a few pixels large. The sun counts as lower
    # than it stands in the sky: then its road reaches the horizon. Red and green say how far a ripple is from standing right, blue is the road.
    road = shader(m, -700, 200, """
        float2 way = normalize(Sun.xy + 1e-5);
        float3 low = normalize(float3(way, Lower * Sun.z / max(length(Sun.xy), 0.1))), half_ = normalize(Eye + low);
        float2 need = half_.xy / max(half_.z, 0.05), have = Up.xy / max(Up.z, 0.2);
        need = float2(dot(need, way), dot(need, float2(-way.y, way.x)));               // along the road, and across it
        have = float2(dot(have, way), dot(have, float2(-way.y, way.x)));
        float2 off = (need - have * 0.8) / float2(0.30, 0.17);
        return float3(need - have * 0.8, exp(-dot(off, off) * 0.5));""", F3, {"Up": ripple, "Eye": eye, "Sun": light, "Lower": value(m, "Lower", 0.66, -1000, 0)})
    output(shader(m, -400, 200, """
        float2 way = normalize(Sun.xy + 1e-5), p = float2(dot(Where.xy, way), dot(Where.xy, float2(-way.y, way.x)));
        float level = log2(max(Far, 150) / 420), longer = exp2(round(log2(1 / max(Eye.z, 0.03)))), sparks = 0;
        for (int i = 0; i < 2; ++i)
        {
            float wide = 4.6 * exp2(floor(level) + i), share = i ? frac(level) : 1 - frac(level);
            float2 at = p / float2(wide * longer, wide), cell = floor(at);
            float3 own = frac(sin(float3(dot(cell, float2(127.1, 311.7)), dot(cell, float2(269.5, 183.3)), dot(cell, float2(419.2, 371.9)))) * 43758.5453);
            float2 turn = (own.xy + frac(own.yx * 7.13) - 1) * float2(0.42, 0.30) + 0.09 * sin(Seconds * (1.6 + 3.4 * own.z) + own.xy * 6.28);
            float2 miss = (Road.xy - turn) / 0.055, q = abs(at - cell - 0.5 - (own.yz - 0.5) * 0.2);
            // Most are a dot. The brightest are stars with four points.
            float star = step(0.72, own.x) * max(smoothstep(0.055, 0.0, q.x) * smoothstep(0.40, 0.05, q.y), smoothstep(0.055, 0.0, q.y) * smoothstep(0.40, 0.05, q.x));
            float spot = max(smoothstep(0.30, 0.06, length(q)), star * 1.5);
            sparks += exp(-dot(miss, miss) * 0.5) * spot * share * (0.4 + 1.6 * own.z);
        }
        float3 gold = float3(1.0, 0.50, 0.08), white = float3(1.0, 0.86, 0.55);
        return (gold * Road.z * Road.z * Sheen + white * (sparks * Glitter + 5 * pow(Road.z, 8))) * (1 - 0.8 * Foam) * smoothstep(0.02, 0.2, Sun.z);""", F3,
                  {"Road": road, "Eye": eye, "Sun": light, "Far": far, "Foam": foam, "Where": where, "Seconds": time, "Glitter": value(m, "Glitter", 220.0, -700, 100), "Sheen": value(m, "Sheen", 1.9, -700, 0)}), "", OUT.MP_EMISSIVE_COLOR)

    # What light does under the surface: more of it comes back out of thin crests that stand against the sun, and shafts lean away from it.
    shaft_at = shader(m, -1600, 1700, """
        float3 down = float3(Where.xy, 0) - Eye * (110 / max(Eye.z, 0.18));             // where one looks through, 110 cm down
        return (down.xy + Sun.xy / max(Sun.z, 0.2) * 110) / 700 + Seconds * float2(0.013, 0.010);""", F2, {"Where": where, "Eye": eye, "Sun": light, "Seconds": time})
    shaft = sample(m, "Waves", pictures["T_WavesShape"], shaft_at, 1700, raw=True, x=-1250)
    link(shader(m, -400, 800, """
        float thin = saturate(Rise.z / 9) * (0.35 + 0.65 * pow(saturate(0.5 - 0.5 * dot(Eye, Sun)), 3));
        float ray = pow(saturate(1 - length(Shaft.xy * 2 - 1) * 1.5), 2);
        float3 own = lerp(float3(0.00006, 0.00150, 0.00142), float3(0.00005, 0.00105, 0.00230), smoothstep(-2200, -9500, Where.x));
        // Gold on bright turquoise would add up to white. So the water between the sparks is dark, as an eye sees it that looks towards the sun.
        return own * (lerp(1, 0.16, saturate(Road.z * 1.4)) * (1 + 2.6 * thin * float3(0.6, 1.25, 1.0) + 0.9 * ray) + 9 * Foam);""", F3, {"Foam": foam, "Road": road, "Where": where, "Rise": move, "Eye": eye, "Sun": light, "Shaft": (shaft, "RGB")}), "", water, "ScatteringCoefficients")
    finish(m, f"{MATERIALS}/M_Sea")
    return m


def textures(names=()):
    made = {}
    for file in sorted(glob.glob(os.path.join(FROM, "T_*.png"))):
        name = os.path.splitext(os.path.basename(file))[0]
        if name == "T_Waves" or names and name not in names:
            continue                                                  # The sea only needs the shape of its waves.
        if name == "T_Vivid":                                         # not a surface but the colors of the whole picture, see make_vivid.py
            made[name] = liman_import.texture(file, f"{MATERIALS}/{name}", False, unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP, lod_group=unreal.TextureGroup.TEXTUREGROUP_COLOR_LOOKUP_TABLE,
                                              mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, never_stream=True)
            continue
        if name.endswith("Who"):                                      # numbers, not colors: compressed, a stone would not know where its middle is
            made[name] = liman_import.texture(file, f"{MATERIALS}/{name}", False, unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP, never_stream=True)
            continue
        more = dict(never_stream=True)                                # Unreal cannot tell how large the materials draw them, and would bring blurry ones.
        if name == "T_Leaves":                                        # Leaves far away keep covering as much as they do close by.
            more.update(do_scale_mips_for_alpha_coverage=True, alpha_coverage_thresholds=unreal.Vector4(0, 0, 0, 0.38))
        if name == "T_NetShape":
            more.update(do_scale_mips_for_alpha_coverage=True, alpha_coverage_thresholds=unreal.Vector4(0, 0, 0.33, 0))
        made[name] = liman_import.texture(file, f"{MATERIALS}/{name}", not name.endswith("Shape"), **more)
    return made


def sky():
    """Two layers of clouds. Unreal's own cloud material makes the low ones, with more wind and finer edges. High above them ice clouds drift, thin and
    drawn out by the wind: a dome that looks where one looks."""
    made = liman_import.variant(f"{MATERIALS}/MI_Clouds", unreal.load_asset("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst"),
                                numbers=dict(Cloud_GlobalCoverage=-0.10, Cloud_GlobalDensity=0.014),
                                colors=dict(Layout_WindControls=unreal.LinearColor(1.0, 0.7, 0.5, 2.6), Noise_Strength=unreal.LinearColor(0.80, 0.10, 0.03, 2.5)))
    unreal.MaterialEditingLibrary.set_material_instance_static_switch_parameter_value(made, "UseNoise3", True)
    unreal.MaterialEditingLibrary.update_material_instance(made)
    liman_assets.save(made, f"{MATERIALS}/MI_Clouds")

    m = new_material(f"{MATERIALS}/M_HighClouds")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("use_translucency_vertex_fog", False)
    eye, time, light = node(m, unreal.MaterialExpressionCameraVectorWS, -900, 0), node(m, unreal.MaterialExpressionTime, -900, 150), sun(m, -900, 300)
    output(shader(m, -400, 0, "return lerp(float3(1.0, 0.98, 0.96) * 1.15, float3(1.0, 0.86, 0.66) * 2.2, pow(saturate(dot(-Eye, Sun)), 6));", F3, {"Eye": eye, "Sun": light}), "", OUT.MP_EMISSIVE_COLOR)
    output(shader(m, -400, 300, """
        struct Noise
        {
            float dice(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
            float soft(float2 p)
            {
                float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
                return lerp(lerp(dice(i), dice(i + float2(1, 0)), f.x), lerp(dice(i + float2(0, 1)), dice(i + 1), f.x), f.y);
            }
            float clouds(float2 p)
            {
                float sum = 0, much = 0.5;
                for (int i = 0; i < 5; ++i) { sum += much * soft(p); p = float2(p.x * 1.6 - p.y * 1.2, p.x * 1.2 + p.y * 1.6) + 7.3; much *= 0.5; }
                return sum;
            }
        } noise;
        float up = -Eye.z;
        float2 p = -Eye.xy / max(up + 0.10, 0.05) * 1.3 + Seconds * float2(0.0042, 0.0026);
        float2 bent = p + 0.55 * float2(noise.soft(p * 0.9 + 3.1), noise.soft(p * 0.9 + 17.7));
        float2 along = float2(dot(bent, float2(0.85, 0.53)), dot(bent, float2(-0.53, 0.85)));
        float veil = noise.clouds(along * float2(0.7, 3.4)), where = noise.clouds(p * 0.55 + 40);
        return 0.55 * smoothstep(0.38, 0.80, veil) * smoothstep(0.36, 0.62, where) * smoothstep(0.03, 0.22, up);""", F1, {"Eye": eye, "Seconds": time}), "", OUT.MP_OPACITY)
    finish(m, f"{MATERIALS}/M_HighClouds")


def materials(pictures):
    sky()
    parents = dict(surface=surface(pictures), paint=paint(pictures), plaster=plaster(pictures), ground=ground(pictures), plain=plain(), glass=glass(), leaf=leaves(pictures), net=net(pictures), clear=clear(pictures), cloth=surface(pictures, thin=True), sea=sea(pictures), floor=bottom(pictures))
    variant = lambda name, parent, **more: liman_import.variant(f"{MATERIALS}/MI_{name}", parents[parent], **more)
    variant("Sea", "sea")
    variant("SeaFloor", "floor")
    for slot, (name, wide, high) in PICTURES.items():
        both, size = dict(Look=pictures[f"T_{name}"], Shape=pictures[f"T_{name}Shape"]), dict(Size=unreal.LinearColor(wide, high, 0, 0))
        if slot in WORN:
            if slot in SHINE:
                size["Shine"] = unreal.LinearColor(*SHINE[slot])
            variant(slot, "cloth" if slot == "Cloth" else "surface", textures=both, colors=size, numbers=dict(WORN[slot], Eaten=float(slot == "Clay")))
        elif slot not in ("Ground",):
            variant(slot, {"Plaster": "plaster", "Paint": "paint", "Leaf": "leaf", "Net": "net"}[slot])
    for slot, name, size, kind in (("Ground", "Slabs", 320, 0), ("GroundSetts", "Setts", 240, 1), ("GroundTerrace", "Setts", 240, 2)):
        variant(slot, "ground", textures=dict(Look=pictures[f"T_{name}"], Shape=pictures[f"T_{name}Shape"], Who=pictures[f"T_{name}Who"]), colors=dict(Size=unreal.LinearColor(size, size, 0, 0)), numbers=dict(Kind=float(kind)))
    for slot, (rough, metal) in PLAIN.items():
        if slot in ("Sea", "SeaFloor"):
            continue
        if slot in CLEAR:
            solid, ripples, hue = {"ClearGlass": (0.10, 0.0, (0.85, 0.9, 0.9)), "Water": (0.22, 1.0, (0.10, 0.30, 0.30)), "Fall": (0.30, 0.6, (0.75, 0.85, 0.88))}[slot]
            variant(slot, "clear", numbers=dict(Solid=solid, Ripples=ripples), colors=dict(Hue=unreal.LinearColor(*hue, 1)))
        elif slot == "Glass":
            variant(slot, "glass")
        else:
            variant(slot, "plain", numbers=dict(Rough=rough, Metal=metal, Glow={"Glow": 7.0, "Tea": 0.45}.get(slot, 0.0)))


# Built of large flat parts. Nanite thins a flat surface for free, and drags parts and patches out of shape with it.
PAINTED_FLAT = ("ChessTable", "LighthouseTower", "Mountain", "Footbridge", "Beach", "Meadow", "HangGlider", "Feather", "Gull", "GullWing", "Towel", "Tram", "OpenHouse", "ClubRoom", "CarWheel", "CarHelm", "Outboard", "TrafficCar", "TrafficHatch", "TrafficTaxi", "TrafficVan", "TrafficTruck", "TrafficTanker", "TrafficBus", "TrafficMoped", "Highway", "CityLow", "CityMid", "CityTall")


def piece(name):
    seen_through = name[3:] in SEEN_THROUGH
    solid = not seen_through and name[3:] not in PAINTED_FLAT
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
    worn = list(mesh.get_editor_property("static_materials"))
    slots = [str(slot.get_editor_property("material_slot_name")) for slot in worn]
    for slot, name_ in zip(worn, slots):
        material = unreal.load_asset(f"{MATERIALS}/MI_{name_}")
        if not material:
            raise RuntimeError(f"{name} has a part of {name_}, and there is no MI_{name_}")
        slot.set_editor_property("material_interface", material)
    mesh.set_editor_property("static_materials", worn)                # All at once: Unreal builds the whole piece again after every change.
    if seen_through != any(slot in CLEAR for slot in slots):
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
    # Paving and the mountain are as uneven to walk on as they look.
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if name.startswith(("SM_Paving", "SM_Mountain")) else unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AND_COMPLEX)
    liman_assets.save(mesh, path)
    unreal.log(f"made {path}: {mesh.get_num_triangles(0)} triangles, {len(body.get_editor_property('agg_geom').get_editor_property('convex_elems'))} hulls, {'Nanite' if solid else 'plain'}, {' '.join(slots)}")


only = os.environ.get("LIMAN_ONLY", "").split()
kinds = {"materials", "textures", "pieces"}
names = [os.path.splitext(os.path.basename(f))[0] for f in sorted(glob.glob(os.path.join(FROM, "SM_*.fbx")))]
if not only or "textures" in only:
    textures()
elif any(word.startswith("T_") for word in only):
    textures(only)
if not only or "materials" in only:
    materials({os.path.splitext(os.path.basename(f))[0]: unreal.load_asset(f"{MATERIALS}/{os.path.splitext(os.path.basename(f))[0]}") for f in glob.glob(os.path.join(FROM, "T_*.png")) if not f.endswith("T_Waves.png")})
for name in names:
    if not only or "pieces" in only or name[3:] in only:
        piece(name)
unreal.log("import_town done")
