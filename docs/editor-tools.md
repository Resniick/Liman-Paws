# Making assets from scripts

Tried on Unreal Engine 5.9 on 23 December 2026. `Tools/run-editor-script.ps1 -Script <file>` runs an editor Python
script without opening a window. A script must log `<file name> done` as its last line.

| Asset | From a script | How |
|---|---|---|
| Material | Works | `MaterialEditingLibrary` |
| Particles (Niagara) | Works | `LimanParticleLibrary` (editor only), which wraps an experimental part of Unreal; see `Tools/make_particles.py` |
| Static mesh | Works | From Blender by FBX, with Nanite; or `DynamicMesh` and Geometry Script |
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

1. `Tools/run-blender.ps1 -Script Tools/make_music.py` (the club's and the radio's songs), then `Tools/import_music.py`: all songs and the
   tension bed
2. `Tools/make_materials.py`: the material of the trinket
3. `Tools/run-blender.ps1 -Script Tools/blender/make_meow.py`, then `Tools/make_cat_voice.py`: the cats' voices (see below)
4. `Tools/run-blender.ps1 -Script Tools/blender/make_cat.py`, then `Tools/import_cat.py`: the cat, its fur and `BP_Cat`
5. `Tools/run-blender.ps1` with `Tools/blender/make_people.py` and `Tools/blender/make_fabrics.py`, then
   `Tools/import_people.py`: the eight townspeople, their hair and a Blueprint for each, and five who wear suits across the bay
6. `Tools/make_trinket.py`: the trinket and `BP_Trinket`
7. `Tools/make_world_sounds.py`: a splash, a find and a pet
8. `Tools/run-blender.ps1` with `Tools/blender/make_textures.py`, `make_leaves.py`, `make_wild.py`, `make_vivid.py`, `make_land.py` and
   `make_town.py`, then `Tools/import_town.py`: stone, plaster, wood, tiles and water, the table of colors, the land, and the pieces the towns,
   the roads and the wood are put together from
9. `Tools/make_particles.py`: splashes, waves that hit the quay, petals and dust. They use the same waves as the water (`Tools/liman_waves.py`)
10. `Tools/run-blender.ps1 -Script Tools/blender/make_animals.py`, then `Tools/import_animals.py`: the animals of the wood
11. `Tools/make_missions.py`: the missions
12. `Tools/make_map.py`: the picture of the map (see below)
13. `Tools/build_harbor.py`: the map `L_Harbor` and `BP_LimanGameMode`

Where the coast, the road and the tram run is written once, in `Tools/liman_layout.py`. Blender shapes the land around these lines
(`town_terrain.py`), and `build_harbor.py` puts rails, lamps, traffic and trees along them. After changing a line, run `make_land.py`,
`make_town.py Ways`, `import_town.py` and `build_harbor.py`.

The map is built entirely by the last script. Changes made to it by hand are lost when the script runs again.

## Making things in Blender

`Tools/run-blender.ps1 -Script Tools/blender/<file>` runs a script without opening a window. Results go to
`Saved/Blender`, which is not part of the repository; a script in `Tools/` then brings them into Unreal. Add `look`
to get pictures as well, and `draft` for a quicker, rougher version. Tried with Blender 5.3.

The cat is shaped from distance fields, painted by formulas from the position on the body, and given about 146,000
hairs: short, fine and close together on the face, longer behind. Unreal has no format that keeps where each hair sits
on the coat, so `make_cat.py` writes a plain file and `LimanFurLibrary` (editor only) turns it into a groom. Every hair
takes its color from the coat's texture, so another cat is only another texture. `make_cat.py face` makes only the
head, in about 20 seconds, with pictures in `Saved/Blender/Cat/Face`. `make_cat.py kaptan` makes the old cat's coat,
fur and scarf; run both before `import_cat.py`.

The people share one skeleton of 51 bones, and `person_looks.py` says how each differs: face, build, age, colors.
Their clothes are cut from the shape of the body, a little too large, and fall into folds by Blender's cloth solver.
That takes a minute or two, so the result is kept until the script is run with `dress`. `make_people.py` also writes
`HumanSkeleton.inl`, which is how the game knows where the joints are. When only shapes have changed, add `unpainted`: it
keeps the pictures of skin and cloth and takes a quarter of the time. `LIMAN_ONLY="Ayse Kemal"` then brings in only these
two, and `LIMAN_ONLY=clothes` or `LIMAN_ONLY=skin` only the material that all clothes or faces share.

Clothes give way to the cat. A third set of texture coordinates, `Order`, tells their material which garment is the
outermost, and how many others cover each point: whatever is covered is drawn a little thinner, so that no knee comes through.
Cloth more than 6 cm in under other cloth is left out altogether (`out_of_sight`), because it would come through where a
sweater crumples at the hips of someone crouching. While someone crouches, a skirt also rides up over the cat's back.

The town is made of repeating surfaces and of pieces. `liman_tile.py` lays stones, planks and tiles so that a picture
fits onto itself, and `make_textures.py` paints them. `liman_build.py` is for shapes: boxes with worn edges, turned
things, ropes, cloth, walls with openings. `town_houses.py` and `town_things.py` use it, and `town_surfaces.py` lists
which surface each part has, for Blender and Unreal alike. `make_town.py HouseBay look` makes one piece and takes a
picture. To import only some, set `LIMAN_ONLY`, for example to `materials`, `Boat Stall` or `T_Rock T_RockShape`: a picture
and its shape are two files.

How it should look, and the numbers behind that, is in [VISUAL_STYLE.md](../VISUAL_STYLE.md).

When the town has changed, the map in the book is painted again: `Tools/run-tests.ps1 -Filter LimanVisual.Map -Render`
takes a photo from above (after `build_harbor.py`), `Tools/run-blender.ps1 -Script Tools/blender/paint_map.py` paints it, `Tools/make_map.py`
brings it in.

## The cats' voices

`make_meow.py` computes the meows and writes them to `SourceAudio/Cat`; no recording is used. It uses Blender only for
the Python that comes with it. `Tools/make_cat_voice.py` brings those files into Unreal and builds the hiss and the
purr there. `make_meow.py` leaves a picture of the sounds in `Saved/SoundCheck`.

To use recordings instead, put them in `SourceAudio/Cat` in place of the computed ones. The start of the name says what
a file is for: `meow` (friendly, three or more), `yowl` (demanding) or `kaptan` (the old cat, one file). Best is WAV,
mono, 48 or 44.1 kHz, 0.5 to 1.2 seconds, without echo or background noise; MP3, OGG and FLAC work too. Then run
`Tools/make_cat_voice.py` and `Tools/import_cat.py`, and write where they come from in `AUDIO_CREDITS.md`.

## Icon and pictures

The game's icon comes from `python Tools/make_icon.py`, which needs only Python.

`Tools/train-chess.ps1` teaches the old man's chess: the engine in `Source/LimanPaws/Chess` plays itself with no Unreal at
all, learns what the judge written by hand gets wrong, and writes `ChessWeights.inl` only when the new version beats the one
before it over 600 games. It needs the same C++ compiler as the game. `-Check` counts moves in known positions instead.

To look at any place: write lines of `x y z x y z degrees` (from, towards, how wide) to `Saved/look.txt` and run
`Tools/run-tests.ps1 -Filter LimanVisual.Look -Render`.

Two ways to look at the results. Both save pictures to `Saved/Pictures`:

- `Tools/run-tests.ps1 -Filter LimanVisual -Render`: the cat, its jumps, the people and the town, one by one
- `Tools/run-tests.ps1 -Filter LimanScreen -Game`: the real game window, with everything on screen, on its own save. It presses keys and gamepad buttons
  through the title, the settings and a first meeting, so it also fails if the menus stop working

- `Tools/run-tests.ps1 -Filter LimanScreen.CatClose -Game`: the cat close by, with painted fur and with real hairs, and
  what the hairs cost the graphics card
- `Tools/run-tests.ps1 -Filter LimanScreen.CatMoves -Game`: the cat walking, prowling and sprinting, from the side and
  from behind
- `Tools/run-tests.ps1 -Filter LimanScreen.Rub -Game`: the cat against someone's legs, and being petted
- `Tools/run-tests.ps1 -Filter LimanScreen.Clothes -Game`: everyone's clothes with the cat against them, standing and petting it
- `Tools/run-tests.ps1 -Filter LimanScreen.Balance -Game`: the cat on narrow things: standing, walking and lying down
- `Tools/run-tests.ps1 -Filter LimanScreen.JumpDown -Game`: the cat stopping at the edge of a bench and a barrel, and jumping down
- `Tools/run-tests.ps1 -Filter LimanScreen.People -Game`: everyone in the harbor, whole and close by
- `Tools/run-tests.ps1 -Filter LimanVisual.Bending -Render`: everyone bending down, to see whether clothes come through each other
- `Tools/run-tests.ps1 -Filter LimanScreen.Town -Game`: a walk through the town in fourteen pictures, and the cat on the quay
- `Tools/run-tests.ps1 -Filter LimanScreen.Sea -Game`: the sun in the sea, waves that hit the quay, and the cat falling into the water
- `Tools/run-tests.ps1 -Filter LimanScreen.Speed -Game -Size 2560x1440 -ShowInfo`: how fast the game is on every
  graphics quality, in five places. The log ends with what each part of a picture costs. `LimanScreen.QuickSpeed` does the same for
  the quality picked for this PC only, in under a minute

Run the `LimanScreen` tests one at a time: each starts at the title.

How fast the game has to be: 60 pictures a second on the quality it picks. `Config/DefaultScalability.ini` says how
strong a PC each quality needs. When a PC cannot keep up, the world is drawn smaller and sharpened up to the size of the
screen (`r.DynamicRes` in `Config/DefaultEngine.ini`). When the look gets much heavier, raise `Look` in
`LimanSettings.h`, so that everyone's PC is measured again.

How the cat moves is decided by code, not by animation files. `CatSteps` puts each paw down and keeps it there,
`CatPose` bends the body to suit, and `UPosedMeshComponent` shows it. The table of gaits is at the top of `CatPose.cpp`.
`CatTail` gives the tail its moods. The eyelids are bones too: `lid_shares` in `cat_shape.py` says how much of the skin around
the eyes goes along with them. `Tools/run-tests.ps1 -Filter LimanVisual.CatMoods -Render` takes pictures of both.

At every drop higher than a step `UCatEdgeComponent` stops the cat. While it makes up its mind, `UCatLeapComponent` looks for a
place to come down: well clear of the edge, with room for all four paws, and rather on a crate on the way than all the way to
the ground. `PushDown` says how far it gets, `NerveForDrop` and `NervePerMetre` how long it waits.

On narrow things `CatFooting` feels where there is something to stand on, `UCatBalanceComponent` keeps the cat above it, and
the paws go there one in front of the other. Near people, `UCatPoseComponent` looks 0.3 seconds ahead along the way round
their legs and turns the head just far enough for a cheek to touch them.

## What looks solid is solid

`Tools/run-tests.ps1 -Filter LimanPaws.World.Solid` compares what one sees of every piece of the town with what the cat bumps into, from
above, in steps of a few cm. It lists places one falls through, invisible walls, and places where one stands on nothing. A new
piece is checked as soon as it is in `Content/Town`. In `liman_build.py`, `solid=True` makes a box or a turned thing solid, and
`bar`, `drum`, `hoop` and `covering` are for round and thin things.

Several filters go together with a `+`. Runs with different filters can also go side by side.

## Before every commit

`Tools/find-private.ps1` looks through every file, assets included, for this computer's folders and user name. Unreal
writes them into some imported files.

`Tools/check-repository.ps1` takes a second and looks for folders of any person, files that should be in Git LFS, dead links, and sounds
without credits. GitHub runs it on every push as well. `Tools/tests/check-repository.tests.ps1` tests it. Which tests of the game to run,
and when, is in `.claude/rules/testing.md`.

When C++ has changed, also run `Tools/build.ps1 -Merged` and `Tools/build.ps1 -Target LimanPaws -Configuration Shipping`.
Tests run in the editor, where functions exist that the finished game does not have. And Unreal merges files once they
are committed, so two files that use one name for different things only clash then. Constants of a file therefore live in
a namespace of their own, such as `LimanLeap`.

## Making a release

1. Set `ProjectVersion` in `Config/DefaultGame.ini`.
2. Run `Tools/package.ps1 -Zip`. It builds the version for players, refuses parts that may not be passed on, adds the
   license texts and makes `Builds/LimanPaws-<version>-win64.zip` for new players and `Builds/Update-<version>` with three
   files for those who already have the game.
3. Unzip it outside the project and play it: title, music, one pet, quit, start again, Continue.
4. Tag the commit `v<version>`, push the tag, and publish the zip **and the three update files** as a GitHub release. From
   that moment every copy of the game since 0.2.1 offers it. A pre-release is not offered to anyone, which is a way to try
   one out first.

The three files are `update.json` (which version is the newest), `.manifest` (its files and the pieces they are made of) and
`.parts` (the pieces). Copies of the game that people already have must be able to read them. If their names or layout have
to change, raise `Format` in `UpdateManifest.h`; older copies then offer that version as a download by hand. The way pieces
are cut (`Split`) must not change either, or everyone downloads everything once.

To try an update before it is published, serve the files on this computer as GitHub would
(`/latest/download/update.json`, `/download/v<version>/…`, with support for `Range`) and start an older copy with
`-UpdatePort=<port>`.
