"""Builds the townspeople and the trinket.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_people.py

Everyone shares one body, dyed per person. Each has their own head. Parts are modelled around the joint they turn on;
HumanPose.cpp decides where the joints are, so arm halves are 28 cm and leg halves 44 cm. X is forward, Z is up.
"""
import math
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
from liman_mesh import Model, dyed, place, rgb

FOLDER = "/Game/NPC"
SKIN = dyed()
SHOE = rgb("#3a2a20")
EYE = rgb("#1d1713")
STEEL = rgb("#8f8a83")

torso = Model("SM_PersonTorso")
torso.capsule(dyed(), 11.8, 30, place(at=(0, 0, -6), scale=(0.95, 1.42, 1.0)), detail=26)
torso.ball(dyed(), 9.5, place(at=(0, 0, 44.5), scale=(1.0, 1.85, 0.8)), detail=24)
torso.save(FOLDER)

upper_arm = Model("SM_PersonUpperArm")
upper_arm.cone(dyed(0.95), 4.3, 5.0, 28, place(at=(0, 0, -28)), detail=16)
upper_arm.ball(dyed(0.95), 5.2, place(), detail=16)
upper_arm.ball(dyed(0.95), 4.3, place(at=(0, 0, -28)), detail=12)
upper_arm.save(FOLDER)

lower_arm = Model("SM_PersonLowerArm")
lower_arm.cone(SKIN, 3.0, 3.9, 25, place(at=(0, 0, -25)), detail=14)
lower_arm.ball(SKIN, 4.3, place(at=(0.6, 0, -27), scale=(1.0, 0.65, 1.25)), detail=14)
lower_arm.save(FOLDER)

upper_leg = Model("SM_PersonUpperLeg")
upper_leg.cone(dyed(), 6.4, 9.2, 44, place(at=(0, 0, -44)), detail=16)
upper_leg.ball(dyed(), 10.0, place(at=(0, 0, 1)), detail=16)
upper_leg.ball(dyed(), 6.4, place(at=(0, 0, -44)), detail=14)
upper_leg.save(FOLDER)

lower_leg = Model("SM_PersonLowerLeg")
lower_leg.cone(dyed(), 5.0, 6.3, 38, place(at=(0, 0, -38)), detail=16)
lower_leg.ball(SHOE, 6.0, place(at=(4.5, 0, -40.2), scale=(2.0, 0.85, 0.63)), detail=16)
lower_leg.save(FOLDER)


def head(name):
    """A neck and a face. Hair, hats and beards are added by the caller."""
    h = Model(f"SM_Head{name}")
    h.cylinder(SKIN, 4.6, 9, place(at=(0, 0, -5)))
    h.ball(SKIN, 10.8, place(at=(2, 0, 12.5), scale=(0.95, 0.84, 1.08)), detail=24)
    h.ball(dyed(0.93), 2.1, place(at=(12.6, 0, 11.2), scale=(0.9, 0.75, 1.15)), detail=10)
    for side in (-1, 1):
        h.ball(EYE, 1.15, place(at=(11.0, 3.8 * side, 14.6), scale=(0.6, 0.85, 1.15)), detail=10)
        h.ball(dyed(0.95), 2.3, place(at=(1.5, 9.2 * side, 12.5), scale=(0.8, 0.5, 1.2)), detail=10)
    return h


def brows(h, color, tilt=0):
    """tilt draws them together, for people who are hard to please."""
    for side in (-1, 1):
        h.box(color, (1.2, 4.2, 1.0), place(at=(11.3, 3.9 * side, 17.0), roll=-tilt * side))


# Ayse: a flowered headscarf, as worn at the market.
scarf = rgb("#c4483a")
petal = rgb("#f2d9a0")
ayse = head("Ayse")
ayse.ball(lambda x, y, z: petal if math.sin(y * 1.2 + 0.6) * math.sin(z * 1.2) > 0.55 else scarf,
          12.4, place(at=(-1.4, 0, 13.2), scale=(0.95, 0.92, 1.08)), detail=40)
ayse.cone(scarf, 9.5, 6.5, 10, place(at=(-1.2, 0, -4)), detail=18)
brows(ayse, rgb("#3d2a1e"))
ayse.save(FOLDER)

# Kemal: a fisherman with a flat cap and a grey beard. Not a morning person.
wool = rgb("#3f4a52")
grey = rgb("#a39c92")
kemal = head("Kemal")
kemal.ball(wool, 11.6, place(at=(0.6, 0, 20.5), scale=(1.12, 0.95, 0.38)), detail=22)
kemal.ball(wool, 7.0, place(at=(9.8, 0, 18.9), scale=(1.0, 1.1, 0.16)), detail=16)
kemal.ball(grey, 8.8, place(at=(4.6, 0, 6.2), scale=(0.95, 0.92, 0.78)), detail=20)
brows(kemal, grey, tilt=16)
kemal.save(FOLDER)

# Elif: a student with a long ponytail.
dark = rgb("#2a1c16")
elif_ = head("Elif")
elif_.ball(dark, 11.8, place(at=(-1.6, 0, 14.6), scale=(0.94, 0.94, 1.02)), detail=24)
elif_.capsule(dark, 3.4, 17, place(at=(-15.5, 0, -7), pitch=-12), detail=14)
elif_.ball(rgb("#d9a441"), 2.6, place(at=(-12.6, 0, 17), scale=(0.7, 1.2, 1.2)), detail=12)
brows(elif_, dark)
elif_.save(FOLDER)

# Osman: bald on top, with a grand white moustache. Has opinions about cats.
white = rgb("#e4ded2")
osman = head("Osman")
osman.ball(white, 10.6, place(at=(-1.8, 0, 9.8), scale=(0.88, 0.98, 0.72)), detail=20)
for side in (-1, 1):
    osman.ball(white, 3.2, place(at=(11.8, 3.0 * side, 7.6), roll=-18 * side, scale=(0.6, 1.35, 0.6)), detail=12)
brows(osman, white, tilt=18)
osman.save(FOLDER)

# Zeynep: a cloud of copper curls and round glasses.
copper = rgb("#8a4526")
zeynep = head("Zeynep")
for x, y, z, r in ((-3, 0, 22, 7.5), (3, -6, 21, 5.2), (3, 6, 21, 5.2), (-6, -8, 16, 6.4), (-6, 8, 16, 6.4), (-9, 0, 14, 7.5),
                   (-6, -8, 8, 5.8), (-6, 8, 8, 5.8), (-9, 0, 6, 6.2), (5, 0, 22.5, 4.6), (0, -9.5, 13, 4.2), (0, 9.5, 13, 4.2)):
    zeynep.ball(copper, r, place(at=(x, y, z)), detail=14)
for side in (-1, 1):
    zeynep.cylinder(STEEL, 3.2, 0.5, place(at=(12.0, 3.9 * side, 14.6), pitch=-90))
    zeynep.cylinder(rgb("#dfe9ea"), 2.7, 0.6, place(at=(12.0, 3.9 * side, 14.6), pitch=-90))
    zeynep.ball(EYE, 1.1, place(at=(12.6, 3.9 * side, 14.6), scale=(0.3, 0.85, 1.1)), detail=10)
brows(zeynep, copper)
zeynep.save(FOLDER)

# Deniz: selling ice cream under a straw hat.
straw = rgb("#d8b66a")
band = rgb("#2f6f8f")
deniz = head("Deniz")
deniz.ball(rgb("#1f1a17"), 11.2, place(at=(-1.2, 0, 14.0), scale=(0.94, 0.92, 0.98)), detail=20)
deniz.cylinder(straw, 19, 1.0, place(at=(0.5, 0, 19.0), pitch=3), detail=28)
deniz.cone(straw, 11.4, 9.0, 8, place(at=(0.5, 0, 19.6), pitch=3), detail=24)
deniz.cylinder(band, 11.6, 2.4, place(at=(0.5, 0, 20.0), pitch=3), detail=24)
brows(deniz, rgb("#1f1a17"))
deniz.save(FOLDER)

# The trinket: a nazar, the blue glass eye that hangs by doors all over Turkey. Same on both sides.
nazar = Model("SM_Nazar")
for radius, half, color in ((7.0, 1.2, "#1b46a8"), (4.7, 1.5, "#f4f3ee"), (3.3, 1.7, "#63b7e0"), (1.6, 1.9, "#101014")):
    nazar.cylinder(rgb(color), radius, half * 2, place(at=(half, 0, 0), pitch=90), detail=28)
nazar.cylinder(rgb("#c79a3b"), 1.5, 1.2, place(at=(0.6, 0, 7.8), pitch=90), detail=14)
nazar.save(FOLDER)

liman_assets.blueprint(f"{FOLDER}/BP_Person", unreal.HumanCharacter, {
    unreal.HumanPoseComponent: {
        "head_mesh": unreal.load_asset(f"{FOLDER}/SM_HeadAyse"), **{
            f"{slot}_mesh": unreal.load_asset(f"{FOLDER}/SM_Person{mesh}") for slot, mesh in {
                "torso": "Torso", "upper_arm": "UpperArm", "lower_arm": "LowerArm", "upper_leg": "UpperLeg",
                "lower_leg": "LowerLeg"}.items()}}})
liman_assets.blueprint(f"{FOLDER}/BP_Trinket", unreal.TrinketPickup, {
    unreal.StaticMeshComponent: {"static_mesh": unreal.load_asset(f"{FOLDER}/SM_Nazar")}})
unreal.log("make_people done")
