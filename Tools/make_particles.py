"""Makes the particles: what the sea throws up when the cat falls in and paddles, spray by the rocks, and dust in the sun.

Each kind of particle is a few lines of shader code: what it is like when it is born, and what happens to it every frame.
LimanParticleLibrary turns them into Niagara systems. All sizes are in cm and all times in seconds.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_particles.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
import liman_material
from liman_material import OUT, new_material, node, output, picture, shader
from liman_waves import height_code, swell

FOLDER = "/Game/Effects"
F1, F2, F3 = (getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{i}") for i in (1, 2, 3))
FALL = "Particles.Velocity + float3(0, 0, -980) * Engine.DeltaTime"
MOVE = "Particles.Position + Particles.Velocity * Engine.DeltaTime"


def look(name, shape, light, fade=0.0, additive=False, grain=0.45, floats=False, texture="T_WavesShape"):
    """What a particle looks like. `shape` gives how solid it is and `light` its color, both as the last line of code. They may use At (0 to 1),
    From (-1 to 1 from the middle), Far (0 in the middle, 1 at the rim), Color, Seconds, Sun (towards it), Eye and Wave (`texture`, `grain` times across).
    What floats goes up and down with the sea."""
    path = f"{FOLDER}/M_{name}"
    m = new_material(path)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE if additive else unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("used_with_niagara_sprites", True)
    m.set_editor_property("two_sided", True)
    at, color = node(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0), node(m, unreal.MaterialExpressionParticleColor, -1200, 150)
    time, sun, eye = node(m, unreal.MaterialExpressionTime, -1200, 350), node(m, unreal.MaterialExpressionSkyAtmosphereLightDirection, -1200, 450), node(m, unreal.MaterialExpressionCameraVectorWS, -1200, 550)
    drift = shader(m, -1000, 700, f"return At * {grain} + Color.rg * 7 + Seconds * 0.01;", F2, {"At": at, "Color": (color, ""), "Seconds": time})
    wave = picture(m, "Waves", unreal.load_asset(f"/Game/Materials/{texture}"), -800, 700, raw=texture.endswith("Shape"))
    liman_material.link(drift, "", wave, "Coordinates")
    given = {"At": at, "Color": (color, ""), "Alpha": (color, "A"), "Seconds": time, "Sun": sun, "Eye": eye, "Wave": (wave, "RGB")}
    first = "float2 From = At * 2 - 1; float Far = length(From);\n"
    output(shader(m, -400, 0, first + light, F3, given), "", OUT.MP_EMISSIVE_COLOR)
    solid = shader(m, -400, 300, first + shape, F1, given)
    if floats:
        output(swell(m, node(m, unreal.MaterialExpressionWorldPosition, -900, -400, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), time, -400, -400), "", OUT.MP_WORLD_POSITION_OFFSET)
    if fade:                                                          # soft where it meets something
        soft = node(m, unreal.MaterialExpressionDepthFade, -200, 300, fade_distance_default=fade)
        liman_material.link(solid, "", soft, "Opacity")
        solid = soft
    output(solid, "", OUT.MP_OPACITY)
    liman_material.finish(m, path)
    return m


def kind(name, material, born, lives=None, **more):
    made = unreal.LimanParticles()
    if "rate" in more:
        more["rate"] = str(more["rate"])
    for key, value in dict(name=name, material=material, born=born, lives=lives or {}, **more).items():
        made.set_editor_property(key, value)
    return made


def system(name, *kinds):
    path = f"{FOLDER}/{name}"
    liman_assets.clear_for(path)
    wrong = unreal.LimanParticleLibrary.make_particles(path, kinds)
    if wrong:
        raise RuntimeError(f"{name}: {wrong}")
    liman_assets.save(unreal.load_asset(path), path)


# White foam in the sun is about this bright. Particles have no light of their own to work it out from.
# A drop is a small lens: it shows the world upside down, the bright sky below and the sea above, with the sun in it.
drop = look("Drop", "return Alpha * smoothstep(1, 0.86, Far) * lerp(0.62, 1, Far * Far);", """
    float2 p = float2(From.x, -From.y);
    float3 c = lerp(float3(0.85, 1.25, 1.65) * 1.5, float3(0.01, 0.42, 0.50), smoothstep(-0.55, 0.45, p.y + 0.35 * p.x * p.x));
    c *= lerp(1, 0.40, pow(Far, 5));
    c += float3(1.0, 0.95, 0.82) * (16 * smoothstep(0.24, 0.06, length(p - float2(-0.34, 0.40))) + 2.2 * smoothstep(0.30, 0.0, abs(length(p) - 0.70)) * smoothstep(0.2, 0.9, dot(normalize(p + 0.001), float2(0.6, -0.8))));
    return c;""")
# Water torn into a white sheet, as a wave throws it up.
sheet = look("Sheet", "return Alpha * smoothstep(1, 0.45, Far + (Wave.g - 0.5) * 0.5) * saturate(Wave.r * 1.7 - 0.45 * (1 - Alpha) + 0.25 * Wave.b);",
             "return lerp(float3(0.30, 0.85, 0.90), float3(1.0, 0.98, 0.94) * 1.7, saturate(Wave.r * 1.2 + 0.25)) + float3(1, 0.85, 0.6) * 0.9 * pow(saturate(dot(-Eye, Sun)), 3);", grain=0.55, texture="T_Foam", fade=12.0)
foam = look("Foam", "return Alpha * smoothstep(1, 0.4, Far + (Wave.g - 0.5) * 0.7) * saturate(0.12 + 1.2 * Wave.r + 0.2 * Wave.g);", "return float3(0.95, 0.98, 0.97) * 1.5;", grain=0.30, floats=True, texture="T_Foam", fade=7.0)
bubble = look("Bubble", "return Alpha * smoothstep(1, 0.9, Far) * saturate(0.16 + pow(Far, 4) + 1.6 * smoothstep(0.32, 0.12, length(From - float2(-0.35, -0.38))));", "return float3(0.75, 1.0, 1.0) * 1.1;")
ring = look("Ring", """
    float wide = 0.055 + 0.05 * (1 - Alpha);
    float line_ = exp(-pow((Far - 0.82) / wide, 2)) + 0.45 * exp(-pow((Far - 0.58) / wide, 2));
    return saturate(line_ * Alpha * (0.70 + 0.6 * Wave.b));""", """
    float lit = 0.5 + 0.5 * dot(normalize(From + 0.001), normalize(Sun.xy + 0.001));
    return lerp(float3(0.10, 0.50, 0.55), float3(1.0, 0.96, 0.86) * 2.0, lit);""", grain=1.1, floats=True, fade=7.0)
mist = look("Mist", "return Alpha * pow(saturate(1 - Far), 1.4) * (0.45 + 1.1 * Wave.b);",
            "return float3(0.95, 0.97, 0.98) * 1.35 + float3(1, 0.85, 0.62) * 1.5 * pow(saturate(dot(-Eye, Sun)), 4);", fade=45.0)
petal = look("Petal", "float2 q = From * float2(1.25, 1); return Alpha * smoothstep(1, 0.88, length(q) + 0.30 * saturate(q.y) * abs(q.x)) * step(0.1, 1 - abs(q.x) * step(0.75, q.y));",
             "return Color.rgb * (0.9 + 0.8 * saturate(From.y * 0.5 + 0.5) + 0.7 * pow(saturate(dot(-Eye, Sun)), 2));")
mote = look("Mote", "return Alpha * smoothstep(1, 0.1, Far);",
            "return float3(1.0, 0.86, 0.58) * Alpha * smoothstep(1, 0.1, Far) * (0.7 + 5 * pow(saturate(dot(-Eye, Sun)), 5));", additive=True)


def turn(reach):
    return f"float3(cos(Particles.Turn), sin(Particles.Turn), 0) * ({reach})"


FLAT = {"Particles.SpriteFacing": "float3(0, 0, 1)", "Particles.SpriteAlignment": "float3(cos(Particles.Turn), sin(Particles.Turn), 0)"}
DROPS = "(0.9 + 2.9 * pow(rand(1.0), 2.0))"                          # cm: most are small, a few are fat
WHITE = "float4(rand(1.0), rand(1.0), 1, {})"                         # Red and green choose a place in the picture of waves.

system("NS_Splash",
       # A crown of drops, thrown up and out.
       kind("Crown", drop, {"Particles.Turn": "rand(6.2832)", "Particles.Push": "rand(1.0)", "Particles.Lifetime": "0.75 + rand(0.45)",
                            "Particles.Position": turn("8 + 10 * Particles.Push") + " + float3(0, 0, 1)",
                            "Particles.Velocity": turn("70 + 190 * Particles.Push") + " + float3(0, 0, 200 + rand(290.0))",
                            "Particles.SpriteSize": f"float2(1, 1.12) * {DROPS}", "Particles.Color": WHITE.format("1")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, saturate(Particles.Position.z / 3 + 1))"},
            burst=420, seconds=0.2, together=True, reach=unreal.Vector(360, 360, 320)),
       # Sheets of water between the drops.
       kind("Sheets", sheet, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "0.45 + rand(0.30)", "Particles.Position": turn("10 + rand(8.0)") + " + float3(0, 0, 14)",
                              "Particles.Velocity": turn("60 + rand(70.0)") + " + float3(0, 0, 150 + rand(130.0))", "Particles.SpriteSize": "float2(1, 1.25) * (26 + rand(22.0))", "Particles.Color": WHITE.format("0.9")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 95 * Engine.DeltaTime",
             "Particles.Color": "float4(Particles.Color.rgb, 0.9 * pow(1 - Particles.NormalizedAge, 0.8))"},
            burst=22, seconds=0.2, together=True, reach=unreal.Vector(360, 360, 320)),
       # The column that jumps up from the middle a moment later.
       kind("Column", drop, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "0.9 + rand(0.3)", "Particles.Position": turn("rand(5.0)"),
                             "Particles.Velocity": turn("rand(28.0)") + " + float3(0, 0, 260 + rand(180.0))",
                             "Particles.SpriteSize": f"float2(1, 1.15) * 1.25 * {DROPS}", "Particles.Color": WHITE.format("1")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, saturate(Particles.Position.z / 3 + 1))"},
            rate=420.0, seconds=0.18, together=True, reach=unreal.Vector(300, 300, 340)),
       kind("Burst", mist, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "0.6 + rand(0.5)", "Particles.Position": turn("rand(14.0)") + " + float3(0, 0, 10)",
                            "Particles.Velocity": turn("40 + rand(60.0)") + " + float3(0, 0, 60 + rand(70.0))", "Particles.SpriteSize": "float2(1, 1) * (20 + rand(18.0))",
                            "Particles.Color": WHITE.format("0.2")},
            {"Particles.Velocity": "Particles.Velocity * saturate(1 - 2.4 * Engine.DeltaTime)", "Particles.Position": MOVE,
             "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 60 * Engine.DeltaTime", "Particles.Color": "float4(Particles.Color.rgb, 0.2 * (1 - Particles.NormalizedAge))"},
            burst=14, seconds=0.2, together=True, reach=unreal.Vector(220, 220, 200)),
       kind("Foam", foam, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "1.8 + rand(1.2)", "Particles.Position": turn("6 + rand(26.0)") + " + float3(0, 0, 2.5 + rand(1.0))",
                           "Particles.Velocity": turn("14 + rand(26.0)"), "Particles.SpriteSize": "float2(1, 1) * (26 + rand(26.0))", "Particles.Color": WHITE.format("0"), **FLAT},
            {"Particles.Velocity": "Particles.Velocity * saturate(1 - 1.3 * Engine.DeltaTime)", "Particles.Position": MOVE,
             "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 17 * Engine.DeltaTime",
             "Particles.Color": "float4(Particles.Color.rgb, 0.85 * saturate(Particles.NormalizedAge * 14) * pow(1 - Particles.NormalizedAge, 1.3))"},
            burst=18, seconds=0.2, flat=True, together=True, reach=unreal.Vector(220, 220, 60)),
       # Rings, one after the other, wider and fainter. Only their corners follow the sea, so they stay smaller than its waves.
       kind("Rings", ring, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "2.1", "Particles.Position": "float3(0, 0, 3.4)", "Particles.SpriteSize": "float2(14, 14)",
                            "Particles.Color": WHITE.format("0"), **FLAT},
            {"Particles.SpriteSize": "float2(1, 1) * (14 + 190 * pow(Particles.NormalizedAge, 0.72))",
             "Particles.Color": "float4(Particles.Color.rgb, 0.8 * saturate(Particles.NormalizedAge * 10) * pow(1 - Particles.NormalizedAge, 1.6))"},
            rate=4.5, seconds=1.0, flat=True, together=True, reach=unreal.Vector(260, 260, 60)))

system("NS_Paddle",
       kind("Rings", ring, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "1.7", "Particles.Position": "Engine.Owner.Position + float3(0, 0, 3)", "Particles.SpriteSize": "float2(18, 18)",
                            "Particles.Color": WHITE.format("0"), **FLAT},
            {"Particles.SpriteSize": "float2(1, 1) * (18 + 150 * pow(Particles.NormalizedAge, 0.8))",
             "Particles.Color": "float4(Particles.Color.rgb, 0.26 * saturate(Particles.NormalizedAge * 8) * pow(1 - Particles.NormalizedAge, 1.5))"},
            rate=3.2, seconds=0.0, flat=True, reach=unreal.Vector(250, 250, 60)),
       kind("Foam", foam, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "1.0 + rand(0.8)", "Particles.Position": "Engine.Owner.Position + float3(0, 0, 2.5) + " + turn("6 + rand(10.0)"),
                           "Particles.Velocity": turn("18 + rand(16.0)"), "Particles.SpriteSize": "float2(1, 1) * (12 + rand(12.0))", "Particles.Color": WHITE.format("0"), **FLAT},
            {"Particles.Velocity": "Particles.Velocity * saturate(1 - 1.6 * Engine.DeltaTime)", "Particles.Position": MOVE, "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 14 * Engine.DeltaTime",
             "Particles.Color": "float4(Particles.Color.rgb, 0.42 * saturate(Particles.NormalizedAge * 8) * (1 - Particles.NormalizedAge))"},
            rate=11.0, seconds=0.0, flat=True, reach=unreal.Vector(250, 250, 60)),
       # The paws throw up drops, a few with every stroke.
       kind("Drops", drop, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "0.35 + rand(0.3)", "Particles.Position": "Engine.Owner.Position + " + turn("6 + rand(9.0)"),
                            "Particles.Velocity": turn("20 + rand(75.0)") + " + float3(0, 0, 90 + rand(160.0))", "Particles.SpriteSize": f"float2(1, 1.1) * 0.7 * {DROPS}", "Particles.Color": WHITE.format("1")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, 0.9 * (1 - pow(Particles.NormalizedAge, 4)))"},
            rate=30.0, seconds=0.0, reach=unreal.Vector(250, 250, 160)))
# A cat that swims under water lets go of a little air. Bubbles wobble on their way up, and grow.
system("NS_Bubbles",
       kind("Bubbles", bubble, {"Particles.Turn": "rand(6.2832)", "Particles.Phase": "rand(6.2832)", "Particles.Lifetime": "0.7 + rand(0.8)", "Particles.Position": "Engine.Owner.Position + " + turn("1 + rand(4.0)"),
                                "Particles.Velocity": turn("4 + rand(8.0)") + " + float3(0, 0, 30 + rand(26.0))", "Particles.SpriteSize": "float2(1, 1) * (0.7 + 2.0 * pow(rand(1.0), 2))", "Particles.Color": WHITE.format("0")},
            {"Particles.Position": "Particles.Position + (Particles.Velocity + float3(sin(Particles.Age * 9 + Particles.Phase), cos(Particles.Age * 8 + Particles.Phase), 0) * 9) * Engine.DeltaTime",
             "Particles.SpriteSize": "Particles.SpriteSize * (1 + 0.35 * Engine.DeltaTime)",
             "Particles.Color": "float4(Particles.Color.rgb, 0.8 * saturate(Particles.NormalizedAge * 6) * saturate((1 - Particles.NormalizedAge) * 5))"},
            rate="9 * step(0.35, frac(Engine.Time * 0.55))", seconds=0.0, reach=unreal.Vector(200, 200, 200)))

# Where waves hit the quay, the pier and the rocks: four metres of wall along Y, that stands on the +X side. The waves themselves say when, with the
# same formula as the water. `HIT` is how hard the sea hits right now. Only the highest crests do: each place is hit about every 25 seconds, and half the
# time nothing splashes anywhere. The scale of the actor says how open to the sea it is.
HIT = f"saturate(({height_code('Engine.Owner.Position.x', 'Engine.Owner.Position.y', 'Engine.Time')} - 0.90) / 0.28)"
CLOSE = "step(Engine.Owner.LODDistance, {})"                          # cm: further away nobody sees a drop
HERE = "Engine.Owner.Position + float3(rand(36.0) - 26, rand(400.0) - 200, 10 + 26 * Particles.Strength)"
OPEN = "Engine.Owner.Scale.x"
system("NS_Spray",
       kind("Drops", drop, {"Particles.Strength": f"{HIT} * {OPEN}", "Particles.Lifetime": "1.3 + rand(0.6)", "Particles.Position": HERE,
                            "Particles.Velocity": "float3(rand(260.0) - 60, rand(200.0) - 100, 340 + 430 * pow(rand(1.0), 1.5)) * (0.6 + 0.5 * Particles.Strength)",
                            "Particles.SpriteSize": f"float2(1, 1.12) * {DROPS}", "Particles.Color": WHITE.format("1")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, 1 - pow(Particles.NormalizedAge, 6))"},
            rate=f"1300 * {HIT} * {OPEN} * {CLOSE.format('2600.0')}", seconds=0.0, reach=unreal.Vector(420, 520, 420)),
       kind("Sheets", sheet, {"Particles.Strength": f"{HIT} * {OPEN}", "Particles.Lifetime": "0.50 + rand(0.45)", "Particles.Position": HERE,
                              "Particles.Velocity": "float3(rand(110.0) - 35, rand(100.0) - 50, 300 + rand(260.0)) * (0.6 + 0.5 * Particles.Strength)",
                              "Particles.SpriteSize": "float2(1, 1.35) * (24 + rand(34.0)) * (0.5 + 0.6 * Particles.Strength)", "Particles.Color": WHITE.format("0")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 110 * Engine.DeltaTime",
             "Particles.Color": "float4(Particles.Color.rgb, 0.95 * saturate(Particles.NormalizedAge * 12) * pow(1 - Particles.NormalizedAge, 0.9))"},
            rate=f"75 * {HIT} * {OPEN} * {CLOSE.format('6000.0')}", seconds=0.0, reach=unreal.Vector(420, 520, 420)),
       kind("Mist", mist, {"Particles.Strength": f"0.30 * {HIT} * {OPEN}", "Particles.Lifetime": "1.8 + rand(1.4)", "Particles.Position": HERE,
                           "Particles.Velocity": "float3(26 + rand(40.0), rand(24.0) - 12, 60 + rand(90.0))", "Particles.SpriteSize": "float2(1, 1) * (45 + rand(45.0))", "Particles.Color": WHITE.format("0")},
            {"Particles.Velocity": "Particles.Velocity * saturate(1 - 0.8 * Engine.DeltaTime) + float3(9, 0, -14) * Engine.DeltaTime", "Particles.Position": MOVE,
             "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 38 * Engine.DeltaTime",
             "Particles.Color": "float4(Particles.Color.rgb, Particles.Strength * saturate(Particles.NormalizedAge * 5) * pow(1 - Particles.NormalizedAge, 1.4))"},
            rate=f"14 * {HIT} * {OPEN} * {CLOSE.format('6000.0')}", seconds=0.0, reach=unreal.Vector(420, 520, 420)))

# Petals of bougainvillea in the wind, from a bush 6 m wide and 4 m high. They tumble, and lie down on nothing: they are gone before they land.
system("NS_Petals",
       kind("Petals", petal, {"Particles.Lifetime": "5 + rand(3.0)", "Particles.Phase": "rand(6.2832)", "Particles.Position": "Engine.Owner.Position + float3(rand(200.0) - 150, rand(600.0) - 300, 120 + rand(280.0))",
                              "Particles.Velocity": "float3(-14 + rand(50.0), rand(44.0) - 22, -34 - rand(20.0))", "Particles.SpriteSize": "float2(1, 1.2) * (2.2 + rand(1.6))",
                              "Particles.Color": "float4(1.0, 0.03 + 0.55 * pow(rand(1.0), 2.5), 0.04 + 0.55 * rand(1.0), 0)", "Particles.SpriteFacing": "float3(0, 0, 1)", "Particles.SpriteAlignment": "float3(1, 0, 0)"},
            {"Particles.Position": "Particles.Position + (Particles.Velocity + float3(sin(Particles.Age * 2.1 + Particles.Phase), cos(Particles.Age * 1.7 + Particles.Phase * 2), 0.4 * sin(Particles.Age * 3.1 + Particles.Phase)) * 34) * Engine.DeltaTime",
             "Particles.SpriteFacing": "normalize(float3(sin(Particles.Age * 2.7 + Particles.Phase), cos(Particles.Age * 2.2 + Particles.Phase * 3), 0.55))",
             "Particles.SpriteAlignment": "normalize(float3(cos(Particles.Age * 1.9 + Particles.Phase), sin(Particles.Age * 1.9 + Particles.Phase), 0.3))",
             "Particles.Color": "float4(Particles.Color.rgb, saturate(Particles.NormalizedAge * 9) * saturate((1 - Particles.NormalizedAge) * 7) * saturate((Particles.Position.z - Engine.Owner.Position.z) / 6))"},
            rate=f"7 * {CLOSE.format('4500.0')}", seconds=0.0, flat=True, reach=unreal.Vector(700, 700, 460)))

# Dust and pollen in a stretch of street, 9 x 14 m and 3.4 m high. They wander, and flare up against the sun.
system("NS_Motes",
       kind("Motes", mote, {"Particles.Lifetime": "7 + rand(6.0)", "Particles.Phase": "rand(6.2832)", "Particles.Strength": "0.25 + rand(0.75)",
                            "Particles.Position": "Engine.Owner.Position + float3(rand(900.0) - 450, rand(1400.0) - 700, 15 + rand(330.0))",
                            "Particles.Velocity": "float3(4 + rand(7.0), rand(10.0) - 5, rand(5.0) - 2)", "Particles.SpriteSize": "float2(1, 1) * (0.7 + 1.1 * rand(1.0))",
                            "Particles.Color": "float4(1, 1, 1, 0)"},
            {"Particles.Position": "Particles.Position + (Particles.Velocity + float3(sin(Particles.Age * 0.9 + Particles.Phase), cos(Particles.Age * 0.7 + Particles.Phase * 2), 0.7 * sin(Particles.Age * 1.1 + Particles.Phase * 3)) * 7) * Engine.DeltaTime",
             "Particles.Color": "float4(1, 1, 1, Particles.Strength * sin(3.1416 * Particles.NormalizedAge) * (0.65 + 0.35 * sin(Particles.Age * 2.3 + Particles.Phase)))"},
            rate=26.0, seconds=0.0, reach=unreal.Vector(620, 860, 480)))
unreal.log("make_particles done")
