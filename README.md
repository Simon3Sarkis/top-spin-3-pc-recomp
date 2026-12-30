<p align="center"><img src="docs/banner.jpg" alt="Top Spin 3 on PC" width="100%"></p>

<p align="center">
<a href="#where-it-stands"><img src="docs/buttons/where-it-stands.svg" alt="Where it stands" height="40"></a>
<a href="#what-it-aims-for"><img src="docs/buttons/what-it-aims-for.svg" alt="What it aims for" height="40"></a>
<a href="#recomplauncher"><img src="docs/buttons/recomplauncher.svg" alt="RecompLauncher" height="40"></a>
<a href="#building"><img src="docs/buttons/building.svg" alt="Building" height="40"></a>
<a href="docs/STATUS.md"><img src="docs/buttons/status.svg" alt="Status" height="40"></a>
<a href="https://github.com/Simon3Sarkis/top-spin-3-pc-recomp/issues"><img src="docs/buttons/report-a-problem.svg" alt="Report a problem" height="40"></a>
</p>

<p align="center"><a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a><br><sub>This port is not listed there yet: it has no release so far.</sub></p>

<p align="center"><a href="docs/STATUS.md"><img src="docs/progress/panel.svg" alt="83% overall: Core game 82%, Platforms and input 79%, Performance 88%, Graphics options 78%, Player features 89%" width="100%"></a><br><sub>Our own estimates, not measurements. What each number stands for: <a href="docs/STATUS.md">Status</a></sub></p>

**Top Spin 3: PC port** is a static recompilation of the Xbox 360 version of Top Spin 3 (PAM Development / 2K Sports, 2008) into a native Windows program, built with a fork of the [ReXGlue SDK](https://github.com/Simon3Sarkis/fifa-street-3-rexglue-sdk). It is made the same way as the [FIFA Street 3](https://github.com/Simon3Sarkis/fifa-street-3-pc-recomp) and [Forza Motorsport 3](https://github.com/Simon3Sarkis/forza-motorsport-3-pc-recomp) ports.

> [!IMPORTANT]
> **Bring your own game.** No game files are in this repository, and nothing generated from them. You need your own copy of the game.

> [!WARNING]
> **Work in progress.** There are no releases or downloads yet.

<img src="docs/divider.svg" alt="" width="100%">

## What it aims for

- **The Xbox 360 game, 1:1:** it plays and looks like it does on the console before anything is added.
- **A native PC install:** a small setup window checks your disc, installs the game, prepares the shaders
  and makes shortcuts. After that it starts like any PC game, under the game's own name and icon.
- **No shader stutter:** every shader is prepared at install, and again after a graphics driver update.
- **High resolutions:** the display's own resolution, up to 4K and beyond.
- **PC settings in the game's menus:** PC SETTINGS and EXIT GAME, applied without restarting.
- **Mouse, keyboard and controllers:** keys after Top Spin 2's PC version, the mouse in the game's menus.
  Xbox, PlayStation, Switch and Steam controllers, with prompts that match the device in use.
- **60 FPS by default**, and higher once the game's fixed-step timing is reworked.
- Later: ultra-wide screens and the Steam Deck.

<img src="docs/divider.svg" alt="" width="100%">

## Where it stands

- Menus, exhibition matches and every venue run. They are checked against the console in
  [docs/PARITY.md](docs/PARITY.md).
- The installer works. Pick a disc image or extracted folder; a different version is refused. It
  prepares the shaders, makes shortcuts and sets the internal resolution from your display. Later
  starts are borderless at the monitor's resolution.
- Shaders are ready ahead of time, with no builds during play. A new graphics driver redoes them at
  start.
- The internal resolution goes up to 4x (3x is 4K) without seams.
- The keyboard plays the game. The mouse picks items in the game's own menus, the pause menu and the
  player and venue pickers. While you use them, the game's prompts name your keys, in the menus, the
  career and Top Spin School (the few pad buttons that are pictures in the game's art stay).
  Controllers beyond Xbox wait for the shared input layer.
- It runs at the console's 60 FPS. Uncapped, the match runs too fast: it moves one fixed step per picture.
- Ultra-wide (21:9) and a performance overlay are options.
- PC SETTINGS and EXIT GAME are in the main menu. In the pause menu they are behind a switch: they
  work, but the panel has no white bars for them (the game's art has one per stock row).
- Final check (cold cache, boot to a match, defaults, 16:9 and 21:9): no shader builds in play; the
  only long frames are the game's own loading (NOTES 37).

Details are in [PLAN.md](PLAN.md), [NOTES.md](NOTES.md) and [docs/PARITY.md](docs/PARITY.md).

<img src="docs/divider.svg" alt="" width="100%">

## RecompLauncher

The port is ready for [RecompLauncher](https://recomplauncher.com): every release zip
(`topspin3-vX-windows-x64.zip`, made by `tools/make_release.ps1`) carries
[packaging/recomplauncher.json](packaging/recomplauncher.json) at its top. Easy Setup checks your disc
(title ID 545407FF), the launcher starts the game directly, keeps the saves in its data folder and shows
the PC SETTINGS rows on the game's page. Started by the launcher, the port writes only to its install and
data folders, never copies itself or makes shortcuts, and follows Big Picture mode and your controller's
button pictures. Without the launcher nothing changes. It isn't in the launcher's catalog yet; there is no
release yet either.

<img src="docs/divider.svg" alt="" width="100%">

## Bring your own game

**No game files are in this repository**, and nothing generated from them. You need your own copy of the
game. [config/supported-discs.json](config/supported-discs.json) lists the version the port is built
from.

<img src="docs/divider.svg" alt="" width="100%">

## Building

Needs Visual Studio 2022 Build Tools (clang-cl), CMake, Ninja and Python 3.

```powershell
git clone --recurse-submodules https://github.com/Simon3Sarkis/top-spin-3-pc-recomp
# Extract your disc (once)
python tools\extract_iso.py "<your Top Spin 3 .iso>" game
# Configure, build the recompiler, generate the code
.\devenv.bat cmake --preset win-amd64-relwithdebinfo
.\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo --target rexglue
third_party\rexglue-sdk\out\win-amd64\rexgluerd.exe --force codegen topspin3_manifest.toml
# Reconfigure with the generated sources and build
.\devenv.bat cmake --preset win-amd64-relwithdebinfo
.\devenv.bat cmake --build out/build/win-amd64-relwithdebinfo
```

License: GPL-3.0 (see [LICENSE](LICENSE)). Top Spin 3 belongs to Take-Two Interactive (2K Sports). This
project is not affiliated with Take-Two, 2K, PAM Development or Microsoft.
