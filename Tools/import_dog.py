"""Brings in the dog that Tools/blender/make_dog.py made, and its bark.

Run with: Tools/run-editor-script.ps1 -Script Tools/import_dog.py
"""
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import liman_assets
import liman_import
from liman_mesh import painted_material

ROOT = os.path.normpath(os.path.join(HERE, ".."))
FOLDER = "/Game/Animals"


def part(name):
    options = unreal.FbxImportUI()
    for key, value in dict(import_mesh=True, import_animations=False, import_materials=False, import_textures=False, import_as_skeletal=False,
                           automated_import_should_detect_type=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
        options.set_editor_property(key, value)
    data = options.get_editor_property("static_mesh_import_data")
    for key, value in dict(auto_generate_collision=False, combine_meshes=True, vertex_color_import_option=unreal.VertexColorImportOption.REPLACE,
                           transform_vertex_to_absolute=True).items():
        data.set_editor_property(key, value)
    path = f"{FOLDER}/{name}"
    mesh = liman_import.bring(os.path.join(ROOT, "Saved", "Blender", "Dog", f"{name}.fbx"), path, options)
    mesh.set_material(0, painted_material())
    liman_assets.save(mesh, path)
    return mesh


parts = {key: part(f"SM_Dog{key}") for key in ("Body", "Head", "FrontLeg", "HindLeg")}
sound = liman_import.bring(os.path.join(ROOT, "SourceAudio", "Dog", "bark_1.wav"), f"{FOLDER}/SW_DogBark1")
liman_assets.save(sound, f"{FOLDER}/SW_DogBark1")
liman_assets.blueprint(f"{FOLDER}/BP_Dog", unreal.Dog, {}, {
    "body_mesh": parts["Body"], "head_mesh": parts["Head"], "front_leg_mesh": parts["FrontLeg"], "hind_leg_mesh": parts["HindLeg"], "bark": sound})
unreal.log("import_dog done")
