"""Builds the pieces the harbor is put together from: houses, stalls, boats, trees and things to knock over.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_harbor_kit.py

Pieces stand on the ground at their middle. Houses face -X, towards the sea. Walls and awnings are dyed where placed.
"""
import math
import os
import random
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from liman_mesh import Model, dyed, place, rgb

FOLDER = "/Game/Town"
FLOOR = 300  # cm from one floor to the next

STONE = rgb("#b3a58f")
STONE_DARK = rgb("#8d8170")
TILE = rgb("#b5532f")
TILE_DARK = rgb("#96421f")
FRAME = rgb("#f3ecdd")
GLASS = rgb("#27404f")
WOOD = rgb("#7a5233")
WOOD_DARK = rgb("#573820")
PLANK = [rgb("#8a6a47"), rgb("#7c5d3c"), rgb("#967450"), rgb("#836341")]
LEAF = [rgb("#4f6b2f"), rgb("#5f7c38"), rgb("#44602b")]
IRON = rgb("#2d3336")
CREAM = rgb("#efe3c8")
PINK = rgb("#c2437a")


def box(m, color, size, at, **turn):
    m.box(color, size, place(at=at, **turn))


def window(m, x, y, z, out, shutter):
    """out is -1 on the sea side of a house and 1 on the town side."""
    box(m, FRAME, (12, 104, 144), (x + 2 * out, y, z))
    box(m, GLASS, (12, 84, 124), (x + 4 * out, y, z + 10))
    box(m, FRAME, (12, 5, 124), (x + 5 * out, y, z + 10))
    box(m, FRAME, (12, 84, 5), (x + 5 * out, y, z + 80))
    box(m, STONE, (26, 122, 8), (x + 8 * out, y, z - 8))
    for side in (-1, 1):
        box(m, shutter, (8, 42, 140), (x + 4 * out, y + 75 * side, z + 2))


def door(m, x, y, out, color):
    box(m, STONE, (14, 150, 246), (x + 2 * out, y, 0))
    box(m, color, (14, 116, 222), (x + 5 * out, y, 0))
    box(m, GLASS, (14, 90, 34), (x + 6 * out, y, 178))
    m.ball(rgb("#c79a3b"), 4, place(at=(x + 14 * out, y + 40, 105)), detail=8)
    box(m, STONE_DARK, (46, 170, 12), (x + 20 * out, y, 0))


def hip_roof(m, depth, width, z):
    """Rows of tiles stepping in from all four sides, with an overhang."""
    d, w = depth + 90, width + 90
    box(m, TILE_DARK, (d, w, 16), (0, 0, z))
    steps = 7
    for i in range(steps):
        inset = i * d / (2 * steps + 1)
        box(m, TILE if i % 2 == 0 else TILE_DARK, (d - 2 * inset, w - 2 * inset, 26), (0, 0, z + 16 + i * 26))


def house(name, width, floors, shutter, roof="hip", bay=False, shop=False, depth=800):
    m = Model(name)
    height = floors * FLOOR
    box(m, dyed(), (depth, width, height), (0, 0, 0))
    box(m, STONE, (depth + 14, width + 14, 46), (0, 0, 0))
    for floor in range(1, floors):
        box(m, FRAME, (depth + 10, width + 10, 12), (0, 0, floor * FLOOR - 6))
    count = int(width // 270)
    spots = [(i - (count - 1) / 2) * width / count for i in range(count)]
    for out in (-1, 1):
        x = depth / 2 * out
        for floor in range(floors):
            for i, y in enumerate(spots):
                if floor == 0 and i == count // 2:
                    door(m, x, y, out, shutter)
                elif floor == 0 and shop and out > 0:
                    box(m, WOOD_DARK, (12, 200, 216), (x + 2 * out, y, 30))
                    box(m, GLASS, (12, 180, 150), (x + 4 * out, y, 84))
                elif not (bay and out < 0 and floor > 0 and i == count // 2):
                    window(m, x, y, floor * FLOOR + 85, out, shutter)
                    if floor == 1 and i % 2 == 0:  # Flowers on the sill.
                        box(m, WOOD, (24, 100, 18), (x + 20 * out, y, FLOOR + 68))
                        for k in range(5):
                            m.ball(PINK if k % 2 else LEAF[1], 11, place(at=(x + 22 * out, y - 40 + k * 20, FLOOR + 92)), detail=8)
    if bay:  # A cumba, the closed wooden balcony of old Turkish houses.
        y, x = spots[count // 2], -depth / 2 - 45
        top = height - FLOOR + 40
        box(m, WOOD, (100, 230, top - FLOOR + 210), (x, y, FLOOR + 10))
        for floor in range(1, floors):
            for side in (-1, 0, 1):
                box(m, FRAME, (12, 62, 130), (x - 47, y + 72 * side, floor * FLOOR + 90))
                box(m, GLASS, (12, 50, 118), (x - 49, y + 72 * side, floor * FLOOR + 96))
        box(m, TILE, (130, 256, 14), (x, y, top + 220))
        for side in (-1, 1):
            box(m, WOOD_DARK, (80, 14, 60), (x + 20, y + 90 * side, FLOOR - 45), pitch=0)
    if roof == "hip":
        hip_roof(m, depth, width, height)
    else:  # A flat roof with a wall round it, where the washing hangs.
        for side in (-1, 1):
            box(m, dyed(0.95), (24, width, 80), ((depth / 2 - 12) * side, 0, height))
            box(m, dyed(0.95), (depth - 48, 24, 80), (0, (width / 2 - 12) * side, height))
        box(m, TILE, (depth - 48, width - 48, 6), (0, 0, height))
        for side in (-1, 1):
            m.cylinder(WOOD, 5, 210, place(at=(0, width * 0.3 * side, height)), detail=8)
        box(m, FRAME, (2, width * 0.6, 2), (0, 0, height + 200))
        for k, cloth in enumerate(("#d9e3e2", "#c9583f", "#e6c069", "#4f8fa3")):
            box(m, rgb(cloth), (3, 70, 85), (0, -width * 0.22 + k * width * 0.145, height + 116))
    m.save(FOLDER, smooth=False, solid="exact")


house("SM_HouseBay", 1000, 2, rgb("#2f6d8c"), bay=True, shop=True)
house("SM_HouseTall", 900, 3, rgb("#4c7a5a"), shop=True)
house("SM_HouseFlat", 1100, 2, rgb("#3f8f97"), roof="flat", shop=True)
house("SM_HouseSmall", 800, 2, rgb("#8c4a34"), shop=True)

# Ground pieces, dyed where placed. One cubic metre with its top at the origin, stretched to fit.
block = Model("SM_Block")
box(block, dyed(), (100, 100, 100), (0, 0, -100))
block.save(FOLDER, smooth=False, solid="exact")

STEPS, RISE, RUN = 24, 12.5, 35  # Low enough for a cat to walk up.
stairs = Model("SM_Stairs")
for i in range(STEPS):
    box(stairs, dyed(1.0 if i % 2 else 0.93), (RUN * (STEPS - i), 600, RISE), (RUN * (STEPS + i) / 2, 0, i * RISE))
for side in (-1, 1):
    for i in range(6):
        box(stairs, dyed(0.85), (RUN * 4, 40, 60 + i * RISE * 4 + RISE * 3), (RUN * 4 * (i + 0.5), 320 * side, 0))
stairs.save(FOLDER, smooth=False, solid="exact")

parapet = Model("SM_Parapet")
box(parapet, STONE, (34, 400, 52), (0, 0, 0))
box(parapet, rgb("#c4b79f"), (46, 400, 12), (0, 0, 52))
parapet.save(FOLDER, smooth=False, solid="exact")

pier = Model("SM_PierPiece")  # 4 m long, 4 m wide
for i in range(16):
    box(pier, PLANK[(i * 7) % 4], (23.6, 400 + (i * 5) % 3 * 6, 9), (-187.5 + i * 25, 0, -9))
for side in (-1, 1):
    box(pier, WOOD_DARK, (400, 18, 24), (0, 165 * side, -33))
    pier.cylinder(WOOD_DARK, 14, 560, place(at=(0, 178 * side, -520)), detail=10)
pier.save(FOLDER, smooth=False, solid="exact")

bollard = Model("SM_Bollard")
bollard.cylinder(IRON, 15, 38, place())
bollard.ball(IRON, 20, place(at=(0, 0, 42), scale=(1, 1, 0.55)))
bollard.save(FOLDER, solid="exact")

bench = Model("SM_Bench")
for i in range(4):
    box(bench, PLANK[i], (11, 190, 5), (-18 + i * 12.5, 0, 42))
for i in range(3):
    box(bench, PLANK[i], (4, 190, 11), (30 + i * 2, 0, 54 + i * 14))
for side in (-1, 1):
    box(bench, IRON, (48, 6, 42), (2, 78 * side, 0))
    box(bench, IRON, (5, 6, 60), (30, 78 * side, 40))
bench.save(FOLDER, smooth=False, solid="exact")

lamp = Model("SM_Lamp")
lamp.cone(IRON, 14, 7, 40, place(), detail=10)
lamp.cylinder(IRON, 5, 330, place(), detail=10)
lamp.cone(rgb("#ffe6ae"), 11, 17, 40, place(at=(0, 0, 330)), detail=6)
lamp.cone(IRON, 22, 3, 20, place(at=(0, 0, 370)), detail=6)
lamp.save(FOLDER, smooth=False, solid="exact")

crate = Model("SM_Crate")  # 60 cm
box(crate, WOOD_DARK, (54, 54, 54), (0, 0, 3))
for i in range(4):
    for side in (-1, 1):
        box(crate, PLANK[i], (60, 4, 13), (0, 28 * side, 1 + i * 15))
        box(crate, PLANK[(i + 1) % 4], (4, 60, 13), (28 * side, 0, 1 + i * 15))
    box(crate, PLANK[i], (13.5, 60, 4), (-22.5 + i * 15, 0, 56))
crate.save(FOLDER, smooth=False, solid="exact")

barrel = Model("SM_Barrel")
for (low, high, z) in ((24, 30, 0), (30, 24, 42)):
    barrel.cone(PLANK[1], low, high, 42, place(at=(0, 0, z)), detail=16)
for z in (8, 39, 70):
    barrel.cylinder(IRON, 29.5 if z == 39 else 27, 5, place(at=(0, 0, z)), detail=16)
barrel.save(FOLDER, smooth=False, solid="exact")

FRUIT = [("#d9822b", 5.5), ("#b8322a", 5), ("#e0c04a", 5), ("#6f8f3a", 6.5), ("#5b2a4a", 4.5)]
stall = Model("SM_Stall")  # 2.6 m wide, seller stands on the +X side
box(stall, WOOD, (100, 250, 10), (0, 0, 74))
for x in (-44, 44):
    for y in (-118, 118):
        box(stall, WOOD_DARK, (9, 9, 236 if x > 0 else 212), (x, y, 0))
box(stall, WOOD_DARK, (4, 236, 62), (-42, 0, 12))
rng = random.Random(5)
for i, (color, size) in enumerate(FRUIT):
    y = -98 + i * 49
    box(stall, PLANK[i % 4], (76, 45, 16), (-8, y, 86), pitch=-7)
    for row in range(5):
        for column in range(3):
            stall.ball(rgb(color), size, place(at=(-34 + row * 13 + rng.uniform(-1, 1), y - 13 + column * 13, 105 + row * 1.6 + rng.uniform(0, 2))), detail=8)
for i in range(9):  # Striped awning.
    box(stall, dyed() if i % 2 == 0 else CREAM, (150, 30, 3), (-12, -120 + i * 30, 222), pitch=10)
    box(stall, dyed() if i % 2 == 0 else CREAM, (3, 30, 20), (-86, -120 + i * 30, 192))
stall.save(FOLDER, smooth=False, solid="exact")

table = Model("SM_Table")
table.cylinder(CREAM, 38, 4, place(at=(0, 0, 66)), detail=20)
table.cylinder(IRON, 4, 66, place(), detail=8)
table.cylinder(IRON, 22, 3, place(), detail=14)
table.save(FOLDER, smooth=False, solid="exact")

stool = Model("SM_Stool")
box(stool, WOOD, (34, 34, 5), (0, 0, 36))
box(stool, rgb("#a8382c"), (32, 32, 4), (0, 0, 41))
for x in (-13, 13):
    for y in (-13, 13):
        box(stool, WOOD_DARK, (5, 5, 36), (x, y, 0))
stool.save(FOLDER, smooth=False, solid="exact")

tea = Model("SM_TeaGlass")  # A tulip-shaped glass, very much in reach of a paw.
tea.cylinder(FRAME, 5.2, 0.8, place(), detail=14)
tea.cone(rgb("#8f2a12"), 2.6, 2.1, 3.4, place(at=(0, 0, 0.8)), detail=12)
tea.cone(rgb("#a33416"), 2.1, 3.1, 3.4, place(at=(0, 0, 4.2)), detail=12)
tea.cone(rgb("#d5e3e4"), 3.1, 3.3, 1.0, place(at=(0, 0, 7.6)), detail=12)
tea.save(FOLDER, solid="simple")

pot = Model("SM_FlowerPot")
pot.cone(TILE, 8, 12, 18, place(), detail=14)
pot.cylinder(TILE_DARK, 13, 4, place(at=(0, 0, 17)), detail=14)
for i in range(9):
    a = i * 2.4
    pot.ball(PINK if i % 3 == 0 else LEAF[i % 3], 6.5, place(at=(math.cos(a) * i * 1.1, math.sin(a) * i * 1.1, 34 - i * 1.0)), detail=8)
pot.save(FOLDER, solid="simple")

def pieces(name, colors, count, size, spread, seed):
    """What is left on the ground when something breaks."""
    m, rng = Model(name), random.Random(seed)
    for i in range(count):
        a, r, s = rng.uniform(0, math.tau), spread * rng.uniform(0.1, 1) ** 0.7, size * rng.uniform(0.4, 1)
        m.cone(colors[i % len(colors)], s, s * 0.7, 0.35, place(
            at=(math.cos(a) * r, math.sin(a) * r, 0.3), pitch=rng.uniform(-24, 24), roll=rng.uniform(-24, 24), yaw=rng.uniform(0, 360)), detail=3)
    return m


glass_pieces = pieces("SM_TeaGlassPieces", [rgb("#d5e3e4"), rgb("#bcd0d2"), rgb("#eef5f5")], 16, 1.9, 13, 3)
glass_pieces.cylinder(rgb("#7a2a12"), 9, 0.25, place(at=(2, 1, 0.2), scale=(1, 0.7, 1)), detail=18)  # and the tea
glass_pieces.cylinder(FRAME, 5.2, 0.8, place(at=(-6, 5, 0.4), pitch=8), detail=14)
glass_pieces.save(FOLDER, smooth=False)

pot_pieces = pieces("SM_FlowerPotPieces", [TILE, TILE_DARK, TILE], 15, 5.5, 21, 8)
pot_pieces.ball(rgb("#4a3524"), 11, place(scale=(1, 0.9, 0.32)), detail=10)
for i in range(6):
    pot_pieces.ball(PINK if i % 2 else LEAF[i % 3], 5.5, place(at=(6 + i * 3.4, -4 + i % 3 * 5, 3.5), scale=(1, 1, 0.8)), detail=8)
pot_pieces.save(FOLDER, smooth=False)

cushion = Model("SM_Cushion")  # 74 cm wide, for lying on
cushion.ball(dyed(), 36, place(at=(0, 0, 2), scale=(1, 1, 0.15)), detail=24)
cushion.cylinder(dyed(0.75), 37, 2.4, place(at=(0, 0, 1)), detail=32)
cushion.ball(CREAM, 2.6, place(at=(0, 0, 7.2), scale=(1, 1, 0.5)), detail=10)
cushion.save(FOLDER, solid="exact")

PAINT = [rgb("#2f6d8c"), rgb("#2a6480"), rgb("#357694")]
home = Model("SM_CatHouse")  # Two doors towards the sea, one room behind each, and a porch on top of the rain.
for x in (-46, 46):
    for y in (-66, 66):
        box(home, STONE_DARK, (14, 14, 9), (x, y, 0))
for i in range(8):
    box(home, PLANK[i % 4], (136, 18.4, 4), (-12, -64.4 + i * 18.4, 9))
for i in range(6):  # Rows of boards, 10 cm high. The doors are 36 wide and 40 high.
    z, paint = 13 + i * 10, PAINT[i % 3]
    box(home, paint, (4, 148, 9.7), (50, 0, z))
    for side in (-1, 1):
        box(home, paint, (100, 4, 9.7), (0, 72 * side, z))
    if i < 4:
        for y, width in ((-65, 18), (0, 40), (65, 18)):
            box(home, paint, (4, width, 9.7), (-50, y, z))
    else:
        box(home, paint, (4, 148, 9.7), (-50, 0, z))
box(home, PAINT[1], (96, 3, 60), (0, 0, 13))
for side in (-1, 1):
    y = 38 * side
    for edge in (-20, 20):
        box(home, FRAME, (6, 4, 43), (-51, y + edge, 13))
    box(home, FRAME, (6, 44, 5), (-51, y, 53))
    home.ball(rgb("#c9583f") if side < 0 else rgb("#e0b04a"), 26, place(at=(8, y, 14), scale=(1.2, 1, 0.16)), detail=18)
    for i in range(4):  # the gable
        box(home, PAINT[i % 3], (96 - i * 26, 4, 9.7), (0, 72 * side, 73 + i * 10))
    for i in range(5):  # tiles
        reach = 74 - i * 15
        home.box(TILE if i % 2 else TILE_DARK, (19, 172, 4), place(at=(side * (reach - 7.5), 0, 68 + i * 11.2), pitch=-36 * side))
box(home, TILE_DARK, (14, 174, 6), (0, 0, 118))
home.cylinder(CREAM, 9, 3, place(at=(-52, 0, 64), pitch=90), detail=20)  # A paw over the doors.
home.ball(rgb("#573820"), 3.6, place(at=(-55, 0, 61.5), scale=(0.3, 1.1, 0.9)), detail=10)
for y, z in ((-4.6, 65.5), (-1.7, 68.2), (1.7, 68.2), (4.6, 65.5)):
    home.ball(rgb("#573820"), 1.6, place(at=(-55, y, z), scale=(0.4, 1, 1.2)), detail=8)
home.save(FOLDER, smooth=False, solid="exact")

plane = Model("SM_PlaneTree")  # The big tree every Turkish square has.
plane.cone(rgb("#9b8b72"), 46, 26, 420, place(), detail=12)
rng = random.Random(11)
for i in range(6):
    a = i * math.tau / 6 + 0.3
    plane.cone(rgb("#8f7f67"), 17, 8, 330, place(at=(0, 0, 370), roll=math.sin(a) * 48, pitch=-math.cos(a) * 48), detail=8)
for i in range(30):
    a, r = rng.uniform(0, math.tau), rng.uniform(60, 400)
    plane.ball(LEAF[i % 3], rng.uniform(110, 175), place(
        at=(math.cos(a) * r, math.sin(a) * r, 760 - r * 0.38 + rng.uniform(-50, 90)), scale=(1, 1, 0.72)), detail=9)
plane.save(FOLDER, smooth=False)

cypress = Model("SM_Cypress")
cypress.cone(rgb("#6b5139"), 15, 10, 80, place(), detail=8)
for i in range(9):
    cypress.ball(LEAF[2] if i % 2 else rgb("#385226"), 78 - i * 7, place(at=(0, 0, 130 + i * 78), scale=(1, 1, 1.35)), detail=9)
cypress.save(FOLDER, smooth=False)

fountain = Model("SM_Fountain")
fountain.cylinder(STONE, 150, 56, place(), detail=8)
fountain.cylinder(rgb("#2f9d98"), 128, 1.5, place(at=(0, 0, 56)), detail=8)
fountain.cone(STONE, 34, 24, 120, place(), detail=8)
fountain.cone(rgb("#c4b79f"), 26, 66, 20, place(at=(0, 0, 118)), detail=8)
fountain.ball(rgb("#c79a3b"), 12, place(at=(0, 0, 150)))
fountain.save(FOLDER, smooth=False, solid="exact")

boat = Model("SM_Boat")
boat.bowl(dyed(), 100, place(at=(0, 0, 46), scale=(3.0, 1.05, 0.9)), detail=24)
boat.bowl(CREAM, 100, place(at=(0, 0, 52), scale=(3.05, 1.1, 0.16)), detail=24)
for i in range(3):
    box(boat, PLANK[i], (34, 170 - abs(i - 1) * 24, 6), (-120 + i * 105, 0, 66))
box(boat, WOOD, (9, 9, 240), (95, 0, 52))
box(boat, CREAM, (90, 90, 80), (-175, 0, 52))
box(boat, GLASS, (92, 70, 26), (-175, 0, 98))
box(boat, dyed(0.9), (110, 104, 7), (-175, 0, 132))
boat.save(FOLDER, smooth=False, solid="exact")

cart = Model("SM_IceCreamCart")
box(cart, CREAM, (80, 150, 70), (0, 0, 32))
box(cart, rgb("#e07a8b"), (84, 154, 14), (0, 0, 60))
for i, color in enumerate(("#f2e6d2", "#6b3f2a", "#e58aa0", "#9cc48a")):
    cart.ball(rgb(color), 13, place(at=(0, -48 + i * 32, 102), scale=(1, 1, 0.7)), detail=12)
for side in (-1, 1):
    cart.cylinder(IRON, 26, 6, place(at=(-20, 78 * side, 26), roll=90), detail=16)
cart.cylinder(IRON, 3, 220, place(at=(30, 0, 60)), detail=8)
cart.cone(rgb("#d9654f"), 105, 3, 44, place(at=(30, 0, 250)), detail=8)
cart.cone(CREAM, 108, 100, 6, place(at=(30, 0, 246)), detail=8)
cart.save(FOLDER, smooth=False, solid="exact")

garland = Model("SM_Garland")  # Pennants across a street, 8 m
for i in range(20):
    t = (i + 0.5) / 20
    sag = -70 * 4 * t * (1 - t)
    box(garland, rgb(("#c4483a", "#e0b04a", "#2f8f9d", "#efe3c8")[i % 4]), (2, 24, 30), (0, -400 + 800 * t, sag - 30))
    box(garland, IRON, (1.2, 41, 1.2), (0, -400 + 800 * t, sag))
garland.save(FOLDER, smooth=False)

rug = Model("SM_Rug")  # Hangs on a wall facing -X
box(rug, dyed(), (4, 130, 210), (0, 0, 0))
for inset, color in ((12, "#efe3c8"), (18, "#7a2222"), (34, "#d9a441"), (40, "#23405a")):
    box(rug, rgb(color), (4 + inset * 0.06, 130 - inset * 2, 210 - inset * 2), (0, 0, inset))
for z in (60, 105, 150):
    box(rug, rgb("#d9a441"), (9, 26, 26), (0, 0, z - 13), roll=45)
rug.save(FOLDER, smooth=False)

lighthouse = Model("SM_Lighthouse")
for i in range(6):
    lighthouse.cone(rgb("#c8402f") if i % 2 else CREAM, 210 - i * 18, 192 - i * 18, 230, place(at=(0, 0, i * 230)), detail=18)
lighthouse.cylinder(IRON, 135, 20, place(at=(0, 0, 1380)), detail=18)
lighthouse.cylinder(rgb("#ffe6ae"), 72, 130, place(at=(0, 0, 1400)), detail=12)
lighthouse.cone(rgb("#c8402f"), 100, 6, 110, place(at=(0, 0, 1530)), detail=14)
lighthouse.ball(STONE_DARK, 620, place(at=(0, 0, -120), scale=(1.3, 1.1, 0.42)), detail=9)
lighthouse.save(FOLDER, smooth=False)

hill = Model("SM_Hill")  # Seen from afar only
rng = random.Random(2)
for i in range(7):
    hill.ball(rgb(("#5f7347", "#6d7f50", "#566a42")[i % 3]), 1000, place(
        at=(rng.uniform(-900, 900), rng.uniform(-2200, 2200), -120), scale=(rng.uniform(0.9, 1.5), rng.uniform(1.1, 1.8), rng.uniform(0.35, 0.8))), detail=12)
hill.save(FOLDER, smooth=False)

unreal.log("make_harbor_kit done")
