"""The waves of the sea, shared by the water and by the foam that floats on it."""
import math

from liman_material import node, shader

import unreal

F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# The swell, longest wave first: which way it runs (degrees from inland towards +Y), its length and its height above the middle, both in cm,
# and how sharp its crest is (0 is a sine, 1 as sharp as it can be without folding over).
SWELL = ((8, 1900, 9.0, 0.55), (-24, 1180, 6.5, 0.60), (37, 730, 4.6, 0.65), (-52, 430, 3.0, 0.70), (71, 250, 1.7, 0.70))


def _full(m, x, y):
    return node(m, unreal.MaterialExpressionScalarParameter, x, y, parameter_name="Height", default_value=1.0)


def swell(m, where, time, x, y, height=None):
    """Gerstner's waves: water goes round in circles, so crests are sharp and troughs are wide. Gives how far a point has moved."""
    lines = "".join(f"""
        {{ // {length} cm long
            float k = 6.28318 / {length}, a = {high} * Rise * saturate(2 - cell * 8 / {length}), run = k * dot(float2({math.cos(math.radians(way)):.4f}, {math.sin(math.radians(way)):.4f}), Where.xy) - sqrt(981 * k) * Seconds;
            move += float3(float2({math.cos(math.radians(way)):.4f}, {math.sin(math.radians(way)):.4f}) * cos(run) * {sharp / len(SWELL)} / k * saturate(a / {high}), a * sin(run));
        }}""" for way, length, high, sharp in SWELL)
    return shader(m, x, y, """
        // Where the corners of the mesh stand too far apart for a wave, leave it to the normals.
        float out_ = max(max(-1500 - Where.x - 5000, abs(Where.y) - 6600), 0), cell = 50 + 0.075 * out_;
        float Rise = Height * lerp(0.62, 1.7, saturate((-1700 - Where.x) / 9000));              // calmer by the quay
        float3 move = 0;""" + lines + "\n        return move;", F3, {"Where": where, "Seconds": time, "Height": height or _full(m, x - 250, y + 150)})


def slopes(m, where, time, far, x, y, height=None):
    """The same waves as seen close up: their slope (red, green), how much water is squeezed together at the crest (blue)."""
    lines = "".join(f"""
        {{
            float k = 6.28318 / {length}, a = {high} * Rise * saturate({length} * 46 / Far);
            float2 way = float2({math.cos(math.radians(way)):.4f}, {math.sin(math.radians(way)):.4f});
            float run = k * dot(way, Where.xy) - sqrt(981 * k) * Seconds;
            lean += way * k * a * cos(run); squeeze += {sharp / len(SWELL)} * sin(run) * saturate(a / {high});
        }}""" for way, length, high, sharp in SWELL)
    return shader(m, x, y, """
        float Rise = Height * lerp(0.62, 1.7, saturate((-1700 - Where.x) / 9000));
        float2 lean = 0; float squeeze = 0;""" + lines + "\n        return float3(lean, squeeze);", F3, {"Where": where, "Seconds": time, "Far": far, "Height": height or _full(m, x - 250, y + 150)})
