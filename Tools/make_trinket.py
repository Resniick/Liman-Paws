"""Builds the trinket: a nazar, the blue glass eye that hangs by doors all over Turkey. Same on both sides.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_trinket.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
from liman_mesh import Model, place, rgb

FOLDER = "/Game/NPC"
nazar = Model("SM_Nazar")
for radius, half, color in ((7.0, 1.2, "#1b46a8"), (4.7, 1.5, "#f4f3ee"), (3.3, 1.7, "#63b7e0"), (1.6, 1.9, "#101014")):
    nazar.cylinder(rgb(color), radius, half * 2, place(at=(half, 0, 0), pitch=90), detail=28)
nazar.cylinder(rgb("#c79a3b"), 1.5, 1.2, place(at=(0.6, 0, 7.8), pitch=90), detail=14)
nazar.save(FOLDER)
liman_assets.blueprint(f"{FOLDER}/BP_Trinket", unreal.TrinketPickup, {
    unreal.StaticMeshComponent: {"static_mesh": unreal.load_asset(f"{FOLDER}/SM_Nazar")}})
unreal.log("make_trinket done")
