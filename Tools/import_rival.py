"""Dresses the rival cat of the square: the cats' one body and the player's hairs, in a black and white coat of his own.

Run with: Tools/run-blender.ps1 Tools/blender/make_cat.py pasha
Then: Tools/run-editor-script.ps1 -Script Tools/import_rival.py
It uses what Tools/import_cat.py brought in.
"""
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
import liman_assets
import liman_import

FOLDER = "/Game/Cat"
FROM = os.path.normpath(os.path.join(HERE, "..", "Saved", "Blender", "Cat"))


def have(path):
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError(f"There is no {path}. Run import_cat.py first")
    return asset


def wear(name, parent, coat):
    return liman_import.variant(f"{FOLDER}/{name}", have(parent), textures={"Coat": coat})


liman_assets.clear_for(f"{FOLDER}/BP_Pasha")
coat = liman_import.texture(os.path.join(FROM, "T_PashaCoat.png"), f"{FOLDER}/T_PashaCoat", True, never_stream=True)
liman_assets.blueprint("/Game/Animals/BP_Pasha", unreal.RivalCat, {
    unreal.CatPoseComponent: {"mesh": have(f"{FOLDER}/SK_Cat"), "fur": have(f"{FOLDER}/GR_Cat"), "fur_binding": have(f"{FOLDER}/GB_Cat"),
                              "looks": {"Coat": wear("MI_PashaCoat", f"{FOLDER}/M_CatCoat", coat), "Whisker": have(f"{FOLDER}/M_CatWhisker"),
                                        "Fur": wear("MI_PashaFur", f"{FOLDER}/M_CatFur", coat)}},
}, {"person_id": "Pasha", "display_name": "Pasha", "place_name": "Pasha's corner", "hiss": have(f"{FOLDER}/Voice/MS_CatHiss"), "yowl": have(f"{FOLDER}/Voice/SW_CatYowl1")})
unreal.log("import_rival done")
