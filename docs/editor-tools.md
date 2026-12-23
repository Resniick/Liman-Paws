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
