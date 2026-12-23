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
from liman_material import OUT, finish, link, new_material, node, number, output, picture, shader

FROM = os.path.normpath(os.path.join(HERE, "..", "Saved", "Blender", "Cat"))
FOLDER = "/Game/Cat"
F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


def bring(file, name, options=None, factory=None):
    path = f"{FOLDER}/{name}"
    liman_assets.clear_for(path)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=os.path.join(FROM, file), destination_path=FOLDER, destination_name=name,
                           automated=True, replace_existing=True, save=False, options=options, factory=factory).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.load_asset(path)
    if not made:
        raise RuntimeError(f"{file} was not imported as {path}")
    return made


def texture(name, normal=False):
    made = bring(f"{name}.png", name, factory=unreal.TextureFactory())  # Unreal's other importer writes this computer's folders into the file.
    made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if normal
                             else unreal.TextureCompressionSettings.TC_BC7)
    made.set_editor_property("srgb", not normal)
    made.set_editor_property("never_stream", True)  # The cat is always near.
    liman_assets.save(made, f"{FOLDER}/{name}")
    return made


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
    """Each hair takes the coat's color at its root."""
    path = f"{FOLDER}/M_CatFur"
    m = new_material(path)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_HAIR)
    m.set_editor_property("used_with_hair_strands", True)
    hair = node(m, unreal.MaterialExpressionHairAttributes, -1100, 0)
    level = number(m, 1.0, -1100, 300)
    color = picture(m, "Coat", coat, -800, 0, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
    link(hair, "Root UV", color, "Coordinates")
    link(level, "", color, "Level")
    tint = shader(m, -400, 0, "return saturate(Color * 1.3) * lerp(0.84, 1.16, Seed) * lerp(0.85, 1.1, Along);", F3,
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
                default_value=unreal.LinearColor(0.42, 0.50, 0.07, 1))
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
            float meet = abs(p.y - 0.13 + 0.9 * p.x * p.x); // the lids meet in a curve
            float hairs = 0.88 + 0.12 * sin(p.x * 90 + sin(p.y * 23) * 2);
            return lerp(float3(0.05, 0.025, 0.02), Lid.rgb * hairs, smoothstep(0.018, 0.06, meet));
        }
        float r = length(p), angle = atan2(p.y, p.x);
        float fibres = 0.78 + 0.22 * sin(angle * 41 + sin(angle * 7) * 3) * saturate(r * 4);
        float3 c = lerp(Iris * 1.25, Iris * 0.55, smoothstep(0.10, 0.40, r)) * fibres;
        c = lerp(c, Iris.grb * float3(1.1, 0.6, 0.5), 0.35 * smoothstep(0.24, 0.12, r)); // warmer by the pupil
        float2 slit = float2(lerp(0.035, 0.24, Wide), lerp(0.30, 0.27, Wide));
        float pupil = smoothstep(0.85, 1.1, length(p / slit));
        c = lerp(c, dot(c, 0.4), 0.12) * lerp(0.35, 1.0, smoothstep(-0.36, -0.02, p.y)); // in the shade of the upper lid
        return c * pupil * smoothstep(0.43, 0.37, r) + 0.004;""", F3, {"At": at, "Wide": wide, "Iris": iris, "Closed": closed, "Lid": lid})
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


def variant(name, parent, textures=None, numbers=None, colors=None):
    path = f"{FOLDER}/{name}"
    liman_assets.clear_for(path)
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(made, parent)
    for key, value in (textures or {}).items():
        unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(made, key, value)
    for key, value in (numbers or {}).items():
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(made, key, value)
    for key, value in (colors or {}).items():
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(made, key, value)
    unreal.MaterialEditingLibrary.update_material_instance(made)
    liman_assets.save(made, path)
    return made


def solid(name, material):
    options = unreal.FbxImportUI()
    for key, value in dict(import_mesh=True, import_as_skeletal=False, import_animations=False, import_materials=False,
                           import_textures=False, automated_import_should_detect_type=False,
                           mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
        options.set_editor_property(key, value)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("combine_meshes", True)
    mesh = bring(f"{name}.fbx", name, options)
    mesh.set_material(0, material)
    liman_assets.save(mesh, f"{FOLDER}/{name}")
    return mesh


def body(materials):
    options = unreal.FbxImportUI()
    for key, value in dict(import_mesh=True, import_as_skeletal=True, import_animations=False, import_materials=False,
                           import_textures=False, create_physics_asset=False, automated_import_should_detect_type=False,
                           mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH).items():
        options.set_editor_property(key, value)
    mesh = bring("SK_Cat.fbx", "SK_Cat", options)
    dressed = []
    for slot in mesh.get_editor_property("materials"):
        name = slot.get_editor_property("material_slot_name")
        if str(name) not in materials:
            raise RuntimeError(f"SK_Cat has a part called {name}, and nothing to dress it in")
        dressed.append(unreal.SkeletalMaterial(material_interface=materials[str(name)], material_slot_name=name))
    mesh.set_editor_property("materials", dressed)
    if any(slot.get_editor_property("material_interface") not in materials.values() for slot in mesh.get_editor_property("materials")):
        raise RuntimeError("SK_Cat did not keep its materials")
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
    """Fur, tied to the body."""
    fur = unreal.LimanFurLibrary.make_fur(os.path.join(FROM, f"{who}Fur.bin"), f"{FOLDER}/GR_{who}", material, 0.02)
    if not fur:
        raise RuntimeError(f"No fur for {who}")
    liman_assets.save(fur, f"{FOLDER}/GR_{who}")
    binding = unreal.LimanFurLibrary.bind_fur(fur, mesh, f"{FOLDER}/GB_{who}")
    if not binding:
        raise RuntimeError(f"The fur could not be tied to {who}")
    liman_assets.save(binding, f"{FOLDER}/GB_{who}")
    return {"fur": fur, "fur_binding": binding}



# The Blueprint only says what the cat looks and sounds like. How it behaves is in C++.
liman_assets.blueprint(f"{FOLDER}/BP_Cat", unreal.CatCharacter, {
    unreal.CatPoseComponent: {"mesh": mesh, **grow("Cat", hairs)},
    unreal.CatVoiceComponent: {
        sound.lower(): unreal.load_asset(f"{FOLDER}/Voice/MS_Cat{sound}") for sound in ("Chirp", "Yowl", "Hiss", "Purr")},
})

old_coat = texture("T_KaptanCoat")
liman_assets.blueprint(f"{FOLDER}/BP_Kaptan", unreal.MissionGiver, {
    unreal.CatPoseComponent: {
        "mesh": mesh, **grow("Kaptan", variant("MI_KaptanFur", hairs, {"Coat": old_coat})),
        "looks": {"Coat": variant("MI_KaptanCoat", coats, {"Coat": old_coat}), "Eye": variant(
            "MI_KaptanEye", eyes, numbers={"Shut": -1.0}, colors={"Lid": unreal.LinearColor(0.62, 0.45, 0.31, 1)})},
        "collar": solid("SM_KaptanScarf", scarf_material())},
}, {"voice": unreal.load_asset(f"{FOLDER}/Voice/MS_CatChirp")})
unreal.log("import_cat done")
