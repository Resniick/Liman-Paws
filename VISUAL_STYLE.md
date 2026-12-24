# Visual style

A warm afternoon in a small harbor on the Mediterranean, just after someone has washed the street. Sunlight is golden, shade is
turquoise, the sea glitters, and everything smooth mirrors something.

This page lists the values behind that, and where each one is set. Everything is made by scripts in this repository from
formulas, with Unreal Engine 5.9 and Blender: no picture, model or effect comes from anywhere else. Change a value in its
script and run the script again (see [Making assets from scripts](docs/editor-tools.md)); changes made by hand in the editor
are lost.

| What | Set in |
|---|---|
| Waves | `Tools/liman_waves.py` |
| Materials | `Tools/import_town.py`, `Tools/make_trinket.py`, `Tools/import_people.py` |
| Particles | `Tools/make_particles.py` |
| Shapes and noise | `Tools/blender/town_land.py`, `town_houses.py`, `town_things.py`, `make_textures.py`, `make_leaves.py` |
| Light, fog, plants, color grading | `Tools/build_harbor.py` |
| What each graphics quality leaves out | `Config/DefaultScalability.ini` |

Lengths are in cm, colors are linear (red, green, blue).

## 1. Water

`M_Sea` is Unreal's Single Layer Water on a mesh of our own, `SM_Sea`. Its corners stand 50 cm apart in the harbor and spread out
towards the horizon.

**Swell.** Five Gerstner waves really move the surface. Foam and ripples use the same formula, so they ride on it.

| Direction | Length | Height above the middle | Steepness |
|---|---|---|---|
| 8° | 1900 | 9.0 | 0.55 |
| -24° | 1180 | 6.5 | 0.60 |
| 37° | 730 | 4.6 | 0.65 |
| -52° | 430 | 3.0 | 0.70 |
| 71° | 250 | 1.7 | 0.70 |

Heights are multiplied by 0.62 at the quay, rising to 1.7 ninety meters out. Each wave runs as fast as real water does:
√(9.81 m/s² × wave number).

**Ripples.** Four layers of normals, 1200, 430, 5300 and 150 cm wide, drift in four directions. Strength `Ripple` 0.85. A ripple
too steep to mirror the sky is tilted back: a mirrored ray always points up by at least 0.03 + 0.55 × the upward part of the
direction to the eye. Without that, the sea mirrors its own bottom in brown patches.

| Value | Number |
|---|---|
| Roughness | 0.02 close by to 0.08 at 300 m; foam 0.75 |
| Specular | 0.42 seen from above to 1.0 at a slant (Schlick, power 5) |
| Sparks of sun, `Glitter` | 24, exponent 900 close by to 260 at 120 m, color (1.0, 0.88, 0.66) |
| Absorption per cm | (0.0062, 0.00115, 0.00080) |
| Scattering per cm | (0.00013, 0.00074, 0.00080), × (1 + 1.9 in thin crests against the sun + 0.9 in shafts + 14 in foam) |
| Phase | 0.25 |

**Foam** gathers where the water is less than 18 to 46 cm deep, and within 20 to 58 cm of anything solid (from the global distance
field), both swelling and shrinking with the swash. Bands run outward up to 120 cm from walls, posts, hulls and rocks. Sharp crests
foam from about 17 m off the quay, more the further out.

## 2. Particles

Niagara systems in `/Game/Effects`, written as a few lines of shader code each.

| System | When | What |
|---|---|---|
| `NS_Splash` | The cat falls into the sea | A crown of 110 drops, a column that jumps up from the middle, 14 puffs of mist, 18 patches of foam, and rings that widen to 344 cm |
| `NS_Paddle` | While it paddles | 3.2 rings, 11 patches of foam and 34 drops a second, following the cat |
| `NS_Spray` | Always, in nine places by rocks, wall and pier | 7 puffs of mist and 20 drops a second, stronger with every wave |
| `NS_Motes` | Always, in eleven places in alleys, bazaar, square and tea garden | 26 motes of dust and pollen a second, that flare up against the sun |

A splash grows with the fall: 0.55 of its size when slipping in, 1.0 at 450 cm/s, at most 1.5.

## 3. Surfaces in the sun

Roughness, from the smoothest to the roughest place on each surface:

| Surface | Roughness | |
|---|---|---|
| Limewashed plaster | 0.75–0.88 | bumps × 1.35, specular 0.3 |
| Painted wood: boats, doors, shutters, stalls | 0.30–0.50 | bare wood where the paint is gone |
| Glazed roof tiles | 0.09–0.20 | 0.72 where lichen has eaten the glaze |
| Patterned wall tiles | 0.08–0.70 | glaze to joints |
| Tea glasses, the tea in them, water in the fountain | 0.05 | |
| Windows of houses | 0.05 | specular 0.75 |
| Brass | 0.16 | metal |
| Enamel | 0.14 | |
| Railings and lamp posts | 0.32–0.80 | paint to rust |
| Bare planks | 0.42–0.62 | |
| Cut stone | 0.42–0.72 | |
| Paving on the quay, cobbles in the lane and on the terrace | 0.34–0.92 | polished tops to joints |
| Cobbled floors of the shops | 0.30–0.86 | |
| Limestone | 0.62–0.85 | |
| Fruit | 0.30 | |

**Wet** stone and wood: roughness 0.10–0.25, and color × 0.52 (paving × 0.50). It is wet up to about 45 cm above the sea, where spray
lands on planks, boulders and the rim of the quay, and in puddles where the street was washed.

**Lumen** does all reflections and indirect light. Final gather, scene lighting and reflections are at quality 1.0, reflections are
traced up to roughness 0.42, and indirect light is × 1.9.

## 4. Light through thin things

| What | Shading | Light that comes through |
|---|---|---|
| Leaves: plane, olive, palm, vine | Two-sided foliage | color × (1.05, 1.15, 0.40) × thinness × 1.15 |
| Petals: bougainvillea, oleander | Two-sided foliage | color × (1.55, 1.05, 1.25) × thinness × 1.15 |
| Awnings, parasols, flags, washing | Two-sided foliage (`M_TownCloth`) | color × (1.0, 0.86, 0.66) × 0.75 |
| Shallow water | Single Layer Water | the scattering in section 1 |
| Skin | Subsurface profile | spreads 0.3 cm; color × 0.80 saturation × (0.94, 0.97, 1.04), so that faces do not turn orange in this sun |

Leaves have roughness 0.48 and specular 0.32.

## 5. Noise

Noise bends the ground out of shape in Blender, so shadows, paws and foam all follow it.

| What | How much |
|---|---|
| Paving and cobbles | sunk and risen by up to 1.8 cm, over 620 and 170 cm. The cat walks on exactly what one sees |
| Capes at both ends of town | noise of 3600, 1300 and 330 cm; ledges every 118 to 158 cm; the rock leans in and out by up to about 40 cm |
| Seabed | a shelf falling from 175 to 380 cm, waves of 46 and 16 cm, ledges of 34 to 76 cm, ripples in the sand of 3 cm |
| Limestone | layered ledges, and cracks of which most close again |

Two nets of light, 430 and 330 cm wide, slide over the seabed: color × (0.80 + 1.3 × net).

## 6. Shapes

Everything is built from formulas. New in this pass: cut corner stones and lintels on the houses, parasols on eight ribs, two capes of
limestone, date palms and olive trees, and uneven paving. Curved roof tiles, ledges, shutters, balconies, tables and the
gaps between the planks of the pier were there before.

## 7. Plants

Instanced meshes (`AGreenery`). No two have the same turn, size or color: size ± 8 % sideways and ± 15 % in height on top of the range
below, any direction, tilted up to 4° (what hangs over a rail faces away from its wall).

| Plants | How many | Size | Hue ± | Brightness ± |
|---|---|---|---|---|
| Olive trees on the capes | 48 | 0.75–1.35 | 0.14 | 0.16 |
| Oleander on the capes | 277 | 0.6–1.5 | 0.20 | 0.20 |
| Grass on the capes | 1011 | 0.7–1.7 | 0.18 | 0.22 |
| Olive trees on the hills | 1064 | 0.7–1.7 | 0.14 | 0.16, and 0.32 darker |
| Bushes on the hills | 351 | 1.4–2.8 | 0.20 | 0.20, and 0.20 darker |
| Grass in town | 244 | 0.45–1.05 | 0.18 | 0.20 |
| Oleander in town | 24 | 0.62–0.98 | 0.12 | 0.12 |
| Bougainvillea over balconies and the terrace wall | 22 | 0.82–1.35 | 0.10 | 0.12 |

Seven palms and five more olive trees in town stand by themselves. Plants on the hills cast no shadow, and are darker to make up for it. Beyond
30 m leaves stand still.

## 8. Sun, sky and haze

| Value | Number |
|---|---|
| Sun | 10.5 lux, 5400 K, color (1.0, 0.975, 0.93), pitch -28°, yaw 44°, 0.6° wide |
| Sun in the haze (volumetric scattering) | 4.0 |
| Sky atmosphere | luminance × (1.15, 1.35, 1.65), Mie scattering 0.0022 |
| Sky light | captured in real time, 2.1, in the haze 0.6 |
| Height fog | density 0.006, falloff 0.1 |
| Volumetric fog | on, extinction × 1.2, color (255, 243, 224), scattering distribution 0.65, up to 70 m |

**Rays** need dust to be seen. Five balls of it (local fog volumes) hang where the sun comes in at an angle. Extinction is per meter:

| Where | Radius | Extinction |
|---|---|---|
| Two alleys to the sea | 4.25 m | 0.055 |
| The bazaar | 6.5 m | 0.022 |
| Under the plane tree | 7.5 m | 0.026 |
| The tea garden | 5 m | 0.010 |

They need `height_fog_extinction` as well (8.0, falloff 1.0): Unreal multiplies the ball with a layer of fog, and without a layer
nothing shows. Under water the rays are part of the sea's material: shafts that lean away from the sun.

## 9. Things that glow

| What | Strength |
|---|---|
| Bulbs, lanterns, strings of lights | color × 7.0 |
| Lamps in the shops | 3.4 candela, color (255, 211, 155), reaching 420 cm |
| Window panes that catch the sun | 16, exponent 220, color (1.0, 0.80, 0.52) |
| Rooms with a lamp on | 0.35, in 28 % of the windows |
| Tea against the light | color × 0.45 |
| Trinkets | color × 1.6 and a blue rim (0.25, 0.65, 1.0) × 2.2, swelling every 3 seconds |

## 10. Bloom and color

One post-process volume without bounds.

| Value | Number |
|---|---|
| Saturation | 1.16 |
| Contrast | 1.06 |
| Highlights | × (1.04, 1.01, 0.96), gold |
| Shadows | × (0.94, 1.03, 1.08), turquoise |
| Bloom | 0.32, from brightness 1.6 |
| Exposure | histogram, between EV100 0.1 and 0.8, bias 0, 2.5 up and 1.2 down |
| Local exposure | shadows 0.66, highlights 0.85 |
| Vignette | 0.2 |
| Motion blur | none |

## How fast it is

On an RTX 2060 (6 GB) at 2560 x 1440, in five places, in pictures a second:

| Quality | Before | With all of this |
|---|---|---|
| 0, low | 77–83 | 71–76 |
| 1, medium | 65–70 | 65–66 |
| 2, high (what this card gets) | 63–64 | 62–64 |
| 3, highest | 49–53 | 46–50 |

Qualities 1 to 3 draw the world smaller when the card cannot keep up, down to 42 %. What paid for the new things at quality 2:

- 48 looks into each cloud instead of 128 (more than 1 ms)
- The cat's fur, hair by hair, is left out of Lumen's reflections of what is outside the picture (2.5 ms)

Low and medium quality have no volumetric fog, as is Unreal's default, so the sun draws no rays there.
