"""Shared by the scripts in this folder that make assets."""
import os

import unreal


def clear_for(path, extension=".uasset"):
    """Removes the previous version of an asset, so a script can be run again.

    Unreal refuses to delete an asset that is loaded and in use, and loading a sound is enough to put it in use. So
    the file is removed without loading it. Assets that refer to it do so by name, and find the new one.
    """
    if unreal.find_object(None, path) or unreal.find_package(path):
        raise RuntimeError(f"{path} is already loaded. Make it before anything that uses it.")
    content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    file = os.path.join(content, *path.split("/")[2:]) + extension
    if os.path.exists(file):
        os.remove(file)
        unreal.AssetRegistryHelpers.get_asset_registry().scan_modified_asset_files([file])


def save(asset, path):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")
    unreal.log(f"made {path}")


def tag(name):
    made = unreal.GameplayTag()
    made.import_text(f'(TagName="{name}")')
    return made


def blueprint(path, parent, settings, own=None):
    """A Blueprint that only holds references. settings is {component class: {property: value}}; own is for itself."""
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        made = unreal.load_asset(path)
    else:
        folder, name = path.rsplit("/", 1)
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", parent)
        made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)
    defaults = unreal.get_default_object(made.generated_class())
    for component_class, values in settings.items():
        component = defaults.get_component_by_class(component_class)
        for name, value in values.items():
            if value is None:
                raise RuntimeError(f"{path}: nothing to put in {name}")
            component.set_editor_property(name, value)
    for name, value in (own or {}).items():
        defaults.set_editor_property(name, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(made)
    save(made, path)
    return made
