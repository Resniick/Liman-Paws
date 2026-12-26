"""Makes the dog of the bazaar, a sandy shepherd with a black mask, and computes its bark.

Run with: Tools/run-blender.ps1 Tools/blender/make_dog.py
Then: Tools/run-editor-script.ps1 -Script Tools/import_dog.py

Writes SM_Dog*.fbx to Saved/Blender/Dog, and SourceAudio/Dog/bark_1.wav. Sizes in cm, X forward. The body stands with the
ground at 0; the head and the legs are made around the place they turn about, as in Source/LimanPaws/Animals/Dog.cpp.
"""
import os
import sys
import wave

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)
from liman_paint import color as linear
from liman_shape import Field, ball, chain, limb
from liman_view import clear

ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "Saved", "Blender", "Dog")
SOUND = os.path.join(ROOT, "SourceAudio", "Dog")

SANDY, PALE, DARK, BLACK = (np.array(linear(c)[:3]) for c in ("#a8875f", "#d6c3a2", "#3a2a20", "#0d0b0b"))


def blend(base, other, amount):
    return base + (other - base) * np.clip(amount, 0, 1)[:, None]


def body_colors(p):
    x, z = p[:, 0], p[:, 2]
    c = np.tile(SANDY, (len(p), 1))
    c = blend(c, PALE, (46 - z) / 8)                                   # belly
    c = blend(c, PALE, np.minimum((x - 28) / 6, (62 - z) / 8))         # chest
    return blend(c, DARK, np.minimum((z - 62) / 8, (18 - x) / 10) * 0.55)  # a darker back


def head_colors(p):
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    c = np.tile(SANDY, (len(p), 1))
    c = blend(c, DARK, (x - 21) / 3)                                   # the muzzle
    c = blend(c, DARK, np.minimum((z - 18) / 3, (np.abs(y) - 6) / 2))  # ears
    for side in (-1, 1):
        c = blend(c, BLACK, (2.4 - np.linalg.norm(p - (19.4, side * 6.2, 13.7), axis=1)) * 3)  # eyes
    return blend(c, BLACK, (4.0 - np.linalg.norm(p - (30.5, 0, 9), axis=1)) * 2)  # nose


def leg_colors(p):
    c = np.tile(SANDY, (len(p), 1))
    return blend(c, PALE, (-38 - p[:, 2]) / 6)                         # pale paws


def sculpt(name, shapes, low, high, colors, melt=3.0, step=0.7, detail=0.4):
    field = Field(low, high, step)
    for i, shape in enumerate(shapes):
        field.join(shape, 0.0 if i == 0 else melt)
    made = field.to_mesh(name, detail=detail)
    mesh = made.data
    p = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", p)
    p = p.reshape(-1, 3)
    rough = 1 + 0.035 * np.sin(p @ (1.9, 2.3, 1.4)) * np.sin(p @ (-1.1, 0.7, 2.9))  # A coat is never one flat color.
    rgba = np.column_stack((colors(p) * rough[:, None], np.ones(len(p))))
    mesh.color_attributes.new("Color", "FLOAT_COLOR", "POINT").data.foreach_set("color", rgba.astype(np.float32).ravel())
    mesh.materials.append(bpy.data.materials.new(name))
    bpy.context.view_layer.update()
    for thing in bpy.context.view_layer.objects:
        thing.select_set(thing is made)
    if not made.select_get():
        raise RuntimeError(f"{name} would be saved without its shape")
    bpy.context.view_layer.objects.active = made
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, f"{name}.fbx"), use_selection=True, object_types={"MESH"}, mesh_smooth_type="FACE",
                             colors_type="LINEAR", bake_anim=False, use_tspace=False, axis_forward="-Z", axis_up="Y", apply_unit_scale=True)
    print(f"LOOK {name}: {len(mesh.polygons)} faces", flush=True)


def body():
    shapes = [ball((17, 0, 53), (21, 15, 19)),                        # chest
              limb((12, 0, 55), (-24, 0, 56), 15, 13),                # loin
              ball((-26, 0, 55), (15, 14, 15)),                       # hips
              limb((24, 0, 60), (37, 0, 68), 13, 9.5)]                # neck
    shapes += [ball((-28, side * 9, 51), (11, 7, 12)) for side in (-1, 1)]  # thighs
    shapes += [ball((20, side * 10, 53), (9, 7, 13)) for side in (-1, 1)]   # shoulders
    shapes += chain([(-37, 0, 60), (-47, 0, 52), (-52, 0, 40), (-51, 0, 29), (-46, 0, 24)], [6, 5, 4.2, 3.4, 2.2])  # tail
    sculpt("SM_DogBody", shapes, (-62, -26, 14), (52, 26, 84), body_colors)


def head():
    shapes = [ball((10, 0, 11), (12, 11.5, 11)),
              limb((-2, 0, 0), (8, 0, 8), 10, 10),                    # where it sits on the neck
              limb((15, 0, 10), (28, 0, 7.5), 7.5, 5.2),              # muzzle
              limb((15, 0, 5), (25, 0, 3.5), 4.5, 3)]                 # jaw
    for side in (-1, 1):
        shapes.append(limb((6, side * 9, 18), (5, side * 14, 7), 5, 2.5, flat=0.4))  # hanging ears
    shapes.append(ball((30, 0, 9), 3.2))                              # nose
    shapes += [ball((19.0, side * 6.0, 13.6), 1.9) for side in (-1, 1)]     # eyes
    sculpt("SM_DogHead", shapes, (-16, -22, -12), (40, 22, 30), head_colors, melt=2.0, step=0.5, detail=0.0)  # Every face: the eyes are painted on them.


def front_leg():
    shapes = chain([(0, 0, 0), (1, 0, -25), (2.5, 0, -46)], [7.5, 5, 4])
    shapes.append(ball((5, 0, -48.5), (7, 5.2, 3.6)))
    sculpt("SM_DogFrontLeg", shapes, (-12, -12, -56), (18, 12, 12), leg_colors, melt=2.0, step=0.6)


def hind_leg():
    shapes = chain([(0, 0, 0), (6, 0, -18), (-6, 0, -34), (-2, 0, -47)], [9.5, 6, 4.2, 4])
    shapes.append(ball((1, 0, -48.5), (7, 5.2, 3.6)))
    sculpt("SM_DogHindLeg", shapes, (-18, -14, -56), (20, 14, 14), leg_colors, melt=2.0, step=0.6)


def bark():
    """One deep woof: a throat that drops in pitch and breaks into noise, shaped by the mouth."""
    rate, seconds = 44100, 0.3
    t = np.arange(int(rate * seconds)) / rate
    dice = np.random.default_rng(7)
    pitch = np.interp(t, (0, 0.03, 0.12, 0.3), (240, 390, 300, 180))
    phase = np.cumsum(pitch * (1 + 0.04 * dice.standard_normal(len(t)))) / rate
    throat = (2 * (phase % 1) - 1) + 0.6 * dice.standard_normal(len(t))
    hertz = np.fft.rfftfreq(len(t) * 2, 1 / rate)
    mouth = sum(gain / np.sqrt(1 + ((hertz - at) / wide) ** 2) for at, wide, gain in ((480, 120, 1.0), (1150, 180, 0.6), (2600, 350, 0.18)))
    sound = np.fft.irfft(np.fft.rfft(throat, len(t) * 2) * mouth)[:len(t)]
    sound *= np.interp(t, (0, 0.012, 0.07, 0.16, 0.3), (0, 1, 0.8, 0.25, 0))
    sound *= 0.85 / np.abs(sound).max()
    os.makedirs(SOUND, exist_ok=True)
    with wave.open(os.path.join(SOUND, "bark_1.wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(rate)
        file.writeframes((sound * 32767).astype(np.int16).tobytes())


clear()
os.makedirs(OUT, exist_ok=True)
body()
head()
front_leg()
hind_leg()
bark()
print("DONE")
