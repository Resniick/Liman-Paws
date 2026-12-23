"""The anatomy of people: where their bones are, and the flesh around them. Sizes in cm.

X is forward, Y is the person's left, Z is up, and the soles stand on zero. Modelled standing, arms held out and down.
Everyone has the same bones; `Look` in person_looks.py says how one face and body differs from another.
"""
import numpy as np

from liman_shape import Field, ball, limb, smooth_curve

CHIN = 151.5  # Height of the chin. Faces are described from here.
EYE = np.array((6.3, 3.15, CHIN + 11.3))
EYE_RADIUS = 1.2

SHOULDER, ELBOW, WRIST = np.array((-1.5, 17.5, 140.0)), np.array((-2.2, 37.4, 120.2)), np.array((1.2, 55.2, 102.2))
ARM = (WRIST - ELBOW) / np.linalg.norm(WRIST - ELBOW)
HIP, KNEE, ANKLE = np.array((0.0, 9.2, 91.0)), np.array((0.8, 9.6, 49.6)), np.array((-1.6, 9.8, 8.6))

MIDDLE = [
    ("pelvis", "root", (0, 0, 95.0), (0, 0, 88.0)),
    ("spine1", "root", (0, 0, 95.0), (0.4, 0, 107.0)),
    ("spine2", "spine1", (0.4, 0, 107.0), (0, 0, 120.0)),
    ("chest", "spine2", (0, 0, 120.0), (-1.4, 0, 144.0)),
    ("neck", "chest", (-1.4, 0, 144.0), (-0.4, 0, 154.0)),
    ("head", "neck", (-0.4, 0, 154.0), (-0.4, 0, 174.0)),
]
SIDES = [
    ("eye", "head", EYE, EYE + (2, 0, 0)),
    ("lid", "head", EYE, EYE + (1.6, 0, 0.8)),
    ("brow", "head", (7.6, 3.4, CHIN + 13.6), (8.6, 3.4, CHIN + 13.6)),
    ("mouth", "head", (7.4, 2.6, CHIN + 5.0), (8.4, 2.6, CHIN + 5.0)),
    ("clavicle", "chest", (1.0, 2.2, 141.0), (-1.5, 17.0, 141.6)),
    ("upperarm", "clavicle", SHOULDER, ELBOW),
    ("forearm", "upperarm", ELBOW, WRIST),
    ("hand", "forearm", WRIST, WRIST + ARM * 9.0),
    ("thigh", "pelvis", HIP, KNEE),
    ("shin", "thigh", KNEE, ANKLE),
    ("foot", "shin", ANKLE, (11.0, 10.4, 1.8)),
    ("toes", "foot", (11.0, 10.4, 1.8), (17.5, 10.8, 1.6)),
]

# The left hand by itself: X from the wrist to the fingertips, Y towards the thumb, Z out of the back of the hand.
# Each finger: root, half length to the middle joint, length after it, thickness, how far it is spread.
FINGERS = {
    "index": ((9.0, 2.7, 0.1), 4.4, 3.9, 0.80, 5),
    "middle": ((9.4, 0.8, 0.3), 4.9, 4.3, 0.83, 1),
    "ring": ((9.0, -1.1, 0.15), 4.5, 4.0, 0.78, -4),
    "little": ((8.2, -2.8, -0.2), 3.5, 3.2, 0.68, -11),
}
THUMB = ((2.4, 2.4, -0.7), (6.0, 4.9, -1.5), (9.6, 6.0, -1.9))


def hand_frame():
    """Turns the hand's own directions into the body's: rows are along the fingers, towards the thumb, out of the back."""
    along = ARM
    back = np.array((0.25, 0.68, 0.68)); back -= along * (back @ along); back /= np.linalg.norm(back)
    thumb = np.cross(back, along)
    if thumb[0] < 0:
        thumb = -thumb  # Thumbs point forward.
    return np.array([along, thumb, back])


def from_hand(p):
    return WRIST + np.asarray(p, float) @ hand_frame()


def finger_joints(name):
    root, first, second, _, spread = FINGERS[name]
    a = np.radians(spread)
    d = np.array((np.cos(a), np.sin(a), 0))
    middle = np.array(root) + d * first + (0, 0, -0.1)
    return np.array(root), middle, middle + d * second + (0, 0, -0.35)


def bones():
    """Every bone as name, parent, start, end."""
    made = [("root", None, np.zeros(3), np.array((0, 0, 8.0)))]
    made += [(n, p, np.array(a, float), np.array(b, float)) for n, p, a, b in MIDDLE]
    fingers = []
    for name in FINGERS:
        a, b, c = (from_hand(p) for p in finger_joints(name))
        fingers += [(f"{name}1", "hand", a, b), (f"{name}2", f"{name}1", b, c)]
    a, b, c = (from_hand(p) for p in THUMB)
    fingers += [("thumb1", "hand", a, b), ("thumb2", "thumb1", b, c)]
    own = {n for n, *_ in SIDES + fingers}
    for side, sign in (("_l", 1), ("_r", -1)):
        flip = np.array((1, sign, 1))
        made += [(n + side, p + side if p in own else p, np.array(a) * flip, np.array(b) * flip) for n, p, a, b in SIDES + fingers]
    return made


def column(stations, power=2.0):
    """A body along z. Each station: z, front, back, half width, and x of the widest place."""
    s = np.array(stations, float)
    s = s[np.argsort(s[:, 0])]

    def distance(x, y, z):
        h = np.clip(z, s[0, 0], s[-1, 0])
        front, back, wide, middle = (smooth_curve(h, s[:, 0], s[:, i]) for i in (1, 2, 3, 4))
        dx = x - middle
        reach = np.where(dx > 0, front - middle, middle - back)
        k = ((np.abs(dx) / reach) ** power + (np.abs(y) / wide) ** power) ** (1 / power)
        flat = np.sqrt(dx * dx + y * y)
        d = np.where(k > 1e-3, (k - 1) * flat / np.maximum(k, 1e-3), -np.minimum(reach, wide))
        past = np.maximum(np.maximum(s[0, 0] - z, z - s[-1, 0]), 0)
        return np.where(past > 0, np.sqrt(past ** 2 + np.maximum(d, 0) ** 2), d)
    return distance, (s[:, 2].min(), -s[:, 3].max(), s[0, 0]), (s[:, 1].max(), s[:, 3].max(), s[-1, 0])


def bump(*t):
    """1 in the middle, 0 one radius away, smooth. Give the distance along each direction, in radii."""
    return np.clip(1 - sum(v * v for v in t), 0, 1) ** 2


def curve(at, *points):
    """Values along a line through (place, value) points, from low to high, held at the ends."""
    places, values = zip(*points)
    return smooth_curve(np.clip(at, places[0], places[-1]), places, values)


def lips(a, look):
    """Heights above the chin, at a distance from the middle: the line of the mouth, and the upper and lower edge of the red."""
    half = 2.62 * look.mouth_width
    t = np.clip(a / half, 0, 1)
    line = 5.0 + 0.07 * np.cos(np.clip(a / 1.1, 0, 1) * np.pi) - 0.06 + look.mouth_up * t ** 3 * 3
    top = line + (0.52 + 0.50 * look.lips) * (1 - t ** 1.9) - 0.13 * np.exp(-(a / 0.30) ** 2)
    low = line - (0.60 + 0.62 * look.lips) * (1 - t ** 2.3)
    return line, top, low, half


def relief(a, z, look):
    """How far the face stands out from a smooth head, seen from the front. `a` is the distance from the middle."""
    old, brow = look.age, look.brow
    h = -0.95 * bump((a - 3.1 * look.eyes_apart) / 2.3, (z - 11.3) / 1.7)                         # the hollows of the eyes
    h = h - 0.55 * bump((a - 1.75) / 1.0, (z - 11.5) / 1.5)
    ridge = curve(a, (0, 12.9), (1.5, 13.2), (3.4, 13.65), (5.0, 13.2), (6.5, 12.0))
    h = h + (0.16 + 0.34 * brow) * np.exp(-((z - ridge) / 0.85) ** 2) * curve(a, (0, 0.7), (1.2, 1.0), (3.6, 1.0), (5.6, 0.0))
    h = h + 0.30 * bump((a - 4.5) / 2.3, (z - 9.3) / 1.7)                                          # cheekbones
    h = h + (0.18 + 0.34 * look.cheeks) * bump((a - 3.5) / 2.2, (z - 7.7) / 2.3)
    h = h - 0.30 * max(look.jaw - look.cheeks * 0.6, 0) * bump((a - 4.4) / 1.8, (z - 5.6) / 2.4)  # hollow cheeks
    h = h + 0.42 * bump(a / 3.4, (z - 5.3) / 2.9)                                                  # the teeth behind the lips
    h = h + (0.35 + 0.15 * look.jaw) * bump(a / (1.7 + 0.5 * look.jaw), (z - 1.35) / 1.6) - 0.26 * bump(a / 2.3, (z - 3.25) / 0.85)

    # Nose: how high the ridge stands, how wide it is, and its wings.
    long, wide = look.nose_length, look.nose_width
    tip = 7.55 - 0.30 * long + look.nose_up
    high = curve(z, (tip - 1.5, 0.0), (tip - 1.1, 0.42), (tip - 0.62, 1.42 + 0.3 * long), (tip - 0.2, 2.2 + 0.5 * long), (tip + 0.15, 2.36 + 0.55 * long),
                 (tip + 0.7, 2.12 + 0.48 * long + 0.2 * look.nose_hump), (9.8, 1.45 + 0.30 * long + look.nose_hump),
                 (11.2, 0.88 + 0.12 * long + 0.45 * look.nose_hump), (12.3, 0.45), (13.4, 0.0))
    side = curve(z, (tip - 1.3, 0.55), (tip - 0.6, 0.80 * wide), (tip, 1.0 * wide), (tip + 1.0, 0.94 * wide), (10.0, 0.84), (11.5, 0.80), (13.0, 1.1))
    h = h + high * np.exp(-(a / side / 1.02) ** 2.5)
    h = h + 0.88 * bump((a - 1.22 * wide) / 0.82, (z - tip - 0.12) / 0.98) - 0.16 * bump((a - 2.1 * wide) / 0.5, (z - tip - 0.1) / 1.0)

    # Lips.
    line, top, low, half = lips(a, look)
    t = np.clip(1 - (a / half) ** 2, 0, 1)
    up = np.clip((z - line) / np.maximum(top - line, 0.05), 0, 1.6)
    down = np.clip((line - z) / np.maximum(line - low, 0.05), 0, 1.6)
    h = h + (0.32 + 0.20 * look.lips) * t ** 0.7 * np.where(z > line, bump(np.clip(up - 0.28, 0, 9) / 1.12), 0)
    h = h + (0.36 + 0.26 * look.lips) * t ** 0.7 * np.where(z <= line, bump(np.clip(down - 0.42, 0, 9) / 1.0), 0)
    h = h - 0.34 * np.exp(-((z - line) / 0.10) ** 2) * np.clip(1.12 - (a / half) ** 6, 0, 1)
    h = h - 0.16 * bump((a - half * 1.04) / 0.55, (z - line) / 0.55)                              # the corners
    h = h - 0.13 * np.exp(-(a / 0.30) ** 2) * bump((z - 6.35) / 0.65) + 0.06 * np.exp(-((a - 0.58) / 0.22) ** 2) * bump((z - 6.3) / 0.75)

    # What the years do: folds from nose to mouth and beside the chin, heavier lids, lines on the forehead.
    fold = a - curve(z, (3.6, 3.35), (4.8, 3.2), (6.3, 2.62), (7.7, 1.95))
    h = h + (0.05 + 0.30 * old) * (0.8 * np.exp(-((fold - 0.42) / 0.45) ** 2) - np.exp(-(fold / 0.2) ** 2)) * bump((z - 5.9) / 2.3)
    if old > 0:
        h = h - 0.16 * old * np.exp(-((a - 2.75 - 0.1 * (4 - z)) / 0.22) ** 2) * bump((z - 3.2) / 1.7)
        h = h + 0.16 * old * bump((a - 3.1) / 1.6, (z - 9.75) / 0.55) - 0.14 * old * bump((a - 3.1) / 1.7, (z - 9.1) / 0.4)
        for z0 in (15.2, 16.1, 17.0):
            h = h - 0.055 * old * np.exp(-((z - z0 - 0.12 * np.sin(a * 1.1)) / 0.10) ** 2) * bump(a / 4.6)
        h = h - 0.12 * old * np.exp(-((a - 0.55) / 0.13) ** 2) * bump((z - 13.4) / 0.9)
    return h


def sideways(x, z, look):
    """How far the sides of the head stand out, seen from the side."""
    g = 0.24 * bump((x - 4.0) / 4.2, (z - 9.4) / 2.6) - 0.30 * bump((x - 5.8) / 2.6, (z - 14.6) / 2.4)
    return g + (0.55 * look.jaw) * bump((x - 0.2) / 2.8, (z - 3.6) / 2.2) + 0.2 * look.cheeks * bump((x - 3.5) / 3.5, (z - 5.5) / 3.0)


def head(f, look):
    """The skull, the face and the neck. Heights are above the chin."""
    jaw, chin, w = look.jaw, look.chin, look.face_width
    rows = [(-1.6, 1.4, 0.4, 0.4, 1.0), (-0.6, 5.7 + chin, 0.2, 1.9 + 0.6 * jaw, 2.6), (0.2, 7.2 + chin, -0.6, 2.9 + 0.7 * jaw, 2.4), (1.3, 7.75 + chin, -1.6, 3.8 + 0.7 * jaw, 2.0),
            (2.8, 7.75 + 0.6 * chin, -2.8, 4.75 + 0.5 * jaw, 1.4), (4.6, 7.95, -4.4, 5.45 + 0.35 * jaw, 0.9), (6.6, 8.1, -6.2, 6.0 + 0.2 * jaw, 0.6), (8.8, 8.2, -8.0, 6.5, 0.2),
            (11.0, 8.35, -9.3, 6.95, -0.3), (12.8, 8.75, -10.0, 7.2, -0.8), (14.4, 9.0, -10.25, 7.35, -1.0)]
    for z in np.linspace(15.2, 22.44, 14):  # The top of the skull closes like an egg.
        t = np.sqrt(1 - ((z - 14.4) / 8.1) ** 2)
        rows.append((z, -1.0 + 10.0 * t ** 0.94, -1.0 - 9.25 * t, 7.35 * t ** 0.94, -1.0))
    base, low, high = column([(z, a, b, c * w, d) for z, a, b, c, d in rows], 2.12)

    def distance(x, y, z):
        z = z - CHIN
        a = np.abs(y)
        front = curve(x, (1.5, 0.0), (5.0, 1.0))
        return base(x - relief(a, z, look) * front, np.maximum(a - sideways(x, z, look) * curve(a, (1.0, 0.0), (4.0, 1.0)), 0), z)
    f.join((distance, np.array(low) + (0, -1, CHIN), np.array(high) + (4, 1, CHIN + 0.3)), 0)

    n = look.neck
    f.join(limb((-3.4, 0, 141.5), (-2.5, 0, CHIN + 5.0), 5.6 * n, 5.2 * n), 2.4)
    f.join(limb((-0.2, 0, 142.5), (1.6, 0, CHIN + 0.6), 3.9 * n, 3.0 * n), 2.6)  # throat
    if look.adam:
        f.join(ball((4.0 * n - 0.1, 0, CHIN - 4.0), (0.8, 0.75, 1.2)), 2.2)
    for s in (1, -1):
        f.join(limb((-3.4, 5.0 * s * n, CHIN + 4.6), (2.6, 1.3 * s, 143.0), 1.2 * n, 0.9 * n), 2.6)  # the muscle from ear to breastbone
        _eye(f, s, look)
        _ear(f, s, w)
        tip = 7.55 - 0.30 * look.nose_length + look.nose_up
        f.cut(ball((9.75 + 0.45 * look.nose_length, 0.68 * s * look.nose_width, CHIN + tip - 0.88), (0.74, 0.34, 0.48)), 0.2)  # nostril
    return f


def eye_place(s, look):
    return EYE * (1, s * look.eyes_apart, 1)


def eye_turn(s, look):
    """Rows: out of the eye, sideways and up, with the outer corner a little higher."""
    out = np.array((1.0, 0.16 * s, -0.02)); out /= np.linalg.norm(out)
    side = np.cross((0, 0, 1), out); side /= np.linalg.norm(side)
    up = np.cross(out, side)
    t = np.radians(look.eye_tilt) * s
    return np.array([out, np.cos(t) * side + np.sin(t) * up, -np.sin(t) * side + np.cos(t) * up])


def _eye(f, s, look):
    e, (out, side, up) = eye_place(s, look), eye_turn(s, look)
    f.join(ball(e, EYE_RADIUS + 0.16), 0.75)
    # The lids are soft: a roll above that hangs a little lower with the years, and a thinner one below.
    f.join(limb(e + out * 0.62 - side * 1.0 * s + up * 0.80, e + out * 0.45 + side * 1.15 * s + up * (0.72 - 0.14 * look.age), 0.52, 0.50), 0.6)
    f.join(limb(e + out * 0.72 - side * 0.9 * s - up * 0.78, e + out * 0.55 + side * 1.0 * s - up * 0.70, 0.40, 0.38), 0.6)
    # The opening: rounder above than below, and pointed at both corners.
    high, low, long = look.eye_open * 0.50, look.eye_open * 0.40, 1.42

    def opening(x, y, z):
        a, b, c = (sum(t[i] * v for i, v in enumerate((x - e[0], y - e[1], z - e[2]))) for t in (out, side, up))
        inner = b * s  # negative towards the nose
        edge = np.clip(1 - (b / long) ** 2, 0, 1) ** 0.75
        d = np.where(c > 0, c - high * edge * (1 - 0.10 * inner), -c - low * edge * (1 + 0.12 * inner))
        d = np.maximum(d, np.abs(b) - long) * 0.8
        return np.maximum(d, 0.3 - a)
    f.cut((opening, e - 2, e + 2.6), 0.09)
    f.cut(ball(e, EYE_RADIUS + 0.015), 0.01)
    # The crease above the lid.
    points = [e + out * (1.28 - 0.42 * t * t) + side * 1.45 * t + up * (0.86 + 0.2 * (look.eye_open - 1) - 0.40 * t * t) for t in np.linspace(-1, 1, 9)]
    for a, b in zip(points, points[1:]):
        f.cut(limb(a, b, 0.05, 0.05), 0.24)


def ear_frame(s, w):
    middle = np.array((-1.35, 7.05 * s * w, CHIN + 9.3))
    out = np.array((-0.42, 0.90 * s, 0.05)); out /= np.linalg.norm(out)
    up = np.array((-0.24, -0.05 * s, 0.97)); up -= out * (up @ out); up /= np.linalg.norm(up)
    front = np.cross(up, out) * s
    return middle, np.array([front * np.sign(front[0]), up, out])


def _ear(f, s, w):
    """A bowl with a rolled rim and a lobe, leaning back."""
    c, turn = ear_frame(s, w)
    place = lambda p: c + np.asarray(p, float) @ turn

    def along(points, radius, melt, count=26):
        points = np.array(points, float)
        steps = np.linspace(0, len(points) - 1, count)
        line = np.stack([smooth_curve(steps, np.arange(len(points)), points[:, i]) for i in range(3)], 1)
        for a, b in zip(line, line[1:]):
            f.join(limb(place(a), place(b), radius, radius), melt)
    f.join(ball(place((0.0, -0.1, -0.1)), (1.15, 1.7, 0.9), turn), 0.7)
    f.join(ball(place((-0.55, 0.55, 0.52)), (1.62, 2.55, 0.34), turn), 0.45)
    f.join(ball(place((-0.30, -1.75, 0.38)), (0.80, 0.95, 0.33), turn), 0.6)
    f.cut(ball(place((-0.15, 0.1, 1.18)), (0.98, 1.30, 0.85), turn), 0.35)
    f.cut(ball(place((-0.55, 1.75, 1.02)), (0.85, 0.75, 0.42), turn), 0.35)
    along([(0.75, 0.35, 0.45), (1.0, 1.5, 0.62), (0.55, 2.6, 0.78), (-0.6, 3.05, 0.92), (-1.75, 2.45, 1.02), (-2.15, 1.05, 1.02), (-1.85, -0.45, 0.88), (-1.1, -1.7, 0.66)], 0.23, 0.16)
    along([(-1.0, -1.05, 0.72), (-1.35, 0.1, 0.92), (-1.15, 1.1, 0.95), (-0.35, 1.75, 0.8)], 0.2, 0.25, 14)
    f.join(ball(place((0.92, -0.45, 0.55)), (0.40, 0.55, 0.36), turn), 0.3)


def sculpt_head(look, step=0.12, low=CHIN - 11):
    """From `low` upwards. Further down than the throat, it goes over into the shoulders."""
    f = Field((-13, -10.5, low), (13.5, 10.5, CHIN + 24), step)
    if low < CHIN - 12:
        body(f, look)
    return head(f, look)


def body(f, look):
    """Everything below the neck, without clothes: what they hang on, and what bends them."""
    big, belly, bust, hips = look.build, look.belly, look.bust, look.hips
    rows = [  # z, front, back, half width, x of the widest place
        (80.0, 6.5, -9.0, 15.0 + 1.2 * hips, -1.2), (86.0, 8.6, -11.4, 16.6 + 1.6 * hips, -1.2), (92.0, 9.4 + 1.5 * belly, -11.2, 16.4 + 1.3 * hips, -1.0),
        (98.0, 9.8 + 3.4 * belly, -9.6, 15.2 + 1.0 * belly, -0.4), (105.0, 9.4 + 4.6 * belly, -8.4, 13.9 - 0.9 * hips + 1.6 * belly, 0.2), (112.0, 9.4 + 3.6 * belly, -8.8, 14.0 - 0.7 * hips + 1.2 * belly, 0.0),
        (120.0, 10.2 + 1.2 * belly + 1.6 * bust, -10.0, 15.0, -0.4), (127.0, 10.8 + 2.2 * bust, -10.9, 15.9, -0.8), (134.0, 9.8 + 0.5 * bust, -11.0, 15.6, -1.4),
        (140.0, 6.8, -9.8, 13.0, -2.0), (144.5, 3.6, -8.0, 8.0, -2.6), (147.0, 2.0, -7.0, 5.0, -2.6)]
    f.join(column([(z, a * big, b * big, c * big, d) for z, a, b, c, d in rows], 2.35), 0)
    for s in (1, -1):
        out = np.array((1, s, 1))
        sh, el, wr, hi, kn, an = (p * out for p in (SHOULDER, ELBOW, WRIST, HIP, KNEE, ANKLE))
        f.join(limb((-2.6, 4.0 * s, 146.5), sh + (-0.6, 0.6 * s, 0.6), 3.6, 5.0 * big), 4.0)               # from neck to shoulder
        f.join(limb(sh + (0, -1.5 * s, -1.0), sh + (el - sh) * 0.45, 5.6 * big, 4.6 * big), 3.5)
        f.join(limb(sh + (el - sh) * 0.3, el, 4.7 * big, 3.7 * big), 2.0)
        f.join(limb(el, el + (wr - el) * 0.35, 3.8 * big, 4.1 * big), 1.5)
        f.join(limb(el + (wr - el) * 0.35, wr, 4.0 * big, 2.65 * big, flat=1.0), 1.5)
        if bust > 0:
            f.join(ball((7.2 * big, 7.2 * s, 126.0), (5.0 * bust ** 0.3, 5.4, 5.2)), 3.0)
        f.join(limb((-3.4, 7.2 * s, 88.0), (-2.6, 8.4 * s, 78.0), 8.6 + 0.6 * hips, 7.4 + 0.5 * hips), 3.0)   # seat
        f.join(limb(hi + (0.6, 0.4 * s, -1.0), kn + (0.2, 0, 3.0), 8.6 + 0.5 * hips, 5.7), 3.0)
        f.join(limb(kn + (0.6, 0, 1.5), kn + (-0.4, 0, -6.0), 5.6, 5.2), 2.0)
        f.join(limb(kn + (-1.0, 0.3 * s, -7.0), an + (-0.6, 0, 15.0), 5.7, 4.6), 2.5)                       # calf
        f.join(limb(an + (-0.6, 0, 15.0), an, 4.4, 3.7), 2.0)
        f.join(limb(an + (-1.5, 0, -3.0), (12.0, 10.4 * s, 3.0), 3.6, 2.6), 2.0)                            # foot
        f.join(ball((13.5, 10.6 * s, 2.4), (5.0, 4.4, 2.2)), 2.0)


def sculpt_body(look, step=0.8):
    f = Field((-18, -62, -1), (22, 62, 150), step)
    body(f, look)
    return f


def to_hand(p):
    return (np.asarray(p, float) - WRIST) @ hand_frame().T


def sculpt_hand(look, step=0.11, arm=-14.0):
    """The left hand in its own directions, with the arm from `arm` cm (below zero) on."""
    wide = 0.0 if arm > -20 else 3.0
    f = Field((arm, -6.5 - wide, -5 - wide), (19.5, 8.5 + wide, 5 + wide), step)
    t = look.hands
    if wide:
        sh, el, big = to_hand(SHOULDER), to_hand(ELBOW), look.build
        f.join(limb(sh, el, 5.0 * big, 3.8 * big), 0)
        f.join(limb(el, el * 0.62, 3.8 * big, 4.0 * big), 1.8)
        f.join(limb(el * 0.62, el * 0.30, 4.0 * big, 3.0 * big), 2.0)
        f.join(ball(el + (0.0, -1.0, 2.2), (1.9, 1.5, 1.3)), 2.0)
    f.join(limb((-15.0, 0, 0), (-3.0, 0, 0), 3.2 * t, 2.55 * t, flat=0.86, side=(0, 0, 1)), 0)
    f.join(limb((-3.4, 0, 0), (1.0, 0, 0), 2.6 * t, 2.6 * t, flat=0.72, side=(0, 0, 1)), 2.0)
    f.join(ball((5.6, 0.2, -0.1), (5.2, 4.15 * t, 1.55 * t)), 1.8)                                         # palm
    f.join(limb((2.0, 1.9, -0.9), (6.0, 3.2, -1.1), 1.75 * t, 1.25 * t), 1.6)                             # ball of the thumb
    f.join(limb((2.6, -2.6, -0.8), (7.0, -2.8, -0.7), 1.3 * t, 1.1 * t), 1.6)
    for name, (_, _, _, thick, _) in FINGERS.items():
        a, b, c = finger_joints(name)
        r = thick * t
        start = a + (a - np.array((1.0, 0, 0))) * np.array((-0.45, -0.25, 0))
        f.join(limb(start, a, 0.75 * r, 1.12 * r), 1.2)                                                     # the bone in the back of the hand
        f.join(ball(a + (0, 0, 0.28), (1.15 * r, 1.05 * r, 1.0 * r)), 0.5)                                  # knuckle
        half = (a + b) / 2
        f.join(limb(a, half, 1.12 * r, 0.98 * r), 0.35)
        f.join(limb(half, b, 0.98 * r, 1.0 * r), 0.3)
        last = b + (c - b) * 0.48
        f.join(limb(b, last, 1.0 * r, 0.90 * r), 0.25)
        f.join(limb(last, c - (c - b) / np.linalg.norm(c - b) * 0.75 * r, 0.90 * r, 0.76 * r), 0.25)
        _nail(f, last + (c - last) * 0.68, c - last, (0, 0, 1), r)
        for at in (b, last):  # Creases over the joints.
            f.cut(limb(at + (0, -0.6 * r, 1.02 * r), at + (0, 0.6 * r, 1.02 * r), 0.04, 0.04), 0.22)
    a, b, c = (np.array(p, float) for p in THUMB)
    r = 1.02 * t
    f.join(limb(a, b, 1.35 * r, 1.05 * r), 1.0)
    f.join(limb(b, b + (c - b) * 0.45, 1.05 * r, 1.08 * r), 0.4)
    f.join(limb(b + (c - b) * 0.45, c - (c - b) / np.linalg.norm(c - b) * 0.8 * r, 1.06 * r, 0.8 * r), 0.3)
    _nail(f, b + (c - b) * 0.80, c - b, (-0.25, 0.55, 0.80), r)
    return f


def _nail(f, at, along, up, r):
    along = np.asarray(along, float) / np.linalg.norm(along)
    up = np.asarray(up, float) - along * (np.asarray(up, float) @ along); up /= np.linalg.norm(up)
    turn = np.array([along, np.cross(up, along), up])
    f.cut(ball(at + up * 0.92 * r, (0.78 * r, 0.62 * r, 0.13), turn), 0.06)
    f.join(ball(at + up * 0.70 * r + along * 0.05, (0.72 * r, 0.56 * r, 0.16 * r), turn), 0.04)
