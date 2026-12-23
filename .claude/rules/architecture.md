# Architecture

- The cat announces actions on `UGameEventSubsystem` using gameplay tags. It never refers to people, missions or
  music. They listen.
- Missions are `UMissionDataAsset` files. A mission made from existing objective types needs no code.
- A new kind of objective is one new `UMissionObjective` class. It must not need changes in `UMissionSubsystem`.
- Never change a data asset while playing. Missions run on copies of their objectives.
- One actor component per ability. Components find each other through the owner, not through global lookups.
- Anything the player can use implements `IInteractable`.
- Editor-only plugins are limited to editor targets in `LimanPaws.uproject`, so they never ship.
- No mission ends in a game over. Progress is saved whenever an objective advances.
