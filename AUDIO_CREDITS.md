# Audio credits

## Music

| Track | File | Use |
|---|---|---|
| Harbor at Daybreak | `SourceAudio/Music/Ambient/harbor_at_daybreak.mp3` | Exploring, harbor, gentle missions |
| Morning in Antalya | `SourceAudio/Music/Ambient/morning_in_antalya.mp3` | Exploring, harbor, gentle missions |
| Cobblestone Paws | `SourceAudio/Music/Ambient/cobblestone_paws.mp3` | Exploring, harbor, gentle missions |

In the game they are `SW_HarborAtDaybreak`, `SW_MorningInAntalya` and `SW_CobblestonePaws`.

These three tracks are **AI-generated**. They were made on 23 December 2026 with Google's Lyria music
model through the Gemini app. Each one carries Google's inaudible SynthID watermark and an embedded C2PA
record stating that it was created by Google Generative AI.

They are **not** covered by this repository's MIT license, and no license to reuse them is offered here.

### Songs computed for the game

| Track | File | Use |
|---|---|---|
| Kitten Rave | `SourceAudio/Music/Club/kitten_rave.wav` | The cats' club |
| Window Down | `SourceAudio/Music/Radio/window_down.wav` | The car radio |

In the game they are `SW_KittenRave` and `SW_WindowDown`. Their notes and sounds are our own, worked out by `Tools/make_music.py`
with no samples, and they are covered by the MIT license.

### Combat track

There isn't one yet. `SourceAudio/Music/Combat/` is a placeholder. Without a combat track the game quietens
and muffles the ambient music and adds a synthesized tension layer.

## Sound effects

| Sound | File | Origin |
|---|---|---|
| Meow, 4 kinds | `SourceAudio/Cat/meow_1.wav`, `meow_2.wav`, `meow_3.wav`, `meow_4.wav` | Computed by `Tools/blender/make_meow.py` |
| Yowl, 2 kinds | `SourceAudio/Cat/yowl_1.wav`, `yowl_2.wav` | Computed by `Tools/blender/make_meow.py` |
| Kaptan's meow | `SourceAudio/Cat/kaptan_1.wav` | Computed by `Tools/blender/make_meow.py` |
| Dog bark | `SourceAudio/Dog/bark_1.wav` | Computed by `Tools/blender/make_dog.py` |
| Purr, hiss, splash and the rest | none | Synthesized inside Unreal Engine with MetaSounds |

In the game the voices are `SW_CatMeow1`, `SW_CatMeow2`, `SW_CatMeow3`, `SW_CatMeow4`, `SW_CatYowl1`, `SW_CatYowl2` and
`SW_KaptanMeow1`, and the dog's bark is `SW_DogBark1`.

All of them were made for this project. They contain no recorded or third-party samples and are covered by the MIT
license.

## Adding a track

1. Put the source file in `SourceAudio/Music/Ambient/` or `SourceAudio/Music/Combat/`.
2. Add a row above with where it came from and what it may be used for.
3. Do not add audio whose origin or terms are unknown.
