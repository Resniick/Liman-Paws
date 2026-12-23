"""Draws the game's icon, a paw print, to Build/Windows/Application.ico. Needs only Python, not Unreal.

Run with: python Tools/make_icon.py
"""
import os
import struct
import zlib

SIZES = (256, 128, 64, 48, 32, 16)
SEA = (22, 62, 82)
PAW = (232, 116, 62)
# The same paw as in the title menu: left, top, width and height on a field of 88 x 84.
PADS = ((22, 40, 44, 36), (2, 26, 18, 24), (22, 6, 19, 27), (47, 6, 19, 27), (68, 26, 18, 24))
SAMPLES = 4  # per direction, for smooth edges


def inside_rounded(x, y, left, top, width, height, radius):
    dx = max(left + radius - x, x - (left + width - radius), 0)
    dy = max(top + radius - y, y - (top + height - radius), 0)
    return left <= x <= left + width and top <= y <= top + height and dx * dx + dy * dy <= radius * radius


def color_at(x, y):
    """x and y go from 0 to 1. Returns red, green, blue and coverage."""
    if not inside_rounded(x, y, 0.02, 0.02, 0.96, 0.96, 0.2):
        return None
    paw_x, paw_y = (x - 0.5) * 122 + 44, (y - 0.5) * 122 + 41
    for left, top, width, height in PADS:
        if inside_rounded(paw_x, paw_y, left, top, width, height, min(width, height) / 2 if width < 30 else 15):
            return PAW
    return SEA


def draw(size):
    """Rows from the top, each a list of (red, green, blue, alpha)."""
    rows = []
    for row in range(size):
        line = []
        for column in range(size):
            hits = [color_at((column + (i + 0.5) / SAMPLES) / size, (row + (j + 0.5) / SAMPLES) / size)
                    for i in range(SAMPLES) for j in range(SAMPLES)]
            seen = [hit for hit in hits if hit]
            count = max(len(seen), 1)
            line.append(tuple(sum(c[k] for c in seen) // count for k in range(3)) + (255 * len(seen) // len(hits),))
        rows.append(line)
    return rows


def png(rows):
    size = len(rows)
    raw = b"".join(b"\0" + b"".join(bytes(pixel) for pixel in row) for row in rows)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def bitmap(rows):
    """The older format, which every part of Windows reads at small sizes."""
    size = len(rows)
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    pixels = b"".join(bytes((b, g, r, a)) for row in reversed(rows) for r, g, b, a in row)
    return header + pixels + bytes(((size + 31) // 32) * 4 * size)


images = []
for size in SIZES:
    picture = draw(size)
    images.append((size, png(picture) if size == 256 else bitmap(picture)))
place = 6 + 16 * len(images)
index, data = b"", b""
for size, image in images:
    index += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(image), place + len(data))
    data += image
target = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Build", "Windows", "Application.ico")
os.makedirs(os.path.dirname(target), exist_ok=True)
with open(target, "wb") as file:
    file.write(struct.pack("<HHH", 0, 1, len(images)) + index + data)
print(f"made Build/Windows/Application.ico with {len(images)} sizes")
