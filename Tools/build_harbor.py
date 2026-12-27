"""Builds the harbor: L_Harbor and the game mode. Everything in the map is placed here.

Run with: Tools/run-editor-script.ps1 -Script Tools/build_harbor.py

The map is 120 x 120 m. X points inland, Y along the shore, Z up, in cm:
  sea        x < -1500          water at z = -90
  quay       -1500 to 1800      z = 0, with a row of houses and the bazaar lane behind them
  terrace    1800 to 6000       z = 300, with the square, the tea garden and more houses
  capes      beyond y = +-6000  limestone, olive trees and dry grass, out of the cat's reach
Light, colors and materials are explained, with all their numbers, in VISUAL_STYLE.md.
Changes made to the map by hand are lost when this runs again. Change this file instead.
"""
import math
import os
import random
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
from liman_mesh import rgb
from liman_waves import BOATS

SLABS, SETTS, SCALES, SEA_FLOOR = (f"/Game/Materials/{name}" for name in ("MI_Ground", "MI_GroundSetts", "MI_GroundTerrace", "MI_SeaFloor"))
SAND, STILL, FALL = (f"/Game/Materials/{name}" for name in ("MI_Sand", "MI_Water", "MI_Fall"))

MAP = "/Game/Maps/L_Harbor"
SEA, QUAY, TERRACE = -90, 0, 300
EDGE = 6000                    # cm: where the old town ends, to the north with a cape
SOUTH = 11200                  # and to the south, past the river and the beach
RIVER = (-6750, -6250)         # from which y to which
FAR = 15900                    # as far inland as one can walk
PEAK = (12500, 3500)           # the middle of the mountain
HIGHWAY = 16500                # the road to the city, inland of everything
CITY = (14000, 20000, 24000, 33000)   # from which x to which, and y
CAPE = -6                                                             # so that its foot is just under the flat bottom of the sea
HILLS = ((24000, -9000, 0, 3.6), (26000, 8000, 20, 4.2), (5500, -15500, 80, 3.0), (6500, 16000, 100, 3.1), (-42000, -26000, 60, 4.5), (-52000, 21000, 110, 5.0))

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
MAP_MIDDLE, MAP_WIDTH = (3200, -1500), 28800   # the road runs off the top, on to the city
MAP_NAMES = [("The pier", -3750, -350), ("The bazaar", 1000, 3000), ("The square", 4050, 900), ("The tea garden", 3950, -2700), ("The quay", -750, 4300),
             ("The beach", 200, -8900), ("The wood", 8200, -4200), ("The mountain", 12500, 3500), ("The island", -9300, -4000),
             ("The upper town", 7600, 6100), ("To the city", 16000, 5500)]


def map_name(text, x, y):
    made = unreal.LimanMapName()
    made.set_editor_property("name", text)
    made.set_editor_property("place", unreal.Vector2D(x, y))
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


def invisible_wall(x, y, size_x, size_y):
    actor = put("Block", x, y, 3000, scale=(size_x / 100, size_y / 100, 40), folder="Edges")
    actor.set_actor_hidden_in_game(True)
    actor.static_mesh_component.set_collision_profile_name("InvisibleWall")
    actor.static_mesh_component.set_editor_property("cast_shadow", False)


def land():
    inland()
    ground(-1500, 60, -EDGE, EDGE, QUAY, 500, "#fff3e0")
    ground(60, 1800, -EDGE, EDGE, QUAY, 500, "#fff0dc", SETTS)
    ground(1800, EDGE, -EDGE, EDGE, TERRACE, 800, "#fff4e4", SCALES)
    paving("PavingQuay", QUAY, "#fff3e0", SLABS)
    paving("PavingLane", QUAY, "#fff0dc", SETTS)
    paving("PavingTerrace", TERRACE, "#fff4e4", SCALES)
    ground(-20000, -1500, -20000, 20000, -470, 100, "#ffffff", SEA_FLOOR)
    put("SeaBed", -1500, 0, SEA, folder="Ground")
    for side in (1, -1):                                              # the same cape at both ends of the town, mirrored
        put("Headland", 0, EDGE if side > 0 else -SOUTH, CAPE, scale=(1, side, 1), folder="Capes")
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

    east, (cx0, cx1, cy0, cy1) = HIGHWAY + 800, CITY
    invisible_wall((east - 1550) / 2, -SOUTH - 50, east + 1550, 100)
    invisible_wall(3975, EDGE + 50, 11050, 100)
    invisible_wall((9500 + FAR) / 2, 7250, FAR - 9500, 100)
    invisible_wall(9500, 6650, 100, 1300)
    invisible_wall(FAR - 50, (7300 + cy0) / 2, 100, cy0 - 7300)        # the road runs on alone, up to the city
    invisible_wall(east + 50, (cy0 - SOUTH) / 2, 100, cy0 + SOUTH)
    invisible_wall((cx0 + FAR) / 2, cy0 - 50, FAR - cx0, 100)
    invisible_wall((east + cx1) / 2, cy0 - 50, cx1 - east, 100)
    invisible_wall(cx0 - 50, (cy0 + cy1) / 2, 100, cy1 - cy0)
    invisible_wall(cx1 + 50, (cy0 + cy1) / 2, 100, cy1 - cy0)
    invisible_wall((cx0 + cx1) / 2, cy1 + 50, cx1 - cx0, 100)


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


def river_bed(x0, x1, level, deep, bank):
    """A channel through the ground along x: banks that slope down to a shallow bed, with water over it."""
    low, high = RIVER
    ground(x0, x1, low, high, level - deep, 400, "#d8c49a", SEA_FLOOR)
    tilt, slope = math.degrees(math.atan2(deep, bank)), math.hypot(bank, deep)
    for middle, roll in ((low + bank / 2, tilt), (high - bank / 2, -tilt)):
        side = put("Block", (x0 + x1) / 2, middle, level - deep / 2, roll=roll, scale=((x1 - x0) / 100, slope / 100, 0.3), folder="Ground", dye="#cbb684")
        side.static_mesh_component.set_material(0, unreal.load_asset(SLABS))
    water = put("Block", (x0 + x1) / 2, (low + high) / 2, level - deep + 15, scale=((x1 - x0) / 100, (high - low - bank) / 100, 0.01), folder="Ground")
    water.static_mesh_component.set_material(0, unreal.load_asset(STILL))
    water.static_mesh_component.set_collision_profile_name("NoCollision")
    water.static_mesh_component.set_editor_property("disallow_nanite", True)


def inland():
    """The land round the old town: the beach and the river to the south, the wood, the upper quarter and the mountain."""
    low, high = RIVER
    # The beach, which goes on under the sea, and the ground behind it.
    slope = put("Block", -1450, (low - SOUTH) / 2, -85, pitch=math.degrees(math.atan2(170, 1300)), scale=(13.11, (low + SOUTH) / 100, 2), folder="Ground", dye="#ffe9bd")
    ground(-800, 1800, -SOUTH, low, QUAY, 500, "#ffe9bd")
    ground(-1500, 1800, high, -EDGE, QUAY, 500, "#fff3e0")
    ground(1800, FAR, -SOUTH, low, TERRACE, 800, "#b8c47c")
    ground(1800, EDGE, high, -EDGE, TERRACE, 800, "#fff4e4", SCALES)
    ground(EDGE, FAR, high, EDGE, TERRACE, 800, "#a9b86e")
    ground(9500, FAR, EDGE, 7300, TERRACE, 800, "#a9b86e")
    river_bed(-1500, 1800, QUAY, 105, 150)
    river_bed(1800, 9500, TERRACE, 30, 150)
    ground(9500, FAR, low, high, TERRACE, 800, "#a9b86e")             # it comes out of the ground here
    fall = put("Block", 1800, (low + high) / 2, TERRACE - 12, scale=(0.02, 3.4, 3.9), folder="Ground")
    fall.static_mesh_component.set_material(0, unreal.load_asset(FALL))
    fall.static_mesh_component.set_collision_profile_name("NoCollision")
    fall.static_mesh_component.set_editor_property("disallow_nanite", True)
    for name, z in (("Beach", QUAY), ("Meadow", TERRACE)):
        put(name, 0, 0, z, folder="Ground").static_mesh_component.set_collision_profile_name("NoCollision")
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


def wood():
    """Old olives, cypresses and undergrowth behind the town, and what clings to the mountain."""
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
    olives, cypresses, shrubs, tufts = [], [], [], []
    for x0, x1, y0, y1, trees, grass in ((6200, 9400, -5900, 1600, 90, 700), (2100, 9000, -11000, -7000, 70, 450), (9700, 15500, -11000, -1200, 90, 400)):
        for i in range(trees):
            x, y = dice.uniform(x0, x1), dice.uniform(y0, y1)
            if (6200 < x < 7200 and 150 < y < 1300) or not beside_the_line(x, y):   # room where one comes out of town
                continue
            (cypresses if i % 5 == 0 else olives).append((x, y, TERRACE - 4, dice.uniform(0.7, 1.3), None))
        for i in range(grass):
            x, y = dice.uniform(x0, x1), dice.uniform(y0, y1)
            if not beside_the_line(x, y, 130):
                continue
            (shrubs if i % 9 == 0 else tufts).append((x, y, TERRACE - 2, dice.uniform(0.6, 1.4), None))
    grow("Olives in the wood", "OliveTree", olives, dice)
    grow("Cypresses in the wood", "Cypress", cypresses, dice, 0.1, 0.1)
    grow("Undergrowth", "Shrub", shrubs, dice, 0.2, 0.2, petals="#e8d86a")
    grow("Grass in the wood", "Tuft", tufts, dice, 0.18, 0.22, shadow=False)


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


def grow(name, mesh, places, dice, lean=0.14, light=0.16, shadow=True, dark=0.0, petals=None):
    """Many of one plant. Each place is x, y, z, size and which way it faces, or None for any way. No two have the same size, turn or color.
    Those that cast no shadow are too pale inside, so they can be made darker."""
    actor = spawn(unreal.Greenery, 0, 0, 0, folder="Plants")
    actor.set_actor_label(name)
    many = actor.get_component_by_class(unreal.InstancedStaticMeshComponent)
    many.set_static_mesh(piece(mesh))
    if petals:
        many.set_default_custom_primitive_data_vector4(0, vector4(rgb(petals)))
    for key, value in dict(world_position_offset_disable_distance=3000, cast_shadow=shadow).items():       # far leaves stand still, which keeps their shadows cheap
        many.set_editor_property(key, value)
    turns = []
    for x, y, z, size, yaw in places:
        turn = unreal.Rotator(roll=dice.uniform(-4, 4), pitch=dice.uniform(-4, 4), yaw=dice.uniform(0, 360)) if yaw is None else unreal.Rotator(yaw=yaw)
        turns.append(unreal.Transform(unreal.Vector(x, y, z), turn, unreal.Vector(size * dice.uniform(0.92, 1.08), size * dice.uniform(0.92, 1.08), size * dice.uniform(0.85, 1.15))))
    many.add_instances(turns, False, True)
    for i in range(len(turns)):
        many.set_custom_data_value(i, 0, dice.uniform(-lean, lean))
        many.set_custom_data_value(i, 1, dice.uniform(-light, light) - dark)
    unreal.log(f"{name}: {len(turns)}")


def greenery():
    """Olive trees, oleander and grass on the capes and the hills, along the walls and in the alleys, and flowers over rails."""
    dice = random.Random(11)
    cape, olives, shrubs, grass = Land("Headland"), [], [], []
    for side in (1, -1):
        for kind, count in (("olive", 46), ("shrub", 210), ("grass", 900)):
            for _ in range(count):
                # Most grass stands where one can see it: near the town and by the sea.
                x, out = dice.uniform(-3900, 6500), dice.uniform(110, 4200) if kind == "olive" else 60 + 3900 * dice.random() ** (2.2 if kind == "grass" else 1.4)
                z, level = cape.at(x, out)
                if z < 45 or level < (0.86 if kind == "olive" else 0.72):
                    continue
                place = (x, side * ((EDGE if side > 0 else SOUTH) + out), z + CAPE)
                if kind == "olive":
                    olives.append((*place[:2], place[2] - 8, dice.uniform(0.75, 1.35), None))
                elif kind == "shrub":
                    shrubs.append((*place[:2], place[2] - 5, dice.uniform(0.6, 1.5), None))
                else:
                    grass.append((*place[:2], place[2] - 1, dice.uniform(0.7, 1.7), None))
    grow("Olives on the capes", "OliveTree", olives, dice)
    for i, petals in enumerate(("#e0549c", "#e06d5d", "#c470e0")):
        grow(f"Oleander on the capes {i + 1}", "Shrub", shrubs[i::3], dice, 0.20, 0.20, petals=petals)
    grow("Grass on the capes", "Tuft", grass, dice, 0.18, 0.22, shadow=False)

    hill, far_trees, far_shrubs = Land("Hill"), [], []
    for x, y, yaw, size in HILLS[:4]:                                 # those behind the town; the others are across the bay
        where = unreal.Transform(unreal.Vector(x, y, SEA), unreal.Rotator(yaw=yaw), unreal.Vector(size, size, size))
        for i in range(360):
            px, py = dice.uniform(-1350, 1350), dice.uniform(-3300, 3300)
            z, level = hill.at(px, py)
            if z > 60 and level > 0.6:
                at = where.transform_location(unreal.Vector(px, py, z))
                (far_trees if i % 4 else far_shrubs).append((at.x, at.y, at.z - 15, dice.uniform(0.7, 1.7) if i % 4 else dice.uniform(1.4, 2.8), None))
    grow("Trees on the hills", "OliveTree", far_trees, dice, shadow=False, dark=0.32)
    grow("Bushes on the hills", "Shrub", far_shrubs, dice, 0.2, 0.2, shadow=False, dark=0.2)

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
    for x, y, open_ in ((-1720, 4950, 1.1), (-1720, 5550, 1.1), (-2700, -11550, 1.25), (-3150, 6500, 1.25)):   # rocks and capes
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


def driving():
    """The road, the car beside it, and the city it leads to."""
    cx0, cx1, cy0, cy1 = CITY
    ground(FAR, HIGHWAY + 800, -SOUTH, cy0, TERRACE, 800, "#a9b86e")
    ground(cx0, cx1, cy0, cy1, TERRACE, 800, "#fff4e4", SCALES)
    put("Highway", 0, 0, TERRACE, folder="Road").static_mesh_component.set_collision_profile_name("NoCollision")
    car = spawn(unreal.Car, HIGHWAY - 260, 200, TERRACE + 44, 90, folder="Road")
    car.get_editor_property("body").set_static_mesh(piece("Car"))
    car.get_editor_property("body").set_editor_property("relative_location", unreal.Vector(0, 0, -44))
    car.set_editor_property("song", unreal.load_asset("/Game/Audio/Music/Radio/SW_WindowDown"))
    dice = random.Random(77)
    for side, x in ((-1, HIGHWAY - 1400), (1, HIGHWAY + 1600)):
        y = cy0 + 800
        while y < cy1 - 800:
            for row in range(2):
                kind = dice.choice(("CityLow", "CityMid", "CityTall") if row else ("CityLow", "CityLow", "CityMid"))
                put(kind, x + side * row * 1500 + dice.uniform(-120, 120), y + dice.uniform(-100, 100), TERRACE, yaw=dice.choice((0, 90, 180, 270)), folder="City")
            y += dice.uniform(1300, 1700)
    for y in range(-9000, cy1 - 500, 2000):
        put("Lamp", HIGHWAY + 640, y, TERRACE, scale=(1.6, 1.6, 1.6), folder="Road")
    for y in range(cy0 + 500, cy1 - 500, 900):
        put("Palm", HIGHWAY - 700, y, TERRACE - 2, yaw=y % 360, folder="Road")


def beach_life():
    """People lying on towels under parasols, and gulls on the sand and the quay."""
    for name, x, y, yaw, dye in (("Elif", -150, -7500, 6, "#e05463"), ("Yusuf", -260, -8150, -12, "#56b8d8"), ("Zeynep", 120, -9100, 15, "#e0bc43"), ("Deniz", -380, -9900, -5, "#5bc875")):
        put("Towel", x, y, QUAY + 2, yaw=yaw, folder="Beach")
        put("Parasol", x - 130, y + 95, QUAY, dye=dye, folder="Beach")
        lying = spawn(unreal.Sunbather, x, y, QUAY + 12, yaw, folder="Beach")
        lying.set_actor_label(f"Sunbather{name}")
        model = unreal.get_default_object(unreal.load_asset(f"/Game/NPC/BP_{name}").generated_class()).get_component_by_class(unreal.HumanPoseComponent)
        person = lying.get_editor_property("person")
        for value in ("mesh", "hair", "hair_binding", "front"):
            person.set_editor_property(value, model.get_editor_property(value))
        size = model.get_editor_property("relative_scale3d")
        person.set_editor_property("relative_scale3d", size)
    for i, (x, y, z) in enumerate(((-520, -7750, QUAY), (-640, -8600, QUAY), (-430, -9450, QUAY), (-500, -8950, QUAY), (-520, 3000, QUAY), (-540, 3200, QUAY), (-500, -3900, QUAY))):
        bird = spawn(unreal.Seagull, x, y, z + 2, i * 67, folder="Beach")
        bird.get_editor_property("body").set_static_mesh(piece("Gull"))
        for wing, side in (("left_wing", -1), ("right_wing", 1)):
            part = bird.get_editor_property(wing)
            part.set_static_mesh(piece("GullWing"))
            part.set_editor_property("relative_location", unreal.Vector(1, side * 5.2, 13.5))


TRAM = [(7450, 4200), (7450, 1400), (6300, 720), (4500, 720), (4200, -800), (4200, -5200), (4200, -7200), (3300, -7700), (2250, -7700)]
TRAM_STOPS = [0, 3, len(TRAM) - 1]                                    # the upper quarter, the square and the beach


def tram_line():
    """The tram, its rails, its bridge over the river and the steps from its last stop down to the sand."""
    for (x0, y0), (x1, y1) in zip(TRAM, TRAM[1:]):
        long, yaw = math.hypot(x1 - x0, y1 - y0), math.degrees(math.atan2(y1 - y0, x1 - x0))
        for side in (-45, 45):
            a = math.radians(yaw)
            rail = put("Block", (x0 + x1) / 2 - side * math.sin(a), (y0 + y1) / 2 + side * math.cos(a), TERRACE + 2.4, yaw=yaw,
                       scale=((long + 8) / 100, 0.05, 0.02), folder="Tram", dye="#4a4744")
            rail.static_mesh_component.set_collision_profile_name("NoCollision")
    deck = put("Block", 4200, sum(RIVER) / 2, TERRACE + 0.6, scale=(2.4, (RIVER[1] - RIVER[0] + 40) / 100, 0.18), folder="Tram", dye="#b9a48a")
    deck.static_mesh_component.set_material(0, unreal.load_asset(SLABS))
    put("Stairs", 960, -7700, QUAY, folder="Tram")
    z = TERRACE + 100
    tram = spawn(unreal.Tram, *TRAM[0], z, -90, folder="Tram")
    tram.get_editor_property("body").set_static_mesh(piece("Tram"))
    tram.set_editor_property("route", [unreal.Vector(x, y, z) for x, y in TRAM])
    tram.set_editor_property("stops", TRAM_STOPS)
    for x, y in ((7640, 4200), (4500, 920), (2250, -7500)):           # a lamp marks each stop
        put("Lamp", x, y, TERRACE, folder="Tram")


def beside_the_line(x, y, room=230):
    """Whether a place is clear of the tram."""
    for (x0, y0), (x1, y1) in zip(TRAM, TRAM[1:]):
        t = max(0.0, min(1.0, ((x - x0) * (x1 - x0) + (y - y0) * (y1 - y0)) / ((x1 - x0) ** 2 + (y1 - y0) ** 2)))
        if math.hypot(x - x0 - t * (x1 - x0), y - y0 - t * (y1 - y0)) < room:
            return False
    return True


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
    body.set_relative_location(unreal.Vector(0, 0, -23), False, False)
    body.set_relative_scale3d(unreal.Vector(0.6, 0.6, 0.6))
    body.set_default_custom_primitive_data_vector4(0, vector4(rgb("#e05a4a")))
    body.set_default_custom_primitive_data_vector4(4, vector4(rgb("#f0e2c0")))


def rules():
    spawn(unreal.PlayerStart, -850, -650, QUAY + 100, yaw=20)
    kind = unreal.load_asset("/Game/NPC/BP_Trinket").generated_class()
    for name, x, y, z in (("Pier", -4930, -1640, QUAY + 116), ("Bazaar", 1690, -3050, QUAY + 22), ("Fountain", 3100, 1560, TERRACE + 80),
                          ("Roof", -150, 4330, QUAY + 626)):
        spawn(kind, x, y, z).set_editor_property("trinket_id", name)
    for x, y in ((-1200, -5300), (-1200, -2600), (-1200, -1100), (-3300, -1100), (-1200, 700), (-1200, 2900), (-1200, 5200)):
        spawn(unreal.RecoveryPoint, x, y, QUAY + 20)
    water = spawn(unreal.WaterReturnVolume, -11500, 0, SEA - 200)
    water.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(10000, 20000, 200))
    water.set_editor_property("splash", unreal.load_asset("/Game/Audio/World/MS_Splash"))
    water.set_editor_property("splash_look", unreal.load_asset("/Game/Effects/NS_Splash"))
    water.set_editor_property("paddle_look", unreal.load_asset("/Game/Effects/NS_Paddle"))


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
island()
ice_cream()
chess()
gliding()
beach_life()
tram_line()
open_house()
night_club()
driving()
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
wood()
life()
world.get_world_settings().set_editor_property("default_game_mode", mode)
if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
    raise RuntimeError(f"Could not save {MAP}")
unreal.log(f"made {MAP} with {len(editor.get_all_level_actors())} actors")
unreal.log("build_harbor done")
