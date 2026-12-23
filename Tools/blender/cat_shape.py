"""The cat's anatomy: where its bones are, and the flesh around them. Sizes in cm, from a slim adult street cat.

X is forward, Y is the cat's left, Z is up, and the paws stand on zero.
"""
import numpy as np

from liman_shape import Field, axes, ball, limb, trunk

# Each bone: name, parent, start, end. Left limbs only; the right ones are mirrored.
SPINE = [
    ("pelvis", "root", (-12.0, 0, 21.0), (-17.0, 0, 20.8)),
    ("spine1", "root", (-12.0, 0, 21.0), (-5.0, 0, 21.8)),
    ("spine2", "spine1", (-5.0, 0, 21.8), (2.0, 0, 21.6)),
    ("chest", "spine2", (2.0, 0, 21.6), (10.5, 0, 21.6)),
    ("neck1", "chest", (10.5, 0, 21.6), (13.6, 0, 23.8)),
    ("neck2", "neck1", (13.6, 0, 23.8), (16.2, 0, 26.2)),
    ("head", "neck2", (16.2, 0, 26.2), (24.4, 0, 26.2)),
    ("jaw", "head", (18.8, 0, 24.7), (22.8, 0, 23.5)),
]
LIMBS = [
    ("scapula", "chest", (7.4, 2.5, 23.4), (12.2, 3.8, 16.8)),
    ("upperarm", "scapula", (12.2, 3.8, 16.8), (7.4, 4.0, 11.2)),
    ("forearm", "upperarm", (7.4, 4.0, 11.2), (9.2, 3.6, 3.4)),
    ("hand", "forearm", (9.2, 3.6, 3.4), (10.4, 3.6, 1.0)),
    ("fingers", "hand", (10.4, 3.6, 1.0), (12.9, 3.6, 0.7)),
    ("thigh", "pelvis", (-13.2, 3.4, 18.8), (-8.8, 4.5, 11.8)),
    ("shin", "thigh", (-8.8, 4.5, 11.8), (-17.2, 4.0, 7.3)),
    ("foot", "shin", (-17.2, 4.0, 7.3), (-15.3, 3.8, 1.2)),
    ("toes", "foot", (-15.3, 3.8, 1.2), (-12.4, 3.8, 0.7)),
    ("ear", "head", (17.4, 2.5, 29.6), (16.9, 4.1, 33.2)),
]
TAIL_START, TAIL_STEP, TAIL_BONES = np.array((-17.0, 0, 22.0)), np.array((-3.35, 0, -0.3)), 8

HEAD = np.array((18.8, 0, 27.0))  # The middle of the skull.
EYE = HEAD + (2.78, 1.95, 0.30)
EYE_RADIUS = 1.12


def bones():
    """Every bone as name, parent, start, end."""
    made = [("root", None, np.zeros(3), np.array((0, 0, 5.0)))]
    made += [(n, p, np.array(a, float), np.array(b, float)) for n, p, a, b in SPINE]
    for side, sign in (("_l", 1), ("_r", -1)):
        own = {n for n, *_ in LIMBS}
        flip = np.array((1, sign, 1))
        made += [(n + side, p + side if p in own else p, np.array(a) * flip, np.array(b) * flip) for n, p, a, b in LIMBS]
    for i in range(TAIL_BONES):
        made.append((f"tail{i + 1}", f"tail{i}" if i else "pelvis", TAIL_START + TAIL_STEP * i, TAIL_START + TAIL_STEP * (i + 1)))
    return made


def eye_direction(sign):
    """Eyes look forward and a little out and up."""
    v = np.array((1.0, 0.36 * sign, 0.06))
    return v / np.linalg.norm(v)


def _body(f):
    f.join(trunk([
        # x, middle, half width, above, below
        (-19.0, 20.2, 1.8, 2.0, 2.6),
        (-17.0, 19.4, 4.0, 4.0, 4.6),
        (-13.0, 19.0, 5.0, 4.9, 5.4),
        (-8.0, 18.6, 5.1, 4.9, 5.8),
        (-3.0, 18.0, 5.4, 5.2, 6.1),
        (2.0, 17.6, 5.6, 5.5, 6.3),
        (7.0, 17.6, 5.5, 5.9, 6.2),
        (11.0, 18.2, 5.0, 5.6, 5.6),
        (14.0, 19.4, 3.9, 4.8, 4.8),
        (15.6, 20.4, 2.3, 3.0, 3.2),
    ]), 1.0)
    f.join(limb((10.5, 0, 20.6), (16.6, 0, 26.0), 5.0, 3.9, flat=0.92), 3.0)   # neck, thick with fur
    f.join(limb((13.2, 0, 17.2), (16.2, 0, 22.6), 3.2, 2.7), 2.4)              # throat and breastbone
    for s in (1, -1):
        f.join(limb((7.6, 2.4 * s, 22.4), (11.8, 3.6 * s, 17.4), 1.7, 2.6, flat=0.72), 2.2)  # shoulder blade
        f.join(limb((11.8, 3.75 * s, 17.0), (7.6, 4.0 * s, 11.4), 2.6, 1.95), 1.9)
        f.join(limb((7.7, 4.0 * s, 11.6), (9.1, 3.65 * s, 4.0), 1.85, 1.2), 1.3)
        f.join(limb((9.1, 3.65 * s, 4.0), (10.3, 3.6 * s, 1.5), 1.18, 1.25), 0.9)
        _paw(f, np.array((11.1, 3.6 * s, 0)), 1.1)
        f.join(limb((-13.0, 3.0 * s, 17.8), (-10.2, 4.0 * s, 13.2), 4.6, 2.7, flat=0.68), 2.8)  # thigh
        f.join(limb((-15.8, 3.0 * s, 17.8), (-13.2, 3.7 * s, 12.8), 3.0, 2.2, flat=0.72), 2.2)
        f.join(limb((-10.0, 4.2 * s, 12.3), (-16.7, 4.0 * s, 7.7), 2.3, 1.25), 2.2)
        f.join(limb((-17.0, 4.0 * s, 7.8), (-16.8, 4.0 * s, 6.8), 1.0, 1.1), 0.8)               # hock
        f.join(limb((-16.8, 4.0 * s, 7.0), (-15.3, 3.8 * s, 1.6), 1.12, 1.2), 0.9)
        _paw(f, np.array((-14.4, 3.8 * s, 0)), 1.04)
    radius = lambda t: 1.35 - 0.05 * t - (0.35 if t >= TAIL_BONES else 0)
    for i in range(TAIL_BONES):
        a, b = TAIL_START + TAIL_STEP * i, TAIL_START + TAIL_STEP * (i + 1)
        f.join(limb(a + ((1.5, 0, -0.4) if i == 0 else (0, 0, 0)), b, radius(i), radius(i + 1)), 1.8 if i == 0 else 0.0)


def _paw(f, at, size):
    f.join(ball(at + (0.0, 0, 1.05), (1.8 * size, 1.5 * size, 1.15 * size)), 0.8)
    for x, y in ((0.95, -0.98), (1.45, -0.36), (1.45, 0.36), (0.95, 0.98)):
        f.join(ball(at + (x * size, y * size, 0.72 * size), (0.85 * size, 0.48 * size, 0.7 * size)), 0.22)


def _head(f):
    h = HEAD
    f.join(ball(h + (-0.6, 0, 0.45), (4.1, 3.7, 3.75)), 2.0)                 # skull
    f.join(ball(h + (1.5, 0, 1.0), (2.7, 3.0, 2.0)), 1.4)                    # brow
    f.join(limb(h + (2.6, 0, 0.8), h + (4.35, 0, -0.65), 1.5, 0.92), 1.1)    # bridge of the nose
    for s in (1, -1):
        f.join(ball(h + (0.5, 2.25 * s, -0.75), (2.5, 1.9, 2.0)), 1.6)       # cheekbone, the widest place
        f.join(limb(h + (1.6, 2.5 * s, -0.95), h + (3.6, 1.2 * s, -1.25), 1.15, 0.95), 1.0)
        f.join(ball(h + (3.95, 0.8 * s, -1.42), (1.25, 1.12, 0.92)), 0.45)   # whisker pad
        f.join(limb(h + (3.15, 1.0 * s, 1.45), h + (2.0, 3.1 * s, 1.6), 0.7, 0.5), 0.9)  # above the eye
    f.join(limb(h + (0.2, 0, -2.0), h + (3.5, 0, -2.4), 2.1, 0.85, flat=1.15), 1.0)      # jaw and chin
    f.join(ball(h + (3.75, 0, -2.35), (0.8, 0.95, 0.62)), 0.45)
    f.join(ball(h + (4.95, 0, -0.72), (0.5, 0.66, 0.42)), 0.3)               # nose
    f.cut(limb(h + (5.2, 0, -1.1), h + (5.02, 0, -1.9), 0.07, 0.07), 0.12)   # the split under it
    for s in (1, -1):
        f.cut(limb(h + (5.02, 0, -1.92), h + (4.1, 1.2 * s, -2.2), 0.08, 0.08), 0.15)    # mouth
        f.cut(limb(h + (4.1, 1.2 * s, -2.2), h + (2.8, 2.05 * s, -1.95), 0.08, 0.05), 0.15)
        f.cut(ball(h + (5.36, 0.3 * s, -0.76), (0.2, 0.15, 0.11)), 0.08)     # nostril
        # The eye: an almond, higher at the outer corner, with lids that follow the ball.
        eye = EYE * (1, s, 1)
        look = axes(eye_direction(s))
        tilt = np.radians(12) * s
        turn = np.array([look[0], np.cos(tilt) * look[1] + np.sin(tilt) * look[2], -np.sin(tilt) * look[1] + np.cos(tilt) * look[2]])
        f.join(ball(eye - look[0] * 0.05, EYE_RADIUS + 0.2), 0.35)           # lids
        f.cut(ball(eye + look[0] * 1.3, (1.6, 1.08, 0.6), turn), 0.06)       # opening
        f.cut(ball(eye, EYE_RADIUS + 0.02), 0.01)
        # The ear: a broad cone, hollow in front, leaning out.
        base, tip = h + (-1.2, 2.35 * s, 2.1), h + (-1.7, 3.95 * s, 6.0)
        front = np.array((0.88, 0.48 * s, 0.1))
        up = (tip - base) / np.linalg.norm(tip - base)
        side = np.cross(up, front); side /= np.linalg.norm(side)
        front = np.cross(side, up)
        f.join(limb(base, tip, 1.95, 0.3, flat=0.6, side=front), 1.3)
        f.cut(limb(base + front * 1.3 + up * 1.15, tip + front * 0.5 - up * 0.7, 1.28, 0.14, flat=0.55, side=front), 0.3)


def sculpt(step=0.16):
    f = Field((-48, -7.5, -0.6), (28, 7.5, 38.5), step)
    _body(f)
    _head(f)
    f.value = np.maximum(f.value, (0.02 - (f.low[2] + f.step * np.arange(f.count[2], dtype=np.float32)))[None, None, :])  # flat soles
    return f
