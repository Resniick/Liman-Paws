"""Brings what Tools/blender/paint_map.py painted into the game: the map, the cat to put on it, and the paper of the book.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_map.py, and build_harbor.py after it the first time.
"""
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import liman_assets

FROM = os.path.normpath(os.path.join(HERE, "..", "Saved", "Blender", "Map"))
FOLDER = "/Game/UI"

for file, name in (("HarborMap", "T_HarborMap"), ("MapCat", "T_MapCat"), ("BookPaper", "T_BookPaper")):
    path = f"{FOLDER}/{name}"
    liman_assets.clear_for(path)
    task = unreal.AssetImportTask()
    # Unreal's other importer writes this computer's folders into the file, so ask for this one.
    for key, value in dict(filename=os.path.join(FROM, f"{file}.png"), destination_path=FOLDER, destination_name=name,
                           automated=True, replace_existing=True, save=False, factory=unreal.TextureFactory()).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.load_asset(path)
    if not made:
        raise RuntimeError(f"{file}.png was not imported. Run Tools/run-blender.ps1 Tools/blender/paint_map.py first.")
    made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    made.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN4)  # Shown at half its size on most screens.
    made.set_editor_property("never_stream", True)
    liman_assets.save(made, path)
unreal.log("make_map done")
