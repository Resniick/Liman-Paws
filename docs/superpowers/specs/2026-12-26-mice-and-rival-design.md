# Liman Paws 0.3: mice and a rival

Date: 2026-12-26. Status: started on the author's request for the next feature. Every choice below that goes beyond the
[first design](2026-12-23-liman-paws-design.md) is **(my call)**; change any of them.

## Intent

The second half of 0.3: *Bazaar Bandit & Pest Control* and *Territorial Dispute*. Hunting and standing your ground are
things a cat does, and a mission needs each of them.

## Order (my call)

1. Mice, and *Bazaar Bandit* with 4 of them
2. The guard dog
3. The rival cat, and *Territorial Dispute*

## Mice

- A mouse potters between its burrows. It notices the cat by sight and by ear, a little at a time. When it has noticed
  enough it bolts for the nearest burrow, and comes out again later.
- Creeping up from behind works. Walking or running up does not.
- It is caught when the cat lands on it or swipes it. It does not die: it is let go and runs home **(my call)**.
- Catching one sends `World.Event.Caught.Mouse`, so the mission is the existing "Count an event" objective, data only.

## Guard dog

Lies in the bazaar. Gets up for a fast or loud cat and chases it to a safe spot. Caught mice still count.

- A sprint close by or a meow gets it up. Walking and a brisk walk never do **(my call)**.
- It follows the way the cat went, as long as a dog fits there, so it needs no navigation system **(my call)**.
- Safe: up on something, under something low, or far from where it lies. Cornered, it barks in the cat's face, and after a
  few seconds goes home. A hiss makes it think twice.
- Its barking sends the mice into their burrows. That is what being loud costs **(my call)**.

## Rival cat

As in the first design: arch, hiss and timed swipes against its nerve. Losing means retreat, groom and try again.
He is called Pasha, black with a white front, and has a corner of the square. All that follows is **(my call)**.

- Both cats have nerve, and whoever runs out first gives way. Nobody is hurt.
- Arching your back or hissing near him starts it. So does coming too close.
- He goes round three beats: he watches (arched, side on), lifts a paw, and then sways off balance.
- A swipe while he sways costs him a quarter. A swipe at any other time costs you some. One swipe to a sway.
- His paw costs you a quarter, less if your back is up, nothing if you have stepped back. An arched back also wears him
  down slowly, and a hiss a little, not more than once every three seconds.
- Walking off ends it. Your nerve comes back slowly by itself, and quickly if you groom away from him.
- Beaten, he lies down and looks the other way. A minute later, with the cat gone, he is back.
- While it lasts, the music is the fight music. It is the standoff that says so, not the mission, so strolling about
  with the mission open stays calm.
- Winning sends `World.Event.Standoff.Won`, so this mission too is "Count an event", data only.

The rules are one struct, `FStandoff`, apart from how either cat looks, so they are tested without a world and tuned in
one place.

## Approaches

| | How a mouse notices the cat | Trade-off |
|---|---|---|
| A. A circle | Bolts when the cat is within a distance | Simple, but stalking means nothing |
| B. Unreal AI Perception | The engine's sight and hearing | Built in, but hard to tune for something this small and hard to test |
| **C. A rising alarm (chosen)** | One function: how fast alarm grows, from distance, speed and facing | Testable, and the feel is tuned in one place |

State machines in C++, as the first design says. Shapes and textures from our own Blender scripts.
