"""Brings the cats that Tools/blender/make_cat.py made into the game, and dresses them: coat, eyes, whiskers and fur.
There is one body. Kaptan wears another coat and a scarf, and keeps one eye shut.

Run with: Tools/run-editor-script.ps1 -Script Tools/import_cat.py
"""
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import liman_assets
import liman_import
from liman_material import OUT, finish, link, new_material, node, number, output, picture, shader

FROM = os.path.normpath(os.path.join(HERE, "..", "Saved", "Blender", "Cat"))
FOLDER = "/Game/Cat"
F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


def coat_material(coat, bumps):
    """Under the fur, and on its own when the picked quality leaves the hairs out."""
    path = f"{FOLDER}/M_CatCoat"
    m = new_material(path)
    m.set_editor_property("used_with_skeletal_mesh", True)
    color = picture(m, "Coat", coat, -700, 0)
    output(color, "RGB", OUT.MP_BASE_COLOR)
    output(picture(m, "Bumps", bumps, -700, 300, plain=True), "RGB", OUT.MP_NORMAL)
    # Bare skin shines a little: the nose is damp. Fur does not.
    rough = shader(m, -350, 200, "return lerp(0.42, 0.85, Furry);", F1, {"Furry": (color, "A")})
    output(rough, "", OUT.MP_ROUGHNESS)
    output(number(m, 0.3), "", OUT.MP_SPECULAR)
    finish(m, path)
    return m


def fur_material(coat):
    """Each hair takes the coat's color at its root. Along the hair it changes, as on a real tabby: dark at the skin,

    then a light band, and on many hairs a dark tip. White fur has no dark tips.
    """
    path = f"{FOLDER}/M_CatFur"
    m = new_material(path)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_HAIR)
    m.set_editor_property("used_with_hair_strands", True)
    hair = node(m, unreal.MaterialExpressionHairAttributes, -1100, 0)
    level = number(m, 1.0, -1100, 300)
    color = picture(m, "Coat", coat, -800, 0, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
    link(hair, "Root UV", color, "Coordinates")
    link(level, "", color, "Level")
    tint = shader(m, -400, 0, """
        float white = saturate((dot(Color, 0.333) - 0.35) * 4);
        float tip = 0.62 * smoothstep(0.62, 0.95, Along) * smoothstep(0.35, 0.75, Seed) * (1 - white);
        return saturate(Color * 1.3) * (0.80 + 0.32 * smoothstep(0.15, 0.45, Along) - tip) * lerp(0.86, 1.14, Seed);""", F3,
                  {"Color": (color, "RGB"), "Seed": (hair, "Seed"), "Along": (hair, "U")})
    output(tint, "", OUT.MP_BASE_COLOR)
    output(number(m, 0.5), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.35), "", OUT.MP_SPECULAR)
    output(number(m, 0.9), "", OUT.MP_METALLIC)  # For hair this is how much light goes on from hair to hair.
    # Light from the ground does not reach hairs in the shade, so they get a little of their own.
    output(shader(m, -200, 300, "return Color * 0.3;", F3, {"Color": tint}), "", OUT.MP_EMISSIVE_COLOR)
    finish(m, path)
    return m


def eye_material():
    """An iris with a slit. Wide opens the pupil: 0 in bright sun, 1 when something is about to be pounced on.

    Shut closes the eye on the left (-1) or right (1) side for good: only fur, with a line where the lids meet.
    """
    path = f"{FOLDER}/M_CatEye"
    m = new_material(path)
    m.set_editor_property("used_with_skeletal_mesh", True)
    at = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    wide = node(m, unreal.MaterialExpressionScalarParameter, -900, 150, parameter_name="Wide", default_value=0.25)
    iris = node(m, unreal.MaterialExpressionVectorParameter, -900, 300, parameter_name="Iris",
                default_value=unreal.LinearColor(0.30, 0.33, 0.16, 1))
    shut = node(m, unreal.MaterialExpressionScalarParameter, -900, 450, parameter_name="Shut", default_value=0.0)
    side = node(m, unreal.MaterialExpressionVertexInterpolator, -900, 600)
    link(node(m, unreal.MaterialExpressionPreSkinnedPosition, -1150, 600), "", side, "")
    closed = shader(m, -700, 500, "return Shut * Place.y > 0.5 ? 1 : 0;", F1, {"Shut": shut, "Place": side})
    lid = node(m, unreal.MaterialExpressionVectorParameter, -900, 750, parameter_name="Lid",
               default_value=unreal.LinearColor(0.55, 0.42, 0.31, 1))
    color = shader(m, -500, 0, """
        float2 p = At * 2 - 1;
        if (Closed > 0.5)
        {
            float meet = abs(p.y - 0.06 + 1.2 * p.x * p.x); // the lids meet in a curve
            float hairs = 0.88 + 0.12 * sin(p.x * 90 + sin(p.y * 23) * 2);
            return lerp(float3(0.05, 0.025, 0.02), Lid.rgb * hairs, smoothstep(0.018, 0.06, meet));
        }
        float r = length(p), angle = atan2(p.y, p.x);
        float fibres = 0.86 + 0.14 * sin(angle * 61 + sin(angle * 9) * 3 + r * 20) * saturate(r * 7);
        float3 c = lerp(Iris, Iris * float3(0.45, 0.58, 0.59), smoothstep(0.05, 0.26, r)) * fibres; // yellow by the pupil, green outside
        float2 slit = lerp(float2(0.009, 0.085), float2(0.16, 0.17), Wide * Wide);
        float pupil = smoothstep(0.8, 1.15, length(p / slit));
        float shade = lerp(0.45, 1.0, smoothstep(-0.16, -0.02, p.y)); // of the upper lid
        return c * pupil * shade * (1 - 0.85 * smoothstep(0.255, 0.30, r)) + 0.003;""", F3, {"At": at, "Wide": wide, "Iris": iris, "Closed": closed, "Lid": lid})
    output(color, "", OUT.MP_BASE_COLOR)
    glow = shader(m, -200, 300, "return Color * 0.12 * (1 - Closed);", F3, {"Color": color, "Closed": closed})
    output(glow, "", OUT.MP_EMISSIVE_COLOR)
    output(shader(m, -200, 450, "return lerp(0.06, 0.85, Closed);", F1, {"Closed": closed}), "", OUT.MP_ROUGHNESS)
    finish(m, path)
    return m


def whisker_material():
    path = f"{FOLDER}/M_CatWhisker"
    m = new_material(path)
    m.set_editor_property("used_with_skeletal_mesh", True)
    output(node(m, unreal.MaterialExpressionConstant3Vector, -300, 0, constant=unreal.LinearColor(0.85, 0.83, 0.78, 1)), "", OUT.MP_BASE_COLOR)
    output(number(m, 0.35), "", OUT.MP_ROUGHNESS)
    finish(m, path)
    return m


def scarf_material():
    """Washed-out navy cotton with small dots. The flat coordinates go once around the neck, in steps of 10 cm."""
    path = f"{FOLDER}/M_KaptanScarf"
    m = new_material(path)
    at = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    color = shader(m, -500, 0, """
        float2 p = At * 7;
        p.x += 0.5 * (floor(p.y) % 2 == 0 ? 0 : 1);
        float dot_ = smoothstep(0.24, 0.17, length(frac(p) - 0.5));
        float weave = 0.9 + 0.1 * sin(At.x * 700) * sin(At.y * 700);
        float faded = 0.85 + 0.3 * saturate(0.5 + 0.5 * sin(At.x * 5 + At.y * 9));
        return lerp(float3(0.018, 0.05, 0.13) * faded, float3(0.72, 0.68, 0.58), dot_) * weave;""", F3, {"At": at})
    output(color, "", OUT.MP_BASE_COLOR)
    output(number(m, 0.9), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.2), "", OUT.MP_SPECULAR)
    finish(m, path)
    return m


def texture(name, normal=False):
    settings = {"compression": unreal.TextureCompressionSettings.TC_NORMALMAP} if normal else {}
    return liman_import.texture(os.path.join(FROM, f"{name}.png"), f"{FOLDER}/{name}", not normal, never_stream=True, **settings)  # The cat is always near.


def variant(name, parent, **values):
    return liman_import.variant(f"{FOLDER}/{name}", parent, **values)


def body(materials):
    mesh = liman_import.skinned(os.path.join(FROM, "SK_Cat.fbx"), f"{FOLDER}/SK_Cat", materials)
    skeleton = mesh.get_editor_property("skeleton")
    liman_assets.save(skeleton, skeleton.get_path_name().split(".")[0])
    liman_assets.save(mesh, f"{FOLDER}/SK_Cat")
    return mesh


for name in ("GB_Kaptan", "GR_Kaptan", "GB_Cat", "GR_Cat", "SK_Cat", "SK_Cat_Skeleton"):
    liman_assets.clear_for(f"{FOLDER}/{name}")
coat, bumps = texture("T_CatCoat"), texture("T_CatCoatNormal", normal=True)
coats, eyes, hairs = coat_material(coat, bumps), eye_material(), fur_material(coat)
mesh = body({"Coat": coats, "Eye": eyes, "Whisker": whisker_material()})


def grow(who, material):
    fur, binding = liman_import.grow(os.path.join(FROM, f"{who}Fur.bin"), FOLDER, who, mesh, material, 0.02)
    return {"fur": fur, "fur_binding": binding}


def voices(name):
    """name1, name2 and so on, as Tools/make_cat_voice.py made them."""
    found = []
    while unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/Voice/{name}{len(found) + 1}"):
        found.append(unreal.load_asset(f"{FOLDER}/Voice/{name}{len(found) + 1}"))
    return found


# The Blueprint only says what the cat looks and sounds like. How it behaves is in C++.
liman_assets.blueprint(f"{FOLDER}/BP_Cat", unreal.CatCharacter, {
    unreal.CatPoseComponent: {"mesh": mesh, **grow("Cat", hairs)},
    unreal.CatTracksComponent: {"print": unreal.load_asset("/Game/Town/SM_PawPrint")},
    unreal.CatSwimComponent: {"under_water": unreal.load_asset("/Game/Materials/M_UnderWater")},
    unreal.CatVoiceComponent: {
        "meows": voices("SW_CatMeow"), "yowls": voices("SW_CatYowl"),
        "hiss": unreal.load_asset(f"{FOLDER}/Voice/MS_CatHiss"), "purr": unreal.load_asset(f"{FOLDER}/Voice/MS_CatPurr")},
})

old_coat = texture("T_KaptanCoat")
liman_assets.blueprint(f"{FOLDER}/BP_Kaptan", unreal.MissionGiver, {
    unreal.CatPoseComponent: {
        "mesh": mesh, **grow("Kaptan", variant("MI_KaptanFur", hairs, textures={"Coat": old_coat})),
        "looks": {"Coat": variant("MI_KaptanCoat", coats, textures={"Coat": old_coat}), "Eye": variant(
            "MI_KaptanEye", eyes, numbers={"Shut": -1.0}, colors={"Lid": unreal.LinearColor(0.62, 0.45, 0.31, 1)})},
        "left_eye_shut": True,
        "collar": liman_import.solid(os.path.join(FROM, "SM_KaptanScarf.fbx"), f"{FOLDER}/SM_KaptanScarf", scarf_material())},
}, {"voice": voices("SW_KaptanMeow")[0]})
unreal.log("import_cat done")
