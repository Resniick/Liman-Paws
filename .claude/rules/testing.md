# Testing

Two kinds of tests run on this computer, with `Tools/run-tests.ps1`:

- **Quick:** `LimanPaws.*`, the rules and logic of the game. Run them before committing a change to code, assets, the map or
  config. Run them in two halves side by side.
- **Heavy:** everything that draws pictures or measures speed: `LimanScreen.*` (including `Speed` and `QuickSpeed`), `LimanVisual.*`
  and any test with `-Render` or `-Game`.

Run heavy tests only:

- when the author asks for them, or
- when you have touched something that you specifically suspect may affect them. Say what you touched and what you suspect, and run only
  the tests it could affect. "To be safe" is not a reason.

If you leave heavy tests out, say so when you report the work.

Painting the map in the book uses `LimanVisual.Map` to take a photo. That is a step in making an asset, not a test run.

GitHub runs `Tools/check-repository.ps1` on every push: private folders, Git LFS, dead links and audio credits. It cannot run the game's
tests, because it has neither Unreal nor a graphics card. Do not connect this computer to GitHub to run them: the repository is
public, so a stranger's pull request could run code here.
