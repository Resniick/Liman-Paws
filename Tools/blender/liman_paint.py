"""Painting on surfaces with formulas: noise, colors, and filling a texture from positions on the model."""
import bpy
import numpy as np


def _corner(ix, iy, iz, seed):
    n = (ix.astype(np.uint32) * 374761393 + iy.astype(np.uint32) * 668265263 + iz.astype(np.uint32) * 2147483647 + np.uint32(seed * 982451653 & 0xFFFFFFFF))
    n = (n ^ (n >> 13)) * np.uint32(1274126177)
    return ((n ^ (n >> 16)) & 0xFFFFFF).astype(np.float32) / 0xFFFFFF


def noise(p, size, seed=1):
    """Soft random values from 0 to 1. `size` is how far apart the blobs are, one number or one per axis."""
    q = np.asarray(p, np.float32) / np.asarray(size, np.float32) + 1000
    i = np.floor(q).astype(np.int64)
    t = q - i
    t = t * t * (3 - 2 * t)
    out = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (t[..., 0] if dx else 1 - t[..., 0]) * (t[..., 1] if dy else 1 - t[..., 1]) * (t[..., 2] if dz else 1 - t[..., 2])
                out = out + w * _corner(i[..., 0] + dx, i[..., 1] + dy, i[..., 2] + dz, seed)
    return out


def clouds(p, size, octaves=4, seed=1):
    total, weight, out = 0.0, 1.0, 0
    for o in range(octaves):
        out = out + weight * noise(p, np.asarray(size, float) / 2 ** o, seed + o * 17)
        total += weight
        weight *= 0.5
    return out / total


def step(a, b, x):
    """0 below a, 1 above b, smooth between. Works with a > b too."""
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    """From a to b. Either may be one color, one color per point, or one number per point."""
    a, b, t = np.asarray(a), np.asarray(b), np.asarray(t)
    if t.ndim and any(v.shape[-1:] == (3,) and v.shape != t.shape for v in (a, b)):
        t = t[..., None]
    return a * (1 - t) + b * t


def color(text):
    """'#a08060' as linear light, which is what mixing needs."""
    s = np.array([int(text[i:i + 2], 16) / 255 for i in (1, 3, 5)])
    return np.where(s <= 0.04045, s / 12.92, ((s + 0.055) / 1.055) ** 2.4)


def to_screen(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-6)


def triangles(mesh):
    """Corner positions, normals and texture coordinates of each triangle: three arrays of (count, 3, 3 or 2)."""
    mesh.calc_loop_triangles()
    n = len(mesh.loop_triangles)
    corners, loops = np.empty(n * 3, np.int32), np.empty(n * 3, np.int32)
    mesh.loop_triangles.foreach_get("vertices", corners)
    mesh.loop_triangles.foreach_get("loops", loops)
    p, m = np.empty(len(mesh.vertices) * 3, np.float32), np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", p)
    mesh.vertex_normals.foreach_get("vector", m)
    uv = np.zeros(len(mesh.loops) * 2, np.float32)
    if mesh.uv_layers.active:
        mesh.uv_layers.active.uv.foreach_get("vector", uv)
    return (p.reshape(-1, 3)[corners].reshape(n, 3, 3), m.reshape(-1, 3)[corners].reshape(n, 3, 3), uv.reshape(-1, 2)[loops].reshape(n, 3, 2))


def fill(mesh, size, margin=8):
    """For every texel: where it is on the model, which way the surface faces, and whether it is used at all."""
    p, m, uv = triangles(mesh)
    where, facing = np.zeros((size, size, 3), np.float32), np.zeros((size, size, 3), np.float32)
    used = np.zeros((size, size), bool)
    t = uv * size - 0.5
    low, high = np.floor(t.min(1)).astype(int), np.ceil(t.max(1)).astype(int) + 1
    a, b, c = t[:, 0], t[:, 1], t[:, 2]
    area = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    for i in np.nonzero(np.abs(area) > 1e-9)[0]:
        x0, y0 = max(low[i, 0], 0), max(low[i, 1], 0)
        x, y = np.meshgrid(np.arange(x0, min(high[i, 0], size)), np.arange(y0, min(high[i, 1], size)))
        w1 = ((x - a[i, 0]) * (c[i, 1] - a[i, 1]) - (y - a[i, 1]) * (c[i, 0] - a[i, 0])) / area[i]
        w2 = ((b[i, 0] - a[i, 0]) * (y - a[i, 1]) - (b[i, 1] - a[i, 1]) * (x - a[i, 0])) / area[i]
        w0 = 1 - w1 - w2
        inside = (w0 >= -0.02) & (w1 >= -0.02) & (w2 >= -0.02)
        if inside.any():
            w = np.stack((w0[inside], w1[inside], w2[inside]), 1)
            where[y[inside], x[inside]] = w @ p[i]
            facing[y[inside], x[inside]] = w @ m[i]
            used[y[inside], x[inside]] = True
    for _ in range(margin):  # Spread outwards, so seams do not show from far away.
        for axis, by in ((0, 1), (0, -1), (1, 1), (1, -1)):
            other = np.roll(used, by, axis) & ~used
            where[other], facing[other] = np.roll(where, by, axis)[other], np.roll(facing, by, axis)[other]
            used |= other
    return where, unit(facing), used


def save(path, pixels, screen=True):
    """Writes a picture with the first row at the bottom, as texture coordinates count."""
    import OpenImageIO as oiio
    pixels = np.asarray(pixels)
    if pixels.ndim == 2:
        pixels = pixels[..., None]
    data = (np.clip(to_screen(pixels[..., :3]) if screen else pixels, 0, 1) * 255 + 0.5).astype(np.uint8)
    if screen and pixels.shape[-1] == 4:
        data = np.concatenate((data, (np.clip(pixels[..., 3:], 0, 1) * 255 + 0.5).astype(np.uint8)), -1)
    data = np.ascontiguousarray(data[::-1])
    about = oiio.ImageSpec(data.shape[1], data.shape[0], data.shape[2], oiio.UINT8)
    about["oiio:UnassociatedAlpha"] = 1  # The fourth channel is a mask. Do not divide the colors by it.
    out = oiio.ImageBuf(about)
    out.set_pixels(oiio.ROI(), data)
    if not out.write(path):
        raise RuntimeError(f"Could not write {path}: {out.geterror()}")


def normals_from_height(height, strength):
    """A normal map in Unreal's convention (green down) from a height picture that repeats at its edges."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = unit(np.stack((-dx, dy, np.ones_like(height)), -1))
    return n * 0.5 + 0.5
