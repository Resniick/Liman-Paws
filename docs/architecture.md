# Architecture

How the systems fit together. Items marked *(later)* are designed but not built yet.

```
UGameInstance
 ├─ UGameEventSubsystem      carries tagged events between systems
 ├─ ULimanSaveSubsystem      owns the save file
 ├─ UMissionSubsystem        runs missions from data, saves their progress
 └─ UMusicDirectorSubsystem  picks tracks, reacts to the mission's mood

ACatCharacter : ACharacter
 ├─ UCatMovementComponent    walk, brisk walk, stalk, sprint, jump
 ├─ UCatBalanceComponent     keeps the cat on rails, beams and bollards
 ├─ UCatBehaviorComponent    meow, purr, groom, swipe;  OnMeow, OnPurr, OnHiss, OnSwipe
 ├─ UCatStaminaComponent
 ├─ UCatPoseComponent        poses the placeholder cat from its movement
 ├─ UInteractionComponent    finds the IInteractable in front of the cat
 ├─ UCatSwimComponent        floats on the waves, breath, diving where one looks, clambers out
 └─ UCatTracksComponent      paw prints in sand

IInteractable                people, trinkets, ARide (ACar, ATinyBoat, AHangGlider), chess

IMissionObjective
 └─ UMissionObjectiveBase    what a mission data asset holds
     ├─ UObjective_CountEvent    pets, catches, collectibles
     ├─ Deliver                  (later)
     └─ Standoff                 (later)

AHumanCharacter + UMoodTrustComponent
ARivalCat, AStrayDog, AMouse, ASeaFish, AWildAnimal, AButterflies

ATram                        a floor that moves: the cat walks on and off, and is carried by UE's movement bases
ATraffic                     every other car, truck and moped on the road, in one actor
ATunnel                      takes who enters one end of the map out at the other
AUndergrowth                 grass, ferns, flowers and sea grass, grown around the camera
LimanSwell                   the waves of the sea as the shader draws them, for whatever floats
```

## One pet, from button to save file

```
player holds Purr
   │
UCatBehaviorComponent ── "Cat.Action.Purr" ──► UGameEventSubsystem
                                                 │
                          ┌──────────────────────┤
                          ▼                      ▼
              UMoodTrustComponent        (anyone else listening)
              affection reaches 100
                          │
                          └── "World.Event.Pet" ──► UGameEventSubsystem
                                                      │
                                                      ▼
                                              UMissionSubsystem
                                              UObjective_CountEvent: 7 → 8
                                                      │
                                                      ▼
                                              ULimanSaveSubsystem writes the file
```

The cat never mentions people, people never mention missions, and missions never mention the cat. Each can be
changed, tested or removed without touching the others.

## Events

`FLimanGameEvent` holds a tag, who did it, to whom, where, and a number whose meaning depends on the tag. Listening to
a tag also hears its children: `Cat.Action.Meow` hears chirps, yowls and hisses. An empty tag hears everything.

## Missions

A mission is a `UMissionDataAsset`: a tag, texts, prerequisites, a list of steps, rewards and a music mood.

- **To add a mission from existing steps:** add its tag to `Config/DefaultGameplayTags.ini`, make a data asset, fill it
  in. No code.
- **To add a new kind of step:** make one class based on `UMissionObjectiveBase`. `UMissionSubsystem` does not change,
  because it only uses `IMissionObjective`.

While playing, the subsystem works on copies of the steps, so a data asset is never altered.

## Saving

Progress is written every time a mission step advances. The file starts with a marker and a checksum, because
Unreal's own loader does not check for damage. A damaged file starts a new game and is kept beside it as `.bak`. New
saves are written to a temporary file first and then swapped in.
