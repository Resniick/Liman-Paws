# Updating from inside the game

Approved by the author on 24 December 2026, for version 0.2.1.

## Why

Friends already play, and the game keeps growing. Downloading and unzipping 580 MB by hand for every version is
cumbersome, so people would stay on old ones.

## What a player sees

The title opens as always. When a newer version is out, a page says so, with the size of the download, **Update now** and
**Later**. *Later* goes back to the title, where a line keeps the offer. *Update now* shows how far it is, and can be
cancelled. Then the game closes and opens again as the new version. Without internet nothing is said and nothing is
different. Saved games live elsewhere and are not touched.

If it cannot work (no room, a folder that may not be written to, a broken connection), the page says why and offers to try
again or to open the download page.

## Approaches

1. **Only what changed, from inside the game** (chosen by the author). Measured between two real builds of 0.2: 87 MB
   instead of 582.
2. Everything each time: simpler, but 580 MB for every small fix.
3. itch.io and its app: another program for friends, another place to publish.

## How it works

- **Pieces.** Every file of a version is cut into pieces of about 128 KB, at places decided by the content, so that
  unchanged content gives the same pieces even when it has moved. Pieces are named by their BLAKE3 hash.
- **A release** has, beside the zip for new players: `update.json` (newest version, hash of the manifest),
  `LimanPaws-<version>.manifest` (files and their pieces) and `LimanPaws-<version>.parts` (all pieces, compressed, one
  after another). GitHub lets the game fetch only some bytes of the last one.
- **Finding out.** The game reads `releases/latest/download/update.json` once per start. GitHub's "latest" skips
  pre-releases, so versions with the updater are published as normal releases, and a pre-release can still be used for
  trying something out.
- **One folder per version.** `LimanPaws.exe` (Unreal's small start program) starts `Game-<version>/…`. The new version is
  put together in `Game-<version>.part` from pieces of the old one and downloaded ones, each checked against its hash.
  Then the folder gets its real name and `LimanPaws.exe` is replaced. No file of a running game is ever written to.
- **Tidying.** The new version removes the old one's files once it shows its title: only files the old version's manifest
  lists, never anything a player put there.

## Safety

- Downloads come only from this repository's releases, over HTTPS. For tests, `-UpdatePort=` looks on this computer instead.
- Paths in a manifest that lead outside the version's folder are refused, and so is the whole manifest.
- `update.json` has a format number. A version that needs a newer updater is offered as a download by hand.
- Whoever controls the GitHub account controls what people run. The account needs two-factor login.

## Left out

Resuming a cancelled download, updating while playing, a setting to turn the check off, smaller patches for the program
file itself (75 of the 87 MB).
