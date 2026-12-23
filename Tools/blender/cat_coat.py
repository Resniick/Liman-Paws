"""The cats' coats: the player's grey-brown mackerel tabby with a white bib and socks, and Kaptan, an old ginger tom.
Color, direction and length of the fur at any point of the body."""
from types import SimpleNamespace

import numpy as np

import cat_shape as shape
from liman_paint import clouds, color, mix, noise, step, unit

STRAY = SimpleNamespace(ground=color("#8b7760"), dark=color("#261e19"), cream=color("#d3b894"), white=color("#efe8dc"),
                        flank=color("#a5835f"), bridge=color("#8d6748"), stripes=0.92, bib=1.0, socks=1.0, old=False)
KAPTAN = SimpleNamespace(ground=color("#b37a45"), dark=color("#83431f"), cream=color("#dfbf92"), white=color("#ece4d6"),
                         flank=color("#c3935c"), bridge=color("#a96f40"), stripes=0.72, bib=1.7, socks=1.5, old=True)
NOSE, SKIN, PAD, RIM = color("#b3685c"), color("#c98f80"), color("#7d5148"), color("#1b1411")
H = shape.HEAD


def _parts(p):
    x, y, z = p[..., 0], np.abs(p[..., 1]), p[..., 2]
    h = p - H
    head = step(3.0, -1.0, np.linalg.norm(h * (0.8, 1, 1), axis=-1) - 5.0 + step(0, -4, h[..., 0]) * 1.5)
    ear = step(2.9, 3.7, h[..., 2]) * step(0.9, 0.3, h[..., 0]) * step(1.2, 2.0, y)
    tail = step(-18.2, -19.6, x)
    leg = step(12.5, 9.5, z)
    return x, y, z, h, head, ear, tail, leg


def _line(d, width):
    return step(width, width * 0.45, np.abs(d))


def paint(p, n, look=STRAY):
    """Linear color and how furry it is (0 on the nose, pads and inside the ears)."""
    x, y, z, h, head, ear, tail, leg = _parts(p)
    hx, hz = h[..., 0], h[..., 2]
    rough = clouds(p, 2.6, 3, 5) - 0.5
    fine = clouds(p, 0.5, 2, 9) - 0.5

    # Body: stripes run down the flanks, bend backwards, and break up lower down.
    side = np.clip((22.5 - z) / 11, 0, 1)
    wave = np.sin((x + side ** 2 * 1.8 + rough * 3.4) * 2 * np.pi / 2.75)
    body = step(-0.05, 0.55, wave + fine * 0.9 - side * 0.35) * step(1.06, 0.62, side + rough * 0.5)
    body = np.maximum(body, _line(y, 1.0 + rough * 0.6) * step(20.0, 22.2, z) * step(14, 11, x))
    body *= step(15.5, 11.5, x) * 0.55 + 0.45
    # Legs: rings that stay on the outside.
    ring = step(0.1, 0.6, np.sin((z + rough * 1.3) * 2 * np.pi / 2.5) + fine * 0.7) * step(12.8, 11, z)
    stripes = mix(body, ring, leg)
    # Tail: rings, wider towards a dark tip.
    along = (-17.0 - x)
    rings = np.maximum(step(-0.15, 0.35, np.sin((along + rough * 0.8) * 2 * np.pi / 3.7) + fine * 0.5), step(22.5, 24.0, along))
    stripes = mix(stripes, np.maximum(rings, _line(y, 0.55) * step(22.4 - along * 0.09, 23 - along * 0.09, z) * 0.7), tail)
    # Head: the M on the forehead, lines over the crown, and two stripes on each cheek.
    crown = np.maximum(_line(y - 0.62 - np.clip(1.5 - hx, 0, 5) * 0.03, 0.34), _line(y - 1.75 - np.clip(2.2 - hx, 0, 4) * 0.12, 0.36))
    crown = np.maximum(crown, _line(y, 0.22) * step(1.6, 0.6, hx)) * step(0.85, 1.5, hz + rough * 0.6) * step(4.3, 3.7, hx)
    cheek = np.maximum(_line(hz + 0.15 + (2.2 - hx) * 0.16 + rough * 0.5, 0.33), _line(hz + 1.55 + (2.2 - hx) * 0.1 + rough * 0.5, 0.3))
    cheek *= step(2.5, 3.0, y) * step(3.0, 2.2, hx)
    face = np.maximum(crown, cheek)
    stripes = mix(stripes, face, head)
    stripes = stripes * (1 - ear) + ear * 0.55

    ground, dark, cream, white = look.ground, look.dark, look.cream, look.white
    c = mix(ground, ground * 0.62, np.clip(step(18, 23.5, z) * 0.6 + rough * 0.5, 0, 1) * (1 - head))
    c = c * (1 + (fine * 0.35)[..., None])
    c = mix(c, look.flank, 0.3 * step(0.2, 0.8, side) * (1 - head))
    c = mix(c, cream, step(13.8, 11.9, z + rough * 1.2) * step(-0.2, -0.75, n[..., 2]) * (1 - tail) * (1 - head))
    c = mix(c, dark * (1 + fine[..., None] * 0.5), np.clip(stripes, 0, 1) * look.stripes)

    # Pale around the eyes, on the muzzle and the chin.
    eye = np.linalg.norm(np.stack((p[..., 0], y, z), -1) - shape.EYE, axis=-1)
    c = mix(c, cream * 1.05, head * step(2.05, 1.55, eye + rough * 0.3) * 0.75)
    c = mix(c, look.bridge, head * _line(y, 0.75) * step(1.6, 0.9, hz) * step(2.6, 3.4, hx) * 0.7)
    muzzle = head * step(-0.55, -1.0, hz - np.clip(y - 1.6, 0, 2) * -0.5 + rough * 0.25) * step(1.6, 2.7, hx + rough) * step(2.6, 2.0, y)
    c = mix(c, white, muzzle)
    # Bib and socks.
    bib = step(1.0, 0.0, np.sqrt((y / 3.0) ** 2 + ((z - 17.5) / 6.4) ** 2) / look.bib + rough * 0.8 - 0.35) * step(10.5, 12.5, x) * step(0.05, 0.35, n[..., 0] - n[..., 2] * 0.5)
    c = mix(c, white, np.clip(np.maximum(bib, head * step(-1.9, -2.6, hz + rough * 0.5) * step(-1.5, 0.5, hx)), 0, 1))
    sock = np.where(x > 0, 3.7, 4.8) * look.socks + rough * 1.8 + fine
    c = mix(c, white * 0.97, step(sock + 0.35, sock - 0.35, z))

    if look.old:  # Grey has crept over the face.
        grey = head * step(-2.0, 2.5, hx) * step(3.4, 0.6, hz) * np.clip(0.30 + rough * 0.9 + fine * 0.8, 0, 0.75)
        c = mix(c, white * 0.9, grey)

    # Bare skin: nose, eyelids, pads, and pink inside the ears.
    nose = step(0.75, 0.55, np.linalg.norm((h - np.array((5.0, 0, -0.72))) / (0.9, 1.02, 0.62), axis=-1)) * head
    lids = step(1.42, 1.26, eye) * head
    split = _line(y, 0.09) * step(-0.95, -1.15, hz) * step(-2.05, -1.85, hz) * step(4.4, 4.7, hx) * head
    mouth = head * step(0.16, 0.06, np.abs(hz + 2.05 + step(3.6, 2.6, hx) * -0.1)) * step(2.4, 2.9, hx) * step(-0.25, -0.7, n[..., 2]) * 0.8
    inner = ear * step(0.15, 0.55, n[..., 0] * 0.88 + np.sign(p[..., 1]) * n[..., 1] * 0.48) * step(0.4, -0.6, hx)
    pads = step(0.25, 0.1, z) * step(-0.6, -0.9, n[..., 2])
    c = mix(c, SKIN * 0.9, inner * 0.85)
    if look.old:  # An old fight has left its mark across the left eye.
        slant = (p[..., 1] - shape.EYE[1]) - (z - shape.EYE[2]) * 0.32
        scar = head * _line(slant + rough * 0.25, 0.17) * step(3.1, 2.5, np.abs(z - shape.EYE[2])) * step(-0.5, 0.6, hx)
        c = mix(c, SKIN * 0.8, scar * 0.9)
        lids = np.where(p[..., 1] > 0, 0, lids)  # That eye is shut, and furry like the rest.
    c = mix(c, NOSE, nose)
    c = mix(c, RIM, np.clip(lids + split + mouth, 0, 1))
    c = mix(c, PAD, pads)
    bare = np.clip(np.maximum.reduce((nose, lids, inner * 0.8, pads, split)), 0, 1)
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
    away = unit(p - (H + np.array((5.4, 0, -0.9))))
    d = mix(d, away + np.stack((-0.35 * np.ones_like(x), 0 * x, 0 * x), -1), head)
    d = mix(d, np.stack((-0.1 * np.ones_like(x), 0.3 * s, np.ones_like(x)), -1), ear)
    wild = np.stack([noise(p, 1.6, 31 + i) - 0.5 for i in range(3)], -1)
    d = unit(d) + wild * 0.4
    return unit(d - n * np.sum(d * n, -1, keepdims=True))


def length(p, n):
    """In cm."""
    x, y, z, h, head, ear, tail, leg = _parts(p)
    under = step(0.2, -0.7, n[..., 2])
    out = 0.95 + 0.5 * under
    out = mix(out, 1.3, step(10.5, 13.5, x) * (1 - head))  # ruff and bib
    out = mix(out, 0.6, leg)
    out = mix(out, 0.36, step(4.5, 2.0, z))
    out = mix(out, 1.25, tail)
    back = step(2.2, -0.8, h[..., 0]) * step(3.4, 2.2, h[..., 2])
    out = mix(out, 0.30 + 0.5 * back, head)
    out = mix(out, 0.34, ear)
    return out * (0.8 + 0.4 * noise(p, 1.3, 77))
