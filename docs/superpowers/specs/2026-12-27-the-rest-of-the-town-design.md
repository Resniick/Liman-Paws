# Liman Paws 1.0: the rest of the town

Date: 2026-12-27. Status: the author asked for every remaining roadmap feature in one go, without questions, to be
tried out afterwards. So every choice below that goes beyond the [first design](2026-12-23-liman-paws-design.md) and the
[roadmap](../../roadmap.md) is **(my call)**; change any of them.

## Where things are

X points inland, Y along the shore, in meters here.

| Place | Where | How the cat gets there |
|---|---|---|
| The harbor town | x -15..60, y -60..60 | As before |
| The river | Along y -65, from the mountain to the sea | Over the footbridge, or through the shallows |
| The beach | x -15..25, y -110..-68 | Over the footbridge, or by tram |
| The wood | x 62..95, y -60..20 | Through the gap in the back row of houses |
| The upper quarter | x 62..95, y 20..60 | Through the same gap, or by tram |
| The mountain | Around x 125, y 35, 24 m high | The path up from the upper quarter |
| The nightclub | Inside the mountain | A crack in the rock behind the bushes |
| The island and lighthouse | Around x -95, y -40 | Swimming, or the tiny boat |
| The highway | x 165, along y | By car, from the upper quarter |
| The nearby city | y 250..320 | Up the highway |

## Ice cream seller

A dondurma seller stands at the ice cream cart with a long paddle, and a customer before him. He holds out the cone,
and it is gone again when the customer reaches for it, three or four times, and then they get it. The cat can join in:
interact, and he plays the same game with it. Swiping at the right moment catches the cone, which wins a lick.

## Chess with the old man

A table in the tea garden, two chairs, an old man on one. The cat takes the other and plays a whole game on a board
drawn over the screen. The engine is our own C++: move generation, alpha-beta search with quiescence, and a small neural
network that judges positions, trained by `Tools/chess` on games the engine plays against itself. A new version of the
network is kept only if it beats the previous one over many games.

## Swimming and *Deep Turquoise*

Water no longer puts the cat back on shore. It swims (250 cm/s), dives with the stalk button, comes up with jump, and
holds its breath for 20 s. Jump at the surface beside something low climbs out. Fish (sea bream) swim near the pier and
the island; touching or swiping one catches it. The mission asks for three.

## Rides

One way of riding for boat, tram and car: interact to get on, interact to get off where there is somewhere to stand.

- **Tiny boat:** moored at the pier, steered with the move keys.
- **Tram:** runs by itself between the Square, the Upper Quarter and the Beach, and waits at each stop.
- **Car:** parked by the highway. Arcade driving. The radio plays pop music while the cat is in it.

## Gliding and *Cliffside Aviator*

The hang glider hangs at the secret viewpoint on the mountain's top. The cat takes it, and jumps off. Speeds and turn
rate are those of the first design. Warm air (updrafts) lifts it. Five feathers float along the way; the mission asks
for all five. Landing or touching water puts the glider back.

## The rest

- **Beach:** sunbathers on towels, parasols. **Seagulls** that walk about and take off when the cat comes near.
- **House:** in the upper quarter, with a window left open above a crate. Inside: a room with a bed, a table and a rug.
- **Nightclub:** other cats dancing, a cat DJ, colored lights in time with rave music that is ours.

## Music

The rave and pop tracks are computed by `Tools/make_music.py`: our own notes and sounds, no samples.

## Not in scope

A second town with people and missions (the city is a place to drive to and look at), traffic that the car collides
with in detail, and weather.

## Release

Version 1.0 is built and zipped. It is **not** published on GitHub until the author has played it, because copies that
people already have offer every published release **(my call)**.
