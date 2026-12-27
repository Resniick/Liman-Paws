# Roadmap

Every step ends with passing tests, a commit and a push.

## 0.1: first playable

1. Repository, project rules, music moved into place
2. Unreal project that compiles and packages
3. Event bus, missions and saving
4. Music
5. The cat: movement, behavior, voice
6. Townspeople with mood and trust
7. A corner of the harbor, and the mission *The Harbor Charming Offensive*
8. Menus and settings
9. Release 0.1

## 0.2: a real cat, a reason, and a harbor worth looking at

From what the author said after playing 0.1. See the
[design](superpowers/specs/2026-12-23-look-and-story-design.md).

1. A skinned cat with fur
2. A slow walk and a real gallop
3. Rubbing that touches, petting that stays put
4. Missions with a giver and a purpose
5. The book: missions (Q) and map (M)
6. Detailed people
7. A detailed harbor
8. Release 0.2

## 0.2.1: updates from inside the game

The title offers a newer version, downloads what changed and starts it. See the
[design](superpowers/specs/2026-12-24-updater-design.md).

## 0.2.2: a cat that looks, sounds and jumps like one

From what the author said after playing 0.2.1.

1. A new face, coat and whiskers
2. Meows computed from how a cat makes them, several of each kind
3. A slower sprint in leaps
4. Jumps that are prepared, and as high as what is ahead
5. Stopping at the water's edge

After playing that:

6. A tail that hangs low and sways, and goes up to greet someone
7. Standing still at the water's edge however the cat comes to it
8. Longer and higher jumps, also down onto boats and back, with the boats moored closer
9. Eyelids: half closed while purring, with slow blinks

And after playing that:

10. Everything in the town is as solid as it looks: benches in boats, shelves, awnings, lamps
11. Balancing: on a rail, the back of a bench or a bollard the paws go where there is something to stand on
12. A brisk walk between walking and sprinting
13. Clothes that give way to the cat, and a cat that keeps its head, tail and paws out of people
14. Stopping at every edge, not only above water, and jumping down from it

## 0.2.3: sun, sea and color

The harbor looked dull and flat. What it is meant to look like now, with all numbers, is in [VISUAL_STYLE.md](../VISUAL_STYLE.md).

1. A sea with a swell, ripples, sparks of sun and foam, and a splash when the cat falls in
2. Glazed, polished, painted and wet surfaces that mirror the sun, the sky and each other
3. Sunlight through leaves, petals and awnings, and rays through dust
4. Capes of limestone, uneven paving, palms, olive trees, parasols, and plants on the hills and along the walls
5. Warmer light, richer colors, and lamps that glow
6. More of everything: calm houses and stone in golden light, clouds that drift, umbrellas over the bazaar, the sun blazing in the sea, and now
   and then a wave that bursts over the quay in single drops

## 0.3: up and about

1. Climbing: plants on walls and the old plane tree, up to two roofs and down again
2. *Bazaar Bandit & Pest Control* and *Territorial Dispute*. See the [design](superpowers/specs/2026-12-26-mice-and-rival-design.md).
   Done

## After that

- Life in the square, both asked for by the author:
  - **The ice cream seller.** A traditional Turkish dondurma seller at the ice cream cart, who teases his customers: he holds out the cone on
    his long paddle, and it is gone again when they reach for it. A customer stands there, and he is in the middle of playing with them.
  - **Chess with the old man.** A small table with a chess board and a chair on each side. An old Turkish man sits on one of them, and the cat
    can take the other and play a whole game against him. The rules and the opponent are a chess engine of our own, with no outside code. He
    thinks ahead, and judges positions with a small neural network that we train ourselves on games it plays against itself. He is pretty
    good, at least about 1500. Each version has to beat the one before it over many games, and the author plays him in the game to judge how
    strong he really is.
- Swimming, and *Deep Turquoise*
  Once the cat can swim, also asked for by the author on 2026-12-26:
  - **The lighthouse** can be entered and climbed. Today it only stands far off.
  - **An island** to swim to.
  - **A tiny boat** that the cat can ride.
- Gliding, and *Cliffside Aviator*
- The full town, asked for by the author on 2026-12-26:
  - **A beach** with people sunbathing.
  - **Seagulls.**
  - **A wood** where the cat walks among the trees.
  - **A little river** that runs down to the sea.
  - **A mountain** with a path up it. At the top a secret viewpoint and a secret hang glider, with a mission to fly down from there.
  - **A tram** through the town that the cat can ride, to another part of town and to the beach.
  - **A secret way into the mountain.** Inside, a cats' nightclub: other cats, a cat DJ, nightclub lights and rave music for cats. The music
    is our own, like all music here.
  - **A house the cat can get into**, at least one, for instance through a window that someone forgot to close.
  - **A highway** outside the town with cars driving on it. The cat can take over a car and drive it to a nearby city. The car radio plays pop music, our own.
- Release 1.0

All of the above is built and is version 1.0. Its release is published once the author has played it.

After playing it, the author asked on 2026-12-27 for ten things to be better. See the [design](superpowers/specs/2026-12-27-a-land-without-edges-design.md).
All ten are built:

1. A beach with dunes, beach grass and paw prints
2. Swimming under water, and a more graceful cat on top of it
3. A tram to hop on and off
4. A wood with trees, undergrowth and animals
5. The other city as a business district
6. Land that goes on to the horizon instead of a board with edges
7. Tram stops, and a tram line over the bay into the city
8. A throttle and a wheel for the car and the boat
9. A long road with traffic, which leaves the map through tunnels
10. A hang glider that takes off with a run and a jump, and lands softly
