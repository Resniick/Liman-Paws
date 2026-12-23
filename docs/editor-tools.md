# Making assets from scripts

Tried on Unreal Engine 5.9 on 23 December 2026. `Tools/run-editor-script.ps1 -Script <file>` runs an editor Python
script without opening a window. A script must log `<file name> done` as its last line.

| Asset | From a script | How |
|---|---|---|
| Material | Works | `MaterialEditingLibrary` |
| Static mesh | Works | `DynamicMesh` and Geometry Script, then `create_new_static_mesh_asset_from_mesh` |
| MetaSound | Works | `MetaSoundBuilderSubsystem`, then `MetaSoundEditorSubsystem.build_to_asset` |
| Music import (MP3) | Works | `AssetImportTask`; no conversion to WAV needed |
| Input action | Works | `AssetTools.create_asset` |
| Blueprint | Creates an empty one | `BlueprintFactory`; adding logic is not tried |
| Widget | Creates an empty one | `WidgetBlueprintFactory`; adding layout is not tried |
| Control Rig | Creates an empty one | Building a working rig is not tried |

Scripts are the first choice, because they can be reviewed and run again. Unreal's own AI connection
(`ModelContextProtocol`) is enabled for the editor as a second way in, for work that needs a person watching the
result. It is experimental and never part of the game people download.

The first run on a computer is slow while Unreal compiles its own shaders. Later runs reuse them.

## Rebuilding assets

Close the editor first, then run these in order. Each can be run again at any time.

1. `Tools/import_music.py`: the three tracks and the tension bed
2. `Tools/make_materials.py`: the shared materials
3. `Tools/make_cat_voice.py`: chirp, yowl, hiss and purr
4. `Tools/run-blender.ps1 -Script Tools/blender/make_cat.py`, then `Tools/import_cat.py`: the cat, its fur and `BP_Cat`
5. `Tools/run-blender.ps1` with `Tools/blender/make_people.py` and `Tools/blender/make_fabrics.py`, then
   `Tools/import_people.py`: the six townspeople, their hair and a Blueprint for each
6. `Tools/make_trinket.py`: the trinket and `BP_Trinket`
7. `Tools/make_world_sounds.py`: a splash, a find and a pet
8. `Tools/make_harbor_kit.py`: houses, stalls, boats, trees and things to knock over
9. `Tools/build_harbor.py`: the map `L_Harbor`, the first mission and `BP_LimanGameMode`

The map is built entirely by the last script. Changes made to it by hand are lost when the script runs again.

## Making things in Blender

`Tools/run-blender.ps1 -Script Tools/blender/<file>` runs a script without opening a window. Results go to
`Saved/Blender`, which is not part of the repository; a script in `Tools/` then brings them into Unreal. Add `look`
to get pictures as well, and `draft` for a quicker, rougher version. Tried with Blender 5.3.

The cat is shaped from distance fields, painted by formulas from the position on the body, and given about 114,000
hairs. Unreal has no format that keeps where each hair sits on the coat, so `make_cat.py` writes a plain file and
`LimanFurLibrary` (editor only) turns it into a groom. Every hair takes its color from the coat's texture, so another
cat is only another texture.

The people share one skeleton of 51 bones, and `person_looks.py` says how each differs: face, build, age, colors.
Their clothes are cut from the shape of the body, a little too large, and fall into folds by Blender's cloth solver.
That takes a minute or two, so the result is kept until the script is run with `dress`. `make_people.py` also writes
`HumanSkeleton.inl`, which is how the game knows where the joints are.

The game's icon comes from `python Tools/make_icon.py`, which needs only Python.

Two ways to look at the results. Both save pictures to `Saved/Pictures`:

- `Tools/run-tests.ps1 -Filter LimanVisual -Render`: the cat, the people and the town, one by one
- `Tools/run-tests.ps1 -Filter LimanScreen -Game`: the real game window, with everything on screen, on its own save. It presses keys and gamepad buttons
  through the title, the settings and a first meeting, so it also fails if the menus stop working

- `Tools/run-tests.ps1 -Filter LimanScreen.CatClose -Game`: the cat close by, with painted fur and with real hairs, and
  what the hairs cost the graphics card
- `Tools/run-tests.ps1 -Filter LimanScreen.CatMoves -Game`: the cat walking, prowling and sprinting, from the side and
  from behind
- `Tools/run-tests.ps1 -Filter LimanScreen.Rub -Game`: the cat against someone's legs, and being petted
- `Tools/run-tests.ps1 -Filter LimanScreen.People -Game`: everyone in the harbor, whole and close by

How the cat moves is decided by code, not by animation files. `CatSteps` puts each paw down and keeps it there,
`CatPose` bends the body to suit, and `UPosedMeshComponent` shows it. The table of gaits is at the top of `CatPose.cpp`.

## Before every commit

`Tools/find-private.ps1` looks through every file, assets included, for this computer's folders and user name. Unreal
writes them into some imported files.

## Making a release

1. Set `ProjectVersion` in `Config/DefaultGame.ini`.
2. Run `Tools/package.ps1 -Zip`. It builds the version for players, refuses parts that may not be passed on, adds the
   license texts and makes `Builds/LimanPaws-<version>-win64.zip`.
3. Unzip it outside the project and play it: title, music, one pet, quit, start again, Continue.
4. Tag the commit `v<version>`, push the tag, and publish the zip as a GitHub release.
