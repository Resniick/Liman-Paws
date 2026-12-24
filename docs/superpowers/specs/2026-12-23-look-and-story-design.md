# Liman Paws 0.2: a real cat, a reason, and a harbor worth looking at

Date: 2026-12-23. Status: started on the author's go-ahead ("We adjust as we go"), after they played 0.1.

Items marked **(my call)** were not asked for. Change any of them.

## What the author asked for

1. A way to start missions, and to be told what is going on, what to do and why, inside the game.
2. Much more detailed graphics: places, people, and the cat above all. As good as possible. Blender is allowed.
3. A cat that moves like a cat: a slow, sassy walk, and a real sprint while a button is held.
4. Rubbing means touching the person's legs. A person who is petting does not spin after the cat.
5. Q shows available, active and completed missions, each with a short summary and progress.
6. M shows a map with the cat and the people.

"Walking around works really well", so controls, camera and jumping stay as they are.

## The story (my call)

The town will vote on whether to build a **cat house** before winter. Kaptan, the old one-eyed harbor cat, has seen such votes fail. He cannot charm anyone any more, so he asks the newcomer. Every mission is one reason for people to vote yes:

| Mission | Why | What |
|---|---|---|
| Harbor Charming Offensive | People vote for cats they know | Get petted 10 times |
| Something Shiny | Two grumpy people would vote no | Give each of them a trinket |
| Gravity Still Works | The tea house forgot that cats need milk. Remind them | Knock 8 glasses off tables |
| The Good Spots | The cat house needs the best place in town | Loaf in 3 sunny spots |

When all four are done, the cat house stands in the harbor. The larger missions in the first design (diving, mice, gliding, the rival) come after this and get their own reasons.

A new game opens with a few lines of story and one thing to do: talk to Kaptan. He has a marker over his head when he has something to say. Pressing the talk button shows his lines and then a choice: **I'll do it** or **Not now**. Missions already started in a 0.1 save go on.

## Screens

- **Q, missions:** available (and where to start them), active (summary, purpose, progress) and completed. One mission can be followed; the play screen shows that one.
- **M, map:** a painted picture of the harbor made from the level itself, with the cat as an arrow, people by name and mood, Kaptan, and the places the followed mission needs.
- They are two pages of one book, which pauses the game **(my call)**. Q and M also switch between them. Gamepad: View button for missions, D-pad up for the map, LB and RB to switch.
- Taking, giving and talking move from Q to **T**, for "take" and "talk" **(my call)**. LB on a gamepad, as before.

## Movement

| | Speed | Gait |
|---|---|---|
| Stalk | 60 cm/s | Low, one paw at a time, head still |
| Walk (default) | 100 cm/s | Four-beat. Hind paws land in the front paws' prints, almost on one line. Hips and shoulder blades roll, tail up |
| Trot | in between, while speeding up, and 240 cm/s when tired | Diagonal pairs |
| Sprint (hold Shift or RT) | 420 cm/s | Bounding gallop: both hind paws push off together, a leap of about 170 cm, the front paws catch the cat. The spine folds and stretches, the tail streams behind |

*Changed on 2026-12-24 after the author played: the sprint was 750 cm/s, too far from a walk.*

**Jumping** (changed the same day): the cat looks for something to jump onto, straight ahead and up to 120 cm high. It gathers itself first, longer the higher it is (0.2 to 0.6 seconds), with its eyes on the edge, and then leaps just high enough. Without anything to land on it is a hop of about 40 cm, longer the faster it runs. In the middle of a run it takes off almost at once.

**At the water:** where the ground ends above the sea, the cat stops with its paws on the edge, crouches and looks down. Pushed on for 1.3 seconds, it jumps in. Let go, it stays. The jump button jumps at once. Boats, steps and dry land do not make it stop.

A paw that is down stays where it was put; the leg bends to reach it. This is computed in code, as today, so it fits every speed and slope, and can be tested. **Not chosen:** recorded animation clips, which slide at in-between speeds.

## Looks

Real proportions and real materials in warm light. Not a photograph, not a toy **(my call; the first design said "stylized and warm")**.

Everything is still made by our own scripts, now in Blender as well: `Tools/blender/` builds shapes and textures, `Tools/` brings them into Unreal. **Not chosen:** MetaHuman and Fab, which are other people's work and very large downloads.

- **Cat:** one skinned body from real measurements, with skull, shoulder blades, hocks and toes; tabby fur as real strands where the PC can draw them and as painted fur where it cannot; eyes with slit pupils; whiskers.
- **People:** skinned bodies with faces, hands, hair, layered clothes and shoes. Six different people. The petting hand follows the cat's back.
- **Town:** plaster that cracks and flakes, stone, worn wood, curved roof tiles, slatted shutters, plants and flowers, nets, ropes and crates; better water, sky and evening-gold light.
- 60 frames per second at 2560 x 1440 on the author's PC (RTX 2060) at the quality the game picks. The download stays under 2 GiB.

## Rubbing and petting

The cat follows the outline of the legs with its flank against them, cheek first, tail curling round. When petting starts the person keeps facing where they were, crouches, and the nearest hand follows the cat as far as an arm reaches.
