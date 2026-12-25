"""Makes the table of colors that the finished picture is looked up in: T_Vivid.png, 16 x 16 x 16 colors in a strip.

Unreal turns bright colors pale, as film does. This gives them their color back, more so the more color there already is, and leaves white walls
white and faces as they are. It costs nothing while playing.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_vivid.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import liman_paint as paint

STRENGTH, FACES = 0.75, 0.45                                          # how much more color, and how much of that faces get
OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "Town"))


def vivid(c):
    top, low = c.max(-1, keepdims=True), c.min(-1, keepdims=True)
    much = (top - low) / np.maximum(top, 1e-4)
    r, g, b = np.moveaxis(c, -1, 0)
    # Skin is between red and yellow, neither pale nor strong.
    hue = np.where((r >= g) & (g >= b), (g - b) / np.maximum(r - b, 1e-4), 2.0)[..., None]
    skin = np.exp(-((hue - 0.45) / 0.22) ** 2) * np.exp(-((much - 0.38) / 0.17) ** 2)
    more = STRENGTH * paint.step(0.03, 0.22, much) * (1 - (1 - FACES) * skin)
    new = np.clip(much + more * much * (1 - much), 0, 1)
    out = top - (top - c) * new / np.maximum(much, 1e-4)
    # Blue and turquoise lose brightness that way. Give some of it back.
    light = lambda q: (q * (0.3, 0.59, 0.11)).sum(-1, keepdims=True)
    return np.clip(out * (1 + 0.45 * (light(c) / np.maximum(light(out), 1e-4) - 1)), 0, 1)


n = 16
b, g, r = np.meshgrid(*(np.arange(n) / (n - 1),) * 3, indexing="ij")
table = vivid(np.stack((r, g, b), -1))                                # blue, green, red
strip = np.concatenate(list(table), 1)                                # green runs down, red to the right, and blue from square to square
paint.save(os.path.join(OUT, "T_Vivid.png"), strip[::-1], screen=False)
print("DONE")
