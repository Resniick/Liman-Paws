# Assets

- Make assets inside Unreal (Geometry Script, Modeling Mode, Material graphs, MetaSounds, Control Rig, PCG) or
  with a script in `Tools/`.
- Prefer a script when an asset can be generated, so it can be rebuilt and reviewed.
- If Unreal cannot do the job well enough, ask the author before using another program such as Blender.
- `.uasset`, `.umap`, audio and images go through Git LFS. Check `git lfs ls-files` after adding a new file type.
- Binary assets cannot be merged. Keep each one small and single-purpose.
- Keep game rules out of Blueprints. Blueprints hold references, layout and look.
- Delete throwaway test assets before committing.
