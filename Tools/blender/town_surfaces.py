"""What each part of the town is made of. Blender and Unreal both read this, so it holds only data.

Name: picture, its width and height in cm. Parts without a picture are plain: roughness and metal.
"""
PICTURES = {
    "Plaster": ("Plaster", 400, 400), "Rubble": ("Rubble", 300, 300), "Setts": ("Setts", 240, 240), "Ground": ("Slabs", 320, 320), "Trim": ("Stone", 200, 200),
    "Wood": ("Wood", 60, 240), "Paint": ("Wood", 60, 240), "Clay": ("Clay", 120, 120), "Iron": ("Iron", 60, 60), "Bark": ("Bark", 200, 200), "Rock": ("Rock", 500, 500),
    "Sand": ("Sand", 250, 250), "Scrub": ("Scrub", 6000, 6000), "Cloth": ("Cloth", 24, 24), "Wool": ("Cloth", 40, 40), "Rugs": ("Rugs", 100, 100), "Net": ("Net", 48, 48),
    "Tiles": ("Tiles", 100, 100), "Leaf": ("Leaves", 100, 100)}
PLAIN = {"Brass": (0.16, 1.0), "Enamel": (0.14, 0.0), "Fruit": (0.30, 0.0), "Horn": (0.34, 0.0), "Glow": (0.5, 0.0), "Rubber": (0.74, 0.0), "Glass": (0.05, 0.0), "ClearGlass": (0.05, 0.0), "Tea": (0.05, 0.0), "Still": (0.03, 0.0), "Water": (0.03, 0.0), "Fall": (0.1, 0.0),
         "Sea": (0.05, 0.0), "SeaFloor": (0.95, 0.0)}  # The last two only have their names here; import_town.py makes them.
CUT_OUT = ("Leaf", "Net")
