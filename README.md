<h1 align="center">The Last Investigation</h1>

<p align="center"><em>A first-person psychological horror game. One night, one storm, one house.</em></p>

<p align="center">
  <a href="Trailer/trailer.mp4?raw=true"><img src="Docs/trailer.webp" width="800" alt="Moments from the trailer: the mansion in the storm, the stair hall, the library, the music room, the cellar, the title"></a>
</p>

<h3 align="center"><a href="https://vayordanova.itch.io/the-last-investigation">Download the game, free, for Windows</a></h3>

<p align="center"><a href="Trailer/trailer.mp4?raw=true"><strong>Download the full trailer, with sound</strong></a> (0:57, 1080p, 54 MB)</p>

## The story

A detective drives through a storm to a call: a man found hanged in his own bedroom. *Looks like suicide.* He never quite arrives. He wakes on the floor of an old mansion, in a locked room, under the body he was sent to see.

The way out leads through the rest of the house: a family's rooms, a family's photographs, all of them happy. Nothing says why he did it. And somebody else is walking about in there.

## The game

- **A whole mansion to search by lantern light**, from the bedrooms and the library down to the wine cellar and the darkroom, with a storm at every window.
- **Puzzles that belong to the house.** Look closely, turn things over, remember what you saw in another room.
- **Horror that does not repeat itself.** Every scare happens once.
- **A complete story**, from the opening drive to the ending, in about 20 to 45 minutes.
- **Explore the House**, once the story is over: every door open, nobody there, and the grounds outside.

<table>
  <tr>
    <td><img src="Docs/hall.jpg" alt="The stair hall under its stained glass window"></td>
    <td><img src="Docs/library.jpg" alt="The library"></td>
  </tr>
  <tr>
    <td><img src="Docs/music.jpg" alt="The music room"></td>
    <td><img src="Docs/kitchen.jpg" alt="The kitchen"></td>
  </tr>
</table>

> **Content warning:** suicide and hanging, a car crash, sudden scares, loud noises and flashing lights.

## Controls

| Key | |
|---|---|
| <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> and the mouse | Walk and look |
| <kbd>E</kbd> | Open, pick up, put back, use |
| Mouse and wheel | Turn what is in your hand, bring it closer |
| <kbd>L</kbd> | Light the lantern, or put it out |
| <kbd>Tab</kbd> | Inventory |
| <kbd>C</kbd> or <kbd>Ctrl</kbd> | Crouch |
| <kbd>Esc</kbd> | Pause and options |
| Hold <kbd>E</kbd> | Skip a film |

## How it is made

Unreal Engine 5.8 and C++, on a budget of zero. Nearly everything is written rather than drawn in an editor: the rooms are put together in C++ when the game starts, and the furniture, textures and much of the sound come out of the Python and Blender scripts in [`Tools`](Tools).

The finished game is on [itch.io](https://vayordanova.itch.io/the-last-investigation). To build it yourself on Windows you need Unreal Engine 5.8 and Visual Studio with the *Game development with C++* workload:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" TheLastInvestigationEditor Win64 Development -Project="$PWD\TheLastInvestigation.uproject" -WaitMutex
```

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "$PWD\TheLastInvestigation.uproject" -game
```

## Credits

Every borrowed model, texture, photograph, font and sound is listed with its author and licence in [`Art/CREDITS.md`](Art/CREDITS.md). Most are CC0, from [Poly Haven](https://polyhaven.com), [MakeHuman](https://static.makehumancommunity.org) and [freesound](https://freesound.org).

Piano: ["Sad heaven piano #3"](https://freesound.org/s/415186) by PSOVOD, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), edited.

## Copyright

© 2026 Vanessa Yordanova. All rights reserved. The repository is public to be read, not reused: see [`LICENSE`](LICENSE).

Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.
