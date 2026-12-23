# Assets

- Make assets inside Unreal (Geometry Script, Modeling Mode, Material graphs, MetaSounds, Control Rig, PCG) or
  with a script in `Tools/`.
- Prefer a script when an asset can be generated, so it can be rebuilt and reviewed.
- Blender is allowed (the author said so on 2026-12-23): scripts in `Tools/blender/`, run without a window, output in
  `Saved/Blender/`. Ask before using any other program.
- `.uasset`, `.umap`, audio and images go through Git LFS. Check `git lfs ls-files` after adding a new file type.
- Binary assets cannot be merged. Keep each one small and single-purpose.
- Keep game rules out of Blueprints. Blueprints hold references, layout and look.
- Delete throwaway test assets before committing.
