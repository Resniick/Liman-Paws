"""Hair, strand by strand: heads, beards, brows and lashes. And the darker mass under long hair, which is a mesh."""
import numpy as np

import liman_paint as paint
import person_shape as shape
from liman_paint import noise, step, unit
from liman_shape import limb, smooth_curve
from person_paint import beard_zone, brows, scatter
from person_shape import CHIN, curve

MIDDLE = np.array((-1.5, 0, CHIN + 13.0))  # of the skull


def hairline(name, around):
    """How high above the chin the hair begins, all around the head: 0 in front, pi at the back."""
    back = {"Kemal": 1.2, "Osman": 1.2, "Ihsan": 1.5, "Elif": -0.9, "Zeynep": -0.9}.get(name, 0.0)   # it moves back over the years
    return curve(around, (0.0, 18.3 + back), (0.45, 17.9 + 1.6 * max(back, 0) + min(back, 0)), (0.85, 16.0 + back), (1.12, 13.4), (1.35, 9.6), (1.55, 10.2), (1.72, 13.0), (1.95, 11.5), (2.25, 5.0), (3.15, 1.4))


def scalp(name, p):
    """How much hair grows on the head at a place, 0 to 1."""
    around, z = np.arctan2(np.abs(p[:, 1]), p[:, 0] + 1.0), p[:, 2] - CHIN
    line = hairline(name, around)
    if name in ("Elif", "Zeynep"):                       # thins out towards the forehead
        return step(-0.45, 0.75, z - line + (noise(p, 0.25, 31) - 0.5) * 0.9)
    grown = step(-0.35, 0.55, z - line + (noise(p, 0.5, 31) - 0.5) * 0.9)
    if name in ("Osman", "Ihsan"):
        grown = grown * step(15.6, 13.6, z + (noise(p, 1.2, 32) - 0.5) * 1.5) * step(1.15, 1.5, around)
    return grown


class Skull:
    """Keeps hair out of the head."""

    def __init__(self, look):
        self.f = shape.sculpt_head(look, 0.35, CHIN - 15)

    def out(self, p, gap):
        flat = p.reshape(-1, 3)
        d = self.f.at(flat)
        n = np.stack([self.f.at(flat + e) - self.f.at(flat - e) for e in np.eye(3) * 0.35], 1)
        return (flat + unit(n) * np.maximum(np.broadcast_to(gap, p.shape[:-1]).reshape(-1) - d, 0)[:, None]).reshape(p.shape)


def roots(mesh, count, where, dice):
    """`count` places on the skin where `where(points)`, 0 to 1, lets hair grow, and which way the skin faces."""
    p, m, _ = paint.triangles(mesh)
    chance = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1) * np.clip(where(p.mean(1)), 0, 1)
    pick = dice.choice(len(p), count * 2, p=chance / chance.sum())
    a, b = dice.random(count * 2), dice.random(count * 2)
    over = a + b > 1
    a[over], b[over] = 1 - a[over], 1 - b[over]
    w = np.stack((1 - a - b, a, b), 1)[:, :, None]
    root, n = (p[pick] * w).sum(1), unit((m[pick] * w).sum(1))
    keep = np.flatnonzero(where(root) > dice.random(count * 2) * 0.9)[:count]
    return root[keep], n[keep]


def lay(root, n, along, long, skull, dice, points=6, stand=(0.7, 0.05), drop=0.1, stray=0.10, clump=0.35, size=0.5):
    """Short hair: stands up at the root, then lies the way it is combed."""
    along = unit(along - n * (along * n).sum(1, keepdims=True))
    wild = dice.normal(0, stray, root.shape)
    together = np.stack([noise(root, size, 41 + i) - 0.5 for i in range(3)], 1) * clump
    here, line = root - n * 0.04, [root - n * 0.04]
    for i in range(1, points):
        t = i / (points - 1)
        d = unit(n * (stand[0] + (stand[1] - stand[0]) * t) + along * (0.5 + 0.5 * t) + together * t + wild + np.array((0, 0, -drop * t)))
        here = here + d * (long / (points - 1))[:, None]
        here = skull.out(here, 0.03 + 0.05 * t)
        line.append(here)
    return np.stack(line, 1)


def again(lines, points):
    """The same hairs with another number of points."""
    old, new = np.linspace(0, 1, lines.shape[1]), np.linspace(0, 1, points)
    i = np.clip(np.searchsorted(old, new, "right") - 1, 0, lines.shape[1] - 2)
    t = ((new - old[i]) / (old[i + 1] - old[i]))[None, :, None]
    return lines[:, i] * (1 - t) + lines[:, i + 1] * t


def lashes(look, dice):
    lines = []
    long = 0.62 + 0.35 * look.made_up
    for s in (1, -1):
        e, (out, side, up) = shape.eye_place(s, look), shape.eye_turn(s, look)
        for upper, count, reach in ((True, 120, long), (False, 60, long * 0.42)):
            b = dice.uniform(-1.32, 1.36, count)
            edge = np.clip(1 - (b / 1.42) ** 2, 0, 1) ** 0.75
            c = look.eye_open * 0.50 * edge * (1 - 0.10 * b) if upper else -look.eye_open * 0.40 * edge * (1 + 0.12 * b)
            r = shape.EYE_RADIUS + 0.13
            a = np.sqrt(np.maximum(r * r - b * b - c * c, 0.05))
            start = e + a[:, None] * out + (b * s)[:, None] * side + c[:, None] * up
            size = reach * dice.uniform(0.75, 1.1, count) * (0.75 + 0.3 * np.clip(b, -1, 1))
            line = [start]
            for i in range(1, 6):
                t = i / 5
                lift = (0.10 + 1.0 * t) if upper else -(0.45 + 0.1 * t)
                d = unit(out + (b * s * 0.42)[:, None] * side + lift * up + dice.normal(0, 0.05, (count, 1)) * side)
                line.append(line[-1] + d * (size / 5)[:, None])
            lines.append(np.stack(line, 1))
    return np.concatenate(lines)


TIE = np.array((-11.6, 0, CHIN + 15.2))
TAIL = np.array([TIE, TIE + (-2.6, 0, 0.6), TIE + (-4.4, 0, -2.4), TIE + (-4.6, 0, -7.5), TIE + (-3.6, 0, -13.5), TIE + (-3.0, 0, -19.0)])


def tail_at(u):
    steps = np.asarray(u) * (len(TAIL) - 1)
    return np.stack([smooth_curve(steps, np.arange(len(TAIL)), TAIL[:, i]) for i in range(3)], -1)


def tail_width(u):
    return curve(np.asarray(u), (0.0, 0.85), (0.2, 1.5), (0.5, 1.75), (0.8, 1.3), (1.0, 0.35))


def ponytail(root, n, skull, dice, points=14):
    """Combed back to a ribbon, and falling from there."""
    on = 7
    a, b = root - MIDDLE, TIE - MIDDLE
    ra, rb = np.linalg.norm(a, axis=1, keepdims=True), np.linalg.norm(b)
    a, b = a / ra, b / rb
    angle = np.arccos(np.clip(a @ b, -1, 1))[:, None]
    layer = dice.uniform(0.05, 0.42, len(root))
    line = [root - n * 0.04]
    wave = noise(root, 0.8, 45) - 0.5
    for i in range(1, on):
        t = i / (on - 1)
        d = (np.sin((1 - t) * angle) * a + np.sin(t * angle) * b) / np.maximum(np.sin(angle), 1e-3)
        q = MIDDLE + unit(d) * (ra * (1 - t) + rb * t)
        q = q + np.stack((0 * wave, wave * 0.5, 0 * wave), 1) * np.sin(np.pi * t)
        line.append(skull.out(q, layer * min(t * 3, 1)) if t < 0.95 else q)
    long = dice.uniform(0.72, 1.0, len(root))
    r, turn = np.sqrt(dice.random(len(root))), np.arctan2(a[:, 1], a[:, 2]) + dice.normal(0, 0.5, len(root))
    lock = noise(np.stack((r * 3 * np.cos(turn), r * 3 * np.sin(turn), 0 * r), 1), 1.0, 46)
    for i in range(on, points):
        u = (i - on + 1) / (points - on) * long
        w = tail_width(u) * r * (0.85 + 0.3 * lock)
        c = tail_at(u)
        ahead = unit(tail_at(np.minimum(u + 0.03, 1.03)) - tail_at(u - 0.03))
        side = np.array((0.0, 1.0, 0.0))
        up = np.cross(ahead, side)
        sway = 0.35 * np.sin(u * 7 + lock * 5)
        line.append(c + (w * np.sin(turn) + sway * 0.4)[:, None] * side + (w * np.cos(turn))[:, None] * up)
    return np.stack(line, 1)


def curl_guides(mesh, skull, points=20):
    """The way each ringlet falls, without its curls."""
    dice = np.random.default_rng(12)
    root, n = roots(mesh, 9000, lambda p: scalp("Zeynep", p), dice)
    seeds, ways = scatter(root, n, 1.55, 5)
    z = seeds[:, 2] - CHIN
    long = curve(z, (2.0, 7.5), (8.0, 11.5), (14.0, 16.5), (19.0, 20.0), (22.0, 21.0)) * dice.uniform(0.85, 1.12, len(seeds))
    out = seeds * (1, 1, 0) - MIDDLE * (1, 1, 0)
    part = np.sign(seeds[:, 1] + 0.8) * np.clip(1.2 - np.abs(seeds[:, 1]) / 6, 0, 1)   # parted a little to the right
    away = unit(np.stack((np.where(seeds[:, 0] > 3, -0.55, out[:, 0] / 9), out[:, 1] / 7 + 1.1 * part, 0 * z), 1))
    layer = dice.uniform(0.5, 1.0, len(seeds))
    here, line = seeds, [seeds]
    for i in range(1, points):
        t = i / (points - 1)
        fall = np.clip((13.5 - (here[:, 2] - CHIN)) / 7, 0, 1)[:, None]
        d = unit(ways * max(0.7 - 3.0 * t, 0) + away * np.maximum(0.62 - 0.62 * fall - 0.35 * t, 0) + np.array((0, 0, -1.0)) * (0.25 + 1.3 * fall + 0.9 * t))
        here = here + d * (long / (points - 1))[:, None]
        here = skull.out(here, 0.4 + 1.9 * layer * min(t * 1.8, 1))
        face = np.clip(5.4 - np.abs(here[:, 1]), 0, 3) * (here[:, 0] > 3.0) * (here[:, 2] < CHIN + 17.5)
        here = here + np.stack((0 * z, np.sign(here[:, 1]) * face, 0 * z), 1)
        line.append(here)
    return seeds, np.stack(line, 1), dice.uniform(0, 6.3, len(seeds)), dice.choice((-1, 1), len(seeds))


def curls(root, guides, dice):
    seeds, line, phase, hand = guides
    nearest = np.concatenate([((r[:, None] - seeds[None]) ** 2).sum(2).argmin(1) for r in np.array_split(root, 20)])
    points = line.shape[1]
    t = np.linspace(0, 1, points)
    ahead = unit(np.gradient(line, axis=1))
    side = unit(np.cross(ahead, (0.3, 0.2, 0.93)))
    up = np.cross(ahead, side)
    run = np.concatenate((np.zeros((len(seeds), 1)), np.linalg.norm(np.diff(line, axis=1), axis=2).cumsum(1)), 1)
    turn = run * 2 * np.pi / 2.7 * hand[:, None] + phase[:, None]
    wide = 0.12 + 0.62 * step(0.05, 0.45, t)
    ring = np.cos(turn)[..., None] * side + np.sin(turn)[..., None] * up
    helix = line + ring * wide[None, :, None]
    own = (root - seeds[nearest])[:, None] * (1 - 0.88 * step(0, 0.4, t))[None, :, None]
    wild = dice.normal(0, 1, (len(root), 1, 3)) * (0.03 + 0.17 * t)[None, :, None]
    late = dice.normal(0, 0.18, (len(root), 1, 1)) * np.gradient(helix, axis=1)[nearest] * 1.5
    made = helix[nearest] + own + wild + late
    made[:, 0] = root
    short = dice.uniform(0.82, 1.0, len(root))
    return again_each(made, short)


def again_each(lines, share):
    """Cuts each hair to a share of its length, keeping the number of points."""
    k = lines.shape[1]
    at = np.linspace(0, 1, k)[None] * share[:, None] * (k - 1)
    i = np.clip(at.astype(int), 0, k - 2)
    t = (at - i)[..., None]
    row = np.arange(len(lines))[:, None]
    return lines[row, i] * (1 - t) + lines[row, i + 1] * t


def strands(name, look, mesh, skull):
    """All hairs of a person: points of each, and for each 0 for the color of the hair, 1 for that of brows and beard."""
    dice = np.random.default_rng(21)
    parts = []
    down = lambda n, *v: np.broadcast_to(np.array(v, float), n.shape)

    def add(lines, other):
        parts.append((lines, np.full(len(lines), other, np.float32)))
    grey = 1.0 if look.grey else 0.0
    thick = 2.0 if name in ("Kemal", "Osman", "Ihsan") else 1.0
    root, n = roots(mesh, int(900 * thick), lambda p: brows(p, look), dice)
    s, a = np.sign(root[:, 1]), np.abs(root[:, 1])
    along = np.stack((0 * a, s * (0.35 + 0.35 * np.clip(a - 1, 0, 2)), 0.75 - 0.33 * a), 1)
    add(lay(root, n, along, dice.uniform(0.45, 0.8, len(root)) * (1.0 if thick == 1 else 1.35), skull, dice, stand=(0.35, 0.10 * thick), drop=0, stray=0.12 * thick, clump=0.15), grey)
    add(lashes(look, dice), 0.0)
    if name in ("Kemal", "Osman", "Deniz", "Ihsan", "Yusuf"):
        root, n = roots(mesh, {"Kemal": 7000, "Osman": 8000, "Deniz": 11000, "Ihsan": 6000, "Yusuf": 10000}[name], lambda p: scalp(name, p) * step(CHIN + 19.0, CHIN + 17.5, p[:, 2]), dice)
        long = {"Kemal": 2.2, "Osman": 2.6, "Deniz": 2.4, "Ihsan": 2.4, "Yusuf": 1.8}[name] * dice.uniform(0.7, 1.15, len(root))
        low = step(9.0, 3.0, root[:, 2] - CHIN)
        add(lay(root, n, down(n, -0.75, 0, -0.75), long * (1 - 0.45 * low), skull, dice, stand=(0.75, 0.12), clump=0.6, size=0.8), 0.0)
    if look.beard:
        root, n = roots(mesh, 12000, lambda p: beard_zone(p) * step(CHIN - 2.4, CHIN - 0.9, p[:, 2]), dice)
        z = root[:, 2] - CHIN
        long = curve(z, (-1.5, 1.3), (0.5, 2.3), (2.5, 1.9), (5.0, 1.3), (9.0, 0.8)) * dice.uniform(0.7, 1.2, len(root))
        long = np.where((z > 5.4) & (np.abs(root[:, 1]) < 2.6), 0.9, long)
        across = np.where((z > 5.4) & (np.abs(root[:, 1]) < 2.8), np.sign(root[:, 1]) * 0.8, root[:, 1] * 0.05)
        add(lay(root, n, np.stack((0 * z + 0.12, across, 0 * z - 1), 1), long, skull, dice, stand=(0.9, 0.35), clump=0.9, size=0.6, stray=0.17), grey)
    elif look.moustache:
        root, n = roots(mesh, 3800, lambda p: beard_zone(p) * step(CHIN + 5.55, CHIN + 5.9, p[:, 2]) * step(3.1, 2.6, np.abs(p[:, 1])) * step(CHIN + 7.4, CHIN + 7.0, p[:, 2]), dice)
        s, a = np.sign(root[:, 1]), np.abs(root[:, 1])
        add(lay(root, n, np.stack((0 * a + 0.1, s * (0.45 + 0.35 * a), -0.75 + 0.1 * a), 1), (1.0 + 0.35 * a) * dice.uniform(0.75, 1.15, len(root)), skull, dice, stand=(0.95, 0.42), clump=0.5, stray=0.12), 0.0)
    points = 6
    if name == "Elif":
        points = 14
        root, n = roots(mesh, 15000, lambda p: scalp(name, p), dice)
        add(ponytail(root, n, skull, dice), 0.0)
    if name == "Zeynep":
        points = 20
        root, n = roots(mesh, 15000, lambda p: scalp(name, p), dice)
        add(curls(root, curl_guides(mesh, skull), dice), 0.0)
    lines = np.concatenate([again(p, points) if p.shape[1] != points else p for p, _ in parts]).astype(np.float32)
    return lines, np.concatenate([c for _, c in parts])


def mass(name, look, mesh, skull):
    """What is seen between the strands of long hair, and all there is when strands are not drawn."""
    if name not in ("Elif", "Zeynep"):
        return None
    f = shape.sculpt_head(look, 0.28)
    if name == "Zeynep":
        big = shape.Field((-17, -15, CHIN - 9), (13, 15, CHIN + 27), 0.34)
        shape.head(big, look)
        f = big
    grid = np.meshgrid(*(f.low[i] + f.step * np.arange(f.count[i], dtype=np.float32) for i in range(3)), indexing="ij", sparse=True)
    x, y, z = grid
    around = np.arctan2(np.abs(y), x + 1.0)
    over = z - CHIN - hairline(name, around).astype(np.float32) - 0.2
    f.value = np.maximum(f.value - 0.03 - 0.19 * step(0.0, 2.4, over), -over * 0.55).astype(np.float32)   # as thick as skin at the hairline
    if name == "Elif":
        long = shape.Field((-19, -10.5, CHIN - 9), (13.5, 10.5, CHIN + 24), f.step)
        q = np.meshgrid(*(long.low[i] + long.step * np.arange(long.count[i], dtype=np.float32) for i in range(3)), indexing="ij")
        inside = (q[0] >= f.low[0]) & (q[2] >= f.low[2])
        flat = np.stack([v[inside] for v in q], 1)
        long.value[inside] = f.at(flat)
        for a, b in zip(np.linspace(0, 0.97, 14), np.linspace(0, 0.97, 14)[1:]):
            long.join(limb(tail_at(a), tail_at(b), float(tail_width(a)) * 0.80, float(tail_width(b)) * 0.80), 0.3)
        f = long
    else:
        _, lines, _, _ = curl_guides(mesh, skull)
        for line in lines[::2]:
            for a, b in zip(line[2:-1:3], line[5::3]):
                f.join(limb(a, b, 0.75, 0.70), 0.8)
    return f.to_mesh("HairMass")
