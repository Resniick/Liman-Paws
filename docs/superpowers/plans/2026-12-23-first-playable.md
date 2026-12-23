# Liman Paws: plan to the first playable release (0.1)

> **For agentic workers:** REQUIRED SUB-SKILL: use superpowers:executing-plans. Steps use `- [ ]` checkboxes.

**Goal:** a zip your friends can download, unzip and play: a greybox harbor, a placeholder cat, your music, and the petting mission.

**Covers:** design steps 1–5. Steps 6–9 (climbing, missions 2–5, gliding, swimming, town art, final cat) each get their own plan after you've played 0.1, because your verdict on the cat's feel changes them.

**Architecture:** C++ holds the rules. The cat announces actions on an event bus; people, missions and music listen. Editor tools make the looks and sounds.

**Tech stack:** Unreal 5.9, C++, Enhanced Input, MetaSounds, Geometry Scripting, PowerShell and editor Python scripts.

**Spec:** `docs/superpowers/specs/2026-12-23-liman-paws-design.md`

## Needed from you

- Approve the Unreal connection in Claude Code when it first appears (Task 2).
- Keep the editor closed or open when I ask; some builds need it closed.
- Play 0.1 and tell me how the cat feels (Task 9).
- Optional: write the petting rule yourself (Task 6). I'll use the values below if you'd rather not.

## Found while planning

- Unreal 5.9 bans one of your two installed compilers (14.51, memory corruption). The other (14.50.35733) is allowed and preferred, so nothing needs installing.
- Unreal's AI connection plugin is on by default and is not purely editor-only, as I'd assumed. I'll restrict it to the editor so it can't end up in your friends' download.
- Unreal 5.9 imports MP3 directly, so no conversion is needed.

## Global constraints

- Built-in engine features only; no Marketplace, Fab, or third-party plugins, libraries or assets.
- Code and docs are MIT, copyright "Resniick". The music is excluded.
- Git name `Resniick` and the GitHub no-reply address, set for this repository only.
- No personal paths in committed files; scripts find Unreal through the registry.
- LFS rules are committed before any binary file.
- Every task ends with passing tests, a commit and a push to `main`.
- Class prefixes follow Unreal's rules; assets use `SM_`, `M_`, `MS_`, `IA_`, `DA_`, `WBP_`, `L_`.

## Review focus (easy to miss, each has a test)

1. The cat falls in the water before swimming exists: it is back on shore within 2 s, progress kept (Task 7).
2. The player quits mid-mission: pets counted, trinkets held and gifts given are still there on relaunch (Task 3, Task 6).
3. The save file is damaged: a new game starts and the bad file is kept as a backup (Task 3).
4. Two people stand close together: only the nearest gains affection (Task 6).
5. The person walks off, or the window loses focus, while purr is held: purring stops cleanly (Task 5).

## Task 1: Public repository and music move

**Files:** `.gitignore`, `.gitattributes`, `README.md`, `LICENSE`, `AUDIO_CREDITS.md`, `CLAUDE.md`, `.claude/rules/{licensing,assets,architecture,naming}.md`, `docs/roadmap.md`, `Tools/move-audio.ps1`, `Tools/tests/move-audio.tests.ps1`

- [ ] `git init -b main`; set the local name and no-reply email; `git lfs install --local`.
- [ ] Write the documents. Track `*.uasset *.umap *.mp3 *.wav *.ogg *.flac` in LFS. Ignore `Binaries Intermediate Saved DerivedDataCache .vs *.sln .mcp.json Builds`.
- [ ] Write the script tests first, run in a temp folder: finds `Harbor at Daybreak.wav`, `morning-in-antalya.mp3` and `cobblestone_paws.mp3`; a second run changes nothing; a missing track exits 1 and names it; an existing destination file is never overwritten.
- [ ] Write `move-audio.ps1 [-Root <path>]`: uses `git mv` for tracked files and a plain move otherwise, creates `SourceAudio/Music/Combat/.gitkeep`, fills in file names in `AUDIO_CREDITS.md`.
- [ ] Commit `chore: bootstrap repository and project rules` without the MP3s. Create public `Resniick/Liman-Paws` with `gh repo create` and push.
- [ ] Run the script, commit `chore: move ambient tracks into SourceAudio`, push.
- [ ] Check: `git lfs ls-files` lists 3 MP3s; `git log --format=%ae` shows only the no-reply address.

## Task 2: Project that compiles, packages and accepts editor tools

**Files:** `LimanPaws.uproject`, `Config/Default{Engine,Game,Input}.ini`, `Source/*.Target.cs`, `Source/LimanPaws/LimanPaws.{Build.cs,h,cpp}`, `Source/LimanPaws/Tests/SmokeTest.cpp`, `Tools/{find-engine,build,run-tests,package}.ps1`, `docs/editor-tools.md`

- [ ] Create the project with build settings `V8` and include order `Unreal5_9`. Give `ModelContextProtocol` and `AllToolsets` a `TargetAllowList` of `Editor`.
- [ ] `run-tests.ps1` runs `Automation RunTests LimanPaws` headless and exits non-zero on any failure **or if no tests ran**.
- [ ] Build; the log must name compiler 14.50. Run the smoke test; expect 1 pass.
- [ ] Package the empty project now, so packaging problems show early. The output must contain no `ModelContextProtocol` files.
- [ ] Connect to the open editor and make one throwaway material, mesh, MetaSound, Blueprint, widget and Control Rig. Record what worked, and the fallback for what didn't, in `docs/editor-tools.md`. Delete the throwaways.
- [ ] Commit `feat: add Unreal project and build scripts`, push.

## Task 3: Event bus, missions and saving

**Files:** `Core/{LimanTags,GameEventSubsystem,LimanSaveGame}`, `Interaction/Interactable.h`, `Mission/{MissionObjective,Objective_CountEvent,MissionDataAsset,MissionSubsystem}`, `Tests/{Event,Mission,Save}Tests.cpp`, `docs/architecture.md`

**Produces:**
- `FLimanGameEvent { FGameplayTag Tag; TWeakObjectPtr<AActor> Instigator, Target; FVector Location; float Magnitude; }`
- `UGameEventSubsystem`: `Broadcast(const FLimanGameEvent&)`, `FDelegateHandle Subscribe(FGameplayTag, FOnLimanEvent::FDelegate)`, `Unsubscribe(FDelegateHandle)`
- `IInteractable`: `CanInteract(const AActor*) const`, `GetPrompt() const`, `Interact(AActor*)`
- `IMissionObjective`: `Begin()`, `HandleEvent(const FLimanGameEvent&)`, `IsComplete() const`, `GetProgress() const`, `RestoreProgress(int32)`, `GetProgressText() const`
- `UObjective_CountEvent { FGameplayTag EventTag; int32 RequiredCount; }`, which also serves later catch and collect objectives
- `UMissionDataAsset { MissionTag, Title, Description, PrerequisiteTags, Objectives (instanced), RewardTags, MusicMood }`
- `UMissionSubsystem`: `StartMission(const UMissionDataAsset*)`, `GetStatus(FGameplayTag) const`, `OnMissionChanged`

- [ ] Write failing tests:
  - a `Cat.Action.Meow` listener hears `Cat.Action.Meow.Chirp` but not `Cat.Action.Purr`;
  - unsubscribing during a broadcast is safe;
  - 9 of 10 events leaves a mission active, the 10th completes it, and an 11th changes nothing;
  - objectives run in order, and unmet prerequisites refuse to start;
  - playing a mission never changes its data asset;
  - progress 7 saves and loads as 7; a damaged save gives a new game and leaves a `.bak`.
- [ ] Implement, run the tests, write the architecture diagram, commit `feat: add event bus, missions and saving`, push.

## Task 4: Music

**Files:** `Audio/MusicDirectorSubsystem`, `Tests/MusicTests.cpp`, `Tools/import_music.py`, `Content/Audio/Music/Ambient/*`, `MS_TensionBed`

**Produces:** `static int32 PickNextTrack(int32 Count, int32 Last, FRandomStream&)`, `static FMusicPlan ResolveMood(FGameplayTag Mood, int32 CombatTrackCount)`, `SetMood(FGameplayTag)`

- [ ] Write failing tests: 200 picks from 3 tracks never repeat back to back and use all 3; 1 track may repeat; 0 tracks gives silence and no error; combat mood with no combat track gives ambient volume 0.4, low-pass 800 Hz and the tension layer on; with one combat track it plays that at full volume.
- [ ] Find tracks by folder at run time and always package `/Game/Audio/Music`, so a combat track can be added later without code. Crossfade 3 s.
- [ ] Import the three tracks, build the tension sound, run the tests, listen in the editor, commit `feat: add music director with combat fallback`, push.

## Task 5: The cat

**Files:** `Cat/{CatCharacter,CatMovementComponent,CatBehaviorComponent,CatStaminaComponent,CatPoseComponent}`, `Interaction/InteractionComponent`, `Tests/CatTests.cpp`, `Tools/make_placeholder_cat.py`, `Content/Cat/*`

**Produces:** `UCatBehaviorComponent::RequestAction(ECatAction)`, `StopAction()`, `static FGameplayTag ResolveMeow(const FMeowContext&)`, and `OnMeow`, `OnPurr`, `OnHiss`, `OnSwipe`, each also sent on the event bus

- [ ] Write failing tests: a rival within 600 cm gives a hiss; otherwise food within 400 cm gives a yowl; otherwise a chirp; meows are at least 0.6 s apart; sprint stops at 0 stamina; purring ends when its target is lost or focus is lost.
- [ ] Movement: stalk 120, trot 300, sprint 650 cm/s, jump height 120 cm. Stamina: 100, drains 15/s sprinting, returns 10/s, or 30/s while grooming or loafing.
- [ ] Controls: WASD / left stick; Space / A jump; Shift / RT sprint; Ctrl / B stalk; E / X meow; hold F / Y purr and rub; Q / LB interact; R / D-pad down groom; left click / RB swipe.
- [ ] Build the jointed placeholder cat (body, head, four two-part legs, five-part tail), with legs, spine and tail posed from speed and turning. Make the meow, hiss and purr MetaSounds.
- [ ] Run the tests, walk it around an empty level, commit `feat: add cat movement, behavior and voice`, push.

## Task 6: People

**Files:** `NPC/{HumanCharacter,MoodTrustComponent}`, `World/TrinketPickup`, `Tests/MoodTrustTests.cpp`

**Produces:** `EHumanMood { Neutral, Curious, Charmed, Annoyed, Wary }`, `UMoodTrustComponent::HandleCatEvent(const FLimanGameEvent&)`, event `World.Event.Pet`

- [ ] Write failing tests:
  - a chirp within 500 cm makes a person curious, and rubbing does nothing until then;
  - rubbing adds 25 affection/s, and 100 gives one pet;
  - the same person can pet again after 60 s;
  - a yowl or hiss within 500 cm removes 30 and annoys them for 10 s; grooming nearby halves that;
  - a grumpy person ignores charm until given a trinket, and the gift survives a reload;
  - with two people in range, only the nearest gains affection.
- [ ] Implement, with `float ScoreAffection(const FAffectionInput&)` on its own as the part you could write.
- [ ] People stroll between points, stop when curious and crouch to pet. Run the tests, commit `feat: add townspeople with mood and trust`, push.

## Task 7: Harbor and Mission 1

**Files:** `World/{RecoveryPoint,WaterReturnVolume}`, `UI/LimanHud`, `Tools/build_harbor.py`, `Content/Maps/L_Harbor`, `Content/Missions/DA_Mission_HarborCharm`, `Tests/HarborTests.cpp`

- [ ] Build a 120 m x 120 m greybox corner of the final map by script: quay, wooden pier, bazaar lane, cobbled stairs, flat turquoise water. Place 6 people (2 grumpy) and 3 trinkets.
- [ ] Mission data: 10 pets, ambient mood. No mission-specific code.
- [ ] On screen: mission title and count, an affection meter above the person, an interact prompt matching keyboard or gamepad.
- [ ] Tests: the map holds 6 people, at least 2 trinkets and a start point; every person is reachable on foot; a cat in the water is on shore within 2 s with progress kept; 10 pet events complete the mission.
- [ ] Commit `feat: add greybox harbor and first mission`, push.

## Task 8: Menus

**Files:** `UI/{TitleMenu,PauseMenu,SettingsMenu}`, `Tests/SettingsTests.cpp`

- [ ] Title (Continue, New Game, Settings, Quit), pause, and a controls page. Settings: music and effects volume, graphics quality, mouse sensitivity, invert Y. All usable with a gamepad.
- [ ] First launch picks graphics quality from the PC. New Game asks before replacing a save.
- [ ] Test that settings survive a restart; commit `feat: add menus and settings`, push.

## Task 9: Release 0.1

- [ ] `package.ps1` makes a Shipping build and `Builds/LimanPaws-0.1.0-win64.zip`, with the license, audio credits and any notice Unreal's license terms require. The zip must be under GitHub's 2 GiB limit.
- [ ] Unzip outside the project and run it: title screen, music, one pet, quit, relaunch, Continue keeps the pet.
- [ ] README: how to download and play, controls, and that Windows may warn because the game is unsigned.
- [ ] Commit, tag `v0.1.0`, push, publish a GitHub pre-release with the zip.
- [ ] You play it. We plan the next step from what you say.

## How I'd run it

I do every task myself in this session, in order, because each one uses the previous one's interfaces. The approved plan is copied to `docs/superpowers/plans/` and goes in the first commit. If you'd rather have separate agents build and review each task, say so; it's more thorough but costs much more.
