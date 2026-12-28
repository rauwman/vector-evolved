<div align="center">

<img src="docs/images/banner.png" width="640" alt="Vector Evolved: an unofficial recompilation of Geometry Wars: Retro Evolved 2">

**New in 1.8: rebuilt from scratch**, with its own renderer, launcher and online play.

[![Latest release](https://img.shields.io/github/v/release/rauwman/vector-evolved?label=release&style=for-the-badge&color=0b7c99&labelColor=0b0c14&cacheSeconds=300)](https://github.com/rauwman/vector-evolved/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/rauwman/vector-evolved/total?style=for-the-badge&color=0b7c99&labelColor=0b0c14&cacheSeconds=300)](https://github.com/rauwman/vector-evolved/releases)
[![Windows](docs/images/badge-windows.svg)](#start)
[![Linux](docs/images/badge-linux.svg)](#start)
[![Steam Deck](docs/images/badge-steam-deck.svg)](#start)

<a href="https://recomplauncher.com/game/geometry-wars-retro-evolved-2-online"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

[![Download](docs/images/button-download.svg)](https://github.com/rauwman/vector-evolved/releases/latest)
[![Leaderboard](docs/images/button-leaderboard.svg)](https://gw2.rauwman.org)
[![Discord](docs/images/button-discord.svg)](https://discord.gg/Nes7QkP5Sp)
[![Report a problem](docs/images/button-report.svg)](https://github.com/rauwman/vector-evolved#help-and-community)

![Main menu of the game](docs/images/main-menu.webp)

</div>

**You need your own copy of the Xbox 360 game.** The download holds no game files and no game code. The first start makes the game code on your computer from your copy, which takes a moment.

<details>
<summary><b>More pictures</b></summary>

<table>
<tr>
<td width="50%"><img src="docs/images/round.webp" alt="A round of Deadline"></td>
<td width="50%"><img src="docs/images/game-menu.webp" alt="The menu over a paused round"></td>
</tr>
<tr>
<td><img src="docs/images/launcher-home.webp" alt="Launcher with quick settings and leaderboard"></td>
<td><img src="docs/images/launcher-leaderboard.webp" alt="Global leaderboard in the launcher"></td>
</tr>
<tr>
<td><img src="docs/images/launcher-achievements.webp" alt="Achievements in the launcher"></td>
<td><img src="docs/images/launcher-display.webp" alt="Display settings with HDR"></td>
</tr>
</table>

</details>

## What it does

### Online

- **Global leaderboard.** Pick a name in the launcher and play. A new record is uploaded in the background with its replay. Without a connection, nothing stops you from playing.
- **Friends.** Add other players by name; once they accept, you see each other ranked in every mode.
- **Replays and player cards.** On a leaderboard in the game, press **Y** on a row to watch that run, or **A** to open the player's card with their records.
- **Your progress follows your name.** Scores, unlocked modes and achievements come back on every device you sign in on. Copy your account key on the Online page and keep it: it is your way back in after a reinstall.

### Picture

- **Its own renderer, for Vulkan and Direct3D 12.** The game is drawn directly instead of emulating the graphics chip of the console, up to your display's resolution. Supersampling makes the edges smoother still.
- **Your display's frame rate.** 90, 144 or 280 fps look smooth, while the game itself always runs at its original speed.
- **HDR** on Windows and in the Game Mode of the Steam Deck, on a display with HDR: the neon light of the game goes brighter than white.
- **Wide screens.** 21:9 and 32:9 show more at the sides, without stretching.

### Launcher and controllers

- **One launcher, also in the game.** F1 or both sticks pressed together open the same menu over a paused round. It works with controller, mouse and keyboard.
- **All 12 achievements**, with what they ask for and the day you unlocked them.
- **Controllers.** Choose who plays with which one, move the buttons, and switch on vibration, which the original never had.
- **In your Steam library** with one button, with pictures.
- **Updates itself** when a new version is out.

### Steam Deck

- **A native Linux build**, made for the Deck: one file, no Proton, 60 or 90 fps, in Game Mode and on the desktop.

## Start

1. Download the package for your system from the [latest release](https://github.com/rauwman/vector-evolved/releases/latest).
   - **Windows 10 or 11:** unpack the ZIP and start `vector_evolved.exe`.
   - **Linux and Steam Deck:** put the AppImage into a folder of its own, allow it to run as a program and start it. Saves and settings go beside it.
2. Open **System** and choose your copy: the package from your console or a folder with the extracted game.
3. Press **Play**.

Coming from version 1.6? On Windows, versions 1.6.5 and 1.6.6 cannot update themselves to this version: put the new files over the old ones, delete `geometry_wars_retro_evolved_2.exe` and start `vector_evolved.exe`. All others can update themselves. Saves, settings and your online name stay.

A graphics card with Vulkan is needed; on Windows, Direct3D 12 works too. Rounds are played with a controller; the menus also work with mouse and keyboard.

<table>
<tr>
<td align="center" width="210"><kbd>F1</kbd><br><b>Menu</b><br><sub>or press both sticks</sub></td>
<td align="center" width="210"><kbd>F2</kbd><br><b>Frame rate</b><br><sub>show or hide</sub></td>
<td align="center" width="210"><kbd>F7</kbd><br><b>Achievements</b><br><sub>all 12</sub></td>
<td align="center" width="210"><kbd>F11</kbd><br><b>Full screen</b><br><sub>on or off</sub></td>
</tr>
</table>

## Help and community

Questions, ideas or a run you are proud of? Join the [Discord server](https://discord.gg/Nes7QkP5Sp).

**Something does not work?** In the launcher, open **System** and press **Copy report** next to "Report a problem". It copies your version, system and settings; nothing is sent. Paste it into a post in **#support** on Discord or into a [new issue on GitHub](https://github.com/rauwman/vector-evolved/issues/new), and add what happened.

Never post your account key, not even when you ask for help.

## How it is made

The game's code is translated to PC code by the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). Renderer, launcher, leaderboard and everything else here is this project's own work, written with heavy AI assistance (Claude) and directed and tested by the maintainer. There was no independent review, so expect rough edges and [report them](#help-and-community).

How to build it and what is where: [docs/building.md](docs/building.md).

## Credits

- Geometry Wars: Retro Evolved 2 was made by Bizarre Creations. This project is not affiliated with or endorsed by the game's makers or publishers.
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk): recompiler and runtime.
- Versions up to 1.6 were a different program with its own history and credits: [geometry-wars-retro-evolved-2-online](https://github.com/rauwman/geometry-wars-retro-evolved-2-online).

## License

GPL-3.0-or-later, see [LICENSE](LICENSE) and the additional permission in [LICENSE-EXCEPTION.txt](LICENSE-EXCEPTION.txt). What the packages contain besides, and under which licenses: [packaging/licenses](packaging/licenses/README.txt).
