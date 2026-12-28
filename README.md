# Liman Paws

A cozy game about a stray cat in a sunny harbor town on Turkey's Mediterranean coast. *Liman* is Turkish for
*harbor*.

You move and behave like a real cat: stalking, purring, knocking tea glasses off tables. You also, for no good
reason, own a hang glider.

![A tabby cat on the pier of a sunny harbor town, with fishing boats and palms](docs/pictures/pier.jpg)

| ![Umbrellas in every color hang over the bazaar](docs/pictures/town.jpg) | ![Glass towers across the bay](docs/pictures/city.jpg) |
|---|---|
| ![The cat at the edge of a sunny wood with a pond](docs/pictures/wood.jpg) | ![The cat leaves paw prints in the sand](docs/pictures/beach.jpg) |
| ![The tram's stone bridge over the bay, with trucks on the road behind it](docs/pictures/bridge.jpg) | ![Someone crouches to pet the cat](docs/pictures/petting.jpg) |

![The map in the cat's book](docs/pictures/map.jpg)

**Status: 1.0.** A harbor town with dunes, a river, a wood full of animals, a mountain and an island, and across the bay a business district
of glass towers; eight missions, most of them from an old cat who
wants a warm house before winter; and a lot to do besides. It appears on the Releases page once the author has played it. See the
[roadmap](docs/roadmap.md).

## Things to find

- Swim, dive down to the meadows of sea grass, catch fish, and climb the lighthouse on the island.
- Hop on the tram, or on its roof, and ride it over the bay to the city. Or drive there, with the radio on, among cars, trucks and mopeds.
- Creep up on deer, rabbits, squirrels, hedgehogs, tortoises and a fox in the wood. If you stalk, they let you come closer.
- Leave your paw prints in the dunes.
- Climb the mountain, put on the hang glider, run and jump, ride the warm air and collect five feathers on the way down.
- Sit down to a game of chess with the old man. The opponent is our own engine, and it is not easy.
- Try your luck with the ice cream seller.
- Chase seagulls, get into a house, and find out what is behind the bushes at the foot of the mountain.

## Playing it

You need 64-bit Windows 10 or 11 and a graphics card that supports DirectX 12.

1. Download the newest `LimanPaws-…-win64.zip` from the [Releases page](https://github.com/Resniick/Liman-Paws/releases/latest).
   The other files there are for the game itself.
2. Right-click it, choose **Extract All**, and open the folder. Playing from inside the zip does not work. Coming from
   0.2.0 or earlier? Use a new folder, one last time; your progress comes along.
3. Start `LimanPaws.exe`.

**New versions** are offered on the title screen. Choose **Update now**, and the game downloads what has changed and starts
again as the new version. For that it asks GitHub once per start which version is the newest. As with
any download, GitHub then sees your internet address and which Windows you have. Without internet you simply play.

**Windows may warn you** with a blue box, "Windows protected your PC". It does so for programs from people who have not
paid for a signing certificate. If you downloaded the game from the page above, choose **More info** and then
**Run anyway**. The first start may ask to install Microsoft files that Unreal needs, and the
window can stay black for up to half a minute while the game gets its graphics ready. Later starts are quicker.

| | Keyboard and mouse | Gamepad |
|---|---|---|
| Walk, look around | W A S D, mouse | Left stick, right stick |
| Walk faster or slower | C | Push the stick further |
| Jump | Space | A |
| Sprint (hold) | Shift | RT |
| Stalk | Ctrl | B |
| Climb a plant or the old tree | Jump at it, then W A S D. Jump lets go | A at it, then left stick |
| Meow | E | X |
| Rub and purr (hold) | F | Y |
| Talk, take or give | T | LB |
| Groom (hold) | R | D-pad down |
| Swipe | Left click | RB |
| Arch your back, or block in a fight (hold) | Right click | LT |
| Dive, and come up (in water) | Ctrl to dive, then swim where you look; Shift is faster and takes more breath; Space to come up | B to dive, RT for faster, A to come up |
| Get into or out of a boat or car, put on or take off the glider; sit down to chess | T | LB |
| Drive a boat or car | W for more throttle, S to brake and reverse, A and D turn the wheel | Left stick |
| Fly the glider | Run and jump to take off, from any ground. A and D lean into turns, W dives, S pulls up | The same, with the left stick |
| Missions | Q | View |
| Map (Enter or the mouse wheel shows the whole land) | M | D-pad up |
| Pause | Esc | Menu |

Start by talking to **Kaptan**, the old cat with one eye who sits on the quay. The town is voting on a house for its
cats, and he knows how to win the vote. A golden mark shows where he is when he has something to say.

**Pasha**, the black and white tom up in the square, will fight you if you ask. Watch his paw: block it or jump back,
then swipe while he is off balance.

How to win someone over: meow once nearby, walk up while they are curious, and hold the rub button. If someone is
annoyed, grooming nearby calms them again. Two people in the harbor are grumpy and want something shiny first.

The game measures your PC the first time and picks a graphics quality. If it runs slowly, lower **Graphics quality** in
the settings. Your progress is saved by itself, in
`%LOCALAPPDATA%\LimanPaws`. To remove the game, delete its folder and that one.

## Building it yourself

You need Windows, Unreal Engine 5.9, a C++ compiler that Unreal 5.9 accepts, and Git LFS.

```
git lfs install
git clone https://github.com/Resniick/Liman-Paws.git
```

Then start the newest version from that folder. It compiles first if needed:

```
powershell -ExecutionPolicy Bypass -File play.ps1
```

## How it is made

- Unreal Engine 5.9, using only features built into the engine.
- Every model, animation, material and sound effect is made for this project, by code in this repository that runs in
  Unreal or [Blender](https://www.blender.org). [How to rebuild them](docs/editor-tools.md). There are no Marketplace or Fab assets and no third-party plugins.
- How it is meant to look, with every number behind the water, the light and the colors: [VISUAL_STYLE.md](VISUAL_STYLE.md).
- The three town music tracks are AI-generated; the club's and the car radio's songs are computed by `Tools/make_music.py`. See
  [AUDIO_CREDITS.md](AUDIO_CREDITS.md).

## License

Code, documents and original assets are under the [MIT License](LICENSE). The music is not.
Unreal Engine is covered by [its own license](https://www.unrealengine.com/eula). See [LEGAL.md](LEGAL.md).
