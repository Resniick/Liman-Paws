# Visual style

A harbor on the Mediterranean late on a clear afternoon. Walls and streets are calm: lime wash and stone. The color comes from the light, low and
golden, and from small things: umbrellas, flowers, shutters, doors, awnings, rugs and boats. The sea is quiet, with the sun blazing in it, and only
now and then a wave bursts over the quay. Everything is something that paint, cloth, stone or a plant could really be. And nothing repeats: no
two stones, waves, walls or petals are alike, and all of it is worn.

This page lists the values behind that, and where each one is set. Everything is made by scripts in this repository from
formulas, with Unreal Engine 5.9 and Blender: no picture, model or effect comes from anywhere else. Change a value in its
script and run the script again (see [Making assets from scripts](docs/editor-tools.md)); changes made by hand in the editor
are lost.

| What | Set in |
|---|---|
| Waves | `Tools/liman_waves.py` |
| Materials | `Tools/import_town.py`, `Tools/make_trinket.py`, `Tools/import_people.py` |
| Particles | `Tools/make_particles.py` |
| The table of colors for the finished picture | `Tools/blender/make_vivid.py` |
| Shapes and noise | `Tools/blender/town_land.py`, `town_houses.py`, `town_things.py`, `make_textures.py`, `make_leaves.py` |
| Colors of the houses, light, fog, plants, color grading | `Tools/build_harbor.py` |
| What each graphics quality leaves out | `Config/DefaultScalability.ini` |

Lengths are in cm, colors are linear (red, green, blue).

## 1. Water

`M_Sea` is Unreal's Single Layer Water on a mesh of our own, `SM_Sea`. Its corners stand 36 cm apart in the harbor and spread out
towards the horizon.

**Swell.** Six Gerstner waves really move the surface. Foam, ripples and the drops at the quay use the same formula.

| Direction | Length | Height above the middle | Steepness |
|---|---|---|---|
| 8° | 2100 | 15.0 | 0.80 |
| -24° | 1250 | 11.0 | 0.80 |
| 37° | 760 | 7.5 | 0.82 |
| -52° | 440 | 4.6 | 0.82 |
| 71° | 270 | 2.8 | 0.80 |
| -14° | 175 | 1.7 | 0.75 |

Heights are multiplied by 0.48 at the quay, rising to 1.05 ninety meters out. Above 42 cm a crest is pressed down to 0.3 of what is
over. Each wave runs as fast as real water does: √(9.81 m/s² × wave number).

**No two waves are alike.** Each of the six comes in groups (its height swells and fades by ± 62 % along its way), is only a few waves
wide (± 42 % sideways), and its crests are bent. Around the five moored boats the sea is calm, at 0.13 of its height, because their
boards are just above the water.

**Ripples.** Four layers of normals, 1200, 430, 5300 and 150 cm wide, drift in four directions. Strength `Ripple` 0.72, × 0.55 to 1.45
in gusts. A ripple too steep to mirror the sky is tilted back: a mirrored ray always points up by at least 0.03 + 0.55 × the upward
part of the direction to the eye. Without that, the sea mirrors its own bottom in brown patches.

| Value | Number |
|---|---|
| Roughness | 0.02 close by to 0.08 at 300 m; foam 0.75 |
| Specular | 0.36 seen from above to 0.105 at a slant, where it would otherwise mirror pale haze |
| Absorption per cm | (0.0080, 0.00075, 0.00050) by the quay to (0.0085, 0.0026, 0.00060) from 80 m out: turquoise, then cobalt |
| Scattering per cm | (0.00006, 0.00150, 0.00142) to (0.00005, 0.00105, 0.00230), × (1 + 2.6 in thin crests against the sun + 0.9 in shafts), + 9 × in foam |
| Phase | 0.25 |

**The sun in the sea.** A road of light runs from the horizon to one's feet. It has three parts:

| Part | Number |
|---|---|
| Gold at the edges, `Sheen` | 1.9 × (1.0, 0.50, 0.08) |
| White-hot in the middle | 5 × (1.0, 0.86, 0.55), power 8 |
| Single sparks, `Glitter` | 220 × (1.0, 0.86, 0.55). Each sits in a cell of its own, 4.6 cm wide close by, and twinkles. More than a quarter are stars with four points |

Light can only be added, and gold on turquoise adds up to white. So inside the road the water itself is dark, at 0.16 of its
scattering. The sun counts as lower than it stands (`Lower` 0.66), or its road would not reach the horizon.

**Foam** is a net of bubbles with holes (`T_Foam`), pulled along by the ripples. It gathers where the water is less than 24 to 62 cm
deep and within 26 to 95 cm of anything solid (from the global distance field), both swelling and shrinking with the swash. Bands run
outward up to 190 cm from walls, posts, hulls and rocks. Sharp crests tear open into foam everywhere, and leave some behind.

**What swims** lies in the water rather than on it. The cat and the boat ride the same swell (`LimanSwell` in C++ has the same numbers as
`Tools/liman_waves.py`, and a test compares them). Water this clear hides nothing at a hand's depth, so whatever is just under the surface
away from any shore gets a turquoise veil, up to 0.78 at 17 cm, and a line of foam 2 cm wide where it breaks the surface.

**Under water** (`M_UnderWater`, a post-process material on the cat's camera): red fades first (0.0034 per cm, against 0.00085 for green and
0.00068 for blue) towards turquoise above and deep blue below. Rays of light hang from the surface, everything sways by 0.2 % of the picture,
and looking up steeper than about 40° one sees the sky through a round window. Past its rim the surface is a mirror. On the sand grow
meadows of sea grass, painted and planted by one formula.

## 2. Particles

Niagara systems in `/Game/Effects`, written as a few lines of shader code each.

| System | When | What |
|---|---|---|
| `NS_Splash` | The cat falls into the sea | A crown of 420 drops, 22 torn sheets of water, a column of some 75 drops from the middle, 14 puffs of mist, 18 patches of foam, and rings that widen to 344 cm |
| `NS_Paddle` | While it paddles | 3.2 rings, 11 patches of foam and 75 drops a second, following the cat |
| `NS_Spray` | When a wave hits, in 37 places along the quay, the posts of the pier, rocks and capes | Up to 1300 drops, 75 sheets and 14 puffs of mist a second in every four meters of wall |
| `NS_Petals` | Always, by each bougainvillea on a wall | 7 tumbling petals a second, in pinks, reds and oranges |
| `NS_Motes` | Always, in eleven places in alleys, bazaar, square and tea garden | 26 motes of dust and pollen a second, that flare up against the sun |

**A drop** is a small lens, 0.9 to 3.8 cm wide. It shows the world upside down, sky below and sea above, with a dark rim and the sun in
it as a white point.

**A wave hits** when its crest stands at the wall, worked out by the same formula as the water: from 0.90 to 1.18 of the height that
all waves have together. Only the highest do: each place is hit about every 25 seconds, and half the time nothing splashes anywhere. Drops leave at 200 to 850 cm/s, so the wildest rise more than 3 m. Drops are only made within 26 m of the eye, sheets
and mist within 60 m, petals within 45 m.

A splash grows with the fall: 0.55 of its size when slipping in, 1.0 at 450 cm/s, at most 1.5.

## 3. Surfaces in the sun

### Color

**Houses** are lime washed in white, cream, sand, pale ochre and faded terracotta, as lime and earth give. On about half of them the lowest meter is
darker, to hide the dirt of the street. Shutters with flower boxes and doors are blue, sea green, green, brick red or yellow. All are chosen in
`build_harbor.py` (`FRONT`, `FRONT2`, `BACK`). A row of glazed tiles runs under the band of stone. Nothing glows by itself except lamps.

**The street is stone from the hills behind the town.** The material knows the middle of every stone, so each has one color: sand, cream, warm grey,
grey, honey or brown, mixed at 0.72 with plain limestone. On the terrace, rings of dark and pale stone lie around the fountain, and one dark ring
around the plane tree. Some stones are stained, and moss grows in the joints where few people walk.

The stairs and the rim of the quay are limestone. Every step is laid of stones that differ in shade, depth and height and in how worn their edges are, and
about one in eight is a darker replacement. Pots of geraniums stand along the sides. The cliffs lie in layers of cream, sand and pale rose.

### Nothing is the same twice

| What | How it differs |
|---|---|
| Every paving stone | brightness ± 28 %, hue ± 4 %, tilt up to 4°, its own shine, cracks and chips; 28 % are plain limestone and 5 % replaced with a darker stone |
| Every wall | faded and stained by the place, lines that waver, 12 % of its patches mended in a fresher tone, streaks under the eaves, field stones where the plaster has gone |
| Every board | painted by hand: ± 9 % in brightness, dirt where the paint ends |
| Umbrellas | two of eight colors, any turn, tilted up to 13°, on wires that sag |

### Shine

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

Everything is built from formulas. Over the bazaar hang about 215 umbrellas on eight ribs each, and eleven rows of lamps made of
colored glass, on wires from the houses to posts on the terrace. Houses have cut corner stones, lintels, glazed tiles, ledges, shutters and
balconies, and curved tiles on the roof. There are parasols, date palms, olive trees, two capes of layered limestone, and gaps between the
planks of the pier.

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
| Bougainvillea over balconies and the terrace wall | 25 | 0.82–1.35 | 0.10 | 0.12 |

Bougainvillea has petals in six colors, from coral to violet, and oleander on the capes in three.

**The country** outside the towns is one land of 100 tiles, 28 x 36 m to 260 m wide, with one material (`M_Land`): meadow, forest floor, sand and
earth, by what is painted on its corners, and limestone in layers wherever it is steep. Where two of them meet, whatever stands up most comes
through. Trees stand in groups with clearings: 305 stone pines, 719 red pines, 203 oaks, 134 cypresses and 107 olive trees. Everything smaller
than a bush grows around the camera (`AUndergrowth`): 11 kinds, by the ground they need, the same plant in the same place every time.

Dunes are 1 to 4 m high, with ripples 3 cm wide between tufts of beach grass. Paws leave prints that last two and a half minutes, or five seconds
where waves reach.

Seven palms and five more olive trees in town stand by themselves. Plants on the hills cast no shadow, and are darker to make up for it. Beyond
30 m leaves stand still.

## 8. Sun, sky and haze

| Value | Number |
|---|---|
| Sun | 13.0 lux, 5100 K, color (1.0, 0.975, 0.93), pitch -21°, yaw 22°, 0.6° wide. It stands over the sea, so that its reflection points at the town |
| Sun in the haze (volumetric scattering) | 4.0 |
| Sky atmosphere | luminance × (1.0, 1.2, 1.65), Mie scattering 0.0022 |
| Sky light | captured in real time without clouds, 2.1, in the haze 0.6, color (1.0, 0.91, 0.76) so that faces in the shade are not purple |
| Height fog | density 0.003, falloff 0.1, none beyond 2.5 km, so the horizon is sharp |
| Volumetric fog | on, extinction × 1.2, color (255, 243, 224), scattering distribution 0.65, up to 70 m |

**Clouds** drift in two layers. The low ones are Unreal's volumetric clouds (`MI_Clouds`), 5 to 14 km up: coverage -0.10, density 0.014, wind 2.6, and a
third layer of noise for finer edges. High above them hang ice clouds drawn out by the wind (`M_HighClouds`): five layers of noise, stretched
almost 5 : 1, at most 0.55 solid, on a dome of 3 km. They are brighter towards the sun.

**Rays** need dust to be seen. Five balls of it (local fog volumes) hang where the sun comes in at an angle. Extinction is per meter:

| Where | Radius | Extinction |
|---|---|---|
| Two alleys to the sea | 4.25 m | 0.018 |
| The bazaar | 6.5 m | 0.016 |
| Under the plane tree | 7.5 m | 0.026 |
| The tea garden | 5 m | 0.006 |

They need `height_fog_extinction` as well (8.0, falloff 1.0): Unreal multiplies the ball with a layer of fog, and without a layer
nothing shows. Under water the rays are part of the sea's material: shafts that lean away from the sun.

## 9. Things that glow

| What | Strength |
|---|---|
| Bulbs, lanterns, strings of lights, lamps of colored glass | color × 7.0 |
| Lamps in the shops | 3.4 candela, color (255, 211, 155), reaching 420 cm |
| Window panes that catch the sun | 16, exponent 220, color (1.0, 0.80, 0.52) |
| Rooms with a lamp on | 0.35, in 28 % of the windows |
| Tea against the light | color × 0.45 |
| Trinkets | color × 1.6 and a blue rim (0.25, 0.65, 1.0) × 2.2, swelling every 3 seconds |

## 10. Bloom and color

One post-process volume without bounds.

| Value | Number |
|---|---|
| Saturation | 1.08, and the table of colors below |
| Contrast | 1.07 |
| Highlights | × (1.02, 1.00, 0.99), a touch of gold |
| Shadows | × (0.94, 1.03, 1.08), turquoise |
| Bloom | 0.42, from brightness 1.9 |
| Exposure | histogram, between EV100 0.1 and 0.8, bias 0, 2.5 up and 1.2 down |
| Local exposure | shadows 0.66, highlights 0.85 |
| Vignette | 0.2 |
| Motion blur | none |

**A table of colors** (`T_Vivid`, 16 × 16 × 16) comes last. Unreal turns bright colors pale, as film does; the table gives them their color
back, up to 0.75 × what is missing. It is mixed in at 0.25. The more color there is already, the more it adds. White walls and clouds stay white, and skin gets 0.45 of
it. It costs nothing while playing.

## How fast it is

On an RTX 2060 (6 GB) at 2560 x 1440, in five places, in pictures a second:

| Quality | 0.2.2 | With all of this |
|---|---|---|
| 0, low | 77–83 | 65–70 |
| 1, medium | 65–70 | 65–66 |
| 2, high (what this card gets) | 63–64 | 62–67 |
| 3, highest | 49–53 | 43–48 |

Qualities 1 to 3 draw the world smaller when the card cannot keep up, down to 42 %. What paid for the new things at quality 2:

- 48 looks into each cloud instead of 128 (more than 1 ms)
- The cat's fur, hair by hair, is left out of Lumen's reflections of what is outside the picture (2.5 ms)
- Clouds are left out of the sky that things mirror (0.6 ms). The sea is bluer for it
- Umbrellas sway, but their shadows do not

Low and medium quality have no volumetric fog, as is Unreal's default, so the sun draws no rays there.

On 28 December 2026, with the bay, the city, the traffic and the wood, at quality 2. The computer was slower that evening, so version 1.0 was measured
again right before:

| Place | 1.0 | With the new land |
|---|---|---|
| The start, quay, bazaar, square, pier | 51, 47, 49, 49, 49 | 52, 48, 50, 50, 50 |
| The beach, wood, city, avenue | | 52, 52, 57, 60 |

Trees sway, but their shadows do not. That is what took the wood from 44 to 52. To find out what something costs, `LimanScreen.Look` reads `hide`, `cmd`
and `speed` lines from `Saved/look.txt`.
