# A land without edges: design

The author played version 1.0 and listed ten things on 2026-12-27. Pictures from the game itself (`LimanScreen.Look`) showed why:
the land outside the old town is a set of loose hills beside flat blocks, with black nothing between them.

## One land

All land and sea floor outside the old town is one shape, given by one function of x and y in `Tools/blender/town_terrain.py`.
There are no seams, because there are no pieces that have to meet. The old town keeps its blocks and paving and stands on it.

- The coast runs along the quay, bends inland north of the town into a bay, and comes back out at the city.
- High ground closes the land in: ridges too steep to climb, and beyond them mountains to the horizon. No invisible walls where one walks.
- `Tools/liman_layout.py` holds the lines of the road and the tram, the bay, the city's streets. Blender and Unreal both read it,
  so the ground is level where a road runs, and rails lie on the ground.
- What the ground wears comes from the vertex colors: grass, forest floor, sand, bare earth. Steep places are rock.

## The ten things

1. **Beach.** Dunes, hollows and a berm to walk over, marram grass, shells, driftwood, a sandcastle, a bar. The cat leaves paw prints,
   which fade after two minutes. Prints are instances of one flat mesh, placed where the pose puts a paw down.
2. **Swimming.** On the surface the body lies long, the paws paddle under it and the tail trails. Under water the cat swims where the
   player looks, with long strokes, and rolls into its turns. Stalk goes down, jump goes up. 30 seconds of breath.
3. **The tram** is a floor one walks on, and carries whatever stands on it. No button. It rings and brakes for whoever is on the rails.
4. **The wood.** Hills, a hollow with a pond, pines, oaks and undergrowth, tall grass, and animals: rabbits, deer, a fox, hedgehogs,
   tortoises, squirrels, butterflies. They have business of their own and keep their distance.
5. **The city** is a business district by the bay: glass towers of several kinds round a plaza, with streets, a promenade and trees.
6. **Edges**: see above.
7. **Stops** with a platform at the height of the tram's floor, a glass and iron shelter, a bench, a clock and a sign. The line runs along the bay
   to the city.
8. **Driving.** W is the throttle, S brakes and then reverses, A and D turn the wheel, and the wheel turns the car only while it rolls. The same
   for the boat, with its rudder. The camera swings round with it.
9. **The road** is twice as long: out of a tunnel in the south, behind the wood and the mountain, on a viaduct over the bay, through the city and
   into a tunnel in the north. The two tunnels are the same inside, so whoever drives into one comes out of the other. Cars, trucks and mopeds
   drive both ways, keep their distance and brake for cats.
10. **The glider.** The button puts it on. The cat then runs with it, and a running jump takes off, from any ground. Near the ground it flares by
    itself, touches down at a run and is still worn. The button takes it off.

## Rules kept

Only features built into Unreal, assets made by our own scripts, no game over, one component per ability, tests first for rules.
