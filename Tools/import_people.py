"""Brings the people that Tools/blender/make_people.py made into the game, and dresses them: skin, clothes, eyes and hair.

Run with: Tools/run-editor-script.ps1 -Script Tools/import_people.py
With LIMAN_ONLY=clothes (which also dresses those who work in the city) or LIMAN_ONLY=skin in the environment, only that material is made anew. With names in it, such as
LIMAN_ONLY="Ayse Kemal", only the meshes and hair of these people are: their textures, materials and skeleton stay.
"""
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path += [HERE, os.path.join(HERE, "blender")]
import liman_assets
import liman_import
from liman_material import OUT, finish, link, new_material, node, number, output, picture, shader
from liman_mesh import rgb
from person_looks import LOOKS

FROM = os.path.normpath(os.path.join(HERE, "..", "Saved", "Blender", "People"))
FOLDER = "/Game/NPC"
F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
HAIR = {"Elif": 0.034, "Zeynep": 0.036, "Deniz": 0.032}  # width in cm, thicker where few hairs have to cover much


def texture(name, colors=True):
    return liman_import.texture(os.path.join(FROM, f"{name}.png"), f"{FOLDER}/{name}", colors)


def value(m, name, default, x=-900, y=0):
    kind = unreal.MaterialExpressionVectorParameter if isinstance(default, unreal.LinearColor) else unreal.MaterialExpressionScalarParameter
    return node(m, kind, x, y, parameter_name=name, default_value=default)


FLAT = """
    float2 p = Shape.xy * 2 - 1;
    return float3(p, sqrt(saturate(1 - dot(p, p))));"""
BUMPS = """
    float2 p = Shape.xy * 2 - 1;
    p += (Detail.xy * 2 - 1) * Strength;
    return normalize(float3(p, sqrt(saturate(1 - dot(p, p))) + 0.001));"""


def skin_material(skin, shape):
    """Light goes a little way into skin and comes out redder. The mask leaves hair and lashes out of that."""
    profile_path = f"{FOLDER}/SSP_Skin"
    liman_assets.clear_for(profile_path)
    profile = unreal.AssetToolsHelpers.get_asset_tools().create_asset("SSP_Skin", FOLDER, unreal.SubsurfaceProfile, unreal.SubsurfaceProfileFactory())
    light = profile.get_editor_property("settings")
    # Unreal's own values spread red light for centimeters, and take a hat for thin skin that light shines through: faces glow red in its shade.
    for name, value in dict(enable_burley=True, enable_mean_free_path=True, surface_albedo=unreal.LinearColor(0.78, 0.60, 0.52), mean_free_path_color=unreal.LinearColor(1.0, 0.58, 0.46),
                            mean_free_path_distance=0.3, extinction_scale=8.0, transmission_tint_color=unreal.LinearColor(0.2, 0.17, 0.15)).items():
        light.set_editor_property(name, value)
    profile.set_editor_property("settings", light)
    liman_assets.save(profile, profile_path)
    path = f"{FOLDER}/M_PersonSkin"
    m = new_material(path)
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
    m.set_editor_property("subsurface_profile", profile)
    color, bumps = picture(m, "Skin", skin, -900, 0), picture(m, "Shape", shape, -900, 300, raw=True)
    # The sun is low and golden, and the picture is graded towards gold as well. Without this, faces in the sun turn orange.
    output(shader(m, -400, 0, "return lerp(dot(Skin, float3(0.3, 0.6, 0.1)), Skin, 0.80) * float3(0.94, 0.97, 1.04);", F3, {"Skin": (color, "RGB")}), "", OUT.MP_BASE_COLOR)
    output(shader(m, -400, 150, "return clamp(Rough, 0.2, 0.9);", F1, {"Rough": (color, "A")}), "", OUT.MP_ROUGHNESS)
    output(shader(m, -400, 300, FLAT, F3, {"Shape": (bumps, "RGB")}), "", OUT.MP_NORMAL)
    output(bumps, "B", OUT.MP_OPACITY)
    output(shader(m, -400, 450, "return 0.42 * lerp(0.4, 1, Open);", F1, {"Open": (bumps, "A")}), "", OUT.MP_SPECULAR)
    output(shader(m, -400, 600, "return lerp(0.45, 1, saturate(Open * 1.3));", F1, {"Open": (bumps, "A")}), "", OUT.MP_AMBIENT_OCCLUSION)
    finish(m, path)
    return m


# Clothes give way to a cat that rubs against the legs under them. It comes as eight balls, along its body and tail, and the way
# from the legs to the cat. Whatever hangs in front of a ball or beyond it goes to the near side of it, and hangs freely
# again further off. Layers stay in their order, squeezed together.
PRESS = """
    float2 way = Way.xy, side = float2(-Way.y, Way.x);
    float3 thinner = -Normal * 1.5 * max(Order.y - 1, 0);      // cm, wherever something is worn over it: then no knee comes through
    if (Order.x < 0.5 && Order.y > 0.5) { thinner += Normal * Crouched; }  // What is worn outermost stands off a little where someone bends.
    if (dot(way, way) < 0.1 || Order.y < 0.5) { return thinner; }
    float3 p = LWCToFloat(Place) + thinner;
    float4 balls[8] = { float4(B0, R0), float4(B1, R1), float4(B2, R2), float4(B3, R3), float4(B4, R4), float4(B5, R5), float4(B6, R6), float4(B7, R7) };
    float limit = 1e6, top = -1e6;
    for (int i = 0; i < 8; ++i)
    {
        float3 b = balls[i].xyz;
        float r = balls[i].w, aside = max(abs(dot(p.xy - b.xy, side)) - 0.6 * r, 0), above = max(p.z - b.z - 0.6 * r, 0);
        limit = min(limit, dot(b.xy - p.xy, way) - r + 0.05 * (aside * aside + above * above));
        if (i < 5) { top = max(top, b.z + r + (i == 0 ? 7 : 1.5) - 0.06 * aside * aside); }   // The first has ears. The last three are the tail.
    }
    // A skirt hangs from the knees of someone crouching, in front of the cat: its hem rides up over the cat's back.
    float lift = max(top - p.z, 0) * 0.9 * Skirt * Crouched * smoothstep(0, 4, -limit);
    limit += lift * 0.5;
    const float squeezed = 1.6, layer = 0.5;            // cm for a layer, and between it and the next
    float beyond = max(squeezed + layer * Order.x - limit, 0);
    float push = beyond - beyond / (1 + beyond / squeezed);
    return thinner + float3(-way * push * smoothstep(5, 14, p.z - Way.z), lift);  // Shoes stand firm, and what is in them."""


def cloth_material(cloth, shape, knit, weave):
    """The painted clothes, with stitches or threads laid over them along the second set of coordinates (one unit is 10 cm)."""
    path = f"{FOLDER}/M_PersonCloth"
    m = new_material(path)
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
    m.set_editor_property("two_sided", True)  # Cloth folds over itself when someone crouches. One would look through the fold.
    color, bumps = picture(m, "Cloth", cloth, -1300, 0), picture(m, "Shape", shape, -1300, 300, raw=True)

    def pattern(name, picture_, repeats, y):
        at = node(m, unreal.MaterialExpressionTextureCoordinate, -1600, y, coordinate_index=1, u_tiling=repeats, v_tiling=repeats)
        made = picture(m, name, picture_, -1300, y, raw=True)
        link(at, "", made, "Coordinates")
        return made
    wool, cotton = pattern("Knit", knit, 3.2, 600), pattern("Weave", weave, 7.0, 900)
    suit = value(m, "Suit", unreal.LinearColor(0, 0, 0, 0), -1300, -200)
    kinds = {"Kind": (bumps, "B"), "Wool": (wool, "RGB"), "Cotton": (cotton, "RGB")}
    detail = shader(m, -900, 500, "return lerp(Cotton, Wool, saturate(Kind * 2 - 1));", F3, kinds)
    amount = shader(m, -900, 700, "return saturate(Kind * 2) * lerp(0.35, 0.6, saturate(Kind * 2 - 1));", F1, {"Kind": (bumps, "B")})
    output(shader(m, -500, 0, """
        float woven = saturate(Kind * 2), wool = saturate(Kind * 2 - 1);
        float thread = lerp(1, lerp(0.86 + 0.2 * Detail.z, 0.55 + 0.62 * Detail.z, wool), woven);
        // In a suit all cloth is of one color, but for white shirts. Shoes, hats and buttons are not woven.
        float light = dot(Color, float3(0.3, 0.59, 0.11));
        float3 c = lerp(Color, Suit * (0.8 + 0.5 * light), Wears * step(0.04, Kind) * smoothstep(0.62, 0.5, light));
        return saturate(c * thread);""", F3, {"Color": (color, "RGB"), "Detail": detail, "Kind": (bumps, "B"), "Suit": (suit, "RGB"), "Wears": (suit, "A")}), "", OUT.MP_BASE_COLOR)
    output((color), "A", OUT.MP_ROUGHNESS)
    output(shader(m, -500, 300, BUMPS, F3, {"Shape": (bumps, "RGB"), "Detail": detail, "Strength": amount}), "", OUT.MP_NORMAL)
    output(shader(m, -500, 450, "return Color * 0.6 + 0.02;", F3, {"Color": (color, "RGB")}), "", OUT.MP_SUBSURFACE_COLOR)  # the fuzz at the edges
    output(shader(m, -500, 600, "return saturate(Kind * 2) * 0.55;", F1, {"Kind": (bumps, "B")}), "", OUT.MP_CUSTOM_DATA0)       # shoes and hats have none
    output(number(m, 0.35), "", OUT.MP_SPECULAR)
    output(bumps, "A", OUT.MP_AMBIENT_OCCLUSION)
    given = lambda name, first, y: node(m, unreal.MaterialExpressionVectorParameter, -1300, y, parameter_name=name, default_value=unreal.LinearColor(0, 0, 0, 0),
                                        use_custom_primitive_data=True, primitive_data_index=first)  # from UHumanPoseComponent::PressClothes
    pushed = {"Place": node(m, unreal.MaterialExpressionWorldPosition, -1300, 1200, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),
              "Normal": node(m, unreal.MaterialExpressionVertexNormalWS, -1300, 1280),
              "Order": node(m, unreal.MaterialExpressionTextureCoordinate, -1300, 1350, coordinate_index=2),  # from make_people.py
              "Way": given("Way", 32, 1500)}
    pushed["Crouched"] = (pushed["Way"], "A")
    pushed["Skirt"] = value(m, "Skirt", 0.0, y=1450)
    for i in range(8):
        ball = given(f"Ball{i}", 4 * i, 1650 + 150 * i)
        pushed.update({f"B{i}": ball, f"R{i}": (ball, "A")})
    output(shader(m, -500, 1200, PRESS, F3, pushed), "", OUT.MP_WORLD_POSITION_OFFSET)
    finish(m, path)
    return m


def eye_material():
    path = f"{FOLDER}/M_PersonEye"
    m = new_material(path)
    m.set_editor_property("used_with_skeletal_mesh", True)
    at = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    iris = value(m, "Iris", unreal.LinearColor(0.1, 0.05, 0.02, 1), y=300)
    color = shader(m, -500, 0, """
        float2 p = At * 2 - 1;
        float r = length(p), angle = atan2(p.y, p.x);
        float fibres = 0.75 + 0.25 * sin(angle * 37 + sin(angle * 9) * 2.5) * saturate(r * 9);
        float3 ring = Iris.rgb * lerp(2.4, 1.1, smoothstep(0.06, 0.15, r)) * fibres;
        ring *= lerp(1, 0.25, smoothstep(0.135, 0.162, r));                  // darker at the rim
        ring *= smoothstep(0.055, 0.066, r);                                 // the pupil
        float veins = pow(saturate(1 - abs(sin(angle * 11 + sin(r * 60) * 0.6))), 14) * smoothstep(0.2, 0.42, r);
        float3 white = lerp(float3(0.66, 0.62, 0.58), float3(0.62, 0.30, 0.25), 0.22 * veins + 0.35 * smoothstep(0.30, 0.46, abs(p.x)));
        float3 c = lerp(ring, white, smoothstep(0.155, 0.172, r));
        return c * lerp(0.35, 1.0, smoothstep(0.20, 0.02, p.y));             // in the shade of the upper lid""", F3, {"At": at, "Iris": iris})
    output(color, "", OUT.MP_BASE_COLOR)
    output(number(m, 0.07), "", OUT.MP_ROUGHNESS)
    output(shader(m, -200, 300, "return Color * 0.05;", F3, {"Color": color}), "", OUT.MP_EMISSIVE_COLOR)
    finish(m, path)
    return m


def hair_material():
    """The first number at the root of a hair says how much of the second color it has."""
    path = f"{FOLDER}/M_PersonHair"
    m = new_material(path)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_HAIR)
    m.set_editor_property("used_with_hair_strands", True)
    hair = node(m, unreal.MaterialExpressionHairAttributes, -1100, 0)
    first, second = value(m, "Hair", unreal.LinearColor(0.05, 0.03, 0.02, 1), y=300), value(m, "Grey", unreal.LinearColor(0.05, 0.03, 0.02, 1), y=500)
    tint = shader(m, -400, 0, "return saturate(lerp(Hair.rgb, Grey.rgb, Root.x) * lerp(0.7, 1.45, Seed) * lerp(0.8, 1.15, Along));", F3,
                  {"Hair": first, "Grey": second, "Root": (hair, "Root UV"), "Seed": (hair, "Seed"), "Along": (hair, "U")})
    output(tint, "", OUT.MP_BASE_COLOR)
    output(number(m, 0.42), "", OUT.MP_ROUGHNESS)
    output(number(m, 0.4), "", OUT.MP_SPECULAR)
    output(number(m, 0.8), "", OUT.MP_METALLIC)  # For hair this is how much light goes on from hair to hair.
    output(shader(m, -200, 300, "return Color * 0.18;", F3, {"Color": tint}), "", OUT.MP_EMISSIVE_COLOR)
    finish(m, path)
    return m


# Who works in the towers across the bay: whose body they have, what they are called, and the color of their suit.
WORKERS = {"Selin": ("Zeynep", "#26335c"), "Mert": ("Kemal", "#8a6a44"), "Derya": ("Elif", "#7a2038"), "Cem": ("Osman", "#2c2f38"), "Burak": ("Ihsan", "#2f4a6b")}


def workers():
    for name, (body, suit) in WORKERS.items():
        look, color = LOOKS[body], rgb(suit)
        cloth = liman_import.variant(f"{FOLDER}/MI_{name}Cloth", unreal.load_asset(f"{FOLDER}/M_PersonCloth"),
                                     textures={"Cloth": unreal.load_asset(f"{FOLDER}/T_{body}Cloth"), "Shape": unreal.load_asset(f"{FOLDER}/T_{body}ClothShape")}, colors={"Suit": unreal.LinearColor(color.r, color.g, color.b, 1)})
        size = unreal.Vector(look.size, look.size, look.size)
        liman_assets.blueprint(f"{FOLDER}/BP_{name}", unreal.HumanCharacter, {unreal.HumanPoseComponent: {
            "mesh": unreal.load_asset(f"{FOLDER}/SK_{body}"), "hair": unreal.load_asset(f"{FOLDER}/GR_{body}"), "hair_binding": unreal.load_asset(f"{FOLDER}/GB_{body}"), "clothes": cloth,
            "front": 1.0 + 4.0 * look.belly + 1.5 * look.bust, "relative_scale3d": size}})


ONLY = os.environ.get("LIMAN_ONLY", "").split()
IN_SKIRTS = ("Ayse",)
if ONLY == ["clothes"]:
    liman_assets.clear_for(f"{FOLDER}/M_PersonCloth")
    cloth_material(*(unreal.load_asset(f"{FOLDER}/{n}") for n in ("T_ElifCloth", "T_ElifClothShape", "T_Knit", "T_Weave")))
    for name in IN_SKIRTS:
        own = unreal.load_asset(f"{FOLDER}/MI_{name}Cloth")
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(own, "Skirt", 1.0)
        unreal.MaterialEditingLibrary.update_material_instance(own)
        liman_assets.save(own, f"{FOLDER}/MI_{name}Cloth")
    workers()
    unreal.log("import_people done")
    sys.exit()
if ONLY == ["skin"]:
    liman_assets.clear_for(f"{FOLDER}/M_PersonSkin")
    skin_material(unreal.load_asset(f"{FOLDER}/T_ElifSkin"), unreal.load_asset(f"{FOLDER}/T_ElifSkinShape"))
    unreal.log("import_people done")
    sys.exit()
if set(ONLY) - set(LOOKS):
    raise RuntimeError(f"Nobody is called {set(ONLY) - set(LOOKS)}")
for name in ONLY or LOOKS:
    for path in (f"BP_{name}", f"GB_{name}", f"GR_{name}", f"SK_{name}"):
        liman_assets.clear_for(f"{FOLDER}/{path}")
skeleton = None
if ONLY:
    skeleton = unreal.load_asset(f"{FOLDER}/SK_Person_Skeleton")
    materials = {}
    for n in ONLY:
        if not unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/MI_{n}Skin"):   # someone new in town: their pictures and colors
            look = LOOKS[n]
            skins, clothes, eyes, hairs = (unreal.load_asset(f"{FOLDER}/M_Person{part}") for part in ("Skin", "Cloth", "Eye", "Hair"))
            liman_import.variant(f"{FOLDER}/MI_{n}Skin", skins, textures={"Skin": texture(f"T_{n}Skin"), "Shape": texture(f"T_{n}SkinShape", False)})
            liman_import.variant(f"{FOLDER}/MI_{n}Cloth", clothes, textures={"Cloth": texture(f"T_{n}Cloth"), "Shape": texture(f"T_{n}ClothShape", False)}, numbers={"Skirt": float(n in IN_SKIRTS)})
            liman_import.variant(f"{FOLDER}/MI_{n}Eye", eyes, colors={"Iris": rgb(look.eyes)})
            liman_import.variant(f"{FOLDER}/MI_{n}Hair", hairs, colors={"Hair": rgb(look.hair), "Grey": rgb(look.grey or look.hair)})
        materials[n] = {part: unreal.load_asset(f"{FOLDER}/MI_{n}{part}") for part in ("Skin", "Cloth", "Eye", "Hair")}
else:
    liman_assets.clear_for(f"{FOLDER}/SK_Person_Skeleton")
    painted = {n: (texture(f"T_{n}Skin"), texture(f"T_{n}SkinShape", False), texture(f"T_{n}Cloth"), texture(f"T_{n}ClothShape", False)) for n in LOOKS}
    some = painted["Elif"]
    skins = skin_material(some[0], some[1])
    clothes = cloth_material(some[2], some[3], texture("T_Knit", False), texture("T_Weave", False))
    eyes, hairs = eye_material(), hair_material()
    materials = {n: {
        "Skin": liman_import.variant(f"{FOLDER}/MI_{n}Skin", skins, textures={"Skin": painted[n][0], "Shape": painted[n][1]}),
        "Cloth": liman_import.variant(f"{FOLDER}/MI_{n}Cloth", clothes, textures={"Cloth": painted[n][2], "Shape": painted[n][3]}, numbers={"Skirt": float(n in IN_SKIRTS)}),
        "Eye": liman_import.variant(f"{FOLDER}/MI_{n}Eye", eyes, colors={"Iris": rgb(look.eyes)}),
        "Hair": liman_import.variant(f"{FOLDER}/MI_{n}Hair", hairs, colors={"Hair": rgb(look.hair), "Grey": rgb(look.grey or look.hair)})} for n, look in LOOKS.items()}
for name in ONLY or LOOKS:
    look = LOOKS[name]
    mesh = liman_import.skinned(os.path.join(FROM, f"SK_{name}.fbx"), f"{FOLDER}/SK_{name}", {part: materials[name][part] for part in ("Skin", "Cloth", "Eye")}, skeleton)
    if not skeleton:
        skeleton = mesh.get_editor_property("skeleton")
        if not unreal.EditorAssetLibrary.rename_loaded_asset(skeleton, f"{FOLDER}/SK_Person_Skeleton"):
            raise RuntimeError("The skeleton kept the name of one person")
        liman_assets.save(skeleton, f"{FOLDER}/SK_Person_Skeleton")
    if not unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).regenerate_lod(mesh, 4, False, False):
        raise RuntimeError(f"No simpler versions of {name} for far away")
    liman_assets.save(mesh, f"{FOLDER}/SK_{name}")
    grown, binding = liman_import.grow(os.path.join(FROM, f"{name}Hair.bin"), FOLDER, name, mesh, materials[name]["Hair"], HAIR.get(name, 0.03))
    size = unreal.Vector(look.size, look.size, look.size)
    liman_assets.blueprint(f"{FOLDER}/BP_{name}", unreal.HumanCharacter, {unreal.HumanPoseComponent: {
        "mesh": mesh, "hair": grown, "hair_binding": binding, "front": 1.0 + 4.0 * look.belly + 1.5 * look.bust, "relative_scale3d": size}})
workers()
unreal.log("import_people done")
