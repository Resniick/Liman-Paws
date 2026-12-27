"""Draws the surfaces of the harbor: plaster, paving, walls, wood, roof tiles, bark, rock, sand, waves, rugs and nets.
Each becomes two pictures in Saved/Blender/Town:
  T_<Name>       color, and how rough it is
  T_<Name>Shape  bumps (red, green), a mask (blue) and how much light reaches it (alpha)
  T_<Name>Who    only for paving: which stone this is, so that each can have its own color, tilt and wear
The mask of plaster and wood says where paint comes off first. The material decides how much is gone.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_textures.py [names] [look]
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np

import liman_paint as paint
from liman_paint import color, mix, step
from liman_tile import Tile, each, line

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "Town"))
began = time.time()
SHOWN = []
STONES = {}                                                           # for paving: the number of the stone in each place, and how far its middle is


def tint(base, tone, warm=0.0):
    """One color in many tones. Above 0 is warmer."""
    warm = np.asarray(warm)[..., None] * np.array((0.35, 0.0, -0.45))
    return np.clip(np.asarray(base) * np.asarray(tone)[..., None] * (1 + warm), 0, 1)


def slabs():
    """The paving of the quay: worn limestone in rows, with sand and a little green between."""
    t = Tile(320)
    who, edge, (ox, oy) = t.courses((27, 40), (34, 66), 3, corner=2.6, wobble=0.9)
    chips = (t.clouds(5, 3, 11) - 0.5) * 2.2 * step(0.45, 0.75, t.clouds(30, 2, 12))
    edge = edge + (t.clouds(3, 3, 13) - 0.5) * 0.7 - np.maximum(chips, 0)
    stone = step(0.35, 1.0, edge)
    STONES["Slabs"] = who, ox, oy
    top = 1.5 * (1 - np.exp(-np.maximum(edge, 0) / 1.9)) + each(who, 1, -0.22, 0.22) + ox * each(who, 2, -0.009, 0.009) + oy * each(who, 3, -0.009, 0.009)
    top = top + (t.clouds(9, 4, 16) - 0.5) * 0.35 + (t.noise(0.8, 17) - 0.5) * 0.06
    height = mix(-0.4 + (t.clouds(1.2, 3, 19) - 0.5) * 0.25, top, stone)
    c = tint(color("#b3a58d"), each(who, 5, 0.80, 1.14) * (0.86 + 0.28 * t.clouds(14, 4, 20)), each(who, 6, -0.16, 0.14) + (t.clouds(40, 3, 21) - 0.5) * 0.3)
    c = mix(c, c * np.array((0.70, 0.64, 0.55)), 0.65 * step(0.52, 0.72, t.clouds(32, 5, 22)))
    sand = tint(color("#8c7a5c"), 0.75 + 0.5 * t.noise(0.7, 23))
    green = step(0.60, 0.68, t.clouds(24, 4, 24)) * step(0.35, 0.6, t.clouds(2.2, 3, 25))
    sand = mix(sand, tint(color("#56632f"), 0.6 + 0.9 * t.noise(0.6, 26)), green)
    height = height + green * (1 - stone) * 0.5
    c = mix(sand, c, stone)
    rough = mix(0.96, 0.78 - 0.20 * step(1.5, 7, edge) * t.clouds(20, 3, 27), stone)
    return t, c, rough, height, green * (1 - stone), t.shade(height, 0.5, 2.0)


def setts():
    """Small paving stones, darker, polished by a hundred years of shoes."""
    t = Tile(240)
    who, edge, (ox, oy) = t.courses((10.5, 13), (12, 19), 7, corner=2.2, wobble=0.7)
    STONES["Setts"] = who, ox, oy
    edge = edge + (t.clouds(2.2, 3, 31) - 0.5) * 0.7
    stone = step(0.25, 0.9, edge)
    top = 1.9 * (1 - np.exp(-np.maximum(edge, 0) / 2.0)) + each(who, 1, -0.35, 0.35) + ox * each(who, 2, -0.03, 0.03) + oy * each(who, 3, -0.03, 0.03)
    top = top + (t.clouds(3.5, 4, 32) - 0.5) * 0.45 + (t.noise(0.6, 33) - 0.5) * 0.07
    height = mix(-0.5 + (t.clouds(1.0, 2, 34) - 0.5) * 0.2, top, stone)
    c = tint(color("#8f8678"), each(who, 5, 0.66, 1.22) * (0.84 + 0.32 * t.clouds(5, 4, 35)), each(who, 6, -0.25, 0.25))
    c = mix(c, c * np.array((1.12, 0.92, 0.76)), step(0.72, 0.8, each(who, 7)))
    c = mix(c, c * 0.72, 0.6 * step(0.55, 0.75, t.clouds(50, 5, 36)))
    green = step(0.62, 0.70, t.clouds(30, 4, 37)) * step(0.4, 0.6, t.clouds(1.8, 2, 38))
    joint = mix(tint(color("#6f6049"), 0.7 + 0.6 * t.noise(0.6, 39)), tint(color("#4c5a2c"), 0.6 + 0.9 * t.noise(0.5, 40)), green)
    c = mix(joint, c, stone)
    rough = mix(0.95, 0.74 - 0.28 * step(1.0, 4, edge) * t.clouds(30, 3, 41), stone)
    return t, c, rough, height + 0.4 * green * (1 - stone), green * (1 - stone), t.shade(height, 0.5, 1.8)


def wear():
    """What years do to a stone: cracks (red), pits (green) and stains (blue). Each stone of the paving gets another part of it."""
    t = Tile(260)
    crack = np.maximum(line(t.clouds(34, 5, 191) - 0.5, 0.011), 0.7 * line(t.clouds(19, 4, 192) - 0.47, 0.012) * step(0.5, 0.62, t.clouds(60, 3, 193)))
    crack = crack * step(0.40, 0.56, t.clouds(70, 3, 194))
    pits = step(0.68, 0.80, t.clouds(1.6, 3, 195)) * step(0.45, 0.7, t.clouds(26, 3, 196))
    chips = step(0.70, 0.74, t.clouds(9, 4, 197))
    stain = np.clip(0.55 * step(0.42, 0.70, t.clouds(24, 5, 198)) + 0.45 * step(0.5, 0.75, t.clouds(8, 4, 199)), 0, 1)
    height = -0.38 * crack - 0.24 * pits - 0.42 * chips + (t.clouds(6, 4, 200) - 0.5) * 0.5
    return t, np.stack((np.maximum(crack, 0.8 * chips), pits, stain), -1), 0.8 + 0 * crack, height, chips, 1 - 0.6 * np.maximum(crack, pits)


def rubble():
    """Walls of field stones in lime mortar, for the quay, the foot of houses, and under fallen plaster."""
    t = Tile(300)
    who, edge, (ox, oy) = t.cells((27, 19), 5, 0.72)
    edge = edge - 0.9 + (t.clouds(6, 4, 51) - 0.5) * 2.4
    stone = step(0.0, 0.9, edge)
    face = 2.6 * (1 - np.exp(-np.maximum(edge, 0) / 2.4)) + each(who, 1, -0.5, 0.6) + ox * each(who, 2, -0.05, 0.05) + oy * each(who, 3, -0.05, 0.05)
    face = face + (t.ridges(12, 4, 52) - 0.4) * 0.9 + (t.clouds(2.0, 3, 53) - 0.5) * 0.3
    mortar = 0.55 + (t.clouds(3.0, 4, 54) - 0.5) * 0.7
    height = mix(mortar, np.maximum(face, mortar), stone)
    c = tint(color("#a4937a"), each(who, 5, 0.66, 1.18) * (0.78 + 0.44 * t.clouds(7, 5, 55)), each(who, 6, -0.28, 0.30))
    for seed, other in enumerate(("#a98a70", "#b8a27c", "#8f938c", "#a8958a", "#c6bba4")):       # no two stones come from the same place
        c = mix(c, tint(color(other), (0.80 + 0.40 * t.clouds(6, 4, 251 + seed)) * each(who, 261 + seed, 0.8, 1.15)), 0.80 * step(0.80, 0.82, each(who, 271 + seed)))
    c = mix(c, tint(color("#8a8c80"), 0.7 + 0.5 * t.clouds(5, 4, 56)), 0.75 * step(0.66, 0.72, each(who, 7)))
    lichen = step(0.70, 0.76, t.clouds(8, 5, 57)) * step(0.45, 0.6, t.clouds(1.4, 3, 58))
    c = mix(c, color("#a89a55"), 0.55 * lichen)
    c = mix(tint(color("#b5a78f"), 0.72 + 0.45 * t.clouds(4, 4, 59)), c, stone)
    return t, c, mix(0.95, 0.86, stone), height, stone, t.shade(height, 0.8, 3.0)


def plaster():
    """Lime plaster in white, for any color of house. The mask is highest where it would fall off first."""
    t = Tile(400)
    trowel = t.clouds((46, 30), 3, 61)
    grain = t.noise(0.55, 62)
    height = (trowel - 0.5) * 0.7 + (t.clouds(9, 4, 63) - 0.5) * 0.28 + (grain - 0.5) * 0.045
    _, far, _ = t.cells((95, 80), 9, 0.95)
    lost = t.clouds(16, 5, 64)
    bent = t.bend(far, (lost - 0.5) * 34, (t.clouds(16, 5, 65) - 0.5) * 34)
    crack = line(bent, 0.35) * step(0.50, 0.66, t.clouds(70, 3, 66))
    _, fine, _ = t.cells(13, 10, 0.9)
    craze = line(t.bend(fine, (t.clouds(7, 4, 67) - 0.5) * 9, (t.clouds(7, 4, 68) - 0.5) * 9), 0.16) * step(0.62, 0.74, t.clouds(60, 3, 69))
    height = height - 0.22 * crack - 0.09 * craze
    tone = 0.93 + 0.10 * (trowel - 0.5) + 0.05 * (t.clouds(3, 3, 70) - 0.5)
    c = tint((0.86, 0.85, 0.83), tone, (t.clouds(80, 3, 71) - 0.5) * 0.12)
    runs = step(0.56, 0.80, t.clouds((7, 150), 4, 72)) * t.clouds((60, 90), 3, 73)
    c = mix(c, c * np.array((0.74, 0.68, 0.60)), 0.7 * runs)
    faded = step(0.52, 0.70, t.clouds(75, 5, 74))
    c = mix(c, c * 0.45 + 0.50, 0.32 * faded)                       # older, paler paint shows
    c = mix(c, c * np.array((0.42, 0.37, 0.32)), np.maximum(0.85 * crack, 0.45 * craze))
    falls = np.clip(0.62 * t.clouds(90, 6, 75, 0.55) + 0.30 * step(9, 0, bent) + 0.10 * lost, 0, 1)
    return t, c, 0.93 - 0.06 * trowel, height, falls, np.clip(1 - 0.6 * crack - 0.25 * craze, 0, 1)


def wood():
    """One wide board, bleached by sun and salt, grain along y. The mask is highest where paint would come off first."""
    t = Tile(60, 240, 1024)
    sway = (t.clouds((14, 90), 3, 81) - 0.5) * 7
    rings = t.bend(t.clouds((2.6, 110), 3, 82), sway, 0 * sway)
    knots = np.zeros_like(rings)
    dice = np.random.default_rng(83)
    push = np.zeros_like(rings)
    for x, y, r in zip(dice.uniform(0, 60, 5), dice.uniform(0, 240, 5), dice.uniform(1.2, 2.4, 5)):
        dx, dy = (t.x - x + 30) % 60 - 30, ((t.y - y + 120) % 240 - 120) * 0.45
        d = np.hypot(dx, dy)
        knots = np.maximum(knots, step(r * 1.5, r * 0.7, d))
        push = push + np.sign(dx) * r * 1.6 * np.exp(-(d / (r * 2.2)) ** 2)
    grain = t.bend(rings, -push, 0 * push)
    lines = 0.5 + 0.5 * np.sin(grain * 58 + t.bend(t.clouds((5, 60), 2, 84), -push, 0 * push) * 9)
    fibre = t.noise((0.32, 11), 85) * 0.6 + t.noise((0.7, 26), 86) * 0.4
    split = line(t.bend(t.clouds((5, 130), 3, 87), sway - push, 0 * sway) - 0.5, 0.012) * step(0.52, 0.66, t.clouds((20, 60), 3, 88))
    height = 0.10 * lines + 0.10 * (fibre - 0.5) - 0.32 * split + 0.10 * knots
    c = tint(color("#8d7354"), 0.70 + 0.34 * lines * 0.6 + 0.42 * (fibre - 0.3), (t.clouds((25, 70), 3, 89) - 0.5) * 0.4)
    c = mix(c, tint(color("#a59c8c"), 0.62 + 0.55 * fibre), 0.62 * step(0.35, 0.75, t.clouds((22, 80), 4, 90)))   # gone grey
    c = mix(c, color("#4a3322"), np.clip(0.75 * knots + 0.8 * split, 0, 0.9))
    wear = np.clip(0.55 * t.clouds((13, 40), 5, 91, 0.6) + 0.25 * t.clouds((1.6, 18), 3, 92) + 0.16 * (1 - lines) + 0.3 * split + 0.15 * knots, 0, 1)
    return t, c, 0.80 + 0.12 * fibre, height, wear, np.clip(1 - 0.75 * split, 0, 1)


def clay():
    """The surface of burnt roof tiles: sandy, sooty, with lichen. The tiles themselves are modelled."""
    t = Tile(120, pixels=1024)
    c = tint(color("#a9674a"), 0.76 + 0.45 * t.clouds(9, 5, 101), (t.clouds(24, 3, 102) - 0.5) * 0.35)
    c = mix(c, c * np.array((0.50, 0.44, 0.42)), 0.75 * step(0.55, 0.78, t.clouds(20, 5, 103)))
    lichen = step(0.71, 0.77, t.clouds(7, 5, 104)) * step(0.40, 0.55, t.clouds(1.1, 3, 105))
    c = mix(c, mix(color("#b9b59a"), color("#b79a3f"), step(0.45, 0.6, t.clouds(26, 2, 106))), 0.6 * lichen)
    height = (t.clouds(1.0, 3, 107) - 0.5) * 0.10 + (t.clouds(6, 3, 108) - 0.5) * 0.15 + 0.06 * lichen
    return t, c, 0.90 + 0 * height, height, lichen, 1 + 0 * height


def iron():
    """Black paint on cast iron, with rust. The mask is where it rusts."""
    t = Tile(60, pixels=1024)
    rust = step(0.58, 0.70, t.clouds(11, 6, 111, 0.6))
    height = (t.clouds(1.6, 3, 112) - 0.5) * 0.06 + rust * (0.05 + (t.clouds(0.8, 3, 113) - 0.5) * 0.12)
    c = mix(tint(color("#34383a"), 0.8 + 0.4 * t.clouds(5, 3, 114)), tint(color("#7a4526"), 0.55 + 0.9 * t.clouds(2.0, 4, 115)), rust)
    return t, c, mix(0.50, 0.92, rust), height, rust, 1 + 0 * height


def bark():
    """A plane tree sheds its bark in plates, and is cream, olive and grey underneath."""
    t = Tile(200, pixels=1024)
    lost = (t.clouds(20, 4, 121) - 0.5) * 26
    layers = []
    for seed, grain in ((3, (30, 44)), (4, (22, 34))):
        who, edge, _ = t.cells(grain, seed, 0.95)
        layers.append((t.bend(each(who, seed), lost, lost * 0.7), t.bend(edge, lost, lost * 0.7)))
    (a, ea), (b, eb) = layers
    c = mix(tint(color("#c3b796"), 0.80 + 0.35 * t.clouds(6, 4, 122)), tint(color("#8d8a62"), 0.8 + 0.4 * t.clouds(5, 4, 123)), step(0.50, 0.53, a))
    top = step(0.42, 0.44, b)
    c = mix(c, tint(color("#8a7a66"), 0.66 + 0.6 * t.clouds((3, 7), 4, 124)), top)
    height = 0.35 * step(0.50, 0.53, a) + 0.6 * top + (t.clouds((2.5, 5), 4, 125) - 0.5) * (0.12 + 0.5 * top)
    return t, c, 0.90 + 0 * height, height, top, t.shade(height, 0.6)


def rock():
    """Limestone of the shore: grey ledges, one above the other, and rust in the few cracks."""
    t = Tile(500)
    big, ridge = t.clouds(110, 6, 131), t.ridges(60, 6, 132)
    who, edge, _ = t.cells((95, 60), 6, 0.95)
    split = step(3.5, 0, t.bend(edge, (big - 0.5) * 70, (t.clouds(60, 5, 133) - 0.5) * 60)) * step(0.50, 0.62, t.clouds(70, 4, 137))  # most of them close again
    layer = (t.y / 500 * 9 + (big - 0.5) * 2.6 + (t.clouds(35, 4, 138) - 0.5) * 0.5) % 1.0
    ledge = step(0, 0.75, layer) * step(1.0, 0.90, layer)
    height = 9 * big + 7 * ridge + 5 * ledge - 5 * split + (t.clouds(5, 4, 134) - 0.5) * 1.0
    c = tint(color("#a79f8e"), 0.60 + 0.34 * ridge + 0.12 * ledge + 0.25 * t.clouds(9, 5, 135), (t.clouds(50, 4, 136) - 0.5) * 0.7)
    c = mix(c, color("#6f5638"), 0.45 * split)
    return t, c, 0.92 + 0 * height, height, ridge, t.shade(height, 2, 9)


def stone():
    """Hewn limestone for steps, frames and rims: chisel marks, small pits, worn smooth in places. Tinted by the piece."""
    t = Tile(200)
    sweep = t.clouds((26, 14), 4, 211)
    chisel = t.bend(t.noise((0.9, 5.5), 212), (sweep - 0.5) * 9, 0 * sweep) * step(0.42, 0.62, t.clouds(34, 3, 213))
    pits = step(0.70, 0.80, t.clouds(1.3, 3, 214)) * step(0.45, 0.72, t.clouds(17, 3, 215))
    crack = line(t.clouds(38, 5, 216) - 0.5, 0.006) * step(0.60, 0.68, t.clouds(50, 2, 217))
    height = (t.clouds(12, 5, 218) - 0.5) * 0.5 + 0.10 * chisel - 0.24 * pits - 0.25 * crack + (t.noise(0.5, 219) - 0.5) * 0.05
    c = tint((0.60, 0.575, 0.53), 0.80 + 0.30 * t.clouds(20, 6, 220) + 0.10 * (t.noise(0.6, 221) - 0.5), (t.clouds(46, 4, 222) - 0.5) * 0.35)
    c = mix(c, c * np.array((0.66, 0.60, 0.52)), 0.55 * step(0.56, 0.76, t.clouds(28, 6, 223)))
    c = mix(c, c * 0.45, np.maximum(0.7 * pits, crack))
    lichen = step(0.72, 0.77, t.clouds(6, 5, 224)) * step(0.45, 0.6, t.clouds(1.2, 3, 225))
    c = mix(c, color("#b3a45e"), 0.5 * lichen)
    return t, c, 0.90 - 0.16 * t.clouds(30, 3, 226), height, lichen, np.clip(1 - 0.5 * pits - 0.6 * crack, 0, 1)


def sand():
    """The bottom by the quay, and bare ground: sand with ripples, shells and pebbles."""
    t = Tile(250, pixels=1024)
    ripple = 0.5 + 0.5 * np.sin((t.y / 250 * 24 + (t.clouds(60, 3, 141) - 0.5) * 7) * 2 * np.pi)
    who, edge, _ = t.cells(5.5, 7, 0.9)
    pebble = step(0.0, 0.8, edge - 1.3) * step(0.80, 0.86, each(who, 1))
    height = 0.35 * ripple + (t.clouds(8, 4, 142) - 0.5) * 0.5 + pebble * 0.7
    c = tint(color("#c2ab80"), 0.86 + 0.05 * ripple + 0.25 * t.noise(0.7, 143) + 0.15 * (t.clouds(30, 4, 144) - 0.5))
    c = mix(c, tint(color("#a39a8c"), each(who, 2, 0.6, 1.4), each(who, 3, -0.3, 0.3)), pebble)
    return t, c, 0.95 + 0 * height, height, pebble, t.shade(height, 0.8)


def _streaks(t, grain, seed, ways):
    """Thin things that lie across each other in many directions: how high each place is, and the number of the layer that is on top. Slanting a
    picture by a whole number keeps it seamless."""
    top, who = np.full(t.x.shape, -1.0, np.float32), np.zeros(t.x.shape, np.float32)
    for i, (lean, flip) in enumerate(ways):
        field = t.noise(grain if not flip else grain[::-1], seed + i * 7)
        curl = [(t.clouds(17, 2, seed + i * 7 + k) - 0.5) * 24 for k in (1, 2)]    # none of them is straight
        field = t.bend(field, lean * t.y + curl[0], curl[1]) if not flip else t.bend(field, curl[0], lean * t.x + curl[1])
        field = field + 0.35 * (t.clouds(9, 2, seed + i * 7 + 3) - 0.5)
        who = np.where(field > top, i, who)
        top = np.maximum(top, field)
    return top, who


def grass():
    """A meadow in late summer from above: short blades in every direction, dry ones among the green, clover and a little earth."""
    t = Tile(300)
    blades, who = _streaks(t, (0.75, 6.5), 401, [(0, 0), (1, 0), (-1, 0), (0, 1), (1, 1), (-1, 1), (2, 0), (-2, 1)])
    lush = t.clouds(70, 5, 402)
    clump = t.clouds(16, 4, 403)
    height = 3.2 * (blades - 0.5) + 2.6 * clump
    fresh, dry = color("#6f8a34"), color("#b7a35c")
    share = np.clip(0.36 + 0.55 * (0.5 - lush) + 0.55 * (each(who.astype(int), 5) - 0.5) + 0.7 * (t.noise(4, 404) - 0.5), 0, 1)
    c = tint(mix(np.broadcast_to(fresh, t.x.shape + (3,)), dry, share), 0.42 + 0.95 * step(0.45, 0.95, blades) + 0.30 * (clump - 0.5), (t.clouds(30, 3, 405) - 0.5) * 0.4)
    c = mix(c, tint(color("#6a553a"), 0.7 + 0.5 * t.noise(0.9, 406)), step(0.60, 0.50, blades) * step(0.56, 0.74, t.clouds(22, 4, 407)) * 0.85)
    leaf, edge, _ = t.cells(3.4, 41, 0.9)                             # clover lies low between the blades
    clover = step(0.1, 0.5, edge) * step(0.66, 0.72, t.clouds(38, 3, 408)) * step(0.74, 0.60, blades)
    c = mix(c, tint(color("#4d7a35"), each(leaf, 2, 0.7, 1.3)), clover * 0.8)
    return t, c, 0.86 + 0 * height, height, lush, t.shade(height, 0.7, 2.5)


def forest():
    """The floor of a pine wood: a carpet of needles, cones and leaves that fell last year, moss where it is damp."""
    t = Tile(300)
    needles, who = _streaks(t, (0.42, 9.0), 431, [(0, 0), (1, 0), (-1, 0), (0, 1), (1, 1), (-1, 1), (2, 1), (-2, 0), (3, 0)])
    lumps = t.clouds(28, 5, 432)
    c = tint(color("#7d5a38"), 0.45 + 0.90 * step(0.50, 0.95, needles) + 0.3 * (lumps - 0.5), (each(who.astype(int), 3) - 0.5) * 0.45 + (t.clouds(12, 3, 433) - 0.5) * 0.3)
    height = 1.3 * (needles - 0.5) + 3.0 * lumps
    leaf, edge, (ox, oy) = t.cells(7.5, 43, 0.95)
    turn = each(leaf, 1, 0, 6.28)
    u, v = ox * np.cos(turn) + oy * np.sin(turn), oy * np.cos(turn) - ox * np.sin(turn)
    shape = step(1.0, 0.86, np.hypot(u / each(leaf, 2, 2.4, 3.6), v / each(leaf, 3, 1.1, 1.9))) * step(0.52, 0.56, each(leaf, 4))
    rib = np.exp(-(v / 0.10) ** 2)
    c = mix(c, tint(color("#9a6b3a"), each(leaf, 5, 0.6, 1.35) * (1 - 0.25 * rib), each(leaf, 6, -0.3, 0.35)), shape)
    height = height + shape * (0.9 + 0.35 * np.abs(v))
    moss = step(0.60, 0.76, t.clouds(26, 5, 434) + 0.16 * (t.clouds(4, 3, 435) - 0.5))
    c = mix(c, tint(color("#5d7030"), 0.55 + 0.9 * t.clouds(1.6, 3, 436)), moss * (1 - 0.6 * shape))
    height = height + moss * (1.2 + 0.8 * t.clouds(2.2, 3, 437))
    return t, c, 0.93 - 0.08 * shape, height, moss, t.shade(height, 0.6, 2.2)


def earth():
    """Bare ground that many have walked on: packed earth, grit and small stones."""
    t = Tile(300)
    soft = t.clouds(34, 6, 451)
    who, edge, _ = t.cells(4.6, 45, 0.95)
    size = each(who, 1)
    stone = step(0.0, 0.7, edge - 1.5 * (1 - size) - 0.35) * step(0.62, 0.70, size + 0.25 * (t.clouds(40, 3, 452) - 0.5))
    grit = t.noise(0.7, 453)
    height = 2.2 * soft + 0.25 * grit + stone * (0.6 + 0.9 * np.minimum(edge, 1.6) / 1.6) + (t.clouds(6, 4, 454) - 0.5) * 0.7
    c = tint(color("#a08259"), 0.74 + 0.30 * soft + 0.22 * grit, (t.clouds(50, 4, 455) - 0.5) * 0.35)
    c = mix(c, tint(color("#aaa08e"), each(who, 2, 0.6, 1.25), each(who, 3, -0.25, 0.3)), stone)
    return t, c, 0.95 - 0.12 * stone, height, stone, t.shade(height, 0.6, 2.4)


def asphalt():
    """A road that has been driven on for years: small stones in tar, polished a little, with a few cracks that were filled."""
    t = Tile(400)
    who, edge, _ = t.cells(1.15, 47, 0.9)
    stone = step(0.02, 0.22, edge)
    old = t.clouds(90, 5, 471)
    c = tint(color("#5a5a5c"), mix(0.42, each(who, 1, 0.70, 1.30), stone) * (0.86 + 0.28 * old), each(who, 2, -0.10, 0.16))
    _, wide, _ = t.cells(170, 48, 0.95)
    crack = step(1.1, 0.4, t.bend(wide, (t.clouds(30, 5, 472) - 0.5) * 50, (t.clouds(30, 5, 473) - 0.5) * 50)) * step(0.55, 0.62, t.clouds(120, 3, 474))
    c = mix(c, color("#2c2c2e"), 0.8 * crack)
    height = stone * each(who, 3, 0.05, 0.16) + 0.25 * (old - 0.5) + 0.05 * crack
    return t, c, mix(0.80 - 0.12 * stone, 0.45, crack), height, crack, t.shade(height, 0.3)


def scrub():
    """Hills from afar: dry grass with bushes and pines. The mask is how high things grow."""
    t = Tile(6000)
    who, edge, (ox, oy) = t.cells(190, 8, 0.95)
    where = t.clouds(1500, 5, 151)
    size = each(who, 1, 35, 95) * step(0.30, 0.46, where + each(who, 2, -0.18, 0.18))
    ragged = (t.clouds(60, 4, 152) - 0.5) * 60
    crown = np.sqrt(np.clip(1 - ((np.hypot(ox, oy) + ragged) / np.maximum(size, 1)) ** 2, 0, 1)) * (size > 1)
    height = crown * size * 0.9 * (0.75 + 0.5 * t.clouds(40, 3, 153)) + (t.clouds(120, 4, 154) - 0.5) * 20
    dry = tint(color("#8d8158"), 0.72 + 0.5 * t.clouds(90, 6, 155), (t.clouds(700, 3, 156) - 0.5) * 0.4)
    dry = mix(dry, tint(color("#a99e8a"), 0.8 + 0.4 * t.clouds(60, 5, 157)), step(0.62, 0.72, t.clouds(500, 5, 158)))
    green = tint(color("#465730"), each(who, 3, 0.55, 1.25) * (0.6 + 0.6 * crown), each(who, 4, -0.25, 0.30))
    c = mix(dry, green, step(0.02, 0.25, crown))
    return t, c, 0.96 + 0 * height, height, crown, t.shade(height, 30, 90)


def waves():
    """Wind waves of many lengths that repeat. Only the bumps are used, and foam as the mask."""
    t = Tile(1200, pixels=1024)
    dice = np.random.default_rng(161)
    height = np.zeros_like(t.x)
    for _ in range(110):
        long = 1200 / dice.uniform(3, 60) ** 1.0
        a = dice.normal(0.5, 0.65)
        kx, ky = np.round(1200 / long * np.cos(a)), np.round(1200 / long * np.sin(a))
        k = np.hypot(kx, ky)
        if k < 1:
            continue
        phase = (t.x * kx + t.y * ky) / 1200 * 2 * np.pi + dice.uniform(0, 6.28)
        height = height + (1200 / k) * 0.0085 * (np.exp(np.sin(phase) - 1) * 2 - 1) * dice.uniform(0.4, 1)
    _, edge, _ = t.cells(70, 9, 0.95)
    lace = t.bend(edge, (t.clouds(40, 4, 162) - 0.5) * 60, (t.clouds(40, 4, 163) - 0.5) * 60)
    foam = np.clip(step(6.0, 0.5, lace) * 0.8 + step(0.62, 0.8, t.clouds(25, 5, 164)) * 0.6, 0, 1)
    return t, np.repeat(foam[..., None], 3, -1), 0.1 + 0 * height, height, foam, 1 + 0 * height


def foam():
    """Foam as it floats: a net of white around open water, that is torn apart and joins again. Red is the net, green the bubbles in it, blue
    how much of it there is in each place."""
    t = Tile(420, pixels=1024)
    pull = [(t.clouds(60, 5, s) - 0.5) * 95 for s in (171, 172)]
    net = 0
    for grain, seed, wide in ((58, 173, 5.5), (27, 174, 3.2), (13, 175, 1.8)):
        _, edge, _ = t.cells(grain, seed, 0.95)
        net = np.maximum(net, step(wide, wide * 0.12, t.bend(edge, *pull)) * (0.55 + 0.45 * t.clouds(grain * 1.5, 3, seed + 9)))
    _, edge, _ = t.cells(3.0, 176, 0.9)
    bubbles = step(0.0, 0.55, edge) * step(1.25, 0.7, edge) * 0.7 + 0.3 * t.noise(1.4, 177)
    much = step(0.30, 0.72, t.clouds(105, 5, 178))
    return t, np.stack((np.clip(net * (0.35 + 0.65 * much) * (0.7 + 0.3 * bubbles), 0, 1), bubbles, much), -1), 0.7 + 0 * net, net, net, 1 + 0 * net


def cloth():
    """Canvas for awnings and cushions, in white."""
    t = Tile(24, pixels=512)
    u, v = t.x / t.wide * 96, t.y / t.high * 96
    over = (np.floor(u) + np.floor(v)) % 2 < 1
    a, b = np.sqrt(np.clip(1 - ((u % 1) * 2 - 1) ** 2 * 0.9, 0, 1)), np.sqrt(np.clip(1 - ((v % 1) * 2 - 1) ** 2 * 0.9, 0, 1))
    height = np.where(over, a, b) * 0.045 + (t.clouds(6, 3, 171) - 0.5) * 0.05
    c = tint((0.84, 0.83, 0.80), 0.78 + 0.22 * np.where(over, a, b) + 0.12 * (t.clouds(8, 4, 172) - 0.5))
    return t, c, 0.92 + 0 * height, height, np.where(over, a, b), 1 + 0 * height


def rugs():
    """Four flat-woven rugs side by side, each 130 by 210 cm, with patterns in steps as a loom makes them."""
    t = Tile(520, 210, 2048)
    wool = {"#": color("#7e1f1d"), "b": color("#1f3a56"), "o": color("#c98a2e"), "w": color("#dccfb4"), "g": color("#3d5a3c"), "k": color("#2a1d1a"), "t": color("#2f7f86"), "p": color("#8f3d5e")}
    looks = (("#", "b", "o", "w"), ("b", "#", "w", "o"), ("t", "k", "w", "o"), ("o", "#", "b", "w"))
    px, py = np.floor(t.x / 2.5).astype(int), np.floor(t.y / 2.5).astype(int)      # knots
    c = np.zeros(t.x.shape + (3,), np.float32)
    for i, (ground, field, one, two) in enumerate(looks):
        here = (px >= i * 52) & (px < (i + 1) * 52)
        x, y = np.minimum(px - i * 52, 51 - px + i * 52), np.minimum(py, 83 - py)
        mx, my = np.abs(px - i * 52 - 25.5).astype(int), (py + 1) % 28 - 14
        rug = np.empty(t.x.shape + (3,), np.float32); rug[:] = wool[ground]
        inner = (x > 9) & (y > 9)
        rug[inner] = wool[field]
        diamond = mx + np.abs(my)
        for low, high, wo in ((0, 3, two), (3, 6, ground), (6, 9, one), (9, 11, two), (11, 14, ground)):
            rug[inner & (diamond >= low) & (diamond < high)] = wool[wo]
        hook = inner & (diamond >= 16) & ((mx * 3 + np.abs(my) * 5) % 11 < 3)
        rug[hook] = wool[one]
        rug[(np.minimum(x, y) == 9) | (np.minimum(x, y) == 3)] = wool[two]
        teeth = (np.minimum(x, y) > 3) & (np.minimum(x, y) < 9)
        run = np.where(x < y, py, px)
        rug[teeth & ((run + np.minimum(x, y)) % 6 < 3)] = wool[one]
        c[here] = rug[here]
    ribs = 0.5 + 0.5 * np.sin(t.y / 210 * 210 / 0.55 * 2 * np.pi / 2)
    c = c * (0.74 + 0.34 * t.noise((3.5, 0.6), 181) + 0.16 * ribs - 0.05)[..., None]
    height = 0.10 * ribs + 0.05 * t.noise((3.5, 0.6), 182)
    return t, np.clip(c, 0, 1), 0.95 + 0 * height, height, ribs, 1 + 0 * height


def net():
    """Fishing net and its shadow side. The mask is the thread."""
    t = Tile(48, pixels=1024)
    u, v = (t.x + t.y) / 6 + (t.clouds(12, 2, 191) - 0.5) * 0.35, (t.x - t.y) / 6 + (t.clouds(12, 2, 192) - 0.5) * 0.35
    d = np.minimum(np.abs((u + 0.5) % 1 - 0.5), np.abs((v + 0.5) % 1 - 0.5))
    knot = np.hypot((u + 0.5) % 1 - 0.5, (v + 0.5) % 1 - 0.5)
    mask = np.maximum(step(0.075, 0.045, d), step(0.14, 0.10, knot))
    c = tint(color("#2f7d78"), 0.7 + 0.6 * t.noise((0.8, 0.8), 193))
    return t, c, 0.9 + 0 * d, mask * 0.3, mask, 1 + 0 * d


ALL = {"Slabs": slabs, "Setts": setts, "Wear": wear, "Rubble": rubble, "Plaster": plaster, "Wood": wood, "Clay": clay, "Iron": iron, "Bark": bark, "Rock": rock, "Stone": stone,
       "Sand": sand, "Grass": grass, "Forest": forest, "Earth": earth, "Asphalt": asphalt, "Scrub": scrub, "Waves": waves, "Foam": foam, "Cloth": cloth, "Rugs": rugs, "Net": net}


def lit(t, c, rough, height, light, pixels=700):
    """How it looks in low sun, one tile and the start of the next."""
    n = np.concatenate((t.normals(height) * 2 - 1, np.ones(c.shape[:2] + (1,))), -1)
    n[..., 1] *= -1
    n[..., 2] = np.sqrt(np.clip(1 - n[..., 0] ** 2 - n[..., 1] ** 2, 0.01, 1))
    sun = np.array((-0.55, 0.50, 0.62)); sun = sun / np.linalg.norm(sun)
    shade = np.clip(n @ sun, 0, 1)[..., None] * np.array((1.35, 1.2, 0.95)) + light[..., None] * np.array((0.28, 0.33, 0.42))
    p = c * shade
    p = np.concatenate((p, p[:, :t.cols // 4]), 1)
    p = np.concatenate((p, p[:int(t.cols * 1.25) - t.rows]), 0) if t.rows < t.cols * 1.25 else p[:int(t.cols * 1.25)]
    f = max(1, p.shape[0] // pixels)
    h, w = p.shape[0] // f * f, p.shape[1] // f * f
    return p[:h, :w].reshape(h // f, f, w // f, f, 3).mean((1, 3))[:pixels, :pixels]


os.makedirs(OUT, exist_ok=True)
words = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
for name in [w for w in words if w in ALL] or ALL:
    t, c, rough, height, mask, light = ALL[name]()
    paint.save(os.path.join(OUT, f"T_{name}.png"), np.concatenate((c, np.broadcast_to(rough, c.shape[:2])[..., None]), -1))
    paint.save(os.path.join(OUT, f"T_{name}Shape.png"), np.concatenate((t.normals(height), mask[..., None], light[..., None]), -1), screen=False)
    if name in STONES:                                                # half as fine is enough, and it cannot be compressed
        who, ox, oy = (np.asarray(v)[::2, ::2] for v in STONES[name])
        paint.save(os.path.join(OUT, f"T_{name}Who.png"), np.stack((ox / 96 + 0.5, oy / 96 + 0.5, each(who, 9), each(who, 10)), -1), screen=False)
    if "look" in words:
        view = lit(t, c, rough, height, light)
        frame = np.zeros((700, 700, 3)); frame[:view.shape[0], :view.shape[1]] = view
        SHOWN.append(frame)
    print(f"LOOK {time.time() - began:5.1f} s  {name}", flush=True)
if SHOWN:
    while len(SHOWN) % 4:
        SHOWN.append(np.zeros_like(SHOWN[0]))
    rows = [np.concatenate(SHOWN[i:i + 4], 1) for i in range(0, len(SHOWN), 4)][::-1]
    paint.save(os.path.join(OUT, f"look-{'-'.join(w for w in words if w in ALL)[:40]}.png"), np.concatenate(rows, 0))
print("DONE")
