"""Builds every piece of the town and saves it to Saved/Blender/Town/SM_<Name>.fbx.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_town.py [names] [look]
With names only those are built; "Ways" is all roads and rails. "look" also takes pictures: Saved/Blender/Town/look/<Name>.png
The surfaces come from make_textures.py and make_leaves.py; Tools/import_town.py brings everything into Unreal.
"""
import math
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np

import liman_view as view
import town_houses as houses
import town_land as land
import town_more as more
import town_rides as rides
import town_things as things
import town_ways as ways
import town_city as city
import town_wild as wild
from town_surfaces import CUT_OUT, PICTURES, PLAIN

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "Town"))
began = time.time()
C, S, L, R, F = ("ceramics", "ÇİNİ", "#5680cf"), ("spices", "BAHARAT", "#d56d45"), ("lamps", "LAMBA", "#9d57c0"), ("rugs", "HALI KİLİM", "#d24663"), ("bread", "FIRIN", "#3c8f6e")

PIECES = {
    "HouseBay": lambda: houses.house("SM_HouseBay", 1000, 2, bay=True, shops=(C, L)),
    "HouseTall": lambda: houses.house("SM_HouseTall", 900, 3, balcony=True, shops=(S, F)),
    "HouseFlat": lambda: houses.house("SM_HouseFlat", 1100, 2, roof="flat", shops=(R, S, C)),
    "HouseSmall": lambda: houses.house("SM_HouseSmall", 800, 2, balcony=True, shops=(F,)),
    "Block": things.block, "QuayEdge": things.edge_stones, "Stairs": things.stairs, "Parapet": things.parapet, "PierPiece": things.pier, "Rocks": things.rocks,
    "Bollard": things.bollard, "Bench": things.bench, "Lamp": things.lamp, "Crate": things.crate, "FishCrate": things.fish_crate, "NetPile": things.net_pile,
    "RopeCoil": things.rope_coil, "Barrel": things.barrel, "Boat": things.boat, "BoatStand": things.boat_stand, "Stall": things.stall, "Sacks": things.sacks, "Rugs": things.hanging_rug,
    "Garland": things.garland, "Lights": things.lights, "Umbrella": things.umbrella, "MosaicLamps": things.mosaic_lamps, "Wires": things.wires, "Table": things.table, "Stool": things.stool, "TeaGlass": things.tea_glass, "TeaGlassPieces": things.tea_pieces,
    "FlowerPot": things.flower_pot, "FlowerPotPieces": things.pot_pieces, "Planter": things.planter, "Cushion": things.cushion, "CatHouse": things.cat_house,
    "Fountain": things.fountain, "IceCreamCart": things.ice_cream_cart, "PlaneTree": things.plane_tree, "Cypress": things.cypress,
    "Bougainvillea": lambda: things.climber("SM_Bougainvillea", (8, 9), 0.72), "Vine": lambda: things.climber("SM_Vine", (3, 3), 0.0), "Weeds": things.weeds, "FallenLeaves": things.fallen,
    "Lighthouse": things.lighthouse, "Hill": things.hill,
    "Sea": land.sea, "OliveTree": land.olive_tree, "Palm": land.palm, "Shrub": land.shrub, "Tuft": land.tuft, "Cascade": land.cascade, "Parasol": land.parasol,
    "PavingQuay": lambda: land.paving("SM_PavingQuay", -1488, 60, 751), "PavingLane": lambda: land.paving("SM_PavingLane", 60, 1800, 761), "PavingTerrace": lambda: land.paving("SM_PavingTerrace", 1800, 6000, 771)}

PIECES.update(more.PIECES)
PIECES.update(rides.PIECES)
PIECES.update(ways.PIECES)
PIECES.update(city.PIECES)
PIECES.update(wild.PIECES)

def dress(slot):
    """The surface as Unreal will show it, more or less."""
    m = bpy.data.materials.get(slot) or bpy.data.materials.new(slot)
    m.use_nodes = True
    n, link = m.node_tree.nodes, m.node_tree.links.new
    out = n["Principled BSDF"]
    tint = n.new("ShaderNodeVertexColor"); tint.layer_name = "Color"
    if slot in PICTURES:
        name, wide, high = PICTURES[slot]
        uv, scale = n.new("ShaderNodeUVMap"), n.new("ShaderNodeVectorMath")
        scale.operation = "MULTIPLY"; scale.inputs[1].default_value = (100 / wide, 100 / high, 1)
        link(uv.outputs[0], scale.inputs[0])
        color, shape = n.new("ShaderNodeTexImage"), n.new("ShaderNodeTexImage")
        for node, file in ((color, f"T_{name}.png"), (shape, f"T_{name}Shape.png")):
            node.image = bpy.data.images.load(os.path.join(OUT, file), check_existing=True)
            node.image.alpha_mode = "CHANNEL_PACKED"
            link(scale.outputs[0], node.inputs[0])
        shape.image.colorspace_settings.name = "Non-Color"
        mix = n.new("ShaderNodeMix"); mix.data_type = "RGBA"; mix.blend_type = "MULTIPLY"; mix.inputs[0].default_value = 1
        link(tint.outputs[0], mix.inputs[7])
        if slot == "Paint":
            mix.inputs[6].default_value = (0.95, 0.95, 0.95, 1)
        elif slot in ("Trim", "Wood", "Sand") :
            gray = n.new("ShaderNodeHueSaturation"); gray.inputs["Saturation"].default_value = 0.25 if slot != "Wood" else 0.55; gray.inputs["Value"].default_value = 2.0 if slot != "Trim" else 1.6
            link(color.outputs[0], gray.inputs["Color"]); link(gray.outputs[0], mix.inputs[6])
        else:
            link(color.outputs[0], mix.inputs[6])
        link(mix.outputs[2], out.inputs["Base Color"])
        if slot in CUT_OUT:
            link((color if slot != "Net" else shape).outputs[1 if slot != "Net" else 0], out.inputs["Alpha"])
            if slot == "Net":
                part = n.new("ShaderNodeSeparateColor"); link(shape.outputs[0], part.inputs[0]); link(part.outputs[2], out.inputs["Alpha"])
        out.inputs["Roughness"].default_value = 0.85
    else:
        rough, metal = PLAIN.get(slot, (0.2, 0.4))
        link(tint.outputs[0], out.inputs["Base Color"])
        out.inputs["Roughness"].default_value, out.inputs["Metallic"].default_value = rough, metal
        if slot == "Glow":
            link(tint.outputs[0], out.inputs["Emission Color"]); out.inputs["Emission Strength"].default_value = 2
        if slot == "Glass":
            out.inputs["Base Color"].default_value = (0.02, 0.03, 0.04, 1); [m.node_tree.links.remove(k) for k in out.inputs["Base Color"].links]
        if slot in ("ClearGlass", "Water", "Fall"):
            out.inputs["Alpha"].default_value = 0.25
    m.use_backface_culling = slot not in CUT_OUT                     # Unreal draws one side only, so holes must show here too.


def size_of(low, high):
    return float(np.linalg.norm(high - low))


def photograph(name, thing, low, high):
    middle = (low + high) / 2 * (1, -1, 1)
    size = size_of(low, high)
    files = view.sheet(os.path.join(OUT, "look"), name, middle, [("front", 200, 14), ("back", 25, 20)], size * 1.65, size=(960, 800), lens=60, samples=16)
    view.montage(files, os.path.join(OUT, "look", f"{name}.png"), 2)


words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ways.write_places(OUT)
if "Ways" in words:                                                   # everything that follows the lines in liman_layout.py
    words += list(ways.PIECES)
for name in [w for w in words if w in PIECES] or PIECES:
    view.clear()
    made = PIECES[name]()
    for build in made if isinstance(made, list) else [made]:
        thing = build.save(OUT)
        if "look" in words:
            for m in thing.data.materials:
                dress(m.name)
            view.light(1.0, 3.6)
            bpy.context.object.scale = (100, 100, 1)
            bpy.context.object.location.z = -0.5
            low, high = build.bounds()
            bpy.context.object.hide_render = name in ("Hill", "QuayEdge", "PierPiece", "Rocks", "Lighthouse", "Sea") or name.startswith("Paving") or name in ways.PIECES and not name.startswith("TramStop") and size_of(low, high) > 1500
            for camera in [o for o in bpy.data.objects if o.type == "CAMERA"]:
                bpy.data.objects.remove(camera)
            photograph(build.name[3:], thing, low, high)
            thing.hide_render = True
    print(f"LOOK {time.time() - began:5.1f} s", flush=True)
print("DONE")
