"""The colors of people: skin, and cloth with its patterns, seams and wear. Everything is painted by place, not by hand."""
import numpy as np

import person_shape as shape
from liman_paint import clouds, color, mix, noise, step, unit
from person_shape import CHIN, bump, curve


def to_eye(p, s, look):
    """A place as seen from an eye: how far it is, sideways (outwards is positive) and up."""
    q = p - shape.eye_place(s, look)
    turn = shape.eye_turn(s, look)
    return np.linalg.norm(q, axis=1), q @ turn[1] * s, q @ turn[2], q @ turn[0]


def brows(p, look):
    """How thick the eyebrows grow at a place, 0 to 1."""
    a, z = np.abs(p[:, 1]), p[:, 2] - CHIN
    arch = 0.25 if look.made_up else 0.05
    line = curve(a, (0.9, 13.32), (2.4, 13.60 + arch * 0.6), (4.0, 13.75 + arch), (5.6, 12.95))
    thick = curve(a, (0.8, 0.30), (1.6, 0.46), (3.6, 0.40), (5.6, 0.10)) * (0.8 + 0.5 * look.brow)
    return bump((z - line) / np.maximum(thick * 1.25, 0.05)) * step(0.75, 1.15, a) * step(5.7, 5.2, a) * (p[:, 0] > 4)


def beard_zone(p):
    """Where a beard can grow: jaw, chin, upper lip and the front of the neck."""
    a, z, x = np.abs(p[:, 1]), p[:, 2] - CHIN, p[:, 0]
    top = curve(a, (0.0, 7.0), (1.6, 6.9), (3.0, 5.6), (4.4, 6.2), (5.6, 9.0), (6.6, 11.5))
    return step(0.2, -0.5, z - top) * step(-3.8, -1.6, z) * step(-1.4, 0.6, x)


def lip_zone(p, look):
    a, z = np.abs(p[:, 1]), p[:, 2] - CHIN
    line, top, low, half = shape.lips(a, look)
    return step(0.07, -0.05, z - top) * step(-0.07, 0.05, z - low) * step(half * 1.01, half * 0.93, a) * (p[:, 0] > 6), z - line


def face(p, n, look, open_, scalp):
    """Color, how rough it is, and small heights. `open_` is how much light reaches the place, `scalp` how much hair grows there."""
    x, a, z = p[:, 0], np.abs(p[:, 1]), p[:, 2] - CHIN
    base = color(look.skin)
    ahead = step(2.0, 5.0, x)
    c = base * (0.93 + 0.14 * clouds(p, 2.6, 4, 61))[:, None]
    c = mix(c, base * np.array((1.05, 1.02, 0.86)), 0.35 * bump(a / 5.5, (z - 16) / 3.2) * ahead)
    warm = (0.50 * bump((a - 3.9) / 2.7, (z - 7.9) / 2.5) + 0.60 * bump(a / 1.8, (z - 7.6) / 1.5) + 0.30 * bump(a / 2.2, (z - 1.4) / 1.6)) * ahead
    ear = step(6.9, 7.5, a) * step(13.5, 12.5, z) * step(5.0, 6.2, z)
    warm = warm + 0.55 * ear
    c = c * mix(np.ones(3), np.array((1.07, 0.80, 0.74)), np.clip(warm * (0.75 + 0.5 * clouds(p, 1.1, 3, 62)), 0, 1))
    rough = np.full(len(p), 0.52) - 0.09 * bump(a / 2.4, (z - 9.5) / 4) * ahead - 0.06 * bump(a / 5, (z - 16) / 3) * ahead

    if look.freckles:
        spots = step(0.70, 0.80, noise(p, 0.24, 63)) * bump(a / 6.0, (z - 9.2) / 3.4) * ahead
        c = c * mix(np.ones(3), np.array((0.80, 0.62, 0.48)), 0.75 * look.freckles * spots)
    if look.age > 0.6:
        spots = step(0.73, 0.80, clouds(p, 1.3, 3, 64)) * step(9, 13, z)
        c = c * mix(np.ones(3), np.array((0.82, 0.68, 0.56)), 0.55 * look.age * spots)
    pores = noise(p, 0.085, 65) * 0.6 + noise(p, 0.17, 66) * 0.4
    height = (pores - 0.5) * (0.35 + 0.25 * look.age) + (clouds(p, 0.7, 2, 67) - 0.5) * 0.25 * look.age

    if look.beard or look.moustache:
        lip = beard_zone(p) * step(5.5, 6.1, z) * step(2.9, 2.4, a)
        zone = np.maximum(beard_zone(p) * look.beard * step(-2.2, -0.8, z), lip * look.moustache)
        c = mix(c, color(look.grey) * (0.5 + 0.5 * noise(p * np.array((1, 1, 0.2)), 0.08, 60))[:, None], 0.72 * zone)
    if look.stubble:
        zone = beard_zone(p) * look.stubble
        dots = step(0.52, 0.72, noise(p, 0.09, 68))
        c = mix(c, c * np.array((0.66, 0.68, 0.74)), np.clip(zone * (0.55 + 0.45 * dots), 0, 1) * 0.8)

    for s in (1, -1):
        side = p[:, 1] * s > 0
        far, out, up, front = to_eye(p, s, look)
        near = side & (front > -0.6)
        c = np.where(near[:, None], c * mix(np.ones(3), np.array((0.80, 0.68, 0.68)), 0.55 * step(2.6, 1.35, far) + 0.25 * look.age * bump((up + 1.5) / 0.9, out / 1.8)), c)
        high, low = look.eye_open * 0.50, look.eye_open * 0.40
        edge = np.clip(1 - (out / 1.42) ** 2, 0, 1) ** 0.75
        lid = np.where(up > 0, up - high * edge * (1 - 0.10 * out), -up - low * edge * (1 + 0.12 * out))
        c = np.where((near & (far < 1.62))[:, None], mix(c, np.array((0.42, 0.15, 0.12)), 0.55 * step(1.34, 1.24, far)), c)
        lash = np.exp(-((lid - 0.02) / 0.075) ** 2) * np.where(up > 0, 0.55 + 0.45 * look.made_up, 0.22 + 0.2 * look.made_up) * (far < 1.8)
        c = np.where(near[:, None], mix(c, np.array((0.018, 0.012, 0.010)), np.clip(lash, 0, 1)), c)
        if look.made_up:
            c = np.where(near[:, None], c * mix(np.ones(3), np.array((0.70, 0.55, 0.52)), 0.35 * look.made_up * bump(out / 1.9, (up - 0.75) / 0.75)), c)
        rough = np.where(near & (far < 1.33), 0.22, rough)
        if look.age:  # crow's feet
            for angle in (-0.35, 0.0, 0.35):
                q = (up - 0.1) - np.tan(angle) * (out - 1.5)
                height = height - np.where(near, 0.9 * look.age * np.exp(-(q / 0.05) ** 2) * bump((out - 2.5) / 0.95), 0)

    lips, off = lip_zone(p, look)
    c = mix(c, color(look.red) * (0.86 + 0.28 * noise(p * np.array((1, 1, 0.25)), 0.10, 69))[:, None], 0.80 * lips)
    c = mix(c, np.array((0.055, 0.012, 0.010)), 0.85 * np.exp(-(off / 0.055) ** 2) * (a < shape.lips(a, look)[3] * 1.03) * (x > 6))
    rough = rough - 0.14 * lips
    height = height + lips * (noise(p * np.array((1, 1, 0.2)), 0.12, 70) - 0.5) * 0.9

    hair = color(look.hair)
    c = mix(c, mix(base, hair, 0.75) * 0.55, 0.88 * scalp)
    c = mix(c, (color(look.grey) if look.grey else hair) * 0.75, 0.55 * brows(p, look))
    rough = rough + 0.15 * scalp
    c = c * mix(np.array((0.50, 0.32, 0.28)), np.ones(3), np.clip(open_ * 1.25, 0, 1))
    return np.clip(c, 0, 1), np.clip(rough, 0.08, 1), height


def hand(q, look, open_):
    """`q` is in the hand's own directions, see person_shape.py."""
    base = color(look.skin)
    c = base * (0.92 + 0.14 * clouds(q, 1.8, 4, 71))[:, None]
    palm = step(0.2, -0.6, q[:, 2]) * step(-2, 1, q[:, 0])
    c = mix(c, base * np.array((1.12, 0.98, 0.92)), 0.6 * palm)
    warm, nails = 0.35 * palm * clouds(q, 1.5, 2, 72), np.zeros(len(q))
    height = (noise(q, 0.10, 73) * 0.6 + noise(q * np.array((0.35, 1, 1)), 0.14, 74) * 0.4 - 0.5) * (0.45 + 0.5 * look.age)
    joints = [(shape.finger_joints(name), shape.FINGERS[name][3] * look.hands, np.array((0, 0, 1.0))) for name in shape.FINGERS]
    joints.append((tuple(np.array(v, float) for v in shape.THUMB), 1.0 * look.hands, unit(np.array((-0.25, 0.55, 0.80)))))
    for (a_, b_, c_), r, up in joints:
        for at in (a_, b_, b_ + (c_ - b_) * 0.48):
            warm = np.maximum(warm, 0.75 * bump(*((q - at) / (1.1 * r)).T))
        along = unit(c_ - b_)
        middle = b_ + (c_ - b_) * 0.835 + up * 0.72 * r
        side = np.cross(up, along)
        d = q - middle
        nails = np.maximum(nails, step(1.0, 0.82, np.sqrt((d @ along / (0.72 * r)) ** 2 + (d @ side / (0.58 * r)) ** 2)) * step(-0.35, -0.1, d @ up))
        warm = np.maximum(warm, 0.6 * bump(*((q - c_) / (1.6 * r)).T))
    c = c * mix(np.ones(3), np.array((1.06, 0.80, 0.74)), np.clip(warm, 0, 1))
    if look.age > 0.3:
        c = c * mix(np.ones(3), np.array((0.84, 0.72, 0.62)), 0.5 * look.age * step(0.70, 0.78, clouds(q, 0.9, 3, 75)) * (1 - palm))
        height = height + look.age * 1.2 * np.exp(-((clouds(q * np.array((0.45, 1, 1)), 2.0, 2, 76) - 0.5) / 0.035) ** 2) * (1 - palm) * step(9, 7, q[:, 0])
    c = mix(c, mix(base, np.array((0.80, 0.52, 0.46)), 0.6), 0.75 * nails)
    c = c * mix(np.array((0.55, 0.36, 0.31)), np.ones(3), np.clip(open_ * 1.25, 0, 1))
    return np.clip(c, 0, 1), np.clip(0.55 - 0.27 * nails, 0.1, 1), height * (1 - nails)


# ---- Cloth

def _line(d, wide=0.10):
    return np.exp(-(d / wide) ** 2)


def scatter(points, normals, apart, seed):
    """Places on a surface, none closer to another than `apart`."""
    order = np.random.default_rng(seed).permutation(len(points))
    left, up, chosen, ways = points[order], normals[order], [], []
    while len(left):
        chosen.append(left[0])
        ways.append(up[0])
        far = ((left - left[0]) ** 2).sum(1) > apart * apart
        left, up = left[far], up[far]
    return np.array(chosen), np.array(ways)


def flowers(p, places, size, seed, petals=5):
    """Flowers strewn over cloth: how much petal, heart and leaf there is at each place."""
    dice = np.random.default_rng(seed)
    petal, heart, leaf = np.zeros(len(p)), np.zeros(len(p)), np.zeros(len(p))
    for at, n in zip(*places):
        near = np.flatnonzero((np.abs(p[:, 0] - at[0]) < size * 0.6) & (np.abs(p[:, 1] - at[1]) < size * 0.6) & (np.abs(p[:, 2] - at[2]) < size * 0.6))
        turn, big = dice.uniform(0, 6.3), size * dice.uniform(0.24, 0.38)
        side = np.cross(n, (0.13, 0.21, 0.97)); side /= np.linalg.norm(side)
        d = p[near] - at
        u, v = d @ side, d @ np.cross(n, side)
        r, t = np.hypot(u, v) / big, np.arctan2(v, u) + turn
        shape_ = 0.72 + 0.28 * np.cos(petals * t)
        petal[near] = np.maximum(petal[near], step(1.0, 0.88, r / shape_))
        heart[near] = np.maximum(heart[near], step(0.30, 0.22, r))
        for k in (0.6, 2.9):  # two leaves
            a = turn + k
            x, y = u * np.cos(a) + v * np.sin(a) - big * 1.12, -u * np.sin(a) + v * np.cos(a)
            leaf[near] = np.maximum(leaf[near], step(1.0, 0.8, np.hypot(x / (big * 0.42), y / (big * 0.19))))
    return petal, heart, leaf * (1 - petal)


COLORS = {
    "Ayse": {"socks": "#3d2f2b", "top": "#5b6638", "skirt": "#4a2433", "scarf": "#a8332a", "shoes": "#2a211d"},
    "Kemal": {"socks": "#4a4640", "top": "#22344c", "roll": "#22344c", "legs": "#5a4c38", "cap": "#3a4046", "shoes": "#3a2719"},
    "Elif": {"socks": "#e9e4da", "hair": "#24170f", "top": "#c98f2c", "legs": "#33507a", "shoes": "#e6e2d8"},
    "Osman": {"socks": "#3a3836", "top": "#ddd6c4", "collar": "#ddd6c4", "vest": "#4a4642", "legs": "#33302e", "buttons": "#2a2018", "shoes": "#241812"},
    "Zeynep": {"socks": "#e6bd9c", "hair": "#7a3517", "top": "#2f7a74", "collar": "#2f7a74", "legs": "#b9a888", "buttons": "#e8dfc8", "glasses": "#a8853c", "shoes": "#8a5a34"},
    "Ihsan": {"socks": "#2e2c2a", "top": "#e8e2d2", "collar": "#e8e2d2", "vest": "#5a4530", "legs": "#3c3a36", "buttons": "#1c150f", "cap": "#4a4238", "shoes": "#2a1c12"},
    "Yusuf": {"socks": "#2a2626", "top": "#f1ece0", "collar": "#f1ece0", "vest": "#a3232a", "legs": "#1f1d24", "buttons": "#c99a3c", "fez": "#8e1a20", "shoes": "#1c1411"},
    "Deniz": {"socks": "#8a8f94", "top": "#e4ddcb", "legs": "#4f7496", "apron": "#2c5f86", "strap": "#244f70", "hat": "#d6b36a", "shoes": "#3f6b86"},
}


def cloth(name, kind, before, at, fold, on_arm, down_arm, strew):
    """Color, roughness and small heights of cloth. `before` is where the place was before the cloth fell, `at` its place on the
    fabric in cm, `fold` how deep in a fold it lies, `down_arm` how far down a sleeve, `strew(size, seed, petals)` lays flowers."""
    x, y, z = before.T
    a = np.abs(y)
    c = np.broadcast_to(color(COLORS[name][kind]), (len(x), 3)).copy()
    rough, height = np.full(len(x), 0.85), np.zeros(len(x))
    c = c * (0.93 + 0.14 * clouds(before, 7.0, 4, 81))[:, None] * (0.97 + 0.06 * noise(before, 0.35, 82))[:, None]

    if kind in ("top", "roll") and name in ("Kemal", "Elif"):                      # knitted, with ribs at the ends
        rib = np.zeros(len(x))
        if kind == "top":
            rib = np.where(on_arm, step(1.76, 1.80, down_arm), step(97.5, 96.5, z))
            rib = np.maximum(rib, step(10.4, 9.8, np.hypot(x + 2.2, y)) * (z > 138))
        else:
            rib[:] = 1
        waves = np.sin(at[:, 0] * 2 * np.pi / 0.95) if kind == "top" else np.sin(np.arctan2(y, x + 2.2) * 44)
        height += rib * waves * 2.2
        c *= (1 + 0.16 * rib * waves)[:, None]
        if name == "Elif" and kind == "top":
            for low, high in ((123.0, 126.5), (129.0, 130.6)):
                c = np.where((~on_arm & (z > low) & (z < high))[:, None], color("#efe3c8") * (0.94 + 0.12 * noise(before, 0.5, 83))[:, None], c)
            for low, high in ((0.62, 0.74), (0.82, 0.87)):
                c = np.where((on_arm & (down_arm > low) & (down_arm < high))[:, None], color("#efe3c8"), c)
    if name == "Deniz" and kind == "top":
        stripes = step(0.08, 0.02, np.abs(((np.where(on_arm, down_arm * 28.0, z) / 3.4) % 1) - 0.5) - 0.17)
        c = mix(c, color("#233a5c") * (0.9 + 0.2 * noise(before, 0.4, 84))[:, None], stripes * np.where(on_arm, 1.0, step(139, 137, z)))
    if name == "Osman" and kind in ("top", "collar"):
        c = mix(c, color("#8a9bb0"), 0.55 * step(0.12, 0.07, np.abs((at[:, 0] / 1.3) % 1 - 0.5)))
        rough -= 0.1
    if name == "Zeynep" and kind == "top":
        petal, heart, _ = strew(2.6, 91, 4)
        c = mix(c, color("#cfe0d2"), 0.75 * petal)
        c = mix(c, color("#e8b64c"), heart)
        rough -= 0.1
    if name == "Ayse":
        if kind == "scarf":
            petal, heart, leaf = strew(5.4, 93, 5)
            c = mix(mix(mix(c, color("#5b6b35"), leaf), color("#f0d9b0"), petal), color("#d99a2b"), heart)
            rough -= 0.12
        if kind == "skirt":
            petal, heart, leaf = strew(4.4, 94, 6)
            c = mix(mix(mix(c, color("#6b7a4a"), 0.8 * leaf), color("#c98a8f"), 0.85 * petal), color("#e6cf9a"), heart)
            band = step(2.2, 1.9, np.abs(z - 31.0))
            c = mix(c, color("#2c141f"), 0.8 * band)
        if kind == "top":
            c = mix(c, color("#4a5530"), 0.5 * step(0.2, 0.1, np.abs((at[:, 0] / 2.4) % 1 - 0.5)))

    if kind == "legs":
        center = np.where(y > 0, 1, -1) * 9.6
        front = step(-1, 5, x)
        worn = front * (0.45 * bump((z - 51) / 16, (y - center) / 7) + 0.75 * bump((z - 70) / 34, (y - center) / 8)) + 0.3 * step(18, 8, z)
        if name == "Elif":
            c = mix(c, color("#86a3c4"), np.clip(worn * (0.35 + 0.6 * clouds(before, (0.6, 1.2, 3.5), 3, 85)), 0, 0.7))
        else:
            c = c * (1 + 0.22 * worn)[:, None]
        seam = np.maximum(_line(x + 0.6, 0.16) * (np.abs(y - center) > 4.5) * (z < 99), _line(y, 0.16) * (z > 80) * (z < 99))
        pocket = _line((x - 4.5) + (z - 97) * 0.55 - 2, 0.14) * (z > 86) * (z < 97) * (x > 0) * (a > 7)
        back = _line(np.maximum(np.abs(a - 8.2) - 5.0, np.abs(z - 88) - 6.0), 0.14) * (x < -3)
        band = _line(z - 98.6, 0.14)
        hem_ = _line(z - (z.min() + 2.4), 0.13)
        lines = np.clip(seam + pocket + back + band + hem_, 0, 1)
        height -= 2.4 * lines
        thread = step(0.5, 0.62, (at.sum(1) / 0.32) % 1)
        for d, wide in ((0.42, 0.10), ):
            stitch = _line(np.maximum(np.abs(a - 8.2) - 5.0, np.abs(z - 88) - 6.0) + d, wide) * (x < -3) + _line(z - (z.min() + 2.4) - d, wide) + _line((x - 4.5) + (z - 97) * 0.55 - 2 - d, wide) * (z > 86) * (z < 97) * (x > 0) * (a > 7)
            c = mix(c, color("#c48a3c") if name == "Elif" else c * 0.6, 0.8 * np.clip(stitch, 0, 1) * thread)
        c = c * (1 - 0.35 * lines)[:, None]
        c = mix(c, color("#9a8a70"), 0.32 * step(16, 6, z) * clouds(before, 3, 3, 86))                      # dust from the street
    if kind in ("top", "vest") and name in ("Osman", "Zeynep"):
        placket = _line(np.abs(y) - 1.35, 0.13) * (x > 2) * ~on_arm if kind == "top" else _line(y + 0.9, 0.16) * (x > 2)
        height -= 2.2 * placket
        c = c * (1 - 0.30 * placket)[:, None]
    if kind == "vest":
        pocket = _line(np.maximum(np.abs(a - 8.0) - 4.6, np.abs(z - 100 - 0.10 * (a - 8)) - 0.7), 0.13) * (x > 2)
        herring = np.abs(((at[:, 0] / 1.1) % 1) - 0.5) * 2
        c = c * (0.90 + 0.20 * step(0.4, 0.6, (at[:, 1] / 0.45 + herring) % 1))[:, None] * (1 - 0.4 * pocket)[:, None]
        height -= 2.0 * pocket
    if kind == "apron":
        pocket = _line(np.maximum(a - 9.0, np.abs(z - 84) - 7.0), 0.15)
        border = _line(a - curve(z, (99, 16.6), (108, 9.8), (128, 7.4)), 0.14)
        height -= 2.2 * np.clip(pocket + border, 0, 1)
        c = c * (1 - 0.35 * np.clip(pocket + border, 0, 1))[:, None]
        spots = step(0.72, 0.78, clouds(before, 3.0, 2, 87)) * step(110, 90, z)
        c = mix(c, color("#e8cdb4"), 0.35 * spots)
    if kind in ("top", "vest", "skirt"):
        arm_seam = _line((down_arm - 0.13) * 28, 0.16) * on_arm
        height -= 1.8 * arm_seam
        c = c * (1 - 0.25 * arm_seam)[:, None]

    if kind == "socks":
        ribs = np.sin(at[:, 0] * 2 * np.pi / 0.5)
        c, height = c * (1 + 0.08 * ribs)[:, None], height + ribs * 0.8
    if kind == "hair":
        strands = noise(np.stack((at[:, 0], at[:, 1] * 0.05, 0 * x), 1), 0.10, 89)
        c = c * (0.35 + 0.75 * strands)[:, None]
        height, rough = (strands - 0.5) * 2.5, rough - 0.35
        if name == "Elif":  # a ribbon where the tail begins
            tie = step(1.5, 1.35, np.abs((x + 12.6) * 0.95 - (z - CHIN - 15.2) * 0.3)) * (x < -11.2) * (z > CHIN + 11)
            c, rough = mix(c, color("#a8332a"), tie), rough + 0.3 * tie
    if kind == "fez":
        tassel = step(8.4, 8.9, np.abs(y)) + step(27.9, 28.1, z - CHIN)
        c = mix(c, color("#14100e"), np.clip(tassel, 0, 1))
        height += (noise(before, 0.12, 88) - 0.5) * 0.8
    if kind == "cap":
        petals = _line(np.sin(np.arctan2(y, x + 0.6) * 4) * np.hypot(x + 0.6, y) / 4, 0.09) * (z > CHIN + 19)
        tweed = noise(before, 0.16, 88)
        c = c * (0.75 + 0.5 * tweed)[:, None] * (1 - 0.35 * petals)[:, None]
        height += (tweed - 0.5) * 1.5 - 2 * petals
    if kind == "hat":
        r, around = np.hypot(x + 0.6, y), np.arctan2(y, x + 0.6)
        along = np.where(z > CHIN + 18.5, z, r)
        rows = (along / 0.55) % 1
        plait = np.sin(around * np.maximum(r, 8) * 4.2 + np.floor(along / 0.55) * np.pi)
        c = c * (0.72 + 0.34 * np.sin(rows * np.pi) + 0.10 * plait)[:, None]
        height += np.sin(rows * np.pi) * 2.4 + plait * 0.9
        ribbon = (z > CHIN + 17.6) & (z < CHIN + 20.2) & (r > 9.0) & (r < 11.6)
        c = np.where(ribbon[:, None], color("#23415e"), c)
        height = np.where(ribbon, 0, height)
        rough -= 0.15
    if kind == "shoes":
        c, rough, height = _shoe(name, before, c)
    if kind == "glasses":
        rough[:] = 0.3
    if kind == "buttons":
        rough[:] = 0.35
        return np.clip(c, 0, 1), rough, height
    c = c * (1 - 0.34 * np.clip(fold, 0, 1) + 0.07 * np.clip(-fold, 0, 1))[:, None]
    return np.clip(c, 0, 1), np.clip(rough, 0.05, 1), height


def _shoe(name, before, c):
    x, y, z = before.T
    y = np.abs(y) - 9.8 - 0.08 * x
    rough, height = np.full(len(x), 0.45), (noise(before, 0.18, 95) - 0.5) * 0.7
    creases = np.exp(-(((x - 9.0 + 0.6 * np.sin(y * 0.9)) % 1.1 - 0.55) / 0.12) ** 2) * bump((x - 9.2) / 2.6) * (z > 2.2)
    height -= 1.6 * creases
    if name in ("Elif", "Deniz"):
        rough[:] = 0.75
        sole = step(1.55, 1.40, z)
        c = mix(c, color("#efece2"), sole)
        c = mix(c, color("#b8452f") if name == "Elif" else color("#efece2"), step(0.10, 0.05, np.abs(z - 1.15)))
        c = mix(c, color("#f4f1e8"), step(12.8, 13.3, x) * (z < 4.6))                                        # the toe
        laces = (z > 5.5) & (x > 0.8) & (x < 9.5) & (np.abs(y) < 2.1) & (noise(before, 0.5, 97) > -1)
        c = np.where(laces[:, None], mix(c, color("#f6f3ea"), 0.5), c)
        if name == "Elif":
            c = mix(c, color("#2f5a86"), step(0.5, 0.35, np.abs(z - 3.6 - 0.25 * (x + 2))) * (np.abs(y) > 2.6) * (x > -5) * (x < 6))
        height *= 0.5
    else:
        c = mix(c, color("#17110d"), step(1.1 if name != "Kemal" else 1.55, 0.95 if name != "Kemal" else 1.4, z))
        c = c * (0.8 + 0.4 * clouds(before, 2.5, 3, 96))[:, None]
        welt = np.exp(-((z - (1.7 if name == "Kemal" else 0.9)) / 0.12) ** 2)
        c = mix(c, color("#8a6a3f"), 0.5 * welt * (name == "Kemal"))
        height -= 1.5 * welt
        rough += 0.12 * (name == "Kemal")
    dust = step(4.5, 0.0, z) * (0.35 + 0.65 * clouds(before, 1.6, 3, 98))
    return mix(c, color("#a39274"), 0.42 * dust), rough + 0.2 * dust, height
