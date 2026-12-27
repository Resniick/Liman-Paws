"""Draws the picture of what grows outside the towns. Output in Saved/Blender/Town: T_Wild and T_WildShape, laid out as T_Leaves in make_leaves.py is.
  12 ivy           13 dead bracken  14 cornflowers   15 reeds
   8 daisies        9 lavender      10 clover        11 dry pine needles
   4 fern           5 beach grass    6 tall grass     7 poppies
   0 pine           1 pine           2 oak            3 oak
Run with: Tools/run-blender.ps1 -Script Tools/blender/make_wild.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import liman_paint as paint
from liman_leaf import Part, blossom, lobes, oval
from liman_paint import color, mix

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "Town"))


def pine(seed, dry=False):
    """Twigs with long needles in tufts at their ends."""
    p = Part(seed)
    dice = p.dice
    low, high = (color("#8a5a30"), color("#b98a4a")) if dry else (color("#3f6330"), color("#8ba24c"))
    for lean, top in ((-0.24, 0.62), (0.25, 0.66), (-0.10, 0.84), (0.13, 0.88), (0.0, 0.72)):
        stem = p.stem((lean * 0.15, 0), (lean, top), 0.010, color("#7d6248"), dice.normal(0, 0.08))
        for t in np.concatenate((np.linspace(0.42, 1.0, 9), np.ones(5))):
            at = stem[int(t * (len(stem) - 1))]
            for _ in range(7):
                way = np.pi / 2 - lean * 0.9 + dice.normal(0, 0.75)
                end = at + np.array((np.cos(way), np.sin(way))) * dice.uniform(0.14, 0.24)
                p.stem(at, np.clip(end, (-0.48, 0), (0.48, 0.985)), 0.0042, mix(low, high, dice.uniform(0, 1)) * dice.uniform(0.75, 1.15), dice.normal(0, 0.10))
    p.thin *= 2.2
    return p.finish()


def scalloped(t):
    """The round lobes of an oak leaf."""
    return oval(0.56)(t) * (0.90 + 0.13 * np.cos(t * 9))


def oak(seed):
    p = Part(seed)
    dice = p.dice
    for lean, high in ((-0.40, 0.42), (0.41, 0.46), (-0.27, 0.72), (0.27, 0.76), (0.0, 0.93)):
        stem = p.stem((lean * 0.1, 0), (lean, high), 0.009, color("#6d5c42"), dice.normal(0, 0.07))
        for t in np.linspace(0.26, 1.0, 10):
            at = stem[int(t * (len(stem) - 1))]
            for s in (-1, 1):
                way = np.pi / 2 - lean * 0.7 - s * dice.uniform(0.35, 1.25)
                long = dice.uniform(0.068, 0.092)
                green = mix(color("#4c7030"), color("#93a544"), dice.uniform(0, 0.8))
                p.leaf(at + np.array((np.cos(way), np.sin(way))) * long * 0.75, way, long * 1.12, scalloped, green, [(0, 0.95, 0.03), (0.42, 0.7, 0.02), (-0.42, 0.7, 0.02)], dice.uniform(0.8, 1.15))
    return p.finish()


def frond(p, a, b, wide, low, high, bend):
    """A fern's leaf, with leaflets that are divided again."""
    dice = p.dice
    stem = p.stem(a, b, 0.008, mix(low, color("#8d8a4a"), 0.5), bend)
    for t in np.linspace(0.10, 0.985, 34):
        k = int(t * (len(stem) - 1))
        ahead = stem[min(k + 1, len(stem) - 1)] - stem[max(k - 1, 0)]
        ahead = ahead / np.linalg.norm(ahead)
        long = wide * min(1.0, 0.45 + t * 4) * (1.02 - t) ** 0.72
        for s in (-1, 1):
            side = np.array((-ahead[1], ahead[0])) * s
            way = side * 0.93 + ahead * 0.38
            tone = mix(low, high, dice.uniform(0, 1)) * dice.uniform(0.82, 1.12)
            tip = stem[k] + way * long
            p.stem(stem[k], np.clip(tip, (-0.485, 0), (0.485, 0.985)), 0.0052, tone, 0)
            for u in np.linspace(0.18, 0.96, 8):
                at = stem[k] + way * long * u
                for q in (-1, 1):
                    way2 = way * 0.55 + np.array((-way[1], way[0])) * q
                    p.stem(at, np.clip(at + way2 * long * 0.17 * (1.05 - 0.7 * u), (-0.485, 0), (0.485, 0.985)), 0.0062 * (1.1 - 0.5 * u), tone * dice.uniform(0.9, 1.1), 0)


def fern():
    p = Part(65)
    frond(p, (0, 0), (0.0, 0.97), 0.34, color("#3f6a2c"), color("#86a848"), 0.02)
    p.thin *= 3.5
    return p.finish()


def bracken():
    p = Part(73)
    frond(p, (0, 0), (0.02, 0.95), 0.36, color("#7d5227"), color("#c08f4c"), -0.05)
    p.thin *= 2.5
    return p.finish()


def blades(p, count, spread, lean, low, high, wide, tall):
    dice = p.dice
    for _ in range(count):
        x = dice.normal(0, spread)
        c = mix(low, high, dice.uniform(0, 1) ** 1.3) * dice.uniform(0.75, 1.15)
        top = (np.clip(x + dice.normal(0, lean), -0.45, 0.45), dice.uniform(*tall))
        p.stem((np.clip(x, -0.3, 0.3), 0), top, dice.uniform(*wide), c, dice.normal(0, 0.12))


def beach_grass():
    """Stiff blades, blue-green, that bend over at the top."""
    p = Part(66)
    blades(p, 58, 0.07, 0.24, color("#6f8a5c"), color("#c8bd84"), (0.006, 0.010), (0.45, 0.97))
    for _ in range(5):
        top = np.array((p.dice.normal(0, 0.14), p.dice.uniform(0.72, 0.88)))
        p.stem((0, 0), top, 0.006, color("#b9a368"), 0.04)
        for u in np.linspace(0, 0.13, 12):
            for s in (-1, 1):
                p.leaf(top + (s * 0.010, u - 0.02), np.pi / 2 - s * 0.4, 0.034, oval(0.4), color("#d8c48a") * p.dice.uniform(0.85, 1.1), [], 1.0, 0.6)
    return p.finish()


def tall_grass():
    """Thin stalks with loose heads, gone yellow in the sun."""
    p = Part(67)
    dice = p.dice
    blades(p, 40, 0.10, 0.16, color("#76903c"), color("#c2b05c"), (0.0045, 0.008), (0.3, 0.75))
    for _ in range(13):
        top = np.array((np.clip(dice.normal(0, 0.20), -0.42, 0.42), dice.uniform(0.66, 0.94)))
        stem = p.stem((top[0] * 0.25, 0), top, 0.0042, color("#b8a55c"), dice.normal(0, 0.06))
        for k in range(26, 40):
            for s in (-1, 1):
                p.leaf(stem[k] + (s * dice.uniform(0.006, 0.020), 0.008), np.pi / 2 - s * 0.7, dice.uniform(0.018, 0.028), oval(0.42), color("#cdb878") * dice.uniform(0.8, 1.15), [], 1.0, 0.7)
    return p.finish()


def meadow_flower(seed, flower, count, size, petals, middle, leaves="#5f8034", oval_leaf=0.30):
    p = Part(seed)
    dice = p.dice
    blades(p, 12, 0.10, 0.14, color("#6d8a3a"), color("#a5a556"), (0.004, 0.007), (0.2, 0.55))
    for _ in range(9):
        at = np.array((dice.uniform(-0.26, 0.26), dice.uniform(0.05, 0.34)))
        p.leaf(at, np.arctan2(1, at[0] * 5), dice.uniform(0.10, 0.16), oval(oval_leaf), color(leaves) * dice.uniform(0.85, 1.15), [(0, 0.9, 0.03)], 1.0)
    for i in range(count):
        at = np.array(((i + 0.5) / count * 0.72 - 0.36 + dice.normal(0, 0.03), dice.uniform(0.50, 0.90)))
        p.stem((at[0] * 0.3, 0), at, 0.0055, color("#7d9a4a"), dice.normal(0, 0.08))
        blossom(p, at, size * dice.uniform(0.85, 1.12), color(flower) * dice.uniform(0.85, 1.15), petals, middle)
    return p.finish()


def lavender():
    p = Part(69)
    dice = p.dice
    blades(p, 34, 0.09, 0.10, color("#7f8f6a"), color("#aab58c"), (0.005, 0.008), (0.2, 0.46))
    for i in range(15):
        top = np.array(((i + 0.5) / 15 * 0.74 - 0.37 + dice.normal(0, 0.02), dice.uniform(0.66, 0.95)))
        stem = p.stem((top[0] * 0.35, 0.05), top, 0.0045, color("#8f9f6a"), dice.normal(0, 0.05))
        for k in range(24, 40):
            for s in (-1, 1):
                p.leaf(stem[k] + (s * 0.013, 0.004), np.pi / 2 - s * 0.9, dice.uniform(0.020, 0.030), oval(0.62), color("#7a5fb0") * dice.uniform(0.75, 1.3), [], 1.05, 0.7)
    return p.finish()


def clover():
    p = Part(70)
    dice = p.dice
    for i in range(38):
        at = np.array((dice.uniform(-0.36, 0.36), dice.uniform(0.10, 0.84)))
        p.stem((at[0] * 0.5, 0), at, 0.0045, color("#7f9a4a"), dice.normal(0, 0.1))
        turn = dice.uniform(0, 6)
        for k in range(3):
            a = turn + k * 2.094
            p.leaf(at + np.array((np.cos(a), np.sin(a))) * 0.042, a, 0.046, oval(0.92), mix(color("#4f7f30"), color("#86a648"), dice.uniform(0, 1)), [(0, 0.9, 0.05)], dice.uniform(0.85, 1.15))
    return p.finish()




def sea_grass():
    """Long ribbons, all of one width, brown at their tips."""
    p = Part(72)
    dice = p.dice
    for _ in range(24):
        x = np.clip(dice.normal(0, 0.13), -0.3, 0.3)
        c = mix(color("#1f5a2c"), color("#7fa845"), dice.uniform(0, 1) ** 1.4)
        top = np.array((np.clip(x + dice.normal(0, 0.16), -0.42, 0.42), dice.uniform(0.55, 0.97)))
        p.stem((x, 0), top, dice.uniform(0.010, 0.014), c, dice.normal(0, 0.16))
    return p.finish()


def reeds():
    p = Part(75)
    dice = p.dice
    blades(p, 26, 0.12, 0.12, color("#6d8f45"), color("#b0ae66"), (0.009, 0.016), (0.55, 0.97))
    for x in (-0.24, -0.05, 0.12, 0.29):
        top = np.array((x + dice.normal(0, 0.02), dice.uniform(0.76, 0.92)))
        p.stem((x * 0.5, 0), top, 0.0065, color("#93a05a"), dice.normal(0, 0.03))
        for k in range(6):
            p.stem(top - (0, 0.16), top - (0, 0.02), 0.021, color("#6b4426") * dice.uniform(0.9, 1.1), 0)
    return p.finish()


parts = [pine(61), pine(62), oak(63), oak(64), fern(), beach_grass(), tall_grass(), meadow_flower(68, "#d8321f", 5, 0.17, 5, "#2a2018"),
         meadow_flower(71, "#f4f0e6", 8, 0.115, 13, "#e8b224"), lavender(), clover(), pine(74, dry=True), sea_grass(), bracken(), meadow_flower(76, "#4668c8", 8, 0.105, 9, "#33408a"), reeds()]
for k, name in enumerate(("T_Wild", "T_WildShape")):
    whole = np.concatenate([np.concatenate([part[k] for part in parts[row * 4:row * 4 + 4]], 1) for row in range(4)], 0)
    paint.save(os.path.join(OUT, f"{name}.png"), whole, screen=k == 0)
    if k == 0:
        shown = whole[..., :3] * whole[..., 3:] + np.array((0.25, 0.32, 0.45)) * (1 - whole[..., 3:])
        paint.save(os.path.join(OUT, "look-wild.png"), shown[::2, ::2])
print("LOOK wild leaves", flush=True)
print("DONE")
