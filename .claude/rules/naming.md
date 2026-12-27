# Naming

- C++ follows Unreal's prefixes: `A` actors, `U` objects and components, `F` structs, `E` enums, `I` interfaces.
- C++ lives in `Source/LimanPaws/<System>/`: Core, Cat, Interaction, Mission, NPC, Animals, Audio, World, UI, Update, Tests, Chess.
- Tests are named `LimanPaws.<System>.<Behavior>`.
- Assets: `SM_` static mesh, `SK_` skeletal mesh, `M_` material, `MI_` material instance, `MS_` MetaSound, `SW_` imported audio,
  `CR_` Control Rig, `BP_` Blueprint, `WBP_` widget, `IA_` input action, `IMC_` input mapping, `DA_` data asset,
  `L_` map, `PCG_` PCG graph.
- Gameplay tags: `Cat.Action.*`, `World.Event.*`, `Mission.*`, `Music.Mood.*`.
- Speeds are in cm/s, distances in cm and times in seconds. Put the unit in the comment.
- Commit messages: `feat:`, `fix:`, `docs:`, `test:`, `chore:` and a short sentence.
