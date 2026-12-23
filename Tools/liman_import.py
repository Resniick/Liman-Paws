"""Bringing in what Blender made."""
import os

import unreal

import liman_assets


def bring(file, path, options=None, factory=None):
    liman_assets.clear_for(path)
    folder, name = path.rsplit("/", 1)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=file, destination_path=folder, destination_name=name, automated=True, replace_existing=True,
                           save=False, options=options, factory=factory).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.load_asset(path)
    if not made:
        raise RuntimeError(f"{os.path.basename(file)} was not imported as {path}")
    return made


def texture(file, path, colors=True, compression=unreal.TextureCompressionSettings.TC_BC7, **settings):
    made = bring(file, path, factory=unreal.TextureFactory())  # Unreal's other importer writes this computer's folders into the file.
    for key, value in dict(compression_settings=compression, srgb=colors, **settings).items():
        made.set_editor_property(key, value)
    liman_assets.save(made, path)
    return made


def _options(kind, **values):
    options = unreal.FbxImportUI()
    for key, value in dict(import_mesh=True, import_animations=False, import_materials=False, import_textures=False,
                           automated_import_should_detect_type=False, mesh_type_to_import=kind, **values).items():
        options.set_editor_property(key, value)
    return options


def solid(file, path, material):
    options = _options(unreal.FBXImportType.FBXIT_STATIC_MESH, import_as_skeletal=False)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("combine_meshes", True)
    mesh = bring(file, path, options)
    mesh.set_material(0, material)
    liman_assets.save(mesh, path)
    return mesh


def skinned(file, path, materials, skeleton=None):
    """A mesh with bones. `materials` dresses its parts by name. Not saved yet."""
    options = _options(unreal.FBXImportType.FBXIT_SKELETAL_MESH, import_as_skeletal=True, create_physics_asset=False, skeleton=skeleton)
    mesh = bring(file, path, options)
    dressed = []
    for slot in mesh.get_editor_property("materials"):
        name = slot.get_editor_property("material_slot_name")
        if str(name) not in materials:
            raise RuntimeError(f"{path} has a part called {name}, and nothing to dress it in")
        dressed.append(unreal.SkeletalMaterial(material_interface=materials[str(name)], material_slot_name=name))
    mesh.set_editor_property("materials", dressed)
    if any(slot.get_editor_property("material_interface") not in materials.values() for slot in mesh.get_editor_property("materials")):
        raise RuntimeError(f"{path} did not keep its materials")
    return mesh


def grow(file, folder, name, mesh, material, width):
    """Hairs, tied to a mesh so they follow it. Width is in cm."""
    hairs = unreal.LimanFurLibrary.make_fur(file, f"{folder}/GR_{name}", material, width)
    if not hairs:
        raise RuntimeError(f"No hairs for {name}")
    liman_assets.save(hairs, f"{folder}/GR_{name}")
    binding = unreal.LimanFurLibrary.bind_fur(hairs, mesh, f"{folder}/GB_{name}")
    if not binding:
        raise RuntimeError(f"The hairs could not be tied to {name}")
    liman_assets.save(binding, f"{folder}/GB_{name}")
    return hairs, binding


def variant(path, parent, textures=None, numbers=None, colors=None):
    """The same material with other values."""
    liman_assets.clear_for(path)
    folder, name = path.rsplit("/", 1)
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    lib = unreal.MaterialEditingLibrary
    lib.set_material_instance_parent(made, parent)
    for put, values in ((lib.set_material_instance_texture_parameter_value, textures), (lib.set_material_instance_scalar_parameter_value, numbers),
                        (lib.set_material_instance_vector_parameter_value, colors)):
        for key, value in (values or {}).items():
            put(made, key, value)
    lib.update_material_instance(made)
    liman_assets.save(made, path)
    return made
