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

A reaction duel, the author's choice on 2026-12-26 over a free brawl. The first build started a standoff by arching near
him, and it was not clear what to do. He is called Pasha, black with a white front, and has a corner of the square. The
details below are **(my call)**.

- He is someone to talk to, with a "!" and a mission of his own, open from the start. Accepting it starts the fight.
- In a fight the camera watches from the side, the cat does not walk about, and the moves stay on screen: swipe,
  block (arched back), jump back, walk away.
- He goes round three beats: he watches, lifts a paw, and then sways off balance. The screen says which.
- A swipe while he sways costs him a quarter of his nerve. A swipe at any other time costs you some.
- His paw costs you a quarter, very little if you block, nothing if you jump back.
- Your first fight waits for you: his paw stays up until you defend, and he sways until you swipe.
- Losing is only until the next go. Beaten, he lies down for half a minute, and after that he will fight again for fun.
- Every blow is seen (the author asked on 2026-12-26: it did not feel like a fight when nobody was touched). The one who
  strikes pounces and gets a paw to the other's face; the one who is hit has its head knocked round, staggers back and
  loses fur. A blocked blow is only a jolt, and after a jump back the pounce lands on nothing. The last blow is watched
  before the camera leaves.
- While it lasts, the music is the fight music.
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
