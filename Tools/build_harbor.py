"""Builds the harbor: L_Harbor and the game mode. Everything in the map is placed here.

Run with: Tools/run-editor-script.ps1 -Script Tools/build_harbor.py

X points inland, Y along the shore to the north, Z up, in cm:
  sea        x < -1500          water at z = -90
  quay       -1500 to 1800      z = 0, with a row of houses and the bazaar lane behind them
  terrace    1800 to 6000       z = 300, with the square, the tea garden and more houses
  country    all round          one piece of land made by Tools/blender/make_land.py: the beach, the wood, the bay and the hills
  city       y > 26000          across the bay
Where the coast, the road and the tram run is in liman_layout.py.
Light, colors and materials are explained, with all their numbers, in VISUAL_STYLE.md.
Changes made to the map by hand are lost when this runs again. Change this file instead.
"""
import array
import bisect
import math
import os
import random
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
import liman_layout
from liman_mesh import rgb
from liman_waves import BOATS

SLABS, SETTS, SCALES, SEA_FLOOR = (f"/Game/Materials/{name}" for name in ("MI_Ground", "MI_GroundSetts", "MI_GroundTerrace", "MI_SeaFloor"))
SAND, STILL, FALL = (f"/Game/Materials/{name}" for name in ("MI_Sand", "MI_Water", "MI_Fall"))

MAP = "/Game/Maps/L_Harbor"
SEA, QUAY, TERRACE = -90, 0, 300
CITY_LEVEL = liman_layout.CITY_LEVEL
EDGE = 6000                    # cm: where the old town ends, to the north and to the south
RIVER = (-6750, -6250)         # from which y to which
PEAK = (12500, 3500)           # the middle of the mountain
POND, POND_LEVEL = (10700, -6420), 284   # where the river begins
HILLS = ((-52000, -46000, 60, 4.5), (-62000, 31000, 110, 5.0))        # islands on the horizon

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


STORY = ["HarborCharm", "SomethingShiny", "Gravity", "GoodSpots"]  # Made by make_missions.py. These get the cat house built.
MISSIONS = STORY + ["BazaarBandit", "DeepTurquoise", "CliffsideAviator", "TerritorialDispute"]

INTRO = [
    "You came to the harbor asleep in a crate of lemons. Nobody had ordered a cat.",
    "It was a good summer. Warm stones, fish by the boats, and nobody who minded.",
    "But now the mornings are cold. The winter rain comes in from the sea, and a stray has nowhere to go when it does.",
    "An old cat sits on the quay, by the crates. They call him Kaptan. They say he has a plan.",
]


# The map shows this much of the world: up is +X, inland. The picture is painted from the level itself, so after changing
# the level: run-tests.ps1 -Filter LimanVisual.Map -Render, then run-blender.ps1 Tools/blender/paint_map.py, then make_map.py.
MAP_MIDDLE, MAP_WIDTH = (6500, 15500), 57000   # both towns, and the bay between them
# Name, where, and whether it is written on the map of what is around the cat ("near"), of the whole land ("far") or on both.
MAP_NAMES = [("The pier", -3750, -350, "near"), ("The bazaar", 1000, 3000, "near"), ("The square", 4050, 900, "near"), ("The tea garden", 3950, -2700, "near"), ("The quay", -750, 4300, "near"),
             ("The upper town", 7600, 6100, "near"), ("The avenue", 11250, 32000, "near"), ("The cat's square", 4600, 32900, "near"), ("The hotel", 5500, 28500, "near"), ("The old bridge", 9900, 17000, "near"),
             ("The beach", 200, -8900, "near far"), ("The wood", 8200, -5200, "near far"), ("The mountain", 12500, 3500, "near far"), ("The island", -9300, -4000, "near far"), ("The harbor", -3600, 6200, "far"),
             ("The bay", 3000, 17500, "near far"), ("The city", 8000, 34500, "far")]


def map_name(text, x, y, scales):
    made = unreal.LimanMapName()
    made.set_editor_property("name", text)
    made.set_editor_property("place", unreal.Vector2D(x, y))
    made.set_editor_property("near", "near" in scales)
    made.set_editor_property("far", "far" in scales)
    return made


def game_mode():
    sounds = {"World.Event.Pet": "MS_Pet", "World.Event.Trinket.Collected": "MS_Shiny", "World.Event.Trinket.Given": "MS_Shiny", "World.Event.Caught.Mouse": "MS_Shiny", "World.Event.Chess.Won": "MS_Shiny", "World.Event.Cone.Caught": "MS_Shiny", "World.Event.Caught.Fish": "MS_Shiny"}
    made = liman_assets.blueprint("/Game/Core/BP_LimanGameMode", unreal.LimanGameMode, {}, {
        "default_pawn_class": unreal.load_asset("/Game/Cat/BP_Cat").generated_class(),
        "missions": [unreal.load_asset(f"/Game/Missions/DA_Mission_{name}") for name in MISSIONS],
        "intro": INTRO,
        "map_picture": unreal.load_asset("/Game/UI/T_HarborMap"),
        "map_cat": unreal.load_asset("/Game/UI/T_MapCat"),
        "book_paper": unreal.load_asset("/Game/UI/T_BookPaper"),
        "map_middle": unreal.Vector2D(*MAP_MIDDLE),
        "map_width": MAP_WIDTH,
        "map_names": [map_name(*name) for name in MAP_NAMES],
        "event_sounds": {liman_assets.tag(k): unreal.load_asset(f"/Game/Audio/World/{v}") for k, v in sounds.items()}})
    return made.generated_class()


def vector4(color):
    return unreal.Vector4(color.r, color.g, color.b, 1.0)


def place_mesh(asset, x, y, z, turn=None):
    """Placing a mesh by its asset needs the editor window, so place an empty mesh actor and fill it."""
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), turn or unreal.Rotator())
    actor.static_mesh_component.set_static_mesh(asset)
    return actor


def piece(mesh):
    asset = unreal.load_asset(f"/Game/Town/SM_{mesh}")
    if not asset:
        raise RuntimeError(f"There is no SM_{mesh}. Run import_town.py first")
    return asset


def put(mesh, x, y, z, yaw=0.0, dye=None, scale=(1, 1, 1), pitch=0.0, roll=0.0, folder="Town", accent=None, third=None):
    """Places a piece, in up to three colors of its own."""
    asset = piece(mesh)
    actor = place_mesh(asset, x, y, z, unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    actor.set_actor_scale3d(unreal.Vector(*scale))
    actor.set_folder_path(folder)
    part = actor.static_mesh_component
    for index, color in ((0, dye), (4, accent), (8, third)):
        if color:
            part.set_default_custom_primitive_data_vector4(index, vector4(rgb(color)))
    return actor


def ground(x0, x1, y0, y1, top, thick, dye, material=SLABS):
    actor = put("Block", (x0 + x1) / 2, (y0 + y1) / 2, top, dye=dye,
                scale=((x1 - x0) / 100, (y1 - y0) / 100, thick / 100), folder="Ground")
    actor.static_mesh_component.set_material(0, unreal.load_asset(material))
    return actor


def spawn(kind, x, y, z, yaw=0.0, folder="Game"):
    actor = editor.spawn_actor_from_class(kind, unreal.Vector(x, y, z), unreal.Rotator(yaw=yaw))
    actor.set_folder_path(folder)
    return actor


def breakable(mesh, event, x, y, z, yaw=0.0):
    """Something loose that breaks when it falls far enough."""
    actor = spawn(unreal.Breakable, x, y, z, yaw, folder="Loose")
    actor.static_mesh_component.set_static_mesh(piece(mesh))
    for name, value in dict(event_tag=liman_assets.tag(f"World.Event.Broken.{event}"), pieces=piece(f"{mesh}Pieces"),
                            sound=unreal.load_asset(f"/Game/Audio/World/MS_{event}Break")).items():
        actor.set_editor_property(name, value)


def effect(name, x, y, z, folder="Effects"):
    """Particles that are always there."""
    actor = spawn(unreal.NiagaraActor, x, y, z, folder=folder)
    actor.get_component_by_class(unreal.NiagaraComponent).set_asset(unreal.load_asset(f"/Game/Effects/{name}"))
    return actor


def paving(mesh, z, dye, material):
    """The uneven top of a piece of ground. It is what one walks on."""
    actor = put(mesh, 0, 0, z, dye=dye, folder="Ground")
    actor.static_mesh_component.set_material(0, unreal.load_asset(material))


class Country:
    """The land outside the towns, to ask how high and how level it is somewhere, how much sand there is and how thickly trees may stand.
    It is what make_land.py wrote down, so it must have run on this computer."""

    def __init__(self):
        path = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Blender", "Town", "land.bin"))
        if not os.path.exists(path):
            raise RuntimeError("There is no land.bin. Run Tools/run-blender.ps1 -Script Tools/blender/make_land.py first")
        numbers = array.array("f")
        with open(path, "rb") as file:
            numbers.frombytes(file.read())
        rows, cols = int(numbers[0]), int(numbers[1])
        self.cols, self.x, self.y = cols, numbers[2:2 + rows], numbers[2 + rows:2 + rows + cols]
        start = 2 + rows + cols
        self.fields = [numbers[start + k * rows * cols:start + (k + 1) * rows * cols] for k in range(4)]

    def ask(self, field, x, y):
        i = min(max(bisect.bisect_right(self.x, x) - 1, 0), len(self.x) - 2)
        k = min(max(bisect.bisect_right(self.y, y) - 1, 0), self.cols - 2)
        fx, fy = (x - self.x[i]) / (self.x[i + 1] - self.x[i]), (y - self.y[k]) / (self.y[k + 1] - self.y[k])
        a = i * self.cols + k
        return (field[a] * (1 - fy) + field[a + 1] * fy) * (1 - fx) + (field[a + self.cols] * (1 - fy) + field[a + self.cols + 1] * fy) * fx

    def height(self, x, y):
        return self.ask(self.fields[0], x, y)

    def level(self, x, y):
        return self.ask(self.fields[1], x, y)

    def sand(self, x, y):
        return self.ask(self.fields[2], x, y)

    def trees(self, x, y):
        return self.ask(self.fields[3], x, y)


COUNTRY = Country()
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Blender", "Town", "ways.txt"), encoding="ascii") as places:
    WAYS = {name: tuple(map(float, where)) for name, *where in map(str.split, places)}   # where the pieces of town_ways.py belong


def country():
    """The land in tiles. Those the cat never comes near are only there to be seen."""
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Blender", "Town", "land.txt"), encoding="ascii") as file:
        for line in file:
            number, x, y = line.split()
            actor = put(f"Land{number}", float(x), float(y), 0, folder="Country")
            actor.tags = ["Land"]                                     # AUndergrowth plants on these
            tile = actor.static_mesh_component
            if abs(float(x)) > 40000 or abs(float(y)) > 90000:
                tile.set_collision_profile_name("NoCollision")
                tile.set_editor_property("affect_distance_field_lighting", False)


def land():
    inland()
    ground(-1500, 60, -EDGE, EDGE, QUAY, 500, "#fff3e0")
    ground(60, 1800, -EDGE, EDGE, QUAY, 500, "#fff0dc", SETTS)
    ground(1800, EDGE, -EDGE, EDGE, TERRACE, 800, "#fff4e4", SCALES)
    paving("PavingQuay", QUAY, "#fff3e0", SLABS)
    paving("PavingLane", QUAY, "#fff0dc", SETTS)
    paving("PavingTerrace", TERRACE, "#fff4e4", SCALES)
    country()
    for i in range(30):
        put("QuayEdge", -1500, -EDGE + 200 + i * 400, QUAY, folder="Ground")
    for y in (1200, -4100):
        put("Stairs", 960, y, QUAY)
    for y, yaw in ((4950, 180), (5550, 0)):
        put("Rocks", -1610, y, SEA + 12, yaw=yaw, folder="Waterfront")
    # A low wall along the terrace, open where the stairs arrive.
    y = -EDGE + 200
    while y < EDGE:
        if min(abs(y - 1200), abs(y + 4100)) > 520:
            put("Parapet", 1830, y, TERRACE)
        y += 400
    for i in range(8):
        put("PierPiece", -1700 - i * 400, -1100, QUAY, folder="Pier")
    for y in (-1500, -1100, -700):
        put("PierPiece", -4900, y, QUAY, yaw=90, folder="Pier")

    sea = put("Sea", -1500, 0, SEA, folder="Ground").static_mesh_component
    sea.set_collision_profile_name("NoCollision")
    # Foam grows where the nearest solid thing is close, so the sea itself must not count as one.
    for name, value in dict(cast_shadow=False, affect_distance_field_lighting=False, bounds_scale=1.01).items():
        sea.set_editor_property(name, value)


WALLS, LANE = [], []                                                  # where houses stand: x, and from which y to which; those with shops on the lane
RAILS = []                                                            # balconies to hang flowers from: x, y, z and which way they face


# Every house has a color for its walls, one for its shutters and flower boxes and one for its door. Walls are lime wash: white, cream, sand, ochre and
# faded terracotta, as lime and earth give. The strong colors are on small things: shutters, doors, flowers, cloth.
FRONT = [("Bay", 1000, "#ead9b8", "#2f7f93", "#a4523f"), ("Small", 800, "#dcbb9f", "#4c7a5a", "#2f6d8c"), None, ("Tall", 900, "#ebe5d8", "#2f78a8", "#2f78a8"), ("Flat", 1100, "#e8d9b8", "#3c8f84", "#a4523f")]
FRONT2 = [("Small", 800, "#d3a68c", "#3c7a70", "#dcae4e"), ("Bay", 1000, "#e9e2d2", "#b8543f", "#2f6d8c"), None, ("Tall", 900, "#e7c9ab", "#3a7ca6", "#8c4a34"), ("Flat", 1100, "#ece7db", "#4c8a66", "#d09a48"),
          ("Bay", 1000, "#e6d4b0", "#2f7f93", "#a4523f")]
BACK = [("Tall", 900, "#e8dabc", "#a4523f", "#2f6d8c"), ("Flat", 1100, "#ebe5d8", "#2f78a8", "#dcae4e"), ("Bay", 1000, "#d8b096", "#3c8f84", "#3a6fa4"), ("Small", 800, "#e8dcc0", "#4c7a5a", "#b8543f"),
        ("Tall", 900, "#dcb5a0", "#2f7f93", "#8c4a34"), ("Bay", 1000, "#e9e4d8", "#b8543f", "#2f7f93"), ("Flat", 1100, "#e5d0a8", "#3a7ca6", "#a4523f"), ("Small", 800, "#cbd6d6", "#2f6d8c", "#d09a48"),
        ("Tall", 900, "#ebe0c6", "#4c8a66", "#a4523f"), ("Bay", 1000, "#dab59a", "#2f78a8", "#3c7a70"), ("Small", 800, "#ece7db", "#b8543f", "#2f78a8")]


def inland():
    """Between the old town and the wood: the river with its pond and its fall, the bridges, the upper quarter and the mountain."""
    low, high = RIVER
    ground(-1500, 1800, high, -EDGE, QUAY, 500, "#fff3e0")
    ground(1800, EDGE, high, -EDGE, TERRACE, 800, "#fff4e4", SCALES)
    # The land has the beds. Water is a thin sheet in each, wider than it, so that its rim lies under the banks.
    for x0, x1, y0, y1, level in ((-1500, 1800, low, high, SEA), (1800, POND[0] - 700, low - 40, high + 40, POND_LEVEL + 1), (POND[0] - 960, POND[0] + 960, POND[1] - 880, POND[1] + 880, POND_LEVEL)):
        water = put("Block", (x0 + x1) / 2, (y0 + y1) / 2, level, scale=((x1 - x0) / 100, (y1 - y0) / 100, 0.01), folder="Ground")
        water.static_mesh_component.set_material(0, unreal.load_asset(STILL))
        water.static_mesh_component.set_collision_profile_name("NoCollision")
        water.static_mesh_component.set_editor_property("disallow_nanite", True)
    fall = put("Block", 1812, (low + high) / 2, TERRACE - 12, scale=(0.02, 3.4, 3.9), folder="Ground")
    fall.static_mesh_component.set_material(0, unreal.load_asset(FALL))
    fall.static_mesh_component.set_collision_profile_name("NoCollision")
    fall.static_mesh_component.set_editor_property("disallow_nanite", True)
    put("Footbridge", -800, (low + high) / 2, QUAY, folder="Bridge")
    put("Footbridge", 3600, (low + high) / 2, TERRACE - 4, folder="Bridge")
    put("Mountain", *PEAK, TERRACE, folder="Mountain")

    # The upper quarter: a lane of houses that face each other.
    for x, yaw, row in ((8700, 0, FRONT2), (6900, 180, FRONT)):
        y = 2250
        for piece_ in row[:4]:
            if piece_:
                kind, width, *look = piece_
                house(kind, x, y + width / 2, TERRACE, yaw=yaw, look=look)
                y += width + 40
    for x, y in ((7800, 2300), (7800, 3600), (7800, 4900)):
        put("Lamp", x, y, TERRACE, folder="Upper quarter")
    for x, y, yaw, dye in ((7750, 2950, 0, "#3f8c9c"), (7850, 4250, 180, "#c8705c")):
        put("Bench", x, y, TERRACE, yaw=yaw, folder="Upper quarter", dye=dye, accent="#ece2cc")

    # Bushes that hide the crack in the mountain's foot.
    t = math.radians(135)
    for far_, aside, size in ((2760, -130, 1.5), (2800, 40, 1.3), (2770, 180, 1.6), (2900, -40, 1.1)):
        put("Shrub", PEAK[0] + far_ * math.cos(t) - aside * math.sin(t), PEAK[1] + far_ * math.sin(t) + aside * math.cos(t), TERRACE - 4,
            yaw=aside, scale=(size, size, size), folder="Mountain").static_mesh_component.set_collision_profile_name("NoCollision")


def mountain_plants():
    """What clings to the mountain."""
    dice = random.Random(31)
    mountain, clinging, grassy = Land("Mountain"), [], []
    for i in range(2600):
        far_, angle = dice.uniform(300, 3300), dice.uniform(-math.pi, math.pi)
        px, py = far_ * math.cos(angle), far_ * math.sin(angle)
        if abs(math.degrees(angle) - 135) < 9:                        # the hidden way in
            continue
        try:
            z, level = mountain.at(px, py)
        except RuntimeError:
            continue
        if z > 60 and 0.3 < level < 0.8:                              # on the slopes, not on the path
            (clinging if i % 7 == 0 else grassy).append((PEAK[0] + px, PEAK[1] + py, TERRACE + z - 8, dice.uniform(0.6, 1.4), None))
    grow("Bushes on the mountain", "Shrub", clinging, dice, 0.2, 0.2, shadow=False, dark=0.12, petals="#d96ab0")
    grow("Grass on the mountain", "Tuft", grassy, dice, 0.18, 0.22, shadow=False)


def animals():
    """Who lives in the wood, on the meadows and in the dunes. Each stays around its place."""
    dice = random.Random(77)
    def place(kind, x, y, size=(0.92, 1.1)):
        made = spawn(unreal.load_asset(f"/Game/Animals/BP_{kind}").generated_class(), x, y, COUNTRY.height(x, y) + 5, dice.uniform(0, 360), folder="Animals")
        scale = dice.uniform(*size)
        made.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    for x, y in ((8300, -2500), (8550, -2250), (8050, -2750), (13100, -4600), (13350, -4350), (9700, 13500), (9950, 13750), (9500, 13900), (14600, 21500), (14300, 21800)):
        place("Deer", x, y, (0.72, 1.0))
    for x, y in ((8450, -2700), (13000, -4850), (9850, 13300), (14500, 21300)):
        place("Buck", x, y, (0.98, 1.08))
    for x, y in ((7250, -1250), (7500, -1050), (6500, -450), (10250, -4700), (10450, -4900), (12900, -3100), (6750, -9350), (6900, -9650), (6500, -9700), (9400, 9900), (9100, 6900), (10900, 11800), (15100, -900), (2500, -9400), (2900, -12200)):
        place("Rabbit", x, y)
    for x, y in ((7400, -2600), (8100, -3700), (9500, -4500), (11500, -3000), (12700, -5400), (11600, -7800), (7000, -8000), (8900, -1000), (8800, 12600), (11900, 14900)):
        place("Squirrel", x, y)
    for x, y in ((7900, -2300), (9350, -3900), (12900, -6300), (6100, -8800), (9300, 700), (10100, 10300)):
        place("Hedgehog", x, y)
    for x, y in ((6550, -100), (7050, -700), (10000, -5400), (11500, -5900), (5000, -8300), (3500, -8800), (8200, 8300), (9200, 10800)):
        place("Tortoise", x, y, (0.7, 1.25))
    for x, y in ((11300, -1300), (5900, -11500), (11500, 16200)):
        place("Fox", x, y)
    for x, y in ((7050, -900), (7600, -1700), (8300, -2450), (10200, -5000), (11700, -5700), (13100, -4500), (6700, -9500), (9600, 8300), (9000, 7700), (10300, 8900), (9500, 9900), (8900, -300), (15200, -1200), (12400, 11500)):
        place("Butterflies", x, y, (1, 1))


LAVENDER = (8300, 10900, 7100, 9500)                                  # the field by the tram: from which x to which, and y


def in_town(x, y):
    """Both towns and what is planted by hand around them."""
    return -1700 < x < 7650 and -6950 < y < 6350 or 2900 < x < 20000 and 26200 < y < 43300 or math.hypot(x - PEAK[0], y - PEAK[1]) < 3500


def wet(x, y, z):
    """In the pond, the river or the sea."""
    return z < -60 or z < 292 and 1700 < x < 12600 and -8300 < y < -4700


def what_grows():
    """The kind of ground in squares of 2 m, as AUndergrowth wants it: 1 meadow, 2 forest floor, 3 dunes, 4 at the water, 5 lavender, 6 bare sand, 7 the bottom of the sea, 0 nothing."""
    cell, (x0, x1), (y0, y1) = 200, (-9000, 26000), (-34000, 56000)
    bare = KEPT_CLEAR | BESIDE_PATHS
    kinds = bytearray()
    for i in range((x1 - x0) // cell):
        for k in range((y1 - y0) // cell):
            x, y = x0 + (i + 0.5) * cell, y0 + (k + 0.5) * cell
            z = COUNTRY.height(x, y)
            a, b = int(x0 + i * cell) // 100, int(y0 + k * cell) // 100
            if x < -1400 and z < -150:
                kinds.append(7 if -900 < z < -300 else 0)
            elif COUNTRY.sand(x, y) > 0.4 and -80 < z:
                kinds.append(6 if z < 105 or (a, b) in bare or COUNTRY.level(x, y) < 0.72 else 3)
            elif in_town(x, y) or wet(x, y, z) or COUNTRY.level(x, y) < 0.72 or any((a + da, b + db) in bare for da in (0, 1) for db in (0, 1)):
                kinds.append(0)
            elif LAVENDER[0] < x < LAVENDER[1] and LAVENDER[2] < y < LAVENDER[3]:
                kinds.append(5)
            elif z < 312 and math.hypot(x - POND[0], y - POND[1]) < 1500:
                kinds.append(4)
            else:
                kinds.append(2 if COUNTRY.trees(x, y) > 0.55 else 1)
    return kinds, (x0, y0), (y1 - y0) // cell, cell


SMALL = [  # mesh, ground, how many in 100 square meters, how patchy, size, seen from how far in cm
    ("Meadow", 1, 150, 0.0, (0.7, 1.25), 3800), ("Tuft", 1, 110, 0.0, (0.7, 1.5), 3000), ("TallGrass", 1, 60, 0.46, (0.7, 1.2), 4200), ("Poppies", 1, 50, 0.66, (0.7, 1.1), 5000), ("Daisies", 1, 50, 0.66, (0.7, 1.1), 4200), ("Lavender", 1, 40, 0.80, (0.6, 1.0), 5000),
    ("Fern", 2, 42, 0.42, (0.6, 1.35), 4500), ("Tuft", 2, 110, 0.0, (0.6, 1.3), 3200), ("Meadow", 2, 40, 0.42, (0.6, 1.0), 3000), ("Mushrooms", 2, 6, 0.6, (0.7, 1.3), 1800),
    ("BeachGrass", 3, 42, 0.40, (0.65, 1.35), 7000), ("Reeds", 4, 40, 0.56, (0.7, 1.15), 6000), ("TallGrass", 4, 60, 0.0, (0.7, 1.2), 4000), ("Lavender", 5, 190, 0.0, (0.8, 1.15), 7500),
    ("SeaGrass", 7, 75, 0.54, (0.7, 1.4), 3000), ("Starfish", 7, 1.6, 0.0, (0.7, 1.3), 1800), ("Stone", 7, 3, 0.0, (0.2, 0.7), 2600)]


def undergrowth():
    """Grass, ferns and flowers, which grow around the player."""
    kinds, corner, columns, cell = what_grows()
    grows = spawn(unreal.Undergrowth, 0, 0, 0, folder="Plants")
    made = []
    for mesh, where, many, patchy, size, seen in SMALL:
        kind = unreal.UndergrowthKind()
        for key, value in dict(mesh=piece(mesh), ground=where, many=float(many), patchy=patchy, size=unreal.Vector2D(*size), seen=float(seen)).items():
            kind.set_editor_property(key, value)
        made.append(kind)
    for key, value in dict(kinds=made, ground=list(kinds), corner=unreal.Vector2D(*corner), columns=columns, cell=float(cell)).items():
        grows.set_editor_property(key, value)
    unreal.log("Ground: " + ", ".join(f"{kinds.count(k)} of {k}" for k in range(8)))


def forest():
    """Pines, oaks, olives and cypresses, bushes, rocks and fallen trunks. Each keeps some room around it."""
    dice, taken = random.Random(31), set()
    found = {name: [] for name in ("StonePine", "RedPine", "Oak", "OliveTree", "Cypress", "OakBush", "Shrub", "Crag", "Stone", "Log")}

    def room(x, y, wide):
        """Whether nothing else stands so near. If so, the place is taken."""
        around = [(int((x + dx) // 100), int((y + dy) // 100)) for dx in range(-wide, wide + 1, 100) for dy in range(-wide, wide + 1, 100)]
        if any(spot in taken for spot in around):
            return False
        taken.update(around)
        return True

    def usable(x, y, steepest):
        z = COUNTRY.height(x, y)
        if in_town(x, y) or wet(x, y, z) or COUNTRY.level(x, y) < steepest or COUNTRY.sand(x, y) > 0.4 or not beside_the_line(x, y) or (int(x // 100), int(y // 100)) in BESIDE_PATHS:
            return None
        return None if LAVENDER[0] - 200 < x < LAVENDER[1] + 200 and LAVENDER[2] - 200 < y < LAVENDER[3] + 200 else z
    for _ in range(30000):
        x, y = dice.uniform(-1500, 25500), dice.uniform(-33000, 54000)
        thick, roll = COUNTRY.trees(x, y), dice.random()
        if roll > max(thick, 0.012) or (z := usable(x, y, 0.66)) is None or not room(x, y, 230 if thick > 0.3 else 500):
            continue
        near_town = max(0.0, 1 - math.hypot(x - 8000, y - 1000) / 6000)
        pick, grove = dice.random(), 0.5 + 0.5 * math.sin(x * 0.0011 + 1.7) * math.cos(y * 0.0009)
        if thick < 0.2:
            kind = "Oak" if pick < 0.45 else "OliveTree" if pick < 0.7 else "StonePine"
        elif z > 1500 or grove > 0.62:
            kind = "RedPine" if pick < 0.9 else "Cypress"
        elif grove > 0.36:
            kind = "StonePine" if pick < 0.72 else "Oak" if pick < 0.84 else "Cypress"
        else:
            kind = "Oak" if pick < 0.42 - 0.2 * near_town else "OliveTree" if pick < 0.72 else "RedPine" if pick < 0.92 else "Cypress"
        size = {"StonePine": (0.8, 1.25), "RedPine": (0.65, 1.2), "Oak": (0.75, 1.2), "OliveTree": (0.9, 1.6), "Cypress": (0.8, 1.35)}[kind]
        found[kind].append((x, y, z - 8, dice.uniform(*size), None))
    for kind, tries, wide, size, deep, steepest in (("Crag", 2600, 300, (0.6, 1.7), 30, 0.6), ("Log", 1500, 260, (0.7, 1.1), 12, 0.88), ("OakBush", 7000, 120, (0.6, 1.25), 4, 0.7), ("Shrub", 3000, 120, (0.7, 1.4), 3, 0.7), ("Stone", 4000, 60, (0.4, 1.8), 6, 0.6)):
        for _ in range(tries):
            x, y = dice.uniform(-1500, 21500), dice.uniform(-31000, 52000)
            thick = COUNTRY.trees(x, y)
            wanted = {"Crag": 0.10, "Log": 0.35 * (thick > 0.4), "OakBush": 0.08 + 0.5 * (0.1 < thick < 0.7), "Shrub": 0.12 * (thick < 0.3), "Stone": 0.25}[kind]
            if dice.random() < wanted and (z := usable(x, y, steepest)) is not None and room(x, y, wide):
                found[kind].append((x, y, z - deep, dice.uniform(*size), None))
    # A few where nobody misses them: along the paths, at the pond, and on the capes by the sea.
    for path in liman_layout.PATHS:
        line = liman_layout.smooth(path, 700, 120.0)
        for n in range(6, len(line) - 4, 9):
            (x, y), (x1, y1) = line[n], line[n + 1]
            side = dice.choice((-1, 1)) * dice.uniform(190, 330)
            long = math.hypot(x1 - x, y1 - y)
            x, y = x - (y1 - y) / long * side, y + (x1 - x) / long * side
            kind, wide, size = dice.choice((("Stone", 60, (0.6, 1.6)), ("OakBush", 90, (0.5, 0.9)), ("Log", 230, (0.6, 0.9)), ("Crag", 230, (0.45, 0.8))))
            if (z := usable(x, y, 0.8)) is not None and room(x, y, wide):
                found[kind].append((x, y, z - 7, dice.uniform(*size), None))
    shown = dict(StonePine="Stone pines", RedPine="Red pines", Oak="Oaks", OliveTree="Olives", Cypress="Cypresses", OakBush="Young oaks", Shrub="Wild oleander", Crag="Rocks", Stone="Stones", Log="Fallen trunks")
    for name, places in found.items():
        soft = name in ("OakBush", "Shrub")
        lying = name in ("Stone", "Crag", "Log")
        grow(shown[name], name, places, dice, 0.05 if lying else 0.14, 0.08 if lying else 0.16, petals="#e88aa8" if name == "Shrub" else None, solid=not soft, tilt=9 if name == "Stone" else 3)


def house(kind, x, y, z, yaw=0, look=None):
    wall, shutters, door = look
    put(f"House{kind}", x, y, z, yaw=yaw, dye=wall, accent=shutters, third=door)
    a, aside = math.radians(yaw), {"Tall": 0, "Small": 200}.get(kind)
    if aside is not None:
        for floor in range(1, 3 if kind == "Tall" else 2):
            RAILS.append((x - 477 * math.cos(a) - aside * math.sin(a), y - 477 * math.sin(a) + aside * math.cos(a), z + floor * 300 + 100, yaw))


def houses():
    for row, y in ((FRONT, -5900), (FRONT2, 520)):
        for piece in row:
            if not piece:
                y += 300                                              # An alley to the water.
                continue
            kind, width, *look = piece
            house(kind, 100, y + width / 2, QUAY, look=look)
            WALLS.append((100, y + 90, y + width - 90))
            LANE.append((width, y + width / 2))
            y += width + 40
    y = -5700
    for index, (kind, width, *look) in enumerate(BACK):
        if index != 6:                                                # the way out of town, to the wood and the upper quarter
            house(kind, 5350, y + width / 2, TERRACE, look=look)
            WALLS.append((5350, y + 90, y + width - 90))
        y += width + 30
    house("Flat", 2900, -5350, TERRACE, yaw=-90, look=("#e4cfa6", "#3a8ba0", "#a4523f"))
    house("Bay", 2700, 5350, TERRACE, yaw=90, look=("#ebe5d8", "#4c7a5a", "#3a74a8"))
    house("Small", 3900, 5350, TERRACE, yaw=90, look=("#d7ae93", "#2f7f93", "#dcae4e"))
    plants()
    for i in range(6):
        put("Cypress", 3900 + i * 190, -5750, TERRACE, yaw=i * 50, scale=(1, 1, 0.9 + i % 3 * 0.12))


PETALS = ("#e04e97", "#e0545f", "#c263e0", "#e8743f", "#e0407c", "#e880b8")   # bougainvillea comes in many colors


def over_the_street():
    """Umbrellas hang from wires over the bazaar, with lamps of colored glass between them."""
    def light_piece(mesh, *where, **look):
        """It hangs too high to be touched, and sways so little that its shadow need not. Only the posts of the wires are solid."""
        part = put(mesh, *where, folder="Umbrellas", **look).static_mesh_component
        if mesh != "Wires":
            part.set_collision_profile_name("NoCollision")
        part.set_editor_property("shadow_cache_invalidation_behavior", unreal.ShadowCacheInvalidationBehavior.RIGID)

    def hang(x):                                                      # how low a wire hangs, as in town_things.wires()
        t = (x - 600) / 1285
        return -110 * t * (1 - t)

    colors, dice = ("#e0546e", "#e09843", "#e0c843", "#69d367", "#57c5db", "#6c87e0", "#b16be0", "#e059a3"), random.Random(23)
    for low, high in ((-5350, -4650), (-3450, -1250), (250, 780), (1700, 4900)):
        y = low
        while y < high:
            top = QUAY + 490 + dice.uniform(-26, 26)
            light_piece("Wires", 600, y, top, dye="#e6dccb", accent=dice.choice(colors))
            for column in range(5):
                n, x = dice.randrange(len(colors)), 700 + column * 172 + dice.uniform(-22, 22)
                light_piece("Umbrella", x, y + (column % 2) * 82, top + hang(x) - 5, yaw=dice.uniform(0, 360), pitch=dice.uniform(-13, 13), roll=dice.uniform(-13, 13),
                    dye=colors[n], accent=colors[n] if dice.random() < 0.55 else colors[(n + dice.randrange(2, 6)) % 8])
            y += 164
    for x, row, low in ((1290, 1, -3450), (1290, 6, -3450), (1290, 11, -3450), (1290, 1, 250), (1290, 5, 1700), (1290, 9, 1700), (1290, 14, 1700), (640, 4, -3450), (640, 3, 1700), (640, 16, 1700), (640, 2, -5350)):
        light_piece("MosaicLamps", x, low + row * 164 + 41, QUAY + 392 + hang(x))


def climb(name, x, y, z, yaw=0.0, folder="Plants", **values):
    """Where claws hold. The values are those of AClimbArea; heights are of the middle of the cat, above the foot."""
    area = spawn(unreal.ClimbArea, x, y, z, yaw, folder=folder)
    area.set_actor_label(f"Climb {name}")
    for key, value in values.items():
        area.set_editor_property(key, value)


# Plants that lead somewhere are as high as that: the edge of a flat roof on the quay, or of the terrace, above the ground they grow on.
ROOF_EDGE, TERRACE_EDGE = 681, 364


def climbing_plant(kind, x, y, z, yaw, size):
    """A plant up a wall, for the cat to climb. It gets as high as where the front paws reach over the edge."""
    grown, middle = (569, -64) if kind == "Bougainvillea" else (538, -81)   # how high it was made, and where the middle of it is
    edge = ROOF_EDGE if (x, y) in ((-303, -2060), (-303, 4060)) else TERRACE_EDGE if x == 1797 else None
    tall = (edge - 15) / grown if edge else size
    put(kind, x, y, z, yaw=yaw, scale=(size, size, tall), folder="Plants", dye=PETALS[int(abs(y)) // 10 % len(PETALS)] if kind == "Bougainvillea" else None)
    side = 1 if yaw == 0 else -1
    climb(f"{kind} {x} {y}", x, y + side * middle * size, z, yaw, height=edge - 21 if edge else grown * size - 25, half_width=120 * size, depth=25 * size, leads_up=bool(edge))
    if kind == "Bougainvillea":
        effect("NS_Petals", x - 60 if yaw == 0 else x + 60, y, z)


def plants():
    """What grows along the walls: up them, in troughs, and between the stones."""
    for kind, x, y, z, yaw, size in (("Bougainvillea", -303, -5390, QUAY, 0, 1.0), ("Vine", -303, -2060, QUAY, 0, 0.95), ("Bougainvillea", -303, 1240, QUAY, 0, 1.05), ("Bougainvillea", 4947, -2700, TERRACE, 0, 1.1),
                                     ("Vine", 4947, 640, TERRACE, 0, 1.0), ("Bougainvillea", 4947, 3440, TERRACE, 0, 0.95), ("Vine", 503, -2950, QUAY, 180, 0.9), ("Bougainvillea", 503, 3540, QUAY, 180, 1.0),
                                     ("Vine", 1797, -900, QUAY, 0, 0.55), ("Bougainvillea", 1797, 2420, QUAY, 0, 0.55), ("Vine", 1797, 4420, QUAY, 0, 0.58),
                                     ("Bougainvillea", 1797, -2300, QUAY, 0, 0.58), ("Bougainvillea", 1797, 3350, QUAY, 0, 0.55), ("Bougainvillea", 4947, -4760, TERRACE, 0, 0.9), ("Bougainvillea", -303, -2990, QUAY, 0, 0.9), ("Bougainvillea", -303, 4060, QUAY, 0, 0.95)):
        climbing_plant(kind, x, y, z, yaw, size)
    for x, y, z in ((-335, -4620, QUAY), (-335, -1830, QUAY), (-335, 2470, QUAY), (-335, 4540, QUAY), (-335, -5120, QUAY), (-335, 700, QUAY), (-335, 3560, QUAY), (4915, -3100, TERRACE), (4915, 200, TERRACE), (4915, 2900, TERRACE), (4915, -4180, TERRACE), (4915, -1290, TERRACE), (4915, 1690, TERRACE)):
        put("Planter", x, y, z, folder="Plants")
    for y in (1200, -4100):                                           # pots on the steps, along the walls, and weeds in the corners
        for i, side in ((1, -1), (3, 1), (6, -1), (9, 1), (11, -1), (15, 1), (18, -1), (21, 1)):
            put("FlowerPot", 960 + 35 * i + 19, y + side * 281, QUAY + 12.5 * (i + 1), yaw=i * 50, folder="Plants")
        for i in range(2, 24, 3):
            put("Weeds", 960 + 35 * i, y + 297 * (1 if i % 2 else -1), QUAY + 12.5 * i, yaw=90 if i % 2 else -90, scale=(0.45, 0.45, 0.5), folder="Plants")
    dice = random.Random(4)
    for x, z, yaw, low, high in ((-309, QUAY, 0, -5850, 5400), (509, QUAY, 180, -5850, 5400), (1793, QUAY, 0, -3500, 5800), (4941, TERRACE, 0, -5650, 5500), (1862, TERRACE, 0, -5800, 5800)):
        y = low
        while y < high:
            stairs, wall = min(abs(y - 1200), abs(y + 4100)) < 450, any(low - 60 < y < high + 60 for at, low, high in WALLS if at == (100 if x < 1000 else 5350))
            if not stairs if x in (1793, 1862) else wall:
                size = dice.uniform(0.7, 1.25)
                put("Weeds", x, y, z, yaw=yaw, scale=(size, size, size * dice.uniform(0.7, 1.1)), folder="Plants")
            y += dice.uniform(190, 620)
    for x, y, yaw in ((2700, -350, 0), (3350, 480, 70), (3900, -420, 130), (3100, -760, 200)):
        put("FallenLeaves", x, y, TERRACE + 2, yaw=yaw, folder="Plants")


class Land:
    """The shape of a piece of land, to ask how high and how level it is somewhere. All in the piece's own coordinates."""

    def __init__(self, mesh):
        self.shape = unreal.DynamicMesh()
        unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(piece(mesh), self.shape, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
        _, self.tree = unreal.GeometryScript_MeshSpatial.build_bvh_for_mesh(self.shape)

    def at(self, x, y):
        _, hit, _ = unreal.GeometryScript_MeshSpatial.find_nearest_ray_intersection_with_mesh(self.shape, self.tree, unreal.Vector(x, y, 9000), unreal.Vector(0, 0, -1), unreal.GeometryScriptSpatialQueryOptions())
        if not hit.get_editor_property("hit"):
            raise RuntimeError(f"No land at {x:.0f}, {y:.0f}")
        level = unreal.GeometryScript_MeshQueries.get_triangle_face_normal(self.shape, hit.get_editor_property("hit_triangle_id"))
        return hit.get_editor_property("hit_position").z, abs((level[0] if isinstance(level, tuple) else level).z)


def grow(name, mesh, places, dice, lean=0.14, light=0.16, shadow=True, dark=0.0, petals=None, solid=False, tilt=4):
    """Many of one plant. Each place is x, y, z, size and which way it faces, or None for any way. No two have the same size, turn or color.
    Those that cast no shadow are too pale inside, so they can be made darker. `solid` ones are bumped into and climbed."""
    if not places:
        return
    actor = spawn(unreal.Greenery, 0, 0, 0, folder="Plants")
    actor.set_actor_label(name)
    if mesh in ("StonePine", "RedPine", "Oak", "Cypress"):
        actor.tags = ["Trees"]                                        # squirrels climb them
    many = actor.get_component_by_class(unreal.InstancedStaticMeshComponent)
    many.set_static_mesh(piece(mesh))
    if solid:
        many.set_collision_profile_name("BlockAll")
    if petals:
        many.set_default_custom_primitive_data_vector4(0, vector4(rgb(petals)))
    # Far leaves stand still. Near ones sway, but not their shadows: drawing those anew for every picture took 3 ms in the wood.
    for key, value in dict(world_position_offset_disable_distance=3000, cast_shadow=shadow, shadow_cache_invalidation_behavior=unreal.ShadowCacheInvalidationBehavior.RIGID).items():
        many.set_editor_property(key, value)
    turns = []
    for x, y, z, size, yaw in places:
        turn = unreal.Rotator(roll=dice.uniform(-tilt, tilt), pitch=dice.uniform(-tilt, tilt), yaw=dice.uniform(0, 360)) if yaw is None else unreal.Rotator(yaw=yaw)
        turns.append(unreal.Transform(unreal.Vector(x, y, z), turn, unreal.Vector(size * dice.uniform(0.92, 1.08), size * dice.uniform(0.92, 1.08), size * dice.uniform(0.85, 1.15))))
    many.add_instances(turns, False, True)
    for i in range(len(turns)):
        many.set_custom_data_value(i, 0, dice.uniform(-lean, lean))
        many.set_custom_data_value(i, 1, dice.uniform(-light, light) - dark)
    unreal.log(f"{name}: {len(turns)}")


def greenery():
    """Oleander and grass along the walls and in the alleys, and flowers over rails."""
    dice = random.Random(11)
    # In town. Paws and people walk through these, so they keep to the walls.
    clear_of_stairs = lambda y, room=430: min(abs(y - 1200), abs(y + 4100)) > room
    tufts, bushes = [], []
    for x, z, low, high in ((-311, QUAY, -5850, 5650), (511, QUAY, -5850, 5650), (1791, QUAY, -5900, 5900), (1860, TERRACE, -5900, 5900), (4939, TERRACE, -5650, 5650)):
        y = low
        while y < high:
            house_there = any(a - 50 < y < b + 50 for at, a, b in WALLS if at == (100 if x < 1000 else 5350))
            if clear_of_stairs(y) if x in (1791, 1860) else house_there:
                tufts.append((x + dice.uniform(-5, 5), y, z, dice.uniform(0.45, 1.05), None))
            y += dice.uniform(45, 330)
    for x, y, z in ((-352, -4990, QUAY), (-350, -3380, QUAY), (-355, 640, QUAY), (-350, 3350, QUAY), (-350, 5240, QUAY), (1745, -5500, QUAY), (1750, -1130, QUAY), (1748, 560, QUAY), (1750, 3260, QUAY), (1752, 5400, QUAY),
                    (1905, -5300, TERRACE), (1905, -3250, TERRACE), (1902, -900, TERRACE), (1905, 330, TERRACE), (1905, 3700, TERRACE), (1905, 4900, TERRACE), (4890, -3260, TERRACE), (4895, -640, TERRACE), (4890, 2660, TERRACE), (4890, 4420, TERRACE),
                    (30, -3945, QUAY), (190, -3790, QUAY), (60, 2430, QUAY), (250, 2590, QUAY)):
        bushes.append((x, y, z - 2, dice.uniform(0.62, 0.98), None))
    grow("Grass in town", "Tuft", tufts, dice, 0.18, 0.2)
    grow("Oleander in town", "Shrub", bushes, dice, 0.12, 0.12)
    over = [(x, y, z, dice.uniform(0.82, 1.05), yaw) for i, (x, y, z, yaw) in enumerate(RAILS) if i % 6 != 5]
    over += [(1806, y, TERRACE + 64, dice.uniform(0.9, 1.35), 0) for y in (-5480, -5060, -3350, -2390, -1690, -260, 430, 3560, 4010, 5010, 5420)]
    for i, petals in enumerate(PETALS):
        if over[i::len(PETALS)]:
            grow(f"Bougainvillea over rails {i + 1}", "Cascade", over[i::len(PETALS)], dice, 0.10, 0.12, petals=petals)

    for i, (x, y) in enumerate(((2560, 3930), (3480, 4330), (3450, -4350), (2420, -3560), (4560, 2950))):
        put("OliveTree", x, y, TERRACE - 2, yaw=i * 77, scale=(1 + i % 3 * 0.1,) * 3, folder="Plants")
    for i, y in enumerate((-5150, -3330, -1960, 960, 2130, 3520, 4880)):
        size = 0.86 + i * 5 % 7 * 0.045
        put("Palm", -640, y, QUAY - 2, yaw=i * 101, scale=(size, size, size), folder="Plants")


def life():
    """What moves by itself: spray where waves break, and dust in the sun."""
    for x, y, open_ in ((-1720, 4950, 1.1), (-1720, 5550, 1.1), (-3150, 7300, 1.25), (-3300, 8900, 1.25)):   # rocks and capes
        effect("NS_Spray", x, y, SEA + 4).set_actor_scale3d(unreal.Vector(open_, open_, open_))
    for i in range(27):                                               # the whole quay, 4 m at a time. Boats and the pier shelter what is behind them.
        y = -5300 + i * 400
        if min(abs(y - b) for b in (-1100, -4300, -2400, 2700)) > 260 and min(abs(y - b) for b in (-5080, 4950, 5550)) > 150:
            effect("NS_Spray", -1562, y, SEA + 4)
    for i in range(5):                                                # the posts of the pier, on both sides
        for y in (-1300, -900):
            effect("NS_Spray", -2350 - i * 620, y, SEA + 4).set_actor_scale3d(unreal.Vector(0.62, 0.62, 0.62))
    effect("NS_Spray", -5110, -1100, SEA + 4)
    for x, y, z in ((1150, -4700, QUAY), (1130, -3000, QUAY), (1130, -1400, QUAY), (1130, 200, QUAY), (1130, 2550, QUAY), (1130, 4300, QUAY), (60, -3870, QUAY), (60, 2550, QUAY), (3100, -2250, TERRACE), (3300, 0, TERRACE), (-600, -700, QUAY)):
        effect("NS_Motes", x, y, z)


def shop_lights():
    """A warm bulb in every shop on the lane."""
    for width, y in LANE:
        count = width // 270
        for i in range(count):
            if i != count // 2:
                bulb = spawn(unreal.PointLight, 440, y + (i - (count - 1) / 2) * width / count, QUAY + 205, folder="Light").get_component_by_class(unreal.PointLightComponent)
                for name, value in dict(intensity_units=unreal.LightUnits.CANDELAS, attenuation_radius=420.0, source_radius=6.0, cast_shadows=False, light_color=unreal.Color(r=255, g=211, b=155, a=255)).items():
                    bulb.set_editor_property(name, value)
                bulb.set_mobility(unreal.ComponentMobility.MOVABLE)
                bulb.set_intensity(3.4)


def bazaar():
    for i, (y, dye) in enumerate(((-3300, "#e05463"), (-2750, "#56b8d8"), (-2050, "#5bc875"), (-1500, "#e0ab43"), (-300, "#db5094"), (250, "#4a94ac"),
                                  (2200, "#e0774a"), (2800, "#4cc0ad"), (3700, "#e0bc43"))):
        put("Stall", 1430, y, QUAY, dye=dye, folder="Bazaar")
        put("Crate", 1560, y + 175, QUAY, yaw=i * 23, folder="Bazaar")
        if i % 2:
            put("Barrel", 1450, y + 210, QUAY, folder="Bazaar")
        if i % 3 != 1:
            put("Sacks", 1345, y - 178, QUAY, yaw=i * 40, folder="Bazaar")
    # A boat out of the water for the winter, half painted, where the quay opens to the bazaar.
    put("BoatStand", 640, -900, QUAY, yaw=64, folder="Boatyard")
    put("Boat", 640, -900, QUAY + 23, yaw=64, dye="#57b3db", accent="#e05f8e", folder="Boatyard")
    for kind, x, y, yaw in (("NetPile", 330, -1430, 35), ("FishCrate", 210, -1385, 10), ("FishCrate", 214, -1330, 96), ("Barrel", 250, -1500, 0), ("RopeCoil", 420, -640, 0), ("Planter", 640, 330, 90), ("Lamp", 560, 140, 0)):
        put(kind, x, y, QUAY, yaw=yaw, folder="Boatyard")
    put("FishCrate", 212, -1362, QUAY + 21, yaw=17, folder="Boatyard")
    for i in range(5):
        put("Rug" + ("", "2", "3", "4", "")[i], 1794, -2500 + i * 175, 60, folder="Bazaar")
    for y in (-3000, -1700, 0, 2500):
        put("Garland", 860, y, 420, yaw=90, folder="Bazaar")
    for i, y in enumerate((-3480, -3400, 1980, 2060)):
        breakable("FlowerPot", "Pot", 560, y, QUAY)


# Where a mouse potters, which way it looks, and where it can hide: under the sacks and the crates of the stalls.
MICE = [
    ((1180, -3300), 90, [(1345, -3478), (1560, -3125)]),
    ((1170, -2100), -90, [(1345, -2228), (1560, -1875)]),
    ((1190, -1560), 90, [(1345, -1678), (1560, -1325)]),
    ((1180, 90), -90, [(1345, 72), (1560, 425)]),
    ((1170, 2120), 90, [(1345, 2022), (1560, 2375)]),
]


def mice():
    kind = unreal.load_asset("/Game/Animals/BP_Mouse").generated_class()
    for (x, y), yaw, burrows in MICE:
        mouse = spawn(kind, x, y, QUAY, yaw=yaw, folder="Animals")
        turn = math.radians(-yaw)  # Burrows are told from the mouse's own point of view.
        mouse.set_editor_property("burrows", [unreal.Vector(math.cos(turn) * (bx - x) - math.sin(turn) * (by - y),
                                                            math.sin(turn) * (bx - x) + math.cos(turn) * (by - y), 0) for bx, by in burrows])


def dog():
    """Lies in the middle of the bazaar lane, where a cat in a hurry comes past."""
    spawn(unreal.load_asset("/Game/Animals/BP_Dog").generated_class(), 900, -620, QUAY, yaw=-70, folder="Animals")


def rival():
    """Sits in the open between the benches and the fountain, and thinks the square is his."""
    spawn(unreal.load_asset("/Game/Animals/BP_Pasha").generated_class(), 3600, 1150, TERRACE + 18, yaw=-120, folder="Animals")


def waterfront():
    for i in range(10):
        y = -5400 + i * 1200
        if abs(y + 1100) > 300:
            put("Bollard", -1410, y, QUAY, folder="Waterfront")
    for y, dye, accent in ((-5000, "#3f8c9c", "#ece2cc"), (-3100, "#c8705c", "#ece2cc"), (1300, "#4f8f78", "#e6c77c"), (3300, "#8878ac", "#ece2cc"), (4700, "#d0984a", "#ece2cc")):
        put("Bench", -1180, y, QUAY, yaw=180, folder="Waterfront", dye=dye, accent=accent)
    for y in (-4400, -1900, 200, 2300, 4100):
        put("Lamp", -1250, y, QUAY, folder="Waterfront")
    # Moored two metres off, as far as a cat likes to leap.
    for (x, y, yaw), (dye, accent) in zip(BOATS, (("#5c9ae0", "#e0c643"), ("#e0556c", "#53c8d2"), ("#4ec4a1", "#e08e43"), ("#e0b543", "#d54c97"), ("#9a6be0", "#e0cc52"))):
        put("Boat", x, y, SEA - 38, yaw=yaw, dye=dye, accent=accent, folder="Waterfront")
    for x, y, yaw in ((-1330, -4520, 20), (-1310, -2820, 200), (-1320, 3050, 75), (-4820, -760, 120)):
        put("NetPile", x, y, QUAY, yaw=yaw, folder="Waterfront")
    for x, y, yaw in ((-1345, -4390, 80), (-1300, 2920, 15), (-1335, 1050, 95)):
        put("FishCrate", x, y, QUAY, yaw=yaw, folder="Waterfront")
        put("FishCrate", x + 4, y + 3, QUAY + 21, yaw=yaw + 7, folder="Waterfront")
    for x, y, yaw in ((-1360, -3560, 0), (-1350, 1660, 60), (-4780, -1330, 30), (-1375, 4060, 100)):
        put("RopeCoil", x, y, QUAY, yaw=yaw, folder="Waterfront")
    # Things left on the pier. The small stack is the way up to a trinket.
    put("Crate", -4960, -1640, QUAY, yaw=8, folder="Pier")
    put("Crate", -4895, -1648, QUAY, yaw=-5, folder="Pier")
    put("Crate", -4930, -1640, QUAY + 60, yaw=20, scale=(0.8, 0.8, 0.6), folder="Pier")
    put("Barrel", -4960, -560, QUAY, folder="Pier")
    put("Lamp", -4960, -1250, QUAY, folder="Pier")
    put("Lighthouse", -11500, 5200, SEA + 80, folder="Far away")
    for x, y, yaw, size in HILLS:
        put("Hill", x, y, SEA, yaw=yaw, scale=(size, size, size), folder="Far away")


def square():
    put("PlaneTree", 3350, -150, TERRACE, folder="Square")
    climb("plane tree", 3361, -150, TERRACE, folder="Square", height=392, lowest=30, radius=40, radius_at_top=37)
    put("Fountain", 3100, 1700, TERRACE, folder="Square")
    for x, y, yaw, dye, accent in ((2900, 500, 90, "#c0605a", "#ece2cc"), (3800, 500, 90, "#4a88ac", "#ece2cc"), (3350, -900, -90, "#5c9488", "#e6c77c")):
        put("Bench", x, y, TERRACE, yaw=yaw, folder="Square", dye=dye, accent=accent)
    for x, y in ((2150, -300), (2150, 2300), (4500, -1200), (4500, 1800), (2150, -2900)):
        put("Lamp", x, y, TERRACE, folder="Square")
    for i, (x, y) in enumerate(((2500, -1700), (3100, -1600), (2450, -2500), (3700, -2050), (3200, -2950))):
        put("Table", x, y, TERRACE, folder="Tea garden")
        for dx, dy in ((68, 0), (-68, 8), (6, 70)):
            put("Stool", x + dx, y + dy, TERRACE, yaw=dx + dy, folder="Tea garden")
        for dx, dy in ((20, 5), (-18, -14), (-8, 22)):
            breakable("TeaGlass", "Glass", x + dx, y + dy, TERRACE + 71, yaw=dx * 7)
    for x, y, yaw in ((2650, -1980, 78), (3350, -2420, 96)):          # bulbs over the tables
        put("Lights", x, y, TERRACE + 330, yaw=yaw, folder="Tea garden")
        for side in (-1, 1):
            a = math.radians(yaw)
            put("Lamp", x - side * 400 * math.sin(a), y + side * 400 * math.cos(a), TERRACE, folder="Tea garden")
    # The sun is low: shade falls 3.5 m further on. So the parasols stand that far from the tables, and leave the view of them free.
    for x, y, dye in ((2173, -1832, "#c8604f"), (3373, -2182, "#4a94ac"), (2873, -3082, "#dba94e"), (2950, 1010, "#d08a80"), (2330, 2990, "#8878ac")):
        put("Parasol", x, y, TERRACE, yaw=x % 40, dye=dye, folder="Tea garden")
    put("IceCreamCart", 2450, 2900, TERRACE, folder="Square")
    for i in range(5):
        breakable("FlowerPot", "Pot", 1830, 2000 + i * 260, TERRACE + 64)
    for x, y in ((2300, -4700), (4300, 3900), (4400, -3600)):
        put("Cypress", x, y, TERRACE, folder="Square")


PEOPLE = [
    # name, on screen, place, walks to, grumpy
    ("Ayse", "Ayşe", (980, -2300, QUAY), [(0, -700), (0, 600)], False),
    ("Kemal", "Kemal", (-4880, -1050, QUAY), [(0, -190), (0, 170)], True),
    ("Elif", "Elif", (-900, 2400, QUAY), [(0, -900), (0, 900)], False),
    ("Osman", "Osman", (2850, -2100, TERRACE), [(0, -200), (150, 100)], True),
    ("Zeynep", "Zeynep", (-900, -3700, QUAY), [(0, -1100), (0, 1100)], False),
    ("Deniz", "Deniz", (2330, 2650, TERRACE), [], False),  # waiting for ice cream
    # Across the bay, in suits.
    ("Selin", "Selin", (5030, 33000, CITY_LEVEL), [(0, -700), (0, 700)], False),
    ("Mert", "Mert", (7700, 29700, CITY_LEVEL), [(0, -1700), (0, 1700)], False),
    ("Derya", "Derya", (4020, 38500, CITY_LEVEL), [(0, -2500), (0, 2500)], False),
    ("Cem", "Cem", (9100, 33520, CITY_LEVEL), [(-600, 0), (600, 0)], False),
    ("Burak", "Burak", (6540, 32780, CITY_LEVEL), [], False),  # waiting for his coffee
]


def people():
    for name, shown, (x, y, z), walk, grumpy in PEOPLE:
        person = spawn(unreal.load_asset(f"/Game/NPC/BP_{name}").generated_class(), x, y, z + 92, yaw=180, folder="People")
        person.set_actor_label(name)
        person.set_editor_property("display_name", shown)
        person.set_editor_property("stroll_points", [unreal.Vector(dx, dy, 0) for dx, dy in walk])
        mood = person.get_component_by_class(unreal.MoodTrustComponent)
        mood.set_editor_property("grumpy", grumpy)
        mood.set_editor_property("person_id", name)


GREETING = [
    "So. You're the one from the lemon crate.",
    "Kaptan. Eleven winters on this quay, and nine of them with one eye. Don't ask.",
    "Listen. The town is voting on a cat house. A roof, a blanket, out of the wind. Right here, beside me.",
    "Most of them haven't made up their minds. I'm too old to be charming. You're not.",
]
RESTING = ["Out of the wind, a warm blanket, and a view of the boats. Not bad for a cat from a lemon crate."]


def kaptan():
    """The old cat who gives the missions, where the game begins, and the house that is built beside him in the end."""
    him = spawn(unreal.load_asset("/Game/Cat/BP_Kaptan").generated_class(), -430, -500, QUAY + 21, yaw=-160, folder="Kaptan")
    him.set_actor_label("Kaptan")
    him.set_actor_scale3d(unreal.Vector(1.12, 1.12, 1.12))
    for name, value in dict(person_id="Kaptan", display_name="Kaptan", whereabouts="The old cat on the quay, by the crates",
                            greeting=GREETING, resting=RESTING).items():
        him.set_editor_property(name, value)
    put("Crate", -330, -360, QUAY, yaw=12, folder="Kaptan")
    put("Crate", -395, -345, QUAY, yaw=-9, folder="Kaptan")
    put("Crate", -355, -350, QUAY + 60, yaw=31, scale=(0.75, 0.75, 0.75), folder="Kaptan")
    put("Barrel", -262, -330, QUAY, folder="Kaptan")
    home = spawn(unreal.ShownAfter, -330, -690, QUAY, yaw=12, folder="Kaptan")
    home.static_mesh_component.set_static_mesh(piece("CatHouse"))
    everything = unreal.GameplayTagContainer()
    everything.import_text("(GameplayTags=(" + ",".join(f'(TagName="Mission.{name}")' for name in STORY) + "))")
    home.set_editor_property("missions", everything)


def sunny_spots():
    for name, shown, x, y, z, dye in (("Quay", "The quay", -1190, 500, QUAY, "#c9583f"), ("Terrace", "The terrace", 2010, 420, TERRACE, "#e0b04a"),
                                      ("Pier", "The end of the pier", -4790, -1540, QUAY, "#3f8f97"),
                                      ("Roof", "The roof above the quay", -190, -2280, QUAY + 604, "#7a5a9a")):
        spot = spawn(unreal.SunnySpot, x, y, z, folder="Kaptan")
        spot.set_actor_label(f"Sunny{name}")
        cushion = spot.get_component_by_class(unreal.StaticMeshComponent)
        cushion.set_static_mesh(piece("Cushion"))
        cushion.set_default_custom_primitive_data_vector4(0, vector4(rgb(dye)))
        spot.set_editor_property("event_tag", liman_assets.tag(f"World.Event.Rest.{name}"))
        spot.set_editor_property("display_name", shown)


def gliding():
    """The hang glider on top of the mountain, the warm air that holds it up, and the five feathers."""
    top = TERRACE + 2400
    glider = spawn(unreal.HangGlider, PEAK[0] - 300, PEAK[1], top + 40, 180, folder="Gliding")
    glider.get_editor_property("body").set_static_mesh(piece("HangGlider"))
    airspace = glider.get_editor_property("airspace")
    airspace.set_editor_property("min", unreal.Vector2D(-10000, -10500))
    airspace.set_editor_property("max", unreal.Vector2D(15000, 5300))
    glider.set_editor_property("airspace", airspace)
    for name, x, y, z, radius, height in (("the square", 3400, -200, TERRACE, 800, 2600), ("the beach", -600, -8800, QUAY, 800, 2200), ("the wood", 5200, -4500, TERRACE, 800, 2600),
                                          ("the mountain", 9600, 1200, TERRACE, 700, 2900), ("the sea", -5500, -3000, SEA, 900, 2000)):
        air = spawn(unreal.Updraft, x, y, z, folder="Gliding")
        air.set_actor_label(f"Warm air over {name}")
        air.set_editor_property("radius", radius)
        air.set_editor_property("height", height)
        for i in range(8):                                            # dust that turns in it shows where it is
            effect("NS_Motes", x + radius * 0.5 * math.cos(i * 2.4), y + radius * 0.5 * math.sin(i * 2.4), z + 200 + i * height / 9)
    for name, x, y, z in (("Summit", 10200, 3300, top - 150), ("Wood", 5200, -4500, TERRACE + 1500), ("Quay", -600, -600, QUAY + 700),
                          ("Beach", -600, -8800, QUAY + 900), ("Sea", -6500, -2200, SEA + 700)):
        one = spawn(unreal.Feather, x, y, z, folder="Gliding")
        one.set_actor_label(f"Feather {name}")
        one.set_editor_property("event_tag", liman_assets.tag(f"World.Event.Feather.{name}"))
        one.get_editor_property("body").set_static_mesh(piece("Feather"))
        one.set_actor_scale3d(unreal.Vector(2.2, 2.2, 2.2))


HOUSE = (7800, 5500)                                                  # the house at the end of the upper quarter's lane


def open_house():
    """The window left open, the crate under it, and light in the room."""
    x, y = HOUSE
    put("OpenHouse", x, y, TERRACE, folder="Upper quarter")
    put("Crate", x, y - 305, TERRACE, folder="Upper quarter")
    for dx, dy, z, strength, far in ((0, 0, 230, 40.0, 520.0), (-150, 150, 130, 8.0, 260.0), (0, -340, 250, 22.0, 560.0)):   # the last one over the window, outside
        lamp = spawn(unreal.PointLight, x + dx, y + dy, TERRACE + z, folder="Light").get_component_by_class(unreal.PointLightComponent)
        for name, value in dict(intensity_units=unreal.LightUnits.CANDELAS, attenuation_radius=far, source_radius=10.0, light_color=unreal.Color(r=255, g=206, b=148, a=255)).items():
            lamp.set_editor_property(name, value)
        lamp.set_mobility(unreal.ComponentMobility.MOVABLE)
        lamp.set_intensity(strength)


def night_club():
    """The room in the mountain, its light and music, and the cats in it."""
    x, y = PEAK
    put("ClubRoom", x, y, TERRACE, folder="Club")
    club = spawn(unreal.Club, x, y, TERRACE, folder="Club")
    club.set_editor_property("music", unreal.load_asset("/Game/Audio/Music/Club/SW_KittenRave"))
    coats = [unreal.get_default_object(unreal.load_asset(path).generated_class()).get_component_by_class(unreal.CatPoseComponent)
             for path in ("/Game/Cat/BP_Cat", "/Game/Animals/BP_Pasha")]

    def cat(label, far, angle, height, yaw, coat, size, style, disc=False):
        a = math.radians(angle)
        one = spawn(unreal.DancingCat, x + far * math.cos(a), y + far * math.sin(a), TERRACE + height, yaw, folder="Club")
        one.set_actor_label(label)
        pose = one.get_editor_property("pose")
        for value in ("mesh", "fur", "fur_binding", "looks", "tufts", "collar"):
            pose.set_editor_property(value, coats[coat].get_editor_property(value))
        pose.set_editor_property("relative_scale3d", unreal.Vector(1.2 * size, 1.2 * size, 1.2 * size))
        one.set_editor_property("style", style)
        one.set_editor_property("disc", disc)

    for i, (far, angle, coat, size) in enumerate(((150, 20, 0, 1.0), (260, 80, 1, 0.9), (210, 185, 0, 0.8), (330, 250, 1, 1.05), (120, 290, 0, 0.9), (330, 350, 0, 1.1), (360, 205, 1, 0.85))):
        cat(f"Dancer {i + 1}", far, angle, 2, (angle + 180 + i * 37) % 360, coat, size, i)
    cat("DJ", 455, 315, 56, 135, 0, 1.3, 1, disc=True)


PAINTS = ("#f2efe8", "#b9bdc2", "#3c4148", "#8f2f2a", "#2f5573", "#d9c7a0", "#5c7a5a", "#c8743c", "#dfe3e6", "#7c8892")
TRAFFIC = [("Car", 0.24, 1380, True, PAINTS), ("Hatch", 0.22, 1300, True, PAINTS), ("Taxi", 0.09, 1420, True, ("#f0b323",)), ("Van", 0.13, 1240, True, ("#f2efe8", "#dfe3e6", "#c8b48c", "#4f7a94")),
           ("Moped", 0.15, 1080, False, ("#c8453a", "#e8d9b0", "#4f8f8a", "#3c4148")), ("Truck", 0.08, 1080, False, ("#3f6f9f", "#a83a30", "#e0a63c")),
           ("Tanker", 0.04, 1060, False, ("#f2efe8", "#3f6f9f")), ("Bus", 0.05, 1140, False, ("#f2efe8", "#c8453a"))]     # name, share, cm/s, whether it overtakes, colors


def traffic():
    """Everyone else on the road, and the two tunnels that make a ring of it."""
    whole, begin, end = liman_layout.drive()
    flow = spawn(unreal.Traffic, 0, 0, 0, folder="Road")
    kinds = []
    for name, share, speed, overtakes, colors in TRAFFIC:
        kind = unreal.TrafficKind()
        for key, value in dict(mesh=piece(f"Traffic{name}"), share=share, speed=speed, overtakes=overtakes, colors=[rgb(color) for color in colors]).items():
            kind.set_editor_property(key, value)
        kinds.append(kind)
    for key, value in dict(route=[unreal.Vector(*place) for place in whole], begin=begin, end=end, lanes=unreal.Vector2D(*liman_layout.LANES), kinds=kinds,
                           hum=unreal.load_asset("/Game/Audio/World/MS_TrafficHum"), horn=unreal.load_asset("/Game/Audio/World/MS_Horn")).items():
        flow.set_editor_property(key, value)
    north, south = (unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(yaw=yaw)) for x, y, z, yaw in liman_layout.tunnel_places(ROAD))
    x, y, yaw = liman_layout.tunnel()[len(liman_layout.tunnel()) // 2]
    passage = spawn(unreal.Tunnel, 0, 0, 0, folder="Road")
    for key, value in dict(at_the_end=north, at_the_beginning=south, halfway=unreal.Transform(unreal.Vector(x, y, 0), unreal.Rotator(yaw=yaw))).items():
        passage.set_editor_property(key, value)


def beside_the_road(s, aside, high=0.0):
    """A place so many cm along the road and to the right of its middle, and which way it runs there."""
    k = min(max(bisect.bisect_right(ROAD_LONG, s) - 1, 0), len(ROAD) - 2)
    (x0, y0, z0), (x1, y1, z1) = ROAD[k], ROAD[k + 1]
    t, long = (s - ROAD_LONG[k]) / (ROAD_LONG[k + 1] - ROAD_LONG[k]), math.hypot(x1 - x0, y1 - y0)
    return x0 + (x1 - x0) * t - (y1 - y0) / long * aside, y0 + (y1 - y0) * t + (x1 - x0) / long * aside, z0 + (z1 - z0) * t + high, math.degrees(math.atan2(y1 - y0, x1 - x0))


def driving():
    """The road, its tunnels, its lamps and signs, and the car beside it."""
    for name, (x, y, z, _) in WAYS.items():
        if name.startswith(("Road", "Viaduct")):
            put(name, x, y, z, folder="Road")
    for x, y, z, yaw in liman_layout.tunnel_places(ROAD):
        put("Tunnel", x, y, z, yaw=yaw, folder="Road")
        points = liman_layout.placed(liman_layout.tunnel(), (x, y, z, yaw))
        for i in range(8, len(points), 15):                           # light, because the glowing lamps alone are too dim for so large a room
            lamp = spawn(unreal.PointLight, points[i][0], points[i][1], z + 560, folder="Road").get_component_by_class(unreal.PointLightComponent)
            for key, value in dict(intensity_units=unreal.LightUnits.CANDELAS, attenuation_radius=1900.0, source_radius=60.0, cast_shadows=False, light_color=unreal.Color(r=255, g=214, b=160, a=255)).items():
                lamp.set_editor_property(key, value)
            lamp.set_mobility(unreal.ComponentMobility.MOVABLE)
            lamp.set_intensity(60.0)
    for k, turn in ((len(ROAD) - 1, 0), (0, 180)):                    # the fronts, which look at the road
        x, y, z, yaw = beside_the_road(ROAD_LONG[k], 0)
        put("TunnelFront", x, y, z, yaw=yaw + turn, folder="Road")
    dice, green = random.Random(5), []
    for s in range(900, int(ROAD_LONG[-1]) - 600, 1000):
        x, y, z, yaw = beside_the_road(s, 0, 14)
        if (s - 900) % 3000 == 0 and 2500 < s < ROAD_LONG[-1] - 2500:  # none in front of the names over the tunnels
            put("RoadLamp", x, y, z, yaw=yaw, folder="Road")
        else:
            green += [(x + dice.uniform(-15, 15), y + d, z, dice.uniform(0.55, 0.85), None) for d in (-250, 0, 250)]
    for i, petals in enumerate(("#e0549c", "#f0ece4", "#e06d5d")):
        grow(f"Oleander along the road {i + 1}", "Shrub", green[i::3], dice, 0.15, 0.15, petals=petals)
    for name, s, turn in (("SignCity", 33000, 0), ("SignTown", 74000, 180)):
        x, y, z, yaw = beside_the_road(s, 0)
        put(name, x, y, z, yaw=yaw + turn, folder="Road")
    x, y, z = liman_layout.beside(ROAD, 1010)[liman_layout.index_at(ROAD, 17300, 200)]
    car = spawn(unreal.Car, x, y, z + 45, 90, folder="Road")
    car.get_editor_property("body").set_static_mesh(piece("Car"))
    car.set_editor_property("wheel_mesh", piece("CarWheel"))
    car.set_editor_property("helm_mesh", piece("CarHelm"))
    car.set_editor_property("song", unreal.load_asset("/Game/Audio/Music/Radio/SW_WindowDown"))


def beach_life():
    """People lying on towels under parasols, and gulls on the sand and the quay."""
    for (name, yaw, dye), (x, y) in zip((("Elif", 6, "#e05463"), ("Yusuf", -12, "#56b8d8"), ("Zeynep", 15, "#e0bc43"), ("Deniz", -5, "#5bc875")), liman_layout.TOWELS):
        z = COUNTRY.height(x, y)
        put("Towel", x, y, z + 3, yaw=yaw, folder="Beach")
        put("Parasol", x - 130, y + 95, COUNTRY.height(x - 130, y + 95) - 4, dye=dye, folder="Beach")
        lying = spawn(unreal.Sunbather, x, y, z + 13, yaw, folder="Beach")
        lying.set_actor_label(f"Sunbather{name}")
        model = unreal.get_default_object(unreal.load_asset(f"/Game/NPC/BP_{name}").generated_class()).get_component_by_class(unreal.HumanPoseComponent)
        person = lying.get_editor_property("person")
        for value in ("mesh", "hair", "hair_binding", "front"):
            person.set_editor_property(value, model.get_editor_property(value))
        size = model.get_editor_property("relative_scale3d")
        person.set_editor_property("relative_scale3d", size)
    dice = random.Random(8)
    for name, x, y, yaw, size in (("Sandcastle", -420, -8480, 20, 1.0), ("Driftwood", 60, -9650, 35, 1.0), ("Driftwood", -520, -11800, 110, 1.25), ("Driftwood", -350, -14700, 70, 0.9), ("Driftwood", 850, -10400, 160, 0.8)):
        put(name, x, y, COUNTRY.height(x, y) - 3, yaw=yaw, scale=(size,) * 3, folder="Beach")
    shells = []
    while len(shells) < 170:                                          # left where the highest waves end
        x, y = dice.uniform(-2600, 1200), dice.uniform(-18500, -7050)
        z = COUNTRY.height(x, y)
        if COUNTRY.sand(x, y) > 0.8 and (-30 < z < 30 if len(shells) % 4 else 30 < z < 90):
            shells.append((x, y, z - 0.4, dice.uniform(0.8, 1.7), None))
    grow("Shells", "Shells", shells, dice, 0.1, 0.15, shadow=False, tilt=6)
    for i, (x, y, z) in enumerate(((-520, -7750, QUAY), (-640, -8600, QUAY), (-430, -9450, QUAY), (-500, -8950, QUAY), (-520, 3000, QUAY), (-540, 3200, QUAY), (-500, -3900, QUAY))):
        bird = spawn(unreal.Seagull, x, y, (COUNTRY.height(x, y) if y < -7000 else z) + 2, i * 67, folder="Beach")
        bird.get_editor_property("body").set_static_mesh(piece("Gull"))
        for wing, side in (("left_wing", -1), ("right_wing", 1)):
            part = bird.get_editor_property(wing)
            part.set_static_mesh(piece("GullWing"))
            part.set_editor_property("relative_location", unreal.Vector(1, side * 5.2, 13.5))


TRAM, TRAM_STOPS = liman_layout.tram()
ROAD = liman_layout.road()
ROAD_LONG = [0.0]                                                     # how far along the road each of its points lies
for (x0, y0, _), (x1, y1, _) in zip(ROAD, ROAD[1:]):
    ROAD_LONG.append(ROAD_LONG[-1] + math.hypot(x1 - x0, y1 - y0))


def along(line, room, cell=100):
    """The squares of the map, `cell` cm wide, that lie within `room` of a line."""
    taken, reach, last = set(), int(room // cell) + 1, None
    around = [(i, k) for i in range(-reach, reach + 1) for k in range(-reach, reach + 1) if math.hypot(i, k) * cell <= room + cell * 0.7]
    for (x0, y0, *_), (x1, y1, *_) in zip(line, line[1:]):
        steps = max(1, int(math.hypot(x1 - x0, y1 - y0) // cell))
        for n in range(steps):
            at = (int((x0 + (x1 - x0) * n / steps) // cell), int((y0 + (y1 - y0) * n / steps) // cell))
            if at != last:
                taken.update((at[0] + i, at[1] + k) for i, k in around)
            last = at
    return taken


KEPT_CLEAR = along(TRAM, 230) | along(ROAD, 960)
BESIDE_PATHS = set().union(*(along(liman_layout.smooth(path, 700, 120.0), 110) for path in liman_layout.PATHS))


def tram_line():
    """The tram, its rails and bridges, its stops, and the boards from the last one down to the sand."""
    for name, (x, y, z, _) in WAYS.items():
        if name.startswith(("Rails", "TramBridge")):
            put(name, x, y, z, folder="Tram")
    deck = put("Block", 4200, sum(RIVER) / 2, TERRACE + 0.6, scale=(2.8, (RIVER[1] - RIVER[0] + 40) / 100, 0.18), folder="Tram", dye="#b9a48a")
    deck.static_mesh_component.set_material(0, unreal.load_asset(SLABS))
    tram = spawn(unreal.Tram, *TRAM[TRAM_STOPS[0]], 0, folder="Tram")
    tram.get_editor_property("body").set_static_mesh(piece("Tram"))
    tram.set_editor_property("route", [unreal.Vector(*place) for place in TRAM])
    tram.set_editor_property("limits", liman_layout.tram_limits(TRAM))
    tram.set_editor_property("stops", TRAM_STOPS)
    tram.set_editor_property("bell", unreal.load_asset("/Game/Audio/World/MS_TramBell"))
    for i, name in zip(TRAM_STOPS, ("TramStopBeach", "TramStopSquare", "TramStopUpper", "TramStopBay", "TramStopCity")):
        (x, y, z), (x0, y0, _), (x1, y1, _) = TRAM[i], TRAM[max(i - 1, 0)], TRAM[i + 1]
        put(name, x, y, z, yaw=math.degrees(math.atan2(y1 - y0, x1 - x0)), folder="Tram", accent="#efe8d8")
    put("Boardwalk", *WAYS["Boardwalk"][:3], folder="Beach")


# The towers: name, x, y, which way the door looks, and the color of what can be colored.
TOWERS = [("Hotel", 5500, 28500, 0, None), ("Terraces", 5550, 37950, 0, None), ("Sail", 5500, 41500, 180, None),
          ("Diagrid", 9050, 27750, 0, None), ("Grid", 9150, 30900, 0, "#efe2c8"), ("Twist", 9000, 35950, 0, None), ("Grid", 9150, 38700, 0, "#c98a68"), ("Fins", 9150, 41750, 0, "#d2a45c"),
          ("Twins", 13650, 28500, 0, None), ("Grid", 13650, 33000, 0, "#d8d6d0"), ("Fins", 13650, 37200, 0, "#e6e9ea"), ("Grid", 13650, 41600, 0, "#e3c9a4"),
          ("Fins", 17500, 28400, 0, "#9fb2bb"), ("Sail", 17500, 32600, 180, None), ("Diagrid", 17500, 36500, 0, None), ("Terraces", 17600, 40700, 0, None)]


def business_district():
    """Glass towers across the bay, the square with the steel cat, avenues of trees, and steps down to the sea."""
    z, dice = CITY_LEVEL, random.Random(44)
    put("CityGround", 11000, 34700, z, folder="City")
    for name, x, y, yaw, dye in TOWERS:
        put(f"City{name}", x, y, z, yaw=yaw, dye=dye, folder="City")
    # The square, open to the sea.
    put("CityFountain", 4300, 33000, z, folder="City")
    put("CityCat", 5750, 33000, z, yaw=180, folder="City")
    beds = [(5000, 31300), (6550, 31300), (4450, 34900)]
    for x, y in beds:
        put("CityLawn", x, y, z, folder="City")
    put("CityCafe", 6100, 34950, z, yaw=90, folder="City")
    for x, y, dye in ((6750, 32500, "#8c2f2a"), (3650, 30600, "#2f5a4a"), (3650, 39700, "#2f5573")):
        put("CityKiosk", x, y, z, yaw=dice.uniform(0, 360), dye=dye, folder="City")
    put("CityFlags", 6800, 33700, z, dye="#c8453a", accent="#f2efe8", folder="City")
    put("CityFlags", 9900, 33550, z, dye="#2f5573", accent="#f2efe8", folder="City")
    # Trees in tubs along the tram and across the square to the road, benches between them, lamps, and bollards at the crossing.
    trees = [(x, y) for x in (6930, 8000) for y in range(26900, 43000, 1150) if not 32000 < y < 34300 and not (x < 7000 and 30300 < y < 35700)]
    trees += [(x, y) for x in (8650, 9550) for y in (32980, 34050)] + [(4300, 31900), (4300, 34100), (5700, 32000), (5700, 34000)]
    for i, (x, y) in enumerate(trees):
        put("CityTub", x, y, z, yaw=90 * (i % 2) + 45, folder="City")
    grow("Plane trees in the city", "PlaneTree", [(x, y, z + 38, dice.uniform(0.62, 0.8), None) for x, y in trees], dice, 0.10, 0.10)
    grow("Flowers in the tubs", "Shrub", [(x + dice.uniform(-66, 66), y + dice.uniform(-66, 66), z + 38, dice.uniform(0.32, 0.45), None) for x, y in trees for _ in range(4)], dice, 0.2, 0.15, petals="#e0549c")
    for x in (6930, 8000):
        for y in range(27475, 43000, 1150):
            if not 31500 < y < 34600 and not (x < 7000 and 30000 < y < 36000):
                put("CityBench", x, y, z, yaw=90, folder="City")
    for y in range(26900, 43000, 1300):
        if not 32100 < y < 33900:
            put("CityLamp", 3200, y, z, folder="City")
            put("CityBench", 3420, y + 420, z, yaw=90, folder="City")
    palms = [(3700, y, z - 4, dice.uniform(0.95, 1.2), None) for y in range(26700, 43000, 1300) if not 31600 < y < 34500 and abs(y - 30600) > 300 and abs(y - 39700) > 300]
    grow("Palms by the city's quay", "Palm", palms, dice, 0.08, 0.08)
    for x, turn in ((10240, 180), (12160, 0)):                         # with their rings over the road
        for y in range(27000, 43000, 1500):
            if min(abs(y - c) for c in liman_layout.CITY_ZEBRAS) > 260 and not (x > 12000 and (30500 < y < 31400 or 39300 < y < 40200)):
                put("CityLamp", x, y, z, yaw=180 - turn, folder="City")
    for y in liman_layout.CITY_ZEBRAS:
        for x in (10230, 12170):
            for d in (-270, -90, 90, 270):
                put("CityBollard", x, y + d, z, folder="City")
    # Grass and flowers on the lawns.
    blades, flowers = [], []
    for x, y in beds:
        for _ in range(170):
            dx, dy = dice.uniform(-660, 660), dice.uniform(-330, 330)
            blades.append((x + dx, y + dy, z + 34, dice.uniform(0.4, 0.75), None))
        for k in range(5):
            cx, cy = dice.uniform(-520, 520), dice.uniform(-240, 240)
            flowers += [(x + cx + dice.gauss(0, 55), y + cy + dice.gauss(0, 45), z + 34, dice.uniform(0.45, 0.65), None) for _ in range(5)]
    grow("Grass on the lawns", "Tuft", blades, dice, 0.12, 0.15, shadow=False)
    grow("Flowers on the lawns", "Shrub", flowers, dice, 0.2, 0.15, petals="#f0c23a")
    # Cars at the curb of the back street, and the taxis that wait at the hotel's end of the avenue.
    kinds = [(name, colors) for name, _, _, _, colors in TRAFFIC if name in ("Car", "Hatch", "Van", "Taxi")]
    for side, yaw in ((15300, -90), (15900, 90)):
        y = 26900.0
        while y < 42700:
            name, colors = dice.choice(kinds)
            if dice.random() < 0.62 and not (side < 15600 and (30300 < y < 31600 or 39100 < y < 40400)):
                put(f"Traffic{name}", side, y, z - 12, yaw=yaw + dice.uniform(-1.5, 1.5), dye=dice.choice(colors), folder="City")
            y += dice.uniform(560, 760)


def beside_the_line(x, y):
    """Whether a place is clear of the tram and the road."""
    return (int(x // 100), int(y // 100)) not in KEPT_CLEAR


def at_their_post(name, shown, x, y, z, yaw, sits=False):
    """Someone with something to do, who stays where they are."""
    person = spawn(unreal.load_asset(f"/Game/NPC/BP_{name}").generated_class(), x, y, z + 92, yaw=yaw, folder="People")
    person.set_actor_label(name)
    person.set_editor_property("display_name", shown)
    person.set_editor_property("sits", sits)
    person.get_component_by_class(unreal.MoodTrustComponent).set_editor_property("person_id", name)
    return person


def someone(label):
    return next(actor for actor in editor.get_all_level_actors() if actor.get_actor_label() == label)


def chess(x=3400, y=-3450):
    """The old man at his table at the edge of the tea garden, and a chair across from him."""
    old = at_their_post("Ihsan", "İhsan", x + 30, y, TERRACE, 180, sits=True)
    table = spawn(unreal.ChessTable, x, y, TERRACE, folder="Chess")
    table.get_editor_property("table").set_static_mesh(piece("ChessTable"))
    table.set_editor_property("piece_meshes", [piece(f"Chess{kind}") for kind in ("Pawn", "Knight", "Bishop", "Rook", "Queen", "King")])
    table.set_editor_property("mark_mesh", piece("BoardMark"))
    table.set_editor_property("opponent", old)
    for side in (52, -52):
        put("Stool", x + side, y, TERRACE, yaw=side, folder="Chess")
    put("Cushion", x - 52, y, TERRACE + 44, scale=(0.55, 0.55, 0.6), folder="Chess", dye="#a8382c")


def ice_cream(x=2330, y=2790):
    seller = at_their_post("Yusuf", "Yusuf", x, y, TERRACE, -90)
    stand = spawn(unreal.IceCreamSeller, x, y, TERRACE, folder="Ice cream")
    stand.get_editor_property("paddle").set_static_mesh(piece("IcePaddle"))
    stand.get_editor_property("cone").set_static_mesh(piece("IceCone"))
    stand.set_editor_property("seller", seller)
    stand.set_editor_property("customer", someone("Deniz"))


def fish(places, deep=68):
    for x, y in places:
        made = spawn(unreal.SeaFish, x, y, SEA - deep, folder="Fish")
        made.get_editor_property("body").set_static_mesh(piece("SeaBream"))
        made.set_actor_scale3d(unreal.Vector(1.3, 1.3, 1.3))  # a good fish, and easy to see


ISLE = (-9500, -4000)                 # the island with the lighthouse
ISLE_TOP = SEA + 57


def island():
    x, y = ISLE
    put("Island", x, y, SEA, folder="Island")
    put("LighthouseTower", x - 150, y, ISLE_TOP - 1, folder="Island")
    for dz, strength in ((250, 700), (560, 700)):
        lamp = spawn(unreal.PointLight, x - 150, y, ISLE_TOP + dz, folder="Island").get_component_by_class(unreal.PointLightComponent)
        lamp.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        lamp.set_editor_property("intensity", strength / 20)
        lamp.set_editor_property("attenuation_radius", 700)
        lamp.set_light_color(unreal.LinearColor(1.0, 0.78, 0.5))
    for dx, dy, yaw in ((330, 560, 20), (420, -520, 130), (-640, 420, 250), (-700, -300, 70)):
        put("Palm", x + dx, y + dy, ISLE_TOP - 4, yaw=yaw, folder="Island")
    for dx, dy, yaw in ((600, 300, 0), (540, -350, 90), (-300, 700, 200), (-350, -680, 40), (-800, 80, 300)):
        put("Shrub", x + dx, y + dy, ISLE_TOP - 6, yaw=yaw, folder="Island")
    for dx, dy, yaw in ((700, 120, 0), (250, 750, 90), (-100, -760, 200), (-760, 300, 40), (680, -220, 120), (150, 520, 10), (200, -480, 75)):
        put("Tuft", x + dx, y + dy, ISLE_TOP - 3, yaw=yaw, folder="Island")
    boat = spawn(unreal.TinyBoat, -5180, -1100, SEA, yaw=90, folder="Rides")
    body = boat.get_editor_property("body")
    body.set_static_mesh(piece("Boat"))
    body.set_relative_location(unreal.Vector(0, 0, -9), False, False)
    body.set_relative_scale3d(unreal.Vector(0.6, 0.6, 0.6))
    body.set_default_custom_primitive_data_vector4(0, vector4(rgb("#e05a4a")))
    body.set_default_custom_primitive_data_vector4(4, vector4(rgb("#f0e2c0")))
    boat.set_editor_property("motor_mesh", piece("Outboard"))
    boat.set_editor_property("motor_place", unreal.Vector(-322, 0, 84))


def rules():
    spawn(unreal.PlayerStart, -850, -650, QUAY + 100, yaw=20)
    kind = unreal.load_asset("/Game/NPC/BP_Trinket").generated_class()
    for name, x, y, z in (("Pier", -4930, -1640, QUAY + 116), ("Bazaar", 1690, -3050, QUAY + 22), ("Fountain", 3100, 1560, TERRACE + 80),
                          ("Roof", -150, 4330, QUAY + 626)):
        spawn(kind, x, y, z).set_editor_property("trinket_id", name)
    for x, y in ((-1200, -5300), (-1200, -2600), (-1200, -1100), (-3300, -1100), (-1200, 700), (-1200, 2900), (-1200, 5200)):
        spawn(unreal.RecoveryPoint, x, y, QUAY + 20)
    # The sea and the bay are one box, which also lies under the land: that is higher everywhere. The pond has its own.
    for (x, y, z), size in (((-20000, 5000, SEA - 500), (42000, 65000, 500)), ((*POND, POND_LEVEL - 92), (900, 820, 92))):
        water = spawn(unreal.WaterReturnVolume, x, y, z)
        water.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(*size))
        water.set_editor_property("splash", unreal.load_asset("/Game/Audio/World/MS_Splash"))
        water.set_editor_property("splash_look", unreal.load_asset("/Game/Effects/NS_Splash"))
        water.set_editor_property("paddle_look", unreal.load_asset("/Game/Effects/NS_Paddle"))
        water.set_editor_property("bubbles_look", unreal.load_asset("/Game/Effects/NS_Bubbles"))
        water.set_editor_property("waves", z < POND_LEVEL - 100)          # not the pond


def title_view():
    """Where the camera stands behind the title: low, in front of the resting cat, with the harbor behind it."""
    view = spawn(unreal.CameraActor, -668, -556, QUAY + 40)
    view.set_actor_rotation(unreal.Rotator(pitch=4, yaw=-169), False)
    view.set_editor_property("tags", ["TitleView"])
    view.camera_component.set_editor_property("field_of_view", 62.0)
    view.camera_component.set_editor_property("constrain_aspect_ratio", False)


def light():
    """Late afternoon, with a low, golden sun over the sea: the light brings the color, and shadows are long. The eye adapts a little, between fixed limits, so it looks the same on every PC."""
    sun = spawn(unreal.DirectionalLight, 0, 0, 2000, folder="Light")
    sun.set_actor_rotation(unreal.Rotator(pitch=-21, yaw=22), False)
    rays = sun.get_component_by_class(unreal.DirectionalLightComponent)
    rays.set_mobility(unreal.ComponentMobility.MOVABLE)
    rays.set_intensity(13.0)
    rays.set_light_color(unreal.LinearColor(1.0, 0.975, 0.93))
    for name, value in dict(use_temperature=True, temperature=5100.0, atmosphere_sun_light=True, volumetric_scattering_intensity=4.0, light_source_angle=0.6).items():
        rays.set_editor_property(name, value)
    air = spawn(unreal.SkyAtmosphere, 0, 0, 0, folder="Light").get_component_by_class(unreal.SkyAtmosphereComponent)
    air.set_editor_property("sky_luminance_factor", unreal.LinearColor(1.0, 1.2, 1.65))
    air.set_editor_property("mie_scattering_scale", 0.0022)           # clean air after rain, so the sky is blue down to the horizon
    sky = spawn(unreal.SkyLight, 0, 0, 1500, folder="Light").get_component_by_class(unreal.SkyLightComponent)
    sky.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.set_editor_property("real_time_capture", True)
    sky.set_intensity(2.1)
    sky.set_light_color(unreal.LinearColor(1.0, 0.91, 0.76))          # The sky is very blue. Without this, faces in the shade are purple.
    sky.set_editor_property("volumetric_scattering_intensity", 0.6)
    clouds = spawn(unreal.VolumetricCloud, 0, 0, 0, folder="Light").get_component_by_class(unreal.VolumetricCloudComponent)
    clouds.set_editor_property("visible_in_real_time_sky_captures", False)   # Water mirrors a blue sky then, not white clouds, and that saves half a millisecond.
    clouds.set_editor_property("material", unreal.load_asset("/Game/Materials/MI_Clouds"))
    for name, value in dict(layer_bottom_altitude=5.0, layer_height=9.0).items():                            # km
        clouds.set_editor_property(name, value)
    high = place_mesh(unreal.load_asset("/Engine/BasicShapes/Sphere"), 0, 0, 0)
    high.set_actor_label("HighClouds")
    high.set_folder_path("Light")
    high.set_actor_scale3d(unreal.Vector(6000, 6000, 6000))
    dome = high.static_mesh_component
    dome.set_material(0, unreal.load_asset("/Game/Materials/M_HighClouds"))
    dome.set_collision_profile_name("NoCollision")
    for name, value in dict(cast_shadow=False, affect_distance_field_lighting=False, affect_dynamic_indirect_lighting=False).items():
        dome.set_editor_property(name, value)
    fog = spawn(unreal.ExponentialHeightFog, 0, 0, 0, folder="Light").get_component_by_class(unreal.ExponentialHeightFogComponent)
    for name, value in dict(fog_density=0.003, fog_height_falloff=0.1, fog_cutoff_distance=250000.0, enable_volumetric_fog=True, volumetric_fog_scattering_distribution=0.65, volumetric_fog_albedo=unreal.Color(r=255, g=243, b=224, a=255),
                            volumetric_fog_extinction_scale=1.2, volumetric_fog_distance=7000.0).items():
        fog.set_editor_property(name, value)
    # Dust hangs where the sun comes in at an angle: in the alleys, over the lane, under the plane tree and in the tea garden. There it draws rays.
    # Unreal multiplies a ball of fog with a layer of fog. The layer is thick everywhere here, so only the ball counts. How thick it is, is per meter.
    for x, y, z, size, thick in ((-40, -3870, 190, 0.85, 0.018), (-40, 2550, 190, 0.85, 0.018), (900, -900, 250, 1.3, 0.016), (3350, -150, TERRACE + 330, 1.5, 0.026), (3000, -2300, TERRACE + 150, 1.0, 0.006)):
        dust = spawn(unreal.LocalFogVolume, x, y, z, folder="Light")
        dust.set_actor_scale3d(unreal.Vector(size, size, size))
        part = dust.get_component_by_class(unreal.LocalFogVolumeComponent)
        for name, value in dict(radial_fog_extinction=thick, height_fog_extinction=8.0, height_fog_falloff=1.0, fog_phase_g=0.6, fog_albedo=unreal.LinearColor(1.0, 0.93, 0.80)).items():
            part.set_editor_property(name, value)
    look = spawn(unreal.PostProcessVolume, 0, 0, 0, folder="Light")
    look.set_editor_property("unbound", True)
    settings = look.get_editor_property("settings")
    for name, value in GRADE.items():
        settings.set_editor_property(f"override_{name}", True)
        settings.set_editor_property(name, value)
    look.set_editor_property("settings", settings)


GRADE = dict(
    auto_exposure_method=unreal.AutoExposureMethod.AEM_HISTOGRAM, auto_exposure_apply_physical_camera_exposure=False, auto_exposure_bias=0.0,
    auto_exposure_min_brightness=0.1, auto_exposure_max_brightness=0.8, auto_exposure_speed_up=2.5, auto_exposure_speed_down=1.2,       # both limits in EV100
    local_exposure_shadow_contrast_scale=0.66, local_exposure_highlight_contrast_scale=0.85,
    color_saturation=unreal.Vector4(1, 1, 1, 1.08), color_contrast=unreal.Vector4(1, 1, 1, 1.07),
    color_gain_highlights=unreal.Vector4(1.02, 1.00, 0.99, 1.0),      # gold in the sun
    color_gain_shadows=unreal.Vector4(0.94, 1.03, 1.08, 1.0),         # turquoise in the shade
    bloom_intensity=0.42, bloom_threshold=1.9,
    color_grading_lut=unreal.load_asset("/Game/Materials/T_Vivid"), color_grading_intensity=0.25,   # made by Tools/blender/make_vivid.py
    lumen_scene_lighting_quality=1.0, lumen_final_gather_quality=1.0, lumen_reflection_quality=1.0, lumen_max_roughness_to_trace_reflections=0.42,
    indirect_lighting_intensity=1.9, vignette_intensity=0.2, motion_blur_amount=0.0)


liman_assets.clear_for(MAP, ".umap")
mode = game_mode()
world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
land()
houses()
shop_lights()
bazaar()
waterfront()
square()
people()
fish([(-2500, -720), (-3400, -1490), (-4200, -700), (-5250, -1350), (-5300, -850), (-2900, -1500)])
fish([(-8100, -3500), (-8600, -5300), (-10900, -4300), (-9700, -2600)])
for deep, middle in ((190, (-3300, -8300)), (260, (-4300, 900)), (300, (-6200, -3200)), (230, (-3000, 2600)), (320, (-7400, -5200))):    # deeper down, for a cat that dives
    fish([(middle[0] + dx, middle[1] + dy) for dx, dy in ((0, 0), (170, 60), (90, -150), (-130, 110), (-160, -90))], deep)
island()
ice_cream()
chess()
gliding()
beach_life()
tram_line()
open_house()
night_club()
business_district()
driving()
traffic()
kaptan()
sunny_spots()
mice()
dog()
rival()
over_the_street()
rules()
title_view()
light()
greenery()
mountain_plants()
forest()
undergrowth()
animals()
life()
world.get_world_settings().set_editor_property("default_game_mode", mode)
if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
    raise RuntimeError(f"Could not save {MAP}")
unreal.log(f"made {MAP} with {len(editor.get_all_level_actors())} actors")
unreal.log("build_harbor done")
