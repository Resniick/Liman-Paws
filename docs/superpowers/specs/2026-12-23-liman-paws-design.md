# Liman Paws: design

Date: 2026-12-23. Status: waiting for approval.

Items marked **(my call)** were not in the brief or our conversation. Change any of them.

## Intent

A cozy open-world game about a stray cat in a Turkish Mediterranean harbor town. It is for the author to play and to share with friends, who download it free from GitHub. It will not be sold.

The cat moves and behaves like a real cat. The exceptions are deliberately absurd: a makeshift hang glider and underwater diving.

## Goals

- A Windows build that runs without Unreal installed, published on GitHub Releases.
- A map of about 300 m x 300 m with five missions.
- New missions, areas and biomes added as data and new classes, without rewriting core systems.
- A public repository containing only original work, plus the AI-generated music, clearly labelled.

## Non-goals

- Selling, monetization, multiplayer, consoles, mobile, Mac or Linux builds.
- Photorealism. The look is stylized and warm, with realism in how the cat moves **(my call)**.
- Voice acting, dialogue trees, localization. Text is English **(my call)**.

## Anti-goals

The project has failed, even if it technically works, if:

- the cat feels like a person in a cat costume;
- a cat behavior is only an emote and no mission needs it;
- adding a mission means editing the mission system;
- a friend cannot start the game from the downloaded zip.

## Constraints

- Unreal Engine 5.9, C++ with Visual Studio 2026. Whether 5.9 builds cleanly with this compiler is checked first.
- Built-in engine features only. No Marketplace or Fab content, no third-party plugins or libraries.
- Every visual, animation and sound effect is made inside Unreal or by our own code.
- Music: three tracks made with Google's Lyria through Gemini. No combat track yet.
- Code and docs: MIT. The license file excludes the music.
- Commit and push after every task.
- Commits use the GitHub no-reply email address, so no personal address is published **(my call)**.

## Approaches

| | How | Trade-off |
|---|---|---|
| A. Code only | C++ and asset-generating scripts | Reviewable and rebuildable, but plain looks and slow tuning |
| B. Mostly in the editor | Blueprints, materials, sounds built in the live editor | Richer, but binary files and reliance on experimental tools |
| **C. Mix (chosen)** | C++ for behavior, editor tools for looks and sound | Logic stays readable; needs the editor open for part of the work |

Chosen by the author, with a small playable version built first. The editor tools (Unreal's built-in MCP and toolset plugins) are experimental and editor-only. If they fail for a task, the fallback is an editor Python script, then hand steps for the author.

## Repository layout

```
LimanPaws.uproject
CLAUDE.md   .claude/rules/
README.md   LICENSE   AUDIO_CREDITS.md
.gitignore  .gitattributes
Source/LimanPaws/{Core,Cat,Interaction,Mission,NPC,Animals,Audio,World,UI,Tests}
Content/{Cat,Town,NPC,Animals,Missions,UI,Maps}
Content/Audio/Music/{Ambient,Combat}
SourceAudio/Music/{Ambient,Combat}
Tools/            setup and asset-generation scripts
docs/
```

LFS tracks `*.uasset`, `*.umap` and audio files. Its rules are committed before any binary file.

## Architecture

```
UGameInstance
 ├─ UGameEventSubsystem      tagged event bus (who, what, where, target)
 ├─ UMissionSubsystem        loads UMissionDataAsset, runs objectives, saves progress
 └─ UMusicDirectorSubsystem  picks and crossfades music

ACatCharacter : ACharacter
 ├─ UCatMovementComponent : UCharacterMovementComponent   walk, climb, balance, swim, glide physics
 ├─ UCatBehaviorComponent    actions and state; OnMeow, OnPurr, OnHiss, OnSwipe
 ├─ UCatStaminaComponent
 ├─ UCatSwimComponent        breath, dive, underwater pounce
 ├─ UCatGliderComponent      equip, launch, updraft response
 └─ UInteractionComponent    finds and uses IInteractable targets

IInteractable ── NPCs, pushables, collectibles, glider mount
IMissionObjective ── UMissionObjective ── Pet, Catch, Collect, Deliver, Standoff
AHumanCharacter + UMoodTrustComponent
ARivalCat, AStrayDog, AMouse (+ burrow nodes), AFish
AUpdraftVolume
```

One game module **(my call)**. NPC and animal behavior is small C++ state machines rather than Behavior Trees, so it can be reviewed and tested **(my call)**.

### How the parts talk

The behavior component announces what the cat did: a gameplay tag such as `Cat.Action.Meow.Chirp`, plus location and target. NPCs, missions and music listen. The cat knows nothing about any of them.

### Missions as data

A `UMissionDataAsset` holds a mission tag, title, description, prerequisite tags, an ordered list of objectives with their settings, rewards and a music mood. A new mission built from existing objective types is data only. A new kind of objective needs one new class and no change to `UMissionSubsystem`.

## The cat

- **Movement:** stalk, trot, sprint, leap with a predicted arc and landing marker, wall scramble, balance walking on rails.
- **Meow** is one input. Context picks chirp (near a friendly human), yowl (near food) or hiss (near a rival).
- **Purr / Rub:** figure-eight around an NPC's legs.
- **Groom / Stretch / Loaf:** restore stamina, calm a wary human, and restore nerve during a standoff if the rival backs off.
- **Swipe / Pounce / Arch Back:** hunting and territory.

Controls work on keyboard and mouse and on a gamepad **(my call)**.

**Animation:** first a placeholder cat of simple jointed shapes posed by code. Later a skinned cat made with Unreal's modeling and skinning tools, animated with Control Rig: foot placement, spine bend, tail springs, head aim. This is the largest art risk. If Unreal's own tools cannot produce an acceptable cat, I will ask before using anything else, such as Blender.

## Absurd mechanics (starting values, to be tuned by play)

| Glider | Value | Swimming | Value |
|---|---|---|---|
| Cruise speed | 900 cm/s | Surface speed | 250 cm/s |
| Dive speed (nose down) | 1600 cm/s | Underwater speed | 350 cm/s |
| Sink rate, level | 150 cm/s | Pounce burst | 700 cm/s for 0.4 s |
| Drag (speed returns to cruise) | 0.8 /s | Water drag | 2.0 /s |
| Climb in updraft | up to 400 cm/s | Buoyancy | 1.1 x gravity |
| Turn rate | 60 deg/s | Breath | 20 s; refills in 3 s |

Lift is arcade-style: pulling up trades speed for height. No full aerodynamic simulation.

## Missions

No mission ends in a game over, and all five are open from the start **(my call)**. Progress saves when an objective advances. The glider is taken from a mount at the cliff ruins **(my call)**.

| Mission | Needs | If it goes wrong |
|---|---|---|
| 1. Harbor Charming Offensive: 10 pets | Chirp, then purr/rub until affection fills. Grumpy people want a trinket or a rival's turf disturbed first | They walk off and can be tried again |
| 2. Deep Turquoise: 3 sea bream to the fisherman | Dive, underwater pounce, watch breath | Out of breath: the cat surfaces and keeps its catch |
| 3. Bazaar Bandit: 4 mice | Stalk and pounce, avoid the guard dog | Chased to a safe spot; caught mice still count |
| 4. Cliffside Aviator: 5 feathers | Climb to ruins, glide, use updrafts | Swim ashore; collected feathers still count |
| 5. Territorial Dispute | Arch, hiss, timed swipes against the rival's nerve | Retreat, groom, try again |

## Sound and music

Cat voice and purr are synthesized with MetaSounds.

Music plays the three ambient tracks in shuffled order without repeating the last one. A combat mission switches to a combat track if the folder holds one. Otherwise the current ambient track is ducked and low-pass filtered, with a synthesized tension layer on top. Adding a combat track needs no code change.

## Town and world

Buildings, stairs, stalls, boats and cliffs come from our own geometry scripts and modeling-mode meshes; foliage is placed with PCG; water is our own material and swim volume rather than the experimental Water plugin **(my call)**. All materials are procedural, with no imported textures.

## Delivery order

Each step ends with a commit and push.

1. Repository: LFS rules, `.gitignore`, README, license, credits, project rules, then move the three tracks with a script.
2. Empty C++ project that compiles; prove the editor tools can create one asset of each needed kind.
3. Core interfaces, data asset, event bus, mission subsystem, with automated tests.
4. **First playable:** greybox harbor, placeholder cat that walks, sprints, crouches and jumps, meow and purr, a few people and a trinket, Mission 1, music.
5. Package it, run it from the zip, publish release 0.1. The author plays it and says how the cat feels.
6. Full movement, then missions 3 and 5.
7. Swimming and mission 2; gliding and mission 4.
8. Town art, skinned cat, animation, sound polish.
9. Docs, final packaging, release 1.0.

## Testing

Mission progress, trust and mood changes, music selection and the combat fallback get automated tests. Movement feel and looks can only be judged by playing.

## Left to the builder

- Exact class members, asset names within the naming rules, UI layout.
- Whether the MP3s import directly or need converting to WAV first.
- All tuning numbers.
