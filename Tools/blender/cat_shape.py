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

HEAD = np.array((18.8, 0, 27.0))  # The middle of the skull. Places on the face are given from here.
SKULL, SKULL_SIZE = np.array((-0.6, 0, 0.75)), np.array((4.1, 3.65, 3.85))
EYE = HEAD + (2.30, 1.80, 0.85)
EYE_RADIUS = 1.10
EYE_TILT = np.radians(17)          # the outer corner is the higher one
EYE_WIDE, EYE_HIGH, EYE_LOW = 0.80, 0.44, 0.48  # half the opening's width, and how far the lids are from its middle
LIDS = ("lid_up", "lid_low")
LID_SKIN = 0.95                     # how far from the rim the skin still gives when an eye closes
NOSE = np.array((5.24, 0, -1.12))
MOUTH = [(5.22, 0.0, -1.98), (4.92, 0.62, -2.24), (4.22, 1.25, -2.32), (3.15, 1.98, -2.02)]  # the left half, from the middle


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
    for side, sign in (("_l", 1), ("_r", -1)):  # Lids turn around the middle of the eye, about a line along its opening.
        eye = EYE * (1, sign, 1)
        made += [(lid + side, "head", eye, eye + eye_axes(sign)[1] * EYE_WIDE) for lid in LIDS]
    return made


def lid_shares(p):
    """How much places on the skin go along with the upper and with the lower lid of the eye on their side: all of it at the rim,
    less towards the corners, where the lids are joined, and nothing a little way off."""
    u, v, gap = around_eye(p)
    full = 1 - np.clip(np.abs(u / EYE_WIDE), 0, 1) ** 2.5
    near = 1 - np.clip(gap / LID_SKIN, 0, 1)
    share = full * near * near * (3 - 2 * near)
    share = np.where(np.linalg.norm(np.stack((p[..., 0], np.abs(p[..., 1]), p[..., 2]), -1) - EYE, axis=-1) < 2.4, share, 0)
    return np.where(v > -0.04, share, 0), np.where(v > -0.04, 0, share)


def eye_direction(sign):
    """Eyes look forward and a little out and up."""
    v = np.array((1.0, 0.30 * sign, 0.05))
    return v / np.linalg.norm(v)


def eye_axes(sign):
    """Rows: where the eye looks, along the opening towards its outer corner, and across it upwards."""
    look = eye_direction(sign)
    out = np.cross((0, 0, 1), look) * sign
    out /= np.linalg.norm(out)
    up = np.cross(look, out) * sign
    c, s = np.cos(EYE_TILT), np.sin(EYE_TILT)
    return np.array([look, c * out + s * up, c * up - s * out])


def lid_gap(u, v):
    """How far a place is outside the opening between the lids, in cm, seen from the front. Below zero is the eye itself.

    An almond: the upper lid is fullest towards the outer corner, the lower one towards the nose.
    """
    a = np.clip(u / EYE_WIDE, -1.6, 1.6)
    full = 1 - np.abs(a) ** 2.5
    above = v - EYE_HIGH * full * (1 + 0.26 * a)
    below = -v - EYE_LOW * full * (1 - 0.22 * a)
    return np.maximum(above, below) / np.sqrt(1 + (1.35 * a) ** 2)


def around_eye(p):
    """For places on either side of the head: along the opening, across it, and how far outside it."""
    q = np.stack((p[..., 0], np.abs(p[..., 1]), p[..., 2]), -1) - EYE
    look, out, up = eye_axes(1)
    u, v = q @ out, q @ up
    return u, v, np.where(q @ look > -0.6, lid_gap(u, v), 9.0)


def _opening(sign):
    eye, (look, out, up) = EYE * (1, sign, 1), eye_axes(sign)
    def distance(x, y, z):
        d = (x - eye[0], y - eye[1], z - eye[2])
        a, u, v = (sum(d[i] * w[i] for i in range(3)) for w in (look, out, up))
        return np.maximum(lid_gap(u, v), 0.25 - a)
    return distance, eye - 1.6, eye + 2.2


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
    f.join(ball(h + SKULL, SKULL_SIZE), 2.0)
    f.join(ball(h + (1.25, 0, 1.55), (2.5, 2.75, 2.1)), 1.4)                 # brow
    f.join(limb(h + (2.75, 0, 1.25), h + (4.66, 0, -0.64), 1.12, 0.78), 0.9)  # bridge of the nose
    for s in (1, -1):
        f.join(ball(h + (0.6, 2.25 * s, -0.75), (2.6, 1.85, 2.15)), 1.6)     # cheekbone, the widest place
        f.join(limb(h + (1.7, 2.45 * s, -1.0), h + (3.65, 1.35 * s, -1.45), 1.2, 0.95), 1.0)
        f.join(ball(h + (4.12, 0.92 * s, -1.60), (1.28, 1.12, 0.86)), 0.5)   # whisker pad
        f.join(limb(h + (3.1, 1.05 * s, 1.95), h + (1.9, 3.0 * s, 2.0), 0.62, 0.5), 0.9)  # above the eye
    f.join(limb(h + (0.2, 0, -1.9), h + (3.5, 0, -2.28), 2.1, 0.95, flat=1.15), 1.0)      # jaw and chin
    f.join(ball(h + (3.98, 0, -2.52), (0.98, 1.06, 0.64)), 0.5)
    _nose(f, h)
    for s in (1, -1):
        for a, b in zip(MOUTH, MOUTH[1:]):
            f.cut(limb(h + np.array(a) * (1, s, 1), h + np.array(b) * (1, s, 1), 0.07, 0.06), 0.16)
        # The eye: lids that follow the ball, and an opening shaped like an almond.
        eye, look = EYE * (1, s, 1), eye_direction(s)
        f.join(ball(eye - look * 0.05, EYE_RADIUS + 0.19), 0.45)
        f.cut(_opening(s), 0.05)
        f.cut(ball(eye, EYE_RADIUS + 0.02), 0.01)
        axes_ = eye_axes(s)
        corner = eye + axes_[0] * (EYE_RADIUS - 0.18) - axes_[1] * EYE_WIDE
        f.cut(limb(corner, corner + np.array((0.22, -0.16 * s, -0.42)), 0.09, 0.03), 0.1)  # where tears run
        _ear(f, h, s)


def _nose(f, h):
    """Leather shaped like a T: wide on top, narrow where it meets the lip, with a nostril curling into each side."""
    n = h + NOSE
    f.join(ball(n + (-0.10, 0, 0.12), (0.46, 0.64, 0.27)), 0.22)
    f.join(ball(n + (-0.02, 0, -0.14), (0.40, 0.33, 0.34)), 0.16)
    for s in (1, -1):
        f.cut(limb(n + (0.30, 0.31 * s, -0.10), n + (0.02, 0.60 * s, -0.02), 0.115, 0.05), 0.07)
        f.cut(limb(n + (0.28, 0.33 * s, -0.12), n + (0.20, 0.22 * s, -0.30), 0.06, 0.03), 0.06)
    f.cut(limb(n + (0.34, 0, 0.02), n + (0.30, 0, -0.42), 0.02, 0.04), 0.06)
    f.cut(limb(n + (0.24, 0, -0.42), h + np.array(MOUTH[0]), 0.06, 0.07), 0.14)  # the split under it


EAR_BASE, EAR_TIP, EAR_FRONT = np.array((-1.15, 2.66, 2.75)), np.array((-1.45, 4.00, 6.65)), np.array((0.90, 0.43, 0.08))


def ear_axes(s):
    """Up along the ear, across it towards the outside, and out of its opening."""
    flip = np.array((1, s, 1))
    up = (EAR_TIP - EAR_BASE) * flip
    up = up / np.linalg.norm(up)
    side = np.cross(up, EAR_FRONT * flip) * s
    side /= np.linalg.norm(side)
    return up, side, np.cross(side, up) * s


def _ear(f, h, s):
    """A broad cone, hollow in front, leaning out, with a small fold low on the outer edge."""
    up, side, front = ear_axes(s)
    base, tip = h + EAR_BASE * (1, s, 1), h + EAR_TIP * (1, s, 1)
    f.join(limb(base, tip, 2.72, 0.62, flat=0.42, side=front), 1.0)
    f.cut(limb(base + front * 1.15 + up * 1.0 + side * 0.02, tip + front * 0.50 - up * 0.45, 1.84, 0.36, flat=0.55, side=front), 0.22)
    f.cut(ball(base + front * 0.45 + up * 1.0 + side * 0.35, (0.95, 0.8, 1.0)), 0.5)
    f.join(limb(base + side * 1.75 + up * 0.55 + front * 0.1, base + side * 1.62 + up * 1.6, 0.2, 0.12), 0.25)


def sculpt(step=0.16, head_only=False):
    f = Field((9, -7.5, 18) if head_only else (-48, -7.5, -0.6), (28, 7.5, 38.5), step)
    _body(f)
    _head(f)
    f.value = np.maximum(f.value, (0.02 - (f.low[2] + f.step * np.arange(f.count[2], dtype=np.float32)))[None, None, :])  # flat soles
    return f
