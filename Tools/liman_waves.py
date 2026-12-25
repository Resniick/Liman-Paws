"""The waves of the sea, shared by the water, the foam that floats on it, and the drops that fly up where a crest hits the quay."""
import math

from liman_material import node, shader

import unreal

F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# The swell, longest wave first: which way it runs (degrees from inland towards +Y), its length and its height above the middle, both in cm,
# and how sharp its crest is (0 is a sine, 1 as sharp as it can be without folding over).
SWELL = ((8, 2100, 15.0, 0.80), (-24, 1250, 11.0, 0.80), (37, 760, 7.5, 0.82), (-52, 440, 4.6, 0.82), (71, 270, 2.8, 0.80), (-14, 175, 1.7, 0.75))
NEAR, FAR = 0.80, 1.9                                                 # how high they are by the quay and 90 m out, compared to that
TOP = 42.0                                                            # cm: whatever is higher is pressed down, or a pile of crests would wash over the pier

# Boats lie still, and their boards are just above the water. Around them the sea is calm. Each is x, y and which way the boat points.
BOATS = ((-1870, -4300, 82), (-1890, -2400, 96), (-2400, -585, 4), (-3600, -1615, -3), (-1870, 2700, 88))


def _each(length, way, i):
    """No two waves are alike: they come in groups, a crest is only a few waves wide, and it is bent. Gives the directions and numbers for that."""
    a = math.radians(way)
    x, y = math.cos(a), math.sin(a)
    k = 2 * math.pi / length
    speed = math.sqrt(981 * k)
    group, aside, bend = k / (4.3 + 0.37 * i), k / (3.4 + 0.29 * i), k / (5.2 - 0.31 * i)
    return dict(x=x, y=y, k=k, speed=speed, gx=x * group, gy=y * group, gs=speed / (4.3 + 0.37 * i) * 0.5, ax=-y * aside, ay=x * aside, bx=(-y * 0.8 + x * 0.6) * bend, by=(x * 0.8 + y * 0.6) * bend, p=1.7 * i, turn=0.9)


GROUP = "(1 + 0.62 * sin({gx:.6f} * X + {gy:.6f} * Y - {gs:.4f} * T + {p:.1f}) + 0.42 * sin({ax:.6f} * X + {ay:.6f} * Y + 0.11 * T + {p:.1f} * 2.3))"
BENT = "({bx:.6f} * X + {by:.6f} * Y + 0.07 * T + {p:.1f} * 1.4)"
RUN = "({k:.6f} * ({x:.4f} * X + {y:.4f} * Y) - {speed:.4f} * T + {turn} * sin(" + BENT + "))"


def _calm(m_name="Where.xy"):
    lines = "".join(f"\n        {{ float2 d = {m_name} - float2({x}, {y}); calm = min(calm, smoothstep(0.80, 2.1, length(float2(dot(d, float2({math.cos(math.radians(a)):.4f}, {math.sin(math.radians(a)):.4f})) / 400, "
                    f"dot(d, float2({-math.sin(math.radians(a)):.4f}, {math.cos(math.radians(a)):.4f})) / 165)))); }}" for x, y, a in BOATS)
    return "\n        float calm = 1;" + lines


RISE = f"Height * lerp({NEAR}, {FAR}, saturate((-1700 - Where.x) / 9000)) * lerp(0.13, 1, calm)"


def _full(m, x, y):
    return node(m, unreal.MaterialExpressionScalarParameter, x, y, parameter_name="Height", default_value=1.0)


def swell(m, where, time, x, y, height=None):
    """Gerstner's waves: water goes round in circles, so crests are sharp and troughs are wide. Gives how far a point has moved."""
    lines = ""
    for i, (way, length, high, sharp) in enumerate(SWELL):
        own = _each(length, way, i)
        lines += f"""
        {{ // {length} cm long
            float a = {high} * Rise * saturate(2 - cell * 6 / {length}) * max({GROUP.format(**own)}, 0.1), run = {RUN.format(**own)};
            move += float3(float2({own['x']:.4f}, {own['y']:.4f}) * cos(run) * {sharp / len(SWELL) / own['k']:.3f} * saturate(a / {high}), a * sin(run));
        }}"""
    return shader(m, x, y, """
        // Where the corners of the mesh stand too far apart for a wave, leave it to the normals.
        float X = Where.x, Y = Where.y, T = Seconds;
        float out_ = max(max(-1500 - Where.x - 5000, abs(Where.y) - 6600), 0), cell = 36 + 0.075 * out_;""" + _calm() + f"""
        float Rise = {RISE};
        float3 move = 0;""" + lines + f"""
        if (move.z > {TOP}) move.z = {TOP} + (move.z - {TOP}) * 0.3;
        return move;""", F3, {"Where": where, "Seconds": time, "Height": height or _full(m, x - 250, y + 150)})


def slopes(m, where, time, far, x, y, height=None):
    """The same waves as seen close up: their slope (red, green), how much water is squeezed together at the crest (blue)."""
    lines = ""
    for i, (way, length, high, sharp) in enumerate(SWELL):
        own = _each(length, way, i)
        lines += f"""
        {{
            float a = {high} * Rise * saturate({length} * 46 / Far) * max({GROUP.format(**own)}, 0.1), run = {RUN.format(**own)};
            lean += (float2({own['x'] * own['k']:.6f}, {own['y'] * own['k']:.6f}) + {own['turn']} * cos({BENT.format(**own)}) * float2({own['bx']:.6f}, {own['by']:.6f})) * a * cos(run);
            squeeze += {sharp / len(SWELL):.4f} * sin(run) * saturate(a / {high});
        }}"""
    return shader(m, x, y, """
        float X = Where.x, Y = Where.y, T = Seconds;""" + _calm() + f"""
        float Rise = {RISE};
        float2 lean = 0; float squeeze = 0;""" + lines + "\n        return float3(lean, squeeze);", F3, {"Where": where, "Seconds": time, "Far": far, "Height": height or _full(m, x - 250, y + 150)})


def height_code(x, y, time, count=4):
    """How high the longest waves stand at a place, about -1 to 1, as one line of shader code for particles."""
    parts = []
    for i, (way, length, high, _) in enumerate(SWELL[:count]):
        own = _each(length, way, i)
        parts.append(f"{high} * max({GROUP.format(**own)}, 0.1) * sin({RUN.format(**own)})".replace("X", f"({x})").replace("Y", f"({y})").replace(" T ", f" ({time}) "))
    return f"(({' + '.join(parts)}) / {sum(high for _, _, high, _ in SWELL[:count])})"
