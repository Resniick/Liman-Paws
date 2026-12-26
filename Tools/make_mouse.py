"""Builds the mouse of the bazaar. It looks along +X and stands on its own origin.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_mouse.py
"""
import math
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
from liman_mesh import Model, place, rgb

FOLDER = "/Game/Animals"
FUR, BELLY, SKIN, EYE = rgb("#8a7566"), rgb("#c9b9a6"), rgb("#d9958b"), rgb("#0c0a0a")

mouse = Model("SM_Mouse")
mouse.ball(FUR, 3.0, place(at=(-0.5, 0, 3.2), scale=(1.55, 1.0, 0.95)))       # body
mouse.ball(BELLY, 2.6, place(at=(0.2, 0, 2.6), scale=(1.5, 0.95, 0.8)))
mouse.ball(FUR, 2.0, place(at=(4.2, 0, 3.4), scale=(1.25, 1.0, 0.95)))        # head
mouse.cone(FUR, 1.3, 0.35, 2.2, place(at=(5.6, 0, 3.1), pitch=-95))           # snout
mouse.ball(SKIN, 0.45, place(at=(7.8, 0, 2.95)))
for side in (-1, 1):
    mouse.ball(FUR, 1.5, place(at=(3.6, side * 1.55, 5.3), yaw=side * 20, scale=(0.3, 1.0, 1.0)))
    mouse.ball(SKIN, 1.05, place(at=(3.9, side * 1.6, 5.3), yaw=side * 20, scale=(0.25, 1.0, 1.0)))
    mouse.ball(EYE, 0.42, place(at=(5.5, side * 1.35, 4.0)), detail=10)
    for x in (-2.6, 2.6):
        mouse.ball(SKIN, 0.7, place(at=(x, side * 1.9, 0.45), scale=(1.5, 0.8, 0.6)), detail=8)
# The tail: beads that grow thinner, in a lazy curve along the ground.
BEADS = 80
for i in range(BEADS):
    t = i / (BEADS - 1)
    mouse.ball(SKIN, 0.55 - 0.35 * t, place(at=(-4.8 - 8.5 * t, 2.2 * math.sin(t * 4.0), max(2.4 - 8.0 * t, 0.35))), detail=8)
mouse.save(FOLDER)

liman_assets.blueprint(f"{FOLDER}/BP_Mouse", unreal.Mouse, {
    unreal.StaticMeshComponent: {"static_mesh": unreal.load_asset(f"{FOLDER}/SM_Mouse")}})
unreal.log("make_mouse done")
