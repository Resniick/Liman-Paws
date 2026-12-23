"""Draws two small patterns that repeat: knitted wool and woven cotton. The game lays them over the clothes of people.
Red and green are bumps (green down), blue is how high a thread lies. Output goes to Saved/Blender/People.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_fabrics.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import liman_paint as paint

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "People"))
SIZE = 512
V, U = (np.mgrid[0:SIZE, 0:SIZE] + 0.5) / SIZE
os.makedirs(OUT, exist_ok=True)


def thread(x, y, a, b, thick):
    """A round thread from a to b: how high it is, and how far along."""
    d = np.array(b) - a
    t = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1]) / (d @ d), 0, 1)
    off = np.hypot(x - a[0] - d[0] * t, y - a[1] - d[1] * t) / thick
    return np.sqrt(np.clip(1 - off * off, 0, 1)), t


def knit(columns=8, rows=10):
    """Rows of V-shaped stitches, each hanging in the one below."""
    x, y = (U * columns) % 1, (V * rows) % 1
    high = np.zeros_like(U)
    for row in (-1, 0, 1):
        for side in (1, -1):
            a, b = np.array((0.5 + 0.05 * side, row - 0.12)), np.array((0.5 + 0.40 * side, row + 0.98))
            for shift in (-1, 0, 1):
                h, t = thread(x + shift, y, a, b, 0.235)
                strands = 0.88 + 0.12 * np.sin((t * 5 + (x + shift) * 9 * side) * 2 * np.pi)
                high = np.maximum(high, h * strands * (0.62 + 0.38 * np.sin(np.clip(t, 0, 1) * np.pi)))
    return high


def weave(threads=24):
    """Twill: each thread goes over two and under one, a step further for each row. That makes the slanting lines of jeans."""
    x, y = U * threads, V * threads
    over = ((np.floor(x) + np.floor(y)) % 3) < 2
    up, across = np.sqrt(np.clip(1 - ((x % 1) * 2 - 1) ** 2 * 0.9, 0, 1)), np.sqrt(np.clip(1 - ((y % 1) * 2 - 1) ** 2 * 0.9, 0, 1))
    return np.where(over, up, across * 0.62)


for name, high, strength in (("T_Knit", knit(), 5.0), ("T_Weave", weave(), 1.6)):
    bumps = paint.normals_from_height(high, strength)
    paint.save(os.path.join(OUT, f"{name}.png"), np.concatenate((bumps[..., :2], high[..., None]), -1), screen=False)
print("DONE")
