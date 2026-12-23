"""Builds the placeholder cat: a grey-brown tabby street cat (a "tekir") with white socks and a notched ear.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_placeholder_cat.py

Each part is modelled around the joint it turns on. CatPose.cpp decides where the joints are, so sizes here must
match the ones there: legs are two halves of 10 cm, tail pieces are 6 cm. X is forward, Z is up.
"""
import math
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
from liman_mesh import Model, place, rgb

FOLDER = "/Game/Cat"

COAT = rgb("#8d7b68")
STRIPE = rgb("#4a3f36")
WHITE = rgb("#efe8dc")
PINK = rgb("#c98a80")
EYE = rgb("#b7c65a")
BLACK = rgb("#17130f")


def tabby(x, y, z):
    """Stripes that run down the sides, a dark line along the back, and a pale belly."""
    if z < -3.2:
        return WHITE
    if abs(y) < 0.9 and z > 3:
        return STRIPE
    return STRIPE if math.sin(x * 1.75 + abs(z) * 0.22) > 0.45 else COAT


def ringed(x, y, z):
    return STRIPE if math.sin(x * 2.1) > 0.35 else COAT


def leg_rings(x, y, z):
    return STRIPE if math.sin(z * 1.7) > 0.6 else COAT


def along_x(at, scale=(1, 1, 1)):
    """Lays a standing capsule down so it points forward. Its scale is given as (length, width, height)."""
    length, width, height = scale
    return place(at=at, pitch=-90, scale=(height, width, length))


front = Model("SM_CatFront")
front.capsule(tabby, 5.6, 9, along_x((-7, 0, 0), (1, 0.9, 1.05)), detail=40, segments=24)
front.ball(WHITE, 4.3, place(at=(9.5, 0, -1.8), scale=(0.9, 0.9, 1.0)))
front.capsule(tabby, 3.6, 3, place(at=(8, 0, -0.5), pitch=-52), detail=24, segments=8)
front.save(FOLDER)

back = Model("SM_CatBack")
back.capsule(tabby, 5.5, 10, along_x((-18, 0, 0), (1, 0.92, 1.05)), detail=40, segments=24)
for side in (-1, 1):
    back.ball(tabby, 4.9, place(at=(-11.5, 3.0 * side, -1.6), scale=(1.1, 0.62, 1.15)), detail=28)
back.save(FOLDER)

head = Model("SM_CatHead")
head.ball(lambda x, y, z: STRIPE if z > 5.6 and math.sin(y * 3.2) > 0.3 else COAT, 5.0,
          place(at=(4.2, 0, 3.0), scale=(0.95, 1.04, 0.9)), detail=36)
head.ball(WHITE, 2.3, place(at=(8.2, 0, 1.4), scale=(0.85, 1.15, 0.8)))
head.ball(PINK, 0.62, place(at=(10.0, 0, 2.3), scale=(0.8, 1.2, 0.8)), detail=10)
for side in (-1, 1):
    ear = (3.4, 2.9 * side, 6.0)
    # The left ear is shorter: a street cat with a past.
    height = 3.4 if side < 0 else 4.6
    head.cone(COAT, 2.0, 0.9 if side < 0 else 0.15, height, place(at=ear, roll=12 * side, scale=(0.55, 1, 1)))
    head.cone(PINK, 1.3, 0.1, height * 0.75, place(at=(4.05, ear[1], 6.2), roll=12 * side, scale=(0.4, 1, 1)))
    head.ball(EYE, 1.15, place(at=(7.75, 2.1 * side, 3.9), scale=(0.7, 1, 1)), detail=14)
    head.ball(BLACK, 0.62, place(at=(8.42, 2.2 * side, 3.95), scale=(0.45, 0.6, 1.25)), detail=12)
    for lift in (-7, 5):
        head.cone(WHITE, 0.07, 0.03, 5.5, place(at=(8.6, 1.4 * side, 1.4), pitch=8, roll=(90 - lift) * side), detail=5)
head.save(FOLDER)

upper = Model("SM_CatUpperLeg")
upper.cone(leg_rings, 1.45, 2.3, 10, place(at=(0, 0, -10)), detail=20)
upper.ball(leg_rings, 2.3, place(), detail=16)
upper.ball(leg_rings, 1.45, place(at=(0, 0, -10)), detail=14)
upper.save(FOLDER)

lower = Model("SM_CatLowerLeg")
lower.cone(leg_rings, 1.15, 1.45, 6, place(at=(0, 0, -6)), detail=20)
lower.cone(WHITE, 1.2, 1.2, 3.5, place(at=(0, 0, -9.2)), detail=16)
lower.ball(WHITE, 1.55, place(at=(0.8, 0, -8.8), scale=(1.35, 1.05, 0.77)), detail=16)
lower.save(FOLDER)

tail = Model("SM_CatTail")
tail.capsule(ringed, 1.25, 6, along_x((-7.25, 0, 0)), detail=16, segments=10)
tail.save(FOLDER)

# The Blueprint only says which meshes and sounds the cat uses. How it behaves is in C++.
path = f"{FOLDER}/BP_Cat"
blueprint = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not blueprint:
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.CatCharacter)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BP_Cat", FOLDER, unreal.Blueprint, factory)
defaults = unreal.get_default_object(blueprint.generated_class())
pose = defaults.get_component_by_class(unreal.CatPoseComponent)
for slot, mesh in {"front_mesh": "Front", "back_mesh": "Back", "head_mesh": "Head", "upper_leg_mesh": "UpperLeg",
                   "lower_leg_mesh": "LowerLeg", "tail_mesh": "Tail"}.items():
    pose.set_editor_property(slot, unreal.load_asset(f"{FOLDER}/SM_Cat{mesh}"))
voice = defaults.get_component_by_class(unreal.CatVoiceComponent)
for slot in ("chirp", "yowl", "hiss", "purr"):
    voice.set_editor_property(slot, unreal.load_asset(f"{FOLDER}/Voice/MS_Cat{slot.capitalize()}"))
unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
liman_assets.save(blueprint, path)
unreal.log("make_placeholder_cat done")
