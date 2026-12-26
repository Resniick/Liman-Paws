"""The cats' coats: the player's brown mackerel tabby with a white chin, and Kaptan, an old ginger tom with a bib and socks.
Color, direction and length of the fur at any point of the body."""
from types import SimpleNamespace

import numpy as np

import cat_shape as shape
from liman_paint import clouds, color, mix, noise, step, unit

STRAY = SimpleNamespace(ground=color("#86694a"), dark=color("#17110e"), cream=color("#c9a97c"), white=color("#ece3d6"), flank=color("#99734a"),
                        ginger=color("#94562a"), nose=color("#a4603c"), stripes=0.95, ticks=1.0, bib=0.0, socks=0.0, muzzle=0.0, old=False)
KAPTAN = SimpleNamespace(ground=color("#b37a45"), dark=color("#83431f"), cream=color("#dfbf92"), white=color("#ece4d6"), flank=color("#c3935c"),
                         ginger=color("#a96f40"), nose=color("#b3685c"), stripes=0.72, ticks=0.35, bib=1.7, socks=1.5, muzzle=1.0, old=True)
# Pasha, the tom of the square: black with a white shirt front, muzzle and feet.
PASHA = SimpleNamespace(ground=color("#1d1a1c"), dark=color("#0b0a0b"), cream=color("#2b2628"), white=color("#e9e5de"), flank=color("#242023"),
                        ginger=color("#211b1b"), nose=color("#3a2a2c"), stripes=0.3, ticks=0.1, bib=1.4, socks=1.2, muzzle=1.0, old=False)
SKIN, INNER, PAD, RIM = color("#c98f80"), color("#8d4c38"), color("#5b3a30"), color("#120c0a")
H = shape.HEAD


def _parts(p):
    x, y, z = p[..., 0], np.abs(p[..., 1]), p[..., 2]
    h = p - H
    head = step(3.0, -1.0, np.linalg.norm(h * (0.8, 1, 1), axis=-1) - 5.0 + step(0, -4, h[..., 0]) * 1.5)
    ear = step(1.10, 1.22, np.linalg.norm((h - shape.SKULL) / shape.SKULL_SIZE, axis=-1)) * step(2.6, 3.4, h[..., 2]) * step(1.6, 0.9, h[..., 0])
    tail = step(-18.2, -19.6, x)
    leg = step(12.5, 9.5, z)
    return x, y, z, h, head, ear, tail, leg


def _line(d, width):
    return step(width, width * 0.45, np.abs(d))


def _in_ear(p, ear):
    """How far inside an ear's hollow a place is, and where across it: -1 at the edge near the crown, 1 at the outer edge."""
    up, side, front = shape.ear_axes(1)
    q = np.stack((p[..., 0], np.abs(p[..., 1]), p[..., 2]), -1) - (H + shape.EAR_BASE)
    along, across, out = q @ up, q @ side, q @ front
    long = np.linalg.norm(shape.EAR_TIP - shape.EAR_BASE)
    half = np.maximum(1.98 * (1 - along / (long + 0.85)), 0.12)
    return along / long, across / half, out


def _inside(p, n, ear):
    up, side, front = shape.ear_axes(1)
    m = np.stack((n[..., 0], n[..., 1] * np.sign(p[..., 1]), n[..., 2]), -1)
    t, across, out = _in_ear(p, ear)
    return ear * step(0.05, 0.4, m @ front) * step(1.12, 0.92, np.abs(across)) * step(1.02, 0.94, t)


def _face_marks(h, y, rough, fine):
    """The dark drawing on a tabby's face, from 0 to 1. Places on the side are told by how far round the head they are."""
    hx, hz = h[..., 0], h[..., 2]
    turn = np.degrees(np.arctan2(y, hx + 0.6))                       # 0 at the nose, 90 beside the ear
    p = np.stack((hx, h[..., 1], hz), -1)
    bent, gaps = noise(p, 1.1, 61) - 0.5, noise(p, (0.5, 0.45, 0.85), 67)
    wild, broken = rough * 0.30 + bent * 0.22, step(0.22, 0.48, gaps + fine * 0.5)
    def band(places, heights, width):
        return _line(hz - np.interp(turn, places, heights) + wild, width) * step(places[0] - 3, places[0] + 5, turn) * step(places[-1] + 6, places[-1] - 6, turn)
    # The M: thin lines that start above the eyes, draw together, and run on over the crown.
    top = step(2.0, 3.6, hz)
    lines = 0
    for at, spread, width, low, whole in ((0.0, 0.0, 0.12, 2.5, 0.0), (0.46, 0.05, 0.12, 1.75, 0.15), (1.06, -0.16, 0.20, 1.35, 0.6), (1.95, 0.02, 0.17, 1.95, 0.0)):
        fat = width * (0.55 + 0.9 * gaps) * (1 + 0.5 * top)
        lines = np.maximum(lines, _line(y - at - spread * (hz - 2.0) + rough * 0.18 + bent * 0.42, fat) * step(low - 0.1, low + 0.6, hz + rough * 0.5) * np.clip(broken + whole, 0, 1))
    lines *= step(-4.5, -2.5, hx)
    crown = step(3.0, 4.3, hz) * step(1.9, 0.8, y + rough * 0.6) * np.clip(0.66 + fine * 2.0, 0, 1)
    marks = np.maximum(lines, crown)
    # From the outer corner of the eye back over the cheek, a smudge under the eye that goes on behind it, and a thin one below.
    marks = np.maximum(marks, band((42, 62, 82, 102, 124), (1.32, 1.24, 0.66, -0.2, -1.0), 0.23))
    marks = np.maximum(marks, band((27, 36, 48, 60), (-0.42, -0.20, 0.0, 0.08), 0.36) * np.clip(broken + 0.25, 0, 1) * 0.95)
    marks = np.maximum(marks, band((62, 80, 100, 122), (-0.18, -0.62, -1.25, -1.9), 0.21))
    marks = np.maximum(marks, band((44, 60, 84), (-0.98, -1.10, -1.75), 0.14) * np.clip(broken + 0.2, 0, 1) * 0.9)
    # Whiskers grow out of rows of dark dots.
    for row in range(3):
        for i in range(4):
            at = np.array(whisker_root(row, i))
            marks = np.maximum(marks, _line(np.linalg.norm((h * (1, 0, 1) + np.stack((0 * y, y, 0 * y), -1) - at) * (0.12, 1.1, 1.25), axis=-1), 0.17))
    return marks * step(-1, 1.5, 6.5 - np.abs(hz))


def whisker_root(row, i):
    """Where a whisker grows on the left side, from the middle of the skull: three rows of four, from the nose back."""
    return 4.88 - i * 0.42 - row * 0.03, 1.00 + i * 0.29 + row * 0.09, -1.08 - row * 0.31 + i * 0.03


def paint(p, n, look=STRAY):
    """Linear color and how furry it is (0 on the nose, pads and eyelids)."""
    x, y, z, h, head, ear, tail, leg = _parts(p)
    hx, hz = h[..., 0], h[..., 2]
    rough = clouds(p, 2.6, 3, 5) - 0.5
    fine = clouds(p, 0.5, 2, 9) - 0.5
    grain = noise(p, 0.16, 21) - 0.5
    ground, dark, cream, white, ginger = look.ground, look.dark, look.cream, look.white, look.ginger

    # Body: thin stripes run down the flanks, bend backwards, and break up lower down.
    side = np.clip((22.5 - z) / 11, 0, 1)
    wave = np.sin((x + side ** 2 * 1.8 + rough * 3.4) * 2 * np.pi / 2.75)
    body = step(0.05, 0.75, wave + fine * 1.1 - side * 0.30) * step(1.10, 0.62, side + rough * 0.5)
    body = np.maximum(body, _line(y, 1.0 + rough * 0.6) * step(20.0, 22.2, z) * step(14, 11, x))
    body *= step(15.5, 11.5, x) * 0.45 + 0.45
    # Two broken necklaces across the chest.
    chest = step(9.5, 12.0, x) * (1 - head)
    for at, width in ((21.6, 0.42), (18.7, 0.36), (16.0, 0.28)):
        body = np.maximum(body, chest * _line(z - at - y * 0.42 + rough * 1.4, width) * np.clip(0.8 + fine * 1.8, 0, 1) * step(0.2, 1.4, y + rough * 2))
    # Legs: bars that are strongest on the outside and in front.
    ring = step(0.15, 0.7, np.sin((z + rough * 1.5) * 2 * np.pi / 2.3) + fine * 0.9) * step(13.4, 11.4, z) * step(2.4, 3.6, z)
    stripes = mix(body, ring, leg)
    # Tail: rings, wider towards a dark tip.
    along = (-17.0 - x)
    rings = np.maximum(step(-0.15, 0.35, np.sin((along + rough * 0.8) * 2 * np.pi / 3.7) + fine * 0.5), step(22.5, 24.0, along))
    stripes = mix(stripes, np.maximum(rings, _line(y, 0.55) * step(22.4 - along * 0.09, 23 - along * 0.09, z) * 0.7), tail)
    marks = _face_marks(h, y, rough, fine)
    stripes = mix(stripes, marks, head) * (1 - ear)

    back = np.clip(step(17, 23.5, z) * 0.8 + rough * 0.5, 0, 1) * (1 - head)
    c = mix(ground, ground * 0.55, back)
    c = mix(c, look.flank, 0.35 * step(0.2, 0.8, side) * (1 - head))
    under = np.maximum(step(13.8, 11.9, z + rough * 1.2) * step(-0.2, -0.75, n[..., 2]), 0.75 * chest * step(23.5, 20.5, z))
    c = mix(c, cream, under * (1 - tail) * (1 - head))
    c = mix(c, mix(cream, ginger, 0.35), 0.8 * step(5.2, 3.4, z) * (1 - tail))                                          # paws
    c = mix(c, mix(cream, ginger, 0.45), 0.6 * leg * step(0.1, -0.5, n[..., 1] * np.sign(p[..., 1])))                   # inside of the legs

    # Face: pale around the eyes and on the cheeks, rust on the bridge of the nose and round the whiskers.
    u, v, gap = shape.around_eye(p)
    c = mix(c, cream, head * 0.55 * step(-0.4, -1.4, hz + rough) * step(3.8, 1.0, hx))
    c = mix(c, cream * 1.08, head * step(0.62, 0.16, gap + rough * 0.35) * 0.80)
    c = mix(c, cream * 1.08, head * 0.75 * _line(y - 1.02 - (hz - 1.2) * 0.42, 0.42) * step(0.2, 0.9, hz) * step(2.5, 1.7, hz) * step(1.5, 2.4, hx))  # from the inner corner up
    bridge = head * step(1.15, 0.45, y) * step(1.35, -0.1, hz + rough * 0.6) * step(2.6, 3.5, hx)
    c = mix(c, ginger * (0.8 + 0.5 * step(-0.5, 0.6, hz))[..., None], bridge * 0.8)
    pads = head * step(1.3, 2.6, hx) * step(-0.72, -1.15, hz) * step(2.7, 2.1, y)
    c = mix(c, mix(cream, ginger, 0.22 * step(0.5, 1.3, y)), pads * 0.85 * (1 - bridge * 0.6))
    c = mix(c, ginger, 0.42 * head * _line(np.hypot(y - 1.45, hz + 1.36), 0.62) * step(2.0, 3.0, hx))

    # Agouti: every hair is dark and light by turns, which seen from a distance is salt and pepper.
    salt = np.clip(grain * 2.4 + fine * 0.5, -1, 1) * look.ticks * (1 - 0.6 * under) * (1 - 0.65 * pads) * (1 - 0.5 * bridge)
    brow = head * step(0.6, 2.2, hz + rough) * step(-4, -1, hx)  # strongest on the forehead, which is the darkest part of the face
    c = c * (1 - 0.30 * brow * look.ticks)[..., None]
    c = mix(c, dark * 1.6, np.clip(salt, 0, 1) * (0.55 + 0.35 * head))
    c = mix(c, cream, np.clip(-salt, 0, 1) * (0.38 + 0.30 * head))
    c = c * (1 + (fine * 0.3)[..., None])
    c = mix(c, dark * (1 + fine[..., None] * 0.5), np.clip(stripes + (np.clip(-grain, 0, 1) * -0.5) * stripes, 0, 1) * look.stripes)

    # White: a band along the lips and the chin. Kaptan's covers his whole muzzle.
    lip = np.interp(np.clip(y, 0, 2.6), (0, 0.6, 1.25, 1.95, 2.6), (-2.12, -2.26, -2.22, -1.98, -1.75))
    chin = head * step(0.10, -0.22, hz - lip + rough * 0.12) * step(2.2, 3.5, hx + rough * 0.8) * step(2.5, 1.5, y + rough * 0.6)
    c = mix(c, mix(cream, white, 0.78), chin * step(-3.15, -2.6, hz + rough * 0.4) * (1 if look.old else 0.92))
    if look.muzzle:
        c = mix(c, white, look.muzzle * head * step(-0.75, -1.2, hz - np.clip(y - 1.6, 0, 2) * -0.5 + rough * 0.25) * step(1.6, 2.7, hx + rough) * step(2.7, 2.1, y))
    if look.bib:
        bib = step(1.0, 0.0, np.sqrt((y / 3.0) ** 2 + ((z - 17.5) / 6.4) ** 2) / look.bib + rough * 0.8 - 0.35) * step(10.5, 12.5, x) * step(0.05, 0.35, n[..., 0] - n[..., 2] * 0.5)
        c = mix(c, white, np.clip(np.maximum(bib, head * step(-2.2, -2.9, hz + rough * 0.5) * step(-1.5, 0.5, hx)), 0, 1))
    if look.socks:
        sock = np.where(x > 0, 3.7, 4.8) * look.socks + rough * 1.8 + fine
        c = mix(c, white * 0.97, step(sock + 0.35, sock - 0.35, z))
    if look.old:  # Grey has crept over the face.
        grey = head * step(-2.0, 2.5, hx) * step(3.4, 0.6, hz) * np.clip(0.30 + rough * 0.9 + fine * 0.8, 0, 0.75)
        c = mix(c, white * 0.9, grey)

    # Ears: warm brown behind with a dark tip, and inside a hollow that pale tufts grow across from the edge near the crown.
    inside = _inside(p, n, ear)
    t, across, _ = _in_ear(p, ear)
    c = mix(c, mix(ground * 0.8, ginger, 0.45), ear * (1 - inside) * 0.7)
    c = mix(c, dark, ear * step(1.02, 1.10, t + fine * 0.1) * 0.9)
    c = mix(c, INNER * (0.40 + 0.60 * step(0.1, 0.8, t))[..., None], inside)
    rim = np.maximum(step(0.55, 0.85, np.abs(across)), step(0.72, 0.9, t))
    c = mix(c, ginger, inside * rim * 0.85)  # a rusty, furry rim all around
    c = mix(c, mix(cream, white, 0.5), inside * step(-0.1, -0.6, across) * 0.8)

    # Bare skin: nose, eyelids, pads.
    q = h - shape.NOSE
    wide = np.interp(q[..., 2], (-0.55, -0.40, -0.12, 0.10, 0.30, 0.42), (0.05, 0.16, 0.42, 0.66, 0.68, 0.45))
    leather = head * step(0.02, -0.05, np.maximum(y - wide, np.abs(q[..., 2] + 0.07) - 0.47)) * step(-0.75, -0.5, q[..., 0])
    edge = head * step(0.24, 0.05, np.maximum(y - wide, np.abs(q[..., 2] + 0.07) - 0.47)) * step(-0.85, -0.55, q[..., 0])
    nostril = head * step(0.17, 0.08, np.minimum(np.hypot(y - 0.36, (q[..., 2] + 0.12) * 1.1), np.hypot((y - 0.50) * 0.7, (q[..., 2] + 0.05) * 1.5))) * step(-0.4, -0.15, q[..., 0])
    lids = head * step(0.115 + 0.05 * np.clip(-u, 0, 1), 0.05, gap)
    # Tears leave a dark line from the inner corner down along the nose.
    fall = np.clip((0.75 - hz) / 1.5, 0, 1)
    tear = head * _line(y - 1.06 + fall * 0.30, 0.13 - 0.05 * fall) * step(0.95, 0.7, hz) * step(-0.95, -0.35, hz) * step(2.2, 2.9, hx) * (1 - 0.45 * fall)
    split = head * _line(y, 0.09) * step(-1.42, -1.55, hz) * step(-2.12, -1.95, hz) * step(4.2, 4.6, hx)
    reach = np.interp(y, [m[1] for m in shape.MOUTH], [m[2] for m in shape.MOUTH])
    mouth = head * _line(hz - reach, 0.12) * step(2.05, 1.3, y) * step(2.6, 3.2, hx)
    smudge = head * step(0.75, 0.1, np.hypot(y, (hz + 2.12) * 1.5) + rough * 0.4) * step(3.6, 4.2, hx) * np.clip(0.45 + fine * 2, 0, 1)
    soles = step(0.25, 0.1, z) * step(-0.6, -0.9, n[..., 2])
    c = mix(c, mix(dark, ginger, 0.12), edge * (0.45 if look.old else 0.95))
    if look.old:  # An old fight has left its mark across the left eye.
        slant = (p[..., 1] - shape.EYE[1]) - (z - shape.EYE[2]) * 0.32
        scar = head * _line(slant + rough * 0.25, 0.17) * step(3.1, 2.5, np.abs(z - shape.EYE[2])) * step(-0.5, 0.6, hx)
        c = mix(c, SKIN * 0.8, scar * 0.9)
        lids, tear = (np.where(p[..., 1] > 0, 0, line) for line in (lids, tear))  # That eye is shut, and furry like the rest.
    c = mix(c, look.nose * (1 + 0.25 * fine)[..., None], leather)
    c = mix(c, RIM * 1.5, np.clip(smudge * 0.6 + mouth * 0.85, 0, 1))
    c = mix(c, RIM, np.clip(np.maximum.reduce((lids, tear * 0.85, split * 0.9, nostril)), 0, 1))
    c = mix(c, PAD, soles)
    bare = np.clip(np.maximum.reduce((leather, lids, nostril, inside * (0.9 - 0.8 * rim), soles, split, tear * 0.6, mouth * 0.8)), 0, 1)
    return np.clip(c, 0, 1), 1 - bare


def flow(p, n):
    """The way the fur lies: away from the nose, back along the body, down the legs, out along the tail."""
    x, y, z, h, head, ear, tail, leg = _parts(p)
    s = np.sign(p[..., 1])
    side = np.clip((22.5 - z) / 9, 0, 1)
    d = np.stack((-np.ones_like(x), s * 0.15, -0.75 * side), -1)
    d = mix(d, np.stack((-0.28 * np.ones_like(x), 0 * x, -np.ones_like(x)), -1), leg * step(3.0, 5.0, z))
    d = mix(d, np.stack((np.ones_like(x), 0 * x, -0.35 * np.ones_like(x)), -1), step(3.4, 2.2, z))
    d = mix(d, np.broadcast_to(unit(shape.TAIL_STEP * 1.0), p.shape), tail)
    chest = step(11.5, 13.5, x) * (1 - head)
    d = mix(d, np.stack((-0.25 * np.ones_like(x), s * 0.2, -np.ones_like(x)), -1), chest)
    # On the face it grows away from the nose, and parts around the eyes.
    away = unit(p - (H + np.array((5.6, 0, -0.75)))) + np.stack((-0.35 * np.ones_like(x), 0 * x, 0 * x), -1)
    u, v, gap = shape.around_eye(p)
    _, out, up = shape.eye_axes(1)
    parted = unit(u[..., None] * out + 1.6 * v[..., None] * up) * np.stack((np.ones_like(s), s, np.ones_like(s)), -1)
    away = mix(away, parted, 0.65 * step(0.75, 0.15, gap))
    d = mix(d, away, head)
    d = mix(d, np.stack((-0.1 * np.ones_like(x), 0.3 * s, np.ones_like(x)), -1), ear)
    wild = np.stack([noise(p, 1.6, 31 + i) - 0.5 for i in range(3)], -1)
    d = unit(d) + wild * (0.4 - 0.2 * head)[..., None]
    return unit(d - n * np.sum(d * n, -1, keepdims=True))


def length(p, n):
    """In cm."""
    x, y, z, h, head, ear, tail, leg = _parts(p)
    under = step(0.2, -0.7, n[..., 2])
    out = 0.95 + 0.5 * under
    out = mix(out, 1.2, step(10.5, 13.5, x) * (1 - head))  # ruff
    out = mix(out, 0.6, leg)
    out = mix(out, 0.36, step(4.5, 2.0, z))
    out = mix(out, 1.25, tail)
    hx, hz = h[..., 0], h[..., 2]
    face = 0.34 + 0.55 * step(2.2, -1.2, hx) * step(3.6, 2.2, hz) + 0.12 * step(3.0, 1.0, hx)
    face = mix(face, 0.17, step(1.6, 2.6, hx) * step(1.3, 0.6, y) * step(-1.9, -0.9, hz))  # bridge of the nose
    face = mix(face, 0.26, step(2.4, 3.3, hx) * step(-0.7, -1.1, hz))                       # lips
    face = mix(face, 0.15, step(0.55, 0.2, shape.around_eye(p)[2]))
    out = mix(out, face, head)
    out = mix(out, 0.30, ear)
    return out * (0.8 + 0.4 * noise(p, 1.3, 77))


def tufts(p, n):
    """Where long pale hairs grow inside the ears, from 0 to 1, and which way."""
    ear = _parts(p)[5]
    t, across, _ = _in_ear(p, ear)
    up, side, front = shape.ear_axes(1)
    s = np.stack((np.ones_like(t), np.sign(p[..., 1]), np.ones_like(t)), -1)
    way = (np.clip(0.95 - t, 0.1, 1)[..., None] * side * 0.95 + up * 0.85 + front * 0.30) * s
    return _inside(p, n, ear) * step(-0.15, -0.6, across) * step(0.02, 0.12, t) * step(0.78, 0.5, t), unit(way), 1 - 0.6 * np.clip(t, 0, 1)
