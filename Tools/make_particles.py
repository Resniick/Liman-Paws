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
from liman_waves import swell

FOLDER = "/Game/Effects"
F1, F2, F3 = (getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{i}") for i in (1, 2, 3))
FALL = "Particles.Velocity + float3(0, 0, -980) * Engine.DeltaTime"
MOVE = "Particles.Position + Particles.Velocity * Engine.DeltaTime"


def look(name, shape, light, fade=0.0, additive=False, grain=0.45, floats=False):
    """What a particle looks like. `shape` gives how solid it is and `light` its color, both as the last line of code. They may use At (0 to 1),
    From (-1 to 1 from the middle), Far (0 in the middle, 1 at the rim), Color, Seconds, Sun (towards it), Eye and Wave (the picture of waves, `grain` times across).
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
    wave = picture(m, "Waves", unreal.load_asset("/Game/Materials/T_WavesShape"), -800, 700, raw=True)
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
drop = look("Drop", "return Alpha * smoothstep(1, 0.55, Far);",
            "float glint = smoothstep(0.45, 0.1, length(From - float2(-0.25, -0.35)));\nreturn float3(0.62, 0.86, 0.90) * 1.1 + float3(1, 0.92, 0.75) * glint * 7;")
foam = look("Foam", "return Alpha * smoothstep(1, 0.4, Far + (Wave.r - 0.5) * 0.7) * saturate(0.22 + 0.95 * Wave.b);", "return float3(0.95, 0.98, 0.97) * 1.4;", grain=1.3, floats=True)
ring = look("Ring", """
    float wide = 0.055 + 0.05 * (1 - Alpha);
    float line_ = exp(-pow((Far - 0.82) / wide, 2)) + 0.45 * exp(-pow((Far - 0.58) / wide, 2));
    return saturate(line_ * Alpha * (0.70 + 0.6 * Wave.b));""", """
    float lit = 0.5 + 0.5 * dot(normalize(From + 0.001), normalize(Sun.xy + 0.001));
    return lerp(float3(0.10, 0.50, 0.55), float3(1.0, 0.96, 0.86) * 2.0, lit);""", grain=1.1, floats=True)
mist = look("Mist", "return Alpha * pow(saturate(1 - Far), 1.4) * (0.45 + 1.1 * Wave.b);",
            "return float3(0.95, 0.97, 0.98) * 1.35 + float3(1, 0.85, 0.62) * 1.5 * pow(saturate(dot(-Eye, Sun)), 4);", fade=45.0)
mote = look("Mote", "return Alpha * smoothstep(1, 0.1, Far);",
            "return float3(1.0, 0.86, 0.58) * Alpha * smoothstep(1, 0.1, Far) * (0.7 + 5 * pow(saturate(dot(-Eye, Sun)), 5));", additive=True)


def turn(reach):
    return f"float3(cos(Particles.Turn), sin(Particles.Turn), 0) * ({reach})"


FLAT = {"Particles.SpriteFacing": "float3(0, 0, 1)", "Particles.SpriteAlignment": "float3(cos(Particles.Turn), sin(Particles.Turn), 0)"}
WHITE = "float4(rand(1.0), rand(1.0), 1, {})"                         # Red and green choose a place in the picture of waves.

system("NS_Splash",
       # A crown of drops, thrown up and out.
       kind("Crown", drop, {"Particles.Turn": "rand(6.2832)", "Particles.Push": "rand(1.0)", "Particles.Lifetime": "0.75 + rand(0.45)",
                            "Particles.Position": turn("8 + 10 * Particles.Push") + " + float3(0, 0, 1)",
                            "Particles.Velocity": turn("70 + 130 * Particles.Push") + " + float3(0, 0, 190 + rand(210.0))",
                            "Particles.SpriteSize": "float2(1, 1.9) * (0.9 + rand(2.3))", "Particles.Color": WHITE.format("0.9")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, 0.9 * saturate(Particles.Position.z / 3 + 1))"},
            burst=110, seconds=0.2, stretched=True, together=True, reach=unreal.Vector(260, 260, 200)),
       # The column that jumps up from the middle a moment later.
       kind("Column", drop, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "0.9 + rand(0.3)", "Particles.Position": turn("rand(5.0)"),
                             "Particles.Velocity": turn("rand(28.0)") + " + float3(0, 0, 260 + rand(180.0))",
                             "Particles.SpriteSize": "float2(1, 1.7) * (1.2 + rand(2.6))", "Particles.Color": WHITE.format("0.9")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, 0.9 * saturate(Particles.Position.z / 3 + 1))"},
            rate=190.0, seconds=0.18, stretched=True, together=True, reach=unreal.Vector(200, 200, 220)),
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
       # Rings, one after the other, wider and fainter.
       kind("Rings", ring, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "2.4", "Particles.Position": "float3(0, 0, 3.4)", "Particles.SpriteSize": "float2(14, 14)",
                            "Particles.Color": WHITE.format("0"), **FLAT},
            {"Particles.SpriteSize": "float2(1, 1) * (14 + 330 * pow(Particles.NormalizedAge, 0.72))",
             "Particles.Color": "float4(Particles.Color.rgb, 0.8 * saturate(Particles.NormalizedAge * 10) * pow(1 - Particles.NormalizedAge, 1.6))"},
            rate=4.5, seconds=1.0, flat=True, together=True, reach=unreal.Vector(260, 260, 60)))

system("NS_Paddle",
       kind("Rings", ring, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "1.7", "Particles.Position": "Engine.Owner.Position + float3(0, 0, 3)", "Particles.SpriteSize": "float2(18, 18)",
                            "Particles.Color": WHITE.format("0"), **FLAT},
            {"Particles.SpriteSize": "float2(1, 1) * (18 + 150 * pow(Particles.NormalizedAge, 0.8))",
             "Particles.Color": "float4(Particles.Color.rgb, 0.6 * saturate(Particles.NormalizedAge * 8) * pow(1 - Particles.NormalizedAge, 1.5))"},
            rate=3.2, seconds=0.0, flat=True, reach=unreal.Vector(250, 250, 60)),
       kind("Foam", foam, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "1.0 + rand(0.8)", "Particles.Position": "Engine.Owner.Position + float3(0, 0, 2.5) + " + turn("6 + rand(10.0)"),
                           "Particles.Velocity": turn("18 + rand(16.0)"), "Particles.SpriteSize": "float2(1, 1) * (12 + rand(12.0))", "Particles.Color": WHITE.format("0"), **FLAT},
            {"Particles.Velocity": "Particles.Velocity * saturate(1 - 1.6 * Engine.DeltaTime)", "Particles.Position": MOVE, "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 14 * Engine.DeltaTime",
             "Particles.Color": "float4(Particles.Color.rgb, 0.7 * saturate(Particles.NormalizedAge * 8) * (1 - Particles.NormalizedAge))"},
            rate=11.0, seconds=0.0, flat=True, reach=unreal.Vector(250, 250, 60)),
       # The paws throw up drops, a few with every stroke.
       kind("Drops", drop, {"Particles.Turn": "rand(6.2832)", "Particles.Lifetime": "0.35 + rand(0.3)", "Particles.Position": "Engine.Owner.Position + " + turn("6 + rand(9.0)"),
                            "Particles.Velocity": turn("20 + rand(55.0)") + " + float3(0, 0, 70 + rand(100.0))", "Particles.SpriteSize": "float2(1, 1.5) * (0.7 + rand(1.1))", "Particles.Color": WHITE.format("0.9")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, 0.9 * (1 - pow(Particles.NormalizedAge, 4)))"},
            rate=34.0, seconds=0.0, stretched=True, reach=unreal.Vector(250, 250, 120)))

# By rocks and the ends of piers. Three metres long, along Y. The waves come every few seconds.
BEAT = "(0.35 + 0.65 * pow(0.5 + 0.5 * sin(Engine.Time * 1.1 + Engine.Owner.Position.y * 0.01), 3))"
system("NS_Spray",
       kind("Mist", mist, {"Particles.Lifetime": "1.8 + rand(1.4)", "Particles.Position": "Engine.Owner.Position + float3(rand(70.0) - 35, rand(320.0) - 160, rand(12.0))",
                           "Particles.Velocity": f"float3(26 + rand(30.0), rand(24.0) - 12, 45 + rand(60.0)) * {BEAT}", "Particles.SpriteSize": "float2(1, 1) * (45 + rand(45.0))",
                           "Particles.Color": WHITE.format("0"), "Particles.Strength": f"0.24 * {BEAT}"},
            {"Particles.Velocity": "Particles.Velocity * saturate(1 - 0.8 * Engine.DeltaTime) + float3(9, 0, -14) * Engine.DeltaTime", "Particles.Position": MOVE,
             "Particles.SpriteSize": "Particles.SpriteSize + float2(1, 1) * 38 * Engine.DeltaTime",
             "Particles.Color": "float4(Particles.Color.rgb, Particles.Strength * saturate(Particles.NormalizedAge * 5) * pow(1 - Particles.NormalizedAge, 1.4))"},
            rate=7.0, seconds=0.0, reach=unreal.Vector(300, 380, 300)),
       kind("Drops", drop, {"Particles.Lifetime": "0.5 + rand(0.4)", "Particles.Position": "Engine.Owner.Position + float3(rand(60.0) - 30, rand(300.0) - 150, 0)",
                            "Particles.Velocity": f"float3(rand(70.0) - 25, rand(60.0) - 30, 110 + rand(170.0)) * {BEAT}", "Particles.SpriteSize": "float2(1, 1.6) * (0.8 + rand(1.6))",
                            "Particles.Color": WHITE.format("0.85")},
            {"Particles.Velocity": FALL, "Particles.Position": MOVE, "Particles.Color": "float4(Particles.Color.rgb, 0.85 * (1 - pow(Particles.NormalizedAge, 3)))"},
            rate=20.0, seconds=0.0, stretched=True, reach=unreal.Vector(300, 380, 300)))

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
