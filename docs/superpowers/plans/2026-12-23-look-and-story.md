# Look and Story (0.2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Version 0.2: a skinned, furred cat with real gaits, missions with a giver and a purpose, a mission book and a map, detailed people and a detailed harbor.

**Architecture:** Pose math stays in C++ (`CatPose`, `HumanPose`) and now drives the bones of skinned meshes instead of rigid parts. Bodies and textures come from Blender scripts in `Tools/blender/`, run without a window; import scripts in `Tools/` turn them into assets. Missions stay data; givers, conversations and the book only read and start them through `UMissionSubsystem`.

**Tech Stack:** Unreal 5.9 C++, Slate, Blender 5.3 with Python and numpy.

**Spec:** `docs/superpowers/specs/2026-12-23-look-and-story-design.md`

## Global Constraints

- Only original work. Blender scripts, no downloaded models, textures or add-ons.
- Output of Blender goes to `Saved/Blender/` and is not committed; scripts and finished `.uasset` files are.
- A 0.1 save must still load, with its progress.
- Tests first for rules and logic; looks are judged from pictures, then by the author.
- 60 frames per second at 2560 x 1440 on an RTX 2060 at the picked quality; download under 2 GiB.

## Review Focus

- A 0.1 save where the first mission is active: it must go on without talking to Kaptan.
- Opening the book while jumping, rubbing, in a conversation, or during the title screen.
- Q, M, Esc and T pressed quickly after each other, and held during a level reload.
- A person walking away, or the cat being blocked by a wall, while the cat rubs against them.
- Low graphics quality: the cat must still look furry without strands.

---

### Task 1: The cat's body

- [ ] `Tools/blender/make_cat.py`: body, skeleton, weights, eyes, whiskers, painted fur. Pictures from the front, side, back and close to the face; repeat until it reads as a real cat.
- [ ] `Tools/import_cat.py`: skeletal mesh, materials, `BP_Cat`.
- [ ] Strand fur, tried for real in the game; keep it if it looks better and costs under 3 ms.

### Task 2: The cat's movement

**Interfaces:** `FCatPose CatPose::Compute(const FCatPoseInput&)` now returns bone transforms; `UCatPoseComponent` applies them.

- [ ] Tests: `LimanPaws.Cat.Gait.PawsDoNotSlide`, `.WalkIsFourBeats`, `.HindPawsLandInFrontPrints`, `.GallopLeavesTheGround`, `.BonesKeepTheirLength`; default speed is the walk, holding sprint gallops.
- [ ] Walk, trot, gallop, stalk, jump, loaf, groom, swipe, rub on the new skeleton. Picture strips of each gait.

### Task 3: Rubbing and petting

- [ ] Tests: `LimanPaws.Cat.Rub.TouchesTheLegs` (flank within 2 cm of a leg), `LimanPaws.NPC.Petting.PersonDoesNotTurn`, `.HandStaysWithinReach`.
- [ ] Rub path around the legs; petting hand follows the cat.

### Task 4: Missions with a giver

**Interfaces:** `EMissionState UMissionSubsystem::GetState(FGameplayTag)`, `bool StartMission(FGameplayTag)`; `UMissionDataAsset` gains `Purpose`, `Offer`, `Reminder` and `Thanks` texts; `AMissionGiver : IInteractable`; `FConversation` (pages and a choice).

- [ ] Tests: nothing starts by itself in a new game; talking offers, accepting starts, declining keeps it available; a 0.1 save goes on; the last mission brings the cat house.
- [ ] Kaptan, the opening lines, four missions, glasses that announce breaking, sunny spots.

### Task 5: The book: missions and map

**Interfaces:** `FBookView ReadBook(...)`, `SLimanBook`, `T_HarborMap` with its world bounds.

- [ ] Tests: missions sort into the three groups with progress; a world position lands on the right place on the map; Q and M open, switch and close; the book does not open over the title.
- [ ] Map picture made from the level by script; key change to T; controls page and hints follow.

### Task 6: People

- [ ] `Tools/blender/make_people.py`: six people. `HumanPose` drives their bones, fingers and gaze. Pictures of each.

### Task 7: The harbor

- [ ] `Tools/blender/make_textures.py` and `make_town.py`: materials, houses, stalls, plants, props. Water, sky, light.
- [ ] Frame rate at 2560 x 1440 for each quality; tune until the picked quality holds 60.

### Task 8: Release 0.2

- [ ] Full tests, real-game pictures, download played from outside the project, README, tag, GitHub pre-release.
