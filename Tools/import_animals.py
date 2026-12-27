"""Brings in the animals that Tools/blender/make_animals.py made, with a Blueprint for each that says how it lives.

Run with: Tools/run-editor-script.ps1 -Script Tools/import_animals.py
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
MADE = os.path.join(ROOT, "Saved", "Blender", "Animals")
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
    mesh = liman_import.bring(os.path.join(MADE, f"{name}.fbx"), path, options)
    mesh.set_material(0, painted_material())
    liman_assets.save(mesh, path)
    return mesh


GAIT, FEAR = unreal.WildGait, unreal.WildFear
LIVES = {   # speeds in cm/s, lengths in cm
    "Rabbit": dict(gait=GAIT.HOPS, fear=FEAR.RUNS, walk_speed=45.0, run_speed=560.0, stride=34.0, roam=500.0, shy=430.0, grazes=38.0),
    "Squirrel": dict(gait=GAIT.HOPS, fear=FEAR.CLIMBS, walk_speed=60.0, run_speed=430.0, stride=30.0, roam=500.0, shy=420.0, grazes=30.0),
    "Hedgehog": dict(gait=GAIT.WALKS, fear=FEAR.ROLLS_UP, walk_speed=16.0, run_speed=30.0, stride=9.0, roam=350.0, shy=150.0, grazes=14.0),
    "Tortoise": dict(gait=GAIT.WALKS, fear=FEAR.ROLLS_UP, walk_speed=7.0, run_speed=8.0, stride=12.0, roam=300.0, shy=110.0, grazes=22.0),
    "Fox": dict(gait=GAIT.WALKS, fear=FEAR.RUNS, walk_speed=95.0, run_speed=620.0, stride=66.0, roam=1500.0, shy=700.0, grazes=30.0),
    "Deer": dict(gait=GAIT.WALKS, fear=FEAR.RUNS, walk_speed=80.0, run_speed=820.0, stride=125.0, roam=1100.0, shy=950.0, grazes=92.0),
}
with open(os.path.join(MADE, "places.txt"), encoding="ascii") as file:
    for line in file:
        name, *numbers = line.split()
        head, front, hind, tail = (unreal.Vector(*map(float, numbers[i:i + 3])) for i in (0, 3, 6, 9))
        parts = {"body_mesh": part(f"SM_{name}Body"), "head_mesh": part(f"SM_{name}Head"), "front_leg_mesh": part(f"SM_{name}FrontLeg"), "hind_leg_mesh": part(f"SM_{name}HindLeg")}
        for key, piece in (("tail_mesh", f"SM_{name}Tail"), ("curled_mesh", f"SM_{name}Curled")):
            if os.path.exists(os.path.join(MADE, f"{piece}.fbx")):
                parts[key] = part(piece)
        own = {**parts, "head_at": head, "front_leg_at": front, "hind_leg_at": hind, "tail_at": tail, **LIVES[name]}
        liman_assets.blueprint(f"{FOLDER}/BP_{name}", unreal.WildAnimal, {}, own)
        if name == "Deer":
            liman_assets.blueprint(f"{FOLDER}/BP_Buck", unreal.WildAnimal, {}, {**own, "head_mesh": part("SM_BuckHead")})
liman_assets.blueprint(f"{FOLDER}/BP_Butterflies", unreal.Butterflies, {}, {"wings": [part(f"SM_Butterfly{color}") for color in ("Orange", "White", "Blue")]})
unreal.log("import_animals done")
