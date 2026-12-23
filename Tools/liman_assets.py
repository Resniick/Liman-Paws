"""Shared by the scripts in this folder that make assets."""
import os

import unreal


def clear_for(path):
    """Removes the previous version of an asset, so a script can be run again.

    Unreal refuses to delete an asset that is loaded and in use, and loading a sound is enough to put it in use. So
    the file is removed without loading it. Assets that refer to it do so by name, and find the new one.
    """
    if unreal.find_object(None, path) or unreal.find_package(path):
        raise RuntimeError(f"{path} is already loaded. Make it before anything that uses it.")
    content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    file = os.path.join(content, *path.split("/")[2:]) + ".uasset"
    if os.path.exists(file):
        os.remove(file)
        unreal.AssetRegistryHelpers.get_asset_registry().scan_modified_asset_files([file])


def save(asset, path):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")
    unreal.log(f"made {path}")
